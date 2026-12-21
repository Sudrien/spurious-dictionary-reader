/*
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include "base_screen.h"

namespace screen {

// The word, and its definition scrolling under it.
class DefinitionScreen : public BaseScreen {
public:
    DefinitionScreen(viewmodel::BaseViewModel& view_model, app::AssetManager& assets);

private:
    void build_content(lv_obj_t* content) override;
    void refresh() override;
    void apply_scroll();
    static void scroll_cb(lv_observer_t* observer, lv_subject_t* subject);

    lv_obj_t* word_{nullptr};
    lv_obj_t* body_{nullptr};
    lv_obj_t* text_{nullptr};
    std::string shown_;   // the word in word_, before it was made ready for LVGL
    int line_height_{16};
};

} // namespace screen
