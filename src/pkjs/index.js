'use strict';

var SETTINGS_KEY = 'flip-utils-settings-v6';
var LEGACY_V5_KEY = 'flip-utils-settings-v5';
var LEGACY_V4_KEY = 'flip-utils-settings-v4';
var LEGACY_CLAY_KEY = 'clay-settings';
var TILE_COUNT = 12;
var CUSTOM_APP_MAX = 8;
var TOTAL_TILE_COUNT = TILE_COUNT + CUSTOM_APP_MAX;
var CUSTOM_ICON_COUNT = 25;
var SELF_APP_UUID = '3e9077f1-498c-40cf-8ce9-2d2db51121ae';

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

var SYSTEM_SHORTCUTS = [
  { uuid: '2220d805-cf9a-4e12-92b9-5ca778aff6bb', name: 'Quiet Time', type: 'shortcut' },
  { uuid: '79c76b48-6111-4e80-8deb-3119eebef33e', name: 'Timeline Future', type: 'shortcut' },
  { uuid: 'daae3686-bff6-4ba5-921b-262f847bb6e8', name: 'Timeline Past', type: 'shortcut' },
  { uuid: 'd0f12e6c-97eb-2287-a2f5-115dfaa1d168', name: 'Backlight', type: 'shortcut' },
  { uuid: '88c28c12-7f81-42db-aaa6-14ccef6f27e5', name: 'Airplane Mode', type: 'shortcut' },
  { uuid: 'd9c0d758-54bd-45b1-99ac-2a3a889350c9', name: 'Clear Notifications', type: 'shortcut' }
];

var messageQueue = [];
var messageSending = false;

var FIND_MY_PHONE_PLUGIN = '00000000-0000-0000-0001-000000000008';
var WATCH_STATE_PLUGIN = '00000000-0000-0000-0001-000000000007';

var phoneSub = null;
var findMyPhoneSub = null;
var watchAppsSub = null;

var watchAppsState = {
  status: 'idle',
  apps: []
};

var phoneState = {
  status: 'connecting',
  battery: -1,
  charging: 0,
  canRing: 1,
  ringing: 0,
  ringPluginUuid: FIND_MY_PHONE_PLUGIN,
  ringStartAction: 'ring',
  ringStopAction: 'stop',
  statusText: 'RING PHONE'
};

function defaultSettings() {
  return {
    order: [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11],
    enabled: [true, true, true, true, true, true, true, true, true, true, true, true],
    carouselOrder: [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11],
    customApps: [],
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

function sanitizeCustomLabel(val) {
  var s = String(val || '').toUpperCase().replace(/[^A-Z0-9 \-.+]/g, '').replace(/\s+/g, ' ').trim();
  if (!s) return 'APP';
  return s.slice(0, 14);
}

function isValidUuid(val) {
  return typeof val === 'string' && /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/i.test(val.trim());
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

  // Custom apps (up to CUSTOM_APP_MAX, deduplicated by UUID)
  var customApps = [];
  var seenUuids = {};
  if (Array.isArray(src.customApps)) {
    for (var ci = 0; ci < src.customApps.length && customApps.length < CUSTOM_APP_MAX; ci++) {
      var ca = src.customApps[ci];
      if (!ca || typeof ca !== 'object' || !isValidUuid(ca.uuid)) continue;
      var normUuid = ca.uuid.trim().toLowerCase();
      if (normUuid === SELF_APP_UUID || seenUuids[normUuid]) continue;
      seenUuids[normUuid] = true;
      var rawName = String(ca.name || ca.label || 'App').trim().slice(0, 32) || 'App';
      customApps.push({
        uuid: normUuid,
        name: rawName,
        label: sanitizeCustomLabel(ca.label || rawName),
        iconId: clampInt(ca.iconId, 0, CUSTOM_ICON_COUNT - 1, 0),
        type: ca.type === 'watchface' || ca.type === 'shortcut' ? ca.type : 'watchapp'
      });
    }
  }

  // Ordered active carousel tile IDs (0..11 built-ins, 12..12+customApps.length-1 custom apps)
  var maxValidTile = TILE_COUNT + customApps.length;
  var carouselOrder = [];
  var seenActive = {};
  if (Array.isArray(src.carouselOrder) && src.carouselOrder.length > 0) {
    for (var co = 0; co < src.carouselOrder.length; co++) {
      var cid = parseInt(src.carouselOrder[co], 10);
      if (isFinite(cid) && cid >= 0 && cid < maxValidTile && !seenActive[cid]) {
        seenActive[cid] = true;
        carouselOrder.push(cid);
      }
    }
  }
  if (!carouselOrder.length) {
    for (var fi = 0; fi < order.length; fi++) {
      var bid = order[fi];
      if (enabled[bid] && !seenActive[bid]) {
        seenActive[bid] = true;
        carouselOrder.push(bid);
      }
    }
    for (var cj = 0; cj < customApps.length; cj++) {
      var ctid = TILE_COUNT + cj;
      if (!seenActive[ctid]) {
        seenActive[ctid] = true;
        carouselOrder.push(ctid);
      }
    }
  }
  if (!carouselOrder.length) carouselOrder.push(0);

  // Keep legacy built-in order/enabled arrays synchronized when carouselOrder is provided
  if (Array.isArray(src.carouselOrder) && src.carouselOrder.length > 0) {
    var syncEnabled = [];
    for (var se = 0; se < TILE_COUNT; se++) syncEnabled.push(!!seenActive[se]);
    var syncOrder = [];
    var syncUsed = {};
    for (var so = 0; so < carouselOrder.length; so++) {
      if (carouselOrder[so] < TILE_COUNT && !syncUsed[carouselOrder[so]]) {
        syncUsed[carouselOrder[so]] = true;
        syncOrder.push(carouselOrder[so]);
      }
    }
    for (var sr = 0; sr < order.length; sr++) {
      if (!syncUsed[order[sr]]) {
        syncUsed[order[sr]] = true;
        syncOrder.push(order[sr]);
      }
    }
    for (var st = 0; st < TILE_COUNT; st++) {
      if (!syncUsed[st]) syncOrder.push(st);
    }
    order = syncOrder;
    enabled = syncEnabled;
  }

  return {
    order: order,
    enabled: enabled,
    carouselOrder: carouselOrder,
    customApps: customApps,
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
  var v5 = readJson(LEGACY_V5_KEY);
  if (v5 && typeof v5 === 'object') {
    var migratedV5 = sanitizeSettings(v5, false);
    writeJson(SETTINGS_KEY, migratedV5);
    return migratedV5;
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
    WcOffset3: s.wcCities[2].offsetMin,
    CarouselOrder: Array.isArray(s.carouselOrder) ? s.carouselOrder.slice() : [0],
    CustomAppLabels: (Array.isArray(s.customApps) ? s.customApps : []).map(function(a) { return a.label; }).join('|')
  };
  if (Array.isArray(s.customApps) && s.customApps.length > 0) {
    dict.CustomAppIcons = s.customApps.map(function(a) { return a.iconId; });
  }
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
  var hasPlugins = typeof Pebble !== 'undefined' &&
    (typeof Pebble.subscribeToSource === 'function' || typeof Pebble.invokeAction === 'function');
  phoneState.ringPluginUuid = FIND_MY_PHONE_PLUGIN;
  phoneState.ringStartAction = 'ring';
  phoneState.ringStopAction = 'stop';
  phoneState.canRing = (hasPlugins && permState.findMyPhone !== 'denied' && permState.findMyPhone !== 'prompt') ? 1 : 0;
  if (!hasPlugins) {
    phoneState.statusText = 'NO PLUGINS';
    sendPhoneToWatch();
    return;
  }
  if (permState.findMyPhone === 'denied' || permState.findMyPhone === 'prompt') {
    phoneState.statusText = 'ALLOW ON PHONE';
  } else if (!phoneState.ringing) {
    phoneState.statusText = 'RING PHONE';
  }
  if (typeof Pebble.enumeratePlugins === 'function') {
    try {
      var res = Pebble.enumeratePlugins();
      var handleList = function(plugins) {
        var list = Array.isArray(plugins) ? plugins : (plugins && plugins.plugins) || [];
        for (var i = 0; i < list.length; i++) {
          var p = list[i];
          var sources = p && Array.isArray(p.sources) ? p.sources : [];
          for (var s = 0; s < sources.length; s++) {
            var src = sources[s];
            var items = Array.isArray(src.items) ? src.items : [];
            if ((src.category === 'phone' || src.category === 'phone_state') &&
                items.indexOf('find_my_phone') !== -1) {
              var pid = p.uuid || p.pluginUuid || p.id;
              if (pid) phoneState.ringPluginUuid = pid;
            }
          }
        }
        sendPhoneToWatch();
      };
      if (res && typeof res.then === 'function') {
        res.then(handleList, function() { sendPhoneToWatch(); });
      } else {
        handleList(res);
      }
      return;
    } catch (_) {}
  }
  sendPhoneToWatch();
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
    properties: ['battery_level'],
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
      phoneState.status = 'active';
      phoneState.battery = batt;
      phoneState.charging = 0;
      sendPhoneToWatch();
    },
    onError: function(err) {
      var code = err && err.code ? err.code : 'UNKNOWN';
      phoneState.status = code === 'PERMISSION_DENIED' ? 'denied' : 'unavailable';
      sendPhoneToWatch();
    }
  });
}

var permState = {
  findMyPhone: 'unknown',
  launchApps: 'unknown'
};

function queryPermission(name, cb) {
  if (typeof Pebble === 'undefined' || !Pebble.permissions || typeof Pebble.permissions.query !== 'function') {
    cb('unknown');
    return;
  }
  try {
    var res = Pebble.permissions.query(name);
    if (res && typeof res.then === 'function') {
      res.then(function(state) {
        cb(typeof state === 'string' ? state : 'unknown');
      }, function() {
        cb('unknown');
      });
    } else {
      cb(typeof res === 'string' ? res : 'unknown');
    }
  } catch (_) {
    cb('unknown');
  }
}

function refreshPluginPermissions() {
  queryPermission('FindMyPhone', function(state) {
    permState.findMyPhone = state;
    if (state === 'denied' || state === 'prompt') {
      phoneState.canRing = 0;
      phoneState.ringing = 0;
      phoneState.statusText = 'ALLOW ON PHONE';
      sendPhoneToWatch();
    } else if (state === 'granted') {
      phoneState.canRing = 1;
      if (!phoneState.ringing) phoneState.statusText = 'RING PHONE';
      sendPhoneToWatch();
    }
  });
  queryPermission('LaunchApps', function(state) {
    permState.launchApps = state;
    if (state === 'denied' || state === 'prompt') {
      enqueueWatchMessage({ CustomAppStatus: 'ALLOW ON PHONE' });
    } else if (state === 'granted') {
      enqueueWatchMessage({ CustomAppStatus: '' });
    }
  });
}

function unsubscribeFindMyPhone() {
  if (findMyPhoneSub) {
    var sub = findMyPhoneSub;
    findMyPhoneSub = null;
    try { sub.unsubscribe(); } catch (_) {}
  }
}

function subscribeFindMyPhone(category, fallbackCategory) {
  unsubscribeFindMyPhone();
  if (typeof Pebble === 'undefined' || typeof Pebble.subscribeToSource !== 'function') return false;
  findMyPhoneSub = Pebble.subscribeToSource({
    category: category,
    item: 'find_my_phone',
    onData: function(envelope) {
      if (envelope && envelope.pluginUuid) {
        phoneState.ringPluginUuid = envelope.pluginUuid;
      }
      var inst = envelope && envelope.instances && envelope.instances[0];
      var prop = inst && inst.properties && inst.properties.ringing;
      var ringing = !!(prop && prop.boolean && prop.boolean.value);
      permState.findMyPhone = 'granted';
      phoneState.canRing = 1;
      phoneState.ringing = ringing ? 1 : 0;
      phoneState.statusText = ringing ? 'RINGING!' : 'RING PHONE';
      sendPhoneToWatch();
    },
    onError: function(err) {
      var code = err && err.code ? err.code : 'UNKNOWN';
      if (fallbackCategory && code !== 'PERMISSION_DENIED') {
        subscribeFindMyPhone(fallbackCategory, null);
        return;
      }
      unsubscribeFindMyPhone();
      phoneState.ringing = 0;
      if (code === 'PERMISSION_DENIED') {
        permState.findMyPhone = 'denied';
        phoneState.canRing = 0;
        phoneState.statusText = 'ALLOW ON PHONE';
      } else {
        phoneState.statusText = 'RING ERROR';
      }
      sendPhoneToWatch();
    }
  });
  return true;
}

function invokePhoneRing(ringOn) {
  if (typeof Pebble === 'undefined') {
    phoneState.canRing = 0;
    phoneState.ringing = 0;
    phoneState.statusText = 'NO PLUGINS';
    sendPhoneToWatch();
    return;
  }
  var pluginUuid = phoneState.ringPluginUuid || FIND_MY_PHONE_PLUGIN;

  if (!ringOn) {
    // Unsubscribing stops the ring via FindMyPhonePlugin.onCompletion; also invoke explicit 'stop'.
    unsubscribeFindMyPhone();
    phoneState.ringing = 0;
    phoneState.statusText = 'RING PHONE';
    sendPhoneToWatch();
    if (typeof Pebble.invokeAction === 'function') {
      try {
        var sp = Pebble.invokeAction({
          plugin: pluginUuid,
          action: 'stop',
          args: {}
        });
        if (sp && typeof sp.then === 'function') {
          sp.then(function() {}, function() {});
        }
      } catch (_) {}
    }
    return;
  }

  // Starting ring: subscribing to phone/find_my_phone starts ringing, streams live state,
  // and auto-stops if the watchapp closes or disconnects.
  if (!findMyPhoneSub && typeof Pebble.subscribeToSource === 'function') {
    subscribeFindMyPhone('phone', 'phone_state');
    return;
  }

  if (typeof Pebble.invokeAction === 'function') {
    try {
      var rp = Pebble.invokeAction({
        plugin: pluginUuid,
        action: 'ring',
        args: {}
      });
      if (rp && typeof rp.then === 'function') {
        rp.then(function(res) {
          if (res && res.ok === false) {
            phoneState.ringing = 0;
            if (res.code === 'PERMISSION_DENIED') {
              permState.findMyPhone = 'denied';
              phoneState.canRing = 0;
              phoneState.statusText = 'ALLOW ON PHONE';
            } else {
              phoneState.statusText = 'RING FAILED';
            }
          } else {
            permState.findMyPhone = 'granted';
            phoneState.canRing = 1;
            phoneState.ringing = 1;
            phoneState.statusText = 'RINGING!';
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
}

function subscribeWatchApps(onDone) {
  if (watchAppsSub) {
    try { watchAppsSub.unsubscribe(); } catch (_) {}
    watchAppsSub = null;
  }
  if (typeof Pebble === 'undefined' || typeof Pebble.subscribeToSource !== 'function') {
    watchAppsState.status = 'unavailable';
    if (onDone) onDone();
    return;
  }
  watchAppsState.status = 'loading';
  var resolved = false;
  var finish = function() {
    if (!resolved) {
      resolved = true;
      if (onDone) onDone();
    }
  };
  watchAppsSub = Pebble.subscribeToSource({
    category: 'watch',
    item: 'app',
    limit: 200,
    onData: function(envelope) {
      var list = (envelope && Array.isArray(envelope.instances)) ? envelope.instances : [];
      var apps = [];
      for (var i = 0; i < list.length; i++) {
        var inst = list[i];
        var uuid = inst && inst.instanceId ? String(inst.instanceId).trim().toLowerCase() : '';
        if (!isValidUuid(uuid) || uuid === SELF_APP_UUID) continue;
        var props = inst.properties || {};
        var name = (props.name && props.name.shortText && props.name.shortText.text) || 'App';
        var type = (props.type && props.type.shortText && props.type.shortText.text) || 'watchapp';
        apps.push({ uuid: uuid, name: String(name), type: String(type) });
      }
      apps.sort(function(a, b) {
        if (a.type !== b.type) return a.type === 'watchapp' ? -1 : 1;
        return a.name.toLowerCase().localeCompare(b.name.toLowerCase());
      });
      watchAppsState.status = 'active';
      watchAppsState.apps = apps;
      finish();
    },
    onError: function(err) {
      var code = err && err.code ? err.code : 'UNKNOWN';
      watchAppsState.status = code === 'PERMISSION_DENIED' ? 'denied' : 'unavailable';
      finish();
    }
  });
}

function invokeLaunchCustomApp(slotIndex) {
  var settings = loadSettings();
  var app = settings.customApps && settings.customApps[slotIndex];
  if (!app || !isValidUuid(app.uuid)) {
    enqueueWatchMessage({ CustomAppStatus: 'NO APP SET' });
    return;
  }
  if (typeof Pebble === 'undefined' || typeof Pebble.invokeAction !== 'function') {
    enqueueWatchMessage({ CustomAppStatus: 'NO PLUGINS' });
    return;
  }
  try {
    var p = Pebble.invokeAction({
      plugin: WATCH_STATE_PLUGIN,
      action: 'launch_app',
      args: { uuid: app.uuid }
    });
    if (p && typeof p.then === 'function') {
      p.then(function(res) {
        if (res && res.ok === false) {
          if (res.code === 'PERMISSION_DENIED') {
            permState.launchApps = 'denied';
            enqueueWatchMessage({ CustomAppStatus: 'ALLOW ON PHONE' });
          } else {
            enqueueWatchMessage({ CustomAppStatus: 'LAUNCH FAIL' });
          }
        } else {
          permState.launchApps = 'granted';
          enqueueWatchMessage({ CustomAppStatus: '' });
        }
      }, function() {
        enqueueWatchMessage({ CustomAppStatus: 'LAUNCH ERR' });
      });
    }
  } catch (_) {
    enqueueWatchMessage({ CustomAppStatus: 'LAUNCH ERR' });
  }
}

function getWatchPlatform() {
  if (typeof Pebble !== 'undefined' && typeof Pebble.getActiveWatchInfo === 'function') {
    try {
      var info = Pebble.getActiveWatchInfo();
      if (info && info.platform) return String(info.platform).toLowerCase();
    } catch (_) {}
  }
  return 'emery';
}

function getWatchCapabilities(platformOverride) {
  var platform = String(platformOverride || getWatchPlatform() || 'emery').toLowerCase();
  if (platform === 'flint') {
    return {
      platform: 'flint',
      model: 'Pebble 2 Duo',
      shape: 'rect',
      color: false,
      touch: false,
      speaker: true,
      rgbBacklight: false,
      compass: true
    };
  }
  if (platform === 'gabbro') {
    return {
      platform: 'gabbro',
      model: 'Pebble Round 2',
      shape: 'round',
      color: true,
      touch: true,
      speaker: false,
      rgbBacklight: false,
      compass: true
    };
  }
  return {
    platform: platform,
    model: platform === 'emery' ? 'Pebble Time 2' : 'Pebble Watch',
    shape: 'rect',
    color: true,
    touch: true,
    speaker: true,
    rgbBacklight: true,
    compass: true
  };
}

if (typeof Pebble !== 'undefined' && typeof Pebble.addEventListener === 'function') {
  Pebble.addEventListener('ready', function() {
    var settings = loadSettings();
    sendSettingsToWatch(settings);
    discoverFindMyPhonePlugin();
    subscribePhoneState();
    refreshPluginPermissions();
  });

  Pebble.addEventListener('appmessage', function(e) {
    var payload = e && e.payload ? e.payload : {};
    if (typeof payload.PhoneAction !== 'undefined') {
      var act = parseInt(payload.PhoneAction, 10);
      if (act === 2) {
        discoverFindMyPhonePlugin();
        subscribePhoneState();
        refreshPluginPermissions();
      } else if (act === 1) {
        invokePhoneRing(true);
      } else if (act === 0) {
        invokePhoneRing(false);
      }
    }
    if (typeof payload.LaunchCustomApp !== 'undefined') {
      var slot = parseInt(payload.LaunchCustomApp, 10);
      if (isFinite(slot) && slot >= 0 && slot < CUSTOM_APP_MAX) {
        invokeLaunchCustomApp(slot);
      }
    }
  });

  Pebble.addEventListener('configmessage', function(event) {
    var msg = event && event.data ? event.data : {};
    var type = msg.type || '';
    var watch = getWatchCapabilities();

    if (type === 'load') {
      event.respond({
        ok: true,
        settings: loadSettings(),
        status: buildStatusSnapshot(),
        watch: watch,
        installedApps: watchAppsState,
        systemShortcuts: SYSTEM_SHORTCUTS
      });
      return;
    }

    if (type === 'loadApps') {
      var replied = false;
      var timer = setTimeout(function() {
        if (!replied) {
          replied = true;
          event.respond({
            ok: true,
            installedApps: watchAppsState,
            systemShortcuts: SYSTEM_SHORTCUTS
          });
        }
      }, 2500);
      subscribeWatchApps(function() {
        clearTimeout(timer);
        if (!replied) {
          replied = true;
          event.respond({
            ok: true,
            installedApps: watchAppsState,
            systemShortcuts: SYSTEM_SHORTCUTS
          });
        }
      });
      return;
    }

    if (type === 'save') {
      var saved = saveSettings(msg.settings);
      sendSettingsToWatch(saved);
      event.respond({
        ok: true,
        settings: saved,
        status: buildStatusSnapshot(),
        watch: watch,
        installedApps: watchAppsState,
        systemShortcuts: SYSTEM_SHORTCUTS
      });
      return;
    }

    if (type === 'refresh') {
      discoverFindMyPhonePlugin();
      subscribePhoneState();
      refreshPluginPermissions();
      event.respond({
        ok: true,
        settings: loadSettings(),
        status: buildStatusSnapshot(),
        watch: watch,
        installedApps: watchAppsState,
        systemShortcuts: SYSTEM_SHORTCUTS
      });
      return;
    }

    if (type === 'reset') {
      var fresh = saveSettings(defaultSettings());
      sendSettingsToWatch(fresh);
      event.respond({
        ok: true,
        settings: fresh,
        status: buildStatusSnapshot(),
        watch: watch,
        installedApps: watchAppsState,
        systemShortcuts: SYSTEM_SHORTCUTS
      });
      return;
    }

    event.respond({ ok: false, error: 'Unknown config message type' });
  });
}

if (typeof module !== 'undefined' && module.exports) {
  module.exports = {
    TILE_COUNT: TILE_COUNT,
    CUSTOM_APP_MAX: CUSTOM_APP_MAX,
    CUSTOM_ICON_COUNT: CUSTOM_ICON_COUNT,
    TOTAL_TILE_COUNT: TOTAL_TILE_COUNT,
    SYSTEM_SHORTCUTS: SYSTEM_SHORTCUTS,
    defaultSettings: defaultSettings,
    sanitizeSettings: sanitizeSettings,
    settingsToWatchPayload: settingsToWatchPayload,
    quantizePebbleColor: quantizePebbleColor,
    getWatchCapabilities: getWatchCapabilities
  };
}
