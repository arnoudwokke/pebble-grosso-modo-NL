// SPDX-FileCopyrightText: 2026 Quartz Calibrator
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A development-only version of the app: tools/fitcheck.py builds it in a
// temporary copy of the project, in place of src/c/main.c. For every language
// and font, it lays out all phrases with the face's own layout code, draws
// them, and checks the drawn pixels: nothing may touch the edge of the
// visible display or fall outside the unobstructed area. Logs one line per
// language and font, read by tools/fitcheck.py:
//
//   FITAREA q<0|1> <x> <y> <w> <h> <screen w> <screen h> <round> <api> <heap>
//   FIT q<0|1> <lang> <font> f=<fails> c=<clipped> i=<first failing phrase> s=<per size>
//   FITDONE q<0|1>
//
// q1 marks a pass with the screen obstructed (Timeline Quick View).
//
// SHOWCASE (defined by tools/fitcheck.py for tools/previews.py): instead,
// shows the phrases listed in showcase.h, one per accelerometer tap, logging
// "SHOT <n>" when each is on screen.
#define DEBUG_LOG  // LOG() writes the lines above (config.h)
#include <pebble.h>
#include "config.h"
#include "font.h"
#include "lang.h"

#define CHUNK 41  // phrases per redraw, to keep each redraw short


static Window *s_window;
static Layer *s_layer;
static int s_step;  // language × font × chunk
static bool s_obstructed;
static char s_text[LANG_PHRASE_MAX];

static bool prv_ink(GBitmap *fb, GBitmapDataRowInfo row, int x) {
  if (gbitmap_get_format(fb) == GBitmapFormat1Bit) {
    return (row.data[x / 8] >> (x % 8)) & 1;
  }
  return row.data[x] != GColorBlack.argb;
}

// False if any drawn pixel touches the display edge (it may continue beyond)
// or lies outside the unobstructed area.
static bool prv_ink_inside(GBitmap *fb, GRect area) {
  const GRect bounds = gbitmap_get_bounds(fb);
  for (int y = 0; y < bounds.size.h; y++) {
    GBitmapDataRowInfo row = gbitmap_get_data_row_info(fb, y);
    const int max_x = row.max_x < bounds.size.w ? row.max_x : bounds.size.w - 1;
    const bool edge_row = y == 0 || y == bounds.size.h - 1 || y < area.origin.y
                          || y >= area.origin.y + area.size.h;
    if (edge_row) {
      for (int x = row.min_x; x <= max_x; x++) {
        if (prv_ink(fb, row, x)) {
          return false;
        }
      }
    } else if (prv_ink(fb, row, row.min_x) || prv_ink(fb, row, max_x)) {
      return false;
    }
  }
  return true;
}

static GRect prv_area(void) {
#if HAS_UNOBSTRUCTED_AREA
  return layer_get_unobstructed_bounds(window_get_root_layer(s_window));
#else
  return layer_get_bounds(window_get_root_layer(s_window));
#endif
}

static void prv_draw(GContext *ctx, GRect screen, const FontLayout *layout) {
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, screen, 0, GCornerNone);
  font_draw(ctx, layout);  // exactly as the watch face draws
}

#ifdef SHOWCASE
typedef struct {
  LangId lang;
  FontId font;
  int phrase;
} ShowcaseItem;

#include "showcase.h"  // static const ShowcaseItem SHOWCASE_ITEMS[] = {...};

static void prv_update(Layer *layer, GContext *ctx) {
  const GRect screen = layer_get_bounds(layer);
  const ShowcaseItem *item = &SHOWCASE_ITEMS[s_step % ARRAY_LENGTH(SHOWCASE_ITEMS)];
  lang_read_phrase(item->lang, item->phrase, font_has_rsquo(item->font), s_text);
  FontLayout layout;
  const int size = font_layout(item->font, s_text, prv_area(), screen, &layout);
  prv_draw(ctx, screen, &layout);
  LOG("SHOT %d %.2s %s %d size=%d", s_step, LANG_CODES[item->lang], FONT_IDS[item->font],
      item->phrase, size);
}

static void prv_tap(AccelAxisType axis, int32_t direction) {
  s_step++;
  layer_mark_dirty(s_layer);
}

static void prv_start(void) {
  accel_tap_service_subscribe(prv_tap);
}

#else  // the measurement

typedef struct {
  int fails, clipped, first;
  int sizes[FONT_SIZES_MAX];
} Result;

static Result s_result;

static void prv_next(void *data) {
  layer_mark_dirty(s_layer);
}

static void prv_update(Layer *layer, GContext *ctx) {
  const int chunks = (LANG_PHRASE_COUNT + CHUNK - 1) / CHUNK;
  if (s_step >= LANG_COUNT * FONT_COUNT * chunks) {
    return;
  }
  const GRect screen = layer_get_bounds(layer);
  const GRect area = prv_area();
  const LangId lang = s_step / (FONT_COUNT * chunks);
  const FontId font = (s_step / chunks) % FONT_COUNT;
  const int chunk = s_step % chunks;
  const int q = s_obstructed;

  if (s_step == 0) {
    LOG("FITAREA q%d %d %d %d %d %d %d %d %d %d", q, area.origin.x, area.origin.y,
        area.size.w, area.size.h, screen.size.w, screen.size.h, PBL_IF_ROUND_ELSE(1, 0),
        HAS_UNOBSTRUCTED_AREA, (int)heap_bytes_free());
  }
  if (chunk == 0) {
    s_result = (Result){.first = -1};
  }

  for (int i = chunk * CHUNK; i < (chunk + 1) * CHUNK && i < LANG_PHRASE_COUNT; i++) {
    lang_read_phrase(lang, i, font_has_rsquo(font), s_text);
    FontLayout layout;
    const int size = font_layout(font, s_text, area, screen, &layout);
    bool ok = size >= 0;
    if (ok) {
      s_result.sizes[size]++;
      prv_draw(ctx, screen, &layout);
      GBitmap *fb = graphics_capture_frame_buffer(ctx);
      if (fb) {
        ok = prv_ink_inside(fb, area);
        graphics_release_frame_buffer(ctx, fb);
      }
      if (!ok) {
        s_result.clipped++;
      }
    }
    if (!ok) {
      s_result.fails++;
      if (s_result.first < 0) {
        s_result.first = i;
      }
    }
  }

  if (chunk == chunks - 1) {
    const int *s = s_result.sizes;
    LOG("FIT q%d %.2s %s f=%d c=%d i=%d s=%d,%d,%d,%d", q, LANG_CODES[lang],
        FONT_IDS[font], s_result.fails, s_result.clipped, s_result.first, s[0],
        FONT_SIZES_MAX > 1 ? s[1] : 0, FONT_SIZES_MAX > 2 ? s[2] : 0,
        FONT_SIZES_MAX > 3 ? s[3] : 0);
  }
  s_step++;
  if (s_step == LANG_COUNT * FONT_COUNT * chunks) {
    LOG("FITDONE q%d", q);
  } else {
    app_timer_register(1, prv_next, NULL);
  }
}

#if HAS_UNOBSTRUCTED_AREA
static void prv_did_change(void *context) {
  const GRect full = layer_get_bounds(window_get_root_layer(s_window));
  const GRect area = prv_area();
  s_obstructed = !grect_equal(&full, &area);
  s_step = 0;
  layer_mark_dirty(s_layer);
}
#endif

static void prv_start(void) {
#if HAS_UNOBSTRUCTED_AREA
  unobstructed_area_service_subscribe((UnobstructedAreaHandlers){.did_change = prv_did_change},
                                      NULL);
#endif
}

#endif  // SHOWCASE

int main(void) {
  s_window = window_create();
  window_set_background_color(s_window, GColorBlack);
  window_stack_push(s_window, false);
  Layer *root = window_get_root_layer(s_window);
  s_layer = layer_create(layer_get_bounds(root));
  layer_set_update_proc(s_layer, prv_update);
  layer_add_child(root, s_layer);
  prv_start();
  app_event_loop();
  layer_destroy(s_layer);
  window_destroy(s_window);
}
