#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Quartz Calibrator
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Check on the emulators that the watch draws exactly the computed layouts; build the locale test.

  tools/fitcheck.py [WATCH ...]      every phrase on these emulators (default: all seven)
  tools/fitcheck.py --locale-test    writes build/locale-test.pbw

The development-only versions of the app are in tools/c/. make_variant()
builds one in a temporary copy of the project:

  fitcheck.c     in place of src/c/main.c: draws every phrase in every
                 language with the face's own layout code and logs, per group
                 of phrases, how many pixels it drew and a hash of their
                 places, and whether any touches the display edge or leaves
                 the free area. It runs on each emulator on the full screen,
                 then with Timeline Quick View shown. The pixels must be
                 exactly those of the layouts tools/gen_lang.py computes.
  locale_test.c  added to the face: the locale comes from a list, the next one
                 on each `pebble emu-tap` (the emulators cannot change their
                 language). Install it with
                 `pebble install --emulator WATCH build/locale-test.pbw`;
                 each tap takes effect at the next minute.

Each emulator's log is kept in build/fitcheck-WATCH.log. The check stops
at the first app fault. A fault whose PC lies outside the app is in the
firmware; the SDK has its symbols, in sdk-core/pebble/WATCH/qemu/WATCH_sdk_debug.elf
(on Linux the SDK is in ~/.local/share/pebble-sdk/SDKs/current/):

  arm-none-eabi-addr2line -f -e .../WATCH_sdk_debug.elf PC

Takes 2½ to 5 minutes per emulator with a 144 or 180 px screen, about 12 on
emery and 14 on gabbro.
"""

import argparse
import os
import random
import re
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'tools'))
import gen_lang  # noqa: E402  (the layouts, LANGS, WATCHES)

DEV_C = ROOT / 'tools' / 'c'
CHUNK = 41  # phrases per log line, as in tools/c/fitcheck.c
MASK = 0xFFFFFFFF


def run(*args, cwd, timeout=300, check=True):
    p = subprocess.run(args, cwd=cwd, capture_output=True, text=True, timeout=timeout)
    if check and p.returncode:
        sys.exit(f'{" ".join(args)} failed:\n{p.stdout}\n{p.stderr}')
    return p


def make_variant(tmp, locale_test=False, run_id=0):
    """Builds a temporary copy of the project with a development app from tools/c/.

    locale_test: the face itself, with tools/c/locale_test.c and its log on.
    Otherwise fitcheck.c, which writes `run_id` in its log (FITCHECK_RUN).
    """
    proj = tmp / 'proj'
    shutil.copytree(ROOT, proj, ignore=shutil.ignore_patterns(
        '.git', 'build', '.venv', 'node_modules', '.lock-waf*'))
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
        shutil.copy(DEV_C / 'fitcheck.c', src)
        cfg = src / 'config.h'
        cfg.write_text(cfg.read_text() + f'\n#define FITCHECK_RUN {run_id}  // tools/fitcheck.py\n')
    run('pebble', 'build', cwd=proj, timeout=600)
    return proj


class Emulator:
    """One emulator with its log captured to a file from before the app starts."""

    def __init__(self, proj, platform, logfile, run_id):
        self.proj, self.platform, self.logfile, self.run_id = proj, platform, logfile, run_id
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

    def log(self):
        """The log from this build's first line on; empty until it has started.

        At boot the emulator starts the face installed last, which can be an
        earlier build; its lines come before this one's."""
        text = Path(self.logfile).read_text(errors='replace')
        m = re.search(rf'^.*FITAREA .* run={self.run_id}\b', text, re.M)
        return text[m.start():] if m else ''

    def wait(self, q, stall=120):
        """The log lines of pass q (0: full screen, 1: Quick View shown) once it
        is done. None if the app crashed or started again (the watch restarts a
        crashed face, from the first phrase), or logged nothing new for `stall`
        seconds."""
        size, last_change = -1, time.time()
        while time.time() - last_change < stall:
            log = self.log()
            if 'App fault' in log or log.count('FITAREA') > q + 1:
                return None
            done = re.search(rf'FITDONE q{q}\b', log)
            if done:
                return log[log.index(f'FITAREA q{q} '):done.end()].splitlines()
            if len(log) != size:
                size, last_change = len(log), time.time()
            time.sleep(1)
        return None

    def tail(self, n=15):
        return '\n'.join(Path(self.logfile).read_text(errors='replace').splitlines()[-n:])

    def pebble(self, *args, check=True):
        return run('pebble', *args, '--emulator', self.platform, cwd=self.proj, check=check)

    def close(self):
        self.logs.terminate()
        self.logs.wait()
        self.out.close()
        run('pebble', 'kill', cwd=self.proj, check=False)


def mix(x, y):
    """A pixel's place mixed into 32 bits, as prv_mix() in tools/c/fitcheck.c."""
    v = (x * 65536 + y) & MASK
    v ^= v >> 16
    v = (v * 0x7FEB352D) & MASK
    v ^= v >> 15
    v = (v * 0x846CA68B) & MASK
    v ^= v >> 16
    return v


def expected(computed, watch, area):
    """{(lang, chunk): (pixels, hash)}: what the watch must draw, from the computed layouts."""
    wl = computed.layouts[watch]
    out = {}
    for lang in gen_lang.LANGS:
        for i in range(gen_lang.PHRASES):
            layout = wl.layouts[(area, lang, i)]
            phrase, font = computed.phrases[lang][i], computed.fonts(layout.size)
            ink = set()
            for s, e, pen, baseline in layout.lines:
                ink.update(font.ink(phrase[s:e], pen, baseline))
            pixels, h = out.get((lang, i // CHUNK), (0, 0))
            out[(lang, i // CHUNK)] = (pixels + len(ink), (h + sum(mix(x, y) for x, y in ink)) & MASK)
    return out


def compare(lines, computed, watch, q):
    """Problems found in the log lines of pass q; empty if none."""
    wl = computed.layouts[watch]
    problems = []
    area = re.search(rf'FITAREA q{q} (\d+)', '\n'.join(lines))
    if not area or int(area.group(1)) != wl.areas[q]:
        problems.append(f'q{q}: free area {area and area.group(1)} px high, '
                        f'gen_lang.py expects {wl.areas[q]}')
    want = expected(computed, watch, q)
    got = {}
    for line in lines:
        m = re.search(rf'FIT q{q} (\w\w) (\d+) n=(\d+) h=(\d+) e=(\d+) f=(-?\d+)', line)
        if m:
            lang, chunk, n, h, e, f = m.groups()
            got[(lang, int(chunk))] = (int(n), int(h))
            if int(e):
                problems.append(f'q{q} {lang}: {e} phrases touch the edge, first {f}')
    for key, value in want.items():
        if got.get(key) != value:
            first = key[1] * CHUNK
            problems.append(f'q{q} {key[0]} phrases {first}-{first + CHUNK - 1}: watch drew '
                            f'{got.get(key)}, expected {value}')
    return problems


def check_watch(proj, watch, computed, run_id):
    """Problems found on one emulator; empty if none. Its log stays in build/."""
    logfile = ROOT / 'build' / f'fitcheck-{watch}.log'
    logfile.parent.mkdir(exist_ok=True)
    emu = Emulator(proj, watch, logfile, run_id)
    passes = len(computed.layouts[watch].areas)
    problems = []
    try:
        for q in range(passes):
            if q == 1:
                emu.pebble('emu-set-timeline-quick-view', 'on')
            lines = emu.wait(q)
            if lines is None:
                return problems + [f'q{q}: the app crashed, restarted or stalled before '
                                   f'FITDONE; the log ends:\n' + emu.tail()]
            problems += compare(lines, computed, watch, q)
        if passes > 1:
            emu.pebble('emu-set-timeline-quick-view', 'off', check=False)
    finally:
        emu.close()
    return problems


def main():
    gen_lang.use_pebble_python(__file__)
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('watches', nargs='*', default=list(gen_lang.WATCHES))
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
                  f'pebble install --emulator WATCH {out.relative_to(ROOT)}')
            return
        computed = gen_lang.compute(args.watches)
        run_id = random.randrange(1, 1 << 30)
        proj = make_variant(tmp, run_id=run_id)
        failed = False
        for watch in args.watches:
            t0 = time.time()
            problems = check_watch(proj, watch, computed, run_id)
            areas = len(computed.layouts[watch].areas)
            print(f'{watch}: {"OK" if not problems else "FAILED"}, '
                  f'{areas * len(gen_lang.LANGS) * gen_lang.PHRASES} layouts '
                  f'({time.time() - t0:.0f} s)', flush=True)
            for p in problems:
                print('  ' + p)
            failed |= bool(problems)
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
