// SPDX-FileCopyrightText: 2026 arnoudwokke
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The per-hour level: "Tussen twee en drie uur", centred, with a ruler that
// shows how far into the hour it is.
#pragma once
#include <pebble.h>

void hour_draw(GContext *ctx, GRect area, bool obstructed, int hour, int minute);
void hour_deinit(void);
