<!--
SPDX-FileCopyrightText: 2026 Quartz Calibrator
SPDX-License-Identifier: AGPL-3.0-or-later
-->
# Grosso Modo

> **Dutch fork** by arnoudwokke of [eklimbie/pebble-grosso-modo](https://github.com/eklimbie/pebble-grosso-modo)
> by Quartz Calibrator: always Dutch, built for the Pebble 2 Duo (flint),
> with an extra per-hour level
> (with a countdown to 13:37).
> The rest of this README describes the original.

A Pebble watch face that tells the time in words, roughly: “Twenty-five past
eleven”, “Quarter to three”, or just “Lunch”. It is a port of the Fuzzy Clock
widget of KDE Plasma, with KDE’s phrases and translations.

![Grosso Modo on emery](screenshots/emery/emery_en.gif) ![Grosso Modo on gabbro](screenshots/gabbro/15-minutes-en.png)

Wednesday 14:24 at each of the five fuzziness levels, on the Pebble Time 2.

Curious to see it on your watch? Get it from the [Pebble store](https://apps.repebble.com/5c7ebf56b9e54351b771dab0)!

## Features

- Five levels of fuzziness, from the nearest five minutes to the part of the
  week.
- Speaks seven languages, following your watch’s language setting.
- Works on every Pebble, from the original Pebble to the Pebble Time 2 and
  the Pebble Round 2.
- Large white text on black, in [EB Garamond](https://fonts.google.com/specimen/EB+Garamond).
  The text resizes a phrase is too big to fit the screen and moves up out of the way of Timeline Quick
  View.
- Light on the battery: it checks the time once a minute and redraws only
  when the text changes.

## Fuzziness

Choose how fuzzy in the watch face’s settings, which you open from the face in
the Pebble app on your phone.

- **5 minutes** (the default): the time to the nearest five minutes, such as
  “Twenty-five past two”.
- **15 minutes**: the time to the nearest quarter hour, such as “Half past
  two”.
- **Meal times (halfling)**: a meal for every three hours, counted the way a
  hobbit would: Sleep, Breakfast, Second Breakfast, Elevenses, Lunch,
  Afternoon tea, Dinner and Supper.
- **Part of the day**: Night, Early morning, Morning, Almost noon, Noon,
  Afternoon, Evening and Late evening, also in three-hour blocks.
- **Part of the week**: Start of week, Middle of week, End of week, and
  Weekend!

The three-hour blocks are KDE’s, odd as some of them are: “Breakfast” starts
at 03:00, and “Noon” lasts until 14:59.

## Languages

The face speaks your watch’s language: English, French, German, Spanish,
Italian, Portuguese (European) or Dutch, in KDE’s translations
(Dutch is a separate translation). Any other language
shows English.

![Half past two](screenshots/emery/15-minutes-en.png) ![Deux heures et demi](screenshots/emery/15-minutes-fr.png) ![Halb drei](screenshots/emery/15-minutes-de.png) ![Las dos y media](screenshots/emery/15-minutes-es.png) ![Le due e mezza](screenshots/emery/15-minutes-it.png) ![Duas e meia](screenshots/emery/15-minutes-pt.png)

## App store description

Grosso Modo tells the time, roughly. A watch face that spells out the time the way you'd say it: “Twenty-five past eleven”, “Quarter to three”, or just “Lunch”.

You choose how fuzzy it is in the settings: the nearest five minutes, the nearest quarter hour, meal times as a hobbit counts them (Second Breakfast, Elevenses, Afternoon tea…), the part of the day, or the part of the week.

It uses your watch's language: English, French, German, Spanish, Italian, Portuguese or Dutch. The text is large white EB Garamond on black. It's sized to fit every screen and moves up out of the way of Timeline Quick View. It works on every Pebble, from the original to the Pebble Time 2 and Round 2. It checks the time once a minute and only redraws when the words change, so it's light on the battery.

A port of KDE Plasma's Fuzzy time Clock widget, with its phrases and translations. Free and open source.

Built with Claude as coding assistant; designed and tested by me.

## Building and installing

Requirements: the [Pebble tool](https://developer.repebble.com/sdk) 5.0.23 or
later with an SDK that includes flint and gabbro (4.9.127 or later).

```sh
pebble build                        # all seven platforms → build/<folder name>.pbw
pebble install --emulator emery     # try it in an emulator
pebble emu-app-config               # try the settings page on your laptop
pebble install --phone <phone IP>   # install on a watch through the Pebble app
```

The project also builds in CloudPebble: it uses the standard `wscript`, and
all generated files are committed, so building needs no Python.

## Development

- `tests/run.sh`: host tests, needing only a C compiler, Python 3 and node.
  They compare the C phrase selection with a line-by-line Python port of
  KDE’s QML for every minute of every weekday at every level (50,400 cases),
  and test the settings page.
- The phrases are in `resources/lang/<lang>.json`, one per line and in the
  same order in every language: line 10 of `fr.json` translates line 10 of
  `en.json`. `tools/gen_lang.py` turns them into `resources/lang/*.bin`,
  computes the layout of every phrase on every watch
  (`resources/layout/layout~<watch>.bin`), draws the menu icon
  (`resources/images/menu_icon.png`), and writes the resources into
  `package.json` and the font sizes into `src/c/lang_table.h`; `--check`
  verifies that the committed files are up to date, and `--report` prints
  the font sizes per watch. It reads the
  glyphs with the Pebble SDK’s own font converter, so it needs the Pebble
  tool (it uses the tool’s Python by itself). After changing a phrase, run
  it, `tools/gen_webfont.py` and `tools/fitcheck.py`, and list the change
  under Licensing below.
- `tools/gen_webfont.py` cuts the font down to the characters of the
  phrases for the settings page’s example (`src/pkjs/example_font.js`);
  `--check` verifies that it is up to date. It runs with
  [uv](https://docs.astral.sh/uv/), which fetches the fontTools version it
  needs.
- `tools/fitcheck.py` draws every phrase on each emulator, with and without
  Timeline Quick View, and checks that the watch draws exactly the pixels of
  the computed layouts. It stops at the first app fault. All seven take about
  45 minutes: 2½ to 5 minutes each for the smaller screens, 12 for emery and
  14 for gabbro.
- `tools/screenshots.py` takes the screenshots in
  `screenshots/<watch>/<level>-<lang>.png`: every fuzziness level in every
  language on every watch, all at Wednesday 14:24, the moment of the
  settings page’s example. Run it after changing what the face looks like;
  `python3 tools/screenshots.py emery gabbro` takes only those watches. Since
  the emulators cannot change their language, it uses the locale-test build
  described below, which stays installed on the emulators afterwards
  (`pebble install --emulator <watch>` puts the face back). About 2 minutes
  per watch. It also combines each language’s five levels into an animated
  GIF for the app store, `screenshots/<watch>/<watch>_<lang>.gif`, named so
  that `pebble publish --screenshots` can tell the watch;
  `--gifs-only` remakes just those from the screenshots, in seconds.
- `tests/emu_settings.py --emulator emery` opens the settings page of the
  face running on that emulator without a browser and prints what it shows;
  with `FUZZINESS=3` it also saves that value, as the Save button would.
- `tools/fitcheck.py --locale-test` builds the face into
  `build/locale-test.pbw` with a locale that changes on each `pebble emu-tap`,
  since the emulators cannot change their language. This and the checking
  app are in `tools/c/`; `src/c/` holds only the watch face, and its
  `config.h` has one debug switch, `DEBUG_LOG` (log output).
- `DESIGN.md` explains the design decisions; the original plan, with its
  research notes and screenshots, is in git history.

## Credits

The phrases and the way they are chosen come from the Fuzzy Clock widget in
KDE Plasma ([kdeplasma-addons](https://invent.kde.org/plasma/kdeplasma-addons),
`applets/fuzzy-clock`), by:

Heena Mahour (2013), Sebastian Kügler (2013), Martin Klapetek (2013), David Edmundson (2014), Kai Uwe Broulik (2014).

Translations:

- French: Francescu GAROBY (2007), Mickael Sibelle (2008, 2009), Xavier Besnard (2013), Sebastien Renard (2013), Thomas Vergnaud (2015), Simon Depiets (2018, 2019), Xavier Besnard (2023).
- German: Thomas Reitelbach (2008), Frederik Schwarzer (2008-2009, 2015), Burkhard Lück (2014, 2017-2019).
- Spanish: Santiago Fernández Sancho (2007-2008), Enrique Matias Sanchez (Quique) (2007-2009), Mario Young (2008), Ignacio A. Poggi (2008), Jaime Robles (2009), Javier Vinal (2012, 2014), Eloy Cuadra (2014, 2017-2019, 2025-2026).
- Italian: Gianmatteo Fabbri (2008), Vincenzo Reale (2009, 2014-2015, 2026), Paolo Zamponi (2017, 2018, 2019).
- Portuguese: José Nuno Coelho Pires (2019).

The font is [EB Garamond](https://github.com/octaviopardo/EBGaramond12)
Medium, designed by Georg Duffner and Octavio Pardo, © 2017 The EB Garamond
Project Authors, under the SIL Open Font License 1.1.

The settings page uses [Clay](https://github.com/pebble-dev/clay)
(`@rebble/clay` 1.1.0, MIT), which is bundled into the phone-side JavaScript.
Its layout and its Restore defaults / Save bar come from the author’s Decimal
Time watch face.

## Licensing

This project follows the [REUSE](https://reuse.software) specification:
every file states its license, the license texts are in `LICENSES/`, and
`reuse lint` passes.

- **AGPL-3.0-or-later**: this project’s own code, documentation and tools,
  the menu icon (a picture of two letters of EB Garamond, not a font) and
  the screenshots, © 2026 Quartz Calibrator.
- **GPL-2.0-or-later**: the parts derived from KDE’s Fuzzy Clock:
  `src/c/fuzzy.c` and `fuzzy.h` (the phrase selection and the phrase order,
  ported from `FuzzyClock.qml`), `tests/reference.py` (a line-by-line port of
  the same function), and the phrases, `resources/lang/*.json` (KDE’s
  English phrases and translations), with the `.bin` files made from them.
  They keep the copyright lines of KDE’s authors and translators.
- **MIT**: `wscript`, the unchanged project template of the Pebble tool; and
  Clay, an npm dependency bundled into the built app’s phone-side JavaScript.
- **OFL-1.1**: the font, `resources/fonts/EBGaramond-Medium.ttf`, copied
  without changes from the EB Garamond project; the font resources that
  `pebble build` makes from it; and `src/pkjs/example_font.js`, the font cut
  down to the phrases’ characters for the settings page. The license allows
  bundling the font with software under any license; the font itself stays
  under the OFL.

None of the five translation files states a license of its own: the German
and Portuguese ones say nothing, the French and Italian ones have the
unfilled template line “same license as the PACKAGE package”, and the Spanish
one says “same license as the kdeplasma-addons package”. So all fall back to
the license of the widget, GPL-2.0-or-later.

GPL-2.0-or-later code may be used under GPL version 3, and section 13 of
GPLv3 allows combining GPLv3 code with code under the GNU Affero GPL version
3. The watch face as a whole is therefore distributed under the terms of
AGPL-3.0-or-later, while the KDE-derived files remain available under
GPL-2.0-or-later. As GPLv3 section 5a asks, the modified KDE-derived files say
that they were modified and when: `fuzzy.c`, `fuzzy.h` and `reference.py`
carry dated “Modified” notices. The phrases are KDE’s own:
`resources/lang/*.json` holds the strings of `FuzzyClock.qml` and of the
five translation files at kdeplasma-addons commit `d3f81320`, copied on
2026-11-29 without changes. Changes to the phrases since then: none.

## How this was made

I designed this watch face and wrote its specification. The code
was written by Claude (Anthropic) from my instructions. I reviewed
every change, tested it in the emulators and on my own watch, and I'm
responsible for the result.

[//]: # (This file is part of pebble-deciteime, which is a Pebble watch face made by Ewout Klimbie)
