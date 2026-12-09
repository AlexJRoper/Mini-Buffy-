#!/usr/bin/env python3
"""Make the preview PNGs from the raw frames written by preview.cpp.

Run:  /tmp/buffyvenv/bin/python firmware/tools/sheet.py /tmp/buffy_frames
"""

import csv
import os
import sys

from PIL import Image, ImageDraw, ImageFont

W, H = 128, 64
SCALE = 3
COLS = 6
GAP = 12
MARGIN = 20
LABEL_H = 22
BG = (10, 14, 10)
PANEL = (0, 0, 0)
BORDER = (44, 74, 40)
TEXT = (184, 240, 160)
DIM = (112, 150, 100)

FONT_PATHS = [
    "/System/Library/Fonts/Supplemental/Arial.ttf",
    "/System/Library/Fonts/Helvetica.ttc",
    "/Library/Fonts/Arial.ttf",
]


def load_font(size):
    for path in FONT_PATHS:
        if os.path.exists(path):
            try:
                return ImageFont.truetype(path, size)
            except OSError:
                pass
    return ImageFont.load_default()


def read_frame(path):
    data = open(path, "rb").read()
    img = Image.new("1", (W, H), 0)
    px = img.load()
    for y in range(H):
        row = data[y * (W // 8):(y + 1) * (W // 8)]
        for x in range(W):
            if row[x >> 3] & (1 << (x & 7)):
                px[x, y] = 1
    return img


def panel(frame, label, scale):
    w, h = W * scale, H * scale
    img = Image.new("RGB", (w, h), PANEL)
    white = frame.convert("RGB").resize((w, h), Image.NEAREST)
    img.paste(white, (0, 0))
    return img


def expression_sheet(outdir, dest):
    rows = []
    with open(os.path.join(outdir, "manifest.csv"), newline="") as f:
        rows = list(csv.DictReader(f))

    # One frame for each archetype first, then fill with more variety.
    selected = []
    seen = set()
    for row in rows:
        if row["archetype"] in seen:
            continue
        seen.add(row["archetype"])
        selected.append(row)
        if len(selected) >= 36:
            break
    for row in rows:
        if len(selected) >= 36:
            break
        if row not in selected:
            selected.append(row)

    n_rows = (len(selected) + COLS - 1) // COLS
    cell_w = W * SCALE
    cell_h = H * SCALE + LABEL_H
    sheet_w = COLS * cell_w + (COLS + 1) * GAP + 2 * MARGIN
    header_h = 74
    sheet_h = header_h + n_rows * cell_h + (n_rows + 1) * GAP + 52

    sheet = Image.new("RGB", (sheet_w, sheet_h), BG)
    d = ImageDraw.Draw(sheet)
    title = load_font(28)
    sub = load_font(15)
    label = load_font(15)

    d.text((MARGIN, 20), "BUFFY  /  expression engine", font=title, fill=TEXT)
    d.text(
        (MARGIN, 52),
        "one deck, no repeats: 18 base archetypes x random eye modifiers",
        font=sub,
        fill=DIM,
    )

    for i, row in enumerate(selected):
        cx = MARGIN + GAP + (i % COLS) * (cell_w + GAP)
        cy = header_h + GAP + (i // COLS) * (cell_h + GAP)
        num = int(row["index"])
        frame = read_frame(os.path.join(outdir, "frame_%02d.bin" % num))
        sheet.paste(panel(frame, row["archetype"], SCALE), (cx, cy + LABEL_H))
        d.rectangle(
            [cx - 1, cy + LABEL_H - 1, cx + cell_w, cy + LABEL_H + H * SCALE],
            outline=BORDER,
        )
        name = row["archetype"].upper()
        d.text((cx + 2, cy + 2), "%02d  %s" % (i + 1, name),
               font=label, fill=TEXT)

    footer = (
        "preset SPHERE   seed 20261209   %d of 1024 expressions in this deck"
        % len(selected)
    )
    d.text((MARGIN, sheet_h - 36), footer, font=sub, fill=DIM)
    sheet.save(dest)
    print("wrote", dest, sheet.size)


def palette_strip(outdir, dest):
    names = ["BOLD", "SOFT", "GHOST", "INVERT", "SCAN"]
    scale = 4
    cell_w, cell_h = W * scale, H * scale
    gap, margin, label_h = 16, 20, 26
    width = len(names) * cell_w + (len(names) + 1) * gap + 2 * margin
    height = 92 + cell_h + label_h + gap
    sheet = Image.new("RGB", (width, height), BG)
    d = ImageDraw.Draw(sheet)
    title = load_font(24)
    label = load_font(16)
    d.text((margin, 18), "INK PALETTES  /  one face, five looks", font=title,
           fill=TEXT)

    for i, name in enumerate(names):
        frame = read_frame(os.path.join(outdir, "palette_%u.bin" % i))
        x = margin + gap + i * (cell_w + gap)
        y = 72
        sheet.paste(panel(frame, name, scale), (x, y))
        d.rectangle([x - 1, y - 1, x + cell_w, y + cell_h], outline=BORDER)
        d.text((x + 2, y + cell_h + 5), name, font=label, fill=TEXT)

    sheet.save(dest)
    print("wrote", dest, sheet.size)


def motion_gif(outdir, dest):
    frames = []
    for i in range(48):
        img = read_frame(os.path.join(outdir, "anim_%02d.bin" % i))
        frames.append(img.convert("P").resize((W * 4, H * 4), Image.NEAREST))
    frames[0].save(
        dest,
        save_all=True,
        append_images=frames[1:],
        duration=33,
        loop=0,
        optimize=True,
    )
    print("wrote", dest, frames[0].size, "48 frames")


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "/tmp/buffy_frames"
    expression_sheet(outdir, "firmware/expression_sheet.png")
    palette_strip(outdir, "firmware/palette_strip.png")
    motion_gif(outdir, "firmware/expression_motion.gif")


if __name__ == "__main__":
    main()
