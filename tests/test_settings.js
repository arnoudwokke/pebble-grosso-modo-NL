// SPDX-FileCopyrightText: 2026 Quartz Calibrator
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Settings page tests (node, no dependencies; python3 for the reference): the
// page's layout, its language rule against the watch's tables, and the
// fuzziness examples.
//
//   node tests/test_settings.js
'use strict';
const assert = require('assert');
const fs = require('fs');
const path = require('path');

const root = path.join(__dirname, '..');
const page = require(path.join(root, 'src/pkjs/settings_page.js'));
const tables = require(path.join(root, 'src/pkjs/tables.js'));
const childProcess = require('child_process');

const LOCALES = {en: 'en_US', fr: 'fr_FR', de: 'de_DE', es: 'es_ES', it: 'it_IT', pt: 'pt_PT', nl: 'nl_NL'};
let checks = 0;

function check(cond, message) {
  assert.ok(cond, message);
  checks++;
}
function equal(actual, expected, message) {
  assert.deepStrictEqual(actual, expected, message);
  checks++;
}

// The watch's tables (src/c/lang_table.h) list the same languages, in the same order
const header = fs.readFileSync(path.join(root, 'src/c/lang_table.h'), 'utf8');
const langEnum = [...header.matchAll(/^ {2}LANG_([A-Z]{2}),$/gm)].map((m) => m[1].toLowerCase());
equal(langEnum, tables.langs, 'languages in lang_table.h');

// The language rule, as on the watch: the locale's first two letters, else English
for (const [lang, locale] of Object.entries(LOCALES)) {
  equal(page.languageIndex(locale), tables.langs.indexOf(lang), locale);
  equal(page.languageIndex(lang + '_XX'), tables.langs.indexOf(lang), `${lang}_XX`);
}
for (const locale of ['zh_CN', 'zh_TW']) {
  equal(page.languageIndex(locale), tables.langs.indexOf('en'), `${locale} is English`);
}
equal(page.languageIndex(undefined), null, 'no language reported');
equal(page.languageIndex(''), null, 'empty language');

// The page itself, laid out as Decimal Time's: title and intro, a section
// per setting, Restore defaults and Save at the bottom
const config = page.buildConfig({platform: 'basalt', language: 'de_DE'});
const pkg = JSON.parse(fs.readFileSync(path.join(root, 'package.json'), 'utf8'));
equal(config[0], {type: 'heading', defaultValue: pkg.pebble.displayName},
  'title: the display name in package.json');
equal(config[1].type, 'text', 'intro under the title');
check(/language/.test(config[1].defaultValue), 'the intro says the language is the watch’s');
const sections = config.filter((i) => i.type === 'section');
equal(sections.map((s) => s.items[0].defaultValue), ['Fuzziness'], 'section headings');
const items = sections.flatMap((s) => s.items);
const last = config[config.length - 1];
equal([last.type, last.id, last.defaultValue, last.submitLabel],
  ['savebar', 'RestoreDefaults', 'Restore defaults', 'Save'], 'Restore defaults and Save at the bottom');
for (const item of items.filter((i) => i.messageKey)) {
  check(item.defaultValue !== undefined, `${item.messageKey} has a default to restore`);
}
// Every setting on the page is a message key the watch knows, and the other way round
equal(items.filter((i) => i.messageKey).map((i) => i.messageKey), pkg.pebble.messageKeys,
  'the page sends exactly the message keys of package.json');

// Fuzziness: a slider with a stop per level, each with its example
const fuzziness = items.find((i) => i.messageKey === 'FUZZINESS');
equal([fuzziness.type, fuzziness.min, fuzziness.max, fuzziness.defaultValue],
  ['levelslider', 1, 6, 1], 'fuzziness slider: levels 1 to 6, default 1 as in KDE');
equal(fuzziness.levels.map((l) => l.name),
  ['5 minutes', '15 minutes', 'Meal times (halfling)', 'Part of the day', 'Part of the week', 'Per hour'],
  'fuzziness level names');
equal(fuzziness.levels.map((l) => l.example), tables.example.phrases.nl.concat('Tussen twee en drie uur'), 'examples in Dutch');
check(fuzziness.levels.every((l) => l.short && l.text), 'every stop has a label and an explanation');
check(/Wednesday at 14:24/.test(fuzziness.exampleCaption), 'example caption names the moment');
equal(page.buildConfig({platform: 'basalt', language: 'zh_CN'})[2].items[1].levels.map((l) => l.example),
  tables.example.phrases.nl.concat('Tussen twee en drie uur'), 'other languages: Dutch examples');
equal(page.buildConfig(null)[2].items[1].levels.map((l) => l.example),
  tables.example.phrases.nl.concat('Tussen twee en drie uur'), 'no language reported: Dutch examples');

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

// The page's font (src/pkjs/example_font.js) is a WOFF2 with every character of the examples
const exampleFont = require(path.join(root, 'src/pkjs/example_font.js'));
equal(Buffer.from(exampleFont.woff2, 'base64').toString('latin1', 0, 4), 'wOF2', 'example font is WOFF2');
for (const lang of tables.langs) {
  const missing = [...new Set(tables.example.phrases[lang].join(''))]
    .filter((c) => !exampleFont.chars.includes(c));
  equal(missing, [], `${lang} examples: characters missing from example_font.js (run tools/gen_webfont.py)`);
}

console.log(`test_settings: ${checks} checks passed`);
