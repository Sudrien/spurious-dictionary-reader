/*
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include "base_screen.h"

#include <array>

namespace screen {

// The dictionaries found, the open one marked, one to switch to.
class DictionariesScreen : public BaseScreen {
public:
    DictionariesScreen(viewmodel::BaseViewModel& view_model, app::AssetManager& assets);

private:
    struct Row {
        lv_obj_t* box{nullptr};
        lv_obj_t* name{nullptr};
        lv_obj_t* note{nullptr};
    };

    void build_content(lv_obj_t* content) override;
    void refresh() override;

    lv_obj_t* heading_{nullptr};
    lv_obj_t* count_{nullptr};
    lv_obj_t* message_{nullptr};
    std::array<Row, viewmodel::BaseViewModel::kListRows> rows_{};
    std::size_t top_{0};
};

} // namespace screen
