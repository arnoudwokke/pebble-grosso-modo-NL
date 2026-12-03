// SPDX-FileCopyrightText: 2026 Quartz Calibrator
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Phrase resources: one raw resource per language, read one phrase at a time.
#pragma once

#include <pebble.h>
#include "lang_table.h"

// The language for a locale such as "de_DE": its first two letters, else English.
LangId lang_from_locale(const char *locale);

// Reads phrase `index` of `lang` into `buf`, as UTF-8 text ending in '\0'.
//
// C passes an array as the address of its first element, so `buf` points to
// the caller's array, which this function fills in. The size in brackets
// documents how large that array must be; C itself does not check it.
void lang_read_phrase(LangId lang, int index, char buf[LANG_PHRASE_MAX]);
