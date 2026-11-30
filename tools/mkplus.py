#!/usr/bin/env python3
"""mkplus.py - Apex Plus! 97: the desktop themes, every part of them drawn or played here.

Each theme has:
  xxx.THM      the theme (text): its name, colours, and the names of its parts
  xxx.WAL      its wallpaper, in Apex97's 256 colours (A97LOGO2, the system palette)
  xxx.APC      its mouse pointers: an arrow and an animated "busy" one, in the 16 classic colours
  xxx.AIC      its icons: My Computer, My Documents, the Garbage Bin (empty and full), and for the Flying
               Objects screen saver, the thing that flies (two frames)
  xxxSTRT.WAV... its ten sounds (8-bit, 11025 Hz), which go into Apex97's MEDIA folder
And PLUSBG.SYS, the backdrop of Apex Plus! 97 Setup.

  mkplus.py OUTDIR [--preview DIR]
"""
import math, os, random, struct, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mkassets
from mkassets import PAL, lzss, screen_file
import icons95 as I
from icons95 import new, poly, ellipse, line, rgb, lit, dim, box, page, folder, sphere, WHITE, BLACK, BEIGE

DJ = '/usr/share/fonts/truetype/dejavu/'
RATE = 11025
BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]

# ------------------------------------------------------------------ colours
_near = {}
def nearest(c):
    k = (c[0] >> 2, c[1] >> 2, c[2] >> 2)
    if k in _near: return _near[k]
    r, g, b = c[:3]
    best, bd = 0, 1 << 30
    for i, (pr, pg, pb) in enumerate(PAL[:254]):
        d = (pr - r) ** 2 * 3 + (pg - g) ** 2 * 4 + (pb - b) ** 2 * 2
        if d < bd: best, bd = i, d
    _near[k] = best
    return best

def dither(img, amount=40):
    """an RGB picture to Apex97's palette, ordered-dithered (the look of a 256-colour screen)"""
    a = np.asarray(img.convert('RGB')).astype(np.int32)
    h, w, _ = a.shape
    bay = (np.array(BAYER) + 0.5) / 16 - 0.5
    t = np.tile(bay, (h // 4 + 1, w // 4 + 1))[:h, :w]
    a = np.clip(a + (t * amount)[:, :, None], 0, 255).astype(np.int32)
    out = bytearray(w * h)
    flat = a.reshape(-1, 3)
    for i, (r, g, b) in enumerate(flat):
        out[i] = nearest((int(r), int(g), int(b)))
    return bytes(out)

def wal_file(path, img, amount=40):
    """A97LOGO2 in the system palette, never halved (the picture is stretched or tiled by Apex97)"""
    w, h = img.size
    px = dither(img, amount)
    pal = [c for p in PAL for c in p]
    out = bytearray(b'A97LOGO2' + struct.pack('<HHBB', w, h, 1, 2) + bytes(pal))
    out += lzss(px)
    open(path, 'wb').write(out)
    im = Image.frombytes('P', (w, h), px)
    im.putpalette(pal)
    return im

# ------------------------------------------------------------------ painting helpers (wallpapers)
def vgrad(w, h, stops):
    """a vertical gradient through (t, rgb) stops"""
    a = np.zeros((h, w, 3))
    for y in range(h):
        t = y / max(1, h - 1)
        for (t0, c0), (t1, c1) in zip(stops, stops[1:]):
            if t0 <= t <= t1:
                f = (t - t0) / max(1e-6, t1 - t0)
                a[y, :, :] = [c0[i] + (c1[i] - c0[i]) * f for i in range(3)]
                break
    return Image.fromarray(a.astype(np.uint8))

def clouds(w, h, seed, scale=24, blur=6):
    """soft noise, 0..1"""
    r = np.random.RandomState(seed)
    n = r.rand(h // scale + 2, w // scale + 2)
    im = Image.fromarray((n * 255).astype(np.uint8)).resize((w, h), Image.BICUBIC).filter(ImageFilter.GaussianBlur(blur))
    a = np.asarray(im).astype(float) / 255
    return (a - a.min()) / max(1e-6, a.max() - a.min())

def tint(img, mask, color, strength=1.0):
    a = np.asarray(img).astype(float)
    m = mask[:, :, None] * strength
    a = a * (1 - m) + np.array(color)[None, None, :] * m
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))

def stars(d, w, h, n, seed, cols=((255, 255, 255), (200, 200, 255), (255, 240, 200))):
    r = random.Random(seed)
    for _ in range(n):
        x, y = r.randrange(w), r.randrange(h)
        c = r.choice(cols)
        if r.random() < 0.08: d.point([(x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)], fill=tuple(v // 2 for v in c))
        d.point((x, y), fill=c)

def font(size, bold=True):
    return ImageFont.truetype(DJ + ('DejaVuSans-Bold.ttf' if bold else 'DejaVuSans.ttf'), size)

# ------------------------------------------------------------------ the wallpapers
def wp_cyber():
    W, H = 320, 240
    im = vgrad(W, H, [(0, (10, 0, 30)), (0.5, (70, 0, 90)), (0.52, (255, 60, 180)), (0.56, (20, 0, 40)), (1, (0, 0, 0))])
    d = ImageDraw.Draw(im)
    stars(d, W, 110, 60, 3)
    # the sun, striped, sinking into the horizon
    cx, cy, r = 160, 118, 46
    for y in range(cy - r, cy + 1):
        dy = cy - y
        if dy % 7 < 2 and y > cy - 30: continue
        hw = int(math.sqrt(max(0, r * r - (y - cy) ** 2)))
        t = (y - (cy - r)) / r
        d.line([(cx - hw, y), (cx + hw, y)], fill=(255, int(220 - t * 150), int(60 + t * 80)))
    # the grid running away to the horizon
    hy = 124
    for k in range(-14, 15):
        d.line([(160 + k * 4, hy), (160 + k * 40, H)], fill=(0, 230, 255))
    z = 1.0
    while True:
        y = hy + int(120 / z)
        if y >= H: z *= 0.8; break
        z += 0.9
    for i in range(1, 16):
        y = hy + int(116 * (i / 15) ** 2.2)
        d.line([(0, y), (W, y)], fill=(255, 40, 200) if i % 2 else (0, 200, 255))
    # mountains of wireframe on each side
    for side in (-1, 1):
        pts = [(160 + side * 60, hy), (160 + side * 95, hy - 34), (160 + side * 125, hy - 12), (160 + side * 160, hy - 42), (160 + side * 175, hy)]
        d.polygon(pts, fill=(25, 0, 50))
        d.line(pts, fill=(0, 230, 255), width=1)
    return im

def wp_space():
    W, H = 320, 240
    im = Image.new('RGB', (W, H), (0, 0, 8))
    n1, n2 = clouds(W, H, 11, 30, 8), clouds(W, H, 12, 18, 5)
    neb = np.clip((n1 - 0.45) * 2.4, 0, 1) * np.clip(1 - abs(np.linspace(-1, 1, W))[None, :] * 0.6, 0, 1)
    im = tint(im, neb * 0.8, (120, 30, 140))
    im = tint(im, np.clip((n2 - 0.6) * 2.5, 0, 1) * neb, (40, 120, 230), 0.8)
    d = ImageDraw.Draw(im)
    stars(d, W, H, 260, 5)
    # a ringed planet
    px, py, r = 228, 150, 42
    pl = Image.new('RGB', (W, H)); pm = Image.new('L', (W, H), 0)
    dp = ImageDraw.Draw(pl); dm = ImageDraw.Draw(pm)
    for k in range(r * 2):
        y = py - r + k
        c = (int(200 - k * 1.2), int(140 - k * 0.9), int(80 - k * 0.5)) if (k // 6) % 2 else (int(230 - k * 1.3), int(180 - k * 1.1), int(110 - k * 0.7))
        dp.line([(px - r, y), (px + r, y)], fill=c)
    dm.ellipse((px - r, py - r, px + r, py + r), fill=255)
    # shadowed on the lower right
    sh = Image.new('L', (W, H), 0); ImageDraw.Draw(sh).ellipse((px - r + 16, py - r + 14, px + r + 30, py + r + 30), fill=170)
    pl = Image.composite(Image.new('RGB', (W, H), (10, 5, 20)), pl, Image.fromarray((np.asarray(sh) * (np.asarray(pm) > 0)).astype(np.uint8)))
    ring_back = Image.new('L', (W, H), 0); ImageDraw.Draw(ring_back).ellipse((px - 80, py - 14, px + 80, py + 14), outline=255, width=5)
    im.paste((180, 160, 120), (0, 0), Image.fromarray((np.asarray(ring_back) * (np.arange(H)[:, None] < py)).astype(np.uint8)))
    im.paste(pl, (0, 0), pm)
    im.paste((210, 190, 150), (0, 0), Image.fromarray((np.asarray(ring_back) * (np.arange(H)[:, None] >= py)).astype(np.uint8)))
    # a small moon
    d = ImageDraw.Draw(im)
    d.ellipse((60, 50, 78, 68), fill=(190, 190, 200)); d.ellipse((66, 50, 84, 68), fill=(0, 0, 10))
    return im

def wp_sea():
    W, H = 320, 240
    im = vgrad(W, H, [(0, (40, 170, 220)), (0.4, (10, 90, 170)), (1, (0, 20, 70))])
    a = np.asarray(im).astype(float)
    # light rays from the surface
    xs = np.arange(W)[None, :]; ys = np.arange(H)[:, None]
    for k, x0 in enumerate((60, 130, 190, 260)):
        ray = np.exp(-((xs - x0 - ys * (0.35 - k * 0.12)) / (10 + k * 2)) ** 2) * np.clip(1 - ys / 200, 0, 1)
        a += ray[:, :, None] * np.array([60, 80, 70])
    im = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))
    d = ImageDraw.Draw(im)
    # sand, rocks, coral and weed
    sand = [(0, 205)] + [(x, 205 - 8 * math.sin(x / 30) - 4 * math.sin(x / 9)) for x in range(0, W + 1, 8)] + [(W, H), (0, H)]
    d.polygon(sand, fill=(200, 180, 120))
    r = random.Random(7)
    for _ in range(80): d.point((r.randrange(W), r.randrange(212, H)), fill=(160, 140, 90))
    d.ellipse((20, 192, 70, 222), fill=(70, 80, 90)); d.ellipse((250, 196, 300, 226), fill=(60, 70, 85))
    for x, c in ((90, (240, 90, 110)), (210, (255, 150, 60)), (150, (200, 80, 200))):
        for k in range(7):
            ang = -math.pi / 2 + (k - 3) * 0.28
            x1, y1 = x + math.cos(ang) * 26, 204 + math.sin(ang) * 30
            d.line([(x, 206), (x1, y1)], fill=c, width=3)
            d.ellipse((x1 - 3, y1 - 3, x1 + 3, y1 + 3), fill=lit(c + (255,), 0.3)[:3])
    for x in range(10, W, 37):
        pts = [(x + 4 * math.sin(y / 9 + x), y) for y in range(140 + (x * 7) % 40, 212, 3)]
        d.line(pts, fill=(30, 150, 70), width=3)
    # fish
    for (x, y, s, c) in ((60, 90, 1.0, (255, 220, 40)), (200, 60, 0.8, (255, 120, 40)), (250, 130, 1.2, (100, 220, 255)), (120, 150, 0.7, (255, 90, 120))):
        d.ellipse((x - 14 * s, y - 6 * s, x + 14 * s, y + 6 * s), fill=c)
        d.polygon([(x + 12 * s, y), (x + 22 * s, y - 7 * s), (x + 22 * s, y + 7 * s)], fill=c)
        d.ellipse((x - 9 * s, y - 2 * s, x - 6 * s, y + 1 * s), fill=(0, 0, 0))
        d.line([(x - 2 * s, y - 5 * s), (x - 2 * s, y + 5 * s)], fill=tuple(v // 2 + 60 for v in c))
    for _ in range(25):
        x, y, rr = r.randrange(W), r.randrange(H - 40), r.randrange(1, 4)
        d.ellipse((x - rr, y - rr, x + rr, y + rr), outline=(200, 240, 255))
    return im

def leaf(d, x, y, ang, L, c):
    pts = []
    for k in range(13):
        t = k / 12
        wdt = math.sin(t * math.pi) * L * 0.28
        pts.append((t, wdt))
    left = [(x + math.cos(ang) * t * L - math.sin(ang) * w, y + math.sin(ang) * t * L + math.cos(ang) * w) for t, w in pts]
    right = [(x + math.cos(ang) * t * L + math.sin(ang) * w, y + math.sin(ang) * t * L - math.cos(ang) * w) for t, w in reversed(pts)]
    d.polygon(left + right, fill=c)
    d.line([(x, y), (x + math.cos(ang) * L, y + math.sin(ang) * L)], fill=tuple(min(255, v + 50) for v in c))

def wp_jungle():
    W, H = 320, 240
    im = vgrad(W, H, [(0, (170, 230, 150)), (0.5, (60, 150, 70)), (1, (10, 50, 20))])
    d = ImageDraw.Draw(im)
    r = random.Random(4)
    for layer, (cnt, base) in enumerate(((60, (40, 110, 50)), (50, (25, 130, 40)), (40, (60, 170, 50)))):
        for _ in range(cnt):
            x, y = r.randrange(-20, W + 20), r.randrange(-10, H + 10)
            if layer == 2 and 60 < x < 260 and 40 < y < 180: continue
            c = tuple(max(0, min(255, v + r.randrange(-25, 25))) for v in base)
            leaf(d, x, y, r.uniform(0, 2 * math.pi), r.randrange(30, 70 + layer * 10), c)
    for x in (40, 150, 270):     # vines
        d.line([(x + 6 * math.sin(y / 14), y) for y in range(0, 170, 4)], fill=(80, 60, 20), width=2)
    # a parrot on a branch
    d.line([(150, 132), (300, 120)], fill=(90, 60, 30), width=6)
    px, py = 205, 98
    d.ellipse((px - 14, py - 18, px + 14, py + 22), fill=(230, 30, 30))                    # body
    d.polygon([(px - 4, py + 16), (px + 8, py + 16), (px + 2, py + 58)], fill=(30, 80, 230))   # tail
    d.polygon([(px + 4, py - 2), (px + 20, py + 4), (px + 6, py + 26)], fill=(250, 200, 30))   # wing
    d.polygon([(px + 4, py + 4), (px + 18, py + 10), (px + 8, py + 24)], fill=(30, 150, 60))
    d.ellipse((px - 12, py - 30, px + 10, py - 8), fill=(235, 40, 40))                      # head
    d.ellipse((px - 6, py - 24, px + 2, py - 16), fill=(255, 255, 255)); d.ellipse((px - 4, py - 22, px, py - 18), fill=(0, 0, 0))
    d.polygon([(px - 12, py - 22), (px - 22, py - 16), (px - 12, py - 10)], fill=(240, 230, 200))
    return im

def wp_haunted():
    W, H = 320, 240
    im = vgrad(W, H, [(0, (10, 0, 30)), (0.6, (70, 30, 110)), (1, (20, 10, 40))])
    d = ImageDraw.Draw(im)
    stars(d, W, 120, 50, 9)
    glow = Image.new('L', (W, H), 0); ImageDraw.Draw(glow).ellipse((210, 20, 290, 100), fill=120)
    im.paste((200, 190, 230), (0, 0), glow.filter(ImageFilter.GaussianBlur(14)))
    d = ImageDraw.Draw(im)
    d.ellipse((222, 32, 278, 88), fill=(250, 245, 210))
    d.ellipse((240, 48, 250, 56), fill=(225, 220, 185)); d.ellipse((256, 64, 268, 74), fill=(225, 220, 185))
    # the hill and the manor
    d.polygon([(0, 200), (60, 170), (140, 160), (230, 172), (320, 190), (320, 240), (0, 240)], fill=(15, 5, 25))
    M = (8, 2, 16)
    d.rectangle((90, 110, 190, 168), fill=M)
    d.polygon([(85, 112), (140, 76), (195, 112)], fill=M)
    d.rectangle((110, 86, 126, 112), fill=M); d.polygon([(106, 88), (118, 62), (130, 88)], fill=M)        # tower
    d.rectangle((160, 70, 176, 112), fill=M); d.polygon([(156, 72), (168, 40), (180, 72)], fill=M)
    for (x, y) in ((100, 124), (124, 124), (150, 124), (174, 124), (114, 96), (164, 84), (138, 146)):
        d.rectangle((x, y, x + 7, y + 10), fill=(255, 210, 80) if (x + y) % 3 else (60, 40, 70))
    # a dead tree
    def branch(x, y, ang, L, wdt):
        if L < 4: return
        x2, y2 = x + math.cos(ang) * L, y + math.sin(ang) * L
        d.line([(x, y), (x2, y2)], fill=(5, 0, 10), width=max(1, wdt))
        branch(x2, y2, ang - 0.45, L * 0.7, wdt - 1); branch(x2, y2, ang + 0.38, L * 0.66, wdt - 1)
    branch(40, 200, -math.pi / 2 - 0.1, 34, 5)
    for (x, y) in ((60, 60), (90, 40), (180, 30), (300, 120)):       # bats
        d.polygon([(x, y), (x - 10, y - 5), (x - 7, y + 1), (x - 3, y - 1), (x, y + 3), (x + 3, y - 1), (x + 7, y + 1), (x + 10, y - 5)], fill=(0, 0, 0))
    return im

def tile_memphis():
    S = 128
    im = Image.new('RGB', (S, S), (250, 248, 240))
    d = ImageDraw.Draw(im)
    TEAL, PINK, YEL, BLK, PUR = (0, 180, 170), (255, 60, 150), (255, 210, 0), (20, 20, 20), (120, 70, 220)
    r = random.Random(97)
    # confetti dots
    for _ in range(40):
        x, y = r.randrange(S), r.randrange(S)
        d.ellipse((x, y, x + 2, y + 2), fill=BLK)
    def sq(x, y, c, wv=10):
        pts = [(x + k * 3, y + (4 if k % 2 else -4)) for k in range(wv)]
        d.line(pts, fill=c, width=3)
    sq(6, 20, PINK); sq(70, 90, TEAL); sq(40, 60, BLK, 8)
    d.polygon([(90, 10), (118, 22), (96, 40)], fill=YEL, outline=BLK)
    d.polygon([(14, 80), (40, 70), (30, 104)], fill=TEAL, outline=BLK)
    d.ellipse((60, 14, 80, 34), outline=PUR, width=3)
    d.rectangle((96, 60, 116, 80), fill=PINK); d.rectangle((100, 64, 120, 84), outline=BLK, width=2)
    for k in range(5): d.line([(6 + k * 6, 112), (14 + k * 6, 122)], fill=PUR, width=2)
    d.arc((70, 100, 100, 130), 180, 360, fill=YEL, width=4)
    d.polygon([(46, 30), (52, 42), (40, 42)], fill=BLK)
    return im

def tile_pcb():
    S = 128
    im = Image.new('RGB', (S, S), (0, 90, 40))
    d = ImageDraw.Draw(im)
    GOLD, TR, CHIP = (220, 180, 60), (20, 140, 70), (30, 30, 34)
    r = random.Random(3)
    for _ in range(26):          # traces: straight then a 45-degree turn
        x, y = r.randrange(0, S, 8), r.randrange(0, S, 8)
        L1, L2 = r.randrange(8, 48, 8), r.randrange(8, 40, 8)
        dx = r.choice((1, -1))
        pts = [(x, y), (x + dx * L1, y), (x + dx * (L1 + L2 // 2), y + L2 // 2), (x + dx * (L1 + L2 // 2), y + L2)]
        d.line(pts, fill=TR, width=2)
        for (px, py) in (pts[0], pts[-1]):
            d.ellipse((px - 2, py - 2, px + 2, py + 2), fill=GOLD); d.point((px, py), fill=(0, 40, 20))
    for (x, y, w, h) in ((20, 24, 36, 18), (76, 72, 28, 28), (14, 86, 22, 10)):
        d.rectangle((x, y, x + w, y + h), fill=CHIP)
        d.line([(x + 1, y + 1), (x + w - 1, y + 1)], fill=(80, 80, 90))
        for k in range(x + 3, x + w - 1, 4):
            d.line([(k, y - 3), (k, y)], fill=(200, 200, 205)); d.line([(k, y + h), (k, y + h + 3)], fill=(200, 200, 205))
        d.ellipse((x + 2, y + 3, x + 4, y + 5), fill=(90, 90, 100))
    d.rectangle((96, 14, 110, 22), fill=(180, 120, 60)); d.line([(99, 14), (99, 22)], fill=(200, 40, 40)); d.line([(103, 14), (103, 22)], fill=(60, 60, 200))
    d.ellipse((60, 30, 70, 40), fill=(40, 60, 160)); d.ellipse((62, 32, 66, 36), fill=(120, 150, 230))
    return im

ALIENS = [["..X.....X..", "...X...X...", "..XXXXXXX..", ".XX.XXX.XX.", "XXXXXXXXXXX", "X.XXXXXXX.X", "X.X.....X.X", "...XX.XX..."],
          ["....XXX....", ".XXXXXXXXX.", "XXXXXXXXXXX", "XXX..X..XXX", "XXXXXXXXXXX", "..XX...XX..", ".XX.XXX.XX.", "XX.......XX"],
          ["...XXXXX...", "..XXXXXXX..", ".XX.XXX.XX.", ".XXXXXXXXX.", "..X.X.X.X..", ".X.......X.", "X.........X", "..........."]]
ALIENS2 = [["..X.....X..", "X..X...X..X", "X.XXXXXXX.X", "XXX.XXX.XXX", "XXXXXXXXXXX", ".XXXXXXXXX.", "..X.....X..", ".X.......X."]]

def pixart(d, x, y, rows, c, s=2):
    for j, row in enumerate(rows):
        for i, ch in enumerate(row):
            if ch == 'X': d.rectangle((x + i * s, y + j * s, x + i * s + s - 1, y + j * s + s - 1), fill=c)

def tile_arcade():
    S = 128
    im = Image.new('RGB', (S, S), (0, 0, 0))
    d = ImageDraw.Draw(im)
    stars(d, S, S, 30, 21, cols=((255, 255, 255), (120, 120, 255), (255, 255, 120)))
    pixart(d, 10, 12, ALIENS[0], (60, 255, 60))
    pixart(d, 70, 40, ALIENS[1], (255, 60, 220))
    pixart(d, 24, 74, ALIENS[2], (60, 220, 255))
    pixart(d, 84, 96, ALIENS[0], (255, 230, 40))
    d.rectangle((60, 10, 61, 16), fill=(255, 255, 255)); d.rectangle((40, 108, 41, 114), fill=(255, 80, 80))
    pixart(d, 100, 6, ["..X..", ".XXX.", "XXXXX"], (60, 255, 255), 2)
    return im

def wp_dino():
    W, H = 320, 240
    im = vgrad(W, H, [(0, (250, 160, 60)), (0.45, (250, 210, 120)), (0.7, (150, 170, 90)), (1, (60, 90, 40))])
    d = ImageDraw.Draw(im)
    # the volcano, smoking
    d.polygon([(170, 150), (215, 70), (240, 70), (290, 150)], fill=(90, 60, 50))
    d.polygon([(215, 70), (240, 70), (234, 96), (224, 86), (220, 100)], fill=(240, 80, 20))
    for k in range(6):
        x, y, rr = 228 + k * 6, 55 - k * 9, 8 + k * 3
        d.ellipse((x - rr, y - rr, x + rr, y + rr), fill=(120 + k * 10, 110 + k * 10, 110 + k * 10))
    d.polygon([(0, 160), (80, 140), (170, 150), (320, 145), (320, 240), (0, 240)], fill=(70, 110, 50))
    # a long-neck in the middle distance
    D = (40, 60, 40)
    d.ellipse((60, 128, 120, 160), fill=D)
    d.line([(110, 140), (128, 110), (138, 88)], fill=D, width=8); d.ellipse((132, 80, 150, 92), fill=D)
    d.line([(64, 146), (30, 156), (16, 152)], fill=D, width=6)
    for x in (70, 84, 100, 112): d.rectangle((x, 152, x + 6, 172), fill=D)
    # ferns in front
    r = random.Random(8)
    for x in range(-10, W + 20, 28):
        for k in range(7):
            ang = -math.pi / 2 + (k - 3) * 0.32
            leaf(d, x, H - 2, ang, r.randrange(40, 70), (30 + r.randrange(30), 110 + r.randrange(40), 40))
    for (x, y) in ((60, 40), (110, 26)):          # pterosaurs
        d.polygon([(x, y), (x - 18, y - 6), (x - 6, y + 2), (x + 6, y + 2), (x + 18, y - 6)], fill=(60, 30, 30))
        d.polygon([(x - 2, y), (x + 10, y - 3), (x + 2, y + 3)], fill=(60, 30, 30))
    return im

def wp_desert():
    W, H = 320, 240
    im = vgrad(W, H, [(0, (40, 20, 90)), (0.35, (220, 80, 90)), (0.55, (255, 180, 70)), (0.6, (180, 90, 50)), (1, (110, 60, 40))])
    d = ImageDraw.Draw(im)
    d.ellipse((130, 92, 190, 152), fill=(255, 230, 120))
    hz = 132
    d.rectangle((0, hz, W, H), fill=(170, 100, 60))
    # mesas
    for (x0, x1, top) in ((0, 70, 96), (210, 300, 100), (250, 320, 112)):
        d.polygon([(x0, hz), (x0 + 8, top), (x1 - 8, top), (x1, hz)], fill=(120, 50, 50))
        d.line([(x0 + 8, top), (x1 - 8, top)], fill=(200, 110, 70))
    # the road to the horizon
    d.polygon([(150, hz), (170, hz), (260, H), (60, H)], fill=(60, 60, 64))
    for k in range(7):
        t0, t1 = (k / 7) ** 1.8, ((k + 0.5) / 7) ** 1.8
        y0, y1 = hz + t0 * (H - hz), hz + t1 * (H - hz)
        d.polygon([(159 - t0 * 2, y0), (161 + t0 * 2, y0), (161 + t1 * 4, y1), (159 - t1 * 4, y1)], fill=(255, 220, 60))
    # saguaros
    def cactus(x, y, s):
        C = (40, 100, 50)
        d.rounded_rectangle((x - 4 * s, y - 40 * s, x + 4 * s, y), 4 * s, fill=C)
        d.rounded_rectangle((x - 14 * s, y - 28 * s, x - 8 * s, y - 14 * s), 3 * s, fill=C); d.rectangle((x - 12 * s, y - 16 * s, x - 4 * s, y - 12 * s), fill=C)
        d.rounded_rectangle((x + 8 * s, y - 34 * s, x + 14 * s, y - 18 * s), 3 * s, fill=C); d.rectangle((x + 4 * s, y - 22 * s, x + 12 * s, y - 18 * s), fill=C)
    cactus(40, 210, 1.4); cactus(280, 180, 0.9)
    return im

def tile_mainframe():
    W, H = 160, 120
    im = Image.new('RGB', (W, H), (0, 12, 0))
    d = ImageDraw.Draw(im)
    f = ImageFont.truetype(DJ + 'DejaVuSansMono.ttf', 8)
    r = random.Random(1)
    words = ['READY', 'LOAD', 'RUN', '0x7C00', 'JMP', 'MOV AX', 'INT 21', 'OK', '10 PRINT', '1997', 'SYS', 'CALL', 'BX,DX', '>_', 'EOF']
    for row in range(0, H, 10):
        x = r.randrange(-10, 10)
        while x < W:
            w_ = r.choice(words)
            c = (0, r.randrange(110, 230), 0) if r.random() < 0.85 else (180, 255, 180)
            d.text((x, row), w_, font=f, fill=c)
            x += len(w_) * 5 + r.randrange(6, 20)
    a = np.asarray(im).astype(float)
    a[1::2, :, :] *= 0.55          # scan lines
    return Image.fromarray(a.astype(np.uint8))

# ------------------------------------------------------------------ pointers
C16 = [(0,0,0),(128,0,0),(0,128,0),(128,128,0),(0,0,128),(128,0,128),(0,128,128),(192,192,192),
       (128,128,128),(255,0,0),(0,255,0),(255,255,0),(0,0,255),(255,0,255),(0,255,255),(255,255,255)]
K, MAR, GRN, OLV, NAV, PUR, TEA, SIL, GRY, RED, LIM, YEL, BLU, FUC, AQU, WHT = range(16)
ARROW = ["X...............", "XX..............", "XoX.............", "XooX............", "XoooX...........",
         "XooooX..........", "XoooooX.........", "XooooooX........", "XoooooooX.......", "XooooooooX......",
         "XoooooXXXXX.....", "XooXooX.........", "XoX.XooX........", "XX..XooX........", "X....XooX.......",
         ".....XooX.......", "......XX........", "................", "................", "................"]
BLOCKY = ["XX..............", "XXXX............", "XooXXX..........", "XooooXXX........", "XooooooXXX......",
          "XooooooooXX.....", "XooooooooXX.....", "XooooXXXX.......", "XooXXooXX.......", "XXX..XooXX......",
          "......XooXX.....", ".......XXX......", "................", "................", "................",
          "................", "................", "................", "................", "................"]

def shape_frame(rows, ol, fi, hi=None):
    """ASCII art: X the outline colour, o the fill, h a highlight"""
    out = bytearray()
    for row in rows:
        for ch in row:
            out.append(ol if ch == 'X' else fi if ch == 'o' else (hi if hi is not None else fi) if ch == 'h' else 255)
    return bytes(out)

def near16(c):
    best, bd = 0, 1 << 30
    for i, p in enumerate(C16):
        d_ = sum((p[k] - c[k]) ** 2 for k in range(3))
        if d_ < bd: best, bd = i, d_
    return best

def pil_frame(draw_fn):
    """a 16 x 20 frame drawn with PIL (no smoothing), to the 16 colours"""
    im = Image.new('RGBA', (16, 20), (0, 0, 0, 0))
    draw_fn(ImageDraw.Draw(im))
    out = bytearray()
    for px in im.getdata():
        out.append(255 if px[3] < 128 else near16(px[:3]))
    return bytes(out)

def busy_frames(style, c1, c2, c3=WHT):
    C = lambda i: C16[i]
    frames = []
    for f in range(8 if style in ('spin', 'orbit') else 4):
        def draw(d, f=f):
            if style == 'spin':       # a ring with a bright piece going round
                d.ellipse((1, 3, 14, 16), outline=C(0), width=3); d.ellipse((2, 4, 13, 15), outline=C(c1), width=2)
                a = f * 45
                d.arc((2, 4, 13, 15), a, a + 90, fill=C(c2), width=2)
            elif style == 'orbit':    # a planet, a moon going round it
                d.ellipse((4, 6, 11, 13), fill=C(c1), outline=C(0))
                a = f * math.pi / 4
                x, y = 7.5 + math.cos(a) * 6.5, 9.5 + math.sin(a) * 3.5
                d.ellipse((x - 1.5, y - 1.5, x + 1.5, y + 1.5), fill=C(c2), outline=C(0))
            elif style == 'diamond':  # a square turning
                a = f * math.pi / 8
                pts = [(7.5 + math.cos(a + k * math.pi / 2) * 7, 9.5 + math.sin(a + k * math.pi / 2) * 7) for k in range(4)]
                d.polygon(pts, fill=C(c1), outline=C(0)); d.polygon([(7.5 + (x - 7.5) * 0.45, 9.5 + (y - 9.5) * 0.45) for x, y in pts], fill=C(c2))
            elif style == 'pulse':    # rings spreading
                for k in range(3):
                    r_ = (f + k * 4 / 3) % 4 * 2 + 1
                    d.ellipse((7.5 - r_, 9.5 - r_, 7.5 + r_, 9.5 + r_), outline=C(c1 if k else c2))
                d.ellipse((6, 8, 9, 11), fill=C(c2))
            elif style == 'bubbles':  # bubbles rising
                for k in range(3):
                    y = 18 - ((f * 5 + k * 6) % 18); x = 4 + k * 4 + (1 if (f + k) % 2 else 0)
                    d.ellipse((x - 2, y - 2, x + 2, y + 2), outline=C(c1)); d.point((x - 1, y - 1), fill=C(c3))
            elif style == 'candle':   # a flame flickering on a candle
                d.rectangle((5, 9, 10, 19), fill=C(c1), outline=C(0))
                h = (4, 6, 5, 7)[f]; sx = (0, 1, 0, -1)[f]
                d.polygon([(7.5 + sx, 8 - h), (10, 7), (7.5, 9), (5, 7)], fill=C(c2), outline=C(RED))
            elif style == 'sand':     # an hourglass, the sand running through
                d.polygon([(2, 1), (13, 1), (8, 10), (13, 18), (2, 18), (7, 10)], fill=C(c1), outline=C(0))
                top, bot = 8 - f * 2, f * 2 + 1
                if top > 0: d.polygon([(4 + (8 - top) // 2, 9 - top), (11 - (8 - top) // 2, 9 - top), (7.5, 9)], fill=C(c2))
                d.rectangle((5, 18 - bot, 10, 17), fill=C(c2)); d.line([(7, 10), (7, 17)], fill=C(c2))
            elif style == 'block':    # a text cursor blinking
                if f < 2: d.rectangle((3, 6, 12, 16), fill=C(c1))
                d.rectangle((3, 17, 12, 18), fill=C(c2))
            elif style == 'egg':      # an egg rocking, then cracking
                tilt = (0, -1, 0, 1)[f]
                d.ellipse((3 + tilt, 3, 12 + tilt, 18), fill=C(c1), outline=C(0))
                if f == 2: d.line([(4, 11), (7, 9), (9, 12), (11, 10)], fill=C(0))
                d.point((6 + tilt, 7), fill=C(c2)); d.point((9 + tilt, 13), fill=C(c2))
            elif style == 'sun':      # a sun turning
                a0 = f * math.pi / 8
                for k in range(8):
                    a = a0 + k * math.pi / 4
                    d.line([(7.5 + math.cos(a) * 4, 9.5 + math.sin(a) * 4), (7.5 + math.cos(a) * 7.5, 9.5 + math.sin(a) * 7.5)], fill=C(c2))
                d.ellipse((4, 6, 11, 13), fill=C(c1), outline=C(0))
            elif style == 'led':      # four LEDs taking turns
                for k in range(4):
                    x = 2 + k * 3.5
                    d.rectangle((x, 8, x + 2, 11), fill=C(c2 if k == f else c1), outline=C(0))
        frames.append(pil_frame(draw))
    return frames

def apc_file(path, arrow, busy, hot=(0, 0), ibeam=None):
    """A97CUR1: the arrow, the busy pointer's frames, and (if given) the text pointer"""
    out = bytearray(b'A97CUR1\0')
    shapes = [None] * 8
    shapes[0] = ([arrow], hot)
    shapes[1] = (busy, (7, 9))
    if ibeam: shapes[2] = ([ibeam], (3, 7))
    for s in shapes:
        if not s: out += bytes([0, 0, 0]); continue
        frames, (hx, hy) = s
        out += bytes([len(frames), hx, hy])
        for f in frames: out += f
    open(path, 'wb').write(out)

def ibeam(c):
    rows = ["XXX.XXX.........", "...X............", "...X............", "...X............", "...X............",
            "...X............", "...X............", "...X............", "...X............", "...X............",
            "...X............", "...X............", "...X............", "...X............", "XXX.XXX.........",
            "................", "................", "................", "................", "................"]
    return shape_frame(rows, c, c)

# ------------------------------------------------------------------ icons (drawn at 4x, as icons95 does)
def ico_file(path, icons, sprite=None):
    """A97ICO1: count, then each: number, 32 x 32, 16 x 16 (palette indexes, 255 see-through)"""
    entries = []
    for num, fn in icons:
        big = fn()
        entries.append((num, I.finish(big, 32), I.finish(big, 16)))
    if sprite:
        for k, fn in enumerate(sprite):
            big = fn()
            entries.append((0xFFFF - k, I.finish(big, 32), I.finish(big, 16)))
    out = bytearray(b'A97ICO1\0' + struct.pack('<H', len(entries)))
    prev = []
    for num, a, b in entries:
        out += struct.pack('<H', num) + mkassets.quant(a) + mkassets.quant(b)
        prev.append(a)
    open(path, 'wb').write(out)
    return prev

ICO_COMPUTER, ICO_BIN, ICO_BINFULL, ICO_DOCUMENTS = 0, 1, 2, 27

def crt(im, x, y, w, h, body, screen, glow=None):
    """a monitor of the theme's own making"""
    box(im, x, y, w, h, 3, 2, body)
    poly(im, [(x + 2, y + 2), (x + w - 2, y + 2), (x + w - 2, y + h - 3), (x + 2, y + h - 3)], rgb(30, 30, 30))
    poly(im, [(x + 3, y + 3), (x + w - 3, y + 3), (x + w - 3, y + h - 4), (x + 3, y + h - 4)], screen[0], screen[1], (x + 3, y + 3), (x + w - 3, y + h - 4))
    poly(im, [(x + w / 2 - 4, y + h), (x + w / 2 + 4, y + h), (x + w / 2 + 6, y + h + 4), (x + w / 2 - 6, y + h + 4)], dim(body, 0.2), dim(body, 0.45), (0, y + h), (0, y + h + 4))

def bin_shape(im, body, full=False, stuff=rgb(240, 240, 240), rim=None, bands=None):
    poly(im, [(7, 9), (25, 9), (23, 29), (9, 29)], lit(body, 0.2), dim(body, 0.35), (7, 0), (25, 0), edge=dim(body, 0.6), w=0.5)
    if bands:
        for k in range(3): line(im, [(8.5 + k * 0.3, 14 + k * 5), (23.5 - k * 0.3, 14 + k * 5)], bands, 0.8)
    ellipse(im, (6, 6.5, 26, 11.5), rim or lit(body, 0.4), dim(rim or body, 0.2), (6, 0), (26, 0), edge=dim(body, 0.6), w=0.5)
    ellipse(im, (8, 7.5, 24, 10.5), dim(body, 0.6))
    if full:
        for (x, y, c) in ((10, 3, stuff), (16, 1.5, lit(stuff, 0.2)), (20, 4, dim(stuff, 0.15))):
            poly(im, [(x, y + 6), (x + 2, y), (x + 7, y + 1), (x + 6, y + 7)], c, dim(c, 0.2), (x, y), (x + 7, y + 7), edge=dim(c, 0.5), w=0.4)

def docs_folder(im, back, front, deco=None):
    folder(im, False, back=back, front=front)
    if deco: deco(im)

# per-theme icon makers
def cyb_computer():
    im = new(); crt(im, 3, 4, 23, 18, rgb(40, 40, 60), (rgb(20, 0, 50), rgb(0, 0, 0)))
    for k in range(4): line(im, [(6, 14 + k * 1.8), (23, 14 + k * 1.8)], rgb(255, 40, 200) if k % 2 else rgb(0, 230, 255), 0.4)
    for k in range(-3, 4): line(im, [(14.5, 13.5), (14.5 + k * 3, 19.5)], rgb(0, 230, 255), 0.3)
    ellipse(im, (11, 7, 18, 12), rgb(255, 200, 80), rgb(255, 60, 160), (0, 7), (0, 12))
    return im
def cyb_docs():
    im = new(); folder(im, back=rgb(60, 0, 90), front=rgb(150, 40, 200))
    line(im, [(4, 25), (25, 25), (25, 12)], rgb(0, 230, 255), 0.6); line(im, [(5, 13), (25, 13)], rgb(255, 60, 200), 0.6)
    return im
def cyb_bin(full=False):
    im = new(); bin_shape(im, rgb(30, 30, 60), full, stuff=rgb(0, 230, 255), rim=rgb(255, 60, 200), bands=rgb(0, 230, 255)); return im

def spc_computer():
    im = new(); crt(im, 3, 4, 23, 18, rgb(200, 205, 215), (rgb(0, 0, 30), rgb(30, 0, 60)))
    for (x, y) in ((7, 8), (12, 13), (20, 7), (22, 15), (9, 16)): ellipse(im, (x - 0.5, y - 0.5, x + 0.5, y + 0.5), WHITE)
    sphere(im, 16, 12, 3.2, rgb(230, 150, 70)); line(im, [(11, 13.5), (21, 10.5)], rgb(240, 220, 170), 0.5)
    return im
def spc_docs():
    """a rocket"""
    im = new()
    poly(im, [(13, 4), (19, 4), (20, 22), (12, 22)], rgb(240, 240, 245), rgb(160, 160, 175), (12, 0), (20, 0), edge=rgb(60, 60, 70), w=0.5)
    poly(im, [(13, 4), (16, -1), (19, 4)], rgb(230, 40, 40), rgb(150, 0, 0), (13, 0), (19, 0))
    poly(im, [(12, 15), (7, 24), (12, 22)], rgb(230, 40, 40)); poly(im, [(20, 15), (25, 24), (20, 22)], rgb(180, 20, 20))
    ellipse(im, (14, 8, 18, 12), rgb(120, 200, 255), rgb(20, 60, 160), (14, 8), (18, 12), edge=rgb(60, 60, 70), w=0.4)
    poly(im, [(13, 22), (19, 22), (17.5, 30), (16, 27), (14.5, 30)], rgb(255, 230, 80), rgb(255, 100, 0), (0, 22), (0, 30))
    return im
def spc_bin(full=False):
    """a black hole: a disc of glowing matter round a dark centre"""
    im = new()
    ellipse(im, (2, 10, 30, 24), rgb(255, 200, 90), rgb(200, 60, 160), (2, 0), (30, 0))
    ellipse(im, (7, 12, 25, 22), rgb(90, 20, 90))
    ellipse(im, (10, 13, 22, 21), rgb(0, 0, 0))
    if full:
        for (x, y, c) in ((8, 6, rgb(240, 240, 240)), (21, 5, rgb(255, 230, 120)), (14, 26, rgb(200, 220, 255))):
            poly(im, [(x, y), (x + 3, y - 1), (x + 4, y + 2), (x + 1, y + 3)], c, edge=rgb(60, 60, 60), w=0.3)
    return im

def sea_computer():
    """a submarine's porthole screen"""
    im = new(); crt(im, 3, 4, 23, 18, rgb(250, 200, 40), (rgb(40, 180, 220), rgb(0, 50, 120)))
    poly(im, [(8, 14), (18, 14), (20, 16), (18, 18), (8, 18), (6, 16)], rgb(255, 210, 40), rgb(200, 140, 0), (0, 14), (0, 18))
    poly(im, [(11, 11), (14, 11), (14, 14), (11, 14)], rgb(240, 190, 30))
    for x in (9, 12, 15): ellipse(im, (x, 15.2, x + 1.6, 16.8), rgb(150, 230, 255))
    return im
def sea_docs():
    """a treasure chest"""
    im = new()
    box(im, 4, 15, 22, 12, 3, 2, rgb(150, 90, 40))
    poly(im, [(4, 15), (7, 7), (29, 7), (26, 15)], rgb(180, 110, 50), rgb(120, 70, 30), (0, 7), (0, 15))
    for x in (8, 22): poly(im, [(x, 15), (x + 2, 15), (x + 2, 27), (x, 27)], rgb(250, 210, 70), rgb(180, 130, 20), (x, 0), (x + 2, 0))
    poly(im, [(14, 14), (18, 14), (18, 19), (14, 19)], rgb(250, 210, 70), rgb(180, 130, 20), (14, 14), (18, 19), edge=rgb(80, 50, 0), w=0.4)
    for x in (9, 13, 18, 23): ellipse(im, (x, 5.5, x + 3, 8.5), rgb(255, 230, 90), rgb(200, 150, 20), (x, 5), (x + 3, 9))
    return im
def sea_bin(full=False):
    """a clam shell"""
    im = new()
    ellipse(im, (4, 16, 28, 28), rgb(240, 180, 190), rgb(170, 100, 120), (4, 16), (28, 28), edge=rgb(110, 60, 70), w=0.5)
    if full:
        poly(im, [(4, 18), (16, 4), (28, 18)], rgb(250, 200, 210), rgb(190, 120, 140), (4, 4), (28, 18), edge=rgb(110, 60, 70), w=0.5)
        sphere(im, 16, 18, 3.5, rgb(235, 235, 245))
    else:
        poly(im, [(4, 21), (16, 12), (28, 21)], rgb(250, 200, 210), rgb(190, 120, 140), (4, 12), (28, 21), edge=rgb(110, 60, 70), w=0.5)
    for k in range(5): line(im, [(16, 26), (7 + k * 4.5, 18)], rgb(150, 90, 100), 0.35)
    return im

def jng_computer():
    im = new(); crt(im, 3, 4, 23, 18, rgb(150, 110, 60), (rgb(150, 230, 120), rgb(20, 110, 40)))
    for (x, y, a) in ((8, 16, -1.2), (14, 17, -1.5), (20, 16, -1.9)):
        poly(im, [(x, y), (x + math.cos(a - 0.4) * 5, y + math.sin(a - 0.4) * 5), (x + math.cos(a) * 9, y + math.sin(a) * 9), (x + math.cos(a + 0.4) * 5, y + math.sin(a + 0.4) * 5)], rgb(40, 140, 40))
    return im
def jng_docs():
    im = new(); folder(im, back=rgb(150, 110, 50), front=rgb(210, 170, 90))
    poly(im, [(16, 18), (25, 12), (28, 17), (22, 22)], rgb(60, 170, 60), rgb(20, 100, 30), (16, 12), (28, 22))
    line(im, [(16, 18), (27, 15)], rgb(150, 220, 120), 0.4)
    return im
def jng_bin(full=False):
    """a woven basket"""
    im = new(); bin_shape(im, rgb(190, 140, 70), full, stuff=rgb(250, 200, 40), bands=rgb(120, 80, 30))
    for k in range(5): line(im, [(9 + k * 3.5, 11), (10 + k * 3, 28)], rgb(140, 95, 40), 0.4)
    return im
def jng_bird(up):
    im = new()
    ellipse(im, (9, 12, 23, 22), rgb(240, 40, 40), rgb(160, 0, 0), (9, 12), (23, 22))
    ellipse(im, (20, 9, 27, 16), rgb(240, 50, 50), rgb(170, 0, 0), (20, 9), (27, 16))
    poly(im, [(26, 12), (31, 13.5), (26, 15)], rgb(240, 230, 200))
    ellipse(im, (23, 10.5, 25, 12.5), WHITE); ellipse(im, (23.6, 11.1, 24.6, 12.1), BLACK)
    poly(im, [(10, 16), (1, 20), (2, 23), (11, 19)], rgb(40, 90, 230), rgb(10, 40, 150), (1, 16), (11, 23))
    if up: poly(im, [(13, 13), (8, 1), (19, 5), (19, 14)], rgb(250, 210, 40), rgb(40, 150, 60), (8, 1), (19, 14))
    else: poly(im, [(13, 19), (9, 31), (19, 27), (19, 18)], rgb(250, 210, 40), rgb(40, 150, 60), (9, 18), (19, 31))
    return im

def hau_computer():
    """a crystal ball"""
    im = new()
    sphere(im, 16, 13, 10.5, rgb(170, 120, 230), 0.9)
    ellipse(im, (10, 9, 19, 17), rgb(230, 200, 255), rgb(150, 90, 220), (10, 9), (19, 17))
    poly(im, [(8, 23), (24, 23), (27, 30), (5, 30)], rgb(120, 80, 40), rgb(60, 35, 15), (0, 23), (0, 30), edge=rgb(30, 15, 0), w=0.4)
    return im
def hau_docs():
    """a spell book"""
    im = new()
    box(im, 4, 7, 20, 22, 4, 3, rgb(110, 30, 60))
    poly(im, [(24, 7), (28, 4), (28, 26), (24, 29)], rgb(240, 230, 200), rgb(180, 170, 140), (24, 0), (28, 0))
    ellipse(im, (9, 13, 19, 23), rgb(250, 210, 80), rgb(180, 130, 20), (9, 13), (19, 23))
    ellipse(im, (11, 15, 17, 21), rgb(110, 30, 60))
    return im
def hau_bin(full=False):
    """a cauldron"""
    im = new()
    ellipse(im, (4, 10, 28, 30), rgb(70, 70, 80), rgb(15, 15, 20), (4, 10), (28, 30), edge=BLACK, w=0.5)
    ellipse(im, (4, 9, 28, 14), rgb(110, 110, 120), rgb(40, 40, 50), (4, 9), (28, 14))
    ellipse(im, (6, 10, 26, 13.5), rgb(60, 200, 60) if full else rgb(20, 20, 25))
    if full:
        for (x, y, r) in ((11, 7, 2), (17, 4, 2.6), (21, 7.5, 1.5)): ellipse(im, (x - r, y - r, x + r, y + r), rgb(120, 240, 120), rgb(40, 160, 40), (x - r, y - r), (x + r, y + r))
    for x in (8, 24): poly(im, [(x - 2, 28), (x + 2, 28), (x + 1, 31), (x - 1, 31)], rgb(40, 40, 45))
    return im
def hau_bat(up):
    im = new()
    ellipse(im, (12, 12, 20, 22), rgb(40, 20, 50), rgb(10, 0, 15), (12, 12), (20, 22))
    poly(im, [(13, 12), (14, 8), (15.5, 12)], rgb(30, 15, 40)); poly(im, [(16.5, 12), (18, 8), (19, 12)], rgb(30, 15, 40))
    ellipse(im, (13.5, 13.5, 15, 15), rgb(255, 60, 60)); ellipse(im, (17, 13.5, 18.5, 15), rgb(255, 60, 60))
    if up:
        poly(im, [(12, 16), (1, 4), (4, 10), (2, 12), (6, 14), (5, 17)], rgb(60, 30, 80), rgb(20, 5, 30), (1, 4), (12, 17))
        poly(im, [(20, 16), (31, 4), (28, 10), (30, 12), (26, 14), (27, 17)], rgb(60, 30, 80), rgb(20, 5, 30), (20, 4), (31, 17))
    else:
        poly(im, [(12, 15), (1, 24), (5, 22), (5, 27), (8, 23), (10, 25)], rgb(60, 30, 80), rgb(20, 5, 30), (1, 15), (12, 27))
        poly(im, [(20, 15), (31, 24), (27, 22), (27, 27), (24, 23), (22, 25)], rgb(60, 30, 80), rgb(20, 5, 30), (20, 15), (31, 27))
    return im

def mem_computer():
    im = new(); crt(im, 3, 4, 23, 18, rgb(250, 250, 245), (rgb(0, 200, 190), rgb(0, 120, 120)))
    poly(im, [(7, 16), (12, 8), (16, 16)], rgb(255, 220, 0), edge=BLACK, w=0.4)
    line(im, [(15, 10), (17, 8), (19, 10), (21, 8), (23, 10)], rgb(255, 60, 150), 0.8)
    ellipse(im, (17, 13, 22, 18), rgb(120, 70, 220))
    return im
def mem_docs():
    im = new(); folder(im, back=rgb(255, 60, 150), front=rgb(255, 150, 200))
    line(im, [(6, 20), (9, 17), (12, 20), (15, 17), (18, 20), (21, 17)], rgb(0, 0, 0), 0.7)
    poly(im, [(20, 22), (26, 19), (24, 26)], rgb(255, 220, 0), edge=BLACK, w=0.3)
    return im
def mem_bin(full=False):
    im = new(); bin_shape(im, rgb(0, 190, 180), full, stuff=rgb(255, 220, 0), rim=rgb(255, 60, 150), bands=rgb(20, 20, 20)); return im

def pcb_computer():
    """a chip"""
    im = new()
    for k in range(6):
        line(im, [(8 + k * 3.2, 3), (8 + k * 3.2, 8)], rgb(220, 220, 225), 0.7); line(im, [(8 + k * 3.2, 24), (8 + k * 3.2, 29)], rgb(220, 220, 225), 0.7)
        line(im, [(3, 9 + k * 2.7), (6, 9 + k * 2.7)], rgb(220, 220, 225), 0.7); line(im, [(26, 9 + k * 2.7), (29, 9 + k * 2.7)], rgb(220, 220, 225), 0.7)
    poly(im, [(6, 7), (26, 7), (26, 25), (6, 25)], rgb(70, 70, 80), rgb(20, 20, 25), (6, 7), (26, 25), edge=BLACK, w=0.4)
    poly(im, [(10, 11), (22, 11), (22, 21), (10, 21)], rgb(230, 190, 70), rgb(160, 120, 30), (10, 11), (22, 21))
    ellipse(im, (7.5, 8.5, 9.5, 10.5), rgb(120, 120, 130))
    return im
def pcb_docs():
    im = new(); folder(im, back=rgb(0, 100, 40), front=rgb(40, 160, 80))
    line(im, [(6, 16), (12, 16), (15, 19), (24, 19)], rgb(230, 190, 70), 0.6); ellipse(im, (23, 18, 26, 21), rgb(230, 190, 70))
    line(im, [(6, 22), (18, 22)], rgb(230, 190, 70), 0.6)
    return im
def pcb_bin(full=False):
    im = new(); bin_shape(im, rgb(150, 150, 160), full, stuff=rgb(40, 160, 80))
    for k in range(5): line(im, [(10 + k * 3, 12), (11 + k * 2.6, 27)], rgb(90, 90, 100), 0.7)
    return im

def pix(im, rows, colors, x0, y0, s):
    for j, row in enumerate(rows):
        for i, ch in enumerate(row):
            if ch in colors: poly(im, [(x0 + i * s, y0 + j * s), (x0 + (i + 1) * s, y0 + j * s), (x0 + (i + 1) * s, y0 + (j + 1) * s), (x0 + i * s, y0 + (j + 1) * s)], colors[ch])
    return im
def arc_computer():
    return pix(new(), ["..kkkkkkkk..", ".kyyyyyyyyk.", ".kbbbbbbbbk.", ".kbgbbbbbbk.", ".kbbbbgbbbk.", ".kbbbbbbbbk.", ".kkkkkkkkkk.",
                       ".krrrkkrrrk.", ".krrrkkrrrk.", ".kkkkkkkkkk.", ".kpppppppkk.", ".kpppppppkk.", ".kkkkkkkkkk."],
               {'k': rgb(20, 20, 20), 'y': rgb(255, 230, 40), 'b': rgb(0, 0, 90), 'g': rgb(60, 255, 60), 'r': rgb(230, 40, 40), 'p': rgb(120, 60, 200)}, 4, 3, 2)
def arc_docs():
    return pix(new(), ["kkkkkkkkkkkk", "kggggggggggk", "kgwwwwwwwwgk", "kgwrrwwyywgk", "kgwrrwwyywgk", "kgwwwwwwwwgk", "kggggggggggk",
                       "kggggggggggk", "kgkgkgkgkggk", "kkkkkkkkkkkk"],
               {'k': rgb(20, 20, 20), 'g': rgb(150, 150, 160), 'w': rgb(240, 240, 240), 'r': rgb(230, 40, 40), 'y': rgb(255, 210, 0)}, 4, 6, 2)
def arc_bin(full=False):
    rows = ["..........", "..........", ".kkkkkkkk.", "kccccccccck", ".kcwcccck.", ".kcwcccck.", ".kccccck..", ".kcwccck..", ".kcwccck..", "..kkkkk..."]
    if full: rows[0], rows[1] = "...yy.r...", "..yyyrr..."
    return pix(new(), rows, {'k': rgb(20, 20, 20), 'c': rgb(60, 200, 255), 'w': rgb(220, 250, 255), 'y': rgb(255, 230, 40), 'r': rgb(230, 40, 40)}, 5, 6, 2.2)
def arc_alien(k):
    return pix(new(), (ALIENS[0] if k == 0 else ALIENS2[0]), {'X': rgb(60, 255, 60)}, 4, 8, 2.2)

def din_computer():
    """a stone tablet"""
    im = new()
    poly(im, [(5, 4), (25, 3), (27, 27), (4, 28)], rgb(170, 160, 140), rgb(100, 90, 75), (5, 3), (27, 28), edge=rgb(50, 45, 35), w=0.6)
    for k in range(4): line(im, [(9, 9 + k * 4.5), (22 - (k % 2) * 4, 9 + k * 4.5)], rgb(80, 70, 55), 0.7)
    line(im, [(18, 21), (20, 23), (23, 20)], rgb(80, 70, 55), 0.7)
    return im
def din_docs():
    """a fossil"""
    im = new()
    ellipse(im, (3, 4, 29, 28), rgb(200, 180, 140), rgb(130, 110, 80), (3, 4), (29, 28), edge=rgb(80, 65, 40), w=0.5)
    pts = [(16 + math.cos(a) * (2 + a * 1.6), 16 + math.sin(a) * (2 + a * 1.6)) for a in [k * 0.3 for k in range(26)]]
    line(im, pts, rgb(90, 70, 45), 0.9)
    return im
def din_bin(full=False):
    """an egg shell"""
    im = new()
    ellipse(im, (7, 4, 25, 30), rgb(245, 240, 220), rgb(190, 180, 150), (7, 4), (25, 30), edge=rgb(100, 90, 70), w=0.5)
    for (x, y) in ((11, 10), (19, 14), (13, 21), (21, 24)): ellipse(im, (x, y, x + 2.5, y + 2), rgb(120, 150, 80))
    if full:
        poly(im, [(7, 14), (10, 11), (13, 14), (16, 11), (19, 14), (22, 11), (25, 14), (25, 4), (7, 4)], rgb(0, 0, 0, 0)[:3] + (0,))
        ellipse(im, (12, 7, 21, 16), rgb(110, 170, 80), rgb(50, 110, 40), (12, 7), (21, 16)); ellipse(im, (17, 9, 19, 11), BLACK)
    return im
def din_ptero(up):
    im = new()
    poly(im, [(10, 15), (25, 13), (31, 15), (25, 16.5), (12, 17)], rgb(150, 90, 60), rgb(90, 50, 30), (10, 13), (31, 17))
    poly(im, [(20, 13), (15, 8), (20, 11)], rgb(150, 90, 60))
    ellipse(im, (22, 13.4, 23.6, 15), BLACK)
    if up: poly(im, [(12, 15), (2, 2), (8, 6), (13, 3), (18, 14)], rgb(180, 110, 80), rgb(100, 55, 35), (2, 2), (18, 15))
    else: poly(im, [(12, 16), (2, 29), (8, 25), (13, 28), (18, 17)], rgb(180, 110, 80), rgb(100, 55, 35), (2, 16), (18, 29))
    poly(im, [(10, 15), (3, 17), (10, 17)], rgb(120, 70, 45))
    return im

def dsr_computer():
    """a roadside radio"""
    im = new()
    box(im, 3, 9, 24, 17, 3, 2, rgb(220, 100, 60))
    poly(im, [(6, 12), (16, 12), (16, 23), (6, 23)], rgb(60, 50, 50))
    for k in range(5): line(im, [(7, 13.5 + k * 2), (15, 13.5 + k * 2)], rgb(150, 130, 120), 0.4)
    poly(im, [(18, 12), (25, 12), (25, 16), (18, 16)], rgb(255, 230, 150))
    line(im, [(21, 12), (21, 16)], rgb(230, 40, 40), 0.4)
    ellipse(im, (19, 18, 23, 22), rgb(240, 230, 210)); line(im, [(5, 9), (2, 1)], rgb(150, 150, 150), 0.5)
    return im
def dsr_docs():
    """a suitcase with stickers"""
    im = new()
    poly(im, [(12, 6), (20, 6), (20, 9), (18, 9), (18, 8), (14, 8), (14, 9), (12, 9)], rgb(90, 50, 30))
    box(im, 3, 9, 25, 18, 3, 2, rgb(170, 110, 60))
    ellipse(im, (6, 12, 13, 18), rgb(255, 210, 60)); poly(im, [(17, 18), (25, 18), (25, 24), (17, 24)], rgb(80, 160, 220))
    line(im, [(3, 21), (28, 21)], rgb(110, 70, 40), 0.6)
    return im
def dsr_bin(full=False):
    """a barrel"""
    im = new(); bin_shape(im, rgb(160, 95, 50), full, stuff=rgb(60, 130, 60), rim=rgb(120, 120, 120), bands=rgb(90, 90, 90)); return im

def mfr_computer():
    """a mainframe: a cabinet with tape reels"""
    im = new()
    box(im, 6, 4, 18, 25, 4, 3, rgb(200, 200, 190))
    for x in (11, 19):
        ellipse(im, (x - 4, 7, x + 4, 15), rgb(60, 60, 70)); ellipse(im, (x - 1.5, 9.5, x + 1.5, 12.5), rgb(200, 200, 200))
    poly(im, [(8, 18), (22, 18), (22, 26), (8, 26)], rgb(20, 20, 20))
    for k in range(6): ellipse(im, (9 + k * 2.2, 20, 10.4 + k * 2.2, 21.4), rgb(60, 255, 60) if k % 2 else rgb(255, 60, 40))
    line(im, [(9, 24), (19, 24)], rgb(60, 220, 60), 0.4)
    return im
def mfr_docs():
    """punched cards"""
    im = new()
    for k, c in enumerate((rgb(230, 220, 180), rgb(240, 232, 195), rgb(250, 245, 215))):
        poly(im, [(3 + k * 2, 9 + k * 3), (24 + k * 2, 9 + k * 3), (27 + k * 2, 12 + k * 3), (27 + k * 2, 21 + k * 3), (3 + k * 2, 21 + k * 3)], c, dim(c, 0.12), (0, 0), (30, 30), edge=rgb(120, 110, 80), w=0.4)
    for x in range(9, 29, 3):
        for y in (17, 21, 24):
            if (x * y) % 5: poly(im, [(x, y), (x + 1, y), (x + 1, y + 1.4), (x, y + 1.4)], rgb(60, 60, 60))
    return im
def mfr_bin(full=False):
    """a paper shredder"""
    im = new()
    box(im, 6, 8, 20, 9, 3, 2, rgb(70, 75, 80))
    poly(im, [(8, 17), (24, 17), (23, 29), (9, 29)], rgb(40, 40, 45), rgb(20, 20, 25), (0, 17), (0, 29))
    line(im, [(9, 10.5), (23, 10.5)], rgb(10, 10, 10), 0.8); ellipse(im, (20, 13, 22, 15), rgb(60, 255, 60))
    if full:
        for x in range(10, 23, 2): line(im, [(x, 17), (x + 0.5, 26)], rgb(240, 240, 230), 0.5)
        poly(im, [(10, 1), (21, 1), (21, 10), (10, 10)], rgb(250, 250, 240), edge=rgb(120, 120, 120), w=0.3)
    return im

# ------------------------------------------------------------------ sounds
def tt(sec): return np.arange(int(sec * RATE)) / RATE
def nh(n): return 440.0 * 2 ** ((n - 69) / 12)
def adsr(n, a=0.005, r=0.08):
    e = np.ones(n); A, R = int(a * RATE), int(r * RATE)
    if A: e[:A] = np.linspace(0, 1, A)
    if R and R < n: e[n - R:] *= np.linspace(1, 0, R)
    return e

def v_saw(f, sec):        # a synth: saw through a closing filter
    t = tt(sec); x = 2 * ((t * f) % 1) - 1
    y = np.zeros_like(x); s = 0.0; cut = np.linspace(0.5, 0.08, len(x))
    for i in range(len(x)): s += cut[i] * (x[i] - s); y[i] = s
    return y * adsr(len(t), 0.004, min(0.1, sec / 2))
def v_sine(f, sec, vib=0.0):
    t = tt(sec); return np.sin(2 * np.pi * f * t + vib * np.sin(2 * np.pi * 5.5 * t)) * adsr(len(t), 0.02, sec * 0.6)
def v_bell(f, sec): return mkplus_bell(f, sec)
def mkplus_bell(f, sec):
    t = tt(sec); v = np.zeros_like(t)
    for ratio, amp, dk in ((1, 1, 3), (2.76, 0.4, 6), (5.4, 0.2, 10)):
        if f * ratio < RATE / 2.2: v += amp * np.sin(2 * np.pi * f * ratio * t) * np.exp(-t * dk)
    return v * adsr(len(t), 0.002, 0.02)
def v_marimba(f, sec):
    t = tt(sec); return (np.sin(2 * np.pi * f * t) + 0.3 * np.sin(2 * np.pi * f * 4 * t) * np.exp(-t * 30)) * np.exp(-t * 9) * adsr(len(t), 0.002, 0.01)
def v_organ(f, sec):
    t = tt(sec); v = sum(a * np.sin(2 * np.pi * f * m * t) for m, a in ((0.5, 0.5), (1, 1), (2, 0.5), (3, 0.3), (4, 0.2)))
    return v * (1 + 0.25 * np.sin(2 * np.pi * 6 * t)) * adsr(len(t), 0.03, sec * 0.3) / 2
def v_square(f, sec, duty=0.5):
    t = tt(sec); return np.where((t * f) % 1 < duty, 1.0, -1.0) * adsr(len(t), 0.001, 0.02) * 0.5
def v_brass(f, sec):
    t = tt(sec); x = np.where((t * f) % 1 < 0.3, 1.0, -1.0) + 0.6 * (2 * ((t * f * 1.004) % 1) - 1)
    return x * adsr(len(t), 0.03, 0.08) * 0.4
def v_beep(f, sec):
    t = tt(sec); return np.sign(np.sin(2 * np.pi * f * t)) * 0.35 * adsr(len(t), 0.001, 0.005)
def v_pluck(f, sec):     # Karplus-Strong: a guitar string
    n = int(sec * RATE); p = max(2, int(RATE / f)); r = np.random.RandomState(int(f))
    buf = r.rand(p) * 2 - 1; out = np.zeros(n)
    for i in range(n):
        out[i] = buf[i % p]; buf[i % p] = 0.996 * 0.5 * (buf[i % p] + buf[(i + 1) % p])
    return out
def v_drum(f, sec):
    t = tt(sec); ph = 2 * np.pi * np.cumsum(f * (1 + 2 * np.exp(-t * 30))) / RATE
    return np.sin(ph) * np.exp(-t * 8) + np.random.RandomState(3).randn(len(t)) * 0.2 * np.exp(-t * 40)
def v_bubble(f, sec):
    t = tt(sec); ph = 2 * np.pi * np.cumsum(f * (1 + 1.5 * t / sec)) / RATE
    return np.sin(ph) * np.exp(-t * 7)
def noise(sec, decay=10, seed=1):
    t = tt(sec); return np.random.RandomState(seed).randn(len(t)) * np.exp(-t * decay)

def lp(x, a):
    y = np.zeros_like(x); s = 0.0
    for i in range(len(x)): s += a * (x[i] - s); y[i] = s
    return y
def echo(x, delay=0.15, fb=0.35, times=3):
    y = np.concatenate([x, np.zeros(int(delay * times * RATE))])
    d = int(delay * RATE)
    for k in range(1, times + 1): y[d * k:d * k + len(x)] += x * fb ** k
    return y
def seq(voice, notes, step, length=None, root=60):
    """notes: semitones from root (or lists for chords), None for a rest"""
    length = length or step * 1.6
    total = int((step * len(notes) + length + 0.05) * RATE)
    buf = np.zeros(total)
    for k, n in enumerate(notes):
        if n is None: continue
        for m in (n if isinstance(n, (list, tuple)) else [n]):
            s = voice(nh(root + m), length)
            i = int(k * step * RATE)
            buf[i:i + len(s)] += s[:len(buf) - i]
    return buf

def wav(path, x):
    x = x / (np.max(np.abs(x)) + 1e-9) * 0.85
    pcm = np.clip(x * 127 + 128, 0, 255).astype(np.uint8).tobytes()
    with open(path, 'wb') as f:
        f.write(b'RIFF' + struct.pack('<I', 36 + len(pcm)) + b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 1, 1, RATE, RATE, 1, 8) + b'data' + struct.pack('<I', len(pcm)) + pcm)
    return len(pcm) + 44

EVENTS = ['STRT', 'EXIT', 'CRIT', 'EXCL', 'DFLT', 'ERR', 'NTFY', 'ASTR', 'QUES', 'BIN']

def sounds(voice, root, minor=False, extra=None, fx=None):
    """the ten event sounds in a theme's voice"""
    third = 3 if minor else 4
    s = {}
    s['STRT'] = seq(voice, [0, third, 7, 12, None, [0, third, 7, 12]], 0.16, 1.0, root)
    s['EXIT'] = seq(voice, [12, 7, third, [0, 7]], 0.2, 0.8, root)
    s['CRIT'] = seq(voice, [[0, 1], [-12, -11]], 0.18, 0.4, root - 12)
    s['EXCL'] = seq(voice, [7, 12], 0.1, 0.3, root)
    s['DFLT'] = seq(voice, [12], 0.1, 0.22, root)
    s['ERR'] = seq(voice, [[0, 6]], 0.1, 0.4, root - 12)
    s['NTFY'] = seq(voice, [7, third, 12], 0.09, 0.3, root)
    s['ASTR'] = seq(voice, [24, 19, 28, 31], 0.06, 0.25, root)
    s['QUES'] = seq(voice, [0, 7, 9 if not minor else 8], 0.1, 0.3, root)
    s['BIN'] = np.concatenate([noise(0.25, 14, 9) * 0.6, np.zeros(int(0.05 * RATE))])
    s['BIN'] = np.concatenate([s['BIN'], seq(voice, [5, 0], 0.08, 0.25, root - 12)])
    if extra: extra(s)
    if fx:
        for k in s: s[k] = fx(s[k])
    return s

def birds(s):
    t = tt(0.35)
    chirp = np.sin(2 * np.pi * np.cumsum(2600 + 900 * np.sin(2 * np.pi * 14 * t)) / RATE) * np.exp(-t * 6)
    s['STRT'] = np.concatenate([s['STRT'], np.zeros(200)])
    s['STRT'][int(0.9 * RATE):int(0.9 * RATE) + len(chirp)] += chirp * 0.5
    s['ASTR'] = chirp
def bubbles_fx(s):
    for k in ('BIN', 'DFLT'):
        b = np.zeros(int(0.5 * RATE))
        for j in range(5):
            x = v_bubble(500 + j * 170, 0.12); i = int(j * 0.08 * RATE); b[i:i + len(x)] += x
        s[k] = b if k == 'BIN' else s[k]
    s['DFLT'] = v_bubble(700, 0.2)
def roar(s):
    t = tt(1.0)
    r = lp(np.random.RandomState(5).randn(len(t)), 0.08) * np.exp(-((t - 0.35) / 0.3) ** 2) * (1 + 0.5 * np.sin(2 * np.pi * 30 * t))
    s['CRIT'] = r * 4
    s['STRT'] = np.concatenate([seq(v_drum, [0, None, 0, 0, None, 0, None, None], 0.13, 0.5, 40), np.zeros(10)]) + 0
def modem(s):
    t = tt(1.2)
    tone = np.sin(2 * np.pi * np.where(t < 0.4, 1650, np.where(t < 0.7, 2100, 1200)) * t) * 0.6 + np.random.RandomState(2).randn(len(t)) * 0.3 * (t > 0.7)
    s['STRT'] = np.concatenate([seq(v_beep, [0, 12, 7, 19], 0.08, 0.07, 72), tone])
    s['BIN'] = np.concatenate([noise(0.05, 50, k) for k in range(8)])
def theremin(s):
    t = tt(1.0)
    s['STRT'] = np.concatenate([s['STRT'], np.sin(2 * np.pi * np.cumsum(500 + 350 * np.sin(2 * np.pi * 0.8 * t) + 12 * np.sin(2 * np.pi * 6 * t)) / RATE) * adsr(len(t), 0.2, 0.5) * 0.6])
def space_sweep(s):
    t = tt(1.3)
    s['STRT'] = s['STRT'][:len(s['STRT'])] + 0
    sw = np.sin(2 * np.pi * np.cumsum(200 + 1400 * (t / 1.3) ** 2) / RATE) * adsr(len(t), 0.1, 0.4) * 0.4
    s['EXIT'] = np.concatenate([s['EXIT'], sw[::-1]])

# ------------------------------------------------------------------ the themes
def scheme(desktop, face, light, shadow, dark, text, title, ttext, ititle, itext, hi, hitext, window, wtext, menu, mtext, tright, iright):
    return [nearest(c) for c in (desktop, face, light, shadow, dark, text, title, ttext, ititle, itext, hi, hitext, window, wtext, menu, mtext, tright, iright)]

STD_GREY = dict(face=(192, 192, 192), light=(255, 255, 255), shadow=(128, 128, 128), dark=(0, 0, 0), text=(0, 0, 0), window=(255, 255, 255), wtext=(0, 0, 0))
def sch(desktop, title, tright, hi, ititle=(128, 128, 128), iright=(170, 170, 170), face=(192, 192, 192), shadow=(128, 128, 128), light=(255, 255, 255),
        text=(0, 0, 0), ttext=(255, 255, 255), itext=(210, 210, 210), hitext=(255, 255, 255), window=(255, 255, 255), wtext=(0, 0, 0), menu=None, mtext=None, dark=(0, 0, 0)):
    return scheme(desktop, face, light, shadow, dark, text, title, ttext, ititle, itext, hi, hitext, window, wtext, menu or face, mtext or text, tright, iright)

THEMES = [
    dict(code='CYB', name='Cyberspace', wall=wp_cyber, mode=2,
         colors=sch((20, 0, 40), (102, 0, 153), (255, 0, 204), (153, 0, 204), face=(204, 204, 255), shadow=(102, 102, 153), ititle=(51, 51, 102), iright=(102, 102, 153)),
         arrow=(AQU, FUC), busy=('diamond', FUC, AQU), icons=dict(computer=cyb_computer, docs=cyb_docs, bin=cyb_bin),
         saver=2, saverc=(255, 0, 255), text='Cyberspace', sound=dict(voice=v_saw, root=57, minor=True, fx=lambda x: echo(x, 0.12, 0.3, 3))),
    dict(code='SPC', name='Deep Space', wall=wp_space, mode=2,
         colors=sch((0, 0, 20), (0, 0, 51), (51, 102, 204), (0, 0, 102), face=(170, 170, 190), shadow=(90, 90, 110), ititle=(60, 60, 80), iright=(110, 110, 130)),
         arrow=(WHT, NAV), busy=('orbit', YEL, AQU), icons=dict(computer=spc_computer, docs=spc_docs, bin=spc_bin),
         saver=1, saverc=(255, 255, 255), text='To the stars', sound=dict(voice=lambda f, s: v_sine(f, s, 0.6), root=64, extra=space_sweep, fx=lambda x: echo(x, 0.22, 0.45, 4))),
    dict(code='SEA', name='Ocean Floor', wall=wp_sea, mode=2,
         colors=sch((0, 51, 102), (0, 102, 153), (0, 204, 204), (0, 102, 153), face=(180, 220, 220), shadow=(90, 140, 150), ititle=(80, 120, 130), iright=(130, 170, 180)),
         arrow=(K, AQU), busy=('bubbles', AQU, BLU), icons=dict(computer=sea_computer, docs=sea_docs, bin=sea_bin),
         saver=5, saverc=(0, 255, 255), text='Ocean Floor', sound=dict(voice=v_marimba, root=67, extra=bubbles_fx, fx=lambda x: echo(x, 0.1, 0.3, 2))),
    dict(code='JNG', name='Rainforest', wall=wp_jungle, mode=2,
         colors=sch((0, 80, 30), (0, 102, 0), (102, 204, 51), (0, 128, 0), face=(200, 210, 170), shadow=(110, 120, 80), ititle=(90, 110, 70), iright=(140, 160, 110)),
         arrow=(K, LIM), busy=('spin', GRN, YEL), icons=dict(computer=jng_computer, docs=jng_docs, bin=jng_bin), sprite=(lambda: jng_bird(True), lambda: jng_bird(False)),
         saver=8, saverc=(0, 255, 0), text='Rainforest', sound=dict(voice=v_marimba, root=62, extra=birds)),
    dict(code='HAU', name='Haunted Manor', wall=wp_haunted, mode=2,
         colors=sch((20, 0, 30), (51, 0, 51), (153, 51, 153), (102, 0, 102), face=(180, 170, 190), shadow=(100, 90, 110), ititle=(60, 50, 60), iright=(100, 90, 100)),
         arrow=(K, SIL), busy=('candle', WHT, YEL), icons=dict(computer=hau_computer, docs=hau_docs, bin=hau_bin), sprite=(lambda: hau_bat(True), lambda: hau_bat(False)),
         saver=8, saverc=(153, 51, 153), text='Boo!', sound=dict(voice=v_organ, root=50, minor=True, extra=theremin, fx=lambda x: echo(x, 0.25, 0.4, 3))),
    dict(code='MEM', name='Memphis Party', wall=tile_memphis, mode=1,
         colors=sch((0, 180, 170), (255, 51, 153), (0, 204, 204), (153, 51, 255), face=(230, 230, 220), shadow=(140, 140, 130), ititle=(130, 130, 130), iright=(180, 180, 180)),
         arrow=(K, YEL), busy=('diamond', FUC, YEL), icons=dict(computer=mem_computer, docs=mem_docs, bin=mem_bin),
         saver=4, saverc=(255, 255, 0), text='Party on!', sound=dict(voice=v_brass, root=60)),
    dict(code='PCB', name='Circuit Board', wall=tile_pcb, mode=1,
         colors=sch((0, 90, 40), (0, 102, 51), (204, 170, 51), (0, 128, 64), face=(190, 200, 190), shadow=(100, 115, 100), ititle=(80, 100, 80), iright=(120, 140, 120)),
         arrow=(K, YEL), busy=('led', GRN, LIM), icons=dict(computer=pcb_computer, docs=pcb_docs, bin=pcb_bin),
         saver=7, saverc=(255, 204, 0), text='Inside your computer', sound=dict(voice=v_beep, root=72, extra=modem)),
    dict(code='ARC', name='Arcade', wall=tile_arcade, mode=1,
         colors=sch((0, 0, 0), (0, 0, 153), (255, 0, 0), (255, 51, 0), face=(200, 200, 200), shadow=(110, 110, 110), ititle=(60, 60, 60), iright=(100, 100, 100), hitext=(255, 255, 0)),
         arrow=(K, WHT), blocky=True, busy=('sand', YEL, RED), icons=dict(computer=arc_computer, docs=arc_docs, bin=arc_bin), sprite=(lambda: arc_alien(0), lambda: arc_alien(1)),
         saver=8, saverc=(0, 255, 0), text='Insert coin', sound=dict(voice=lambda f, s: v_square(f, s * 0.6, 0.25), root=72)),
    dict(code='DIN', name='Dinosaurs', wall=wp_dino, mode=2,
         colors=sch((90, 60, 30), (102, 51, 0), (204, 153, 51), (153, 76, 0), face=(210, 195, 160), shadow=(130, 110, 80), ititle=(110, 95, 70), iright=(160, 140, 110)),
         arrow=(K, OLV), busy=('egg', WHT, GRN), icons=dict(computer=din_computer, docs=din_docs, bin=din_bin), sprite=(lambda: din_ptero(True), lambda: din_ptero(False)),
         saver=8, saverc=(204, 102, 0), text='Dinosaurs', sound=dict(voice=v_marimba, root=50, minor=True, extra=roar)),
    dict(code='DSR', name='Desert Highway', wall=wp_desert, mode=2,
         colors=sch((150, 80, 50), (153, 51, 51), (255, 153, 51), (204, 102, 51), face=(220, 200, 170), shadow=(140, 115, 85), ititle=(120, 100, 80), iright=(170, 150, 120)),
         arrow=(K, YEL), busy=('sun', YEL, RED), icons=dict(computer=dsr_computer, docs=dsr_docs, bin=dsr_bin),
         saver=3, saverc=(255, 153, 0), text='Wish you were here', sound=dict(voice=v_pluck, root=52, fx=lambda x: echo(x, 0.18, 0.3, 2))),
    dict(code='MFR', name='Mainframe', wall=tile_mainframe, mode=1,
         colors=sch((0, 20, 0), (0, 80, 0), (0, 160, 0), (0, 102, 0), face=(170, 190, 170), shadow=(90, 110, 90), ititle=(40, 60, 40), iright=(70, 90, 70), window=(0, 0, 0), wtext=(0, 255, 0), hitext=(0, 0, 0)),
         arrow=(K, LIM), blocky=True, busy=('block', LIM, GRN), ibeam=LIM, icons=dict(computer=mfr_computer, docs=mfr_docs, bin=mfr_bin),
         saver=6, saverc=(0, 255, 0), text='READY.', sound=dict(voice=v_beep, root=79, extra=modem)),
]

def build_theme(t, out, media, prev):
    c = t['code']
    wal = wal_file(os.path.join(out, c + '.WAL'), t['wall']())
    ol, fi = t['arrow']
    rows = BLOCKY if t.get('blocky') else ARROW
    apc_file(os.path.join(out, c + '.APC'), shape_frame(rows, ol, fi), busy_frames(*t['busy']), ibeam=ibeam(t['ibeam']) if t.get('ibeam') else None)
    ic = t['icons']
    icons = ico_file(os.path.join(out, c + '.AIC'), [(ICO_COMPUTER, ic['computer']), (ICO_DOCUMENTS, ic['docs']), (ICO_BIN, lambda: ic['bin'](False)), (ICO_BINFULL, lambda: ic['bin'](True))], t.get('sprite'))
    snd = sounds(**t['sound'])
    size = 0
    for k, e in enumerate(EVENTS): size += wav(os.path.join(media, c + e + '.WAV'), snd[e])
    with open(os.path.join(out, c + '.THM'), 'w', newline='\r\n') as f:
        f.write('; an Apex Plus! 97 desktop theme\n[Theme]\nName=%s\nWallpaper=%s.WAL\nWallMode=%d\nDesktop=%d\nCursors=%s.APC\nIcons=%s.AIC\nSaver=%d\nSaverColour=%d\nSaverText=%s\nColors=%s\n'
                % (t['name'], c, t['mode'], t['colors'][0], c, c, t['saver'], nearest(t['saverc']), t['text'], ','.join(str(v) for v in t['colors'])))
        for k, e in enumerate(EVENTS): f.write('Event%d=%s%s.WAV\n' % (k, c, e))
    if prev is not None:
        P = Image.new('RGB', (420, 280), (0, 0, 0))
        w = wal.convert('RGB')
        if t['mode'] == 1:
            full = Image.new('RGB', (320, 240))
            for y in range(0, 240, w.height):
                for x in range(0, 320, w.width): full.paste(w, (x, y))
            w = full
        P.paste(w.resize((320, 240), Image.NEAREST), (0, 0))
        for k, im in enumerate(icons): P.paste(im, (330 + (k % 2) * 40, 10 + (k // 2) * 40), im)
        P.save(os.path.join(prev, c + '.png'))
    return size

def plus_background():
    W, H = 320, 240
    im = vgrad(W, H, [(0, (40, 0, 80)), (0.6, (0, 40, 120)), (1, (0, 10, 40))])
    d = ImageDraw.Draw(im)
    stars(d, W, H, 90, 77)
    # a ringed planet low on the right, and a horizon glow
    d.ellipse((230, 150, 330, 250), fill=(60, 30, 110)); d.ellipse((236, 150, 330, 244), fill=(90, 50, 150))
    d.ellipse((200, 186, 360, 206), outline=(255, 200, 120), width=2)
    return im.resize((640, 480), Image.NEAREST)        # (stored at half size, doubled on the screen)

def main():
    out = sys.argv[1]
    media = os.path.join(out, 'MEDIA')
    os.makedirs(media, exist_ok=True)
    prev = None
    if '--preview' in sys.argv:
        prev = sys.argv[sys.argv.index('--preview') + 1]; os.makedirs(prev, exist_ok=True)
    total = 0
    for t in THEMES:
        total += build_theme(t, out, media, prev)
    screen_file(os.path.join(out, 'PLUSBG.SYS'), plus_background(), syspal=True)
    print('Apex Plus! 97: %d themes, %d KB of sounds' % (len(THEMES), total // 1024))

if __name__ == '__main__':
    main()
