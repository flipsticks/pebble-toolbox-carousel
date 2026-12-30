#include <pebble.h>

#include "stopwatch_model.h"
#include "timer_model.h"
#include "tally_model.h"
#include "pomodoro_model.h"
#include "dice_model.h"
#include "compass_logic.h"
#include "metronome_model.h"
#include "interval_model.h"
#include "tip_model.h"
#include "world_clock_model.h"
#include "logic.h"
#include "settings.h"
#include "motion.h"
#include "utility_ui.h"

#include <inttypes.h>
#include <stddef.h>
#include <string.h>

typedef enum {
  TILE_TIMER = 0,
  TILE_FLASHLIGHT = 1,
  TILE_STOPWATCH = 2,
  TILE_TALLY = 3,
  TILE_POMODORO = 4,
  TILE_DICE = 5,
  TILE_COMPASS = 6,
  TILE_PHONE = 7,
  TILE_METRONOME = 8,
  TILE_INTERVAL = 9,
  TILE_TIP = 10,
  TILE_WORLD_CLOCK = 11,
  TILE_COUNT = 12,
  TILE_CUSTOM_0 = 12,
  TILE_CUSTOM_1 = 13,
  TILE_CUSTOM_2 = 14,
  TILE_CUSTOM_3 = 15,
  TILE_CUSTOM_4 = 16,
  TILE_CUSTOM_5 = 17,
  TILE_CUSTOM_6 = 18,
  TILE_CUSTOM_7 = 19,
  TILE_TOTAL_COUNT = 20,
} TileId;
typedef enum {
  SCREEN_PREVIEW = 0,
  SCREEN_TIMER_MENU,
  SCREEN_TIMER_CUSTOM_MIN,
  SCREEN_TIMER_CUSTOM_SEC,
  SCREEN_TIMER_LIVE,
  SCREEN_TIMER_DONE,
  SCREEN_FLASHLIGHT,
  SCREEN_STOPWATCH,
  SCREEN_STOPWATCH_REVIEW,
  SCREEN_STOPWATCH_SUMMARY,
  SCREEN_TALLY,
  SCREEN_POMODORO,
  SCREEN_DICE,
  SCREEN_COMPASS,
  SCREEN_PHONE,
  SCREEN_METRONOME,
  SCREEN_INTERVAL,
  SCREEN_TIP,
  SCREEN_WORLD_CLOCK,
} ScreenId;

#define MOTION_FRAME_MS 33
typedef enum {
  MOTION_NONE,
  MOTION_SLIDE,
  MOTION_POGO,
  MOTION_PUNCH,
  MOTION_LINGER_TUG,
  MOTION_LINGER_SNAP,
  MOTION_CUSTOM_LAUNCH,
  MOTION_RETURN_CAROUSEL,
  MOTION_EXIT,
} MotionKind;

typedef struct {
  ScreenId screen;
  TileId tile;
  bool flashlight_on;
  uint8_t lantern_color;
} ScreenLayerData;

// Precomputed unit-circle tables (scaled by 1000) eliminate runtime trig in draw hot loops.
static const int16_t s_circle_cos[32] = {
  1000, 981, 924, 831, 707, 556, 383, 195, 0, -195, -383, -556, -707, -831, -924, -981,
  -1000, -981, -924, -831, -707, -556, -383, -195, 0, 195, 383, 556, 707, 831, 924, 981
};
static const int16_t s_circle_sin[32] = {
  0, 195, 383, 556, 707, 831, 924, 981, 1000, 981, 924, 831, 707, 556, 383, 195,
  0, -195, -383, -556, -707, -831, -924, -981, -1000, -981, -924, -831, -707, -556, -383, -195
};
static const int16_t s_bezel_sin[12] = {0, 500, 866, 1000, 866, 500, 0, -500, -866, -1000, -866, -500};
static const int16_t s_bezel_cos[12] = {1000, 866, 500, 0, -500, -866, -1000, -866, -500, 0, 500, 866};

static Window *s_window;
static Layer *s_canvas;
static Layer *s_previous_canvas;
static Layer *s_previous_clip;
static GPath *s_splash_ring;
static GPath *s_splash_body;
static GPath *s_tri_path;
static GPath *s_d4_path;
static GPath *s_d10_path;
static GPath *s_d20_path;
static GPoint s_ring_points[32];
static GPoint s_body_points[6];
static GPoint s_tri_points[3];
#if defined(PBL_DISPLAY_WIDTH) && PBL_DISPLAY_WIDTH <= 144
#define IS_COMPACT 1
#else
#define IS_COMPACT 0
#endif

#if IS_COMPACT
static const GPoint s_d4_points[3] = {{0, -38}, {42, 34}, {-42, 34}};
static const GPoint s_d10_points[6] = {{0, -40}, {38, -9}, {30, 16}, {0, 40}, {-30, 16}, {-38, -9}};
static const GPoint s_d20_points[6] = {{0, -40}, {35, -20}, {35, 20}, {0, 40}, {-35, 20}, {-35, -20}};
#else
static const GPoint s_d4_points[3] = {{0, -58}, {62, 52}, {-62, 52}};
static const GPoint s_d10_points[6] = {{0, -62}, {56, -14}, {44, 24}, {0, 62}, {-44, 24}, {-56, -14}};
static const GPoint s_d20_points[6] = {{0, -60}, {52, -30}, {52, 30}, {0, 60}, {-52, 30}, {-52, -30}};
#endif
static GFont s_font_14_bold;
#if IS_COMPACT
static GFont s_font_24_bold;
#else
static GFont s_font_28_bold;
#endif
static TimerModel s_timer;
static StopwatchModel s_stopwatch;
static TallyModel s_tally;
static PomodoroModel s_pomo;
static DiceModel s_dice;
static MetronomeModel s_metro;
static IntervalModel s_interval;
static TipModel s_tip;
static WorldClockModel s_wc;
static FlipSettings s_settings;
static FlipCustomApps s_custom_apps;
static char s_custom_status[24];
static int64_t s_custom_status_until_ms;
static bool s_custom_perm_needed;
static bool s_custom_launching;
static ScreenId s_screen = SCREEN_PREVIEW;
static TileId s_tile = TILE_TIMER;
static ButtonId s_forward_button = BUTTON_ID_DOWN;
static AppTimer *s_dwell_timer;
static AppTimer *s_refresh_timer;
static AppTimer *s_motion_timer;
static AppTimer *s_feedback_timer;
static AppTimer *s_alert_timer;
static AppTimer *s_metro_timer;
static AppTimer *s_rail_timer;
static AppTimer *s_entry_timer;

enum {
  DIRTY_TALLY    = 1u << 0,
  DIRTY_METRO    = 1u << 1,
  DIRTY_TIP      = 1u << 2,
  DIRTY_WC       = 1u << 3,
  DIRTY_LANTERN  = 1u << 4,
};
static uint16_t s_persist_dirty;
static int64_t s_metro_next_beat_ms;
static int64_t s_entry_started;
static uint16_t s_entry_duration;
static TileId s_entry_tile;
static bool s_entry_active;

static uint16_t s_dwell_generation;
static bool s_dwell_suppressed;
static int8_t s_motion_direction;
static MotionKind s_motion_kind;
static uint16_t s_motion_elapsed;
static uint16_t s_motion_duration;
static int64_t s_motion_started;
static TileId s_motion_old_tile;
static bool s_motion_has_previous;
static bool s_launch_reveal;
static bool s_linger_snapping;
static bool s_exiting;
static bool s_exit_persisted;
static bool s_flashlight_on;
static bool s_flashlight_light_active;
static bool s_in_focus = true;
static uint8_t s_menu_row;
static uint8_t s_custom_minutes;
static uint8_t s_custom_seconds;
static uint8_t s_lap_scroll;
static ScreenId s_review_return = SCREEN_STOPWATCH;
static ScreenId s_timer_return = SCREEN_TIMER_MENU;
static TileId s_timer_return_tile = TILE_TIMER;
static int32_t s_last_timer_sec = -1;
static int32_t s_last_pomo_sec = -1;
static int32_t s_last_interval_sec = -1;
static int32_t s_last_wc_min = -1;
static int64_t s_stopwatch_best_lap;
static uint8_t s_stopwatch_best_count;
static uint8_t s_rail_held_mask;
static int64_t s_rail_release_ms[3];
static bool s_direction_pressed_here[NUM_BUTTONS];
static uint8_t s_lantern_color;
static const uint32_t s_lantern_colors[] = {0xFFFFFF, 0xFFFFAA, 0xFF0000};
typedef enum { FEEDBACK_NONE, FEEDBACK_MENU, FEEDBACK_FIELD, FEEDBACK_FIELD_SWITCH,
               FEEDBACK_LAP, FEEDBACK_REVIEW, FEEDBACK_LANTERN, FEEDBACK_DICE, FEEDBACK_WC } Feedback;
static Feedback s_feedback;
static int16_t s_feedback_y;
static int8_t s_feedback_direction;
static uint8_t s_wc_prev_sel;
static uint8_t s_lantern_old_color;
static uint8_t s_dice_anim_v1;
static uint8_t s_dice_anim_v2;
static CompassHeadingData s_compass_data;
static bool s_compass_subscribed;
static bool s_compass_locked;
static int32_t s_compass_lock_cw_trig;
static int64_t s_feedback_started;
static uint16_t s_feedback_duration;
static uint16_t s_feedback_elapsed;
static int64_t s_error_until_ms;
static char s_error_text[52];
static const uint32_t s_pulse_vibe_segments[] = {300, 200, 300, 200, 300};
static const uint32_t s_triple_vibe_segments[] = {180, 100, 180, 100, 180};
static const uint32_t s_metro_vibe_strong[] = {65};
static const uint32_t s_metro_vibe_soft[] = {35};

static int8_t s_phone_battery = -1;
static uint8_t s_phone_charging;
static uint8_t s_phone_can_ring;
static uint8_t s_phone_ringing;
static bool s_bt_connected;
static char s_phone_status[24] = "WAITING";
static bool s_dice_accel_subscribed;
#ifdef PBL_TOUCH
static bool s_touch_subscribed;
static bool s_touch_active;
static int16_t s_touch_x0;
static int16_t s_touch_y0;
static int8_t s_touch_rail_slot = -1;
#endif

static void enter_screen_direction(ScreenId screen, int8_t direction);
static void enter_screen(ScreenId screen);
static void start_preview_dwell(void);
static void schedule_refresh(void);
static void cancel_motion(void);
static void complete_motion(void);
static void start_preview_motion(MotionKind kind, uint16_t duration);
static void start_launch_motion(void);
static void enter_custom_editor(void);
static void feedback_start(Feedback feedback, uint16_t duration, int8_t direction);
static void complete_exit(void);
static void motion_tick(void *context);
static void metronome_stop(void);
static void metronome_start(void);
static void touch_sync(void);
static bool send_watch_request(uint32_t key, int32_t value);
static void update_app_glance(void);
static void stop_active_services(void);
static void flush_dirty_persist(void);
static void back_click(ClickRecognizerRef recognizer, void *context);
static bool screen_has_rail(void);
static void rail_anim_tick(void *context);
static void stop_entry_anim(void);
static void start_entry_anim(TileId tile, int64_t delay_ms);
static uint16_t entry_anim_progress(TileId tile);
static void entry_anim_tick(void *context);

static void draw_text(GContext *ctx, const char *text, GFont font, GRect frame,
                      GTextAlignment alignment, GColor color) {
  graphics_context_set_text_color(ctx, color);
  graphics_draw_text(ctx, text, font, frame, GTextOverflowModeTrailingEllipsis, alignment, NULL);
}

static void stop_app_timer(AppTimer **timer) {
  if (*timer) {
    app_timer_cancel(*timer);
    *timer = NULL;
  }
}

static ScreenLayerData *screen_layer_data(Layer *layer) {
  return (ScreenLayerData *)layer_get_data(layer);
}

static const char *tile_name(TileId tile) {
  if (tile >= TILE_COUNT && tile < TILE_TOTAL_COUNT) {
    uint8_t idx = (uint8_t)(tile - TILE_COUNT);
    if (idx < s_custom_apps.count && s_custom_apps.apps[idx].label[0]) {
      return s_custom_apps.apps[idx].label;
    }
    return "APP";
  }
  switch (tile) {
    case TILE_TIMER: return "TIMER";
    case TILE_FLASHLIGHT: return "FLASHLIGHT";
    case TILE_STOPWATCH: return "STOPWATCH";
    case TILE_TALLY: return "TALLY";
    case TILE_POMODORO: return "POMODORO";
    case TILE_DICE: return "DICE";
    case TILE_COMPASS: return "COMPASS";
    case TILE_PHONE: return "FIND PHONE";
    case TILE_METRONOME: return "METRONOME";
    case TILE_INTERVAL: return "INTERVAL";
    case TILE_TIP: return "TIP SPLIT";
    case TILE_WORLD_CLOCK: return "WORLD CLOCK";
    default: return "TIMER";
  }
}

static bool tile_enabled(TileId tile) {
  if (tile >= TILE_TOTAL_COUNT) return false;
  if (tile >= TILE_COUNT && (uint8_t)(tile - TILE_COUNT) >= s_custom_apps.count) return false;
  return (s_settings.enabled_mask & (1u << (uint8_t)tile)) != 0;
}

static TileId first_enabled_tile(void) {
  for (uint8_t i = 0; i < TILE_TOTAL_COUNT; ++i) {
    TileId tile = (TileId)s_settings.tile_order[i];
    if (tile_enabled(tile)) return tile;
  }
  return TILE_TIMER;
}

static TileId last_enabled_tile(void) {
  for (int i = TILE_TOTAL_COUNT - 1; i >= 0; --i) {
    TileId tile = (TileId)s_settings.tile_order[i];
    if (tile_enabled(tile)) return tile;
  }
  return TILE_TIMER;
}

static TileId adjacent_enabled_tile(TileId current, int direction) {
  int current_position = 0;
  for (uint8_t i = 0; i < TILE_TOTAL_COUNT; ++i) {
    if (s_settings.tile_order[i] == (uint8_t)current) current_position = i;
  }
  for (uint8_t step = 1; step <= TILE_TOTAL_COUNT; ++step) {
    int position = (current_position + direction * step + TILE_TOTAL_COUNT * 2) % TILE_TOTAL_COUNT;
    TileId candidate = (TileId)s_settings.tile_order[position];
    if (tile_enabled(candidate)) return candidate;
  }
  return current;
}

static void apply_timer_vibration(void) {
  switch ((FlipVibration)s_settings.vibration) {
    case FLIP_VIBE_NONE: break;
    case FLIP_VIBE_LONG: vibes_long_pulse(); break;
    case FLIP_VIBE_DOUBLE: vibes_double_pulse(); break;
    case FLIP_VIBE_TRIPLE: vibes_enqueue_custom_pattern((VibePattern) {
      .durations = s_triple_vibe_segments,
      .num_segments = ARRAY_LENGTH(s_triple_vibe_segments),
    }); break;
    case FLIP_VIBE_SYSTEM:
    default:
      // Pebble does not expose the companion app's alarm pattern. Pulse is the fallback.
      vibes_enqueue_custom_pattern((VibePattern) {
        .durations = s_pulse_vibe_segments,
        .num_segments = ARRAY_LENGTH(s_pulse_vibe_segments),
      });
      break;
  }
}

static void speaker_play_timer_chime(void) {
#ifdef PBL_SPEAKER
  if (!s_settings.speaker_chime) return;
  static const SpeakerNote chime[] = {
      {72, SpeakerWaveformTriangle, 100, 0, 0},
      {76, SpeakerWaveformTriangle, 100, 0, 0},
      {79, SpeakerWaveformTriangle, 100, 0, 0},
      {84, SpeakerWaveformSine, 220, 0, 0},
  };
  speaker_play_notes(chime, ARRAY_LENGTH(chime), s_settings.speaker_volume);
#endif
}

static void speaker_play_interval_cue(bool to_work) {
#ifdef PBL_SPEAKER
  if (!s_settings.speaker_chime) return;
  static const SpeakerNote work_notes[] = {
      {72, SpeakerWaveformTriangle, 80, 0, 0},
      {79, SpeakerWaveformSine, 150, 0, 0},
  };
  static const SpeakerNote rest_notes[] = {
      {76, SpeakerWaveformTriangle, 90, 0, 0},
      {67, SpeakerWaveformSine, 160, 0, 0},
  };
  if (to_work) speaker_play_notes(work_notes, ARRAY_LENGTH(work_notes), s_settings.speaker_volume);
  else speaker_play_notes(rest_notes, ARRAY_LENGTH(rest_notes), s_settings.speaker_volume);
#else
  (void)to_work;
#endif
}

static void speaker_play_dice_fanfare(bool crit) {
#ifdef PBL_SPEAKER
  if (!s_settings.speaker_chime) return;
  static const SpeakerNote crit_notes[] = {
      {79, SpeakerWaveformTriangle, 80, 0, 0},
      {83, SpeakerWaveformTriangle, 80, 0, 0},
      {86, SpeakerWaveformSine, 180, 0, 0},
  };
  static const SpeakerNote fumble_notes[] = {
      {63, SpeakerWaveformSawtooth, 130, 0, 0},
      {60, SpeakerWaveformSawtooth, 220, 0, 0},
  };
  if (crit) speaker_play_notes(crit_notes, ARRAY_LENGTH(crit_notes), s_settings.speaker_volume);
  else speaker_play_notes(fumble_notes, ARRAY_LENGTH(fumble_notes), s_settings.speaker_volume);
#else
  (void)crit;
#endif
}

static void alert_tick(void *context) {
  s_alert_timer = NULL;
  bool timer_alert = (s_screen == SCREEN_TIMER_DONE && s_timer.state == TIMER_EXPIRED);
  bool pomo_alert = (s_screen == SCREEN_POMODORO &&
                     (s_pomo.state == POMO_WORK_DONE || s_pomo.state == POMO_BREAK_DONE));
  bool interval_alert = (s_screen == SCREEN_INTERVAL && s_interval.state == INTERVAL_COMPLETE);
  if (!timer_alert && !pomo_alert && !interval_alert) return;
  if (s_settings.vibration != FLIP_VIBE_NONE) apply_timer_vibration();
  speaker_play_timer_chime();
  if (s_settings.vibration != FLIP_VIBE_NONE || s_settings.speaker_chime) {
    s_alert_timer = app_timer_register(2300, alert_tick, NULL);
  }
}

static void start_timer_alert(void) {
  stop_app_timer(&s_alert_timer);
  alert_tick(NULL);
}

static void stop_timer_alert(void) {
  stop_app_timer(&s_alert_timer);
  vibes_cancel();
#ifdef PBL_SPEAKER
  speaker_stop();
#endif
}

static void dice_roll_start(int8_t direction);

static void dice_tap_handler(AccelAxisType axis, int32_t direction) {
  (void)axis;
  if (s_exiting || !s_in_focus || s_screen != SCREEN_DICE || s_feedback == FEEDBACK_DICE) return;
  dice_roll_start(direction >= 0 ? 1 : -1);
}

static void dice_accel_enable(void) {
  if (!s_dice_accel_subscribed && s_in_focus) {
    accel_tap_service_subscribe(dice_tap_handler);
    s_dice_accel_subscribed = true;
  }
}

static void dice_accel_disable(void) {
  if (s_dice_accel_subscribed) {
    accel_tap_service_unsubscribe();
    s_dice_accel_subscribed = false;
  }
}

static GColor splash_bg_color(void) {
#if defined(PBL_COLOR)
  return GColorFromHEX(s_settings.splash_color);
#else
  return flip_settings_splash_uses_white(&s_settings) ? GColorBlack : GColorWhite;
#endif
}

static void metronome_beat_tick(void *context) {
  s_metro_timer = NULL;
  if (!s_metro.running || !s_in_focus || s_exiting || s_screen != SCREEN_METRONOME) {
    s_metro.running = 0;
    return;
  }
  bool downbeat = (s_metro.beat == 0);
#ifdef PBL_SPEAKER
  if (s_metro.mode != METRO_AUDIO_VIBE) {
    speaker_play_tone(downbeat ? 880 : 660, 22, s_settings.speaker_volume, SpeakerWaveformTriangle);
  }
  bool do_vibe = (s_metro.mode != METRO_AUDIO_SPEAKER);
#else
  bool do_vibe = true;
#endif
  if (do_vibe) {
    vibes_enqueue_custom_pattern((VibePattern){
        .durations = downbeat ? s_metro_vibe_strong : s_metro_vibe_soft,
        .num_segments = 1,
    });
  }
  if (s_canvas) layer_mark_dirty(s_canvas);
  metronome_model_step_beat(&s_metro);
  uint32_t interval = metronome_model_interval_ms(s_metro.bpm);
  int64_t now_ms = stopwatch_now_ms();
  s_metro_next_beat_ms += (int64_t)interval;
  if (s_metro_next_beat_ms <= now_ms) s_metro_next_beat_ms = now_ms + (int64_t)interval;
  s_metro_timer = app_timer_register((uint32_t)(s_metro_next_beat_ms - now_ms), metronome_beat_tick, NULL);
}

static void metronome_start(void) {
  stop_app_timer(&s_metro_timer);
  s_metro.running = 1;
  s_metro.beat = 0;
  s_metro_next_beat_ms = stopwatch_now_ms();
  metronome_beat_tick(NULL);
}

static void metronome_stop(void) {
  stop_app_timer(&s_metro_timer);
  s_metro.running = 0;
#ifdef PBL_SPEAKER
  speaker_stop();
#endif
}

static bool send_watch_request(uint32_t key, int32_t value) {
  DictionaryIterator *iter = NULL;
  if (app_message_outbox_begin(&iter) == APP_MSG_OK && iter) {
    dict_write_int32(iter, key, value);
    return app_message_outbox_send() == APP_MSG_OK;
  }
  return false;
}

#if !defined(PBL_PLATFORM_APLITE)
typedef struct {
  char subtitle[64];
  time_t expiration;
} FlipGlanceCtx;

static void glance_reload_callback(AppGlanceReloadSession *session, size_t limit, void *context) {
  if (limit < 1 || !context) return;
  const FlipGlanceCtx *g = (const FlipGlanceCtx *)context;
  if (!g->subtitle[0]) return;
  AppGlanceSlice slice = {
      .layout = {
          .icon = APP_GLANCE_SLICE_DEFAULT_ICON,
          .subtitle_template_string = g->subtitle,
      },
      .expiration_time = g->expiration,
  };
  app_glance_add_slice(session, slice);
}
#endif

static void update_app_glance(void) {
#if !defined(PBL_PLATFORM_APLITE)
  FlipGlanceCtx ctx;
  memset(&ctx, 0, sizeof(ctx));
  time_t now = time(NULL);
  timer_model_reconcile(&s_timer, now);
  pomodoro_model_reconcile(&s_pomo, now);
  if (s_timer.state == TIMER_RUNNING && s_timer.end_epoch > (int64_t)now) {
    snprintf(ctx.subtitle, sizeof(ctx.subtitle), "Timer: {time_until(%ld)|format('%%aS')}",
             (long)s_timer.end_epoch);
    ctx.expiration = (time_t)s_timer.end_epoch;
  } else if ((s_pomo.state == POMO_WORK_RUNNING || s_pomo.state == POMO_BREAK_RUNNING) &&
             s_pomo.end_epoch > (int64_t)now) {
    const char *phase = s_pomo.state == POMO_WORK_RUNNING ? "Focus" : "Break";
    snprintf(ctx.subtitle, sizeof(ctx.subtitle), "%s R%u/%u: {time_until(%ld)|format('%%aS')}",
             phase, (unsigned)s_pomo.round, (unsigned)(s_pomo.total_rounds ? s_pomo.total_rounds : 4),
             (long)s_pomo.end_epoch);
    ctx.expiration = (time_t)s_pomo.end_epoch;
  } else if (interval_model_is_running(&s_interval) && s_interval.end_epoch > (int64_t)now) {
    const char *phase = interval_model_is_rest(&s_interval) ? "Rest" : "Work";
    snprintf(ctx.subtitle, sizeof(ctx.subtitle), "%s R%u/%u: {time_until(%ld)|format('%%aS')}",
             phase, (unsigned)s_interval.round, (unsigned)s_interval.total_rounds,
             (long)s_interval.end_epoch);
    ctx.expiration = (time_t)s_interval.end_epoch;
  } else if (s_stopwatch.running) {
    snprintf(ctx.subtitle, sizeof(ctx.subtitle), "Stopwatch running");
    ctx.expiration = APP_GLANCE_SLICE_NO_EXPIRATION;
  } else if (s_stopwatch.lap_count > 0) {
    snprintf(ctx.subtitle, sizeof(ctx.subtitle), "Stopwatch: %u %s",
             (unsigned)s_stopwatch.lap_count, s_stopwatch.lap_count == 1 ? "lap" : "laps");
    ctx.expiration = APP_GLANCE_SLICE_NO_EXPIRATION;
  }
  if (ctx.subtitle[0]) app_glance_reload(glance_reload_callback, &ctx);
  else app_glance_reload(NULL, NULL);
#endif
}

static void compass_handler(CompassHeadingData heading) {
  s_compass_data = heading;
  if (s_screen == SCREEN_COMPASS && s_canvas) layer_mark_dirty(s_canvas);
}

static void bt_connection_handler(bool connected) {
  s_bt_connected = connected;
  if (s_screen == SCREEN_PHONE && s_canvas) layer_mark_dirty(s_canvas);
}

static void compass_enable(void) {
#ifdef PBL_COMPASS
  if (!s_compass_subscribed && s_in_focus) {
    s_compass_data.compass_status = CompassStatusDataInvalid;
    // Subscribe BEFORE setting filter (PebbleOS zeroes config in subscribe()) and avoid peek()
    // because peek() clears compass_cb and starts an 11-second auto-unsubscribe timeout.
    compass_service_subscribe(compass_handler);
    compass_service_set_heading_filter(0);
    s_compass_subscribed = true;
  }
#else
  s_compass_data.compass_status = CompassStatusUnavailable;
#endif
}

static void compass_disable(void) {
#ifdef PBL_COMPASS
  if (s_compass_subscribed) {
    compass_service_unsubscribe();
    s_compass_subscribed = false;
  }
#endif
}

static void flashlight_release(void) {
  if (!s_flashlight_light_active) return;
  s_flashlight_light_active = false;
  light_enable(false);
#ifdef _PBL_API_EXISTS_light_set_system_color
  light_set_system_color();
#endif
}

static void flashlight_apply(void) {
#ifdef _PBL_API_EXISTS_light_set_color_rgb888
  light_set_color_rgb888(s_lantern_colors[s_lantern_color]);
#elif defined(_PBL_API_EXISTS_light_set_color)
  light_set_color(GColorFromHEX(s_lantern_colors[s_lantern_color]));
#endif
  light_enable(true);
  s_flashlight_light_active = true;
}

static void flush_dirty_persist(void) {
  if (!s_persist_dirty) return;
  if (s_persist_dirty & DIRTY_TALLY) tally_model_save(&s_tally);
  if (s_persist_dirty & DIRTY_METRO) metronome_model_save(&s_metro);
  if (s_persist_dirty & DIRTY_TIP) tip_model_save(&s_tip);
  if (s_persist_dirty & DIRTY_WC) world_clock_model_save(&s_wc);
  if (s_persist_dirty & DIRTY_LANTERN) persist_write_int(400, s_lantern_color);
  s_persist_dirty = 0;
}

static void persist_all(void) {
  // Active mutators already persist Timer/Stopwatch/Pomodoro/Interval/Dice/Settings immediately.
  // Flush only deferred dirty models here so idle exits cause zero unnecessary flash writes.
  flush_dirty_persist();
}

static void stop_active_services(void) {
  stop_app_timer(&s_dwell_timer);
  ++s_dwell_generation;
  stop_app_timer(&s_refresh_timer);
  stop_app_timer(&s_feedback_timer);
  stop_app_timer(&s_rail_timer);
  stop_entry_anim();
  s_rail_held_mask = 0;
  s_rail_release_ms[0] = s_rail_release_ms[1] = s_rail_release_ms[2] = 0;
  s_feedback = FEEDBACK_NONE;
  s_feedback_y = 0;
  stop_timer_alert();
  metronome_stop();
  flashlight_release();
  compass_disable();
  dice_accel_disable();
  if (s_phone_ringing) {
    s_phone_ringing = 0;
    send_watch_request(MESSAGE_KEY_PhoneAction, 0);
  }
}

static void complete_exit(void) {
  stop_app_timer(&s_motion_timer);
  s_exiting = false;
  s_motion_kind = MOTION_NONE;
  if (!s_exit_persisted) {
    persist_all();
    update_app_glance();
    s_exit_persisted = true;
  }
  exit_reason_set(APP_EXIT_ACTION_PERFORMED_SUCCESSFULLY);
  window_stack_pop_all(false);
}

static void exit_to_watchface(void) {
  if (s_exiting) return;
  cancel_motion();
  stop_active_services();
  s_flashlight_on = false;
  persist_all();
  update_app_glance();
  s_exit_persisted = true;
  s_exiting = true;
  touch_sync();
  s_motion_kind = MOTION_EXIT;
  s_motion_duration = 165;
  s_motion_elapsed = 0;
  s_motion_started = stopwatch_now_ms();
  // The OS owns the watchface. Slide over Ink, then hand control back immediately.
  window_set_background_color(s_window, splash_bg_color());
  s_motion_timer = app_timer_register(1, motion_tick, NULL);
}

static ButtonId determine_forward_button(void) {
  if (launch_reason() == APP_LAUNCH_QUICK_LAUNCH) {
#ifdef _PBL_API_EXISTS_launch_button
    ButtonId button = launch_button();
    if (button == BUTTON_ID_UP || button == BUTTON_ID_DOWN) {
      APP_LOG(APP_LOG_LEVEL_INFO, "Quick Launch direction button=%d", button);
      return (ButtonId)flip_determine_forward_button(
          launch_reason(), APP_LAUNCH_QUICK_LAUNCH, true, button, BUTTON_ID_UP, BUTTON_ID_DOWN);
    }
    APP_LOG(APP_LOG_LEVEL_INFO, "Quick Launch unsupported button=%d; Down forward", button);
#else
    APP_LOG(APP_LOG_LEVEL_WARNING, "launch_button unavailable; Down forward fallback");
#endif
  }
  return (ButtonId)flip_determine_forward_button(
      launch_reason(), APP_LAUNCH_QUICK_LAUNCH, false, BUTTON_ID_BACK, BUTTON_ID_UP,
      BUTTON_ID_DOWN);
}

static void show_error(const char *message) {
  snprintf(s_error_text, sizeof(s_error_text), "%s", message);
  s_error_until_ms = stopwatch_now_ms() + 1800;
  vibes_double_pulse();
  layer_mark_dirty(s_canvas);
  schedule_refresh();
}

typedef struct {
  GContext *ctx;
  GPoint c;
  int16_t sx;
  int16_t sy;
} SplashCtx;

static GPoint sp_pt(const SplashCtx *s, int16_t x, int16_t y) {
  return GPoint(s->c.x + (int16_t)((int32_t)x * s->sx / 1000),
                s->c.y + (int16_t)((int32_t)y * s->sy / 1000));
}

static __attribute__((noinline)) void sp_line(const SplashCtx *s, int16_t x1, int16_t y1,
                                              int16_t x2, int16_t y2) {
  graphics_draw_line(s->ctx, sp_pt(s, x1, y1), sp_pt(s, x2, y2));
}

static __attribute__((noinline)) void sp_rect(const SplashCtx *s, int16_t x, int16_t y,
                                              int16_t w, int16_t h) {
  GPoint o = sp_pt(s, x, y);
  graphics_fill_rect(s->ctx, GRect(o.x, o.y, (int16_t)((int32_t)w * s->sx / 1000),
                                   (int16_t)((int32_t)h * s->sy / 1000)), 0, GCornerNone);
}

static __attribute__((noinline)) void sp_fcirc(const SplashCtx *s, int16_t x, int16_t y, int16_t r) {
  int16_t sr = (int16_t)((int32_t)r * s->sx / 1000);
  if (sr < 1) sr = 1;
  graphics_fill_circle(s->ctx, sp_pt(s, x, y), (uint16_t)sr);
}

static __attribute__((noinline)) void sp_dcirc(const SplashCtx *s, int16_t x, int16_t y, int16_t r) {
  int16_t sr = (int16_t)((int32_t)r * s->sx / 1000);
  if (sr < 1) sr = 1;
  graphics_draw_circle(s->ctx, sp_pt(s, x, y), (uint16_t)sr);
}

static __attribute__((noinline)) void sp_tri(const SplashCtx *s, int16_t x0, int16_t y0,
                                             int16_t x1, int16_t y1, int16_t x2, int16_t y2) {
  s_tri_points[0] = sp_pt(s, x0, y0);
  s_tri_points[1] = sp_pt(s, x1, y1);
  s_tri_points[2] = sp_pt(s, x2, y2);
  if (s_tri_path) {
    gpath_move_to(s_tri_path, GPointZero);
    gpath_draw_filled(s->ctx, s_tri_path);
  }
}

static __attribute__((noinline)) void sp_poly(const SplashCtx *s, const int8_t *pts,
                                              uint8_t n, bool closed) {
  uint8_t segs = closed ? n : (uint8_t)(n - 1);
  for (uint8_t i = 0; i < segs; ++i) {
    uint8_t j = (uint8_t)((i + 1) % n);
    sp_line(s, pts[i * 2], pts[i * 2 + 1], pts[j * 2], pts[j * 2 + 1]);
  }
}

static __attribute__((noinline)) void sp_ring(const SplashCtx *s, int16_t rx, int16_t ry,
                                              int16_t y_off) {
  for (unsigned i = 0; i < ARRAY_LENGTH(s_ring_points); ++i) {
    s_ring_points[i] = sp_pt(s, (int16_t)(rx * s_circle_cos[i] / 1000),
                             (int16_t)(y_off + ry * s_circle_sin[i] / 1000));
  }
  if (s_splash_ring) gpath_draw_outline(s->ctx, s_splash_ring);
}

static void stop_entry_anim(void) {
  stop_app_timer(&s_entry_timer);
  s_entry_active = false;
}

static void start_entry_anim(TileId tile, int64_t delay_ms) {
  stop_app_timer(&s_entry_timer);
  s_entry_tile = tile;
  s_entry_duration = flip_tile_entry_duration((uint8_t)tile);
  s_entry_started = stopwatch_now_ms() + delay_ms;
  s_entry_active = true;
}

static uint16_t entry_anim_progress(TileId tile) {
  if (!s_entry_active || tile != s_entry_tile || s_entry_duration == 0) return 1000;
  int64_t elapsed = stopwatch_now_ms() - s_entry_started;
  if (elapsed <= 0) return 0;
  if (elapsed >= s_entry_duration) return 1000;
  return (uint16_t)((uint32_t)elapsed * 1000u / s_entry_duration);
}

static void entry_anim_tick(void *context) {
  s_entry_timer = NULL;
  if (!s_entry_active || !s_in_focus || s_exiting || s_screen != SCREEN_PREVIEW) {
    s_entry_active = false;
    return;
  }
  int64_t elapsed = stopwatch_now_ms() - s_entry_started;
  if (elapsed >= s_entry_duration) {
    s_entry_active = false;
    if (s_canvas) layer_mark_dirty(s_canvas);
    return;
  }
  if (s_canvas) layer_mark_dirty(s_canvas);
  uint32_t rem = elapsed < 0 ? MOTION_FRAME_MS : (uint32_t)(s_entry_duration - elapsed);
  s_entry_timer = app_timer_register(rem < MOTION_FRAME_MS ? rem : MOTION_FRAME_MS,
                                     entry_anim_tick, NULL);
}

static uint16_t anim_sub(uint16_t t, uint16_t start, uint16_t span) {
  if (t <= start) return 0;
  if (t >= start + span) return 1000;
  return (uint16_t)((uint32_t)(t - start) * 1000u / span);
}

static int16_t damped_wave(uint16_t t, int16_t amp_mrad, uint16_t half_waves) {
  if (t >= 990) return 0;
  int32_t inv = 1000 - t;
  int32_t env = inv * inv / 1000;
  int32_t ang = (int32_t)t * (int32_t)half_waves * (TRIG_MAX_ANGLE / 2) / 1000;
  int32_t c = cos_lookup(ang);
  return (int16_t)((int32_t)(-amp_mrad) * env / 1000 * c / TRIG_MAX_RATIO);
}

static __attribute__((noinline)) void draw_splash_icon(GContext *ctx, TileId tile, GPoint center,
                                                       int16_t sx, int16_t sy, GColor ink,
                                                       uint16_t anim_t) {
  SplashCtx s = {ctx, center, sx, sy};
  graphics_context_set_antialiased(ctx, false);
  graphics_context_set_stroke_color(ctx, ink);
  graphics_context_set_fill_color(ctx, ink);
  graphics_context_set_stroke_width(ctx, IS_COMPACT ? 4 : 5);
  if (tile == TILE_FLASHLIGHT) {
    static const int8_t body[12] = {-23,-24, 23,-24, 14,-6, 11,30, -11,30, -14,-6};
    for (unsigned i = 0; i < 6; ++i)
      s_body_points[i] = sp_pt(&s, body[i * 2], body[i * 2 + 1]);
    if (s_splash_body) gpath_draw_filled(ctx, s_splash_body);
    graphics_context_set_fill_color(ctx, splash_bg_color());
    sp_rect(&s, -4, 1, 8, 12);
    graphics_context_set_stroke_width(ctx, IS_COMPACT ? 3 : 4);
    int16_t rc = anim_t >= 990 ? 1000 : flip_ease_out_back(anim_sub(anim_t, 0, 550));
    int16_t rs = anim_t >= 990 ? 1000 : flip_ease_out_back(anim_sub(anim_t, 140, 600));
    sp_line(&s, 0, -39, 0, (int16_t)(-39 - 10 * rc / 1000));
    if (anim_t > 80) {
      int16_t sd = (int16_t)(7 * rs / 1000);
      sp_line(&s, -29, -36, (int16_t)(-29 - sd), (int16_t)(-36 - sd));
      sp_line(&s,  29, -36, (int16_t)( 29 + sd), (int16_t)(-36 - sd));
    }
  } else if (tile == TILE_TALLY) {
    for (uint8_t i = 0; i < 4; ++i) {
      int16_t bp = flip_ease_out_cubic(anim_sub(anim_t, (uint16_t)(i * 90), 280));
      if (bp > 20) {
        int16_t x = (int16_t)(-24 + i * 16);
        sp_line(&s, x, 24, x, (int16_t)(24 - 48 * bp / 1000));
      }
    }
    int16_t sp = flip_ease_out_cubic(anim_sub(anim_t, 420, 360));
    if (sp > 20)
      sp_line(&s, -32, 16, (int16_t)(-32 + 64 * sp / 1000), (int16_t)(16 - 32 * sp / 1000));
  } else if (tile == TILE_DICE) {
    int16_t bounce = 0;
    if (anim_t < 700) {
      int32_t sn = sin_lookup((int32_t)anim_t * TRIG_MAX_ANGLE / 700);
      if (sn < 0) sn = -sn;
      bounce = (int16_t)(-(8 * sn / TRIG_MAX_RATIO) * (1000 - anim_t) / 1000);
    }
    SplashCtx ds = {ctx, GPoint(center.x, (int16_t)(center.y + bounce)), sx, sy};
    static const int8_t box[8] = {-26,-26, 26,-26, 26,26, -26,26};
    sp_poly(&ds, box, 4, true);
    static const int8_t pip_xy[7][2] = {
      {-16,-16}, {8,-16}, {-16,-4}, {-4,-4}, {8,-4}, {-16,8}, {8,8}
    };
    uint8_t mask = anim_t < 220 ? 0x08 : anim_t < 440 ? 0x49 : anim_t < 680 ? 0x77 : 0x6B;
    for (uint8_t i = 0; i < 7; ++i)
      if (mask & (1u << i)) sp_rect(&ds, pip_xy[i][0], pip_xy[i][1], 8, 8);
  } else if (tile == TILE_PHONE) {
    int16_t shake = 0;
    if (anim_t < 720) {
      int32_t sn = sin_lookup((int32_t)anim_t * TRIG_MAX_ANGLE * 4 / 1000);
      shake = (int16_t)((4 * sn / TRIG_MAX_RATIO) * (720 - anim_t) / 720);
    }
    SplashCtx ps = {ctx, GPoint((int16_t)(center.x + shake), center.y), sx, sy};
    static const int8_t body[8] = {-18,-26, 18,-26, 18,28, -18,28};
    sp_poly(&ps, body, 4, true);
    sp_rect(&ps, -6, -20, 12, 4);
    sp_rect(&ps, -4, 17, 8, 6);
    graphics_context_set_stroke_width(ctx, IS_COMPACT ? 3 : 4);
    int16_t d = 0;
    if (anim_t < 850) {
      int32_t sn = sin_lookup((int32_t)anim_t * TRIG_MAX_ANGLE * 2 / 1000);
      if (sn < 0) sn = -sn;
      d = (int16_t)(2 * sn / TRIG_MAX_RATIO);
    }
    for (int8_t sg = -1; sg <= 1; sg += 2) {
      sp_line(&s, (int16_t)(sg * (26 + d)), (int16_t)(-16 - d),
              (int16_t)(sg * (32 + d)), (int16_t)(-22 - d));
      sp_line(&s, (int16_t)(sg * (28 + d)), 0, (int16_t)(sg * (35 + d)), 0);
    }
  } else if (tile == TILE_METRONOME) {
    static const int8_t tri[6] = {0,-32, 26,28, -26,28};
    sp_poly(&s, tri, 3, true);
    sp_line(&s, -18, 16, 18, 16);
    int16_t swing_trig = (int16_t)((int32_t)damped_wave(anim_t, 820, 3) * TRIG_MAX_ANGLE / 6283);
    int32_t ang = 4550 + swing_trig;
    int32_t sn = sin_lookup(ang), cs = cos_lookup(ang);
    sp_line(&s, 0, 16, (int16_t)(42 * sn / TRIG_MAX_RATIO), (int16_t)(16 - 42 * cs / TRIG_MAX_RATIO));
    sp_rect(&s, (int16_t)(29 * sn / TRIG_MAX_RATIO - 5),
            (int16_t)(16 - 29 * cs / TRIG_MAX_RATIO - 5), 10, 10);
  } else if (tile == TILE_INTERVAL) {
    int32_t spin_trig = -(DEG_TO_TRIGANGLE(72) * (1000 - flip_ease_out_cubic(anim_t)) / 1000);
    int16_t rx_o = (int16_t)((int32_t)36 * sx / 1000);
    int16_t ry_o = (int16_t)((int32_t)36 * sy / 1000);
    GRect arc_rect = GRect(center.x - rx_o, center.y - ry_o, rx_o * 2, ry_o * 2);
    static const int16_t k_arc_starts[2] = {295, 115};
    static const int16_t k_arc_ends[2]   = {416, 236};
    for (uint8_t i = 0; i < 2; ++i) {
      int32_t a1 = DEG_TO_TRIGANGLE(k_arc_starts[i]) + spin_trig;
      int32_t a2 = DEG_TO_TRIGANGLE(k_arc_ends[i]) + spin_trig;
      graphics_draw_arc(ctx, arc_rect, GOvalScaleModeFitCircle, a1, a2);
      int32_t a_tip = a2 + DEG_TO_TRIGANGLE(12), a_base = a2 - DEG_TO_TRIGANGLE(5);
      int32_t sn_t = sin_lookup(a_tip), cs_t = cos_lookup(a_tip);
      int32_t sn_b = sin_lookup(a_base), cs_b = cos_lookup(a_base);
      sp_tri(&s,
             (int16_t)(36 * sn_t / TRIG_MAX_RATIO), (int16_t)(-36 * cs_t / TRIG_MAX_RATIO),
             (int16_t)(43 * sn_b / TRIG_MAX_RATIO), (int16_t)(-43 * cs_b / TRIG_MAX_RATIO),
             (int16_t)(29 * sn_b / TRIG_MAX_RATIO), (int16_t)(-29 * cs_b / TRIG_MAX_RATIO));
    }
    int16_t lift = anim_t >= 990 ? 1000 : flip_ease_out_back(anim_sub(anim_t, 0, 820));
    int16_t body_dy = (int16_t)(4 * (1000 - lift) / 1000);
    int16_t bar_y = (int16_t)(-8 - 9 * lift / 1000);
    sp_fcirc(&s, 0, (int16_t)(-4 + body_dy), 4);
    sp_rect(&s, -4, (int16_t)(1 + body_dy), 8, 9);
    graphics_context_set_stroke_width(ctx, IS_COMPACT ? 3 : 4);
    for (int8_t sg = -1; sg <= 1; sg += 2) {
      int16_t kx = (int16_t)(sg * (10 - 2 * lift / 1000));
      int16_t ky = (int16_t)(14 + body_dy / 2);
      sp_line(&s, (int16_t)(sg * 2), (int16_t)(9 + body_dy), kx, ky);
      sp_line(&s, kx, ky, (int16_t)(sg * 9), 21);
    }
    graphics_context_set_stroke_width(ctx, IS_COMPACT ? 2 : 3);
    for (int8_t sg = -1; sg <= 1; sg += 2) {
      int16_t ex_a = (int16_t)(sg * (12 - 2 * lift / 1000));
      int16_t ey_a = (int16_t)(4 - 11 * lift / 1000);
      int16_t hx = (int16_t)(sg * (11 - lift / 2000));
      sp_line(&s, (int16_t)(sg * 4), (int16_t)(2 + body_dy), ex_a, ey_a);
      sp_line(&s, ex_a, ey_a, hx, bar_y);
    }
    sp_line(&s, -19, bar_y, 19, bar_y);
    sp_rect(&s, -17, (int16_t)(bar_y - 5), 4, 10);
    sp_rect(&s,  13, (int16_t)(bar_y - 5), 4, 10);
  } else if (tile == TILE_TIP) {
    static const int8_t rcpt[16] = {
      -22,-29, 22,-29, 22,28, 13,21, 4,28, -4,21, -13,28, -22,21
    };
    sp_poly(&s, rcpt, 8, true);
    int16_t sp = flip_ease_out_cubic(anim_sub(anim_t, 0, 450));
    if (sp > 20)
      sp_line(&s, -10, 8, (int16_t)(-10 + 20 * sp / 1000), (int16_t)(8 - 22 * sp / 1000));
    int16_t d1 = flip_ease_out_back(anim_sub(anim_t, 300, 380));
    int16_t d2 = flip_ease_out_back(anim_sub(anim_t, 480, 380));
    if (d1 > 60) { int16_t r1 = (int16_t)(4 * d1 / 1000); if (r1 > 0) sp_fcirc(&s, -9, -11, r1); }
    if (d2 > 60) { int16_t r2 = (int16_t)(4 * d2 / 1000); if (r2 > 0) sp_fcirc(&s,  9,   5, r2); }
  } else if (tile == TILE_WORLD_CLOCK) {
    graphics_context_set_stroke_width(ctx, IS_COMPACT ? 5 : 6);
    sp_ring(&s, 29, 29, 0);
    graphics_context_set_stroke_width(ctx, IS_COMPACT ? 3 : 4);
    sp_line(&s, -28, 0, 28, 0);
    sp_line(&s, -24, -14, 24, -14);
    sp_line(&s, -24, 14, 24, 14);
    int16_t mrx = 13;
    if (anim_t < 990) {
      int32_t ph = (int32_t)(1000 - flip_ease_out_cubic(anim_t)) * 165 * (TRIG_MAX_ANGLE / 2) / 100000;
      int32_t sw = cos_lookup(ph);
      if (sw < 0) sw = -sw;
      mrx = (int16_t)(3 + 18 * sw / TRIG_MAX_RATIO);
      if (anim_t > 780) {
        int32_t st = (int32_t)(anim_t - 780) * 1000 / 220;
        mrx = (int16_t)((mrx * (1000 - st) + 13 * st) / 1000);
      }
    }
    sp_ring(&s, mrx, 29, 0);
  } else {
    int16_t ring_y = tile == TILE_POMODORO ? 6 : 0;
    int16_t radius = tile == TILE_COMPASS ? 30 : tile == TILE_POMODORO ? 26 : 28;
    if (tile == TILE_POMODORO) {
      int16_t stem_p = flip_ease_out_cubic(anim_sub(anim_t, 0, 450));
      int16_t leaf_p = anim_t >= 990 ? 1000 : flip_ease_out_back(anim_sub(anim_t, 0, 720));
      sp_line(&s, 0, -20, 0, (int16_t)(-20 - 15 * stem_p / 1000));
      sp_line(&s, 0, -21, (int16_t)(-14 * leaf_p / 1000), (int16_t)(-21 - 8 * leaf_p / 1000));
      sp_line(&s, 0, -21, (int16_t)( 14 * leaf_p / 1000), (int16_t)(-21 - 8 * leaf_p / 1000));
    } else if (tile == TILE_COMPASS) {
      sp_line(&s, 0, -30, 0, -21); sp_line(&s, 0, 21, 0, 30);
      sp_line(&s, -30, 0, -21, 0); sp_line(&s, 21, 0, 30, 0);
    } else if (tile == TILE_TIMER) {
      int16_t plunge = anim_t < 300
          ? (int16_t)(5 * sin_lookup((int32_t)anim_t * (TRIG_MAX_ANGLE / 2) / 300) / TRIG_MAX_RATIO) : 0;
      sp_rect(&s, -9, (int16_t)(-40 + plunge), 18, 7);
      sp_rect(&s, -4, (int16_t)(-34 + plunge), 8, 6);
    } else {
      int16_t push = anim_t < 280
          ? (int16_t)(4 * sin_lookup((int32_t)anim_t * (TRIG_MAX_ANGLE / 2) / 280) / TRIG_MAX_RATIO) : 0;
      sp_rect(&s, -9, -40, 18, 7);
      sp_rect(&s, -4, -34, 8, 6);
      sp_line(&s, (int16_t)(21 - push / 2), (int16_t)(-30 + push / 2),
              (int16_t)(29 - push / 2), (int16_t)(-22 + push / 2));
    }
    graphics_context_set_stroke_width(ctx, IS_COMPACT ? 5 : 7);
    sp_ring(&s, radius, radius, ring_y);
    graphics_context_set_stroke_width(ctx, IS_COMPACT ? 4 : 5);
    if (tile == TILE_TIMER) {
      int32_t sweep = -(TRIG_MAX_ANGLE * 3 / 4) * (1000 - flip_ease_out_cubic(anim_t)) / 1000;
      int32_t hr_a = sweep / 4, min_a = sweep + DEG_TO_TRIGANGLE(117);
      sp_line(&s, 0, 1, (int16_t)(19 * sin_lookup(hr_a) / TRIG_MAX_RATIO),
              (int16_t)(1 - 19 * cos_lookup(hr_a) / TRIG_MAX_RATIO));
      sp_line(&s, 0, 1, (int16_t)(16 * sin_lookup(min_a) / TRIG_MAX_RATIO),
              (int16_t)(1 - 16 * cos_lookup(min_a) / TRIG_MAX_RATIO));
    } else if (tile == TILE_STOPWATCH) {
      int32_t a = anim_t >= 990 ? DEG_TO_TRIGANGLE(45)
          : DEG_TO_TRIGANGLE(45) - (DEG_TO_TRIGANGLE(225) * (1000 - flip_ease_out_back(anim_t)) / 1000);
      sp_line(&s, 0, 0, (int16_t)(18 * sin_lookup(a) / TRIG_MAX_RATIO),
              (int16_t)(-18 * cos_lookup(a) / TRIG_MAX_RATIO));
    } else if (tile == TILE_COMPASS) {
      int16_t wob_trig = (int16_t)((int32_t)damped_wave(anim_t, 1100, 3) * TRIG_MAX_ANGLE / 6283);
      int32_t na = DEG_TO_TRIGANGLE(45) + wob_trig;
      int16_t nx = (int16_t)(18 * sin_lookup(na) / TRIG_MAX_RATIO);
      int16_t ny = (int16_t)(-18 * cos_lookup(na) / TRIG_MAX_RATIO);
      sp_line(&s, (int16_t)(-nx), (int16_t)(-ny), nx, ny);
      sp_rect(&s, -3, -3, 6, 6);
    }
  }
  graphics_context_set_antialiased(ctx, true);
}

// Compact vector bytecode for the 25 custom-app splash icons (saves ~3.8 KB of .text vs switch cases).
enum {
  CI_END = 0, CI_L, CI_R, CI_FC, CI_DC, CI_TRI, CI_POLY, CI_BG, CI_INK, CI_SW, CI_RAYS, CI_MIC_ARC
};
static const int8_t s_ci_0[]  = { CI_R,-24,-24,20,20, CI_R,4,-24,20,20, CI_R,-24,4,20,20, CI_R,4,4,20,20, CI_END };
static const int8_t s_ci_1[]  = { CI_POLY,10, 0,-30, 8,-10, 29,-10, 12,4, 18,26, 0,13, -18,26, -12,4, -29,-10, -8,-10, CI_END };
static const int8_t s_ci_2[]  = { CI_POLY,6, 6,-30, -16,2, 2,2, -6,30, 16,-2, -2,-2, CI_END };
static const int8_t s_ci_3[]  = { CI_FC,-12,-10,13, CI_FC,12,-10,13, CI_TRI,-24,-4,24,-4,0,26, CI_END };
static const int8_t s_ci_4[]  = { CI_L,-6,16,-6,-24, CI_L,-6,-24,20,-28, CI_L,20,-28,20,10, CI_FC,-14,18,9, CI_FC,12,12,9, CI_END };
static const int8_t s_ci_5[]  = { CI_FC,-14,4,12, CI_FC,0,-8,16, CI_FC,16,4,12, CI_R,-16,2,34,14, CI_END };
static const int8_t s_ci_6[]  = { CI_FC,0,0,13, CI_RAYS,19,28, CI_END };
static const int8_t s_ci_7[]  = { CI_FC,-2,0,24, CI_BG, CI_FC,10,-6,20, CI_INK, CI_END };
static const int8_t s_ci_8[]  = { CI_FC,0,-24,4, CI_L,-16,12,-14,-10, CI_L,16,12,14,-10, CI_L,-14,-10,0,-20, CI_L,14,-10,0,-20, CI_L,-24,14,24,14, CI_FC,0,22,5, CI_END };
static const int8_t s_ci_9[]  = { CI_POLY,4, -24,-18, 24,-18, 24,24, -24,24, CI_R,-24,-18,48,12, CI_R,-14,-26,6,12, CI_R,8,-26,6,12, CI_R,-14,2,8,8, CI_R,-4,2,8,8, CI_R,6,2,8,8, CI_END };
static const int8_t s_ci_10[] = { CI_POLY,7, -26,-22, 26,-22, 26,10, -4,10, -18,24, -16,10, -26,10, CI_L,-14,-10,14,-10, CI_L,-14,-1,6,-1, CI_END };
static const int8_t s_ci_11[] = { CI_SW,5, CI_DC,0,0,26, CI_L,-12,1,-3,10, CI_L,-3,10,14,-10, CI_END };
static const int8_t s_ci_12[] = { CI_L,-28,-2,0,-28, CI_L,0,-28,28,-2, CI_L,-20,-6,-20,24, CI_L,20,-6,20,24, CI_L,-20,24,20,24, CI_R,-6,6,12,18, CI_END };
static const int8_t s_ci_13[] = { CI_SW,6, CI_DC,0,0,16, CI_SW,5, CI_RAYS,18,27, CI_END };
static const int8_t s_ci_14[] = { CI_FC,0,-10,18, CI_TRI,-16,-2,16,-2,0,28, CI_BG, CI_FC,0,-10,7, CI_INK, CI_END };
static const int8_t s_ci_15[] = { CI_R,-26,-12,52,24, CI_BG, CI_L,-18,0,-8,0, CI_L,-13,-5,-13,5, CI_FC,10,-4,3, CI_FC,18,4,3, CI_INK, CI_END };
static const int8_t s_ci_16[] = { CI_POLY,4, -20,-10, 14,-10, 10,18, -16,18, CI_L,14,-6,24,-6, CI_L,24,-6,24,8, CI_L,24,8,12,8, CI_L,-22,24,18,24, CI_L,-10,-24,-10,-16, CI_L,2,-24,2,-16, CI_END };
static const int8_t s_ci_17[] = { CI_FC,8,-22,6, CI_L,4,-12,-4,4, CI_L,2,-10,18,-4, CI_L,2,-10,-14,-2, CI_L,-4,4,14,14, CI_L,14,14,8,26, CI_L,-4,4,-18,22, CI_END };
static const int8_t s_ci_18[] = { CI_DC,-18,12,11, CI_DC,18,12,11, CI_L,-18,12,-2,-8, CI_L,-2,-8,14,-8, CI_L,14,-8,18,12, CI_L,-18,12,2,12, CI_L,2,12,14,-8, CI_L,10,-16,20,-16, CI_END };
static const int8_t s_ci_19[] = { CI_L,-26,2,-18,-14, CI_L,-18,-14,18,-14, CI_L,18,-14,26,2, CI_R,-28,2,56,14, CI_FC,-16,18,6, CI_FC,16,18,6, CI_END };
static const int8_t s_ci_20[] = { CI_R,-8,-26,16,28, CI_MIC_ARC, CI_L,0,14,0,26, CI_L,-12,26,12,26, CI_END };
static const int8_t s_ci_21[] = { CI_L,0,-18,0,22, CI_L,-26,-22,0,-18, CI_L,0,-18,26,-22, CI_L,-26,-22,-26,18, CI_L,26,-22,26,18, CI_L,-26,18,0,22, CI_L,0,22,26,18, CI_END };
static const int8_t s_ci_22[] = { CI_POLY,4, -26,-18, 24,-18, 24,20, -26,20, CI_R,6,-4,20,12, CI_END };
static const int8_t s_ci_23[] = { CI_R,-26,-12,52,32, CI_R,-12,-22,24,10, CI_BG, CI_FC,0,4,10, CI_INK, CI_FC,0,4,5, CI_END };
static const int8_t s_ci_24[] = { CI_TRI,0,-30,14,-6,-14,-6, CI_R,-12,-6,24,22, CI_L,-12,6,-24,20, CI_L,12,6,24,20, CI_L,-6,20,0,28, CI_L,6,20,0,28, CI_END };

static const int8_t *const s_custom_icons[FLIP_CUSTOM_ICON_COUNT] = {
  s_ci_0, s_ci_1, s_ci_2, s_ci_3, s_ci_4, s_ci_5, s_ci_6, s_ci_7, s_ci_8, s_ci_9,
  s_ci_10, s_ci_11, s_ci_12, s_ci_13, s_ci_14, s_ci_15, s_ci_16, s_ci_17, s_ci_18,
  s_ci_19, s_ci_20, s_ci_21, s_ci_22, s_ci_23, s_ci_24,
};

static __attribute__((noinline)) void draw_custom_icon(GContext *ctx, uint8_t icon_id, GPoint center,
                                                       int16_t sx, int16_t sy, GColor ink,
                                                       uint16_t anim_t) {
  graphics_context_set_antialiased(ctx, false);
  graphics_context_set_stroke_color(ctx, ink);
  graphics_context_set_fill_color(ctx, ink);
  graphics_context_set_stroke_width(ctx, IS_COMPACT ? 3 : 4);
  int16_t pop = anim_t >= 990 ? 1000 : flip_ease_out_back(anim_sub(anim_t, 0, 560));
  SplashCtx s = {
    ctx, center,
    (int16_t)((int32_t)sx * (820 + 180 * pop / 1000) / 1000),
    (int16_t)((int32_t)sy * (820 + 180 * pop / 1000) / 1000),
  };
  GColor bg = splash_bg_color();
  const int8_t *p = s_custom_icons[icon_id % FLIP_CUSTOM_ICON_COUNT];
  while (*p != CI_END) {
    int8_t op = *p++;
    if (op == CI_L) { sp_line(&s, p[0], p[1], p[2], p[3]); p += 4; }
    else if (op == CI_R) { sp_rect(&s, p[0], p[1], p[2], p[3]); p += 4; }
    else if (op == CI_FC) { sp_fcirc(&s, p[0], p[1], p[2]); p += 3; }
    else if (op == CI_DC) { sp_dcirc(&s, p[0], p[1], p[2]); p += 3; }
    else if (op == CI_TRI) { sp_tri(&s, p[0], p[1], p[2], p[3], p[4], p[5]); p += 6; }
    else if (op == CI_POLY) { uint8_t n = (uint8_t)*p++; sp_poly(&s, p, n, true); p += n * 2; }
    else if (op == CI_BG) { graphics_context_set_stroke_color(ctx, bg); graphics_context_set_fill_color(ctx, bg); }
    else if (op == CI_INK) { graphics_context_set_stroke_color(ctx, ink); graphics_context_set_fill_color(ctx, ink); }
    else if (op == CI_SW) { graphics_context_set_stroke_width(ctx, (uint8_t)(IS_COMPACT && *p > 3 ? *p - 1 : *p)); ++p; }
    else if (op == CI_RAYS) {
      int16_t r1 = p[0], r2 = p[1]; p += 2;
      for (uint8_t i = 0; i < 8; ++i) {
        int16_t sn = s_circle_sin[(i * 4) & 31], cs = s_circle_cos[(i * 4) & 31];
        sp_line(&s, (int16_t)(r1 * sn / 1000), (int16_t)(-r1 * cs / 1000),
                (int16_t)(r2 * sn / 1000), (int16_t)(-r2 * cs / 1000));
      }
    } else if (op == CI_MIC_ARC) {
      int16_t aw = (int16_t)(16 * s.sx / 1000), ah = (int16_t)(13 * s.sy / 1000);
      graphics_draw_arc(ctx, GRect(center.x - aw, center.y - ah + 1, aw * 2, ah * 2),
                        GOvalScaleModeFitCircle, DEG_TO_TRIGANGLE(90), DEG_TO_TRIGANGLE(270));
    }
  }
  graphics_context_set_antialiased(ctx, true);
}

// Layout constants shared between draw_* and touch_handler
#if IS_COMPACT
#define CONTENT_X0_RAIL 0
#define CONTENT_X0_FULL 0
#define CONTENT_Y0 0
#define TIMER_MENU_TOP_Y 28
#define TIMER_MENU_ROW_STEP 34
#define TIMER_MENU_ROW_H 28
#define WC_TOP_Y 26
#define WC_BIG_H 68
#define WC_SMALL_H 28
#define WC_GAP 4
#elif defined(PBL_ROUND)
#define CONTENT_X0_RAIL 20
#define CONTENT_X0_FULL 26
#define CONTENT_Y0 12
#define TIMER_MENU_TOP_Y 50
#define TIMER_MENU_ROW_STEP 44
#define TIMER_MENU_ROW_H 36
#define WC_TOP_Y 46
#define WC_BIG_H 96
#define WC_SMALL_H 38
#define WC_GAP 6
#else
#define CONTENT_X0_RAIL 0
#define CONTENT_X0_FULL 0
#define CONTENT_Y0 0
#define TIMER_MENU_TOP_Y 43
#define TIMER_MENU_ROW_STEP 43
#define TIMER_MENU_ROW_H 35
#define WC_TOP_Y 38
#define WC_BIG_H 90
#define WC_SMALL_H 38
#define WC_GAP 6
#endif

static GRect content_area(GRect bounds, bool has_rail) {
  int16_t x0 = has_rail ? CONTENT_X0_RAIL : CONTENT_X0_FULL;
  int16_t r_pad = has_rail ? PBL_IF_ROUND_ELSE(50, ACTION_BAR_WIDTH) : CONTENT_X0_FULL;
  return GRect(x0, CONTENT_Y0, (int16_t)(bounds.size.w - x0 - r_pad),
               (int16_t)(bounds.size.h - CONTENT_Y0 * 2));
}

#if defined(PBL_ROUND)
static void draw_hdr(GContext *ctx, GRect bounds, const char *text, int16_t cx, int16_t y,
                     uint8_t size, GColor color, int16_t max_w) {
  (void)cx; (void)y; (void)max_w;
  ui_text_curved(ctx, text, GPoint(bounds.size.w / 2, bounds.size.h / 2), 115, 0,
                 size < 2 ? 2 : size, color, false);
}
static void draw_ftr(GContext *ctx, GRect bounds, const char *text, int16_t cx, int16_t y,
                     uint8_t size, GColor color, int16_t max_w) {
  (void)cx; (void)y; (void)max_w;
  ui_text_curved(ctx, text, GPoint(bounds.size.w / 2, bounds.size.h / 2), 115, 180,
                 size, color, true);
}
#else
static void draw_hdr(GContext *ctx, GRect bounds, const char *text, int16_t cx, int16_t y,
                     uint8_t size, GColor color, int16_t max_w) {
  (void)bounds;
  ui_text(ctx, text, cx, y, size, color, max_w);
}
static void draw_ftr(GContext *ctx, GRect bounds, const char *text, int16_t cx, int16_t y,
                     uint8_t size, GColor color, int16_t max_w) {
  (void)bounds;
  ui_text(ctx, text, cx, y, size, color, max_w);
}
#endif

static GColor col_c(uint32_t hex, GColor bw) {
#if defined(PBL_COLOR)
  (void)bw;
  return GColorFromHEX(hex);
#else
  (void)hex;
  return bw;
#endif
}

static GColor col_gray(GColor color_val, GColor bw_val) {
#if defined(PBL_COLOR)
  (void)bw_val;
  return color_val;
#else
  (void)color_val;
  return bw_val;
#endif
}

static void draw_splash_content(GContext *ctx, GRect bounds, TileId tile,
                                int16_t icon_x, int16_t icon_y, int16_t name_x, int16_t name_y,
                                int16_t sx, int16_t sy, uint16_t anim_t) {
  GColor ink = flip_settings_splash_uses_white(&s_settings) ? GColorWhite : GColorBlack;
#if IS_COMPACT
  GFont title_font = s_font_24_bold ? s_font_24_bold : fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
  int16_t isx = (int16_t)((int32_t)sx * 76 / 100);
  int16_t isy = (int16_t)((int32_t)sy * 76 / 100);
  GPoint ic = GPoint(bounds.size.w / 2 + icon_x, 62 + icon_y);
  GRect name_r = GRect(6 + name_x, 108 + name_y, bounds.size.w - 12, 32);
#elif defined(PBL_ROUND)
  int16_t isx = (int16_t)((int32_t)sx * 124 / 100);
  int16_t isy = (int16_t)((int32_t)sy * 124 / 100);
  GPoint ic = GPoint(bounds.size.w / 2 + icon_x, 114 + icon_y);
#else
  GFont title_font = s_font_28_bold ? s_font_28_bold : fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD);
  int16_t isx = sx, isy = sy;
  GPoint ic = GPoint(bounds.size.w / 2 + icon_x, 88 + icon_y);
  GRect name_r = GRect(8 + name_x, 141 + name_y, bounds.size.w - 16, 38);
#endif
  if (tile >= TILE_COUNT && tile < TILE_TOTAL_COUNT) {
    uint8_t idx = (uint8_t)(tile - TILE_COUNT);
    uint8_t icon_id = idx < s_custom_apps.count ? s_custom_apps.apps[idx].icon_id : 0;
    draw_custom_icon(ctx, icon_id, ic, isx, isy, ink, anim_t);
  } else {
    draw_splash_icon(ctx, tile, ic, isx, isy, ink, anim_t);
  }
#if defined(PBL_ROUND)
  const char *nm = tile_name(tile);
  uint8_t c_sz = (strlen(nm) <= 9) ? 3 : 2;
  ui_text_curved(ctx, nm, GPoint(bounds.size.w / 2 + name_x, bounds.size.h / 2 + name_y),
                 105, 180, c_sz, ink, true);
#else
  draw_text(ctx, tile_name(tile), title_font, name_r, GTextAlignmentCenter, ink);
#endif
}

static bool is_perm_status(const char *s) {
  return s && (strncmp(s, "ALLOW", 5) == 0 || strncmp(s, "PERM", 4) == 0);
}

static void draw_perm_banner(GContext *ctx, GRect rect) {
  ui_fill_rect(ctx, rect, GColorBlack, 6);
  GRect inner = GRect(rect.origin.x + 2, rect.origin.y + 2, rect.size.w - 4, rect.size.h - 4);
  ui_fill_rect(ctx, inner, col_c(0xFFCC00, GColorWhite), 4);
  draw_text(ctx, "ALLOW ON PHONE", s_font_14_bold,
            GRect(inner.origin.x + 2, inner.origin.y, inner.size.w - 4, 16),
            GTextAlignmentCenter, GColorBlack);
  if (inner.size.h >= 28) {
    ui_text(ctx, "CHECK PEBBLE APP", (int16_t)(inner.origin.x + inner.size.w / 2),
            (int16_t)(inner.origin.y + 18), 1, GColorBlack, (int16_t)(inner.size.w - 6));
  }
}

static __attribute__((noinline)) void draw_preview(GContext *ctx, GRect bounds, TileId tile) {
  GColor bg = splash_bg_color();
  graphics_context_set_fill_color(ctx, bg);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);
  uint16_t anim_t = entry_anim_progress(tile);
  if (s_motion_kind == MOTION_POGO) {
    FlipPogoFrame f = flip_pogo_frame(s_motion_elapsed, bounds.size.h, s_motion_direction);
    if (s_motion_has_previous && s_motion_elapsed < 132)
      draw_splash_content(ctx, bounds, s_motion_old_tile, 0, f.old_icon_y, 0, f.old_name_y,
                          f.scale_x, f.scale_y, 1000);
    if (s_motion_elapsed >= 36 || !s_motion_has_previous)
      draw_splash_content(ctx, bounds, tile, 0, f.new_icon_y, 0, f.new_name_y, f.scale_x, f.scale_y, anim_t);
  } else if (s_motion_kind == MOTION_LINGER_TUG) {
    FlipTugFrame f = flip_linger_tug_frame(s_motion_elapsed, s_motion_duration);
    draw_splash_content(ctx, bounds, tile, f.icon_x, 0, f.name_x, 0, f.scale_x, f.scale_y, 1000);
  } else if (s_motion_kind == MOTION_LINGER_SNAP) {
    FlipTugFrame f = flip_linger_snap_frame(s_motion_elapsed, bounds.size.w);
    draw_splash_content(ctx, bounds, tile, f.icon_x, 0, f.name_x, 0, f.scale_x, f.scale_y, 1000);
  } else if (s_motion_kind == MOTION_CUSTOM_LAUNCH) {
    int16_t w = flip_linger_wipe_width(s_motion_elapsed, bounds.size.w);
    GColor reveal_bg = flip_settings_splash_uses_white(&s_settings) ? GColorBlack : GColorWhite;
    graphics_context_set_fill_color(ctx, reveal_bg);
    graphics_fill_rect(ctx, bounds, 0, GCornerNone);
    if (w > 0) {
      graphics_context_set_fill_color(ctx, bg);
      graphics_fill_rect(ctx, GRect(0, 0, w, bounds.size.h), 0, GCornerNone);
      FlipTugFrame f = flip_linger_snap_frame(s_motion_elapsed, bounds.size.w);
      draw_splash_content(ctx, bounds, tile, f.icon_x, 0, f.name_x, 0, f.scale_x, f.scale_y, 1000);
    }
  } else if (s_motion_kind == MOTION_RETURN_CAROUSEL) {
    FlipTugFrame f = flip_return_carousel_frame(s_motion_elapsed, bounds.size.w);
    draw_splash_content(ctx, bounds, tile, f.icon_x, 0, f.name_x, 0, f.scale_x, f.scale_y, anim_t);
  } else if (tile >= TILE_COUNT && s_custom_launching && stopwatch_now_ms() < s_custom_status_until_ms) {
    GColor reveal_bg = flip_settings_splash_uses_white(&s_settings) ? GColorBlack : GColorWhite;
    graphics_context_set_fill_color(ctx, reveal_bg);
    graphics_fill_rect(ctx, bounds, 0, GCornerNone);
  } else {
    if (s_custom_launching && stopwatch_now_ms() >= s_custom_status_until_ms) s_custom_launching = false;
    int16_t nudge = s_motion_kind == MOTION_PUNCH ? flip_punch_nudge(s_motion_elapsed) : 0;
    draw_splash_content(ctx, bounds, tile, nudge, 0, 0, 0,
                        s_motion_kind == MOTION_PUNCH ? 980 : 1000, 1000,
                        s_motion_kind == MOTION_PUNCH ? 1000 : anim_t);
  }
  bool show_perm = (tile >= TILE_COUNT && s_custom_perm_needed) ||
                   (tile == TILE_PHONE && s_bt_connected && is_perm_status(s_phone_status));
  int16_t px = PBL_IF_ROUND_ELSE(44, IS_COMPACT ? 6 : 10);
  int16_t py = PBL_IF_ROUND_ELSE(bounds.size.h - 56, IS_COMPACT ? bounds.size.h - 32 : bounds.size.h - 46);
  int16_t ph = IS_COMPACT ? 28 : 38;
  if (show_perm) {
    draw_perm_banner(ctx, GRect(px, py, (int16_t)(bounds.size.w - px * 2), ph));
  } else if (tile >= TILE_COUNT && s_custom_status[0] && stopwatch_now_ms() < s_custom_status_until_ms) {
    GColor ink = flip_settings_splash_uses_white(&s_settings) ? GColorWhite : GColorBlack;
    ui_text(ctx, s_custom_status, bounds.size.w / 2, (int16_t)(bounds.size.h - (PBL_IF_ROUND_ELSE(40, 24))),
            1, ink, bounds.size.w - px * 2);
  }
}

static GColor timer_color(void) { return col_c(0xFF5555, GColorBlack); }
static GColor stopwatch_color(void) { return col_c(0x0055FF, GColorBlack); }
#if defined(PBL_COLOR)
static GColor lantern_color(void) { return col_c(0x55FFAA, GColorWhite); }
static const char *s_lantern_names[] = {"WHITE", "WARM", "RED"};
#endif

static void fill(GContext *ctx, GRect rect, GColor color, uint8_t radius) {
  ui_fill_rect(ctx, rect, color, radius);
}

static __attribute__((noinline)) void utility_rail(GContext *ctx, GRect bounds, UiIcon up,
                                                   UiIcon select, UiIcon down, bool divider) {
  int64_t now = stopwatch_now_ms();
  UiIcon icons[] = {up, select, down};
#if defined(PBL_ROUND)
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_radial(ctx, bounds, GOvalScaleModeFitCircle, 26,
                       DEG_TO_TRIGANGLE(54), DEG_TO_TRIGANGLE(126));
  if (divider) {
    graphics_context_set_fill_color(ctx, GColorDarkGray);
    graphics_fill_radial(ctx, grect_inset(bounds, GEdgeInsets(26)), GOvalScaleModeFitCircle, 1,
                         DEG_TO_TRIGANGLE(54), DEG_TO_TRIGANGLE(126));
  }
  static const int16_t k_degs[3] = {66, 90, 114};
  int16_t rcx = bounds.size.w / 2, rcy = bounds.size.h / 2;
  for (uint8_t i = 0; i < 3; ++i) {
    bool held = (s_rail_held_mask & (uint8_t)(1u << i)) != 0;
    uint16_t elapsed = FLIP_RAIL_RELEASE_MS;
    if (!held && s_rail_release_ms[i] > 0 && now >= s_rail_release_ms[i]) {
      int64_t d = now - s_rail_release_ms[i];
      elapsed = d >= FLIP_RAIL_RELEASE_MS ? FLIP_RAIL_RELEASE_MS : (uint16_t)d;
    }
    int16_t nudge = flip_rail_nudge_x(held, elapsed);
    int32_t ang = DEG_TO_TRIGANGLE(k_degs[i]);
    int16_t ix = (int16_t)(rcx + (int32_t)116 * sin_lookup(ang) / TRIG_MAX_RATIO + nudge);
    int16_t iy = (int16_t)(rcy - (int32_t)116 * cos_lookup(ang) / TRIG_MAX_RATIO);
    ui_icon(ctx, icons[i], GPoint(ix, iy), 18, GColorWhite);
  }
#else
  int16_t x = bounds.size.w - ACTION_BAR_WIDTH;
  fill(ctx, GRect(x, 0, ACTION_BAR_WIDTH, bounds.size.h), GColorBlack, 0);
  if (divider) fill(ctx, GRect(x, 0, 1, bounds.size.h), col_gray(GColorDarkGray, GColorWhite), 0);
  int16_t margin = bounds.size.h >= 200 ? 45 : 24;
  const int16_t y[] = {
    (int16_t)(margin + 9),
    (int16_t)(bounds.size.h / 2),
    (int16_t)(bounds.size.h - margin - 9),
  };
  int16_t cx = (int16_t)(x + 1 + ACTION_BAR_WIDTH / 2);
  for (uint8_t i = 0; i < 3; ++i) {
    bool held = (s_rail_held_mask & (uint8_t)(1u << i)) != 0;
    uint16_t elapsed = FLIP_RAIL_RELEASE_MS;
    if (!held && s_rail_release_ms[i] > 0 && now >= s_rail_release_ms[i]) {
      int64_t d = now - s_rail_release_ms[i];
      elapsed = d >= FLIP_RAIL_RELEASE_MS ? FLIP_RAIL_RELEASE_MS : (uint16_t)d;
    }
    int16_t nudge = flip_rail_nudge_x(held, elapsed);
    ui_icon(ctx, icons[i], GPoint(cx + nudge, y[i]), 18, GColorWhite);
  }
#endif
}

// Shared circular progress dial used by Timer, Pomodoro, and Interval (cuts duplication & scales cleanly).
static __attribute__((noinline)) void draw_radial_dial(GContext *ctx, GPoint center, int16_t r,
                                                       uint8_t ring_w, int32_t remaining,
                                                       int32_t duration, bool is_done,
                                                       const char *sub_text, uint8_t sub_size,
                                                       GColor sub_color) {
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_circle(ctx, center, (uint16_t)r);
  char value[24];
  int16_t max_w = (int16_t)(r * 2 - (IS_COMPACT ? 14 : 14));
  if (is_done) {
    ui_icon(ctx, UI_CHECK, GPoint(center.x, (int16_t)(center.y - r / 4)), IS_COMPACT ? 28 : 36, GColorBlack);
    ui_text(ctx, "DONE", center.x, (int16_t)(center.y + r / 3), IS_COMPACT ? 2 : 3, GColorBlack, max_w);
    return;
  }
  int32_t angle = 0;
  if (duration > 0 && remaining > 0) {
    uint32_t rem = (uint32_t)remaining, dur = (uint32_t)duration;
    while (rem > 65535u) { rem >>= 1; dur >>= 1; }
    angle = dur > 0 ? (int32_t)(rem * (uint32_t)TRIG_MAX_ANGLE / dur) : TRIG_MAX_ANGLE;
  }
  if (angle > TRIG_MAX_ANGLE) angle = TRIG_MAX_ANGLE;
  if (angle > 0) {
    int16_t ro = (int16_t)(r + (IS_COMPACT ? 2 : 3));
    graphics_context_set_fill_color(ctx, GColorBlack);
    graphics_fill_radial(ctx, GRect(center.x - ro, center.y - ro, ro * 2, ro * 2),
                         GOvalScaleModeFitCircle, ring_w, 0, angle);
  }
  ui_time(value, sizeof(value), (int64_t)remaining * 1000, false);
  uint8_t t_size = IS_COMPACT ? 3 : (r >= 76 ? 5 : 4);
  int16_t ty = (int16_t)(center.y - (t_size == 5 ? 18 : IS_COMPACT ? 11 : 14));
  ui_text(ctx, value, center.x, ty, t_size, GColorBlack, max_w);
  if (sub_text && sub_text[0]) {
    ui_text(ctx, sub_text, center.x, (int16_t)(center.y + (IS_COMPACT ? 15 : 24)),
            sub_size, sub_color, max_w);
  }
}

static __attribute__((noinline)) void draw_timer_menu(GContext *ctx, GRect bounds) {
  GRect area = content_area(bounds, false);
  int16_t cx = (int16_t)(area.origin.x + area.size.w / 2);
  fill(ctx, bounds, GColorWhite, 0);
  draw_hdr(ctx, bounds, "TIMER", cx, (int16_t)(area.origin.y + (IS_COMPACT ? 8 : 16)), 2, GColorBlack, area.size.w - 16);
  for (uint8_t i = 0; i < 4; ++i) {
    int16_t y = (int16_t)(TIMER_MENU_TOP_Y + i * TIMER_MENU_ROW_STEP +
                          (i == s_menu_row && s_feedback == FEEDBACK_MENU ? s_feedback_y : 0));
    int16_t row_pad = PBL_IF_ROUND_ELSE((i == 0 || i == 3) ? 18 : 6, 8);
    if (i == s_menu_row)
      fill(ctx, GRect(area.origin.x + row_pad, y, area.size.w - row_pad * 2, TIMER_MENU_ROW_H),
           timer_color(), 7);
    char value[20];
    if (i < 3) snprintf(value, sizeof(value), "%u MIN", s_settings.quick_minutes[i]);
    else snprintf(value, sizeof(value), "CUSTOM");
    GColor fg = (i == s_menu_row) ? col_c(0x000000, GColorWhite) : GColorBlack;
    ui_text(ctx, value, cx, (int16_t)(y + (TIMER_MENU_ROW_H - 14) / 2), 2, fg, area.size.w - row_pad * 2 - 8);
  }
}

static __attribute__((noinline)) void draw_custom(GContext *ctx, GRect bounds, ScreenId screen) {
  GRect area = content_area(bounds, false);
  int16_t cx = (int16_t)(area.origin.x + area.size.w / 2);
  int16_t pad = IS_COMPACT ? 6 : 8;
  int16_t field_w = (int16_t)((area.size.w - pad * 3) / 2);
  int16_t box_y = (int16_t)(area.origin.y + (IS_COMPACT ? 40 : 64));
  int16_t box_h = IS_COMPACT ? 76 : 90;
  fill(ctx, bounds, GColorWhite, 0);
  draw_hdr(ctx, bounds, "CUSTOM", cx, (int16_t)(area.origin.y + (IS_COMPACT ? 8 : 16)), 2, GColorBlack, area.size.w - 16);
  for (uint8_t i = 0; i < 2; ++i) {
    bool active = (screen == SCREEN_TIMER_CUSTOM_MIN) == (i == 0);
    int16_t x = (int16_t)(area.origin.x + pad + i * (field_w + pad) +
                          (active && s_feedback == FEEDBACK_FIELD_SWITCH ? s_feedback_y : 0));
    int16_t y = active && s_feedback == FEEDBACK_FIELD ? s_feedback_y : 0;
    if (active) fill(ctx, GRect(x, box_y + y, field_w, box_h), timer_color(), 6);
    GColor fg = active ? col_c(0x000000, GColorWhite) : GColorBlack;
    char value[4];
    snprintf(value, sizeof(value), "%02u", i ? s_custom_seconds : s_custom_minutes);
    ui_text(ctx, value, (int16_t)(x + field_w / 2), (int16_t)(box_y + (IS_COMPACT ? 14 : 19) + y),
            IS_COMPACT ? 4 : 5, fg, field_w - 4);
    ui_text(ctx, i ? "SEC" : "MIN", (int16_t)(x + field_w / 2),
            (int16_t)(box_y + box_h - (IS_COMPACT ? 18 : 20) + y), 2, fg, field_w - 4);
  }
  ui_text(ctx, ":", cx, (int16_t)(box_y + (IS_COMPACT ? 20 : 27)), 3, GColorBlack, 8);
  int16_t foot_y = (int16_t)(area.origin.y + area.size.h - (IS_COMPACT ? 24 : 38));
  if (s_error_until_ms > stopwatch_now_ms()) {
    ui_text(ctx, s_error_text[0] ? s_error_text : "EMPTY", cx, foot_y - 6, 2, timer_color(), area.size.w - 16);
  } else {
    GColor off_dot = col_gray(GColorLightGray, GColorWhite);
    for (uint8_t i = 0; i < 2; ++i) {
      bool act = (i == 0) ? (screen == SCREEN_TIMER_CUSTOM_MIN) : (screen == SCREEN_TIMER_CUSTOM_SEC);
      GPoint p = GPoint(cx + (i == 0 ? -7 : 7), foot_y);
      graphics_context_set_fill_color(ctx, act ? GColorBlack : off_dot);
      graphics_fill_circle(ctx, p, 3);
      if (!act && !PBL_IF_COLOR_ELSE(true, false)) {
        graphics_context_set_stroke_color(ctx, GColorBlack);
        graphics_context_set_stroke_width(ctx, 1);
        graphics_draw_circle(ctx, p, 3);
      }
    }
  }
}

static __attribute__((noinline)) void timer_face(GContext *ctx, GRect bounds, bool done) {
  GRect area = content_area(bounds, !done);
  int16_t cx = (int16_t)(area.origin.x + area.size.w / 2);
  GColor fg = col_c(0x000000, GColorWhite);
  fill(ctx, bounds, timer_color(), 0);
  draw_hdr(ctx, bounds, "TIMER", cx, (int16_t)(area.origin.y + (IS_COMPACT ? 8 : 16)), 2, fg, area.size.w - 16);
  int32_t remaining = done ? 0 : timer_model_remaining(&s_timer, time(NULL));
  if (!done) s_last_timer_sec = remaining;
  int16_t r = PBL_IF_ROUND_ELSE(78, IS_COMPACT ? 46 : 68);
  GPoint center = GPoint(PBL_IF_ROUND_ELSE((int16_t)(done ? 130 : 115), cx),
                         PBL_IF_ROUND_ELSE(130, (int16_t)(area.origin.y + (IS_COMPACT ? 84 : 118))));
  draw_radial_dial(ctx, center, r, IS_COMPACT ? 5 : 7, remaining, s_timer.duration_sec, done,
                   (!done && s_timer.state == TIMER_PAUSED) ? "PAUSED" : NULL, 2, GColorBlack);
  if (!done) {
    utility_rail(ctx, bounds, UI_NONE, s_timer.state == TIMER_PAUSED ? UI_PLAY : UI_PAUSE,
                 s_timer.state == TIMER_PAUSED ? UI_RESET : UI_NONE, false);
  }
  int16_t foot_y = (int16_t)(area.origin.y + area.size.h - (IS_COMPACT ? 22 : 27));
  if (timer_model_alarm_error()[0] && !done) {
    draw_text(ctx, timer_model_alarm_error(), s_font_14_bold,
              GRect(area.origin.x + 3, foot_y - 2, area.size.w - 6, 23), GTextAlignmentCenter, fg);
  } else {
    char value[24];
    ui_time(value, sizeof(value), (int64_t)s_timer.duration_sec * 1000, false);
    draw_ftr(ctx, bounds, value, cx, foot_y, 2, fg, area.size.w - 16);
  }
}
static void draw_timer_live(GContext *ctx, GRect bounds) { timer_face(ctx, bounds, false); }
static void draw_timer_done(GContext *ctx, GRect bounds) { timer_face(ctx, bounds, true); }

#if defined(PBL_COLOR)
static GRect lantern_slot(int8_t slot, GRect area) {
  int16_t x = area.origin.x, y0 = area.origin.y, w = area.size.w;
  if (slot <= -2) return GRect(x + 33, y0 + 42, w - 66, 0);
  if (slot == -1) return GRect(x + 25, y0 + 48, w - 50, 13);
  if (slot == 0)  return GRect(x + 12, y0 + 65, w - 24, 104);
  if (slot == 1)  return GRect(x + 25, y0 + 173, w - 50, 13);
  return GRect(x + 33, y0 + 191, w - 66, 0);
}
static int16_t mix(int16_t a, int16_t b, int16_t progress) {
  return a + (b - a) * (int32_t)progress / 1000;
}
static void lantern_card(GContext *ctx, GRect card, uint8_t color, GRect area) {
  if (card.size.h <= 0) return;
  GRect clip = card;
  GRect viewport = GRect(area.origin.x, area.origin.y + 42, area.size.w, 149);
  grect_clip(&clip, &viewport);
  ui_clip_set(clip);
  fill(ctx, card, GColorFromHEX(s_lantern_colors[color]), card.size.h > 30 ? 6 : 0);
  if (card.size.h > 30) {
    int16_t cx = (int16_t)(area.origin.x + area.size.w / 2);
    int16_t cy = (int16_t)(card.origin.y + card.size.h / 2);
    ui_text(ctx, s_lantern_names[color], cx, cy - 39, 2, GColorBlack, area.size.w - 40);
    ui_icon(ctx, color == 2 ? UI_MOON : UI_SUN, GPoint(cx, cy + 15), 37, GColorBlack);
  }
  ui_clip_clear();
}
#else
static int16_t mix(int16_t a, int16_t b, int16_t progress) {
  return a + (b - a) * (int32_t)progress / 1000;
}
#endif

static __attribute__((noinline)) void draw_flashlight(GContext *ctx, GRect bounds,
                                                      const ScreenLayerData *data) {
#if defined(PBL_COLOR)
  uint8_t color = data->lantern_color % 3;
  bool cycling = s_feedback == FEEDBACK_LANTERN;
  int16_t progress = cycling ? flip_settle_progress(s_feedback_elapsed, s_feedback_duration) : 1000;
  if (data->flashlight_on) {
    fill(ctx, bounds, GColorFromHEX(s_lantern_colors[color]), 0);
    if (cycling) {
      if (progress > 1000) progress = 1000;
      int16_t travel = bounds.size.h * progress / 1000;
      int16_t y = s_feedback_direction > 0 ? -travel : travel;
      fill(ctx, GRect(0, y, bounds.size.w, bounds.size.h),
           GColorFromHEX(s_lantern_colors[s_lantern_old_color]), 0);
    }
    return;
  }
  GRect area = content_area(bounds, true);
  int16_t cx = (int16_t)(area.origin.x + area.size.w / 2);
  fill(ctx, bounds, GColorBlack, 0);
  ui_text(ctx, "LANTERN", cx, (int16_t)(area.origin.y + 18), 2, lantern_color(), area.size.w - 16);
  if (cycling) {
    GRect cards[5]; uint8_t colors[5];
    for (int8_t slot = -2; slot <= 2; ++slot) {
      GRect from = lantern_slot(slot, area), to = lantern_slot(slot - s_feedback_direction, area);
      cards[slot + 2] = GRect(mix(from.origin.x, to.origin.x, progress),
        mix(from.origin.y, to.origin.y, progress), mix(from.size.w, to.size.w, progress),
        mix(from.size.h, to.size.h, progress));
      colors[slot + 2] = (s_lantern_old_color + slot + 6) % 3;
    }
    for (uint8_t i = 0; i < 5; ++i) for (uint8_t j = i + 1; j < 5; ++j) {
      if (cards[i].size.h > cards[j].size.h) {
        GRect card = cards[i]; cards[i] = cards[j]; cards[j] = card;
        uint8_t c = colors[i]; colors[i] = colors[j]; colors[j] = c;
      }
    }
    for (uint8_t i = 0; i < 5; ++i) lantern_card(ctx, cards[i], colors[i], area);
  } else {
    for (int8_t slot = -1; slot <= 1; ++slot)
      lantern_card(ctx, lantern_slot(slot, area), (color + slot + 3) % 3, area);
  }
  ui_text(ctx, "OFF", cx, (int16_t)(area.origin.y + area.size.h - 26), 2, lantern_color(), area.size.w - 16);
  utility_rail(ctx, bounds, UI_UP, UI_POWER, UI_DOWN, true);
#else
  // On B&W hardware (Pebble 2 Duo), Lantern is a crisp single-mode white flashlight.
  if (data->flashlight_on) {
    fill(ctx, bounds, GColorWhite, 0);
    return;
  }
  GRect area = content_area(bounds, true);
  int16_t cx = (int16_t)(area.origin.x + area.size.w / 2);
  fill(ctx, bounds, GColorBlack, 0);
  ui_text(ctx, "LANTERN", cx, 10, 2, GColorWhite, area.size.w - 8);
  fill(ctx, GRect(8, 36, area.size.w - 16, 94), GColorWhite, 6);
  ui_text(ctx, "WHITE", cx, 46, 2, GColorBlack, area.size.w - 24);
  ui_icon(ctx, UI_SUN, GPoint(cx, 92), 34, GColorBlack);
  ui_text(ctx, "OFF", cx, 144, 2, GColorWhite, area.size.w - 8);
  utility_rail(ctx, bounds, UI_NONE, UI_POWER, UI_NONE, true);
#endif
}

static int64_t best_lap(void) {
  if (s_stopwatch.lap_count == 0) {
    s_stopwatch_best_count = 0;
    s_stopwatch_best_lap = 0;
    return 0;
  }
  if (s_stopwatch_best_count == s_stopwatch.lap_count) return s_stopwatch_best_lap;
  int64_t best = s_stopwatch.laps[0];
  for (uint8_t i = 1; i < s_stopwatch.lap_count; ++i)
    if (s_stopwatch.laps[i] < best) best = s_stopwatch.laps[i];
  s_stopwatch_best_lap = best;
  s_stopwatch_best_count = s_stopwatch.lap_count;
  return best;
}
static void stopwatch_rail(GContext *ctx, GRect bounds, ScreenId screen) {
  if (screen == SCREEN_STOPWATCH_REVIEW) {
    bool multi = s_stopwatch.lap_count > 1;
    utility_rail(ctx, bounds, multi ? UI_UP : UI_NONE, UI_CHECK, multi ? UI_DOWN : UI_NONE, false);
    return;
  }
  if (s_stopwatch.running) utility_rail(ctx, bounds, UI_LAP, UI_PAUSE, UI_STOP, false);
  else utility_rail(ctx, bounds, s_stopwatch.lap_count ? UI_REVIEW : UI_NONE, UI_PLAY,
      (s_stopwatch.accumulated_ms > 0 || s_stopwatch.lap_count > 0)
          ? (screen == SCREEN_STOPWATCH_SUMMARY ? UI_RESET : UI_STOP)
          : UI_NONE,
      false);
}
static void stopwatch_time(GContext *ctx, int64_t ms, int16_t cx, int16_t y,
                            uint8_t size, GColor ink, int16_t max_width) {
  if (ms < 0) ms = 0;
  char value[32];
  ui_time(value, sizeof(value), ms, true);
  char *dot = strchr(value, '.');
  char cs[6] = ".00";
  if (dot) {
    snprintf(cs, sizeof(cs), "%s", dot);
    *dot = '\0';
  }
  ui_text(ctx, value, cx, y, size, ink, max_width);
  ui_text(ctx, cs, cx, (int16_t)(y + size * 7 + (IS_COMPACT ? 4 : 7)), 2, ink, max_width);
}
static __attribute__((noinline)) void draw_stopwatch(GContext *ctx, GRect bounds, ScreenId screen) {
  GRect area = content_area(bounds, true);
  int16_t x0 = area.origin.x, y0 = area.origin.y, w = area.size.w, cx = (int16_t)(x0 + w / 2);
  int16_t full_w = PBL_IF_ROUND_ELSE(bounds.size.w, bounds.size.w - ACTION_BAR_WIDTH);
  int64_t elapsed = stopwatch_model_elapsed(&s_stopwatch, stopwatch_now_ms());
  char value[32];
  if (screen == SCREEN_STOPWATCH_REVIEW) {
    fill(ctx, bounds, stopwatch_color(), 0);
    draw_hdr(ctx, bounds, "LAPS", cx, (int16_t)(y0 + (IS_COMPACT ? 8 : 15)), 2, GColorWhite, w - 12);
    uint8_t i = s_lap_scroll < s_stopwatch.lap_count ? s_lap_scroll : 0;
    int64_t ms = s_stopwatch.laps[i];
    int16_t dy = s_feedback == FEEDBACK_REVIEW ? s_feedback_y : 0;
    int16_t cy = (int16_t)(y0 + (PBL_IF_ROUND_ELSE(44, IS_COMPACT ? 30 : 43)) + dy);
    int16_t ch = PBL_IF_ROUND_ELSE(144, IS_COMPACT ? 104 : 130);
    fill(ctx, GRect(x0 + 8, cy, w - 16, ch), GColorWhite, PBL_IF_ROUND_ELSE(10, 5));
    snprintf(value, sizeof(value), "LAP %02u", i + 1);
    ui_text(ctx, value, cx, (int16_t)(cy + (IS_COMPACT ? 10 : 16)), 2, GColorBlack, w - 24);
    stopwatch_time(ctx, ms, cx, (int16_t)(cy + (IS_COMPACT ? 34 : 52)), PBL_IF_ROUND_ELSE(5, IS_COMPACT ? 3 : 4), GColorBlack, w - 24);
    if (ms == best_lap()) ui_text(ctx, "BEST", cx, (int16_t)(cy + ch - 24), 2, stopwatch_color(), w - 24);
    snprintf(value, sizeof(value), "%u / %u", i + 1, s_stopwatch.lap_count);
    draw_ftr(ctx, bounds, value, cx, (int16_t)(y0 + area.size.h - (IS_COMPACT ? 22 : 35)), 2, GColorWhite, w - 12);
  } else if (screen == SCREEN_STOPWATCH_SUMMARY) {
    fill(ctx, bounds, GColorWhite, 0);
    int16_t hdr_h = (int16_t)(PBL_IF_ROUND_ELSE(44, y0 + (IS_COMPACT ? 28 : 39)));
    fill(ctx, GRect(0, 0, full_w, hdr_h), stopwatch_color(), 0);
    draw_hdr(ctx, bounds, "SESSION", cx, (int16_t)(y0 + (IS_COMPACT ? 8 : 13)), 2, GColorWhite, w - 12);
    stopwatch_time(ctx, elapsed, cx, (int16_t)(hdr_h + (IS_COMPACT ? 10 : 14)), PBL_IF_ROUND_ELSE(5, IS_COMPACT ? 3 : 4), GColorBlack, w - 12);
    int16_t lap_y = (int16_t)(y0 + (IS_COMPACT ? 86 : 122));
    ui_text_align(ctx, "LAPS", x0 + (IS_COMPACT ? 8 : 15), lap_y, 2, GColorBlack, w - 20, -1);
    snprintf(value, sizeof(value), "%02u", s_stopwatch.lap_count);
    ui_text_align(ctx, value, x0 + w - (IS_COMPACT ? 8 : 17), lap_y, 2, stopwatch_color(), w - 20, 1);
    fill(ctx, GRect(x0 + 10, lap_y + (IS_COMPACT ? 20 : 27), w - 20, 3), stopwatch_color(), 0);
    ui_text(ctx, "BEST", cx, (int16_t)(lap_y + (IS_COMPACT ? 30 : 44)), 2, GColorBlack, w - 12);
    if (s_stopwatch.lap_count) ui_time(value, sizeof(value), best_lap(), true);
    else snprintf(value, sizeof(value), "--:--.--");
    ui_text(ctx, value, cx, (int16_t)(lap_y + (IS_COMPACT ? 50 : 71)), 2, stopwatch_color(), w - 12);
  } else {
    fill(ctx, bounds, GColorWhite, 0);
    int16_t hdr_h = (int16_t)(PBL_IF_ROUND_ELSE(120, y0 + (IS_COMPACT ? 66 : 96)));
    fill(ctx, GRect(0, 0, full_w, hdr_h), stopwatch_color(), 0);
    if (!s_stopwatch.running && (elapsed > 0 || s_stopwatch.lap_count > 0)) snprintf(value, sizeof(value), "PAUSED");
    else if (s_stopwatch.lap_count == STOPWATCH_MAX_LAPS) snprintf(value, sizeof(value), "CURRENT");
    else snprintf(value, sizeof(value), "LAP %02u", s_stopwatch.lap_count + 1);
    draw_hdr(ctx, bounds, value, cx, (int16_t)(y0 + (IS_COMPACT ? 6 : 12)), 2, GColorWhite, w - 12);
    int64_t current = elapsed > s_stopwatch.current_lap_start_ms ? elapsed - s_stopwatch.current_lap_start_ms : 0;
    stopwatch_time(ctx, current, cx, (int16_t)(PBL_IF_ROUND_ELSE(50, y0 + (IS_COMPACT ? 24 : 39))),
                   PBL_IF_ROUND_ELSE(5, IS_COMPACT ? 3 : 4), GColorWhite, w - 12);
    bool inserting = s_feedback == FEEDBACK_LAP;
    uint8_t max_vis = IS_COMPACT ? 2 : 3;
    uint8_t visible = inserting ? (uint8_t)(max_vis + 1) : max_vis;
    uint8_t count = s_stopwatch.lap_count > visible ? visible : s_stopwatch.lap_count;
    int64_t longest = 1, previous_longest = 1;
    int64_t best = best_lap();
    for (uint8_t row = 0; row < count; ++row) {
      int64_t lap = s_stopwatch.laps[s_stopwatch.lap_count - 1 - row];
      if (row < max_vis && lap > longest) longest = lap;
      if (row > 0 && lap > previous_longest) previous_longest = lap;
    }
    int16_t row_step = IS_COMPACT ? 28 : 30;
    int16_t dy = inserting ? (int16_t)(-row_step + row_step * (int32_t)flip_settle_progress(
      s_feedback_elapsed, s_feedback_duration) / 1000) : 0;
    int16_t foot_y = (int16_t)(bounds.size.h - (PBL_IF_ROUND_ELSE(44, IS_COMPACT ? 24 : 28)));
    if (!count) {
      int16_t mid_y = (int16_t)((hdr_h + foot_y) / 2);
      ui_icon(ctx, UI_LAP, GPoint(cx, mid_y - 12), IS_COMPACT ? 24 : 32, stopwatch_color());
      ui_text(ctx, "LAPS 00", cx, mid_y + 12, 2, stopwatch_color(), w - 12);
    }
    ui_clip_set(GRect(x0, hdr_h, w, (int16_t)(foot_y - hdr_h - 2)));
    for (uint8_t row = 0; row < count; ++row) {
      uint8_t i = s_stopwatch.lap_count - 1 - row;
      int16_t y = (int16_t)(hdr_h + 7 + row * row_step + dy);
      snprintf(value, sizeof(value), "%u", i + 1);
      ui_text_align(ctx, value, x0 + (IS_COMPACT ? 6 : 12), y, IS_COMPACT ? 1 : 2, GColorBlack, 24, -1);
      ui_time(value, sizeof(value), s_stopwatch.laps[i], true);
      ui_text_align(ctx, value, x0 + w - (IS_COMPACT ? 6 : 14), y, IS_COMPACT ? 1 : 2, GColorBlack, w - 30, 1);
      int16_t bar_max = (int16_t)(w - (IS_COMPACT ? 12 : 24));
      int64_t num = s_stopwatch.laps[i], den = longest;
      while (den > 1000000LL) { num >>= 4; den >>= 4; }
      int16_t width = den > 0 ? (int16_t)((uint32_t)bar_max * (uint32_t)num / (uint32_t)den) : 0;
      if (width > bar_max) width = bar_max;
      if (inserting && row > 0) {
        int64_t onum = s_stopwatch.laps[i], oden = previous_longest;
        while (oden > 1000000LL) { onum >>= 4; oden >>= 4; }
        int16_t old_width = oden > 0 ? (int16_t)((uint32_t)bar_max * (uint32_t)onum / (uint32_t)oden) : 0;
        int16_t progress = flip_settle_progress(s_feedback_elapsed, s_feedback_duration);
        width = mix(old_width, width, progress > 1000 ? 1000 : progress);
      }
      if (width < 5) width = 5;
      fill(ctx, GRect(x0 + (IS_COMPACT ? 6 : 12), y + (IS_COMPACT ? 13 : 19), width, 4),
           s_stopwatch.laps[i] == best ? stopwatch_color() : col_gray(GColorLightGray, GColorBlack), 0);
    }
    ui_clip_clear();
    fill(ctx, GRect(0, foot_y, full_w, bounds.size.h - foot_y), GColorBlack, 0);
    char total[32]; ui_time(total, sizeof(total), elapsed, false);
    snprintf(value, sizeof(value), PBL_IF_ROUND_ELSE("TOTAL %.20s", "T %.28s"), total);
    draw_ftr(ctx, bounds, value, cx, (int16_t)(foot_y + (IS_COMPACT ? 5 : 7)), 2, GColorWhite, w - 12);
  }
  stopwatch_rail(ctx, bounds, screen);
}

static __attribute__((noinline)) void draw_tally(GContext *ctx, GRect bounds) {
  GRect area = content_area(bounds, true);
  int16_t x0 = area.origin.x, y0 = area.origin.y, w = area.size.w, cx = (int16_t)(x0 + w / 2);
  int16_t full_w = PBL_IF_ROUND_ELSE(bounds.size.w, bounds.size.w - ACTION_BAR_WIDTH);
  GColor amber = col_c(0xFFAA00, GColorBlack);
  fill(ctx, bounds, GColorWhite, 0);
  int16_t hdr_h = (int16_t)(PBL_IF_ROUND_ELSE(44, y0 + (IS_COMPACT ? 32 : 44)));
  fill(ctx, GRect(0, 0, full_w, hdr_h), amber, 0);
  char value[24];
  snprintf(value, sizeof(value), "TALLY %u", (unsigned)(s_tally.active + 1));
  draw_hdr(ctx, bounds, value, cx, (int16_t)(y0 + (IS_COMPACT ? 9 : 15)), 2, col_c(0x000000, GColorWhite), w - 12);
  int16_t dx = s_feedback == FEEDBACK_FIELD_SWITCH ? s_feedback_y * 2 : 0;
  int16_t dy = s_feedback == FEEDBACK_FIELD ? s_feedback_y : 0;
  snprintf(value, sizeof(value), "%ld", (long)s_tally.counts[s_tally.active]);
  ui_text(ctx, value, cx + dx, (int16_t)(PBL_IF_ROUND_ELSE(94, y0 + (IS_COMPACT ? 56 : 84)) + dy),
          PBL_IF_ROUND_ELSE(7, IS_COMPACT ? 5 : 6), GColorBlack, w - 12);
  int32_t total = tally_model_total(&s_tally);
  if (total != s_tally.counts[s_tally.active]) {
    snprintf(value, sizeof(value), "ALL %ld", (long)total);
    ui_text(ctx, value, cx, (int16_t)(PBL_IF_ROUND_ELSE(178, y0 + (IS_COMPACT ? 120 : 166))),
            2, col_gray(GColorDarkGray, GColorBlack), w - 12);
  }
  int16_t dot_y = (int16_t)(PBL_IF_ROUND_ELSE(216, y0 + area.size.h - (IS_COMPACT ? 18 : 30)));
  for (uint8_t i = 0; i < TALLY_SLOT_COUNT; ++i) {
    bool active = i == s_tally.active;
    GPoint pt = GPoint(cx + (i - 1) * 16, dot_y);
    graphics_context_set_fill_color(ctx, active ? amber : col_gray(GColorLightGray, GColorWhite));
    graphics_fill_circle(ctx, pt, active ? 5 : 3);
    if (!active && !PBL_IF_COLOR_ELSE(true, false)) {
      graphics_context_set_stroke_color(ctx, GColorBlack);
      graphics_context_set_stroke_width(ctx, 1);
      graphics_draw_circle(ctx, pt, 3);
    }
  }
  utility_rail(ctx, bounds, UI_PLUS, UI_NEXT, UI_MINUS, false);
}

static __attribute__((noinline)) void draw_pomodoro(GContext *ctx, GRect bounds) {
  GRect area = content_area(bounds, true);
  int16_t y0 = area.origin.y, w = area.size.w, cx = (int16_t)(area.origin.x + w / 2);
  bool is_break = s_pomo.state == POMO_BREAK_RUNNING ||
                  s_pomo.state == POMO_BREAK_PAUSED ||
                  s_pomo.state == POMO_BREAK_DONE;
  bool is_done = s_pomo.state == POMO_WORK_DONE || s_pomo.state == POMO_BREAK_DONE;
  bool is_paused = s_pomo.state == POMO_WORK_PAUSED || s_pomo.state == POMO_BREAK_PAUSED;
  bool is_running = s_pomo.state == POMO_WORK_RUNNING || s_pomo.state == POMO_BREAK_RUNNING;
  GColor accent = is_break ? col_c(0x00AA55, GColorBlack) : col_c(0xFF0055, GColorBlack);
  fill(ctx, bounds, accent, 0);
  const char *label = is_break ? (s_pomo.is_long_break ? "LONG" : "BREAK") : "FOCUS";
  draw_hdr(ctx, bounds, label, cx, (int16_t)(y0 + (IS_COMPACT ? 6 : 14)), 2, GColorWhite, w - 12);
  int32_t remaining = is_done ? 0 : pomodoro_model_remaining(&s_pomo, time(NULL));
  if (!is_done) s_last_pomo_sec = remaining;
  int16_t dcx = PBL_IF_ROUND_ELSE(115, cx);
  int16_t dcy = PBL_IF_ROUND_ELSE(122, (int16_t)(y0 + (IS_COMPACT ? 78 : 112)));
  draw_radial_dial(ctx, GPoint(dcx, dcy), PBL_IF_ROUND_ELSE(74, IS_COMPACT ? 46 : 62),
                   IS_COMPACT ? 4 : 7, remaining, s_pomo.duration_sec,
                   is_done, is_paused ? "PAUSED" : NULL, 2, GColorBlack);
  char value[24];
  int16_t dot_y = (int16_t)(PBL_IF_ROUND_ELSE(212, y0 + area.size.h - (IS_COMPACT ? 32 : 39)));
  int16_t lbl_y = (int16_t)(y0 + area.size.h - (IS_COMPACT ? 18 : 25));
  if (pomodoro_model_alarm_error()[0] && !is_done) {
    draw_text(ctx, pomodoro_model_alarm_error(), s_font_14_bold,
              GRect(area.origin.x + 3, dot_y, w - 6, 26), GTextAlignmentCenter, GColorWhite);
  } else {
    uint8_t total_r = s_pomo.total_rounds ? s_pomo.total_rounds : 4;
    int16_t start_x = (int16_t)(dcx - (total_r - 1) * 14 / 2);
    for (uint8_t i = 0; i < total_r; ++i) {
      bool reached = (i + 1) <= s_pomo.round;
      GPoint pt = GPoint(start_x + i * 14, dot_y);
      graphics_context_set_fill_color(ctx, reached ? GColorWhite : col_gray(GColorDarkGray, GColorBlack));
      graphics_fill_circle(ctx, pt, reached ? 4 : 3);
      if (!reached && !PBL_IF_COLOR_ELSE(true, false)) {
        graphics_context_set_stroke_color(ctx, GColorWhite);
        graphics_context_set_stroke_width(ctx, 1);
        graphics_draw_circle(ctx, pt, 3);
      }
    }
    snprintf(value, sizeof(value), "R%u/%u", (unsigned)s_pomo.round, (unsigned)total_r);
    draw_ftr(ctx, bounds, value, cx, lbl_y, 2, GColorWhite, w - 12);
  }
  UiIcon up = (is_running || is_paused) ? UI_NEXT : UI_NONE;
  UiIcon sel = is_running ? UI_PAUSE : UI_PLAY;
  UiIcon dn = (is_paused || is_done) ? UI_RESET : UI_NONE;
  utility_rail(ctx, bounds, up, sel, dn, false);
}

static void draw_die_pips(GContext *ctx, GRect box, uint8_t value, uint8_t pip_r) {
  fill(ctx, box, GColorWhite, IS_COMPACT ? 6 : 9);
  int16_t q1 = box.origin.x + box.size.w / 4;
  int16_t q2 = box.origin.x + box.size.w / 2;
  int16_t q3 = box.origin.x + box.size.w * 3 / 4;
  int16_t r1 = box.origin.y + box.size.h / 4;
  int16_t r2 = box.origin.y + box.size.h / 2;
  int16_t r3 = box.origin.y + box.size.h * 3 / 4;
  graphics_context_set_fill_color(ctx, GColorBlack);
  if (value == 1 || value == 3 || value == 5) graphics_fill_circle(ctx, GPoint(q2, r2), pip_r);
  if (value >= 2) {
    graphics_fill_circle(ctx, GPoint(q1, r1), pip_r);
    graphics_fill_circle(ctx, GPoint(q3, r3), pip_r);
  }
  if (value >= 4) {
    graphics_fill_circle(ctx, GPoint(q3, r1), pip_r);
    graphics_fill_circle(ctx, GPoint(q1, r3), pip_r);
  }
  if (value == 6) {
    graphics_fill_circle(ctx, GPoint(q1, r2), pip_r);
    graphics_fill_circle(ctx, GPoint(q3, r2), pip_r);
  }
}

static __attribute__((noinline)) void draw_dice(GContext *ctx, GRect bounds) {
  GRect area = content_area(bounds, true);
  int16_t x0 = area.origin.x, y0 = area.origin.y, w = area.size.w;
  int16_t cx = PBL_IF_ROUND_ELSE(117, (int16_t)(x0 + w / 2));
  GColor purple = col_c(0xAA55FF, GColorBlack);
  fill(ctx, bounds, purple, 0);
  draw_hdr(ctx, bounds, dice_model_mode_name((DiceMode)s_dice.mode), cx,
           (int16_t)(y0 + (IS_COMPACT ? 8 : 16)), 2, GColorWhite, w - 12);
  bool rolling = s_feedback == FEEDBACK_DICE;
  uint8_t v1 = rolling ? s_dice_anim_v1 : s_dice.value1;
  uint8_t v2 = rolling ? s_dice_anim_v2 : s_dice.value2;
  int16_t dy = rolling ? s_feedback_y : 0;
  int16_t cy = (int16_t)(PBL_IF_ROUND_ELSE(130, y0 + (IS_COMPACT ? 84 : 114)) + dy);
  int16_t foot_y = (int16_t)(y0 + area.size.h - (IS_COMPACT ? 22 : 34));
  char value[20];
  if (s_dice.mode == DICE_COIN) {
    int16_t cr = PBL_IF_ROUND_ELSE(66, IS_COMPACT ? 38 : 56);
    graphics_context_set_fill_color(ctx, GColorWhite);
    graphics_fill_circle(ctx, GPoint(cx, cy), (uint16_t)cr);
    graphics_context_set_stroke_color(ctx, GColorBlack);
    graphics_context_set_stroke_width(ctx, 2);
    graphics_draw_circle(ctx, GPoint(cx, cy), (uint16_t)(cr - 6));
    ui_text(ctx, v1 ? "H" : "T", cx, (int16_t)(cy - (IS_COMPACT ? 13 : 17)), IS_COMPACT ? 4 : 5, GColorBlack, cr * 2 - 12);
    if (!rolling) draw_ftr(ctx, bounds, v1 ? "HEADS" : "TAILS", cx, foot_y, 2, GColorWhite, w - 12);
  } else if (s_dice.mode == DICE_D6) {
    int16_t sz = PBL_IF_ROUND_ELSE(118, IS_COMPACT ? 74 : 100);
    draw_die_pips(ctx, GRect(cx - sz / 2, cy - sz / 2, sz, sz), v1, PBL_IF_ROUND_ELSE(10, IS_COMPACT ? 6 : 8));
    if (!rolling) {
      snprintf(value, sizeof(value), "%u", (unsigned)v1);
      draw_ftr(ctx, bounds, value, cx, foot_y, 2, GColorWhite, w - 12);
    }
  } else if (s_dice.mode == DICE_2D6) {
    int16_t sz = PBL_IF_ROUND_ELSE(74, IS_COMPACT ? 48 : 68);
    int16_t gap = IS_COMPACT ? 6 : 8;
    int16_t lx = (int16_t)(cx - sz - gap / 2);
    draw_die_pips(ctx, GRect(lx, cy - sz / 2, sz, sz), v1, IS_COMPACT ? 4 : 6);
    draw_die_pips(ctx, GRect(lx + sz + gap, cy - sz / 2, sz, sz), v2, IS_COMPACT ? 4 : 6);
    if (!rolling) {
      snprintf(value, sizeof(value), "TOTAL %u", (unsigned)(v1 + v2));
      draw_ftr(ctx, bounds, value, cx, foot_y, 2, GColorWhite, w - 12);
    }
  } else if (s_dice.mode == DICE_D4) {
    if (s_d4_path) {
      gpath_move_to(s_d4_path, GPoint(cx, cy));
      graphics_context_set_fill_color(ctx, GColorWhite);
      gpath_draw_filled(ctx, s_d4_path);
      graphics_context_set_stroke_color(ctx, GColorBlack);
      graphics_context_set_stroke_width(ctx, 3);
      gpath_draw_outline(ctx, s_d4_path);
    }
    snprintf(value, sizeof(value), "%u", (unsigned)v1);
    ui_text(ctx, value, cx, cy, IS_COMPACT ? 4 : 5, GColorBlack, 60);
  } else if (s_dice.mode == DICE_D10) {
    if (s_d10_path) {
      gpath_move_to(s_d10_path, GPoint(cx, cy));
      graphics_context_set_fill_color(ctx, GColorWhite);
      gpath_draw_filled(ctx, s_d10_path);
#if !IS_COMPACT
      graphics_context_set_stroke_color(ctx, col_gray(GColorLightGray, GColorBlack));
      graphics_context_set_stroke_width(ctx, 1);
      graphics_draw_line(ctx, GPoint(cx, cy - 62), GPoint(cx - 24, cy + 2));
      graphics_draw_line(ctx, GPoint(cx, cy - 62), GPoint(cx + 24, cy + 2));
      graphics_draw_line(ctx, GPoint(cx - 56, cy - 14), GPoint(cx - 24, cy + 2));
      graphics_draw_line(ctx, GPoint(cx + 56, cy - 14), GPoint(cx + 24, cy + 2));
      graphics_draw_line(ctx, GPoint(cx - 24, cy + 2), GPoint(cx + 24, cy + 2));
      graphics_draw_line(ctx, GPoint(cx - 24, cy + 2), GPoint(cx, cy + 62));
      graphics_draw_line(ctx, GPoint(cx + 24, cy + 2), GPoint(cx, cy + 62));
#endif
      graphics_context_set_stroke_color(ctx, GColorBlack);
      graphics_context_set_stroke_width(ctx, 3);
      gpath_draw_outline(ctx, s_d10_path);
    }
    snprintf(value, sizeof(value), "%u", (unsigned)v1);
    uint8_t fs = IS_COMPACT ? 3 : (v1 >= 10 ? 4 : 5);
    ui_text(ctx, value, cx, (int16_t)(cy - (IS_COMPACT ? 11 : (v1 >= 10 ? 15 : 19))), fs, GColorBlack, 60);
  } else {
    if (s_d20_path) {
      gpath_move_to(s_d20_path, GPoint(cx, cy));
      graphics_context_set_fill_color(ctx, GColorWhite);
      gpath_draw_filled(ctx, s_d20_path);
#if !IS_COMPACT
      graphics_context_set_stroke_color(ctx, col_gray(GColorLightGray, GColorBlack));
      graphics_context_set_stroke_width(ctx, 1);
      GPoint t0 = GPoint(cx, cy - 34), t1 = GPoint(cx + 34, cy + 24), t2 = GPoint(cx - 34, cy + 24);
      graphics_draw_line(ctx, t0, t1); graphics_draw_line(ctx, t1, t2); graphics_draw_line(ctx, t2, t0);
      graphics_draw_line(ctx, t0, GPoint(cx, cy - 60));
      graphics_draw_line(ctx, t0, GPoint(cx + 52, cy - 30));
      graphics_draw_line(ctx, t0, GPoint(cx - 52, cy - 30));
      graphics_draw_line(ctx, t1, GPoint(cx + 52, cy - 30));
      graphics_draw_line(ctx, t1, GPoint(cx + 52, cy + 30));
      graphics_draw_line(ctx, t1, GPoint(cx, cy + 60));
      graphics_draw_line(ctx, t2, GPoint(cx - 52, cy - 30));
      graphics_draw_line(ctx, t2, GPoint(cx - 52, cy + 30));
      graphics_draw_line(ctx, t2, GPoint(cx, cy + 60));
#endif
      graphics_context_set_stroke_color(ctx, GColorBlack);
      graphics_context_set_stroke_width(ctx, 3);
      gpath_draw_outline(ctx, s_d20_path);
    }
    snprintf(value, sizeof(value), "%u", (unsigned)v1);
    ui_text(ctx, value, cx, (int16_t)(cy - (IS_COMPACT ? 10 : 14)), IS_COMPACT ? 3 : 4, GColorBlack, 56);
    if (!rolling && s_dice.mode == DICE_D20) {
      if (v1 == 20) draw_ftr(ctx, bounds, "CRIT!", cx, foot_y, 2, GColorWhite, w - 12);
      else if (v1 == 1) draw_ftr(ctx, bounds, "FUMBLE", cx, foot_y, 2, GColorWhite, w - 12);
    }
  }
  utility_rail(ctx, bounds, UI_UP, UI_DIE, UI_DOWN, false);
}

static __attribute__((noinline)) void draw_compass(GContext *ctx, GRect bounds) {
  GRect area = content_area(bounds, true);
  int16_t y0 = area.origin.y, w = area.size.w;
  int16_t cx = PBL_IF_ROUND_ELSE(117, (int16_t)(area.origin.x + w / 2));
  int16_t cy = PBL_IF_ROUND_ELSE(130, (int16_t)(y0 + (IS_COMPACT ? 84 : 114)));
  int16_t rad = PBL_IF_ROUND_ELSE(74, IS_COMPACT ? 42 : 62);
  GColor cyan = col_c(0x00AAFF, GColorWhite);
  GColor amber = col_c(0xFFAA00, GColorWhite);
  GColor coral = col_c(0xFF5555, GColorWhite);
  fill(ctx, bounds, GColorBlack, 0);
  char value[20];
  int16_t hdr_y = (int16_t)(y0 + (IS_COMPACT ? 8 : 14));
  if (s_compass_data.compass_status == CompassStatusUnavailable) {
    draw_hdr(ctx, bounds, "NO SENSOR", cx, hdr_y, 2, coral, w - 10);
  } else if (s_compass_data.compass_status == CompassStatusDataInvalid) {
    draw_hdr(ctx, bounds, "CALIBRATE", cx, hdr_y, 2, amber, w - 10);
  } else {
    int deg = compass_clockwise_degrees(s_compass_data.magnetic_heading, TRIG_MAX_ANGLE);
    snprintf(value, sizeof(value), "%s %03d", compass_cardinal_label(deg), deg);
    draw_hdr(ctx, bounds, value, cx, hdr_y, 2, GColorWhite, w - 10);
  }
  graphics_context_set_stroke_color(ctx, GColorWhite);
  graphics_context_set_stroke_width(ctx, 2);
  graphics_draw_circle(ctx, GPoint(cx, cy), (uint16_t)rad);
  for (int i = 0; i < 12; ++i) {
    int16_t r_in = (i % 3 == 0) ? (int16_t)(rad - (IS_COMPACT ? 7 : 10)) : (int16_t)(rad - (IS_COMPACT ? 4 : 6));
    GPoint p1 = GPoint(cx + r_in * s_bezel_sin[i] / 1000, cy - r_in * s_bezel_cos[i] / 1000);
    GPoint p2 = GPoint(cx + rad * s_bezel_sin[i] / 1000, cy - rad * s_bezel_cos[i] / 1000);
    graphics_context_set_stroke_width(ctx, (i % 3 == 0) ? 3 : 1);
    graphics_draw_line(ctx, p1, p2);
  }
  graphics_context_set_fill_color(ctx, cyan);
  graphics_fill_circle(ctx, GPoint(cx, (int16_t)(cy - rad - (IS_COMPACT ? 5 : 6))), 3);

  if (s_compass_data.compass_status != CompassStatusUnavailable &&
      s_compass_data.compass_status != CompassStatusDataInvalid) {
    int32_t h = s_compass_data.magnetic_heading;
    int32_t sh = sin_lookup(h), ch = cos_lookup(h);
    int16_t n_len = PBL_IF_ROUND_ELSE(58, IS_COMPACT ? 32 : 48);
    int16_t s_len = PBL_IF_ROUND_ELSE(40, IS_COMPACT ? 22 : 34);
    GPoint north = GPoint(cx + n_len * sh / TRIG_MAX_RATIO, cy - n_len * ch / TRIG_MAX_RATIO);
    GPoint south = GPoint(cx - s_len * sh / TRIG_MAX_RATIO, cy + s_len * ch / TRIG_MAX_RATIO);
    graphics_context_set_stroke_color(ctx, GColorWhite);
    graphics_context_set_stroke_width(ctx, IS_COMPACT ? 2 : 3);
    graphics_draw_line(ctx, GPoint(cx, cy), south);
    graphics_context_set_stroke_color(ctx, coral);
    graphics_context_set_stroke_width(ctx, IS_COMPACT ? 4 : 5);
    graphics_draw_line(ctx, GPoint(cx, cy), north);
  }
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_circle(ctx, GPoint(cx, cy), IS_COMPACT ? 4 : 6);

  int16_t foot_y = (int16_t)(y0 + area.size.h - (IS_COMPACT ? 22 : 30));
  if (s_compass_locked) {
    int32_t lock_a = compass_locked_screen_angle(s_compass_data.magnetic_heading,
                                                 s_compass_lock_cw_trig, TRIG_MAX_ANGLE);
    GPoint marker = GPoint(cx + rad * sin_lookup(lock_a) / TRIG_MAX_RATIO,
                           cy - rad * cos_lookup(lock_a) / TRIG_MAX_RATIO);
    graphics_context_set_fill_color(ctx, cyan);
    graphics_fill_circle(ctx, marker, 5);
    int lock_deg = (int)((int32_t)s_compass_lock_cw_trig * 360 / TRIG_MAX_ANGLE) % 360;
    snprintf(value, sizeof(value), "LOCK %03d", lock_deg);
    draw_ftr(ctx, bounds, value, cx, foot_y, 2, cyan, w - 10);
  } else if (s_compass_data.compass_status == CompassStatusDataInvalid) {
    draw_ftr(ctx, bounds, "FIG 8", cx, foot_y, 2, amber, w - 10);
  } else if (s_compass_data.compass_status == CompassStatusCalibrating) {
    draw_ftr(ctx, bounds, "REFINE", cx, foot_y, 2, amber, w - 10);
  } else if (s_compass_data.compass_status == CompassStatusCalibrated) {
    draw_ftr(ctx, bounds, "READY", cx, foot_y, 2, cyan, w - 10);
  }
  bool can_lock = s_compass_data.compass_status != CompassStatusUnavailable &&
                  s_compass_data.compass_status != CompassStatusDataInvalid;
  utility_rail(ctx, bounds, UI_NONE,
               can_lock ? (s_compass_locked ? UI_LOCK : UI_UNLOCK) : UI_NONE, UI_NONE, true);
}

static void draw_bt_rune(GContext *ctx, int16_t cx, int16_t cy, GColor color) {
  graphics_context_set_stroke_color(ctx, color);
  graphics_context_set_stroke_width(ctx, 2);
  graphics_draw_line(ctx, GPoint(cx, cy - 7), GPoint(cx, cy + 7));
  graphics_draw_line(ctx, GPoint(cx, cy - 7), GPoint(cx + 5, cy - 3));
  graphics_draw_line(ctx, GPoint(cx + 5, cy - 3), GPoint(cx - 5, cy + 4));
  graphics_draw_line(ctx, GPoint(cx, cy + 7), GPoint(cx + 5, cy + 3));
  graphics_draw_line(ctx, GPoint(cx + 5, cy + 3), GPoint(cx - 5, cy - 4));
}

static __attribute__((noinline)) void draw_phone(GContext *ctx, GRect bounds) {
  GRect area = content_area(bounds, true);
  int16_t x0 = area.origin.x, y0 = area.origin.y, w = area.size.w, cx = (int16_t)(x0 + w / 2);
  GColor emerald = col_c(0x00AA55, GColorBlack);
  GColor coral = col_c(0xFF5555, GColorBlack);
  GColor blue = col_c(0x0055FF, GColorBlack);
  GColor bg = s_phone_ringing ? coral : emerald;
  fill(ctx, bounds, bg, 0);
  draw_hdr(ctx, bounds, "FIND PHONE", cx, (int16_t)(y0 + (IS_COMPACT ? 6 : 14)), 2, GColorWhite, w - 10);

  int16_t c1_y = (int16_t)(PBL_IF_ROUND_ELSE(48, y0 + (IS_COMPACT ? 24 : 40)));
  int16_t c1_h = PBL_IF_ROUND_ELSE(102, IS_COMPACT ? 68 : 96);
  int16_t pad = PBL_IF_ROUND_ELSE(10, IS_COMPACT ? 6 : 10);
  int16_t c3_pad = PBL_IF_ROUND_ELSE(22, pad);
  fill(ctx, GRect(x0 + pad, c1_y, w - pad * 2, c1_h), GColorWhite, PBL_IF_ROUND_ELSE(10, 7));
  ui_text(ctx, s_phone_charging ? "CHARGING" : "BATTERY", cx, (int16_t)(c1_y + (IS_COMPACT ? 6 : 9)),
          IS_COMPACT ? 1 : 2, s_phone_charging ? emerald : col_gray(GColorDarkGray, GColorBlack), w - pad * 2 - 8);
  char val[24];
  if (s_phone_battery >= 0) snprintf(val, sizeof(val), "%d%%", (int)s_phone_battery);
  else snprintf(val, sizeof(val), "--%%");
  ui_text(ctx, val, cx, (int16_t)(c1_y + (PBL_IF_ROUND_ELSE(32, IS_COMPACT ? 19 : 29))),
          PBL_IF_ROUND_ELSE(5, IS_COMPACT ? 3 : 4), GColorBlack, w - pad * 2 - 8);

  int16_t bar_pad = IS_COMPACT ? 14 : 22;
  int16_t bar_w = (int16_t)(w - bar_pad * 2);
  int16_t bar_y = (int16_t)(c1_y + c1_h - (IS_COMPACT ? 18 : 25));
  int16_t bar_h = IS_COMPACT ? 10 : 14;
  fill(ctx, GRect(x0 + bar_pad, bar_y, bar_w, bar_h), col_gray(GColorLightGray, GColorBlack), 3);
#if !defined(PBL_COLOR)
  fill(ctx, GRect(x0 + bar_pad + 1, bar_y + 1, bar_w - 2, bar_h - 2), GColorWhite, 2);
#endif
  if (s_phone_battery > 0) {
    int16_t fill_w = (int16_t)(bar_w * s_phone_battery / 100);
    if (fill_w < 6) fill_w = 6;
    GColor bar_c = s_phone_battery <= 20 ? coral : s_phone_battery <= 40 ? col_c(0xFFAA00, GColorBlack) : emerald;
    fill(ctx, GRect(x0 + bar_pad, bar_y, fill_w, bar_h), bar_c, 3);
  }

  int16_t c2_y = (int16_t)(c1_y + c1_h + (IS_COMPACT ? 6 : 8));
  int16_t c2_h = PBL_IF_ROUND_ELSE(38, IS_COMPACT ? 28 : 36);
  fill(ctx, GRect(x0 + pad, c2_y, w - pad * 2, c2_h), GColorWhite, 8);
  draw_bt_rune(ctx, (int16_t)(x0 + pad + 12), (int16_t)(c2_y + c2_h / 2),
               s_bt_connected ? blue : col_gray(GColorDarkGray, GColorBlack));
  draw_text(ctx, s_bt_connected ? "LINKED" : "OFFLINE", s_font_14_bold,
            GRect(x0 + pad + 24, c2_y + (c2_h - 18) / 2, w - pad * 2 - 50, 20), GTextAlignmentLeft,
            s_bt_connected ? GColorBlack : coral);
  int16_t bars_x0 = (int16_t)(x0 + w - pad - 28);
  for (uint8_t i = 0; i < 3; ++i) {
    int16_t bh = (int16_t)((IS_COMPACT ? 4 : 6) + i * (IS_COMPACT ? 4 : 5));
    int16_t bx = (int16_t)(bars_x0 + i * (IS_COMPACT ? 7 : 8));
    int16_t by = (int16_t)(c2_y + c2_h - 6 - bh);
    fill(ctx, GRect(bx, by, 5, bh), s_bt_connected ? emerald : col_gray(GColorLightGray, GColorWhite), 1);
  }

  int16_t c3_y = (int16_t)(c2_y + c2_h + (IS_COMPACT ? 6 : 8));
  int16_t c3_h = PBL_IF_ROUND_ELSE(32, IS_COMPACT ? 26 : 30);
  bool perm_needed = s_bt_connected && is_perm_status(s_phone_status);
  if (perm_needed) {
    draw_perm_banner(ctx, GRect(x0 + c3_pad, c3_y - 2, (int16_t)(w - c3_pad * 2), IS_COMPACT ? 28 : 38));
  } else {
    fill(ctx, GRect(x0 + c3_pad, c3_y, w - c3_pad * 2, c3_h), col_c(0x000000, GColorWhite), 8);
    bool has_custom_status = s_phone_status[0] &&
                             strcmp(s_phone_status, "READY") != 0 &&
                             strcmp(s_phone_status, "WAITING") != 0;
    const char *cta = !s_bt_connected ? "NO BT LINK" :
                      (s_phone_ringing ? "RINGING!" :
                      (!s_phone_can_ring ? s_phone_status :
                      (has_custom_status ? s_phone_status : "RING PHONE")));
    bool is_ok_cta = strcmp(cta, "RING PHONE") == 0;
    GColor cta_col = !s_bt_connected ? col_c(0xFF5555, GColorBlack) :
                     (s_phone_ringing ? col_c(0xFFCC00, GColorBlack) :
                     (is_ok_cta ? col_c(0x55FFAA, GColorBlack) : col_c(0xFFFFFF, GColorBlack)));
    ui_text(ctx, cta, cx, (int16_t)(c3_y + (c3_h - (IS_COMPACT ? 7 : 14)) / 2),
            IS_COMPACT ? 1 : 2, cta_col, w - c3_pad * 2 - 8);
  }

  utility_rail(ctx, bounds, UI_REFRESH, s_phone_ringing ? UI_STOP : UI_BELL, UI_NONE, false);
}

static __attribute__((noinline)) void draw_metronome(GContext *ctx, GRect bounds) {
  GRect area = content_area(bounds, true);
  int16_t x0 = area.origin.x, y0 = area.origin.y, w = area.size.w;
  int16_t cx = PBL_IF_ROUND_ELSE(117, (int16_t)(x0 + w / 2));
  GColor teal = col_c(0x00AAAA, GColorBlack);
  GColor yellow = col_c(0xFFCC00, GColorBlack);
  fill(ctx, bounds, teal, 0);
  draw_hdr(ctx, bounds, "METRONOME", cx, (int16_t)(y0 + (IS_COMPACT ? 6 : 14)), 2, GColorWhite, w - 10);

  int16_t dy = s_feedback == FEEDBACK_FIELD ? s_feedback_y : 0;
  int16_t pad = PBL_IF_ROUND_ELSE(12, IS_COMPACT ? 6 : 10);
  int16_t card_y = (int16_t)(PBL_IF_ROUND_ELSE(54, y0 + (IS_COMPACT ? 26 : 42)) + dy);
  int16_t card_h = PBL_IF_ROUND_ELSE(112, IS_COMPACT ? 66 : 88);
  fill(ctx, GRect(x0 + pad, card_y, w - pad * 2, card_h), GColorWhite, PBL_IF_ROUND_ELSE(12, 8));
  char val[16];
  snprintf(val, sizeof(val), "%u", (unsigned)s_metro.bpm);
  ui_text(ctx, val, cx, (int16_t)(card_y + (PBL_IF_ROUND_ELSE(16, IS_COMPACT ? 10 : 13))),
          PBL_IF_ROUND_ELSE(6, IS_COMPACT ? 4 : 5), GColorBlack, w - pad * 2 - 8);
  ui_text(ctx, "BPM  4/4", cx, (int16_t)(card_y + card_h - (IS_COMPACT ? 18 : 28)),
          IS_COMPACT ? 1 : 2, col_gray(GColorDarkGray, GColorBlack), w - pad * 2 - 8);

  uint8_t active_beat = s_metro.running ? (uint8_t)((s_metro.beat + METRONOME_BEATS_PER_BAR - 1) % METRONOME_BEATS_PER_BAR) : 255;
  int16_t step = PBL_IF_ROUND_ELSE(32, IS_COMPACT ? 22 : 28);
  int16_t start_x = (int16_t)(cx - step * 3 / 2);
  int16_t dot_y = (int16_t)(PBL_IF_ROUND_ELSE(194, y0 + (IS_COMPACT ? 114 : 156)));
  for (uint8_t i = 0; i < METRONOME_BEATS_PER_BAR; ++i) {
    bool lit = (i == active_beat);
    GPoint pt = GPoint(start_x + i * step, dot_y);
    graphics_context_set_fill_color(ctx, col_c(0x000000, GColorWhite));
    graphics_fill_circle(ctx, pt, lit ? (IS_COMPACT ? 9 : 12) : (IS_COMPACT ? 6 : 9));
    if (lit) {
      graphics_context_set_fill_color(ctx, i == 0 ? col_c(0xFFCC00, GColorBlack) : col_c(0xFFFFFF, GColorBlack));
      graphics_fill_circle(ctx, pt, IS_COMPACT ? 6 : 8);
    } else if (!PBL_IF_COLOR_ELSE(true, false)) {
      graphics_context_set_fill_color(ctx, GColorBlack);
      graphics_fill_circle(ctx, pt, 4);
    }
  }

#ifdef PBL_SPEAKER
  const char *mode_lbl = metronome_model_mode_label(s_metro.mode);
#else
  const char *mode_lbl = "VIBE ONLY";
#endif
#if defined(PBL_ROUND)
  draw_ftr(ctx, bounds, mode_lbl, cx, 0, 2, yellow, w);
#else
  int16_t pill_y = (int16_t)(y0 + area.size.h - (IS_COMPACT ? 30 : 44));
  int16_t pill_h = IS_COMPACT ? 24 : 30;
  int16_t pill_pad = IS_COMPACT ? 8 : 14;
  fill(ctx, GRect(x0 + pill_pad, pill_y, w - pill_pad * 2, pill_h), col_c(0x000000, GColorWhite), 7);
  ui_text(ctx, mode_lbl, cx, (int16_t)(pill_y + (pill_h - (IS_COMPACT ? 7 : 14)) / 2),
          IS_COMPACT ? 1 : 2, yellow, w - pill_pad * 2 - 8);
#endif

  utility_rail(ctx, bounds, UI_PLUS, s_metro.running ? UI_PAUSE : UI_PLAY, UI_MINUS, false);
}

static __attribute__((noinline)) void draw_interval(GContext *ctx, GRect bounds) {
  GRect area = content_area(bounds, true);
  int16_t y0 = area.origin.y, w = area.size.w;
  int16_t cx = PBL_IF_ROUND_ELSE(117, (int16_t)(area.origin.x + w / 2));
  bool is_rest = interval_model_is_rest(&s_interval);
  bool is_done = s_interval.state == INTERVAL_COMPLETE;
  bool is_paused = interval_model_is_paused(&s_interval);
  bool is_running = interval_model_is_running(&s_interval);
  GColor accent = is_rest ? col_c(0x00AA55, GColorBlack) : col_c(0xFF5500, GColorBlack);
  fill(ctx, bounds, accent, 0);
  const char *label = is_done ? "DONE" : (is_rest ? "REST" : (s_interval.state == INTERVAL_IDLE ? "READY" : "WORK"));
  draw_hdr(ctx, bounds, label, cx, (int16_t)(y0 + (IS_COMPACT ? 6 : 14)), 2, GColorWhite, w - 12);

  char sub[28] = "";
  uint8_t sub_sz = 1;
  int32_t remaining = is_done ? 0 : interval_model_remaining(&s_interval, time(NULL));
  if (!is_done) {
    s_last_interval_sec = remaining;
    if (is_paused) { snprintf(sub, sizeof(sub), "PAUSED"); sub_sz = IS_COMPACT ? 1 : 2; }
    else if (is_rest) snprintf(sub, sizeof(sub), "WORK %u:%02u", (unsigned)(s_interval.work_sec / 60), (unsigned)(s_interval.work_sec % 60));
    else if (s_interval.round < s_interval.total_rounds) snprintf(sub, sizeof(sub), "REST %u:%02u", (unsigned)(s_interval.rest_sec / 60), (unsigned)(s_interval.rest_sec % 60));
    else snprintf(sub, sizeof(sub), "FINAL");
  }
  draw_radial_dial(ctx, GPoint(cx, PBL_IF_ROUND_ELSE(122, (int16_t)(y0 + (IS_COMPACT ? 78 : 111)))),
                   PBL_IF_ROUND_ELSE(74, IS_COMPACT ? 42 : 57), IS_COMPACT ? 4 : 6, remaining, s_interval.duration_sec,
                   is_done, sub, sub_sz, col_gray(GColorDarkGray, GColorBlack));

  char value[28];
  int16_t dot_y = (int16_t)(PBL_IF_ROUND_ELSE(212, y0 + area.size.h - (IS_COMPACT ? 32 : 39)));
  int16_t lbl_y = (int16_t)(y0 + area.size.h - (IS_COMPACT ? 18 : 25));
  if (interval_model_alarm_error()[0] && !is_done) {
    draw_text(ctx, interval_model_alarm_error(), s_font_14_bold,
              GRect(area.origin.x + 3, dot_y, w - 6, 26), GTextAlignmentCenter, GColorWhite);
  } else {
    uint8_t total_r = s_interval.total_rounds ? s_interval.total_rounds : 6;
    uint8_t dot_count = total_r <= 10 ? total_r : 10;
    int16_t spacing = dot_count > 7 ? 10 : 12;
    int16_t start_x = (int16_t)(cx - (dot_count - 1) * spacing / 2);
    uint8_t lit = total_r <= 10 ? s_interval.round
                                : (uint8_t)((s_interval.round * dot_count + total_r - 1) / total_r);
    for (uint8_t i = 0; i < dot_count; ++i) {
      bool reached = (i + 1) <= lit;
      GPoint pt = GPoint(start_x + i * spacing, dot_y);
      graphics_context_set_fill_color(ctx, reached ? GColorWhite : GColorBlack);
      graphics_fill_circle(ctx, pt, reached ? 4 : 3);
      if (!reached && !PBL_IF_COLOR_ELSE(true, false)) {
        graphics_context_set_stroke_color(ctx, GColorWhite);
        graphics_context_set_stroke_width(ctx, 1);
        graphics_draw_circle(ctx, pt, 3);
      }
    }
    snprintf(value, sizeof(value), "R%u/%u", (unsigned)s_interval.round, (unsigned)total_r);
    draw_ftr(ctx, bounds, value, cx, lbl_y, 2, GColorWhite, w - 12);
  }
  UiIcon up = (is_running || is_paused) ? UI_NEXT : UI_NONE;
  UiIcon sel = is_running ? UI_PAUSE : UI_PLAY;
  UiIcon dn = (is_paused || is_done) ? UI_RESET : UI_NONE;
  utility_rail(ctx, bounds, up, sel, dn, false);
}

static __attribute__((noinline)) void draw_tip_row(GContext *ctx, GRect r, bool active,
                                                   GColor green, GColor row_bg,
                                                   const char *lbl, const char *val) {
  fill(ctx, r, active ? green : row_bg, PBL_IF_ROUND_ELSE(8, 6));
#if !defined(PBL_COLOR)
  if (!active) {
    graphics_context_set_stroke_color(ctx, GColorBlack);
    graphics_context_set_stroke_width(ctx, 1);
    graphics_draw_round_rect(ctx, r, 6);
  }
#endif
  uint8_t l_sz = IS_COMPACT ? 1 : 2;
  uint8_t v_sz = IS_COMPACT ? 2 : 3;
  ui_text_align(ctx, lbl, r.origin.x + 8, (int16_t)(r.origin.y + (r.size.h - l_sz * 7) / 2),
                l_sz, active ? GColorWhite : col_gray(GColorDarkGray, GColorBlack), 52, -1);
  ui_text_align(ctx, val, r.origin.x + r.size.w - 8, (int16_t)(r.origin.y + (r.size.h - v_sz * 7) / 2),
                v_sz, active ? GColorWhite : GColorBlack, r.size.w - 48, 1);
}

static __attribute__((noinline)) void draw_tip(GContext *ctx, GRect bounds) {
  GRect area = content_area(bounds, true);
  int16_t x0 = area.origin.x, y0 = area.origin.y, w = area.size.w, cx = (int16_t)(x0 + w / 2);
  int16_t full_w = PBL_IF_ROUND_ELSE(bounds.size.w, bounds.size.w - ACTION_BAR_WIDTH);
  GColor green = col_c(0x55AA00, GColorBlack);
  GColor lime = col_c(0xAAFF55, GColorWhite);
  GColor row_bg = col_c(0xEEEEEE, GColorWhite);
  int16_t dy = s_feedback == FEEDBACK_FIELD ? s_feedback_y : 0;
  fill(ctx, bounds, GColorWhite, 0);
  int16_t hdr_h = (int16_t)(PBL_IF_ROUND_ELSE(42, y0 + (IS_COMPACT ? 24 : 34)));
  fill(ctx, GRect(0, 0, full_w, hdr_h), green, 0);
  draw_hdr(ctx, bounds, "TIP & SPLIT", cx, (int16_t)(y0 + (IS_COMPACT ? 6 : 11)), IS_COMPACT ? 1 : 2, GColorWhite, w - 10);

  char val[48];
  int16_t pad = PBL_IF_ROUND_ELSE(10, IS_COMPACT ? 5 : 10);
  int16_t rw = (int16_t)(w - pad * 2);
  int16_t y1 = (int16_t)(hdr_h + (IS_COMPACT ? 5 : 8));
  int16_t h1 = PBL_IF_ROUND_ELSE(40, IS_COMPACT ? 27 : 40);
  int16_t h2 = PBL_IF_ROUND_ELSE(36, IS_COMPACT ? 24 : 34);
  int16_t gap = IS_COMPACT ? 4 : 6;

  bool b_act = s_tip.active_field == TIP_FIELD_BILL;
  if (s_tip.bill_cents % 100 == 0) snprintf(val, sizeof(val), "$%ld", (long)(s_tip.bill_cents / 100));
  else snprintf(val, sizeof(val), "$%ld.%02ld", (long)(s_tip.bill_cents / 100), (long)(s_tip.bill_cents % 100));
  draw_tip_row(ctx, GRect(x0 + pad, y1 + (b_act ? dy / 2 : 0), rw, h1), b_act, green, row_bg, "BILL", val);

  bool t_act = s_tip.active_field == TIP_FIELD_TIP;
  snprintf(val, sizeof(val), "%u%%", (unsigned)s_tip.tip_pct);
  draw_tip_row(ctx, GRect(x0 + pad, y1 + h1 + gap + (t_act ? dy / 2 : 0), rw, h2), t_act, green, row_bg, "TIP", val);

  bool s_act = s_tip.active_field == TIP_FIELD_SPLIT;
  snprintf(val, sizeof(val), "/ %u", (unsigned)s_tip.split_count);
  draw_tip_row(ctx, GRect(x0 + pad, y1 + h1 + h2 + gap * 2 + (s_act ? dy / 2 : 0), rw, h2), s_act, green, row_bg, "SPLIT", val);

  int32_t tip_c = tip_model_tip_cents(&s_tip);
  int32_t tot_c = s_tip.bill_cents + tip_c;
  int32_t ea_c = tip_model_per_person_cents(&s_tip);
  int16_t tot_y = (int16_t)(y1 + h1 + h2 * 2 + gap * 3 + (PBL_IF_ROUND_ELSE(4, IS_COMPACT ? 2 : 6)));
  int16_t tot_h = PBL_IF_ROUND_ELSE(32, IS_COMPACT ? 42 : 48);
  int16_t tot_pad = PBL_IF_ROUND_ELSE(24, pad);
  fill(ctx, GRect(x0 + tot_pad, tot_y, w - tot_pad * 2, tot_h), GColorBlack, 8);
  snprintf(val, sizeof(val), "$%ld.%02ld EA", (long)(ea_c / 100), (long)(ea_c % 100));
  ui_text(ctx, val, cx, (int16_t)(tot_y + (PBL_IF_ROUND_ELSE(9, IS_COMPACT ? 5 : 7))), 2, lime, w - tot_pad * 2 - 8);
#if defined(PBL_ROUND)
  snprintf(val, sizeof(val), "TOT $%ld.%02ld", (long)(tot_c / 100), (long)(tot_c % 100));
  draw_ftr(ctx, bounds, val, cx, 0, 2, GColorDarkGray, w);
#elif IS_COMPACT
  snprintf(val, sizeof(val), "TOT $%ld.%02ld", (long)(tot_c / 100), (long)(tot_c % 100));
  ui_text(ctx, val, cx, (int16_t)(tot_y + 26), 1, GColorWhite, w - tot_pad * 2 - 8);
#else
  snprintf(val, sizeof(val), "TIP $%ld.%02ld · TOT $%ld.%02ld",
           (long)(tip_c / 100), (long)(tip_c % 100), (long)(tot_c / 100), (long)(tot_c % 100));
  draw_text(ctx, val, s_font_14_bold, GRect(x0 + tot_pad + 2, tot_y + 26, w - tot_pad * 2 - 4, 18),
            GTextAlignmentCenter, GColorLightGray);
#endif

  utility_rail(ctx, bounds, UI_PLUS, UI_NEXT, UI_MINUS, false);
}

static int16_t world_clock_home_offset_min(time_t now) {
  if (clock_is_timezone_set()) {
    struct tm *lt = localtime(&now);
    if (lt) return (int16_t)(lt->tm_gmtoff / 60);
  }
  return s_settings.wc_offset_min[0];
}

static void world_clock_select_city(uint8_t next_sel, int8_t dir) {
  if (next_sel >= FLIP_WC_CITY_COUNT || next_sel == s_wc.selected) return;
  s_wc_prev_sel = s_wc.selected;
  s_wc.selected = next_sel;
  s_persist_dirty |= DIRTY_WC;
  feedback_start(FEEDBACK_WC, 220, dir);
}

static __attribute__((noinline)) void draw_world_clock(GContext *ctx, GRect bounds) {
  GRect area = content_area(bounds, true);
  int16_t x0 = area.origin.x, y0 = area.origin.y, w = area.size.w, cx = (int16_t)(x0 + w / 2);
  GColor bg = col_c(0x0055AA, GColorBlack);
  GColor sub_bg = col_c(0x003377, GColorBlack);
  GColor sub_txt = col_c(0xAACCFF, GColorWhite);
  GColor amber = col_c(0xFFAA00, GColorBlack);
  time_t now = time(NULL);
  s_last_wc_min = (int32_t)(now / 60);
  int16_t home_off = world_clock_home_offset_min(now);

  fill(ctx, bounds, bg, 0);
  draw_hdr(ctx, bounds, "WORLD CLOCK", cx, (int16_t)(y0 + (IS_COMPACT ? 6 : 14)), IS_COMPACT ? 1 : 2, GColorWhite, w - 10);

  uint8_t sel = s_wc.selected < FLIP_WC_CITY_COUNT ? s_wc.selected : 0;
  uint8_t prev_sel = s_wc_prev_sel < FLIP_WC_CITY_COUNT ? s_wc_prev_sel : sel;

  int16_t p = 1000;
  if (s_feedback == FEEDBACK_WC && s_feedback_duration > 0 && prev_sel != sel) {
    uint16_t t = (uint16_t)((uint32_t)s_feedback_elapsed * 1000 / s_feedback_duration);
    if (t > 1000) t = 1000;
    int16_t cubic = flip_ease_out_cubic(t);
    int16_t back = flip_ease_out_back(t);
    p = (int16_t)((cubic * 2 + back) / 3);
  } else {
    prev_sel = sel;
  }

  const int16_t big_h = WC_BIG_H, small_h = WC_SMALL_H, gap = WC_GAP;
  int16_t card_h[FLIP_WC_CITY_COUNT], card_y[FLIP_WC_CITY_COUNT];
  int16_t cur_y = WC_TOP_Y;
  for (uint8_t i = 0; i < FLIP_WC_CITY_COUNT; ++i) {
    int16_t from_h = (i == prev_sel) ? big_h : small_h;
    int16_t to_h = (i == sel) ? big_h : small_h;
    int16_t h = (int16_t)(from_h + (int32_t)(to_h - from_h) * p / 1000);
    if (h < small_h - 4) h = small_h - 4;
    if (h > big_h + 5) h = big_h + 5;
    card_h[i] = h;
    card_y[i] = cur_y;
    cur_y = (int16_t)(cur_y + h + gap);
  }

  int16_t pad = IS_COMPACT ? 5 : 10;
  char val[24], off_buf[16];
  for (uint8_t i = 0; i < FLIP_WC_CITY_COUNT; ++i) {
    WorldClockView v;
    world_clock_compute(now, home_off, s_settings.wc_offset_min[i], s_wc.scrub_hours, &v);
    int16_t ry = card_y[i], rh = card_h[i];
    int32_t exp = (int32_t)(rh - small_h) * 1000 / (big_h - small_h);
    if (exp < 0) exp = 0;
    if (exp > 1000) exp = 1000;

    bool is_white = (i == sel && p >= 250) || (i == prev_sel && p < 250);
    int16_t row_pad = PBL_IF_ROUND_ELSE((i == 2 ? 26 : pad), pad);
    GRect card = GRect(x0 + row_pad, ry, w - row_pad * 2, rh);
    fill(ctx, card, is_white ? GColorWhite : sub_bg, is_white ? 10 : 8);
#if !defined(PBL_COLOR)
    if (!is_white) {
      graphics_context_set_stroke_color(ctx, GColorWhite);
      graphics_context_set_stroke_width(ctx, 1);
      graphics_draw_round_rect(ctx, card, 6);
    }
#endif
    ui_clip_set(card);

    int16_t label_y = (int16_t)(ry + (IS_COMPACT ? 3 : 5) + 4 * (1000 - exp) / 1000);
    draw_text(ctx, s_settings.wc_label[i], s_font_14_bold,
              GRect(card.origin.x + 8, label_y, card.size.w - 48, 18), GTextAlignmentLeft,
              is_white ? bg : sub_txt);

    snprintf(val, sizeof(val), "%02u:%02u", (unsigned)v.hour24, (unsigned)v.minute);
    if (exp >= 550) {
      world_clock_format_offset(v.diff_min, off_buf, sizeof(off_buf));
      ui_text_align(ctx, off_buf, card.origin.x + card.size.w - 8, (int16_t)(ry + (IS_COMPACT ? 6 : 9)),
                    1, is_white ? col_gray(GColorDarkGray, GColorBlack) : sub_txt, 46, 1);
      int16_t time_y = (int16_t)(ry + (PBL_IF_ROUND_ELSE(30, IS_COMPACT ? 22 : 33)) + (1000 - exp) * 6 / 1000);
      ui_text(ctx, val, cx, time_y, PBL_IF_ROUND_ELSE(5, IS_COMPACT ? 3 : 4), is_white ? GColorBlack : GColorWhite, card.size.w - 10);
      if (rh >= (IS_COMPACT ? 58 : 78)) {
        int16_t sub_y = (int16_t)(ry + rh - (IS_COMPACT ? 14 : 20));
        if (s_wc.scrubbing) {
          if (s_wc.scrub_hours == 0) snprintf(val, sizeof(val), "SCRUB LIVE");
          else snprintf(val, sizeof(val), "SCRUB %+dH", (int)s_wc.scrub_hours);
          ui_text(ctx, val, cx, sub_y, 1, amber, card.size.w - 10);
        } else {
          snprintf(val, sizeof(val), "%s - %s", world_clock_wday_name(v.wday),
                   v.is_day ? "DAY" : "NIGHT");
          ui_text(ctx, val, cx, sub_y, 1,
                  is_white ? col_gray(GColorDarkGray, GColorBlack) : sub_txt, card.size.w - 10);
        }
      }
    } else {
      int16_t time_y = (int16_t)(ry + (rh - (IS_COMPACT ? 7 : 14)) / 2);
      ui_text_align(ctx, val, card.origin.x + card.size.w - 7, time_y, IS_COMPACT ? 1 : 2,
                    is_white ? GColorBlack : GColorWhite, 64, 1);
    }

    ui_clip_clear();
  }

  utility_rail(ctx, bounds, s_wc.scrubbing ? UI_PLUS : UI_UP,
               UI_CLOCK, s_wc.scrubbing ? UI_MINUS : UI_DOWN, false);
}

static void canvas_update(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);
  ScreenLayerData *data = screen_layer_data(layer);
  switch (data->screen) {
    case SCREEN_PREVIEW: draw_preview(ctx, bounds, data->tile); break;
    case SCREEN_TIMER_MENU: draw_timer_menu(ctx, bounds); break;
    case SCREEN_TIMER_CUSTOM_MIN:
    case SCREEN_TIMER_CUSTOM_SEC: draw_custom(ctx, bounds, data->screen); break;
    case SCREEN_TIMER_LIVE: draw_timer_live(ctx, bounds); break;
    case SCREEN_TIMER_DONE: draw_timer_done(ctx, bounds); break;
    case SCREEN_FLASHLIGHT: draw_flashlight(ctx, bounds, data); break;
    case SCREEN_STOPWATCH:
    case SCREEN_STOPWATCH_REVIEW:
    case SCREEN_STOPWATCH_SUMMARY: draw_stopwatch(ctx, bounds, data->screen); break;
    case SCREEN_TALLY: draw_tally(ctx, bounds); break;
    case SCREEN_POMODORO: draw_pomodoro(ctx, bounds); break;
    case SCREEN_DICE: draw_dice(ctx, bounds); break;
    case SCREEN_COMPASS: draw_compass(ctx, bounds); break;
    case SCREEN_PHONE: draw_phone(ctx, bounds); break;
    case SCREEN_METRONOME: draw_metronome(ctx, bounds); break;
    case SCREEN_INTERVAL: draw_interval(ctx, bounds); break;
    case SCREEN_TIP: draw_tip(ctx, bounds); break;
    case SCREEN_WORLD_CLOCK: draw_world_clock(ctx, bounds); break;
  }
}

static void activate_timer(void) {
  if (s_timer.state == TIMER_RUNNING || s_timer.state == TIMER_PAUSED) {
    enter_screen(SCREEN_TIMER_LIVE);
  } else if (s_timer.state == TIMER_EXPIRED) {
    if (!s_timer.alerted) {
      s_timer_return = SCREEN_TIMER_MENU;
      enter_screen(SCREEN_TIMER_DONE);
      start_timer_alert();
      timer_model_mark_alerted(&s_timer);
    } else {
      enter_screen(SCREEN_TIMER_DONE);
    }
  } else {
    s_menu_row = 0;
    enter_screen(SCREEN_TIMER_MENU);
  }
}

static void interval_event_foreground(IntervalEvent evt) {
  if (evt == INTERVAL_EVT_NONE) return;
  if (s_exiting) { s_exiting = false; cancel_motion(); }
  s_tile = TILE_INTERVAL;
  if (evt == INTERVAL_EVT_COMPLETE) {
    bool should_alert = !s_interval.alerted;
    enter_screen(SCREEN_INTERVAL);
    if (should_alert) {
      start_timer_alert();
      interval_model_mark_alerted(&s_interval);
    }
  } else {
    bool to_work = evt == INTERVAL_EVT_TO_WORK;
    if (s_screen != SCREEN_INTERVAL) enter_screen(SCREEN_INTERVAL);
    else if (s_canvas) layer_mark_dirty(s_canvas);
    vibes_double_pulse();
    speaker_play_interval_cue(to_work);
    schedule_refresh();
  }
}

static void pomo_expired_foreground(void) {
  if (s_exiting) { s_exiting = false; cancel_motion(); }
  s_tile = TILE_POMODORO;
  bool should_alert = !s_pomo.alerted;
  enter_screen(SCREEN_POMODORO);
  if (should_alert) {
    start_timer_alert();
    pomodoro_model_mark_alerted(&s_pomo);
  }
}

static void dice_roll_start(int8_t direction) {
  dice_model_roll(&s_dice);
  s_dice_anim_v1 = s_dice.value1;
  s_dice_anim_v2 = s_dice.value2;
  feedback_start(FEEDBACK_DICE, 240, direction);
}

static void activate_tile(void) {
  if (s_tile == TILE_TIMER) {
    activate_timer();
  } else if (s_tile == TILE_FLASHLIGHT) {
    s_flashlight_on = true;
    enter_screen(SCREEN_FLASHLIGHT);
  } else if (s_tile == TILE_STOPWATCH) {
    enter_screen(SCREEN_STOPWATCH);
  } else if (s_tile == TILE_TALLY) {
    enter_screen(SCREEN_TALLY);
  } else if (s_tile == TILE_POMODORO) {
    pomodoro_model_reconcile(&s_pomo, time(NULL));
    if ((s_pomo.state == POMO_WORK_DONE || s_pomo.state == POMO_BREAK_DONE) && !s_pomo.alerted) {
      pomo_expired_foreground();
    } else {
      enter_screen(SCREEN_POMODORO);
    }
  } else if (s_tile == TILE_DICE) {
    enter_screen(SCREEN_DICE);
    dice_roll_start(1);
  } else if (s_tile == TILE_COMPASS) {
    enter_screen(SCREEN_COMPASS);
  } else if (s_tile == TILE_PHONE) {
    enter_screen(SCREEN_PHONE);
    if (s_bt_connected) send_watch_request(MESSAGE_KEY_PhoneAction, 2);
  } else if (s_tile == TILE_METRONOME) {
    enter_screen(SCREEN_METRONOME);
  } else if (s_tile == TILE_INTERVAL) {
    IntervalEvent evt = interval_model_reconcile(&s_interval, time(NULL));
    if (evt == INTERVAL_EVT_COMPLETE || (s_interval.state == INTERVAL_COMPLETE && !s_interval.alerted)) {
      interval_event_foreground(INTERVAL_EVT_COMPLETE);
    } else {
      enter_screen(SCREEN_INTERVAL);
    }
  } else if (s_tile == TILE_TIP) {
    enter_screen(SCREEN_TIP);
  } else if (s_tile == TILE_WORLD_CLOCK) {
    enter_screen(SCREEN_WORLD_CLOCK);
  } else if (s_tile >= TILE_COUNT && s_tile < TILE_TOTAL_COUNT) {
    uint8_t slot = (uint8_t)(s_tile - TILE_COUNT);
    light_enable_interaction();
    if (!s_bt_connected) {
      s_custom_launching = false;
      snprintf(s_custom_status, sizeof(s_custom_status), "NO BT LINK");
      s_custom_status_until_ms = stopwatch_now_ms() + 2600;
    } else if (send_watch_request(MESSAGE_KEY_LaunchCustomApp, (int32_t)slot)) {
      vibes_short_pulse();
      s_custom_status_until_ms = stopwatch_now_ms() + 2600;
      if (!s_custom_perm_needed) {
        s_custom_status[0] = '\0';
        s_custom_launching = true;
        start_preview_motion(MOTION_CUSTOM_LAUNCH, FLIP_LINGER_SNAP_MS);
      }
    } else {
      s_custom_launching = false;
      snprintf(s_custom_status, sizeof(s_custom_status), "BUSY");
      s_custom_status_until_ms = stopwatch_now_ms() + 2600;
    }
    s_dwell_suppressed = true;
    if (s_canvas) layer_mark_dirty(s_canvas);
  } else {
    enter_screen(SCREEN_WORLD_CLOCK);
  }
}

static void dwell_tick(void *context) {
  s_dwell_timer = NULL;
  uint16_t generation = (uint16_t)(uintptr_t)context;
  if (generation == s_dwell_generation && s_screen == SCREEN_PREVIEW && !s_dwell_suppressed) {
    start_preview_motion(MOTION_LINGER_TUG, flip_linger_tug_duration(s_settings.linger_ms));
  }
}

static void start_preview_dwell(void) {
  stop_app_timer(&s_dwell_timer);
  ++s_dwell_generation;
  if (s_screen == SCREEN_PREVIEW && !s_dwell_suppressed) {
    uint16_t tug_ms = flip_linger_tug_duration(s_settings.linger_ms);
    uint16_t wait_ms = s_settings.linger_ms > tug_ms ? (uint16_t)(s_settings.linger_ms - tug_ms) : 1;
    s_dwell_timer = app_timer_register(wait_ms, dwell_tick,
                                       (void *)(uintptr_t)s_dwell_generation);
  }
}

static bool stopwatch_screen(void) {
  return s_screen == SCREEN_STOPWATCH || s_screen == SCREEN_STOPWATCH_REVIEW ||
         s_screen == SCREEN_STOPWATCH_SUMMARY;
}

static void timer_expired_foreground(void) {
  if (s_screen != SCREEN_TIMER_DONE) {
    if (!s_exiting && s_screen != SCREEN_PREVIEW && s_screen != SCREEN_TIMER_MENU) {
      s_timer_return = s_screen;
      s_timer_return_tile = s_tile;
    } else {
      s_timer_return = SCREEN_TIMER_MENU;
      s_timer_return_tile = TILE_TIMER;
    }
  }
  // An alarm delivered during the departure belongs on screen, not behind an exit.
  if (s_exiting) { s_exiting = false; cancel_motion(); }
  s_tile = TILE_TIMER;
  bool should_alert = !s_timer.alerted;
  enter_screen(SCREEN_TIMER_DONE);
  if (should_alert) {
    start_timer_alert();
    timer_model_mark_alerted(&s_timer);
  }
}

static bool pomo_running(void) {
  return s_pomo.state == POMO_WORK_RUNNING || s_pomo.state == POMO_BREAK_RUNNING;
}

static void refresh_tick(void *context) {
  s_refresh_timer = NULL;
  time_t now = time(NULL);
  int64_t now_ms = stopwatch_now_ms();
  TimerRunState timer_before = (TimerRunState)s_timer.state;
  timer_model_reconcile(&s_timer, now);
  if (timer_before == TIMER_RUNNING && s_timer.state == TIMER_EXPIRED) {
    timer_expired_foreground();
    return;
  }
  bool pomo_was_running = pomo_running();
  pomodoro_model_reconcile(&s_pomo, now);
  if (pomo_was_running && (s_pomo.state == POMO_WORK_DONE || s_pomo.state == POMO_BREAK_DONE)) {
    pomo_expired_foreground();
    return;
  }
  IntervalEvent iv_evt = interval_model_reconcile(&s_interval, now);
  if (iv_evt != INTERVAL_EVT_NONE) {
    interval_event_foreground(iv_evt);
    return;
  }
  bool dirty = false;
  if (s_screen == SCREEN_STOPWATCH && s_stopwatch.running) {
    dirty = true;
  } else if (s_screen == SCREEN_TIMER_LIVE && timer_model_remaining(&s_timer, now) != s_last_timer_sec) {
    dirty = true;
  } else if (s_screen == SCREEN_POMODORO && pomodoro_model_remaining(&s_pomo, now) != s_last_pomo_sec) {
    dirty = true;
  } else if (s_screen == SCREEN_INTERVAL && interval_model_remaining(&s_interval, now) != s_last_interval_sec) {
    dirty = true;
  } else if (s_screen == SCREEN_WORLD_CLOCK && (int32_t)(now / 60) != s_last_wc_min) {
    dirty = true;
  }
  if (s_error_until_ms > 0 && now_ms >= s_error_until_ms) {
    s_error_until_ms = 0;
    dirty = true;
  }
  if (dirty && s_canvas) layer_mark_dirty(s_canvas);
  schedule_refresh();
}

static void schedule_refresh(void) {
  stop_app_timer(&s_refresh_timer);
  if (!s_in_focus || s_exiting) return;
  uint32_t delay = 0;
  int64_t now_ms = stopwatch_now_ms();
  if (s_screen == SCREEN_STOPWATCH && s_stopwatch.running) {
    delay = 50;
  } else if ((s_screen == SCREEN_TIMER_LIVE && s_timer.state == TIMER_RUNNING) ||
             (s_timer.state == TIMER_RUNNING && !s_timer.alarm_armed) ||
             (s_screen == SCREEN_POMODORO && pomo_running()) ||
             (pomo_running() && !s_pomo.alarm_armed) ||
             (s_screen == SCREEN_INTERVAL && interval_model_is_running(&s_interval)) ||
             (interval_model_is_running(&s_interval) && !s_interval.alarm_armed)) {
    delay = 250;
  } else if (s_screen == SCREEN_WORLD_CLOCK) {
    time_t now = time(NULL);
    delay = (uint32_t)((60 - (now % 60)) * 1000);
    if (delay < 250) delay = 250;
  } else if (s_error_until_ms > now_ms) {
    int64_t rem = s_error_until_ms - now_ms;
    delay = rem < 1 ? 1 : (uint32_t)rem;
  }
  if (delay) s_refresh_timer = app_timer_register(delay, refresh_tick, NULL);
}

static void cancel_motion(void) {
  stop_app_timer(&s_motion_timer);
  if (!s_canvas || !s_previous_canvas || !s_previous_clip) return;
  GRect bounds = layer_get_bounds(window_get_root_layer(s_window));
  layer_set_frame(s_canvas, bounds);
  layer_set_frame(s_previous_clip, bounds);
  layer_set_frame(s_previous_canvas, bounds);
  layer_set_hidden(s_previous_clip, true);
  layer_insert_below_sibling(s_previous_clip, s_canvas);
  s_motion_kind = MOTION_NONE;
  s_motion_has_previous = false;
  s_launch_reveal = false;
  layer_mark_dirty(s_canvas);
}

static void complete_motion(void) {
  if (s_exiting) { complete_exit(); return; }
  MotionKind finished = s_motion_kind;
  if (finished == MOTION_LINGER_TUG && s_screen == SCREEN_PREVIEW && !s_dwell_suppressed) {
    // Transition directly into launch sweep with zero 1-frame reset to x=0.
    stop_app_timer(&s_motion_timer);
    s_linger_snapping = true;
    activate_tile();
    s_linger_snapping = false;
    return;
  }
  cancel_motion();
  if ((finished == MOTION_POGO || finished == MOTION_RETURN_CAROUSEL) &&
      s_screen == SCREEN_PREVIEW) {
    if (s_entry_active && !s_entry_timer) {
      entry_anim_tick(NULL);
    }
    if (finished == MOTION_POGO && !s_dwell_suppressed) {
      start_preview_dwell();
    }
  }
}

static void start_preview_motion(MotionKind kind, uint16_t duration) {
  cancel_motion();
  if (kind == MOTION_LINGER_TUG) stop_entry_anim();
  s_motion_kind = kind;
  s_motion_duration = duration;
  s_motion_elapsed = 0;
  s_motion_has_previous = false;
  s_motion_started = stopwatch_now_ms();
  motion_tick(NULL);
}

static void motion_tick(void *context) {
  s_motion_timer = NULL;
  if (!s_canvas || !s_previous_canvas || s_motion_kind == MOTION_NONE) return;
  int64_t elapsed = stopwatch_now_ms() - s_motion_started;
  // Phone clock corrections must never turn a short animation into a long wait.
  if (elapsed < s_motion_elapsed) {
    complete_motion();
    return;
  }
  s_motion_elapsed = elapsed < 0 ? 0 : elapsed > s_motion_duration ? s_motion_duration : elapsed;
  if (s_motion_elapsed >= s_motion_duration) {
    complete_motion();
    return;
  }
  GRect bounds = layer_get_bounds(window_get_root_layer(s_window));
  if (s_motion_kind == MOTION_EXIT) {
    int32_t remaining = 1000 - (int32_t)s_motion_elapsed * 1000 / s_motion_duration;
    int32_t progress = 1000 - remaining * remaining / 1000 * remaining / 1000;
    layer_set_frame(s_canvas, GRect(bounds.size.w * progress / 1000, 0,
                                    bounds.size.w, bounds.size.h));
  } else if (s_motion_kind == MOTION_SLIDE) {
    int32_t remaining = 1000 - (int32_t)s_motion_elapsed * 1000 / s_motion_duration;
    int32_t progress = 1000 - remaining * remaining / 1000 * remaining / 1000;
    int16_t travel = bounds.size.h * progress / 1000;
    layer_set_frame(s_canvas, GRect(0, s_motion_direction * (bounds.size.h - travel),
                                    bounds.size.w, bounds.size.h));
    if (s_motion_has_previous)
      layer_set_frame(s_previous_canvas, GRect(0, -s_motion_direction * travel,
                                               bounds.size.w, bounds.size.h));
  } else if (s_motion_kind == MOTION_PUNCH) {
    int16_t width = flip_punch_width(s_motion_elapsed, bounds.size.w);
    layer_set_frame(s_previous_clip, GRect(0, 0, width, bounds.size.h));
    layer_set_hidden(s_previous_clip, width == 0);
    layer_mark_dirty(s_previous_canvas);
  } else if (s_motion_kind == MOTION_LINGER_SNAP) {
    int16_t width = flip_linger_wipe_width(s_motion_elapsed, bounds.size.w);
    layer_set_frame(s_previous_clip, GRect(0, 0, width, bounds.size.h));
    layer_set_hidden(s_previous_clip, width == 0);
    layer_mark_dirty(s_previous_canvas);
  } else if (s_motion_kind == MOTION_RETURN_CAROUSEL) {
    int16_t rx = flip_return_reveal_x(s_motion_elapsed, bounds.size.w);
    int16_t rem_w = bounds.size.w - rx;
    layer_set_frame(s_previous_clip, GRect(rx, 0, rem_w, bounds.size.h));
    layer_set_frame(s_previous_canvas, GRect(-rx, 0, bounds.size.w, bounds.size.h));
    layer_set_hidden(s_previous_clip, rem_w <= 0);
    layer_mark_dirty(s_canvas);
    layer_mark_dirty(s_previous_canvas);
  } else {
    layer_mark_dirty(s_canvas);
  }
  s_motion_timer = app_timer_register(flip_motion_next_delay(s_motion_elapsed, s_motion_duration),
                                      motion_tick, NULL);
}

static void start_motion(ScreenId old_screen, TileId old_tile, int8_t direction) {
  s_custom_launching = false;
  cancel_motion();
  ScreenLayerData *old_data = screen_layer_data(s_previous_canvas);
  *old_data = *screen_layer_data(s_canvas);
  old_data->screen = old_screen;
  old_data->tile = old_tile;
  ScreenLayerData *new_data = screen_layer_data(s_canvas);
  new_data->screen = s_screen;
  new_data->tile = s_tile;
  new_data->flashlight_on = s_flashlight_on;
  new_data->lantern_color = s_lantern_color;
  s_motion_old_tile = old_tile;
  s_motion_has_previous = true;
  s_motion_direction = direction < 0 ? -1 : 1;
  s_motion_elapsed = 0;
  if (old_screen == SCREEN_PREVIEW && s_screen == SCREEN_PREVIEW) {
    s_motion_kind = MOTION_POGO;
    s_motion_duration = FLIP_POGO_MS;
    start_entry_anim(s_tile, 115);
  } else if (old_screen == SCREEN_PREVIEW && s_linger_snapping) {
    stop_entry_anim();
    s_motion_kind = MOTION_LINGER_SNAP;
    s_motion_duration = FLIP_LINGER_SNAP_MS;
    layer_insert_above_sibling(s_previous_clip, s_canvas);
    layer_set_hidden(s_previous_clip, false);
  } else if (old_screen != SCREEN_PREVIEW && s_screen == SCREEN_PREVIEW) {
    s_motion_kind = MOTION_RETURN_CAROUSEL;
    s_motion_duration = FLIP_RETURN_CAROUSEL_MS;
    start_entry_anim(s_tile, 90);
    layer_insert_above_sibling(s_previous_clip, s_canvas);
    layer_set_hidden(s_previous_clip, false);
  } else if (old_screen == SCREEN_PREVIEW || direction >= 0) {
    s_motion_kind = MOTION_PUNCH;
    s_motion_duration = FLIP_PUNCH_MS;
    layer_insert_above_sibling(s_previous_clip, s_canvas);
    layer_set_hidden(s_previous_clip, false);
  } else {
    s_motion_kind = MOTION_SLIDE;
    s_motion_duration = 165;
    layer_set_hidden(s_previous_clip, false);
  }
  s_motion_started = stopwatch_now_ms();
  layer_mark_dirty(s_previous_canvas);
  layer_mark_dirty(s_canvas);
  motion_tick(NULL);
}

static void start_launch_motion(void) {
  cancel_motion();
  if (s_screen != SCREEN_PREVIEW) return; // An alarm must be visible immediately.
  s_motion_kind = MOTION_POGO;
  s_motion_duration = FLIP_POGO_MS;
  s_motion_direction = flip_launch_motion_direction(s_forward_button, BUTTON_ID_UP);
  s_motion_elapsed = 0;
  s_motion_started = stopwatch_now_ms();
  start_entry_anim(s_tile, 115);
  s_launch_reveal = true;
  motion_tick(NULL);
}

static void clear_pressed_buttons(void) {
  memset(s_direction_pressed_here, 0, sizeof(s_direction_pressed_here));
  stop_app_timer(&s_rail_timer);
  s_rail_held_mask = 0;
  s_rail_release_ms[0] = s_rail_release_ms[1] = s_rail_release_ms[2] = 0;
}

static void enter_screen_direction(ScreenId screen, int8_t direction) {
  ScreenId old_screen = s_screen;
  TileId old_tile = s_tile;
  stop_app_timer(&s_dwell_timer);
  ++s_dwell_generation;
  stop_app_timer(&s_refresh_timer);
  stop_app_timer(&s_feedback_timer);
  s_feedback = FEEDBACK_NONE;
  s_feedback_y = 0;
  s_last_timer_sec = -1;
  s_last_pomo_sec = -1;
  s_last_interval_sec = -1;
  s_last_wc_min = -1;
  if (old_screen != screen) {
    flush_dirty_persist();
    clear_pressed_buttons();
    if (screen != SCREEN_PREVIEW) stop_entry_anim();
  }
  if ((s_screen == SCREEN_TIMER_DONE && screen != SCREEN_TIMER_DONE) ||
      (s_screen == SCREEN_POMODORO && screen != SCREEN_POMODORO) ||
      (s_screen == SCREEN_INTERVAL && screen != SCREEN_INTERVAL)) {
    stop_timer_alert();
  }
  if (s_screen == SCREEN_FLASHLIGHT && screen != SCREEN_FLASHLIGHT) {
    flashlight_release(); s_flashlight_on = false;
  }
  if (s_screen == SCREEN_COMPASS && screen != SCREEN_COMPASS) {
    compass_disable();
  }
  if (s_screen == SCREEN_DICE && screen != SCREEN_DICE) {
    dice_accel_disable();
  }
  if (s_screen == SCREEN_METRONOME && screen != SCREEN_METRONOME) {
    metronome_stop();
  }
  s_screen = screen;
  if (screen == SCREEN_FLASHLIGHT) {
    if (s_flashlight_on) flashlight_apply();
  }
  if (screen == SCREEN_COMPASS) {
    compass_enable();
  }
  if (screen == SCREEN_DICE) {
    dice_accel_enable();
  }
  touch_sync();
  if (screen == SCREEN_PREVIEW) start_preview_dwell();
  if (s_canvas && old_screen != screen) start_motion(old_screen, old_tile, direction);
  else if (s_canvas) {
    ScreenLayerData *data = screen_layer_data(s_canvas);
    data->screen = s_screen;
    data->tile = s_tile;
    data->flashlight_on = s_flashlight_on;
    data->lantern_color = s_lantern_color;
    layer_mark_dirty(s_canvas);
  }
  schedule_refresh();
}

static void enter_screen(ScreenId screen) {
  enter_screen_direction(screen, 1);
}

static void preview_navigate(ButtonId pressed) {
  s_dwell_suppressed = false;
  stop_app_timer(&s_dwell_timer);
  ++s_dwell_generation;
  int direction = pressed == BUTTON_ID_DOWN ? 1 : -1;
  TileId old_tile = s_tile;
  s_tile = adjacent_enabled_tile(s_tile, direction);
  if (s_tile == old_tile) {
    cancel_motion();
    start_preview_dwell();
    return;
  }
  // Dwell starts automatically once complete_motion() finishes MOTION_POGO.
  if (s_canvas) start_motion(SCREEN_PREVIEW, old_tile, pressed == BUTTON_ID_DOWN ? 1 : -1);
  schedule_refresh();
}

static void start_selected_timer(void) {
  if (s_menu_row < 3) {
    timer_model_start(&s_timer, (int32_t)s_settings.quick_minutes[s_menu_row] * 60);
    enter_screen(SCREEN_TIMER_LIVE);
  } else {
    enter_custom_editor();
  }
}

static void reset_stopwatch(void) {
  stopwatch_model_reset(&s_stopwatch);
  stopwatch_model_save(&s_stopwatch);
  s_stopwatch_best_count = 0;
  s_stopwatch_best_lap = 0;
  s_lap_scroll = 0;
}

static uint8_t dice_preview_step(uint8_t prev, uint8_t max_val, uint8_t min_val, uint32_t salt) {
  uint8_t span = (uint8_t)(max_val - min_val + 1);
  if (span <= 1) return min_val;
  uint8_t next = (uint8_t)(min_val + (prev - min_val + 1 + (salt % (span - 1))) % span);
  return next;
}

static void feedback_tick(void *context) {
  s_feedback_timer = NULL;
  int64_t elapsed = stopwatch_now_ms() - s_feedback_started;
  if (elapsed < s_feedback_elapsed || elapsed >= s_feedback_duration) {
    bool was_dice = s_feedback == FEEDBACK_DICE;
    s_feedback_y = 0;
    s_feedback = FEEDBACK_NONE;
    if (was_dice) {
      vibes_short_pulse();
      if (s_dice.mode == DICE_D20 && (s_dice.value1 == 20 || s_dice.value1 == 1)) {
        speaker_play_dice_fanfare(s_dice.value1 == 20);
      }
    }
  } else {
    s_feedback_elapsed = elapsed;
    s_feedback_y = flip_feedback_y(s_feedback_elapsed, s_feedback_duration, s_feedback_direction);
    if (s_feedback == FEEDBACK_DICE) {
      uint32_t salt = (uint32_t)elapsed;
      if (s_dice.mode == DICE_COIN) s_dice_anim_v1 = (uint8_t)(!s_dice_anim_v1);
      else if (s_dice.mode == DICE_D4) s_dice_anim_v1 = dice_preview_step(s_dice_anim_v1, 4, 1, salt);
      else if (s_dice.mode == DICE_D10) s_dice_anim_v1 = dice_preview_step(s_dice_anim_v1, 10, 1, salt);
      else if (s_dice.mode == DICE_D20) s_dice_anim_v1 = dice_preview_step(s_dice_anim_v1, 20, 1, salt);
      else {
        s_dice_anim_v1 = dice_preview_step(s_dice_anim_v1, 6, 1, salt);
        s_dice_anim_v2 = dice_preview_step(s_dice_anim_v2, 6, 1, salt + 3);
      }
    }
    uint32_t remaining = s_feedback_duration - elapsed;
    s_feedback_timer = app_timer_register(remaining < MOTION_FRAME_MS ? remaining : MOTION_FRAME_MS,
                                         feedback_tick, NULL);
  }
  if (s_canvas) layer_mark_dirty(s_canvas);
}
static void feedback_start(Feedback feedback, uint16_t duration, int8_t direction) {
  stop_app_timer(&s_feedback_timer);
  s_feedback = feedback;
  s_feedback_direction = direction;
  s_feedback_duration = duration;
  s_feedback_elapsed = 0;
  s_feedback_started = stopwatch_now_ms();
  feedback_tick(NULL);
}
static void switch_custom_field(ScreenId screen) {
  cancel_motion();
  clear_pressed_buttons();
  s_screen = screen;
  screen_layer_data(s_canvas)->screen = screen;
  feedback_start(FEEDBACK_FIELD_SWITCH, 140, screen == SCREEN_TIMER_CUSTOM_SEC ? 1 : -1);
}
static void enter_custom_editor(void) {
  enter_screen(SCREEN_TIMER_CUSTOM_MIN);
}

static void move_timer_selection(int8_t direction) {
  s_menu_row = (s_menu_row + direction + 4) % 4;
  if (s_menu_row == 3) enter_custom_editor();
  else feedback_start(FEEDBACK_MENU, 150, direction);
}

static void clear_timer(void) {
  timer_model_reset(&s_timer);
  timer_model_save(&s_timer);
  s_timer_return = SCREEN_TIMER_MENU;
  s_timer_return_tile = TILE_TIMER;
}

static void dismiss_timer(void) {
  bool restore_prev = s_timer_return != SCREEN_TIMER_MENU &&
                      s_timer_return != SCREEN_PREVIEW &&
                      tile_enabled(s_timer_return_tile);
  ScreenId destination = restore_prev ? s_timer_return : SCREEN_TIMER_MENU;
  TileId dest_tile = restore_prev ? s_timer_return_tile : TILE_TIMER;
  clear_timer();
  s_tile = dest_tile;
  enter_screen_direction(destination, -1);
}
static void lantern_change(bool toggle, int8_t direction) {
#if !defined(PBL_COLOR)
  if (!toggle) return;
#endif
  cancel_motion();
  stop_app_timer(&s_feedback_timer);
  s_feedback = FEEDBACK_NONE; s_feedback_y = 0;
  s_lantern_old_color = s_lantern_color;
  if (toggle) s_flashlight_on = !s_flashlight_on;
  else {
    s_lantern_color = (s_lantern_color + direction + 3) % 3;
    s_persist_dirty |= DIRTY_LANTERN;
  }
  if (s_flashlight_on) flashlight_apply(); else flashlight_release();
  if (toggle) start_motion(SCREEN_FLASHLIGHT, TILE_FLASHLIGHT, 1);
  else {
    screen_layer_data(s_canvas)->lantern_color = s_lantern_color;
    feedback_start(FEEDBACK_LANTERN, 165, direction);
  }
}

static bool accept_direction_click(ClickRecognizerRef recognizer) {
  if (!recognizer) return true;
  ButtonId button = click_recognizer_get_button_id(recognizer);
  if (!click_recognizer_is_repeating(recognizer)) {
    s_direction_pressed_here[button] = true;
    return true;
  }
  // A hold may scroll within a list or field, but never carry into the next screen.
  return s_direction_pressed_here[button] &&
         (s_screen == SCREEN_PREVIEW || s_screen == SCREEN_TIMER_MENU ||
          s_screen == SCREEN_TIMER_CUSTOM_MIN || s_screen == SCREEN_TIMER_CUSTOM_SEC ||
          s_screen == SCREEN_STOPWATCH_REVIEW || s_screen == SCREEN_TALLY ||
          s_screen == SCREEN_METRONOME || s_screen == SCREEN_TIP ||
          (s_screen == SCREEN_WORLD_CLOCK && s_wc.scrubbing));
}

static void metronome_beat_tick(void *context);

static void metronome_reschedule_if_running(void) {
  if (!s_metro.running) return;
  stop_app_timer(&s_metro_timer);
  s_metro_timer = app_timer_register(metronome_model_interval_ms(s_metro.bpm),
                                     metronome_beat_tick, NULL);
}

static void up_click(ClickRecognizerRef recognizer, void *context) {
  if (s_exiting || !accept_direction_click(recognizer)) return;
  if (s_screen == SCREEN_PREVIEW) preview_navigate(BUTTON_ID_UP);
  else if (s_screen == SCREEN_TIMER_MENU) {
    move_timer_selection(-1);
  } else if (s_screen == SCREEN_TIMER_CUSTOM_MIN) {
    s_custom_minutes = (s_custom_minutes + 1) % 100;
    s_error_until_ms = 0;
    feedback_start(FEEDBACK_FIELD, 120, -1);
  } else if (s_screen == SCREEN_TIMER_CUSTOM_SEC) {
    s_custom_seconds = (s_custom_seconds + 1) % 60;
    s_error_until_ms = 0;
    feedback_start(FEEDBACK_FIELD, 120, -1);
  } else if (s_screen == SCREEN_FLASHLIGHT) {
    lantern_change(false, -1);
  } else if (s_screen == SCREEN_TALLY) {
    if (s_tally.counts[s_tally.active] < TALLY_MAX_VALUE) {
      s_tally.counts[s_tally.active]++;
      s_persist_dirty |= DIRTY_TALLY;
      feedback_start(FEEDBACK_FIELD, 120, -1);
    }
  } else if (s_screen == SCREEN_POMODORO) {
    if (pomo_running() || s_pomo.state == POMO_WORK_PAUSED || s_pomo.state == POMO_BREAK_PAUSED) {
      stop_timer_alert();
      pomodoro_model_advance(&s_pomo, s_settings.pomo_work_min, s_settings.pomo_break_min,
                             s_settings.pomo_long_break_min, s_settings.pomo_rounds);
      layer_mark_dirty(s_canvas);
      schedule_refresh();
    }
  } else if (s_screen == SCREEN_DICE) {
    dice_model_cycle_mode(&s_dice, -1);
    dice_roll_start(-1);
  } else if (s_screen == SCREEN_PHONE) {
    if (!s_bt_connected) {
      snprintf(s_phone_status, sizeof(s_phone_status), "NO BT LINK");
    } else {
      snprintf(s_phone_status, sizeof(s_phone_status),
               send_watch_request(MESSAGE_KEY_PhoneAction, 2) ? "REFRESHING" : "BUSY");
    }
    if (s_canvas) layer_mark_dirty(s_canvas);
  } else if (s_screen == SCREEN_METRONOME) {
    int16_t step = (recognizer && click_recognizer_is_repeating(recognizer)) ? 5 : 1;
    int32_t next = (int32_t)s_metro.bpm + step;
    if (next > METRONOME_MAX_BPM) next = METRONOME_MAX_BPM;
    if (next != s_metro.bpm) {
      s_metro.bpm = (uint8_t)next;
      s_persist_dirty |= DIRTY_METRO;
      metronome_reschedule_if_running();
      feedback_start(FEEDBACK_FIELD, 120, -1);
    }
  } else if (s_screen == SCREEN_INTERVAL) {
    if (interval_model_is_running(&s_interval) || interval_model_is_paused(&s_interval)) {
      stop_timer_alert();
      IntervalEvent evt = interval_model_skip(&s_interval);
      interval_event_foreground(evt);
    }
  } else if (s_screen == SCREEN_TIP) {
    if (tip_model_adjust(&s_tip, 1, (recognizer && click_recognizer_is_repeating(recognizer)))) {
      s_persist_dirty |= DIRTY_TIP;
      feedback_start(FEEDBACK_FIELD, 110, -1);
    }
  } else if (s_screen == SCREEN_WORLD_CLOCK) {
    if (s_wc.scrubbing) {
      if (world_clock_model_adjust_scrub(&s_wc, 1) && s_canvas) layer_mark_dirty(s_canvas);
    } else {
      uint8_t next = (uint8_t)((s_wc.selected + FLIP_WC_CITY_COUNT - 1) % FLIP_WC_CITY_COUNT);
      world_clock_select_city(next, -1);
    }

  } else if (s_screen == SCREEN_STOPWATCH_REVIEW) {
    if (s_stopwatch.lap_count) s_lap_scroll = (s_lap_scroll + s_stopwatch.lap_count - 1) % s_stopwatch.lap_count;
    feedback_start(FEEDBACK_REVIEW, 165, -1);
  } else if (stopwatch_screen()) {
    if (s_stopwatch.running) {
      stopwatch_model_lap(&s_stopwatch, stopwatch_now_ms());
      s_stopwatch_best_count = 0;
      feedback_start(FEEDBACK_LAP, 180, 1);
    } else if (s_stopwatch.lap_count) {
      s_review_return = s_screen;
      s_lap_scroll = s_stopwatch.lap_count - 1;
      enter_screen(SCREEN_STOPWATCH_REVIEW);
    }
  }
}

static void down_click(ClickRecognizerRef recognizer, void *context) {
  if (s_exiting || !accept_direction_click(recognizer)) return;
  if (s_screen == SCREEN_PREVIEW) preview_navigate(BUTTON_ID_DOWN);
  else if (s_screen == SCREEN_TIMER_MENU) {
    move_timer_selection(1);
  } else if (s_screen == SCREEN_TIMER_CUSTOM_MIN) {
    s_custom_minutes = (s_custom_minutes + 99) % 100;
    s_error_until_ms = 0;
    feedback_start(FEEDBACK_FIELD, 120, 1);
  } else if (s_screen == SCREEN_TIMER_CUSTOM_SEC) {
    s_custom_seconds = (s_custom_seconds + 59) % 60;
    s_error_until_ms = 0;
    feedback_start(FEEDBACK_FIELD, 120, 1);
  } else if (s_screen == SCREEN_TIMER_LIVE && s_timer.state == TIMER_PAUSED) {
    clear_timer();
    enter_screen_direction(SCREEN_TIMER_MENU, -1);
  } else if (s_screen == SCREEN_TIMER_DONE) {
    dismiss_timer();
  } else if (s_screen == SCREEN_FLASHLIGHT) {
    lantern_change(false, 1);
  } else if (s_screen == SCREEN_TALLY) {
    if (s_tally.counts[s_tally.active] > 0) {
      s_tally.counts[s_tally.active]--;
      s_persist_dirty |= DIRTY_TALLY;
      feedback_start(FEEDBACK_FIELD, 120, 1);
    }
  } else if (s_screen == SCREEN_POMODORO) {
    if (s_pomo.state == POMO_WORK_PAUSED || s_pomo.state == POMO_BREAK_PAUSED ||
        s_pomo.state == POMO_WORK_DONE || s_pomo.state == POMO_BREAK_DONE) {
      stop_timer_alert();
      pomodoro_model_reset(&s_pomo, s_settings.pomo_work_min, s_settings.pomo_rounds);
      pomodoro_model_save(&s_pomo);
      layer_mark_dirty(s_canvas);
      schedule_refresh();
    }
  } else if (s_screen == SCREEN_DICE) {
    dice_model_cycle_mode(&s_dice, 1);
    dice_roll_start(1);
  } else if (s_screen == SCREEN_METRONOME) {
    int16_t step = (recognizer && click_recognizer_is_repeating(recognizer)) ? -5 : -1;
    int32_t next = (int32_t)s_metro.bpm + step;
    if (next < METRONOME_MIN_BPM) next = METRONOME_MIN_BPM;
    if (next != s_metro.bpm) {
      s_metro.bpm = (uint8_t)next;
      s_persist_dirty |= DIRTY_METRO;
      metronome_reschedule_if_running();
      feedback_start(FEEDBACK_FIELD, 120, 1);
    }
  } else if (s_screen == SCREEN_INTERVAL) {
    if (interval_model_is_paused(&s_interval) || s_interval.state == INTERVAL_COMPLETE) {
      stop_timer_alert();
      interval_model_reset(&s_interval, s_settings.interval_work_sec,
                           s_settings.interval_rest_sec, s_settings.interval_rounds);
      interval_model_save(&s_interval);
      if (s_canvas) layer_mark_dirty(s_canvas);
      schedule_refresh();
    }
  } else if (s_screen == SCREEN_TIP) {
    if (tip_model_adjust(&s_tip, -1, (recognizer && click_recognizer_is_repeating(recognizer)))) {
      s_persist_dirty |= DIRTY_TIP;
      feedback_start(FEEDBACK_FIELD, 110, 1);
    }
  } else if (s_screen == SCREEN_WORLD_CLOCK) {
    if (s_wc.scrubbing) {
      if (world_clock_model_adjust_scrub(&s_wc, -1) && s_canvas) layer_mark_dirty(s_canvas);
    } else {
      uint8_t next = (uint8_t)((s_wc.selected + 1) % FLIP_WC_CITY_COUNT);
      world_clock_select_city(next, 1);
    }

  } else if (s_screen == SCREEN_STOPWATCH_REVIEW) {
    if (s_stopwatch.lap_count) s_lap_scroll = (s_lap_scroll + 1) % s_stopwatch.lap_count;
    feedback_start(FEEDBACK_REVIEW, 165, 1);
  } else if (stopwatch_screen()) {
    if (s_stopwatch.running) stopwatch_model_toggle(&s_stopwatch, stopwatch_now_ms());
    if (s_screen == SCREEN_STOPWATCH_SUMMARY) {
      reset_stopwatch();
      enter_screen(SCREEN_STOPWATCH);
    } else if (s_stopwatch.accumulated_ms > 0 || s_stopwatch.lap_count) {
      enter_screen(SCREEN_STOPWATCH_SUMMARY);
    }
    schedule_refresh();
  }
}

static void select_click(ClickRecognizerRef recognizer, void *context) {
  if (s_exiting) return;
  if (s_screen == SCREEN_PREVIEW) {
    stop_app_timer(&s_dwell_timer);
    ++s_dwell_generation;
    cancel_motion();
    activate_tile();
  } else if (s_screen == SCREEN_TIMER_MENU) start_selected_timer();
  else if (s_screen == SCREEN_TIMER_CUSTOM_MIN) switch_custom_field(SCREEN_TIMER_CUSTOM_SEC);
  else if (s_screen == SCREEN_TIMER_CUSTOM_SEC) {
    int32_t total = s_custom_minutes * 60 + s_custom_seconds;
    if (!total) { show_error("EMPTY"); }
    else { timer_model_start(&s_timer, total); enter_screen(SCREEN_TIMER_LIVE); }
  } else if (s_screen == SCREEN_TIMER_LIVE) {
    if (s_timer.state == TIMER_RUNNING) timer_model_pause(&s_timer);
    else if (s_timer.state == TIMER_PAUSED) timer_model_resume(&s_timer);
    if (s_timer.state == TIMER_EXPIRED) timer_expired_foreground();
    else layer_mark_dirty(s_canvas);
    schedule_refresh();
  } else if (s_screen == SCREEN_TIMER_DONE) {
    dismiss_timer();
  } else if (s_screen == SCREEN_FLASHLIGHT) lantern_change(true, 0);
  else if (s_screen == SCREEN_TALLY) {
    tally_model_next_slot(&s_tally);
    feedback_start(FEEDBACK_FIELD_SWITCH, 140, 1);
  } else if (s_screen == SCREEN_POMODORO) {
    if (s_pomo.state == POMO_IDLE) {
      pomodoro_model_start_work(&s_pomo, s_settings.pomo_work_min, s_settings.pomo_rounds);
    } else if (pomo_running()) {
      pomodoro_model_pause(&s_pomo);
    } else if (s_pomo.state == POMO_WORK_PAUSED || s_pomo.state == POMO_BREAK_PAUSED) {
      pomodoro_model_resume(&s_pomo);
    } else {
      stop_timer_alert();
      pomodoro_model_advance(&s_pomo, s_settings.pomo_work_min, s_settings.pomo_break_min,
                             s_settings.pomo_long_break_min, s_settings.pomo_rounds);
    }
    if (s_pomo.state == POMO_WORK_DONE || s_pomo.state == POMO_BREAK_DONE) pomo_expired_foreground();
    else layer_mark_dirty(s_canvas);
    schedule_refresh();
  } else if (s_screen == SCREEN_DICE) {
    dice_roll_start(1);
  } else if (s_screen == SCREEN_COMPASS) {
    if (s_compass_data.compass_status != CompassStatusUnavailable &&
        s_compass_data.compass_status != CompassStatusDataInvalid) {
      s_compass_locked = !s_compass_locked;
      if (s_compass_locked) {
        int32_t rem = s_compass_data.magnetic_heading % TRIG_MAX_ANGLE;
        if (rem < 0) rem += TRIG_MAX_ANGLE;
        s_compass_lock_cw_trig = (TRIG_MAX_ANGLE - rem) % TRIG_MAX_ANGLE;
      }
      vibes_short_pulse();
      layer_mark_dirty(s_canvas);
    }
  } else if (s_screen == SCREEN_PHONE) {
    if (!s_bt_connected) {
      snprintf(s_phone_status, sizeof(s_phone_status), "NO BT LINK");
    } else {
      int32_t cmd = s_phone_ringing ? 0 : 1;
      if (send_watch_request(MESSAGE_KEY_PhoneAction, cmd)) {
        if (cmd == 1 && (!s_phone_can_ring || is_perm_status(s_phone_status))) {
          s_phone_ringing = 0;
          snprintf(s_phone_status, sizeof(s_phone_status), "ALLOW ON PHONE");
        } else {
          s_phone_ringing = (uint8_t)cmd;
          snprintf(s_phone_status, sizeof(s_phone_status), cmd ? "RINGING!" : "RING PHONE");
        }
        vibes_short_pulse();
      } else {
        snprintf(s_phone_status, sizeof(s_phone_status), "BUSY");
      }
    }
    if (s_canvas) layer_mark_dirty(s_canvas);
  } else if (s_screen == SCREEN_METRONOME) {
    if (s_metro.running) {
      metronome_stop();
      if (s_canvas) layer_mark_dirty(s_canvas);
    } else {
      metronome_start();
    }
  } else if (s_screen == SCREEN_INTERVAL) {
    if (s_interval.state == INTERVAL_IDLE || s_interval.state == INTERVAL_COMPLETE) {
      stop_timer_alert();
      s_interval.work_sec = s_settings.interval_work_sec;
      s_interval.rest_sec = s_settings.interval_rest_sec;
      s_interval.total_rounds = s_settings.interval_rounds;
      interval_model_start(&s_interval);
      vibes_short_pulse();
      speaker_play_interval_cue(true);
    } else if (interval_model_is_running(&s_interval)) {
      interval_model_pause(&s_interval);
    } else {
      interval_model_resume(&s_interval);
    }
    if (s_canvas) layer_mark_dirty(s_canvas);
    schedule_refresh();
  } else if (s_screen == SCREEN_TIP) {
    tip_model_next_field(&s_tip);
    s_persist_dirty |= DIRTY_TIP;
    feedback_start(FEEDBACK_FIELD_SWITCH, 120, 1);
  } else if (s_screen == SCREEN_WORLD_CLOCK) {
    world_clock_model_toggle_scrub(&s_wc);
    vibes_short_pulse();
    if (s_canvas) layer_mark_dirty(s_canvas);

  } else if (s_screen == SCREEN_STOPWATCH_REVIEW) enter_screen_direction(s_review_return, -1);
  else if (stopwatch_screen()) {
    stopwatch_model_toggle(&s_stopwatch, stopwatch_now_ms());
    if (s_screen == SCREEN_STOPWATCH_SUMMARY) enter_screen_direction(SCREEN_STOPWATCH, -1);
    else layer_mark_dirty(s_canvas);
    schedule_refresh();
  }
}

static void select_long_click(ClickRecognizerRef recognizer, void *context) {
  if (s_exiting) return;
  if (s_screen == SCREEN_TALLY) {
    tally_model_reset_active(&s_tally);
    vibes_short_pulse();
    feedback_start(FEEDBACK_FIELD, 120, 1);
  } else if (s_screen == SCREEN_METRONOME) {
#ifdef PBL_SPEAKER
    metronome_model_cycle_mode(&s_metro);
    vibes_short_pulse();
    if (s_canvas) layer_mark_dirty(s_canvas);
#else
    s_metro.mode = METRO_AUDIO_VIBE;
    vibes_short_pulse();
#endif
  } else if (s_screen == SCREEN_TIP) {
    tip_model_reset(&s_tip, s_settings.tip_default_pct);
    tip_model_save(&s_tip);
    s_persist_dirty &= (uint16_t)~DIRTY_TIP;
    vibes_short_pulse();
    if (s_canvas) layer_mark_dirty(s_canvas);
  } else {
    select_click(recognizer, context);
  }
}

#ifdef PBL_TOUCH
static int8_t touch_rail_slot_for_point(int16_t x, int16_t y, GRect bounds) {
  if (!screen_has_rail()) return -1;
  // Generous touch column along the right edge covering the utility rail.
  if (x < bounds.size.w - ACTION_BAR_WIDTH - 10) return -1;
  int16_t third = bounds.size.h / 3;
  if (y < third) return 0;
  if (y < third * 2) return 1;
  return 2;
}

static void touch_rail_release(void) {
  if (s_touch_rail_slot < 0) return;
  uint8_t idx = (uint8_t)s_touch_rail_slot;
  s_touch_rail_slot = -1;
  s_rail_held_mask &= (uint8_t)~(1u << idx);
  s_rail_release_ms[idx] = stopwatch_now_ms();
  if (screen_has_rail() && !s_rail_timer) {
    s_rail_timer = app_timer_register(MOTION_FRAME_MS, rail_anim_tick, NULL);
  }
  if (s_canvas) layer_mark_dirty(s_canvas);
}

static void touch_handler(const TouchEvent *event, void *context) {
  (void)context;
  if (!event || s_exiting || !s_in_focus || !s_settings.touch_enabled) return;
  if (event->non_navigational) return;
  GRect bounds = s_canvas ? layer_get_bounds(s_canvas) : GRect(0, 0, PBL_DISPLAY_WIDTH, PBL_DISPLAY_HEIGHT);

  if (event->type == TouchEvent_Touchdown) {
    s_touch_active = true;
    s_touch_x0 = event->x;
    s_touch_y0 = event->y;
    s_touch_rail_slot = touch_rail_slot_for_point(event->x, event->y, bounds);
    if (s_touch_rail_slot >= 0) {
      s_rail_held_mask |= (uint8_t)(1u << (uint8_t)s_touch_rail_slot);
      if (s_canvas) layer_mark_dirty(s_canvas);
    }
    return;
  }

  if (event->type == TouchEvent_Liftoff && s_touch_active) {
    s_touch_active = false;
    int8_t rail_slot = s_touch_rail_slot;
    touch_rail_release();

    int16_t dx = event->x - s_touch_x0;
    int16_t dy = event->y - s_touch_y0;
    int16_t adx = dx < 0 ? -dx : dx;
    int16_t ady = dy < 0 ? -dy : dy;
    bool is_tap = adx < 26 && ady < 26;
    bool is_vswipe = ady >= 30 && ady > adx;
    bool is_hswipe = adx >= 36 && adx > ady;

    // 1. Side-button rail tap (works identically to UP / SELECT / DOWN on every utility with a rail)
    if (rail_slot >= 0 && is_tap) {
      if (rail_slot == 0) up_click(NULL, NULL);
      else if (rail_slot == 1) select_click(NULL, NULL);
      else down_click(NULL, NULL);
      flush_dirty_persist();
      return;
    }

    // 2. Left-edge swipe right -> Back (on utility screens; wider zone on round displays)
    int16_t back_edge = PBL_IF_ROUND_ELSE(44, 24);
    if (s_screen != SCREEN_PREVIEW && s_touch_x0 < back_edge && dx >= 48 && adx > ady * 2) {
      back_click(NULL, NULL);
      return;
    }

    // 3. Per-screen direct touch controls on the main content area
    if (s_screen == SCREEN_PREVIEW) {
      if (is_vswipe) {
        preview_navigate(dy < 0 ? BUTTON_ID_DOWN : BUTTON_ID_UP);
      } else if (is_tap) {
        select_click(NULL, NULL);
      }
    } else if (s_screen == SCREEN_TIMER_MENU) {
      if (is_vswipe) {
        move_timer_selection(dy < 0 ? 1 : -1);
      } else if (is_tap && event->y >= TIMER_MENU_TOP_Y - 3) {
        int16_t row = (event->y - TIMER_MENU_TOP_Y) / TIMER_MENU_ROW_STEP;
        if (row < 0) row = 0;
        if (row > 3) row = 3;
        s_menu_row = (uint8_t)row;
        start_selected_timer();
      }
    } else if (s_screen == SCREEN_TIMER_CUSTOM_MIN || s_screen == SCREEN_TIMER_CUSTOM_SEC) {
      if (is_vswipe) {
        if (dy < 0) up_click(NULL, NULL);
        else down_click(NULL, NULL);
      } else if (is_tap) {
        bool tapped_min = event->x < bounds.size.w / 2;
        if (tapped_min && s_screen == SCREEN_TIMER_CUSTOM_SEC) {
          switch_custom_field(SCREEN_TIMER_CUSTOM_MIN);
        } else if (!tapped_min && s_screen == SCREEN_TIMER_CUSTOM_MIN) {
          switch_custom_field(SCREEN_TIMER_CUSTOM_SEC);
        } else {
          select_click(NULL, NULL);
        }
      }
    } else if (s_screen == SCREEN_FLASHLIGHT) {
      if (is_vswipe) lantern_change(false, dy < 0 ? 1 : -1);
      else if (is_tap) lantern_change(true, 0);
    } else if (s_screen == SCREEN_TALLY) {
      if (is_hswipe) {
        select_click(NULL, NULL);
      } else if (is_tap) {
        if (event->y < bounds.size.h / 2) up_click(NULL, NULL);
        else down_click(NULL, NULL);
      }
    } else if (s_screen == SCREEN_DICE || s_screen == SCREEN_STOPWATCH_REVIEW ||
               s_screen == SCREEN_TIP) {
      if (is_vswipe) {
        if (dy < 0) up_click(NULL, NULL);
        else down_click(NULL, NULL);
      } else if (is_tap) {
        select_click(NULL, NULL);
      }
    } else if (s_screen == SCREEN_METRONOME) {
      if (is_vswipe) {
        int32_t next = (int32_t)s_metro.bpm + (dy < 0 ? 5 : -5);
        if (next < METRONOME_MIN_BPM) next = METRONOME_MIN_BPM;
        if (next > METRONOME_MAX_BPM) next = METRONOME_MAX_BPM;
        if (next != s_metro.bpm) {
          s_metro.bpm = (uint8_t)next;
          s_persist_dirty |= DIRTY_METRO;
          metronome_reschedule_if_running();
          feedback_start(FEEDBACK_FIELD, 120, dy < 0 ? -1 : 1);
        }
      } else if (is_tap) {
        select_click(NULL, NULL);
      }
    } else if (s_screen == SCREEN_WORLD_CLOCK) {
      if (s_wc.scrubbing) {
        if (is_vswipe) {
          if (dy < 0) up_click(NULL, NULL);
          else down_click(NULL, NULL);
        } else if (is_tap) {
          select_click(NULL, NULL);
        }
      } else if (is_vswipe) {
        if (dy < 0) down_click(NULL, NULL);
        else up_click(NULL, NULL);
      } else if (is_tap) {
        int16_t cur_y = WC_TOP_Y;
        for (uint8_t i = 0; i < FLIP_WC_CITY_COUNT; ++i) {
          int16_t h = (i == s_wc.selected) ? WC_BIG_H : WC_SMALL_H;
          if (event->y >= cur_y && event->y < cur_y + h + 4) {
            if (i == s_wc.selected) {
              select_click(NULL, NULL);
            } else {
              world_clock_select_city(i, i > s_wc.selected ? 1 : -1);
            }
            break;
          }
          cur_y = (int16_t)(cur_y + h + WC_GAP);
        }
      }
    } else if (is_tap) {
      // Timer Live/Done, Stopwatch/Summary, Pomodoro, Compass, Find Phone, Interval
      select_click(NULL, NULL);
    }
    flush_dirty_persist();
  }
}
#endif

static void touch_sync(void) {
#ifdef PBL_TOUCH
  bool want = s_settings.touch_enabled && s_in_focus && !s_exiting &&
              touch_service_is_enabled();
  if (want && !s_touch_subscribed) {
    touch_service_subscribe(touch_handler, NULL);
    s_touch_subscribed = true;
    s_touch_active = false;
    s_touch_rail_slot = -1;
  } else if (!want && s_touch_subscribed) {
    touch_service_unsubscribe();
    s_touch_subscribed = false;
    s_touch_active = false;
    s_touch_rail_slot = -1;
  }
#endif
}

static void return_to_carousel(void) {
  if (s_screen == SCREEN_PHONE && s_phone_ringing) {
    s_phone_ringing = 0;
    send_watch_request(MESSAGE_KEY_PhoneAction, 0);
  }
  s_dwell_suppressed = true;
  enter_screen_direction(SCREEN_PREVIEW, -1);
}

static bool has_back_internal_step(void) {
  return s_screen == SCREEN_TIMER_CUSTOM_SEC ||
         s_screen == SCREEN_TIMER_CUSTOM_MIN ||
         s_screen == SCREEN_TIMER_DONE ||
         s_screen == SCREEN_STOPWATCH_REVIEW ||
         s_screen == SCREEN_STOPWATCH_SUMMARY ||
         (s_screen == SCREEN_FLASHLIGHT && s_flashlight_on) ||
         (s_screen == SCREEN_COMPASS && s_compass_locked) ||
         (s_screen == SCREEN_PHONE && s_phone_ringing) ||
         (s_screen == SCREEN_METRONOME && s_metro.running) ||
         (s_screen == SCREEN_POMODORO &&
          (s_pomo.state == POMO_WORK_DONE || s_pomo.state == POMO_BREAK_DONE)) ||
         (s_screen == SCREEN_INTERVAL && s_interval.state == INTERVAL_COMPLETE) ||
         (s_screen == SCREEN_WORLD_CLOCK && s_wc.scrubbing);
}

static void back_click(ClickRecognizerRef recognizer, void *context) {
  if (s_exiting) return;
  if (s_screen == SCREEN_PREVIEW) {
    cancel_motion();
    exit_to_watchface();
    return;
  }
  FlipBackAction action = flip_resolve_back_action(s_settings.back_mode, false,
                                                   has_back_internal_step());
  if (action == FLIP_BACK_ACT_EXIT) {
    if (s_screen == SCREEN_TIMER_DONE) clear_timer();
    if (s_screen == SCREEN_PHONE && s_phone_ringing) {
      s_phone_ringing = 0;
      send_watch_request(MESSAGE_KEY_PhoneAction, 0);
    }
    exit_to_watchface();
    return;
  }
  if (action == FLIP_BACK_ACT_CAROUSEL) {
    if (s_screen == SCREEN_TIMER_DONE) clear_timer();
    return_to_carousel();
    return;
  }
  // Progressive backward steps within the active tool.
  if (s_screen == SCREEN_TIMER_CUSTOM_SEC) {
    switch_custom_field(SCREEN_TIMER_CUSTOM_MIN);
  } else if (s_screen == SCREEN_TIMER_CUSTOM_MIN) {
    enter_screen_direction(SCREEN_TIMER_MENU, -1);
  } else if (s_screen == SCREEN_TIMER_DONE) {
    dismiss_timer();
  } else if (s_screen == SCREEN_STOPWATCH_REVIEW) {
    enter_screen_direction(s_review_return, -1);
  } else if (s_screen == SCREEN_STOPWATCH_SUMMARY) {
    enter_screen_direction(SCREEN_STOPWATCH, -1);
  } else if (s_screen == SCREEN_FLASHLIGHT && s_flashlight_on) {
    lantern_change(true, 0);
  } else if (s_screen == SCREEN_COMPASS && s_compass_locked) {
    s_compass_locked = false;
    vibes_short_pulse();
    if (s_canvas) layer_mark_dirty(s_canvas);
  } else if (s_screen == SCREEN_PHONE && s_phone_ringing) {
    s_phone_ringing = 0;
    snprintf(s_phone_status, sizeof(s_phone_status), "READY");
    send_watch_request(MESSAGE_KEY_PhoneAction, 0);
    if (s_canvas) layer_mark_dirty(s_canvas);
  } else if (s_screen == SCREEN_METRONOME && s_metro.running) {
    metronome_stop();
    if (s_canvas) layer_mark_dirty(s_canvas);
  } else if (s_screen == SCREEN_POMODORO &&
             (s_pomo.state == POMO_WORK_DONE || s_pomo.state == POMO_BREAK_DONE)) {
    stop_timer_alert();
    pomodoro_model_advance(&s_pomo, s_settings.pomo_work_min, s_settings.pomo_break_min,
                           s_settings.pomo_long_break_min, s_settings.pomo_rounds);
    if (s_canvas) layer_mark_dirty(s_canvas);
    schedule_refresh();
  } else if (s_screen == SCREEN_INTERVAL && s_interval.state == INTERVAL_COMPLETE) {
    stop_timer_alert();
    interval_model_reset(&s_interval, s_settings.interval_work_sec,
                         s_settings.interval_rest_sec, s_settings.interval_rounds);
    interval_model_save(&s_interval);
    if (s_canvas) layer_mark_dirty(s_canvas);
  } else if (s_screen == SCREEN_WORLD_CLOCK && s_wc.scrubbing) {
    world_clock_model_toggle_scrub(&s_wc);
    if (s_canvas) layer_mark_dirty(s_canvas);
  } else {
    return_to_carousel();
  }
}

static bool screen_has_rail(void) {
  if (s_screen == SCREEN_PREVIEW || s_screen == SCREEN_TIMER_MENU ||
      s_screen == SCREEN_TIMER_CUSTOM_MIN || s_screen == SCREEN_TIMER_CUSTOM_SEC ||
      s_screen == SCREEN_TIMER_DONE) {
    return false;
  }
  if (s_screen == SCREEN_FLASHLIGHT && s_flashlight_on) return false;
  return true;
}

static void rail_anim_tick(void *context) {
  s_rail_timer = NULL;
  if (!screen_has_rail() || s_exiting) return;
  int64_t now = stopwatch_now_ms();
  bool more = false;
  for (uint8_t i = 0; i < 3; ++i) {
    if (s_rail_release_ms[i] > 0 && now >= s_rail_release_ms[i] &&
        (now - s_rail_release_ms[i]) < FLIP_RAIL_RELEASE_MS) {
      more = true;
    } else if (s_rail_release_ms[i] > 0) {
      s_rail_release_ms[i] = 0;
    }
  }
  if (s_canvas) layer_mark_dirty(s_canvas);
  if (more) s_rail_timer = app_timer_register(MOTION_FRAME_MS, rail_anim_tick, NULL);
}

static void utility_button_down(ClickRecognizerRef recognizer, void *context) {
  if (!screen_has_rail() || s_exiting) return;
  ButtonId id = click_recognizer_get_button_id(recognizer);
  if (id < BUTTON_ID_UP || id > BUTTON_ID_DOWN) return;
  uint8_t idx = (uint8_t)(id - BUTTON_ID_UP);
  s_rail_held_mask |= (uint8_t)(1u << idx);
  s_rail_release_ms[idx] = 0;
  if (s_canvas) layer_mark_dirty(s_canvas);
}

static void utility_button_up(ClickRecognizerRef recognizer, void *context) {
  ButtonId id = click_recognizer_get_button_id(recognizer);
  if (id < BUTTON_ID_UP || id > BUTTON_ID_DOWN) return;
  uint8_t idx = (uint8_t)(id - BUTTON_ID_UP);
  if (!(s_rail_held_mask & (uint8_t)(1u << idx))) return;
  s_rail_held_mask &= (uint8_t)~(1u << idx);
  flush_dirty_persist();
  if (!screen_has_rail() || s_exiting) return;
  s_rail_release_ms[idx] = stopwatch_now_ms();
  if (!s_rail_timer) s_rail_timer = app_timer_register(MOTION_FRAME_MS, rail_anim_tick, NULL);
  if (s_canvas) layer_mark_dirty(s_canvas);
}

static void click_config_provider(void *context) {
  window_single_click_subscribe(BUTTON_ID_BACK, back_click);
  window_single_repeating_click_subscribe(BUTTON_ID_UP, 90, up_click);
  window_single_click_subscribe(BUTTON_ID_SELECT, select_click);
  window_long_click_subscribe(BUTTON_ID_SELECT, 600, select_long_click, NULL);
  window_single_repeating_click_subscribe(BUTTON_ID_DOWN, 90, down_click);
  window_raw_click_subscribe(BUTTON_ID_UP, utility_button_down, utility_button_up, NULL);
  window_raw_click_subscribe(BUTTON_ID_SELECT, utility_button_down, utility_button_up, NULL);
  window_raw_click_subscribe(BUTTON_ID_DOWN, utility_button_down, utility_button_up, NULL);
}

static void wakeup_handler(WakeupId wakeup_id, int32_t cookie) {
  if (timer_model_handle_wakeup(&s_timer, wakeup_id, cookie)) {
    APP_LOG(APP_LOG_LEVEL_INFO, "Timer wakeup fired in foreground id=%ld", (long)wakeup_id);
    timer_expired_foreground();
    return;
  }
  if (pomodoro_model_handle_wakeup(&s_pomo, wakeup_id, cookie)) {
    APP_LOG(APP_LOG_LEVEL_INFO, "Pomodoro wakeup fired in foreground id=%ld", (long)wakeup_id);
    pomo_expired_foreground();
    return;
  }
  IntervalEvent iv_evt = INTERVAL_EVT_NONE;
  if (interval_model_handle_wakeup(&s_interval, wakeup_id, cookie, &iv_evt)) {
    APP_LOG(APP_LOG_LEVEL_INFO, "Interval wakeup fired in foreground id=%ld evt=%d", (long)wakeup_id, (int)iv_evt);
    interval_event_foreground(iv_evt);
  }
}

static void app_focus_handler(bool in_focus) {
  if (!in_focus) {
    s_in_focus = false;
    clear_pressed_buttons();
    cancel_motion();
    stop_active_services();
    touch_sync();
    if (!s_exit_persisted) persist_all();
  } else if (s_screen == SCREEN_PREVIEW && !s_dwell_suppressed) {
    start_preview_dwell();
  }
}

static void app_did_focus(bool in_focus) {
  if (in_focus) {
    s_in_focus = true;
    s_exit_persisted = false;
    time_t now = time(NULL);
    TimerRunState timer_before = (TimerRunState)s_timer.state;
    timer_model_reconcile(&s_timer, now);
    if (timer_before == TIMER_RUNNING && s_timer.state == TIMER_EXPIRED) {
      timer_expired_foreground();
      return;
    }
    bool pomo_was_running = pomo_running();
    pomodoro_model_reconcile(&s_pomo, now);
    if (pomo_was_running && (s_pomo.state == POMO_WORK_DONE || s_pomo.state == POMO_BREAK_DONE)) {
      pomo_expired_foreground();
      return;
    }
    IntervalEvent iv_evt = interval_model_reconcile(&s_interval, now);
    if (iv_evt != INTERVAL_EVT_NONE) {
      interval_event_foreground(iv_evt);
      return;
    }
    if (s_screen == SCREEN_FLASHLIGHT && s_flashlight_on) flashlight_apply();
    if (s_screen == SCREEN_COMPASS) compass_enable();
    if (s_screen == SCREEN_DICE) dice_accel_enable();
    touch_sync();
    if (s_canvas) layer_mark_dirty(s_canvas);
    schedule_refresh();
  }
}

static bool tuple_read_int(const Tuple *t, int32_t *out) {
  if (!t || !out) return false;
  if (t->type == TUPLE_CSTRING) {
    const char *p = t->value->cstring;
    bool neg = false;
    if (*p == '-') { neg = true; ++p; }
    if (*p < '0' || *p > '9') return false;
    int32_t v = 0;
    while (*p >= '0' && *p <= '9') {
      v = v * 10 + (*p - '0');
      ++p;
    }
    *out = neg ? -v : v;
    return true;
  }
  if (t->type == TUPLE_INT) {
    if (t->length == 1) *out = t->value->int8;
    else if (t->length == 2) *out = t->value->int16;
    else *out = t->value->int32;
    return true;
  }
  if (t->type == TUPLE_UINT) {
    if (t->length == 1) *out = (int32_t)t->value->uint8;
    else if (t->length == 2) *out = (int32_t)t->value->uint16;
    else *out = (int32_t)t->value->uint32;
    return true;
  }
  return false;
}

static void set_tile_enabled(TileId tile, bool enabled) {
  if (tile >= TILE_TOTAL_COUNT) return;
  if (enabled) s_settings.enabled_mask |= (1u << (uint8_t)tile);
  else s_settings.enabled_mask &= ~(1u << (uint8_t)tile);
}

static void parse_custom_app_labels(const char *packed, FlipCustomApps *apps) {
  uint8_t idx = 0;
  const char *p = packed;
  if (!packed || !packed[0]) {
    apps->count = 0;
    return;
  }
  while (idx < FLIP_CUSTOM_APP_MAX) {
    const char *sep = strchr(p, '|');
    size_t len = sep ? (size_t)(sep - p) : strlen(p);
    if (len >= FLIP_CUSTOM_LABEL_LEN) len = FLIP_CUSTOM_LABEL_LEN - 1;
    memcpy(apps->apps[idx].label, p, len);
    apps->apps[idx].label[len] = '\0';
    ++idx;
    if (!sep) break;
    p = sep + 1;
  }
  apps->count = idx;
}

static void inbox_received_handler(DictionaryIterator *iter, void *context) {
  if (s_exiting) return;
  Tuple *tuple;
  int32_t val = 0;

  // Live plugin payloads can arrive independently of settings saves.
  bool got_plugin_update = false;
  if (tuple_read_int(dict_find(iter, MESSAGE_KEY_PhoneBattery), &val)) {
    s_phone_battery = (val < 0) ? -1 : (val > 100 ? 100 : (int8_t)val);
    got_plugin_update = true;
  }
  if (tuple_read_int(dict_find(iter, MESSAGE_KEY_PhoneCharging), &val)) {
    s_phone_charging = val ? 1 : 0;
    got_plugin_update = true;
  }
  if (tuple_read_int(dict_find(iter, MESSAGE_KEY_PhoneCanRing), &val)) {
    s_phone_can_ring = val ? 1 : 0;
    got_plugin_update = true;
  }
  if (tuple_read_int(dict_find(iter, MESSAGE_KEY_PhoneRingState), &val)) {
    s_phone_ringing = val ? 1 : 0;
    got_plugin_update = true;
  }
  if ((tuple = dict_find(iter, MESSAGE_KEY_PhoneStatus)) && tuple->type == TUPLE_CSTRING) {
    snprintf(s_phone_status, sizeof(s_phone_status), "%s", tuple->value->cstring);
    got_plugin_update = true;
  }
  if ((tuple = dict_find(iter, MESSAGE_KEY_CustomAppStatus)) && tuple->type == TUPLE_CSTRING) {
    const char *msg = tuple->value->cstring;
    if (!msg || !msg[0]) {
      s_custom_perm_needed = false;
      s_custom_status[0] = '\0';
      s_custom_status_until_ms = 0;
    } else if (is_perm_status(msg)) {
      s_custom_launching = false;
      s_custom_perm_needed = true;
      snprintf(s_custom_status, sizeof(s_custom_status), "%s", msg);
      s_custom_status_until_ms = 0;
    } else {
      s_custom_launching = false;
      snprintf(s_custom_status, sizeof(s_custom_status), "%s", msg);
      s_custom_status_until_ms = stopwatch_now_ms() + 3000;
    }
    got_plugin_update = true;
  }

  bool got_custom_apps = false;
  FlipCustomApps custom_before = s_custom_apps;
  if ((tuple = dict_find(iter, MESSAGE_KEY_CustomAppLabels)) && tuple->type == TUPLE_CSTRING) {
    parse_custom_app_labels(tuple->value->cstring, &s_custom_apps);
    got_custom_apps = true;
  }
  if ((tuple = dict_find(iter, MESSAGE_KEY_CustomAppIcons)) && tuple->type == TUPLE_BYTE_ARRAY) {
    uint8_t n = tuple->length < FLIP_CUSTOM_APP_MAX ? (uint8_t)tuple->length : FLIP_CUSTOM_APP_MAX;
    const uint8_t *bytes = &tuple->value->data[0];
    for (uint8_t i = 0; i < n; ++i) {
      s_custom_apps.apps[i].icon_id = bytes[i];
    }
    got_custom_apps = true;
  }
  if (got_custom_apps) {
    flip_custom_apps_sanitize(&s_custom_apps);
    if (memcmp(&custom_before, &s_custom_apps, sizeof(FlipCustomApps)) != 0) {
      flip_custom_apps_save(&s_custom_apps);
    }
  }

  bool got_settings = false;
  FlipSettings before = s_settings;
  static const uint32_t *const order_keys[TILE_COUNT] = {
      &MESSAGE_KEY_TileOrder1, &MESSAGE_KEY_TileOrder2, &MESSAGE_KEY_TileOrder3,
      &MESSAGE_KEY_TileOrder4, &MESSAGE_KEY_TileOrder5, &MESSAGE_KEY_TileOrder6,
      &MESSAGE_KEY_TileOrder7, &MESSAGE_KEY_TileOrder8, &MESSAGE_KEY_TileOrder9,
      &MESSAGE_KEY_TileOrder10, &MESSAGE_KEY_TileOrder11, &MESSAGE_KEY_TileOrder12,
  };
  static const uint32_t *const enable_keys[TILE_COUNT] = {
      &MESSAGE_KEY_TileTimerEnabled, &MESSAGE_KEY_TileFlashlightEnabled,
      &MESSAGE_KEY_TileStopwatchEnabled, &MESSAGE_KEY_TileTallyEnabled,
      &MESSAGE_KEY_TilePomodoroEnabled, &MESSAGE_KEY_TileDiceEnabled,
      &MESSAGE_KEY_TileCompassEnabled, &MESSAGE_KEY_TilePhoneEnabled,
      &MESSAGE_KEY_TileMetronomeEnabled, &MESSAGE_KEY_TileIntervalEnabled,
      &MESSAGE_KEY_TileTipEnabled, &MESSAGE_KEY_TileWorldClockEnabled,
  };
  if ((tuple = dict_find(iter, MESSAGE_KEY_CarouselOrder)) && tuple->type == TUPLE_BYTE_ARRAY &&
      tuple->length > 0) {
    s_settings.enabled_mask = 0;
    uint8_t write = 0;
    uint32_t seen = 0;
    const uint8_t *bytes = &tuple->value->data[0];
    for (uint16_t i = 0; i < tuple->length && write < TILE_TOTAL_COUNT; ++i) {
      uint8_t tid = bytes[i];
      if (tid < TILE_TOTAL_COUNT && !(seen & (1u << tid))) {
        seen |= (1u << tid);
        s_settings.tile_order[write++] = tid;
        s_settings.enabled_mask |= (1u << tid);
      }
    }
    for (uint8_t tid = 0; tid < TILE_TOTAL_COUNT && write < TILE_TOTAL_COUNT; ++tid) {
      if (!(seen & (1u << tid))) s_settings.tile_order[write++] = tid;
    }
    got_settings = true;
  } else {
    for (uint8_t i = 0; i < TILE_COUNT; ++i) {
      if (tuple_read_int(dict_find(iter, *order_keys[i]), &val)) {
        s_settings.tile_order[i] = (uint8_t)val;
        got_settings = true;
      }
      if (tuple_read_int(dict_find(iter, *enable_keys[i]), &val)) {
        set_tile_enabled((TileId)i, val != 0);
        got_settings = true;
      }
    }
  }
  if (tuple_read_int(dict_find(iter, MESSAGE_KEY_LingerTenths), &val)) {
    if (val < 5) val = 5;
    if (val > 50) val = 50;
    s_settings.linger_ms = (uint16_t)(val * 100);
    got_settings = true;
  }
  enum { F_U8 = 0, F_BOOL = 1, F_U16 = 2, F_U32 = 3 };
  static const struct { const uint32_t *key; uint16_t off; uint8_t kind; } k_int_fields[] = {
    { &MESSAGE_KEY_Quick1Minutes,        offsetof(FlipSettings, quick_minutes[0]),      F_U8 },
    { &MESSAGE_KEY_Quick2Minutes,        offsetof(FlipSettings, quick_minutes[1]),      F_U8 },
    { &MESSAGE_KEY_Quick3Minutes,        offsetof(FlipSettings, quick_minutes[2]),      F_U8 },
    { &MESSAGE_KEY_VibrationMode,        offsetof(FlipSettings, vibration),             F_U8 },
    { &MESSAGE_KEY_SplashColor,          offsetof(FlipSettings, splash_color),          F_U32 },
    { &MESSAGE_KEY_PomoWorkMinutes,      offsetof(FlipSettings, pomo_work_min),         F_U8 },
    { &MESSAGE_KEY_PomoBreakMinutes,     offsetof(FlipSettings, pomo_break_min),        F_U8 },
    { &MESSAGE_KEY_PomoLongBreakMinutes, offsetof(FlipSettings, pomo_long_break_min),   F_U8 },
    { &MESSAGE_KEY_PomoRounds,           offsetof(FlipSettings, pomo_rounds),           F_U8 },
    { &MESSAGE_KEY_SpeakerChime,         offsetof(FlipSettings, speaker_chime),         F_BOOL },
    { &MESSAGE_KEY_SpeakerVolume,        offsetof(FlipSettings, speaker_volume),        F_U8 },
    { &MESSAGE_KEY_TouchEnabled,         offsetof(FlipSettings, touch_enabled),         F_BOOL },
    { &MESSAGE_KEY_MetroBpm,             offsetof(FlipSettings, metro_bpm),             F_U8 },
    { &MESSAGE_KEY_MetroMode,            offsetof(FlipSettings, metro_mode),            F_U8 },
    { &MESSAGE_KEY_BackButtonMode,       offsetof(FlipSettings, back_mode),             F_U8 },
    { &MESSAGE_KEY_IntervalWorkSec,      offsetof(FlipSettings, interval_work_sec),     F_U16 },
    { &MESSAGE_KEY_IntervalRestSec,      offsetof(FlipSettings, interval_rest_sec),     F_U16 },
    { &MESSAGE_KEY_IntervalRounds,       offsetof(FlipSettings, interval_rounds),       F_U8 },
    { &MESSAGE_KEY_TipDefaultPct,        offsetof(FlipSettings, tip_default_pct),       F_U8 },
  };
  uint8_t *sbase = (uint8_t *)&s_settings;
  for (uint8_t i = 0; i < ARRAY_LENGTH(k_int_fields); ++i) {
    if (!tuple_read_int(dict_find(iter, *k_int_fields[i].key), &val)) continue;
    uint8_t *dst = sbase + k_int_fields[i].off;
    if (k_int_fields[i].kind == F_U8) *dst = (uint8_t)val;
    else if (k_int_fields[i].kind == F_BOOL) *dst = val ? 1 : 0;
    else if (k_int_fields[i].kind == F_U16) { uint16_t v16 = (uint16_t)val; memcpy(dst, &v16, 2); }
    else { uint32_t v32 = (uint32_t)val; memcpy(dst, &v32, 4); }
    got_settings = true;
  }
  static const uint32_t *const wc_label_keys[FLIP_WC_CITY_COUNT] = {
      &MESSAGE_KEY_WcLabel1, &MESSAGE_KEY_WcLabel2, &MESSAGE_KEY_WcLabel3
  };
  static const uint32_t *const wc_offset_keys[FLIP_WC_CITY_COUNT] = {
      &MESSAGE_KEY_WcOffset1, &MESSAGE_KEY_WcOffset2, &MESSAGE_KEY_WcOffset3
  };
  for (uint8_t i = 0; i < FLIP_WC_CITY_COUNT; ++i) {
    if ((tuple = dict_find(iter, *wc_label_keys[i])) && tuple->type == TUPLE_CSTRING) {
      snprintf(s_settings.wc_label[i], FLIP_WC_LABEL_LEN, "%s", tuple->value->cstring);
      got_settings = true;
    }
    if (tuple_read_int(dict_find(iter, *wc_offset_keys[i]), &val)) {
      s_settings.wc_offset_min[i] = (int16_t)val;
      got_settings = true;
    }
  }

  if (got_settings) {
    flip_settings_sanitize(&s_settings);
    // Avoid snapping launch motion, rewriting flash, or clobbering on-watch tweaks when unchanged.
    if (memcmp(&before, &s_settings, sizeof(FlipSettings)) == 0) {
      if ((got_plugin_update || got_custom_apps) && s_canvas) layer_mark_dirty(s_canvas);
      return;
    }
    cancel_motion();
    flip_settings_save(&s_settings);
    bool metro_changed = before.metro_bpm != s_settings.metro_bpm ||
                         before.metro_mode != s_settings.metro_mode;
    if (!s_metro.running && metro_changed) {
      s_metro.bpm = s_settings.metro_bpm;
      s_metro.mode = s_settings.metro_mode;
      metronome_model_save(&s_metro);
    }
    bool pomo_changed = before.pomo_work_min != s_settings.pomo_work_min ||
                        before.pomo_break_min != s_settings.pomo_break_min ||
                        before.pomo_long_break_min != s_settings.pomo_long_break_min ||
                        before.pomo_rounds != s_settings.pomo_rounds;
    if (s_pomo.state == POMO_IDLE && pomo_changed) {
      pomodoro_model_reset(&s_pomo, s_settings.pomo_work_min, s_settings.pomo_rounds);
      pomodoro_model_save(&s_pomo);
    }
    bool iv_changed = before.interval_work_sec != s_settings.interval_work_sec ||
                      before.interval_rest_sec != s_settings.interval_rest_sec ||
                      before.interval_rounds != s_settings.interval_rounds;
    if (s_interval.state == INTERVAL_IDLE && iv_changed) {
      interval_model_reset(&s_interval, s_settings.interval_work_sec,
                           s_settings.interval_rest_sec, s_settings.interval_rounds);
      interval_model_save(&s_interval);
    }
    if (before.tip_default_pct != s_settings.tip_default_pct) {
      s_tip.tip_pct = s_settings.tip_default_pct;
      tip_model_save(&s_tip);
    }
    touch_sync();
    if (!tile_enabled(s_tile)) {
      s_tile = first_enabled_tile();
      if (s_screen != SCREEN_PREVIEW) {
        s_dwell_suppressed = false;
        enter_screen(SCREEN_PREVIEW);
        return;
      }
    }
    if (s_canvas) {
      ScreenLayerData *data = screen_layer_data(s_canvas);
      data->tile = s_tile;
      data->flashlight_on = s_flashlight_on;
      data->lantern_color = s_lantern_color;
      layer_mark_dirty(s_canvas);
    }
    if (s_screen == SCREEN_PREVIEW && !s_dwell_suppressed) start_preview_dwell();
  } else if (got_plugin_update && s_canvas) {
    layer_mark_dirty(s_canvas);
  }
}

static void window_load(Window *window) {
  ui_init();
  s_font_14_bold = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
#if IS_COMPACT
  s_font_24_bold = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
#else
  s_font_28_bold = fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD);
#endif
  Layer *root = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(root);
  s_splash_ring = gpath_create(&(GPathInfo){ARRAY_LENGTH(s_ring_points), s_ring_points});
  s_splash_body = gpath_create(&(GPathInfo){ARRAY_LENGTH(s_body_points), s_body_points});
  s_tri_path = gpath_create(&(GPathInfo){ARRAY_LENGTH(s_tri_points), s_tri_points});
  s_d4_path = gpath_create(&(GPathInfo){ARRAY_LENGTH(s_d4_points), (GPoint *)s_d4_points});
  s_d10_path = gpath_create(&(GPathInfo){ARRAY_LENGTH(s_d10_points), (GPoint *)s_d10_points});
  s_d20_path = gpath_create(&(GPathInfo){ARRAY_LENGTH(s_d20_points), (GPoint *)s_d20_points});
  s_bt_connected = connection_service_peek_pebble_app_connection();
  connection_service_subscribe((ConnectionHandlers){
      .pebble_app_connection_handler = bt_connection_handler});
  s_previous_clip = layer_create(bounds);
  layer_set_clips(s_previous_clip, true);
  layer_add_child(root, s_previous_clip);
  s_previous_canvas = layer_create_with_data(bounds, sizeof(ScreenLayerData));
  layer_set_update_proc(s_previous_canvas, canvas_update);
  layer_add_child(s_previous_clip, s_previous_canvas);
  layer_set_hidden(s_previous_clip, true);
  s_canvas = layer_create_with_data(bounds, sizeof(ScreenLayerData));
  ScreenLayerData *data = screen_layer_data(s_canvas);
  data->screen = s_screen;
  data->tile = s_tile;
  data->flashlight_on = s_flashlight_on;
  data->lantern_color = s_lantern_color;
  layer_set_update_proc(s_canvas, canvas_update);
  layer_add_child(root, s_canvas);
#ifdef PBL_TOUCH
  window_set_touch_bridge_disabled(window, true);
#endif
  touch_sync();
  start_launch_motion();
}

static void window_unload(Window *window) {
  stop_app_timer(&s_motion_timer);
  stop_active_services();
#ifdef PBL_TOUCH
  if (s_touch_subscribed) {
    touch_service_unsubscribe();
    s_touch_subscribed = false;
  }
#endif
  if (!s_exit_persisted) {
    persist_all();
    update_app_glance();
    s_exit_persisted = true;
  }
  layer_destroy(s_previous_canvas);
  s_previous_canvas = NULL;
  layer_destroy(s_previous_clip);
  s_previous_clip = NULL;
  if (s_splash_ring) gpath_destroy(s_splash_ring);
  if (s_splash_body) gpath_destroy(s_splash_body);
  if (s_tri_path) gpath_destroy(s_tri_path);
  if (s_d4_path) gpath_destroy(s_d4_path);
  if (s_d10_path) gpath_destroy(s_d10_path);
  if (s_d20_path) gpath_destroy(s_d20_path);
  s_splash_ring = s_splash_body = s_tri_path = s_d4_path = s_d10_path = s_d20_path = NULL;
  connection_service_unsubscribe();
  layer_destroy(s_canvas);
  s_canvas = NULL;
  ui_deinit();
}

static ScreenId initial_wakeup_screen(void) {
  WakeupId id;
  int32_t cookie = 0;
  bool valid = launch_reason() == APP_LAUNCH_WAKEUP && wakeup_get_launch_event(&id, &cookie);
  if (valid && cookie == FLIP_TIMER_WAKE_COOKIE) {
    APP_LOG(APP_LOG_LEVEL_INFO, "Timer wakeup launch id=%ld", (long)id);
    timer_model_handle_wakeup(&s_timer, id, cookie);
    if (flip_should_route_wakeup(launch_reason(), APP_LAUNCH_WAKEUP, valid, cookie,
                                 FLIP_TIMER_WAKE_COOKIE, s_timer.state, TIMER_EXPIRED)) {
      return SCREEN_TIMER_DONE;
    }
  } else if (valid && cookie == FLIP_POMO_WAKE_COOKIE) {
    APP_LOG(APP_LOG_LEVEL_INFO, "Pomodoro wakeup launch id=%ld", (long)id);
    pomodoro_model_handle_wakeup(&s_pomo, id, cookie);
    if (s_pomo.state == POMO_WORK_DONE || s_pomo.state == POMO_BREAK_DONE) {
      return SCREEN_POMODORO;
    }
  } else if (valid && cookie == FLIP_INTERVAL_WAKE_COOKIE) {
    APP_LOG(APP_LOG_LEVEL_INFO, "Interval wakeup launch id=%ld", (long)id);
    IntervalEvent iv_evt = INTERVAL_EVT_NONE;
    interval_model_handle_wakeup(&s_interval, id, cookie, &iv_evt);
    if (iv_evt != INTERVAL_EVT_NONE || s_interval.state == INTERVAL_COMPLETE) {
      return SCREEN_INTERVAL;
    }
  }
  return SCREEN_PREVIEW;
}

static void init(void) {
  s_exit_persisted = false;
  s_dwell_suppressed = false;
  timer_model_load(&s_timer);
  stopwatch_model_load(&s_stopwatch);
  flip_settings_load(&s_settings);
  flip_custom_apps_load(&s_custom_apps);
  tally_model_load(&s_tally);
  pomodoro_model_load(&s_pomo, s_settings.pomo_work_min, s_settings.pomo_rounds);
  dice_model_init(&s_dice, (uint32_t)stopwatch_now_ms());
  dice_model_load_mode(&s_dice);
  metronome_model_load(&s_metro, s_settings.metro_bpm, s_settings.metro_mode);
  interval_model_load(&s_interval, s_settings.interval_work_sec,
                      s_settings.interval_rest_sec, s_settings.interval_rounds);
  tip_model_load(&s_tip, s_settings.tip_default_pct);
  world_clock_model_load(&s_wc);
  s_compass_data.compass_status = CompassStatusDataInvalid;
  int saved_color = persist_read_int(400);
  s_lantern_color = saved_color >= 0 && saved_color < 3 ? saved_color : 0;
  s_forward_button = determine_forward_button();
  s_tile = (s_forward_button == BUTTON_ID_UP) ? last_enabled_tile() : first_enabled_tile();
  s_screen = initial_wakeup_screen();
  if (s_screen == SCREEN_TIMER_DONE) {
    s_tile = TILE_TIMER;
    if (!s_timer.alerted) {
      start_timer_alert();
      timer_model_mark_alerted(&s_timer);
    }
  } else if (s_screen == SCREEN_POMODORO) {
    s_tile = TILE_POMODORO;
    if (!s_pomo.alerted) {
      start_timer_alert();
      pomodoro_model_mark_alerted(&s_pomo);
    }
  } else if (s_screen == SCREEN_INTERVAL) {
    s_tile = TILE_INTERVAL;
    if (s_interval.state == INTERVAL_COMPLETE && !s_interval.alerted) {
      start_timer_alert();
      interval_model_mark_alerted(&s_interval);
    }
  }
  wakeup_service_subscribe(wakeup_handler);
  app_focus_service_subscribe_handlers((AppFocusHandlers){.will_focus = app_focus_handler, .did_focus = app_did_focus});
  app_message_register_inbox_received(inbox_received_handler);
  app_message_open(1024, 128);
  s_window = window_create();
  window_set_background_color(s_window, GColorBlack);
  window_set_click_config_provider(s_window, click_config_provider);
  window_set_window_handlers(s_window, (WindowHandlers){.load = window_load, .unload = window_unload});
  window_stack_push(s_window, true);
  schedule_refresh();
  APP_LOG(APP_LOG_LEVEL_INFO, "Toolbox Carousel (FlipUtils) started reason=%d forward=%d heap=%u",
          launch_reason(), s_forward_button, (unsigned)heap_bytes_free());
}

static void deinit(void) {
  app_focus_service_unsubscribe();
  stop_app_timer(&s_motion_timer);
  stop_active_services();
#ifdef PBL_TOUCH
  if (s_touch_subscribed) {
    touch_service_unsubscribe();
    s_touch_subscribed = false;
  }
#endif
  if (!s_exit_persisted) {
    persist_all();
    update_app_glance();
    s_exit_persisted = true;
  }
  app_message_deregister_callbacks();
  window_destroy(s_window);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
