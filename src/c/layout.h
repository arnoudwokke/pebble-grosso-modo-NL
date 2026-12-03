// SPDX-FileCopyrightText: 2026 Quartz Calibrator
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The layout of a phrase: its font size, where its lines break, and where each
// line goes on the screen. tools/gen_lang.py computes every layout in advance,
// with exactly the glyphs the watch draws, and stores them in the resource
// LAYOUT (one file per watch). This module reads one and draws it.
#pragma once

#include <pebble.h>
#include "lang_table.h"

// One line: which bytes of the phrase it shows, and where it is drawn.
// int16_t is a whole number of 16 bits (-32768 to 32767), the SDK's type for
// pixel positions; uint8_t is a byte (0 to 255).
typedef struct {
  uint8_t start;     // the line's first byte in the phrase's text
  uint8_t length;    // its number of bytes (a letter such as "é" takes two)
  int16_t x;         // where the first letter starts: the "pen" position
  int16_t baseline;  // y of the baseline, the line the letters stand on
} LayoutLine;

typedef struct {
  uint8_t size;                        // index into LAYOUT_FONT_SIZES (lang_table.h)
  uint8_t line_count;
  LayoutLine lines[LAYOUT_LINES_MAX];
} Layout;

// Reads the layout of phrase `index` in `lang` into `out`: the one for the
// full screen, or, if `obstructed`, the one for the area above Timeline Quick
// View. If the stored layout is unreadable or invalid, `out` is left empty
// (no lines).
void layout_read(LangId lang, int index, bool obstructed, Layout *out);

// Draws `text`, the phrase (LANG_PHRASE_MAX bytes), as `layout` says, in
// white. `layout` must come from layout_read(), which checked it. Loads the
// layout's font the first time its size is drawn; it then stays loaded.
void layout_draw(GContext *ctx, const Layout *layout, const char *text);

// Unloads the fonts loaded by layout_draw().
void layout_deinit(void);
