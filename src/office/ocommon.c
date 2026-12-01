/*
 * ocommon.c - what Apex Office 97's programs share: the document fonts, the toolbars (flat, raised
 * under the mouse, as in 1997), the status bar, a plain-text editing box, and small helpers.
 */
#include "office/office.h"
#include <time.h>
#include <dos.h>

PIC TbPic[TB_COUNT];

/* ------------------------------------------------------------------ the document fonts */
const char *FaceNames[NFACES] = { "Liberation Sans", "Liberation Serif", "Liberation Mono" };
const int PtSizes[NPT] = { 8, 10, 12, 14, 18, 24, 28 };
const char *PtNames[NPT] = { "8", "10", "12", "14", "18", "24", "28" };

#pragma pack(1)
typedef struct { BYTE Face, Pt, Style, Pad; DWORD Off, PLen; WORD FLen; } FONTIDX;
#pragma pack()
static FONTIDX *Idx;
static int NIdx = -1;
#define NCACHE 10
static struct { int Face, Pt, Style; DWORD Used; FONT F; WORD Bytes; } Cache[NCACHE];
static DWORD UseClock;

static FILE *FontFile(void)
{
    char p[96];
    sprintf(p, "%s\\OFONTS.RES", OfficeDir);
    return fopen(p, "rb");
}

static void IdxLoad(void)
{
    FILE *f = FontFile();
    char sig[8];
    WORD n;
    NIdx = 0;
    if (!f) return;
    if (fread(sig, 1, 8, f) == 8 && !memcmp(sig, "AOFONT01", 8) && fread(&n, 2, 1, f) == 1 && n < 200) {
        Idx = (FONTIDX *)malloc(n * sizeof(FONTIDX));
        if (Idx && fread(Idx, sizeof(FONTIDX), n, f) == n) NIdx = n;
    }
    fclose(f);
}

/* LZSS (as tools/mkassets.py packs it) from the file into Out */
static BOOL Unpack(FILE *f, DWORD PLen, BYTE FAR *Out, WORD FLen)
{
    BYTE FAR *ring = ResLendRing();
    static BYTE in[512];
    int pos = 0, flags = 0, bits = 0, have = 0, at = 0;
    WORD done = 0;
    _fmemset(ring, 0, 4096);
#define NEXT() (at < have ? in[at++] : ((have = (int)fread(in, 1, (size_t)MIN((DWORD)sizeof(in), PLen), f)) <= 0 ? -1 : (PLen -= have, at = 1, in[0])))
    while (done < FLen) {
        int b;
        if (!bits) { if ((flags = NEXT()) < 0) return FALSE; bits = 8; }
        bits--;
        if (flags & 1) {
            if ((b = NEXT()) < 0) return FALSE;
            ring[pos] = (BYTE)b; pos = (pos + 1) & 4095; Out[done++] = (BYTE)b;
        } else {
            int lo = NEXT(), hi = NEXT(), off, n, from;
            if (lo < 0 || hi < 0) return FALSE;
            off = lo | ((hi >> 4) << 8); n = (hi & 15) + 3;
            from = (pos - off) & 4095;
            while (n-- > 0 && done < FLen) {
                BYTE c = ring[from]; from = (from + 1) & 4095;
                ring[pos] = c; pos = (pos + 1) & 4095; Out[done++] = c;
            }
        }
        flags >>= 1;
    }
#undef NEXT
    return TRUE;
}

static BOOL FontLoad(int Face, int Pt, int Style, FONT *Ft, WORD *Bytes)
{
    int i;
    FILE *f;
    BYTE FAR *body;
    if (NIdx < 0) IdxLoad();
    for (i = 0; i < NIdx; i++) if (Idx[i].Face == Face && Idx[i].Pt == Pt && Idx[i].Style == Style) break;
    if (i >= NIdx) return FALSE;
    if (!(f = FontFile())) return FALSE;
    body = (BYTE FAR *)_fmalloc(Idx[i].FLen);
    if (!body) { fclose(f); return FALSE; }
    fseek(f, (long)Idx[i].Off, SEEK_SET);
    if (!Unpack(f, Idx[i].PLen, body, Idx[i].FLen)) { _ffree(body); fclose(f); return FALSE; }
    fclose(f);
    /* the body: height, ascent, 256 widths, 256 offsets, the glyphs */
    Ft->Height = *(WORD FAR *)body; Ft->Ascent = *(WORD FAR *)(body + 2);
    _fmemcpy(Ft->Width, body + 4, 256);
    _fmemcpy(Ft->Offset, body + 260, 512);
    Ft->Bits = body + 772;          /* (the whole block stays: freed from Bits - 772) */
    *Bytes = Idx[i].FLen;
    return TRUE;
}

/* the fonts in memory all let go (they load again as they're drawn): for when memory runs short */
void OFontFlush(void)
{
    int i;
    for (i = 0; i < NCACHE; i++) if (Cache[i].F.Bits) { _ffree(Cache[i].F.Bits - 772); Cache[i].F.Bits = NULL; }
}

/* memory: if there isn't enough, the fonts make room */
void FAR *OAlloc(unsigned Size)
{
    void FAR *p = _fmalloc(Size);
    if (!p) { OFontFlush(); p = _fmalloc(Size); }
    return p;
}

FONT *OFont(int Face, int PtIndex, int Style)
{
    int i, pt, free_ = -1, old = 0;
    long bytes = 0;
    Style &= ST_BOLD | ST_ITALIC;
    if (PtIndex < 0) PtIndex = 0;
    if (PtIndex >= NPT) PtIndex = NPT - 1;
    pt = PtSizes[PtIndex];
    UseClock++;
    for (i = 0; i < NCACHE; i++) {
        if (Cache[i].F.Bits && Cache[i].Face == Face && Cache[i].Pt == pt && Cache[i].Style == Style) { Cache[i].Used = UseClock; return &Cache[i].F; }
        if (!Cache[i].F.Bits) { if (free_ < 0) free_ = i; }
        else { bytes += Cache[i].Bytes; if (Cache[old].F.Bits == NULL || Cache[i].Used < Cache[old].Used) old = i; }
    }
    /* keep the fonts in memory under 48 KB: the least used go first */
    while (free_ < 0 || bytes > 48000L) {
        int k, lru = -1;
        for (k = 0; k < NCACHE; k++) if (Cache[k].F.Bits && (lru < 0 || Cache[k].Used < Cache[lru].Used)) lru = k;
        if (lru < 0) break;
        bytes -= Cache[lru].Bytes;
        _ffree(Cache[lru].F.Bits - 772);
        Cache[lru].F.Bits = NULL;
        free_ = lru;
    }
    (void)old;
    if (free_ < 0) return &FontUi;
    if (!FontLoad(Face, pt, Style, &Cache[free_].F, &Cache[free_].Bytes)) {
        /* not there (or no memory): the plain one, else Apex97's own */
        if (Style) return OFont(Face, PtIndex, 0);
        return Face == FACE_MONO ? &FontFixed : &FontUi;
    }
    Cache[free_].Face = Face; Cache[free_].Pt = pt; Cache[free_].Style = Style; Cache[free_].Used = UseClock;
    return &Cache[free_].F;
}

FONT *OFontPx(int Face, int Px, int Style, int *Scale)
{
    int i, best = 0;
    *Scale = 1;
    if (Px > 44) { *Scale = 2; Px /= 2; }
    for (i = 0; i < NPT; i++) if (PtSizes[i] * 4 / 3 <= Px + 1) best = i;
    return OFont(Face, best, Style);
}

int OTextWidth(int Face, int PtIndex, int Style, const char FAR *s, int n)
{
    FONT *f = OFont(Face, PtIndex, Style);
    int w = 0;
    for (; n > 0 && *s; s++, n--) w += f->Width[(BYTE)*s];
    return w;
}

void ODrawText(int Face, int PtIndex, int Style, int x, int y, const char FAR *s, int n, BYTE c)
{
    FONT *f = OFont(Face, PtIndex, Style);
    static char buf[256];
    int k = MIN(n, 255), w = 0, i;
    for (i = 0; i < k && s[i]; i++) { buf[i] = s[i]; w += f->Width[(BYTE)s[i]]; }
    buf[i] = 0;
    DrawTextN(f, x, y, buf, i, c);
    if (Style & ST_UNDER) HLine(x, y + f->Ascent + 1 + (f->Height > 20), w, c);
}

/* a font drawn twice the size: each dot 2 x 2 (Apex Show's big titles) */
void DrawTextBig(FONT *f, int Scale, int x, int y, const char FAR *s, int n, BYTE c)
{
    static char buf[256];
    int i;
    for (i = 0; i < n && i < 255 && s[i]; i++) buf[i] = s[i];
    buf[i] = 0;
    if (Scale <= 1) { DrawTextN(f, x, y, buf, i, c); return; }
    DrawTextScaled(f, x, y, buf, c, Scale);
}

/* ------------------------------------------------------------------ the frame */

/* each item's x in its toolbar (client), and its width */
static int ItemX(const TBITEM *b, int k, int *w)
{
    int x = 10, i;
    for (i = 0; ; i++) {
        int g = b[i].Glyph, iw = g == TBSEP ? 8 : g <= -1000 ? -1000 - g + 4 : 23;
        if (i == k) { *w = iw; return x; }
        x += iw;
    }
}

int OfTop(WIN *w) { OFRAME FAR *f = OF(w); return f->NBars * TBH + 1; }

RECT OfExtra(WIN *w)
{
    OFRAME FAR *f = OF(w);
    return MkRect(w->Client.x, w->Client.y + OfTop(w), w->Client.w, f->ExtraH);
}

RECT OfDoc(WIN *w)
{
    OFRAME FAR *f = OF(w);
    int top = OfTop(w) + f->ExtraH, h = w->Client.h - top - (f->Status ? STATUSH : 0);
    return MkRect(w->Client.x, w->Client.y + top, w->Client.w, MAX(h, 0));
}

void OfSlot(WIN *w, int Bar, int Nth, int *x, int *y)
{
    OFRAME FAR *f = OF(w);
    const TBITEM *b = f->Bar[Bar];
    int i, n = 0, iw;
    for (i = 0; b[i].Glyph != TBEND; i++) if (b[i].Glyph <= -1000 && n++ == Nth) { *x = ItemX(b, i, &iw) + 2; *y = Bar * TBH + 2; return; }
    *x = *y = 0;
}

CTRL *OfCombo(WIN *w, int Bar, int Nth, int Id, int Width, const char **Items, int Count)
{
    int x, y;
    CTRL *c;
    OfSlot(w, Bar, Nth, &x, &y);
    c = AddCtrl(w, CT_COMBO, Id, x, y + 1, Width, 20, "");
    if (c) { c->Items = Items; c->Count = Count; c->Value = 0; }
    return c;
}

void OfSetStatus(WIN *w, const char *Text)
{
    OFRAME FAR *f = OF(w);
    if (!f->Status || !_fstrcmp(f->StatusText, Text)) return;
    _fstrncpy(f->StatusText, Text, sizeof(f->StatusText) - 1);
    Invalidate(MkRect(w->Client.x, w->Client.y + w->Client.h - STATUSH, w->Client.w, STATUSH));
}

void OfInvalidateDoc(WIN *w) { Invalidate(OfDoc(w)); }
void OfInvalidateBars(WIN *w) { Invalidate(MkRect(w->Client.x, w->Client.y, w->Client.w, OfTop(w))); }

/* a toolbar picture; greyed: embossed (white a pixel down and right, grey over it) */
void OfDrawGlyph(int Glyph, int x, int y, BOOL Grey)
{
    PIC *p = &TbPic[Glyph];
    static BYTE row[16];
    int i, j;
    if (Glyph < 0 || Glyph >= TB_COUNT || !p->Bits) return;
    if (!Grey) { DrawPic(p, x, y); return; }
    for (j = 0; j < 16; j++) {
        const BYTE FAR *s = p->Bits + j * 16;
        for (i = 0; i < 16; i++) {
            BYTE c = s[i];
            /* only the darker pixels show embossed (a light fill would be a blot) */
            row[i] = c == C_CLEAR || c == C_WHITE || c == C_YELLOW || c == C_SILVER || (c >= C_GREYS && c - C_GREYS > 14) ? C_CLEAR : Sc.Light;
        }
        BlitRow(x + 1, y + j + 1, 16, (BYTE FAR *)row, TRUE);
    }
    for (j = 0; j < 16; j++) {
        const BYTE FAR *s = p->Bits + j * 16;
        for (i = 0; i < 16; i++) {
            BYTE c = s[i];
            row[i] = c == C_CLEAR || c == C_WHITE || c == C_YELLOW || c == C_SILVER || (c >= C_GREYS && c - C_GREYS > 14) ? C_CLEAR : Sc.Shadow;
        }
        BlitRow(x, y + j, 16, (BYTE FAR *)row, TRUE);
    }
}

static void PaintBars(WIN *w)
{
    OFRAME FAR *f = OF(w);
    RECT c = w->Client;
    int b, i;
    FillRect(c.x, c.y, c.w, OfTop(w), Sc.Face);
    HLine(c.x, c.y, c.w, Sc.Light);
    for (b = 0; b < f->NBars; b++) {
        const TBITEM *t = f->Bar[b];
        int y = c.y + b * TBH;
        /* the grip: two raised bars, as a toolbar you could drag */
        Bevel1(c.x + 3, y + 3, 3, TBH - 6, FALSE);
        Bevel1(c.x + 6, y + 3, 3, TBH - 6, FALSE);
        if (b) { HLine(c.x, y, c.w, Sc.Shadow); HLine(c.x, y + 1, c.w, Sc.Light); }
        for (i = 0; t[i].Glyph != TBEND; i++) {
            int iw, x = c.x + ItemX(t, i, &iw);
            if (t[i].Glyph == TBSEP) { VLine(x + 3, y + 3, TBH - 6, Sc.Shadow); VLine(x + 4, y + 3, TBH - 6, Sc.Light); continue; }
            if (t[i].Glyph <= -1000) continue;
            {
                BOOL grey = f->IsGrey && f->IsGrey(w, t[i].Id), on = f->IsOn && f->IsOn(w, t[i].Id);
                BOOL hot = f->HotBar == b && f->HotItem == i, down = f->DownBar == b && f->DownItem == i && hot;
                int bx = x, by = y + 2, off = (down || on) ? 1 : 0;
                if (on && !down) {          /* held in: the dithered lighter face */
                    static BYTE row[24];
                    int j, k;
                    for (j = 1; j < 21; j++) {
                        for (k = 0; k < 21; k++) row[k] = ((j + k) & 1) ? Sc.Light : Sc.Face;
                        BlitRow(bx + 1, by + j, 21, (BYTE FAR *)row, FALSE);
                    }
                }
                if (!grey && (down || on)) Bevel1(bx, by, 23, 22, TRUE);
                else if (!grey && hot) Bevel1(bx, by, 23, 22, FALSE);
                OfDrawGlyph(t[i].Glyph, bx + 3 + off, by + 3 + off, grey);
            }
        }
    }
    HLine(c.x, c.y + OfTop(w) - 1, c.w, Sc.Shadow);
}

static void PaintStatus(WIN *w)
{
    OFRAME FAR *f = OF(w);
    RECT c = w->Client, r = MkRect(c.x, c.y + c.h - STATUSH, c.w, STATUSH);
    FillRect(r.x, r.y, r.w, r.h, Sc.Face);
    if (f->StatusPaint) { f->StatusPaint(w, r); return; }
    Bevel1(r.x + 2, r.y + 2, r.w - 4, r.h - 3, TRUE);
    {
        static char s[100];
        _fstrcpy(s, f->StatusText);
        DrawTextFit(&FontUi, r.x + 6, r.y + 4, s, Sc.Text, r.w - 12);
    }
}

static void OfPaint(WIN *w)
{
    OFRAME FAR *f = OF(w);
    RECT keep = Clip, cl, d;
    d = MkRect(w->Client.x, w->Client.y, w->Client.w, OfTop(w));
    if (RectAnd(&cl, &keep, &d)) { SetClip(cl); PaintBars(w); }
    d = OfExtra(w);
    if (f->ExtraH && RectAnd(&cl, &keep, &d)) {
        SetClip(cl);
        if (f->ExtraPaint) f->ExtraPaint(w, d); else FillRect(d.x, d.y, d.w, d.h, Sc.Face);
    }
    d = OfDoc(w);
    if (RectAnd(&cl, &keep, &d)) { SetClip(cl); if (f->DocPaint) f->DocPaint(w, d); else FillRect(d.x, d.y, d.w, d.h, C_GREY); }
    d = MkRect(w->Client.x, w->Client.y + w->Client.h - STATUSH, w->Client.w, STATUSH);
    if (f->Status && RectAnd(&cl, &keep, &d)) { SetClip(cl); PaintStatus(w); }
    Clip = keep;
}

static void InvalItem(WIN *w, int b, int i)
{
    OFRAME FAR *f = OF(w);
    int iw, x;
    if (b < 0 || b >= f->NBars || i < 0) return;
    x = ItemX(f->Bar[b], i, &iw);
    InvalidateClient(w, x, b * TBH + 2, iw, 22);
}

static BOOL BarHit(WIN *w, int x, int y, int *Bar, int *Item)
{
    OFRAME FAR *f = OF(w);
    int b = y / TBH, i;
    if (y < 0 || b >= f->NBars || y >= f->NBars * TBH) return FALSE;
    for (i = 0; f->Bar[b][i].Glyph != TBEND; i++) {
        int iw, ix = ItemX(f->Bar[b], i, &iw);
        if (x >= ix && x < ix + iw && f->Bar[b][i].Glyph >= 0) { *Bar = b; *Item = i; return TRUE; }
    }
    return FALSE;
}

static void SetHot(WIN *w, int b, int i)
{
    OFRAME FAR *f = OF(w);
    if (f->HotBar == b && f->HotItem == i) return;
    InvalItem(w, f->HotBar, f->HotItem);
    f->HotBar = b; f->HotItem = i;
    InvalItem(w, b, i);
    if (b >= 0) {        /* (what the button does, in the status bar: as the tooltips' text did) */
    }
}

static void OfMouse(WIN *w, int Ev, int x, int y)
{
    OFRAME FAR *f = OF(w);
    int b, i, top = OfTop(w);
    RECT d = OfDoc(w), e = OfExtra(w);
    /* a press that started in the document stays the document's */
    if (f->DownBar == -2) {
        if (f->DocMouse) f->DocMouse(w, Ev, x - (d.x - w->Client.x), y - (d.y - w->Client.y));
        if (Ev == M_UP) f->DownBar = -1;
        return;
    }
    if (f->DownBar == -3) {
        if (f->ExtraMouse) f->ExtraMouse(w, Ev, x, y - top);
        if (Ev == M_UP) f->DownBar = -1;
        return;
    }
    if (f->DownBar >= 0) {      /* a button held down */
        BOOL in = BarHit(w, x, y, &b, &i) && b == f->DownBar && i == f->DownItem;
        if (Ev == M_DRAG || Ev == M_MOVE) { SetHot(w, in ? b : -1, in ? i : -1); return; }
        if (Ev == M_UP) {
            int id = f->Bar[f->DownBar][f->DownItem].Id;
            InvalItem(w, f->DownBar, f->DownItem);
            f->DownBar = -1;
            if (in && !(f->IsGrey && f->IsGrey(w, id)) && w->Command) w->Command(w, id);
        }
        return;
    }
    if (y < top) {
        if (BarHit(w, x, y, &b, &i)) {
            SetHot(w, b, i);
            if (Ev == M_DOWN || Ev == M_DBL) { f->DownBar = b; f->DownItem = i; InvalItem(w, b, i); }
        } else SetHot(w, -1, -1);
        return;
    }
    SetHot(w, -1, -1);
    if (f->ExtraH && y < top + f->ExtraH) {
        if (f->ExtraMouse) f->ExtraMouse(w, Ev, x, y - top);
        if (Ev == M_DOWN || Ev == M_DBL) f->DownBar = -3;
        return;
    }
    if (RectHit(&d, x + w->Client.x, y + w->Client.y) || Ev != M_MOVE) {
        if (f->DocMouse) f->DocMouse(w, Ev, x - (d.x - w->Client.x), y - (d.y - w->Client.y));
        if (Ev == M_DOWN || Ev == M_DBL) f->DownBar = -2;
    }
    (void)e;
}

static void OfTimer(WIN *w)
{
    OFRAME FAR *f = OF(w);
    /* the mouse has left the toolbars: no button raised */
    if (f->HotBar >= 0 && f->DownBar < 0) {
        RECT bars = MkRect(w->Client.x, w->Client.y, w->Client.w, OfTop(w));
        if (!RectHit(&bars, MouseX, MouseY) || w != Active) SetHot(w, -1, -1);
    }
    if (f->DownBar != -1 && !(MouseButtons & 1)) {      /* (released outside, where nobody told us) */
        if (f->DownBar >= 0) InvalItem(w, f->DownBar, f->DownItem);
        f->DownBar = -1;
    }
    if (f->AppTimer) f->AppTimer(w);
}

void OfInit(WIN *w, OFRAME FAR *f)
{
    w->Data = f;
    f->HotBar = f->HotItem = f->DownBar = f->DownItem = -1;
    w->Paint = OfPaint; w->Mouse = OfMouse; w->Timer = OfTimer;
}

/* ------------------------------------------------------------------ a plain-text box */
BOOL TbxCaretOn = TRUE;

BOOL TbxInit(TEXTBOX *t, unsigned Cap, const char FAR *Text)
{
    memset(t, 0, sizeof(*t));
    t->Buf = (char FAR *)OAlloc(Cap + 1);
    if (!t->Buf) return FALSE;
    t->Cap = Cap; t->Pt = 1; t->Scale = 1; t->Colour = C_BLACK; t->Back = C_WHITE;
    TbxSet(t, Text ? Text : "");
    return TRUE;
}
void TbxFree(TEXTBOX *t) { if (t->Buf) _ffree(t->Buf); t->Buf = NULL; }
void TbxSet(TEXTBOX *t, const char FAR *Text)
{
    unsigned n = (unsigned)_fstrlen(Text);
    if (n > t->Cap) n = t->Cap;
    _fmemcpy(t->Buf, Text, n); t->Buf[n] = 0;
    t->Len = n; t->Caret = t->Anchor = 0; t->Top = 0;
}

static FONT *TbxFont(TEXTBOX *t) { return OFont(t->Face, t->Pt, t->Style); }
static int TbxCharW(TEXTBOX *t, FONT *f, char c) { return f->Width[(BYTE)c] * t->Scale; }
static int TbxLineH(TEXTBOX *t) { return TbxFont(t)->Height * t->Scale + 1; }

/* the lines, wrapped to Width: each one's start (up to Max of them); returns how many */
static int TbxLines(TEXTBOX *t, int Width, unsigned *Start, int Max)
{
    FONT *f = TbxFont(t);
    unsigned i = 0;
    int n = 0, indent = t->Bullets ? 16 * t->Scale : 0;
    for (;;) {
        unsigned s = i, brk = 0;
        int w = indent;
        if (n < Max) Start[n] = s;
        n++;
        while (i < t->Len && t->Buf[i] != '\n') {
            int cw = TbxCharW(t, f, t->Buf[i]);
            if (w + cw > Width && i > s) { if (brk > s) i = brk; break; }
            w += cw;
            if (t->Buf[i] == ' ') brk = i + 1;
            i++;
        }
        if (i >= t->Len) break;
        if (t->Buf[i] == '\n') i++;
        if (i >= t->Len && t->Buf[t->Len - 1] == '\n') { if (n < Max) Start[n] = t->Len; n++; break; }
    }
    return n;
}

int TbxHeight(TEXTBOX *t, int Width)
{
    static unsigned st[400];
    return TbxLines(t, Width, st, 400) * TbxLineH(t);
}

static unsigned LineEndOf(TEXTBOX *t, unsigned *st, int n, int k) { return k + 1 < n ? st[k + 1] : t->Len; }

void TbxPaint(TEXTBOX *t, RECT r, BOOL Focus)
{
    static unsigned st[400];
    FONT *f = TbxFont(t);
    int n = TbxLines(t, r.w - 4, st, 400), k, lh = TbxLineH(t), y = r.y + 2;
    unsigned lo = MIN(t->Caret, t->Anchor), hi = MAX(t->Caret, t->Anchor);
    RECT keep = Clip, cl;
    if (t->Back != C_CLEAR) FillRect(r.x, r.y, r.w, r.h, t->Back);
    if (!RectAnd(&cl, &keep, &r)) return;
    SetClip(cl);
    for (k = t->Top; k < n && k < 400 && y < r.y + r.h; k++, y += lh) {
        unsigned a = st[k], b = LineEndOf(t, st, n, k), i;
        int x = r.x + 2 + (t->Bullets ? 16 * t->Scale : 0), lw = 0;
        while (b > a && (t->Buf[b - 1] == '\n')) b--;
        for (i = a; i < b; i++) lw += TbxCharW(t, f, t->Buf[i]);
        if (t->Centre) x = r.x + (r.w - lw) / 2;
        if (t->Bullets && b > a && (k == 0 || t->Buf[st[k] - 1] == '\n')) {
            int bs = 3 * t->Scale + 1, by = y + (f->Ascent * t->Scale) / 2 + 1;
            FillRect(x - 12 * t->Scale, by - bs / 2, bs, bs, t->Colour);
        }
        for (i = a; i < b; i++) {
            int cw = TbxCharW(t, f, t->Buf[i]);
            BOOL sel = Focus && i >= lo && i < hi;
            if (sel) FillRect(x, y, cw, lh - 1, Sc.Highlight);
            DrawTextBig(f, t->Scale, x, y, t->Buf + i, 1, sel ? Sc.HighlightText : t->Colour);
            if (t->Style & ST_UNDER) HLine(x, y + f->Ascent * t->Scale + 1, cw, t->Colour);
            x += cw;
        }
        if (Focus && TbxCaretOn && lo == hi) {
            /* the caret: on this line if it's between a and the line's end (the next line's start for wraps) */
            unsigned e = LineEndOf(t, st, n, k);
            if (t->Caret >= a && (t->Caret < e || (k == n - 1)) && !(t->Caret == e && k + 1 < n)) {
                int cx = r.x + 2 + (t->Bullets ? 16 * t->Scale : 0);
                if (t->Centre) cx = r.x + (r.w - lw) / 2;
                for (i = a; i < t->Caret && i < b; i++) cx += TbxCharW(t, f, t->Buf[i]);
                VLine(cx, y, lh - 1, t->Colour == C_WHITE ? C_WHITE : C_BLACK);
            }
        }
    }
    Clip = keep;
}

static unsigned TbxAt(TEXTBOX *t, RECT r, int x, int y)
{
    static unsigned st[400];
    FONT *f = TbxFont(t);
    int n = TbxLines(t, r.w - 4, st, 400), k = t->Top + (y - r.y - 2) / TbxLineH(t), cx;
    unsigned a, b, i;
    if (y < r.y) k = t->Top;
    if (k >= n) k = n - 1;
    if (k < 0) k = 0;
    a = st[k]; b = LineEndOf(t, st, n, k);
    while (b > a && t->Buf[b - 1] == '\n') b--;
    cx = r.x + 2 + (t->Bullets ? 16 * t->Scale : 0);
    if (t->Centre) { int lw = 0; for (i = a; i < b; i++) lw += TbxCharW(t, f, t->Buf[i]); cx = r.x + (r.w - lw) / 2; }
    for (i = a; i < b; i++) {
        int cw = TbxCharW(t, f, t->Buf[i]);
        if (x < cx + cw / 2) return i;
        cx += cw;
    }
    if (b < t->Len && k + 1 < n && t->Buf[b] != '\n' && b > a && b == LineEndOf(t, st, n, k)) return b - 1 + 1;
    return b;
}

void TbxMouse(TEXTBOX *t, RECT r, int Ev, int x, int y)
{
    unsigned p = TbxAt(t, r, x, y);
    if (Ev == M_DOWN) { t->Caret = p; if (!(KeyShift() & SHIFT_ANY)) t->Anchor = p; }
    else if (Ev == M_DRAG) t->Caret = p;
    else if (Ev == M_DBL) {
        unsigned a = p, b = p;
        while (a > 0 && isalnum((BYTE)t->Buf[a - 1])) a--;
        while (b < t->Len && isalnum((BYTE)t->Buf[b])) b++;
        t->Anchor = a; t->Caret = b;
    }
    TbxCaretOn = TRUE;
}

static void TbxDelSel(TEXTBOX *t)
{
    unsigned lo = MIN(t->Caret, t->Anchor), hi = MAX(t->Caret, t->Anchor);
    if (hi == lo) return;
    _fmemmove(t->Buf + lo, t->Buf + hi, t->Len - hi + 1);
    t->Len -= hi - lo; t->Caret = t->Anchor = lo;
}

static void TbxInsert(TEXTBOX *t, const char FAR *s, unsigned n)
{
    TbxDelSel(t);
    if (t->Len + n > t->Cap) n = t->Cap - t->Len;
    if (!n) return;
    _fmemmove(t->Buf + t->Caret + n, t->Buf + t->Caret, t->Len - t->Caret + 1);
    _fmemcpy(t->Buf + t->Caret, s, n);
    t->Len += n; t->Caret += n; t->Anchor = t->Caret;
}

static BOOL TbxKey0(TEXTBOX *t, RECT r, int Key);
/* a key, and where the box changed from: the line before the first character it could have touched
   (a word may wrap back up), or the top if it scrolled */
BOOL TbxKey(TEXTBOX *t, RECT r, int Key)
{
    static unsigned st[400];
    unsigned lo = MIN(t->Caret, t->Anchor);
    int top = t->Top, n, k;
    BOOL used = TbxKey0(t, r, Key);
    lo = MIN(lo, MIN(t->Caret, t->Anchor));
    n = TbxLines(t, r.w - 4, st, 400);
    for (k = 0; k + 1 < n && k + 1 < 400 && st[k + 1] <= lo; k++) ;
    t->DirtyY = t->Top != top ? 0 : MAX(0, (k - 1 - t->Top) * TbxLineH(t) + 2);
    return used;
}

static BOOL TbxKey0(TEXTBOX *t, RECT r, int Key)
{
    static unsigned st[400];
    BYTE ch = (BYTE)(Key & 0xFF);
    BOOL shift = (KeyShift() & SHIFT_ANY) != 0, moved = FALSE;
    unsigned c = t->Caret;
    int n, k;
    TbxCaretOn = TRUE;
    if (Key == K_LEFT) { if (c > 0) c--; moved = TRUE; }
    else if (Key == K_RIGHT) { if (c < t->Len) c++; moved = TRUE; }
    else if (Key == K_HOME || Key == K_END || Key == K_UP || Key == K_DOWN) {
        FONT *f = TbxFont(t);
        n = TbxLines(t, r.w - 4, st, 400);
        for (k = 0; k + 1 < n && st[k + 1] <= c && !(st[k + 1] == c && c == t->Len && t->Buf[c - 1] != '\n' && 0); k++) ;
        if (Key == K_HOME) c = st[k];
        else if (Key == K_END) { c = LineEndOf(t, st, n, k); if (c > st[k] && c <= t->Len && t->Buf[c - 1] == '\n') c--; else if (k + 1 < n && c > st[k]) c--; if (k == n - 1) c = t->Len; }
        else {
            int x = 0, to = k + (Key == K_UP ? -1 : 1);
            unsigned i;
            for (i = st[k]; i < c; i++) x += TbxCharW(t, f, t->Buf[i]);
            if (to < 0 || to >= n) return FALSE;
            c = st[to];
            {
                unsigned e = LineEndOf(t, st, n, to);
                while (c < e && t->Buf[c] != '\n' && x > TbxCharW(t, f, t->Buf[c]) / 2) { x -= TbxCharW(t, f, t->Buf[c]); c++; }
                if (c == e && to + 1 < n && c > st[to]) c--;
            }
        }
        moved = TRUE;
    }
    if (moved) {
        t->Caret = c;
        if (!shift) t->Anchor = c;
        /* keep the caret in sight */
        n = TbxLines(t, r.w - 4, st, 400);
        for (k = 0; k + 1 < n && st[k + 1] <= t->Caret; k++) ;
        if (k < t->Top) t->Top = k;
        while ((k - t->Top + 1) * TbxLineH(t) > r.h - 4 && t->Top < k) t->Top++;
        return TRUE;
    }
    if (t->ReadOnly) {
        if (ch == 3 && t->Caret != t->Anchor) goto copy;
        if (ch == 1) { t->Anchor = 0; t->Caret = t->Len; return TRUE; }
        return FALSE;
    }
    if (ch == 1) { t->Anchor = 0; t->Caret = t->Len; return TRUE; }               /* Ctrl+A */
    if (ch == 3 || ch == 24) {                                                    /* Ctrl+C, Ctrl+X */
copy:   {
            unsigned lo = MIN(t->Caret, t->Anchor), hi = MAX(t->Caret, t->Anchor);
            if (hi == lo) return FALSE;
            if (Clipboard) _ffree(Clipboard);
            Clipboard = (char FAR *)_fmalloc(hi - lo + 1);
            if (Clipboard) { _fmemcpy(Clipboard, t->Buf + lo, hi - lo); ClipLen = hi - lo; }
            if (ch == 24 && !t->ReadOnly) TbxDelSel(t);
            return TRUE;
        }
    }
    if (ch == 22) { if (Clipboard && ClipLen) TbxInsert(t, Clipboard, ClipLen); return TRUE; }     /* Ctrl+V */
    if (Key == K_BACK) { if (t->Caret != t->Anchor) TbxDelSel(t); else if (t->Caret > 0) { t->Anchor = t->Caret - 1; TbxDelSel(t); } return TRUE; }
    if (Key == K_DEL) { if (t->Caret != t->Anchor) TbxDelSel(t); else if (t->Caret < t->Len) { t->Anchor = t->Caret + 1; TbxDelSel(t); } return TRUE; }
    if (Key == K_ENTER) { TbxInsert(t, "\n", 1); return TRUE; }
    if (ch >= 32 && ch != 127 && (Key >> 8) != 0) { char s = (char)ch; TbxInsert(t, &s, 1); return TRUE; }
    if (ch >= 32 && ch != 127) { char s = (char)ch; TbxInsert(t, &s, 1); return TRUE; }
    return FALSE;
}

/* ------------------------------------------------------------------ helpers */
void FmtDate(char *Out, BOOL Long)
{
    static const char *days[] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
    static const char *months[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
    struct dosdate_t d;
    _dos_getdate(&d);
    if (Long) sprintf(Out, "%s, %s %d, %d", days[d.dayofweek], months[d.month - 1], d.day, d.year);
    else sprintf(Out, "%d/%d/%02d", d.month, d.day, d.year % 100);
}

void FmtTime(char *Out)
{
    struct dostime_t t;
    int h;
    _dos_gettime(&t);
    h = t.hour % 12;
    sprintf(Out, "%d:%02d %s", h ? h : 12, t.minute, t.hour < 12 ? "AM" : "PM");
}

const char *ColourNames[16] = { "Black", "Dark Red", "Green", "Olive", "Navy", "Purple", "Teal", "Silver",
                                "Grey", "Red", "Bright Green", "Yellow", "Blue", "Pink", "Turquoise", "White" };

/* the 16 colours as a little drop-down of swatches */
static int Picked;
static void PickPaint(WIN *w)
{
    int i;
    FillRect(w->Client.x, w->Client.y, w->Client.w, w->Client.h, Sc.Face);
    for (i = 0; i < 16; i++) {
        int x = w->Client.x + 4 + (i % 4) * 20, y = w->Client.y + 4 + (i / 4) * 20;
        Bevel1(x, y, 18, 18, TRUE);
        FillRect(x + 1, y + 1, 16, 16, (BYTE)i);
        if (i == w->Tag) FrameRect(x - 1, y - 1, 20, 20, C_BLACK);
    }
}
static void PickMouse(WIN *w, int Ev, int x, int y)
{
    int i = (x - 4) / 20 + ((y - 4) / 20) * 4;
    if (x < 4 || y < 4 || x >= 84 || y >= 84) i = -1;
    if (i != w->Tag) { w->Tag = i; InvalidateWin(w); }
    if (Ev == M_UP && i >= 0) { Picked = i; w->Result = ID_OK; WinDestroy(w); }
}
static BOOL PickKey(WIN *w, int Key) { if (Key == K_ESC) { w->Result = ID_CANCEL; WinDestroy(w); return TRUE; } return FALSE; }
static BOOL PickClose(WIN *w) { w->Result = ID_CANCEL; return TRUE; }
int PickColour(WIN *Owner, int x, int y)
{
    WIN *w = WinCreate("Colour", -1, x, y, 2 * FRAME + 88, 2 * FRAME + CAPTION + 88, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
    if (!w) return -1;
    if (w->R.x + w->R.w > ScreenW) w->R.x = ScreenW - w->R.w;
    if (w->R.y + w->R.h > ScreenH) w->R.y = ScreenH - w->R.h;
    WinLayout(w);
    w->Owner = Owner; w->Tag = -1;
    w->Paint = PickPaint; w->Mouse = PickMouse; w->Key = PickKey; w->Close = PickClose;
    Picked = -1;
    return RunModal(w) == ID_OK ? Picked : -1;
}

BOOL AskSaveChanges(WIN *Owner, const char *Program, const char *Name)
{
    char m[160];
    int r;
    sprintf(m, "Do you want to save the changes you made to %s?", Name);
    r = MessageBox(Owner, Program, m, ICO_WARN, MB_YESNOCANCEL);
    return r == ID_YES ? 2 : r == ID_NO ? 1 : 0;
}

const char *BaseName(const char *Path) { const char *s = strrchr(Path, '\\'); return s ? s + 1 : Path; }

/* plain text to LPT1, through DOS (a printer that isn't there fails, and the critical-error handler
   says Fail rather than asking) */
BOOL OfficePrint(WIN *Owner, const char *Title, const char FAR *Text, unsigned Len)
{
    FILE *f;
    unsigned i;
    char m[120];
    sprintf(m, "Print %s on the printer on LPT1?", Title);
    if (MessageBox(Owner, "Print", m, ICO_QUESTION, MB_OKCANCEL) != ID_OK) return FALSE;
    f = fopen("PRN", "wb");
    if (!f) { MessageBox(Owner, "Print", "There isn't a printer on LPT1, or it isn't ready.", ICO_WARN, MB_OK); return FALSE; }
    for (i = 0; i < Len; i++) {
        if (Text[i] == '\n') fputc('\r', f);
        if (fputc(Text[i], f) == EOF) break;
    }
    fputc('\f', f);
    fclose(f);
    if (i < Len) { MessageBox(Owner, "Print", "The printer stopped. Check that it's on and has paper.", ICO_WARN, MB_OK); return FALSE; }
    return TRUE;
}

int ODialogRun(WIN *w) { return RunModal(w); }
