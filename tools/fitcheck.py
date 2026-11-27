#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Quartz Calibrator
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Measure on the emulators which fonts fit every phrase, and take screenshots.

  tools/fitcheck.py [PLATFORM ...]           writes tools/fit_results.json
  tools/fitcheck.py --screens DIR [PLATFORM ...]

Builds a temporary copy of the project with FIT_CHECK on (src/c/config.h),
installs it on each emulator, and reads the log lines of src/c/fitcheck.c:
first with the screen unobstructed, then with Timeline Quick View shown.
A font fits a language on a platform if no phrase fails in either pass.

--screens builds the SHOWCASE variant instead and saves one screenshot per
phrase listed by screen_items().
"""

import argparse
import json
import os
import re
import shutil
import struct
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


def run(*args, cwd, timeout=300, check=True):
    p = subprocess.run(args, cwd=cwd, capture_output=True, text=True, timeout=timeout)
    if check and p.returncode:
        sys.exit(f'{" ".join(args)} failed:\n{p.stdout}\n{p.stderr}')
    return p


def make_variant(tmp, showcase=None):
    proj = tmp / 'proj'
    shutil.copytree(ROOT, proj, ignore=shutil.ignore_patterns(
        '.git', 'build', '.venv', 'node_modules', '.lock-waf*', 'docs', 'assets'))
    cfg = proj / 'src/c/config.h'
    text = cfg.read_text().replace('// #define FIT_CHECK', '#define FIT_CHECK')
    if showcase is not None:
        text = text.replace('#define FIT_CHECK', '#define FIT_CHECK\n#define SHOWCASE')
        rows = ''.join(f'  {{LANG_{l.upper()}, FONT_{f.upper()}, {i}}},\n' for l, f, i in showcase)
        (proj / 'src/c/showcase.h').write_text(
            'static const ShowcaseItem SHOWCASE_ITEMS[] = {\n' + rows + '};\n')
    cfg.write_text(text)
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


def phrases(lang):
    data = (ROOT / f'resources/lang/{lang}.bin').read_bytes()
    out = []
    for i in range(gen_lang.PHRASES):
        (start,) = struct.unpack_from('<H', data, 2 * i)
        out.append(data[start:data.index(b'\0', start)].decode())
    return out


def screen_items(platform, fit):
    """Phase 1 screenshots: every font valid for de; en gothic_bold and a Bitham font
    with an o’clock phrase; fr gothic and gothic_bold; each language's longest phrase."""
    res = fit['platforms'][platform]['results']
    def longest(lang, cond=lambda s: True):
        p = phrases(lang)
        return max((i for i in range(len(p)) if cond(p[i])), key=lambda i: (len(p[i]), -i))
    items = []
    de = longest('de')
    for f in FONT_IDS:
        if res['de'][f]['fits']:
            items.append(('de', f, de))
    oclock = longest('en', lambda s: gen_lang.RSQUO in s)
    items.append(('en', 'gothic_bold', oclock))
    bitham = [f for f in ('bitham_black', 'bitham_bold', 'bitham_light') if res['en'][f]['fits']]
    items.append(('en', (bitham or ['bitham_black'])[0], oclock))
    fr = longest('fr')
    items += [('fr', 'gothic', fr), ('fr', 'gothic_bold', fr)]
    return items


def screens(platforms, outdir, tmp):
    fit = json.loads(RESULTS.read_text())
    outdir.mkdir(parents=True, exist_ok=True)
    index_file = outdir / 'index.json'
    index = json.loads(index_file.read_text()) if index_file.exists() else []
    for platform in platforms:
        items = screen_items(platform, fit)
        proj = make_variant(tmp / platform, showcase=items)
        emu = Emulator(proj, platform, tmp / f'{platform}-screens.log')
        index = [e for e in index if e['platform'] != platform]
        try:
            for n, (lang, font, i) in enumerate(items):
                m = emu.wait(rf'SHOT {n} \w\w \w+ \d+ size=(-?\d+)', 60)
                if not m:
                    sys.exit(f'{platform}: no SHOT {n}; log in {emu.logfile}')
                time.sleep(1)
                name = f'{platform}-{n:02d}-{lang}-{font}.png'
                emu.pebble('screenshot', '--no-open', str(outdir / name))
                index.append({'file': name, 'platform': platform, 'lang': lang, 'font': font,
                              'phrase': i, 'text': phrases(lang)[i], 'size': int(m.group(1)),
                              'offered': fit['platforms'][platform]['results'][lang][font]['fits']})
                emu.pebble('emu-tap')
        finally:
            emu.close()
        index.sort(key=lambda e: (gen_lang.PLATFORMS.index(e['platform']), e['file']))
        index_file.write_text(json.dumps(index, indent=1, ensure_ascii=False) + '\n')


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('platforms', nargs='*', default=gen_lang.PLATFORMS)
    ap.add_argument('--screens', type=Path, metavar='DIR')
    args = ap.parse_args()
    with tempfile.TemporaryDirectory(prefix='fitcheck-') as t:
        tmp = Path(t)
        if args.screens:
            screens(args.platforms, args.screens.resolve(), tmp)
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
        RESULTS.write_text(json.dumps(fit, indent=1, sort_keys=True) + '\n')


if __name__ == '__main__':
    main()
