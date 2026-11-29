// SPDX-FileCopyrightText: 2026 Quartz Calibrator
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Runs inside the settings page (Clay copies it in with toString(), so it
// must be self-contained, plain ES5). Clay calls it with `this` set to the
// page's ClayConfig; `minified`, its DOM helper library, is not needed.
//
// "Restore defaults" puts every setting back to its defaultValue, on the
// page only: the watch changes when Save is pressed. item.config is the
// item's entry in the config, so it holds the default even when the page
// opened with saved settings.
module.exports = function (minified) {
  var clayConfig = this;
  clayConfig.on(clayConfig.EVENTS.AFTER_BUILD, function () {
    var restore = clayConfig.getItemById('RestoreDefaults');
    if (!restore) {
      return;
    }
    restore.on('click', function () {
      clayConfig.getAllItems().forEach(function (item) {
        if (item.messageKey && typeof item.config.defaultValue !== 'undefined') {
          item.set(item.config.defaultValue);
        }
      });
    });
  });
};
