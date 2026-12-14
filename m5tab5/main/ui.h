/*
 * ui.h -- the reader's layout, colours and the few drawing and touch
 * helpers main.c and getdict.c share (0038). Portrait, 720 x 1280.
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "feckless_keyboard.h"
#include "gfx.h"
#include "lcd.h"

/* Layout. */
#define W           LCD_H_RES
#define H           LCD_V_RES
#define PAD         24
#define SCALE       3                   /* interface text */
#define DSCALE      2                   /* definitions */
#define TEXT_H      GFX_GLYPH_H(SCALE)
#define DTEXT_H     GFX_GLYPH_H(DSCALE)
#define HEAD_H      150
#define ROW_H       76
#define KEY_H       88
#define KB_Y        (H - (KBD_ROWS + 1) * KEY_H)   /* 0023: the keyboard, and our row */
#define ROWS        ((KB_Y - HEAD_H) / ROW_H)
#define FOOT_H      120
#define DLINE       (DTEXT_H + 10)
#define DROWS       ((H - HEAD_H - FOOT_H - 20) / DLINE)

#define C_BG        RGB(16, 18, 24)
#define C_HEAD      RGB(32, 36, 48)
#define C_TEXT      RGB(235, 235, 235)
#define C_DIM       RGB(140, 145, 160)
#define C_HIT       RGB(255, 210, 120)
#define C_RULE      RGB(44, 48, 60)
#define C_KEY       RGB(52, 58, 76)
#define C_HIT_KEY   RGB(120, 96, 40)
#define C_BAD       RGB(220, 90, 80)
#define C_GO        RGB(70, 140, 90)    /* 0038: a button that starts something */
#define C_BATT_CHG  RGB(0x4C, 0xC0, 0x5E)  /* 0042: Errant's and Defeatist's, charging or full */
#define C_BATT_NONE RGB(0x55, 0x55, 0x55)  /* 0042: no pack */

/* The whole frame to the panel. */
void show(void);
/* A key: a filled rectangle inset 2 px, its label centred. */
void key(int x, int y, int w, int h, const char *label, uint16_t bg);
/* The header: a small line and a big one, text w wide. */
void header_w(const char *small, const char *big, int w);
void header(const char *small, const char *big);
/* A whole screen: the header, title, and body as a paragraph in c. */
void message(const char *title, const char *body, uint16_t c);
/* 0043: the screen language as a code: "en", "zh-CN", "ja", "es", "pt",
 * "fr", "it". */
const char *ui_lang_code(void);
/* Up to ms for a finger to touch and lift; false on timeout. */
bool wait_tap(int *x, int *y, int ms);
