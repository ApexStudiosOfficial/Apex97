#!/usr/bin/env python3
"""mkext.py - Apex Office 97 Extensions' own pieces: BELL.WAV (Apex Timer's bell: an old wind-up alarm
clock's, a hammer going between two bells) and EXTBG.WAL (Setup's backdrop).

  mkext.py OUTDIR
"""
import os, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mksounds import RATE, t_, finish, write_wav
from PIL import Image, ImageDraw

def alarm_bell(sec=1.8):
    """the hammer strikes about eighteen times a second, between two bells a little apart in pitch;
       each strike rings on (the partials of a small steel bell) under the next"""
    buf = np.zeros(int(sec * RATE))
    strike = 1 / 18
    for k in range(int(sec / strike)):
        f0 = 1720 if k % 2 == 0 else 1840
        t = t_(0.35)
        v = np.zeros_like(t)
        for ratio, amp, dk in ((1, 1.0, 9), (2.32, 0.55, 14), (3.98, 0.3, 20)):
            if f0 * ratio < RATE / 2.1: v += amp * np.sin(2 * np.pi * f0 * ratio * t + k) * np.exp(-t * dk)
        v[:8] *= np.linspace(0, 1, 8)
        i = int(k * strike * RATE)
        n = min(len(v), len(buf) - i)
        buf[i:i + n] += v[:n] * (0.75 + 0.25 * (k % 3 == 0))
    buf *= np.minimum(1, np.linspace(6, 0, len(buf)))          # (the last of it dies away)
    return finish(buf, 0.85)

def backdrop():
    """a deep green going to teal, with faint calendar squares, the calculator's keys and a clock face"""
    W, H = 320, 240
    im = Image.new('RGB', (W, H))
    d = ImageDraw.Draw(im)
    for y in range(H):
        t = y / (H - 1)
        d.line([(0, y), (W, y)], fill=(0, int(70 + 40 * t), int(60 + 70 * t)))
    def faint(box, c, a=0.22):
        x0, y0, x1, y1 = box
        ov = Image.new('RGB', (x1 - x0, y1 - y0), c)
        im.paste(Image.blend(im.crop(box), ov, a), (x0, y0))
    for r in range(4):
        for c in range(5): faint((196 + c * 22, 120 + r * 20, 214 + c * 22, 136 + r * 20), (220, 240, 255))
    faint((196, 100, 304, 116), (250, 90, 70), 0.3)
    d.ellipse((30, 150, 90, 210), outline=(140, 200, 190), width=2)
    d.line([(60, 180), (60, 160)], fill=(140, 200, 190), width=2); d.line([(60, 180), (74, 188)], fill=(140, 200, 190), width=2)
    return im

def main():
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    write_wav(os.path.join(out, 'BELL.WAV'), alarm_bell())
    from mkplus import wal_file
    wal_file(os.path.join(out, 'EXTBG.WAL'), backdrop())

if __name__ == '__main__':
    main()
