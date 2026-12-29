# Toolbox Carousel (FlipUtils)

Toolbox Carousel (FlipUtils) is a **Pebble Time 2, Pebble 2 Duo, and Pebble Round 2** (SDK 4.44, Manifest v2) utility watchapp with twelve quick-launchable tools in one carousel. Layouts and settings adapt automatically to each watch's display and hardware (note: only Pebble Time 2 has been tested on physical hardware).

![Toolbox Carousel preview](preview_emery.gif)

Default order (configurable): `Timer → Lantern → Stopwatch → Tally → Pomodoro → Dice → Compass → Find Phone → Metronome → Interval (HIIT) → Tip & Split → World Clock`

- **Pebble App Store:** https://apps.repebble.com/193e37188d9341e7b19720a3
- **Current version:** `2.4.0`

## Carousel & Navigation

Set Toolbox Carousel (FlipUtils) as an Up or Down Quick Launch, then press that button from any watchface. Up and Down (or vertical touch swipes) flip through your enabled tools with a fun hop (initial direction follows the shortcut key you bind).

Either linger on a tool, press **Select**, or tap the screen for it to open. You can set **Back** in settings to jump straight to the watchface, return to the carousel, or step back through screens.

## Tools

- **Timer:** 3 quick presets plus a custom `MM:SS` editor. Keeps running in the background with wakeups, optional speaker chime, and a launcher countdown.
- **Lantern:** Full-screen White, Warm, or Red backlight.
- **Stopwatch:** Up to 99 laps with a session summary and best-lap highlight.
- **Tally:** 3 saved counters with a combined total.
- **Pomodoro:** Focus, short/long breaks, and rounds with wakeups and speaker chimes.
- **Dice & Coin:** Coin, D4, D6, D10, D20, and 2D6. Press Select or flick your wrist to roll.
- **Compass:** Live heading with a lockable course marker.
- **Find Phone:** Phone battery and Bluetooth status, plus ring-my-phone where supported.
- **Metronome:** 30-240 BPM using the speaker, haptics, or both.
- **Interval (HIIT):** Work and rest rounds with speaker chimes, haptics, and background wakeups.
- **Tip & Split:** Quick bill, tip %, and per-person split calculator.
- **World Clock:** 3 offline cities with day/night labels and a ±1h time scrubber.

## Settings

Everything is configured offline in the Pebble app settings page (`src/config.html`): reorder or hide tools, pick a splash colour, choose Back button behaviour, set the auto-open delay, toggle touch controls, and tweak presets or alerts. You can also export/import your setup as JSON.

## Build & Install

Needs Pebble SDK 4.44+ and `pebble-tool` 5.3.0+.

```sh
./scripts/install.sh                    # build & install on Emery emulator
./scripts/install.sh --phone <phone-ip> # install directly to your phone IP
./scripts/install.sh --cloudpebble      # install via CloudPebble / phone bridge
```

Outputs `build/pebble_flip_utils.pbw`. If you're sharing a `.pbw`, you can strip local source-map paths with:

```sh
python3 scripts/scrub_pbw.py build/pebble_flip_utils.pbw dist/Flip_Utils_store.pbw
```

## Tests

- Companion config: `node tests/test_companion_config.js`
- Watch models: host C tests live in `tests/test_*.c` (with stubs in `tests/stubs/pebble.h`) and compile with `cc`.

## Notices

See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) and [licenses/Lucide-LICENSE](licenses/Lucide-LICENSE).
