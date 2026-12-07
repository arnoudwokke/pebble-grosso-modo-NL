// SPDX-FileCopyrightText: 2026 Quartz Calibrator
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The settings page for the connected watch, as a Clay config: the fuzziness,
// with an example in the watch's language. The custom item types are in
// clay_components.js. Plain functions, tested with node (tests/test_settings.js).
var tables = require('./tables');

var TITLE = 'Grosso Modo';  // as displayName in package.json
var INTRO = 'The time in words, as KDE’s Fuzzy Clock tells it, in Dutch, whatever your watch’s language.';

// Fuzziness levels 1-5: the names (as in the README), a short label for the
// slider's stop, and what each level does.
var LEVELS = ['5 minutes', '15 minutes', 'Meal times (halfling)', 'Part of the day',
  'Part of the week', 'Per hour'];
var LEVEL_LABELS = ['5 min', '15 min', 'Meals', 'Day', 'Week', 'Hour'];
var LEVEL_TEXTS = [
  'The time to the nearest five minutes.',
  'The time to the nearest quarter hour.',
  'A meal for every three hours of the day.',
  'The part of the day, in three-hour blocks.',
  'The start, middle or end of the week, or the weekend.',
  'Between which two hours it is, with a ruler for the minutes.'
];
var DEFAULT_LEVEL = 1;
var DAYS = ['Sunday', 'Monday', 'Tuesday', 'Wednesday', 'Thursday', 'Friday', 'Saturday'];

var SAVE_NOTE = 'Restore defaults puts every setting back to its default. Press Save to ' +
  'apply, or close the page to keep your current settings.';

// The watch's rule: the locale's first two letters, any other language means
// English. Null if the phone does not report a language.
function languageIndex(locale) {
  if (typeof locale !== 'string' || locale.length < 2) {
    return null;
  }
  var index = tables.langs.indexOf(locale.slice(0, 2));
  return index >= 0 ? index : tables.langs.indexOf('en');
}

// The language the page shows examples in: this fork always shows Dutch.
function languageCode() {
  return 'nl';
}

function twoDigits(n) {
  return (n < 10 ? '0' : '') + n;
}

// Clay config. FUZZINESS reaches the watch as an integer.
function buildConfig(watchInfo) {
  var example = tables.example;
  // The sixth level is not one of KDE's: its example is for 14:24.
  var phrases = example.phrases[languageCode()].concat('Tussen twee en drie uur');
  return [
    {type: 'heading', defaultValue: TITLE},
    {type: 'text', defaultValue: INTRO},
    {
      type: 'section',
      items: [
        {type: 'heading', defaultValue: 'Fuzziness'},
        {
          type: 'levelslider',
          messageKey: 'FUZZINESS',
          defaultValue: DEFAULT_LEVEL,
          min: 1,
          max: LEVELS.length,
          levels: LEVELS.map(function(name, i) {
            return {short: LEVEL_LABELS[i], name: name, text: LEVEL_TEXTS[i], example: phrases[i]};
          }),
          exampleCaption: 'On ' + DAYS[example.wday] + ' at ' + twoDigits(example.hour) + ':' +
            twoDigits(example.minute) + ', the face shows:',
        },
      ],
    },
    {
      // "Restore defaults" (handled in clay_custom.js) and "Save" side by side
      type: 'savebar',
      id: 'RestoreDefaults',
      defaultValue: 'Restore defaults',
      submitLabel: 'Save',
      description: SAVE_NOTE,
    },
  ];
}

module.exports = {
  TITLE: TITLE,
  LEVELS: LEVELS,
  DEFAULT_LEVEL: DEFAULT_LEVEL,
  languageIndex: languageIndex,
  buildConfig: buildConfig,
};
