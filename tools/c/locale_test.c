// SPDX-FileCopyrightText: 2026 Quartz Calibrator
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A development-only addition to the app: `tools/fitcheck.py --locale-test`
// builds the face with it, in a temporary copy of the project. The emulators
// cannot change their language, so this build takes the locale from a list
// instead, advancing on each tap (`pebble emu-tap`); the face picks it up at
// its next minute tick. The copy's config.h turns the face's call of
// i18n_get_system_locale() into a call of locale_test_get(), so everything
// after it is the release code path.
#include <pebble.h>
#include "config.h"

static const char *const LOCALES[] = {
  "en_US", "de_DE", "fr_FR", "es_ES", "it_IT", "pt_PT", "zh_CN", "nl_NL",
};
static unsigned s_index;
static bool s_listening;

static void prv_tap(AccelAxisType axis, int32_t direction) {
  (void)axis;       // which way the watch was tapped does not matter
  (void)direction;
  s_index = (s_index + 1) % ARRAY_LENGTH(LOCALES);
  LOG("LOCALE_TEST %s", LOCALES[s_index]);
}

const char *locale_test_get(void) {
  if (!s_listening) {  // the first call comes from the face's init
    accel_tap_service_subscribe(prv_tap);
    s_listening = true;
  }
  return LOCALES[s_index];
}
