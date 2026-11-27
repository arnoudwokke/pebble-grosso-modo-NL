#!/bin/sh
# SPDX-FileCopyrightText: 2026 Quartz Calibrator
# SPDX-License-Identifier: AGPL-3.0-or-later
#
# Host tests: no Pebble SDK needed. Requires a C compiler, Python 3 and node.
set -eu
cd "$(dirname "$0")/.."
out=build/tests
mkdir -p "$out"

${CC:-cc} -std=c99 -Wall -Wextra -Werror -O2 -Isrc/c -o "$out/test_fuzzy" \
  tests/test_fuzzy.c src/c/fuzzy.c
python3 tests/reference.py --table | "$out/test_fuzzy"
python3 tests/reference.py --check-readme
node tests/test_settings.js
