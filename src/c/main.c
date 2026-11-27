// SPDX-FileCopyrightText: 2026 Quartz Calibrator
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Relaxed time: the time in words, after KDE Plasma's Fuzzy Clock.
//
// Every minute: re-check the watch language (it can change while the face
// runs), compute the phrase index, and lay out and redraw only if the
// phrase, language or font changed. Otherwise a tick costs a few compares.
//
// How a Pebble app runs (start reading here):
//
//   main()  ->  prv_init()        create the window, load the settings, lay
//                                 out the first phrase, ask for events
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
//   font.c      text -> font size and line breaks that fit the screen; drawing
//   config.h    build switches; lang_table.h: tables made by tools/gen_lang.py
// fitcheck.c is a measuring tool, compiled only into development builds.

// #include pastes another file in here. A header (.h) declares what a .c file
// offers: names of functions and types, without their code, so that other
// files can use them. <...> is the Pebble SDK; "..." are this project's files.
#include <pebble.h>
#include "config.h"
#include "fitcheck.h"
#include "font.h"
#include "fuzzy.h"
#include "lang.h"
#include "settings.h"

// A check made by the compiler: the build stops with this message if false.
_Static_assert(FUZZY_PHRASE_COUNT == LANG_PHRASE_COUNT, "fuzzy.h and lang_table.h disagree");

// Everything from here to the matching #endif is the watch face. A FIT_CHECK
// build (config.h) leaves it out and runs the measuring tool instead.
#ifndef FIT_CHECK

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

// A C string is an array of characters that ends with a zero byte, written
// '\0', which marks where the text stops. So two letters need three bytes.
static char s_locale[3];  // first two characters of the system locale
static LangId s_lang;
static int s_phrase;
static FontId s_font;     // the font in use, after the runtime guard
static GRect s_area;      // unobstructed part of the screen
static FontLayout s_layout;  // what prv_draw() draws: font, position, text

#ifdef LOCALE_TEST
// The emulators cannot change their language, so this build takes the
// locale from a list instead, advancing on each tap (`pebble emu-tap`).
// Everything after prv_system_locale() is the release code path.
static const char *const TEST_LOCALES[] = {
  "en_US", "de_DE", "fr_FR", "es_ES", "it_IT", "pt_PT", "zh_CN", "nl_NL",
};
static unsigned s_test_locale;

static const char *prv_system_locale(void) {
  return TEST_LOCALES[s_test_locale];
}

static void prv_tap(AccelAxisType axis, int32_t direction) {
  (void)axis;
  (void)direction;
  s_test_locale = (s_test_locale + 1) % ARRAY_LENGTH(TEST_LOCALES);
  LOG("LOCALE_TEST %s", TEST_LOCALES[s_test_locale]);
}
#else
// The watch's language setting, such as "en_US" or "de_DE".
static const char *prv_system_locale(void) {
  return i18n_get_system_locale();
}
#endif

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

// The saved font if it is offered for this language on this display, else
// the default. The saved choice is kept, so switching back restores it.
//
// `valid` has one bit per font (see lang_table.h). `1u << saved` is a number
// with only bit number `saved` set (1u is an unsigned 1), and `valid & ...`
// is non-zero, so true, if that bit is also set in `valid`.
// `a ? b : c` means: b if a is true, else c.
static FontId prv_font_for(LangId lang) {
  const FontId saved = font_from_id(s_settings.font);
  const uint8_t valid = font_valid_mask(lang, layer_get_bounds(window_get_root_layer(s_window)));
  return saved != FONT_COUNT && (valid & (1u << saved)) ? saved : FONT_DEFAULT;
}

// Reads the current phrase, lays it out, and asks the OS to redraw the
// screen. The drawing itself happens later, in prv_draw().
static void prv_layout(void) {
  char text[LANG_PHRASE_MAX];  // room for the longest phrase in any language
  lang_read_phrase(s_lang, s_phrase, font_has_rsquo(s_font), text);
  // &s_layout is the address of s_layout, so that font_layout() can fill it in.
  const int size = font_layout(s_font, text, s_area, layer_get_bounds(s_layer), &s_layout);
  LOG("SHOW %.2s %d %s size=%d \"%s\"", LANG_CODES[s_lang], s_phrase, FONT_IDS[s_font], size,
      text);
  (void)size;  // only LOG() uses `size`; this keeps release builds free of "unused" warnings
  layer_mark_dirty(s_layer);
}

// Brings the screen up to date for the time `t`. `force`: the settings
// changed (or this is the first call), so recheck everything.
//
// `const struct tm *t`: a pointer to the time, split into fields; `const`
// promises that this function only reads it. t->tm_hour reads the field
// tm_hour of the struct that t points to.
static void prv_refresh(const struct tm *t, bool force) {
  const char *locale = prv_system_locale();
  // strncmp() compares at most 2 characters and returns 0 if they are equal
  if (force || strncmp(locale, s_locale, 2) != 0) {
    strncpy(s_locale, locale, 2);  // s_locale[2] is never written, so stays '\0'
    s_lang = lang_from_locale(locale);
    LOG("LOCALE %s -> %.2s", locale, LANG_CODES[s_lang]);
    force = true;  // the language decides which fonts are allowed
  }
  if (force) {
    s_font = prv_font_for(s_lang);  // only the settings and the language change it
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
// `(void)units_changed;` says that this parameter is not needed.
static void prv_tick(struct tm *tick_time, TimeUnits units_changed) {
  (void)units_changed;
  prv_refresh(tick_time, false);
}

#if HAS_UNOBSTRUCTED_AREA
// After Timeline Quick View has opened or closed: lay out in the new area.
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
// and when the window first appears. It draws what prv_layout() prepared, so
// drawing stays quick. The window's black background is already drawn.
static void prv_draw(Layer *layer, GContext *ctx) {
  (void)layer;
  font_draw(ctx, &s_layout);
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
// before the first refresh, which lays out the first phrase.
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
#ifdef LOCALE_TEST
  accel_tap_service_subscribe(prv_tap);
#endif
  LOG("HEAP free=%u", (unsigned)heap_bytes_free());
}

// The reverse of prv_init(): cancel the events, then free the memory.
static void prv_deinit(void) {
#ifdef LOCALE_TEST
  accel_tap_service_unsubscribe();
#endif
#if HAS_UNOBSTRUCTED_AREA
  unobstructed_area_service_unsubscribe();
#endif
  tick_timer_service_unsubscribe();
  settings_deinit();
  window_destroy(s_window);  // s_layer is freed by prv_window_unload()
}

#endif  // !FIT_CHECK

// Every C program starts in main(). Reaching its end returns 0: success.
int main(void) {
#ifdef FIT_CHECK
  fitcheck_main();
#else
  prv_init();
  app_event_loop();
  prv_deinit();
#endif
}
