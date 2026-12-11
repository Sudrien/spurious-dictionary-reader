/*
 * kiwix_catalog.h -- Kiwix's library (library.kiwix.org's OPDS feed,
 * /catalog/v2/entries) read into a list of downloadable ZIM files.
 *
 * Each entry's acquisition link is a Metalink, <file>.zim.meta4; the ZIM
 * itself is the same URL without .meta4, which download.kiwix.org
 * redirects to a mirror -- as Kiwix's own apps fetch it. The entry XML is
 * libkiwix's static/templates/catalog/v2/entry.xml.
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace net {

struct CatalogEntry {
    std::string title;        // "Wiktionary"
    std::string summary;      // "The free dictionary"
    std::string name;         // "wiktionary_en_all"
    std::string flavour;      // "nopic", "maxi", "mini" ...
    std::string language;     // ISO 639-3, "eng" (a list for a multilingual file)
    std::string category;     // "wiktionary", "wikipedia"
    std::string date;         // dc:issued, "2026-10-01T00:00:00Z"
    std::string url;          // the .zim
    uint64_t size = 0;        // bytes, from the link's length
    std::string file() const; // the .zim's file name, from the url
};

// The feed's entries that have a ZIM to download. Entities in text are
// decoded; anything else in the XML is left alone.
std::vector<CatalogEntry> parse_catalog(const std::string& xml);

// The feed for one category, every entry (count=-1), at a library's base
// URL ("https://library.kiwix.org").
std::string catalog_url(const std::string& library, const std::string& category);

// "7.9 GB", "540 MB", "12 kB".
std::string human_size(uint64_t bytes);

} // namespace net
