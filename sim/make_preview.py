#!/usr/bin/env python
"""把 preview 程序渲染出的 PPM 帧拼成联系表 PNG 与演示 GIF。

用法：python sim/make_preview.py  （需要 Pillow）
输出：doc/preview.png、doc/feed_demo.gif
"""
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
OUT = HERE / "out"
FRAMES = OUT / "frames"
DOC = HERE.parent / "docs"


def load_meta():
    meta = {}
    for line in (OUT / "meta.txt").read_text().splitlines():
        if "=" in line:
            k, v = line.split("=", 1)
            meta[k] = int(v)
    return meta


def frame(i):
    return Image.open(FRAMES / f"f_{i:04d}.ppm").convert("RGB")


def contact_sheet(feed, fps, total):
    # 以“敲击到达”为 0 点的若干关键时刻（单位：秒）
    marks = [-0.7, 0.0, 0.1, 0.3, 0.7, 1.3, 2.2, 3.5, 5.0, 7.0, 9.5, 13.0]
    cols, tile, pad, label_h = 4, 240, 12, 22
    rows = (len(marks) + cols - 1) // cols
    W = cols * tile + (cols + 1) * pad
    H = rows * (tile + label_h) + (rows + 1) * pad
    sheet = Image.new("RGB", (W, H), (16, 18, 24))
    draw = ImageDraw.Draw(sheet)
    try:
        font = ImageFont.load_default(size=14)
    except Exception:
        font = ImageFont.load_default()

    for k, t in enumerate(marks):
        i = feed + round(t * fps)
        if i < 0 or i >= total:
            continue
        r, c = divmod(k, cols)
        x = pad + c * (tile + pad)
        y = pad + r * (tile + label_h + pad)
        sheet.paste(frame(i), (x, y))
        draw.rectangle([x, y, x + tile - 1, y + tile - 1], outline=(45, 48, 58))
        label = "idle (waiting for feed)" if t < 0 else f"feed t = {t:+.1f}s  (frame {i})"
        draw.text((x + 4, y + tile + 3), label, fill=(190, 200, 215), font=font)

    DOC.mkdir(parents=True, exist_ok=True)
    out = DOC / "preview.png"
    sheet.save(out)
    print(f"wrote {out} ({sheet.size[0]}x{sheet.size[1]})")


def gif(feed, fps, total):
    # 每 2 帧取 1 帧 -> 15fps 的 GIF，从敲击前 1 秒到敲击后 11 秒
    start = max(0, feed - fps)
    end = min(total, feed + 11 * fps)
    frames = []
    for i in range(start, end, 2):
        im = frame(i).quantize(colors=128, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
        frames.append(im)
    out = DOC / "feed_demo.gif"
    frames[0].save(out, save_all=True, append_images=frames[1:],
                   duration=int(2000 / fps), loop=0, optimize=True)
    print(f"wrote {out} ({out.stat().st_size / 1024:.0f} KB, {len(frames)} frames)")


def main():
    meta = load_meta()
    feed, fps, total = meta["feed_frame"], meta["fps"], meta["total"]
    contact_sheet(feed, fps, total)
    gif(feed, fps, total)


if __name__ == "__main__":
    main()
