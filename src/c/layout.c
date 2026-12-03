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
//
// layout_read() checks a record completely before handing it out: the size
// index, the number of lines, and that each line lies inside the phrase.
// layout_draw() copies bytes of the phrase by those numbers, so a wrong one
// would read or write memory outside the arrays (C does not check array
// bounds). tools/gen_lang.py never writes a bad record; if one ever reached
// the watch, the phrase would simply not be drawn.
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

// Copies `length` bytes of the resource, from byte `offset` on, into `bytes`.
// resource_load_byte_range() returns how many bytes it copied: fewer than
// asked if the resource ends sooner. False then, and `bytes` must not be used.
static bool prv_load(ResHandle res, uint32_t offset, uint8_t *bytes, size_t length) {
  return resource_load_byte_range(res, offset, bytes, length) == length;
}

void layout_read(LangId lang, int index, bool obstructed, Layout *out) {
  // Start with an empty layout, which draws nothing. Each `return` below
  // leaves it so; only a complete, valid record fills it in.
  *out = (Layout){0};

  ResHandle res = resource_get_handle(RESOURCE_ID_LAYOUT);
  // The record's number in the table. A watch without Quick View layouts
  // (LAYOUT_AREAS 1) uses the full-screen one in every case.
  const int area = (obstructed && LAYOUT_AREAS > 1) ? 1 : 0;
  const int entry = (area * LANG_COUNT + lang) * LANG_PHRASE_COUNT + index;

  uint8_t bytes[RECORD_LINE * LAYOUT_LINES_MAX];
  if (!prv_load(res, 2 * entry, bytes, 2)) {
    return;
  }
  const uint32_t offset = bytes[0] | (bytes[1] << 8);

  if (!prv_load(res, offset, bytes, RECORD_HEAD)) {
    return;
  }
  const uint8_t size = bytes[0];
  const uint8_t line_count = bytes[1];
  // ARRAY_LENGTH() (from the SDK) is the number of elements of an array.
  // || stops at the first true part, so the lines are read only if the
  // first two checks pass.
  if (size >= ARRAY_LENGTH(LAYOUT_FONT_SIZES) || line_count > LAYOUT_LINES_MAX
      || !prv_load(res, offset + RECORD_HEAD, bytes, RECORD_LINE * line_count)) {
    return;
  }
  for (int i = 0; i < line_count; i++) {
    const uint8_t *b = &bytes[RECORD_LINE * i];  // the address of this line's first byte
    // The line's bytes must lie inside the phrase, which has room for
    // LANG_PHRASE_MAX - 1 bytes before its '\0'.
    if (b[0] + b[1] > LANG_PHRASE_MAX - 1) {
      return;
    }
    out->lines[i] = (LayoutLine){
      .start = b[0], .length = b[1], .x = prv_int16(&b[2]), .baseline = prv_int16(&b[4]),
    };
  }
  out->size = size;
  out->line_count = line_count;
}

void layout_draw(GContext *ctx, const Layout *layout, const char *text) {
  // layout_read() checked every number in `layout`, so they are used as they are.
  if (layout->line_count == 0) {
    return;  // nothing to draw, and no font to load for it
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
    // Copy the line's bytes and end them with '\0', making a C string.
    // memcpy(to, from, n) copies n bytes; `text + l->start` is the address
    // l->start bytes after the start of the phrase.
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
