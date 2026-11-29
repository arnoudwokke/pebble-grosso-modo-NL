#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Quartz Calibrator
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Measure on the emulators which fonts fit every phrase; build the development apps.

  tools/fitcheck.py [PLATFORM ...]   writes tools/fit_results.json
  tools/fitcheck.py --locale-test    writes build/locale-test.pbw

The development-only versions of the app are in tools/c/. make_variant()
builds one in a temporary copy of the project:

  fitcheck.c     in place of src/c/main.c: for every language and font, lays
                 out every phrase and checks the drawn pixels. It runs on each
                 emulator, first with the screen unobstructed, then with
                 Timeline Quick View shown; a font fits a language on a
                 platform if no phrase fails in either pass. With SHOWCASE it
                 shows chosen phrases instead (tools/previews.py).
  locale_test.c  added to the face: the locale comes from a list, the next one
                 on each `pebble emu-tap` (the emulators cannot change their
                 language). Install it with
                 `pebble install --emulator PLATFORM build/locale-test.pbw`;
                 each tap takes effect at the next minute.
"""

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'tools'))
import gen_lang  # noqa: E402  (FONTS, LANGS, PLATFORMS)

FONT_IDS = [f for f, _, _ in gen_lang.FONTS]
RESULTS = ROOT / 'tools' / 'fit_results.json'
DEV_C = ROOT / 'tools' / 'c'


def run(*args, cwd, timeout=300, check=True):
    p = subprocess.run(args, cwd=cwd, capture_output=True, text=True, timeout=timeout)
    if check and p.returncode:
        sys.exit(f'{" ".join(args)} failed:\n{p.stdout}\n{p.stderr}')
    return p


def make_variant(tmp, showcase=None, locale_test=False):
    """Builds a temporary copy of the project with a development app from tools/c/.

    showcase: [(lang, font, phrase index)] to show instead of measuring.
    locale_test: the face itself, with tools/c/locale_test.c and its log on.
    """
    proj = tmp / 'proj'
    shutil.copytree(ROOT, proj, ignore=shutil.ignore_patterns(
        '.git', 'build', '.venv', 'node_modules', '.lock-waf*', 'docs', 'assets'))
    src = proj / 'src/c'
    if locale_test:
        shutil.copy(DEV_C / 'locale_test.c', src)
        cfg = src / 'config.h'
        text = cfg.read_text()
        if '// #define DEBUG_LOG' not in text:
            sys.exit('src/c/config.h has no "// #define DEBUG_LOG" line to switch on')
        cfg.write_text(text.replace('// #define DEBUG_LOG', '#define DEBUG_LOG')
                       + '\n// tools/fitcheck.py --locale-test\n'
                       'const char *locale_test_get(void);\n'
                       '#define i18n_get_system_locale locale_test_get\n')
    else:
        (src / 'main.c').unlink()
        text = (DEV_C / 'fitcheck.c').read_text()
        if showcase is not None:
            text = '#define SHOWCASE\n' + text
            rows = ''.join(f'  {{LANG_{l.upper()}, FONT_{f.upper()}, {i}}},\n'
                           for l, f, i in showcase)
            (src / 'showcase.h').write_text(
                'static const ShowcaseItem SHOWCASE_ITEMS[] = {\n' + rows + '};\n')
        (src / 'fitcheck.c').write_text(text)
    run('pebble', 'build', cwd=proj, timeout=600)
    return proj


class Emulator:
    """One emulator with its log captured to a file from before the app starts."""

    def __init__(self, proj, platform, logfile):
        self.proj, self.platform, self.logfile = proj, platform, logfile
        run('pebble', 'kill', cwd=proj, check=False)
        env = dict(os.environ, PYTHONUNBUFFERED='1')
        self.out = open(logfile, 'w')
        self.logs = subprocess.Popen(['pebble', 'logs', '--emulator', platform], cwd=proj,
                                     stdout=self.out, stderr=subprocess.STDOUT, env=env)
        time.sleep(25)  # the log command boots the emulator
        for attempt in range(3):  # a slow boot can make the first install fail
            if not run('pebble', 'install', '--emulator', platform, cwd=proj, timeout=300,
                       check=attempt == 2).returncode:
                break
            time.sleep(15)

    def lines(self):
        return [l for l in Path(self.logfile).read_text(errors='replace').splitlines()
                if 'fitcheck.c' in l]

    def wait(self, pattern, timeout):
        rx = re.compile(pattern)
        end = time.time() + timeout
        while time.time() < end:
            for line in self.lines():
                m = rx.search(line)
                if m:
                    return m
            time.sleep(1)
        return None

    def pebble(self, *args, check=True):
        return run('pebble', *args, '--emulator', self.platform, cwd=self.proj, check=check)

    def close(self):
        self.logs.terminate()
        self.logs.wait()
        self.out.close()
        run('pebble', 'kill', cwd=self.proj, check=False)


def parse(lines, q):
    area = results = None
    for line in lines:
        m = re.search(rf'FITAREA q{q} (-?\d+) (-?\d+) (\d+) (\d+) (\d+) (\d+) (\d) (\d) (\d+)', line)
        if m:
            v = list(map(int, m.groups()))
            area = {'area': v[0:4], 'display': {'w': v[4], 'h': v[5], 'round': bool(v[6]),
                                                'unobstructed_api': bool(v[7])}, 'heap_free': v[8]}
            results = {}
        m = re.search(rf'FIT q{q} (\w\w) (\w+) f=(\d+) c=(\d+) i=(-?\d+) s=([\d,]+)', line)
        if m and results is not None:
            lang, font, fails, clipped, first, sizes = m.groups()
            results.setdefault(lang, {})[font] = {
                'fails': int(fails), 'clipped': int(clipped), 'first_fail': int(first),
                'sizes': [int(s) for s in sizes.split(',')]}
    return area, results


def measure(proj, platform, tmp):
    emu = Emulator(proj, platform, tmp / f'{platform}.log')
    try:
        if not emu.wait(r'FITDONE q0', 1800):
            sys.exit(f'{platform}: no FITDONE q0; log in {emu.logfile}')
        info, normal = parse(emu.lines(), 0)
        quick = None
        if info['display']['unobstructed_api']:
            emu.pebble('emu-set-timeline-quick-view', 'on')
            if emu.wait(r'FITAREA q1', 20):
                if not emu.wait(r'FITDONE q1', 1800):
                    sys.exit(f'{platform}: no FITDONE q1; log in {emu.logfile}')
                qinfo, quick = parse(emu.lines(), 1)
                info['quick_view_area'] = qinfo['area']
            emu.pebble('emu-set-timeline-quick-view', 'off', check=False)
        info.setdefault('quick_view_area', None)
    finally:
        emu.close()
    results = {}
    for lang in gen_lang.LANGS:
        for font in FONT_IDS:
            r = dict(normal[lang][font])
            q = quick[lang][font] if quick else None
            r['quick_view'] = q
            r['fits'] = r['fails'] == 0 and (q is None or q['fails'] == 0)
            results.setdefault(lang, {})[font] = r
    info['results'] = results
    return info


def dumps(value, depth=0):
    """JSON for fit_results.json: nested objects one key per line, down to one
    line per platform, language and font."""
    if depth >= 5 or not isinstance(value, dict) or not value:
        return json.dumps(value, sort_keys=True)
    pad = ' ' * (depth + 1)
    items = [f'{pad}{json.dumps(k)}: {dumps(v, depth + 1)}' for k, v in sorted(value.items())]
    return '{\n' + ',\n'.join(items) + '\n' + ' ' * depth + '}'


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('platforms', nargs='*', default=gen_lang.PLATFORMS)
    ap.add_argument('--locale-test', action='store_true',
                    help='build the face with tools/c/locale_test.c into build/locale-test.pbw')
    args = ap.parse_args()
    with tempfile.TemporaryDirectory(prefix='fitcheck-') as t:
        tmp = Path(t)
        if args.locale_test:
            proj = make_variant(tmp, locale_test=True)
            out = ROOT / 'build' / 'locale-test.pbw'
            out.parent.mkdir(exist_ok=True)
            shutil.copy(next((proj / 'build').glob('*.pbw')), out)
            print(f'wrote {out.relative_to(ROOT)}; install it with '
                  f'pebble install --emulator PLATFORM {out.relative_to(ROOT)}')
            return
        proj = make_variant(tmp)
        fit = json.loads(RESULTS.read_text()) if RESULTS.exists() else {'platforms': {}}
        for platform in args.platforms:
            t0 = time.time()
            fit['platforms'][platform] = measure(proj, platform, tmp)
            ok = sum(r['fits'] for l in fit['platforms'][platform]['results'].values()
                     for r in l.values())
            print(f'{platform}: {ok} of {len(gen_lang.LANGS) * len(FONT_IDS)} fit '
                  f'({time.time() - t0:.0f} s)', flush=True)
        fit['platforms'] = {p: fit['platforms'][p] for p in gen_lang.PLATFORMS
                            if p in fit['platforms']}
        fit['sdk'] = run('pebble', 'sdk', 'list', cwd=ROOT).stdout.split('\n')[1].strip()
        RESULTS.write_text(dumps(fit) + '\n')


if __name__ == '__main__':
    main()
