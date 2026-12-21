# Toolbox Carousel (FlipUtils)

Toolbox Carousel (FlipUtils) is a **Pebble Time 2 / Emery** (SDK 4.44, Manifest v2) utility watchapp with twelve quick-launchable tools in one carousel.

![Toolbox Carousel preview](preview_emery.gif)

`Timer → Lantern → Stopwatch → Tally → Pomodoro → Dice → Compass → Find Phone → Metronome → Interval (HIIT) → Tip & Split → World Clock`

- **Pebble App Store:** https://apps.repebble.com/193e37188d9341e7b19720a3
- **Current version:** `2.2.0`

## Carousel & Navigation

Set Toolbox Carousel (FlipUtils) as an Up or Down Quick Launch, then hold that button from any watchface. Up and Down (or vertical **Emery Touch** swipes) flip through your enabled tools with the **198 ms Pogo hop**. If Quick Launched from Up, Up moves forward; if Quick Launched from Down, Down moves forward.

Pause on a highlighted tool for the **Tug-then-Snap** auto-open transition, or press **Select** (or tap the screen when Touch is enabled) to jump in immediately. Entry animations play on every carousel icon, paired with 1-bit aliased **Lucide** sidebar icons across all tools.

Configure **Back** button behaviour in settings with three modes:
- **Watchface** (default): return straight to the watchface.
- **Carousel**: return to the tool carousel.
- **Step Back**: step back through sub-screens, then the carousel, then the watchface.

## Utilities

### 1. Timer (Coral)
- Three configurable quick presets (`1–60` min) plus a custom `MM:SS` editor.
- Keeps counting after you leave, persists epoch time, wakes the watch with Pebble Wakeup, plays optional **Ending Vibration** and **Emery Speaker Chime**, and displays a live **App Glance** countdown subtitle in the watch launcher.

### 2. Lantern Flashlight (Mint controls)
- Full-screen **White / Warm / Red** light using Emery's RGB backlight override.
- Up/Down (or vertical Touch swipe) cycles colours; Select (or tap) toggles power.

### 3. Stopwatch (Blue)
- 99-lap retained history with relative duration bars, session summary, best-lap highlighting, lap review, and an **App Glance** subtitle when running or paused with laps.

### 4. Tally Counter (Amber)
- Three persistent counters (`0–9999`) with combined `ALL` sum.
- Up/Down adjust (hold-to-repeat) — or tap upper/lower half of the screen with **Emery Touch**; Select switches slots; Long-Select resets the active slot.

### 5. Pomodoro (Tomato / Teal)
- Configurable Focus, Short Break, Long Break, and Rounds with Pebble Wakeups, **Emery Speaker Chime**, and live **App Glance** phase countdown.

### 6. Dice & Coin (Purple)
- Six modes: `COIN`, `D4`, `D6`, `D10`, `D20` (`CRIT!` / `FUMBLE` callouts + optional **Speaker fanfare**), and `2D6`, with polyhedral dice shapes.
- Press **Select** or **flick your wrist** (accelerometer tap, active only while Dice is open) to roll.

### 7. Compass (Black & Cyan)
- Live magnetic compass heading with smooth updates, 12-tick bezel, bearing (`000–359`), cardinal label, and Select course lock.

### 8. Find Phone (Emerald · Pebble Plugin)
- Subscribes to `phone/phone_state` (`battery_level`, `charging`) for live battery % and Bluetooth link status.
- Dynamically discovers `phone/find_my_phone` via `Pebble.enumeratePlugins()` so Select rings or silences your phone (requires optional `FindMyPhone` permission on Pebble Mobile App 2.0; degrades cleanly to status-only when unavailable).

### 9. Metronome (Teal · Emery Speaker + Haptics)
- 30–240 BPM adjustable with Up/Down (hold-to-repeat steps by ±5 BPM) and 4/4 visual downbeat pulse dots.
- Uses Emery's **Speaker API** (`speaker_play_tone`) plus haptic ticks. Select starts/stops; Long-Select cycles `SPKR+VIBE` → `SPKR ONLY` → `VIBE ONLY`.

### 10. Interval (HIIT)
- Configurable work/rest durations and round counts with speaker chimes, haptics, and background wakeups.

### 11. Tip & Split
- Instant bill amount, tip percentage (with configurable default), and per-person split calculator.

### 12. World Clock
- Three offline configurable cities with day/night labels and a `±1h` time scrubber.

## Companion Settings (`Timeline Pop` · Bundled `configPage`)

Offline single-file Manifest v2 `src/config.html` with live two-way `Pebble.sendMessage` sync:
- **Carousel & Order:** Live splash preview plus drag-and-drop (`⋮⋮`) and ▲/▼ reorderable 12-utility list with enable/disable toggles.
- **Controls & Look:** 3-mode **Back Button** picker, auto-open delay slider & chips, 64-colour Pebble splash matrix with automatic contrast math, and Emery Touch toggle.
- **Tools & Alerts:** Quick timer presets, Pomodoro & Interval (HIIT) defaults, Metronome BPM/audio defaults, default tip %, World Clock cities, Ending Vibration, optional **Emery Speaker Chime** volume, and JSON preset export/import.

## Build & Install

Requirements: Pebble SDK 4.44+ and `pebble-tool` 5.3.0+.

```sh
./scripts/install.sh                      # build & install on Emery emulator
./scripts/install.sh --phone <phone-ip>   # install directly to your phone IP
./scripts/install.sh --cloudpebble        # install via CloudPebble / phone bridge
```

Build output is written to `build/pebble_flip_utils.pbw`. To strip local source-map paths before sharing a `.pbw` artifact:

```sh
python3 scripts/scrub_pbw.py build/pebble_flip_utils.pbw dist/Flip_Utils_store.pbw
```

## Testing

Run the companion config test suite:

```sh
node tests/test_companion_config.js
```

Host C unit tests live in `tests/test_*.c` (with Pebble stubs in `tests/stubs/pebble.h`) and can be compiled and run with `cc`.

## Architecture

- `src/c/main.c`: 12-utility carousel, screens, motion layers, App Glances, Speaker chimes, Touch & Dice accel handlers.
- `src/c/settings.*`: Schema-v7 settings persistence with automatic v1–v6 migration.
- `src/c/utility_ui.*`: Shared ActionBar layout, nudge physics, and 1-bit Lucide sidebar icons.
- `src/c/logic.h`, `src/c/motion.h`, `src/c/compass_logic.h`: Navigation, transition curves, and compass helpers.
- `src/c/*_model.*`: Pure-C unit-tested models (`timer`, `stopwatch`, `tally`, `pomodoro`, `dice`, `metronome`, `interval`, `tip`, `world_clock`).
- `src/pkjs/index.js`: Manifest v2 PKJS plugin subscriptions (`phone/phone_state`, `phone/find_my_phone`) and `configmessage` handler.
- `src/config.html`: Offline bundled **Timeline Pop** companion UI.
- `resources/icons/`, `icon_80x80.png`, `icon_144x144.png`: B&W Pebble Flip Watch icons.
- `scripts/install.sh`, `scripts/scrub_pbw.py`, `scripts/generate_carousel_gif.py`: Build, privacy-scrub, and preview-GIF helpers.
- `tests/`: 13 host C unit test suites + companion config test suite.

## Third-Party Notices

See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) and [licenses/Lucide-LICENSE](licenses/Lucide-LICENSE).
