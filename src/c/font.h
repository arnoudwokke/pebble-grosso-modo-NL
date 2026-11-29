// SPDX-FileCopyrightText: 2026 Quartz Calibrator
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Font choices and text layout.
#pragma once

#include <pebble.h>
#include "lang_table.h"

// Everything needed to draw a phrase: computed once, drawn as often as needed.
typedef struct {
  GFont font;                  // the font in the chosen size (a handle the SDK gives out)
  GRect box;                   // where to draw, centred in the area
  char text[LANG_PHRASE_MAX];  // the phrase with '\n' at the chosen line breaks
} FontLayout;

// The FontId for a stable ID such as "gothic_bold", or FONT_COUNT if unknown.
FontId font_from_id(const char *id);

bool font_has_rsquo(FontId font);

// Fonts offered for `lang` on this display, as a bitmask of FontId.
uint8_t font_valid_mask(LangId lang, GRect screen);

// Lays out `text` in `area` (the unobstructed part of `screen`), inset from
// the edge and centred, in the largest size of `font` that fits. Lines break
// only at spaces (never at a hyphen or U+00A0), so no word is split. Returns
// that size's index (0 = largest), or -1 if no size fits; `out` then holds
// the unwrapped text in the smallest size.
int font_layout(FontId font, const char *text, GRect area, GRect screen, FontLayout *out);

// Draws a layout from font_layout(), white on whatever is behind it.
void font_draw(GContext *ctx, const FontLayout *layout);
