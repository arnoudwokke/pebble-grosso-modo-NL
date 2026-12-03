#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Quartz Calibrator
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Screenshots of the face at every fuzziness level, in every language, on every watch.

For each watch in package.json this boots its emulator, installs the face,
and for each language and level sets the clock (pebble emu-set-time) and the
level (pebble send-app-message) and saves a screenshot as

    screenshots/<watch>/<level>-<lang>.png

<level> is 5-minutes, 15-minutes, meal-times, part-of-day or part-of-week.
Every screenshot shows the same moment: the settings page's example,
Wednesday 14:24 (EXAMPLE in tools/gen_lang.py), so each one shows the phrase
the settings page gives as that level's example.

Then it combines each language's five screenshots into an animated GIF for
the app store, from the finest level to the fuzziest:

    screenshots/<watch>/<watch>_<lang>.gif

The name starts with the watch and an underscore because `pebble publish
--screenshots` reads the watch from there.

The emulators cannot change their language, so the face installed is the
locale-test build of tools/fitcheck.py (tools/c/locale_test.c): the release
face, except that its locale comes from a list, the next one on each
`pebble emu-tap`. It is built from the working tree, so `pebble build` is not
needed first. It stays installed on the emulators afterwards;
`pebble install --emulator WATCH` puts the release face back.

    python3 tools/screenshots.py                 # every watch
    python3 tools/screenshots.py emery gabbro    # just these
    python3 tools/screenshots.py --gifs-only     # only the GIFs, from the screenshots there

Takes under 2 minutes per watch, 12 for all seven; the GIFs alone take a few
seconds. Needs pebble-tool 5.2 or later (emu-set-time, send-app-message). It
runs in the Pebble tool's Python, which has Pillow for the GIFs.
"""

import argparse
import datetime
import json
import re
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'tools'))
import fitcheck  # noqa: E402  (make_variant: the locale-test build)
import gen_lang  # noqa: E402  (LANGS, EXAMPLE)

SHOTS = ROOT / 'screenshots'

# The file names of fuzziness levels 1-5 (the names in src/pkjs/settings_page.js).
LEVELS = ['5-minutes', '15-minutes', 'meal-times', 'part-of-day', 'part-of-week']

# How long each level shows in the GIFs: time to read the longest phrase.
GIF_FRAME_MS = 2000


def shot_time():
    """The settings page's example moment, as Unix seconds for the host's time zone.

    The emulator keeps the host's time zone, so the face shows this time.
    2026-11-22 was a Sunday, wday 0 in struct tm.
    """
    e = gen_lang.EXAMPLE
    day = datetime.date(2026, 11, 22) + datetime.timedelta(days=e['wday'])
    return int(datetime.datetime.combine(day, datetime.time(e['hour'], e['minute'])).timestamp())


def test_locales():
    """The locale-test build's locales, in tap order (LOCALES in tools/c/locale_test.c)."""
    text = (ROOT / 'tools' / 'c' / 'locale_test.c').read_text()
    m = re.search(r'LOCALES\[\]\s*=\s*\{(.*?)\};', text, re.S)
    if not m:
        sys.exit('tools/c/locale_test.c: no LOCALES list found')
    return re.findall(r'"(\w+)"', m.group(1))


def pebble(*args, retries=2):
    """Runs a pebble-tool command; retries a couple of times, as emulators can be slow to answer."""
    for attempt in range(retries + 1):
        result = subprocess.run(['pebble', *args], cwd=ROOT, capture_output=True, text=True)
        if result.returncode == 0:
            return
        if attempt == retries:
            sys.exit('pebble %s failed:\n%s%s' % (' '.join(args), result.stdout, result.stderr))
        time.sleep(3)


def capture(platform, pbw, key, locales):
    print('==', platform, flush=True)
    emu = ['--emulator', platform]
    # A fresh emulator: installing on a running one can leave it on the
    # launcher instead of starting the face.
    subprocess.run(['pebble', 'kill'], cwd=ROOT, capture_output=True)
    pebble('install', *emu, str(pbw))
    out = SHOTS / platform
    out.mkdir(parents=True, exist_ok=True)
    when = str(shot_time())
    level_now = None  # unknown: the face keeps the level of an earlier run
    done = set()
    for i, locale in enumerate(locales):
        if i:
            pebble('emu-tap', *emu)  # the next locale, read at the face's next refresh
            time.sleep(0.5)
        lang = locale[:2]
        if lang not in gen_lang.LANGS or lang in done:
            continue  # shows English
        for level, name in enumerate(LEVELS, 1):
            pebble('emu-set-time', *emu, when)
            # The face reads the time and the locale again when the level
            # changes; sending the level it has already would change nothing.
            if level_now in (None, level):
                pebble('send-app-message', *emu, '--int', '%d=%d' % (key, level % len(LEVELS) + 1))
            pebble('send-app-message', *emu, '--int', '%d=%d' % (key, level))
            level_now = level
            time.sleep(0.5)  # one redraw
            path = out / ('%s-%s.png' % (name, lang))
            # --no-correction: the colors the app draws, not sunlight-shaded ones.
            pebble('screenshot', *emu, '--no-open', '--no-correction', str(path))
            print('  ', path.relative_to(ROOT), flush=True)
        done.add(lang)
        if done == set(gen_lang.LANGS):
            break
    # Leave the face before stopping the emulator: its phone-side JavaScript
    # then shuts down, and the emulator saves the settings page's values
    # properly. Stopped while that JavaScript runs, it can leave them
    # half-written, and the settings page then opens with the defaults.
    pebble('emu-button', *emu, 'click', 'select')
    time.sleep(1)
    subprocess.run(['pebble', 'kill'], cwd=ROOT, capture_output=True)


def make_gifs(platform):
    """Per language, the screenshots of its five levels as one looping GIF.

    The frames keep the screenshots' pixels exactly. The watches draw at most
    64 colours, so one palette serves every frame; the round watches' corners,
    outside the screen, are transparent in the screenshots and stay so.
    """
    from PIL import Image
    out = SHOTS / platform
    for lang in gen_lang.LANGS:
        paths = [out / ('%s-%s.png' % (name, lang)) for name in LEVELS]
        for p in paths:
            if not p.exists():
                sys.exit('%s is missing: take the screenshots first' % p.relative_to(ROOT))
        frames = [Image.open(p).convert('RGBA') for p in paths]
        colors = set()
        for im in frames:
            colors.update(c for _, c in im.getcolors(im.width * im.height))
        if any(c[3] not in (0, 255) for c in colors):
            sys.exit('%s: partly transparent pixels; a GIF cannot hold those' % out.relative_to(ROOT))
        opaque = sorted(c for c in colors if c[3] == 255)
        clear = len(opaque)  # the transparent colour's index, after the others
        lut = {bytes(c): i for i, c in enumerate(opaque)}
        lut.update((bytes(c), clear) for c in colors if c[3] == 0)
        palette = [v for c in opaque for v in c[:3]] + [0, 0, 0]
        indexed = []
        for im in frames:
            rgba = im.tobytes()
            data = bytes(lut[rgba[i:i + 4]] for i in range(0, len(rgba), 4))
            p = Image.frombytes('P', im.size, data)
            p.putpalette(palette)
            indexed.append(p)
        has_clear = len(lut) > len(opaque)
        gif = out / ('%s_%s.gif' % (platform, lang))
        indexed[0].save(gif, save_all=True, append_images=indexed[1:], duration=GIF_FRAME_MS,
                        loop=0, **({'transparency': clear} if has_clear else {}))
        print('  ', gif.relative_to(ROOT), flush=True)


def main():
    gen_lang.use_pebble_python(__file__)
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('watches', nargs='*', metavar='WATCH', help='default: every watch in package.json')
    ap.add_argument('--gifs-only', action='store_true',
                    help='only make the GIFs, from the screenshots already in screenshots/')
    args = ap.parse_args()
    package = json.loads((ROOT / 'package.json').read_text())
    all_platforms = package['pebble']['targetPlatforms']
    platforms = args.watches or all_platforms
    unknown = sorted(set(platforms) - set(all_platforms))
    if unknown:
        sys.exit('Unknown watch: %s (choose from %s)' % (', '.join(unknown), ', '.join(all_platforms)))
    if args.gifs_only:
        for platform in platforms:
            print('==', platform, flush=True)
            make_gifs(platform)
        return
    locales = test_locales()
    missing = [l for l in gen_lang.LANGS if l not in {loc[:2] for loc in locales}]
    if missing:
        sys.exit('tools/c/locale_test.c has no locale for %s' % ', '.join(missing))

    with tempfile.TemporaryDirectory(prefix='screenshots-') as t:
        print('building the locale-test face', flush=True)
        proj = fitcheck.make_variant(Path(t), locale_test=True)
        pbw = next((proj / 'build').glob('*.pbw'))
        key = json.loads((proj / 'build' / 'appinfo.json').read_text())['appKeys']['FUZZINESS']
        for platform in platforms:
            t0 = time.time()
            capture(platform, pbw, key, locales)
            make_gifs(platform)
            print('   %.0f s' % (time.time() - t0), flush=True)


if __name__ == '__main__':
    main()
