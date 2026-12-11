/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include "reader_model.h"

namespace model {

enum class AppPage {
    Search = 0,
    Definition = 1,
    Dictionaries = 2,
    Download = 3,
};

class BaseModel {
public:
    const char* app_title() const;

    bool dark_mode() const;
    void set_dark_mode(bool enabled);
    void toggle_dark_mode();

    AppPage current_page() const;
    void set_current_page(AppPage page);

    ReaderModel& reader();
    const ReaderModel& reader() const;

private:
    bool dark_mode_ = false;
    AppPage current_page_ = AppPage::Search;
    ReaderModel reader_;
};

} // namespace model
