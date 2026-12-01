#!/usr/bin/env python3
"""mkassets.py - Apex97's pictures and fonts, all drawn here (no outside art):

  APEX97.RES   the fonts (from DejaVu Sans, Sans Bold and Sans Mono, drawn without smoothing), the icons
               (32 x 32 and 16 x 16, in Apex97's 256-colour palette), the Start button's mark and the
               Start menu's side banner
  LOGO.SYS     the picture while Apex97 starts (640 x 480, its own palette)
  LOGOS.SYS    "Please wait while your computer shuts down."
  LOGOW.SYS    "It's now safe to turn off your computer."
  LOGO8.SYS, LOGOS8.SYS, LOGOW8.SYS  the same three for an 800 x 600 screen (stretched for 1024 x 768)
  LOGO9.SYS, LOGOS9.SYS, LOGOW9.SYS  and for a 16:9 screen (1280 x 720)

  mkassets.py OUTDIR [--preview PNG]
"""
import math, os, struct, sys
from PIL import Image, ImageDraw, ImageFont
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import icons95

FONTS = '/usr/share/fonts/truetype/dejavu/'

# ------------------------------------------------------------------ the palette (as gfx.c makes it)
BASE16 = [(0,0,0),(128,0,0),(0,128,0),(128,128,0),(0,0,128),(128,0,128),(0,128,128),(192,192,192),
          (128,128,128),(255,0,0),(0,255,0),(255,255,0),(0,0,255),(255,0,255),(0,255,255),(255,255,255)]
PAL = list(BASE16)
for k in range(216): PAL.append((k // 36 * 51, k // 6 % 6 * 51, k % 6 * 51))
for k in range(22): PAL.append((8 + k * 11,) * 3)
PAL += [(0, 0, 0), (0, 0, 0)]
CLEAR = 255
icons95.PAL = PAL

def nearest(rgb):
    r, g, b = rgb[:3]
    best, bd = 0, 1 << 30
    for i, (pr, pg, pb) in enumerate(PAL[:254]):
        d = (pr - r) ** 2 * 3 + (pg - g) ** 2 * 4 + (pb - b) ** 2 * 2
        if d < bd: best, bd = i, d
    return best

_cache = {}
def quant(img):
    """an RGBA picture as palette indexes (255 where it's see-through)"""
    img = img.convert('RGBA')
    out = bytearray()
    for px in img.getdata():
        if px[3] < 128: out.append(CLEAR); continue
        k = px[:3]
        if k not in _cache: _cache[k] = nearest(k)
        out.append(_cache[k])
    return bytes(out)

# ------------------------------------------------------------------ the Apex mark (as ApexOS draws it)
BLUE, GREEN, GOLD, RED = (0x1E, 0x88, 0xE5), (0x3D, 0xB0, 0x4A), (0xF9, 0xB8, 0x1E), (0xEF, 0x45, 0x3A)
def mark(d, x, y, S, shadow=None):
    P = lambda pts: [(x + px * S, y + py * S) for px, py in pts]
    parts = [(P([(0.22, 0.66), (0.80, 0.585), (0.83, 0.70), (0.19, 0.78)]), GOLD),
             (P([(0.05, 0.95), (0.445, 0.20), (0.50, 0.31), (0.27, 0.95)]), BLUE),
             (P([(0.555, 0.20), (0.95, 0.95), (0.73, 0.95), (0.50, 0.31)]), GREEN),
             (P([(0.50, 0.00), (0.565, 0.095), (0.50, 0.19), (0.435, 0.095)]), RED)]
    if shadow:
        for poly, _ in parts: d.polygon([(px + shadow[0], py + shadow[1]) for px, py in poly], fill=shadow[2])
    for poly, c in parts: d.polygon(poly, fill=c)

# ------------------------------------------------------------------ icons
K, W, SIL, GRY, DGY = (0, 0, 0, 255), (255, 255, 255, 255), (192, 192, 192, 255), (128, 128, 128, 255), (64, 64, 64, 255)
YEL, DYEL = (255, 222, 96, 255), (190, 150, 40, 255)
NAVY, TEAL = (0, 0, 128, 255), (0, 128, 128, 255)

def canvas():
    im = Image.new('RGBA', (32, 32), (0, 0, 0, 0)); return im, ImageDraw.Draw(im)

def box3d(d, x0, y0, x1, y1, face=SIL):
    d.rectangle([x0, y0, x1, y1], fill=face, outline=K)
    d.line([x0 + 1, y0 + 1, x1 - 1, y0 + 1], fill=W); d.line([x0 + 1, y0 + 1, x0 + 1, y1 - 1], fill=W)
    d.line([x0 + 1, y1 - 1, x1 - 1, y1 - 1], fill=GRY); d.line([x1 - 1, y0 + 1, x1 - 1, y1 - 1], fill=GRY)

def monitor(d, x, y, w=24, h=18, screen=TEAL):
    box3d(d, x, y, x + w, y + h)
    d.rectangle([x + 3, y + 3, x + w - 3, y + h - 4], fill=screen, outline=GRY)
    d.rectangle([x + w // 2 - 4, y + h + 1, x + w // 2 + 4, y + h + 2], fill=GRY, outline=K)

def ico_computer():
    im, d = canvas()
    monitor(d, 4, 2)
    box3d(d, 2, 23, 29, 29)
    d.line([20, 26, 26, 26], fill=K); d.point([6, 26], fill=(0, 200, 0, 255))
    return im

def ico_bin(full=False):
    im, d = canvas()
    d.polygon([(7, 8), (25, 8), (23, 30), (9, 30)], fill=(150, 200, 150, 255), outline=K)
    for x in (11, 15, 19): d.line([x, 11, x + (1 if x > 15 else 0), 28], fill=(70, 130, 70, 255))
    d.rectangle([5, 5, 27, 8], fill=(120, 180, 120, 255), outline=K)
    d.rectangle([13, 2, 19, 5], fill=(120, 180, 120, 255), outline=K)
    if full:
        d.polygon([(8, 5), (14, 0), (20, 3), (25, 1), (24, 6)], fill=W, outline=K)
        d.line([12, 3, 18, 4], fill=GRY)
    return im

def ico_folder(open_=False):
    im, d = canvas()
    d.polygon([(2, 8), (12, 8), (14, 11), (29, 11), (29, 27), (2, 27)], fill=DYEL, outline=K)
    if open_:
        d.polygon([(5, 15), (31, 15), (28, 27), (2, 27)], fill=YEL, outline=K)
    else:
        d.rectangle([2, 12, 29, 27], fill=YEL, outline=K)
        d.line([3, 13, 28, 13], fill=(255, 245, 190, 255))
    return im

def ico_floppy():
    im, d = canvas()
    d.polygon([(4, 3), (26, 3), (29, 6), (29, 29), (4, 29)], fill=(40, 40, 40, 255), outline=K)
    d.rectangle([9, 3, 23, 12], fill=SIL, outline=K); d.rectangle([18, 5, 21, 10], fill=(40, 40, 40, 255))
    d.rectangle([7, 17, 26, 29], fill=W, outline=K)
    for y in (20, 23, 26): d.line([9, y, 24, y], fill=(120, 120, 220, 255))
    return im

def ico_harddisk():
    im, d = canvas()
    d.polygon([(2, 14), (8, 8), (30, 8), (30, 16), (24, 22), (2, 22)], fill=SIL, outline=K)
    d.polygon([(2, 14), (24, 14), (30, 8), (8, 8)], fill=(220, 220, 220, 255), outline=K)
    d.line([24, 14, 24, 22], fill=K)
    d.rectangle([4, 16, 21, 20], fill=(150, 150, 150, 255)); d.point([19, 18], fill=(0, 220, 0, 255)); d.point([20, 18], fill=(0, 220, 0, 255))
    return im

def page(d, fold=True):
    d.polygon([(6, 1), (20, 1), (26, 7), (26, 30), (6, 30)], fill=W, outline=K)
    if fold: d.polygon([(20, 1), (20, 7), (26, 7)], fill=SIL, outline=K)

def ico_doc():
    im, d = canvas(); page(d); return im

def ico_text():
    im, d = canvas(); page(d)
    for y in range(10, 28, 3): d.line([9, y, 23 if y % 2 else 19, y], fill=(90, 90, 90, 255))
    return im

def ico_app():
    im, d = canvas()
    d.rectangle([2, 5, 29, 27], fill=W, outline=K); d.rectangle([3, 6, 28, 9], fill=NAVY)
    d.rectangle([24, 7, 27, 8], fill=SIL)
    return im

def ico_bat():
    im, d = canvas()
    d.rectangle([2, 5, 29, 27], fill=SIL, outline=K); d.rectangle([3, 6, 28, 9], fill=NAVY)
    for y in (13, 17, 21): d.ellipse([20, y - 1, 25, y + 3], outline=K, fill=GRY)
    d.rectangle([6, 12, 15, 24], fill=K); d.text((7, 12), '>', fill=W)
    return im

def ico_image():
    im, d = canvas()
    d.rectangle([2, 4, 29, 27], fill=(110, 190, 255, 255), outline=K)
    d.polygon([(3, 26), (12, 14), (19, 22), (23, 18), (28, 26)], fill=(40, 150, 60, 255))
    d.ellipse([20, 7, 26, 13], fill=(255, 230, 0, 255))
    return im

def ico_notepad():
    im, d = canvas()
    d.rectangle([5, 4, 26, 30], fill=W, outline=K)
    for y in range(9, 29, 3): d.line([7, y, 24, y], fill=(130, 160, 230, 255))
    for x in range(7, 26, 4): d.ellipse([x, 1, x + 2, 6], outline=K, fill=SIL)
    d.line([9, 1, 9, 1], fill=K)
    return im

def ico_paint():
    im, d = canvas()
    d.ellipse([2, 6, 28, 28], fill=(225, 195, 140, 255), outline=K)
    d.ellipse([17, 18, 23, 24], fill=(0, 0, 0, 0), outline=K)
    for (x, y), c in zip([(7, 11), (13, 9), (19, 10), (7, 18)], [(220, 30, 30, 255), (30, 90, 220, 255), (30, 170, 40, 255), (250, 210, 0, 255)]):
        d.ellipse([x, y, x + 4, y + 4], fill=c)
    d.line([18, 3, 30, 15], fill=(150, 90, 40, 255), width=3); d.polygon([(29, 13), (31, 15), (28, 17)], fill=K)
    return im

def ico_calc():
    im, d = canvas()
    box3d(d, 5, 1, 26, 30)
    d.rectangle([8, 4, 23, 9], fill=(170, 210, 170, 255), outline=K)
    for r in range(4):
        for c in range(3):
            x, y = 8 + c * 6, 12 + r * 4
            d.rectangle([x, y, x + 3, y + 2], fill=(255, 255, 255, 255) if c < 2 else (220, 60, 60, 255), outline=K)
    return im

def ico_mines():
    im, d = canvas()
    d.ellipse([6, 6, 25, 25], fill=K)
    for a in range(0, 360, 45):
        x, y = 15.5 + 14 * math.cos(math.radians(a)), 15.5 + 14 * math.sin(math.radians(a))
        d.line([15.5, 15.5, x, y], fill=K, width=2)
    d.rectangle([10, 10, 13, 13], fill=W)
    return im

def ico_dos():
    im, d = canvas()
    d.rectangle([1, 4, 30, 28], fill=SIL, outline=K); d.rectangle([2, 5, 29, 8], fill=NAVY)
    d.rectangle([3, 10, 28, 26], fill=K)
    f = ImageFont.truetype(FONTS + 'DejaVuSansMono-Bold.ttf', 9)
    d.fontmode = '1'; d.text((4, 11), 'C:\\>', fill=SIL, font=f); d.rectangle([22, 21, 26, 22], fill=SIL)
    return im

def ico_cpanel():
    im, d = canvas()
    d.rectangle([3, 4, 28, 28], fill=(230, 230, 230, 255), outline=K)
    d.rectangle([6, 8, 15, 17], fill=(60, 120, 220, 255), outline=K); d.rectangle([17, 8, 25, 13], fill=(220, 60, 60, 255), outline=K)
    d.ellipse([17, 16, 25, 24], fill=(250, 200, 30, 255), outline=K); d.rectangle([6, 20, 15, 25], fill=(60, 170, 70, 255), outline=K)
    return im

def ico_display():
    im, d = canvas(); monitor(d, 3, 4, 26, 20, screen=(60, 120, 220, 255))
    d.rectangle([7, 8, 14, 13], fill=W); return im

def ico_mouse():
    im, d = canvas()
    d.ellipse([8, 8, 23, 30], fill=(230, 230, 230, 255), outline=K); d.line([8, 17, 23, 17], fill=K); d.line([15, 8, 15, 17], fill=K)
    d.line([15, 8, 15, 3], fill=K); d.line([15, 3, 22, 1], fill=K)
    return im

def ico_clock():
    im, d = canvas()
    d.ellipse([3, 3, 28, 28], fill=W, outline=K); d.ellipse([4, 4, 27, 27], outline=GRY)
    d.line([15.5, 15.5, 15.5, 7], fill=K, width=2); d.line([15.5, 15.5, 22, 18], fill=K, width=2)
    for a in range(0, 360, 30):
        x, y = 15.5 + 10 * math.cos(math.radians(a)), 15.5 + 10 * math.sin(math.radians(a)); d.point([x, y], fill=NAVY)
    return im

def ico_system():
    im, d = canvas(); monitor(d, 5, 2, 22, 16); box3d(d, 2, 21, 29, 28)
    d.ellipse([20, 13, 30, 23], fill=(250, 200, 30, 255), outline=K); d.text((23, 13), 'i', fill=K)
    return im

def ico_explorer():
    im = ico_folder(False); d = ImageDraw.Draw(im)
    d.ellipse([14, 14, 25, 25], fill=(180, 220, 255, 255), outline=K); d.line([24, 24, 30, 30], fill=K, width=3)
    return im

def round_sign(color, text, tri=False):
    im, d = canvas()
    if tri: d.polygon([(16, 2), (30, 28), (2, 28)], fill=color, outline=K)
    else: d.ellipse([2, 2, 29, 29], fill=color, outline=K)
    f = ImageFont.truetype(FONTS + 'DejaVuSerif-Bold.ttf' if text == 'i' else FONTS + 'DejaVuSans-Bold.ttf', 18)
    d.fontmode = '1'
    tw = d.textlength(text, font=f)
    d.text((16 - tw / 2, 4 if not tri else 8), text, fill=W if not tri else K, font=f)
    return im

def ico_help():
    im = round_sign((40, 110, 220, 255), '?'); return im

def ico_run():
    im, d = canvas()
    d.rectangle([3, 8, 26, 27], fill=SIL, outline=K); d.rectangle([4, 9, 25, 12], fill=NAVY)
    d.polygon([(14, 16), (24, 16), (24, 12), (31, 19), (24, 26), (24, 22), (14, 22)], fill=(40, 170, 60, 255), outline=K)
    return im

def ico_shutdown():
    im, d = canvas()
    monitor(d, 4, 4, 24, 18, screen=(20, 20, 20, 255))
    d.arc([10, 7, 21, 18], 300, 240, fill=(240, 80, 60, 255), width=2); d.line([15.5, 6, 15.5, 12], fill=(240, 80, 60, 255), width=2)
    return im

def ico_programs():
    im = ico_folder(False); d = ImageDraw.Draw(im)
    d.rectangle([10, 15, 22, 24], fill=W, outline=K); d.rectangle([11, 16, 21, 17], fill=NAVY); return im

def ico_documents():
    im = ico_folder(False); d = ImageDraw.Draw(im)
    d.polygon([(11, 6), (21, 6), (21, 20), (11, 20)], fill=W, outline=K)
    for y in (9, 12, 15): d.line([13, y, 19, y], fill=GRY)
    d.rectangle([2, 14, 29, 27], fill=YEL, outline=K); return im

def ico_settings():
    im, d = canvas()
    d.rectangle([2, 5, 22, 25], fill=SIL, outline=K)
    d.ellipse([12, 12, 30, 30], fill=GRY, outline=K); d.ellipse([18, 18, 24, 24], fill=SIL, outline=K)
    for a in range(0, 360, 45):
        x, y = 21 + 9 * math.cos(math.radians(a)), 21 + 9 * math.sin(math.radians(a)); d.rectangle([x - 1, y - 1, x + 1, y + 1], fill=GRY, outline=K)
    return im

def ico_find():
    im, d = canvas()
    page(d)
    d.ellipse([8, 8, 21, 21], fill=(180, 220, 255, 255), outline=K, width=2); d.line([20, 20, 28, 28], fill=K, width=3)
    return im

def ico_solitaire():
    im, d = canvas()
    for i, (x, y) in enumerate([(3, 6), (9, 3)]):
        d.rectangle([x, y, x + 17, y + 24], fill=W if i else (40, 80, 200, 255), outline=K)
    d.polygon([(17, 9), (21, 14), (17, 19), (13, 14)], fill=(220, 30, 30, 255))
    return im

def ico_sound():
    im, d = canvas()
    d.polygon([(4, 12), (10, 12), (17, 5), (17, 27), (10, 20), (4, 20)], fill=SIL, outline=K)
    for r in (5, 9): d.arc([17 - r, 16 - r * 1.3, 17 + r * 1.2, 16 + r * 1.3], 300, 60, fill=K, width=2)
    return im

def ico_keyboard():
    im, d = canvas()
    d.polygon([(1, 12), (27, 12), (31, 24), (5, 24)], fill=SIL, outline=K)
    for r in range(3):
        for c in range(7): d.rectangle([5 + c * 3 + r, 14 + r * 3, 6 + c * 3 + r, 15 + r * 3], fill=W)
    return im

ICONS = [ico_computer, ico_bin, lambda: ico_bin(True), ico_folder, lambda: ico_folder(True), ico_floppy, ico_harddisk,
         ico_doc, ico_text, ico_app, ico_bat, ico_image, ico_notepad, ico_paint, ico_calc, ico_mines, ico_dos,
         ico_cpanel, ico_display, ico_mouse, ico_clock, ico_system, ico_explorer, ico_help, ico_run, ico_shutdown,
         ico_programs, ico_documents, ico_settings, ico_find,
         lambda: round_sign((255, 255, 255, 255), 'i') if False else round_sign((40, 110, 220, 255), 'i'),
         lambda: round_sign((255, 210, 0, 255), '!', tri=True), lambda: round_sign((210, 30, 30, 255), 'X'),
         lambda: round_sign((40, 110, 220, 255), '?'), ico_solitaire, ico_sound, ico_keyboard]

def small(im32):
    """16 x 16: the 32 x 32 one halved (an averaged colour where at least half is solid)"""
    big = im32.convert('RGBA')
    out = Image.new('RGBA', (16, 16))
    for y in range(16):
        for x in range(16):
            px = [big.getpixel((x * 2 + i, y * 2 + j)) for i in range(2) for j in range(2)]
            solid = [p for p in px if p[3] >= 128]
            if len(solid) < 2: out.putpixel((x, y), (0, 0, 0, 0)); continue
            # a black edge pixel wins, so outlines stay
            if any(p[:3] == (0, 0, 0) for p in solid) and len(solid) < 4: out.putpixel((x, y), (0, 0, 0, 255)); continue
            out.putpixel((x, y), tuple(sum(p[k] for p in solid) // len(solid) for k in range(3)) + (255,))
    return out

# ------------------------------------------------------------------ fonts
def font(path, size, first=32, last=255, fixed=False):
    f = ImageFont.truetype(path, size)
    asc, desc = f.getmetrics()
    height = asc + desc
    widths, data = [0] * 256, [b''] * 256
    for ch in range(first, last + 1):
        c = bytes([ch]).decode('cp1252', errors='replace')
        if c == '\ufffd' or (0x80 <= ch < 0xA0 and ch not in (0x80, 0x85, 0x91, 0x92, 0x93, 0x94, 0x96, 0x97, 0x99)): continue
        w = int(round(f.getlength(c)))
        if fixed: w = int(round(f.getlength('M')))
        if w <= 0: continue
        im = Image.new('1', (w + 4, height), 0)
        d = ImageDraw.Draw(im); d.fontmode = '1'
        d.text((0, 0), c, font=f, fill=1)
        bpr = (w + 7) // 8
        rows = bytearray()
        for y in range(height):
            row = bytearray(bpr)
            for x in range(w):
                if im.getpixel((x, y)): row[x >> 3] |= 0x80 >> (x & 7)
            rows += row
        widths[ch], data[ch] = w, bytes(rows)
    widths[9] = widths[32] * 4 if not fixed else widths[32]
    return height, asc, widths, data

def font_chunk(fid, spec):
    height, asc, widths, data = spec
    offsets, blob = [], b''
    for ch in range(256):
        offsets.append(len(blob)); blob += data[ch]
    body = struct.pack('<HH', height, asc) + bytes(widths) + struct.pack('<256H', *offsets) + blob
    return struct.pack('<HHI', 1, fid, len(body)) + body

# ------------------------------------------------------------------ pictures: RLE (count, value)
def rle(pix):
    out, i, n = bytearray(), 0, len(pix)
    while i < n:
        j = i
        while j < n and j - i < 255 and pix[j] == pix[i]: j += 1
        out += bytes([j - i, pix[i]]); i = j
    return bytes(out)

def pic_chunk(kind, pid, w, h, pix):
    body = struct.pack('<HH', w, h) + rle(pix)
    return struct.pack('<HHI', kind, pid, len(body)) + body

# ------------------------------------------------------------------ the start and shut-down screens (own palettes)
def lzss(data):
    """LZSS: a flag byte per 8 items; a set bit is a literal byte, a clear bit two bytes:
       12 bits back (1..4095) and 4 bits of length (3..18)"""
    out, i, n = bytearray(), 0, len(data)
    heads = {}
    while i < n:
        flags, group, fpos = 0, bytearray(), len(out)
        out.append(0)
        for bit in range(8):
            if i >= n: break
            best_len, best_off = 0, 0
            if i + 3 <= n:
                key = bytes(data[i:i + 3])
                for j in reversed(heads.get(key, [])[-48:]):
                    if i - j > 4095: break
                    l = 3
                    while l < 18 and i + l < n and data[j + l] == data[i + l]: l += 1
                    if l > best_len: best_len, best_off = l, i - j
                    if l == 18: break
            if best_len >= 3:
                group += bytes([best_off & 0xFF, ((best_off >> 8) << 4) | (best_len - 3)])
                step = best_len
            else:
                flags |= 1 << bit; group.append(data[i]); step = 1
            for k in range(step):
                if i + k + 3 <= n: heads.setdefault(bytes(data[i + k:i + k + 3]), []).append(i + k)
            i += step
        out[fpos] = flags
        out += group
    return bytes(out)

def screen_file(path, img, bar=False, syspal=False):
    """A97LOGO2: W, H (as stored), how much the screen doubles it, the palette, then the pixels
       LZSS-packed; bar: the bottom strip moves (palette 240-255)"""
    img = img.convert('RGB')
    scale = 1
    # a doubled picture (each pixel 2 x 2) is stored at half size
    small_ = img.resize((img.width // 2, img.height // 2), Image.NEAREST)
    if small_.resize(img.size, Image.NEAREST).tobytes() == img.tobytes(): img, scale = small_, 2
    if syspal:     # drawn in Apex97's own palette (a picture behind windows): no palette of its own
        px = bytearray(quant(img.convert('RGBA')))
        pal = [c for rgb in PAL for c in rgb]
    else:
        q = img.quantize(colors=240, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
        pal = q.getpalette()[:240 * 3]
        pal += [0] * (240 * 3 - len(pal)) + [0] * (16 * 3)
        px = bytearray(q.tobytes())
    if bar:
        for k in range(16):     # a moving band of the Apex colours
            t = k / 16
            cols = [BLUE, GREEN, GOLD, RED]
            a, b = cols[int(t * 4) % 4], cols[(int(t * 4) + 1) % 4]
            f = t * 4 - int(t * 4)
            pal[(240 + k) * 3:(241 + k) * 3] = [int(a[i] + (b[i] - a[i]) * f) for i in range(3)]
    w, h = img.size
    if bar:
        for y in range(h - 8 // scale, h):
            for x in range(w): px[y * w + x] = 240 + (x * scale * 16 // 160) % 16
    out = bytearray(b'A97LOGO2' + struct.pack('<HHBB', w, h, scale, (1 if bar else 0) | (2 if syspal else 0)) + bytes(pal))
    out += lzss(px)
    open(path, 'wb').write(out)

BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]

def dither(img, levels=6):
    """ordered (Bayer) dithering onto a levels^3 colour cube: the look of a 256-colour 1990s screen"""
    img = img.convert('RGB')
    w, h = img.size
    px = img.load()
    out = Image.new('RGB', (w, h))
    po = out.load()
    step = 255 / (levels - 1)
    for y in range(h):
        for x in range(w):
            t = (BAYER[y & 3][x & 3] + 0.5) / 16 - 0.5
            po[x, y] = tuple(int(min(levels - 1, max(0, round(c / step + t))) * step) for c in px[x, y])
    return out

def neon_background(W_, H_, seed=97):
    """the 1990s computer look: big soft airbrushed blobs of bright colour, blended, with streaks"""
    from PIL import ImageFilter
    import random
    rnd = random.Random(seed)
    img = Image.new('RGB', (W_, H_), (40, 140, 255))
    d = ImageDraw.Draw(img)
    cols = [(0, 120, 255), (0, 220, 255), (255, 60, 200), (255, 240, 60), (60, 230, 120), (255, 150, 40), (150, 80, 255), (255, 255, 255)]
    for _ in range(30):     # cool colours to the left, warm to the right
        x, y, r = rnd.randrange(-40, W_ + 40), rnd.randrange(-40, H_ + 40), rnd.randrange(30, 110)
        left = x < W_ * 0.5
        pool = [cols[0], cols[1], cols[1], cols[6], cols[4]] if left else [cols[2], cols[3], cols[5], cols[2], cols[1]]
        d.ellipse([x - r, y - r * 0.7, x + r, y + r * 0.7], fill=rnd.choice(pool))
    for _ in range(14):                         # airbrush streaks, mostly diagonal
        x, y = rnd.randrange(W_), rnd.randrange(H_)
        dx, dy = rnd.randrange(60, 200), rnd.randrange(-60, 60)
        d.line([x, y, x + dx, y + dy], fill=rnd.choice(cols), width=rnd.randrange(6, 20))
    img = img.filter(ImageFilter.GaussianBlur(14))
    # a little grain, as a scanned airbrush picture had
    px = img.load()
    for _ in range(W_ * H_ // 6):
        x, y = rnd.randrange(W_), rnd.randrange(H_)
        r, g, b = px[x, y]; k = rnd.randrange(-24, 25)
        px[x, y] = (max(0, min(255, r + k)), max(0, min(255, g + k)), max(0, min(255, b + k)))
    return img

def boot_logo(W2=320, H2=240):
    """drawn at 320 x 240 (made W2 x H2: 400 x 300 for the 800 x 600 screen), dithered, then doubled:
       Apex97's start-up screen in the 1990s computer style"""
    from PIL import ImageFilter
    W_, H_ = 320, 240
    img = neon_background(W_, H_)
    # a white glow behind the mark
    glow = Image.new('L', (W_, H_), 0)
    ImageDraw.Draw(glow).ellipse([W_ // 2 - 30, 4, W_ // 2 + 110, 140], fill=255)
    glow = glow.filter(ImageFilter.GaussianBlur(20))
    img = Image.composite(Image.new('RGB', (W_, H_), (255, 255, 255)), img, glow)
    d = ImageDraw.Draw(img)
    # the mark, big and tilted a little, with a black outline and motion streaks behind it
    mk = Image.new('RGBA', (400, 400), (0, 0, 0, 0))
    md = ImageDraw.Draw(mk)
    for o in [(-6, 0), (6, 0), (0, -6), (0, 6), (-4, -4), (4, 4), (-4, 4), (4, -4)]:
        mark(md, 40 + o[0], 40 + o[1], 320, shadow=None)
    px = mk.load()
    for y in range(400):
        for x in range(400):
            if px[x, y][3]: px[x, y] = (0, 0, 0, 255)
    mark(md, 40, 40, 320)
    mk = mk.rotate(-8, resample=Image.BICUBIC, expand=False).resize((136, 136), Image.LANCZOS)
    mx, my = W_ // 2 - 4, 2
    trail = [(255, 120, 40), (40, 160, 255), (40, 200, 90), (255, 210, 40)]
    for row in range(4):                        # a trail of diamonds, smaller and fewer away from the mark
        for k in range(7 - row):
            sz = 7 - k
            cx, cy = mx + 18 - k * 15 - row * 4, my + 46 + row * 16 + k * 2
            if sz < 2: continue
            d.polygon([(cx, cy - sz), (cx + sz, cy), (cx, cy + sz), (cx - sz, cy)], fill=(0, 0, 0))
            d.polygon([(cx, cy - sz + 2), (cx + sz - 2, cy), (cx, cy + sz - 2), (cx - sz + 2, cy)], fill=trail[(row + k) % 4])
    img.paste(mk, (mx, my), mk)
    # the name: a heavy "Apex" and a thin, tall "97"
    heavy = ImageFont.truetype(FONTS + 'DejaVuSans-Bold.ttf', 52)
    thin = ImageFont.truetype(FONTS + 'DejaVuSans-ExtraLight.ttf', 64)
    sub = ImageFont.truetype(FONTS + 'DejaVuSans.ttf', 11)
    # "Apex" and "97" close together, the pair centred under the mark's side of the screen
    ax = 40
    d.text((ax, 140), 'Apex', font=heavy, fill=(0, 0, 0), stroke_width=2, stroke_fill=(0, 0, 0))
    d.text((ax + 158, 126), '97', font=thin, fill=(0, 0, 0), stroke_width=2, stroke_fill=(0, 0, 0))
    d.text((ax + 8, 204), 'on APEX-DOS  -  Version 4.0', font=sub, fill=(0, 0, 0))
    if (W2, H2) != (W_, H_): img = img.resize((W2, H2), Image.LANCZOS)
    img = dither(img)
    return img.resize((W2 * 2, H2 * 2), Image.NEAREST)

def shut_screen(lines, color, bg=(0, 0, 0), W_=320, H_=240):
    """drawn W_ x H_ and doubled (320 x 240 for 640 x 480, 400 x 300 for 800 x 600, 640 x 360 for 1280 x 720)"""
    k = min(W_ / 320, H_ / 240)
    img = Image.new('RGB', (W_, H_), bg)
    d = ImageDraw.Draw(img)
    if bg != (0, 0, 0):
        for y in range(H_):
            t = y / H_; d.line([0, y, W_, y], fill=(int(bg[0] * (1 - t * 0.5)), int(bg[1] * (1 - t * 0.3)), int(bg[2] + (60 * t))))
    d.fontmode = '1'
    f = ImageFont.truetype(FONTS + 'DejaVuSans-Bold.ttf', round(16 * k))
    y = round((112 - len(lines) * 10) * k)
    for line in lines:
        tw = d.textlength(line, font=f)
        d.text(((W_ - tw) / 2 + 2, y + 2), line, font=f, fill=(0, 0, 0)); d.text(((W_ - tw) / 2, y), line, font=f, fill=color); y += round(22 * k)
    ms = round(30 * k)
    mark(d, (W_ - ms) // 2, round(34 * k), ms, shadow=(2, 2, (0, 0, 0)))
    return dither(img).resize((W_ * 2, H_ * 2), Image.NEAREST)

def setup_background():
    """Setup's backdrop (320 x 240, shown doubled): a dark blue, dithered, with faint Apex marks drifting
       across. Setup writes "Apex97 Setup" over it itself."""
    from PIL import ImageFilter
    import random
    W_, H_ = 320, 240
    img = Image.new('RGB', (W_, H_))
    d = ImageDraw.Draw(img)
    for y in range(H_):
        t = y / H_
        d.line([0, y, W_, y], fill=(int(0 + 10 * t), int(10 + 20 * t), int(120 - 40 * t)))
    shapes = Image.new('RGBA', (W_, H_), (0, 0, 0, 0))
    sd = ImageDraw.Draw(shapes)
    rnd = random.Random(95)
    for _ in range(18):        # big faint marks, like a blurred photograph behind glass
        x, y, sz = rnd.randrange(-40, W_), rnd.randrange(20, H_), rnd.randrange(30, 100)
        P = lambda pts: [(x + px * sz, y + py * sz) for px, py in pts]
        c = (30, 70, 200, 120) if rnd.random() < 0.5 else (10, 30, 120, 160)
        sd.polygon(P([(0.05, 0.95), (0.445, 0.20), (0.50, 0.31), (0.27, 0.95)]), fill=c)
        sd.polygon(P([(0.555, 0.20), (0.95, 0.95), (0.73, 0.95), (0.50, 0.31)]), fill=c)
    shapes = shapes.filter(ImageFilter.GaussianBlur(1.5))
    img.paste(shapes, (0, 0), shapes)
    return dither(img, 6).resize((640, 480), Image.NEAREST)

def wizard_art():
    """the picture down the left of Setup's pages (150 x 250): a computer, disks going in"""
    W_, H_ = 150, 250
    im = Image.new('RGBA', (W_, H_), (0, 128, 128, 255))
    d = ImageDraw.Draw(im)
    big = icons95.make(0, 32).resize((96, 96), Image.NEAREST)
    im.paste(big, (28, 18), big)
    fl = icons95.make(5, 32)
    for i, (x, y) in enumerate([(14, 132), (52, 150), (92, 136), (30, 182), (76, 196)]):
        im.paste(fl, (x, y), fl)
    d.line([62, 128, 70, 110], fill=(255, 255, 255, 255), width=2)
    d.polygon([(66, 104), (76, 108), (70, 114)], fill=(255, 255, 255, 255))
    mk = Image.new('RGBA', (60, 60), (0, 0, 0, 0)); mark(ImageDraw.Draw(mk), 2, 2, 56)
    mk = mk.resize((22, 22), Image.LANCZOS)
    im.paste(mk, (59, 38), mk)
    return im

def banner():
    """the Start menu's side banner: 'Apex97' up its length (22 x 300)"""
    img = Image.new('RGB', (300, 22), (128, 128, 128))
    d = ImageDraw.Draw(img)
    for x in range(300):
        t = x / 300; d.line([x, 0, x, 22], fill=(int(0 + 60 * t), int(0 + 60 * t), int(128 + 40 * t)))
    f = ImageFont.truetype(FONTS + 'DejaVuSans-Bold.ttf', 17); f2 = ImageFont.truetype(FONTS + 'DejaVuSans.ttf', 17)
    d.fontmode = '1'
    d.text((8, 0), 'Apex', font=f, fill=(255, 255, 255)); d.text((8 + d.textlength('Apex', font=f) + 1, 0), '97', font=f2, fill=(220, 220, 220))
    return img.rotate(90, expand=True)

def start_mark():
    im = Image.new('RGBA', (64, 64), (0, 0, 0, 0))
    mark(ImageDraw.Draw(im), 2, 2, 60)
    return im.resize((16, 16), Image.LANCZOS)

LARGE_LAST = 41        # (ICO_SAVER: the Apex97 icons, any of which the desktop's own can be changed to)

def main():
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    res = bytearray(b'A97RES01')
    res += font_chunk(0, font(FONTS + 'DejaVuSans.ttf', 11))
    res += font_chunk(1, font(FONTS + 'DejaVuSans-Bold.ttf', 11))
    res += font_chunk(2, font(FONTS + 'DejaVuSansMono.ttf', 12, fixed=True))
    res += font_chunk(3, font(FONTS + 'DejaVuSerif-Bold.ttf', 19, first=32, last=126))      # Setup's headings
    res += font_chunk(4, font(FONTS + 'DejaVuSerif.ttf', 18, first=32, last=126))           # its title (drawn twice the size)
    previews = []
    for i in range(len(icons95.ICONS)):        # the icons: tools/icons95.py
        # (kinds 2, 3: in the standard 16 colours; 6, 7: in all 256, which Apex Plus! 97 can turn on;
        # 8: 48 x 48 in 256, Plus!'s large icons - the ones the desktop can show)
        res += pic_chunk(2, i, 32, 32, quant(icons95.make(i, 32, True)))
        res += pic_chunk(3, i, 16, 16, quant(icons95.make(i, 16, True)))
        res += pic_chunk(6, i, 32, 32, quant(icons95.make(i, 32)))
        res += pic_chunk(7, i, 16, 16, quant(icons95.make(i, 16)))
        if i <= LARGE_LAST: res += pic_chunk(8, i, 48, 48, quant(icons95.make(i, 48)))
        previews.append((icons95.make(i, 32), icons95.make(i, 16, True)))
    sm = start_mark()
    res += pic_chunk(4, 0, 16, 16, quant(sm))
    bn = banner()
    res += pic_chunk(4, 1, bn.width, bn.height, quant(bn.convert('RGBA')))
    wz = wizard_art()
    res += pic_chunk(4, 2, wz.width, wz.height, quant(wz))
    open(os.path.join(out, 'APEX97.RES'), 'wb').write(res)
    screen_file(os.path.join(out, 'SETUPBG.SYS'), setup_background(), syspal=True)
    screen_file(os.path.join(out, 'LOGO.SYS'), boot_logo(), bar=True)
    screen_file(os.path.join(out, 'LOGOS.SYS'), shut_screen(['Please wait while your computer', 'shuts down.'], (255, 255, 255), (8, 30, 90)))
    screen_file(os.path.join(out, 'LOGOW.SYS'), shut_screen(["It's now safe to turn off", 'your computer.'], (255, 160, 40)))
    # the same, filling an 800 x 600 screen
    screen_file(os.path.join(out, 'LOGO8.SYS'), boot_logo(400, 300), bar=True)
    screen_file(os.path.join(out, 'LOGOS8.SYS'), shut_screen(['Please wait while your computer', 'shuts down.'], (255, 255, 255), (8, 30, 90), 400, 300))
    screen_file(os.path.join(out, 'LOGOW8.SYS'), shut_screen(["It's now safe to turn off", 'your computer.'], (255, 160, 40), (0, 0, 0), 400, 300))
    # and for a 16:9 screen (1280 x 720)
    screen_file(os.path.join(out, 'LOGO9.SYS'), boot_logo(640, 360), bar=True)
    screen_file(os.path.join(out, 'LOGOS9.SYS'), shut_screen(['Please wait while your computer', 'shuts down.'], (255, 255, 255), (8, 30, 90), 640, 360))
    screen_file(os.path.join(out, 'LOGOW9.SYS'), shut_screen(["It's now safe to turn off", 'your computer.'], (255, 160, 40), (0, 0, 0), 640, 360))
    if '--preview' in sys.argv:
        p = Image.new('RGB', (len(previews) * 36, 60), (0, 128, 128))
        for i, (a, b) in enumerate(previews):
            p.paste(a, (i * 36 + 2, 2), a); p.paste(b, (i * 36 + 10, 40), b)
        p.resize((p.width * 2, p.height * 2), Image.NEAREST).save(sys.argv[sys.argv.index('--preview') + 1])
        boot_logo().save(sys.argv[sys.argv.index('--preview') + 1].replace('.png', '_logo.png'))
        sb = setup_background(); sb.paste(wizard_art(), (60, 90)); sb.save(sys.argv[sys.argv.index('--preview') + 1].replace('.png', '_setup.png'))
    print('APEX97.RES: %d bytes' % len(res))

if __name__ == '__main__':
    main()
