/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include "subjects.h"
#include "base_model.h"
#include "downloader.h"

#include "lvgl.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace viewmodel {

class BaseViewModel {
public:
    // Rows the word list and the dictionary list show at once; Left and
    // Right move by this many.
    static constexpr int kListRows = 5;

    BaseViewModel();
    ~BaseViewModel();

    BaseViewModel(const BaseViewModel&) = delete;
    BaseViewModel& operator=(const BaseViewModel&) = delete;

    lv_subject_t* title_subject();
    lv_subject_t* dark_mode_subject();
    lv_subject_t* current_page_subject();
    // Bumped whenever the query, the list, the selection, the definition
    // or the dictionaries change: screens redraw from the model on it.
    lv_subject_t* revision_subject();
    // Bumped when the definition is to scroll; take_scroll() says by how
    // many lines (a page is kPageLines).
    lv_subject_t* scroll_subject();
    lv_subject_t* quit_requested_subject();

    static constexpr int kPageLines = 1000;
    int take_scroll();

    bool is_dark_mode() const;
    void set_dark_mode(bool enabled);
    void toggle_dark_mode();

    model::AppPage current_page() const;
    const model::ReaderModel& reader() const;
    const std::string& status() const;     // why there is no dictionary, or none open
    std::size_t dictionary_cursor() const; // the Dictionaries page's selection

    // Find the dictionaries and open the first, or the one whose .ifo is
    // `preferred` if it is among them.
    void start(const std::string& preferred = {});
    void rescan();

    // A key from the keyboard, for the page showing. True if it was used.
    // ESC is the controller's (it also holds to exit); see escape().
    bool handle_key(uint32_t key, bool long_pressed);
    // ESC let go without exiting: back a page, or clear the query.
    void escape();

    void show_search_page();
    void show_dictionaries_page();
    void show_download_page();

    // The Download page: Kiwix's catalog, filtered by what is typed and
    // by category (TAB), the selection, and the download running.
    const std::string& download_filter() const;
    bool download_wikipedia() const; // else Wiktionary
    const std::vector<net::CatalogEntry>& download_list() const;
    std::size_t download_cursor() const;
    bool download_catalog_empty() const;
    net::Downloader::State download_state() const;
    // Called every quarter second: a download's progress redraws, and
    // one that has finished is found and opened.
    void tick();
    void open_selected();
    void choose_dictionary(std::size_t index);
    void toggle_sounds_like();
    void request_quit();

private:
    bool search_key(uint32_t key, bool long_pressed);
    bool definition_key(uint32_t key, bool long_pressed);
    bool dictionaries_key(uint32_t key, bool long_pressed);
    bool download_key(uint32_t key, bool long_pressed);
    void refilter();
    void scroll(int lines);
    void set_page(model::AppPage page);
    void changed();
    void publish_all();

    model::BaseModel model_;
    std::string status_;
    std::size_t dictionary_cursor_ = 0;
    int pending_scroll_ = 0;
    std::unique_ptr<net::Downloader> downloader_;
    uint64_t downloader_revision_ = 0;
    net::Downloader::Phase downloader_phase_ = net::Downloader::Phase::Idle;
    std::string download_filter_;
    bool download_wikipedia_ = false;
    std::vector<net::CatalogEntry> download_list_;
    std::size_t download_cursor_ = 0;
    reactive::StringSubject<64> title_subject_;
    reactive::BoolSubject dark_mode_subject_;
    reactive::IntSubject current_page_subject_;
    reactive::IntSubject revision_subject_;
    reactive::IntSubject scroll_subject_;
    reactive::BoolSubject quit_requested_subject_;
};

// A key as LVGL delivers it as UTF-8 text: ASCII, or (from the desktop
// simulator's text input) a character's UTF-8 bytes packed low byte
// first. Empty for LVGL's control keys.
std::string key_text(uint32_t key);

} // namespace viewmodel
