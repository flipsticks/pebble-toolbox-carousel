# Sidebar & Utility Icons

All 20 sidebar and utility icons are rasterized from [Lucide](https://lucide.dev) SVGs into
sharp 1-bit white-on-black bitmaps (`uint16_t rows[16]`) inside `src/c/utility_ui.c` — zero
anti-aliasing blur, zero heap bitmap allocation, and exact optical centering at 1× (sidebar)
and 2× (large card/completion) scale.

`rotate-ccw.svg` is retained as the reference Lucide asset. See `../../licenses/Lucide-LICENSE`
for the upstream ISC license and notices.
