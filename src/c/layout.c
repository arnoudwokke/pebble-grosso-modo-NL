// SPDX-FileCopyrightText: 2026 Quartz Calibrator
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Resource layout (tools/gen_lang.py, encode_layouts): a table of 2-byte
// offsets from the start of the resource, one per area, language and phrase,
// in that order; then the records they point to:
//
//   byte 0       font size: an index into LAYOUT_FONT_SIZES
//   byte 1       number of lines
//   per line:    start, length (1 byte each), x, baseline (2 bytes each)
//
// Numbers of two bytes are little-endian: the low byte comes first.
//
// The watch only reads and draws: it never measures text. Every position was
// computed on the computer from the same glyphs (tools/fitcheck.py checks on
// the emulators that the watch draws exactly those pixels).
#include "layout.h"

#define RECORD_HEAD 2  // bytes before the lines
#define RECORD_LINE 6  // bytes per line

// Wide enough that a line never wraps: the layout broke the lines already.
#define WIDE 1000

// The fonts, one per size in LAYOUT_FONT_SIZES; NULL until first drawn.
//
// A font stays loaded until layout_deinit(), even when the next phrase uses
// another size. The firmware keeps part of the last font's glyph index and
// recognises the font by its address. Unloading one font and loading the next
// can give the new font the same address, so the firmware would read glyphs
// at the old font's positions. That draws garbage or stops the app (seen on
// the emery emulator). A loaded font costs only a few dozen bytes; its glyphs
// stay in flash.
static GFont s_fonts[ARRAY_LENGTH(LAYOUT_FONT_SIZES)];

// Two bytes, low byte first, as one signed number: `<< 8` moves the high
// byte up eight bits (times 256) and `|` combines the two.
static int16_t prv_int16(const uint8_t *bytes) {
  return (int16_t)(bytes[0] | (bytes[1] << 8));
}

void layout_read(LangId lang, int index, bool obstructed, Layout *out) {
  ResHandle res = resource_get_handle(RESOURCE_ID_LAYOUT);
  // The record's number in the table. A watch without Quick View layouts
  // (LAYOUT_AREAS 1) uses the full-screen one in every case.
  const int area = (obstructed && LAYOUT_AREAS > 1) ? 1 : 0;
  const int entry = (area * LANG_COUNT + lang) * LANG_PHRASE_COUNT + index;

  uint8_t bytes[RECORD_LINE * LAYOUT_LINES_MAX];
  resource_load_byte_range(res, 2 * entry, bytes, 2);
  const uint32_t offset = bytes[0] | (bytes[1] << 8);

  resource_load_byte_range(res, offset, bytes, RECORD_HEAD);
  out->size = bytes[0];
  // Never more lines than `lines` has room for
  out->line_count = bytes[1] < LAYOUT_LINES_MAX ? bytes[1] : LAYOUT_LINES_MAX;

  resource_load_byte_range(res, offset + RECORD_HEAD, bytes, RECORD_LINE * out->line_count);
  for (int i = 0; i < out->line_count; i++) {
    const uint8_t *b = &bytes[RECORD_LINE * i];  // the address of this line's first byte
    out->lines[i] = (LayoutLine){
      .start = b[0], .length = b[1], .x = prv_int16(&b[2]), .baseline = prv_int16(&b[4]),
    };
  }
}

void layout_draw(GContext *ctx, const Layout *layout, const char *text) {
  // ARRAY_LENGTH() (from the SDK) is the number of elements of an array
  if (layout->size >= ARRAY_LENGTH(LAYOUT_FONT_SIZES)) {
    return;
  }
  if (!s_fonts[layout->size]) {
    // Custom fonts come from the app's resources, made by `pebble build` from
    // the TTF file for each size in package.json.
    s_fonts[layout->size] =
        fonts_load_custom_font(resource_get_handle(LAYOUT_FONT_RESOURCES[layout->size]));
  }
  const GFont font = s_fonts[layout->size];
  const int16_t size = LAYOUT_FONT_SIZES[layout->size];

  graphics_context_set_text_color(ctx, GColorWhite);
  char line[LANG_PHRASE_MAX];
  for (int i = 0; i < layout->line_count; i++) {
    const LayoutLine *l = &layout->lines[i];
    if (l->start + l->length > LANG_PHRASE_MAX - 1) {
      continue;  // would not fit in `line` with its '\0'
    }
    // Copy the line's bytes and end them with '\0', making a C string
    memcpy(line, text + l->start, l->length);
    line[l->length] = '\0';
    // The firmware puts a line's baseline one font size below the top of its
    // box, and the first letter at the box's left edge.
    graphics_draw_text(ctx, line, font, GRect(l->x, l->baseline - size, WIDE, size),
                       GTextOverflowModeWordWrap, GTextAlignmentLeft, NULL);
  }
}

void layout_deinit(void) {
  for (size_t i = 0; i < ARRAY_LENGTH(s_fonts); i++) {
    if (s_fonts[i]) {
      fonts_unload_custom_font(s_fonts[i]);
      s_fonts[i] = NULL;
    }
  }
}
