// SPDX-FileCopyrightText: 2026 Quartz Calibrator
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Build switches. Release builds leave all of them off. tools/fitcheck.py
// builds a temporary copy of the project with FIT_CHECK switched on.
//
// Lines that start with # are for the preprocessor, which edits the source
// text before the compiler reads it: #define gives a name (a "macro") to a
// piece of text that replaces the name wherever it is used, and #if, #ifdef
// and #ifndef ("if not defined") keep or drop the lines up to their #endif.
// That is how one source builds for seven watches, and how debug code is
// left out of release builds entirely.
#pragma once  // read this file only once per .c file, however often it is included

#include <pebble.h>

// To switch one on, remove the // in front of its #define.
// #define DEBUG_LOG    // APP_LOG output: heap, locale, settings, each phrase shown
// #define LOCALE_TEST  // locale from a fixed list, next one on each accelerometer tap
// #define FIT_CHECK    // measure every phrase in every font instead of showing the time

// PBL_API_EXISTS() expands to defined(), which GCC flags under -Wextra
// (-Wexpansion-to-defined). This is how the SDK means it to be used, so the
// checks live here, with that one warning off.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wexpansion-to-defined"
#if PBL_API_EXISTS(layer_get_unobstructed_bounds)
#define HAS_UNOBSTRUCTED_AREA 1
#else
#define HAS_UNOBSTRUCTED_AREA 0
#endif
#pragma GCC diagnostic pop

#if (defined(FIT_CHECK) || defined(LOCALE_TEST)) && !defined(DEBUG_LOG)
#define DEBUG_LOG
#endif

// LOG("format", values...) writes a line to the app log (`pebble logs`), with
// printf-style placeholders: %d for an int, %s for a string. `...` and
// __VA_ARGS__ pass on however many values it gets. In release builds LOG
// becomes `do { } while (0)`, a statement that does nothing and compiles to
// no code, so logging costs nothing on the watch.
#ifdef DEBUG_LOG
#define LOG(...) APP_LOG(APP_LOG_LEVEL_INFO, __VA_ARGS__)
#else
#define LOG(...) do { } while (0)
#endif
