// SPDX-FileCopyrightText: 2026 arnoudwokke
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "hour.h"

#define RULER_MARGIN 8   // pixels left and right of the ruler
#define RULER_UP 11      // the ruler's height above the bottom of the area

// One picture per hour (tools/gen_hour.py): for the full screen and for the
// area above Timeline Quick View. [area][hour % 12]
static const uint32_t PICTURES[2][12] = {{
  RESOURCE_ID_HOUR_FULL_0, RESOURCE_ID_HOUR_FULL_1, RESOURCE_ID_HOUR_FULL_2, RESOURCE_ID_HOUR_FULL_3,
  RESOURCE_ID_HOUR_FULL_4, RESOURCE_ID_HOUR_FULL_5, RESOURCE_ID_HOUR_FULL_6, RESOURCE_ID_HOUR_FULL_7,
  RESOURCE_ID_HOUR_FULL_8, RESOURCE_ID_HOUR_FULL_9, RESOURCE_ID_HOUR_FULL_10, RESOURCE_ID_HOUR_FULL_11
}, {
  RESOURCE_ID_HOUR_QUICK_0, RESOURCE_ID_HOUR_QUICK_1, RESOURCE_ID_HOUR_QUICK_2, RESOURCE_ID_HOUR_QUICK_3,
  RESOURCE_ID_HOUR_QUICK_4, RESOURCE_ID_HOUR_QUICK_5, RESOURCE_ID_HOUR_QUICK_6, RESOURCE_ID_HOUR_QUICK_7,
  RESOURCE_ID_HOUR_QUICK_8, RESOURCE_ID_HOUR_QUICK_9, RESOURCE_ID_HOUR_QUICK_10, RESOURCE_ID_HOUR_QUICK_11
}};

// 13:30 to 13:37: [area][minutes left to 13:37]
#define LEET_HOUR 13
#define LEET_MINUTE 37
#define LEET_FROM 30
static const uint32_t LEET[2][LEET_MINUTE - LEET_FROM + 1] = {{
  RESOURCE_ID_HOUR_FULL_LEET0, RESOURCE_ID_HOUR_FULL_LEET1, RESOURCE_ID_HOUR_FULL_LEET2, RESOURCE_ID_HOUR_FULL_LEET3,
  RESOURCE_ID_HOUR_FULL_LEET4, RESOURCE_ID_HOUR_FULL_LEET5, RESOURCE_ID_HOUR_FULL_LEET6, RESOURCE_ID_HOUR_FULL_LEET7
}, {
  RESOURCE_ID_HOUR_QUICK_LEET0, RESOURCE_ID_HOUR_QUICK_LEET1, RESOURCE_ID_HOUR_QUICK_LEET2, RESOURCE_ID_HOUR_QUICK_LEET3,
  RESOURCE_ID_HOUR_QUICK_LEET4, RESOURCE_ID_HOUR_QUICK_LEET5, RESOURCE_ID_HOUR_QUICK_LEET6, RESOURCE_ID_HOUR_QUICK_LEET7
}};

static GBitmap *s_picture;      // the picture in memory, if any
static uint32_t s_resource;     // which one it is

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
  const int a = obstructed ? 1 : 0;
  const bool leet = hour == LEET_HOUR && minute >= LEET_FROM && minute <= LEET_MINUTE;
  const uint32_t resource = leet ? LEET[a][LEET_MINUTE - minute] : PICTURES[a][hour % 12];
  if (!s_picture || resource != s_resource) {
    hour_deinit();
    s_picture = gbitmap_create_with_resource(resource);
    s_resource = resource;
  }
  if (s_picture) {
    graphics_draw_bitmap_in_rect(ctx, s_picture, gbitmap_get_bounds(s_picture));
  }
  prv_ruler(ctx, area, minute);
}

void hour_deinit(void) {
  if (s_picture) {
    gbitmap_destroy(s_picture);
    s_picture = NULL;
  }
}
