/*
 * themes.c - the desktop's looks: wallpaper, sets of icons and mouse pointers, the screen savers, and
 * Desktop Themes (Apex Plus! 97), which sets them all at once from a theme.
 *
 * A theme is a .THM file in HomeDir\THEMES (plain text, Key=Value) naming its wallpaper (.WAL, a
 * picture in Apex97's colours), its colours, its pointers (.APC), its icons (.AIC), its screen saver
 * and its sounds (.WAV files in HomeDir\MEDIA, where Sounds in Control Panel finds them too).
 */
#include "apps.h"
#include <io.h>
#include <ctype.h>
#include <direct.h>

const char *SaverNames[SAVER_COUNT] = { "(None)", "Starfield", "Polygons", "Marquee", "Fireworks", "Aquarium", "Code Rain", "Pipes", "Flying Objects" };

static void ThemePath(char *Out, const char *Name) { sprintf(Out, "%s\\THEMES\\%s", HomeDir, Name); }

/* ------------------------------------------------------------------ wallpaper */
static PACKPIC Wall;

void WallReload(void)
{
    char p[96];
    PackFree(&Wall);
    if (!Set.Wallpaper[0]) return;
    ThemePath(p, Set.Wallpaper);
    if (!PackLoad(p, &Wall)) PackFree(&Wall);
}

void WallFree(void) { PackFree(&Wall); _fheapshrink(); }
BOOL WallShown(void) { return Wall.Data != NULL; }

/* a picture as it looks on the whole screen in Mode (0 centred, 1 tiled, 2 stretched), drawn into Scr
   (the screen itself, or a small one for a preview) where Clip allows */
static void PaintWall(PACKPIC *p, int Mode, RECT Scr, BYTE Back)
{
    static int map[1280];
    static BYTE row[1288], src[640];
    int x0 = MAX(Clip.x, Scr.x), x1 = MIN(Clip.x + Clip.w, Scr.x + Scr.w), y, i, have = -1;
    int fw = p->W, fh = p->H, ox = (ScreenW - fw) / 2, oy = (ScreenH - fh) / 2;
    if (x1 <= x0 || !p->Data) return;
    if (x1 - x0 > 1280) x1 = x0 + 1280;
    for (i = x0; i < x1; i++) {
        int fx = (int)((long)(i - Scr.x) * ScreenW / Scr.w);
        map[i - x0] = Mode == 2 ? (int)((long)fx * p->W / ScreenW) : Mode == 1 ? fx % fw : fx < ox || fx >= ox + fw ? -1 : fx - ox;
    }
    for (y = MAX(Clip.y, Scr.y); y < MIN(Clip.y + Clip.h, Scr.y + Scr.h); y++) {
        int fy = (int)((long)(y - Scr.y) * ScreenH / Scr.h), sy;
        sy = Mode == 2 ? (int)((long)fy * p->H / ScreenH) : Mode == 1 ? fy % fh : fy < oy || fy >= oy + fh ? -1 : fy - oy;
        if (sy < 0 || sy >= p->H) { FillRect(x0, y, x1 - x0, 1, Back); continue; }
        if (sy != have) { if (!PackRow(p, sy, src)) { FillRect(x0, y, x1 - x0, 1, Back); continue; } have = sy; }
        for (i = 0; i < x1 - x0; i++) row[i] = map[i] < 0 ? Back : src[map[i]];
        BlitRow(x0, y, x1 - x0, (BYTE FAR *)row, FALSE);
    }
}

void WallPaint(RECT Scr) { PaintWall(&Wall, Set.WallMode, Scr, Sc.Desktop); }

/* ------------------------------------------------------------------ icon sets */
/* "A97ICO1", 0, a count, then for each: its icon number (0xFFFF, 0xFFFE: the screen saver's flying
   object, two frames), 32 x 32 pixels, 16 x 16 pixels (C_CLEAR see-through) */
static BYTE FAR *Orig32[ICO_COUNT], FAR *Orig16[ICO_COUNT];
static PIC Sprite[2];

static BYTE FAR *Dup(const BYTE *b, unsigned n) { BYTE FAR *d = (BYTE FAR *)_fmalloc(n); if (d) _fmemcpy(d, b, n); return d; }

static void IconsRestore(void)
{
    int k;
    for (k = 0; k < ICO_COUNT; k++) {
        if (Orig32[k]) { _ffree(Icon32[k].Bits); Icon32[k].Bits = Orig32[k]; Orig32[k] = NULL; }
        if (Orig16[k]) { _ffree(Icon16[k].Bits); Icon16[k].Bits = Orig16[k]; Orig16[k] = NULL; }
    }
    for (k = 0; k < 2; k++) { if (Sprite[k].Bits) _ffree(Sprite[k].Bits); Sprite[k].Bits = NULL; }
}

/* Want: NULL, all of them into Icon32/Icon16; or 3 PICs for a preview (My Computer, My Documents, the Bin) */
static BOOL AicRead(const char *Name, PIC *Want)
{
    char p[96], sig[8];
    FILE *f;
    WORD n, i, id;
    static BYTE b32[1024], b16[256];
    ThemePath(p, Name);
    if ((f = fopen(p, "rb")) == NULL) return FALSE;
    if (fread(sig, 1, 8, f) != 8 || memcmp(sig, "A97ICO1", 7) || fread(&n, 2, 1, f) != 1) { fclose(f); return FALSE; }
    for (i = 0; i < n; i++) {
        if (fread(&id, 2, 1, f) != 1 || fread(b32, 1, 1024, f) != 1024 || fread(b16, 1, 256, f) != 256) break;
        if (Want) {
            int k = id == ICO_COMPUTER ? 0 : id == ICO_DOCUMENTS ? 1 : id == ICO_BIN ? 2 : -1;
            if (k >= 0 && !Want[k].Bits) { Want[k].W = Want[k].H = 32; Want[k].Bits = Dup(b32, 1024); }
        } else if (id >= 0xFFFE) {
            PIC *s = &Sprite[0xFFFF - id];
            if (!s->Bits) { s->W = s->H = 32; s->Bits = Dup(b32, 1024); }
        } else if (id < ICO_COUNT && Icon32[id].Bits && !Orig32[id]) {
            BYTE FAR *a = Dup(b32, 1024), FAR *b = Dup(b16, 256);
            if (a && b) { Orig32[id] = Icon32[id].Bits; Icon32[id].Bits = a; Orig16[id] = Icon16[id].Bits; Icon16[id].Bits = b; }
            else { if (a) _ffree(a); if (b) _ffree(b); }
        }
    }
    fclose(f);
    return TRUE;
}

void IconsReload(void)
{
    IconsRestore();
    if (Set.Icons[0]) AicRead(Set.Icons, NULL);
}

void CursorsReload(void)
{
    char p[96];
    if (!Set.Cursors[0]) { CursorLoad(NULL); return; }
    ThemePath(p, Set.Cursors);
    CursorLoad(p);
}

/* ------------------------------------------------------------------ screen savers */
static int SW, SH;
static int Rnd(int n) { return n > 0 ? rand() % n : 0; }
static const BYTE Bright[] = { C_RED, C_LIME, C_YELLOW, C_BLUE, C_FUCHSIA, C_AQUA, C_WHITE, CUBE(5, 3, 0), CUBE(5, 2, 4), CUBE(2, 5, 2) };
#define NBRIGHT (sizeof(Bright))
static BYTE Dim(BYTE c)
{
    static const BYTE dimmer[16] = { 0, 0, 0, 3, 0, 0, 6, 8, 0, 1, 2, 3, 4, 5, 6, 7 };
    if (c < 16) return dimmer[c];
    if (c >= C_CUBE && c < C_GREYS) { int k = c - C_CUBE, r = k / 36, g = k / 6 % 6, b = k % 6; return (BYTE)CUBE(r / 2, g / 2, b / 2); }
    return C_GREY;
}

/* each saver: Init once, then Step 18 times a second */
typedef struct { long x, y, z; int sx, sy, big; } STAR;
typedef struct { int x[4], y[4], dx[4], dy[4]; } POLY;
typedef struct { int x, y, vx, vy, life; BYTE c; } SPARK;
typedef struct { int x, y, dir, speed, w; BYTE c; } FISH;
typedef struct { int x, y, r, speed; } BUBBLE;
typedef struct { int head, len, speed, wait; } DROP;
typedef struct { int x, y, vx, vy, frame; } FLYER;

static union {
    struct { STAR s[90]; } star;
    struct { POLY p[2], hist[2][8]; int n; BYTE c[2]; } poly;
    struct { int x, y, w; } marq;
    struct { SPARK s[140]; int rockets; } fire;
    struct { FISH f[6]; BUBBLE b[16]; } aqua;
    struct { DROP d[160]; int cols, rows, cw, ch; } rain;
    struct { int x, y, dir, n, pipes; BYTE c; } pipe;
    struct { FLYER f[9]; } fly;
} SV;

static void StarInit(void) { int i; for (i = 0; i < 90; i++) { STAR *s = &SV.star.s[i]; s->x = Rnd(2000) - 1000; s->y = Rnd(2000) - 1000; s->z = 1 + Rnd(1000); s->sx = -1; } }
static void StarStep(void)
{
    int i;
    for (i = 0; i < 90; i++) {
        STAR *s = &SV.star.s[i];
        if (s->sx >= 0) FillRect(s->sx, s->sy, s->big, s->big, C_BLACK);
        s->z -= 14;
        if (s->z < 8) { s->x = Rnd(2000) - 1000; s->y = Rnd(2000) - 1000; s->z = 1000; s->sx = -1; continue; }
        s->sx = (int)(SW / 2 + s->x * (SW / 3) / s->z);
        s->sy = (int)(SH / 2 + s->y * (SW / 3) / s->z);
        s->big = s->z < 200 ? 2 : 1;
        if (s->sx < 0 || s->sy < 0 || s->sx >= SW - 2 || s->sy >= SH - 2) { s->z = 1000; s->x = Rnd(2000) - 1000; s->y = Rnd(2000) - 1000; s->sx = -1; continue; }
        FillRect(s->sx, s->sy, s->big, s->big, s->z < 300 ? C_WHITE : s->z < 650 ? C_SILVER : C_GREY);
    }
}

static void PolyDraw(POLY *p, BYTE c) { int k; for (k = 0; k < 4; k++) Line(p->x[k], p->y[k], p->x[(k + 1) & 3], p->y[(k + 1) & 3], c); }
static void PolyInit(void)
{
    int s, k;
    for (s = 0; s < 2; s++) for (k = 0; k < 4; k++) {
        POLY *p = &SV.poly.p[s];
        p->x[k] = Rnd(SW); p->y[k] = Rnd(SH); p->dx[k] = (Rnd(2) ? 1 : -1) * (3 + Rnd(5)); p->dy[k] = (Rnd(2) ? 1 : -1) * (3 + Rnd(5));
    }
    memset(SV.poly.hist, 0, sizeof(SV.poly.hist));
    SV.poly.n = 0;
    SV.poly.c[0] = Set.SaverColour; SV.poly.c[1] = Bright[Rnd(NBRIGHT)];
}
static void PolyStep(void)
{
    int s, k, slot = SV.poly.n % 8;
    for (s = 0; s < 2; s++) {
        POLY *p = &SV.poly.p[s];
        if (SV.poly.n >= 8) PolyDraw(&SV.poly.hist[s][slot], C_BLACK);
        for (k = 0; k < 4; k++) {
            p->x[k] += p->dx[k]; p->y[k] += p->dy[k];
            if (p->x[k] < 0 || p->x[k] >= SW) { p->dx[k] = -p->dx[k]; p->x[k] += 2 * p->dx[k]; }
            if (p->y[k] < 0 || p->y[k] >= SH) { p->dy[k] = -p->dy[k]; p->y[k] += 2 * p->dy[k]; }
        }
        SV.poly.hist[s][slot] = *p;
        PolyDraw(p, SV.poly.c[s]);
    }
    if (++SV.poly.n % 300 == 0) SV.poly.c[1] = Bright[Rnd(NBRIGHT)];
}

static void MarqInit(void) { SV.marq.w = TextWidth(&FontBold, Set.SaverText[0] ? Set.SaverText : "Apex97") * 4; SV.marq.x = SW; SV.marq.y = Rnd(SH - FontBold.Height * 4); }
static void MarqStep(void)
{
    const char *t = Set.SaverText[0] ? Set.SaverText : "Apex97";
    int h = FontBold.Height * 4;
    SV.marq.x -= 6;
    if (SV.marq.x + SV.marq.w < 0) { FillRect(0, SV.marq.y, SW, h, C_BLACK); SV.marq.x = SW; SV.marq.y = Rnd(SH - h); }
    FillRect(MAX(SV.marq.x, 0), SV.marq.y, MIN(SV.marq.w + 8, SW - MAX(SV.marq.x, 0)), h, C_BLACK);
    DrawTextScaled(&FontBold, SV.marq.x, SV.marq.y, t, Set.SaverColour, 4);
}

static void FireInit(void) { memset(&SV.fire, 0, sizeof(SV.fire)); }
static SPARK *FreeSpark(void) { int i; for (i = 0; i < 140; i++) if (SV.fire.s[i].life <= 0) return &SV.fire.s[i]; return NULL; }
static void FireStep(void)
{
    int i, k;
    SPARK *s;
    if (Rnd(18) == 0 && (s = FreeSpark()) != NULL) {     /* a rocket goes up */
        s->x = (SW / 6 + Rnd(SW * 2 / 3)) << 4; s->y = (SH - 1) << 4; s->vx = Rnd(17) - 8; s->vy = -(SH / 12 + Rnd(SH / 24)); s->life = 1000; s->c = C_WHITE;
    }
    for (i = 0; i < 140; i++) {
        s = &SV.fire.s[i];
        if (s->life <= 0) continue;
        PutPixel(s->x >> 4, s->y >> 4, C_BLACK);
        s->x += s->vx; s->y += s->vy; s->vy += 2;
        if (s->life == 1000) {      /* the rocket: at the top of its climb it bursts */
            if (s->vy >= 0) {
                BYTE c = Bright[Rnd(NBRIGHT)];
                int bx = s->x, by = s->y;
                s->life = 0;
                for (k = 0; k < 36; k++) {
                    SPARK *p = FreeSpark();
                    if (!p) break;
                    p->x = bx; p->y = by; p->vx = Rnd(65) - 32; p->vy = Rnd(65) - 40; p->life = 22 + Rnd(16); p->c = c;
                }
                continue;
            }
        } else if (--s->life == 6) s->c = Dim(s->c);
        if ((s->x >> 4) < 0 || (s->x >> 4) >= SW || (s->y >> 4) >= SH || (s->y >> 4) < 0) { s->life = 0; continue; }
        if (s->life > 0) PutPixel(s->x >> 4, s->y >> 4, s->c);
    }
}

static const BYTE Sea = CUBE(0, 0, 2);
static void FishDraw(FISH *f, BOOL Erase)
{
    int h = f->w / 2, tx = f->dir > 0 ? f->x - h / 2 : f->x + f->w + h / 2 - 1, bx = f->dir > 0 ? f->x : f->x + f->w - 1, j;
    if (Erase) { FillRect(f->x - h, f->y - 2, f->w + 2 * h, h + 4, Sea); return; }
    for (j = 0; j < h; j++) Line(bx, f->y + h / 2, tx, f->y + j, f->c);       /* the tail */
    Ellipse(f->x, f->y, f->w, h, f->c, TRUE);
    PutPixel(f->dir > 0 ? f->x + f->w - f->w / 4 : f->x + f->w / 4, f->y + h / 3, C_BLACK);
}
static const BYTE FishColours[6] = { C_YELLOW, CUBE(5, 2, 0), C_RED, C_AQUA, CUBE(5, 3, 4), C_LIME };
static void AquaInit(void)
{
    int i, x;
    FillRect(0, 0, SW, SH, Sea);
    FillRect(0, SH - SH / 12, SW, SH / 12, CUBE(4, 4, 2));
    for (x = 20; x < SW; x += 50 + Rnd(60)) {         /* weed */
        int h = SH / 5 + Rnd(SH / 4), y;
        for (y = 0; y < h; y += 2) PutPixel(x + (int)((y / 8) % 2 ? 2 : 0) + ((y / 16) % 2 ? 1 : -1), SH - SH / 12 - y, C_GREEN), PutPixel(x + 1 + ((y / 16) % 2 ? 1 : -1), SH - SH / 12 - y - 1, CUBE(0, 4, 1));
    }
    for (i = 0; i < 6; i++) {
        FISH *f = &SV.aqua.f[i];
        f->w = 24 + Rnd(30); f->dir = Rnd(2) ? 1 : -1; f->x = Rnd(SW - f->w); f->y = 20 + Rnd(SH * 2 / 3); f->speed = 1 + Rnd(3);
        f->c = FishColours[i];
    }
    for (i = 0; i < 16; i++) { BUBBLE *b = &SV.aqua.b[i]; b->x = Rnd(SW); b->y = Rnd(SH); b->r = 2 + Rnd(4); b->speed = 1 + Rnd(3); }
}
static void AquaStep(void)
{
    int i;
    for (i = 0; i < 6; i++) {
        FISH *f = &SV.aqua.f[i];
        FishDraw(f, TRUE);
        f->x += f->dir * f->speed;
        if (Rnd(8) == 0) f->y += Rnd(3) - 1;
        if (f->x < 4 || f->x + f->w > SW - 4) f->dir = -f->dir;
        if (f->y < 8) f->y = 8;
        if (f->y > SH - SH / 12 - f->w) f->y = SH - SH / 12 - f->w;
    }
    for (i = 0; i < 16; i++) {
        BUBBLE *b = &SV.aqua.b[i];
        Ellipse(b->x, b->y, b->r * 2, b->r * 2, Sea, FALSE);
        b->y -= b->speed; b->x += Rnd(3) - 1;
        if (b->y < 2) { b->y = SH - SH / 12 - 10; b->x = Rnd(SW - 10); }
        Ellipse(b->x, b->y, b->r * 2, b->r * 2, CUBE(3, 4, 5), FALSE);
    }
    for (i = 0; i < 6; i++) FishDraw(&SV.aqua.f[i], FALSE);
}

static void RainInit(void)
{
    int i;
    SV.rain.cw = 10; SV.rain.ch = FontFixed.Height + 2;
    SV.rain.cols = MIN(SW / SV.rain.cw, 160); SV.rain.rows = SH / SV.rain.ch;
    for (i = 0; i < SV.rain.cols; i++) { DROP *d = &SV.rain.d[i]; d->head = -Rnd(SV.rain.rows * 2); d->len = 6 + Rnd(SV.rain.rows / 2); d->speed = 1 + Rnd(2); d->wait = 0; }
}
static void RainChar(int col, int row, BYTE c)
{
    char s[2];
    int x = col * SV.rain.cw, y = row * SV.rain.ch;
    if (row < 0 || row >= SV.rain.rows) return;
    FillRect(x, y, SV.rain.cw, SV.rain.ch, C_BLACK);
    if (c == C_BLACK) return;
    s[0] = (char)(Rnd(3) ? '0' + Rnd(10) : 'A' + Rnd(26)); s[1] = 0;
    DrawText(&FontFixed, x + 1, y + 1, s, c);
}
static void RainStep(void)
{
    int i;
    BYTE green = Set.SaverColour && Set.SaverColour != C_YELLOW ? Set.SaverColour : C_LIME;    /* (green, unless a theme says otherwise) */
    for (i = 0; i < SV.rain.cols; i++) {
        DROP *d = &SV.rain.d[i];
        if (++d->wait < d->speed) continue;
        d->wait = 0;
        RainChar(i, d->head, green);
        d->head++;
        RainChar(i, d->head, C_WHITE);
        RainChar(i, d->head - d->len, C_BLACK);
        if (Rnd(5) == 0) RainChar(i, d->head - 1 - Rnd(d->len), Dim(green));
        if (d->head - d->len > SV.rain.rows) { d->head = -Rnd(SV.rain.rows); d->len = 6 + Rnd(SV.rain.rows / 2); d->speed = 1 + Rnd(2); }
    }
}

#define PIPE 18
static void PipeNew(void) { SV.pipe.x = Rnd(SW / PIPE); SV.pipe.y = Rnd(SH / PIPE); SV.pipe.dir = Rnd(4); SV.pipe.n = 0; SV.pipe.c = Bright[Rnd(NBRIGHT)]; SV.pipe.pipes++; }
static void PipeInit(void) { SV.pipe.pipes = 0; PipeNew(); }
static void PipeStep(void)
{
    static const int dx[4] = { 1, 0, -1, 0 }, dy[4] = { 0, 1, 0, -1 };
    int x0 = SV.pipe.x * PIPE + PIPE / 2, y0 = SV.pipe.y * PIPE + PIPE / 2, nx, ny, d = SV.pipe.dir;
    BYTE c = SV.pipe.c, dark = Dim(c);
    if (Rnd(4) == 0) { d = (d + (Rnd(2) ? 1 : 3)) & 3; Ellipse(x0 - 6, y0 - 6, 13, 13, c, TRUE); Ellipse(x0 - 3, y0 - 4, 5, 4, C_WHITE, TRUE); }
    nx = SV.pipe.x + dx[d]; ny = SV.pipe.y + dy[d];
    if (nx < 0 || ny < 0 || nx >= SW / PIPE || ny >= SH / PIPE || SV.pipe.n > 120) {
        if (SV.pipe.pipes >= 6) { FillRect(0, 0, SW, SH, C_BLACK); SV.pipe.pipes = 0; }
        PipeNew();
        return;
    }
    SV.pipe.dir = d;
    if (dx[d]) { int x = MIN(x0, x0 + dx[d] * PIPE); FillRect(x, y0 - 4, PIPE + 1, 9, dark); FillRect(x, y0 - 3, PIPE + 1, 5, c); HLine(x, y0 - 2, PIPE + 1, C_WHITE); }
    else { int y = MIN(y0, y0 + dy[d] * PIPE); FillRect(x0 - 4, y, 9, PIPE + 1, dark); FillRect(x0 - 3, y, 5, PIPE + 1, c); VLine(x0 - 2, y, PIPE + 1, C_WHITE); }
    SV.pipe.x = nx; SV.pipe.y = ny; SV.pipe.n++;
}

static PIC *FlyPic(int Frame) { return Sprite[Frame & 1].Bits ? &Sprite[Frame & 1] : Sprite[0].Bits ? &Sprite[0] : &Icon32[ICO_COMPUTER]; }
static void FlyInit(void)
{
    int i;
    for (i = 0; i < 9; i++) { FLYER *f = &SV.fly.f[i]; f->x = Rnd(SW + 200); f->y = Rnd(SH) - 100; f->vx = -(2 + Rnd(3)); f->vy = 1 + Rnd(2); f->frame = Rnd(2); }
}
static void FlyStep(void)
{
    int i;
    static int tick;
    tick++;
    for (i = 0; i < 9; i++) {
        FLYER *f = &SV.fly.f[i];
        FillRect(f->x, f->y, 32, 32, C_BLACK);
        f->x += f->vx; f->y += f->vy;
        if ((tick + i) % 6 == 0) f->frame++;
        if (f->x < -32 || f->y > SH) { f->x = SW + Rnd(SW / 2); f->y = Rnd(SH / 2) - 60; }
    }
    for (i = 0; i < 9; i++) DrawPic(FlyPic(SV.fly.f[i].frame), SV.fly.f[i].x, SV.fly.f[i].y);
}

static const struct { void (*Init)(void); void (*Step)(void); } Savers[SAVER_COUNT] = {
    { NULL, NULL }, { StarInit, StarStep }, { PolyInit, PolyStep }, { MarqInit, MarqStep }, { FireInit, FireStep },
    { AquaInit, AquaStep }, { RainInit, RainStep }, { PipeInit, PipeStep }, { FlyInit, FlyStep } };

/* the screen saver, until the mouse moves or a key is pressed */
void SaverRun(int Which)
{
    int mx, my;
    DWORD t;
    if (Which <= 0 || Which >= SAVER_COUNT) return;
    CloseMenus();
    CursorHide();
    SW = ScreenW; SH = ScreenH;
    SetClip(MkRect(0, 0, SW, SH));
    FillRect(0, 0, SW, SH, C_BLACK);
    srand((unsigned)Ticks());
    Savers[Which].Init();
    MouseRead();
    mx = MouseX; my = MouseY;
    for (;;) {
        BOOL woke = FALSE;
        Savers[Which].Step();
        t = Ticks();
        while (Ticks() == t) {
            MouseRead();
            if (abs(MouseX - mx) > 4 || abs(MouseY - my) > 4 || MouseButtons) woke = TRUE;
            if (KeyRead()) woke = TRUE;
        }
        CrashAlive();
        SoundTick();
        if (woke) break;
    }
    while (MouseButtons) MouseRead();       /* (the click that woke it isn't a click on anything) */
    InputTick = Ticks();
    Invalidate(MkRect(0, 0, ScreenW, ScreenH));
    CursorShow();
}

static void SaverIdle(void)
{
    if (Set.Saver > 0 && Ticks() - InputTick > (DWORD)Set.SaverWait * 1092UL) SaverRun(Set.Saver);
}

/* ------------------------------------------------------------------ themes */
typedef struct {
    char Name[32];
    char Wallpaper[13]; int WallMode;
    BYTE Desktop, Colors[18]; BOOL HasColors;
    char Cursors[13], Icons[13];
    int Saver; BYTE SaverColour; char SaverText[40];
    char Event[10][13];
} THEME;

static void ThemeFromSettings(THEME *t)
{
    memset(t, 0, sizeof(*t));
    strcpy(t->Name, "Current Settings");
    strcpy(t->Wallpaper, Set.Wallpaper); t->WallMode = Set.WallMode;
    t->Desktop = Set.Desktop;
    if (Set.Scheme == 5) { memcpy(t->Colors, Set.Custom, 18); t->HasColors = TRUE; }
    else { SCHEME keep = Sc; ApplyScheme(); memcpy(t->Colors, &Sc, 18); Sc = keep; t->HasColors = Set.Scheme != 0; }
    strcpy(t->Cursors, Set.Cursors); strcpy(t->Icons, Set.Icons);
    t->Saver = Set.Saver; t->SaverColour = Set.SaverColour; strcpy(t->SaverText, Set.SaverText);
    memcpy(t->Event, Set.EventWav, sizeof(t->Event));
}

static void ThemeStandard(THEME *t)
{
    memset(t, 0, sizeof(*t));
    strcpy(t->Name, "Apex97 Standard");
    t->WallMode = 2; t->Desktop = C_TEAL; t->SaverColour = C_YELLOW; strcpy(t->SaverText, "Apex97");
}

static void Trim(char *s) { char *e = s + strlen(s); while (e > s && (e[-1] == '\n' || e[-1] == '\r' || e[-1] == ' ')) *--e = 0; }

static BOOL ThemeRead(const char *File, THEME *t)
{
    char p[96], line[100];
    FILE *f;
    int v;
    ThemeStandard(t);
    ThemePath(p, File);
    if ((f = fopen(p, "r")) == NULL) return FALSE;
    t->Name[0] = 0;
    while (fgets(line, sizeof(line), f)) {
        char *e = strchr(line, '=');
        Trim(line);
        if (!e) continue;
        *e++ = 0;
        if (!stricmp(line, "Name")) strncpy(t->Name, e, 31);
        else if (!stricmp(line, "Wallpaper")) strncpy(t->Wallpaper, e, 12);
        else if (!stricmp(line, "WallMode")) t->WallMode = atoi(e) % 3;
        else if (!stricmp(line, "Desktop")) t->Desktop = (BYTE)atoi(e);
        else if (!stricmp(line, "Cursors")) strncpy(t->Cursors, e, 12);
        else if (!stricmp(line, "Icons")) strncpy(t->Icons, e, 12);
        else if (!stricmp(line, "Saver")) { v = atoi(e); t->Saver = v >= 0 && v < SAVER_COUNT ? v : 0; }
        else if (!stricmp(line, "SaverColour")) t->SaverColour = (BYTE)atoi(e);
        else if (!stricmp(line, "SaverText")) strncpy(t->SaverText, e, 39);
        else if (!stricmp(line, "Colors")) {
            char *q = e; int k;
            for (k = 0; k < 18 && *q; k++) { t->Colors[k] = (BYTE)strtol(q, &q, 10); while (*q == ',' || *q == ' ') q++; }
            t->HasColors = k == 18;
        }
        else if (!strnicmp(line, "Event", 5) && isdigit((BYTE)line[5])) { v = atoi(line + 5); if (v >= 0 && v < 10) strncpy(t->Event[v], e, 12); }
    }
    fclose(f);
    if (!t->Name[0]) { strncpy(t->Name, File, 31); if (strchr(t->Name, '.')) *strchr(t->Name, '.') = 0; }
    return TRUE;
}

static BOOL ThemeWrite(const char *File, const THEME *t)
{
    char p[96];
    FILE *f;
    int k;
    ThemePath(p, File);
    if ((f = fopen(p, "w")) == NULL) return FALSE;
    fprintf(f, "; an Apex Plus! 97 desktop theme\n[Theme]\nName=%s\nWallpaper=%s\nWallMode=%d\nDesktop=%d\nCursors=%s\nIcons=%s\nSaver=%d\nSaverColour=%d\nSaverText=%s\n",
            t->Name, t->Wallpaper, t->WallMode, t->Desktop, t->Cursors, t->Icons, t->Saver, t->SaverColour, t->SaverText);
    if (t->HasColors) { fprintf(f, "Colors="); for (k = 0; k < 18; k++) fprintf(f, k ? ",%d" : "%d", t->Colors[k]); fprintf(f, "\n"); }
    for (k = 0; k < 10; k++) if (t->Event[k][0]) fprintf(f, "Event%d=%s\n", k, t->Event[k]);
    fclose(f);
    return TRUE;
}

enum { TM_SAVER = 1, TM_SOUNDS = 2, TM_POINTERS = 4, TM_WALL = 8, TM_ICONS = 16, TM_COLORS = 32, TM_ALL = 63 };

static void ThemeApply(const THEME *t, int Mask)
{
    if (Mask & TM_COLORS) {
        Set.Desktop = t->Desktop; Set.Pattern = 0;
        if (t->HasColors) { Set.Scheme = 5; memcpy(Set.Custom, t->Colors, 18); } else Set.Scheme = 0;
        ApplyScheme();
    }
    if (Mask & TM_WALL) {
        strcpy(Set.Wallpaper, t->Wallpaper); Set.WallMode = t->WallMode; WallReload();
        if (Set.Wallpaper[0] && !WallShown()) MessageBox(NULL, "Desktop Themes", "There isn't enough memory to show the wallpaper.\nClose some windows, then try again.", ICO_WARN, MB_OK);
    }
    if (Mask & TM_POINTERS) { strcpy(Set.Cursors, t->Cursors); CursorsReload(); }
    if (Mask & TM_ICONS) { strcpy(Set.Icons, t->Icons); IconsReload(); }
    if (Mask & TM_SAVER) { Set.Saver = t->Saver; Set.SaverColour = t->SaverColour; strcpy(Set.SaverText, t->SaverText); }
    if (Mask & TM_SOUNDS) memcpy(Set.EventWav, t->Event, sizeof(Set.EventWav));
    if (strcmp(t->Name, "Current Settings")) strcpy(Set.Theme, t->Name);
    SettingsSave();
    Invalidate(MkRect(0, 0, ScreenW, ScreenH));
}

/* at start-up: the looks the settings say */
void ThemesStart(void)
{
    WallReload();
    CursorsReload();
    IconsReload();
    IdleHook = SaverIdle;
}

BOOL ThemesInstalled(void)
{
    char p[96];
    struct find_t ff;
    ThemePath(p, "*.THM");
    return _dos_findfirst(p, _A_NORMAL | _A_ARCH | _A_RDONLY, &ff) == 0;
}

/* the list of wallpapers (for Display): each by its theme's name where a theme has it */
int WallList(const char **Items, char (*Files)[13], char (*Names)[32], int Max)
{
    char p[96];
    struct find_t ff;
    int n = 1, i;
    THEME *t = (THEME *)malloc(sizeof(THEME));
    Items[0] = "(None)";
    ThemePath(p, "*.WAL");
    if (_dos_findfirst(p, _A_NORMAL | _A_ARCH | _A_RDONLY, &ff) == 0) do {
        strcpy(Files[n], ff.name); strcpy(Names[n], ff.name);
        Items[n] = Names[n];
        n++;
    } while (n < Max && _dos_findnext(&ff) == 0);
    ThemePath(p, "*.THM");
    if (t && _dos_findfirst(p, _A_NORMAL | _A_ARCH | _A_RDONLY, &ff) == 0) do {
        ThemeRead(ff.name, t);
        for (i = 1; i < n; i++) if (!stricmp(t->Wallpaper, Files[i])) strcpy(Names[i], t->Name);
    } while (_dos_findnext(&ff) == 0);
    if (t) free(t);
    return n;
}

/* ------------------------------------------------------------------ Desktop Themes */
#define MAXTHM 24
typedef struct {
    char Names[MAXTHM][32], Files[MAXTHM][13];
    const char *Items[MAXTHM];
    int Count, Cur;
    THEME T;                    /* the one shown */
    PACKPIC Wall;               /* its wallpaper */
    PIC Ico[3];
    BOOL Changed;
} DT;
static DT *Dt;
static WIN *DtWin;

static void DtFreePreview(void)
{
    int k;
    PackFree(&Dt->Wall);
    for (k = 0; k < 3; k++) { if (Dt->Ico[k].Bits) _ffree(Dt->Ico[k].Bits); Dt->Ico[k].Bits = NULL; }
}

static void DtLoad(int i)
{
    char p[96];
    DtFreePreview();
    Dt->Cur = i;
    if (i == 0) ThemeFromSettings(&Dt->T);
    else if (i == 1) ThemeStandard(&Dt->T);
    else ThemeRead(Dt->Files[i], &Dt->T);
    if (Dt->T.Wallpaper[0]) { ThemePath(p, Dt->T.Wallpaper); PackLoad(p, &Dt->Wall); }
    if (Dt->T.Icons[0]) AicRead(Dt->T.Icons, Dt->Ico);
}

static void DtList(void)
{
    char p[96];
    struct find_t ff;
    int n = 2, i, j;
    strcpy(Dt->Names[0], "Current Settings"); strcpy(Dt->Names[1], "Apex97 Standard");
    ThemePath(p, "*.THM");
    if (_dos_findfirst(p, _A_NORMAL | _A_ARCH | _A_RDONLY, &ff) == 0) do {
        THEME *t = (THEME *)malloc(sizeof(THEME));
        if (!t) break;
        ThemeRead(ff.name, t);
        strcpy(Dt->Names[n], t->Name); strcpy(Dt->Files[n], ff.name);
        free(t);
        n++;
    } while (n < MAXTHM && _dos_findnext(&ff) == 0);
    for (i = 2; i < n; i++) for (j = i + 1; j < n; j++) if (stricmp(Dt->Names[j], Dt->Names[i]) < 0) {     /* by name */
        char a[32], b[13];
        strcpy(a, Dt->Names[i]); strcpy(Dt->Names[i], Dt->Names[j]); strcpy(Dt->Names[j], a);
        strcpy(b, Dt->Files[i]); strcpy(Dt->Files[i], Dt->Files[j]); strcpy(Dt->Files[j], b);
    }
    for (i = 0; i < n; i++) Dt->Items[i] = Dt->Names[i];
    Dt->Count = n;
}

#define PVX 10
#define PVY 42
#define PVW 368
#define PVH 276

static void MiniCaption(int x, int y, int w, const char *t, BOOL On)
{
    FillRect(x, y, w, 13, On ? Sc.Title : Sc.InactiveTitle);
    FillRect(x + w * 3 / 4, y, w - w * 3 / 4, 13, On ? Sc.TitleRight : Sc.InactiveRight);
    DrawText(&FontBold, x + 3, y, t, On ? Sc.TitleText : Sc.InactiveText);
    FillRect(x + w - 13, y + 2, 11, 9, Sc.Face); Bevel1(x + w - 13, y + 2, 11, 9, FALSE);
}

static void MiniWindow(int x, int y, int w, int h, const char *t, BOOL On)
{
    FillRect(x, y, w, h, Sc.Face);
    Bevel(x, y, w, h, FALSE);
    MiniCaption(x + 3, y + 3, w - 6, t, On);
}

/* the preview: a small screen in the theme's looks */
static void DtPreview(WIN *w)
{
    RECT r = MkRect(w->Client.x + PVX, w->Client.y + PVY, PVW, PVH), keep = Clip, cl;
    SCHEME old = Sc;
    THEME *t = &Dt->T;
    int i;
    static const char *labels[3] = { "My Computer", "My Documents", "Garbage Bin" };
    static const int defico[3] = { ICO_COMPUTER, ICO_DOCUMENTS, ICO_BIN };
    Bevel(r.x - 2, r.y - 2, r.w + 4, r.h + 4, TRUE);
    if (!RectAnd(&cl, &keep, &r)) return;
    SetClip(cl);
    if (t->HasColors) { memcpy(&Sc, t->Colors, 18); }
    else { int ks = Set.Scheme; Set.Scheme = 0; ApplyScheme(); Set.Scheme = ks; }
    Sc.Desktop = t->Desktop;
    FillRect(r.x, r.y, r.w, r.h, t->Desktop);
    if (Dt->Wall.Data) PaintWall(&Dt->Wall, t->WallMode, MkRect(r.x, r.y, r.w, r.h - 18), t->Desktop);
    for (i = 0; i < 3; i++) {
        PIC *p = Dt->Ico[i].Bits ? &Dt->Ico[i] : &Icon32[defico[i]];
        int tw = TextWidth(&FontUi, labels[i]), y = r.y + 8 + i * 62;
        DrawPic(p, r.x + 30, y);
        FillRect(r.x + 46 - tw / 2 - 1, y + 34, tw + 2, FontUi.Height, t->Desktop);
        DrawText(&FontUi, r.x + 46 - tw / 2, y + 34, labels[i], C_WHITE);
    }
    /* an inactive window, an active one with a menu, a message box */
    MiniWindow(r.x + 100, r.y + 14, 200, 90, "Inactive Window", FALSE);
    MiniWindow(r.x + 118, r.y + 46, 226, 140, "Active Window", TRUE);
    {
        int x = r.x + 121, y = r.y + 63;
        FillRect(x, y, 220, 16, Sc.Menu);
        DrawText(&FontUi, x + 6, y + 2, "Normal", Sc.MenuText);
        DrawText(&FontUi, x + 51, y + 3, "Disabled", Sc.Light);
        DrawText(&FontUi, x + 50, y + 2, "Disabled", Sc.Shadow);
        FillRect(x + 100, y, 54, 16, Sc.Highlight);
        DrawText(&FontUi, x + 104, y + 2, "Selected", Sc.HighlightText);
        DrawSunken(MkRect(x + 2, y + 18, 216, 100), Sc.Window);
        DrawText(&FontUi, x + 8, y + 24, "Window Text", Sc.WindowText);
        FillRect(x + 200, y + 20, 16, 96, Sc.Face); Bevel1(x + 200, y + 20, 16, 16, FALSE); Bevel1(x + 200, y + 100, 16, 16, FALSE);
    }
    MiniWindow(r.x + 170, r.y + 150, 150, 76, "Message Box", TRUE);
    DrawText(&FontUi, r.x + 182, r.y + 172, "Message Text", Sc.Text);
    DrawButton(MkRect(r.x + 220, r.y + 196, 50, 20), "OK", FALSE, TRUE, FALSE, FALSE);
    /* the taskbar */
    FillRect(r.x, r.y + r.h - 18, r.w, 18, Sc.Face);
    HLine(r.x, r.y + r.h - 18, r.w, Sc.Light);
    DrawButton(MkRect(r.x + 2, r.y + r.h - 16, 46, 14), "Start", FALSE, FALSE, FALSE, FALSE);
    Sc = old;
    Clip = keep;
}

static void DtPaint(WIN *w)
{
    FillRect(w->Client.x, w->Client.y, w->Client.w, w->Client.h, Sc.Face);
    DtPreview(w);
}

static int DtMask(WIN *w) { int k, m = 0; for (k = 0; k < 6; k++) if (FindCtrl(w, 20 + k)->Value) m |= 1 << k; return m; }

/* Pointers, Sounds, etc.: the theme's pointers and sounds, one by one */
static const char *PsItems[CUR_COUNT + 10];
static const char *PtrNames[CUR_COUNT] = { "Normal Select", "Busy", "Text Select", "Horizontal Resize", "Vertical Resize", "Diagonal Resize 1", "Diagonal Resize 2", "Precision Select" };
static const char *SndNames[10] = { "Start Apex97", "Exit Apex97", "Critical Stop", "Exclamation", "Default Beep", "Error", "Notify", "Asterisk", "Question", "Empty Garbage Bin" };
static char PsText[20][60];
static int PsFrame;

static void PsPaint(WIN *w)
{
    CTRL *l = FindCtrl(w, 10);
    RECT b = MkRect(w->Client.x + 262, w->Client.y + 34, 110, 110);
    FillRect(w->Client.x, w->Client.y, w->Client.w, w->Client.h, Sc.Face);
    DrawSunken(b, Sc.Window);
    if (l->Value >= 0 && l->Value < CUR_COUNT) {
        CursorHide();
        CursorPreview(l->Value, PsFrame, b.x + 39, b.y + 35, 2);
        CursorShow();
    } else if (l->Value >= CUR_COUNT) DrawPic(&Icon32[ICO_SOUND], b.x + 39, b.y + 39);
}
static void PsTimer(WIN *w)
{
    CTRL *l = FindCtrl(w, 10);
    static DWORD last;
    if (l->Value >= 0 && l->Value < CUR_COUNT && Ticks() - last >= 3) { last = Ticks(); PsFrame++; InvalidateClient(w, 296, 64, 40, 48); }
}
static void PsCommand(WIN *w, int Id)
{
    CTRL *l = FindCtrl(w, 10);
    if (Id == 10 || Id == 10 + 10000 || Id == 11) {
        InvalidateClient(w, 262, 34, 110, 110);
        FindCtrl(w, 11)->Flags = l->Value >= CUR_COUNT ? 0 : CF_GREY;
        CtrlInvalidate(w, FindCtrl(w, 11));
        if ((Id == 11 || Id == 10 + 10000) && l->Value >= CUR_COUNT) {
            const char *e = Dt->T.Event[l->Value - CUR_COUNT];
            if (e[0] && e[0] != '-') { char p[96]; sprintf(p, "%s\\MEDIA\\%s", HomeDir, e); SoundPlayFile(p); }
            else SoundPlay(l->Value - CUR_COUNT);
        }
    }
    if (Id == ID_OK || Id == ID_CANCEL) WinDestroy(w);
}
static void PointersSounds(WIN *Owner)
{
    WIN *w = WinCreate("Pointers, Sounds, etc.", -1, 0, 0, 2 * FRAME + 390, 2 * FRAME + CAPTION + 300, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
    CTRL *c;
    int k;
    char p[96];
    if (!w) return;
    WinCenter(w);
    w->Owner = Owner;
    for (k = 0; k < CUR_COUNT; k++) { sprintf(PsText[k], "Pointer: %s", PtrNames[k]); PsItems[k] = PsText[k]; }
    for (k = 0; k < 10; k++) {
        const char *e = Dt->T.Event[k];
        sprintf(PsText[CUR_COUNT + k], "Sound: %s%s", SndNames[k], e[0] == '-' ? " (none)" : "");
        PsItems[CUR_COUNT + k] = PsText[CUR_COUNT + k];
    }
    w->Paint = PsPaint; w->Command = PsCommand; w->Timer = PsTimer;
    AddCtrl(w, CT_LABEL, 0, 12, 12, 240, 16, Dt->T.Name);
    c = AddCtrl(w, CT_LIST, 10, 12, 34, 238, 214, ""); c->Items = PsItems; c->Count = CUR_COUNT + 10; c->Value = 0;
    AddCtrl(w, CT_LABEL, 0, 262, 150, 110, 30, "Preview");
    AddCtrl(w, CT_BUTTON, 11, 262, 180, 110, 24, "&Play Sound")->Flags = CF_GREY;
    AddCtrl(w, CT_BUTTON, ID_OK, 296, 264, 76, 24, "Close")->Flags |= CF_DEFAULT;
    /* the theme's pointers stand in for Apex97's while the list is open */
    if (Dt->T.Cursors[0]) { ThemePath(p, Dt->T.Cursors); CursorLoad(p); } else CursorLoad(NULL);
    RunModal(w);
    CursorsReload();
}

static void DtSelect(WIN *w, int i)
{
    int k;
    DtLoad(i);
    for (k = 0; k < 6; k++) FindCtrl(w, 20 + k)->Flags = i == 0 ? CF_GREY : 0;
    FindCtrl(w, 12)->Flags = i >= 2 ? 0 : CF_GREY;
    InvalidateWin(w);
}

static void DtCommand(WIN *w, int Id)
{
    CTRL *c = FindCtrl(w, 10);
    switch (Id) {
    case 10: DtSelect(w, c->Value); break;
    case 11: {                  /* Save As: the current settings as a theme of their own */
        char name[32] = "", file[13];
        int k, n = 0;
        THEME *t;
        if (!InputBox(w, "Save Theme", "Save the current settings as a theme named:", name, 31) || !name[0]) break;
        for (k = 0; name[k] && n < 8; k++) if (isalnum((BYTE)name[k])) file[n++] = (char)toupper((BYTE)name[k]);
        if (!n) file[n++] = 'T';
        strcpy(file + n, ".THM");
        if ((t = (THEME *)malloc(sizeof(THEME))) == NULL) break;
        ThemeFromSettings(t);
        strcpy(t->Name, name);
        mkdir(HomeDir);
        { char p[96]; sprintf(p, "%s\\THEMES", HomeDir); mkdir(p); }
        if (!ThemeWrite(file, t)) MessageBox(w, "Desktop Themes", "The theme couldn't be saved.", ICO_ERROR, MB_OK);
        free(t);
        DtList();
        c->Items = Dt->Items; c->Count = Dt->Count;
        for (k = 0; k < Dt->Count; k++) if (!strcmp(Dt->Names[k], name)) c->Value = k;
        DtSelect(w, c->Value);
        break; }
    case 12:
        if (c->Value >= 2) {
            char m[96], p[96];
            sprintf(m, "Delete the theme '%s'?", Dt->Names[c->Value]);
            if (MessageBox(w, "Desktop Themes", m, ICO_QUESTION, MB_YESNO) != ID_YES) break;
            ThemePath(p, Dt->Files[c->Value]);
            remove(p);
            DtList();
            c->Items = Dt->Items; c->Count = Dt->Count; c->Value = 0;
            DtSelect(w, 0);
        }
        break;
    case 13: {                  /* the screen saver */
        int ks = Set.Saver; BYTE kc = Set.SaverColour; char kt[40];
        strcpy(kt, Set.SaverText);
        Set.SaverColour = Dt->T.SaverColour; strcpy(Set.SaverText, Dt->T.SaverText);
        { SaverRun(Dt->T.Saver ? Dt->T.Saver : 0); if (!Dt->T.Saver) MessageBox(w, "Desktop Themes", "This theme has no screen saver.", ICO_INFO, MB_OK); }
        Set.Saver = ks; Set.SaverColour = kc; strcpy(Set.SaverText, kt);
        break; }
    case 14: PointersSounds(w); break;
    case ID_OK: case 3:
        if (Dt->Cur != 0) {
            CursorSet(CUR_WAIT);
            ThemeApply(&Dt->T, DtMask(w));
            CursorSet(CUR_ARROW);
            if (Dt->T.Event[0][0] && (DtMask(w) & TM_SOUNDS)) SoundPlay(SND_START);
        }
        if (Id == ID_OK) { WinDestroy(w); break; }
        DtList(); c->Items = Dt->Items; c->Count = Dt->Count; c->Value = 0; DtSelect(w, 0);
        break;
    case ID_CANCEL: WinDestroy(w); break;
    default:
        if (Id >= 20 && Id < 26) InvalidateWin(w);
    }
}

static void DtDestroy(WIN *w)
{
    (void)w;
    if (Dt) { DtFreePreview(); free(Dt); Dt = NULL; }
    DtWin = NULL;
}

void OpenThemes(void)
{
    WIN *w;
    CTRL *c;
    int k;
    static const char *opts[6] = { "Screen sa&ver", "&Sound events", "&Mouse pointers", "Desktop &wallpaper", "&Icons", "&Colors" };
    if (DtWin) { WinActivate(DtWin); return; }
    if (!ThemesInstalled()) {
        MessageBox(NULL, "Desktop Themes", "No desktop themes are installed.\n\nInstall Apex Plus! 97 (Disk 1, SETUP) to get them.", ICO_INFO, MB_OK);
        return;
    }
    if ((Dt = (DT *)calloc(1, sizeof(DT))) == NULL) { MessageBox(NULL, "Desktop Themes", "There isn't enough memory.", ICO_ERROR, MB_OK); return; }
    w = WinCreate("Desktop Themes", ICO_DISPLAY, 0, 0, 2 * FRAME + 520, 2 * FRAME + CAPTION + 424, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG);
    if (!w) { free(Dt); Dt = NULL; return; }
    DtWin = w;
    WinCenter(w);
    w->Paint = DtPaint; w->Command = DtCommand; w->Destroy = DtDestroy;
    DtList();
    AddCtrl(w, CT_LABEL, 0, 10, 14, 50, 16, "&Theme:");
    c = AddCtrl(w, CT_COMBO, 10, 60, 10, 250, 22, ""); c->Items = Dt->Items; c->Count = Dt->Count; c->Value = 0;
    for (k = 2; k < Dt->Count; k++) if (!strcmp(Dt->Names[k], Set.Theme)) c->Value = k;
    AddCtrl(w, CT_BUTTON, 11, 320, 9, 90, 24, "Sa&ve As...");
    AddCtrl(w, CT_BUTTON, 12, 418, 9, 90, 24, "&Delete");
    AddCtrl(w, CT_GROUP, 0, 388, 40, 122, 104, "Previews");
    AddCtrl(w, CT_BUTTON, 13, 394, 62, 110, 24, "Screen Sa&ver");
    AddCtrl(w, CT_BUTTON, 14, 394, 94, 110, 24, "&Pointers, Sounds...");
    AddCtrl(w, CT_LABEL, 0, 390, 156, 120, 150, "Pick a theme to see it here, then click OK or Apply. Clear any setting below that you'd rather keep as it is.");
    AddCtrl(w, CT_GROUP, 0, 10, 324, 500, 62, "Settings");
    for (k = 0; k < 6; k++) { CTRL *x = AddCtrl(w, CT_CHECK, 20 + k, 22 + (k % 3) * 164, 340 + (k / 3) * 20, 160, 18, opts[k]); x->Value = 1; }
    AddCtrl(w, CT_BUTTON, ID_OK, 268, 394, 76, 24, "OK")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, ID_CANCEL, 352, 394, 76, 24, "Cancel");
    AddCtrl(w, CT_BUTTON, 3, 436, 394, 76, 24, "&Apply");
    DtSelect(w, c->Value);
    WinShow(w);
}

/* ------------------------------------------------------------------ Screen Saver (from Display) */
static int SsOld;
static void SsCommand(WIN *w, int Id)
{
    CTRL *c = FindCtrl(w, 10);
    if (Id == 12 || Id == ID_OK) {
        int m = atoi(FindCtrl(w, 11)->Buf);
        Set.Saver = c->Value;
        if (m > 0 && m < 100) Set.SaverWait = m;
        strncpy(Set.SaverText, FindCtrl(w, 13)->Buf, 39);
    }
    if (Id == 12) { SaverRun(c->Value); return; }
    if (Id == ID_OK) { SettingsSave(); WinDestroy(w); }
    if (Id == ID_CANCEL) { Set.Saver = SsOld; WinDestroy(w); }
}
void OpenSaverDialog(WIN *Owner)
{
    WIN *w = WinCreate("Screen Saver", -1, 0, 0, 2 * FRAME + 320, 2 * FRAME + CAPTION + 196, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
    CTRL *c;
    char m[8];
    if (!w) return;
    WinCenter(w);
    w->Owner = Owner;
    SsOld = Set.Saver;
    w->Command = SsCommand;
    AddCtrl(w, CT_LABEL, 0, 14, 14, 100, 16, "&Screen saver:");
    c = AddCtrl(w, CT_COMBO, 10, 120, 10, 186, 22, ""); c->Items = SaverNames; c->Count = SAVER_COUNT; c->Value = Set.Saver;
    AddCtrl(w, CT_LABEL, 0, 14, 48, 100, 16, "&Wait:");
    sprintf(m, "%d", Set.SaverWait);
    AddCtrl(w, CT_EDIT, 11, 120, 44, 40, 22, m);
    AddCtrl(w, CT_LABEL, 0, 168, 48, 80, 16, "minutes");
    AddCtrl(w, CT_LABEL, 0, 14, 82, 100, 16, "&Marquee text:");
    AddCtrl(w, CT_EDIT, 13, 120, 78, 186, 22, Set.SaverText);
    AddCtrl(w, CT_LABEL, 0, 14, 112, 292, 34, "The screen saver starts when the mouse and keyboard haven't been used for that long. Move the mouse to stop it.");
    AddCtrl(w, CT_BUTTON, 12, 14, 160, 76, 24, "Pre&view");
    AddCtrl(w, CT_BUTTON, ID_OK, 146, 160, 76, 24, "OK")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, ID_CANCEL, 230, 160, 76, 24, "Cancel");
    w->Focus = 1;                       /* (the list of savers) */
    WinShow(w);
}
