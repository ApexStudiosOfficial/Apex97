/*
 * paint.c - Paint: pictures up to 320 x 200 in 256 colours, saved as BMP files.
 */
#include "apps.h"

#define CW 320
#define CH 200          /* 320 x 200: 64,000 bytes, as much as one block of real-mode memory holds */
enum { T_PENCIL, T_BRUSH, T_ERASER, T_LINE, T_RECT, T_FRECT, T_ELLIPSE, T_FILL, T_PICK, T_COUNT };
typedef struct {
    BYTE FAR *Pix;          /* CW x CH */
    int W, H;
    int Tool, Fg, Bg;
    BOOL Down, Dirty;
    int X0, Y0, X1, Y1, LastX, LastY, Btn;
    char Path[96];
} PAINTDOC;
#define P(w) ((PAINTDOC FAR *)(w)->Data)

static const BYTE Colors[28] = {
    C_BLACK, C_GREY, C_MAROON, C_OLIVE, C_GREEN, C_TEAL, C_NAVY, C_PURPLE, CUBE(3, 3, 1), CUBE(0, 2, 1), CUBE(0, 3, 5), CUBE(1, 1, 3), CUBE(3, 0, 5), CUBE(3, 1, 0),
    C_WHITE, C_SILVER, C_RED, C_YELLOW, C_LIME, C_AQUA, C_BLUE, C_FUCHSIA, CUBE(5, 5, 3), CUBE(0, 5, 3), CUBE(3, 5, 5), CUBE(3, 3, 5), CUBE(5, 0, 3), CUBE(5, 3, 1),
};

enum { PT_NEW = 1, PT_OPEN, PT_SAVE, PT_SAVEAS, PT_EXIT, PT_CLEAR, PT_ABOUT, PT_INVERT, PT_FLIPH, PT_FLIPV };
static MENUITEM PtFile[] = { { "&New", PT_NEW, -1 }, { "&Open...", PT_OPEN, -1 }, { "&Save", PT_SAVE, -1 }, { "Save &As...", PT_SAVEAS, -1 },
    { "-", 0, -1 }, { "E&xit", PT_EXIT, -1 }, { NULL } };
static MENUITEM PtImage[] = { { "&Flip Horizontal", PT_FLIPH, -1 }, { "Flip &Vertical", PT_FLIPV, -1 }, { "&Invert Colors", PT_INVERT, -1 },
    { "-", 0, -1 }, { "&Clear Image", PT_CLEAR, -1 }, { NULL } };
static MENUITEM PtHelp[] = { { "&About Paint", PT_ABOUT, -1 }, { NULL } };
static MENU PtMenu[] = { { "&File", PtFile }, { "&Image", PtImage }, { "&Help", PtHelp }, { NULL } };

#define TOOLW 52
RECT Canvas(WIN *w) { return MkRect(w->Client.x + TOOLW + 8, w->Client.y + 6, P(w)->W, P(w)->H); }
RECT Well(WIN *w) { return MkRect(w->Client.x + TOOLW + 2, w->Client.y, w->Client.w - TOOLW - 2, w->Client.h - 48); }
RECT ToolRect(WIN *w, int t) { return MkRect(w->Client.x + 3 + (t % 2) * 24, w->Client.y + 4 + (t / 2) * 24, 23, 23); }
RECT SwatchRect(WIN *w, int i) { return MkRect(w->Client.x + 40 + (i % 14) * 17, w->Client.y + w->Client.h - 40 + (i / 14) * 17, 16, 16); }

/* ------------------------------------------------------------------ drawing on the picture */
void Dot(WIN *w, int x, int y, BYTE c, int Size)
{
    PAINTDOC FAR *p = P(w);
    int i, j;
    for (j = -Size / 2; j <= Size / 2; j++)
        for (i = -Size / 2; i <= Size / 2; i++) {
            int xx = x + i, yy = y + j;
            if (xx >= 0 && yy >= 0 && xx < p->W && yy < p->H) p->Pix[(DWORD)yy * p->W + xx] = c;
        }
}

void PLine(WIN *w, int x0, int y0, int x1, int y1, BYTE c, int Size)
{
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, err = dx + dy;
    for (;;) {
        int e2;
        Dot(w, x0, y0, c, Size);
        if (x0 == x1 && y0 == y1) break;
        e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void PRect(WIN *w, int x0, int y0, int x1, int y1, BYTE c, BOOL Filled, BYTE Fill)
{
    int t;
    if (x0 > x1) { t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { t = y0; y0 = y1; y1 = t; }
    if (Filled) { int y; for (y = y0; y <= y1; y++) PLine(w, x0, y, x1, y, Fill, 1); }
    PLine(w, x0, y0, x1, y0, c, 1); PLine(w, x0, y1, x1, y1, c, 1);
    PLine(w, x0, y0, x0, y1, c, 1); PLine(w, x1, y0, x1, y1, c, 1);
}

void PEllipse(WIN *w, int x0, int y0, int x1, int y1, BYTE c)
{
    long a = abs(x1 - x0) / 2, b = abs(y1 - y0) / 2, cx = (x0 + x1) / 2, cy = (y0 + y1) / 2, t;
    int px, py, lx = 0, ly = -1;
    if (a == 0 || b == 0) { PLine(w, x0, y0, x1, y1, c, 1); return; }
    for (t = 0; t <= 360; t += 2) {
        /* points around it, joined: no gaps */
        static const int s[91] = { 0,17,35,52,70,87,105,122,139,156,174,191,208,225,242,259,276,292,309,326,342,358,375,391,407,423,438,454,469,485,500,
            515,530,545,559,574,588,602,616,629,643,656,669,682,695,707,719,731,743,755,766,777,788,799,809,819,829,839,848,857,866,875,883,891,899,
            906,914,921,927,934,940,946,951,956,961,966,970,974,978,982,985,988,990,993,995,996,998,999,999,1000,1000 };
        int deg = (int)(t % 360), sn, cs;
        if (deg <= 90) { sn = s[deg]; cs = s[90 - deg]; }
        else if (deg <= 180) { sn = s[180 - deg]; cs = -s[deg - 90]; }
        else if (deg <= 270) { sn = -s[deg - 180]; cs = -s[270 - deg]; }
        else { sn = -s[360 - deg]; cs = s[deg - 270]; }
        px = (int)(cx + a * cs / 1000); py = (int)(cy + b * sn / 1000);
        if (ly >= 0) PLine(w, lx, ly, px, py, c, 1);
        lx = px; ly = py;
    }
}

void PFill(WIN *w, int x, int y, BYTE c)
{
    PAINTDOC FAR *p = P(w);
    static int stack[1500][2];
    int sp = 0;
    BYTE old = p->Pix[(DWORD)y * p->W + x];
    if (old == c) return;
    stack[sp][0] = x; stack[sp][1] = y; sp++;
    while (sp > 0) {
        int lx, rx, k;
        sp--;
        x = stack[sp][0]; y = stack[sp][1];
        if (p->Pix[(DWORD)y * p->W + x] != old) continue;
        lx = rx = x;
        while (lx > 0 && p->Pix[(DWORD)y * p->W + lx - 1] == old) lx--;
        while (rx < p->W - 1 && p->Pix[(DWORD)y * p->W + rx + 1] == old) rx++;
        for (k = lx; k <= rx; k++) p->Pix[(DWORD)y * p->W + k] = c;
        for (k = -1; k <= 1; k += 2) {
            int ny = y + k, xx;
            BOOL in = FALSE;
            if (ny < 0 || ny >= p->H) continue;
            for (xx = lx; xx <= rx; xx++) {
                BOOL m = p->Pix[(DWORD)ny * p->W + xx] == old;
                if (m && !in && sp < 1500) { stack[sp][0] = xx; stack[sp][1] = ny; sp++; }
                in = m;
            }
        }
    }
}

/* ------------------------------------------------------------------ the window */
void ToolIcon(RECT r, int t)
{
    int x = r.x + 4, y = r.y + 4, i;
    switch (t) {
    case T_PENCIL: for (i = 0; i < 12; i++) { PutPixel(x + 2 + i, y + 13 - i, C_BLACK); PutPixel(x + 3 + i, y + 13 - i, C_YELLOW); PutPixel(x + 3 + i, y + 14 - i, C_BLACK); } break;
    case T_BRUSH: FillRect(x + 6, y, 3, 8, CUBE(3, 2, 0)); FillRect(x + 5, y + 8, 5, 3, C_SILVER); FillRect(x + 5, y + 11, 5, 4, C_BLACK); break;
    case T_ERASER: FillRect(x + 2, y + 5, 11, 7, C_WHITE); FrameRect(x + 2, y + 5, 11, 7, C_BLACK); FillRect(x + 2, y + 5, 4, 7, CUBE(5, 3, 4)); FrameRect(x + 2, y + 5, 4, 7, C_BLACK); break;
    case T_LINE: Line(x + 1, y + 13, x + 13, y + 1, C_BLACK); break;
    case T_RECT: FrameRect(x + 1, y + 3, 13, 9, C_BLACK); break;
    case T_FRECT: FillRect(x + 1, y + 3, 13, 9, C_GREY); FrameRect(x + 1, y + 3, 13, 9, C_BLACK); break;
    case T_ELLIPSE: Ellipse(x + 1, y + 2, 13, 11, C_BLACK, FALSE); break;
    case T_FILL: FillRect(x + 3, y + 5, 8, 8, C_SILVER); FrameRect(x + 3, y + 5, 8, 8, C_BLACK); Line(x + 3, y + 5, x + 7, y + 1, C_BLACK); FillRect(x + 11, y + 8, 2, 5, C_BLUE); break;
    case T_PICK: Line(x + 2, y + 13, x + 10, y + 5, C_BLACK); FillRect(x + 9, y + 1, 5, 5, C_BLACK); break;
    }
}

void PtPaint(WIN *w)
{
    PAINTDOC FAR *p = P(w);
    RECT c = Canvas(w), well = Well(w);
    int t, i, j;
    FillRect(w->Client.x, w->Client.y, w->Client.w, w->Client.h, Sc.Face);
    /* the tools */
    for (t = 0; t < T_COUNT; t++) {
        RECT r = ToolRect(w, t);
        if (t == p->Tool) { int x, y; FillRect(r.x, r.y, r.w, r.h, Sc.Light); for (y = r.y; y < r.y + r.h; y++) for (x = r.x + (y & 1); x < r.x + r.w; x += 2) PutPixel(x, y, Sc.Face); }
        Bevel(r.x, r.y, r.w, r.h, t == p->Tool);
        ToolIcon(r, t);
    }
    /* the canvas, in its grey well */
    FillRect(well.x, well.y, well.w, well.h, Sc.Shadow);
    Bevel1(well.x, well.y, well.w, well.h, TRUE);
    for (j = 0; j < p->H; j++) BlitRow(c.x, c.y + j, p->W, p->Pix + (DWORD)j * p->W, FALSE);
    /* the shape being drawn */
    if (p->Down && (p->Tool == T_LINE || p->Tool == T_RECT || p->Tool == T_FRECT || p->Tool == T_ELLIPSE)) {
        RECT keep = Clip, cl;
        BYTE col = p->Btn == 2 ? p->Bg : p->Fg;
        if (RectAnd(&cl, &keep, &c)) {
            int x0 = c.x + p->X0, y0 = c.y + p->Y0, x1 = c.x + p->X1, y1 = c.y + p->Y1;
            SetClip(cl);
            if (p->Tool == T_LINE) Line(x0, y0, x1, y1, col);
            else if (p->Tool == T_ELLIPSE) Ellipse(MIN(x0, x1), MIN(y0, y1), abs(x1 - x0) + 1, abs(y1 - y0) + 1, col, FALSE);
            else {
                if (p->Tool == T_FRECT) FillRect(MIN(x0, x1), MIN(y0, y1), abs(x1 - x0) + 1, abs(y1 - y0) + 1, p->Btn == 2 ? p->Fg : p->Bg);
                FrameRect(MIN(x0, x1), MIN(y0, y1), abs(x1 - x0) + 1, abs(y1 - y0) + 1, col);
            }
        }
        Clip = keep;
    }
    /* the colours: the two chosen, then the box of 28 */
    {
        int bx = w->Client.x + 6, by = w->Client.y + w->Client.h - 40;
        Bevel1(bx - 2, by - 2, 30, 35, TRUE);
        FillRect(bx + 10, by + 12, 14, 14, p->Bg); FrameRect(bx + 10, by + 12, 14, 14, C_BLACK);
        FillRect(bx + 2, by + 4, 14, 14, p->Fg); FrameRect(bx + 2, by + 4, 14, 14, C_BLACK);
    }
    for (i = 0; i < 28; i++) { RECT r = SwatchRect(w, i); FillRect(r.x, r.y, r.w, r.h, Colors[i]); Bevel1(r.x - 1, r.y - 1, r.w + 2, r.h + 2, TRUE); }
}

void PtChanged(WIN *w, int x0, int y0, int x1, int y1)
{
    RECT c = Canvas(w);
    int t;
    if (x0 > x1) { t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { t = y0; y0 = y1; y1 = t; }
    Invalidate(MkRect(c.x + x0 - 8, c.y + y0 - 8, x1 - x0 + 17, y1 - y0 + 17));
}

void PtMouse(WIN *w, int Ev, int x, int y)
{
    PAINTDOC FAR *p = P(w);
    RECT c = Canvas(w);
    int sx = x + w->Client.x, sy = y + w->Client.y, cx = sx - c.x, cy = sy - c.y, t, i;
    BOOL inside = cx >= 0 && cy >= 0 && cx < p->W && cy < p->H;
    BYTE col;
    if (Ev == M_MOVE) { CursorSet(inside ? CUR_CROSS : CUR_ARROW); return; }
    if (Ev == M_DOWN || Ev == M_RDOWN || Ev == M_DBL) {
        for (t = 0; t < T_COUNT; t++) { RECT r = ToolRect(w, t); if (RectHit(&r, sx, sy)) { p->Tool = t; InvalidateClient(w, 0, 0, TOOLW, 130); return; } }
        for (i = 0; i < 28; i++) {
            RECT r = SwatchRect(w, i);
            if (RectHit(&r, sx, sy)) { if (Ev == M_RDOWN) p->Bg = Colors[i]; else p->Fg = Colors[i]; InvalidateClient(w, 0, w->Client.h - 44, 40, 44); return; }
        }
        if (!inside) return;
        p->Btn = Ev == M_RDOWN ? 2 : 1;
        col = p->Btn == 2 ? p->Bg : p->Fg;
        p->X0 = p->X1 = p->LastX = cx; p->Y0 = p->Y1 = p->LastY = cy;
        switch (p->Tool) {
        case T_FILL: PFill(w, cx, cy, col); p->Dirty = TRUE; Invalidate(w->Client); return;
        case T_PICK: if (p->Btn == 2) p->Bg = p->Pix[(DWORD)cy * p->W + cx]; else p->Fg = p->Pix[(DWORD)cy * p->W + cx]; InvalidateClient(w, 0, w->Client.h - 44, 40, 44); return;
        case T_PENCIL: Dot(w, cx, cy, col, 1); break;
        case T_BRUSH: Dot(w, cx, cy, col, 3); break;
        case T_ERASER: Dot(w, cx, cy, p->Bg, 7); break;
        }
        p->Down = TRUE; p->Dirty = TRUE;
        PtChanged(w, cx, cy, cx, cy);
        return;
    }
    if (!p->Down) return;
    if (cx < 0) cx = 0;
    if (cy < 0) cy = 0;
    if (cx >= p->W) cx = p->W - 1;
    if (cy >= p->H) cy = p->H - 1;
    col = p->Btn == 2 ? p->Bg : p->Fg;
    if (Ev == M_DRAG) {
        if (p->Tool == T_PENCIL || p->Tool == T_BRUSH || p->Tool == T_ERASER) {
            PLine(w, p->LastX, p->LastY, cx, cy, p->Tool == T_ERASER ? p->Bg : col, p->Tool == T_PENCIL ? 1 : p->Tool == T_BRUSH ? 3 : 7);
            PtChanged(w, p->LastX, p->LastY, cx, cy);
            p->LastX = cx; p->LastY = cy;
        } else {
            PtChanged(w, p->X0, p->Y0, p->X1, p->Y1);
            p->X1 = cx; p->Y1 = cy;
            PtChanged(w, p->X0, p->Y0, p->X1, p->Y1);
        }
    }
    if (Ev == M_UP) {
        p->Down = FALSE;
        switch (p->Tool) {
        case T_LINE: PLine(w, p->X0, p->Y0, cx, cy, col, 1); break;
        case T_RECT: PRect(w, p->X0, p->Y0, cx, cy, col, FALSE, 0); break;
        case T_FRECT: PRect(w, p->X0, p->Y0, cx, cy, col, TRUE, p->Btn == 2 ? p->Fg : p->Bg); break;
        case T_ELLIPSE: PEllipse(w, p->X0, p->Y0, cx, cy, col); break;
        }
        PtChanged(w, p->X0, p->Y0, cx, cy);
        PtChanged(w, p->X0, p->Y0, p->X1, p->Y1);
    }
}

/* ------------------------------------------------------------------ BMP files */
#pragma pack(1)
typedef struct { WORD Type; DWORD Size; WORD R1, R2; DWORD Off; DWORD HSize; long W, H; WORD Planes, Bpp; DWORD Comp, ImgSize; long XR, YR; DWORD Used, Imp; } BMPHDR;
#pragma pack()

void PtSetTitle(WIN *w)
{
    char t[64], p[96];
    _fstrcpy(p, P(w)->Path);
    sprintf(t, "%s - Paint", p[0] ? (strrchr(p, '\\') ? strrchr(p, '\\') + 1 : p) : "untitled");
    WinSetTitle(w, t);
}

BOOL SaveBmp(WIN *w, const char *Path)
{
    PAINTDOC FAR *p = P(w);
    FILE *f = fopen(Path, "wb");
    BMPHDR h;
    int i, y, pad = (4 - p->W % 4) % 4;
    static BYTE row[CW + 4];
    if (!f) return FALSE;
    memset(&h, 0, sizeof(h));
    h.Type = 0x4D42; h.Off = sizeof(h) + 1024; h.HSize = 40; h.W = p->W; h.H = p->H; h.Planes = 1; h.Bpp = 8;
    h.ImgSize = (DWORD)(p->W + pad) * p->H; h.Size = h.Off + h.ImgSize; h.Used = 256;
    fwrite(&h, sizeof(h), 1, f);
    for (i = 0; i < 256; i++) {
        BYTE q[4];
        outp(0x3C7, i);
        q[2] = (BYTE)(inp(0x3C9) << 2); q[1] = (BYTE)(inp(0x3C9) << 2); q[0] = (BYTE)(inp(0x3C9) << 2); q[3] = 0;
        fwrite(q, 4, 1, f);
    }
    for (y = p->H - 1; y >= 0; y--) {
        _fmemcpy(row, p->Pix + (DWORD)y * p->W, p->W);
        memset(row + p->W, 0, pad);
        fwrite(row, 1, p->W + pad, f);
    }
    fclose(f);
    return TRUE;
}

BOOL LoadBmp(WIN *w, const char *Path)
{
    PAINTDOC FAR *p = P(w);
    FILE *f = fopen(Path, "rb");
    BMPHDR h;
    BYTE map[256], q[4];
    static BYTE row[3 * 1024];
    long x, y, stride;
    int i;
    if (!f) return FALSE;
    if (fread(&h, sizeof(h), 1, f) != 1 || h.Type != 0x4D42 || h.Comp != 0 || (h.Bpp != 8 && h.Bpp != 24 && h.Bpp != 4) || h.W <= 0 || h.W > 1024) { fclose(f); return FALSE; }
    if (h.Bpp <= 8) {
        int n = h.Used ? (int)h.Used : 1 << h.Bpp;
        fseek(f, 14 + h.HSize, SEEK_SET);
        for (i = 0; i < n && i < 256; i++) { fread(q, 4, 1, f); map[i] = NearestColor(q[2], q[1], q[0]); }
    }
    p->W = (int)MIN(h.W, CW);
    p->H = (int)MIN(labs(h.H), CH);
    stride = ((h.W * h.Bpp + 31) / 32) * 4;
    _fmemset(p->Pix, C_WHITE, (size_t)CW * CH);
    for (y = 0; y < labs(h.H); y++) {
        long ty = h.H > 0 ? labs(h.H) - 1 - y : y;
        fseek(f, h.Off + y * stride, SEEK_SET);
        if (fread(row, 1, (size_t)MIN(stride, (long)sizeof(row)), f) == 0) break;
        if (ty >= p->H) continue;
        for (x = 0; x < p->W; x++) {
            BYTE c;
            if (h.Bpp == 8) c = map[row[x]];
            else if (h.Bpp == 4) c = map[(row[x / 2] >> ((x & 1) ? 0 : 4)) & 15];
            else c = NearestColor(row[x * 3 + 2], row[x * 3 + 1], row[x * 3]);
            p->Pix[ty * p->W + x] = c;
        }
    }
    fclose(f);
    return TRUE;
}

BOOL PtSave(WIN *w, BOOL As)
{
    PAINTDOC FAR *p = P(w);
    char path[96];
    _fstrcpy(path, p->Path);
    if (As || !path[0]) {
        if (!path[0]) sprintf(path, "%s\\UNTITLED.BMP", MyDocs);
        if (!FileDialog(w, TRUE, "Save As", "*.BMP", path)) return FALSE;
    }
    if (!SaveBmp(w, path)) { MessageBox(w, "Paint", "The picture couldn't be saved.", ICO_ERROR, MB_OK); return FALSE; }
    _fstrcpy(p->Path, path);
    p->Dirty = FALSE;
    PtSetTitle(w);
    RecentAdd(path);
    return TRUE;
}

BOOL PtAskSave(WIN *w)
{
    int r;
    if (!P(w)->Dirty) return TRUE;
    r = MessageBox(w, "Paint", "Save changes to this picture?", ICO_WARN, MB_YESNOCANCEL);
    if (r == ID_CANCEL) return FALSE;
    if (r == ID_YES) return PtSave(w, FALSE);
    return TRUE;
}

void PtCommand(WIN *w, int Id)
{
    PAINTDOC FAR *p = P(w);
    char path[96];
    long i;
    int x, y;
    switch (Id) {
    case PT_NEW: if (PtAskSave(w)) { p->W = CW; p->H = CH; _fmemset(p->Pix, C_WHITE, (size_t)CW * CH); p->Path[0] = 0; p->Dirty = FALSE; PtSetTitle(w); Invalidate(w->Client); } break;
    case PT_OPEN:
        if (!PtAskSave(w)) break;
        sprintf(path, "%s\\", MyDocs);
        if (FileDialog(w, FALSE, "Open", "*.BMP", path)) {
            if (LoadBmp(w, path)) { _fstrcpy(p->Path, path); p->Dirty = FALSE; PtSetTitle(w); RecentAdd(path); }
            else MessageBox(w, "Paint", "Paint can't read this file. It can open 4, 8 and 24-bit uncompressed BMP pictures.", ICO_ERROR, MB_OK);
            Invalidate(w->Client);
        }
        break;
    case PT_SAVE: PtSave(w, FALSE); break;
    case PT_SAVEAS: PtSave(w, TRUE); break;
    case PT_EXIT: WinClose(w); break;
    case PT_CLEAR: _fmemset(p->Pix, p->Bg, (size_t)p->W * p->H); p->Dirty = TRUE; Invalidate(w->Client); break;
    case PT_INVERT: for (i = 0; i < (long)p->W * p->H; i++) { BYTE c = p->Pix[i]; p->Pix[i] = c < 16 ? (BYTE)(15 - c) : c < C_GREYS ? (BYTE)(C_CUBE + 215 - (c - C_CUBE)) : (BYTE)(C_GREYS + 21 - (c - C_GREYS)); } p->Dirty = TRUE; Invalidate(w->Client); break;
    case PT_FLIPH: for (y = 0; y < p->H; y++) for (x = 0; x < p->W / 2; x++) { BYTE FAR *a = p->Pix + (DWORD)y * p->W + x, FAR *b = p->Pix + (DWORD)y * p->W + p->W - 1 - x, t = *a; *a = *b; *b = t; } p->Dirty = TRUE; Invalidate(w->Client); break;
    case PT_FLIPV: for (y = 0; y < p->H / 2; y++) for (x = 0; x < p->W; x++) { BYTE FAR *a = p->Pix + (DWORD)y * p->W + x, FAR *b = p->Pix + (DWORD)(p->H - 1 - y) * p->W + x, t = *a; *a = *b; *b = t; } p->Dirty = TRUE; Invalidate(w->Client); break;
    case PT_ABOUT: OpenAbout(w, "Paint", ICO_PAINT); break;
    }
}

BOOL PtClose(WIN *w) { return PtAskSave(w); }
void PtDestroy(WIN *w) { _ffree(P(w)->Pix); _ffree(w->Data); }

void OpenPaint(const char *Path)
{
    WIN *w = WinCreate("untitled - Paint", ICO_PAINT, 60, 24, TOOLW + CW + 2 * FRAME + 26, CH + 60 + MENUH + CAPTION + 2 * FRAME + 6, WS_NORMAL);
    PAINTDOC FAR *p;
    if (!w) return;
    p = (PAINTDOC FAR *)_fmalloc(sizeof(PAINTDOC));
    if (p) { _fmemset(p, 0, sizeof(PAINTDOC)); p->Pix = (BYTE FAR *)_fmalloc((size_t)CW * CH); }
    if (p && !p->Pix) { OffFree(); p->Pix = (BYTE FAR *)_fmalloc((size_t)CW * CH); }     /* (the drawing strip gives way: it comes back smaller) */
    if (!p || !p->Pix) { if (p) _ffree(p); free(w); MessageBox(NULL, "Paint", "There isn't enough memory to start Paint.\n\nClose some windows and try again.", ICO_ERROR, MB_OK); return; }
    w->Data = p;
    p->W = CW; p->H = CH; p->Fg = C_BLACK; p->Bg = C_WHITE; p->Tool = T_PENCIL;
    _fmemset(p->Pix, C_WHITE, (size_t)CW * CH);
    w->Menu = PtMenu;
    w->MinW = 300; w->MinH = 200;
    w->Paint = PtPaint; w->Mouse = PtMouse; w->Command = PtCommand; w->Close = PtClose; w->Destroy = PtDestroy;
    w->Resized = InvalidateWin;
    WinLayout(w);
    if (Path) {
        if (LoadBmp(w, Path)) _fstrncpy(p->Path, Path, 95);
        else MessageBox(NULL, "Paint", "Paint can't read this file.", ICO_ERROR, MB_OK);
    }
    PtSetTitle(w);
    WinShow(w);
}
