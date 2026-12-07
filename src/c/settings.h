// SPDX-FileCopyrightText: 2026 Quartz Calibrator
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The user's settings: saved on the watch, changed from the phone's settings page.
#pragma once

#include <pebble.h>

// A struct groups values under one name. `typedef struct {...} Settings;` lets
// the code write `Settings` for this type.

// This fork's extra level, after KDE's five: "Tussen twee en drie uur".
#define SETTINGS_LEVEL_HOUR 6

typedef struct {
  uint8_t fuzziness;  // FUZZY_LEVEL_MIN … FUZZY_LEVEL_MAX (uint8_t: 0–255, one byte)
} Settings;

// The type "pointer to a function that takes and returns nothing". settings.c
// calls such a function after a change, without having to know main.c.
typedef void (*SettingsChangedHandler)(void);

// Loads the saved settings (or the defaults) into `settings`, then keeps it
// up to date with messages from the settings page, saving each change and
// calling `changed` after it. `settings` must stay valid until settings_deinit().
void settings_init(Settings *settings, SettingsChangedHandler changed);

// Stops receiving messages from the phone.
void settings_deinit(void);
