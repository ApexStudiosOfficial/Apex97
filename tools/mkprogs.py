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

# ------------------------------------------------------------------ Apex Shelves, Apex Encyclopedia
def book(out, name, parts):
    here = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'data')
    text = ''.join(open(os.path.join(here, p), encoding='utf-8').read().rstrip('\n') + '\n' for p in parts)
    text = text.replace('\u266b', '').encode('cp437', 'replace').decode('cp437')
    with open(os.path.join(out, name), 'w', newline='\r\n', encoding='cp437') as f: f.write(text)

def shelves_backdrop():
    """warm brown, faint book spines along a shelf, an open book"""
    im = gradient(320, 240, (60, 30, 10), (120, 70, 30))
    for k in range(14): faint(im, (160 + k * 11, 70 + (k % 3) * 6, 169 + k * 11, 150), [(255, 220, 160), (200, 220, 255), (220, 255, 200)][k % 3], 0.2)
    faint(im, (150, 150, 320, 158), (255, 230, 190), 0.3)
    faint(im, (30, 160, 70, 200), (255, 250, 240), 0.25); faint(im, (72, 160, 112, 200), (255, 250, 240), 0.25)
    return im

def encyc_backdrop():
    """deep blue, a faint globe and its lines of latitude"""
    im = gradient(320, 240, (5, 20, 70), (20, 70, 140))
    d = ImageDraw.Draw(im)
    for k in range(7): d.ellipse((190 - k * 9, 60, 270 + k * 9, 200), outline=(80, 130, 200))
    for k in range(5): d.line([(170, 80 + k * 25), (290, 80 + k * 25)], fill=(80, 130, 200))
    return im

def encyc_pics(out):
    import encpics
    from mkplus import dither
    names = []
    for name, fn in encpics.PICS.items():
        im = fn()
        px = dither(im, 8)
        with open(os.path.join(out, name + '.PIC'), 'wb') as f: f.write(encpics.pic1(px, im.size[0], im.size[1]))
        names.append(name + '.PIC')
    return names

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
    if prog == 'shelves':
        wal_file(os.path.join(out, 'SHELFBG.WAL'), shelves_backdrop())
        book(out, 'SHELVES.DAT', ['shelves_dict.src', 'shelves_thes.src', 'shelves_quot.src', 'shelves_alm.src', 'shelves_chron.src'])
    if prog == 'encyc':
        wal_file(os.path.join(out, 'ENCYCBG.WAL'), encyc_backdrop())
        book(out, 'ENCYC.DAT', ['encyc1.src', 'encyc2.src', 'encyc3.src', 'encyc4.src', 'encyc5.src'])
        with open(os.path.join(out, 'PICS.LST'), 'w') as f: f.write(' '.join(encyc_pics(out)))

if __name__ == '__main__':
    main()
