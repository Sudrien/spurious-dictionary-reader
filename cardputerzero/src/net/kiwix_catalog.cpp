/*
 * kiwix_catalog.cpp -- see kiwix_catalog.h.
 *
 * SPDX-License-Identifier: MIT
 */
#include "kiwix_catalog.h"

#include <cstdio>
#include <cstdlib>

namespace net {
namespace {

std::string decode(std::string s) {
    static const struct {
        const char* entity;
        const char* text;
    } kEntities[] = {
        {"&lt;", "<"},
        {"&gt;", ">"},
        {"&quot;", "\""},
        {"&apos;", "'"},
        {"&#39;", "'"},
        {"&amp;", "&"},
    };
    for (const auto& e : kEntities) {
        const std::string from(e.entity);
        for (std::size_t at = s.find(from); at != std::string::npos; at = s.find(from, at + 1)) {
            s.replace(at, from.size(), e.text);
        }
    }
    return s;
}

// The text of <tag>...</tag> in [from, to), or empty.
std::string element(const std::string& xml, std::size_t from, std::size_t to, const char* tag) {
    const std::string open = std::string("<") + tag;
    for (std::size_t at = xml.find(open, from); at != std::string::npos && at < to;
         at = xml.find(open, at + 1)) {
        const char next = xml[at + open.size()];
        if (next != '>' && next != ' ') {
            continue; // <link ...> when looking for <li>, and the like
        }
        const std::size_t gt = xml.find('>', at);
        if (gt == std::string::npos || gt >= to || xml[gt - 1] == '/') {
            return {};
        }
        const std::size_t close = xml.find(std::string("</") + tag + ">", gt);
        if (close == std::string::npos || close > to) {
            return {};
        }
        return decode(xml.substr(gt + 1, close - gt - 1));
    }
    return {};
}

std::string attribute(const std::string& tag, const char* name) {
    const std::string key = std::string(" ") + name + "=\"";
    const std::size_t at = tag.find(key);
    if (at == std::string::npos) {
        return {};
    }
    const std::size_t start = at + key.size();
    const std::size_t end = tag.find('"', start);
    return end == std::string::npos ? std::string() : decode(tag.substr(start, end - start));
}

} // namespace

std::string CatalogEntry::file() const {
    const std::size_t slash = url.rfind('/');
    std::string f = slash == std::string::npos ? url : url.substr(slash + 1);
    const std::size_t q = f.find_first_of("?#");
    return q == std::string::npos ? f : f.substr(0, q);
}

std::vector<CatalogEntry> parse_catalog(const std::string& xml) {
    std::vector<CatalogEntry> out;
    for (std::size_t at = xml.find("<entry>"); at != std::string::npos;) {
        const std::size_t end = xml.find("</entry>", at);
        if (end == std::string::npos) {
            break;
        }
        CatalogEntry e;
        e.title = element(xml, at, end, "title");
        e.summary = element(xml, at, end, "summary");
        e.name = element(xml, at, end, "name");
        e.flavour = element(xml, at, end, "flavour");
        e.language = element(xml, at, end, "language");
        e.category = element(xml, at, end, "category");
        e.date = element(xml, at, end, "dc:issued");
        for (std::size_t l = xml.find("<link", at); l != std::string::npos && l < end;
             l = xml.find("<link", l + 1)) {
            const std::size_t gt = xml.find('>', l);
            if (gt == std::string::npos || gt > end) {
                break;
            }
            const std::string tag = xml.substr(l, gt - l);
            if (attribute(tag, "rel") != "http://opds-spec.org/acquisition/open-access") {
                continue;
            }
            std::string href = attribute(tag, "href");
            static const std::string kMeta4 = ".meta4";
            if (href.size() > kMeta4.size() &&
                href.compare(href.size() - kMeta4.size(), kMeta4.size(), kMeta4) == 0) {
                href.resize(href.size() - kMeta4.size());
            }
            e.url = href;
            e.size = std::strtoull(attribute(tag, "length").c_str(), nullptr, 10);
        }
        const std::string file = e.file();
        if (!e.url.empty() && file.size() > 4 && file.compare(file.size() - 4, 4, ".zim") == 0) {
            out.push_back(std::move(e));
        }
        at = xml.find("<entry>", end);
    }
    return out;
}

std::string catalog_url(const std::string& library, const std::string& category) {
    std::string base = library;
    while (!base.empty() && base.back() == '/') {
        base.pop_back();
    }
    return base + "/catalog/v2/entries?category=" + category + "&count=-1";
}

std::string human_size(uint64_t bytes) {
    char buf[32];
    const double b = static_cast<double>(bytes);
    if (bytes >= 1000ull * 1000 * 1000) {
        std::snprintf(buf, sizeof buf, "%.1f GB", b / 1e9);
    }
    else if (bytes >= 1000ull * 1000) {
        std::snprintf(buf, sizeof buf, "%.0f MB", b / 1e6);
    }
    else {
        std::snprintf(buf, sizeof buf, "%.0f kB", b / 1e3);
    }
    return buf;
}

} // namespace net
