/*
 * reader_model.h -- the dictionaries found, the one open, and what is
 * being looked up in it. A C++ face on ../m5tab5/main/stardict.h, the
 * Tab5 firmware's reader, built here unchanged.
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include "dictionary_source.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace model {

struct DictionaryInfo {
    std::string ifo_path; // the .ifo (its .idx and .dict[.dz] beside it), or the .zim
    std::string label;    // the .ifo's bookname, else the file's stem
    bool zim = false;
};

class ReaderModel {
public:
    // Sounds-like results kept at most (m5tab5's main.c shows as many).
    static constexpr int kMaxSoundsLike = 64;

    ReaderModel() = default;
    ~ReaderModel();
    ReaderModel(const ReaderModel&) = delete;
    ReaderModel& operator=(const ReaderModel&) = delete;

    // Where dictionaries are looked for, in order: $SPURIOUS_DICT_PATH
    // (colon separated), $XDG_DATA_HOME/spurious/dict (else
    // ~/.local/share/spurious/dict), ~/dict, /media/*/dict and
    // /media/*/*/dict (a card or a USB drive, as Raspberry Pi OS mounts
    // them), /mnt/*/dict, /usr/share/spurious/dict and
    // /usr/share/stardict/dic (Debian's stardict packages).
    static std::vector<std::string> default_roots();

    // Every .ifo and .zim in each root and one level of folders below
    // it, as tools/zim2stardict.py writes them and m5tab5/ finds them, and
    // as this app downloads them. Sorted by name, duplicates (the same
    // file by two roots) once; a download's .part is not one.
    void discover(const std::vector<std::string>& roots);
    const std::vector<DictionaryInfo>& dictionaries() const;

    // Open dictionaries()[index], closing the one open. On failure the old
    // one stays closed and error says why (stardict.c's or zim.c's reason).
    bool open(std::size_t index, std::string& error);
    bool is_open() const;
    std::size_t open_index() const; // dictionaries().size() if none
    const char* dictionary_name() const;
    bool can_sound_like() const;
    uint32_t word_count() const;
    uint32_t synonym_count() const;

    // The search. In prefix mode the list is every row from the first at
    // or after the query on, so it can be scrolled through the whole
    // dictionary; in sounds-like mode it is the rows that sound like it.
    const std::string& query() const;
    void set_query(std::string query);
    bool sounds_like() const;
    // Switching to sounds-like works out every row's keys the first time,
    // a few seconds for a big dictionary; progress(done, total) is called
    // along the way if given.
    void set_sounds_like(bool enabled, void (*progress)(uint32_t, uint32_t) = nullptr);

    // The list: its length, and row i's word (a synonym's own spelling).
    uint32_t result_count() const;
    std::string result_word(uint32_t i) const;
    bool result_is_synonym(uint32_t i) const;
    // A synonym's headword, for the list to show where it leads.
    std::string result_headword(uint32_t i) const;
    // Whether row i begins with the query (prefix mode); a row past the
    // matches is shown dimmer.
    bool result_matches(uint32_t i) const;

    uint32_t selected() const;
    void move_selection(int64_t delta);
    void set_selected(uint32_t i);

    // Read the selected row's entry; false on a read error.
    bool define_selected();
    const std::string& definition_word() const;
    const std::string& definition() const;
    // The open dictionary's language, or nothing: DictionarySource::language().
    std::string language() const;

private:
    void close();
    void refresh_results();
    uint32_t row_of(uint32_t i) const;

    std::vector<DictionaryInfo> dictionaries_;
    std::unique_ptr<DictionarySource> dict_;
    std::string name_;
    std::size_t open_index_ = 0;
    std::string query_;
    bool sounds_like_ = false;
    uint32_t base_row_ = 0;             // prefix mode: the first row shown
    std::vector<uint32_t> sounds_rows_; // sounds-like mode: the rows
    uint32_t selected_ = 0;
    std::string definition_word_;
    std::string definition_;
};

} // namespace model
