<!--
SPDX-FileCopyrightText: 2026 Quartz Calibrator
SPDX-License-Identifier: AGPL-3.0-or-later
-->
# Relaxed time — plan

The fuzzy-clock watch face: research, decisions, measurements and open
questions (phase 1, approved), updated with what phase 2 implemented.

Project: display name **Relaxed time** (temporary), slug
`pebble-relaxed-time`, UUID `f31b7b99-1569-4c08-b48e-eaab9d84bdbf`.

## 1. Environment (phase 0)

| Requirement | Found |
|---|---|
| `pebble` tool ≥ 5.0.23 | 5.3.0 |
| SDK ≥ 4.9.127 with flint and gabbro | 4.44 (all seven platforms) |
| Emulators | `qemu-pebble` 10.1.5-pebble19, images for all seven platforms |
| Compiler | `arm-none-eabi-gcc` 14.2.1, default flags `-Wall -Wextra -Werror` |
| polib, reuse | 1.2.0 and 6.3.0 in a git-ignored `.venv/` |
| SVG renderer (phase 4) | `rsvg-convert`, ImageMagick |

The emulators do not all run the same firmware, which matters for text
layout and language handling:

| Platform | Emulator firmware |
|---|---|
| aplite | v3.12.3 (original Pebble firmware) |
| basalt, chalk, diorite | v4.3 (original Pebble firmware) |
| emery, flint, gabbro | v4.44.3 (Core Devices PebbleOS) |

## 2. Sources

Fetched by `tools/fetch_sources.sh` as blobless sparse clones into
`~/.cache/pebble-relaxed-time` (override with `RELAXED_TIME_SOURCES`);
`tools/gen_lang.py` refuses to run unless both are at the pinned commits.

- **kdeplasma-addons** @ `d3f81320`: `FuzzyClock.qml`, `main.xml`, five `.po` files.
- **pebbleos** @ `79b02bb4`: font resource maps, PBF files, character lists,
  `docs/reference/formats/font.md`, `exported_symbols.json`.

Verified facts:

- `FuzzyClock.qml` has exactly 164 `i18nc()` calls, all with msgctxt
  `@info:status fuzzy clock time`, all unique, in four lists of 144 / 8 / 8 / 4
  (`hourNames`, `halflingTime`, `dayTime`, `weekTime`). The generator parses
  each list separately and asserts these counts, so the index layout
  (0–143, 144–151, 152–159, 160–163) comes from the source, not from a guess.
- `main.xml`: `fuzzyness` defaults to 1.
- Usable strings per language, with the rule from the spec:

  | | translated, not fuzzy | fuzzy, previous msgid identical | usable |
  |---|---|---|---|
  | fr | 0 | 164 | 164 |
  | de | 0 | 164 | 164 |
  | es | 164 | 0 | 164 |
  | it | 164 | 0 | 164 |
  | pt | 0 | 164 | 164 |

- Quirks in the translations, kept as they are (exact round trip):
  - fr 161 is `"Milieu de semaine "` with a trailing space.
  - fr 163 is `"Weekend !"` with U+00A0; PebbleOS treats U+00A0 as
    non-breaking (`codepoint.c` excludes it from the end-of-word list).
  - de translates both 146 “Second Breakfast” and 147 “Elevenses” as
    “Zweites Frühstück”, so at level 3 German shows the same text 06:00–11:59.
  - pt has no translator lines in its header comment, only
    `Last-Translator: José Nuno Coelho Pires`; that is what gets credited.

| | phrase bytes (with NUL) | longest phrase | longest word | non-ASCII |
|---|---|---|---|---|
| en | 2,543 | Twenty-five past eleven (23) | Twenty-five | ’ |
| fr | 3,272 | Quatre heures moins vingt-cinq (30) | vingt-cinq | NBSP è é î û |
| de | 2,582 | Fünf nach halb sieben (21) | Nachmittagstee | ä ö ü |
| es | 3,119 | Las cuatro menos veinticinco (28) | veinticinco | ¡ í ñ |
| it | 2,956 | Spuntino in tarda mattinata (27) | trentacinque | à è |
| pt | 2,674 | Vinte-e-cinco para as quatro (28) | Pequeno-Almoço | ã ç ê í |

## 3. Behaviour

A direct port of `timeString()`, with `h = tm_hour`, `m = tm_min`,
`wday = tm_wday`, returning a phrase index:

```c
int fuzzy_phrase_index(int level, int h, int m, int wday);
```

- Levels 1–2: `sector = m > 2 ? (m - 3) / 5 + 1 : 0` or
  `((m + 7) / 15) * 3`; `hourIdx = h % 12 > 0 ? h % 12 - 1 : 11`; sector 12
  rolls over to the next hour; index `hourIdx * 12 + sector`.
- Level 3: `144 + h / 3`; level 4: `152 + h / 3`.
- Level 5: `160 + {1: 0, 2–4: 1, 5: 2, 0/6: 3}[wday]`.

The QML computes the sectors in floating point and floors them. The host
test compares the C function with a direct Python port of the QML (Python
floats are IEEE doubles, like JavaScript's) for all 1440 minutes × 7
weekdays × 5 levels, which also proves the integer level-2 formula equal to
the float one.

## 4. Architecture

```
src/c/
  fuzzy.c/.h      phrase index from time and level. No Pebble includes; host-tested.
                  GPL-2.0-or-later (ported from FuzzyClock.qml).
  lang.c/.h       locale → language; reads one phrase from a resource;
                  English apostrophe substitution in place.
  font.c/.h       font table use, valid-font lookup, text layout.
  settings.c/.h   versioned settings struct, persist, AppMessage from Clay.
  main.c          window, one drawing layer, tick and unobstructed-area handlers.
  lang_table.h    generated: languages, resource IDs, fonts, font keys, masks.
  config.h        build switches (DEBUG_LOG, LOCALE_TEST, FIT_CHECK); release: all off.
  fitcheck.c/.h   debug builds only: the fit measurement and showcase.
src/pkjs/
  index.js        Clay wiring: builds the page when it opens, sends the result.
  settings_page.js  the page's config and font list; plain functions, node-tested.
  tables.js       generated: languages, fonts, valid-font masks per platform.
resources/lang/   generated: one raw resource per language.
tools/
  fetch_sources.sh, gen_lang.py, fitcheck.py, fit_results.json
tests/
  run.sh          runs the three host tests below
  reference.py    line-by-line Python port of timeString(); also writes the
                  README's fuzziness section (GPL-2.0-or-later, like fuzzy.c)
  test_fuzzy.c    host test (cc, no Pebble headers)
  test_settings.js  node test of the settings page against the watch's tables
```

`font_draw()` in `font.c` draws a layout; the face and the fit check both use
it, so the fit check measures exactly what the face draws.

State in `main.c`: settings (fuzziness, font ID), current language, phrase
index, effective font and one `FontLayout`; the phrase is read into a buffer
on the stack while it is laid out. On each minute tick:

1. Read `i18n_get_system_locale()` and compare its first two characters with
   the current ones; on change, pick the language again.
2. Compute the phrase index.
3. Only if the index, language, effective font or bounds changed: read that
   one phrase (`resource_load_byte_range`, at most 32 bytes), apply the
   apostrophe substitution, lay out, `layer_mark_dirty`.

A tick that changes nothing costs one syscall, a two-byte compare and the
index arithmetic.

### Language changes: no relaunch → `MINUTE_UNIT` at every level

- The SDK header says so: *“It is possible for the locale to change while
  your app is running. And thus, two calls to i18n_get_system_locale may
  return different values.”* (`sdk-core/pebble/*/include/pebble.h`, comment
  on `i18n_get_system_locale`, line ~200.)
- PebbleOS source agrees: a language change posts
  `PEBBLE_LANGUAGE_CHANGE_EVENT` (`pebble/services/language_pack/language_pack.c`),
  which only the alarm service handles; nothing relaunches the running app,
  and `app_get_system_locale()` (`pebble/applib/i18n.c`) reads the locale
  afresh on every call. PebbleOS lets the phone select another installed
  language with a system message (`docs/reference/language-packs.md`,
  “Select language”), so the language can change while the face runs.
- So the face subscribes to `MINUTE_UNIT` at every level and re-checks the
  locale on each tick. (Changing language in the watch's own Settings app
  does restart the face, since Settings runs in its place; that case needs
  nothing extra.)
- **Could not be confirmed on the emulators**: the SDK emulator firmware
  builds the “SDK shell”, whose `shell_prefs_get_language_english()` always
  returns true and whose `shell_prefs_set_language()` does nothing
  (`fw/shell/sdk/stubs.c` at v4.44.3). I installed language packs on emery
  (PebbleOS packs from coredevices/pebbleos-translations, two releases),
  aplite and basalt (Rebble's original packs, matching hardware and
  firmware): the transfer succeeds, `i18n_get_system_locale()` stays
  `en_US`, and the launcher has no Settings app. See open question 1.

## 5. Data format and sizes

`resources/lang/<lang>.bin`, raw resources `LANG_EN` … `LANG_PT`:

```
uint16 offset[164]   little-endian, from the start of the resource
char   phrases[]     NUL-terminated UTF-8, in index order
```

`lang_read_phrase()` reads the 2-byte offset, then at most
`LANG_PHRASE_MAX` (32) bytes, into a static buffer. No strings are compiled
into the binary.

| | en | fr | de | es | it | pt | total |
|---|---|---|---|---|---|---|---|
| bytes | 2,871 | 3,600 | 2,910 | 3,447 | 3,284 | 3,002 | **19,114** |

That is 20 % of aplite's 96 KB resource limit; every platform carries the
same six resources. The phase 4 menu icon adds well under 1 KB.

RAM estimate for the release build: code about 2–3 KB; static data about
130 bytes (phrase buffer 32, layout copy with line breaks 32, settings 19,
layout state); one `Window` and one
`Layer`; AppMessage inbox `dict_calc_buffer_size(2, 4, 17)` = 36 bytes
(1 + 2 × 7 header bytes + 4 + 17), outbox 0 (the face never sends). Both are
below the guaranteed minimum (`APP_MESSAGE_INBOX_SIZE_MINIMUM` 124,
`pebble.h`). The phase 2 build reports a RAM footprint of 3,540 bytes on
aplite (24 KB) and 3,696–4,012 bytes elsewhere.
Measured figures, including aplite free heap at runtime from a `DEBUG_LOG`
build, come in phase 3. For scale: the `FIT_CHECK` build, with all its
measurement code, reports 20,772 bytes of free heap on aplite (basalt
62,228; emery 127,652).

## 6. Fonts

### Glyphs

- Gothic and Bitham: glyph sets read from the PBF files
  (`docs/reference/formats/font.md`). PBF files are copied into the firmware
  byte for byte (`tools/resources/resource_map/resource_generator_font.py`,
  `generate_object`), so their `characterList` entries do not apply.
  (`resources/normal/base/pbf/basic_latin_codepoints.json`, named in the
  spec and referenced by Bitham 42, does not exist at this commit; it is
  never read.)
- Roboto Condensed 21 and Droid Serif 28 Bold: built from TTF files with
  `ttf/basic_latin_codepoints.json` (134 codepoints).
- A Gothic choice needs the glyph in every one of its four sizes.

Result, computed by `gen_lang.py --report` (your sanity check holds):

| Font | U+2019 | lacks, per language |
|---|---|---|
| gothic, gothic_bold | yes | nothing |
| bitham_bold, bitham_light, bitham_black, roboto_condensed, droid_serif | no | fr: î û · pt: ã ê |

English uses U+2019 in 12 phrases; fonts without it get U+0027 at runtime,
in the phrase buffer (`E2 80 99` → `27`), and the English glyph check runs
on the substituted text. No other language or character is substituted.

**Older firmware, same glyphs.** I scanned the emulator firmware images
(SPI and micro flash) for PBF font resources and parsed each one. On all
seven platforms, Gothic 14/18/24/28 (regular and bold) have every character
the six languages need, and Bitham 30/42, Roboto Condensed 21 and Droid
Serif 28 lack exactly ã ê î û ‘ ’. On aplite, Bitham 30 Black, Bitham 42
Bold, Droid Serif 28 and Gothic 28 Bold are RLE4-compressed (different
bytes, same glyph sets); on emery, flint and gabbro the Gothic and Bitham
files are the pinned PBFs byte for byte. The fit check also renders every
phrase on every emulator.

### Fit

A font is offered for a language on a platform only if every phrase fits,
both with the full screen and with Timeline Quick View shown. “Fits”, as
`font_layout()` decides it and the fit check verifies it:

- some size works (Gothic tries 28, 24, 18, 14; the others have one size);
- the phrase breaks into lines **at spaces only**, each line no wider than
  the line width, as measured by the firmware
  (`graphics_text_layout_get_content_size` on the single line);
- the lines fit the height;
- drawn on the emulator, no pixel touches the display edge or lies outside
  the unobstructed area (framebuffer scan, `fitcheck.c`).

`font.c` chooses the line breaks itself and writes `\n` over those spaces in
a copy of the phrase; the firmware then draws exactly those lines. The
firmware's own word wrap is not used, because it breaks *before* a hyphen:
the first screenshots showed French Gothic as “moins vingt” / “-cinq” on
aplite and gabbro (`codepoint.c` lists U+002D as an end-of-word codepoint).
A hyphenated word or one joined by U+00A0 therefore never splits, and a word
wider than the line rules the size out.

The pixel check was validated with a negative control: the same build with
the padding set to 0 reports clipped phrases on aplite in 26 of the 42
language × font combinations (429 phrases; German Bitham 42 Bold alone: 24).
With the real padding it reports none on any platform, in either pass.

One run over all seven emulators takes about 40 minutes (emery and gabbro
take 11 and 14 minutes for their two passes; aplite and chalk under 2).

Layout area: the unobstructed bounds, inset by 4 px on rectangular screens.
On round screens the line width is the chord of a circle 8 px inside the
display, at the row of the text block farthest from the centre, so a short
block gets wide lines and a tall one narrower lines.

Pipeline: `tools/fitcheck.py` copies the project to a temporary directory,
switches on `FIT_CHECK` in `config.h`, builds, and per emulator installs it
with the log attached, waits for the unobstructed pass, turns Timeline Quick
View on (`pebble emu-set-timeline-quick-view on`), waits for the second
pass, and writes `tools/fit_results.json`. `gen_lang.py` combines glyphs and
fits into the masks in `lang_table.h` and `tables.js`.

### Measured matrix

Offered fonts (glyph rule and fit, from `tools/fit_results.json`; printed by
`tools/gen_lang.py --matrix`). “all” means all seven platforms; the second
table counts the fonts each platform offers per language.

| Font | en | fr | de | es | it | pt |
|---|---|---|---|---|---|---|
| Gothic (`gothic`) | **all** | **all** | **all** | **all** | **all** | **all** |
| Gothic Bold (`gothic_bold`) | **all** | **all** | **all** | **all** | **all** | **all** |
| Bitham 42 Bold (`bitham_bold`) | — | no glyphs (î û) | — | — | — | no glyphs (ã ê) |
| Bitham 42 Light (`bitham_light`) | — | no glyphs (î û) | — | — | — | no glyphs (ã ê) |
| Bitham 30 Black (`bitham_black`) | emery | no glyphs (î û) | — | — | — | no glyphs (ã ê) |
| Roboto Condensed 21 (`roboto_condensed`) | **all** | no glyphs (î û) | **all** | **all** | **all** | no glyphs (ã ê) |
| Droid Serif 28 Bold (`droid_serif`) | emery, gabbro | no glyphs (î û) | — | emery, gabbro | emery, gabbro | no glyphs (ã ê) |

| Platform | display | Quick View area | en | fr | de | es | it | pt |
|---|---|---|---|---|---|---|---|---|
| aplite | 144×168 rect | — | 3 | 2 | 3 | 3 | 3 | 2 |
| basalt | 144×168 rect | 144×117 | 3 | 2 | 3 | 3 | 3 | 2 |
| chalk | 180×180 round | — | 3 | 2 | 3 | 3 | 3 | 2 |
| diorite | 144×168 rect | 144×117 | 3 | 2 | 3 | 3 | 3 | 2 |
| emery | 200×228 rect | 200×169 | 5 | 2 | 3 | 4 | 4 | 2 |
| flint | 144×168 rect | 144×117 | 3 | 2 | 3 | 3 | 3 | 2 |
| gabbro | 260×260 round | 260×161 | 4 | 2 | 3 | 4 | 4 | 2 |

<details><summary>Why the other fonts are not offered: first phrase that does not fit, and how many do not (full screen, Quick View)</summary>

| Language | Font | Platforms | first phrase that does not fit | fails |
|---|---|---|---|---|
| en | bitham_black | aplite | 5: “Twenty-five past one” | 30, — |
| en | bitham_black | basalt, diorite, flint | 5: “Twenty-five past one” | 30, 30 |
| en | bitham_black | chalk | 5: “Twenty-five past one” | 25, — |
| en | bitham_black | gabbro | 5: “Twenty-five past one” | 0, 24 |
| en | bitham_bold | aplite | 0: “One o’clock” | 96, — |
| en | bitham_bold | basalt, diorite, flint | 0: “One o’clock” | 96, 134 |
| en | bitham_bold | chalk | 3: “Quarter past one” | 93, — |
| en | bitham_bold | emery | 5: “Twenty-five past one” | 28, 28 |
| en | bitham_bold | gabbro | 5: “Twenty-five past one” | 24, 70 |
| en | bitham_light | aplite | 3: “Quarter past one” | 82, — |
| en | bitham_light | basalt, diorite, flint | 3: “Quarter past one” | 82, 116 |
| en | bitham_light | chalk | 3: “Quarter past one” | 81, — |
| en | bitham_light | emery | 5: “Twenty-five past one” | 24, 24 |
| en | bitham_light | gabbro | 5: “Twenty-five past one” | 0, 49 |
| en | droid_serif | aplite | 5: “Twenty-five past one” | 30, — |
| en | droid_serif | basalt, diorite, flint | 5: “Twenty-five past one” | 30, 30 |
| en | droid_serif | chalk | 5: “Twenty-five past one” | 24, — |
| de | bitham_black | aplite | 145: “Frühstück” | 9, — |
| de | bitham_black | basalt, diorite, flint | 145: “Frühstück” | 9, 16 |
| de | bitham_black | chalk | 148: “Mittagspause” | 6, — |
| de | bitham_black | emery | 148: “Mittagspause” | 4, 4 |
| de | bitham_black | gabbro | 149: “Nachmittagstee” | 1, 3 |
| de | bitham_bold | aplite | 4: “Zwanzig nach eins” | 63, — |
| de | bitham_bold | basalt, diorite, flint | 4: “Zwanzig nach eins” | 63, 132 |
| de | bitham_bold | chalk | 3: “Viertel nach eins” | 97, — |
| de | bitham_bold | emery | 145: “Frühstück” | 9, 9 |
| de | bitham_bold | gabbro | 148: “Mittagspause” | 5, 109 |
| de | bitham_light | aplite | 4: “Zwanzig nach eins” | 59, — |
| de | bitham_light | basalt, diorite, flint | 4: “Zwanzig nach eins” | 59, 129 |
| de | bitham_light | chalk | 3: “Viertel nach eins” | 83, — |
| de | bitham_light | emery | 148: “Mittagspause” | 6, 6 |
| de | bitham_light | gabbro | 148: “Mittagspause” | 4, 75 |
| de | droid_serif | aplite | 145: “Frühstück” | 9, — |
| de | droid_serif | basalt, diorite, flint | 145: “Frühstück” | 9, 14 |
| de | droid_serif | chalk | 148: “Mittagspause” | 6, — |
| de | droid_serif | emery | 149: “Nachmittagstee” | 3, 3 |
| de | droid_serif | gabbro | 149: “Nachmittagstee” | 0, 2 |
| es | bitham_black | aplite | 5: “La una y veinticinco” | 32, — |
| es | bitham_black | basalt, diorite, flint | 5: “La una y veinticinco” | 32, 44 |
| es | bitham_black | chalk | 5: “La una y veinticinco” | 26, — |
| es | bitham_black | emery | 159: “Tarde-noche” | 1, 1 |
| es | bitham_black | gabbro | 7: “Las dos menos veinticinco” | 0, 13 |
| es | bitham_bold | aplite | 5: “La una y veinticinco” | 103, — |
| es | bitham_bold | basalt, diorite, flint | 5: “La una y veinticinco” | 103, 158 |
| es | bitham_bold | chalk | 0: “La una en punto” | 154, — |
| es | bitham_bold | emery | 5: “La una y veinticinco” | 27, 35 |
| es | bitham_bold | gabbro | 7: “Las dos menos veinticinco” | 15, 127 |
| es | bitham_light | aplite | 5: “La una y veinticinco” | 95, — |
| es | bitham_light | basalt, diorite, flint | 5: “La una y veinticinco” | 95, 156 |
| es | bitham_light | chalk | 0: “La una en punto” | 148, — |
| es | bitham_light | emery | 153: “Madrugada” | 2, 2 |
| es | bitham_light | gabbro | 0: “La una en punto” | 0, 120 |
| es | droid_serif | aplite | 5: “La una y veinticinco” | 29, — |
| es | droid_serif | basalt, diorite, flint | 5: “La una y veinticinco” | 29, 37 |
| es | droid_serif | chalk | 5: “La una y veinticinco” | 26, — |
| it | bitham_black | aplite | 5: “L'una e venticinque” | 36, — |
| it | bitham_black | basalt, diorite, flint | 5: “L'una e venticinque” | 36, 56 |
| it | bitham_black | chalk | 5: “L'una e venticinque” | 37, — |
| it | bitham_black | emery | 7: “L'una e trentacinque” | 14, 14 |
| it | bitham_black | gabbro | 7: “L'una e trentacinque” | 0, 16 |
| it | bitham_bold | aplite | 5: “L'una e venticinque” | 95, — |
| it | bitham_bold | basalt, diorite, flint | 5: “L'una e venticinque” | 95, 141 |
| it | bitham_bold | chalk | 3: “L'una e un quarto” | 137, — |
| it | bitham_bold | emery | 5: “L'una e venticinque” | 30, 34 |
| it | bitham_bold | gabbro | 7: “L'una e trentacinque” | 16, 121 |
| it | bitham_light | aplite | 5: “L'una e venticinque” | 85, — |
| it | bitham_light | basalt, diorite, flint | 5: “L'una e venticinque” | 85, 131 |
| it | bitham_light | chalk | 3: “L'una e un quarto” | 126, — |
| it | bitham_light | emery | 5: “L'una e venticinque” | 28, 28 |
| it | bitham_light | gabbro | 7: “L'una e trentacinque” | 13, 110 |
| it | droid_serif | aplite | 5: “L'una e venticinque” | 34, — |
| it | droid_serif | basalt, diorite, flint | 5: “L'una e venticinque” | 34, 44 |
| it | droid_serif | chalk | 5: “L'una e venticinque” | 30, — |

</details>

### Platform without `PBL_PLATFORM_*`

The watch identifies its measured display by what it can see at runtime:
root layer size, `PBL_ROUND`, and whether `layer_get_unobstructed_bounds`
exists (`PBL_API_EXISTS`, false only on aplite). Platforms that look the
same share one mask, the intersection of their results. A display that
matches none (a future watch) gets the fonts valid on every measured
display. `tables.js` maps the platform name the phone reports to the same
entries, so the settings page and the watch always agree.

### Runtime guard

Effective font = saved font if its bit is set in the mask for (current
language, this display), else `gothic_bold`. The saved choice is never
overwritten; switching the watch language back restores it on the next
tick.

## 7. Rendering

- One full-screen `Layer`; its update proc fills black and draws the cached
  layout in white. No `TextLayer`, no custom fonts, no images.
- Layout (font size, box) is recomputed only when the phrase, effective font
  or area changes; the area is the unobstructed bounds, updated in the
  unobstructed area service's `did_change` handler (not on every animation
  frame).
- Text is centred horizontally and vertically in the area; on round
  screens it is inset as described above.

### Screenshots

Taken with `tools/fitcheck.py --screens docs/plan aplite chalk emery gabbro`,
which builds the debug showcase (the app's own layout and drawing code) and
steps through it with `pebble emu-tap`. Each language's longest phrase: de
“Fünf nach halb sieben” in every font offered for German, fr “Quatre heures
moins vingt-cinq” in Gothic and Gothic Bold, and en “Eleven o’clock” (the
longest “o’clock” phrase) in Gothic Bold, showing `’`, and Bitham 30 Black,
showing the substituted `'`. Bitham 30 Black is shown for the apostrophe
everywhere but offered only on emery.

**aplite**

| ![de gothic](docs/plan/aplite-00-de-gothic.png) | ![de gothic_bold](docs/plan/aplite-01-de-gothic_bold.png) | ![de roboto_condensed](docs/plan/aplite-02-de-roboto_condensed.png) | ![en gothic_bold](docs/plan/aplite-03-en-gothic_bold.png) | ![en bitham_black](docs/plan/aplite-04-en-bitham_black.png) | ![fr gothic](docs/plan/aplite-05-fr-gothic.png) | ![fr gothic_bold](docs/plan/aplite-06-fr-gothic_bold.png) |
|---|---|---|---|---|---|---|
| de `gothic` 28 | de `gothic_bold` 28 | de `roboto_condensed` | en `gothic_bold` 28 | en `bitham_black` <br>*not offered here* | fr `gothic` 28 | fr `gothic_bold` 28 |

**chalk**

| ![de gothic](docs/plan/chalk-00-de-gothic.png) | ![de gothic_bold](docs/plan/chalk-01-de-gothic_bold.png) | ![de roboto_condensed](docs/plan/chalk-02-de-roboto_condensed.png) | ![en gothic_bold](docs/plan/chalk-03-en-gothic_bold.png) | ![en bitham_black](docs/plan/chalk-04-en-bitham_black.png) | ![fr gothic](docs/plan/chalk-05-fr-gothic.png) | ![fr gothic_bold](docs/plan/chalk-06-fr-gothic_bold.png) |
|---|---|---|---|---|---|---|
| de `gothic` 28 | de `gothic_bold` 28 | de `roboto_condensed` | en `gothic_bold` 28 | en `bitham_black` <br>*not offered here* | fr `gothic` 28 | fr `gothic_bold` 28 |

**emery**

| ![de gothic](docs/plan/emery-00-de-gothic.png) | ![de gothic_bold](docs/plan/emery-01-de-gothic_bold.png) | ![de roboto_condensed](docs/plan/emery-02-de-roboto_condensed.png) | ![en gothic_bold](docs/plan/emery-03-en-gothic_bold.png) | ![en bitham_black](docs/plan/emery-04-en-bitham_black.png) | ![fr gothic](docs/plan/emery-05-fr-gothic.png) | ![fr gothic_bold](docs/plan/emery-06-fr-gothic_bold.png) |
|---|---|---|---|---|---|---|
| de `gothic` 28 | de `gothic_bold` 28 | de `roboto_condensed` | en `gothic_bold` 28 | en `bitham_black` | fr `gothic` 28 | fr `gothic_bold` 28 |

**gabbro**

| ![de gothic](docs/plan/gabbro-00-de-gothic.png) | ![de gothic_bold](docs/plan/gabbro-01-de-gothic_bold.png) | ![de roboto_condensed](docs/plan/gabbro-02-de-roboto_condensed.png) | ![en gothic_bold](docs/plan/gabbro-03-en-gothic_bold.png) | ![en bitham_black](docs/plan/gabbro-04-en-bitham_black.png) | ![fr gothic](docs/plan/gabbro-05-fr-gothic.png) | ![fr gothic_bold](docs/plan/gabbro-06-fr-gothic_bold.png) |
|---|---|---|---|---|---|---|
| de `gothic` 28 | de `gothic_bold` 28 | de `roboto_condensed` | en `gothic_bold` 28 | en `bitham_black` <br>*not offered here* | fr `gothic` 28 | fr `gothic_bold` 28 |

## 8. Settings

- `@rebble/clay` 1.1.0 (2026-08-24; `pebble package install @rebble/clay`),
  `"capabilities": ["configurable"]`, message keys `FUZZINESS` and `FONT`.
- Fuzziness: select with “5 minutes”, “15 minutes”, “Meal times (halfling)”,
  “Part of the day”, “Part of the week”; default 1. Sent as an int32: Clay
  1.1.0's select takes `serializeValueAs: 'integer'`
  (`src/scripts/lib/manipulators.js`, `val.get`), so the watch reads one
  integer type.
- Font: select listing only the valid fonts, then a note: “The language
  follows your watch's language setting.”
- Platform and language come from `Pebble.getActiveWatchInfo()`, which Clay
  also copies into `clayConfig.meta.activeWatchInfo` (`index.js`,
  `_populateMeta`). It has `platform`, `language` and `firmware`; the
  emulator's phone simulator fills `language` from the watch's version
  response (`pypkjs/javascript/pebble.py`, `getActiveWatchInfo`).
- Clay 1.1.0 knows flint and gabbro (`PLATFORM_FLINT`, `PLATFORM_GABBRO`,
  `DISPLAY_260x260_ROUND` in `src/scripts/lib/utils.js`); its capabilities
  only show or hide whole items, so they cannot filter options.
- Proposal: filter in `index.js` before the page is built, instead of a
  Clay custom function. With `autoHandleEvents: false`, the
  `showConfiguration` handler reads the watch info, builds the font options
  from `tables.js` (language by the same two-letter prefix rule; unknown
  language → fonts valid for all six languages on that platform; unknown
  platform → fonts valid everywhere) and opens the page. A custom function
  would have to edit the page's DOM after it is built and could not
  `require()` the tables. This is plain JavaScript that can be tested with
  node.
- If the saved font is not in the list (watch language changed), the select
  shows `gothic_bold`; saving then stores that (decided, question 5). Clay
  fills saved values in from `localStorage['clay-settings']` when it
  generates the page, so `index.js` puts the default there only while
  generating it and restores the stored value afterwards: closing the page
  without saving changes nothing.
- Watch side: one `{uint8_t version; Settings {uint8_t fuzziness; char
  font[17];}}` (19 bytes) written with a single `persist_write_data`; a wrong
  size or version, a level outside 1–5 or an unknown font ID → defaults. An
  incoming value is applied only if valid. Changes apply at once.
- Emulator: Clay 1.1.0 opens its page there through an old page on
  Pebble's former web host (`clay.pebble.com.s3-website-us-west-2.amazonaws.com`,
  plain HTTP; `generateUrl` in Clay's `index.js`), which left Firefox with a
  blank tab on the developer's machine. On the emulator (`Pebble.platform ===
  'pypkjs'`), `index.js` hands the page over as a `data:` URL instead; the
  phone simulator serves it on localhost and the page takes its return address
  from `?return_to=`. Phones are unaffected. `tests/emu_settings.py` drives this
  page without a browser.
- Size: Clay's page makes the phone-side JavaScript 311 KB (plus a 343 KB
  source map the SDK adds to the `.pbw`); nothing of it reaches the watch.

## 9. Power

- `MINUTE_UNIT` at every level (section 4); no seconds, animation,
  vibration, worker, sensors, battery or Bluetooth.
- Redraw only on a change of phrase index, language, font or bounds.
- Allocation only at init or on a settings change; `LOG()` compiles to
  nothing in release builds.
- No phone JavaScript beyond the settings page.

## 10. Licensing (REUSE)

| Files | License | Copyright |
|---|---|---|
| my code, docs, tools, icon | AGPL-3.0-or-later | Quartz Calibrator |
| `fuzzy.c/.h` | GPL-2.0-or-later | KDE authors' five lines from FuzzyClock.qml, plus Quartz Calibrator, with a modification date (GPLv3 §5a) |
| `resources/lang/*.bin` (REUSE.toml) | GPL-2.0-or-later | KDE authors, and each language's translators from its `.po` header |
| `wscript` (unchanged template) | MIT | 2015 Pebble Technology |
| `tests/reference.py` | GPL-2.0-or-later | as `fuzzy.c` (a port of the same function) |
| `fit_results.json`, `package.json`, `package-lock.json`, `docs/plan/` (REUSE.toml) | AGPL-3.0-or-later | Quartz Calibrator |
| Clay (npm dependency, bundled into the phone-side JavaScript) | MIT | 2016 Pebble Technology |

None of the five `.po` files states its own license (de and pt: nothing;
fr and it: the unfilled “PACKAGE” placeholder; es: “same license as the
kdeplasma-addons package”), so all fall back to the package license,
GPL-2.0-or-later. The combination is distributed under AGPL-3.0-or-later,
using the GPL-2.0-or-later parts under GPLv3 (GPLv3 §13 allows combining
GPLv3 and AGPLv3 code). `LICENSES/` gets AGPL-3.0-or-later, GPL-2.0-or-later
and MIT texts; `reuse lint` must pass. The language resources' entries in
`REUSE.toml` are printed by `gen_lang.py --credits` and verified by
`gen_lang.py --check`. Translator lines are normalised to “years Name
<mail>”; Portuguese has none, so its `Last-Translator` is credited with the
year of its `PO-Revision-Date` (2019).

## 11. Tests and acceptance

- Host (`tests/run.sh`): `tests/test_fuzzy.c` against `tests/reference.py`,
  1440 × 7 × 5 cases, also checking that all 164 phrases are reachable; the
  README's generated section is current; `tests/test_settings.js` checks the
  font list for every platform and language (prefix rule, fallbacks, saved
  font not offered) and that `tables.js` matches `lang_table.h`.
- `gen_lang.py --check`, and regenerating twice gives identical bytes.
- `pebble build` for all seven platforms with no compiler warnings.
- `fitcheck.py` for the matrix; `fitcheck.py --screens` for screenshots.
- Settings with `pebble emu-app-config` on aplite, basalt and emery.
- Language switching, the zh fallback, `’` versus `'` per font and the
  runtime guard need a watch whose language changes: see open question 1.

## 12. Icon (phase 4)

- The SDK docs say watch faces do use a launcher icon on firmware 4.0+:
  a 25×25 PNG resource with `"menuIcon": true`
  ([Images guide, “Menu Icon in the Launcher”](https://developer.repebble.com/guides/app-resources/images.md)).
  Watch faces get non-inverting colour on colour platforms; aplite needs a
  `1Bit` resource (inverted on highlight), and diorite and flint watch faces
  need `1Bit` for inversion too. So phase 4 adds a colour and a 1-bit 25×25
  icon besides the 144×144 and 80×80 PNGs.
- Exports with `rsvg-convert`, already installed.

## 13. Deviations and open questions

### Deviations from the spec (proposed)

- **Word wrap instead of KDE's single line.** KDE's label uses
  `Text.Fit` with `wrapMode: Text.NoWrap`; the spec asks for word wrap,
  which the small screens need. Following the spec.
- **Own line breaking at spaces** (section 6) instead of the firmware's word
  wrap, which splits hyphenated words before the hyphen.
- **Font list filtered in `index.js`**, not in a Clay custom function
  (section 8).
- **Fonts keyed by display, not platform name** on the watch (section 6),
  because `PBL_PLATFORM_*` is off limits.
- **`fitcheck.c/.h` and `config.h`** are extra modules: debug-only code and
  build switches, kept out of the five modules the spec lists. Release
  builds compile `fitcheck.c` to nothing.
- **The generator also emits the font key table** (`FONT_KEYS` in
  `lang_table.h`), so the font list is defined once, in `gen_lang.py`.
- **`basic_latin_codepoints.json` under `pbf/`** does not exist at the pinned
  PebbleOS commit; it is not needed (PBF files are used as they are).
- **Phase 2 additions:** `src/pkjs/settings_page.js` (the page's logic, split
  from `index.js` so node can test it without Clay or a phone);
  `tests/run.sh` and `tests/test_settings.js`; `tests/reference.py` also
  writes the README's fuzziness section; `gen_lang.py --credits` and a
  `REUSE.toml` check in `--check`; `package-lock.json` from
  `pebble package install`.

### Open questions and decisions

1. **Testing language changes** — *agreed.* No SDK emulator can change its
   language (section 4), so a debug-only build switch, `LOCALE_TEST` in
   `config.h`, takes the locale from a list that advances on each
   accelerometer tap (`pebble emu-tap`): en_US, de_DE, fr_FR, es_ES, it_IT,
   pt_PT, zh_CN, nl_NL. Everything after that call is the release code path,
   so the tests cover the minute-tick re-check, the zh/nl fallback to
   English, the apostrophe per font and the runtime guard. The settings
   page's per-language font lists get a node test of the option-building
   function with mocked watch info. A check on a real watch (switching
   language from the phone) remains worthwhile.
2. **Copyright holder** — *decided:* “Quartz Calibrator” (the store name), in
   every SPDX line and as `author` in `package.json`.
3. **Linker notice** — *open.* The SDK's linker prints “LOAD segment with RWX
   permissions” for every Pebble app, including the unmodified template;
   the compiler itself reports nothing. Silencing it needs
   `-Wl,--no-warn-rwx-segments` in `wscript`, which then stops being the
   standard template. Proposal: leave `wscript` alone and report it.
4. **Margins** — *open.* Now 4 px on rectangular screens, 8 px inside the
   circle on round ones; the matrix above uses these values. Being compared
   with half (2/4 px) and none (0/0 px).
5. **Saved font not offered** (watch language changed since it was saved) —
   *decided:* the settings page preselects `gothic_bold`, and saving stores
   it; the hidden saved value is not kept.
6. **Display name** — *agreed:* “Relaxed time” stays temporary; changing it
   later only touches `package.json` and the page title.

Commits are made by the author, not by the agent.
