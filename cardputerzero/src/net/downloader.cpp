/*
 * downloader.cpp -- see downloader.h.
 *
 * SPDX-License-Identifier: MIT
 */
#include "downloader.h"
#include "tr.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <system_error>

#include <curl/curl.h>
#include <sys/statvfs.h>
#include <unistd.h>

namespace net {
namespace {

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

const char* kUserAgent = "spurious-dictionary-reader-cardputerzero";
// src: chosen. The feed for every Wikipedia in every language is a few
// MB; much more is not a feed.
constexpr std::size_t kMaxCatalog = 64u << 20;
constexpr long kConnectTimeoutS = 20;
// A transfer that moves nothing for a minute is dropped and resumed.
constexpr long kLowSpeedBytes = 1;
constexpr long kLowSpeedTimeS = 60;
constexpr int kRetries = 5;
// Left free on the card beyond the file, for everything else.
constexpr uint64_t kSpareBytes = 64ull << 20;

void global_init() {
    static std::once_flag once;
    std::call_once(once, [] { curl_global_init(CURL_GLOBAL_DEFAULT); });
}

struct Body {
    std::string text;
    bool too_big = false;
};

size_t on_body(char* p, size_t size, size_t n, void* user) {
    auto* b = static_cast<Body*>(user);
    if (b->text.size() + size * n > kMaxCatalog) {
        b->too_big = true;
        return 0;
    }
    b->text.append(p, size * n);
    return size * n;
}

struct Sink {
    FILE* file = nullptr;
    uint64_t* done = nullptr;
    long status = 0;
    bool restart = false; // a 200 to a range: the server sends it whole
    bool failed = false;
    CURL* curl = nullptr;
};

size_t on_file(char* p, size_t size, size_t n, void* user) {
    auto* s = static_cast<Sink*>(user);
    if (!s->status) {
        curl_easy_getinfo(s->curl, CURLINFO_RESPONSE_CODE, &s->status);
        if (s->status == 200 && *s->done > 0) {
            // The range was ignored: start the file over.
            s->restart = true;
            if (std::fflush(s->file) || ftruncate(fileno(s->file), 0) || std::fseek(s->file, 0, SEEK_SET)) {
                s->failed = true;
                return 0;
            }
            *s->done = 0;
        }
        else if (s->status != 200 && s->status != 206) {
            return 0; // an error page is not the file
        }
    }
    if (std::fwrite(p, size, n, s->file) != n) {
        s->failed = true;
        return 0;
    }
    *s->done += size * n;
    return size * n;
}

void common_options(CURL* c, const std::string& url) {
    curl_easy_setopt(c, CURLOPT_URL, url.c_str());
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(c, CURLOPT_MAXREDIRS, 10L);
    curl_easy_setopt(c, CURLOPT_USERAGENT, kUserAgent);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, kConnectTimeoutS);
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_LIMIT, kLowSpeedBytes);
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_TIME, kLowSpeedTimeS);
    curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
}

int on_progress(void* user, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
    return static_cast<std::atomic<bool>*>(user)->load() ? 1 : 0;
}

bool get(const std::string& url, std::string& body, std::atomic<bool>& cancel, std::string& err) {
    global_init();
    CURL* c = curl_easy_init();
    if (!c) {
        err = _("could not start libcurl");
        return false;
    }
    Body b;
    common_options(c, url);
    curl_easy_setopt(c, CURLOPT_ACCEPT_ENCODING, "");
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, on_body);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &b);
    curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, on_progress);
    curl_easy_setopt(c, CURLOPT_XFERINFODATA, &cancel);
    const CURLcode rc = curl_easy_perform(c);
    long status = 0;
    curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &status);
    curl_easy_cleanup(c);
    if (cancel.load()) {
        err = _("cancelled");
        return false;
    }
    if (b.too_big) {
        err = _("the catalog is larger than a catalog should be");
        return false;
    }
    if (rc != CURLE_OK) {
        err = tr::format(_("could not reach Kiwix's library: %s"), curl_easy_strerror(rc));
        return false;
    }
    if (status != 200) {
        err = tr::format(_("Kiwix's library answered HTTP %d"), static_cast<int>(status));
        return false;
    }
    body = std::move(b.text);
    return true;
}

uint64_t size_on_disk(const fs::path& p) {
    std::error_code ec;
    const auto n = fs::file_size(p, ec);
    return ec ? 0 : static_cast<uint64_t>(n);
}

} // namespace

Downloader::Downloader(std::string library, std::string dir)
    : library_(std::move(library)), dir_(std::move(dir)) {
}

Downloader::~Downloader() {
    cancel_.store(true);
    join();
}

std::string Downloader::default_library() {
    const char* env = std::getenv("SPURIOUS_KIWIX_LIBRARY");
    return env && env[0] ? env : "https://library.kiwix.org";
}

std::string Downloader::default_dir() {
    const char* home = std::getenv("HOME");
    return std::string(home && home[0] == '/' ? home : "/tmp") + "/dict";
}

void Downloader::join() {
    if (worker_.joinable()) {
        worker_.join();
    }
}

void Downloader::set(Phase phase, std::string message) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        state_.phase = phase;
        state_.message = std::move(message);
    }
    bump();
}

Downloader::State Downloader::state() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return state_;
}

bool Downloader::busy() const {
    return running_.load();
}

std::vector<CatalogEntry> Downloader::catalog() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return catalog_;
}

void Downloader::fetch_catalog() {
    if (running_.load()) {
        return;
    }
    join();
    cancel_.store(false);
    running_.store(true);
    set(Phase::Catalog);
    worker_ = std::thread([this] { run_catalog(); });
}

void Downloader::run_catalog() {
    std::vector<CatalogEntry> all;
    std::string err;
    for (const char* category : {"wiktionary", "wikipedia"}) {
        std::string xml;
        if (!get(catalog_url(library_, category), xml, cancel_, err)) {
            running_.store(false);
            set(Phase::Failed, err);
            return;
        }
        auto entries = parse_catalog(xml);
        all.insert(all.end(), entries.begin(), entries.end());
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        catalog_ = std::move(all);
    }
    running_.store(false);
    set(Phase::Ready);
}

bool Downloader::start(const CatalogEntry& entry) {
    if (running_.load()) {
        set(state().phase, _("one download at a time"));
        return false;
    }
    join();
    cancel_.store(false);
    running_.store(true);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        state_ = State{};
        state_.phase = Phase::Downloading;
        state_.file = entry.file();
        state_.total = entry.size;
    }
    bump();
    worker_ = std::thread([this, entry] { run_download(entry); });
    return true;
}

void Downloader::cancel() {
    cancel_.store(true);
}

void Downloader::run_download(CatalogEntry entry) {
    const auto finish = [this](Phase phase, std::string message) {
        running_.store(false);
        set(phase, std::move(message));
    };

    std::error_code ec;
    fs::create_directories(dir_, ec);
    const fs::path path = fs::path(dir_) / entry.file();
    const fs::path part = fs::path(path.string() + ".part");
    if (entry.size && size_on_disk(path) == entry.size) {
        finish(Phase::Done, tr::format(_("%s is already here"), entry.file().c_str()));
        return;
    }

    uint64_t done = size_on_disk(part);
    if (entry.size && done > entry.size) {
        fs::remove(part, ec); // not this file's beginning
        done = 0;
    }
    struct statvfs vfs{};
    if (entry.size && statvfs(dir_.c_str(), &vfs) == 0) {
        const uint64_t free_bytes = static_cast<uint64_t>(vfs.f_bavail) * vfs.f_frsize;
        const uint64_t need = entry.size - done + kSpareBytes;
        if (free_bytes < need) {
            finish(Phase::Failed,
                   tr::format(_("needs %s, %s free in %s"),
                              human_size(entry.size - done).c_str(),
                              human_size(free_bytes).c_str(),
                              dir_.c_str()));
            return;
        }
    }

    FILE* file = std::fopen(part.c_str(), "ab");
    if (!file) {
        finish(Phase::Failed, tr::format(_("cannot write %s"), part.c_str()));
        return;
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        state_.done = done;
    }

    global_init();
    std::string err;
    bool whole = false;
    for (int attempt = 0; attempt <= kRetries && !cancel_.load(); ++attempt) {
        if (attempt > 0) {
            const auto until = Clock::now() + std::chrono::seconds(2 << (attempt - 1));
            while (Clock::now() < until && !cancel_.load()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
            }
            if (cancel_.load()) {
                break;
            }
        }
        if (entry.size && done == entry.size) {
            whole = true;
            break;
        }
        CURL* c = curl_easy_init();
        if (!c) {
            err = _("could not start libcurl");
            break;
        }
        Sink sink;
        sink.file = file;
        sink.done = &done;
        sink.curl = c;
        common_options(c, entry.url);
        const std::string range = std::to_string(done) + "-";
        if (done) {
            curl_easy_setopt(c, CURLOPT_RANGE, range.c_str());
        }
        curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, on_file);
        curl_easy_setopt(c, CURLOPT_WRITEDATA, &sink);
        curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
        struct Progress {
            Downloader* self;
            uint64_t* done;
            Clock::time_point since;
            uint64_t from;
        } progress{this, &done, Clock::now(), done};
        curl_easy_setopt(
            c,
            CURLOPT_XFERINFOFUNCTION,
            +[](void* user, curl_off_t, curl_off_t, curl_off_t, curl_off_t) -> int {
                auto* p = static_cast<Progress*>(user);
                const double s = std::chrono::duration<double>(Clock::now() - p->since).count();
                {
                    std::lock_guard<std::mutex> lock(p->self->mutex_);
                    p->self->state_.done = *p->done;
                    if (s >= 1) {
                        p->self->state_.rate = static_cast<double>(*p->done - p->from) / s;
                    }
                }
                if (s >= 5) { // a rate over the last few seconds, not the whole run
                    p->since = Clock::now();
                    p->from = *p->done;
                }
                p->self->bump();
                return p->self->cancel_.load() ? 1 : 0;
            });
        curl_easy_setopt(c, CURLOPT_XFERINFODATA, &progress);
        const CURLcode rc = curl_easy_perform(c);
        long status = sink.status;
        if (!status) {
            curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &status);
        }
        curl_easy_cleanup(c);
        std::fflush(file);

        if (sink.failed) {
            err = tr::format(_("could not write %s (card full?)"), part.c_str());
            break;
        }
        if (cancel_.load()) {
            break;
        }
        if (status == 416 && entry.size && done == entry.size) {
            whole = true; // asked for past the end of a file already whole
            break;
        }
        if (rc == CURLE_OK && (status == 200 || status == 206)) {
            whole = !entry.size || done == entry.size;
            if (whole) {
                break;
            }
            err = _("the download ended early");
            continue;
        }
        if (status >= 400 && status < 500 && status != 408 && status != 429) {
            err = tr::format(_("the mirror answered HTTP %d"), static_cast<int>(status));
            break;
        }
        err = rc != CURLE_OK ? std::string(curl_easy_strerror(rc)) : "HTTP " + std::to_string(status);
    }
    std::fclose(file);
    if (done == 0) {
        fs::remove(part, ec); // nothing came: no .part to resume
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        state_.done = done;
    }
    if (cancel_.load()) {
        finish(Phase::Failed, tr::format(_("stopped; it carries on from %s next time"), human_size(done).c_str()));
        return;
    }
    if (!whole) {
        finish(Phase::Failed, err.empty() ? std::string(_("the download failed")) : err);
        return;
    }
    fs::rename(part, path, ec);
    if (ec) {
        finish(Phase::Failed, tr::format(_("downloaded, but could not rename %s"), part.c_str()));
        return;
    }
    finish(Phase::Done, entry.file());
}

} // namespace net
