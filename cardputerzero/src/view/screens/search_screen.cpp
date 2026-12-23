/*
 * SPDX-License-Identifier: MIT
 */

#include "search_screen.h"

#include "theme.h"
#include "tr.h"

#include <string>

namespace screen {
namespace {

constexpr int kQueryHeight = 24;
constexpr int kRowHeight = 18;
constexpr int kPad = 6;

} // namespace

SearchScreen::SearchScreen(viewmodel::BaseViewModel& view_model, app::AssetManager& assets)
    : BaseScreen(view_model, assets) {
    init();
}

void SearchScreen::build_content(lv_obj_t* content) {
    query_ = lv_label_create(content);
    lv_label_set_long_mode(query_, LV_LABEL_LONG_CLIP);
    lv_obj_set_width(query_, 210);
    lv_obj_set_style_text_font(query_, font(16, true), 0);
    lv_obj_align(query_, LV_ALIGN_TOP_LEFT, kPad, 3);

    mode_ = lv_label_create(content);
    lv_obj_set_style_text_font(mode_, font(10, true), 0);
    lv_obj_set_style_radius(mode_, 3, 0);
    lv_obj_set_style_pad_hor(mode_, 5, 0);
    lv_obj_set_style_pad_ver(mode_, 2, 0);
    lv_obj_set_style_bg_opa(mode_, LV_OPA_20, 0);
    lv_obj_align(mode_, LV_ALIGN_TOP_RIGHT, -kPad, 5);

    for (std::size_t i = 0; i < rows_.size(); ++i) {
        auto& row = rows_[i];
        row.box = lv_obj_create(content);
        lv_obj_remove_style_all(row.box);
        lv_obj_set_size(row.box, view::kScreenWidth - 2 * kPad + 4, kRowHeight);
        lv_obj_align(row.box, LV_ALIGN_TOP_LEFT, kPad - 2, kQueryHeight + static_cast<int>(i) * kRowHeight);
        lv_obj_set_style_radius(row.box, 3, 0);
        lv_obj_clear_flag(row.box, LV_OBJ_FLAG_SCROLLABLE);

        row.word = lv_label_create(row.box);
        lv_label_set_long_mode(row.word, LV_LABEL_LONG_DOT);
        lv_obj_set_width(row.word, 170);
        lv_obj_set_style_text_font(row.word, font(14), 0);
        one_line(row.word);
        lv_obj_align(row.word, LV_ALIGN_LEFT_MID, 2, 0);

        row.note = lv_label_create(row.box);
        lv_label_set_long_mode(row.note, LV_LABEL_LONG_DOT);
        lv_obj_set_width(row.note, 128);
        lv_obj_set_style_text_font(row.note, font(12), 0);
        one_line(row.note);
        lv_obj_set_style_text_align(row.note, LV_TEXT_ALIGN_RIGHT, 0);
        lv_obj_align(row.note, LV_ALIGN_RIGHT_MID, -2, 0);
    }

    message_ = lv_label_create(content);
    lv_label_set_long_mode(message_, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(message_, view::kScreenWidth - 2 * kPad);
    lv_obj_set_style_text_font(message_, font(12), 0);
    lv_obj_align(message_, LV_ALIGN_TOP_LEFT, kPad, kQueryHeight + 4);

    set_hint("");
}

void SearchScreen::refresh() {
    auto& vm = view_model();
    const auto& reader = vm.reader();
    const auto colors = view::palette(vm.is_dark_mode());

    lv_label_set_text_fmt(query_, "%s_", reader.query().c_str());
    lv_obj_set_style_text_color(query_, colors.text, 0);

    // A ZIM has no sounds-like search (yet): its hint says so.
    const char* hint = reader.is_open() && !reader.can_sound_like()
                           ? _("%s pick   ENTER read   HOME dictionaries")
                           : _("TAB sounds like   %s pick   ENTER read   HOME dictionaries");
    set_hint(tr::format(hint, LV_SYMBOL_UP LV_SYMBOL_DOWN).c_str());

    const bool sounds = reader.sounds_like();
    lv_label_set_text(mode_, sounds ? _("SOUNDS LIKE") : _("SPELLED"));
    const auto tag = sounds ? colors.info : colors.primary;
    lv_obj_set_style_bg_color(mode_, tag, 0);
    lv_obj_set_style_text_color(mode_, tag, 0);

    const uint32_t count = reader.result_count();
    const uint32_t selected = reader.selected();
    const auto shown = static_cast<uint32_t>(rows_.size());
    if (selected < top_) {
        top_ = selected;
    }
    if (selected >= top_ + shown) {
        top_ = selected - shown + 1;
    }
    if (top_ >= count) {
        top_ = 0;
    }

    std::string message;
    if (!reader.is_open()) {
        message = vm.status().empty() ? _("No dictionary is open.") : vm.status();
    }
    else if (count == 0) {
        message = !sounds                  ? _("Nothing from here on.")
                  : reader.query().empty() ? _("Type a word to hear it.")
                                           : _("Nothing sounds like that.");
    }
    lv_label_set_text(message_, message.c_str());
    lv_obj_set_style_text_color(message_, colors.text_disabled, 0);
    if (message.empty()) {
        lv_obj_add_flag(message_, LV_OBJ_FLAG_HIDDEN);
    }
    else {
        lv_obj_remove_flag(message_, LV_OBJ_FLAG_HIDDEN);
    }

    for (uint32_t i = 0; i < shown; ++i) {
        auto& row = rows_[i];
        const uint32_t index = top_ + i;
        if (!message.empty() || index >= count) {
            lv_obj_add_flag(row.box, LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        lv_obj_remove_flag(row.box, LV_OBJ_FLAG_HIDDEN);

        // A word from right to left has its row the other way round.
        const bool right = set_name(row.word, reader.result_word(index));
        lv_obj_align(row.word, right ? LV_ALIGN_RIGHT_MID : LV_ALIGN_LEFT_MID, right ? -2 : 2, 0);
        lv_obj_align(row.note, right ? LV_ALIGN_LEFT_MID : LV_ALIGN_RIGHT_MID, right ? 2 : -2, 0);
        lv_obj_set_style_text_align(row.note, right ? LV_TEXT_ALIGN_LEFT : LV_TEXT_ALIGN_RIGHT, 0);
        if (reader.result_is_synonym(index)) {
            set_name(row.note, (right ? LV_SYMBOL_LEFT " " : LV_SYMBOL_RIGHT " ") + reader.result_headword(index));
        }
        else {
            lv_label_set_text(row.note, "");
        }

        const bool is_selected = index == selected;
        lv_obj_set_style_bg_color(row.box, colors.primary, 0);
        lv_obj_set_style_bg_opa(row.box, is_selected ? LV_OPA_30 : LV_OPA_TRANSP, 0);
        const bool matches = reader.result_matches(index);
        lv_obj_set_style_text_color(row.word, matches ? colors.text : colors.text_disabled, 0);
        lv_obj_set_style_text_color(row.note, colors.text_disabled, 0);
    }
}

} // namespace screen
