// SPDX-FileCopyrightText: 2026 Quartz Calibrator
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Host test: fuzzy_phrase_index() against tests/reference.py, a line-by-line
// port of the QML with its floating-point arithmetic, for every minute of the
// day, every weekday and every level (1440 × 7 × 5 cases).
//
//   python3 tests/reference.py --table | ./test_fuzzy
#include <stdbool.h>
#include <stdio.h>

#include "fuzzy.h"

int main(void) {
  const long expected_cases = 5L * 7 * 1440;
  bool seen[FUZZY_PHRASE_COUNT] = {false};
  long cases = 0;
  long failures = 0;
  int level, hour, minute, wday, expected;
  while (scanf("%d %d %d %d %d", &level, &hour, &minute, &wday, &expected) == 5) {
    cases++;
    const int got = fuzzy_phrase_index(level, hour, minute, wday);
    if (got != expected) {
      if (failures < 10) {
        fprintf(stderr, "level %d, %02d:%02d, wday %d: got %d, expected %d\n", level, hour,
                minute, wday, got, expected);
      }
      failures++;
    } else if (got >= 0 && got < FUZZY_PHRASE_COUNT) {
      seen[got] = true;
    }
  }
  int unseen = 0;
  for (int i = 0; i < FUZZY_PHRASE_COUNT; i++) {
    if (!seen[i]) {
      fprintf(stderr, "phrase %d is never selected\n", i);
      unseen++;
    }
  }
  if (cases != expected_cases) {
    fprintf(stderr, "read %ld cases, expected %ld\n", cases, expected_cases);
    return 1;
  }
  printf("test_fuzzy: %ld cases, %ld failures; %d of %d phrases selected\n", cases, failures,
         FUZZY_PHRASE_COUNT - unseen, FUZZY_PHRASE_COUNT);
  return failures || unseen ? 1 : 0;
}
