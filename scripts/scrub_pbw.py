#!/usr/bin/env python3
"""Create a privacy-scrubbed Pebble App Store .pbw by removing local host paths from source maps."""

import re
import sys
import zipfile


PII_PATTERN = re.compile(rb"(?i)(/users/|/home/|c:\\users\\|@gmail\.com|@icloud\.com|@outlook\.com)")


def scrub_pbw(src_path: str, dst_path: str) -> None:
    with zipfile.ZipFile(src_path, "r") as zin, zipfile.ZipFile(
        dst_path, "w", compression=zipfile.ZIP_DEFLATED
    ) as zout:
        for info in zin.infolist():
            data = zin.read(info.filename)
            if info.filename.endswith(".js.map"):
                # Replace any local user/SDK absolute path references in webpack footer comments
                text = data.decode("utf-8", errors="replace")
                text = re.sub(r"/(?:Users|home)/[^\"\\n]+", "/sdk", text)
                data = text.encode("utf-8")
            zout.writestr(info, data)

    # Verify zero personal paths or emails remain inside the scrubbed PBW
    leaks = []
    with zipfile.ZipFile(dst_path, "r") as zcheck:
        for name in zcheck.namelist():
            hits = PII_PATTERN.findall(zcheck.read(name))
            if hits:
                leaks.append((name, sorted({h.decode("utf-8", "ignore") for h in hits})))

    if leaks:
        print(f"ERROR: Privacy scan found leaks in {dst_path}: {leaks}", file=sys.stderr)
        sys.exit(1)

    print(f"OK: Scrubbed {dst_path} — 0 personal paths or emails found.")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        print("Usage: scrub_pbw.py <input.pbw> <output.pbw>", file=sys.stderr)
        sys.exit(2)
    scrub_pbw(sys.argv[1], sys.argv[2])
