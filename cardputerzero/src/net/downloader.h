/*
 * downloader.h -- Kiwix's catalog and one ZIM download at a time, over
 * libcurl, on a thread of its own: the screen asks state() as it redraws.
 *
 * A download goes to <dir>/<file>.part and is renamed to <file> once it
 * is whole, so the reader never finds half a ZIM. Stopped -- cancelled,
 * the network gone, the app closed -- it carries on from the .part's size
 * next time (an HTTP Range), as Errant Moving Map's pieces do. Transient
 * failures are retried 5 times, 2, 4, 8, 16 and 32 s apart.
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "kiwix_catalog.h"

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace net {

class Downloader {
public:
    enum class Phase {
        Idle,
        Catalog, // fetching the list
        Ready,   // the list is here; nothing downloading
        Downloading,
        Done,   // the last download finished: file
        Failed, // message says why
    };

    struct State {
        Phase phase = Phase::Idle;
        std::string message;
        std::string file;
        uint64_t done = 0;  // bytes on disk, the .part's
        uint64_t total = 0; // 0 when not known
        double rate = 0;    // bytes a second, lately
    };

    // library: "https://library.kiwix.org", or $SPURIOUS_KIWIX_LIBRARY.
    // dir: where downloads go, made if need be.
    Downloader(std::string library, std::string dir);
    ~Downloader(); // stops what is running; a .part is kept

    Downloader(const Downloader&) = delete;
    Downloader& operator=(const Downloader&) = delete;

    static std::string default_library();
    static std::string default_dir(); // ~/dict, where ReaderModel looks

    // Wiktionary's and Wikipedia's entries, every language. Does nothing
    // while a download runs.
    void fetch_catalog();
    std::vector<CatalogEntry> catalog() const;

    // Start one; false (and why in State::message) when busy.
    bool start(const CatalogEntry& entry);
    void cancel();

    State state() const;
    bool busy() const;
    // Bumped on every change, for a screen to redraw on.
    uint64_t revision() const {
        return revision_.load();
    }
    const std::string& dir() const {
        return dir_;
    }

private:
    void run_catalog();
    void run_download(CatalogEntry entry);
    void join();
    void set(Phase phase, std::string message = {});
    void bump() {
        revision_.fetch_add(1);
    }

    std::string library_;
    std::string dir_;
    mutable std::mutex mutex_;
    State state_;
    std::vector<CatalogEntry> catalog_;
    std::thread worker_;
    std::atomic<bool> cancel_{false};
    std::atomic<bool> running_{false};
    std::atomic<uint64_t> revision_{0};
};

} // namespace net
