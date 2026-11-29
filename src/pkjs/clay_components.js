// SPDX-FileCopyrightText: 2026 Quartz Calibrator
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Custom Clay components for the settings page, registered in index.js.
// imagegroup and savebar come from the author's Decimal Time watch face, so
// both pages look alike. Clay copies components into the page as text:
// templates and styles are strings, in Clay's {{ }} template syntax, and
// initialize() must be plain, self-contained ES5.

// A slider with one stop per level and the level's name, explanation and an
// example under it. It reuses Clay's slider value handling, so messageKey and
// defaultValue work as for type: 'slider', and the value is sent as a number.
//   min, max:       the first and last level
//   levels:         [{short, name, text, example}], one per stop: a label
//                   under the stop, then for the chosen one its name, an
//                   explanation, and the example phrase
//   exampleCaption: the moment the example phrases are for
// The styles place the labels under the stops for exactly 5 levels.
var levelSlider = {
  name: 'levelslider',
  manipulator: 'slider',
  defaults: {
    min: 1,
    max: 5,
    levels: [],
    exampleCaption: ''
  },
  template:
    '<div class="component component-levels">' +
      '<input data-manipulator-target class="levels-slider" type="range"' +
        ' min="{{min}}" max="{{max}}" step="1" />' +
      '<div class="levels-ticks">' +
        '{{each levels}}<span class="levels-tick">{{{this.short}}}</span>{{/each}}' +
      '</div>' +
      '<div class="levels-name"></div>' +
      '<div class="levels-text"></div>' +
      '<div class="levels-caption">{{{exampleCaption}}}</div>' +
      '<div class="levels-screen"></div>' +
    '</div>',
  // Shows the chosen level while the slider moves ('input') and when its
  // value is set (saved settings, Restore defaults). A tap on a label under a
  // stop chooses that level.
  initialize: function () {
    var self = this;
    var root = self.$element[0];
    var levels = self.config.levels;
    var ticks = root.querySelectorAll('.levels-tick');

    function show() {
      var current = Math.round(self.get()) - self.config.min;
      var level = levels[current];
      if (!level) {
        return;
      }
      root.querySelector('.levels-name').textContent = level.name;
      root.querySelector('.levels-text').textContent = level.text;
      root.querySelector('.levels-screen').textContent = level.example;
      for (var i = 0; i < ticks.length; i++) {
        ticks[i].className = i === current ? 'levels-tick levels-current' : 'levels-tick';
      }
    }

    Array.prototype.forEach.call(ticks, function (tick, i) {
      tick.addEventListener('click', function () {
        self.set(self.config.min + i);
      });
    });
    self.$manipulatorTarget.on('|input', show);
    self.on('change', show);
    show();
  },
  style: [
    '.component-levels { padding-top: 0.3rem; }',
    // The thumb is 1.4rem wide. The slider is one column narrower than the
    // labels' five columns (plus the thumb), and starts half a column (minus
    // half the thumb) in, so each stop sits above the middle of its label.
    '.component-levels .levels-slider {',
    '  -webkit-appearance: none; appearance: none; display: block; background: transparent;',
    '  width: calc(80% + 1.4rem); margin: 0 0 0 calc(10% - 0.7rem); height: 1.4rem;',
    '}',
    '.component-levels .levels-slider:focus { outline: none; }',
    '.component-levels .levels-slider::-webkit-slider-runnable-track { height: 3px; background: #666666; border-radius: 2px; }',
    '.component-levels .levels-slider::-moz-range-track { height: 3px; background: #666666; border-radius: 2px; }',
    '.component-levels .levels-slider::-webkit-slider-thumb {',
    '  -webkit-appearance: none; width: 1.4rem; height: 1.4rem; margin-top: calc(1.5px - 0.7rem);',
    '  border-radius: 50%; background: #ff4700;',
    '}',
    '.component-levels .levels-slider::-moz-range-thumb { width: 1.4rem; height: 1.4rem; border: none; border-radius: 50%; background: #ff4700; }',
    '.component-levels .levels-ticks { display: grid; grid-template-columns: repeat(5, 1fr); padding-top: 0.2rem; }',
    // A short mark above each label, under its stop.
    '.component-levels .levels-tick {',
    '  display: flex; flex-direction: column; align-items: center; font-size: 0.8em; color: #a4a4a4;',
    '  text-align: center; cursor: pointer; -webkit-tap-highlight-color: transparent;',
    '}',
    '.component-levels .levels-tick:before { content: ""; width: 2px; height: 0.4rem; margin-bottom: 0.25rem; background: #666666; }',
    '.component-levels .levels-current { color: #ffffff; }',
    '.component-levels .levels-current:before { background: #ff4700; }',
    '.component-levels .levels-name { padding-top: 1rem; font-size: 1.1em; }',
    '.component-levels .levels-text { padding-top: 0.2rem; font-size: 0.9em; color: #a4a4a4; }',
    '.component-levels .levels-caption { padding-top: 1rem; font-size: 0.9em; color: #a4a4a4; }',
    // The example, white on black like the watch.
    '.component-levels .levels-screen {',
    '  margin: 0.45rem 0 0.7rem; padding: 0.9rem 0.75rem; border-radius: 0.25rem;',
    '  background: #000000; color: #ffffff; font-size: 1.3em; font-weight: bold; text-align: center;',
    '}'
  ].join('\n')
};

// A radio group of pictures, each with its label underneath. It reuses
// Clay's radiogroup value handling, so messageKey, defaultValue and
// serializeValueAs work as they do for type: 'radiogroup'.
//   options: [{ label, value, image }]  image is a URL (here a data: URL from
//            previews.js, filled in by settings_page.js); without one, the
//            label shows in an empty frame
//   columns: 1, 2 or 3 pictures per row. With 1 they keep their own size, so
//            a watch screenshot shows pixel for pixel.
//   shape:   'round' shows the pictures as circles (round watch screens)
var imageGroup = {
  name: 'imagegroup',
  manipulator: 'radiogroup',
  defaults: {
    label: '',
    options: [],
    columns: 3,
    shape: 'rect',
    serializeValueAs: 'string',
    description: ''
  },
  template:
    '<div class="component component-images">' +
      '{{if label}}' +
        '<span class="label">{{{label}}}</span>' +
      '{{/if}}' +
      '<div class="image-grid image-cols-{{columns}} image-{{shape}}">' +
        '{{each options}}' +
          '<label class="image-option">' +
            '<input type="radio" value="{{this.value}}" name="clay-{{clayId}}" />' +
            '{{if this.image}}' +
              '<img class="image-pic" src="{{this.image}}" alt="" />' +
            '{{else}}' +
              '<span class="image-pic image-missing"></span>' +
            '{{/if}}' +
            '<span class="image-name">{{{this.label}}}</span>' +
          '</label>' +
        '{{/each}}' +
      '</div>' +
      '{{if description}}' +
        '<div class="description">{{{description}}}</div>' +
      '{{/if}}' +
    '</div>',
  style: [
    '.component-images > .label { display: block; padding-bottom: 0.7rem; }',
    '.component-images input { position: absolute; opacity: 0; pointer-events: none; }',
    '.component-images .image-grid { display: grid; gap: 1rem 0.75rem; justify-content: center; padding-bottom: 0.7rem; }',
    '.component-images .image-cols-1 { grid-template-columns: minmax(0, max-content); }',
    '.component-images .image-cols-2 { grid-template-columns: repeat(2, minmax(0, 8rem)); gap: 1rem 1.5rem; }',
    '.component-images .image-cols-3 { grid-template-columns: repeat(3, minmax(0, 1fr)); }',
    '.component-images .image-option {',
    '  display: flex; flex-direction: column; align-items: center; padding: 0;',
    '  -webkit-tap-highlight-color: transparent; cursor: pointer;',
    '}',
    // pixelated: a screenshot stays sharp when the phone scales it up.
    '.component-images .image-pic {',
    '  display: block; max-width: 100%; border-radius: 0.25rem; background: #000;',
    '  image-rendering: pixelated;',
    '}',
    '.component-images .image-cols-2 .image-pic, .component-images .image-cols-3 .image-pic { width: 100%; }',
    '.component-images .image-round .image-pic { border-radius: 50%; }',
    '.component-images .image-missing { width: 100%; aspect-ratio: 1; }',
    '.component-images .image-cols-1 .image-missing { width: 12rem; aspect-ratio: auto; height: 4rem; }',
    // The selection ring is spaced from the picture by a band of the section color.
    '.component-images input:checked + .image-pic { box-shadow: 0 0 0 3px #484848, 0 0 0 6px #ff4700; }',
    '.component-images .image-name { padding-top: 0.45rem; font-size: 0.9em; color: #a4a4a4; text-align: center; }',
    '.component-images input:checked ~ .image-name { color: #ffffff; }',
    '.component-images .description { padding-left: 0; padding-right: 0; }'
  ].join('\n')
};

// "Restore defaults" and "Save" side by side, Save on the right. Use this in
// place of a 'submit' item. defaultValue is the restore button's label (Clay
// sets it through the 'button' manipulator), and on('click') on this item
// listens to the restore button (see clay_custom.js). Save is a normal
// submit button.
//   submitLabel: text on the Save button
var saveBar = {
  name: 'savebar',
  manipulator: 'button',
  defaults: {
    submitLabel: 'Save',
    description: ''
  },
  template:
    '<div class="component component-savebar">' +
      '<div class="savebar-row">' +
        '<button type="button" data-manipulator-target></button>' +
        '<button type="submit">{{{submitLabel}}}</button>' +
      '</div>' +
      '{{if description}}' +
        '<div class="description">{{{description}}}</div>' +
      '{{/if}}' +
    '</div>',
  style: [
    '.component-savebar .savebar-row { display: flex; gap: 0.75rem; }',
    // Clay gives buttons min-width: 12rem, too wide for two on a phone.
    '.component-savebar button { flex: 1 1 0; min-width: 0; margin: 0 0 0.7rem; }',
    '.component-savebar .description { padding-left: 0; padding-right: 0; }'
  ].join('\n')
};

module.exports = [levelSlider, imageGroup, saveBar];
