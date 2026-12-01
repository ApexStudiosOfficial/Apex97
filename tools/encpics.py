#!/usr/bin/env python3
"""encpics.py - Apex Encyclopedia's pictures: each one drawn here (shapes, gradients), 200 x 130, then
dithered into Apex97's palette and written as PIC1 (run-length) files - see src/progs/xshell.c AppLoadPic.
"""
import math, random
from PIL import Image, ImageDraw, ImageFilter

W, H, S = 200, 130, 3           # drawn 3 times over, then shrunk (smooth edges)

def canvas(top, bottom=None):
    im = Image.new('RGB', (W * S, H * S), top)
    if bottom:
        d = ImageDraw.Draw(im)
        for y in range(H * S):
            t = y / (H * S - 1)
            d.line([(0, y), (W * S, y)], fill=tuple(int(top[i] + (bottom[i] - top[i]) * t) for i in range(3)))
    return im, ImageDraw.Draw(im)

def P(*pts): return [(x * S, y * S) for x, y in pts]
def B(x0, y0, x1, y1): return [x0 * S, y0 * S, x1 * S, y1 * S]
def circ(d, cx, cy, r, fill, outline=None, w=1): d.ellipse(B(cx - r, cy - r, cx + r, cy + r), fill=fill, outline=outline, width=w * S)
def ln(d, pts, c, w=1): d.line(P(*pts), fill=c, width=max(1, int(w * S)))
def poly(d, pts, c, outline=None): d.polygon(P(*pts), fill=c, outline=outline)
def rect(d, x0, y0, x1, y1, c, outline=None, w=1): d.rectangle(B(x0, y0, x1, y1), fill=c, outline=outline, width=w * S)
def ball(im, cx, cy, r, c, hi=0.6):
    """a shaded sphere: lit from the top left"""
    d = ImageDraw.Draw(im)
    for k in range(int(r * S), 0, -1):
        t = k / (r * S)
        col = tuple(int(c[i] * (0.45 + 0.55 * (1 - t)) + 255 * hi * (1 - t) ** 3) for i in range(3))
        col = tuple(min(255, v) for v in col)
        off = (1 - t) * r * 0.35
        d.ellipse([(cx - off) * S - k, (cy - off) * S - k, (cx - off) * S + k, (cy - off) * S + k], fill=col)
def stars(d, n, seed=1, ymax=H):
    r = random.Random(seed)
    for _ in range(n):
        x, y = r.uniform(0, W), r.uniform(0, ymax); c = r.choice([(255, 255, 255), (200, 210, 255), (255, 240, 200)])
        d.ellipse(B(x, y, x + r.uniform(0.6, 1.4), y + r.uniform(0.6, 1.4)), fill=c)
def text(d, x, y, s, c, size=12):
    from PIL import ImageFont
    try: f = ImageFont.truetype('DejaVuSans-Bold.ttf', size * S)
    except Exception: f = ImageFont.load_default()
    d.text((x * S, y * S), s, fill=c, font=f)
def done(im): return im.resize((W, H), Image.LANCZOS)

SKY, SPACE = ((120, 180, 240), (200, 230, 255)), ((5, 5, 25), (20, 15, 50))

# ------------------------------------------------------------------ space
def solar():
    im, d = canvas(*SPACE); stars(d, 60)
    ball(im, -10, 65, 40, (255, 190, 40), 0.9)
    for x, r, c in ((45, 2, (170, 160, 150)), (58, 3.5, (230, 200, 120)), (74, 3.8, (60, 120, 220)), (89, 2.8, (210, 90, 50)),
                    (113, 11, (210, 170, 120)), (145, 9, (230, 210, 150)), (170, 6, (150, 220, 230)), (189, 6, (70, 110, 230))):
        ball(im, x, 65, r, c)
    d.ellipse(B(132, 61, 158, 69), outline=(220, 200, 150), width=S)
    return done(im)
def sun():
    im, d = canvas(*SPACE); stars(d, 30)
    for k in range(12):
        a = k * math.pi / 6
        poly(d, [(100 + 52 * math.cos(a - 0.08), 65 + 52 * math.sin(a - 0.08)), (100 + 70 * math.cos(a), 65 + 70 * math.sin(a)), (100 + 52 * math.cos(a + 0.08), 65 + 52 * math.sin(a + 0.08))], (255, 150, 30))
    for k in range(48, 0, -2): circ(d, 100, 65, k, (255, int(140 + 110 * (1 - k / 48)), int(20 + 120 * (1 - k / 48) ** 2)))
    for x, y in ((85, 55), (112, 75), (92, 80)): circ(d, x, y, 2.5, (190, 90, 10))
    return done(im)
def planets():
    im, d = canvas(*SPACE); stars(d, 40)
    for x, y, r, c in ((18, 70, 4, (170, 160, 150)), (38, 70, 7, (230, 200, 120)), (60, 70, 7.5, (60, 120, 220)), (80, 70, 5, (210, 90, 50))):
        ball(im, x, y, r, c)
    ball(im, 115, 66, 18, (210, 170, 120)); ln(d, [(97, 60), (133, 60)], (170, 120, 80), 1.5); ln(d, [(98, 70), (132, 70)], (170, 120, 80), 1.5)
    d.ellipse(B(140, 60, 176, 76), outline=(220, 200, 150), width=2 * S); ball(im, 158, 68, 11, (230, 210, 150))
    ball(im, 184, 52, 7, (150, 220, 230)); ball(im, 188, 88, 7, (70, 110, 230))
    return done(im)
def mars():
    im, d = canvas(*SPACE); stars(d, 50)
    ball(im, 100, 65, 52, (200, 80, 40), 0.4)
    for x, y, r in ((80, 50, 6), (115, 80, 9), (90, 90, 4), (125, 45, 5)): circ(d, x, y, r, (160, 60, 30))
    d.ellipse(B(88, 14, 112, 22), fill=(245, 240, 240))
    ball(im, 175, 28, 4, (140, 120, 100)); ball(im, 25, 100, 3, (140, 120, 100))
    return done(im)
def jupiter():
    im, d = canvas(*SPACE); stars(d, 40)
    ball(im, 95, 65, 55, (210, 170, 120), 0.3)
    for y, c in ((40, (170, 120, 80)), (52, (230, 200, 160)), (62, (160, 110, 70)), (78, (190, 140, 90)), (92, (230, 200, 160))):
        d.chord(B(40, y - 3, 150, y + 3), 0, 360, fill=c)
    d.ellipse(B(102, 70, 122, 80), fill=(200, 80, 50))
    for x, y in ((165, 30), (172, 60), (160, 95), (185, 100)): ball(im, x, y, 3, (200, 190, 170))
    return done(im)
def moon():
    im, d = canvas(*SPACE); stars(d, 50)
    ball(im, 100, 65, 52, (200, 200, 200), 0.3)
    for x, y, r in ((80, 45, 9), (110, 85, 12), (125, 50, 6), (85, 90, 5), (65, 70, 4)): circ(d, x, y, r, (150, 150, 155))
    d.ellipse(B(108, 20, 140, 42), fill=(130, 130, 135))
    return done(im)
def starsp():
    im, d = canvas(*SPACE); stars(d, 120, 3)
    for x, y, r, c in ((40, 40, 6, (255, 120, 80)), (150, 30, 4, (255, 240, 180)), (110, 90, 8, (170, 200, 255)), (170, 100, 3, (255, 255, 255))):
        for k in range(4, 0, -1): circ(d, x, y, r * k / 2.5, tuple(int(v * (0.2 + 0.2 * (4 - k))) for v in c))
        circ(d, x, y, r * 0.5, (255, 255, 255))
    return done(im)
def galaxy():
    im, d = canvas(*SPACE); stars(d, 60, 5)
    for arm in range(2):
        for k in range(260):
            t = k / 260 * 3.2 * math.pi
            r = 6 + t * 7
            a = t + arm * math.pi
            x, y = 100 + r * math.cos(a), 65 + r * math.sin(a) * 0.45
            s = 3.5 - t / 4
            circ(d, x, y, max(1, s), (200, 190, 255) if k % 3 else (255, 230, 200))
    for k in range(10, 0, -1): circ(d, 100, 65, k * 1.6, (255, 240 - k * 8, 200 - k * 10))
    return done(im)
def comet():
    im, d = canvas(*SPACE); stars(d, 60, 7)
    for k in range(40):
        t = k / 40
        poly(d, [(70, 50), (190 - 10 * t, 10 + 30 * t), (195, 20 + 40 * t)], (int(40 + 120 * (1 - t)), int(60 + 140 * (1 - t)), int(120 + 120 * (1 - t))))
    poly(d, [(70, 50), (200, 30), (200, 60)], (150, 190, 255))
    ball(im, 68, 52, 8, (240, 250, 255), 0.9)
    poly(d, [(30, 100), (40, 95), (48, 102), (44, 112), (32, 110)], (130, 110, 90))
    return done(im)
def rocket():
    im, d = canvas((20, 30, 70), (130, 170, 230))
    poly(d, [(100, 8), (114, 34), (114, 92), (86, 92), (86, 34)], (240, 240, 245), (80, 80, 90))
    poly(d, [(100, 8), (114, 34), (86, 34)], (220, 40, 40))
    circ(d, 100, 50, 6, (90, 160, 230), (60, 60, 70))
    poly(d, [(86, 72), (70, 98), (86, 92)], (220, 40, 40)); poly(d, [(114, 72), (130, 98), (114, 92)], (220, 40, 40))
    for k in range(8):
        poly(d, [(90, 92), (110, 92), (100 + k * 2 - 7, 128)], (255, 200 - k * 15, 40))
    rect(d, 0, 118, 200, 130, (90, 90, 95))
    return done(im)

# ------------------------------------------------------------------ the Earth
def earth():
    im, d = canvas(*SPACE); stars(d, 50)
    ball(im, 100, 65, 55, (40, 100, 210), 0.4)
    for pts in ([(70, 30), (95, 25), (100, 45), (85, 60), (75, 50)], [(105, 60), (130, 55), (140, 80), (120, 100), (108, 85)], [(60, 75), (75, 72), (80, 95), (65, 100)]):
        poly(d, pts, (60, 150, 70))
    d.ellipse(B(80, 12, 120, 22), fill=(245, 250, 255))
    return done(im)
def volcano():
    im, d = canvas((230, 150, 90), (130, 160, 200))
    for k in range(5): circ(d, 95 + k * 10, 20 - k * 2, 10 + k * 3, (100 - k * 8, 100 - k * 8, 105 - k * 8))
    poly(d, [(20, 130), (85, 40), (115, 40), (185, 130)], (110, 80, 60))
    poly(d, [(85, 40), (115, 40), (108, 52), (92, 52)], (255, 120, 20))
    for x0, x1 in ((95, 70), (105, 130), (100, 102)): ln(d, [(100, 48), (x0, 80), (x1, 128)], (255, 90, 10), 3)
    return done(im)
def quake():
    im, d = canvas(*SKY)
    rect(d, 0, 80, 200, 130, (140, 110, 80))
    ln(d, [(0, 82), (60, 78), (100, 85), (140, 76), (200, 82)], (90, 70, 50), 1)
    ln(d, [(100, 80), (95, 95), (105, 105), (97, 130)], (40, 30, 20), 3)
    for x, h in ((30, 40), (150, 50)):
        rect(d, x, 80 - h, x + 22, 80, (220, 210, 190), (90, 90, 90))
        for r in range(3): rect(d, x + 4, 80 - h + 6 + r * 12, x + 9, 80 - h + 11 + r * 12, (100, 150, 220)); rect(d, x + 13, 80 - h + 6 + r * 12, x + 18, 80 - h + 11 + r * 12, (100, 150, 220))
    for k in range(3): d.arc(B(70 - k * 10, 90 - k * 10, 130 + k * 10, 130 + k * 10), 200, 340, fill=(250, 200, 50), width=2 * S)
    return done(im)
def atmos():
    im, d = canvas((5, 5, 30))
    for k, c in enumerate(((10, 15, 60), (40, 60, 140), (90, 140, 220), (150, 200, 245))):
        d.ellipse(B(-100, 40 + k * 18, 300, 400), fill=c)
    d.ellipse(B(-100, 112, 300, 400), fill=(60, 140, 70))
    text(d, 10, 20, 'thermosphere', (180, 180, 220), 7); text(d, 10, 50, 'stratosphere', (220, 230, 255), 7); text(d, 10, 86, 'troposphere', (30, 40, 80), 7)
    return done(im)
def weather():
    im, d = canvas(*SKY)
    ball(im, 50, 40, 20, (255, 210, 40), 0.8)
    for x, y, r in ((95, 45, 18), (120, 38, 22), (145, 47, 17), (110, 55, 15), (135, 57, 15)): circ(d, x, y, r, (110, 115, 130))
    for k in range(12): ln(d, [(95 + k * 5, 72), (90 + k * 5, 85)], (60, 100, 220), 1.5)
    poly(d, [(128, 70), (120, 92), (128, 90), (122, 112), (140, 84), (131, 86), (138, 70)], (255, 230, 50))
    rect(d, 0, 118, 200, 130, (80, 150, 70))
    return done(im)
def water():
    im, d = canvas(*SKY)
    poly(d, [(0, 130), (0, 90), (60, 95), (110, 130)], (50, 110, 200))
    poly(d, [(110, 130), (150, 40), (200, 70), (200, 130)], (110, 140, 90)); poly(d, [(140, 62), (150, 40), (160, 55)], (250, 250, 255))
    for x, y, r in ((120, 22, 14), (140, 18, 16), (158, 26, 12)): circ(d, x, y, r, (240, 240, 245))
    for k in range(5): ln(d, [(130 + k * 6, 40), (128 + k * 6, 52)], (70, 120, 230), 1.2)
    for k in range(4): ln(d, [(30 + k * 12, 85), (40 + k * 12, 45)], (200, 220, 255), 1); poly(d, [(40 + k * 12, 45), (37 + k * 12, 50), (43 + k * 12, 50)], (200, 220, 255))
    ln(d, [(160, 60), (130, 100), (100, 120)], (60, 120, 220), 2)
    ball(im, 22, 22, 12, (255, 210, 40), 0.8)
    return done(im)
def river():
    im, d = canvas(*SKY)
    rect(d, 0, 40, 200, 130, (90, 160, 80))
    poly(d, [(0, 40), (40, 20), (80, 40)], (120, 130, 140)); poly(d, [(60, 40), (110, 10), (160, 40)], (130, 140, 150)); poly(d, [(95, 19), (110, 10), (125, 19)], (250, 250, 255))
    pts = [(110, 40), (100, 55), (120, 70), (85, 90), (115, 110), (100, 130)]
    for w, c in ((10, (40, 100, 200)), (6, (70, 140, 230))): ln(d, pts, c, w)
    for x, y in ((30, 70), (40, 100), (160, 80), (175, 110)): circ(d, x, y, 7, (40, 120, 50)); rect(d, x - 1, y + 5, x + 1, y + 12, (90, 60, 30))
    return done(im)
def mountain():
    im, d = canvas(*SKY)
    poly(d, [(0, 130), (70, 25), (120, 80), (150, 45), (200, 110), (200, 130)], (110, 100, 110))
    poly(d, [(57, 45), (70, 25), (84, 46), (76, 42), (70, 48), (63, 42)], (250, 250, 255))
    poly(d, [(141, 58), (150, 45), (160, 60), (152, 56)], (250, 250, 255))
    rect(d, 0, 110, 200, 130, (70, 140, 60))
    for x in range(5, 200, 14): poly(d, [(x, 116), (x + 6, 100), (x + 12, 116)], (30, 100, 50))
    return done(im)

# ------------------------------------------------------------------ living things
def plant():
    im, d = canvas((210, 235, 255))
    rect(d, 0, 95, 200, 130, (120, 80, 50))
    ln(d, [(100, 95), (100, 30)], (60, 140, 50), 3)
    for y, s in ((75, 1), (60, -1), (45, 1)): d.ellipse(B(100 if s > 0 else 66, y - 7, 134 if s > 0 else 100, y + 7), fill=(60, 170, 60))
    for k in range(8): circ(d, 100 + 10 * math.cos(k * 0.785), 25 + 10 * math.sin(k * 0.785), 6, (250, 200, 30))
    circ(d, 100, 25, 6, (150, 90, 20))
    for x0, x1 in ((100, 80), (100, 120), (100, 95)): ln(d, [(x0, 95), (x1, 120)], (230, 210, 180), 1)
    return done(im)
def photo():
    im, d = canvas((210, 235, 255))
    ball(im, 25, 22, 14, (255, 210, 40), 0.8)
    for k in range(4): ln(d, [(40, 30 + k * 6), (95, 50 + k * 8)], (250, 210, 40), 1)
    d.ellipse(B(80, 40, 170, 100), fill=(60, 170, 60)); ln(d, [(85, 70), (165, 70)], (40, 120, 40), 1.5)
    text(d, 120, 10, 'CO2', (80, 80, 80), 9); text(d, 140, 105, 'O2', (40, 100, 200), 9); text(d, 10, 105, 'water', (40, 100, 200), 8)
    ln(d, [(118, 22), (112, 42)], (80, 80, 80), 1); ln(d, [(140, 95), (145, 105)], (40, 100, 200), 1); ln(d, [(40, 108), (85, 85)], (40, 100, 200), 1)
    return done(im)
def tree():
    im, d = canvas(*SKY)
    rect(d, 0, 110, 200, 130, (80, 150, 60))
    poly(d, [(92, 120), (108, 120), (105, 70), (95, 70)], (110, 70, 40))
    for x, y, r in ((100, 45, 32), (75, 60, 22), (125, 60, 22), (100, 70, 20)): circ(d, x, y, r, (40, 130, 50))
    for x, y in ((85, 40), (115, 50), (100, 30)): circ(d, x, y, 8, (60, 160, 70))
    return done(im)
def flower():
    im, d = canvas((230, 245, 255))
    ln(d, [(100, 130), (100, 70)], (60, 140, 50), 3)
    for k in range(6):
        a = k * math.pi / 3
        d.ellipse(B(100 + 26 * math.cos(a) - 16, 55 + 26 * math.sin(a) - 12, 100 + 26 * math.cos(a) + 16, 55 + 26 * math.sin(a) + 12), fill=(230, 70, 130))
    circ(d, 100, 55, 13, (250, 210, 40))
    for k in range(6): ln(d, [(100, 55), (100 + 10 * math.cos(k + 0.3), 55 + 10 * math.sin(k + 0.3))], (150, 90, 20), 1)
    d.ellipse(B(102, 95, 130, 108), fill=(60, 160, 60))
    return done(im)
def insect():
    im, d = canvas((230, 240, 210))
    for x, y in ((80, 50), (120, 50)): d.ellipse(B(x - 25, y - 15, x + 25, y + 15), fill=(210, 230, 255), outline=(120, 140, 170), width=S)
    d.ellipse(B(60, 62, 140, 82), fill=(60, 50, 40)); circ(d, 145, 72, 9, (60, 50, 40)); circ(d, 148, 69, 2.5, (240, 240, 240))
    for k in range(3):
        for s in (1, -1): ln(d, [(85 + k * 15, 72), (78 + k * 15, 72 + 22 * s)], (60, 50, 40), 1.5)
    ln(d, [(150, 65), (165, 45)], (60, 50, 40), 1); ln(d, [(152, 66), (172, 55)], (60, 50, 40), 1)
    for k in range(3): rect(d, 68 + k * 20, 63, 74 + k * 20, 81, (230, 200, 40))
    return done(im)
def butterfly():
    im, d = canvas((210, 240, 220))
    for s in (1, -1):
        d.ellipse(B(100 + s * 5 - (60 if s < 0 else 0), 20, 100 + s * 5 + (60 if s > 0 else 0), 70), fill=(240, 140, 30), outline=(40, 30, 20), width=2 * S)
        d.ellipse(B(100 + s * 5 - (40 if s < 0 else 0), 62, 100 + s * 5 + (40 if s > 0 else 0), 105), fill=(240, 140, 30), outline=(40, 30, 20), width=2 * S)
        circ(d, 100 + s * 40, 40, 6, (40, 30, 20)); circ(d, 100 + s * 28, 82, 5, (40, 30, 20))
    d.ellipse(B(96, 25, 104, 105), fill=(40, 30, 20))
    ln(d, [(100, 27), (88, 10)], (40, 30, 20), 1); ln(d, [(100, 27), (112, 10)], (40, 30, 20), 1)
    return done(im)
def bird():
    im, d = canvas(*SKY)
    ln(d, [(20, 100), (180, 100)], (110, 70, 40), 3)
    d.ellipse(B(70, 55, 130, 95), fill=(200, 60, 40)); circ(d, 128, 55, 15, (200, 60, 40))
    d.ellipse(B(80, 62, 118, 85), fill=(150, 40, 30))
    poly(d, [(141, 52), (156, 56), (141, 60)], (240, 180, 40)); circ(d, 132, 51, 2.5, (20, 20, 20))
    poly(d, [(72, 70), (40, 62), (45, 82)], (150, 40, 30))
    ln(d, [(95, 95), (95, 100)], (200, 140, 40), 1.5); ln(d, [(108, 95), (108, 100)], (200, 140, 40), 1.5)
    d.ellipse(B(110, 63, 128, 80), fill=(240, 220, 200))
    return done(im)
def fish():
    im, d = canvas((20, 90, 160), (10, 40, 100))
    for x, y in ((30, 20), (170, 100), (40, 110)): circ(d, x, y, 3, (180, 220, 255))
    d.ellipse(B(45, 40, 145, 90), fill=(250, 150, 40)); poly(d, [(50, 65), (15, 40), (20, 65), (15, 90)], (240, 120, 30))
    circ(d, 125, 58, 5, (255, 255, 255)); circ(d, 126, 58, 2.5, (10, 10, 10))
    d.arc(B(100, 45, 118, 85), 280, 80, fill=(200, 90, 20), width=2 * S)
    poly(d, [(80, 42), (95, 25), (110, 43)], (240, 120, 30))
    for k in range(4): d.arc(B(60 + k * 10, 55, 72 + k * 10, 75), 300, 60, fill=(220, 120, 30), width=S)
    return done(im)
def mammal():
    im, d = canvas(*SKY)
    rect(d, 0, 105, 200, 130, (120, 170, 70))
    d.ellipse(B(50, 50, 140, 100), fill=(150, 110, 70)); circ(d, 145, 55, 20, (150, 110, 70))
    poly(d, [(132, 38), (138, 20), (146, 37)], (130, 90, 55)); poly(d, [(148, 37), (158, 20), (160, 40)], (130, 90, 55))
    circ(d, 152, 52, 3, (20, 20, 20)); circ(d, 162, 62, 4, (40, 30, 30))
    for x in (60, 75, 115, 128): rect(d, x, 90, x + 8, 112, (130, 90, 55))
    ln(d, [(52, 65), (32, 50)], (130, 90, 55), 4)
    return done(im)
def dino():
    im, d = canvas((240, 200, 140), (150, 190, 120))
    poly(d, [(15, 100), (60, 70), (90, 60), (125, 62), (150, 30), (165, 22), (185, 28), (178, 40), (160, 45), (150, 72), (145, 95), (125, 100), (120, 120), (108, 120), (105, 100), (80, 100), (75, 120), (63, 120), (62, 98)], (90, 140, 70))
    circ(d, 170, 30, 2, (20, 20, 20))
    for k in range(6): poly(d, [(70 + k * 12, 65 - k * 1.2), (76 + k * 12, 52 - k), (82 + k * 12, 63 - k * 1.2)], (200, 120, 50))
    rect(d, 0, 120, 200, 130, (130, 110, 70))
    return done(im)

# ------------------------------------------------------------------ the body
def body():
    im, d = canvas((235, 240, 250))
    circ(d, 100, 20, 13, (240, 200, 170))
    poly(d, [(80, 36), (120, 36), (126, 80), (74, 80)], (80, 130, 210))
    ln(d, [(80, 40), (58, 75)], (240, 200, 170), 6); ln(d, [(120, 40), (142, 75)], (240, 200, 170), 6)
    ln(d, [(88, 80), (85, 125)], (60, 60, 90), 8); ln(d, [(112, 80), (115, 125)], (60, 60, 90), 8)
    circ(d, 106, 52, 5, (220, 50, 60))
    return done(im)
def heart():
    im, d = canvas((250, 235, 235))
    circ(d, 80, 55, 28, (200, 40, 50)); circ(d, 120, 55, 28, (200, 40, 50))
    poly(d, [(53, 62), (147, 62), (100, 120)], (200, 40, 50))
    ln(d, [(90, 30), (88, 10)], (60, 90, 200), 6); ln(d, [(110, 30), (115, 8)], (220, 60, 60), 6)
    ln(d, [(100, 50), (100, 105)], (150, 20, 30), 1.5); ln(d, [(65, 65), (135, 65)], (150, 20, 30), 1.5)
    return done(im)
def lungs():
    im, d = canvas((235, 240, 250))
    ln(d, [(100, 10), (100, 50)], (180, 180, 190), 6)
    ln(d, [(100, 48), (80, 60)], (180, 180, 190), 4); ln(d, [(100, 48), (120, 60)], (180, 180, 190), 4)
    d.ellipse(B(45, 35, 95, 120), fill=(230, 120, 130)); d.ellipse(B(105, 35, 155, 120), fill=(230, 120, 130))
    for x0, s in ((80, -1), (120, 1)):
        for k in range(4): ln(d, [(x0, 60), (x0 + s * (10 + k * 5), 75 + k * 10)], (200, 80, 90), 1)
    return done(im)
def brain():
    im, d = canvas((240, 235, 250))
    d.ellipse(B(35, 20, 165, 110), fill=(240, 170, 180), outline=(180, 100, 120), width=2 * S)
    ln(d, [(100, 22), (100, 108)], (180, 100, 120), 1.5)
    r = random.Random(4)
    for k in range(14):
        x, y = r.uniform(45, 155), r.uniform(30, 95)
        d.arc(B(x - 10, y - 6, x + 10, y + 6), r.uniform(0, 180), r.uniform(200, 360), fill=(190, 110, 130), width=S)
    d.ellipse(B(115, 85, 150, 112), fill=(220, 150, 160), outline=(180, 100, 120), width=S)
    return done(im)
def skeleton():
    im, d = canvas((30, 30, 50))
    W_ = (240, 240, 230)
    circ(d, 100, 18, 12, W_); circ(d, 96, 16, 2.5, (30, 30, 50)); circ(d, 104, 16, 2.5, (30, 30, 50))
    ln(d, [(100, 30), (100, 80)], W_, 3)
    for k in range(5): d.arc(B(82, 38 + k * 7, 118, 48 + k * 7), 0, 180, fill=W_, width=2 * S)
    ln(d, [(80, 36), (120, 36)], W_, 2.5)
    ln(d, [(80, 36), (68, 62), (62, 88)], W_, 2.5); ln(d, [(120, 36), (132, 62), (138, 88)], W_, 2.5)
    d.ellipse(B(84, 78, 116, 92), outline=W_, width=2 * S)
    ln(d, [(90, 90), (86, 108), (85, 126)], W_, 2.5); ln(d, [(110, 90), (114, 108), (115, 126)], W_, 2.5)
    return done(im)
def eye():
    im, d = canvas((245, 235, 225))
    d.ellipse(B(30, 35, 170, 95), fill=(255, 255, 255), outline=(120, 80, 60), width=2 * S)
    circ(d, 100, 65, 28, (70, 140, 90)); circ(d, 100, 65, 12, (10, 10, 15)); circ(d, 93, 58, 5, (255, 255, 255))
    for k in range(9): ln(d, [(40 + k * 15, 37 - (4 if 2 < k < 7 else 0)), (35 + k * 15, 25 - (4 if 2 < k < 7 else 0))], (70, 50, 40), 1)
    return done(im)

# ------------------------------------------------------------------ science, things that work
def atom():
    im, d = canvas((15, 20, 45))
    for k in range(3):
        a = k * math.pi / 3
        pts = [(100 + 80 * math.cos(t) * math.cos(a) - 28 * math.sin(t) * math.sin(a), 65 + 80 * math.cos(t) * math.sin(a) + 28 * math.sin(t) * math.cos(a)) for t in [i * math.pi / 40 for i in range(81)]]
        ln(d, pts, (120, 170, 255), 1.2)
        ball(im, pts[10 + k * 20][0], pts[10 + k * 20][1], 5, (90, 160, 255), 0.8)
    for x, y, c in ((95, 61, (230, 60, 60)), (105, 62, (200, 200, 210)), (99, 70, (200, 200, 210)), (106, 70, (230, 60, 60))): ball(im, x, y, 6, c)
    return done(im)
def bulb():
    im, d = canvas((40, 40, 60))
    for k in range(6, 0, -1): circ(d, 100, 52, 30 + k * 6, (40 + k * 12, 40 + k * 11, 60 - k * 3))
    circ(d, 100, 52, 32, (255, 245, 180))
    poly(d, [(86, 75), (114, 75), (110, 92), (90, 92)], (255, 240, 170))
    for k in range(4): rect(d, 89, 92 + k * 6, 111, 96 + k * 6, (160, 160, 170))
    ln(d, [(92, 75), (95, 50), (100, 56), (105, 50), (108, 75)], (230, 150, 40), 1.2)
    return done(im)
def magnet():
    im, d = canvas((240, 240, 245))
    d.arc(B(50, 20, 150, 120), 180, 360, fill=(210, 40, 40), width=22 * S)
    rect(d, 50, 70, 72, 110, (210, 40, 40)); rect(d, 128, 70, 150, 110, (210, 40, 40))
    rect(d, 50, 100, 72, 115, (220, 220, 225)); rect(d, 128, 100, 150, 115, (220, 220, 225))
    text(d, 55, 100, 'N', (40, 40, 40), 10); text(d, 133, 100, 'S', (40, 40, 40), 10)
    for k in range(6): ln(d, [(80 + k * 8, 118), (82 + k * 8, 126)], (90, 90, 100), 1)
    return done(im)
def prism():
    im, d = canvas((20, 20, 30))
    ln(d, [(0, 75), (85, 62)], (255, 255, 255), 3)
    cols = [(230, 40, 40), (250, 140, 30), (250, 230, 40), (60, 200, 60), (50, 120, 240), (90, 60, 200), (150, 60, 200)]
    for k, c in enumerate(cols): poly(d, [(110, 62 + k * 1.2), (200, 70 + k * 8), (200, 78 + k * 8), (110, 63.5 + k * 1.2)], c)
    poly(d, [(100, 25), (135, 95), (65, 95)], (180, 210, 230), (230, 240, 255))
    return done(im)
def rainbow():
    im, d = canvas(*SKY)
    cols = [(230, 40, 40), (250, 140, 30), (250, 230, 40), (60, 200, 60), (50, 120, 240), (90, 60, 200), (150, 60, 200)]
    for k, c in enumerate(cols): d.arc(B(20 + k * 6, 20 + k * 6, 180 - k * 6, 200 - k * 6), 180, 360, fill=c, width=6 * S)
    rect(d, 0, 112, 200, 130, (80, 160, 70))
    for x, y, r in ((40, 105, 14), (160, 105, 16), (175, 98, 12)): circ(d, x, y, r, (250, 250, 255))
    return done(im)
def sound():
    im, d = canvas((240, 235, 220))
    poly(d, [(40, 50), (60, 50), (85, 28), (85, 102), (60, 80), (40, 80)], (60, 60, 70))
    for k in range(4): d.arc(B(70 - k * 0 + k * 14, 40 - k * 12, 110 + k * 22, 90 + k * 12), 300, 60, fill=(60, 120, 220), width=3 * S)
    return done(im)
def steam():
    im, d = canvas(*SKY)
    rect(d, 0, 110, 200, 130, (100, 90, 80))
    ln(d, [(0, 112), (200, 112)], (60, 60, 60), 2)
    rect(d, 40, 60, 140, 95, (40, 60, 50)); rect(d, 130, 45, 170, 95, (40, 60, 50)); rect(d, 136, 52, 162, 70, (190, 220, 240))
    rect(d, 60, 35, 72, 60, (40, 40, 40)); rect(d, 34, 88, 175, 96, (160, 40, 30))
    for x, r in ((65, 14), (100, 14), (150, 11)): circ(d, x, 102, r, (30, 30, 30)); circ(d, x, 102, r - 4, (200, 60, 40))
    for k in range(4): circ(d, 66 - k * 10, 28 - k * 6, 7 + k * 3, (225, 225, 230))
    return done(im)
def train():
    im, d = canvas(*SKY)
    rect(d, 0, 108, 200, 130, (120, 110, 100)); ln(d, [(0, 110), (200, 110)], (70, 70, 70), 2)
    poly(d, [(10, 100), (10, 55), (150, 55), (190, 80), (190, 100)], (230, 230, 235), (60, 60, 70))
    rect(d, 10, 80, 190, 88, (210, 40, 40))
    for k in range(6): rect(d, 18 + k * 21, 62, 33 + k * 21, 74, (90, 150, 210))
    poly(d, [(152, 60), (178, 74), (152, 74)], (60, 100, 150))
    for x in (30, 50, 130, 160): circ(d, x, 103, 6, (40, 40, 40))
    return done(im)
def car():
    im, d = canvas(*SKY)
    rect(d, 0, 105, 200, 130, (80, 80, 85)); [rect(d, x, 116, x + 14, 118, (240, 230, 120)) for x in range(5, 200, 30)]
    poly(d, [(30, 95), (30, 75), (60, 72), (80, 52), (130, 52), (150, 72), (175, 76), (175, 95)], (30, 90, 200), (20, 40, 100))
    poly(d, [(84, 57), (104, 57), (104, 71), (70, 71)], (180, 220, 245)); poly(d, [(108, 57), (127, 57), (142, 71), (108, 71)], (180, 220, 245))
    for x in (60, 145): circ(d, x, 96, 12, (30, 30, 30)); circ(d, x, 96, 5, (190, 190, 200))
    rect(d, 168, 78, 175, 84, (255, 240, 150))
    return done(im)
def plane():
    im, d = canvas(*SKY)
    for x, y, r in ((40, 100, 16), (60, 95, 20), (150, 30, 12), (170, 28, 15)): circ(d, x, y, r, (250, 250, 255))
    poly(d, [(20, 66), (170, 60), (188, 66), (170, 72), (20, 70)], (235, 235, 240), (100, 100, 110))
    poly(d, [(80, 66), (120, 66), (90, 108), (75, 108)], (210, 210, 220), (100, 100, 110))
    poly(d, [(80, 64), (120, 64), (95, 28), (82, 28)], (200, 200, 210), (100, 100, 110))
    poly(d, [(25, 66), (40, 66), (30, 44), (20, 44)], (210, 40, 40))
    for k in range(8): circ(d, 60 + k * 12, 64, 1.6, (60, 100, 160))
    return done(im)
def computer():
    im, d = canvas((210, 200, 190))
    rect(d, 45, 12, 155, 82, (225, 220, 205), (120, 115, 100)); rect(d, 55, 20, 145, 72, (0, 110, 120))
    rect(d, 60, 25, 100, 50, (190, 190, 190)); rect(d, 60, 25, 100, 29, (0, 0, 130))
    rect(d, 85, 82, 115, 92, (200, 195, 180)); rect(d, 30, 96, 170, 120, (225, 220, 205), (120, 115, 100))
    for r in range(3):
        for k in range(14): rect(d, 34 + k * 9.5, 99 + r * 7, 41 + k * 9.5, 104 + r * 7, (190, 185, 170))
    d.ellipse(B(172, 102, 186, 120), fill=(225, 220, 205), outline=(120, 115, 100))
    return done(im)

# ------------------------------------------------------------------ history, places, arts
def pyramid():
    im, d = canvas((250, 200, 120), (250, 230, 180))
    ball(im, 165, 25, 12, (255, 230, 120), 0.6)
    rect(d, 0, 100, 200, 130, (230, 200, 130))
    poly(d, [(40, 105), (95, 30), (150, 105)], (220, 180, 110)); poly(d, [(95, 30), (150, 105), (118, 105)], (190, 150, 90))
    poly(d, [(130, 105), (162, 62), (195, 105)], (215, 175, 105)); poly(d, [(162, 62), (195, 105), (175, 105)], (185, 145, 85))
    poly(d, [(5, 105), (25, 80), (45, 105)], (210, 170, 100))
    return done(im)
def temple():
    im, d = canvas(*SKY)
    rect(d, 0, 110, 200, 130, (170, 160, 120))
    poly(d, [(30, 40), (100, 15), (170, 40)], (235, 230, 215), (150, 140, 120)); rect(d, 30, 40, 170, 48, (225, 220, 205))
    for k in range(8): rect(d, 36 + k * 17.5, 48, 45 + k * 17.5, 98, (240, 235, 220), (170, 160, 140))
    rect(d, 25, 98, 175, 104, (225, 220, 205)); rect(d, 20, 104, 180, 110, (210, 205, 190))
    return done(im)
def colosseum():
    im, d = canvas(*SKY)
    rect(d, 0, 108, 200, 130, (170, 150, 110))
    d.chord(B(20, 30, 180, 130), 180, 360, fill=(210, 180, 140)); rect(d, 20, 79, 180, 108, (210, 180, 140))
    poly(d, [(140, 30), (180, 79), (180, 108), (150, 108), (150, 40)], (190, 160, 120))
    for r, y in enumerate((50, 70, 90)):
        for k in range(11): d.chord(B(28 + k * 13, y - 4, 36 + k * 13, y + 10), 180, 360, fill=(110, 90, 70)); rect(d, 28 + k * 13, y + 3, 36 + k * 13, y + 12, (110, 90, 70))
    return done(im)
def castle():
    im, d = canvas(*SKY)
    rect(d, 0, 110, 200, 130, (90, 150, 70))
    rect(d, 40, 55, 160, 110, (160, 160, 165)); rect(d, 25, 35, 55, 110, (150, 150, 155)); rect(d, 145, 35, 175, 110, (150, 150, 155))
    for x0 in (25, 145):
        for k in range(3): rect(d, x0 + k * 11, 28, x0 + k * 11 + 7, 35, (150, 150, 155))
    for k in range(9): rect(d, 42 + k * 13, 48, 50 + k * 13, 55, (160, 160, 165))
    d.chord(B(85, 80, 115, 115), 180, 360, fill=(90, 60, 40)); rect(d, 85, 97, 115, 110, (90, 60, 40))
    for x in (36, 156): rect(d, x, 55, x + 8, 68, (40, 40, 50))
    ln(d, [(40, 28), (40, 10)], (80, 80, 80), 1); poly(d, [(40, 10), (55, 15), (40, 20)], (210, 40, 40))
    return done(im)
def press():
    im, d = canvas((200, 180, 150))
    rect(d, 40, 10, 52, 120, (120, 80, 40)); rect(d, 148, 10, 160, 120, (120, 80, 40)); rect(d, 40, 10, 160, 22, (120, 80, 40))
    rect(d, 96, 22, 104, 55, (90, 90, 95)); ln(d, [(70, 35), (130, 35)], (90, 90, 95), 3)
    rect(d, 60, 55, 140, 64, (110, 75, 40)); rect(d, 52, 80, 148, 90, (110, 75, 40))
    rect(d, 62, 70, 138, 80, (245, 240, 225))
    for k in range(5): ln(d, [(68, 73 + k * 1.5), (132, 73 + k * 1.5)], (60, 60, 60), 0.4)
    return done(im)
def ship():
    im, d = canvas(*SKY)
    rect(d, 0, 95, 200, 130, (40, 90, 170))
    for k in range(6): d.arc(B(k * 35, 92, k * 35 + 30, 102), 180, 360, fill=(220, 230, 255), width=S)
    poly(d, [(30, 85), (170, 85), (150, 105), (50, 105)], (120, 70, 30))
    for x, h in ((70, 70), (105, 78), (140, 60)):
        ln(d, [(x, 85), (x, 85 - h)], (90, 60, 30), 2)
        poly(d, [(x - 18, 85 - h + 8), (x + 18, 85 - h + 8), (x + 15, 80), (x - 15, 80)], (245, 240, 225))
    return done(im)
def factory():
    im, d = canvas((170, 170, 180), (220, 210, 200))
    rect(d, 0, 110, 200, 130, (90, 80, 70))
    for k in range(4): poly(d, [(20 + k * 35, 110), (20 + k * 35, 70), (55 + k * 35, 55), (55 + k * 35, 110)], (150, 70, 50), (90, 40, 30))
    for x in (40, 75): rect(d, x, 85, x + 10, 100, (240, 220, 120))
    rect(d, 160, 25, 172, 110, (130, 60, 40))
    for k in range(5): circ(d, 166 - k * 12, 18 - k * 3, 8 + k * 3, (110 - k * 5, 110 - k * 5, 115 - k * 5))
    return done(im)
def world():
    im, d = canvas((40, 100, 200))
    shapes = [  # rough, simple outlines of the continents (a cartoon map)
        [(15, 25), (50, 18), (62, 30), (55, 45), (40, 50), (35, 62), (25, 50), (12, 40)],       # North America
        [(45, 66), (60, 64), (66, 80), (57, 104), (50, 108), (47, 88)],                       # South America
        [(88, 25), (110, 20), (112, 35), (98, 40), (90, 36)],                                  # Europe
        [(90, 45), (115, 42), (122, 60), (112, 90), (102, 92), (95, 70), (88, 58)],           # Africa
        [(112, 18), (175, 15), (185, 35), (165, 50), (150, 62), (135, 55), (118, 42)],        # Asia
        [(155, 80), (178, 78), (182, 95), (160, 98)],                                          # Australia
        [(30, 118), (170, 118), (175, 128), (25, 128)]]                                        # Antarctica
    for s in shapes: poly(d, s, (70, 160, 70), (40, 110, 50))
    poly(d, shapes[-1], (240, 245, 250))
    return done(im)
def ocean():
    im, d = canvas((120, 190, 240), (10, 40, 110))
    rect(d, 0, 0, 200, 22, (170, 215, 250))
    for k in range(8): d.arc(B(k * 26, 18, k * 26 + 26, 28), 180, 360, fill=(240, 250, 255), width=S)
    d.ellipse(B(110, 60, 180, 85), fill=(70, 90, 130)); poly(d, [(112, 72), (90, 60), (95, 72), (90, 85)], (70, 90, 130))
    for x, y in ((40, 80), (55, 95), (30, 100)): d.ellipse(B(x, y, x + 14, y + 7), fill=(240, 160, 40)); poly(d, [(x, y + 3.5), (x - 5, y), (x - 5, y + 7)], (240, 160, 40))
    rect(d, 0, 118, 200, 130, (200, 180, 120))
    return done(im)
def desert():
    im, d = canvas((250, 210, 140), (255, 240, 200))
    ball(im, 160, 25, 14, (255, 230, 120), 0.7)
    for k, c in enumerate(((235, 190, 110), (225, 175, 95), (210, 160, 80))): d.chord(B(-60 + k * 70, 80 + k * 8, 100 + k * 70, 170 + k * 8), 180, 360, fill=c)
    rect(d, 40, 60, 47, 100, (60, 130, 60)); rect(d, 30, 68, 34, 82, (60, 130, 60)); rect(d, 30, 78, 40, 82, (60, 130, 60)); rect(d, 52, 70, 56, 85, (60, 130, 60)); rect(d, 47, 82, 56, 86, (60, 130, 60))
    return done(im)
def forest():
    im, d = canvas((30, 90, 40))
    r = random.Random(9)
    for k in range(40):
        x, y = r.uniform(0, 200), r.uniform(0, 130); circ(d, x, y, r.uniform(8, 20), (r.randint(20, 70), r.randint(110, 170), r.randint(30, 70)))
    for x in (30, 90, 150): rect(d, x, 60, x + 6, 130, (90, 60, 30))
    circ(d, 120, 50, 5, (240, 60, 40)); poly(d, [(124, 50), (134, 46), (130, 54)], (250, 200, 40))
    return done(im)
def ice():
    im, d = canvas((150, 200, 240), (220, 240, 255))
    poly(d, [(0, 90), (40, 60), (80, 70), (130, 50), (200, 75), (200, 130), (0, 130)], (245, 250, 255), (180, 210, 230))
    rect(d, 0, 105, 200, 130, (40, 80, 150))
    for x in (60, 75, 90):
        d.ellipse(B(x, 70, x + 12, 100), fill=(30, 30, 40)); d.ellipse(B(x + 2, 76, x + 10, 98), fill=(250, 250, 250)); circ(d, x + 6, 70, 5, (30, 30, 40)); poly(d, [(x + 10, 69), (x + 15, 71), (x + 10, 72)], (250, 180, 40))
    return done(im)
def music():
    im, d = canvas((250, 245, 230))
    for k in range(5): ln(d, [(10, 40 + k * 10), (190, 40 + k * 10)], (40, 40, 40), 0.8)
    text(d, 12, 22, '♫', (20, 20, 20), 40)
    for x, y in ((80, 75), (105, 65), (130, 55), (155, 70)):
        d.ellipse(B(x, y, x + 12, y + 9), fill=(20, 20, 20)); ln(d, [(x + 11.5, y + 4), (x + 11.5, y - 26)], (20, 20, 20), 1.2)
    return done(im)
def violin():
    im, d = canvas((250, 235, 210))
    d.ellipse(B(60, 55, 140, 125), fill=(170, 80, 20)); d.ellipse(B(68, 20, 132, 75), fill=(170, 80, 20))
    rect(d, 92, 0, 108, 50, (40, 25, 10))
    for k in range(4): ln(d, [(95 + k * 3.3, 0), (95 + k * 3.3, 110)], (230, 230, 230), 0.4)
    d.arc(B(74, 70, 90, 95), 270, 90, fill=(40, 20, 5), width=2 * S); d.arc(B(110, 70, 126, 95), 90, 270, fill=(40, 20, 5), width=2 * S)
    rect(d, 88, 105, 112, 110, (40, 25, 10))
    ln(d, [(20, 100), (180, 30)], (120, 80, 40), 1.5)
    return done(im)
def paint():
    im, d = canvas((230, 225, 215))
    rect(d, 60, 8, 150, 95, (150, 100, 50)); rect(d, 66, 14, 144, 89, (180, 220, 245))
    d.chord(B(66, 50, 144, 120), 180, 360, fill=(80, 160, 80)); ball(im, 125, 32, 8, (255, 210, 60), 0.6)
    ln(d, [(80, 95), (70, 128)], (120, 80, 40), 2); ln(d, [(130, 95), (140, 128)], (120, 80, 40), 2)
    d.ellipse(B(10, 90, 60, 125), fill=(200, 160, 110))
    for x, y, c in ((20, 100, (220, 40, 40)), (32, 96, (40, 90, 220)), (45, 102, (250, 210, 40)), (28, 112, (60, 170, 60))): circ(d, x, y, 4, c)
    return done(im)

PICS = dict(SOLAR=solar, SUN=sun, PLANETS=planets, MARS=mars, JUPITER=jupiter, MOON=moon, STARS=starsp, GALAXY=galaxy,
            COMET=comet, ROCKET=rocket, EARTH=earth, VOLCANO=volcano, QUAKE=quake, ATMOS=atmos, WEATHER=weather,
            WATER=water, RIVER=river, MOUNTAIN=mountain, PLANT=plant, PHOTO=photo, TREE=tree, FLOWER=flower,
            INSECT=insect, BFLY=butterfly, BIRD=bird, FISH=fish, MAMMAL=mammal, DINO=dino, BODY=body, HEART=heart,
            LUNGS=lungs, BRAIN=brain, SKELETON=skeleton, EYE=eye, ATOM=atom, BULB=bulb, MAGNET=magnet, PRISM=prism,
            RAINBOW=rainbow, SOUND=sound, STEAM=steam, TRAIN=train, CAR=car, PLANE=plane, COMPUTER=computer,
            PYRAMID=pyramid, TEMPLE=temple, ARENA=colosseum, CASTLE=castle, PRESS=press, SHIP=ship,
            FACTORY=factory, WORLD=world, OCEAN=ocean, DESERT=desert, FOREST=forest, ICE=ice, MUSIC=music,
            VIOLIN=violin, PAINT=paint)

def pic1(px, w, h):
    """PIC1: the header, then runs - n < 128: n+1 bytes as they are; n >= 128: the next byte n-125 times"""
    out = bytearray(b'PIC1') + w.to_bytes(2, 'little') + h.to_bytes(2, 'little')
    i, n = 0, len(px)
    lit = bytearray()
    def flush():
        nonlocal lit
        while lit:
            k = lit[:128]; out.append(len(k) - 1); out.extend(k); lit = lit[128:]
    while i < n:
        j = i
        while j < n and px[j] == px[i] and j - i < 130: j += 1
        if j - i >= 3:
            flush(); out.append(j - i + 125); out.append(px[i]); i = j
        else:
            lit.append(px[i]); i += 1
    flush()
    return bytes(out)
