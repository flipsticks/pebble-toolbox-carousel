# Back to the watchface

On 18 November 2026 the five host suites and a host simulation with stubbed Pebble services passed.
The simulation exercised Back on every app screen, including both Custom fields and lap review.
It checked the watchface exit path, timer and stopwatch state, and dismissal of a finished timer.
The Emery regression now checks app exit from Custom minutes, Custom seconds, and lap review.
This revision still needs verification on an emulator or physical watch.

---

# Stopwatch return after a timer alert

On 18 November 2026 all five host suites passed. A host simulation also exercised the actual
button handlers with the Pebble services stubbed. It verified Select and Down dismissal,
continued timing, paused elapsed time, return to the selected lap and Session, and Back exit.
It also covered held buttons, a disabled Stopwatch, and an alert arriving during app exit.
The Emery test now includes an alarm interrupting lap review. The new return path still needs a
run on the emulator or a physical watch.

---

# Timer control changes

Verified on 18 November 2026 with Pebble SDK 4.44 and the Emery emulator.

- Up wraps from the first preset into Custom. Down from the last numeric preset enters the same
  minutes editor. Holding either button through entry preserves the value. Back returns to the
  Custom row and leaves it selected.
- Select and Down dismiss a finished countdown to presets. A held Down also leaves the selected
  preset in place after a paused reset. A fresh Select starts the selected numeric preset.
- A short timer fired after exiting to the watchface. Select dismissed it and the app reopened
  idle on its next ordinary launch. Back from Done also exited to the watchface and cleared the timer.
- Holding Up into lap review kept the newest lap visible. A new press browsed laps. Holding Down
  to stop the stopwatch left the Session summary open until another press reset it.
- All five host suites passed. Timer model regressions cover late, duplicate and mismatched wakeups
  and releasing a scheduled wakeup when the foreground countdown reaches zero.

Run `python tests/emery_timer_controls.py` after building, with pebble-tool's Python environment
and an idle Emery emulator using the default settings. It checks the Custom and Select interactions
against the rendered watch display. Physical-watch testing is pending.

---

# Flip Utils 1.3.1 verification

Verified on 28 October 2026, Pebble SDK 4.33.1, Emery QEMU at 200 × 228 px.

- All five host suites pass: navigation, settings, Timer, Stopwatch and motion. Motion uses UBSan;
  both feedback directions are mirrored and bounded, with exact final positions and deadlines.
- Native build: 22,202 B RAM footprint, 108,870 B available heap, 4,253 B resources. No C warnings;
  the SDK retains its existing RWX LOAD-segment linker warning.
- Native screenshots verify full-width Timer presets, custom editor and Done; live/paused rail;
  the approved Lucide reset asset; newest-first lap labels; Session; and all Lantern colours.
- Recorded pause/resume frames keep the white dial anchors stationary. Up/Down selection frames
  show opposite local motion. The custom editor still rejects zero and clears EMPTY on valid input.
- Lantern recordings show actual cards moving and resizing both ways, vertical lit-colour changes,
  and the existing power transition. Rapid entry still settles on the intended utility.
- Back’s departure reaches the watchface. A three-second countdown still wakes the app after exit
  and shows full-width Done. Cleanup logs report zero retained app heap and no app crash.
- The final PBW was reinstalled after the lap clipping and bar-scale corrections. A five-lap native
  recording verifies outgoing rows never draw below y=194. The final three remain newest-first.
- Static layouts and sampled motion frames were visually reviewed. Default Ink, White Lantern and
  the 1.5-second linger were restored after testing.

Physical-watch testing has not been performed. Recordings show emulator pixels; they do not measure
physical display latency or light output. The exit slides over the splash colour because the SDK
cannot expose the watchface beneath an app. Alarm-during-departure and focus-loss handling were code
reviewed; ordinary background Wakeup was exercised. The release PBW is the same artifact used in
the final native verification.

---

# Flip Utils 1.3.0 verification summary

Verified on 27 October 2026 with Pebble SDK 4.33.1 and Emery QEMU. The PBW targets
Pebble Time 2 / Emery only. Native screenshots are 200 × 228 pixels.

## Automated checks

- Navigation, Wakeup routing, settings validation/migration, Timer, and Stopwatch host checks pass.
- Motion checks pass with Undefined Behavior Sanitizer. They cover the existing 198 ms Pogo and
  200 ms Punch, plus bounded local feedback at every duration from 100–200 ms.
- New Stopwatch regressions cover pausing after a clock rollback following a recorded lap, saving
  and restoring that session, and resuming an unfinished interval without counting paused time.
- Both PebbleKit JS files pass syntax checks. The actual compiled companion bundle passes its
  bridge test: Ink zero, Blue, and Coral values survive save/reopen and send under AppMessage key 11.
- Final production build succeeds: 20,658 B RAM footprint, 110,414 B available heap, 4,092 B resources.
  No C compiler warnings. The SDK linker still reports its existing RWX LOAD-segment warning.

## Native interaction and visual checks

| Scenario | Evidence |
|---|---|
| Quick dial setup | Presets remain selectable; Custom opens only on Select. Minutes/seconds and empty-input error inspected. |
| Quick dial countdown | Coral dial, remaining-time ring, pause, reset, Done, and repeat inspected. |
| Timer recovery | A paused countdown survives exit/relaunch. A three-second timer exits, wakes the app in the background, and shows the same Done screen as foreground expiry. |
| Input correction | Entering a valid custom duration clears EMPTY immediately; position dots remain. |
| Lap ladder | Idle, running, three recorded laps, pause, relative bars, total footer, review and Session inspected. |
| Session recovery | Paused elapsed time and all three laps restored after exit/relaunch, then reviewed again. |
| Held Stop | A 600 ms Down press stops into Session without resetting. A separate press resets. |
| Lantern | White, Warm and Red match the selected 64-colour display values. Off-state cards and power toggles inspected. |
| Held colour button | A 600 ms Up press advances one colour, without repeating through the palette. |
| Lantern persistence | Red survives exit/relaunch; White is restored at the end of testing. |
| Motion interruption | Select during carousel motion opens the intended Lantern and settles to its full white screen. |
| Runtime cleanup | App exit logs report `Still allocated <0B>`; no Flip Utils crash log observed. |

The native run captured all three utilities and their key states. Recordings use QEMU screen pixels
sampled around 30 fps; GIF durations round to 10 ms. They are not measurements of physical-watch
display latency. Static screenshots were visually reviewed for clipping, legibility, colour and
rail placement.

The final PBW was installed and checked again after the validation-label fix. A stale emulator
connection required a restart, and a recorder hit a partial screenshot-file write; neither produced
a Flip Utils crash. The final focused alarm run completed successfully. Release recordings use
completed captures only. Ink, White Lantern colour, and the default 1.5-second linger were restored.

## Limits

Physical-watch testing has not been performed. Actual light output, battery use and optical colour
remain to be checked on the watch. Focus-loss light release and did-focus restoration were reviewed
in code; notification preemption was not separately exercised. No continuous motion runs while idle.

## Reproduce the host checks

From the repository root, with a C11 compiler and Node.js:

```sh
set -e
mkdir -p build/host-tests
cc -std=c11 -Wall -Wextra -Werror tests/test_logic.c -o build/host-tests/logic
cc -std=c11 -Wall -Wextra -Werror -Itests/stubs tests/test_settings.c src/c/settings.c -o build/host-tests/settings
cc -std=c11 -Wall -Wextra -Werror -fsanitize=undefined tests/test_motion.c -o build/host-tests/motion
cc -std=c11 -Wall -Wextra -Werror -Itests/stubs tests/test_timer_model.c src/c/timer_model.c -o build/host-tests/timer
cc -std=c11 -Wall -Wextra -Werror -Itests/stubs tests/test_stopwatch_model.c src/c/stopwatch_model.c -o build/host-tests/stopwatch
for test in build/host-tests/*; do "$test"; done
node --check src/pkjs/config.js
node --check src/pkjs/index.js
pebble build
pebble install --emulator emery
```
