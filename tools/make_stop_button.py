#!/usr/bin/env python3
"""Build the Matrix "Stop program" button bitmaps (MATRIX_Stop0..2.bmp).

usage: make_stop_button.py <palparepa img dir> <graphics dir>

The icon comes from palparepa's remake (img/matrixButtons.png, GPL-3.0); it is
redrawn as an outline over the original Unload button so it matches the style
of the other Matrix buttons.
"""
import sys
from PIL import Image

src, dst = sys.argv[1], sys.argv[2]
sheet = Image.open(f'{src}/matrixButtons.png').convert('RGBA')
cell = sheet.crop((80, 20, 100, 40))
mask = [[cell.getpixel((x, y))[3] > 128 for x in range(20)] for y in range(20)]


def edge(x, y):
    if not mask[y][x]:
        return False
    for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        nx, ny = x + dx, y + dy
        if not (0 <= nx < 20 and 0 <= ny < 20) or not mask[ny][nx]:
            return True
    return False


for state in range(3):
    base = Image.open(f'{dst}/MATRIX_Unload{state}.bmp').convert('RGB')
    face = base.getpixel((5, 5))
    # icon colour: whatever on the face isn't the face colour
    icon = next(base.getpixel((x, y)) for y in range(3, 21) for x in range(3, 21)
                if base.getpixel((x, y)) != face)
    out = base.copy()
    for y in range(2, 22):
        for x in range(2, 22):
            out.putpixel((x, y), face)
    off = 2
    for y in range(20):
        for x in range(20):
            if edge(x, y) and 2 <= x + off < 22 and 2 <= y + off < 22:
                out.putpixel((x + off, y + off), icon)
    out.quantize(colors=16).save(f'{dst}/MATRIX_Stop{state}.bmp')
