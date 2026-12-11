/*
 * SPDX-License-Identifier: MIT
 */

#include "definition_screen.h"

#include "theme.h"

namespace screen {
namespace {

constexpr int kWordHeight = 22;
constexpr int kPad = 6;

} // namespace

DefinitionScreen::DefinitionScreen(viewmodel::BaseViewModel& view_model, app::AssetManager& assets)
    : BaseScreen(view_model, assets) {
    init();
}

void DefinitionScreen::build_content(lv_obj_t* content) {
    word_ = lv_label_create(content);
    lv_label_set_long_mode(word_, LV_LABEL_LONG_DOT);
    lv_obj_set_width(word_, view::kScreenWidth - 2 * kPad);
    lv_obj_set_style_text_font(word_, font(16, true), 0);
    lv_obj_align(word_, LV_ALIGN_TOP_LEFT, kPad, 3);

    body_ = lv_obj_create(content);
    lv_obj_remove_style_all(body_);
    lv_obj_set_size(body_, view::kScreenWidth, kContentHeight - kWordHeight);
    lv_obj_align(body_, LV_ALIGN_TOP_LEFT, 0, kWordHeight);
    lv_obj_set_style_pad_hor(body_, kPad, 0);
    lv_obj_set_style_pad_bottom(body_, 4, 0);
    lv_obj_set_scroll_dir(body_, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(body_, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_width(body_, 3, LV_PART_SCROLLBAR);

    text_ = lv_label_create(body_);
    lv_label_set_long_mode(text_, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(text_, LV_PCT(100));
    const auto* body_font = font(12);
    lv_obj_set_style_text_font(text_, body_font, 0);
    line_height_ = lv_font_get_line_height(body_font) + 1;
    lv_obj_set_style_text_line_space(text_, 1, 0);

    set_hint(LV_SYMBOL_UP LV_SYMBOL_DOWN " scroll   " LV_SYMBOL_LEFT LV_SYMBOL_RIGHT " page   ESC back");
    lv_subject_add_observer_obj(view_model().scroll_subject(), scroll_cb, body_, this);
}

void DefinitionScreen::refresh() {
    const auto& reader = view_model().reader();
    const auto colors = view::palette(view_model().is_dark_mode());
    const auto& word = reader.definition_word();
    if (std::string(lv_label_get_text(word_)) != word) {
        lv_label_set_text(word_, word.c_str());
        lv_label_set_text(text_, reader.definition().c_str());
        lv_obj_scroll_to_y(body_, 0, LV_ANIM_OFF);
    }
    lv_obj_set_style_text_color(word_, colors.primary, 0);
    lv_obj_set_style_text_color(text_, colors.text, 0);
    lv_obj_set_style_bg_color(body_, colors.text_disabled, LV_PART_SCROLLBAR);
}

void DefinitionScreen::scroll_cb(lv_observer_t* observer, lv_subject_t*) {
    auto* screen = static_cast<DefinitionScreen*>(lv_observer_get_user_data(observer));
    if (screen) {
        screen->apply_scroll();
    }
}

void DefinitionScreen::apply_scroll() {
    const int lines = view_model().take_scroll();
    const int pages = lines / viewmodel::BaseViewModel::kPageLines;
    const int rest = lines % viewmodel::BaseViewModel::kPageLines;
    const int page = lv_obj_get_content_height(body_) - line_height_;
    const int dy = pages * page + rest * line_height_;
    if (dy != 0) {
        // scroll_by moves the content: a positive dy shows what is above.
        lv_obj_scroll_by_bounded(body_, 0, -dy, LV_ANIM_OFF);
    }
}

} // namespace screen
