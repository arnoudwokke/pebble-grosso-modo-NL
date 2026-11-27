// SPDX-FileCopyrightText: 2013 Heena Mahour <heena393@gmail.com>
// SPDX-FileCopyrightText: 2013 Sebastian Kügler <sebas@kde.org>
// SPDX-FileCopyrightText: 2013 Martin Klapetek <mklapetek@kde.org>
// SPDX-FileCopyrightText: 2014 David Edmundson <davidedmundson@kde.org>
// SPDX-FileCopyrightText: 2014 Kai Uwe Broulik <kde@privat.broulik.de>
// SPDX-FileCopyrightText: 2026 Quartz Calibrator
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Ported from timeString() in KDE's FuzzyClock.qml (kdeplasma-addons
// d3f81320). Modified 2026-11-26: ported from QML to C. The QML divides in
// floating point and floors; C integer division gives the same results for
// these non-negative values (tests/reference.py runs the float version).
// Modified 2026-11-27: comments for readers new to C.
//
// In C, / between two whole numbers drops the remainder (17 / 5 is 3), and
// % gives that remainder (17 % 5 is 2). The arithmetic below relies on both.
#include "fuzzy.h"

int fuzzy_phrase_index(int level, int hour, int minute, int wday) {
  if (level == 1 || level == 2) {
    // Each hour has 12 phrases, its "sectors": 0 is "Two o'clock", 1 "Five
    // past two", 6 "Half past two", 11 "Five to three".
    int sector = 0;
    if (level == 1) {
      // Five-minute steps, each centred on its time: 14:03 is "Five past two"
      if (minute > 2) {
        sector = (minute - 3) / 5 + 1;
      }
    } else {
      // Quarter hours, in steps of three sectors: 14:53 is "Three o'clock"
      sector = ((minute + 7) / 15) * 3;
    }
    // hour % 12 is 0–11, where 0 stands for twelve o'clock
    int hour_index = hour % 12 > 0 ? hour % 12 - 1 : 11;  // 0 is "One o'clock"
    if (sector == 12) {  // past "Five to": the next hour
      sector = 0;
      hour_index = (hour_index + 1) % 12;
    }
    return FUZZY_HOUR_NAMES + hour_index * 12 + sector;
  }
  // One phrase per three hours: hour / 3 is 0–7
  if (level == 3) {
    return FUZZY_HALFLING_TIME + hour / 3;
  }
  if (level == 4) {
    return FUZZY_DAY_TIME + hour / 3;
  }
  int week;
  if (wday == 1) {
    week = 0;  // Start of week
  } else if (wday >= 2 && wday <= 4) {
    week = 1;  // Middle of week
  } else if (wday == 5) {
    week = 2;  // End of week
  } else {
    week = 3;  // Weekend!
  }
  return FUZZY_WEEK_TIME + week;
}
