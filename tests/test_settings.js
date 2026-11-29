// SPDX-FileCopyrightText: 2026 Quartz Calibrator
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Settings page tests (node, no dependencies; python3 for the reference): the
// font list per watch platform and language, agreement with the watch's
// tables, the font pictures and the fuzziness examples.
//
//   node tests/test_settings.js
'use strict';
const assert = require('assert');
const fs = require('fs');
const path = require('path');

const root = path.join(__dirname, '..');
const page = require(path.join(root, 'src/pkjs/settings_page.js'));
const tables = require(path.join(root, 'src/pkjs/tables.js'));
const previews = require(path.join(root, 'src/pkjs/previews.js'));
const childProcess = require('child_process');

const PLATFORMS = ['aplite', 'basalt', 'chalk', 'diorite', 'emery', 'flint', 'gabbro'];
const LOCALES = {en: 'en_US', fr: 'fr_FR', de: 'de_DE', es: 'es_ES', it: 'it_IT', pt: 'pt_PT'};
let checks = 0;

function ids(info) {
  return page.fontOptions(info).map((o) => o.value);
}
function check(cond, message) {
  assert.ok(cond, message);
  checks++;
}
function equal(actual, expected, message) {
  assert.deepStrictEqual(actual, expected, message);
  checks++;
}
const bits = (mask) => tables.fonts.filter((f, bit) => mask & (1 << bit)).map((f) => f.id);
const and = (masks) => masks.reduce((a, b) => a & b);

// The watch's tables (src/c/lang_table.h) say the same as the phone's.
const header = fs.readFileSync(path.join(root, 'src/c/lang_table.h'), 'utf8');
const displays = [...header.matchAll(/\{(\d+), (\d+), (true|false), (true|false), \{([^}]*)\}\},\s*\/\/ (.*)/g)]
  .map((m) => ({platforms: m[6].split(', '), masks: m[5].split(', ').map(Number)}));
equal(displays.length, tables.valid.length, 'display count in lang_table.h');
displays.forEach((d, i) => {
  equal(d.masks, tables.valid[i], `masks of display ${i}`);
  d.platforms.forEach((p) => equal(tables.platformDisplay[p], i, `display of ${p}`));
});
const anyC = header.match(/FONT_VALID_ANY\[LANG_COUNT\] UNUSED = \{([^}]*)\}/)[1].split(', ').map(Number);
equal(anyC, tables.validAny, 'FONT_VALID_ANY');
equal(Object.keys(tables.platformDisplay).sort(), PLATFORMS, 'every platform has a display');

for (const platform of PLATFORMS) {
  const masks = tables.valid[tables.platformDisplay[platform]];
  for (const [lang, locale] of Object.entries(LOCALES)) {
    const list = ids({platform, language: locale});
    // Exactly the watch's mask for this display and language, in table order
    equal(list, bits(masks[tables.langs.indexOf(lang)]), `${platform} ${locale}`);
    check(list.includes(tables.defaultFont), `${platform} ${locale}: default font offered`);
    // Prefix rule, as on the watch
    equal(ids({platform, language: lang + '_XX'}), list, `${platform} ${lang}_XX`);
  }
  // Other languages fall back to English, as on the watch
  for (const locale of ['zh_CN', 'zh_TW', 'nl_NL']) {
    equal(ids({platform, language: locale}), ids({platform, language: 'en_US'}),
      `${platform} ${locale} is English`);
  }
  // No language reported: fonts offered for all six languages on this platform
  const all = bits(and(masks));
  equal(ids({platform}), all, `${platform}, no language`);
  equal(ids({platform, language: ''}), all, `${platform}, empty language`);
  // French and Portuguese lack glyphs in every font but Gothic
  equal(ids({platform, language: 'fr_FR'}), ['gothic', 'gothic_bold'], `${platform} fr`);
  equal(ids({platform, language: 'pt_PT'}), ['gothic', 'gothic_bold'], `${platform} pt`);
}

// Where they fit, a German watch is offered more fonts than a French one
for (const platform of ['aplite', 'basalt', 'emery']) {
  check(ids({platform, language: 'de_DE'}).length > ids({platform, language: 'fr_FR'}).length,
    `${platform}: de offers more than fr`);
}

// Unknown platform: fonts offered on every measured display
for (const [lang, locale] of Object.entries(LOCALES)) {
  equal(ids({platform: 'future', language: locale}),
    bits(tables.validAny[tables.langs.indexOf(lang)]), `unknown platform ${locale}`);
}
equal(ids(null), bits(and(tables.validAny)), 'no watch info');

// Saved font not offered: the page shows the default
const de = page.fontOptions({platform: 'emery', language: 'de_DE'});
const fr = page.fontOptions({platform: 'emery', language: 'fr_FR'});
const extra = de.map((o) => o.value).find((id) => !fr.some((o) => o.value === id));
check(extra, 'emery: a font offered for de but not fr');
equal(page.fontToShow(extra, de), extra, 'saved font offered: kept');
equal(page.fontToShow(extra, fr), tables.defaultFont, 'saved font not offered: default');
equal(page.fontToShow(undefined, fr), tables.defaultFont, 'nothing saved: default');

// The page itself, laid out as Decimal Time's: title and intro, a section
// per setting, Restore defaults and Save at the bottom
const config = page.buildConfig({platform: 'basalt', language: 'de_DE'});
equal(config[0], {type: 'heading', defaultValue: 'Relaxed time'}, 'title');
equal(config[1].type, 'text', 'intro under the title');
check(/language/.test(config[1].defaultValue), 'the intro says the language is the watch’s');
const sections = config.filter((i) => i.type === 'section');
equal(sections.map((s) => s.items[0].defaultValue), ['Fuzziness', 'Font'], 'section headings');
const items = sections.flatMap((s) => s.items);
check(!items.some((i) => /lang/i.test(i.messageKey || '')), 'no language setting');
const last = config[config.length - 1];
equal([last.type, last.id, last.defaultValue, last.submitLabel],
  ['savebar', 'RestoreDefaults', 'Restore defaults', 'Save'], 'Restore defaults and Save at the bottom');
for (const item of items.filter((i) => i.messageKey)) {
  check(item.defaultValue !== undefined, `${item.messageKey} has a default to restore`);
}

// Fuzziness: a slider with a stop per level, each with its example
const fuzziness = items.find((i) => i.messageKey === 'FUZZINESS');
equal([fuzziness.type, fuzziness.min, fuzziness.max, fuzziness.defaultValue],
  ['levelslider', 1, 5, 1], 'fuzziness slider: levels 1 to 5, default 1 as in KDE');
equal(fuzziness.levels.map((l) => l.name),
  ['5 minutes', '15 minutes', 'Meal times (halfling)', 'Part of the day', 'Part of the week'],
  'fuzziness level names');
equal(fuzziness.levels.map((l) => l.example), tables.example.phrases.de, 'examples in the watch’s language');
check(fuzziness.levels.every((l) => l.short && l.text), 'every stop has a label and an explanation');
check(/Wednesday at 14:24/.test(fuzziness.exampleCaption), 'example caption names the moment');
equal(page.buildConfig({platform: 'basalt', language: 'zh_CN'})[2].items[1].levels.map((l) => l.example),
  tables.example.phrases.en, 'other languages: English examples, as on the watch');
equal(page.buildConfig(null)[2].items[1].levels.map((l) => l.example),
  tables.example.phrases.en, 'no language reported: English examples');

// The examples are what the watch shows: the reference implementation's
// phrase index for the moment, read from the watch's own phrase resources
const reference = childProcess.execFileSync('python3', [path.join(root, 'tests/reference.py'), '--table'],
  {encoding: 'utf8', maxBuffer: 1 << 24});
const {wday, hour, minute} = tables.example;
const cases = reference.trim().split('\n').map((line) => line.split(' ').map(Number));  // level h m wday index
const indices = [1, 2, 3, 4, 5].map((level) => cases.find(
  ([l, h, m, w]) => l === level && h === hour && m === minute && w === wday)[4]);
function phrase(lang, index) {
  const data = fs.readFileSync(path.join(root, `resources/lang/${lang}.bin`));
  const start = data.readUInt16LE(2 * index);
  return data.toString('utf8', start, data.indexOf(0, start));
}
for (const lang of tables.langs) {
  equal(tables.example.phrases[lang], indices.map((i) => phrase(lang, i)), `${lang} examples`);
}
equal(new Set(tables.example.phrases.en).size, 5, 'the example reads differently at every level');

// Font: a picture of each font offered, for every platform and language
const font = items.find((i) => i.messageKey === 'FONT');
equal([font.type, font.columns, font.defaultValue], ['imagegroup', 1, 'gothic_bold'], 'font pictures');
equal(font.options, page.fontOptions({platform: 'basalt', language: 'de_DE'}), 'font options');
equal(Object.keys(previews.displays).sort(), PLATFORMS, 'every platform has pictures');
for (const platform of PLATFORMS) {
  for (const locale of [...Object.values(LOCALES), 'zh_CN', undefined]) {
    for (const option of page.fontOptions({platform, language: locale})) {
      check(/^data:image\/png;base64,/.test(option.image), `${platform} ${locale} ${option.value}: picture`);
    }
  }
}
equal(page.fontOptions({platform: 'emery', language: 'fr_FR'})[0].image,
  previews.images[previews.displays.emery].fr.gothic, 'pictures in the watch’s language');
check(page.fontOptions({platform: 'future', language: 'en_US'}).every((o) => o.image),
  'unknown platform: pictures from another watch');

// The README's level headings use the settings page's labels
const readme = fs.readFileSync(path.join(root, 'README.md'), 'utf8');
for (const label of page.LEVELS) {
  check(readme.includes(`### ${label}`), `README has a section for "${label}"`);
}

console.log(`test_settings: ${checks} checks passed`);
