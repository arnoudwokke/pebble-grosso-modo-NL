// SPDX-FileCopyrightText: 2026 Quartz Calibrator
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Debug builds only (config.h): measures how every phrase fits in every font.
#pragma once

#include "config.h"

#ifdef FIT_CHECK
// Runs the measurement and returns when the app exits.
void fitcheck_main(void);
#endif
