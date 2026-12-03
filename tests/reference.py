#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2013 Heena Mahour <heena393@gmail.com>
# SPDX-FileCopyrightText: 2013 Sebastian Kügler <sebas@kde.org>
# SPDX-FileCopyrightText: 2013 Martin Klapetek <mklapetek@kde.org>
# SPDX-FileCopyrightText: 2014 David Edmundson <davidedmundson@kde.org>
# SPDX-FileCopyrightText: 2014 Kai Uwe Broulik <kde@privat.broulik.de>
# SPDX-FileCopyrightText: 2026 Quartz Calibrator
# SPDX-License-Identifier: GPL-2.0-or-later
"""Reference for the tests: timeString() from KDE's FuzzyClock.qml, ported line by line.

Modified 2026-11-26: ported from QML to Python (kdeplasma-addons d3f81320).
Python floats are IEEE doubles like JavaScript numbers, so the divisions and
Math.floor() behave as in the original. The phrase lists hold each phrase's
index (its position among the i18nc() calls), so timeString() returns what
fuzzy_phrase_index() on the watch must return.

  tests/reference.py --table   "level hour minute wday index" for every case

Standard library only.
"""

import argparse
import math
import sys

# The QML's lists, each phrase replaced by its index in i18nc() order.
hourNames = [[hour * 12 + sector for sector in range(12)] for hour in range(12)]
halflingTime = [144 + i for i in range(8)]
dayTime = [152 + i for i in range(8)]
weekTime = [160 + i for i in range(4)]


def timeString(fuzzyness, hours, minutes, dow):
    if fuzzyness == 1 or fuzzyness == 2:
        sector = 0
        realHour = 0

        if fuzzyness == 1:
            if minutes > 2:
                sector = (minutes - 3) / 5 + 1
        else:
            # this formula has been determined by carefully filling a spreadsheet
            # and looking at the numbers :)
            sector = ((minutes + 7) / 15 * 3)
            # now round down to the nearest three
            sector = (math.floor(sector / 3) * 3)

        if hours % 12 > 0:
            realHour = hours % 12 - 1
        else:
            realHour = 12 - (hours % 12 + 1)

        sector = math.floor(sector)
        if sector == 12:
            realHour += 1
            if math.floor(realHour) >= len(hourNames):
                realHour = 0
            sector = 0

        return hourNames[math.floor(realHour)][sector]
    elif fuzzyness == 3:
        return halflingTime[math.floor(hours / 3)]
    elif fuzzyness == 4:
        return dayTime[math.floor(hours / 3)]
    else:
        if dow == 1:
            weekTimeId = 0
        elif dow >= 2 and dow <= 4:
            weekTimeId = 1
        elif dow == 5:
            weekTimeId = 2
        else:
            weekTimeId = 3

        return weekTime[weekTimeId]


# --- everything below is new, for the tests ---------------------------------

LEVELS = 5


def table():
    for level in range(1, LEVELS + 1):
        for wday in range(7):
            for minute_of_day in range(1440):
                h, m = divmod(minute_of_day, 60)
                yield level, h, m, wday, timeString(level, h, m, wday)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--table', action='store_true', required=True)
    ap.parse_args()
    out = sys.stdout
    for row in table():
        out.write('%d %d %d %d %d\n' % row)


if __name__ == '__main__':
    main()
