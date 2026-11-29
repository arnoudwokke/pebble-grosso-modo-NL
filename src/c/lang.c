// SPDX-FileCopyrightText: 2026 Quartz Calibrator
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Resource layout (tools/gen_lang.py): LANG_PHRASE_COUNT uint16 little-endian
// offsets from the start of the resource, then the NUL-terminated UTF-8 phrases.
//
//   bytes 0–1   offset of phrase 0  ─┐
//   bytes 2–3   offset of phrase 1   │ 2 bytes per phrase
//   ...                             ─┘
//   "One o’clock\0Five past one\0..."  the phrases, each ending in '\0'
//
// Resources are files packed into the app and kept in the watch's flash
// memory. Reading one phrase at a time keeps the app's RAM use small.
#include "lang.h"

LangId lang_from_locale(const char *locale) {
  for (int i = 0; i < LANG_COUNT; i++) {
    // Safe for a locale shorter than two letters: its '\0' matches no letter,
    // and && stops at the first comparison that fails, before reading further.
    if (locale[0] == LANG_CODES[i][0] && locale[1] == LANG_CODES[i][1]) {
      return (LangId)i;
    }
  }
  return LANG_EN;
}

// UTF-8 writes U+2019 (’) as three bytes, E2 80 99, and U+0027 (') as one,
// so the text only gets shorter and can be rewritten in place: `s` reads
// ahead, `out` writes behind it. `char` may be signed, so each byte is read
// as uint8_t (0–255) to compare it with 0xE2 and the others. As above, &&
// stops at the first mismatch, so nothing after the '\0' is read.
static void prv_rsquo_to_apostrophe(char *s) {
  char *out = s;
  while (*s) {  // *s is the character s points to; '\0', the end, counts as false
    if ((uint8_t)s[0] == 0xE2 && (uint8_t)s[1] == 0x80 && (uint8_t)s[2] == 0x99) {
      *out++ = '\'';  // write, then move `out` on by one
      s += 3;
    } else {
      *out++ = *s++;
    }
  }
  *out = '\0';
}

// A ResHandle is how the SDK refers to one resource; size_t is the unsigned
// type C uses for sizes in bytes.
void lang_read_phrase(LangId lang, int index, bool font_has_rsquo, char buf[LANG_PHRASE_MAX]) {
  ResHandle res = resource_get_handle(LANG_RESOURCES[lang]);
  uint8_t offset[2];
  resource_load_byte_range(res, 2 * index, offset, sizeof(offset));
  // Little-endian: the low byte comes first. `<< 8` moves the high byte up
  // eight bits (times 256) and `|` combines the two.
  const uint32_t start = offset[0] | (offset[1] << 8);
  // Read up to LANG_PHRASE_MAX bytes, fewer at the end of the resource. The
  // longest phrase fits; any bytes after its '\0' belong to the next phrase
  // and are ignored.
  size_t length = resource_size(res) - start;
  if (length > LANG_PHRASE_MAX) {
    length = LANG_PHRASE_MAX;
  }
  resource_load_byte_range(res, start, (uint8_t *)buf, length);
  buf[LANG_PHRASE_MAX - 1] = '\0';
  if (lang == LANG_EN && !font_has_rsquo) {
    prv_rsquo_to_apostrophe(buf);
  }
}
