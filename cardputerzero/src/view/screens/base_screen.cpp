/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#include "base_screen.h"

#include "asset_manager.h"
#include "bindings.h"
#include "rtl.h"
#include "theme.h"

namespace screen {

BaseScreen::BaseScreen(viewmodel::BaseViewModel& view_model, app::AssetManager& assets)
    : view_model_(view_model), assets_(assets) {}

BaseScreen::~BaseScreen() {
    title_bar_.reset();

    if (root_ && lv_obj_is_valid(root_)) {
        lv_obj_delete(root_);
    }
}

void BaseScreen::init() {
    if (root_) {
        return;
    }

    root_ = lv_obj_create(nullptr);
    lv_obj_remove_style_all(root_);
    lv_obj_clear_flag(root_, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_set_size(root_, view::kScreenWidth, view::kScreenHeight);
    reactive::bind_theme(root_, view_model_.dark_mode_subject(), reactive::ThemeRole::Screen);

    title_bar_ = std::make_unique<view::widgets::TitleBar>(root_, view_model_, assets_);
    title_bar_->build();

    content_ = lv_obj_create(root_);
    lv_obj_remove_style_all(content_);
    lv_obj_set_size(content_, LV_PCT(100), kContentHeight);
    lv_obj_align(content_, LV_ALIGN_TOP_MID, 0, view::kTitleBarHeight);
    lv_obj_clear_flag(content_, LV_OBJ_FLAG_SCROLLABLE);
    reactive::bind_theme(content_, view_model_.dark_mode_subject(), reactive::ThemeRole::Surface);

    auto* hint_bar = lv_obj_create(root_);
    lv_obj_remove_style_all(hint_bar);
    lv_obj_set_size(hint_bar, LV_PCT(100), kHintHeight);
    lv_obj_align(hint_bar, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_clear_flag(hint_bar, LV_OBJ_FLAG_SCROLLABLE);
    reactive::bind_theme(hint_bar, view_model_.dark_mode_subject(), reactive::ThemeRole::Bar);

    hint_ = lv_label_create(hint_bar);
    lv_label_set_long_mode(hint_, LV_LABEL_LONG_CLIP);
    lv_obj_set_width(hint_, view::kScreenWidth - 12);
    lv_obj_set_style_text_font(hint_, font(10), 0);
    lv_obj_align(hint_, LV_ALIGN_LEFT_MID, 6, 0);
    lv_label_set_text(hint_, "");
    reactive::bind_theme(hint_, view_model_.dark_mode_subject(), reactive::ThemeRole::Text);
    lv_obj_set_style_text_opa(hint_, LV_OPA_70, 0);

    build_content(content_);
    lv_subject_add_observer_obj(view_model_.revision_subject(), revision_cb, root_, this);
    lv_subject_add_observer_obj(view_model_.dark_mode_subject(), revision_cb, root_, this);
}

void BaseScreen::revision_cb(lv_observer_t* observer, lv_subject_t*) {
    auto* screen = static_cast<BaseScreen*>(lv_observer_get_user_data(observer));
    if (screen) {
        screen->refresh();
    }
}

void BaseScreen::set_hint(const char* text) {
    if (hint_) {
        lv_label_set_text(hint_, text);
    }
}

void BaseScreen::one_line(lv_obj_t* label) {
    lv_obj_set_height(label, lv_font_get_line_height(lv_obj_get_style_text_font(label, LV_PART_MAIN)));
}

bool BaseScreen::set_name(lv_obj_t* label, const std::string& text) {
    const bool right = ui::right_to_left(text);
    lv_obj_set_style_base_dir(label, right ? LV_BASE_DIR_RTL : LV_BASE_DIR_LTR, 0);
    lv_label_set_text(label, ui::for_screen(text, right).c_str());
    return right;
}

lv_obj_t* BaseScreen::root() const {
    return root_;
}

viewmodel::BaseViewModel& BaseScreen::view_model() {
    return view_model_;
}

app::AssetManager& BaseScreen::assets() {
    return assets_;
}

const lv_font_t* BaseScreen::font(uint32_t size, bool bold) {
    const lv_font_t* loaded = assets_.load_standard_font(
        size, bold ? app::StandardFontWeight::Bold : app::StandardFontWeight::Regular);
    if (loaded) {
        return loaded;
    }
    switch (size) {
    case 10:
        return &lv_font_montserrat_10;
    case 12:
        return &lv_font_montserrat_12;
    case 16:
        return &lv_font_montserrat_16;
    default:
        return &lv_font_montserrat_14;
    }
}

} // namespace screen
