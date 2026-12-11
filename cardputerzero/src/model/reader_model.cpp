/*
 * reader_model.cpp -- see reader_model.h.
 *
 * SPDX-License-Identifier: MIT
 */

#include "reader_model.h"

extern "C" {
#include "stardict.h"
}

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <system_error>

namespace model {
namespace {

namespace fs = std::filesystem;

bool has_suffix(const std::string& text, const char* suffix) {
    const std::string tail(suffix);
    return text.size() >= tail.size() && text.compare(text.size() - tail.size(), tail.size(), tail) == 0;
}

// The .ifo's bookname, so the list has the names stardict.c would give;
// the file's stem if it has none.
std::string bookname_of(const fs::path& ifo) {
    std::ifstream input(ifo);
    std::string line;
    for (int n = 0; n < 32 && std::getline(input, line); ++n) {
        if (line.rfind("bookname=", 0) == 0) {
            auto name = line.substr(9);
            while (!name.empty() && (name.back() == '\r' || name.back() == ' ')) {
                name.pop_back();
            }
            if (!name.empty()) {
                return name;
            }
        }
    }
    return ifo.stem().string();
}

void add_ifos_in(const fs::path& dir, std::vector<DictionaryInfo>& found) {
    std::error_code ec;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code type_ec;
        if (!it->is_regular_file(type_ec)) {
            continue;
        }
        const auto name = it->path().filename().string();
        if (name.empty() || name[0] == '.' || !has_suffix(name, ".ifo")) {
            continue;
        }
        found.push_back({it->path().string(), bookname_of(it->path())});
    }
}

// The root itself and one level of folders below it.
void scan_root(const fs::path& root, std::vector<DictionaryInfo>& found) {
    std::error_code ec;
    if (!fs::is_directory(root, ec)) {
        return;
    }
    add_ifos_in(root, found);
    for (fs::directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code type_ec;
        if (it->is_directory(type_ec) && it->path().filename().string()[0] != '.') {
            add_ifos_in(it->path(), found);
        }
    }
}

// dir/*/leaf, for /media/<user>/<label>/dict and the like.
void add_children(const fs::path& dir, const char* leaf, std::vector<std::string>& roots) {
    std::error_code ec;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code type_ec;
        if (it->is_directory(type_ec)) {
            roots.push_back((it->path() / leaf).string());
        }
    }
}

} // namespace

ReaderModel::~ReaderModel() {
    close();
}

std::vector<std::string> ReaderModel::default_roots() {
    std::vector<std::string> roots;
    if (const char* env = std::getenv("SPURIOUS_DICT_PATH")) {
        std::string list(env);
        std::size_t start = 0;
        while (start <= list.size()) {
            const auto colon = list.find(':', start);
            const auto part =
                list.substr(start, colon == std::string::npos ? std::string::npos : colon - start);
            if (!part.empty()) {
                roots.push_back(part);
            }
            if (colon == std::string::npos) {
                break;
            }
            start = colon + 1;
        }
    }

    const char* home = std::getenv("HOME");
    if (const char* xdg = std::getenv("XDG_DATA_HOME"); xdg && xdg[0] == '/') {
        roots.push_back(std::string(xdg) + "/spurious/dict");
    }
    else if (home && home[0] == '/') {
        roots.push_back(std::string(home) + "/.local/share/spurious/dict");
    }
    if (home && home[0] == '/') {
        roots.push_back(std::string(home) + "/dict");
    }

    add_children("/media", "dict", roots);
    std::error_code ec;
    for (fs::directory_iterator it("/media", ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code type_ec;
        if (it->is_directory(type_ec)) {
            add_children(it->path(), "dict", roots);
        }
    }
    add_children("/mnt", "dict", roots);
    roots.emplace_back("/usr/share/spurious/dict");
    roots.emplace_back("/usr/share/stardict/dic");
    return roots;
}

void ReaderModel::discover(const std::vector<std::string>& roots) {
    std::vector<DictionaryInfo> found;
    for (const auto& root : roots) {
        scan_root(root, found);
    }

    std::set<std::string> seen;
    std::vector<DictionaryInfo> unique;
    for (auto& info : found) {
        std::error_code ec;
        auto canonical = fs::weakly_canonical(info.ifo_path, ec).string();
        if (ec) {
            canonical = info.ifo_path;
        }
        if (seen.insert(canonical).second) {
            unique.push_back(std::move(info));
        }
    }
    std::stable_sort(
        unique.begin(), unique.end(), [](const auto& a, const auto& b) { return a.label < b.label; });

    const std::string open_path =
        dict_ && open_index_ < dictionaries_.size() ? dictionaries_[open_index_].ifo_path : "";
    dictionaries_ = std::move(unique);
    open_index_ = dictionaries_.size();
    for (std::size_t i = 0; i < dictionaries_.size(); ++i) {
        if (dictionaries_[i].ifo_path == open_path) {
            open_index_ = i;
        }
    }
    if (dict_ && open_index_ == dictionaries_.size()) {
        close();
    }
}

const std::vector<DictionaryInfo>& ReaderModel::dictionaries() const {
    return dictionaries_;
}

bool ReaderModel::open(std::size_t index, std::string& error) {
    error.clear();
    if (index >= dictionaries_.size()) {
        error = "no such dictionary";
        return false;
    }
    close();

    char reason[160] = "";
    dict_ = sd_open(dictionaries_[index].ifo_path.c_str(), reason, sizeof reason);
    if (!dict_) {
        error = reason[0] ? reason : "could not open";
        return false;
    }
    open_index_ = index;
    if (const char* name = sd_name(dict_); name && name[0]) {
        dictionaries_[index].label = name;
    }
    query_.clear();
    sounds_like_ = false;
    sounds_rows_.clear();
    refresh_results();
    return true;
}

void ReaderModel::close() {
    if (dict_) {
        sd_close(dict_);
        dict_ = nullptr;
    }
    open_index_ = dictionaries_.size();
    base_row_ = 0;
    selected_ = 0;
    sounds_rows_.clear();
    definition_word_.clear();
    definition_.clear();
}

bool ReaderModel::is_open() const {
    return dict_ != nullptr;
}

std::size_t ReaderModel::open_index() const {
    return dict_ ? open_index_ : dictionaries_.size();
}

const char* ReaderModel::dictionary_name() const {
    return dict_ ? sd_name(dict_) : nullptr;
}

uint32_t ReaderModel::word_count() const {
    return dict_ ? sd_count(dict_) : 0;
}

uint32_t ReaderModel::synonym_count() const {
    return dict_ ? sd_syn_count(dict_) : 0;
}

const std::string& ReaderModel::query() const {
    return query_;
}

void ReaderModel::set_query(std::string query) {
    query_ = std::move(query);
    refresh_results();
}

bool ReaderModel::sounds_like() const {
    return sounds_like_;
}

void ReaderModel::set_sounds_like(bool enabled, void (*progress)(uint32_t, uint32_t)) {
    sounds_like_ = enabled;
    if (enabled && dict_ && !query_.empty()) {
        // The first call keys every row; do it here, where the caller
        // expects the wait, rather than on the next keystroke.
        uint32_t scratch[1];
        sd_sounds_like(dict_, query_.c_str(), scratch, 1, progress);
    }
    refresh_results();
}

void ReaderModel::refresh_results() {
    selected_ = 0;
    base_row_ = 0;
    sounds_rows_.clear();
    if (!dict_) {
        return;
    }
    if (!sounds_like_) {
        base_row_ = sd_lower_bound(dict_, query_.c_str());
        return;
    }
    if (query_.empty()) {
        return;
    }
    sounds_rows_.resize(kMaxSoundsLike);
    const int n = sd_sounds_like(dict_, query_.c_str(), sounds_rows_.data(), kMaxSoundsLike, nullptr);
    sounds_rows_.resize(n > 0 ? static_cast<std::size_t>(n) : 0);
}

uint32_t ReaderModel::result_count() const {
    if (!dict_) {
        return 0;
    }
    if (sounds_like_) {
        return static_cast<uint32_t>(sounds_rows_.size());
    }
    return sd_rows(dict_) - base_row_;
}

uint32_t ReaderModel::row_of(uint32_t i) const {
    return sounds_like_ ? sounds_rows_[i] : base_row_ + i;
}

const char* ReaderModel::result_word(uint32_t i) const {
    if (i >= result_count()) {
        return "";
    }
    return sd_row_word(dict_, row_of(i));
}

bool ReaderModel::result_is_synonym(uint32_t i) const {
    return i < result_count() && sd_row_is_syn(dict_, row_of(i));
}

const char* ReaderModel::result_headword(uint32_t i) const {
    if (i >= result_count()) {
        return "";
    }
    return sd_word(dict_, sd_row_entry(dict_, row_of(i)));
}

bool ReaderModel::result_matches(uint32_t i) const {
    if (i >= result_count()) {
        return false;
    }
    return sounds_like_ || sd_has_prefix(result_word(i), query_.c_str());
}

uint32_t ReaderModel::selected() const {
    return selected_;
}

void ReaderModel::move_selection(int64_t delta) {
    const auto count = static_cast<int64_t>(result_count());
    if (count == 0) {
        selected_ = 0;
        return;
    }
    const auto next = std::clamp<int64_t>(static_cast<int64_t>(selected_) + delta, 0, count - 1);
    selected_ = static_cast<uint32_t>(next);
}

void ReaderModel::set_selected(uint32_t i) {
    const auto count = result_count();
    selected_ = count == 0 ? 0 : std::min(i, count - 1);
}

bool ReaderModel::define_selected() {
    definition_word_.clear();
    definition_.clear();
    if (selected_ >= result_count()) {
        return false;
    }
    const uint32_t entry = sd_row_entry(dict_, row_of(selected_));
    definition_word_ = sd_word(dict_, entry);
    char* text = sd_define(dict_, entry);
    if (!text) {
        definition_ = "(This entry could not be read.)";
        return false;
    }
    definition_ = text;
    std::free(text);
    return true;
}

const std::string& ReaderModel::definition_word() const {
    return definition_word_;
}

const std::string& ReaderModel::definition() const {
    return definition_;
}

} // namespace model
