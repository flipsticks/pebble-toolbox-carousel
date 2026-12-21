"""Exercise timer controls on an idle Emery emulator with the default settings.

Run with pebble-tool's Python environment from the repository root after building.
The test installs the PBW, exercises Timer and Stopwatch, then clears the stopwatch session.
"""

import time
from pathlib import Path
from uuid import UUID

from libpebble2.communication import PebbleConnection
from libpebble2.communication.transports.qemu.protocol import QemuButton
from libpebble2.protocol.apps import AppRunState, AppRunStateRequest, AppRunStateStart
from libpebble2.services.install import AppInstaller
from libpebble2.services.screenshot import Screenshot
from pebble_tool.commands.emucontrol import send_data_to_qemu
from pebble_tool.sdk.emulator import ManagedEmulatorTransport
from PIL import Image

APP_ID = UUID("3e9077f1-498c-40cf-8ce9-2d2db51121ae")
CORAL = (255, 85, 85)


def check_timer_controls(watch, transport):
    def press(button, hold=0.06):
        send_data_to_qemu(transport, QemuButton(state=button))
        time.sleep(hold)
        send_data_to_qemu(transport, QemuButton(state=0))
        time.sleep(0.3)

    def display():
        rows = Screenshot(watch).grab_image()
        return Image.frombytes("RGB", (200, 228), b"".join(bytes(row) for row in rows))

    def expect_preset(row):
        screen = display()
        assert screen.getpixel((1, 1)) == (255, 255, 255)
        assert screen.getpixel((20, 54 + 43 * row)) == CORAL

    def exit_home():
        press(QemuButton.Button.Back)
        state = watch.send_and_read(AppRunState(command=3, data=AppRunStateRequest()), AppRunState)
        assert state.data.uuid != APP_ID, "Back kept Toolbox Carousel (FlipUtils) open"

    def launch():
        watch.send_packet(AppRunState(command=1, data=AppRunStateStart(uuid=APP_ID)))
        time.sleep(0.5)

    buttons = QemuButton.Button
    expect_preset(0)
    press(buttons.Up, hold=0.65)
    minutes = display()
    assert minutes.getpixel((20, 75)) == CORAL
    exit_home()  # Custom minutes.
    launch()
    press(buttons.Select)  # Timer tile to presets.
    expect_preset(0)
    press(buttons.Down)
    press(buttons.Down)
    expect_preset(2)
    press(buttons.Down, hold=0.65)
    assert display().tobytes() == minutes.tobytes()

    press(buttons.Select)  # Minutes to seconds.
    exit_home()  # Custom seconds.
    launch()
    press(buttons.Select)
    press(buttons.Up)
    press(buttons.Select)
    press(buttons.Up)      # One second.
    press(buttons.Select)  # Start.
    time.sleep(1.3)
    assert display().getpixel((199, 100)) == CORAL  # Full-width Done screen.
    press(buttons.Select, hold=0.65)
    expect_preset(3)
    time.sleep(1.3)
    expect_preset(3)

    # Give the stopwatch time to record two laps and open the older lap from Session.
    press(buttons.Select)
    press(buttons.Select)
    press(buttons.Down)  # From the retained one second to zero.
    press(buttons.Down)  # Wrap to 59 seconds.
    press(buttons.Select)
    exit_home()  # The countdown continues after leaving the app.
    launch()
    press(buttons.Down)  # Timer -> Lantern -> Stopwatch in default 10-tile order.
    press(buttons.Down)
    press(buttons.Select)
    press(buttons.Select)
    press(buttons.Up)
    press(buttons.Up)
    press(buttons.Down)
    summary = display().tobytes()
    press(buttons.Up)
    press(buttons.Up)
    older_lap = display().tobytes()
    assert older_lap != summary
    deadline = time.monotonic() + 90
    while display().getpixel((199, 100)) != CORAL:
        assert time.monotonic() < deadline, "Timer failed to interrupt lap review"
        time.sleep(0.25)
    time.sleep(0.25)  # Let the alarm reveal finish.
    press(buttons.Down, hold=0.65)
    assert display().tobytes() == older_lap, "Dismissal changed the selected lap"
    press(buttons.Select)
    assert display().tobytes() == summary, "Lap review lost its return to Session"
    press(buttons.Up)
    exit_home()  # Lap review.
    launch()
    press(buttons.Down)
    press(buttons.Down)
    press(buttons.Select)
    press(buttons.Down)
    assert display().tobytes() == summary, "Leaving lap review lost the session"
    press(buttons.Down)  # Reset the session for the next run.


if __name__ == "__main__":
    transport = ManagedEmulatorTransport("emery")
    watch = PebbleConnection(transport)
    watch.connect()
    watch.run_async()
    AppInstaller(watch, str(Path("build/pebble_flip_utils.pbw"))).install()
    time.sleep(2.5)  # Launch animation and default linger.
    check_timer_controls(watch, transport)
    print("PASS: Custom auto-entry, dismissal and return to the interrupted stopwatch lap on Emery")
