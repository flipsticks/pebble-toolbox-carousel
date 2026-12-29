'use strict';

var assert = require('assert');
var fs = require('fs');
var path = require('path');

var pkjs = require('../src/pkjs/index');
var pkg = JSON.parse(fs.readFileSync(path.join(__dirname, '..', 'package.json'), 'utf8'));
var html = fs.readFileSync(path.join(__dirname, '..', 'src', 'config.html'), 'utf8');

// 1. Manifest v2 verification
assert.strictEqual(pkg.pebble.configPage, 'src/config.html');
assert.ok(!pkg.dependencies || !pkg.dependencies['@rebble/clay'], 'Legacy Clay dependency must be removed');
assert.ok(Array.isArray(pkg.pebble.usesPermissions), 'Manifest v2 usesPermissions required');
pkg.pebble.usesPermissions.forEach(function(p) {
  assert.strictEqual(p.required, false, 'Optional utility permissions should not block install');
});
assert.ok(!('DeckData' in pkg.pebble.messageKeys), 'DeckData messageKey removed');
assert.ok(!('PhoneNet' in pkg.pebble.messageKeys), 'PhoneNet messageKey removed');

// 2. Offline configPage verification (zero external CDN scripts/stylesheets)
assert.ok(!/https?:\/\/[^\s"']*?(cdn|fonts\.googleapis|unpkg|jsdelivr)/i.test(html), 'config.html must be 100% offline');
assert.ok(html.indexOf('--pbl-bg: #F7F4EC') !== -1, 'Timeline Pop paper canvas token present');
assert.ok(html.indexOf('Pebble.sendMessage') !== -1, 'Manifest v2 configPage live messaging present');

// 3. Default settings & sanitization (12 tiles)
var def = pkjs.defaultSettings();
assert.strictEqual(def.order.length, 12);
assert.strictEqual(def.enabled.length, 12);
assert.strictEqual(def.lingerTenths, 15);
assert.strictEqual(def.speakerChime, true);
assert.strictEqual(def.speakerVolume, 80);
assert.strictEqual(def.touchEnabled, true);
assert.strictEqual(def.metroBpm, 120);
assert.strictEqual(def.backMode, 0);
assert.strictEqual(def.intervalWorkSec, 30);
assert.strictEqual(def.intervalRestSec, 15);
assert.strictEqual(def.intervalRounds, 6);
assert.strictEqual(def.tipDefaultPct, 15);
assert.strictEqual(def.wcCities.length, 3);
assert.strictEqual(def.wcCities[0].label, 'LONDON');
assert.strictEqual(def.wcCities[1].label, 'SYDNEY');
assert.strictEqual(def.wcCities[2].label, 'NEW YORK');

// 2b. De-slop, rename & new utility cards assertions
assert.ok(html.indexOf('SDK 4.44') === -1, 'Internal SDK badge removed from settings UI');
assert.ok(html.indexOf('ALWAYS ON') === -1, 'Non-interactive fake setting badge removed');
assert.ok(html.indexOf('phone/phone_state') === -1, 'Internal plugin path removed from settings UI');
assert.ok(html.indexOf('preferences/complications') === -1, 'Internal plugin path removed from settings UI');
assert.ok(html.indexOf('Complications Deck') === -1, 'Removed Deck card absent from settings UI');
assert.ok(html.indexOf('Find Phone') !== -1, 'Phone renamed to Find Phone in settings UI');
assert.ok(html.indexOf('id="backModeSeg"') !== -1, 'Back Button control present in settings UI');
assert.ok(html.indexOf('id="intervalCard"') !== -1, 'Interval card present in settings UI');
assert.ok(html.indexOf('id="tipCard"') !== -1, 'Tip & Split card present in settings UI');
assert.ok(html.indexOf('id="wcCard"') !== -1, 'World Clock card present in settings UI');

// 4. Legacy migration + sanitization
var migrated = pkjs.sanitizeSettings({
  TileOrder1: 2,
  TileOrder2: 0,
  TileOrder3: 1,
  TileTimerEnabled: false,
  LingerTenths: 2.2,
  SplashColor: 'ff5555',
  PomoWorkMinutes: 50,
  PomoRounds: 3,
  BackButtonMode: 2,
  IntervalWorkSec: 45,
  IntervalRestSec: 20,
  IntervalRounds: 8,
  TipDefaultPct: 18,
  WcLabel1: '  tokyo! ',
  WcOffset1: 540
}, true);
assert.deepStrictEqual(migrated.order.slice(0, 3), [2, 0, 1]);
assert.strictEqual(migrated.order.length, 12);
assert.strictEqual(migrated.enabled[0], false);
assert.strictEqual(migrated.enabled[9], true);
assert.strictEqual(migrated.enabled[10], true);
assert.strictEqual(migrated.enabled[11], true);
assert.strictEqual(migrated.lingerTenths, 22);
assert.strictEqual(migrated.splashColor, 0xFF5555);
assert.strictEqual(migrated.pomoWork, 50);
assert.strictEqual(migrated.pomoRounds, 3);
assert.strictEqual(migrated.backMode, 2);
assert.strictEqual(migrated.intervalWorkSec, 45);
assert.strictEqual(migrated.intervalRestSec, 20);
assert.strictEqual(migrated.intervalRounds, 8);
assert.strictEqual(migrated.tipDefaultPct, 18);
assert.strictEqual(migrated.wcCities[0].label, 'TOKYO');
assert.strictEqual(migrated.wcCities[0].offsetMin, 540);
assert.strictEqual(pkjs.sanitizeSettings({ backMode: 9 }).backMode, 0);

// Legacy v4 10-tile array drops old tile 9 (Deck) and enables new 9..11
var legacy10 = pkjs.sanitizeSettings({
  order: [9, 7, 0, 1, 2, 3, 4, 5, 6, 8],
  enabled: [true, true, true, true, true, true, true, true, true, false]
}, true);
assert.strictEqual(legacy10.order.length, 12);
assert.strictEqual(legacy10.order[0], 7);
assert.strictEqual(legacy10.order[9], 9);
assert.strictEqual(legacy10.enabled[9], true);
assert.strictEqual(legacy10.enabled[10], true);
assert.strictEqual(legacy10.enabled[11], true);

// All disabled guard keeps Timer enabled
var allOff = pkjs.sanitizeSettings({
  enabled: [false, false, false, false, false, false, false, false, false, false, false, false]
});
assert.strictEqual(allOff.enabled[0], true);

// 5. Watch payload serialization matches package.json messageKeys
var payload = pkjs.settingsToWatchPayload(migrated);
Object.keys(payload).forEach(function(k) {
  assert.ok(k in pkg.pebble.messageKeys, 'Missing messageKey in package.json: ' + k);
});
assert.strictEqual(payload.TileOrder1, 2);
assert.strictEqual(payload.TileOrder10, 9);
assert.strictEqual(payload.TileOrder12, 11);
assert.strictEqual(payload.IntervalWorkSec, 45);
assert.strictEqual(payload.TipDefaultPct, 18);
assert.strictEqual(payload.WcLabel1, 'TOKYO');
assert.strictEqual(payload.WcOffset1, 540);

// 6. Watch State permissions & Custom App sanitization/deduplication
var permNames = pkg.pebble.usesPermissions.map(function(p) { return p.name; });
assert.ok(permNames.indexOf('ReadApps') !== -1, 'Missing ReadApps permission');
assert.ok(permNames.indexOf('LaunchApps') !== -1, 'Missing LaunchApps permission');
var customCfg = pkjs.sanitizeSettings({
  carouselOrder: [12, 0, 13, 12, 99],
  customApps: [
    { uuid: '2220d805-cf9a-4e12-92b9-5ca778aff6bb', name: 'Quiet Time', label: 'quiet time!', iconId: 7, type: 'shortcut' },
    { uuid: '2220d805-cf9a-4e12-92b9-5ca778aff6bb', name: 'Duplicate', label: 'DUP', iconId: 1, type: 'watchapp' },
    { uuid: '11111111-2222-3333-4444-555555555555', name: 'Spotify', label: 'Spotify Remote Extra Long', iconId: 4, type: 'watchapp' }
  ]
});
assert.strictEqual(customCfg.customApps.length, 2);
assert.strictEqual(customCfg.customApps[0].label, 'QUIET TIME');
assert.strictEqual(customCfg.customApps[0].iconId, 7);
assert.strictEqual(customCfg.customApps[1].label, 'SPOTIFY REMOTE');
assert.deepStrictEqual(customCfg.carouselOrder, [12, 0, 13]);
var customPayload = pkjs.settingsToWatchPayload(customCfg);
assert.deepStrictEqual(customPayload.CarouselOrder, [12, 0, 13]);
assert.strictEqual(customPayload.CustomAppLabels, 'QUIET TIME|SPOTIFY REMOTE');
assert.deepStrictEqual(customPayload.CustomAppIcons, [7, 4]);

// 7. Multi-watch platform capabilities & hardware-aware config hooks
assert.deepStrictEqual(pkg.pebble.targetPlatforms, ['emery', 'flint', 'gabbro']);
var capEmery = pkjs.getWatchCapabilities('emery');
assert.strictEqual(capEmery.color, true);
assert.strictEqual(capEmery.touch, true);
assert.strictEqual(capEmery.speaker, true);
assert.strictEqual(capEmery.rgbBacklight, true);
var capFlint = pkjs.getWatchCapabilities('flint');
assert.strictEqual(capFlint.color, false);
assert.strictEqual(capFlint.touch, false);
assert.strictEqual(capFlint.speaker, true);
assert.strictEqual(capFlint.rgbBacklight, false);
var capGabbro = pkjs.getWatchCapabilities('gabbro');
assert.strictEqual(capGabbro.shape, 'round');
assert.strictEqual(capGabbro.color, true);
assert.strictEqual(capGabbro.touch, true);
assert.strictEqual(capGabbro.speaker, false);
assert.strictEqual(capGabbro.rgbBacklight, false);
assert.ok(html.indexOf('id="unavailCard"') !== -1, 'Unavailable submenu card present');
assert.ok(html.indexOf('id="touchCard"') !== -1, 'Touch card gated by watchCaps.touch');
assert.ok(html.indexOf('id="metroOutputRow"') !== -1, 'Metronome output row gated by watchCaps.speaker');
assert.ok(html.indexOf('id="chimeRow"') !== -1, 'Speaker chime row gated by watchCaps.speaker');

console.log('PASS: Manifest v2 config, 12 tiles + Custom Apps, Find Phone, Watch State, multi-watch capabilities, payload');
