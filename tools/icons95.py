"""icons95.py - Apex97's icons, in the style of the mid-1990s: things seen a little from above and to the
side, lit from the top left, shaded faces and soft gradients, a dark outline, the colours dithered into
the 256-colour palette. All drawn here.

Each icon is drawn four times over (128 x 128, coordinates in 32ths), with smooth shading; then it's
brought down to 32 x 32 (and 16 x 16), given its outline and dithered into Apex97's palette.
Some icons add a few exact pixels afterwards (the C:\\> of the DOS prompt), which wouldn't survive
being shrunk.
"""
import math
from PIL import Image, ImageDraw, ImageFont, ImageFilter, ImageChops

S = 4                       # the drawing scale
N = 32 * S
FONTS = '/usr/share/fonts/truetype/dejavu/'
PAL = None                  # set by mkassets: the palette to dither to

# ------------------------------------------------------------------ colours
def mix(a, b, t): return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3)) + (255,)
def lit(c, k): return tuple(max(0, min(255, int(v + (255 - v) * k))) for v in c[:3]) + (255,)     # towards white
def dim(c, k): return tuple(max(0, int(v * (1 - k))) for v in c[:3]) + (255,)                       # towards black
def rgb(*c): return tuple(c) + (255,)

BLACK = rgb(0, 0, 0); WHITE = rgb(255, 255, 255)
BEIGE = rgb(222, 216, 198); STEEL = rgb(192, 196, 204); YELLOW = rgb(255, 214, 80)
NAVY = rgb(0, 0, 128); BLUE = rgb(30, 90, 220); TEAL = rgb(0, 128, 128)

# ------------------------------------------------------------------ drawing at 4x
def new(): return Image.new('RGBA', (N, N), (0, 0, 0, 0))
def P(pts): return [(x * S, y * S) for x, y in pts]
def R(b): return [b[0] * S, b[1] * S, b[2] * S - 1, b[3] * S - 1]

def mask_poly(pts):
    m = Image.new('L', (N, N), 0); ImageDraw.Draw(m).polygon(P(pts), fill=255); return m
def mask_ellipse(b):
    m = Image.new('L', (N, N), 0); ImageDraw.Draw(m).ellipse(R(b), fill=255); return m

def gradient(c1, c2, x0, y0, x1, y1):
    """a layer: c1 at (x0, y0) going to c2 at (x1, y1)"""
    g = Image.new('RGBA', (N, N))
    px = g.load()
    dx, dy = (x1 - x0) * S, (y1 - y0) * S
    L = dx * dx + dy * dy or 1
    for y in range(N):
        for x in range(N):
            t = ((x - x0 * S) * dx + (y - y0 * S) * dy) / L
            px[x, y] = mix(c1, c2, max(0.0, min(1.0, t)))
    return g

_gcache = {}
def fill(im, mask, c1, c2=None, a=(0, 0), b=(0, 32)):
    if c2 is None: layer = Image.new('RGBA', (N, N), c1)
    else:
        key = (c1, c2, a, b)
        if key not in _gcache: _gcache[key] = gradient(c1, c2, a[0], a[1], b[0], b[1])
        layer = _gcache[key]
    im.paste(layer, (0, 0), mask)

def poly(im, pts, c1, c2=None, a=(0, 0), b=(0, 32), edge=None, w=1.0):
    fill(im, mask_poly(pts), c1, c2, a, b)
    if edge: ImageDraw.Draw(im).line(P(list(pts) + [pts[0]]), fill=edge, width=max(1, int(w * S)), joint='curve')

def ellipse(im, box, c1, c2=None, a=(0, 0), b=(0, 32), edge=None, w=1.0):
    fill(im, mask_ellipse(box), c1, c2, a, b)
    if edge: ImageDraw.Draw(im).ellipse(R(box), outline=edge, width=max(1, int(w * S)))

def sphere(im, cx, cy, r, c, hi=0.75):
    """a ball, lit from the top left"""
    m = mask_ellipse((cx - r, cy - r, cx + r, cy + r))
    g = Image.new('RGBA', (N, N))
    px = g.load()
    hx, hy = (cx - r * 0.4) * S, (cy - r * 0.45) * S
    for y in range(int((cy - r) * S), int((cy + r) * S) + 1):
        for x in range(int((cx - r) * S), int((cx + r) * S) + 1):
            if not (0 <= x < N and 0 <= y < N): continue
            d = math.hypot(x - hx, y - hy) / (2 * r * S)
            k = max(0.0, 1 - d * 1.35)
            base = dim(c, min(0.55, d * 0.6))
            px[x, y] = lit(base, k * k * hi)
    im.paste(g, (0, 0), m)

def line(im, pts, c, w=1.0):
    ImageDraw.Draw(im).line(P(pts), fill=c, width=max(1, int(w * S)), joint='curve')

def text(im, x, y, s, c, size, bold=True, serif=False):
    f = ImageFont.truetype(FONTS + ('DejaVuSerif-Bold.ttf' if serif else 'DejaVuSans-Bold.ttf' if bold else 'DejaVuSans.ttf'), int(size * S))
    d = ImageDraw.Draw(im)
    bb = d.textbbox((0, 0), s, font=f)
    d.text((x * S - (bb[0] + bb[2]) / 2, y * S - (bb[1] + bb[3]) / 2), s, font=f, fill=c)

def box(im, x, y, w, h, dx, dy, front, top=None, side=None, grad=True):
    """a block seen from the front, a little from above and the right: front face, top, right side"""
    top = top or lit(front, 0.35); side = side or dim(front, 0.35)
    poly(im, [(x, y), (x + dx, y - dy), (x + w + dx, y - dy), (x + w, y)], top, lit(top, 0.2), (x, y - dy), (x + w, y))
    poly(im, [(x + w, y), (x + w + dx, y - dy), (x + w + dx, y + h - dy), (x + w, y + h)], side, dim(side, 0.2), (x + w, y), (x + w, y + h))
    if grad: poly(im, [(x, y), (x + w, y), (x + w, y + h), (x, y + h)], lit(front, 0.15), dim(front, 0.12), (x, y), (x + w, y + h))
    else: poly(im, [(x, y), (x + w, y), (x + w, y + h), (x, y + h)], front)
    line(im, [(x + 0.5, y + h - 0.5), (x + 0.5, y + 0.5), (x + w - 0.5, y + 0.5)], lit(front, 0.6), 0.5)       # the lit edge

def page(im, x0, y0, x1, y1, fold=5, color=WHITE):
    """a sheet of paper, its top right corner folded down"""
    poly(im, [(x0 + 1, y0 + 1), (x1 - fold + 1, y0 + 1), (x1 + 1, y0 + fold + 1), (x1 + 1, y1 + 1), (x0 + 1, y1 + 1)], rgb(90, 90, 90))    # its shadow
    poly(im, [(x0, y0), (x1 - fold, y0), (x1, y0 + fold), (x1, y1), (x0, y1)], color, dim(color, 0.14), (x0, y0), (x1, y1))
    poly(im, [(x1 - fold, y0), (x1, y0 + fold), (x1 - fold, y0 + fold)], rgb(200, 200, 200), rgb(150, 150, 150), (x1 - fold, y0), (x1, y0 + fold))

def window(im, x0, y0, x1, y1, client=WHITE, title=(NAVY, rgb(60, 140, 230))):
    """a little window: a raised frame, the title bar shading left to right, the inside"""
    poly(im, [(x0, y0), (x1, y0), (x1, y1), (x0, y1)], rgb(200, 200, 200), rgb(150, 150, 150), (x0, y0), (x1, y1))
    line(im, [(x0 + 0.5, y1 - 0.5), (x0 + 0.5, y0 + 0.5), (x1 - 0.5, y0 + 0.5)], WHITE, 0.5)
    poly(im, [(x0 + 1.5, y0 + 1.5), (x1 - 1.5, y0 + 1.5), (x1 - 1.5, y0 + 4.5), (x0 + 1.5, y0 + 4.5)], title[0], title[1], (x0, 0), (x1, 0))
    poly(im, [(x0 + 1.5, y0 + 5.5), (x1 - 1.5, y0 + 5.5), (x1 - 1.5, y1 - 1.5), (x0 + 1.5, y1 - 1.5)], client)
    line(im, [(x0 + 1.5, y1 - 1.5), (x0 + 1.5, y0 + 5.5), (x1 - 1.5, y0 + 5.5)], rgb(110, 110, 110), 0.5)

def folder(im, open_=False, dx=0, dy=0, back=rgb(214, 160, 40), front=rgb(255, 222, 110)):
    """a manila folder, the front flap leaning; open: tipped forward, a sheet showing"""
    poly(im, [(2 + dx, 7 + dy), (11 + dx, 7 + dy), (13 + dx, 9.5 + dy), (27 + dx, 9.5 + dy), (27 + dx, 27 + dy), (2 + dx, 27 + dy)], lit(back, 0.1), dim(back, 0.2), (0, 7 + dy), (0, 27 + dy))
    line(im, [(3 + dx, 8 + dy), (10.5 + dx, 8 + dy)], lit(back, 0.5), 0.6)
    if open_:
        page(im, 6 + dx, 6 + dy, 24 + dx, 22 + dy, fold=0)
        for k in range(3): line(im, [(9 + dx, 10 + k * 3 + dy), (20 + dx, 10 + k * 3 + dy)], rgb(150, 160, 190), 0.6)
        poly(im, [(7 + dx, 15 + dy), (31 + dx, 15 + dy), (27 + dx, 27 + dy), (2 + dx, 27 + dy)], lit(front, 0.25), dim(front, 0.12), (0, 15 + dy), (0, 27 + dy))
        line(im, [(7.5 + dx, 15.8 + dy), (30 + dx, 15.8 + dy)], lit(front, 0.7), 0.7)
    else:
        poly(im, [(4 + dx, 12 + dy), (29 + dx, 12 + dy), (27 + dx, 27 + dy), (2 + dx, 27 + dy)], lit(front, 0.2), dim(front, 0.15), (4, 12 + dy), (27, 27 + dy))
        line(im, [(4.5 + dx, 12.8 + dy), (28 + dx, 12.8 + dy)], lit(front, 0.7), 0.7)

def gear(im, cx, cy, r, c=rgb(150, 154, 168), teeth=8):
    pts = []
    for k in range(teeth * 4):
        a = 2 * math.pi * k / (teeth * 4)
        rr = r if (k % 4) in (0, 1) else r * 0.76
        pts.append((cx + math.cos(a) * rr, cy + math.sin(a) * rr))
    poly(im, pts, lit(c, 0.35), dim(c, 0.5), (cx - r, cy - r), (cx + r, cy + r), edge=dim(c, 0.75), w=0.7)
    ellipse(im, (cx - r * 0.32, cy - r * 0.32, cx + r * 0.32, cy + r * 0.32), dim(c, 0.7), dim(c, 0.2), (cx - r, cy - r), (cx + r, cy + r))

def lens(im, cx, cy, r):
    """a magnifying glass, its handle down to the right"""
    line(im, [(cx + r * 0.7, cy + r * 0.7), (cx + r * 1.9, cy + r * 1.9)], rgb(60, 40, 20), 2.6)
    line(im, [(cx + r * 0.75, cy + r * 0.7), (cx + r * 1.85, cy + r * 1.8)], rgb(150, 100, 50), 1.0)
    ellipse(im, (cx - r, cy - r, cx + r, cy + r), rgb(70, 70, 80))
    ellipse(im, (cx - r + 1.2, cy - r + 1.2, cx + r - 1.2, cy + r - 1.2), rgb(230, 245, 255), rgb(120, 170, 220), (cx - r, cy - r), (cx + r, cy + r))
    line(im, [(cx - r * 0.5, cy - r * 0.15), (cx - r * 0.15, cy - r * 0.5)], WHITE, 0.8)

def monitor(im, x, y, w, h, screen=(rgb(0, 150, 160), rgb(0, 70, 110)), dx=3.5, dy=2):
    box(im, x, y, w, h, dx, dy, BEIGE)
    poly(im, [(x + 2, y + 2), (x + w - 2, y + 2), (x + w - 2, y + h - 3), (x + 2, y + h - 3)], rgb(70, 70, 70))
    poly(im, [(x + 3, y + 3), (x + w - 3, y + 3), (x + w - 3, y + h - 4), (x + 3, y + h - 4)], screen[0], screen[1], (x + 3, y + 3), (x + w - 3, y + h - 4))
    line(im, [(x + 4, y + 4.5), (x + 7, y + 4.5)], lit(screen[0], 0.5), 0.6)       # a gleam on the glass

# ------------------------------------------------------------------ the icons
def ico_computer():
    im = new()
    box(im, 2, 22, 23, 7, 5, 3, BEIGE)                         # the system unit
    line(im, [(12, 25), (21, 25)], rgb(80, 80, 80), 0.8)
    ellipse(im, (4.5, 25, 6.5, 27), rgb(40, 220, 60))
    monitor(im, 5, 3, 18, 15)
    poly(im, [(11, 18), (17, 18), (18, 20), (10, 20)], dim(BEIGE, 0.25))              # the stand
    return im

def ico_bin(full=False):
    im = new()
    body = [(7, 9), (25, 9), (23, 30), (9, 30)]
    poly(im, body, rgb(205, 228, 212), rgb(95, 140, 110), (7, 0), (25, 0))
    for k in range(6):                                           # the wire mesh
        x0, x1 = 8.2 + k * 3.1, 10 + k * 2.4
        line(im, [(x0, 10), (x1, 29)], rgb(70, 115, 85), 0.5)
    for yy in (14, 19, 24):
        line(im, [(7.6 + (yy - 9) * 0.1, yy), (24.4 - (yy - 9) * 0.1, yy)], rgb(70, 115, 85), 0.5)
    ellipse(im, (6, 6, 26, 12), rgb(170, 205, 182), rgb(80, 125, 95), (6, 0), (26, 0), edge=rgb(50, 90, 65), w=0.8)
    ellipse(im, (8.5, 7.5, 23.5, 10.5), rgb(60, 95, 72))
    if full:
        for (x, y, r) in ((11, 5.5, 4), (18, 4.5, 4.5), (23, 7, 3)):
            sphere(im, x, y, r, rgb(238, 238, 232), 0.5)
            line(im, [(x - r * 0.5, y), (x + r * 0.3, y + r * 0.4)], rgb(160, 160, 160), 0.6)
    return im

def ico_folder(open_=False):
    im = new(); folder(im, open_); return im

def ico_floppy():
    im = new()
    poly(im, [(4, 3), (25, 3), (28, 6), (28, 29), (4, 29)], rgb(70, 75, 95), rgb(25, 25, 40), (4, 3), (28, 29))
    poly(im, [(9, 3), (22, 3), (22, 12), (9, 12)], rgb(235, 235, 240), rgb(140, 145, 155), (9, 3), (22, 12))   # the shutter
    poly(im, [(17, 5), (20, 5), (20, 10), (17, 10)], rgb(50, 50, 60))
    poly(im, [(7, 16), (25, 16), (25, 29), (7, 29)], WHITE, rgb(215, 215, 220), (7, 16), (25, 29))           # the label
    for k in range(3): line(im, [(9, 19.5 + k * 3), (23, 19.5 + k * 3)], rgb(80, 110, 200), 0.6)
    line(im, [(4.5, 28.5), (4.5, 3.5), (25, 3.5)], rgb(130, 135, 160), 0.5)
    out = im.rotate(-8, resample=Image.BICUBIC, center=(N / 2, N / 2))
    return out

def ico_harddisk():
    im = new()
    box(im, 2, 14, 23, 11, 6, 6, rgb(140, 142, 152), rgb(205, 207, 214), rgb(95, 97, 106))
    poly(im, [(7, 9.5), (24, 9.5), (21, 12.5), (5, 12.5)], rgb(240, 238, 220), rgb(200, 196, 170), (5, 9), (24, 13))    # the label on top
    line(im, [(8, 11), (19, 11)], rgb(120, 120, 140), 0.5)
    line(im, [(5, 20), (17, 20)], rgb(50, 50, 56), 1.0)
    line(im, [(5, 21), (17, 21)], rgb(180, 180, 190), 0.4)
    ellipse(im, (19.5, 18.7, 22.5, 21.7), rgb(80, 255, 100), rgb(0, 140, 30), (19, 18), (22, 22))
    return im

def ico_doc():
    im = new(); page(im, 6, 2, 26, 30)
    poly(im, [(9, 9), (16, 9), (16, 15), (9, 15)], rgb(120, 170, 240), rgb(40, 80, 180), (9, 9), (16, 15))
    for k in range(5): line(im, [(9 if k > 1 else 18, 11 + k * 3.2), (23, 11 + k * 3.2)], rgb(110, 110, 120), 0.6)
    return im

def ico_text():
    im = new(); page(im, 6, 2, 26, 30)
    for k in range(7): line(im, [(9, 8 + k * 3), (23 - (k % 3) * 2, 8 + k * 3)], rgb(100, 100, 110), 0.6)
    return im

def ico_app():
    im = new(); window(im, 2, 5, 30, 27); return im

def ico_bat():
    im = new(); window(im, 2, 5, 30, 27, client=rgb(225, 225, 225))
    gear(im, 13, 17, 6); gear(im, 21.5, 20.5, 4, rgb(200, 170, 90), 6)
    return im

def ico_image():
    im = new()
    poly(im, [(2, 5), (30, 5), (30, 27), (2, 27)], rgb(220, 170, 70), rgb(120, 70, 20), (2, 5), (30, 27))     # the frame
    poly(im, [(5, 8), (27, 8), (27, 24), (5, 24)], rgb(120, 190, 255), rgb(220, 240, 255), (0, 8), (0, 20))   # the sky
    sphere(im, 22, 12, 2.6, rgb(255, 220, 40), 0.6)
    poly(im, [(5, 24), (5, 19), (11, 14), (17, 20), (21, 17), (27, 22), (27, 24)], rgb(70, 170, 60), rgb(20, 90, 30), (0, 14), (0, 24))
    line(im, [(5.5, 23.5), (5.5, 8.5), (26.5, 8.5)], rgb(90, 50, 15), 0.5)
    return im

def ico_notepad():
    im = new()
    poly(im, [(7, 5), (27, 5), (25, 30), (5, 30)], rgb(95, 95, 95))                 # its shadow edge
    poly(im, [(6, 4), (26, 4), (24, 29), (4, 29)], rgb(255, 255, 235), rgb(230, 228, 200), (6, 4), (24, 29))
    for k in range(6): line(im, [(6.5 - k * 0.1, 10 + k * 3.2), (24 - k * 0.15, 10 + k * 3.2)], rgb(120, 150, 220), 0.5)
    line(im, [(9, 6), (8, 29)], rgb(230, 120, 120), 0.5)
    for k in range(6): ellipse(im, (7.5 + k * 3, 2, 9.5 + k * 3, 6.5), rgb(220, 220, 228), rgb(110, 110, 120), (0, 2), (0, 6.5), edge=rgb(60, 60, 70), w=0.4)
    return im

def ico_paint():
    im = new()
    pal = [(3, 14), (8, 7), (17, 5), (26, 9), (29, 17), (26, 25), (17, 28), (10, 25), (12, 20), (6, 21)]
    poly(im, pal, rgb(240, 215, 160), rgb(175, 130, 70), (3, 5), (29, 28))
    ellipse(im, (5, 15, 9, 19), rgb(150, 110, 60))                                     # the thumb hole
    for (x, y, c) in ((11, 10, rgb(230, 30, 30)), (17, 9, rgb(250, 210, 0)), (23, 12, rgb(30, 160, 40)), (24, 19, rgb(30, 80, 230)), (18, 23, rgb(160, 40, 200))):
        sphere(im, x, y, 2.3, c, 0.7)
    line(im, [(30, 2), (16, 18)], rgb(120, 70, 25), 1.8)                             # the brush
    line(im, [(17.5, 16.5), (15.5, 18.5)], rgb(190, 190, 200), 2.0)
    line(im, [(15.5, 18.5), (13, 21.5)], rgb(30, 30, 30), 1.6)
    return im

def ico_calc():
    im = new()
    box(im, 5, 5, 20, 24, 3, 2, rgb(120, 124, 136))
    poly(im, [(7.5, 7.5), (22.5, 7.5), (22.5, 12.5), (7.5, 12.5)], rgb(40, 40, 46))
    poly(im, [(8.3, 8.3), (21.7, 8.3), (21.7, 11.7), (8.3, 11.7)], rgb(175, 205, 160), rgb(120, 150, 105), (8, 8), (8, 12))
    line(im, [(15, 10), (21, 10)], rgb(20, 40, 20), 0.9)
    for r_ in range(4):
        for c_ in range(3):
            x, y = 8 + c_ * 5, 14.5 + r_ * 3.6
            col = rgb(235, 110, 50) if (c_ == 2 and r_ == 3) else rgb(245, 245, 248)
            poly(im, [(x, y), (x + 3.6, y), (x + 3.6, y + 2.6), (x, y + 2.6)], col, dim(col, 0.45), (x, y), (x + 3.6, y + 2.6), edge=rgb(30, 30, 36), w=0.35)
    return im

def ico_mines():
    im = new()
    for k in range(8):
        a = k * math.pi / 4
        line(im, [(16 + math.cos(a) * 6, 16 + math.sin(a) * 6), (16 + math.cos(a) * 13, 16 + math.sin(a) * 13)], rgb(30, 30, 30), 1.6)
    sphere(im, 16, 16, 9, rgb(40, 40, 50), 0.9)
    return im

def ico_dos():
    im = new(); window(im, 2, 5, 30, 27, client=rgb(0, 0, 0))
    return im

def dos_text(d, size=32):
    """C:\\> in exact pixels, inside the DOS icon's black window (16 x 16: just >_; 48 x 48: each dot 2 x 2)"""
    if size == 48:
        glyphs = {'C': ["011", "100", "100", "100", "011"], ':': ["0", "1", "0", "1", "0"], '\\': ["100", "100", "010", "001", "001"], '>': ["100", "010", "001", "010", "100"]}
        x = 9
        for ch in 'C:\\>':
            g = glyphs[ch]
            for yy, row in enumerate(g):
                for xx, v in enumerate(row):
                    if v == '1': d.rectangle((x + xx * 2, 19 + yy * 2, x + xx * 2 + 1, 19 + yy * 2 + 1), fill=(192, 192, 192, 255))
            x += (len(g[0]) + 1) * 2
        d.rectangle((x, 27, x + 5, 28), fill=(192, 192, 192, 255))
        return
    if size == 16:
        for (x, y) in ((4, 7), (5, 8), (4, 9), (7, 10), (8, 10), (9, 10)): d.point((x, y), fill=(192, 192, 192, 255))
        return
    glyphs = {'C': ["011", "100", "100", "100", "011"], ':': ["0", "1", "0", "1", "0"], '\\': ["100", "100", "010", "001", "001"], '>': ["100", "010", "001", "010", "100"]}
    x = 6
    for ch in 'C:\\>':
        g = glyphs[ch]
        for yy, row in enumerate(g):
            for xx, v in enumerate(row):
                if v == '1': d.point((x + xx, 13 + yy), fill=(192, 192, 192, 255))
        x += len(g[0]) + 1
    for xx in range(x, x + 3): d.point((xx, 17), fill=(192, 192, 192, 255))

def ico_cpanel():
    im = new()
    box(im, 3, 9, 22, 18, 5, 5, rgb(185, 188, 196))
    for k, (x, c) in enumerate(((8, rgb(230, 50, 40)), (14, rgb(40, 160, 60)), (20, rgb(40, 90, 230)))):     # three sliders
        line(im, [(x, 12), (x, 24)], rgb(70, 70, 80), 1.0)
        yk = 15 + (k * 4) % 8
        poly(im, [(x - 2, yk), (x + 2, yk), (x + 2, yk + 2.5), (x - 2, yk + 2.5)], lit(c, 0.3), dim(c, 0.3), (x, yk), (x, yk + 2.5))
    return im

def ico_display():
    im = new()
    monitor(im, 3, 4, 23, 19)
    poly(im, [(9, 8), (19, 8), (19, 15), (9, 15)], rgb(200, 200, 200))
    poly(im, [(9, 8), (19, 8), (19, 10), (9, 10)], NAVY, rgb(60, 140, 230), (9, 0), (19, 0))
    poly(im, [(11, 23), (19, 23), (21, 27), (9, 27)], dim(BEIGE, 0.15), dim(BEIGE, 0.4), (0, 23), (0, 27))
    return im

def ico_mouse():
    im = new()
    line(im, [(16, 7), (16, 3), (20, 1.5), (26, 2)], rgb(60, 60, 70), 1.0)         # the cable
    ellipse(im, (7, 6, 25, 30), rgb(245, 245, 245), rgb(150, 150, 158), (7, 6), (25, 30), edge=rgb(70, 70, 80), w=0.6)
    line(im, [(7.5, 16), (24.5, 16)], rgb(110, 110, 118), 0.6)
    line(im, [(16, 6.5), (16, 16)], rgb(110, 110, 118), 0.6)
    line(im, [(10, 10), (12, 8)], WHITE, 0.8)
    return im

def ico_clock():
    im = new()
    ellipse(im, (2, 2, 30, 30), rgb(250, 215, 120), rgb(150, 100, 20), (2, 2), (30, 30))
    ellipse(im, (5, 5, 27, 27), rgb(225, 225, 225), WHITE, (5, 5), (27, 27))
    for k in range(12):
        a = k * math.pi / 6
        r0 = 8.5 if k % 3 else 7.5
        line(im, [(16 + math.cos(a) * r0, 16 + math.sin(a) * r0), (16 + math.cos(a) * 10, 16 + math.sin(a) * 10)], rgb(50, 50, 60), 0.6 if k % 3 else 1.0)
    line(im, [(16, 16), (16, 8.5)], BLACK, 1.3); line(im, [(16, 16), (21.5, 18)], BLACK, 1.3)
    line(im, [(16, 16), (11, 22)], rgb(220, 30, 30), 0.5)
    ellipse(im, (15, 15, 17, 17), BLACK)
    return im

def ico_system():
    im = ico_computer()
    sphere(im, 24, 23, 6, rgb(30, 90, 220), 0.6)
    text(im, 24, 23.3, 'i', WHITE, 9, serif=True)
    return im

def ico_explorer():
    im = new(); folder(im, False, -1, 0); lens(im, 18, 17, 6); return im

def round_sign(color, ch, tri=False):
    im = new()
    if tri:
        poly(im, [(16, 2), (31, 29), (1, 29)], rgb(255, 235, 90), rgb(220, 150, 0), (16, 2), (16, 29), edge=rgb(90, 60, 0), w=0.8)
        line(im, [(15, 5), (3.5, 27)], rgb(255, 250, 200), 0.6)
        text(im, 16, 19.5, ch, BLACK, 17)
        return im
    sphere(im, 16, 16, 14, color, 0.65)
    text(im, 16, 16.5, ch, WHITE, 20 if ch != 'X' else 17, serif=(ch == 'i'))
    return im

def ico_help(): return round_sign(rgb(30, 90, 220), '?')

def ico_run():
    im = new(); window(im, 2, 3, 24, 21)
    poly(im, [(12, 17), (22, 17), (22, 13), (30, 21), (22, 29), (22, 25), (12, 25)], rgb(110, 230, 110), rgb(20, 120, 30), (12, 13), (30, 29), edge=rgb(10, 70, 20), w=0.6)
    return im

def ico_shutdown():
    im = new()
    monitor(im, 3, 4, 23, 19, screen=(rgb(40, 40, 70), rgb(10, 10, 25)))
    ImageDraw.Draw(im).arc(R((10.5, 8, 18.5, 16)), 300, 240, fill=rgb(255, 70, 50), width=int(1.3 * S))
    line(im, [(14.5, 7), (14.5, 12)], rgb(255, 70, 50), 1.3)
    poly(im, [(11, 23), (19, 23), (21, 27), (9, 27)], dim(BEIGE, 0.15), dim(BEIGE, 0.4), (0, 23), (0, 27))
    return im

def ico_programs():
    im = new(); folder(im, False, -1, 0)
    window(im, 13, 13, 30, 27)
    return im

def ico_documents():
    im = new(); folder(im, True, -1, 0); return im

def ico_settings():
    im = new(); folder(im, False, -1, 0)
    gear(im, 21, 20, 8.5); gear(im, 11.5, 24, 5, rgb(200, 170, 90), 7)
    return im

def ico_find():
    im = new(); page(im, 3, 2, 21, 27)
    for k in range(5): line(im, [(6, 8 + k * 3), (17, 8 + k * 3)], rgb(110, 110, 120), 0.6)
    lens(im, 18, 17, 6.5)
    return im

def ico_solitaire():
    im = new()
    for k, (x, y, a) in enumerate(((6, 5, 12), (11, 4, 0))):
        card = new()
        poly(card, [(x + 1, y + 1), (x + 15, y + 1), (x + 15, y + 23), (x + 1, y + 23)], rgb(90, 90, 90))
        if k == 0:
            poly(card, [(x, y), (x + 14, y), (x + 14, y + 22), (x, y + 22)], rgb(60, 90, 200), rgb(20, 30, 110), (x, y), (x + 14, y + 22))
            for j in range(4): line(card, [(x + 2, y + 3 + j * 5), (x + 12, y + 6 + j * 5)], rgb(120, 150, 240), 0.5)
        else:
            poly(card, [(x, y), (x + 14, y), (x + 14, y + 22), (x, y + 22)], WHITE, rgb(225, 225, 225), (x, y), (x + 14, y + 22))
            poly(card, [(x + 7, y + 6), (x + 11, y + 11), (x + 7, y + 16), (x + 3, y + 11)], rgb(240, 60, 60), rgb(170, 10, 10), (x, y + 6), (x, y + 16))
        card = card.rotate(a, resample=Image.BICUBIC, center=(N / 2, N / 2))
        im.alpha_composite(card)
    return im

def ico_sound():
    im = new()
    box(im, 3, 11, 7, 10, 2, 1.5, rgb(170, 172, 180))
    poly(im, [(10, 11), (19, 4), (19, 28), (10, 21)], rgb(200, 202, 210), rgb(95, 97, 105), (10, 4), (19, 28))
    ellipse(im, (17, 4, 21, 28), rgb(60, 60, 68), rgb(120, 120, 130), (17, 0), (21, 0))
    d = ImageDraw.Draw(im)
    for k, r in enumerate((5, 8.5)):
        d.arc(R((19 - r, 16 - r, 19 + r, 16 + r)), -50, 50, fill=rgb(20, 20, 30), width=int(1.4 * S))
    return im

def ico_keyboard():
    im = new()
    # the top (tilted towards us), its front edge and right side
    top = [(1, 23), (7, 9), (31, 9), (27, 23)]
    poly(im, top, rgb(225, 222, 212), rgb(190, 185, 170), (1, 9), (31, 23))
    poly(im, [(1, 23), (27, 23), (27, 27), (1, 27)], rgb(175, 170, 155), rgb(120, 116, 104), (0, 23), (0, 27))
    poly(im, [(27, 23), (31, 9), (31, 13), (27, 27)], rgb(140, 136, 122))
    for r_ in range(4):                         # the keys, row by row, following the slant
        y = 10.5 + r_ * 2.9
        xs = 7.2 - (y - 9) * 6 / 14 + (0.6 if r_ % 2 else 0)
        for c_ in range(8 - (r_ == 3) * 5):
            x = xs + c_ * 2.75
            poly(im, [(x, y), (x + 2.2, y), (x + 1.8, y + 2.1), (x - 0.4, y + 2.1)], WHITE, rgb(160, 158, 150), (x, y), (x, y + 2.1), edge=rgb(90, 88, 80), w=0.3)
    x, y = 6.5, 19.2                             # the space bar
    poly(im, [(x + 3, y), (x + 15, y), (x + 14.6, y + 2.1), (x + 2.6, y + 2.1)], WHITE, rgb(160, 158, 150), (x, y), (x, y + 2.1), edge=rgb(90, 88, 80), w=0.3)
    line(im, [(28, 14), (30.5, 5), (29, 2)], rgb(60, 60, 70), 0.8)        # the cable
    return im

def ico_mplayer():
    """a compact disc with a play button over it"""
    im = new()
    ellipse(im, (2, 2, 28, 28), rgb(235, 235, 240), rgb(140, 140, 155), (2, 2), (28, 28), edge=rgb(90, 90, 100), w=0.5)
    for k, c in enumerate((rgb(255, 120, 200), rgb(120, 220, 255), rgb(255, 240, 120))):     # the rainbow on the disc
        d = ImageDraw.Draw(im)
        d.arc(R((5 + k, 5 + k, 25 - k, 25 - k)), 200, 250, fill=c, width=int(1.0 * S))
    ellipse(im, (11, 11, 19, 19), rgb(200, 200, 210), rgb(120, 120, 130), (11, 11), (19, 19))
    ellipse(im, (13.5, 13.5, 16.5, 16.5), rgb(0, 0, 0, 0)[:3] + (0,))
    poly(im, [(17, 15), (30, 22.5), (17, 30)], rgb(110, 235, 110), rgb(10, 120, 30), (17, 15), (30, 30), edge=rgb(10, 70, 20), w=0.7)
    return im

def ico_wav():
    """a sound file: a page with a wave across it"""
    im = new(); page(im, 6, 2, 26, 30)
    pts = [(8 + i * 0.5, 16 + math.sin(i * 0.9) * (6 - abs(i - 15) * 0.35)) for i in range(31)]
    line(im, pts, rgb(30, 80, 210), 1.0)
    return im

def ico_key():
    """a key, gold, lying across"""
    im = new()
    ellipse(im, (2, 7, 15, 20), rgb(255, 225, 110), rgb(170, 120, 20), (2, 7), (15, 20), edge=rgb(90, 60, 0), w=0.7)
    ellipse(im, (6, 11, 11, 16), rgb(0, 0, 0, 0)[:3] + (0,))
    poly(im, [(14, 12), (30, 12), (30, 15.5), (14, 15.5)], rgb(255, 225, 110), rgb(170, 120, 20), (0, 12), (0, 15.5), edge=rgb(90, 60, 0), w=0.6)
    for x in (22, 26):
        poly(im, [(x, 15.5), (x + 2.5, 15.5), (x + 2.5, 19), (x, 19)], rgb(230, 190, 70), rgb(150, 100, 10), (0, 15), (0, 19), edge=rgb(90, 60, 0), w=0.5)
    line(im, [(16, 12.8), (29, 12.8)], rgb(255, 250, 200), 0.5)
    return im

def ico_themes():
    """Desktop Themes: a monitor showing a sunset scene, a painter's palette leaning on it"""
    im = new()
    monitor(im, 2, 3, 23, 19, screen=(rgb(255, 160, 60), rgb(120, 30, 150)))
    poly(im, [(5, 15), (11, 10), (16, 14), (21, 9), (23, 15), (23, 18), (5, 18)], rgb(40, 20, 70))
    ellipse(im, (14, 6, 19, 11), rgb(255, 240, 120))
    poly(im, [(10, 22), (18, 22), (20, 26), (8, 26)], dim(BEIGE, 0.15), dim(BEIGE, 0.4), (0, 22), (0, 26))
    ellipse(im, (15, 17, 31, 30), rgb(225, 180, 120), rgb(160, 110, 60), (15, 17), (31, 30), edge=rgb(90, 60, 20), w=0.6)
    for (x, y), c in zip(((18, 20), (22, 19), (26, 21), (27.5, 25)), (rgb(230, 40, 40), rgb(250, 220, 40), rgb(40, 120, 240), rgb(40, 190, 80))):
        ellipse(im, (x - 1.4, y - 1.4, x + 1.4, y + 1.4), c)
    ellipse(im, (19.5, 24, 22.5, 27), rgb(0, 0, 0, 0)[:3] + (0,))
    return im

def ico_saver():
    """a screen saver: a monitor full of stars"""
    im = new()
    monitor(im, 3, 4, 23, 19, screen=(rgb(10, 10, 40), rgb(0, 0, 0)))
    d = ImageDraw.Draw(im)
    for x, y, r in ((9, 9, 0.6), (14, 12, 1.0), (19, 8, 0.6), (11, 15, 0.5), (20, 14, 0.8), (16, 9, 0.4), (7, 13, 0.4)):
        ellipse(im, (x - r, y - r, x + r, y + r), WHITE)
    poly(im, [(11, 23), (19, 23), (21, 27), (9, 27)], dim(BEIGE, 0.15), dim(BEIGE, 0.4), (0, 23), (0, 27))
    return im

ICONS = [ico_computer, ico_bin, lambda: ico_bin(True), ico_folder, lambda: ico_folder(True), ico_floppy, ico_harddisk,
         ico_doc, ico_text, ico_app, ico_bat, ico_image, ico_notepad, ico_paint, ico_calc, ico_mines, ico_dos,
         ico_cpanel, ico_display, ico_mouse, ico_clock, ico_system, ico_explorer, ico_help, ico_run, ico_shutdown,
         ico_programs, ico_documents, ico_settings, ico_find,
         lambda: round_sign(rgb(30, 90, 220), 'i'), lambda: round_sign(None, '!', tri=True), lambda: round_sign(rgb(215, 30, 30), 'X'),
         lambda: round_sign(rgb(30, 90, 220), '?'), ico_solitaire, ico_sound, ico_keyboard, ico_mplayer, ico_wav, ico_key,
         ico_themes, ico_saver]
# ------------------------------------------------------------------ Apex Office 97
def ico_write():
    """Apex Write: a page of writing, a fountain pen across it"""
    im = new(); page(im, 4, 2, 24, 29)
    for k in range(6): line(im, [(7, 8 + k * 3.2), (21 - (k == 5) * 6, 8 + k * 3.2)], rgb(60, 90, 170), 0.7)
    poly(im, [(13, 27), (27, 9), (31, 12), (17, 30)], rgb(40, 60, 150), rgb(10, 20, 70), (13, 9), (31, 30), edge=rgb(0, 0, 40), w=0.4)
    poly(im, [(13, 27), (17, 30), (11.5, 31.5)], rgb(255, 225, 110), rgb(170, 120, 20), (11, 27), (17, 31))
    line(im, [(25.5, 10.5), (29.5, 13.5)], rgb(230, 200, 80), 0.8)
    return im

def ico_books():
    """Apex Books: a ledger sheet, a green grid with a little bar chart standing on it"""
    im = new(); page(im, 3, 3, 27, 29, fold=0)
    poly(im, [(3, 3), (27, 3), (27, 7), (3, 7)], rgb(70, 170, 90), rgb(20, 110, 50), (0, 3), (0, 7))
    poly(im, [(3, 7), (7, 7), (7, 29), (3, 29)], rgb(200, 230, 205))
    for k in range(6): line(im, [(3, 7 + k * 3.7), (27, 7 + k * 3.7)], rgb(90, 150, 100), 0.4)
    for k in range(4): line(im, [(7 + k * 6.6, 3), (7 + k * 6.6, 29)], rgb(90, 150, 100), 0.4)
    for k, (h, c) in enumerate(((7, rgb(240, 70, 50)), (12, rgb(250, 200, 40)), (16, rgb(50, 110, 230)))):
        poly(im, [(14 + k * 5, 30 - h), (18 + k * 5, 30 - h), (18 + k * 5, 30), (14 + k * 5, 30)], lit(c, 0.3), dim(c, 0.3), (14 + k * 5, 0), (18 + k * 5, 0), edge=dim(c, 0.6), w=0.4)
    return im

def ico_show():
    """Apex Show: a screen on a stand, a pie chart on it"""
    im = new()
    line(im, [(16, 22), (16, 29)], rgb(80, 80, 90), 1.2)
    line(im, [(16, 23), (9, 31)], rgb(80, 80, 90), 1.0); line(im, [(16, 23), (23, 31)], rgb(80, 80, 90), 1.0)
    poly(im, [(2, 3), (30, 3), (30, 22), (2, 22)], WHITE, rgb(210, 215, 225), (2, 3), (30, 22), edge=rgb(60, 60, 70), w=0.6)
    poly(im, [(1, 2), (31, 2), (31, 4), (1, 4)], rgb(190, 190, 200), rgb(110, 110, 120), (0, 2), (0, 4))
    ellipse(im, (6, 7, 20, 21), rgb(255, 150, 40), rgb(200, 80, 0), (6, 7), (20, 21), edge=rgb(90, 40, 0), w=0.4)
    poly(im, [(13, 14), (13, 7), (20, 10), (20, 14)], rgb(80, 140, 240), rgb(30, 60, 170), (13, 7), (20, 14))
    for k in range(3): line(im, [(22, 9 + k * 3.5), (28, 9 + k * 3.5)], rgb(90, 90, 110), 0.7)
    return im

def envelope(im, x0, y0, x1, y1, col=WHITE):
    poly(im, [(x0, y0), (x1, y0), (x1, y1), (x0, y1)], col, dim(col, 0.15), (x0, y0), (x1, y1), edge=rgb(70, 70, 80), w=0.5)
    line(im, [(x0, y0), ((x0 + x1) / 2, (y0 + y1) / 2 + 1), (x1, y0)], rgb(110, 110, 120), 0.6)

def ico_mail():
    """Apex Mail: an envelope, a stamp, and a clock face behind (the calendar)"""
    im = new()
    ellipse(im, (14, 1, 31, 18), rgb(240, 240, 250), rgb(150, 160, 190), (14, 1), (31, 18), edge=rgb(40, 50, 90), w=0.6)
    line(im, [(22.5, 9.5), (22.5, 4)], rgb(20, 20, 40), 0.8); line(im, [(22.5, 9.5), (27, 9.5)], rgb(20, 20, 40), 0.8)
    envelope(im, 2, 12, 26, 29)
    poly(im, [(20, 14), (24, 14), (24, 18.5), (20, 18.5)], rgb(240, 70, 60), rgb(160, 20, 20), (20, 14), (24, 18.5))
    return im

def ico_base():
    """Apex Base: a stack of three discs (the data), a key in front"""
    im = new()
    for k in range(3):
        y = 20 - k * 6
        poly(im, [(5, y), (23, y), (23, y + 5), (5, y + 5)], rgb(170, 60, 120), rgb(90, 10, 60), (5, 0), (23, 0))
        ellipse(im, (5, y + 2.5, 23, y + 7.5), rgb(120, 30, 80))
        ellipse(im, (5, y - 2.5, 23, y + 2.5), rgb(230, 140, 190), rgb(170, 70, 130), (5, y - 2.5), (23, y + 2.5), edge=rgb(70, 0, 40), w=0.4)
    ellipse(im, (18, 18, 26, 26), rgb(255, 225, 110), rgb(170, 120, 20), (18, 18), (26, 26), edge=rgb(90, 60, 0), w=0.6)
    ellipse(im, (20.5, 20.5, 23.5, 23.5), rgb(0, 0, 0, 0)[:3] + (0,))
    poly(im, [(25, 21), (31, 21), (31, 23.5), (25, 23.5)], rgb(255, 225, 110), rgb(170, 120, 20), (0, 21), (0, 23.5), edge=rgb(90, 60, 0), w=0.4)
    poly(im, [(28, 23.5), (30, 23.5), (30, 26), (28, 26)], rgb(230, 190, 70))
    return im

def doc_with(app):
    """a document of a program: a page, the program's picture small on it"""
    def f():
        im = new(); page(im, 5, 1, 27, 31)
        a = app().resize((N * 2 // 3, N * 2 // 3), Image.LANCZOS)
        im.alpha_composite(a, (9 * S, 9 * S))
        return im
    return f

def ico_office():
    """the suite: four tiles, one a program's colour each"""
    im = new()
    for k, c in enumerate((rgb(50, 100, 220), rgb(40, 160, 70), rgb(250, 140, 30), rgb(170, 40, 110))):
        x, y = 3 + (k % 2) * 13.5, 3 + (k // 2) * 13.5
        poly(im, [(x, y), (x + 12, y), (x + 12, y + 12), (x, y + 12)], lit(c, 0.35), dim(c, 0.35), (x, y), (x + 12, y + 12), edge=dim(c, 0.6), w=0.5)
        line(im, [(x + 1, y + 10.5), (x + 1, y + 1), (x + 10.5, y + 1)], lit(c, 0.7), 0.5)
    return im

def ico_inbox():
    im = new()
    envelope(im, 6, 4, 26, 17)
    poly(im, [(2, 15), (30, 15), (28, 28), (4, 28)], rgb(130, 170, 230), rgb(40, 70, 160), (2, 15), (30, 28), edge=rgb(10, 20, 70), w=0.6)
    poly(im, [(8, 18), (24, 18), (23, 22), (9, 22)], rgb(30, 50, 120))
    return im

def ico_calendar():
    im = new()
    poly(im, [(4, 4), (28, 4), (28, 29), (4, 29)], WHITE, rgb(215, 215, 220), (4, 4), (28, 29), edge=rgb(60, 60, 70), w=0.6)
    poly(im, [(4, 4), (28, 4), (28, 11), (4, 11)], rgb(240, 80, 60), rgb(170, 20, 10), (0, 4), (0, 11))
    for x in (9, 23): ellipse(im, (x - 1.5, 2, x + 1.5, 6), rgb(200, 200, 210), edge=rgb(60, 60, 70), w=0.4)
    text(im, 16, 20.5, '15', rgb(20, 20, 30), 12)
    return im

def ico_contacts():
    im = new()
    poly(im, [(3, 8), (29, 8), (29, 26), (3, 26)], rgb(255, 250, 220), rgb(220, 210, 170), (3, 8), (29, 26), edge=rgb(90, 80, 50), w=0.6)
    poly(im, [(10, 4), (14, 4), (14, 9), (10, 9)], rgb(140, 140, 150)); poly(im, [(18, 4), (22, 4), (22, 9), (18, 9)], rgb(140, 140, 150))
    sphere(im, 10, 15, 3, rgb(230, 170, 120), 0.5)
    poly(im, [(5, 24), (6, 20), (14, 20), (15, 24)], rgb(60, 100, 200), rgb(20, 40, 120), (5, 20), (15, 24))
    for k in range(3): line(im, [(17, 13 + k * 3.5), (26, 13 + k * 3.5)], rgb(110, 110, 120), 0.6)
    return im

def ico_tasks():
    im = new()
    poly(im, [(5, 4), (27, 4), (27, 30), (5, 30)], rgb(200, 150, 80), rgb(130, 80, 30), (5, 4), (27, 30), edge=rgb(70, 40, 10), w=0.6)
    poly(im, [(7, 7), (25, 7), (25, 28), (7, 28)], WHITE, rgb(225, 225, 225), (7, 7), (25, 28))
    poly(im, [(11, 2), (21, 2), (21, 6), (11, 6)], rgb(190, 190, 200), rgb(110, 110, 120), (0, 2), (0, 6), edge=rgb(50, 50, 60), w=0.4)
    for k in range(3):
        y = 11 + k * 5.5
        line(im, [(9, y), (10.5, y + 1.8), (13, y - 1.5)], rgb(0, 140, 40), 0.9)
        line(im, [(15, y), (23, y)], rgb(100, 100, 110), 0.6)
    return im

def ico_sent():
    im = new(); envelope(im, 2, 8, 24, 25)
    poly(im, [(18, 14), (26, 14), (26, 10), (31, 17.5), (26, 25), (26, 21), (18, 21)], rgb(90, 220, 90), rgb(10, 120, 30), (18, 10), (31, 25), edge=rgb(0, 60, 10), w=0.5)
    return im

def ico_outbox():
    im = new()
    poly(im, [(2, 15), (30, 15), (28, 28), (4, 28)], rgb(130, 170, 230), rgb(40, 70, 160), (2, 15), (30, 28), edge=rgb(10, 20, 70), w=0.6)
    envelope(im, 6, 8, 24, 20)
    poly(im, [(20, 2), (28, 2), (28, 10), (25, 7), (21, 11), (19, 9), (23, 5)], rgb(255, 200, 60), rgb(200, 110, 0), (20, 2), (28, 11), edge=rgb(100, 50, 0), w=0.4)
    return im

def ico_table():
    im = new()
    poly(im, [(3, 5), (29, 5), (29, 27), (3, 27)], WHITE, rgb(220, 225, 235), (3, 5), (29, 27), edge=rgb(40, 40, 60), w=0.7)
    poly(im, [(3, 5), (29, 5), (29, 10), (3, 10)], rgb(120, 140, 200), rgb(50, 70, 150), (0, 5), (0, 10))
    for k in range(1, 4): line(im, [(3, 10 + k * 4.3), (29, 10 + k * 4.3)], rgb(90, 90, 110), 0.5)
    for k in range(1, 3): line(im, [(3 + k * 8.7, 5), (3 + k * 8.7, 27)], rgb(90, 90, 110), 0.5)
    return im

def ico_query():
    im = ico_table(); lens(im, 20, 19, 5); return im

def ico_form():
    im = new(); window(im, 2, 4, 30, 28, client=rgb(220, 220, 225))
    for k in range(3):
        y = 13 + k * 4.5
        line(im, [(5, y), (11, y)], rgb(60, 60, 70), 0.6)
        poly(im, [(13, y - 1.5), (27, y - 1.5), (27, y + 1.5), (13, y + 1.5)], WHITE, edge=rgb(90, 90, 100), w=0.4)
    return im

def ico_report():
    im = new(); page(im, 5, 2, 27, 30)
    poly(im, [(8, 6), (24, 6), (24, 9), (8, 9)], rgb(170, 40, 110))
    for k in range(5): line(im, [(8, 13 + k * 3), (24 - (k % 2) * 5, 13 + k * 3)], rgb(100, 100, 110), 0.6)
    return im

def ico_wizard():
    """a magic wand with sparkles (the AutoContent and other wizards)"""
    im = new()
    line(im, [(6, 28), (22, 12)], rgb(30, 30, 40), 2.2); line(im, [(19, 15), (22, 12)], WHITE, 2.0)
    for (x, y, r) in ((24, 7, 3.5), (12, 6, 2), (28, 17, 2)):
        poly(im, [(x, y - r), (x + r * 0.3, y - r * 0.3), (x + r, y), (x + r * 0.3, y + r * 0.3), (x, y + r), (x - r * 0.3, y + r * 0.3), (x - r, y), (x - r * 0.3, y - r * 0.3)],
             rgb(255, 240, 120), rgb(230, 170, 0), (x - r, y - r), (x + r, y + r), edge=rgb(140, 90, 0), w=0.3)
    return im

def ico_template():
    im = new(); page(im, 8, 6, 28, 31); page(im, 4, 1, 24, 26, color=rgb(255, 250, 225))
    poly(im, [(7, 5), (20, 5), (20, 9), (7, 9)], rgb(250, 140, 30))
    for k in range(4): line(im, [(7, 13 + k * 3), (20, 13 + k * 3)], rgb(110, 110, 120), 0.6)
    return im

ICONS += [ico_write, ico_books, ico_show, ico_mail, ico_base, doc_with(ico_write), doc_with(ico_books), doc_with(ico_show),
          doc_with(ico_base), ico_office, ico_inbox, ico_calendar, ico_contacts, ico_tasks, ico_sent, ico_outbox,
          ico_table, ico_query, ico_form, ico_report, ico_wizard, ico_template]

# ------------------------------------------------------------------ Apex Office 97 Extensions
def ico_xcal():
    """Apex Calendar: a desk calendar on its stand, a ring binding, a red-circled day and a bell"""
    im = new()
    poly(im, [(5, 28), (27, 28), (25, 31), (7, 31)], rgb(120, 80, 40), rgb(70, 40, 15), (5, 28), (27, 31))
    poly(im, [(5, 6), (27, 6), (27, 28), (5, 28)], WHITE, rgb(210, 214, 222), (5, 6), (27, 28), edge=rgb(50, 50, 60), w=0.6)
    poly(im, [(5, 6), (27, 6), (27, 12), (5, 12)], rgb(70, 130, 230), rgb(20, 50, 150), (0, 6), (0, 12))
    for x in (9, 13, 17, 21, 25): ellipse(im, (x - 1.2, 3.5, x + 1.2, 8), rgb(220, 220, 228), edge=rgb(60, 60, 70), w=0.35)
    for r_ in range(3):
        for c_ in range(5):
            poly(im, [(7 + c_ * 4, 14 + r_ * 4.4), (9.6 + c_ * 4, 14 + r_ * 4.4), (9.6 + c_ * 4, 16.6 + r_ * 4.4), (7 + c_ * 4, 16.6 + r_ * 4.4)], rgb(150, 160, 180))
    ellipse(im, (13.4, 17, 20.2, 23.4), None if False else rgb(255, 255, 255), edge=rgb(220, 30, 30), w=0.9)
    sphere(im, 26, 25, 4.5, rgb(250, 200, 40), 0.7)
    poly(im, [(24, 29), (28, 29), (27, 30.5), (25, 30.5)], rgb(160, 110, 10))
    return im

def ico_xcalc():
    """Apex Calc: a calculator in front of a worksheet's grid, a sum sign on its display"""
    im = new()
    poly(im, [(2, 2), (24, 2), (24, 22), (2, 22)], WHITE, rgb(225, 235, 225), (2, 2), (24, 22), edge=rgb(70, 110, 70), w=0.5)
    for k in range(1, 5): line(im, [(2, 2 + k * 4), (24, 2 + k * 4)], rgb(120, 170, 120), 0.4)
    for k in range(1, 4): line(im, [(2 + k * 6, 2), (2 + k * 6, 22)], rgb(120, 170, 120), 0.4)
    box(im, 12, 10, 16, 20, 2.5, 1.5, rgb(60, 90, 160))
    poly(im, [(14, 12), (26, 12), (26, 16), (14, 16)], rgb(170, 210, 170), rgb(110, 150, 110), (14, 12), (14, 16), edge=rgb(20, 30, 20), w=0.4)
    text(im, 20, 14, 'Σ', rgb(20, 40, 20), 5)
    for r_ in range(3):
        for c_ in range(3):
            x, y = 14.5 + c_ * 4, 18 + r_ * 3.6
            col = rgb(250, 140, 40) if (c_ == 2 and r_ == 2) else rgb(240, 242, 248)
            poly(im, [(x, y), (x + 3, y), (x + 3, y + 2.6), (x, y + 2.6)], col, dim(col, 0.4), (x, y), (x + 3, y + 2.6), edge=rgb(20, 20, 40), w=0.3)
    return im

def ico_xtimer():
    """Apex Timer: a twin-bell alarm clock"""
    im = new()
    line(im, [(8, 28), (6, 31)], rgb(60, 60, 70), 1.4); line(im, [(24, 28), (26, 31)], rgb(60, 60, 70), 1.4)
    for cx in (7.5, 24.5): sphere(im, cx, 7, 5, rgb(240, 200, 60), 0.8)
    line(im, [(13, 2.5), (19, 2.5)], rgb(80, 80, 90), 1.2); line(im, [(16, 2.5), (16, 5)], rgb(80, 80, 90), 1.0)
    ellipse(im, (4, 6, 28, 30), rgb(230, 60, 50), rgb(130, 15, 10), (4, 6), (28, 30), edge=rgb(60, 10, 5), w=0.6)
    ellipse(im, (7, 9, 25, 27), WHITE, rgb(215, 215, 220), (7, 9), (25, 27), edge=rgb(90, 90, 100), w=0.4)
    for k in range(12):
        a = k * math.pi / 6
        line(im, [(16 + 7.6 * math.sin(a), 18 - 7.6 * math.cos(a)), (16 + 8.4 * math.sin(a), 18 - 8.4 * math.cos(a))], rgb(40, 40, 50), 0.5)
    line(im, [(16, 18), (16, 12.5)], rgb(20, 20, 30), 0.9); line(im, [(16, 18), (20.5, 20.5)], rgb(20, 20, 30), 0.8)
    return im

def ico_xmgr():
    """Office Manager: an open folder with the suite's four coloured tiles rising out of it"""
    im = new()
    poly(im, [(2, 9), (11, 9), (13, 12), (29, 12), (29, 28), (2, 28)], rgb(214, 160, 40), rgb(160, 110, 20), (2, 9), (29, 28), edge=rgb(90, 60, 10), w=0.6)
    for k, c in enumerate((rgb(50, 100, 220), rgb(40, 160, 70), rgb(250, 140, 30), rgb(170, 40, 110))):
        x, y = 7 + (k % 2) * 9, 2 + (k // 2) * 8
        poly(im, [(x, y), (x + 8, y), (x + 8, y + 7), (x, y + 7)], lit(c, 0.3), dim(c, 0.3), (x, y), (x + 8, y + 7), edge=dim(c, 0.6), w=0.4)
    poly(im, [(2, 16), (31, 16), (28, 29), (2, 29)], rgb(255, 225, 120), rgb(220, 170, 50), (2, 16), (28, 29), edge=rgb(110, 75, 15), w=0.6)
    return im

ICONS += [ico_xcal, ico_xcalc, ico_xtimer, ico_xmgr]

# ------------------------------------------------------------------ the programs on floppy disks of their own
def ico_shelves():
    """Apex Shelves: a bookshelf of coloured spines, one book leaning, a magnifying glass"""
    im = new()
    poly(im, [(2, 4), (30, 4), (30, 29), (2, 29)], rgb(170, 110, 55), rgb(100, 60, 25), (2, 4), (30, 29), edge=rgb(60, 35, 10), w=0.6)
    poly(im, [(4, 6), (28, 6), (28, 15), (4, 15)], rgb(70, 40, 15)); poly(im, [(4, 17), (28, 17), (28, 27), (4, 27)], rgb(70, 40, 15))
    cols = [rgb(200, 40, 40), rgb(40, 90, 200), rgb(40, 150, 70), rgb(230, 180, 40), rgb(140, 50, 160), rgb(220, 110, 30)]
    x = 4.5
    for k, w_ in enumerate((3, 2.5, 3.5, 2.5, 3, 3)):
        c = cols[k]; poly(im, [(x, 7 + (k % 2)), (x + w_, 7 + (k % 2)), (x + w_, 15), (x, 15)], lit(c, 0.2), dim(c, 0.35), (x, 0), (x + w_, 0), edge=dim(c, 0.6), w=0.3)
        line(im, [(x + 0.5, 9.5), (x + w_ - 0.5, 9.5)], rgb(250, 230, 150), 0.4); x += w_ + 0.3
    x = 4.5
    for k, w_ in enumerate((3, 3.5, 2.5, 3)):
        c = cols[(k + 3) % 6]; poly(im, [(x, 18 + (k % 2)), (x + w_, 18 + (k % 2)), (x + w_, 27), (x, 27)], lit(c, 0.2), dim(c, 0.35), (x, 0), (x + w_, 0), edge=dim(c, 0.6), w=0.3); x += w_ + 0.3
    poly(im, [(18, 27), (21, 19), (24, 20), (21, 27)], rgb(40, 150, 140), rgb(10, 80, 80), (18, 19), (24, 27), edge=rgb(10, 50, 50), w=0.3)
    lens(im, 24, 22, 5)
    return im

def ico_encyc():
    """Apex Encyclopedia: a globe on its stand before an open book"""
    im = new()
    poly(im, [(1, 22), (16, 25), (31, 22), (31, 29), (16, 31), (1, 29)], WHITE, rgb(205, 205, 215), (1, 22), (31, 31), edge=rgb(60, 60, 80), w=0.6)
    line(im, [(16, 25), (16, 31)], rgb(120, 120, 140), 0.5)
    for k in range(3): line(im, [(4, 25.5 + k * 1.3), (13, 27.2 + k * 1.3)], rgb(150, 150, 170), 0.35); line(im, [(19, 27.2 + k * 1.3), (28, 25.5 + k * 1.3)], rgb(150, 150, 170), 0.35)
    line(im, [(16, 20), (16, 24)], rgb(120, 90, 40), 1.2)
    sphere(im, 16, 11, 9, rgb(40, 110, 220), 0.55)
    for pts in ([(10, 7), (13, 5), (15, 7), (14, 10), (11, 11)], [(17, 12), (21, 10), (23, 13), (20, 17), (17, 16)], [(12, 14), (14, 15), (13, 18)]):
        poly(im, pts, rgb(70, 170, 70), rgb(30, 110, 40), (10, 4), (22, 18))
    line(im, [(16 + 10.5 * math.cos(t / 10.0), 11 + 10.5 * math.sin(t / 10.0)) for t in range(-28, 6)], rgb(200, 160, 60), 0.9)
    return im

def ico_cash():
    """Apex Cash: a cheque book with a stack of gold coins in front"""
    im = new()
    poly(im, [(3, 5), (27, 3), (29, 19), (5, 21)], rgb(150, 210, 160), rgb(90, 160, 110), (3, 3), (29, 21), edge=rgb(30, 80, 40), w=0.6)
    for k in range(3): line(im, [(7, 10 + k * 3), (24, 8.6 + k * 3)], rgb(40, 100, 60), 0.4)
    text(im, 21, 14.5, '$', rgb(20, 80, 40), 7)
    for k in range(4):
        y = 27 - k * 2.4
        ellipse(im, (6, y - 2.5, 19, y + 2.5), rgb(255, 215, 60), rgb(190, 140, 20), (6, y - 2.5), (19, y + 2.5), edge=rgb(120, 80, 0), w=0.5)
    ellipse(im, (17, 22, 28, 30), rgb(255, 225, 80), rgb(200, 150, 20), (17, 22), (28, 30), edge=rgb(120, 80, 0), w=0.5)
    return im

def ico_arcade():
    """Apex Arcade: an arcade cabinet, its screen glowing, a joystick and two buttons"""
    im = new()
    poly(im, [(7, 2), (25, 2), (25, 30), (7, 30)], rgb(90, 40, 170), rgb(40, 10, 90), (7, 2), (25, 30), edge=rgb(20, 5, 50), w=0.6)
    poly(im, [(7, 2), (25, 2), (25, 6), (7, 6)], rgb(250, 200, 40), rgb(220, 120, 20), (0, 2), (0, 6))
    poly(im, [(9, 8), (23, 8), (23, 18), (9, 18)], rgb(10, 20, 30), edge=rgb(150, 150, 160), w=0.5)
    for (x, y, c) in ((12, 11, rgb(80, 255, 120)), (16, 13, rgb(255, 80, 80)), (19, 11, rgb(80, 200, 255)), (14, 15.5, rgb(255, 255, 90))):
        poly(im, [(x, y), (x + 1.6, y), (x + 1.6, y + 1.6), (x, y + 1.6)], c)
    poly(im, [(5, 20), (27, 20), (27, 24), (5, 24)], rgb(150, 150, 170), rgb(90, 90, 110), (0, 20), (0, 24), edge=rgb(40, 40, 50), w=0.4)
    line(im, [(11, 22), (11, 18.5)], rgb(30, 30, 30), 0.8); sphere(im, 11, 18, 1.6, rgb(230, 30, 30), 0.7)
    sphere(im, 19, 22, 1.3, rgb(40, 120, 250), 0.7); sphere(im, 22.5, 22, 1.3, rgb(250, 200, 30), 0.7)
    return im

def ico_gamepack():
    """Apex Entertainment Pack: a die and a playing card fanned with a chess pawn"""
    im = new()
    poly(im, [(14, 3), (28, 5), (25, 27), (11, 25)], WHITE, rgb(225, 225, 235), (11, 3), (28, 27), edge=rgb(50, 50, 70), w=0.6)
    text(im, 20, 14, '♥', rgb(220, 30, 40), 11)
    box(im, 3, 16, 12, 12, 3, 2, rgb(230, 40, 40))
    for (x, y) in ((6, 19.5), (9.5, 23), (13, 26.5)): sphere(im, x, y + 1.5, 1.1, WHITE, 0.4)
    return im

def ico_g_patience():
    """Patience: two cards, a red ace over a black king"""
    im = new()
    poly(im, [(4, 3), (20, 3), (20, 25), (4, 25)], WHITE, rgb(220, 220, 230), (4, 3), (20, 25), edge=rgb(40, 40, 60), w=0.6)
    text(im, 12, 13, '♠', rgb(20, 20, 30), 12)
    poly(im, [(12, 8), (28, 8), (28, 30), (12, 30)], WHITE, rgb(225, 225, 235), (12, 8), (28, 30), edge=rgb(40, 40, 60), w=0.6)
    text(im, 20, 19, 'A', rgb(210, 30, 40), 10)
    return im

def ico_g_tiles():
    """Tile Garden: three ivory tiles stacked, a flower and a bamboo stem on them"""
    im = new()
    for k, (x, y) in enumerate(((3, 12), (11, 6), (17, 14))):
        box(im, x, y, 11, 14, 2, 2, rgb(245, 235, 205))
    sphere(im, 16.5, 12, 2.5, rgb(230, 60, 110), 0.6)
    line(im, [(22.5, 18), (22.5, 26)], rgb(40, 150, 60), 1.4); line(im, [(22.5, 21), (25, 19)], rgb(40, 150, 60), 0.8)
    ellipse(im, (5, 16, 11, 22), rgb(40, 100, 200), edge=rgb(10, 40, 120), w=0.5)
    return im

def ico_g_reversi():
    """Flip Side: a green board, black and white discs"""
    im = new()
    poly(im, [(2, 4), (30, 4), (30, 28), (2, 28)], rgb(40, 150, 70), rgb(20, 90, 40), (2, 4), (30, 28), edge=rgb(10, 50, 20), w=0.6)
    for k in range(1, 4): line(im, [(2 + k * 7, 4), (2 + k * 7, 28)], rgb(10, 60, 25), 0.4); line(im, [(2, 4 + k * 6), (30, 4 + k * 6)], rgb(10, 60, 25), 0.4)
    for (x, y, c) in ((12.5, 13, rgb(30, 30, 35)), (19.5, 13, WHITE), (12.5, 19, WHITE), (19.5, 19, rgb(30, 30, 35)), (26.5, 13, rgb(30, 30, 35))):
        sphere(im, x, y, 2.8, c, 0.6)
    return im

def ico_g_pipes():
    """Waterworks: pipes in a grid, water running through"""
    im = new()
    poly(im, [(2, 2), (30, 2), (30, 30), (2, 30)], rgb(180, 180, 195), rgb(130, 130, 150), (2, 2), (30, 30), edge=rgb(60, 60, 70), w=0.5)
    line(im, [(4, 9), (16, 9), (16, 23), (28, 23)], rgb(90, 90, 100), 4.2)
    line(im, [(4, 9), (16, 9), (16, 17)], rgb(40, 140, 250), 2.4)
    line(im, [(16, 17), (16, 23), (28, 23)], rgb(220, 220, 230), 2.4)
    return im

def ico_g_lights():
    """Switchboard: a grid of square lamps, some lit"""
    im = new()
    poly(im, [(2, 2), (30, 2), (30, 30), (2, 30)], rgb(60, 60, 75), rgb(25, 25, 35), (2, 2), (30, 30), edge=rgb(10, 10, 20), w=0.5)
    on = {(0, 1), (1, 0), (1, 1), (1, 2), (2, 1), (3, 3), (0, 3)}
    for r_ in range(4):
        for c_ in range(4):
            x, y = 4 + c_ * 6.5, 4 + r_ * 6.5
            col = rgb(255, 220, 60) if (r_, c_) in on else rgb(90, 90, 110)
            poly(im, [(x, y), (x + 5, y), (x + 5, y + 5), (x, y + 5)], lit(col, 0.3), dim(col, 0.3), (x, y), (x + 5, y + 5), edge=rgb(10, 10, 20), w=0.3)
    return im

def ico_g_rocks():
    """Star Rocks: a little ship firing at a tumbling rock in space"""
    im = new()
    poly(im, [(1, 1), (31, 1), (31, 31), (1, 31)], rgb(10, 10, 30))
    for (x, y) in ((5, 6), (26, 4), (8, 27), (28, 20)): poly(im, [(x, y), (x + 0.8, y), (x + 0.8, y + 0.8), (x, y + 0.8)], WHITE)
    poly(im, [(17, 5), (25, 4), (29, 10), (26, 16), (19, 15), (15, 10)], rgb(150, 120, 100), rgb(80, 60, 50), (15, 4), (29, 16), edge=rgb(200, 180, 160), w=0.6)
    poly(im, [(6, 26), (13, 20), (11, 27)], rgb(200, 220, 255), rgb(100, 130, 200), (6, 20), (13, 27), edge=WHITE, w=0.5)
    line(im, [(14, 19), (16.5, 16.5)], rgb(255, 240, 80), 0.8)
    return im

def ico_g_bricks():
    """Brick Blaster: a wall of bricks, a ball and a paddle"""
    im = new()
    poly(im, [(1, 1), (31, 1), (31, 31), (1, 31)], rgb(15, 15, 40))
    for r_, c in enumerate((rgb(230, 50, 50), rgb(250, 150, 30), rgb(240, 220, 40), rgb(60, 200, 80))):
        for k in range(4):
            if (r_, k) in ((2, 1), (3, 2)): continue
            x, y = 2.5 + k * 7, 3 + r_ * 3.5
            poly(im, [(x, y), (x + 6, y), (x + 6, y + 2.6), (x, y + 2.6)], lit(c, 0.2), dim(c, 0.3), (x, y), (x, y + 2.6))
    sphere(im, 15, 21, 1.6, WHITE, 0.6)
    poly(im, [(9, 27), (21, 27), (21, 29), (9, 29)], rgb(180, 200, 255), rgb(90, 110, 200), (0, 27), (0, 29))
    return im

def ico_g_munch():
    """Maze Muncher: a round green critter in a blue maze, dots ahead"""
    im = new()
    poly(im, [(1, 1), (31, 1), (31, 31), (1, 31)], rgb(5, 5, 20))
    line(im, [(3, 3), (29, 3), (29, 29), (3, 29), (3, 3)], rgb(40, 80, 240), 1.0)
    line(im, [(9, 9), (23, 9)], rgb(40, 80, 240), 1.0); line(im, [(9, 23), (23, 23)], rgb(40, 80, 240), 1.0)
    sphere(im, 11, 16, 4.5, rgb(80, 220, 90), 0.6)
    poly(im, [(11, 16), (16.5, 13.5), (16.5, 18.5)], rgb(5, 5, 20))
    sphere(im, 10.5, 13.5, 0.9, WHITE, 0.2)
    for x in (19, 23, 27): sphere(im, x, 16, 0.9, rgb(255, 230, 140), 0.3)
    return im

def ico_g_raiders():
    """Sky Raiders: a cannon below a formation of little saucers"""
    im = new()
    poly(im, [(1, 1), (31, 1), (31, 31), (1, 31)], rgb(5, 10, 25))
    for r_ in range(2):
        for k in range(3):
            x, y = 6 + k * 9, 5 + r_ * 6
            ellipse(im, (x - 3, y, x + 3, y + 2.6), rgb(250, 90, 200) if r_ else rgb(100, 230, 250), edge=WHITE, w=0.3)
            ellipse(im, (x - 1.3, y - 1.3, x + 1.3, y + 0.8), rgb(230, 230, 255))
    poly(im, [(11, 29), (21, 29), (21, 25), (17.5, 25), (17.5, 22), (14.5, 22), (14.5, 25), (11, 25)], rgb(90, 230, 90), rgb(40, 140, 40), (11, 22), (21, 29))
    line(im, [(16, 20), (16, 16)], rgb(255, 255, 120), 0.7)
    return im

def ico_g_frog():
    """Road Hopper: a frog about to cross a road, a car coming"""
    im = new()
    poly(im, [(1, 1), (31, 1), (31, 31), (1, 31)], rgb(60, 60, 70))
    poly(im, [(1, 1), (31, 1), (31, 7), (1, 7)], rgb(60, 160, 70)); poly(im, [(1, 25), (31, 25), (31, 31), (1, 31)], rgb(60, 160, 70))
    for x in range(3, 31, 8): line(im, [(x, 16), (x + 4, 16)], rgb(240, 230, 120), 0.8)
    box(im, 4, 9, 12, 5, 1.5, 1, rgb(230, 50, 50))
    sphere(im, 20, 27.5, 3.2, rgb(90, 220, 60), 0.6)
    sphere(im, 18.6, 25.2, 1.0, WHITE, 0.2); sphere(im, 21.4, 25.2, 1.0, WHITE, 0.2)
    return im

ICONS += [ico_shelves, ico_encyc, ico_cash, ico_arcade, ico_gamepack,
          ico_g_patience, ico_g_tiles, ico_g_reversi, ico_g_pipes, ico_g_lights,
          ico_g_rocks, ico_g_bricks, ico_g_munch, ico_g_raiders, ico_g_frog]

POST = {16: dos_text}       # icon number: exact pixels drawn on the 32 x 32 one

# ------------------------------------------------------------------ down to size: outline, dither
BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]

def _nearest(c, cache={}):
    if c in cache: return cache[c]
    r, g, b = c
    best, bd = 0, 1 << 30
    for i, (pr, pg, pb) in enumerate(PAL[:254]):
        d = (pr - r) ** 2 * 3 + (pg - g) ** 2 * 4 + (pb - b) ** 2 * 2
        if d < bd: best, bd = i, d
    cache[c] = PAL[best]
    return PAL[best]

def _nearest16(c, cache={}):
    """the nearest of the 16 standard colours (the look of icons on a 16-colour screen)"""
    if c in cache: return cache[c]
    r, g, b = c
    best, bd = 0, 1 << 30
    for i, (pr, pg, pb) in enumerate(PAL[:16]):
        d = (pr - r) ** 2 * 3 + (pg - g) ** 2 * 4 + (pb - b) ** 2 * 2
        if d < bd: best, bd = i, d
    cache[c] = PAL[best]
    return PAL[best]

def finish(big, size, post=None, pal16=False):
    """from 128 x 128 to size: averaged (with the see-through edges weighed right), a hard edge, a dark
       outline (darkest where the light doesn't reach: below and to the right), dithered to the palette"""
    small = big.convert('RGBa').resize((size, size), Image.BOX).convert('RGBA')
    px = small.load()
    solid = [[px[x, y][3] >= 100 for x in range(size)] for y in range(size)]
    out = Image.new('RGBA', (size, size), (0, 0, 0, 0))
    po = out.load()
    for y in range(size):
        for x in range(size):
            if not solid[y][x]: continue
            r, g, b, _ = px[x, y]
            open_ = lambda xx, yy: not (0 <= xx < size and 0 <= yy < size) or not solid[yy][xx]
            if open_(x + 1, y) or open_(x, y + 1): r, g, b = int(r * 0.12), int(g * 0.12), int(b * 0.12)
            elif open_(x - 1, y) or open_(x, y - 1): r, g, b = int(r * 0.4), int(g * 0.4), int(b * 0.4)
            t = (BAYER[y & 3][x & 3] + 0.5) / 16 - 0.5
            c = tuple(max(0, min(255, int(v + t * (48 if pal16 else 26)))) for v in (r, g, b))
            po[x, y] = (_nearest16(c) if pal16 else _nearest(c)) + (255,)
    if post:
        post(ImageDraw.Draw(out), size)
    return out

_drawn = {}
def make(i, size, pal16=False):
    """icon i at size (16, 32, 48), in the 256 colours or (pal16) the standard 16"""
    if i not in _drawn: _drawn[i] = ICONS[i]()
    return finish(_drawn[i], size, POST.get(i), pal16)
