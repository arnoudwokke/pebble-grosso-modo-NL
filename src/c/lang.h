// SPDX-FileCopyrightText: 2026 Quartz Calibrator
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Phrase resources: one raw resource per language, read one phrase at a time.
#pragma once

#include <pebble.h>
#include "lang_table.h"

// The language for a locale such as "de_DE": its first two letters, else English.
LangId lang_from_locale(const char *locale);

// Reads phrase `index` of `lang` into `buf`. For English in a font without
// U+2019, every U+2019 becomes U+0027.
//
// C passes an array as the address of its first element, so `buf` points to
// the caller's array, which this function fills in. The size in brackets
// documents how large that array must be; C itself does not check it.
void lang_read_phrase(LangId lang, int index, bool font_has_rsquo, char buf[LANG_PHRASE_MAX]);
