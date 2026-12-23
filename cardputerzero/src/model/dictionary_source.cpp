/*
 * dictionary_source.cpp -- see dictionary_source.h.
 *
 * SPDX-License-Identifier: MIT
 */

#include "dictionary_source.h"
#include "tr.h"

extern "C" {
#include "stardict.h"
}
#include "zim.h"

#include <cstdlib>
#include <cstring>
#include <list>
#include <unordered_map>

namespace model {
namespace {

bool ends_with(const std::string& s, const char* tail) {
    const std::string t(tail);
    return s.size() >= t.size() && s.compare(s.size() - t.size(), t.size(), t) == 0;
}

class StardictSource : public DictionarySource {
public:
    explicit StardictSource(sd_dict_t* d) : d_(d) {
    }
    ~StardictSource() override {
        sd_close(d_);
    }

    std::string name() const override {
        return sd_name(d_);
    }
    uint32_t rows() const override {
        return sd_rows(d_);
    }
    uint32_t words() const override {
        return sd_count(d_);
    }
    uint32_t synonyms() const override {
        return sd_syn_count(d_);
    }
    std::string row_word(uint32_t r) override {
        return sd_row_word(d_, r);
    }
    bool row_is_synonym(uint32_t r) override {
        return sd_row_is_syn(d_, r);
    }
    std::string row_headword(uint32_t r) override {
        return sd_word(d_, sd_row_entry(d_, r));
    }
    uint32_t lower_bound(const std::string& key) override {
        return sd_lower_bound(d_, key.c_str());
    }
    bool can_sound_like() const override {
        return true;
    }
    int sounds_like(const std::string& key,
                    uint32_t* out,
                    int max,
                    void (*progress)(uint32_t, uint32_t)) override {
        return sd_sounds_like(d_, key.c_str(), out, max, progress);
    }
    bool define(uint32_t r, std::string& word, std::string& text) override {
        const uint32_t entry = sd_row_entry(d_, r);
        word = sd_word(d_, entry);
        char* t = sd_define(d_, entry);
        if (!t) {
            return false;
        }
        text = t;
        std::free(t);
        return true;
    }

private:
    sd_dict_t* d_;
};

class ZimSource : public DictionarySource {
public:
    explicit ZimSource(zim_t* z) : z_(z) {
        if (char* language = zim_metadata(z, "Language")) {
            language_.assign(language, std::strcspn(language, ", "));
            std::free(language);
        }
    }
    ~ZimSource() override {
        zim_close(z_);
    }

    std::string name() const override {
        return zim_name(z_);
    }
    std::string language() const override {
        return language_;
    }
    uint32_t rows() const override {
        return zim_rows(z_);
    }
    uint32_t words() const override {
        return zim_rows(z_); // articles and redirects: telling them apart is a read a row
    }
    uint32_t synonyms() const override {
        return 0;
    }
    std::string row_word(uint32_t r) override {
        return row(r).word;
    }
    bool row_is_synonym(uint32_t r) override {
        return row(r).redirect;
    }
    std::string row_headword(uint32_t r) override {
        return row(r).to;
    }

    // Titles are in byte order, so "climate" is not near "Climate": when
    // the query as typed starts nothing, its first letter in the other
    // case is tried (Wikipedia's titles start with a capital, most of
    // Wiktionary's do not).
    uint32_t lower_bound(const std::string& key) override {
        const uint32_t r = zim_lower_bound(z_, key.c_str());
        if (key.empty() || starts(r, key)) {
            return r;
        }
        std::string other = key;
        const unsigned char c = static_cast<unsigned char>(other[0]);
        if (c >= 'a' && c <= 'z') {
            other[0] = static_cast<char>(c - 'a' + 'A');
        }
        else if (c >= 'A' && c <= 'Z') {
            other[0] = static_cast<char>(c - 'A' + 'a');
        }
        else {
            return r;
        }
        const uint32_t o = zim_lower_bound(z_, other.c_str());
        return starts(o, other) ? o : r;
    }

    bool define(uint32_t r, std::string& word, std::string& text) override {
        size_t len = 0;
        char title[512] = "";
        char* page = zim_row_page(z_, r, &len, title, sizeof title);
        if (!page) {
            word = row(r).word;
            return false;
        }
        word = title;
        char* t = zim_html_text(page, len);
        std::free(page);
        if (!t) {
            return false;
        }
        text = t;
        std::free(t);
        return true;
    }

private:
    struct Row {
        std::string word;
        bool redirect = false;
        std::string to;
    };

    bool starts(uint32_t r, const std::string& prefix) {
        return r < zim_rows(z_) && row(r).word.compare(0, prefix.size(), prefix) == 0;
    }

    // A row's title is a read of its directory entry: the list asks for
    // the same few rows on every redraw, so the last ones are kept.
    const Row& row(uint32_t r) {
        if (auto it = cache_.find(r); it != cache_.end()) {
            return it->second;
        }
        if (cache_.size() >= kCacheRows) {
            cache_.erase(order_.front());
            order_.pop_front();
        }
        Row row;
        char word[512] = "";
        char to[512] = "";
        int redirect = 0;
        if (zim_row(z_, r, word, sizeof word, &redirect, to, sizeof to) == 0) {
            row.word = word;
            row.redirect = redirect != 0;
            row.to = to;
        }
        order_.push_back(r);
        return cache_.emplace(r, std::move(row)).first->second;
    }

    static constexpr std::size_t kCacheRows = 256;
    zim_t* z_;
    std::string language_;
    std::unordered_map<uint32_t, Row> cache_;
    std::list<uint32_t> order_;
};

} // namespace

std::unique_ptr<DictionarySource> open_source(const std::string& path, std::string& error) {
    char reason[160] = "";
    if (ends_with(path, ".zim")) {
        zim_t* z = zim_open(path.c_str(), reason, sizeof reason);
        if (!z) {
            error = reason[0] ? reason : _("could not open");
            return nullptr;
        }
        return std::make_unique<ZimSource>(z);
    }
    sd_dict_t* d = sd_open(path.c_str(), reason, sizeof reason);
    if (!d) {
        error = reason[0] ? reason : _("could not open");
        return nullptr;
    }
    return std::make_unique<StardictSource>(d);
}

} // namespace model
