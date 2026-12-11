/*
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include "base_screen.h"

#include <array>

namespace screen {

// What is typed, and the words from there on (or that sound like it).
class SearchScreen : public BaseScreen {
public:
    SearchScreen(viewmodel::BaseViewModel& view_model, app::AssetManager& assets);

private:
    struct Row {
        lv_obj_t* box{nullptr};
        lv_obj_t* word{nullptr};
        lv_obj_t* note{nullptr};
    };

    void build_content(lv_obj_t* content) override;
    void refresh() override;

    lv_obj_t* query_{nullptr};
    lv_obj_t* mode_{nullptr};
    lv_obj_t* message_{nullptr};
    std::array<Row, viewmodel::BaseViewModel::kListRows> rows_{};
    uint32_t top_{0};
};

} // namespace screen
