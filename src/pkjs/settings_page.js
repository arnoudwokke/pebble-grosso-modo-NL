// SPDX-FileCopyrightText: 2026 Quartz Calibrator
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The settings page for the connected watch, as a Clay config. The font list
// holds only the fonts offered for the watch's language on its display,
// decided exactly as the watch decides (lang.c, font.c), each with a picture
// of the face in that font (previews.js). The custom item types are in
// clay_components.js. Plain functions, tested with node (tests/test_settings.js).
var tables = require('./tables');
var previews = require('./previews');

var TITLE = 'Relaxed time';
var INTRO = 'The time in words, as KDE’s Fuzzy Clock tells it, in your watch’s language.';

// Fuzziness levels 1-5: the names (as in the README), a short label for the
// slider's stop, and what each level does.
var LEVELS = ['5 minutes', '15 minutes', 'Meal times (halfling)', 'Part of the day',
  'Part of the week'];
var LEVEL_LABELS = ['5 min', '15 min', 'Meals', 'Day', 'Week'];
var LEVEL_TEXTS = [
  'The time to the nearest five minutes.',
  'The time to the nearest quarter hour.',
  'A meal for every three hours of the day.',
  'The part of the day, in three-hour blocks.',
  'The start, middle or end of the week, or the weekend.'
];
var DEFAULT_LEVEL = 1;
var DAYS = ['Sunday', 'Monday', 'Tuesday', 'Wednesday', 'Thursday', 'Friday', 'Saturday'];

var FONT_NOTE = 'Listed are the fonts that have every letter of your watch’s language ' +
  'and fit every phrase on this watch.';
var SAVE_NOTE = 'Restore defaults puts every setting back to its default. Press Save to ' +
  'apply, or close the page to keep your current settings.';

var has = Object.prototype.hasOwnProperty;

// The watch's rule: the locale's first two letters, any other language means
// English. Null if the phone does not report a language.
function languageIndex(locale) {
  if (typeof locale !== 'string' || locale.length < 2) {
    return null;
  }
  var index = tables.langs.indexOf(locale.slice(0, 2));
  return index >= 0 ? index : tables.langs.indexOf('en');
}

// The language the page shows examples in: the watch's, else English.
function languageCode(watchInfo) {
  var index = languageIndex(watchInfo.language);
  return index === null ? 'en' : tables.langs[index];
}

// Bitmask (bit = index in tables.fonts) of the fonts offered for the watch.
// Unknown platform: fonts offered on every measured display. Unknown
// language: fonts offered for all six languages.
function validMask(watchInfo) {
  var display = has.call(tables.platformDisplay, watchInfo.platform)
    ? tables.platformDisplay[watchInfo.platform] : null;
  var masks = display === null ? tables.validAny : tables.valid[display];
  var lang = languageIndex(watchInfo.language);
  if (lang !== null) {
    return masks[lang];
  }
  return masks.reduce(function(all, mask) { return all & mask; });
}

// {font ID: picture} for the watch's display and language. An unknown watch
// gets the pictures of the smallest display, which has every font it is offered.
function fontPictures(watchInfo) {
  var display = has.call(previews.displays, watchInfo.platform)
    ? previews.displays[watchInfo.platform] : previews.displays.basalt;
  var byLanguage = previews.images[display] || {};
  return byLanguage[languageCode(watchInfo)] || {};
}

function fontOptions(watchInfo) {
  var info = watchInfo || {};
  var mask = validMask(info);
  var pictures = fontPictures(info);
  return tables.fonts
    .filter(function(font, bit) { return mask & (1 << bit); })
    .map(function(font) {
      return {label: font.label, value: font.id, image: pictures[font.id] || ''};
    });
}

// The font the page shows selected: the saved one if offered, else the default.
function fontToShow(savedFont, options) {
  for (var i = 0; i < options.length; i++) {
    if (options[i].value === savedFont) {
      return savedFont;
    }
  }
  return tables.defaultFont;
}

function twoDigits(n) {
  return (n < 10 ? '0' : '') + n;
}

// Clay config. FUZZINESS reaches the watch as an integer, FONT as a string ID.
function buildConfig(watchInfo) {
  var info = watchInfo || {};
  var example = tables.example;
  var phrases = example.phrases[languageCode(info)];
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
      type: 'section',
      items: [
        {type: 'heading', defaultValue: 'Font'},
        {
          type: 'imagegroup',
          messageKey: 'FONT',
          columns: 1,
          defaultValue: tables.defaultFont,
          options: fontOptions(info),
          description: FONT_NOTE,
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
  fontOptions: fontOptions,
  fontToShow: fontToShow,
  buildConfig: buildConfig,
};
