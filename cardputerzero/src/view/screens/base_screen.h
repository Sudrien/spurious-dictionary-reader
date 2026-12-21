/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include "base_viewmodel.h"
#include "theme.h"
#include "titlebar.h"
#include "lvgl.h"

#include <memory>
#include <string>

namespace app {
class AssetManager;
}

namespace screen {

// The title bar (the dictionary's name, the clock, the battery), the
// page between, and a line at the bottom saying which keys do what. The
// template's nav bar of icon buttons is gone: every key on this keyboard
// is someone's letter.
class BaseScreen {
public:
    static constexpr int kHintHeight = 18;
    static constexpr int kContentHeight = view::kScreenHeight - view::kTitleBarHeight - kHintHeight;

    BaseScreen(viewmodel::BaseViewModel& view_model, app::AssetManager& assets);
    virtual ~BaseScreen();

    BaseScreen(const BaseScreen&) = delete;
    BaseScreen& operator=(const BaseScreen&) = delete;

    void init();
    lv_obj_t* root() const;

protected:
    virtual void build_content(lv_obj_t* content) = 0;
    // Redraw from the view model: on init, and on every revision.
    virtual void refresh() {
    }
    void set_hint(const char* text);
    // One line high at its font, so LV_LABEL_LONG_DOT ends a long title
    // with "..." rather than wrapping it ("wiktionary_en-simple_all_...").
    static void one_line(lv_obj_t* label);
    // A word or a name, in any script. True if it goes right to left.
    static bool set_name(lv_obj_t* label, const std::string& text);

    viewmodel::BaseViewModel& view_model();
    app::AssetManager& assets();
    const lv_font_t* font(uint32_t size, bool bold = false);

private:
    static void revision_cb(lv_observer_t* observer, lv_subject_t* subject);

    viewmodel::BaseViewModel& view_model_;
    app::AssetManager& assets_;
    lv_obj_t* root_{nullptr};
    lv_obj_t* content_{nullptr};
    lv_obj_t* hint_{nullptr};
    std::unique_ptr<view::widgets::TitleBar> title_bar_;
};

} // namespace screen
