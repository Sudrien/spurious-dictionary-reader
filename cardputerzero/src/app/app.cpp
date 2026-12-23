/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#include "app.h"

#include "application_config.h"
#include "asset_manager.h"
#include "backlight.h"
#include "exit_card.h"
#include "help_popup.h"
#include "logger.h"
#include "linux_input.h"
#include "screenshot_service.h"
#include "screen_manager.h"
#include "base_viewmodel.h"
#include "theme.h"
#include "toast.h"
#include "tr.h"

#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>

#if USE_DESKTOP
#include "desktop_simulator_frame.h"
#endif

#if !USE_DESKTOP
#if APP_USE_DRM
#include "src/drivers/display/drm/lv_linux_drm.h"
#else
#include "src/drivers/display/fb/lv_linux_fbdev.h"
#endif
#endif

#ifndef APP_FRAMEBUFFER_DEVICE
#define APP_FRAMEBUFFER_DEVICE "/dev/fb0"
#endif

#ifndef APP_DRM_DEVICE
#define APP_DRM_DEVICE "/dev/dri/card0"
#endif

#ifndef APP_DRM_CONNECTOR_ID
#define APP_DRM_CONNECTOR_ID -1
#endif

#ifndef APP_CONFIG_FILE
#define APP_CONFIG_FILE "spurious.conf"
#endif

namespace app {
namespace {

void quit_requested_observer(lv_observer_t* observer, lv_subject_t* subject) {
    auto* running = static_cast<bool*>(lv_observer_get_user_data(observer));
    if (running && lv_subject_get_int(subject)) {
        *running = false;
    }
}

struct DarkModePersistence {
    std::string config_path;
    bool last_dark_mode;
};

std::string writable_config_path() {
#if USE_DESKTOP
    return APP_CONFIG_FILE;
#else
    if (const char* xdg_config_home = std::getenv("XDG_CONFIG_HOME")) {
        const std::filesystem::path root(xdg_config_home);
        if (!root.empty() && root.is_absolute()) {
            return (root / "spurious" / "spurious.conf").string();
        }
    }
    if (const char* home = std::getenv("HOME")) {
        const std::filesystem::path root(home);
        if (!root.empty() && root.is_absolute()) {
            return (root / ".config" / "spurious" / "spurious.conf").string();
        }
    }
    return APP_CONFIG_FILE;
#endif
}

void persist_dark_mode_observer(lv_observer_t* observer, lv_subject_t* subject) {
    auto* persistence = static_cast<DarkModePersistence*>(lv_observer_get_user_data(observer));
    if (!persistence) {
        return;
    }
    const bool dark_mode = lv_subject_get_int(subject) != 0;
    if (dark_mode == persistence->last_dark_mode) {
        return;
    }
    persistence->last_dark_mode = dark_mode;

    ApplicationConfig config;
    config.dark_mode = dark_mode;
    std::string error;
    if (save_application_config(persistence->config_path, config, error)) {
        LOG_INFO("saved config: {} (dark_mode={})",
                 persistence->config_path,
                 config.dark_mode ? "yes" : "no");
    } else {
        LOG_WARN("failed to save config {}: {}", persistence->config_path, error);
    }
}

class ShortcutController {
public:
    ShortcutController(viewmodel::BaseViewModel& view_model, AssetManager& assets)
        : view_model_(view_model),
          toast_(std::make_unique<view::widgets::Toast>(lv_layer_top(), view_model, assets)),
          help_popup_(std::make_unique<view::widgets::HelpPopup>(lv_layer_top(), view_model, assets)),
          exit_card_(std::make_unique<view::widgets::ExitCard>(lv_layer_top(), assets, [] { return std::string(_("Hold ESC for 3s to exit.")); })) {
        toast_->build();
        help_popup_->build();
        exit_card_->build();
        platform::set_global_key_listener(global_key_listener, this);
        platform::set_key_release_listener(key_release_listener, this);
        platform::set_repeat_filter(repeat_filter, this);
    }

    ~ShortcutController() {
        platform::set_repeat_filter(nullptr, nullptr);
        platform::clear_key_release_listener(key_release_listener, this);
        platform::clear_global_key_listener(global_key_listener, this);
    }

private:
    bool handle_key(uint32_t key, bool long_pressed) {
        // ESC is the card's, on every page: held 3 s it exits, and a tap is
        // escape()'s when it is let go.
        if (key == LV_KEY_ESC && long_pressed) {
            if (exit_card_->holding()) {
                view_model_.request_quit();
            }
            return true;
        }
        if (!long_pressed && key != platform::kKeyPrintScreen && exit_card_->press(key)) {
            return true;
        }

        if (key == platform::kKeyPrintScreen) {
            if (!long_pressed) {
                const auto result = platform::screenshot::capture_active_screen();
                if (result.success) {
                    LOG_INFO("screenshot saved: {}", result.path);
                    // The path in its own colour, wherever the language puts it.
                    const std::string saved = _("Saved to %s");
                    const auto at = saved.find("%s");
                    toast_->show_highlighted(saved.substr(0, at),
                                             result.path,
                                             saved.substr(at + 2),
                                             view::widgets::ToastTone::Success,
                                             5200,
                                             true);
                }
                else {
                    LOG_WARN("screenshot failed: {}", result.error);
                    toast_->show(tr::format(_("Screenshot failed: %s"), result.error.c_str()),
                                 view::widgets::ToastTone::Error,
                                 3200);
                }
            }
            return true;
        }

        // The keyboard's brightness keys, on every page, help and text being
        // typed included: the launcher stops reading them while an app runs.
        if (key == platform::kKeyBrightnessDown || key == platform::kKeyBrightnessUp) {
            if (!long_pressed) {
                std::string error;
                const int percent = platform::step_brightness(
                    platform::backlight_directory(), key == platform::kKeyBrightnessUp ? 1 : -1, error);
                if (percent >= 0) {
                    toast_->show(tr::format(_("Brightness %d%%"), percent), view::widgets::ToastTone::Default, 1200);
                }
                else {
                    LOG_WARN("brightness: {}", error);
                    toast_->show(_("Cannot change the brightness"), view::widgets::ToastTone::Error, 3200);
                }
            }
            return true;
        }

        if (key == platform::kKeyHelp) {
            if (!long_pressed) {
                toast_->hide();
                if (help_popup_->visible()) {
                    help_popup_->hide();
                }
                else {
                    help_popup_->show(view_model_.current_page());
                }
            }
            return true;
        }

        if (help_popup_->visible()) {
            return true;
        }

        return view_model_.handle_key(key, long_pressed);
    }

    // ESC tapped: out of help, back a page, or clear the query.
    void escape() {
        if (help_popup_->visible()) {
            help_popup_->hide();
        }
        else if (view_model_.current_page() == model::AppPage::Search && view_model_.reader().query().empty()) {
            exit_card_->tell(); // nowhere else to go
        }
        else {
            view_model_.escape();
        }
    }

    void handle_release(uint32_t key) {
        if (key == LV_KEY_ESC && exit_card_->release()) {
            escape();
        }
    }

    // What goes on while held: up and down, and Backspace where text is typed,
    // but for the search, where held it clears.
    bool repeats(uint32_t key) const {
        const auto page = view_model_.current_page();
        const bool typing = page == model::AppPage::Search || page == model::AppPage::Download;
        if (page == model::AppPage::Search && key == LV_KEY_BACKSPACE) {
            return false;
        }
        switch (key) {
            case LV_KEY_UP:
            case LV_KEY_DOWN:
                return true;
            case LV_KEY_BACKSPACE:
                return typing;
            case 'f':
            case 'F':
            case 'x':
            case 'X':
                return !typing;
            default:
                return false;
        }
    }

    static bool repeat_filter(uint32_t key, void* user_data) {
        const auto* controller = static_cast<const ShortcutController*>(user_data);
        return controller && controller->repeats(key);
    }

    static bool global_key_listener(uint32_t key,
                                    const char*,
                                    bool long_pressed,
                                    void* user_data) {
        auto* controller = static_cast<ShortcutController*>(user_data);
        return controller && controller->handle_key(key, long_pressed);
    }

    static void key_release_listener(uint32_t key, const char*, void* user_data) {
        auto* controller = static_cast<ShortcutController*>(user_data);
        if (controller) {
            controller->handle_release(key);
        }
    }

    viewmodel::BaseViewModel& view_model_;
    std::unique_ptr<view::widgets::Toast> toast_;
    std::unique_ptr<view::widgets::HelpPopup> help_popup_;
    std::unique_ptr<view::widgets::ExitCard> exit_card_;
};

#if !USE_DESKTOP
lv_display_t* init_device_display() {
#if APP_USE_DRM
    auto* display = lv_linux_drm_create();
    if (!display) {
        return nullptr;
    }

    if (lv_linux_drm_set_file(display, APP_DRM_DEVICE, APP_DRM_CONNECTOR_ID) != LV_RESULT_OK) {
        lv_display_delete(display);
        return nullptr;
    }

    platform::init_key_input(display);
    return display;
#else
    auto* display = lv_linux_fbdev_create();
    if (!display) {
        return nullptr;
    }

    if (lv_linux_fbdev_set_file(display, APP_FRAMEBUFFER_DEVICE) != LV_RESULT_OK) {
        lv_display_delete(display);
        return nullptr;
    }

    platform::init_key_input(display);
    return display;
#endif
}
#endif

} // namespace

int Application::run() {
    logger::Logger::init();
    logger::Logger::set_tag("spurious");

    // The screen's language: LANG as the app was started with it.
    i18n_init();
    const char* lang = std::getenv("LANG");
    i18n_set_lang(tr::from_lang_env(lang));
    LOG_INFO("language: {} (LANG={})", i18n_lang_code(i18n_lang()), lang ? lang : "");

    lv_init();

    AssetManager assets;
    for (const auto& root : assets.roots()) {
        LOG_INFO("asset root: {}", root.string());
    }

    viewmodel::BaseViewModel view_model;
    // The installed file first, then the user's over it: the user's holds
    // only what was changed on the device, and read instead of /etc it
    // would lose anything else /etc says (Errant Moving Map's 0073).
    std::string base_config_path = APP_CONFIG_FILE;
    std::string user_config_path = writable_config_path();
#if USE_DESKTOP
    // SPURIOUS_CONFIG (simulator only): this file instead of the
    // repository's, read and written, so a scripted run leaves config/ as
    // it is.
    if (const char* override_path = std::getenv("SPURIOUS_CONFIG")) {
        base_config_path = user_config_path = override_path;
    }
#endif

    ApplicationConfig config;
    std::string config_error;
    if (load_application_config(base_config_path, config, config_error)) {
        LOG_INFO("loaded config: {}", base_config_path);
    }
    else {
        LOG_WARN("failed to load config {}: {}; using defaults", base_config_path, config_error);
    }
    if (user_config_path != base_config_path) {
        std::error_code filesystem_error;
        if (std::filesystem::is_regular_file(user_config_path, filesystem_error)) {
            if (load_application_config(user_config_path, config, config_error)) {
                LOG_INFO("loaded config: {} over it", user_config_path);
            }
            else {
                LOG_WARN("failed to load config {}: {}", user_config_path, config_error);
            }
        }
    }
    view_model.set_dark_mode(config.dark_mode);
    LOG_INFO("dark_mode={}", config.dark_mode ? "yes" : "no");

#if USE_DESKTOP
    DesktopSimulatorFrame simulator_frame(assets);
    auto* display = simulator_frame.display();
#else
    auto* display = init_device_display();
#endif
    if (!display) {
        LOG_ERROR("failed to initialize display");
        return 1;
    }

    auto* standard_font = assets.load_standard_font(14);
    view::apply_lvgl_theme(display,
                           view_model.is_dark_mode(),
                           standard_font ? standard_font : LV_FONT_DEFAULT);

#if USE_DESKTOP
    simulator_frame.bind_dark_mode(view_model.dark_mode_subject());
#endif

    // Before the first screen: the dictionaries are found and the first
    // one opened (stardict.c reads its .idx and .syn whole, which for a
    // big dictionary is a moment).
    view_model.start();
    for (const auto& info : view_model.reader().dictionaries()) {
        LOG_INFO("dictionary: {}", info.ifo_path);
    }
    if (!view_model.status().empty()) {
        LOG_WARN("{}", view_model.status());
    }
    else if (view_model.reader().is_open()) {
        LOG_INFO("opened {}: {} words, {} synonyms",
                 view_model.reader().dictionary_name(),
                 view_model.reader().word_count(),
                 view_model.reader().synonym_count());
    }

    ScreenManager screen_manager(view_model, assets);
    screen_manager.start();
    ShortcutController shortcuts(view_model, assets);

    DarkModePersistence dark_mode_persistence{user_config_path, view_model.is_dark_mode()};
    auto* dark_mode_observer = lv_subject_add_observer(view_model.dark_mode_subject(),
                                                        persist_dark_mode_observer,
                                                        &dark_mode_persistence);

    bool running = true;
    auto* quit_observer = lv_subject_add_observer(view_model.quit_requested_subject(),
                                                  quit_requested_observer,
                                                  &running);

    LOG_INFO("LVGL app started at {}x{}", lv_display_get_horizontal_resolution(display),
             lv_display_get_vertical_resolution(display));
    uint32_t last_tick = lv_tick_get();
    while (running
#if USE_DESKTOP
           && simulator_frame.process_events()
#endif
    ) {
        lv_timer_handler();
        if (lv_tick_elaps(last_tick) >= 250) {
            last_tick = lv_tick_get();
            view_model.tick(); // a download's progress, and its end
        }
        lv_delay_ms(5);
    }

    if (quit_observer) {
        lv_observer_remove(quit_observer);
    }
    if (dark_mode_observer) {
        lv_observer_remove(dark_mode_observer);
    }

    return 0;
}

} // namespace app
