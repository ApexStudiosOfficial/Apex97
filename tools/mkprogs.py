#!/usr/bin/env python3
"""mkprogs.py - the pictures and data of the programs that come on disks of their own: each one's Setup
backdrop (a .WAL, stretched to the screen behind the Setup wizard) and whatever it reads as it runs.

  mkprogs.py PROGRAM OUTDIR        PROGRAM: cash, games, arcade, shelves, encyc
"""
import os, sys, math, random
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PIL import Image, ImageDraw

def gradient(W, H, top, bottom):
    im = Image.new('RGB', (W, H))
    d = ImageDraw.Draw(im)
    for y in range(H):
        t = y / (H - 1)
        d.line([(0, y), (W, y)], fill=tuple(int(top[i] + (bottom[i] - top[i]) * t) for i in range(3)))
    return im

def faint(im, box, c, a=0.22):
    x0, y0, x1, y1 = [int(v) for v in box]
    ov = Image.new('RGB', (x1 - x0, y1 - y0), c)
    im.paste(Image.blend(im.crop((x0, y0, x1, y1)), ov, a), (x0, y0))

# ------------------------------------------------------------------ Apex Cash
def cash_backdrop():
    """deep green to teal, faint coins stacked and a rising line of bars"""
    im = gradient(320, 240, (10, 60, 30), (0, 110, 90))
    d = ImageDraw.Draw(im)
    for k, h in enumerate((30, 45, 38, 60, 72, 90)):
        faint(im, (180 + k * 20, 200 - h, 194 + k * 20, 200), (200, 255, 210), 0.25)
    pts = [(187 + k * 20, 200 - h - 8) for k, h in enumerate((30, 45, 38, 60, 72, 90))]
    d.line(pts, fill=(250, 220, 90), width=2)
    for k in range(5):
        d.ellipse((40, 170 - k * 9, 90, 186 - k * 9), outline=(200, 170, 60), width=2)
    return im

# ------------------------------------------------------------------ Apex Entertainment Pack
def games_backdrop():
    """deep purple, faint cards fanned, a die and scattered tiles"""
    im = gradient(320, 240, (40, 10, 70), (90, 20, 110))
    d = ImageDraw.Draw(im)
    for k in range(5):
        x = 190 + k * 18; faint(im, (x, 120 - k * 4, x + 40, 175 - k * 4), (255, 255, 255), 0.18 + k * 0.04)
    faint(im, (40, 160, 80, 200), (230, 60, 60), 0.35)
    for (x, y) in ((50, 170), (66, 186), (58, 178)): d.ellipse((x - 3, y - 3, x + 3, y + 3), fill=(240, 220, 240))
    for k in range(6): faint(im, (30 + k * 26, 40 + (k % 2) * 14, 52 + k * 26, 68 + (k % 2) * 14), (250, 240, 200), 0.2)
    return im

# ------------------------------------------------------------------ Apex Arcade
def arcade_backdrop():
    """night blue to violet, a starfield, a grid running to the horizon"""
    im = gradient(320, 240, (5, 5, 30), (60, 10, 80))
    d = ImageDraw.Draw(im)
    rnd = random.Random(7)
    for k in range(70):
        x, y = rnd.randrange(320), rnd.randrange(120); c = rnd.choice([(200, 200, 255), (255, 255, 255), (150, 150, 200)])
        d.point((x, y), fill=c)
    for k in range(9): d.line([(160, 120), (-160 + k * 80, 240)], fill=(160, 40, 200))
    for k in range(7):
        y = 120 + int(120 * (k / 6) ** 1.8); d.line([(0, y), (320, y)], fill=(160, 40, 200))
    return im

def main():
    prog, out = sys.argv[1], sys.argv[2]
    os.makedirs(out, exist_ok=True)
    from mkplus import wal_file
    if prog == 'cash':
        wal_file(os.path.join(out, 'CASHBG.WAL'), cash_backdrop())
    if prog == 'games':
        wal_file(os.path.join(out, 'GAMESBG.WAL'), games_backdrop())
    if prog == 'arcade':
        wal_file(os.path.join(out, 'ARCBG.WAL'), arcade_backdrop())

if __name__ == '__main__':
    main()
