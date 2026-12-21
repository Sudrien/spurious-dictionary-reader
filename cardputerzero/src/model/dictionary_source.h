/*
 * dictionary_source.h -- what ReaderModel reads: a StarDict dictionary
 * (../m5tab5/main/stardict.c) or an openZIM file (../m5tab5/main/zim.c), as
 * rows in order, a prefix search, and a row's entry as text.
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <cstdint>
#include <memory>
#include <string>

namespace model {

class DictionarySource {
public:
    virtual ~DictionarySource() = default;

    virtual std::string name() const = 0;
    // The language of the entries, as ISO 639's three letters ("eng"; the
    // first of "ara,eng"), if the file says: a ZIM's does.
    virtual std::string language() const {
        return {};
    }
    virtual uint32_t rows() const = 0;
    virtual uint32_t words() const = 0;    // rows that are entries
    virtual uint32_t synonyms() const = 0; // rows that lead to another's

    virtual std::string row_word(uint32_t r) = 0;
    virtual bool row_is_synonym(uint32_t r) = 0;
    virtual std::string row_headword(uint32_t r) = 0; // where a synonym leads
    virtual uint32_t lower_bound(const std::string& key) = 0;

    // Sounds like (Double Metaphone): StarDict's only, for now.
    virtual bool can_sound_like() const {
        return false;
    }
    virtual int sounds_like(const std::string&, uint32_t*, int, void (*)(uint32_t, uint32_t)) {
        return 0;
    }

    // Row r's entry: its headword, and its text. False on a read error.
    virtual bool define(uint32_t r, std::string& word, std::string& text) = 0;
};

// By the file's name: a .zim, else a StarDict .ifo. Null on failure,
// with the reason in error.
std::unique_ptr<DictionarySource> open_source(const std::string& path, std::string& error);

} // namespace model
