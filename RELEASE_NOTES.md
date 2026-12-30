# Toolbox Carousel (FlipUtils) 2.4.0

Added support for Pebble 2 Duo (`flint`) and Pebble Round 2 (`gabbro`) alongside Pebble Time 2 (`emery`) — only Pebble Time 2 has been tested on physical hardware so far;
Built bespoke Pebble Round 2 layouts with curved top/bottom bezel titles and footers, a curved right-edge action rail, and enlarged dials, cards, and icons;
Updated Settings to automatically hide options unsupported by the connected watch's hardware (touch on Pebble 2 Duo, speaker chimes on Pebble Round 2) and list them under a collapsible "Unavailable on `<Watch>`" submenu;
Optimised RAM footprint (~9.5 KB free heap on Pebble 2 Duo's 64 KB budget) and removed software 64-bit division helpers.

# Toolbox Carousel (FlipUtils) 2.3.1

Updated the app and watch menu icons to a cleaner black and white Rolodex design.

# Toolbox Carousel (FlipUtils) 2.3.0

Added custom apps - pin any app or shortcut from your watch alongside the built-in widgets;
Added touch controls across all utilities and made World Clock a bit more lively;
Cleaned up Settings and fixed carousel scroll direction so binding Up and Down jumps straight to the top or bottom;
Fixed Find My Phone ringing/stopping, Metronome vibration, permission prompts, and other small bugs.

# Toolbox Carousel (FlipUtils) 2.2.0

Replaced Deck with Interval HIIT timer, Tip & Split, and World Clock utilities;
Added entry animations for all carousel icons, polyhedral dice shapes, and smoother linger/return transitions;
Fixed live compass heading updates and streamlined Find Phone with Bluetooth link status;
Misc memory and battery optimizations.

# Toolbox Carousel (FlipUtils) 2.1.0

- **Unified 1-Bit Lucide Sidebar Icons:** Replaced mixed pixel/PNG icons with 20 sharp white-on-black 1-bit Aliased Lucide bitmaps (no grey anti-aliasing, zero heap bitmap allocation), with a taller Pause (`10×14`) and larger Stop (`12×12`). Removed 4 unused icon entries.
- **PebbleOS ActionBar Centering & Nudge Physics:** Consistent black sidebar across all tools (1 px dark divider on dark-canvas screens), optical centering, Emery slot coordinates (`54 / 114 / 174`, `cx = 184`), `-5 px` button-press nudge, and `144 ms` cubic ease-out release.
- **Disambiguated Actions:** Separate Refresh (`refresh-cw`) vs. Reset (`rotate-ccw`), Skip-forward (`▶|`) on Tally/Pomodoro, Lock/Unlock padlock on Compass, and Lap Flag / Lap List on Stopwatch.
- **3-Mode Back Button Setting:** Choose **Watchface** (default), **Carousel**, or **Step Back** (progressive sub-screen back steps before carousel and watchface). Settings schema v5 with automatic v4 migration.
- **Carousel "Tug then Snap" Auto-Open:** After waiting on a highlighted tool, the icon stretches left, snaps off-screen, and opens the utility. Cancelled immediately on any button press, touch tap, or focus loss.
- **Streamlined Settings Page:** Simplified Timeline Pop companion UI (`src/config.html`) with the Back Button picker at the top of Controls, Metronome Defaults under Tools, flatter utility rows, and cleaner copy.
- **Efficiency & Fixes:** Halved Stopwatch lap memory and flash storage (`uint32_t`, 2 chunks instead of 4, automatic v1→v2 migration); cached fonts, trig LUTs, O(1) glyph & best-lap lookups; 1 Hz dirty checking; safer Phone Ringing status (only updates when outbox send succeeds); fixed Compass lock angle math, live Metronome tempo reschedule, and Timer exit restoration.

# Toolbox Carousel (FlipUtils) 2.0.1

- Renamed display name to **Toolbox Carousel (FlipUtils)** across the app, settings page, and store listing copy.
- Added a 5-second animated carousel preview GIF (`screenshots/store/emery_00_carousel.gif` and `preview_emery.gif`).

# Toolbox Carousel (FlipUtils) 2.0.0

Manifest v2, Pebble Plugins, SDK 4.44 Emery hardware upgrades, and Timeline Pop companion UI:

- **New Carousel Utilities:**
  - **Phone Finder & Battery:** Live phone battery % and connectivity (`phone/phone_state`) plus dynamic `phone/find_my_phone` ringing on Select (optional `FindMyPhone` permission).
  - **Metronome:** 30–240 BPM pacer using Emery's **Speaker API** (`speaker_play_tone`) + haptic beats, 4/4 downbeat accent, and `SPKR+VIBE` / `SPKR ONLY` / `VIBE ONLY` modes.
  - **Complications Deck:** Displays up to 5 Pebble App favorite complications (`preferences/complications`) with watch-side caching and live refresh.
- **Existing Utility & SDK 4.44 Upgrades:**
  - **App Glances:** Live launcher countdown subtitle for running Timer & Pomodoro, plus active Stopwatch status.
  - **Emery Speaker Chime:** Configurable audio chime for Timer/Pomodoro alerts and Dice `D20` `CRIT!` / `FUMBLE` fanfare.
  - **Dice Flick-to-Roll:** Scoped accelerometer tap handler active only while Dice is focused.
  - **Emery Touch Controls:** Optional touch swipe/tap in the splash carousel, +/- tap in Tally Counter, and toggle/swipe in Lantern Flashlight.
  - **Settings Schema v4:** 10-tile `uint16_t` mask + speaker/touch/metronome defaults with automatic v1/v2/v3 migration.
- **Companion UI, Icons & Tooling:**
  - **Timeline Pop Settings (`src/config.html`):** Offline Manifest v2 bundled `configPage` replacing `@rebble/clay`, with live `configmessage` sync, 4 tabs, interactive splash preview, drag & ▲/▼ ordering, full 64-color Pebble matrix, live plugin status, and JSON preset backup.
  - **Crisp B&W Pebble Flip Watch Icons:** Refreshed `icon_144x144.png`, `icon_80x80.png`, `resources/icons/app-icon.svg`, and hand-pixelled 25×25 `resources/icons/menu-icon.png`.
  - **Install Script:** Added executable `scripts/install.sh` for Emery emulator, `--phone`, and `--cloudpebble`.

---

# Flip Utils 1.3.1

Refined motion and controls for Pebble Time 2 / Emery:

- Replace reset with the approved **Lucide Rotate CCW** library icon, including its ISC license.
- Add a **165 ms rightward departure** before returning to the watchface. Timer alarms interrupt
  that departure safely; Back still steps back within the custom editor and lap review.
- Make selection feedback directional, including Timer presets, custom values, field changes,
  lap review and Quick Launch carousel movement.
- Remove the Timer sidebar from presets, Custom and Done. Keep it for the running/paused timer.
- Keep the Timer circle stationary when pausing or resuming.
- Animate Lantern cards moving through the stack in **165 ms**, in both directions. Lit colour
  changes also move vertically; power toggles retain the 200 ms Punch.
- Place the newest lap at the top, pushing previous laps down with a restrained **180 ms** settle.
  Outgoing rows and bar-scale changes animate cleanly.

The 198 ms carousel Pogo, 200 ms entry Punch, companion settings and saved utility state remain
compatible. Built and checked in Emery QEMU; see `TEST_SUMMARY.md`.

## Install

Download `Flip_Utils_1.3.1_emery.pbw`. Enable the LAN developer connection in the Pebble companion,
keep the phone and computer on the same Wi-Fi, and use the address shown in the companion:

```sh
printf 'Phone IP from Pebble Developer Connection: '
read -r PEBBLE_PHONE_IP
pebble install --phone "$PEBBLE_PHONE_IP" Flip_Utils_1.3.1_emery.pbw
```

This release targets **Pebble Time 2 / Emery** only. Screenshots and recordings come from the native
Emery emulator at 200 × 228 px; physical-watch testing has not been performed.

---

# Flip Utils 1.3.0

Three new native utility designs for **Pebble Time 2 / Emery**: Quick dial Timer, Lap ladder
Stopwatch, and Lantern Flashlight. Each uses crisp lettering, short motion, and an action rail
without on-screen interaction hints.

- **Quick dial Timer — Coral.** Choose a preset with Up/Down and press Select to start; Custom also
  requires Select. A white dial and remaining-time ring show the countdown. Select pauses/resumes,
  Down resets a paused timer, and Select on Done repeats the same duration.
- **Lap ladder Stopwatch — Blue.** The current lap stays in the header, the newest three laps form
  a compact ladder, and total time stays in the footer. Up records a lap while running or opens lap
  review while paused. Down stops into a Session summary; a separate Down press resets. Select can
  resume from the summary. All 99 retained laps can be reviewed, including the best retained lap.
- **Lantern Flashlight — Mint controls.** White, Warm, and Red light colours cycle with Up/Down and
  are remembered between launches. Entering Flashlight lights the full screen in that colour;
  Select switches between the light and the colour picker. The lit screen contains no controls or
  text. Back and focus loss release the forced light.

The 1.2.0 splash system remains: **198 ms Pogo hop**, **200 ms Button punch**, icon/name-only splashes,
and a companion-configurable 64-colour palette with **Ink** as default. Existing companion settings,
timers, and stopwatch state remain compatible. Tile order, visibility, linger, quick timers, and
completion vibration remain configurable.

## Verification

The production Emery PBW builds successfully. Host checks pass for navigation, settings migration,
Timer behavior, Stopwatch persistence/clock correction, and motion bounds/deadlines. Native QEMU
screenshots and recordings cover all three utilities, including lap review, held-button protection,
and saved Lantern colour. See `TEST_SUMMARY.md` for the complete verification record and limits.

## Install on your watch

Download `Flip_Utils_1.3.0_emery.pbw` from this release. In the Pebble companion, enable **Settings →
Phone → Connectivity → Use LAN developer connection**, then **Devices → your watch → ⋯ → Dev
Connection**. Toggle Dev Connection off/on if already enabled. Keep the companion open and put the
phone and computer on the same Wi-Fi. Use the IPv4 address shown under the toggle. These steps follow
the [official LAN connection guide](https://developer.repebble.com/guides/tools-and-resources/developer-connection/#using-a-lan-connection).

From the folder containing the PBW:

```sh
printf 'Phone IP from Pebble Developer Connection: '
read -r PEBBLE_PHONE_IP
pebble install --phone "$PEBBLE_PHONE_IP" Flip_Utils_1.3.0_emery.pbw
```

The app supports Emery only. Open **Flip Utils → Settings → Splash colour** in the companion and
select **Save settings** to change the splash colour; Lantern's light colour is chosen on the watch.
