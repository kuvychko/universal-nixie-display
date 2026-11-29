"""Turns the renderer's frames into the companion site's demo media.

For each scenario that render wrote (<in>/<slug>.rgb and .json), writes to <out>:
* <slug>.gif: the clip, looped, at the screen's own 320 x 240 (the site scales it up with
  image-rendering: pixelated, so it stays sharp at no cost in size);
* <slug>.png: the poster, the frame on screen at the scenario's poster time.

It prints each poster's tube state (what the Nixies and the dekatron would show), for captions.

Run:  uv run python tools/tft_render/make_media.py tools/tft_render/build/out website/assets/demos
"""

import json
import sys
from pathlib import Path

from PIL import Image

GIF_BUDGET = 1_500_000  # bytes; reported, not enforced
STILL_ONLY = {"kaprekar-all"}  # no motion worth a clip


def frames(rgb: Path, meta: dict):
    w, h = meta["width"], meta["height"]
    data = rgb.read_bytes()
    size = w * h * 3
    return [Image.frombytes("RGB", (w, h), data[i * size : (i + 1) * size]) for i in range(len(meta["frames"]))]


def main() -> None:
    src = Path(sys.argv[1] if len(sys.argv) > 1 else "tools/tft_render/build/out")
    dst = Path(sys.argv[2] if len(sys.argv) > 2 else "website/assets/demos")
    only = set(sys.argv[3:])
    dst.mkdir(parents=True, exist_ok=True)
    over = []
    for js in sorted(src.glob("*.json")):
        meta = json.loads(js.read_text())
        slug = meta["slug"]
        if only and slug not in only:
            continue
        imgs = frames(js.with_suffix(".rgb"), meta)
        p = meta["poster"]
        imgs[p].save(dst / f"{slug}.png", optimize=True)
        info = {
            "title": meta["title"],
            "nixie": meta["frames"][p]["nixie"],
            "dekatron": meta["frames"][p]["dekatron"],
            "clip_s": round(sum(f["duration_ms"] for f in meta["frames"]) / 1000, 1),
        }
        line = f"{slug:22} poster {(dst / f'{slug}.png').stat().st_size / 1e3:6.1f} kB"
        if slug not in STILL_ONLY and len(imgs) > 1:
            pal = [im.quantize(colors=256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE) for im in imgs]
            # GIF delays are in 10 ms units; a 0 or 10 ms delay is played slowly by some browsers.
            dur = [max(20, round(f["duration_ms"] / 10) * 10) for f in meta["frames"]]
            dur[-1] += 2000  # hold the end before the loop starts again
            out = dst / f"{slug}.gif"
            pal[0].save(out, save_all=True, append_images=pal[1:], duration=dur, loop=0, optimize=True, disposal=1)
            size = out.stat().st_size
            line += f"   gif {size / 1e6:5.2f} MB, {info['clip_s']} s, {len(imgs)} frames"
            if size > GIF_BUDGET:
                over.append(slug)
                line += "   OVER BUDGET"
        line += f"\n{'':22} nixies {info['nixie']!r}, dekatron {info['dekatron']}"
        print(line)
    if over:
        print(f"over the {GIF_BUDGET / 1e6} MB budget: {', '.join(over)}")


if __name__ == "__main__":
    main()
