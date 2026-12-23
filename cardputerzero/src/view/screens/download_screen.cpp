/*
 * SPDX-License-Identifier: MIT
 */

#include "download_screen.h"

#include "theme.h"
#include "tr.h"

#include <string>

namespace screen {
namespace {

constexpr int kFilterHeight = 24;
constexpr int kRowHeight = 18;
constexpr int kPad = 6;

std::string stem(const std::string& file) {
    return file.size() > 4 && file.compare(file.size() - 4, 4, ".zim") == 0 ? file.substr(0, file.size() - 4)
                                                                            : file;
}

} // namespace

DownloadScreen::DownloadScreen(viewmodel::BaseViewModel& view_model, app::AssetManager& assets)
    : BaseScreen(view_model, assets) {
    init();
}

void DownloadScreen::build_content(lv_obj_t* content) {
    filter_ = lv_label_create(content);
    lv_label_set_long_mode(filter_, LV_LABEL_LONG_CLIP);
    lv_obj_set_width(filter_, 200);
    lv_obj_set_style_text_font(filter_, font(16, true), 0);
    lv_obj_align(filter_, LV_ALIGN_TOP_LEFT, kPad, 3);

    tag_ = lv_label_create(content);
    lv_obj_set_style_text_font(tag_, font(10, true), 0);
    lv_obj_set_style_radius(tag_, 3, 0);
    lv_obj_set_style_pad_hor(tag_, 5, 0);
    lv_obj_set_style_pad_ver(tag_, 2, 0);
    lv_obj_set_style_bg_opa(tag_, LV_OPA_20, 0);
    lv_obj_align(tag_, LV_ALIGN_TOP_RIGHT, -kPad, 5);

    for (std::size_t i = 0; i < rows_.size(); ++i) {
        auto& row = rows_[i];
        row.box = lv_obj_create(content);
        lv_obj_remove_style_all(row.box);
        lv_obj_set_size(row.box, view::kScreenWidth - 2 * kPad + 4, kRowHeight);
        lv_obj_align(row.box, LV_ALIGN_TOP_LEFT, kPad - 2, kFilterHeight + static_cast<int>(i) * kRowHeight);
        lv_obj_set_style_radius(row.box, 3, 0);
        lv_obj_clear_flag(row.box, LV_OBJ_FLAG_SCROLLABLE);

        row.name = lv_label_create(row.box);
        lv_label_set_long_mode(row.name, LV_LABEL_LONG_DOT);
        lv_obj_set_width(row.name, 240);
        lv_obj_set_style_text_font(row.name, font(12), 0);
        one_line(row.name);
        lv_obj_align(row.name, LV_ALIGN_LEFT_MID, 2, 0);

        row.size = lv_label_create(row.box);
        lv_obj_set_style_text_font(row.size, font(10), 0);
        lv_obj_align(row.size, LV_ALIGN_RIGHT_MID, -2, 0);
    }

    message_ = lv_label_create(content);
    lv_label_set_long_mode(message_, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(message_, view::kScreenWidth - 2 * kPad);
    lv_obj_set_style_text_font(message_, font(12), 0);
    lv_obj_align(message_, LV_ALIGN_TOP_LEFT, kPad, kFilterHeight + 4);

    status_ = lv_label_create(content);
    lv_label_set_long_mode(status_, LV_LABEL_LONG_DOT);
    lv_obj_set_width(status_, view::kScreenWidth - 2 * kPad);
    lv_obj_set_style_text_font(status_, font(10), 0);
    one_line(status_);
    lv_obj_align(status_, LV_ALIGN_BOTTOM_LEFT, kPad, -2);

    set_hint(_("TAB wikipedia/wiktionary   ENTER get   DEL stop   ESC"));
}

void DownloadScreen::refresh() {
    auto& vm = view_model();
    const auto colors = view::palette(vm.is_dark_mode());
    const auto& list = vm.download_list();
    const auto state = vm.download_state();
    using Phase = net::Downloader::Phase;

    lv_label_set_text_fmt(filter_, "%s_", vm.download_filter().c_str());
    lv_obj_set_style_text_color(filter_, colors.text, 0);
    lv_label_set_text(tag_, vm.download_wikipedia() ? _("WIKIPEDIA") : _("WIKTIONARY"));
    lv_obj_set_style_bg_color(tag_, colors.info, 0);
    lv_obj_set_style_text_color(tag_, colors.info, 0);

    std::string message;
    if (state.phase == Phase::Catalog) {
        message = _("Asking Kiwix's library what there is...");
    }
    else if (vm.download_catalog_empty() && state.phase == Phase::Failed) {
        message = tr::format(_("%s. ENTER tries again."), state.message.c_str());
    }
    else if (list.empty()) {
        message = vm.download_filter().empty() ? _("Nothing here.") : _("Nothing matches that.");
    }
    lv_label_set_text(message_, message.c_str());
    lv_obj_set_style_text_color(message_, colors.text_disabled, 0);
    if (message.empty()) {
        lv_obj_add_flag(message_, LV_OBJ_FLAG_HIDDEN);
    }
    else {
        lv_obj_remove_flag(message_, LV_OBJ_FLAG_HIDDEN);
    }

    const std::size_t cursor = vm.download_cursor();
    if (cursor < top_) {
        top_ = cursor;
    }
    if (cursor >= top_ + rows_.size()) {
        top_ = cursor - rows_.size() + 1;
    }
    if (top_ >= list.size()) {
        top_ = 0;
    }
    for (std::size_t i = 0; i < rows_.size(); ++i) {
        auto& row = rows_[i];
        const std::size_t index = top_ + i;
        if (!message.empty() || index >= list.size()) {
            lv_obj_add_flag(row.box, LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        lv_obj_remove_flag(row.box, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(row.name, stem(list[index].file()).c_str());
        lv_label_set_text(row.size, list[index].size ? net::human_size(list[index].size).c_str() : "");
        lv_obj_set_style_bg_color(row.box, colors.primary, 0);
        lv_obj_set_style_bg_opa(row.box, index == cursor ? LV_OPA_30 : LV_OPA_TRANSP, 0);
        lv_obj_set_style_text_color(row.name, colors.text, 0);
        lv_obj_set_style_text_color(row.size, colors.text_disabled, 0);
    }

    // The download, whichever page started it.
    std::string line;
    lv_color_t tone = colors.text_disabled;
    switch (state.phase) {
    case Phase::Downloading: {
        const unsigned pct = state.total ? static_cast<unsigned>(state.done * 100 / state.total) : 0;
        line = LV_SYMBOL_DOWNLOAD " " + tr::format(_("%u%% of %s, %s/s  %s"),
                                                   pct,
                                                   net::human_size(state.total).c_str(),
                                                   net::human_size(static_cast<uint64_t>(state.rate)).c_str(),
                                                   state.file.c_str());
        tone = colors.primary;
        break;
    }
    case Phase::Done:
        line = LV_SYMBOL_OK " " + tr::format(_("%s: in the dictionaries"), state.message.c_str());
        tone = colors.success;
        break;
    case Phase::Failed:
        if (!vm.download_catalog_empty()) {
            line = state.message;
            tone = colors.error;
        }
        break;
    default:
        if (!list.empty()) {
            const auto count = static_cast<int>(list.size());
            line = tr::format(
                _p("%d files, into %s", count), count, net::Downloader::default_dir().c_str());
        }
        break;
    }
    lv_label_set_text(status_, line.c_str());
    lv_obj_set_style_text_color(status_, tone, 0);
}

} // namespace screen
