// SPDX-FileCopyrightText: 2013 Heena Mahour <heena393@gmail.com>
// SPDX-FileCopyrightText: 2013 Sebastian Kügler <sebas@kde.org>
// SPDX-FileCopyrightText: 2013 Martin Klapetek <mklapetek@kde.org>
// SPDX-FileCopyrightText: 2014 David Edmundson <davidedmundson@kde.org>
// SPDX-FileCopyrightText: 2014 Kai Uwe Broulik <kde@privat.broulik.de>
// SPDX-FileCopyrightText: 2026 Quartz Calibrator
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The phrase selection of KDE Plasma's Fuzzy Clock, timeString() in
// applets/fuzzy-clock/qml/FuzzyClock.qml (kdeplasma-addons d3f81320).
// Modified 2026-11-26: ported from QML to C; returns a phrase index instead
// of the phrase. Pure C, no Pebble headers: tested on the host (tests/).
#pragma once

// Fuzziness levels, as in KDE's settings; 1 is KDE's default.
#define FUZZY_LEVEL_MIN 1
#define FUZZY_LEVEL_MAX 5
#define FUZZY_LEVEL_DEFAULT 1

// Phrase index layout: the order of the i18nc() calls in FuzzyClock.qml.
#define FUZZY_HOUR_NAMES 0         // hourNames[12][12]: index hour * 12 + sector
#define FUZZY_HALFLING_TIME 144    // halflingTime[8], one per 3 hours
#define FUZZY_DAY_TIME 152         // dayTime[8], one per 3 hours
#define FUZZY_WEEK_TIME 160        // weekTime[4]
#define FUZZY_PHRASE_COUNT 164

// Index of the phrase for `level` at `hour` (0–23), `minute` (0–59) and
// `wday` (0 = Sunday), as struct tm has them. Any level other than 1–4
// selects the week phrases, as in the original.
int fuzzy_phrase_index(int level, int hour, int minute, int wday);
