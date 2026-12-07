// SPDX-FileCopyrightText: 2026 arnoudwokke
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "hour.h"
#include "hour_table.h"

#define RULER_MARGIN 8   // pixels left and right of the ruler
#define RULER_UP 11      // the ruler's height above the bottom of the area

// Loaded on first use and kept until the end, as in layout.c.
static GFont s_fonts[HOUR_FONT_COUNT];

static void prv_ruler(GContext *ctx, GRect area, int minute) {
  const int x0 = RULER_MARGIN;
  const int width = area.size.w - 2 * RULER_MARGIN - 1;
  const int y = area.size.h - RULER_UP;
  graphics_context_set_stroke_color(ctx, GColorWhite);
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_draw_line(ctx, GPoint(x0, y), GPoint(x0 + width, y));
  for (int quarter = 0; quarter <= 4; quarter++) {
    const int x = x0 + width * quarter / 4;
    const int half = (quarter == 0 || quarter == 4) ? 6 : 3;
    graphics_draw_line(ctx, GPoint(x, y - half), GPoint(x, y + half));
  }
  graphics_fill_circle(ctx, GPoint(x0 + width * minute / 60, y), 5);
}

void hour_draw(GContext *ctx, GRect area, bool obstructed, int hour, int minute) {
  const HourLayout *l = &HOUR_LAYOUTS[obstructed ? 1 : 0][hour % 12];
  if (!s_fonts[l->font]) {
    s_fonts[l->font] =
        fonts_load_custom_font(resource_get_handle(HOUR_FONT_RESOURCES[l->font]));
  }
  graphics_context_set_text_color(ctx, GColorWhite);
  for (int i = 0; i < l->count; i++) {
    // The baseline is one font size below the top of the box.
    graphics_draw_text(ctx, l->lines[i], s_fonts[l->font],
                       GRect(0, l->baselines[i] - l->size, area.size.w, l->size),
                       GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
  }
  prv_ruler(ctx, area, minute);
}

void hour_deinit(void) {
  for (int i = 0; i < HOUR_FONT_COUNT; i++) {
    if (s_fonts[i]) {
      fonts_unload_custom_font(s_fonts[i]);
      s_fonts[i] = NULL;
    }
  }
}
