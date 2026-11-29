#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Quartz Calibrator
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Open the settings page on an emulator and answer it, without a browser.

  tests/emu_settings.py --emulator basalt                    show the page, then cancel
  tests/emu_settings.py --emulator basalt FUZZINESS=3 FONT=roboto_condensed   save these

Runs `pebble emu-app-config` with this script as the browser ($BROWSER). As
the browser it reads the page that src/pkjs/index.js generated on the
emulator's phone (served by the phone simulator), prints what the page would show (its font list and the
values it would preselect), and answers the way Clay's page does: Save
returns {messageKey: {value: …}} as URL-encoded JSON, Cancel returns nothing.
The face must be installed and running on the emulator. Needs node.
"""

import html
import json
import os
import re
import subprocess
import sys
import tempfile
import time
import traceback
import urllib.parse
import urllib.request


def browser(url):
    """$BROWSER: called by the pebble tool with the page to open; must return at once."""
    path = urllib.parse.urlparse(url).path
    page = open(path, encoding='utf-8').read()  # read now: the tool deletes it afterwards
    if os.fork():
        return  # the tool waits for the browser command to exit before it listens
    out, answer = os.environ['EMU_SETTINGS_OUT'], os.environ['EMU_SETTINGS_ANSWER']
    # The tool's file redirects to the page, adding ?return_to=
    target = html.unescape(re.search(r'http-equiv="refresh" content="0;URL=([^"]+)"', page).group(1))
    parts = urllib.parse.urlsplit(target)
    return_to = urllib.parse.parse_qs(parts.query)['return_to'][0]
    try:
        if parts.fragment:  # Clay's own emulator URL: the page is in the fragment
            config_html = urllib.parse.unquote(parts.fragment)
        else:  # src/pkjs/index.js: the emulator's phone serves the page itself
            config_html = urllib.request.urlopen(target, timeout=10).read().decode('utf-8')
        read_page(config_html, out)
        query = '' if answer == 'cancel' else urllib.parse.quote(answer)
    except Exception:  # report it, and cancel so that the pebble tool returns
        with open(out, 'w', encoding='utf-8') as f:
            json.dump({'error': traceback.format_exc()}, f)
        query = ''
    for _ in range(20):
        try:
            urllib.request.urlopen(return_to + query, timeout=5).read()
            break
        except OSError:
            time.sleep(0.5)
    os._exit(0)


def read_page(config_html, out):
    """Writes the page's config, saved settings and watch info to `out` as JSON."""
    # The inline script that sets window.clayConfig, claySettings and clayMeta
    script = next(s for s in re.findall(r'<script>(.*?)</script>', config_html, re.S)
                  if 'window.clayConfig' in s)
    found = subprocess.run(
        ['node', '-e', 'let s = ""; process.stdin.on("data", d => s += d).on("end", () => {'
         ' const window = {}; new Function("window", "location", s)(window, {search: ""});'
         ' process.stdout.write(JSON.stringify({clayConfig: window.clayConfig,'
         ' claySettings: window.claySettings, clayMeta: window.clayMeta})); });'],
        input=script, capture_output=True, text=True, check=True).stdout
    with open(out, 'w', encoding='utf-8') as f:
        f.write(found)


def items(config):
    for item in config:
        yield from items(item['items']) if item.get('type') == 'section' else [item]


def main():
    if sys.argv[1:2] == ['--browser']:
        return browser(sys.argv[2])
    args = sys.argv[1:]
    emulator = args[args.index('--emulator') + 1] if '--emulator' in args else 'basalt'
    values = dict(a.split('=', 1) for a in args if '=' in a)
    answer = 'cancel'
    if values:
        answer = json.dumps({k: {'value': int(v) if v.isdigit() else v} for k, v in values.items()})
    with tempfile.TemporaryDirectory() as tmp:
        out = os.path.join(tmp, 'page.json')
        env = dict(os.environ, EMU_SETTINGS_OUT=out, EMU_SETTINGS_ANSWER=answer,
                   BROWSER=f'{sys.executable} {os.path.abspath(__file__)} --browser %s')
        subprocess.run(['pebble', 'emu-app-config', '--emulator', emulator], env=env,
                       check=True, timeout=120, capture_output=True)
        for _ in range(20):
            if os.path.exists(out):
                break
            time.sleep(0.5)
        page = json.load(open(out, encoding='utf-8'))
    if 'error' in page:
        sys.exit('emu_settings.py: reading the page failed:\n' + page['error'])
    watch = page['clayMeta'].get('activeWatchInfo') or {}
    saved = page['claySettings']
    result = {'platform': watch.get('platform'), 'language': watch.get('language'),
              'title': page['clayConfig'][0].get('defaultValue')}
    for item in items(page['clayConfig']):
        key = item.get('messageKey')
        if key:
            if 'options' in item:
                options = [o['value'] for o in item['options']]
            else:  # a slider: its stops
                options = [str(v) for v in range(item['min'], item['max'] + 1)]
            result[key] = {'options': options, 'shown': saved.get(key, item['defaultValue'])}
    result['answer'] = json.loads(answer) if answer != 'cancel' else 'cancel'
    print(json.dumps(result, ensure_ascii=False))


if __name__ == '__main__':
    main()
