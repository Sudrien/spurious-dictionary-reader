/* rtl.h -- Persian, Arabic, Urdu and Hebrew, as LVGL has to be given them.
 * Defeatist Music Player's (its cardputerzero/src/ui), and here more: a line
 * whose direction is its page's, and the vowel signs kept.
 * SPDX-License-Identifier: MIT */
#pragma once

#include <string>

namespace ui {

/* True if the first letter of `t` that has a direction goes right to left. */
bool right_to_left(const std::string& t);

/* True if more of the letters of `t` go right to left than left to right:
 * an entry's direction, where nothing says it. An entry in English about an
 * Arabic word may well begin with that word. */
bool mostly_right_to_left(const std::string& t);

/* `t`, one line of a label whose base direction is `right`, with its Arabic
 * letters as Unicode's joined forms, which is what a font has glyphs for, and
 * its invisible marks left out. Still in the order it is read: LVGL turns it
 * round. LVGL would turn an Arabic or Persian number round too, so those are
 * given to it backwards, and loses its way at brackets, so marks that are not
 * drawn are put in. A text with none of these scripts is returned as it is.
 *
 * Vowel signs are kept, each after its letter, where LVGL draws it over that
 * letter: DejaVu's have no width. A shadda and a vowel over it would be one
 * on the other, so of those the shadda is.
 *
 * In place of LVGL's LV_USE_ARABIC_PERSIAN_CHARS, which draws a Persian 2 as
 * 0, and changes the text a label says it has. */
std::string for_screen(const std::string& t, bool right);

/* The same for a text of many lines, each on its own. */
std::string lines_for_screen(const std::string& t, bool right);

} // namespace ui
