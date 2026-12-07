// SPDX-FileCopyrightText: 2026 Quartz Calibrator
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Grosso Modo: the time in words, after KDE Plasma's Fuzzy Clock.
//
// Every minute: re-check the watch language (it can change while the face
// runs), compute the phrase index, and read and redraw the phrase only if the
// phrase or the language changed. Otherwise a tick costs a few compares. When
// Timeline Quick View opens or closes, the phrase is redrawn in the new free
// area.
//
// How a Pebble app runs (start reading here):
//
//   main()  ->  prv_init()        create the window, load the settings, read
//                                 the first phrase, ask for events
//           ->  app_event_loop()  sleep until the OS has an event, call the
//                                 function registered for it, sleep again;
//                                 returns when the user leaves the face
//           ->  prv_deinit()      cancel the events, free what init created
//
// The functions registered for events are "callbacks": the OS calls them,
// this file never does. Here they are prv_tick() (every minute),
// prv_area_changed() (Timeline Quick View opened or closed),
// prv_inbox_received() in settings.c (new settings from the phone), and
// prv_draw() (the OS wants the screen drawn).
//
// The other files, in the order this one uses them:
//   settings.c  the user's choices: load, save, receive from the phone
//   fuzzy.c     time -> number of the phrase to show
//   lang.c      phrase number -> text, in the watch's language
//   layout.c    phrase number -> font size, lines and their places; drawing
//   config.h    build switches; lang_table.h: tables made by tools/gen_lang.py
// Development-only versions of the app (a drawing check, a locale test) are
// not here: they are in tools/c/, and tools/fitcheck.py builds them.

// #include pastes another file in here. A header (.h) declares what a .c file
// offers: names of functions and types, without their code, so that other
// files can use them. <...> is the Pebble SDK; "..." are this project's files.
#include <pebble.h>
#include "config.h"
#include "fuzzy.h"
#include "hour.h"
#include "lang.h"
#include "layout.h"
#include "settings.h"

// A check made by the compiler: the build stops with this message if false.
_Static_assert(FUZZY_PHRASE_COUNT == LANG_PHRASE_COUNT, "fuzzy.h and lang_table.h disagree");

// The app's state. Outside a function, `static` means "private to this file":
// no other .c file can use these names. Such variables live as long as the
// app, and start out as zero (numbers), NULL (pointers) or empty (strings).
// The s_ prefix marks them; a prv_ prefix marks a private function.
//
// `Window *` is a pointer: not the window itself, but its address in memory.
// window_create() makes the window and returns that address.
static Window *s_window;
static Layer *s_layer;        // the drawing surface that fills the window
static Settings s_settings;   // the user's choices, kept up to date by settings.c

static LangId s_lang;         // the language shown (LangId: see lang_table.h)
static int s_hour, s_minute;  // the time, for the per-hour level
static int s_phrase;          // the number of the phrase shown (see fuzzy.h)
// A GRect is a rectangle in pixels: .origin (x and y of its top-left corner)
// and .size (w and h). x grows to the right, y grows downwards.
static GRect s_area;          // unobstructed part of the screen

// A C string is an array of characters (`char`) that ends with a zero byte,
// written '\0', which marks where the text stops: "Lunch" takes six bytes.
static char s_text[LANG_PHRASE_MAX];  // the phrase shown, room for the longest one
static Layout s_layout;               // its size, lines and their places

// The part of the screen not covered by Timeline Quick View (a preview of the
// next calendar event that the OS can slide over the bottom of the screen).
// aplite has no such feature; #if picks the right call when compiling.
static GRect prv_unobstructed_area(void) {
  Layer *root = window_get_root_layer(s_window);
#if HAS_UNOBSTRUCTED_AREA
  return layer_get_unobstructed_bounds(root);
#else
  return layer_get_bounds(root);
#endif
}

// Reads the current phrase and its layout, and asks the OS to redraw the
// screen. The drawing itself happens later, in prv_draw().
//
// The layout depends on the free area: there is one for the full screen and
// one for the area above Timeline Quick View. While Quick View covers part of
// the screen, the free area is less high than the screen.
static void prv_layout(void) {
  lang_read_phrase(s_lang, s_phrase, s_text);
  const bool obstructed = s_area.size.h < layer_get_bounds(s_layer).size.h;
  // &s_layout is the address of s_layout, so that layout_read() can fill it in.
  layout_read(s_lang, s_phrase, obstructed, &s_layout);
  LOG("SHOW %.2s %d %dpx %d lines \"%s\"", LANG_CODES[s_lang], s_phrase,
      LAYOUT_FONT_SIZES[s_layout.size], s_layout.line_count, s_text);
  layer_mark_dirty(s_layer);
}

// Brings the screen up to date for the time `t`. `force` (a bool: true or
// false) is true when the settings changed or this is the first call, so
// that everything is checked again.
//
// `const struct tm *t`: a pointer to the time, split into fields; `const`
// promises that this function only reads it. t->tm_hour reads the field
// tm_hour of the struct that t points to.
//
// Most minutes nothing changes, and this function then costs only a little
// arithmetic: reading and drawing a phrase happen only when it changes.
static void prv_refresh(const struct tm *t, bool force) {
  // This fork always speaks Dutch, whatever the watch's language is.
  const LangId lang = LANG_NL;
  if (force || lang != s_lang) {
    LOG("LANGUAGE %.2s", LANG_CODES[lang]);
    s_lang = lang;
    force = true;  // a new language: read the phrase again below
  }
  if (s_settings.fuzziness == SETTINGS_LEVEL_HOUR) {
    // The ruler moves every minute.
    if (force || t->tm_min != s_minute || t->tm_hour != s_hour) {
      s_hour = t->tm_hour;
      s_minute = t->tm_min;
      layer_mark_dirty(s_layer);
    }
    return;
  }
  const int phrase = fuzzy_phrase_index(s_settings.fuzziness, t->tm_hour, t->tm_min, t->tm_wday);
  if (force || phrase != s_phrase) {
    s_phrase = phrase;
    prv_layout();
  }
}

// time(NULL) is the current time as seconds since 1970; localtime() splits
// it into hours, minutes, weekday and so on, in the watch's time zone.
static void prv_refresh_now(void) {
  const time_t now = time(NULL);
  prv_refresh(localtime(&now), true);
}

// Called by the OS at the start of every minute, with the new time.
// `units_changed` says which units changed (minute, hour, day, ...); it is
// not needed here, and `(void)units_changed;` says so.
static void prv_tick(struct tm *tick_time, TimeUnits units_changed) {
  (void)units_changed;
  prv_refresh(tick_time, false);
}

#if HAS_UNOBSTRUCTED_AREA
// After Timeline Quick View has opened or closed: use the layout for the new area.
static void prv_area_changed(void *context) {
  (void)context;
  const GRect area = prv_unobstructed_area();
  if (!grect_equal(&area, &s_area)) {
    s_area = area;
    prv_layout();
  }
}
#endif

// Called by the OS whenever s_layer has to be drawn: after layer_mark_dirty(),
// and when the window first appears. The window's black background is
// already drawn. `ctx`, the graphics context, is what every drawing call
// needs: it says where the drawing goes and holds settings such as the text
// colour.
static void prv_draw(Layer *layer, GContext *ctx) {
  (void)layer;
  if (s_settings.fuzziness == SETTINGS_LEVEL_HOUR) {
    const bool obstructed = s_area.size.h < layer_get_bounds(s_layer).size.h;
    hour_draw(ctx, s_area, obstructed, s_hour, s_minute);
    return;
  }
  layout_draw(ctx, &s_layout, s_text);
}

// Called while window_stack_push() puts the window on screen. layer_create()
// takes memory that the app has to give back with layer_destroy(): every
// _create() in this app has its _destroy(), in the unload or deinit function.
static void prv_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  s_layer = layer_create(layer_get_bounds(root));
  layer_set_update_proc(s_layer, prv_draw);
  layer_add_child(root, s_layer);
  s_area = prv_unobstructed_area();
}

static void prv_window_unload(Window *window) {
  (void)window;
  layer_destroy(s_layer);
}

// The order matters: the window (and so s_layer) and the settings must exist
// before the first refresh, which reads the first phrase.
static void prv_init(void) {
  s_window = window_create();
  window_set_background_color(s_window, GColorBlack);
  // (WindowHandlers){...} writes a struct in place, filling in the fields
  // named. A function's name without () passes the function itself, for the
  // OS to call later: these are the callbacks.
  window_set_window_handlers(s_window, (WindowHandlers){
    .load = prv_window_load,
    .unload = prv_window_unload,
  });
  window_stack_push(s_window, false);  // false: no slide-in animation

  settings_init(&s_settings, prv_refresh_now);
  prv_refresh_now();
  // MINUTE_UNIT: wake once a minute, not every second, to save the battery
  tick_timer_service_subscribe(MINUTE_UNIT, prv_tick);
#if HAS_UNOBSTRUCTED_AREA
  unobstructed_area_service_subscribe((UnobstructedAreaHandlers){
    .did_change = prv_area_changed,
  }, NULL);
#endif
  LOG("HEAP free=%u", (unsigned)heap_bytes_free());
}

// The reverse of prv_init(): cancel the events, then free the memory.
static void prv_deinit(void) {
#if HAS_UNOBSTRUCTED_AREA
  unobstructed_area_service_unsubscribe();
#endif
  tick_timer_service_unsubscribe();
  settings_deinit();
  window_destroy(s_window);  // s_layer is freed by prv_window_unload()
  layout_deinit();           // the fonts
  hour_deinit();
}

// Every C program starts in main(). Reaching its end returns 0: success.
int main(void) {
  prv_init();
  app_event_loop();
  prv_deinit();
}
