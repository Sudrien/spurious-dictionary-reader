/*
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include "base_screen.h"

#include <array>

namespace screen {

// Kiwix's catalog: a filter typed, Wiktionary or Wikipedia, the files
// with their sizes, and the download running.
class DownloadScreen : public BaseScreen {
public:
    DownloadScreen(viewmodel::BaseViewModel& view_model, app::AssetManager& assets);

private:
    struct Row {
        lv_obj_t* box{nullptr};
        lv_obj_t* name{nullptr};
        lv_obj_t* size{nullptr};
    };

    void build_content(lv_obj_t* content) override;
    void refresh() override;

    lv_obj_t* filter_{nullptr};
    lv_obj_t* tag_{nullptr};
    lv_obj_t* status_{nullptr};
    lv_obj_t* message_{nullptr};
    std::array<Row, 4> rows_{};
    std::size_t top_{0};
};

} // namespace screen
