/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#include "base_viewmodel.h"
#include "tr.h"

#include "lvgl.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <utility>

namespace viewmodel {
namespace {

int page_to_int(model::AppPage page) {
    return static_cast<int>(page);
}

// One character back from the end of a UTF-8 string.
void pop_utf8(std::string& text) {
    if (text.empty()) {
        return;
    }
    auto end = text.size() - 1;
    while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0U) == 0x80U) {
        --end;
    }
    text.erase(end);
}

constexpr std::size_t kMaxQuery = 48;
constexpr std::size_t kMaxFilter = 32;

std::string lower(std::string s) {
    for (auto& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

// The language LANG names ("en_GB.UTF-8": "en"), as Kiwix's file names
// spell it ("wiktionary_en_all_nopic"), so its files sort first.
std::string lang_code() {
    const char* lang = std::getenv("LANG");
    std::string code = lang ? lang : "";
    const auto cut = code.find_first_of("_.@");
    code = lower(code.substr(0, cut));
    return code.empty() || code == "c" || code == "posix" ? "en" : code;
}

// F X Z C are the arrows without Fn -- up, down, left, right -- on the
// pages where nothing is typed, as Errant Moving Map has them on the
// CardputerZero (its 4cc5fa9). Fn's arrows work everywhere.
uint32_t letter_arrow(uint32_t key) {
    switch (key) {
    case 'f':
    case 'F':
        return LV_KEY_UP;
    case 'x':
    case 'X':
        return LV_KEY_DOWN;
    case 'z':
    case 'Z':
        return LV_KEY_LEFT;
    case 'c':
    case 'C':
        return LV_KEY_RIGHT;
    default:
        return key;
    }
}

} // namespace

std::string key_text(uint32_t key) {
    if (key < 0x20U || key == 0x7FU) {
        return {}; // LV_KEY_UP, _ENTER, _BACKSPACE, _ESC, _DEL ...
    }
    if (key < 0x80U) {
        return std::string(1, static_cast<char>(key));
    }
    std::string text;
    for (int i = 0; i < 4 && (key & 0xFFU) != 0; ++i, key >>= 8) {
        text.push_back(static_cast<char>(key & 0xFFU));
    }
    const auto lead = static_cast<unsigned char>(text[0]);
    if (lead < 0xC2U || lead > 0xF4U) {
        return {}; // not UTF-8 text: one of the platform's own key codes
    }
    return text;
}

BaseViewModel::BaseViewModel()
    : title_subject_(model_.app_title()), dark_mode_subject_(model_.dark_mode()),
      current_page_subject_(page_to_int(model_.current_page())), revision_subject_(0), scroll_subject_(0),
      quit_requested_subject_(false) {
}

BaseViewModel::~BaseViewModel() = default;

lv_subject_t* BaseViewModel::title_subject() {
    return title_subject_.native();
}

lv_subject_t* BaseViewModel::dark_mode_subject() {
    return dark_mode_subject_.native();
}

lv_subject_t* BaseViewModel::current_page_subject() {
    return current_page_subject_.native();
}

lv_subject_t* BaseViewModel::revision_subject() {
    return revision_subject_.native();
}

lv_subject_t* BaseViewModel::scroll_subject() {
    return scroll_subject_.native();
}

lv_subject_t* BaseViewModel::quit_requested_subject() {
    return quit_requested_subject_.native();
}

int BaseViewModel::take_scroll() {
    return std::exchange(pending_scroll_, 0);
}

bool BaseViewModel::is_dark_mode() const {
    return model_.dark_mode();
}

void BaseViewModel::set_dark_mode(bool enabled) {
    model_.set_dark_mode(enabled);
    publish_all();
}

void BaseViewModel::toggle_dark_mode() {
    model_.toggle_dark_mode();
    publish_all();
}

model::AppPage BaseViewModel::current_page() const {
    return model_.current_page();
}

const model::ReaderModel& BaseViewModel::reader() const {
    return model_.reader();
}

const std::string& BaseViewModel::status() const {
    return status_;
}

std::size_t BaseViewModel::dictionary_cursor() const {
    return dictionary_cursor_;
}

void BaseViewModel::start(const std::string& preferred) {
    auto& reader = model_.reader();
    reader.discover(model::ReaderModel::default_roots());
    const auto& found = reader.dictionaries();
    status_.clear();
    if (found.empty()) {
        status_ = _("No dictionaries found. HOME, then D, downloads one from Kiwix; or put a "
                    ".zim or StarDict files in ~/dict.");
        publish_all();
        changed();
        return;
    }

    std::size_t first = 0;
    for (std::size_t i = 0; i < found.size(); ++i) {
        if (found[i].ifo_path == preferred) {
            first = i;
        }
    }
    choose_dictionary(first);
}

void BaseViewModel::rescan() {
    auto& reader = model_.reader();
    reader.discover(model::ReaderModel::default_roots());
    if (!reader.dictionaries().empty() && !reader.is_open()) {
        status_.clear(); // "no dictionaries found" no longer
    }
    dictionary_cursor_ = std::min(reader.open_index(), reader.dictionaries().size());
    if (dictionary_cursor_ >= reader.dictionaries().size()) {
        dictionary_cursor_ = 0;
    }
    publish_all();
    changed();
}

void BaseViewModel::choose_dictionary(std::size_t index) {
    auto& reader = model_.reader();
    std::string error;
    if (reader.open(index, error)) {
        status_.clear();
        dictionary_cursor_ = index;
        set_page(model::AppPage::Search);
    }
    else {
        const auto& found = reader.dictionaries();
        status_ = tr::format(_("%s would not open: %s"),
                             index < found.size() ? found[index].label.c_str() : "?",
                             error.c_str());
    }
    publish_all();
    changed();
}

void BaseViewModel::show_search_page() {
    set_page(model::AppPage::Search);
}

void BaseViewModel::show_dictionaries_page() {
    const auto& reader = model_.reader();
    dictionary_cursor_ = reader.open_index() < reader.dictionaries().size() ? reader.open_index() : 0;
    set_page(model::AppPage::Dictionaries);
    changed();
}

void BaseViewModel::open_selected() {
    auto& reader = model_.reader();
    if (!reader.is_open() || reader.result_count() == 0) {
        return;
    }
    reader.define_selected();
    pending_scroll_ = 0;
    set_page(model::AppPage::Definition);
    changed();
}

void BaseViewModel::toggle_sounds_like() {
    auto& reader = model_.reader();
    if (!reader.is_open()) {
        return;
    }
    reader.set_sounds_like(!reader.sounds_like());
    changed();
}

void BaseViewModel::request_quit() {
    quit_requested_subject_.set(true);
}

void BaseViewModel::escape() {
    switch (model_.current_page()) {
    case model::AppPage::Definition:
    case model::AppPage::Dictionaries:
        set_page(model::AppPage::Search);
        changed();
        return;
    case model::AppPage::Download:
        show_dictionaries_page();
        return;
    case model::AppPage::Search:
        if (!model_.reader().query().empty()) {
            model_.reader().set_query({});
            changed();
        }
        return;
    }
}

bool BaseViewModel::handle_key(uint32_t key, bool long_pressed) {
    switch (model_.current_page()) {
    case model::AppPage::Search:
        return search_key(key, long_pressed);
    case model::AppPage::Definition:
        return definition_key(key, long_pressed);
    case model::AppPage::Dictionaries:
        return dictionaries_key(key, long_pressed);
    case model::AppPage::Download:
        return download_key(key, long_pressed);
    }
    return false;
}

bool BaseViewModel::search_key(uint32_t key, bool long_pressed) {
    auto& reader = model_.reader();
    if (key == LV_KEY_HOME) {
        if (!long_pressed) {
            show_dictionaries_page();
        }
        return true;
    }
    if (!reader.is_open()) {
        return false;
    }

    switch (key) {
    case LV_KEY_UP:
        if (!long_pressed) { // held, it repeats
            reader.move_selection(-1);
            changed();
        }
        return true;
    case LV_KEY_DOWN:
        if (!long_pressed) {
            reader.move_selection(1);
            changed();
        }
        return true;
    case LV_KEY_LEFT:
        if (!long_pressed) {
            reader.move_selection(-kListRows);
            changed();
        }
        return true;
    case LV_KEY_RIGHT:
        if (!long_pressed) {
            reader.move_selection(kListRows);
            changed();
        }
        return true;
    case LV_KEY_ENTER:
        if (!long_pressed) {
            open_selected();
        }
        return true;
    case LV_KEY_NEXT:
    case LV_KEY_PREV:
        if (!long_pressed) {
            toggle_sounds_like();
        }
        return true;
    case LV_KEY_BACKSPACE: {
        if (long_pressed) {
            reader.set_query({});
        }
        else {
            auto query = reader.query();
            pop_utf8(query);
            reader.set_query(std::move(query));
        }
        changed();
        return true;
    }
    case LV_KEY_DEL:
        if (!long_pressed) {
            reader.set_query({});
            changed();
        }
        return true;
    default:
        break;
    }

    if (long_pressed) {
        return false;
    }
    const auto text = key_text(key);
    if (text.empty()) {
        return false;
    }
    if (reader.query().size() + text.size() <= kMaxQuery) {
        reader.set_query(reader.query() + text);
        changed();
    }
    return true;
}

bool BaseViewModel::definition_key(uint32_t key, bool long_pressed) {
    switch (letter_arrow(key)) {
    case LV_KEY_UP:
        if (!long_pressed) {
            scroll(-1);
        }
        return true;
    case LV_KEY_DOWN:
        if (!long_pressed) {
            scroll(1);
        }
        return true;
    case LV_KEY_LEFT:
    case LV_KEY_PREV:
        if (!long_pressed) {
            scroll(-kPageLines);
        }
        return true;
    case LV_KEY_RIGHT:
    case LV_KEY_NEXT:
    case ' ':
        if (!long_pressed) {
            scroll(kPageLines);
        }
        return true;
    case LV_KEY_ENTER:
    case LV_KEY_BACKSPACE:
        if (!long_pressed) {
            show_search_page();
        }
        return true;
    default:
        return false;
    }
}

bool BaseViewModel::dictionaries_key(uint32_t key, bool long_pressed) {
    const auto count = model_.reader().dictionaries().size();
    key = letter_arrow(key);
    if (long_pressed) {
        return key == LV_KEY_UP || key == LV_KEY_DOWN;
    }
    switch (key) {
    case LV_KEY_UP:
        if (dictionary_cursor_ > 0) {
            --dictionary_cursor_;
            changed();
        }
        return true;
    case LV_KEY_DOWN:
        if (dictionary_cursor_ + 1 < count) {
            ++dictionary_cursor_;
            changed();
        }
        return true;
    case LV_KEY_ENTER:
        if (dictionary_cursor_ < count) {
            choose_dictionary(dictionary_cursor_);
        }
        return true;
    case LV_KEY_HOME:
    case LV_KEY_BACKSPACE:
        show_search_page();
        return true;
    case 'r':
    case 'R':
        rescan();
        return true;
    case 't':
    case 'T':
        toggle_dark_mode();
        return true;
    case 'd':
    case 'D':
        show_download_page();
        return true;
    default:
        return false;
    }
}

void BaseViewModel::show_download_page() {
    if (!downloader_) {
        downloader_ = std::make_unique<net::Downloader>(net::Downloader::default_library(),
                                                        net::Downloader::default_dir());
    }
    if (downloader_->catalog().empty() && !downloader_->busy()) {
        downloader_->fetch_catalog();
    }
    refilter();
    set_page(model::AppPage::Download);
    changed();
}

const std::string& BaseViewModel::download_filter() const {
    return download_filter_;
}

bool BaseViewModel::download_wikipedia() const {
    return download_wikipedia_;
}

const std::vector<net::CatalogEntry>& BaseViewModel::download_list() const {
    return download_list_;
}

std::size_t BaseViewModel::download_cursor() const {
    return download_cursor_;
}

bool BaseViewModel::download_catalog_empty() const {
    return !downloader_ || downloader_->catalog().empty();
}

net::Downloader::State BaseViewModel::download_state() const {
    return downloader_ ? downloader_->state() : net::Downloader::State{};
}

void BaseViewModel::refilter() {
    download_list_.clear();
    if (!downloader_) {
        return;
    }
    const std::string category = download_wikipedia_ ? "wikipedia" : "wiktionary";
    const std::string filter = lower(download_filter_);
    for (auto& e : downloader_->catalog()) {
        if (e.category.find(category) == std::string::npos) {
            continue;
        }
        const std::string haystack = lower(e.file() + " " + e.title + " " + e.language);
        if (!filter.empty() && haystack.find(filter) == std::string::npos) {
            continue;
        }
        download_list_.push_back(e);
    }
    // LANG's language first ("_en_" and "_en-simple_" in Kiwix's names),
    // then by name.
    const std::string code = "_" + lang_code();
    const auto mine = [&](const net::CatalogEntry& e) {
        const auto file = e.file();
        return file.find(code + "_") != std::string::npos || file.find(code + "-") != std::string::npos;
    };
    std::stable_sort(download_list_.begin(), download_list_.end(), [&](const auto& a, const auto& b) {
        const bool am = mine(a);
        const bool bm = mine(b);
        if (am != bm) {
            return am;
        }
        return a.file() < b.file();
    });
    if (download_cursor_ >= download_list_.size()) {
        download_cursor_ = download_list_.empty() ? 0 : download_list_.size() - 1;
    }
}

bool BaseViewModel::download_key(uint32_t key, bool long_pressed) {
    if (long_pressed) {
        return key == LV_KEY_UP || key == LV_KEY_DOWN;
    }
    const auto state = download_state();
    switch (key) {
    case LV_KEY_UP:
        if (download_cursor_ > 0) {
            --download_cursor_;
            changed();
        }
        return true;
    case LV_KEY_DOWN:
        if (download_cursor_ + 1 < download_list_.size()) {
            ++download_cursor_;
            changed();
        }
        return true;
    case LV_KEY_LEFT:
        download_cursor_ =
            download_cursor_ > static_cast<std::size_t>(kListRows) ? download_cursor_ - kListRows : 0;
        changed();
        return true;
    case LV_KEY_RIGHT:
        if (!download_list_.empty()) {
            download_cursor_ = std::min(download_cursor_ + kListRows, download_list_.size() - 1);
            changed();
        }
        return true;
    case LV_KEY_NEXT:
    case LV_KEY_PREV:
        download_wikipedia_ = !download_wikipedia_;
        download_cursor_ = 0;
        refilter();
        changed();
        return true;
    case LV_KEY_ENTER:
        if (state.phase == net::Downloader::Phase::Failed && downloader_->catalog().empty()) {
            downloader_->fetch_catalog(); // the catalog failed: again
        }
        else if (download_cursor_ < download_list_.size() && !downloader_->busy()) {
            downloader_->start(download_list_[download_cursor_]);
        }
        changed();
        return true;
    case LV_KEY_DEL:
        if (downloader_) {
            downloader_->cancel();
        }
        return true;
    case LV_KEY_BACKSPACE:
        if (!download_filter_.empty()) {
            download_filter_.pop_back();
            download_cursor_ = 0;
            refilter();
            changed();
        }
        return true;
    default:
        break;
    }
    const auto text = key_text(key);
    if (text.size() == 1 && download_filter_.size() < kMaxFilter &&
        (std::isalnum(static_cast<unsigned char>(text[0])) || text[0] == '_' || text[0] == '-')) {
        download_filter_ += text;
        download_cursor_ = 0;
        refilter();
        changed();
    }
    return !text.empty();
}

void BaseViewModel::tick() {
    if (!downloader_ || downloader_->revision() == downloader_revision_) {
        return;
    }
    downloader_revision_ = downloader_->revision();
    const auto state = downloader_->state();
    if (state.phase != downloader_phase_) {
        if (state.phase == net::Downloader::Phase::Ready) {
            refilter();
        }
        if (state.phase == net::Downloader::Phase::Done) {
            // The new file among the dictionaries, the open one kept; with
            // none open, the new one opened.
            rescan();
            auto& reader = model_.reader();
            if (!reader.is_open()) {
                const auto& found = reader.dictionaries();
                for (std::size_t i = 0; i < found.size(); ++i) {
                    if (found[i].ifo_path.size() >= state.file.size() &&
                        found[i].ifo_path.compare(found[i].ifo_path.size() - state.file.size(),
                                                  state.file.size(),
                                                  state.file) == 0) {
                        choose_dictionary(i);
                        set_page(model::AppPage::Download);
                        break;
                    }
                }
            }
        }
        downloader_phase_ = state.phase;
    }
    changed();
}

void BaseViewModel::scroll(int lines) {
    pending_scroll_ += lines;
    scroll_subject_.set(scroll_subject_.value() + 1);
}

void BaseViewModel::set_page(model::AppPage page) {
    model_.set_current_page(page);
    publish_all();
}

void BaseViewModel::changed() {
    revision_subject_.set(revision_subject_.value() + 1);
}

void BaseViewModel::publish_all() {
    title_subject_.set(model_.app_title());
    dark_mode_subject_.set(model_.dark_mode());
    current_page_subject_.set(page_to_int(model_.current_page()));
}

} // namespace viewmodel
