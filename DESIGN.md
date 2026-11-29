<!--
SPDX-FileCopyrightText: 2026 Quartz Calibrator
SPDX-License-Identifier: AGPL-3.0-or-later
-->
# Relaxed time — design

The decisions behind the watch face and the reasons for them. The original
plan, with its research notes, measurements and design-phase screenshots, is
in git history (`PLAN.md` and `docs/plan/`).

## Behaviour

`fuzzy_phrase_index()` in `src/c/fuzzy.c` is a direct port of `timeString()`
in KDE's `FuzzyClock.qml` (kdeplasma-addons `d3f81320`). It returns a phrase
index, laid out as the QML's 164 `i18nc()` calls: 0–143 the hours (12 × 12),
144–151 meals, 152–159 parts of the day, 160–163 parts of the week. The QML
divides in floating point and floors; C integer division gives the same
results for these non-negative values. `tests/reference.py` is a line-by-line
Python port of the QML, and the C is tested against it for every minute of
every weekday at every level (50,400 cases).

The face checks the time once a minute at every level (`MINUTE_UNIT`) and
redraws only when the phrase, language, font or free screen area changes.

## Language

- The first two letters of `i18n_get_system_locale()`: `en`, `fr`, `de`, `es`,
  `it` or `pt`; any other language shows English.
- The locale is checked again on every minute tick. The language can change
  while the face runs: the SDK says so (comment on `i18n_get_system_locale`),
  and in PebbleOS a language change from the phone relaunches nothing
  (`PEBBLE_LANGUAGE_CHANGE_EVENT` is handled only by the alarm service).
- The emulators cannot change their language, so `tools/fitcheck.py
  --locale-test` builds the face with a locale that changes on each
  `pebble emu-tap` (`tools/c/locale_test.c`). Everything after that one call
  is the release code. A check on a real watch is still worthwhile.
- KDE's translations are used as they are, quirks included: French “Milieu
  de semaine ” ends in a space, French “Weekend !” has a no-break space, and
  German uses “Zweites Frühstück” for both “Second Breakfast” and
  “Elevenses”.

## Phrase storage

- **Source**: `resources/lang/<lang>.json`, the 164 phrases in the order of
  the phrase index, one per line (phrase N on line N + 2), so a line says the
  same in every language. They were copied on 2026-11-29 from
  `FuzzyClock.qml` and its five translation files at kdeplasma-addons
  `d3f81320`, without changes; the copyright lines of KDE's authors and
  translators are in `REUSE.toml`. JSON rather than plain lines keeps the
  French quirks above intact: the trailing space is inside quotes, and the
  no-break space is written `\u00a0`, so that it is visible.
- **On the watch**: one raw resource per language,
  `resources/lang/<lang>.bin`: 164 little-endian uint16 offsets, then the
  NUL-terminated UTF-8 phrases. The face reads one phrase at a time (at most
  `LANG_PHRASE_MAX`, 32 bytes). The six files take 19 KB; compiled into the
  app they would live in RAM, and the original Pebble (aplite) has 24 KB in
  all.
- `tools/gen_lang.py` writes the `.bin` files, `src/c/lang_table.h` and
  `src/pkjs/tables.js`. The outputs are committed, so a build needs no
  Python.
- **Changing a phrase**: run `tools/gen_lang.py`, measure again
  (`tools/fitcheck.py`), run `tools/gen_lang.py` once more, and add a dated
  line to the README's Licensing section (GPLv3 §5a). If the example phrase
  changes (see Settings), take the pictures again (`tools/previews.py`).
- **A newer KDE translation** is copied in by hand, phrase by phrase in the
  QML's order, with its translators added to `REUSE.toml` and the README.
  The importer that did the first copy, reading the QML and `.po` files and
  the translators from their headers, is in git history (`tools/gen_lang.py`
  and `tools/fetch_sources.sh`).

## Fonts

A font is offered for a language on a watch only if it has every character
the language needs and every one of the 164 phrases fits, with the full
screen and with Timeline Quick View shown. The README shows the result.

- **Glyphs**: each font's characters were read from the PebbleOS font files
  (commit `79b02bb4`): the PBF files for Gothic and Bitham, the character
  lists for Roboto Condensed and Droid Serif. The emulator firmware images
  (three different firmware versions) have the same sets. They are kept as
  code-point ranges in `tools/gen_lang.py` (`GLYPHS`), which checks every
  phrase against them: a phrase that needs a character a font lacks turns
  that font off for its language. Only Gothic has the typographic
  apostrophe; English shows U+0027 in the other fonts, substituted when the
  phrase is read.
- **Fit** is decided by `font_layout()`: the largest size of the font (Gothic
  tries 28, 24, 18 and 14) in which the phrase breaks into lines no wider than
  the line width, at spaces only, and the lines fit the height. The face
  breaks the lines itself because the firmware's word wrap also breaks before
  a hyphen (“vingt” / “-cinq”); so a hyphenated word or one joined by a
  no-break space never splits.
- **Margins**: 4 px from the edge on rectangular screens; on round screens the
  line width is the chord of a circle 8 px inside the display, at the row of
  the text block farthest from the centre.
- **Measured, not computed**: `tools/fitcheck.py` builds a measuring version
  of the app (`tools/c/fitcheck.c`) that lays out and draws every phrase in
  every font with the face's own code, and checks the drawn pixels: nothing
  may touch the display edge or fall outside the free area. It runs on all
  seven emulators, with and without Quick View (about 40 minutes), and writes
  `tools/fit_results.json`. A negative control (padding 0) reported clipped
  phrases in 26 of the 42 combinations on aplite.
- **The watch knows its display, not its platform name**: it looks up its
  screen size, shape and whether Quick View exists in `lang_table.h`.
  Platforms that look the same share the intersection of their results; an
  unknown display gets the fonts offered on every measured one. The settings
  page maps platform names to the same entries (`tables.js`), so page and
  watch always agree.
- **Runtime guard**: if the saved font is not offered for the current
  language, the face uses Gothic Bold; the saved choice is kept, so switching
  the language back restores it.

## Settings

- Two message keys: `FUZZINESS` (an integer, 1–5, default 1 as in KDE) and
  `FONT` (a font ID string such as `gothic_bold`, default Gothic Bold).
- The watch stores both as one versioned struct with one
  `persist_write_data`. Stored data and incoming messages are both checked:
  a wrong size or version, a level outside 1–5, an unknown font ID, an
  integer of an unusual width or a string without its closing NUL is
  ignored. Other apps on the phone can send messages to the face too.
- The page is built with Clay, with its automatic event handling off, so
  that `index.js` can build it when it opens: the font list depends on the
  watch's platform and language. If the saved font is not offered there, the
  page shows Gothic Bold selected, without changing what is stored.
- On the emulator, Clay would load its page through a long-gone Pebble web
  host; `index.js` hands the emulator a `data:` URL instead. Phones are
  unaffected. `tests/emu_settings.py` answers the page without a browser.
- Layout and design follow Decimal Time's settings page, whose `imagegroup`
  and `savebar` components are reused: title and intro, a section per
  setting, Restore defaults and Save at the bottom.
  - Fuzziness: a slider with five stops; under it, the level's name, an
    explanation and an example: the phrase for Wednesday 14:24 at that level,
    in the watch's language (from `tables.js`; `gen_lang.py` takes the
    indices from `tests/reference.py`).
  - Font: a picture of the face in each offered font, showing that example at
    level 1 in the watch's language. `tools/previews.py` takes them on one
    emulator per screen size with the measuring app's showcase mode, and
    writes `src/pkjs/previews.js`; the page gets only the connected watch's
    pictures.

## Development-only builds

Everything in `src/c/` is the watch face. The development versions of the
app are in `tools/c/`, and `tools/fitcheck.py` builds them in a temporary
copy of the project: `fitcheck.c` replaces `main.c` (measuring, or with
`SHOWCASE` the pictures for the settings page), and `locale_test.c` is
added to the face. `src/c/config.h` keeps one switch, `DEBUG_LOG`.

## Licensing

| Files | License | Copyright |
|---|---|---|
| the project's own code, docs, tools and data | AGPL-3.0-or-later | Quartz Calibrator |
| `src/c/fuzzy.c`, `fuzzy.h`, `tests/reference.py` (ports of `timeString()`) | GPL-2.0-or-later | KDE's authors and Quartz Calibrator, with dated “Modified” notices (GPLv3 §5a) |
| `resources/lang/*.json` and `*.bin` | GPL-2.0-or-later | KDE's authors and each language's translators (`REUSE.toml`) |
| `wscript` (the unchanged SDK template) | MIT | 2015 Pebble Technology |
| Clay, bundled into the phone-side JavaScript | MIT | 2016 Pebble Technology |

None of KDE's five `.po` files states a license of its own, so they fall
back to the package's, GPL-2.0-or-later. The whole is distributed under
AGPL-3.0-or-later, using the GPL parts under GPLv3 (§13 allows combining it
with the AGPL). `reuse lint` passes. The copyright lines in `REUSE.toml`
for the phrases are the QML's SPDX lines and the translators in each `.po`
file's header, as of the copy.

## Tests

- `tests/run.sh` (host, no SDK): the C phrase selection against the
  reference, every phrase reachable; the README's generated fuzziness
  section is current; the settings page (font lists for every platform and
  language, agreement with `lang_table.h`, a picture for every offered font,
  the examples against the reference and the phrase resources).
- `tools/gen_lang.py --check`: the generated files are current, and every
  phrase file has 164 phrases.
- `pebble build`: no compiler warnings on any of the seven platforms.

## Open questions

1. **Linker notice**: the SDK's linker prints “LOAD segment with RWX
   permissions” for every Pebble app. Silencing it needs
   `-Wl,--no-warn-rwx-segments` in `wscript`, which would then no longer be
   the standard template; for now it is left alone.
2. **Margins**: 4 px (rectangular) and 8 px (round) now; half or none were to
   be compared. A change means measuring again (`tools/fitcheck.py`) and
   taking new pictures (`tools/previews.py`).
3. **Launcher icon**: not made yet. Watch faces show a 25×25 menu icon on
   firmware 4.0 and later; aplite, diorite and flint need a 1-bit version.
4. **Display name**: “Relaxed time” is provisional; changing it touches
   `package.json` and the settings page title.
