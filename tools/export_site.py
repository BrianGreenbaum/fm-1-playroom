#!/usr/bin/env python3
"""Write the simulator, the Install on FM-1 page and the device package as a static site in site/.

Vercel (or any static host) serves site/ as is, with no build step: run this after ./build.sh and
./build.sh --web, then commit site/. The pages are the same ones tools/preview.py serves locally."""
import json
import shutil
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import preview  # noqa: E402

PROJECT_DIR = Path(__file__).resolve().parents[1]


def main():
    site = PROJECT_DIR / "site"
    assets = preview.load_assets(PROJECT_DIR / "app" / "build")
    if "/firmware/playroom.fwsc" not in assets:
        sys.exit("no device package: run ./build.sh first (or keep prebuilt/playroom.fwsc)")
    if site.exists():
        shutil.rmtree(site)
    for name, (_, body) in assets.items():
        if name.endswith("/"):
            name += "index.html"
        path = site / name.lstrip("/")
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(body)
    (site / "index.html").write_text(
        '<!doctype html><meta charset="utf-8"><title>Playroom</title>'
        '<meta http-equiv="refresh" content="0; url=/emu/"><a href="/emu/">Playroom simulator</a>\n')
    count = sum(1 for p in site.rglob("*") if p.is_file())
    print(f"site     {site.relative_to(PROJECT_DIR)}/  {count} files")


if __name__ == "__main__":
    main()
