# Toolbox Carousel (FlipUtils) 1.4.0 design and Emery layout

These coordinates describe the native implementation at 200 × 228 px. Root bounds are obtained from `layer_get_bounds()`. The utility action rail uses `ACTION_BAR_WIDTH`: 34 px on Emery, leaving a 166 px content width and content center x=83.

## Shared utility language

Utility text is an integer-scaled 5 × 7 alphabet from `utility_ui.*`; action icons use the same
pixel construction, except the licensed 21 px Lucide Rotate CCW reset bitmap. Text scale decreases when needed to fit its allowed width. Utility screens use
state/data labels and action glyphs, with no written interaction hints.

| Element | Native position |
|---|---|
| Content | x=0..165, y=0..227 |
| Black action rail | x=166..199, y=0..227 |
| Up / Select / Down icons | centers (183,45), (183,114), (183,183); nominal 21 px |
| Press feedback | active rail icon shifts 2 px left until release |
| Timer accent | Coral `#FF5555` |
| Stopwatch accent | Blue `#0055FF` |
| Lantern controls | Mint `#55FFAA` |
| Tally accent | Amber `#FFAA00` |
| Pomodoro accents | Tomato `#FF0055` (Focus), Teal `#00AA55` (Break) |
| Dice & Coin background | Purple `#AA55FF` |
| Compass accent | Cyan `#00AAFF` |

Unavailable action icons are omitted. The lit Lantern is the exception to the rail layout: its
selected colour fills the entire display. Timer presets, custom editor and Done also omit the rail.

## Splash and navigation

The splash design from 1.2.0 remains: solid configurable background, icon centered at (100,88), and
Gothic 28 Bold name in (8,141,184,38). No live value, border, status line, or navigation hint appears.
The companion colour defaults to Ink and chooses black/white artwork automatically for contrast.

**Pogo hop** lasts 198 ms. Icon and name follow separate vertical curves over seven 33 ms samples.
The icon squashes, stretches, travels 260 px on Emery, overshoots by 7 px, and settles; past navigation
reverses direction. The physical button sets visual direction independently of Quick Launch ordering. Ordinary app launch and Down Quick Launch slide up from the bottom (`direction = +1`); Up Quick Launch slides down from the top (`direction = -1`). Wakeup alarms skip that reveal.

**Button punch** lasts 200 ms. The outgoing splash stays full-width for 40 ms as the icon nudges
right. Over the remaining 160 ms, a cubic clip shrinks right to left, revealing the live utility
underneath; total icon nudge is 13 px. The clipped child retains full-screen bounds. The same 200 ms
clip reveal is used for forward utility-screen changes. Backward utility-screen changes use a
165 ms vertical slide. Exiting slides the canvas right over the configured splash colour for 165 ms,
then yields to the OS watchface without another app-window animation. Pebble cannot expose watchface
pixels to the app during the slide. Exits suppress input and stop local timers; an arriving Timer alarm
cancels the departure and shows Done. State changes take effect immediately, and new input may interrupt motion.

Linger remains 0.5–5.0 seconds, default 1.5 seconds, before automatic utility entry. Select opens it
immediately. The configured linger has no extra border-release or hold phase.

## Quick dial Timer

| State / element | Frame or extent |
|---|---|
| Preset heading | centered x=100, y=16, scale 2 |
| Preset rows | x=8, y=43/86/129/172, w=184, h=35; selected row Coral with 7 px corners |
| Preset labels | centered x=100, row y+10, scale 2 |
| Custom fields | x=8 and 104, y=64, w=88, h=90; active field Coral |
| Custom values / units | y=83 / 134; scale 5 / 2, automatically fitted to each field |
| Custom position dots | centers (93,190), (107,190), radius 3 |
| Live dial | white disc center (83,118), radius 68 on Coral |
| Remaining-time ring | rect (12,47,142,142), 7 px black radial band |
| Countdown / paused label | centered x=83, y=104 / 143, scale 4 / 2 |
| Original duration | centered x=83, y=201, scale 2 |
| Done check / name | center (100,102), nominal 40 px; name y=145, scale 3 |

Up/Down highlight numeric presets and automatically open the minutes editor on reaching Custom.
Select starts the highlighted preset. In Custom, Select moves Minutes → Seconds → Start. Back
steps back Seconds → Minutes → Presets (leaving Custom selected); on all other screens Back exits to the watchface.
Zero duration shows `EMPTY` and haptic feedback. On the live dial, Select pauses/resumes, and Down
resets only when paused. On Done, Select and Down return to the interrupted Stopwatch screen or,
by default, timer presets. A wakeup that launches the app has no interrupted screen. Back dismisses
to the watchface in either case. The alarm preserves the Stopwatch model, the selected lap, and the
screen that opened lap review. Held buttons need a fresh press to act on the restored screen.

Local motion offsets the selected row for 150 ms, a changed field for 120 ms, a field switch for
140 ms horizontally. Up/Down feedback follows the button direction with one small recoil; it does
not always bounce upward. The live dial stays stationary on pause/resume. Existing Wakeup failure text remains available
below the dial instead of the original-duration label when needed.

## Lantern Flashlight

White is `#FFFFFF`, Warm is `#FFFFAA`, and Red is `#FF0000`. The selected index is persisted on the
watch, independently of the companion splash colour. Invalid stored indices use White.

Entering Flashlight turns on the remembered colour. While lit, every pixel is that colour and the
backlight is forced on with the matching RGB override. Up/Down cycle colours while lit or off.
Select toggles the light; focus loss, Back, and teardown release the force and restore system colour.
Focus return reapplies the chosen colour only when the light is on.

The off-state selector uses a black background with Mint title, status, and rail glyphs:

| Element | Frame or extent |
|---|---|
| Lantern title | centered x=83, y=18, scale 2 |
| Upper colour strip | (25,48,116,13) |
| Selected card | (12,65,142,104), 6 px corners |
| Colour name | centered x=83, y=78, scale 2 |
| Sun / moon icon | center (83,132), nominal 37 px |
| Lower colour strip | (25,173,116,13) |
| Off status | centered x=83, y=202, scale 2 |

Up selects the upper neighbouring card; Down selects the lower. The cards move and resize through
the stack in 165 ms with a 6% landing overshoot, clipped below the title and above OFF. While lit,
colour changes slide vertically without overshoot. Power toggles retain the 200 ms clip reveal. There is no light timeout.

## Lap ladder Stopwatch

The running/paused screen separates the current lap, retained lap history, and session total:

| Element | Frame or extent |
|---|---|
| Blue current-lap header | (0,0,166,96) |
| Current lap or paused label | centered x=83, y=12, scale 2 |
| Current lap time | centered x=83, y=39, scale 4; centiseconds y=74, scale 2 |
| Newest three retained laps | row y=105/135/165; number x=12; duration right-aligned to x=152 |
| Relative-duration bars | x=12, row y+19, h=4, width 5..142 |
| Session total footer | (0,200,166,28), black; total text y=207 |

Bar width compares each of the three displayed laps with the longest of those three. A best retained
lap uses Blue; other bars are light grey. The newest lap is the first row. Insertion translates rows from −30 px to a small positive overshoot
and settles in 180 ms. A fourth outgoing row is clipped at y=195; bar widths interpolate between
the previous and final three-lap scales, avoiding an end-frame jump. While paused, Up
opens review if laps exist. Down stops into Session; a separate Down press resets. Repeated events
from holding Down are ignored for stop/reset, preserving that distinction.

**Session** uses a Blue header (0,0,166,39), total time at y=55, centiseconds at y=90, lap count at
y=122, a divider at y=149, and best retained lap at y=193. Up opens review, Select resumes the same
session, and Down resets to idle.

**Lap review** uses a Blue background and a white card (8,43,150,130). The lap label sits at y=57,
time at y=92, centiseconds at y=127, and an optional `BEST` label at y=151. The position indicator
is at y=193. Holding Up to enter review leaves the newest lap visible. A fresh Up/Down press browses
the retained laps with wraparound and 165 ms card feedback. Select returns to the screen that
opened review. Back exits to the watchface.

The existing model retains the newest 99 laps. On rollover, the oldest is discarded and display
numbers refer to the retained list. The main header uses `CURRENT` at the limit. Best time always
means the minimum of the retained laps. Stopwatch entry remains idle until Select.

## Tally Counter, Pomodoro, Dice & Coin, and Compass

- **Tally Counter:** Amber header `(0,0,166,44)` showing `TALLY 1..3`, white body with centered count at `y=84` (scale 6), optional `ALL` sum at `y=166`, and 3 slot indicator dots at `y=198`. Up/Down adjust (`0`..`9999`), Select switches slots, long-Select (600 ms) resets the active slot. Persist key `410`.
- **Pomodoro:** Tomato (`#FF0055`) Focus / Teal (`#00AA55`) Break screen with white dial center `(83,112)` r=62, 7 px black remaining-time radial band, `MM:SS` at `y=98`, round progress dots at `y=189`, and `R<n>/<total>` at `y=203`. Arms Wakeup cookie `0x504F4D4F`; persist key `420`.
- **Dice & Coin:** Purple (`#AA55FF`) screen with mode header at `y=16` and centered white card/coin/pips (`COIN`, `D4`, `D6`, `D10`, `D20`, `2D6`). Select rolls with a 240 ms tumble animation; Up/Down cycle modes and roll. Selected mode persists at key `430`.
- **Compass:** Black screen with Cyan (`#00AAFF`) bezel markers, 12 tick ring r=62 centered `(83,114)`, Coral North needle / White South tail, top bearing (`<CARDINAL> <DEG>` or calibration status), and optional locked course marker (`LOCK <DEG>`) toggled by Select. Subscribes to `compass_service` only while on screen and focused.

## Persistence and refresh

Settings schema 3 preserves and migrates both schema-1 (12 B) and schema-2 (16 B) records cleanly. Companion splash colour remains independent of all utility colours. Timer and Stopwatch models keep their existing persisted data; Lantern uses key 400, Tally uses key 410, Pomodoro uses key 420, and Dice mode uses key 430.

The live Stopwatch refreshes centiseconds every 50 ms while running. The running Timer, and a running
Timer's splash, reconcile expiry every 250 ms. Paused and obscured utilities stop periodic redraws. Motion/feedback uses 33 ms updates with the last
interval capped to the remaining duration. Short-lived timers are cancelled on screen changes.

## Verification

See `TEST_SUMMARY.md` for the final build, host checks, native Emery interaction run, and limitations.
