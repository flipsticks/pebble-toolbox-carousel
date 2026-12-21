'use strict';

var SETTINGS_KEY = 'flip-utils-settings-v5';
var LEGACY_V4_KEY = 'flip-utils-settings-v4';
var LEGACY_CLAY_KEY = 'clay-settings';
var TILE_COUNT = 12;

var ORDER_KEYS = [
  'TileOrder1', 'TileOrder2', 'TileOrder3', 'TileOrder4', 'TileOrder5', 'TileOrder6',
  'TileOrder7', 'TileOrder8', 'TileOrder9', 'TileOrder10', 'TileOrder11', 'TileOrder12'
];

var ENABLE_KEYS = [
  'TileTimerEnabled', 'TileFlashlightEnabled', 'TileStopwatchEnabled',
  'TileTallyEnabled', 'TilePomodoroEnabled', 'TileDiceEnabled',
  'TileCompassEnabled', 'TilePhoneEnabled', 'TileMetronomeEnabled',
  'TileIntervalEnabled', 'TileTipEnabled', 'TileWorldClockEnabled'
];

var DEFAULT_WC_CITIES = [
  { label: 'LONDON', offsetMin: 0 },
  { label: 'SYDNEY', offsetMin: 660 },
  { label: 'NEW YORK', offsetMin: -300 }
];

var messageQueue = [];
var messageSending = false;

var phoneSub = null;

var phoneState = {
  status: 'connecting',
  battery: -1,
  charging: 0,
  canRing: 0,
  ringing: 0,
  ringPluginUuid: null,
  ringStartAction: null,
  ringStopAction: null,
  statusText: 'CHECKING'
};

function defaultSettings() {
  return {
    order: [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11],
    enabled: [true, true, true, true, true, true, true, true, true, true, true, true],
    lingerTenths: 15,
    quickMinutes: [5, 10, 15],
    vibration: 0,
    splashColor: 0,
    pomoWork: 25,
    pomoBreak: 5,
    pomoLongBreak: 15,
    pomoRounds: 4,
    speakerChime: true,
    speakerVolume: 80,
    touchEnabled: true,
    metroBpm: 120,
    metroMode: 0,
    backMode: 0,
    intervalWorkSec: 30,
    intervalRestSec: 15,
    intervalRounds: 6,
    tipDefaultPct: 15,
    wcCities: [
      { label: DEFAULT_WC_CITIES[0].label, offsetMin: DEFAULT_WC_CITIES[0].offsetMin },
      { label: DEFAULT_WC_CITIES[1].label, offsetMin: DEFAULT_WC_CITIES[1].offsetMin },
      { label: DEFAULT_WC_CITIES[2].label, offsetMin: DEFAULT_WC_CITIES[2].offsetMin }
    ]
  };
}

function clampInt(val, min, max, fallback) {
  var n = parseInt(val, 10);
  if (!isFinite(n)) return fallback;
  if (n < min) return min;
  if (n > max) return max;
  return n;
}

function sanitizeLabel(val, fallback) {
  var s = String(val || '').toUpperCase().replace(/[^A-Z0-9 \-.]/g, '').replace(/\s+/g, ' ').trim();
  if (!s) return fallback;
  return s.slice(0, 9);
}

function quantizePebbleColor(rgb) {
  var c = clampInt(rgb, 0, 0xFFFFFF, 0);
  var out = 0;
  for (var shift = 0; shift <= 16; shift += 8) {
    var ch = (c >> shift) & 255;
    out |= (Math.floor((ch + 42) / 85) * 85) << shift;
  }
  return out;
}

function parseColorValue(val) {
  if (typeof val === 'number' && isFinite(val)) return quantizePebbleColor(val);
  if (typeof val === 'string') {
    var clean = val.replace(/^#/, '').replace(/^0x/i, '').trim();
    var parsed = parseInt(clean, 16);
    if (isFinite(parsed)) return quantizePebbleColor(parsed);
  }
  return 0;
}

function sanitizeSettings(raw, fromLegacyV4) {
  var def = defaultSettings();
  var src = raw && typeof raw === 'object' ? raw : {};
  var legacyLimit = fromLegacyV4 ? 9 : TILE_COUNT;

  var used = {};
  var order = [];
  if (Array.isArray(src.order)) {
    for (var i = 0; i < src.order.length; i++) {
      var id = parseInt(src.order[i], 10);
      if (isFinite(id) && id >= 0 && id < legacyLimit && !used[id]) {
        used[id] = true;
        order.push(id);
      }
    }
  } else {
    for (var oi = 0; oi < ORDER_KEYS.length; oi++) {
      var ov = parseInt(src[ORDER_KEYS[oi]], 10);
      if (isFinite(ov) && ov >= 0 && ov < legacyLimit && !used[ov]) {
        used[ov] = true;
        order.push(ov);
      }
    }
  }
  for (var t = 0; t < TILE_COUNT; t++) {
    if (!used[t]) order.push(t);
  }

  var enabled = [];
  var anyOn = false;
  if (Array.isArray(src.enabled)) {
    for (var e = 0; e < TILE_COUNT; e++) {
      var on = (fromLegacyV4 && e >= 9)
        ? true
        : (typeof src.enabled[e] === 'undefined' ? true : !!src.enabled[e]);
      enabled.push(on);
      if (on) anyOn = true;
    }
  } else {
    for (var ek = 0; ek < ENABLE_KEYS.length; ek++) {
      var rawEn = src[ENABLE_KEYS[ek]];
      var isOn = typeof rawEn === 'undefined' ? true : (rawEn !== false && rawEn !== 0 && rawEn !== '0');
      enabled.push(isOn);
      if (isOn) anyOn = true;
    }
  }
  if (!anyOn) enabled[0] = true;

  var linger = def.lingerTenths;
  if (typeof src.lingerTenths !== 'undefined') {
    var lt = parseFloat(src.lingerTenths);
    if (isFinite(lt)) linger = lt <= 5.05 ? Math.round(lt * 10) : Math.round(lt);
  } else if (typeof src.LingerTenths !== 'undefined') {
    var legacyLt = parseFloat(src.LingerTenths);
    if (isFinite(legacyLt)) linger = legacyLt <= 5.05 ? Math.round(legacyLt * 10) : Math.round(legacyLt);
  }
  linger = clampInt(linger, 5, 50, def.lingerTenths);

  var qSrc = Array.isArray(src.quickMinutes) ? src.quickMinutes : [
    src.Quick1Minutes, src.Quick2Minutes, src.Quick3Minutes
  ];
  var quickMinutes = [
    clampInt(qSrc[0], 1, 60, def.quickMinutes[0]),
    clampInt(qSrc[1], 1, 60, def.quickMinutes[1]),
    clampInt(qSrc[2], 1, 60, def.quickMinutes[2])
  ];

  var vibration = clampInt(
    typeof src.vibration !== 'undefined' ? src.vibration : src.VibrationMode,
    0, 4, def.vibration
  );
  var splashColor = parseColorValue(
    typeof src.splashColor !== 'undefined' ? src.splashColor : src.SplashColor
  );

  var wcCities = [];
  for (var wi = 0; wi < 3; wi++) {
    var cs = Array.isArray(src.wcCities) && src.wcCities[wi] ? src.wcCities[wi] : {};
    var lKey = 'WcLabel' + (wi + 1);
    var oKey = 'WcOffset' + (wi + 1);
    wcCities.push({
      label: sanitizeLabel(typeof cs.label !== 'undefined' ? cs.label : src[lKey], DEFAULT_WC_CITIES[wi].label),
      offsetMin: clampInt(typeof cs.offsetMin !== 'undefined' ? cs.offsetMin : src[oKey], -720, 840, DEFAULT_WC_CITIES[wi].offsetMin)
    });
  }

  return {
    order: order,
    enabled: enabled,
    lingerTenths: linger,
    quickMinutes: quickMinutes,
    vibration: vibration,
    splashColor: splashColor,
    pomoWork: clampInt(typeof src.pomoWork !== 'undefined' ? src.pomoWork : src.PomoWorkMinutes, 5, 90, def.pomoWork),
    pomoBreak: clampInt(typeof src.pomoBreak !== 'undefined' ? src.pomoBreak : src.PomoBreakMinutes, 1, 30, def.pomoBreak),
    pomoLongBreak: clampInt(typeof src.pomoLongBreak !== 'undefined' ? src.pomoLongBreak : src.PomoLongBreakMinutes, 5, 60, def.pomoLongBreak),
    pomoRounds: clampInt(typeof src.pomoRounds !== 'undefined' ? src.pomoRounds : src.PomoRounds, 2, 8, def.pomoRounds),
    speakerChime: typeof src.speakerChime === 'undefined' ? def.speakerChime : !!src.speakerChime,
    speakerVolume: clampInt(src.speakerVolume, 10, 100, def.speakerVolume),
    touchEnabled: typeof src.touchEnabled === 'undefined' ? def.touchEnabled : !!src.touchEnabled,
    metroBpm: clampInt(src.metroBpm, 30, 240, def.metroBpm),
    metroMode: clampInt(src.metroMode, 0, 2, def.metroMode),
    backMode: (function() {
      var bm = parseInt(typeof src.backMode !== 'undefined' ? src.backMode : src.BackButtonMode, 10);
      return isFinite(bm) && bm >= 0 && bm <= 2 ? bm : def.backMode;
    })(),
    intervalWorkSec: clampInt(typeof src.intervalWorkSec !== 'undefined' ? src.intervalWorkSec : src.IntervalWorkSec, 5, 300, def.intervalWorkSec),
    intervalRestSec: clampInt(typeof src.intervalRestSec !== 'undefined' ? src.intervalRestSec : src.IntervalRestSec, 5, 180, def.intervalRestSec),
    intervalRounds: clampInt(typeof src.intervalRounds !== 'undefined' ? src.intervalRounds : src.IntervalRounds, 2, 20, def.intervalRounds),
    tipDefaultPct: clampInt(typeof src.tipDefaultPct !== 'undefined' ? src.tipDefaultPct : src.TipDefaultPct, 0, 30, def.tipDefaultPct),
    wcCities: wcCities
  };
}

function readJson(key) {
  if (typeof localStorage === 'undefined') return null;
  try {
    var raw = localStorage.getItem(key);
    return raw ? JSON.parse(raw) : null;
  } catch (_) {
    return null;
  }
}

function writeJson(key, value) {
  if (typeof localStorage === 'undefined') return;
  try {
    localStorage.setItem(key, JSON.stringify(value));
  } catch (_) {}
}

function loadSettings() {
  var saved = readJson(SETTINGS_KEY);
  if (saved && typeof saved === 'object') {
    return sanitizeSettings(saved, false);
  }
  var v4 = readJson(LEGACY_V4_KEY);
  if (v4 && typeof v4 === 'object') {
    var migratedV4 = sanitizeSettings(v4, true);
    writeJson(SETTINGS_KEY, migratedV4);
    return migratedV4;
  }
  var legacy = readJson(LEGACY_CLAY_KEY);
  if (legacy && typeof legacy === 'object') {
    var migrated = sanitizeSettings(legacy, true);
    writeJson(SETTINGS_KEY, migrated);
    return migrated;
  }
  return defaultSettings();
}

function saveSettings(next) {
  var clean = sanitizeSettings(next, false);
  writeJson(SETTINGS_KEY, clean);
  return clean;
}

function settingsToWatchPayload(s) {
  var dict = {
    LingerTenths: s.lingerTenths,
    Quick1Minutes: s.quickMinutes[0],
    Quick2Minutes: s.quickMinutes[1],
    Quick3Minutes: s.quickMinutes[2],
    VibrationMode: s.vibration,
    SplashColor: s.splashColor,
    PomoWorkMinutes: s.pomoWork,
    PomoBreakMinutes: s.pomoBreak,
    PomoLongBreakMinutes: s.pomoLongBreak,
    PomoRounds: s.pomoRounds,
    SpeakerChime: s.speakerChime ? 1 : 0,
    SpeakerVolume: s.speakerVolume,
    TouchEnabled: s.touchEnabled ? 1 : 0,
    MetroBpm: s.metroBpm,
    MetroMode: s.metroMode,
    BackButtonMode: s.backMode,
    IntervalWorkSec: s.intervalWorkSec,
    IntervalRestSec: s.intervalRestSec,
    IntervalRounds: s.intervalRounds,
    TipDefaultPct: s.tipDefaultPct,
    WcLabel1: s.wcCities[0].label,
    WcLabel2: s.wcCities[1].label,
    WcLabel3: s.wcCities[2].label,
    WcOffset1: s.wcCities[0].offsetMin,
    WcOffset2: s.wcCities[1].offsetMin,
    WcOffset3: s.wcCities[2].offsetMin
  };
  for (var i = 0; i < TILE_COUNT; i++) {
    dict[ORDER_KEYS[i]] = s.order[i];
    dict[ENABLE_KEYS[i]] = s.enabled[i] ? 1 : 0;
  }
  return dict;
}

function pumpQueue() {
  if (messageSending || !messageQueue.length) return;
  if (typeof Pebble === 'undefined' || typeof Pebble.sendAppMessage !== 'function') {
    messageQueue = [];
    return;
  }
  messageSending = true;
  var payload = messageQueue.shift();
  Pebble.sendAppMessage(
    payload,
    function() {
      messageSending = false;
      pumpQueue();
    },
    function(err) {
      console.log('AppMessage send failed: ' + JSON.stringify(err || {}));
      messageSending = false;
      pumpQueue();
    }
  );
}

function enqueueWatchMessage(payload) {
  messageQueue.push(payload);
  pumpQueue();
}

function sendSettingsToWatch(s) {
  enqueueWatchMessage(settingsToWatchPayload(s));
}

function sendPhoneToWatch() {
  enqueueWatchMessage({
    PhoneBattery: phoneState.battery,
    PhoneCharging: phoneState.charging,
    PhoneCanRing: phoneState.canRing,
    PhoneRingState: phoneState.ringing,
    PhoneStatus: phoneState.statusText
  });
}

function buildStatusSnapshot() {
  return {
    phone: {
      status: phoneState.status,
      battery: phoneState.battery,
      charging: !!phoneState.charging,
      canRing: !!phoneState.canRing,
      ringing: !!phoneState.ringing,
      statusText: phoneState.statusText
    }
  };
}

function discoverFindMyPhonePlugin() {
  if (typeof Pebble === 'undefined' || typeof Pebble.enumeratePlugins !== 'function') {
    phoneState.canRing = 0;
    phoneState.statusText = 'NO PLUGINS';
    sendPhoneToWatch();
    return;
  }
  try {
    var res = Pebble.enumeratePlugins();
    var handleList = function(plugins) {
      var list = Array.isArray(plugins) ? plugins : (plugins && plugins.plugins) || [];
      phoneState.ringPluginUuid = null;
      phoneState.ringStartAction = null;
      phoneState.ringStopAction = null;
      for (var i = 0; i < list.length; i++) {
        var p = list[i];
        var actions = p && Array.isArray(p.actions) ? p.actions : [];
        for (var j = 0; j < actions.length; j++) {
          var act = actions[j];
          var targets = Array.isArray(act.targets) ? act.targets : [];
          var name = String(act.name || '');
          var matches = targets.indexOf('phone/find_my_phone') !== -1 ||
                        name.toLowerCase().indexOf('ring') !== -1 ||
                        name.toLowerCase().indexOf('find') !== -1;
          if (!matches) continue;
          phoneState.ringPluginUuid = p.uuid || p.pluginUuid || p.id;
          if (name.toLowerCase().indexOf('stop') !== -1) {
            phoneState.ringStopAction = name;
          } else if (!phoneState.ringStartAction) {
            phoneState.ringStartAction = name;
          }
        }
      }
      if (phoneState.ringPluginUuid && phoneState.ringStartAction) {
        phoneState.canRing = 1;
        phoneState.statusText = phoneState.ringing ? 'RINGING!' : 'RING PHONE';
      } else {
        phoneState.canRing = 0;
        phoneState.statusText = 'STATUS ONLY';
      }
      sendPhoneToWatch();
    };
    if (res && typeof res.then === 'function') {
      res.then(handleList, function() {
        phoneState.canRing = 0;
        phoneState.statusText = 'STATUS ONLY';
        sendPhoneToWatch();
      });
    } else {
      handleList(res);
    }
  } catch (_) {
    phoneState.canRing = 0;
    phoneState.statusText = 'STATUS ONLY';
    sendPhoneToWatch();
  }
}

function subscribePhoneState() {
  if (phoneSub) {
    try { phoneSub.unsubscribe(); } catch (_) {}
    phoneSub = null;
  }
  if (typeof Pebble === 'undefined' || typeof Pebble.subscribeToSource !== 'function') {
    phoneState.status = 'unavailable';
    phoneState.statusText = 'UNAVAILABLE';
    sendPhoneToWatch();
    return;
  }
  phoneState.status = 'connecting';
  phoneSub = Pebble.subscribeToSource({
    category: 'phone',
    item: 'phone_state',
    properties: ['battery_level', 'charging', 'is_charging'],
    onData: function(envelope) {
      var inst = envelope && envelope.instances && envelope.instances[0];
      var props = inst && inst.properties ? inst.properties : {};
      var batt = -1;
      if (props.battery_level && props.battery_level.numericValue && typeof props.battery_level.numericValue.value === 'number') {
        batt = Math.round(props.battery_level.numericValue.value);
      } else if (props.battery_level && props.battery_level.shortText && props.battery_level.shortText.text) {
        var parsed = parseInt(props.battery_level.shortText.text, 10);
        if (isFinite(parsed)) batt = parsed;
      }
      var charging = 0;
      if (props.charging && props.charging.boolean && props.charging.boolean.value) charging = 1;
      if (props.is_charging && props.is_charging.boolean && props.is_charging.boolean.value) charging = 1;

      phoneState.status = 'active';
      phoneState.battery = batt;
      phoneState.charging = charging;
      sendPhoneToWatch();
    },
    onError: function(err) {
      var code = err && err.code ? err.code : 'UNKNOWN';
      phoneState.status = code === 'PERMISSION_DENIED' ? 'denied' : 'unavailable';
      sendPhoneToWatch();
    }
  });
}

function invokePhoneRing(ringOn) {
  if (typeof Pebble === 'undefined' || typeof Pebble.invokeAction !== 'function' || !phoneState.ringPluginUuid) {
    phoneState.canRing = 0;
    phoneState.ringing = 0;
    phoneState.statusText = 'STATUS ONLY';
    sendPhoneToWatch();
    return;
  }
  var actionName = ringOn ? phoneState.ringStartAction : (phoneState.ringStopAction || phoneState.ringStartAction);
  if (!actionName) return;
  try {
    var args = {};
    if (actionName === phoneState.ringStartAction && !phoneState.ringStopAction) {
      args = { ring: !!ringOn };
    }
    var p = Pebble.invokeAction({
      plugin: phoneState.ringPluginUuid,
      action: actionName,
      args: args
    });
    if (p && typeof p.then === 'function') {
      p.then(function(res) {
        if (res && res.ok === false) {
          phoneState.ringing = 0;
          phoneState.statusText = res.code === 'PERMISSION_DENIED' ? 'DENIED' : 'RING FAILED';
        } else {
          phoneState.ringing = ringOn ? 1 : 0;
          phoneState.statusText = ringOn ? 'RINGING!' : 'RING PHONE';
        }
        sendPhoneToWatch();
      }, function() {
        phoneState.ringing = 0;
        phoneState.statusText = 'RING ERROR';
        sendPhoneToWatch();
      });
    }
  } catch (_) {
    phoneState.ringing = 0;
    phoneState.statusText = 'RING ERROR';
    sendPhoneToWatch();
  }
}

if (typeof Pebble !== 'undefined' && typeof Pebble.addEventListener === 'function') {
  Pebble.addEventListener('ready', function() {
    var settings = loadSettings();
    sendSettingsToWatch(settings);
    discoverFindMyPhonePlugin();
    subscribePhoneState();
  });

  Pebble.addEventListener('appmessage', function(e) {
    var payload = e && e.payload ? e.payload : {};
    if (typeof payload.PhoneAction !== 'undefined') {
      var act = parseInt(payload.PhoneAction, 10);
      if (act === 2) {
        discoverFindMyPhonePlugin();
        subscribePhoneState();
      } else if (act === 1) {
        invokePhoneRing(true);
      } else if (act === 0) {
        invokePhoneRing(false);
      }
    }
  });

  Pebble.addEventListener('configmessage', function(event) {
    var msg = event && event.data ? event.data : {};
    var type = msg.type || '';

    if (type === 'load') {
      event.respond({
        ok: true,
        settings: loadSettings(),
        status: buildStatusSnapshot()
      });
      return;
    }

    if (type === 'save') {
      var saved = saveSettings(msg.settings);
      sendSettingsToWatch(saved);
      event.respond({
        ok: true,
        settings: saved,
        status: buildStatusSnapshot()
      });
      return;
    }

    if (type === 'refresh') {
      discoverFindMyPhonePlugin();
      subscribePhoneState();
      event.respond({
        ok: true,
        settings: loadSettings(),
        status: buildStatusSnapshot()
      });
      return;
    }

    if (type === 'reset') {
      var fresh = saveSettings(defaultSettings());
      sendSettingsToWatch(fresh);
      event.respond({
        ok: true,
        settings: fresh,
        status: buildStatusSnapshot()
      });
      return;
    }

    event.respond({ ok: false, error: 'Unknown config message type' });
  });
}

if (typeof module !== 'undefined' && module.exports) {
  module.exports = {
    TILE_COUNT: TILE_COUNT,
    defaultSettings: defaultSettings,
    sanitizeSettings: sanitizeSettings,
    settingsToWatchPayload: settingsToWatchPayload,
    quantizePebbleColor: quantizePebbleColor
  };
}
