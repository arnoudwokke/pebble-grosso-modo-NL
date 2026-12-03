// SPDX-FileCopyrightText: 2026 Quartz Calibrator
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Phone side: the settings page only. Clay's automatic event handling is off,
// because the page's examples are in the connected watch's language, so it
// has to be built when the page opens.
var Clay = require('@rebble/clay');
var page = require('./settings_page');
var components = require('./clay_components');
var customFn = require('./clay_custom');

// Clay registers the standard components used in this first config; the
// page's real config replaces it each time the page opens. The custom ones
// (slider with stops, Restore defaults / Save) are registered here.
var clay = new Clay(page.buildConfig(null), customFn, {autoHandleEvents: false});
components.forEach(function(component) {
  clay.registerComponent(component);
});

Pebble.addEventListener('showConfiguration', function() {
  var info = Pebble.getActiveWatchInfo ? Pebble.getActiveWatchInfo() : null;
  clay.config = page.buildConfig(info);
  var url = clay.generateUrl();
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
