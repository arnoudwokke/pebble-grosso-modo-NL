// SPDX-FileCopyrightText: 2026 Quartz Calibrator
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A development-only version of the app: tools/fitcheck.py builds it in a
// temporary copy of the project, in place of src/c/main.c. It draws every
// phrase in every language with the face's own layout code (layout.c), one
// phrase per redraw, reads back the pixels, and logs per group of CHUNK
// phrases what was drawn, for tools/fitcheck.py to compare with the layouts
// tools/gen_lang.py computed:
//
//   FITAREA q<0|1> <area height> <screen w> <screen h> run=<FITCHECK_RUN>
//   FIT q<0|1> <lang> <chunk> n=<ink pixels> h=<hash of their places> e=<edge> f=<first>
//   FITDONE q<0|1>
//
// q1 marks a pass with Timeline Quick View shown. e counts the phrases whose
// ink touches the display edge or lies outside the free area; f is the first.
// FITAREA starts each pass, so a second one in the same pass means the app was
// started again (after a crash, the watch restarts it).
#define DEBUG_LOG  // LOG() writes the lines above (config.h)
#include <pebble.h>
#include "config.h"
#include "lang.h"
#include "layout.h"

#define CHUNK 41  // phrases per log line

// A number tools/fitcheck.py gives each build (in config.h), to tell its log
// from that of an earlier build the emulator still starts at boot.
#ifndef FITCHECK_RUN
#define FITCHECK_RUN 0
#endif

static Window *s_window;
static Layer *s_layer;
static int s_step;  // language × phrase: one phrase per redraw
static bool s_obstructed;
static char s_text[LANG_PHRASE_MAX];

typedef struct {
  uint32_t pixels, hash;
  int edge, first;
} Result;

static Result s_result;  // of the current group of CHUNK phrases

static bool prv_ink(GBitmap *fb, GBitmapDataRowInfo row, int x) {
  if (gbitmap_get_format(fb) == GBitmapFormat1Bit) {
    return (row.data[x / 8] >> (x % 8)) & 1;
  }
  return row.data[x] != GColorBlack.argb;
}

// A pixel's place mixed into 32 bits; summed over the ink, so the order of
// the pixels does not matter. tools/fitcheck.py computes the same.
static uint32_t prv_mix(int x, int y) {
  uint32_t v = (uint32_t)x * 65536u + (uint32_t)y;
  v ^= v >> 16;
  v *= 0x7feb352du;
  v ^= v >> 15;
  v *= 0x846ca68bu;
  v ^= v >> 16;
  return v;
}

// Adds the drawn ink to `r`. False if ink touches the display edge (it may
// continue beyond) or lies outside the free area.
static bool prv_scan(GBitmap *fb, GRect area, Result *r) {
  bool inside = true;
  const GRect bounds = gbitmap_get_bounds(fb);
  for (int y = 0; y < bounds.size.h; y++) {
    GBitmapDataRowInfo row = gbitmap_get_data_row_info(fb, y);
    const int max_x = row.max_x < bounds.size.w ? row.max_x : bounds.size.w - 1;
    const bool edge_row = y == 0 || y == bounds.size.h - 1 || y < area.origin.y
                          || y >= area.origin.y + area.size.h;
    for (int x = row.min_x; x <= max_x; x++) {
      if (prv_ink(fb, row, x)) {
        r->pixels++;
        r->hash += prv_mix(x, y);
        if (edge_row || x == row.min_x || x == max_x) {
          inside = false;
        }
      }
    }
  }
  return inside;
}

static GRect prv_area(void) {
#if HAS_UNOBSTRUCTED_AREA
  return layer_get_unobstructed_bounds(window_get_root_layer(s_window));
#else
  return layer_get_bounds(window_get_root_layer(s_window));
#endif
}

static bool prv_is_obstructed(void) {
  return prv_area().size.h < layer_get_bounds(window_get_root_layer(s_window)).size.h;
}

static void prv_next(void *data) {
  layer_mark_dirty(s_layer);
}

static void prv_update(Layer *layer, GContext *ctx) {
  if (s_step >= LANG_COUNT * LANG_PHRASE_COUNT) {
    return;
  }
  const GRect screen = layer_get_bounds(layer);
  const GRect area = prv_area();
  const LangId lang = s_step / LANG_PHRASE_COUNT;
  const int i = s_step % LANG_PHRASE_COUNT;
  const int q = s_obstructed;
  if (s_step == 0) {
    LOG("FITAREA q%d %d %d %d run=%d", q, area.size.h, screen.size.w, screen.size.h,
        FITCHECK_RUN);
  }
  if (i % CHUNK == 0) {
    s_result = (Result){.first = -1};
  }

  Layout layout;
  lang_read_phrase(lang, i, s_text);
  layout_read(lang, i, s_obstructed, &layout);
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, screen, 0, GCornerNone);
  layout_draw(ctx, &layout, s_text);  // exactly as the watch face draws
  GBitmap *fb = graphics_capture_frame_buffer(ctx);
  if (fb) {
    if (!prv_scan(fb, area, &s_result)) {
      s_result.edge++;
      if (s_result.first < 0) {
        s_result.first = i;
      }
    }
    graphics_release_frame_buffer(ctx, fb);
  }

  if (i % CHUNK == CHUNK - 1 || i == LANG_PHRASE_COUNT - 1) {
    LOG("FIT q%d %.2s %d n=%lu h=%lu e=%d f=%d", q, LANG_CODES[lang], i / CHUNK,
        (unsigned long)s_result.pixels, (unsigned long)s_result.hash, s_result.edge,
        s_result.first);
  }
  s_step++;
  if (s_step == LANG_COUNT * LANG_PHRASE_COUNT) {
    LOG("FITDONE q%d", q);
  } else {
    app_timer_register(1, prv_next, NULL);
  }
}

#if HAS_UNOBSTRUCTED_AREA
static void prv_did_change(void *context) {
  s_obstructed = prv_is_obstructed();
  s_step = 0;
  layer_mark_dirty(s_layer);
}
#endif

int main(void) {
  s_window = window_create();
  window_set_background_color(s_window, GColorBlack);
  window_stack_push(s_window, false);
  Layer *root = window_get_root_layer(s_window);
  s_layer = layer_create(layer_get_bounds(root));
  layer_set_update_proc(s_layer, prv_update);
  layer_add_child(root, s_layer);
  s_obstructed = prv_is_obstructed();  // Quick View may already be shown
#if HAS_UNOBSTRUCTED_AREA
  unobstructed_area_service_subscribe((UnobstructedAreaHandlers){.did_change = prv_did_change},
                                      NULL);
#endif
  app_event_loop();
  layer_destroy(s_layer);
  window_destroy(s_window);
  layout_deinit();
}
