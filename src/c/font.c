// SPDX-FileCopyrightText: 2026 Quartz Calibrator
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Layout runs only when the text, font or area changes; drawing then only
// repeats its result. It tries the font's sizes from the largest down, and in
// each size breaks the phrase into lines that fit. Text is measured with the
// firmware's own text measuring, so the sizes match what is drawn.
//
// Types used here: int16_t is a whole number of 16 bits (-32768 to 32767),
// the SDK's type for pixel positions and sizes; int32_t has 32 bits. A GSize
// is a width and height (.w, .h), a GRect a position and a GSize (see main.c).
#include <stdlib.h>  // abs(): a number without its sign, abs(-3) is 3
#include "font.h"
#include "config.h"

// Distance kept from the display edge; on round screens, from the circle.
// PBL_IF_ROUND_ELSE(a, b) is a on round watches and b on the others.
#define PAD PBL_IF_ROUND_ELSE(8, 4)

// Wide enough for any single word or line
#define WIDE 2000

// How often prv_fit() may narrow the lines on a round screen: a limit, so
// that its loop always ends.
#define FIT_PASSES 8

FontId font_from_id(const char *id) {
  for (int i = 0; i < FONT_COUNT; i++) {
    if (strcmp(id, FONT_IDS[i]) == 0) {  // strcmp() returns 0 for equal strings
      return (FontId)i;
    }
  }
  return FONT_COUNT;
}

bool font_has_rsquo(FontId font) {
  return FONT_HAS_RSQUO & (1u << font);
}

// The watch cannot ask which platform it is, so it looks up its display by
// what it can see: size, shape, and whether it has Timeline Quick View.
uint8_t font_valid_mask(LangId lang, GRect screen) {
  for (int i = 0; i < FONT_DISPLAY_COUNT; i++) {
    const FontDisplay *d = &FONT_DISPLAYS[i];
    if (d->w == screen.size.w && d->h == screen.size.h && d->round == PBL_IF_ROUND_ELSE(true, false)
        && d->unobstructed_api == HAS_UNOBSTRUCTED_AREA) {
      return d->valid[lang];
    }
  }
  return FONT_VALID_ANY[lang];
}

// PBL_ROUND is set by the SDK when it compiles for a round watch (chalk,
// gabbro). The code between #if and #endif exists only in those builds.
#if PBL_ROUND
// Whole-number square root: the largest r with r * r <= n. The numbers are
// small (n is at most the radius squared), and this avoids floating point,
// which Pebble apps compute in software, slowly.
static int16_t prv_isqrt(int32_t n) {
  int32_t r = 0;
  while ((r + 1) * (r + 1) <= n) {
    r++;
  }
  return r;
}
#endif

// Usable line width for a text block of height `h` centred in `area`.
static int16_t prv_width(int16_t h, GRect area, GRect screen) {
#if PBL_ROUND
  // The block's corners must stay inside the circle: limit at the row
  // farthest from the centre. By Pythagoras, a row at distance d from the
  // centre of a circle of radius r is 2 * sqrt(r * r - d * d) wide.
  const int16_t radius = screen.size.w / 2 - PAD;
  const int16_t cy = screen.origin.y + screen.size.h / 2;
  const int16_t top = area.origin.y + (area.size.h - h) / 2;
  const int d_top = abs(top - cy);
  const int d_bottom = abs(top + h - cy);
  const int16_t d = d_top > d_bottom ? d_top : d_bottom;  // the larger of the two
  if (d >= radius) {
    return 0;  // the block reaches past the circle: no line fits
  }
  const int16_t chord = 2 * prv_isqrt(radius * radius - d * d);
  const int16_t inset = area.size.w - 2 * PAD;
  return chord < inset ? chord : inset;  // the smaller of the two
#else
  return area.size.w - 2 * PAD;
#endif
}

// Size of `text` laid out without wrapping: its lines are already broken.
static GSize prv_size(const char *text, GFont font) {
  return graphics_text_layout_get_content_size(text, font, GRect(0, 0, WIDE, WIDE),
                                               GTextOverflowModeWordWrap, GTextAlignmentCenter);
}

// Width of text[0..end) on one line: the string is ended at `end` for the
// measurement by writing a '\0' there, then the character is put back.
static int16_t prv_line_width(char *text, char *end, GFont font) {
  const char saved = *end;
  *end = '\0';
  const int16_t width = prv_size(text, font).w;
  *end = saved;
  return width;
}

// Breaks `text` into lines no wider than `width`, greedily and only at
// spaces, by turning the space before a word that does not fit into '\n'.
// False if a single word is wider than `width`. The firmware's own word wrap
// is not used: it also breaks before a hyphen ("vingt" / "-cinq").
//
// The pointers walk through the text: `p` moves forward one character at a
// time (p++), and *p is the character it is on, '\0' at the end. Each turn of
// the outer loop handles one word: skip the spaces before it, find its end,
// then check whether the line up to that end still fits.
static bool prv_wrap(char *text, GFont font, int16_t width) {
  char *line = text;  // start of the current line
  char *p = text;
  while (*p) {
    char *gap = NULL;  // the space before this word; none at the start of the text
    while (*p == ' ') {
      if (p > line) {
        gap = p;
      }
      p++;
    }
    char *word = p;
    while (*p && *p != ' ') {
      p++;
    }
    if (p == word) {
      break;  // only spaces were left: the text ends here
    }
    if (prv_line_width(line, p, font) > width) {
      if (!gap) {
        return false;  // the first word alone is too wide
      }
      *gap = '\n';  // start a new line with this word
      line = word;
      if (prv_line_width(line, p, font) > width) {
        return false;  // this word alone is too wide
      }
    }
  }
  return true;
}

// Lays out `text` in one font size. On a round screen the line width depends
// on the block's height, so narrow it until the block fits its own width.
// On a rectangular screen the first pass always fits or fails.
static bool prv_fit(const char *text, GFont font, GRect area, GRect screen, FontLayout *out) {
  const int16_t max_h = area.size.h - 2 * PAD;
  int16_t width = prv_width(0, area, screen);
  for (int i = 0; i < FIT_PASSES && width > 0; i++) {
    // A fresh copy each pass, as prv_wrap() writes line breaks into it. The
    // copy is ended by hand: strncpy() does not add the '\0' if it runs out of room.
    strncpy(out->text, text, LANG_PHRASE_MAX);
    out->text[LANG_PHRASE_MAX - 1] = '\0';
    if (!prv_wrap(out->text, font, width)) {
      return false;
    }
    const GSize size = prv_size(out->text, font);
    if (size.h > max_h) {
      return false;
    }
    const int16_t room = prv_width(size.h, area, screen);
    if (room >= width) {
      // Lines are centred in the whole area; none is wider than `width`.
      out->box = GRect(area.origin.x, area.origin.y + (area.size.h - size.h) / 2,
                       area.size.w, size.h);
      return true;
    }
    width = room;
  }
  return false;
}

int font_layout(FontId font, const char *text, GRect area, GRect screen, FontLayout *out) {
  // A font with fewer than FONT_SIZES_MAX sizes has NULL after its last one,
  // which ends the loop. System fonts are built into the watch, so getting
  // one costs no memory and needs no freeing. `size` is declared before the
  // loop, not in it, because the loop's result is returned.
  int size = 0;
  for (; size < FONT_SIZES_MAX && FONT_KEYS[font][size]; size++) {
    out->font = fonts_get_system_font(FONT_KEYS[font][size]);
    if (prv_fit(text, out->font, area, screen, out)) {
      return size;
    }
  }
  strncpy(out->text, text, LANG_PHRASE_MAX);
  out->text[LANG_PHRASE_MAX - 1] = '\0';
  out->box = GRect(area.origin.x + PAD, area.origin.y + PAD, area.size.w - 2 * PAD,
                   area.size.h - 2 * PAD);
  return -1;
}

void font_draw(GContext *ctx, const FontLayout *layout) {
  graphics_context_set_text_color(ctx, GColorWhite);
  graphics_draw_text(ctx, layout->text, layout->font, layout->box, GTextOverflowModeWordWrap,
                     GTextAlignmentCenter, NULL);
}
