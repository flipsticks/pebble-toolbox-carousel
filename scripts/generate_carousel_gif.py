#!/usr/bin/env python3
"""Generate a seamless 200x228 Emery animated preview GIF using v2.2.0 FlipUtils motion physics."""

import argparse
from pathlib import Path
from PIL import Image

REPO = Path(__file__).resolve().parent.parent

W, H = 200, 228
BLACK = (0, 0, 0)
SPLIT_Y = 148  # Approximate divider between carousel icon and uppercase title text

FLIP_POGO_MS = 198
FLIP_LINGER_TUG_MS = 400
FLIP_LINGER_SNAP_MS = 165
FLIP_RETURN_CAROUSEL_MS = 200


def load_assets():
    splashes = {
        "timer": Image.open(REPO / "screenshots/release-2.2.0/splash_00_timer.png").convert("RGB"),
        "interval": Image.open(REPO / "screenshots/release-2.2.0/splash_09_interval.png").convert("RGB"),
        "tip": Image.open(REPO / "screenshots/release-2.2.0/splash_10_tip.png").convert("RGB"),
        "world_clock": Image.open(REPO / "screenshots/release-2.2.0/splash_11_world_clock.png").convert("RGB"),
    }
    live_interval = Image.open(REPO / "screenshots/store/emery_10_interval.png").convert("RGB")
    return splashes, live_interval


# Exact motion curves from src/c/motion.h
def motion_sample(values, elapsed):
    if elapsed >= FLIP_POGO_MS:
        return values[6]
    frame = elapsed // 33
    frac = elapsed % 33
    return values[frame] + (values[frame + 1] - values[frame]) * frac // 33


def composite_non_black(dst, src, dx=0, dy=0):
    """Paste non-black pixels from src onto dst at (dx, dy) so overlapping tiles stay crisp."""
    sw, sh = src.size
    px_dst = dst.load()
    px_src = src.load()
    x0 = max(0, -dx)
    x1 = min(sw, dst.width - dx)
    y0 = max(0, -dy)
    y1 = min(sh, dst.height - dy)
    for y in range(y0, y1):
        ny = y + dy
        for x in range(x0, x1):
            p = px_src[x, y]
            if p != BLACK:
                px_dst[x + dx, ny] = p


def draw_scaled_splash(canvas, splash_img, icon_dx, name_dx, scale_x=1000, scale_y=1000, icon_dy=0, name_dy=0):
    """Draw splash icon (scaled around its visual center) and label separately onto canvas."""
    icon_band = splash_img.crop((0, 0, W, SPLIT_Y))
    name_band = splash_img.crop((0, SPLIT_Y, W, H))

    bbox = icon_band.getbbox()
    if bbox:
        icon_crop = icon_band.crop(bbox)
        cx = (bbox[0] + bbox[2]) / 2.0
        cy = (bbox[1] + bbox[3]) / 2.0
        nw = max(1, round(icon_crop.width * scale_x / 1000.0))
        nh = max(1, round(icon_crop.height * scale_y / 1000.0))
        scaled = icon_crop.resize((nw, nh), Image.Resampling.NEAREST)
        paste_x = round(cx - nw / 2.0) + icon_dx
        paste_y = round(cy - nh / 2.0) + icon_dy
        composite_non_black(canvas, scaled, paste_x, paste_y)

    composite_non_black(canvas, name_band, name_dx, SPLIT_Y + name_dy)


def pogo_frame(old_img, new_img, elapsed, direction=1):
    """Render one frame of flip_pogo_frame() vertical carousel hop."""
    old_icon = [0, 5, -121, -214, -260, -267, -260]
    new_icon = [260, 260, 139, 46, 0, -7, 0]
    old_name = [0, 0, -120, -201, -243, -258, -260]
    new_name = [260, 260, 140, 59, 17, 2, 0]
    scale_x = [1000, 1139, 855, 834, 972, 1000, 1000]
    scale_y = [1000, 815, 1145, 1166, 1028, 1000, 1000]

    travel = H + 32
    old_iy = motion_sample(old_icon, elapsed) * travel // 260 * direction
    new_iy = motion_sample(new_icon, elapsed) * travel // 260 * direction
    old_ny = motion_sample(old_name, elapsed) * travel // 260 * direction
    new_ny = motion_sample(new_name, elapsed) * travel // 260 * direction
    sx = motion_sample(scale_x, elapsed)
    sy = motion_sample(scale_y, elapsed)

    canvas = Image.new("RGB", (W, H), BLACK)
    draw_scaled_splash(canvas, old_img, 0, 0, sx, sy, old_iy, old_ny)
    draw_scaled_splash(canvas, new_img, 0, 0, sx, sy, new_iy, new_ny)
    return canvas


def linger_tug_frame(splash_img, elapsed, tug_ms=FLIP_LINGER_TUG_MS):
    """Exact flip_linger_tug_frame() from src/c/motion.h."""
    e = min(elapsed, tug_ms)
    p = (e * e * 1000) // (tug_ms * tug_ms)
    icon_x = -(22 * p // 1000)
    name_x = -(10 * p // 1000)
    scale_x = 1000 + 240 * p // 1000
    scale_y = 1000 - 120 * p // 1000

    canvas = Image.new("RGB", (W, H), BLACK)
    draw_scaled_splash(canvas, splash_img, icon_x, name_x, scale_x, scale_y)
    return canvas


def linger_wipe_width(elapsed, width=W):
    """Exact flip_linger_wipe_width() from src/c/motion.h."""
    if elapsed == 0:
        return width
    if elapsed >= FLIP_LINGER_SNAP_MS:
        return 0
    rem = FLIP_LINGER_SNAP_MS - elapsed
    denom = FLIP_LINGER_SNAP_MS ** 3
    return (width * rem * rem * rem) // denom


def linger_snap_frame(splash_img, live_img, elapsed):
    """Simultaneous pull-away + wipe transition into the live utility screen."""
    e = min(elapsed, FLIP_LINGER_SNAP_MS)
    target = W + 48
    t = e * 1000 // FLIP_LINGER_SNAP_MS
    inv_i = 1000 - t
    ease_i = 1000 - inv_i * inv_i // 1000
    t_name = (e - 20) * 1000 // (FLIP_LINGER_SNAP_MS - 20) if e > 20 else 0
    inv_n = 1000 - t_name
    ease_n = 1000 - inv_n * inv_n // 1000
    if t <= 350:
        sx = 1240 + 140 * t // 350
        sy = 880 - 100 * t // 350
    else:
        sx = 1380 - 240 * (t - 350) // 650
        sy = 780 + 80 * (t - 350) // 650
    icon_x = -22 - (target - 22) * ease_i // 1000
    name_x = -10 - (target - 10) * ease_n // 1000

    canvas = live_img.copy()
    clip_w = linger_wipe_width(e, W)
    if clip_w > 0:
        outgoing = Image.new("RGB", (W, H), BLACK)
        draw_scaled_splash(outgoing, splash_img, icon_x, name_x, sx, sy)
        canvas.paste(outgoing.crop((0, 0, clip_w, H)), (0, 0))
    return canvas


def return_reveal_x(elapsed, width=W):
    """Exact flip_return_reveal_x() from src/c/motion.h."""
    if elapsed == 0:
        return 0
    if elapsed >= FLIP_RETURN_CAROUSEL_MS:
        return width
    rem = FLIP_RETURN_CAROUSEL_MS - elapsed
    denom = FLIP_RETURN_CAROUSEL_MS ** 3
    return width - (width * rem * rem * rem) // denom


def return_carousel_frame(live_img, splash_img, elapsed):
    """Reverse left-to-right reveal of the carousel splash relaxing from stretch."""
    e = min(elapsed, FLIP_RETURN_CAROUSEL_MS)
    rem = FLIP_RETURN_CAROUSEL_MS - e
    inv3 = (rem * rem * rem) // 8000
    start_ix = -(W // 2 + 24)
    start_nx = -(W // 2 + 12)
    icon_x = start_ix * inv3 // 1000
    name_x = start_nx * inv3 // 1000
    sx = 1000 + 240 * inv3 // 1000
    sy = 1000 - 120 * inv3 // 1000

    canvas = live_img.copy()
    reveal_w = return_reveal_x(e, W)
    if reveal_w > 0:
        incoming = Image.new("RGB", (W, H), BLACK)
        draw_scaled_splash(incoming, splash_img, icon_x, name_x, sx, sy)
        canvas.paste(incoming.crop((0, 0, reveal_w, H)), (0, 0))
    return canvas


def main():
    parser = argparse.ArgumentParser(description="Generate v2.2.0 FlipUtils carousel preview GIF.")
    parser.add_argument("--storyboard", type=Path, default=None, help="Optional 2x4 storyboard PNG path.")
    args = parser.parse_args()

    splashes, live_interval = load_assets()
    frames = []
    durations = []

    def add_hold(img, ms):
        frames.append(img.copy())
        durations.append(ms)

    def add_pogo(old_key, new_key, direction=1):
        beats = [33, 66, 99, 132, 165, 198]
        durs = [33, 33, 33, 33, 34, 34]
        for t, d in zip(beats, durs):
            frames.append(pogo_frame(splashes[old_key], splashes[new_key], t, direction=direction))
            durations.append(d)

    def add_linger_open(splash_key, live_img):
        # Gradual left tug (400 ms)
        tug_beats = [40, 80, 120, 160, 200, 240, 280, 320, 360, 400]
        for t in tug_beats:
            frames.append(linger_tug_frame(splashes[splash_key], t, FLIP_LINGER_TUG_MS))
            durations.append(40)
        # Simultaneous snap + wipe (165 ms)
        snap_beats = [33, 66, 99, 132, 165]
        for t in snap_beats:
            frames.append(linger_snap_frame(splashes[splash_key], live_img, t))
            durations.append(33)

    def add_return_carousel(live_img, splash_key):
        beats = [33, 66, 99, 132, 165, 200]
        durs = [33, 33, 33, 33, 34, 34]
        for t, d in zip(beats, durs):
            frames.append(return_carousel_frame(live_img, splashes[splash_key], t))
            durations.append(d)

    # Seamless 5.4s choreography showcasing the 3 new utilities + v2.2.0 transitions:
    add_hold(splashes["timer"], 500)                 # 0.00 - 0.50s: Timer splash
    add_pogo("timer", "world_clock", direction=-1)   # 0.50 - 0.70s: Scroll up -> World Clock
    add_hold(splashes["world_clock"], 500)           # 0.70 - 1.20s: World Clock splash
    add_pogo("world_clock", "tip", direction=-1)     # 1.20 - 1.40s: Scroll up -> Tip Split
    add_hold(splashes["tip"], 500)                   # 1.40 - 1.90s: Tip Split splash
    add_pogo("tip", "interval", direction=-1)        # 1.90 - 2.10s: Scroll up -> Interval
    add_hold(splashes["interval"], 435)              # 2.10 - 2.535s: Dwell on Interval
    add_linger_open("interval", live_interval)       # 2.535 - 3.10s: Tug + simultaneous snap/wipe
    add_hold(live_interval, 1500)                    # 3.10 - 4.60s: Live Interval HIIT screen
    add_return_carousel(live_interval, "interval")   # 4.60 - 4.80s: Reverse L->R reveal
    add_hold(splashes["interval"], 200)              # 4.80 - 5.00s: Brief settle
    add_pogo("interval", "timer", direction=1)       # 5.00 - 5.20s: Hop back -> Timer
    add_hold(splashes["timer"], 200)                 # 5.20 - 5.40s: Seamless loop point

    total_ms = sum(durations)
    print(f"Total frames: {len(frames)}, Total duration: {total_ms} ms ({total_ms/1000:.2f}s)")

    p_frames = [
        f.quantize(colors=64, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
        for f in frames
    ]

    out_paths = [
        REPO / "preview_emery.gif",
        REPO / "screenshots/store/emery_00_carousel.gif",
    ]
    for path in out_paths:
        p_frames[0].save(
            path,
            save_all=True,
            append_images=p_frames[1:],
            duration=durations,
            loop=0,
            optimize=True,
            disposal=2,
        )
        print(f"Saved {path} ({path.stat().st_size} bytes)")

    if args.storyboard:
        args.storyboard.parent.mkdir(parents=True, exist_ok=True)
        # Pick 8 representative frames spanning carousel, tug, wipe, live screen, return reveal
        n = len(frames)
        # Key indices computed by known choreography positions
        idx_timer = 0
        idx_wc = 7
        idx_tip = 14
        idx_interval = 21
        idx_tug = 21 + 9       # Peak tug before snap
        idx_wipe = 21 + 12     # Mid simultaneous snap+wipe
        idx_live = 21 + 16     # Live Interval screen
        idx_return = 21 + 19   # Mid reverse L->R reveal
        key_indices = [min(i, n - 1) for i in (idx_timer, idx_wc, idx_tip, idx_interval, idx_tug, idx_wipe, idx_live, idx_return)]
        sheet = Image.new("RGB", (W * 4 + 30, H * 2 + 20), (240, 240, 244))
        for idx, fi in enumerate(key_indices):
            col = idx % 4
            row = idx // 4
            sheet.paste(frames[fi], (col * (W + 10), row * (H + 10)))
        sheet.save(args.storyboard)
        print(f"Saved storyboard: {args.storyboard}")


if __name__ == "__main__":
    main()
