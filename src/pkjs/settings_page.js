// SPDX-FileCopyrightText: 2026 Quartz Calibrator
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The settings page for the connected watch: the font list holds only the
// fonts offered for the watch's language on its display, decided exactly as
// the watch decides (lang.c, font.c). Plain functions, tested with node
// (tests/test_settings.js).
var tables = require('./tables');

var TITLE = 'Relaxed time';

// Fuzziness levels 1-5, labelled as in the README
var LEVELS = ['5 minutes', '15 minutes', 'Meal times (halfling)', 'Part of the day',
  'Part of the week'];
var DEFAULT_LEVEL = 1;

var LANGUAGE_NOTE = 'The language follows your watch’s language setting.';

// The watch's rule: the locale's first two letters, any other language means
// English. Null if the phone does not report a language.
function languageIndex(locale) {
  if (typeof locale !== 'string' || locale.length < 2) {
    return null;
  }
  var index = tables.langs.indexOf(locale.slice(0, 2));
  return index >= 0 ? index : tables.langs.indexOf('en');
}

// Bitmask (bit = index in tables.fonts) of the fonts offered for the watch.
// Unknown platform: fonts offered on every measured display. Unknown
// language: fonts offered for all six languages.
function validMask(watchInfo) {
  var info = watchInfo || {};
  var display = Object.prototype.hasOwnProperty.call(tables.platformDisplay, info.platform)
    ? tables.platformDisplay[info.platform] : null;
  var masks = display === null ? tables.validAny : tables.valid[display];
  var lang = languageIndex(info.language);
  if (lang !== null) {
    return masks[lang];
  }
  return masks.reduce(function(all, mask) { return all & mask; });
}

function fontOptions(watchInfo) {
  var mask = validMask(watchInfo);
  return tables.fonts
    .filter(function(font, bit) { return mask & (1 << bit); })
    .map(function(font) { return {label: font.label, value: font.id}; });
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

// Clay config. FUZZINESS reaches the watch as an integer, FONT as a string ID.
function buildConfig(watchInfo) {
  return [
    {type: 'heading', defaultValue: TITLE},
    {
      type: 'section',
      items: [
        {
          type: 'select',
          messageKey: 'FUZZINESS',
          label: 'Fuzziness',
          defaultValue: String(DEFAULT_LEVEL),
          serializeValueAs: 'integer',
          options: LEVELS.map(function(label, i) {
            return {label: label, value: String(i + 1)};
          }),
        },
        {
          type: 'select',
          messageKey: 'FONT',
          label: 'Font',
          defaultValue: tables.defaultFont,
          options: fontOptions(watchInfo),
        },
        {type: 'text', defaultValue: LANGUAGE_NOTE},
      ],
    },
    {type: 'submit', defaultValue: 'Save'},
  ];
}

module.exports = {
  TITLE: TITLE,
  LEVELS: LEVELS,
  LANGUAGE_NOTE: LANGUAGE_NOTE,
  languageIndex: languageIndex,
  fontOptions: fontOptions,
  fontToShow: fontToShow,
  buildConfig: buildConfig,
};
