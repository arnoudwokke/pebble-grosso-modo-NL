<!--
SPDX-FileCopyrightText: 2026 Quartz Calibrator
SPDX-License-Identifier: AGPL-3.0-or-later
-->
# Grosso Modo — design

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
redraws only when the phrase, language or free screen area changes.

The levels, as KDE has them (the README describes them for users):

- **5 minutes** (level 1, the default): the phrase changes at :03, :08, …
  :58; each covers the five minutes centred on its time, so 14:02 still
  shows “Two o’clock” and 14:03 “Five past two”.
- **15 minutes** (2): changes at :08, :23, :38 and :53, so 14:53 already
  shows “Three o’clock”.
- Both count the hours from one to twelve: midnight and noon both show
  “Twelve o’clock”.
- **Meal times** (3; `halflingTime` in the QML, after Tolkien's hobbits and
  their many meals) and **part of the day** (4): eight three-hour blocks from
  midnight. KDE's times are kept, odd as some are: “Breakfast” from 03:00,
  “Almost noon” from 09:00, “Noon” until 14:59.
- **Part of the week** (5): Monday, Tuesday–Thursday, Friday and
  Saturday–Sunday, changing at midnight.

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
  de semaine ” ends in a space, French “Weekend !” has a no-break space,
  French half hours read “et demi” where French grammar has “et demie”, and
  German uses “Zweites Frühstück” for both “Second Breakfast” and
  “Elevenses” (so it shows from 06:00 to 11:59).
- Portuguese is KDE's `pt`, European Portuguese, whatever the watch's
  region.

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
- `tools/gen_lang.py` writes the `.bin` files, the layouts (see Font), the
  menu icon, the resources in `package.json`, `src/c/lang_table.h` and
  `src/pkjs/tables.js`. The outputs are committed, so a build needs no
  Python.
- **Changing a phrase**: run `tools/gen_lang.py`, `tools/gen_webfont.py`
  and `tools/fitcheck.py`, and add a dated line to the README's Licensing
  section (GPLv3 §5a).
- **A newer KDE translation** is copied in by hand, phrase by phrase in the
  QML's order, with its translators added to `REUSE.toml` and the README.
  The importer that did the first copy, reading the QML and `.po` files and
  the translators from their headers, is in git history (`tools/gen_lang.py`
  and `tools/fetch_sources.sh`).

## Font

- **One typeface**: EB Garamond Medium, `resources/fonts/EBGaramond-Medium.ttf`
  (OFL-1.1), from github.com/octaviopardo/EBGaramond12 at commit `106a4a6d`
  (2026-03-27), copied without changes on 2026-12-03. It has every character
  of the six languages, the typographic apostrophe included, so every
  language uses it and there is no font setting. Medium rather than Regular:
  Pebble draws glyphs with one bit per pixel, without anti-aliasing, and the
  heavier strokes hold up better. The system fonts it replaced reached 28 px
  at most.
- **Size per phrase**: the largest size that fits, from a ladder 4 px apart,
  from 64 px on emery and gabbro and from 51 px on the other watches, down to
  the size the longest phrase needs (19 px for “Pequeno-Almoço” on the
  144×168 watches). 51 px is the glyph-cache cap: the firmware caches a glyph
  in at most 256 bytes on those watches (512 on emery and gabbro), and above
  51 px the capital Q no longer fits. 64 px on emery and gabbro is a choice:
  larger text crowds the screen, and the jump between a short phrase and a
  long one grows. The 4 px steps cost a phrase at most 3 px; only sizes that
  some phrase uses are included. `tools/gen_lang.py --report` prints them
  per watch, with how many phrases use each size, per language and in the
  Quick View area; the table at the end of this section is its summary.
- **Line breaks**: only at spaces, never at a hyphen or a no-break space, so
  “Twenty-five”, “vingt-cinq” and “Pequeno-Almoço” stay whole. Of the
  arrangements that fit at that size: the fewest lines, then the most even.
- **Placement**: lines are stacked by their own ink, max(2, 6 % of the size)
  empty rows apart; the firmware's own line height, one font size, would let
  descenders touch the accents below. Rectangular watches: left-aligned, the
  ink 4 px from the edges. Round watches: each line centred, its ink inside a
  circle 8 px inside the display. The block is centred vertically in the
  full screen or, while Timeline Quick View is shown, in the area above it
  (117, 169 and 161 px high on basalt/diorite/flint, emery and gabbro; aplite
  and chalk show no Quick View).
- **Layouts at build time**: `tools/gen_lang.py` computes every layout (164
  phrases × 6 languages × each area of each watch) with the glyphs of the
  SDK's own font converter (`fontgen.py`), and writes them per watch to
  `resources/layout/layout~<watch>.bin`: the size, and per line its bytes in
  the phrase, its pen x and its baseline. The watch never measures text; it
  draws each line where the layout says. The firmware puts a glyph at its
  stored offsets from the pen, with the baseline one font size below the
  top of the line, so the computed layout is exactly what is drawn, and
  `tools/fitcheck.py` confirms it on every emulator, pixel for pixel. The
  font resources in `package.json` are generated as well: each size with
  exactly the characters drawn in it, on the watches that use it.
- **Checked on the watch**: `layout.c` checks each record before using it
  (the size index, the number of lines, each line inside the phrase, and
  that every read from the resource succeeded); a bad record draws nothing
  rather than reading memory outside its arrays.
- **Memory**: a loaded custom font costs 40 bytes of RAM (the firmware's
  `FontInfo`); its glyphs are read from flash through the firmware's glyph
  cache. With every size loaded, the app's heap stayed under 1 KB on the
  emulators. The face keeps each size loaded from its first use until it
  exits. Unloading a font and
  loading the next can give the new font the old one's address. The
  firmware then reads glyphs at the old font's positions (it recognises the
  font by its address), and the app stops with a glyph-size assertion. The
  resources take about 81 KB on aplite (of 128 KB) and about
  120 KB on emery and gabbro (of 256 KB).

Font sizes per watch, from `tools/gen_lang.py --report` on 2026-12-03. This
copy is not regenerated; run the report again after changing a phrase, the
margins or the size ladder.

| Watch | Sizes (px) | Phrases at the largest size | Fonts |
|---|---|---|---|
| aplite | 51, 47, 43, 39, 35, 31, 27, 23, 19 | 61 % | 37 KB |
| basalt, diorite, flint | 51, 47, 43, 39, 35, 31, 27, 23, 19 | 61 % | 37 KB |
| chalk | 51, 47, 43, 39, 35, 31, 27, 23 | 40 % | 35 KB |
| emery | 64, 60, 56, 52, 48, 44, 40, 36, 28 | 70 % | 56 KB |
| gabbro | 64, 60, 56, 52, 48, 44, 40, 36, 32, 28 | 74 % | 59 KB |

## Menu icon

- `resources/images/menu_icon.png`, 25×25 pixels, is shown next to the
  face's name in the watch's list of watch faces (firmware 4.0 and later).
  It is a G above an M, for Grosso Modo, both against the left edge as the
  face's lines are. They are in EB Garamond Medium at 17 px, the largest
  size at which both capitals fit with a 1 px border and one empty row
  between them.
- `tools/gen_lang.py` draws it with the glyphs of the SDK's font converter,
  so its pixels are those the watch would draw at that size. `--check`
  compares pixels rather than bytes, since PNG encoders differ.
- One 1-bit icon serves every watch (`memoryFormat` `1Bit`, stored as `pbi`,
  as PNG storage has no plain 1-bit format). The black-and-white watches
  require 1 bit for a watch face's icon. The launcher draws the icon in the
  colour of the row's text: black on a plain row, white on the highlighted
  one, on the colour watches too.
- Black on white, without transparency. Contrary to the SDK's guide, the
  build's 1-bit conversion turns transparent pixels black, not white, and
  the icon then shows as a plain square.
- Only one resource may be marked `menuIcon` (the build stops otherwise), so
  the icon cannot differ per watch.

## Settings

- One message key: `FUZZINESS` (an integer, 1–5, default 1 as in KDE).
- The watch stores it in a versioned struct with one `persist_write_data`
  (version 2; version 1 also held a font, and is ignored). Stored data and
  incoming messages are both checked: a wrong size or version, a level
  outside 1–5 or an integer of an unusual width is ignored. Other apps on
  the phone can send messages to the face too.
- The page is built with Clay, with its automatic event handling off, so
  that `index.js` can build it when it opens: its examples are in the
  watch's language.
- On the emulator, Clay would load its page through a long-gone Pebble web
  host; `index.js` hands the emulator a `data:` URL instead. Phones are
  unaffected. `tests/emu_settings.py` answers the page without a browser.
- Layout and design follow Decimal Time's settings page, whose `savebar`
  component is reused: title and intro, a section per setting, Restore
  defaults and Save at the bottom.
  - Fuzziness: a slider with five stops; under it, the level's name, an
    explanation and an example: the phrase for Wednesday 14:24 at that level,
    in the watch's language (from `tables.js`; `gen_lang.py` takes the
    indices from `tests/reference.py`).
  - The example is drawn white on black in the face's font, EB Garamond
    Medium. Clay hands the page to the phone as a `data:` URL, so the font
    travels inside it rather than being fetched (no third-party request,
    works offline): `src/pkjs/example_font.js`, made by
    `tools/gen_webfont.py`, is the font cut down to the phrases' characters,
    7.8 KB of WOFF2 (10 KB as base64), without hinting, and without
    ligatures and kerning, which the watch does not draw either. It needs
    fontTools, which none of the project's Pythons has; the script runs with
    `uv` and pins fontTools and brotli, so its output is the same bytes
    every time and `--check` compares them. The browser draws the example
    smoothed and centred, at a size of its own: it shows the font, not the
    watch's exact pixels or layout.

## Development-only builds

Everything in `src/c/` is the watch face. The development versions of the
app are in `tools/c/`, and `tools/fitcheck.py` builds them in a temporary
copy of the project: `fitcheck.c` replaces `main.c` and draws every layout
with the face's own `layout.c`, and `locale_test.c` is added to the face.
`src/c/config.h` keeps one switch, `DEBUG_LOG`.

## Licensing

| Files | License | Copyright |
|---|---|---|
| the project's own code, docs, tools and data | AGPL-3.0-or-later | Quartz Calibrator |
| `src/c/fuzzy.c`, `fuzzy.h`, `tests/reference.py` (ports of `timeString()`) | GPL-2.0-or-later | KDE's authors and Quartz Calibrator, with dated “Modified” notices (GPLv3 §5a) |
| `resources/lang/*.json` and `*.bin` | GPL-2.0-or-later | KDE's authors and each language's translators (`REUSE.toml`) |
| `wscript` (the unchanged SDK template) | MIT | 2015 Pebble Technology |
| Clay, bundled into the phone-side JavaScript | MIT | 2016 Pebble Technology |
| `resources/fonts/EBGaramond-Medium.ttf`, the font resources the build makes from it, and `src/pkjs/example_font.js` (a subset) | OFL-1.1 | 2017 The EB Garamond Project Authors; 2025 Deborah Khodanovich |

None of KDE's five `.po` files states a license of its own, so they fall
back to the package's, GPL-2.0-or-later. The whole is distributed under
AGPL-3.0-or-later, using the GPL parts under GPLv3 (§13 allows combining it
with the AGPL). `reuse lint` passes. The copyright lines in `REUSE.toml`
for the phrases are the QML's SPDX lines and the translators in each `.po`
file's header, as of the copy.

## Tests

- `tests/run.sh` (host, no SDK): the C phrase selection against the
  reference, every phrase reachable; the settings page (its layout, the language rule
  against `lang_table.h`, its message keys against `package.json`, the
  examples against the reference and the phrase resources, and that the
  page's font is a WOFF2 with every character of the examples).
- `tools/gen_lang.py --check` (needs the Pebble tool): the generated files
  are current (the menu icon by its pixels); every phrase file has 164
  phrases; every layout lies inside its margins with its lines apart; every
  font's glyphs fit the glyph cache; every watch's resources fit its app
  store limit.
- `tools/gen_webfont.py --check` (needs `uv`): the settings page's font is
  current.
- `tools/fitcheck.py` (emulators): on all seven watches, with and without
  Quick View, the watch draws exactly the computed layouts. It stops at the
  first app fault; that is how the font address problem under Memory was
  found.
- `pebble build`: no compiler warnings on any of the seven platforms.

## Open questions

1. **Linker notice**: the SDK's linker prints “LOAD segment with RWX
   permissions” for every Pebble app. Silencing it needs
   `-Wl,--no-warn-rwx-segments` in `wscript`, which would then no longer be
   the standard template; for now it is left alone.
2. **Margins**: 4 px (rectangular) and 8 px (round) now; half or none were to
   be compared. A change means running `tools/gen_lang.py` and
   `tools/fitcheck.py` again.
3. **Size jumps**: at the 5-minute level the size changes with the phrase;
   most of all at :25 and :35, where “Twenty-five” and its translations make
   one long line (64 → 40 px on emery). One size per level would be steadier
   but smaller; worth judging on a real watch.
