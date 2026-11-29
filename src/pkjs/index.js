// SPDX-FileCopyrightText: 2026 Quartz Calibrator
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Phone side: the settings page only. Clay's automatic event handling is off,
// because the font list depends on the connected watch and has to be built
// when the page opens.
var Clay = require('@rebble/clay');
var page = require('./settings_page');
var components = require('./clay_components');
var customFn = require('./clay_custom');

// Clay registers the standard components used in this first config; the
// page's real config replaces it each time the page opens. The custom ones
// (slider with stops, pictures, Restore defaults / Save) are registered here.
var clay = new Clay(page.buildConfig(null), customFn, {autoHandleEvents: false});
components.forEach(function(component) {
  clay.registerComponent(component);
});

// Where Clay keeps the saved values (see Clay's generateUrl and getSettings).
var STORAGE_KEY = 'clay-settings';

// The saved values as an object; {} if there are none or they are unreadable.
function parseSettings(stored) {
  try {
    return JSON.parse(stored) || {};
  } catch (e) {
    return {};
  }
}

Pebble.addEventListener('showConfiguration', function() {
  var info = Pebble.getActiveWatchInfo ? Pebble.getActiveWatchInfo() : null;
  clay.config = page.buildConfig(info);

  // If the saved font is not offered (the watch language changed since), the
  // page shows the default selected. Clay reads saved values from storage, so
  // swap the font there only while the page is generated.
  var stored = localStorage.getItem(STORAGE_KEY);
  var saved = parseSettings(stored).FONT;
  var shown = page.fontToShow(saved, page.fontOptions(info));
  if (saved !== undefined && shown !== saved) {
    clay.setSettings('FONT', shown);
  }
  var url = clay.generateUrl();
  if (stored === null) {
    localStorage.removeItem(STORAGE_KEY);
  } else {
    localStorage.setItem(STORAGE_KEY, stored);
  }
  Pebble.openURL(Pebble.platform === 'pypkjs' ? emulatorUrl(url) : url);
});

// In the emulator, Clay's URL loads its page through an old page on Pebble's
// former web host (clay.pebble.com.s3-website-…). Open the page directly
// instead, as a data: URL: the pebble tool then passes the address to return
// to in the page's query string.
function emulatorUrl(url) {
  var html = decodeURIComponent(url.slice(url.indexOf('#') + 1))
    .replace('"$$RETURN_TO$$"', 'new URLSearchParams(location.search).get("return_to")');
  return 'data:text/html;charset=utf-8,' + encodeURIComponent(html);
}

Pebble.addEventListener('webviewclosed', function(e) {
  if (!e || !e.response) {
    return;  // closed without saving
  }
  Pebble.sendAppMessage(clay.getSettings(e.response), function() {}, function(error) {
    console.log('Settings not sent: ' + JSON.stringify(error));
  });
});
