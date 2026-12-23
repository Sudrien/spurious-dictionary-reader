/*
 * SPDX-License-Identifier: MIT
 */

#include "dictionaries_screen.h"

#include "theme.h"
#include "tr.h"

namespace screen {
namespace {

constexpr int kHeadingHeight = 24;
constexpr int kRowHeight = 18;
constexpr int kPad = 6;

} // namespace

DictionariesScreen::DictionariesScreen(viewmodel::BaseViewModel& view_model, app::AssetManager& assets)
    : BaseScreen(view_model, assets) {
    init();
}

void DictionariesScreen::build_content(lv_obj_t* content) {
    heading_ = lv_label_create(content);
    lv_obj_set_style_text_font(heading_, font(14, true), 0);
    lv_obj_align(heading_, LV_ALIGN_TOP_LEFT, kPad, 4);

    for (std::size_t i = 0; i < rows_.size(); ++i) {
        auto& row = rows_[i];
        row.box = lv_obj_create(content);
        lv_obj_remove_style_all(row.box);
        lv_obj_set_size(row.box, view::kScreenWidth - 2 * kPad + 4, kRowHeight);
        lv_obj_align(row.box, LV_ALIGN_TOP_LEFT, kPad - 2, kHeadingHeight + static_cast<int>(i) * kRowHeight);
        lv_obj_set_style_radius(row.box, 3, 0);
        lv_obj_clear_flag(row.box, LV_OBJ_FLAG_SCROLLABLE);

        row.name = lv_label_create(row.box);
        lv_label_set_long_mode(row.name, LV_LABEL_LONG_DOT);
        lv_obj_set_width(row.name, 230);
        lv_obj_set_style_text_align(row.name, LV_TEXT_ALIGN_LEFT, 0);
        lv_obj_set_style_text_font(row.name, font(14), 0);
        one_line(row.name);
        lv_obj_align(row.name, LV_ALIGN_LEFT_MID, 2, 0);

        row.note = lv_label_create(row.box);
        lv_obj_set_style_text_font(row.note, font(10, true), 0);
        lv_obj_align(row.note, LV_ALIGN_RIGHT_MID, -2, 0);
    }

    message_ = lv_label_create(content);
    lv_label_set_long_mode(message_, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(message_, view::kScreenWidth - 2 * kPad);
    lv_obj_set_style_text_font(message_, font(12), 0);
    lv_obj_set_style_bg_opa(message_, LV_OPA_COVER, 0);
    lv_obj_align(message_, LV_ALIGN_BOTTOM_LEFT, kPad, -2);

    count_ = lv_label_create(content);
    lv_obj_set_style_text_font(count_, font(10), 0);
    lv_obj_align(count_, LV_ALIGN_TOP_RIGHT, -kPad, 7);

    set_hint(_("F X pick   ENTER open   D download   R rescan   T theme"));
}

void DictionariesScreen::refresh() {
    auto& vm = view_model();
    const auto& reader = vm.reader();
    const auto colors = view::palette(vm.is_dark_mode());
    const auto& found = reader.dictionaries();

    lv_label_set_text_fmt(heading_, _("Dictionaries (%u)"), static_cast<unsigned>(found.size()));
    lv_obj_set_style_text_color(heading_, colors.text, 0);

    const std::size_t cursor = vm.dictionary_cursor();
    if (cursor < top_) {
        top_ = cursor;
    }
    if (cursor >= top_ + rows_.size()) {
        top_ = cursor - rows_.size() + 1;
    }

    for (std::size_t i = 0; i < rows_.size(); ++i) {
        auto& row = rows_[i];
        const std::size_t index = top_ + i;
        if (index >= found.size()) {
            lv_obj_add_flag(row.box, LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        lv_obj_remove_flag(row.box, LV_OBJ_FLAG_HIDDEN);
        set_name(row.name, found[index].label);
        lv_label_set_text(row.note, index == reader.open_index() ? _("OPEN") : "");
        lv_obj_set_style_bg_color(row.box, colors.primary, 0);
        lv_obj_set_style_bg_opa(row.box, index == cursor ? LV_OPA_30 : LV_OPA_TRANSP, 0);
        lv_obj_set_style_text_color(row.name, colors.text, 0);
        lv_obj_set_style_text_color(row.note, colors.primary, 0);
    }

    // The open one's size beside the heading; a dictionary that would not
    // open says why at the bottom, over the list.
    if (reader.is_open() && found[reader.open_index()].zim) {
        lv_label_set_text_fmt(count_, _("%u entries"), static_cast<unsigned>(reader.word_count()));
    }
    else if (reader.is_open()) {
        lv_label_set_text_fmt(count_,
                              _("%u words, %u synonyms"),
                              static_cast<unsigned>(reader.word_count()),
                              static_cast<unsigned>(reader.synonym_count()));
    }
    else {
        lv_label_set_text(count_, "");
    }
    lv_obj_set_style_text_color(count_, colors.text_disabled, 0);

    // A download running shows here too, so it is not forgotten.
    const auto dl = vm.download_state();
    if (dl.phase == net::Downloader::Phase::Downloading && dl.total) {
        lv_label_set_text_fmt(
            count_, LV_SYMBOL_DOWNLOAD " %u%%", static_cast<unsigned>(dl.done * 100 / dl.total));
    }
    lv_label_set_text(message_, vm.status().c_str());
    lv_obj_set_style_text_color(message_, colors.error, 0);
    lv_obj_set_style_bg_color(message_, colors.surface, 0);
    if (vm.status().empty()) {
        lv_obj_add_flag(message_, LV_OBJ_FLAG_HIDDEN);
    }
    else {
        lv_obj_remove_flag(message_, LV_OBJ_FLAG_HIDDEN);
    }
}

} // namespace screen
