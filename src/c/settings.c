// SPDX-FileCopyrightText: 2026 Quartz Calibrator
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// One versioned struct under one key, written with a single persist_write_data.
// The settings page (src/pkjs/index.js) sends FUZZINESS as an integer and
// FONT as a string ID.
//
// Nothing from outside is trusted: not the stored data, which may be from
// another version or damaged, and not the messages, which other apps on the
// phone can send to this face too. Every value is checked before use, and an
// invalid one is ignored.
#include "settings.h"
#include "config.h"
#include "font.h"
#include "fuzzy.h"

#define SETTINGS_KEY 1      // the settings' key in this app's own storage on the watch
#define SETTINGS_VERSION 1  // change it when Settings changes, to ignore older data

// What is stored: the settings, after a version number.
typedef struct {
  uint8_t version;
  Settings settings;
} StoredSettings;

static Settings *s_settings;              // main.c's settings, kept up to date here
static SettingsChangedHandler s_changed;  // main.c's function to call after a change

// settings->font reaches a field through a pointer (see main.c, prv_refresh).
// strncpy() copies the ID and fills the rest of the array with '\0'. It
// would leave out the closing '\0' if the ID filled the whole array, but no
// ID can: FONT_ID_MAX is the length of the longest one.
static void prv_defaults(Settings *settings) {
  settings->fuzziness = FUZZY_LEVEL_DEFAULT;
  strncpy(settings->font, FONT_IDS[FONT_DEFAULT], sizeof(settings->font));
}

static bool prv_valid_level(int32_t level) {
  return level >= FUZZY_LEVEL_MIN && level <= FUZZY_LEVEL_MAX;
}

static void prv_load(Settings *settings) {
  StoredSettings stored;
  // persist_read_data() returns the number of bytes read, or a negative
  // number if nothing is stored under the key. sizeof(stored) is the size of
  // `stored` in bytes, as an unsigned (never negative) number. The (int)
  // turns it into a signed one: C would otherwise turn the negative result
  // into a huge unsigned number before comparing, a classic C trap.
  if (persist_read_data(SETTINGS_KEY, &stored, sizeof(stored)) == (int)sizeof(stored)
      && stored.version == SETTINGS_VERSION) {
    stored.settings.font[FONT_ID_MAX] = '\0';  // end the string before reading it as one
    if (prv_valid_level(stored.settings.fuzziness)
        && font_from_id(stored.settings.font) != FONT_COUNT) {
      *settings = stored.settings;  // copies the whole struct
      return;
    }
  }
  prv_defaults(settings);
}

static void prv_save(const Settings *settings) {
  const StoredSettings stored = {.version = SETTINGS_VERSION, .settings = *settings};
  persist_write_data(SETTINGS_KEY, &stored, sizeof(stored));
}

// Reads an integer from the phone into `*out`. The SDK sends integers as 1, 2
// or 4 bytes, signed (TUPLE_INT) or not (TUPLE_UINT); `length` says how many.
// False for anything else, so that nothing beyond the value is ever read.
// (A C function returns one value; `*out = ...` stores a second one in the
// caller's variable, whose address the caller passed as `out`.)
//
// `switch` jumps to the `case` that equals t->length, or to `default` if none
// does; `break` leaves the switch. t->value is a union: the same bytes,
// readable as any of several types (int8, uint16, ...); t->type and
// t->length say which reading is the right one.
static bool prv_read_int(const Tuple *t, int32_t *out) {
  const bool sign = t->type == TUPLE_INT;
  if (!sign && t->type != TUPLE_UINT) {
    return false;
  }
  switch (t->length) {
    case 1: *out = sign ? t->value->int8 : t->value->uint8; break;
    case 2: *out = sign ? t->value->int16 : t->value->uint16; break;
    case 4: *out = sign ? t->value->int32 : (int32_t)t->value->uint32; break;
    default: return false;
  }
  return true;
}

// True if `t` holds a string that ends inside the message. The SDK sends a
// string with its closing '\0', counted in `length`. Without this check, a
// string with no '\0' would make strcmp() read on past the end of the message.
static bool prv_is_cstring(const Tuple *t) {
  if (t->type != TUPLE_CSTRING || t->length == 0) {
    return false;
  }
  const char *s = t->value->cstring;
  return s[t->length - 1] == '\0';  // the last byte of the value
}

// Called by the OS when a message from the phone has arrived. The message is
// a set of key/value pairs ("tuples"); MESSAGE_KEY_FUZZINESS and
// MESSAGE_KEY_FONT are numbered by the SDK from "messageKeys" in package.json.
// dict_find() returns NULL if the message has no such key. && stops at the
// first false part, so the functions after `t &&` never get a NULL.
static void prv_inbox_received(DictionaryIterator *iter, void *context) {
  (void)context;
  Settings next = *s_settings;  // a copy to change, compared with the current one below
  const Tuple *t = dict_find(iter, MESSAGE_KEY_FUZZINESS);
  int32_t level;
  if (t && prv_read_int(t, &level) && prv_valid_level(level)) {
    next.fuzziness = level;
  }
  t = dict_find(iter, MESSAGE_KEY_FONT);
  if (t && prv_is_cstring(t)) {
    const FontId font = font_from_id(t->value->cstring);
    if (font != FONT_COUNT) {
      // copied from the app's own table: the message's bytes are not kept
      strncpy(next.font, FONT_IDS[font], sizeof(next.font));
    }
  }
  LOG("SETTINGS fuzziness=%d font=%s", next.fuzziness, next.font);
  if (next.fuzziness != s_settings->fuzziness || strcmp(next.font, s_settings->font) != 0) {
    *s_settings = next;
    prv_save(s_settings);
    s_changed();
  }
}

void settings_init(Settings *settings, SettingsChangedHandler changed) {
  s_settings = settings;
  s_changed = changed;
  prv_load(settings);
  // The callback is registered before the inbox opens, so no message is missed.
  app_message_register_inbox_received(prv_inbox_received);
  // The inbox has room for exactly the two values the settings page sends: a
  // 4-byte integer and the longest font ID with its '\0'. The OS rejects any
  // larger message. The face sends nothing, so its outbox is 0 bytes.
  app_message_open(dict_calc_buffer_size(2, sizeof(int32_t), FONT_ID_MAX + 1), 0);
}

void settings_deinit(void) {
  app_message_deregister_callbacks();
}
