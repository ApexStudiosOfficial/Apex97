/*
 * owrite.c - Apex Write, the word processor: fonts, sizes, bold, italic and underline, colours,
 * paragraphs left, centred, right or justified, bullets and numbering, a ruler, page breaks, find and
 * replace, a spelling check for the commonest slips, word count, undo. Documents are .AWD (or plain .TXT).
 */
#include "office/office.h"

#define WMAX 16000          /* characters in a document */
#define LMAX 2000           /* lines */
#define TEXTW 576           /* six inches at 96 to the inch: the line's width */
#define PAGEH 864           /* nine inches: a page's text */
#define LEFT 12             /* the white margin before the text in the window */

/* each character's attribute: face (2 bits), size (3), style (3), colour (4); and on a paragraph's
   newline, the paragraph's: alignment (2) and list (2) */
#define A_FACE(a)   ((a) & 3)
#define A_SIZE(a)   (((a) >> 2) & 7)
#define A_STYLE(a)  (((a) >> 5) & 7)
#define A_COLOUR(a) (((a) >> 8) & 15)
#define A_ALIGN(a)  (((a) >> 12) & 3)
#define A_LIST(a)   (((a) >> 14) & 3)
#define MKATTR(f, s, st, c) ((WORD)((f) | ((s) << 2) | ((st) << 5) | ((c) << 8)))
#define CHARBITS 0x0FFF
#define PARABITS 0xF000
#define DEFATTR MKATTR(FACE_SERIF, 1, 0, 0)
enum { AL_LEFT, AL_CENTRE, AL_RIGHT, AL_JUSTIFY };
enum { LI_NONE, LI_BULLET, LI_NUMBER };

enum { WM_NEW = 1, WM_OPEN, WM_CLOSE, WM_SAVE, WM_SAVEAS, WM_PRINT, WM_PROPS, WM_EXIT,
       WM_UNDO, WM_REDO, WM_CUT, WM_COPY, WM_PASTE, WM_CLEAR, WM_SELALL, WM_FIND, WM_REPLACE, WM_FINDNEXT,
       WM_RULER, WM_PAGEBREAK, WM_DATE, WM_FONT, WM_PARA, WM_BULLETS, WM_CASE, WM_SPELL, WM_COUNT, WM_TABLE,
       WM_HELP, WM_ABOUT, WM_BOLD, WM_ITALIC, WM_UNDER, WM_LEFT, WM_CENTRE, WM_RIGHT, WM_JUSTIFY, WM_NUMBERS,
       WM_BULLET, WM_COLOUR, WM_INDENT, WM_OUTDENT, WM_STYLE = 60, WM_FACE, WM_SIZE, WM_WINDOW = 80, WM_REMIND = 95 };

static MENUITEM WFile[] = { { "&New...\tCtrl+N", WM_NEW, -1 }, { "&Open...\tCtrl+O", WM_OPEN, -1 }, { "&Close", WM_CLOSE, -1 }, { "-" },
    { "&Save\tCtrl+S", WM_SAVE, -1 }, { "Save &As...", WM_SAVEAS, -1 }, { "-" }, { "&Print...\tCtrl+P", WM_PRINT, -1 }, { "-" },
    { "Propert&ies", WM_PROPS, -1 }, { "-" }, { "E&xit", WM_EXIT, -1 }, { NULL } };
static MENUITEM WEdit[] = { { "&Undo\tCtrl+Z", WM_UNDO, -1 }, { "&Repeat\tCtrl+Y", WM_REDO, -1 }, { "-" }, { "Cu&t\tCtrl+X", WM_CUT, -1 },
    { "&Copy\tCtrl+C", WM_COPY, -1 }, { "&Paste\tCtrl+V", WM_PASTE, -1 }, { "Cle&ar\tDel", WM_CLEAR, -1 }, { "Select A&ll\tCtrl+A", WM_SELALL, -1 }, { "-" },
    { "&Find...\tCtrl+F", WM_FIND, -1 }, { "R&eplace...\tCtrl+H", WM_REPLACE, -1 }, { NULL } };
static MENUITEM WView[] = { { "&Normal", 0, -1, NULL, MF_CHECK }, { "&Ruler", WM_RULER, -1, NULL, MF_CHECK }, { NULL } };
static MENUITEM WInsert[] = { { "&Break (Page)\tCtrl+Enter", WM_PAGEBREAK, -1 }, { "Date and &Time...", WM_DATE, -1 }, { NULL } };
static MENUITEM WFormat[] = { { "&Font...", WM_FONT, -1 }, { "&Paragraph...", WM_PARA, -1 }, { "Bullets and &Numbering...", WM_BULLETS, -1 },
    { "Change Cas&e...", WM_CASE, -1 }, { NULL } };
static MENUITEM WTools[] = { { "&Spelling...\tF7", WM_SPELL, -1 }, { "&Word Count...", WM_COUNT, -1 },
    { "-" }, { "Remind Me to &Finish...", WM_REMIND, -1 }, { NULL } };
static MENUITEM WTable[] = { { "&Insert Table...", WM_TABLE, -1, NULL, MF_GREY }, { NULL } };
static MENUITEM WWindow[10] = { { NULL } };
static MENUITEM WHelp[] = { { "Apex Write &Help", WM_HELP, -1 }, { "-" }, { "&About Apex Write", WM_ABOUT, -1 }, { NULL } };
static MENU WMenu[] = { { "&File", WFile }, { "&Edit", WEdit }, { "&View", WView }, { "&Insert", WInsert }, { "F&ormat", WFormat },
    { "&Tools", WTools }, { "T&able", WTable }, { "&Window", WWindow }, { "&Help", WHelp }, { NULL } };

static const TBITEM WBar1[] = { { TB_NEW, WM_NEW }, { TB_OPEN, WM_OPEN }, { TB_SAVE, WM_SAVE }, { TBSEP }, { TB_PRINT, WM_PRINT },
    { TB_SPELL, WM_SPELL }, { TBSEP }, { TB_CUT, WM_CUT }, { TB_COPY, WM_COPY }, { TB_PASTE, WM_PASTE }, { TBSEP },
    { TB_UNDO, WM_UNDO }, { TB_REDO, WM_REDO }, { TBSEP }, { TB_TABLE, WM_TABLE }, { TBSEP }, { TB_HELP, WM_HELP }, { TBEND } };
static const TBITEM WBar2[] = { { TBSLOT(100) }, { TBSLOT(128) }, { TBSLOT(44) }, { TBSEP }, { TB_BOLD, WM_BOLD }, { TB_ITALIC, WM_ITALIC },
    { TB_UNDERLINE, WM_UNDER }, { TBSEP }, { TB_ALEFT, WM_LEFT }, { TB_ACENTER, WM_CENTRE }, { TB_ARIGHT, WM_RIGHT },
    { TB_AJUST, WM_JUSTIFY }, { TBSEP }, { TB_NUMBERS, WM_NUMBERS }, { TB_BULLETS, WM_BULLET }, { TBSEP }, { TB_FONTCOLOR, WM_COLOUR }, { TBEND } };
static const char *StyleNames[] = { "Normal", "Heading 1", "Heading 2", "Heading 3", "Title" };
static const WORD StyleAttrs[] = { MKATTR(FACE_SERIF, 1, 0, 0), MKATTR(FACE_SANS, 4, ST_BOLD, 0), MKATTR(FACE_SANS, 3, ST_BOLD | ST_ITALIC, 0),
                                   MKATTR(FACE_SANS, 2, ST_BOLD, 0), MKATTR(FACE_SANS, 6, ST_BOLD, 0) };

typedef struct {
    OFRAME F;
    char FAR *Text;
    WORD FAR *Attr;
    unsigned Len, Caret, Anchor;
    WORD Typing, EndPara;
    unsigned FAR *LStart;
    long FAR *LY;
    BYTE FAR *LH, FAR *LA, FAR *LPage;
    int NLines, Pages;
    long DocH, ScrollY;
    int ScrollX;
    BOOL Dirty, Stale, Ruler;
    int Untitled;
    char Path[96];
    /* undo: one step (kept, and its opposite for Repeat) */
    int UKind; unsigned UPos, ULen; char FAR *UT; WORD FAR *UA; BOOL UMerge;
    int CaretShown;
    int Dragging;
    /* what's on the screen, so a keystroke repaints only what it changed */
    unsigned Touched;           /* the first character changed since the last look (0xFFFF none) */
    BOOL Shown;                 /* ShownY.. are good */
    long ShownY; int ShownX, ShownLo, ShownHi;
    WORD BarBits;               /* Typing as the toolbars and ruler show it */
} WDOC;
#define D(w) ((WDOC FAR *)(w)->Data)

static int UntitledN;
static WIN *Docs[8];
void WSetTitle(WIN *w);

/* ------------------------------------------------------------------ attributes */
FONT *AFont(WORD a) { return OFont(A_FACE(a), A_SIZE(a), A_STYLE(a)); }
WORD ParaAt(WDOC FAR *d, unsigned p)
{
    for (; p < d->Len; p++) if (d->Text[p] == '\n') return d->Attr[p] & PARABITS;
    return d->EndPara & PARABITS;
}
unsigned ParaStart(WDOC FAR *d, unsigned p) { while (p > 0 && d->Text[p - 1] != '\n') p--; return p; }
void SetPara(WDOC FAR *d, unsigned p, WORD Bits)
{
    if (p < d->Touched) d->Touched = p;
    for (; p < d->Len; p++) if (d->Text[p] == '\n') { d->Attr[p] = (d->Attr[p] & CHARBITS) | Bits; return; }
    d->EndPara = Bits;
}
WORD CharAttrAt(WDOC FAR *d, unsigned p)
{
    if (p > 0 && d->Text[p - 1] != '\n') return d->Attr[p - 1] & CHARBITS;
    if (p < d->Len && d->Text[p] != '\n') return d->Attr[p] & CHARBITS;
    if (p > 0) return d->Attr[p - 1] & CHARBITS;
    return d->Typing & CHARBITS;
}

/* ------------------------------------------------------------------ the lines */
int CharW(FONT *f, char c, int x)
{
    if (c == '\t') return 48 - (x % 48);
    if (c == '\n' || c == '\f') return 0;
    return f->Width[(BYTE)c];
}

void Layout(WDOC FAR *d)
{
    unsigned i = 0;
    long y = 0, pageY = 0;
    int page = 1;
    d->NLines = 0;
    for (;;) {
        unsigned s = i, brk = 0;
        WORD para = ParaAt(d, i), last = 0xFFFF;
        FONT *f = NULL;
        int indent = A_LIST(para) ? 24 : 0, x = indent, h = 0, a = 0;
        if (d->NLines >= LMAX) break;
        if (i < d->Len && d->Text[i] == '\f') {         /* a page break: a line of its own */
            i++;
            h = 14; a = 10;
        } else {
            while (i < d->Len && d->Text[i] != '\n' && d->Text[i] != '\f') {
                WORD at = d->Attr[i] & CHARBITS;
                int cw;
                if (at != last) { f = AFont(at); last = at; }
                cw = CharW(f, d->Text[i], x);
                if (x + cw > TEXTW && i > s) { if (brk > s) i = brk; break; }
                x += cw;
                if (f->Height > h) h = f->Height;
                if (f->Ascent > a) a = f->Ascent;
                if (d->Text[i] == ' ' || d->Text[i] == '\t') brk = i + 1;
                i++;
            }
            if (!h) {       /* an empty line: as high as its paragraph mark's font */
                FONT *g = AFont(i < d->Len ? d->Attr[i] & CHARBITS : d->Typing & CHARBITS);
                h = g->Height; a = g->Ascent;
            }
            if (i < d->Len && d->Text[i] == '\n') i++;
        }
        if (y - pageY + h > PAGEH || (d->NLines > 0 && d->Text[d->LStart[d->NLines - 1]] == '\f' && d->LStart[d->NLines - 1] < d->Len)) { page++; pageY = y; }
        d->LStart[d->NLines] = s; d->LY[d->NLines] = y; d->LH[d->NLines] = (BYTE)(h + 2); d->LA[d->NLines] = (BYTE)a; d->LPage[d->NLines] = (BYTE)MIN(page, 255);
        d->NLines++;
        y += h + 2;
        if (i >= d->Len) {
            /* after a final newline: one more, empty, line for the caret */
            if (d->Len && (d->Text[d->Len - 1] == '\n' || d->Text[d->Len - 1] == '\f') && s != d->Len && d->NLines < LMAX) {
                FONT *g = AFont(d->Typing & CHARBITS);
                d->LStart[d->NLines] = d->Len; d->LY[d->NLines] = y; d->LH[d->NLines] = (BYTE)(g->Height + 2); d->LA[d->NLines] = (BYTE)g->Ascent; d->LPage[d->NLines] = (BYTE)page;
                d->NLines++; y += g->Height + 2;
            }
            break;
        }
    }
    d->DocH = y; d->Pages = page;
    d->Stale = FALSE;
}

unsigned LineEnd(WDOC FAR *d, int k) { return k + 1 < d->NLines ? d->LStart[k + 1] : d->Len; }
int LineOf(WDOC FAR *d, unsigned p)
{
    int lo = 0, hi = d->NLines - 1;
    while (lo < hi) { int m = (lo + hi + 1) / 2; if (d->LStart[m] <= p) lo = m; else hi = m - 1; }
    return lo;
}

/* the line's pixels: where the text starts (alignment) and the extra each space gets (justified) */
int LineWidth(WDOC FAR *d, int k, unsigned *e, int *spaces)
{
    unsigned a = d->LStart[k], b = LineEnd(d, k), i;
    WORD last = 0xFFFF;
    FONT *f = NULL;
    int x = A_LIST(ParaAt(d, a)) ? 24 : 0, n = 0;
    while (b > a && (d->Text[b - 1] == '\n' || d->Text[b - 1] == '\f')) b--;
    while (b > a && d->Text[b - 1] == ' ' && k + 1 < d->NLines) b--;     /* (trailing spaces don't count) */
    for (i = a; i < b; i++) {
        WORD at = d->Attr[i] & CHARBITS;
        if (at != last) { f = AFont(at); last = at; }
        x += CharW(f, d->Text[i], x);
        if (d->Text[i] == ' ') n++;
    }
    *e = b; *spaces = n;
    return x;
}

void LineStartX(WDOC FAR *d, int k, int *x0, int *extra, int *rem)
{
    unsigned e;
    int sp, w = LineWidth(d, k, &e, &sp);
    WORD para = ParaAt(d, d->LStart[k]);
    unsigned b = LineEnd(d, k);
    BOOL lastOfPara = b >= d->Len || d->Text[b - 1] == '\n' || d->Text[b - 1] == '\f';
    *x0 = 0; *extra = 0; *rem = 0;
    switch (A_ALIGN(para)) {
    case AL_CENTRE: *x0 = (TEXTW - w) / 2; break;
    case AL_RIGHT: *x0 = TEXTW - w; break;
    case AL_JUSTIFY: if (!lastOfPara && sp) { *extra = (TEXTW - w) / sp; *rem = (TEXTW - w) % sp; } break;
    }
}

/* the x of position p (in the line k), from the text's left edge */
int XOf(WDOC FAR *d, int k, unsigned p)
{
    unsigned i;
    int x0, ex, rem, x, sp = 0;
    WORD last = 0xFFFF;
    FONT *f = NULL;
    LineStartX(d, k, &x0, &ex, &rem);
    x = x0 + (A_LIST(ParaAt(d, d->LStart[k])) ? 24 : 0);
    for (i = d->LStart[k]; i < p && i < d->Len; i++) {
        WORD at = d->Attr[i] & CHARBITS;
        if (at != last) { f = AFont(at); last = at; }
        x += CharW(f, d->Text[i], x - x0);
        if (d->Text[i] == ' ' && ex) { x += ex + (sp < rem); sp++; }
    }
    return x;
}

unsigned PosAt(WDOC FAR *d, int k, int x)
{
    unsigned i, e = LineEnd(d, k);
    int x0, ex, rem, cx, sp = 0;
    WORD last = 0xFFFF;
    FONT *f = NULL;
    LineStartX(d, k, &x0, &ex, &rem);
    cx = x0 + (A_LIST(ParaAt(d, d->LStart[k])) ? 24 : 0);
    for (i = d->LStart[k]; i < e; i++) {
        WORD at = d->Attr[i] & CHARBITS;
        int cw;
        if (d->Text[i] == '\n' || d->Text[i] == '\f') return i;
        if (at != last) { f = AFont(at); last = at; }
        cw = CharW(f, d->Text[i], cx - x0);
        if (d->Text[i] == ' ' && ex) cw += ex + (sp < rem);
        if (x < cx + cw / 2) return i;
        cx += cw;
        if (d->Text[i] == ' ') sp++;
    }
    /* past the end of a wrapped line: before its last character (a space), so the caret stays on it */
    if (k + 1 < d->NLines && e > d->LStart[k]) return e - 1;
    return e;
}

/* ------------------------------------------------------------------ drawing */
void Ensure(WDOC FAR *d) { if (d->Stale) Layout(d); }

int NumberOf(WDOC FAR *d, unsigned p)
{
    /* one more than the numbered paragraphs straight before it (a paragraph's settings are on the newline that ends it) */
    int n = 1;
    unsigned s = ParaStart(d, p);
    while (s > 0 && A_LIST(d->Attr[s - 1]) == LI_NUMBER) { n++; s = ParaStart(d, s - 1); }
    return n;
}

void DocPaint(WIN *w, RECT r)
{
    WDOC FAR *d = D(w);
    int k, base = r.x + LEFT - d->ScrollX;
    unsigned lo = MIN(d->Caret, d->Anchor), hi = MAX(d->Caret, d->Anchor);
    RECT text = MkRect(r.x, r.y, r.w - 16, r.h - 16), keep = Clip, cl;
    Ensure(d);
    FillRect(r.x, r.y, r.w, r.h, C_WHITE);
    if (RectAnd(&cl, &keep, &text)) {
        SetClip(cl);
        {   /* the first line in view */
            int lo2 = 0, hi2 = d->NLines - 1;
            while (lo2 < hi2) { int m = (lo2 + hi2 + 1) / 2; if (d->LY[m] <= d->ScrollY) lo2 = m; else hi2 = m - 1; }
            k = lo2;
        }
        for (; k < d->NLines; k++) {
            long ly = d->LY[k] - d->ScrollY;
            unsigned a = d->LStart[k], b = LineEnd(d, k), i;
            int x0, ex, rem, x, y, sp = 0, lh = d->LH[k];
            WORD para;
            if (ly + lh < 0) continue;
            if (ly > r.h) break;
            y = r.y + (int)ly;
            if (a < d->Len && d->Text[a] == '\f') {
                int xx;
                for (xx = 0; xx < TEXTW; xx += 4) PutPixel(base + xx, y + lh / 2, C_GREY);
                DrawText(&FontUi, base + TEXTW / 2 - 30, y + lh / 2 - 7, " Page Break ", C_GREY);
                if (lo != hi && a >= lo && a < hi) FillRect(base, y, TEXTW, lh, Sc.Highlight);
                continue;
            }
            if (k > 0 && d->LPage[k] != d->LPage[k - 1] && d->Text[d->LStart[k - 1]] != '\f') {
                int xx;    /* where the pages break by themselves: a dotted line */
                for (xx = 0; xx < TEXTW; xx += 3) PutPixel(base + xx, y - 1, C_GREY);
            }
            para = ParaAt(d, a);
            LineStartX(d, k, &x0, &ex, &rem);
            x = base + x0 + (A_LIST(para) ? 24 : 0);
            if (A_LIST(para) && a == ParaStart(d, a)) {
                FONT *f = AFont(a < d->Len && d->Text[a] != '\n' ? d->Attr[a] & CHARBITS : d->Typing & CHARBITS);
                int ty = y + d->LA[k] - f->Ascent;
                if (A_LIST(para) == LI_BULLET) {
                    int bs = MAX(3, f->Height / 4);
                    FillRect(x - 18, y + d->LA[k] - f->Ascent / 2 - bs / 2 - 1, bs, bs, C_BLACK);
                } else {
                    char num[8];
                    sprintf(num, "%d.", NumberOf(d, a));
                    DrawText(f, x - 22, ty, num, C_BLACK);
                }
            }
            i = a;
            while (i < b) {
                WORD at = d->Attr[i] & CHARBITS;
                FONT *f = AFont(at);
                unsigned j = i;
                int rx = x, rw = 0;
                char c = d->Text[i];
                BOOL sel = i >= lo && i < hi;
                if (c == '\n' || c == '\f') {
                    if (sel) FillRect(x, y, 6, lh, Sc.Highlight);
                    i++; continue;
                }
                /* a run: the same attribute, the same selectedness, no tabs or (justified) spaces in it */
                while (j < b && (d->Attr[j] & CHARBITS) == at && d->Text[j] != '\n' && d->Text[j] != '\f' && d->Text[j] != '\t' &&
                       (j >= lo && j < hi) == sel && !(ex && d->Text[j] == ' ' && j > i)) {
                    rw += f->Width[(BYTE)d->Text[j]];
                    j++;
                    if (ex && d->Text[j - 1] == ' ') break;
                }
                if (j == i) {       /* a tab */
                    rw = CharW(f, c, x - base - x0);
                    j = i + 1;
                }
                if (ex && d->Text[j - 1] == ' ') { rw += ex + (sp < rem); sp++; }
                if (sel) FillRect(rx, y, rw, lh, Sc.Highlight);
                if (c != '\t') {
                    static char run[160];
                    unsigned n = MIN(j - i, 159), m;
                    for (m = 0; m < n; m++) run[m] = d->Text[i + m];
                    DrawTextN(f, rx, y + d->LA[k] - f->Ascent, run, (int)n, sel ? Sc.HighlightText : A_COLOUR(at) == C_WHITE && !sel ? C_GREY : (BYTE)A_COLOUR(at));
                    if (A_STYLE(at) & ST_UNDER) HLine(rx, y + d->LA[k] + 1 + (f->Height > 20), rw - (d->Text[j - 1] == ' ' && (j == b || d->Text[j] == '\n') ? f->Width[' '] : 0), sel ? Sc.HighlightText : (BYTE)A_COLOUR(at));
                }
                x += rw; i = j;
            }
            /* the caret */
            if (lo == hi && d->CaretShown && d->Caret >= a && (d->Caret < b || (k == d->NLines - 1) || (d->Caret == b && b == d->Len)) && w == Active) {
                if (!(d->Caret == b && k + 1 < d->NLines && b != d->Len)) {
                    int cx = base + XOf(d, k, d->Caret);
                    VLine(cx, y + 1, lh - 2, C_BLACK);
                }
            }
        }
        /* the end of the document: Word's short bar */
        {
            long ey = d->DocH - d->ScrollY;
            if (ey >= 0 && ey < r.h) HLine(base, r.y + (int)ey + 2, 10, C_BLACK);
        }
    }
    Clip = keep;
    /* the scroll bars, and the corner */
    DrawScrollbar(MkRect(r.x + r.w - 16, r.y, 16, r.h - 16), TRUE, d->ScrollY, d->DocH + r.h / 2, r.h - 16);
    DrawScrollbar(MkRect(r.x, r.y + r.h - 16, r.w - 16, 16), FALSE, d->ScrollX, TEXTW + 2 * LEFT, r.w - 16);
    FillRect(r.x + r.w - 16, r.y + r.h - 16, 16, 16, Sc.Face);
}

/* the ruler: white over the text's width, a tick an eighth of an inch, the numbers at the inches */
void RulerPaint(WIN *w, RECT r)
{
    WDOC FAR *d = D(w);
    int base = r.x + LEFT - d->ScrollX, i;
    FillRect(r.x, r.y, r.w, r.h, Sc.Face);
    FillRect(base - LEFT + 2, r.y + 3, LEFT - 2, r.h - 7, C_GREY);
    FillRect(base, r.y + 3, TEXTW, r.h - 7, C_WHITE);
    FillRect(base + TEXTW, r.y + 3, 96, r.h - 7, C_GREY);
    Bevel1(r.x + 1, r.y + 2, r.w - 2, r.h - 5, TRUE);
    for (i = 1; i < 6 * 8 + 8; i++) {
        int x = base + i * 12;
        if (i % 8 == 0) {
            char n[4];
            sprintf(n, "%d", i / 8);
            DrawText(&FontUi, x - TextWidth(&FontUi, n) / 2, r.y + 4, n, C_BLACK);
        } else VLine(x, r.y + (i % 4 == 0 ? 8 : 10), i % 4 == 0 ? 5 : 2, C_BLACK);
    }
    /* the indents: a triangle at each side */
    {
        int k, li = base + (A_LIST(ParaAt(d, d->Caret)) ? 24 : 0);
        for (k = 0; k < 5; k++) { HLine(li - k, r.y + 12 + k, 2 * k + 1, Sc.Face); HLine(base + TEXTW - k, r.y + 12 + k, 2 * k + 1, Sc.Face); }
        HLine(li - 4, r.y + 16, 9, C_BLACK); HLine(base + TEXTW - 4, r.y + 16, 9, C_BLACK);
    }
}

void StatusPaint(WIN *w, RECT r)
{
    WDOC FAR *d = D(w);
    char s[60];
    int k, col;
    Ensure(d);
    k = LineOf(d, d->Caret);
    col = (int)(d->Caret - ParaStart(d, d->Caret)) + 1;
    Bevel1(r.x + 2, r.y + 2, 150, r.h - 3, TRUE);
    sprintf(s, "Page %d     %d/%d", d->LPage[k], d->LPage[k], d->Pages);
    DrawText(&FontUi, r.x + 6, r.y + 4, s, Sc.Text);
    Bevel1(r.x + 154, r.y + 2, 160, r.h - 3, TRUE);
    sprintf(s, "At %d.%d\"   Ln %d   Col %d", (int)((d->LY[k] % PAGEH) / 96 + 1), (int)((d->LY[k] % PAGEH) % 96 * 10 / 96), k + 1, col);
    DrawText(&FontUi, r.x + 158, r.y + 4, s, Sc.Text);
    Bevel1(r.x + 318, r.y + 2, r.w - 320, r.h - 3, TRUE);
    if (d->Dirty) DrawText(&FontUi, r.x + 322, r.y + 4, "Modified", Sc.Shadow);
}

/* ------------------------------------------------------------------ keeping the caret in view, the toolbar's state */
void SyncBars(WIN *w)
{
    WDOC FAR *d = D(w);
    WORD a = d->Typing;
    CTRL *c;
    int st = 0, k;
    for (k = 1; k < 5; k++) if ((a & CHARBITS) == StyleAttrs[k]) st = k;
    if ((c = FindCtrl(w, WM_STYLE)) && c->Value != st) { c->Value = st; CtrlInvalidate(w, c); }
    if ((c = FindCtrl(w, WM_FACE)) && c->Value != A_FACE(a)) { c->Value = A_FACE(a); CtrlInvalidate(w, c); }
    if ((c = FindCtrl(w, WM_SIZE)) && c->Value != A_SIZE(a)) { c->Value = A_SIZE(a); CtrlInvalidate(w, c); }
    if (a != d->BarBits) { d->BarBits = a; OfInvalidateBars(w); Invalidate(OfExtra(w)); }     /* (the buttons held down, the ruler) */
}

/* the document's lines a to b (or a to the bottom), where they are on the screen */
void DocLines(WIN *w, int a, int b, BOOL ToEnd)
{
    WDOC FAR *d = D(w);
    RECT r = OfDoc(w);
    long y0, y1;
    if (d->NLines <= 0) { OfInvalidateDoc(w); return; }
    if (a < 0) a = 0;
    if (a >= d->NLines) a = d->NLines - 1;
    if (b < a) b = a;
    if (b >= d->NLines) b = d->NLines - 1;
    y0 = d->LY[a] - d->ScrollY - 2;
    y1 = ToEnd ? r.h : d->LY[b] + d->LH[b] - d->ScrollY + 2;
    if (y0 < 0) y0 = 0;
    if (y1 > r.h - 16) y1 = r.h - 16;
    if (y1 > y0) Invalidate(MkRect(r.x, r.y + (int)y0, r.w - 16, (int)(y1 - y0)));
    if (ToEnd) Invalidate(MkRect(r.x + r.w - 16, r.y, 16, r.h - 16));      /* (the scroll bar: the length may have changed) */
}

/* the text changed: from the paragraph where it did, down (the lines above it are as they were) */
void Changed(WIN *w)
{
    WDOC FAR *d = D(w);
    unsigned from = MIN(d->Touched, MIN(d->Caret, d->Anchor));
    if (!d->Dirty) { d->Dirty = TRUE; WSetTitle(w); }
    d->Stale = TRUE;
    d->Touched = 0xFFFF;
    if (from > d->Len) from = d->Len;
    if (!d->Shown) { OfInvalidateDoc(w); return; }
    Ensure(d);
    DocLines(w, LineOf(d, ParaStart(d, from)) - 1, 0, TRUE);
}

void ShowCaret(WIN *w)
{
    WDOC FAR *d = D(w);
    RECT r = OfDoc(w);
    int k, x, vh = r.h - 16, vw = r.w - 16 - LEFT;
    Ensure(d);
    k = LineOf(d, d->Caret);
    if (d->LY[k] < d->ScrollY) d->ScrollY = d->LY[k];
    if (d->LY[k] + d->LH[k] > d->ScrollY + vh) d->ScrollY = d->LY[k] + d->LH[k] - vh;
    if (d->ScrollY < 0) d->ScrollY = 0;
    x = XOf(d, k, d->Caret);
    if (x < d->ScrollX) d->ScrollX = MAX(0, x - 40);
    if (x > d->ScrollX + vw - 4) d->ScrollX = x - vw + 40;
    d->Typing = (d->Typing & PARABITS) | CharAttrAt(d, d->Caret);
    d->CaretShown = 1;
    {   /* the caret's and the selection's lines, now and before; everything if it scrolled */
        int kl = LineOf(d, MIN(d->Caret, d->Anchor)), kh = LineOf(d, MAX(d->Caret, d->Anchor));
        if (!d->Shown || d->ShownY != d->ScrollY || d->ShownX != d->ScrollX) { OfInvalidateDoc(w); Invalidate(OfExtra(w)); }
        else DocLines(w, MIN(kl, d->ShownLo), MAX(kh, d->ShownHi), FALSE);
        d->Shown = TRUE; d->ShownY = d->ScrollY; d->ShownX = d->ScrollX; d->ShownLo = kl; d->ShownHi = kh;
    }
    Invalidate(MkRect(w->Client.x, w->Client.y + w->Client.h - STATUSH, w->Client.w, STATUSH));
    SyncBars(w);
}

/* ------------------------------------------------------------------ editing (and its undo) */
enum { U_NONE, U_INSERT, U_DELETE, U_FORMAT };
void UndoFree(WDOC FAR *d) { if (d->UT) _ffree(d->UT); if (d->UA) _ffree(d->UA); d->UT = NULL; d->UA = NULL; d->UKind = U_NONE; d->UMerge = FALSE; }

void UndoSave(WDOC FAR *d, int Kind, unsigned Pos, unsigned Len)
{
    UndoFree(d);
    d->UKind = Kind; d->UPos = Pos; d->ULen = Len;
    if (Kind != U_INSERT && Len) {
        d->UT = (char FAR *)OAlloc(Len); d->UA = (WORD FAR *)OAlloc(Len * 2);
        if (!d->UT || !d->UA) { UndoFree(d); return; }
        _fmemcpy(d->UT, d->Text + Pos, Len); _fmemcpy(d->UA, d->Attr + Pos, Len * 2);
    }
}

void DelRange(WDOC FAR *d, unsigned lo, unsigned hi)
{
    if (hi <= lo) return;
    if (lo < d->Touched) d->Touched = lo;
    /* (a paragraph mark deleted: the paragraph after it takes its alignment from the one it joins) */
    _fmemmove(d->Text + lo, d->Text + hi, d->Len - hi);
    _fmemmove(d->Attr + lo, d->Attr + hi, (d->Len - hi) * 2);
    d->Len -= hi - lo;
    d->Text[d->Len] = 0;
}

BOOL InsRaw(WDOC FAR *d, unsigned At, const char FAR *s, const WORD FAR *a, unsigned n, WORD Attr)
{
    unsigned i;
    if (d->Len + n > WMAX) return FALSE;
    if (At < d->Touched) d->Touched = At;
    _fmemmove(d->Text + At + n, d->Text + At, d->Len - At);
    _fmemmove(d->Attr + At + n, d->Attr + At, (d->Len - At) * 2);
    for (i = 0; i < n; i++) { d->Text[At + i] = s[i]; d->Attr[At + i] = a ? a[i] : Attr; }
    d->Len += n;
    d->Text[d->Len] = 0;
    return TRUE;
}

void DelSel(WIN *w)
{
    WDOC FAR *d = D(w);
    unsigned lo = MIN(d->Caret, d->Anchor), hi = MAX(d->Caret, d->Anchor);
    if (hi == lo) return;
    UndoSave(d, U_DELETE, lo, hi - lo);
    DelRange(d, lo, hi);
    d->Caret = d->Anchor = lo;
}

void Insert(WIN *w, const char FAR *s, unsigned n)
{
    WDOC FAR *d = D(w);
    unsigned i;
    WORD at = d->Typing & CHARBITS;
    if (d->Caret != d->Anchor) DelSel(w);
    if (d->Len + n > WMAX) { MessageBox(w, "Apex Write", "This document is as long as Apex Write can hold (16,000 characters).", ICO_WARN, MB_OK); return; }
    /* typing straight on: one step to undo */
    if (d->UKind == U_INSERT && d->UMerge && d->UPos + d->ULen == d->Caret) d->ULen += n;
    else { UndoSave(d, U_INSERT, d->Caret, n); d->UMerge = TRUE; }
    InsRaw(d, d->Caret, s, NULL, n, at);
    for (i = 0; i < n; i++) if (s[i] == '\n') {
        /* a new paragraph: its mark takes the paragraph's settings, the one before keeps them too */
        d->Attr[d->Caret + i] = at | ParaAt(d, d->Caret + i + 1);
    }
    d->Caret += n; d->Anchor = d->Caret;
    Changed(w);
    ShowCaret(w);
}

void Undo(WIN *w)
{
    WDOC FAR *d = D(w);
    switch (d->UKind) {
    case U_INSERT: {
        unsigned p = d->UPos, n = d->ULen;
        UndoSave(d, U_DELETE, p, n);        /* (Repeat puts it back) */
        DelRange(d, p, p + n);
        d->Caret = d->Anchor = p;
        break; }
    case U_DELETE: {
        char FAR *t = d->UT; WORD FAR *a = d->UA;
        unsigned p = d->UPos, n = d->ULen;
        d->UT = NULL; d->UA = NULL;
        if (t && a) InsRaw(d, p, t, a, n, 0);
        UndoFree(d);
        d->UKind = U_INSERT; d->UPos = p; d->ULen = n;
        if (t) _ffree(t);
        if (a) _ffree(a);
        d->Anchor = p; d->Caret = p + n;
        break; }
    case U_FORMAT: {
        unsigned p = d->UPos, n = d->ULen, i;
        WORD FAR *a = d->UA;
        if (a) for (i = 0; i < n; i++) { WORD t = d->Attr[p + i]; d->Attr[p + i] = a[i]; a[i] = t; }
        d->Anchor = p; d->Caret = p + n;
        break; }
    default: MessageBox(w, "Apex Write", "There's nothing to undo.", ICO_INFO, MB_OK); return;
    }
    d->UMerge = FALSE;
    Changed(w); ShowCaret(w);
}

/* the character attributes of the selection (or, with none, what's typed next) changed */
void FormatSel(WIN *w, WORD Mask, WORD Val)
{
    WDOC FAR *d = D(w);
    unsigned lo = MIN(d->Caret, d->Anchor), hi = MAX(d->Caret, d->Anchor), i;
    if (lo == hi) { d->Typing = (d->Typing & ~Mask) | (Val & Mask); SyncBars(w); return; }
    UndoSave(d, U_FORMAT, lo, hi - lo);
    for (i = lo; i < hi; i++) d->Attr[i] = (d->Attr[i] & ~Mask) | (Val & Mask);
    d->Typing = (d->Typing & ~Mask) | (Val & Mask);
    Changed(w);
    SyncBars(w);
}

/* the paragraphs the selection touches */
void FormatParas(WIN *w, WORD Mask, WORD Val)
{
    WDOC FAR *d = D(w);
    unsigned lo = MIN(d->Caret, d->Anchor), hi = MAX(d->Caret, d->Anchor), p = ParaStart(d, lo);
    for (;;) {
        SetPara(d, p, (ParaAt(d, p) & ~Mask) | (Val & Mask));
        while (p < d->Len && d->Text[p] != '\n') p++;
        if (p >= d->Len || p + 1 > hi || (p >= hi && hi > lo)) break;
        p++;
        if (p >= hi && hi != lo) break;
        if (hi == lo) break;
    }
    Changed(w);
    ShowCaret(w);
}

BOOL Toggle(WDOC FAR *d, int St) { return (A_STYLE(d->Typing) & St) != 0; }

/* ------------------------------------------------------------------ files */
void WSetTitle(WIN *w)
{
    WDOC FAR *d = D(w);
    char t[64], p[96];
    _fstrcpy(p, d->Path);
    if (p[0]) sprintf(t, "Apex Write - %s", BaseName(p));
    else sprintf(t, "Apex Write - Document%d", d->Untitled);
    WinSetTitle(w, t);
    {   /* the Window menu: the open documents */
        int i, n = 0;
        static char names[8][40];
        for (i = 0; i < 8; i++) if (Docs[i]) {
            WDOC FAR *e = D(Docs[i]);
            char q[96];
            _fstrcpy(q, e->Path);
            sprintf(names[n], "&%d %s", n + 1, q[0] ? BaseName(q) : "Document");
            if (!q[0]) sprintf(names[n] + strlen(names[n]), "%d", e->Untitled);
            WWindow[n].Text = names[n]; WWindow[n].Id = WM_WINDOW + i; WWindow[n].Icon = -1; WWindow[n].Sub = NULL;
            WWindow[n].Flags = Docs[i] == w ? MF_CHECK : 0;
            n++;
        }
        WWindow[n].Text = NULL;
    }
}

BOOL Save(WIN *w, BOOL As)
{
    WDOC FAR *d = D(w);
    char p[96];
    FILE *f;
    BOOL txt;
    _fstrcpy(p, d->Path);
    if (As || !p[0]) {
        if (!p[0]) sprintf(p, "%s\\Document%d.AWD", MyDocs, d->Untitled);
        if (!FileDialog(w, TRUE, "Save As", "*.AWD", p)) return FALSE;
        if (!strchr(BaseName(p), '.')) strcat(p, ".AWD");
    }
    txt = strlen(p) > 4 && !stricmp(p + strlen(p) - 4, ".TXT");
    if (!(f = fopen(p, "wb"))) { MessageBox(w, "Apex Write", "Apex Write can't save the document there.\n\nThe disk may be full or write-protected.", ICO_ERROR, MB_OK); return FALSE; }
    CursorSet(CUR_WAIT);
    if (txt) {
        unsigned i;
        for (i = 0; i < d->Len; i++) { if (d->Text[i] == '\n') fputc('\r', f); fputc(d->Text[i], f); }
    } else {
        DWORD n = d->Len;
        unsigned i;
        fwrite("AWD1", 1, 4, f); fwrite(&n, 4, 1, f); fwrite((void *)&d->EndPara, 2, 1, f);
        for (i = 0; i < d->Len; i++) fputc(d->Text[i], f);
        for (i = 0; i < d->Len; i++) { WORD a = d->Attr[i]; fwrite(&a, 2, 1, f); }
    }
    CursorSet(CUR_ARROW);
    if (ferror(f)) { fclose(f); MessageBox(w, "Apex Write", "The disk is full: the document wasn't saved.", ICO_ERROR, MB_OK); return FALSE; }
    fclose(f);
    _fstrcpy(d->Path, p);
    d->Dirty = FALSE;
    WSetTitle(w);
    Invalidate(MkRect(w->Client.x, w->Client.y + w->Client.h - STATUSH, w->Client.w, STATUSH));
    return TRUE;
}

BOOL Load(WIN *w, const char *Path)
{
    WDOC FAR *d = D(w);
    FILE *f = fopen(Path, "rb");
    char sig[4];
    if (!f) { MessageBox(w, "Apex Write", "Apex Write can't open that file.", ICO_ERROR, MB_OK); return FALSE; }
    CursorSet(CUR_WAIT);
    d->Len = 0;
    if (fread(sig, 1, 4, f) == 4 && !memcmp(sig, "AWD1", 4)) {
        DWORD n;
        unsigned i;
        fread(&n, 4, 1, f); fread((void *)&d->EndPara, 2, 1, f);
        if (n > WMAX) n = WMAX;
        for (i = 0; i < (unsigned)n; i++) { int c = fgetc(f); d->Text[i] = (char)(c < 0 ? ' ' : c); }
        for (i = 0; i < (unsigned)n; i++) { WORD a = DEFATTR; fread(&a, 2, 1, f); d->Attr[i] = a; }
        d->Len = (unsigned)n;
    } else {
        int c;
        fseek(f, 0, SEEK_SET);
        while ((c = fgetc(f)) != EOF && d->Len < WMAX) {
            if (c == '\r' || c == 0x1A) continue;
            d->Text[d->Len] = (char)c; d->Attr[d->Len] = MKATTR(FACE_MONO, 1, 0, 0); d->Len++;
        }
        d->EndPara = 0;
    }
    fclose(f);
    d->Text[d->Len] = 0;
    d->Caret = d->Anchor = 0; d->ScrollY = 0; d->ScrollX = 0;
    strcpy(d->Path, Path);
    d->Dirty = FALSE; d->Stale = TRUE;
    UndoFree(d);
    CursorSet(CUR_ARROW);
    WSetTitle(w);
    ShowCaret(w);
    InvalidateWin(w);
    return TRUE;
}

/* ------------------------------------------------------------------ dialogs */
static int FontFace, FontSize, FontStyle, FontColour;
void FontPreview(WIN *w)
{
    RECT c = w->Client;
    FillRect(c.x, c.y, c.w, c.h, Sc.Face);
    FillRect(c.x + 12, c.y + 196, c.w - 24, 50, C_WHITE);
    Bevel1(c.x + 12, c.y + 196, c.w - 24, 50, TRUE);
    {
        RECT keep = Clip, r = MkRect(c.x + 14, c.y + 198, c.w - 28, 46), cl;
        if (RectAnd(&cl, &keep, &r)) {
            FONT *f = OFont(FontFace, FontSize, FontStyle);
            SetClip(cl);
            ODrawText(FontFace, FontSize, FontStyle, c.x + c.w / 2 - OTextWidth(FontFace, FontSize, FontStyle, FaceNames[FontFace], 40) / 2,
                      c.y + 221 - f->Height / 2, FaceNames[FontFace], 40, (BYTE)FontColour);
            Clip = keep;
        }
    }
    DrawText(&FontUi, c.x + 12, c.y + 180, "Preview", Sc.Text);
}
void FontCmd(WIN *w, int Id)
{
    CTRL *c;
    if ((c = FindCtrl(w, 10)) && c->Value >= 0) FontFace = c->Value;
    if ((c = FindCtrl(w, 11)) && c->Value >= 0) FontStyle = (FontStyle & ST_UNDER) | c->Value;
    if ((c = FindCtrl(w, 12)) && c->Value >= 0) FontSize = c->Value;
    if ((c = FindCtrl(w, 13))) FontStyle = (FontStyle & ~ST_UNDER) | (c->Value ? ST_UNDER : 0);
    if ((c = FindCtrl(w, 14)) && c->Value >= 0) FontColour = c->Value;
    if (Id == ID_OK || Id == ID_CANCEL) { w->Result = Id; WinDestroy(w); return; }
    InvalidateClient(w, 12, 196, w->Client.w - 24, 50);
}
BOOL FontDialog(WIN *Owner)
{
    static const char *styles[] = { "Regular", "Bold", "Italic", "Bold Italic" };
    WIN *w = WinCreate("Font", -1, 0, 0, 2 * FRAME + 400, 2 * FRAME + CAPTION + 260, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
    CTRL *c;
    if (!w) return FALSE;
    WinCenter(w);
    w->Owner = Owner; w->Paint = FontPreview; w->Command = FontCmd;
    AddCtrl(w, CT_LABEL, 0, 12, 10, 120, 16, "&Font:");
    c = AddCtrl(w, CT_LIST, 10, 12, 28, 140, 90, ""); c->Items = FaceNames; c->Count = NFACES; c->Value = FontFace;
    AddCtrl(w, CT_LABEL, 0, 160, 10, 90, 16, "F&ont style:");
    c = AddCtrl(w, CT_LIST, 11, 160, 28, 100, 90, ""); c->Items = styles; c->Count = 4; c->Value = FontStyle & 3;
    AddCtrl(w, CT_LABEL, 0, 268, 10, 40, 16, "&Size:");
    c = AddCtrl(w, CT_LIST, 12, 268, 28, 44, 90, ""); c->Items = PtNames; c->Count = NPT; c->Value = FontSize;
    c = AddCtrl(w, CT_CHECK, 13, 12, 128, 120, 18, "&Underline"); c->Value = (FontStyle & ST_UNDER) != 0;
    AddCtrl(w, CT_LABEL, 0, 160, 128, 50, 16, "&Colour:");
    c = AddCtrl(w, CT_COMBO, 14, 210, 124, 102, 22, ""); c->Items = ColourNames; c->Count = 16; c->Value = FontColour;
    AddCtrl(w, CT_BUTTON, ID_OK, 322, 28, 66, 23, "OK")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, ID_CANCEL, 322, 56, 66, 23, "Cancel");
    WinShow(w);
    return RunModal(w) == ID_OK;
}


/* the radios: kept as they change, since the window is gone by the time RunModal returns */
static int RadioPick;
void RadioCmd(WIN *w, int Id)
{
    if (Id >= 20 && Id < 40) RadioPick = Id - 20;
    if (Id == ID_OK || Id == ID_CANCEL) { int i; for (i = 0; i < w->NCtrl; i++) if (w->Ctrl[i].Type == CT_RADIO && w->Ctrl[i].Value) RadioPick = w->Ctrl[i].Id - 20; w->Result = Id; WinDestroy(w); }
}
int Choose(WIN *Owner, const char *Title, const char *Prompt, const char **Items, int Count, int Value)
{
    WIN *w = WinCreate(Title, -1, 0, 0, 2 * FRAME + 320, 2 * FRAME + CAPTION + 50 + Count * 18 + 8, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
    CTRL *c;
    int i;
    if (!w) return -1;
    WinCenter(w);
    w->Owner = Owner; w->Command = RadioCmd;
    AddCtrl(w, CT_LABEL, 0, 12, 10, 200, 16, Prompt);
    for (i = 0; i < Count; i++) { c = AddCtrl(w, CT_RADIO, 20 + i, 16, 30 + i * 18, 200, 18, Items[i]); c->Value = i == Value; }
    AddCtrl(w, CT_BUTTON, ID_OK, 236, 28, 70, 23, "OK")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, ID_CANCEL, 236, 56, 70, 23, "Cancel");
    RadioPick = Value;
    WinShow(w);
    return RunModal(w) == ID_OK ? RadioPick : -1;
}

/* ------------------------------------------------------------------ find, replace, spelling */
static char FindText[64], ReplText[64];
BOOL FindNext(WIN *w, BOOL Quiet)
{
    WDOC FAR *d = D(w);
    unsigned n = (unsigned)strlen(FindText), i, j, from = MAX(d->Caret, d->Anchor);
    if (!n) return FALSE;
    for (i = from; i + n <= d->Len; i++) {
        for (j = 0; j < n && tolower((BYTE)d->Text[i + j]) == tolower((BYTE)FindText[j]); j++) ;
        if (j == n) { d->Anchor = i; d->Caret = i + n; ShowCaret(w); return TRUE; }
    }
    if (!Quiet) MessageBox(w, "Apex Write", "Apex Write has finished searching the document.", ICO_INFO, MB_OK);
    return FALSE;
}

void ReplaceAll(WIN *w)
{
    WDOC FAR *d = D(w);
    int count = 0;
    char m[80];
    unsigned rn = (unsigned)strlen(ReplText);
    d->Caret = d->Anchor = 0;
    while (FindNext(w, TRUE)) {
        WORD at = d->Attr[MIN(d->Caret, d->Anchor)] & CHARBITS;
        DelRange(d, MIN(d->Caret, d->Anchor), MAX(d->Caret, d->Anchor));
        d->Caret = MIN(d->Caret, d->Anchor);
        if (!InsRaw(d, d->Caret, ReplText, NULL, rn, at)) break;
        d->Caret += rn; d->Anchor = d->Caret;
        count++;
    }
    UndoFree(d);
    Changed(w); ShowCaret(w);
    sprintf(m, "Apex Write has finished searching the document and made %d replacement%s.", count, count == 1 ? "" : "s");
    MessageBox(w, "Replace", m, ICO_INFO, MB_OK);
}

void ReplCmd(WIN *w, int Id)
{
    CTRL *a = FindCtrl(w, 10), *b = FindCtrl(w, 11);
    if (a) strncpy(FindText, a->Buf, 63);
    if (b) strncpy(ReplText, b->Buf, 63);
    if (Id == 20 || Id == 21 || Id == ID_CANCEL) { w->Result = Id; WinDestroy(w); }
}
void ReplaceDialog(WIN *Owner)
{
    WIN *w = WinCreate("Replace", -1, 0, 0, 2 * FRAME + 380, 2 * FRAME + CAPTION + 96, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
    int r;
    if (!w) return;
    WinCenter(w);
    w->Owner = Owner; w->Command = ReplCmd;
    AddCtrl(w, CT_LABEL, 0, 12, 14, 70, 16, "Fi&nd what:");
    AddCtrl(w, CT_EDIT, 10, 92, 10, 180, 22, FindText);
    AddCtrl(w, CT_LABEL, 0, 12, 46, 80, 16, "Re&place with:");
    AddCtrl(w, CT_EDIT, 11, 92, 42, 180, 22, ReplText);
    AddCtrl(w, CT_BUTTON, 20, 284, 10, 84, 23, "&Find Next")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, 21, 284, 38, 84, 23, "Replace &All");
    AddCtrl(w, CT_BUTTON, ID_CANCEL, 284, 66, 84, 23, "Cancel");
    WinShow(w);
    r = RunModal(w);
    if (r == 20) FindNext(Owner, FALSE);
    if (r == 21) ReplaceAll(Owner);
}

/* the commonest slips: Apex Write's dictionary is the words it knows are wrong */
static const char *const Slips[][2] = {
    { "teh", "the" }, { "adn", "and" }, { "recieve", "receive" }, { "seperate", "separate" }, { "occured", "occurred" },
    { "untill", "until" }, { "wich", "which" }, { "becuase", "because" }, { "definately", "definitely" }, { "accomodate", "accommodate" },
    { "beleive", "believe" }, { "freind", "friend" }, { "goverment", "government" }, { "tommorow", "tomorrow" }, { "wierd", "weird" },
    { "alot", "a lot" }, { "thier", "their" }, { "occurence", "occurrence" }, { "begining", "beginning" }, { "calender", "calendar" },
    { "embarass", "embarrass" }, { "existance", "existence" }, { "independant", "independent" }, { "neccessary", "necessary" },
    { "publically", "publicly" }, { "recomend", "recommend" }, { "succesful", "successful" }, { "truely", "truly" }, { "wether", "whether" },
    { "youre", "you're" }, { "dont", "don't" }, { "cant", "can't" }, { "wont", "won't" }, { "doesnt", "doesn't" }, { "isnt", "isn't" },
    { "comming", "coming" }, { "writting", "writing" }, { "arguement", "argument" }, { "enviroment", "environment" }, { "familar", "familiar" } };

void Spelling(WIN *w)
{
    WDOC FAR *d = D(w);
    unsigned i = 0;
    int found = 0, k;
    while (i < d->Len) {
        unsigned s, e, n;
        char word[24];
        while (i < d->Len && !isalpha((BYTE)d->Text[i])) i++;
        s = i;
        while (i < d->Len && (isalpha((BYTE)d->Text[i]) || d->Text[i] == '\'')) i++;
        e = i; n = e - s;
        if (!n || n > 20) continue;
        for (k = 0; k < (int)n; k++) word[k] = (char)tolower((BYTE)d->Text[s + k]);
        word[n] = 0;
        for (k = 0; k < (int)(sizeof(Slips) / sizeof(Slips[0])); k++) {
            if (!strcmp(word, Slips[k][0])) {
                char m[160];
                int r;
                d->Anchor = s; d->Caret = e; ShowCaret(w); Flush();
                sprintf(m, "Not in Dictionary: %s\n\nChange it to \"%s\"?\n\n(Yes: Change.  No: Ignore.  Cancel: stop checking.)", word, Slips[k][1]);
                r = MessageBox(w, "Spelling", m, ICO_QUESTION, MB_YESNOCANCEL);
                found++;
                if (r == ID_CANCEL) return;
                if (r == ID_YES) {
                    WORD at = d->Attr[s] & CHARBITS;
                    char rep[24];
                    unsigned rn = (unsigned)strlen(Slips[k][1]);
                    strcpy(rep, Slips[k][1]);
                    if (isupper((BYTE)d->Text[s])) rep[0] = (char)toupper((BYTE)rep[0]);
                    DelRange(d, s, e);
                    InsRaw(d, s, rep, NULL, rn, at);
                    i = s + rn;
                    Changed(w);
                }
                break;
            }
        }
        /* doubled words ("the the") */
        if (i < d->Len && d->Text[i] == ' ') {
            unsigned t = i + 1, m2 = 0;
            while (t + m2 < d->Len && m2 < n && tolower((BYTE)d->Text[t + m2]) == word[m2]) m2++;
            if (m2 == n && (t + n >= d->Len || !isalpha((BYTE)d->Text[t + n]))) {
                char m[120];
                d->Anchor = s; d->Caret = t + n; ShowCaret(w); Flush();
                sprintf(m, "Repeated Word: %s\n\nDelete the second one?", word);
                found++;
                switch (MessageBox(w, "Spelling", m, ICO_QUESTION, MB_YESNOCANCEL)) {
                case ID_CANCEL: return;
                case ID_YES: DelRange(d, i, t + n); Changed(w); break;
                }
            }
        }
    }
    UndoFree(d);
    MessageBox(w, "Spelling", found ? "The spelling check is complete." : "The spelling check is complete. Apex Write found nothing to change.", ICO_INFO, MB_OK);
}

void WordCount(WIN *w)
{
    WDOC FAR *d = D(w);
    unsigned i, words = 0, chars = 0, paras = 0;
    BOOL in = FALSE;
    char m[200];
    Ensure(d);
    for (i = 0; i < d->Len; i++) {
        char c = d->Text[i];
        BOOL sp = c == ' ' || c == '\n' || c == '\t' || c == '\f';
        if (!sp && !in) words++;
        in = !sp;
        if (c != '\n' && c != '\f') chars++;
        if (c == '\n') paras++;
    }
    if (d->Len && d->Text[d->Len - 1] != '\n') paras++;
    sprintf(m, "Statistics:\n\nPages\t\t%d\nWords\t\t%u\nCharacters\t%u\nParagraphs\t%u\nLines\t\t%d", d->Pages, words, chars, paras, d->NLines);
    MessageBox(w, "Word Count", m, ICO_INFO, MB_OK);
}

/* ------------------------------------------------------------------ commands */
BOOL WClose(WIN *w);
void WCommand0(WIN *w, int Id);
/* (the Extensions' commands first) */
void WCommand(WIN *w, int Id)
{
    if (Id == WM_REMIND) { char p[96]; _fstrcpy(p, D(w)->Path); CalRemindDoc(w, p); return; }
    WCommand0(w, Id);
}

void WCommand0(WIN *w, int Id)
{
    WDOC FAR *d = D(w);
    unsigned lo = MIN(d->Caret, d->Anchor), hi = MAX(d->Caret, d->Anchor);
    switch (Id) {
    case WM_NEW: OpenWrite(NULL); break;
    case WM_OPEN: {
        static char p[96] = "";
        if (!p[0]) sprintf(p, "%s\\*.AWD", MyDocs);
        if (FileDialog(w, FALSE, "Open", "*.AWD", p)) {
            if (!d->Dirty && !d->Len && !d->Path[0]) Load(w, p); else OpenWrite(p);
        }
        break; }
    case WM_CLOSE: case WM_EXIT: WinClose(w); break;
    case WM_SAVE: Save(w, FALSE); break;
    case WM_SAVEAS: Save(w, TRUE); break;
    case WM_PRINT: { char t[96]; _fstrcpy(t, d->Path); OfficePrint(w, t[0] ? BaseName(t) : "this document", d->Text, d->Len); break; }
    case WM_PROPS: WordCount(w); break;
    case WM_UNDO: case WM_REDO: Undo(w); break;
    case WM_CUT: case WM_COPY:
        if (hi == lo) break;
        if (Clipboard) _ffree(Clipboard);
        Clipboard = (char FAR *)OAlloc(hi - lo + 1);
        if (Clipboard) { _fmemcpy(Clipboard, d->Text + lo, hi - lo); ClipLen = hi - lo; }
        if (Id == WM_CUT) { DelSel(w); Changed(w); ShowCaret(w); }
        break;
    case WM_PASTE: if (Clipboard && ClipLen) Insert(w, Clipboard, ClipLen); break;
    case WM_CLEAR: if (hi != lo) { DelSel(w); Changed(w); ShowCaret(w); } break;
    case WM_SELALL: d->Anchor = 0; d->Caret = d->Len; ShowCaret(w); break;
    case WM_FIND: if (InputBox(w, "Find", "Find what:", FindText, sizeof(FindText))) FindNext(w, FALSE); break;
    case WM_FINDNEXT: if (FindText[0]) FindNext(w, FALSE); else WCommand(w, WM_FIND); break;
    case WM_REPLACE: ReplaceDialog(w); break;
    case WM_RULER:
        d->Ruler = !d->Ruler; d->F.ExtraH = d->Ruler ? 22 : 0;
        WView[1].Flags = d->Ruler ? MF_CHECK : 0;
        Invalidate(w->Client);
        break;
    case WM_PAGEBREAK: Insert(w, "\f", 1); break;
    case WM_DATE: {
        static const char *forms[3];
        static char a[40], b[40], c[40];
        int k;
        FmtDate(a, FALSE); FmtDate(b, TRUE); FmtTime(c);
        forms[0] = a; forms[1] = b; forms[2] = c;
        k = Choose(w, "Date and Time", "Available formats:", forms, 3, 0);
        if (k >= 0) Insert(w, forms[k], (unsigned)strlen(forms[k]));
        break; }
    case WM_FONT:
        FontFace = A_FACE(d->Typing); FontSize = A_SIZE(d->Typing); FontStyle = A_STYLE(d->Typing); FontColour = A_COLOUR(d->Typing);
        if (FontDialog(w)) FormatSel(w, CHARBITS, MKATTR(FontFace, FontSize, FontStyle, FontColour));
        break;
    case WM_PARA: {
        static const char *al[] = { "Left", "Centred", "Right", "Justified" };
        int k = Choose(w, "Paragraph", "Alignment:", al, 4, A_ALIGN(ParaAt(d, d->Caret)));
        if (k >= 0) FormatParas(w, 0x3000, (WORD)(k << 12));
        break; }
    case WM_BULLETS: {
        static const char *li[] = { "None", "Bulleted", "Numbered" };
        int k = Choose(w, "Bullets and Numbering", "List:", li, 3, A_LIST(ParaAt(d, d->Caret)));
        if (k >= 0) FormatParas(w, 0xC000, (WORD)(k << 14));
        break; }
    case WM_CASE: {
        static const char *cs[] = { "Sentence case.", "lowercase", "UPPERCASE", "Title Case" };
        int k;
        unsigned i;
        if (hi == lo) { MessageBox(w, "Change Case", "Select the text to change first.", ICO_INFO, MB_OK); break; }
        k = Choose(w, "Change Case", "Change the selected text to:", cs, 4, 0);
        if (k < 0) break;
        for (i = lo; i < hi; i++) {
            char c = d->Text[i];
            BOOL start = i == 0 || d->Text[i - 1] == ' ' || d->Text[i - 1] == '\n';
            BOOL sent = i == 0 || (i >= 2 && (d->Text[i - 2] == '.' || d->Text[i - 2] == '!' || d->Text[i - 2] == '?')) || d->Text[i - 1] == '\n';
            if (k == 1) c = (char)tolower((BYTE)c);
            else if (k == 2) c = (char)toupper((BYTE)c);
            else if (k == 3) c = (char)(start ? toupper((BYTE)c) : tolower((BYTE)c));
            else c = (char)(sent ? toupper((BYTE)c) : tolower((BYTE)c));
            d->Text[i] = c;
        }
        Changed(w);
        break; }
    case WM_SPELL: Spelling(w); break;
    case WM_COUNT: WordCount(w); break;
    case WM_TABLE: MessageBox(w, "Apex Write", "Tables are for a later version of Apex Write.\n\nFor now, line columns up with the Tab key.", ICO_INFO, MB_OK); break;
    case WM_HELP: OfficeHelp(w, "Apex Write"); break;
    case WM_ABOUT: OfficeAbout(w, "Apex Write", ICO_WRITE); break;
    case WM_BOLD: FormatSel(w, ST_BOLD << 5, Toggle(d, ST_BOLD) ? 0 : ST_BOLD << 5); break;
    case WM_ITALIC: FormatSel(w, ST_ITALIC << 5, Toggle(d, ST_ITALIC) ? 0 : ST_ITALIC << 5); break;
    case WM_UNDER: FormatSel(w, ST_UNDER << 5, Toggle(d, ST_UNDER) ? 0 : ST_UNDER << 5); break;
    case WM_LEFT: case WM_CENTRE: case WM_RIGHT: case WM_JUSTIFY: FormatParas(w, 0x3000, (WORD)((Id - WM_LEFT) << 12)); break;
    case WM_NUMBERS: FormatParas(w, 0xC000, A_LIST(ParaAt(d, d->Caret)) == LI_NUMBER ? 0 : LI_NUMBER << 14); break;
    case WM_BULLET: FormatParas(w, 0xC000, A_LIST(ParaAt(d, d->Caret)) == LI_BULLET ? 0 : LI_BULLET << 14); break;
    case WM_COLOUR: {
        int c = PickColour(w, MouseX - 40, MouseY + 12);
        if (c >= 0) FormatSel(w, 0x0F00, (WORD)(c << 8));
        break; }
    case WM_STYLE: { CTRL *c = FindCtrl(w, WM_STYLE); if (c && c->Value >= 0) FormatSel(w, CHARBITS, StyleAttrs[c->Value]); w->Focus = -1; break; }
    case WM_FACE: { CTRL *c = FindCtrl(w, WM_FACE); if (c && c->Value >= 0) FormatSel(w, 3, (WORD)c->Value); w->Focus = -1; break; }
    case WM_SIZE: { CTRL *c = FindCtrl(w, WM_SIZE); if (c && c->Value >= 0) FormatSel(w, 7 << 2, (WORD)(c->Value << 2)); w->Focus = -1; break; }
    default:
        if (Id >= WM_WINDOW && Id < WM_WINDOW + 8 && Docs[Id - WM_WINDOW]) WinActivate(Docs[Id - WM_WINDOW]);
    }
}

BOOL IsOn(WIN *w, int Id)
{
    WDOC FAR *d = D(w);
    WORD p = ParaAt(d, d->Caret);
    switch (Id) {
    case WM_BOLD: return Toggle(d, ST_BOLD);
    case WM_ITALIC: return Toggle(d, ST_ITALIC);
    case WM_UNDER: return Toggle(d, ST_UNDER);
    case WM_LEFT: case WM_CENTRE: case WM_RIGHT: case WM_JUSTIFY: return A_ALIGN(p) == Id - WM_LEFT;
    case WM_NUMBERS: return A_LIST(p) == LI_NUMBER;
    case WM_BULLET: return A_LIST(p) == LI_BULLET;
    }
    return FALSE;
}
BOOL IsGrey(WIN *w, int Id)
{
    WDOC FAR *d = D(w);
    switch (Id) {
    case WM_CUT: case WM_COPY: return d->Caret == d->Anchor;
    case WM_PASTE: return !Clipboard || !ClipLen;
    case WM_UNDO: case WM_REDO: return d->UKind == U_NONE;
    }
    return FALSE;
}

/* ------------------------------------------------------------------ the keyboard and the mouse */
BOOL WKey(WIN *w, int k)
{
    WDOC FAR *d = D(w);
    BYTE ch = (BYTE)(k & 0xFF);
    BOOL shift = (KeyShift() & SHIFT_ANY) != 0, ctrl = (KeyShift() & SHIFT_CTRL) != 0, moved = TRUE;
    unsigned c = d->Caret;
    int line;
    RECT r = OfDoc(w);
    Ensure(d);
    line = LineOf(d, c);
    switch (k) {
    case K_LEFT: if (c > 0) c--; if (ctrl) { while (c > 0 && d->Text[c] == ' ') c--; while (c > 0 && d->Text[c - 1] != ' ' && d->Text[c - 1] != '\n') c--; } break;
    case K_RIGHT: if (c < d->Len) c++; if (ctrl) { while (c < d->Len && d->Text[c] != ' ' && d->Text[c] != '\n') c++; while (c < d->Len && d->Text[c] == ' ') c++; } break;
    case K_HOME: c = ctrl ? 0 : d->LStart[line]; break;
    case K_END:
        if (ctrl) c = d->Len;
        else { c = LineEnd(d, line); if (c > d->LStart[line] && (d->Text[c - 1] == '\n' || d->Text[c - 1] == '\f' || (line + 1 < d->NLines))) c--; if (line + 1 >= d->NLines) c = d->Len; }
        break;
    case 0x7700: c = 0; break;
    case 0x7500: c = d->Len; break;
    case K_UP: case K_DOWN: case K_PGUP: case K_PGDN: {
        int x = XOf(d, line, c), to = line, step = MAX(1, (r.h - 16) / 20);
        if (k == K_UP) to--; else if (k == K_DOWN) to++; else if (k == K_PGUP) to -= step; else to += step;
        if (to < 0) to = 0;
        if (to >= d->NLines) to = d->NLines - 1;
        if (k == K_PGUP || k == K_PGDN) { d->ScrollY += d->LY[to] - d->LY[line]; if (d->ScrollY < 0) d->ScrollY = 0; }
        c = PosAt(d, to, x);
        break; }
    default: moved = FALSE;
    }
    if (moved) {
        d->Caret = c;
        if (!shift) d->Anchor = c;
        d->UMerge = FALSE;
        ShowCaret(w);
        return TRUE;
    }
    if (ctrl && k == K_ENTER) { Insert(w, "\f", 1); return TRUE; }
    if (ctrl && (k >> 8) == 0x1C) { Insert(w, "\f", 1); return TRUE; }
    if (k == K_F5 + 0x0200) {}
    if (k == 0x4100) { WCommand(w, WM_SPELL); return TRUE; }        /* F7 */
    if (k == 0x3D00) { WCommand(w, WM_FINDNEXT); return TRUE; }     /* F3 */
    switch (ch) {
    case 1: WCommand(w, WM_SELALL); return TRUE;
    case 2: WCommand(w, WM_BOLD); return TRUE;
    case 3: WCommand(w, WM_COPY); return TRUE;
    case 5: WCommand(w, WM_CENTRE); return TRUE;
    case 6: WCommand(w, WM_FIND); return TRUE;
    case 8: if ((k >> 8) == 0x23) { WCommand(w, WM_REPLACE); return TRUE; } break;      /* Ctrl+H (not Backspace) */
    case 9: if ((k >> 8) == 0x17) { WCommand(w, WM_ITALIC); return TRUE; } break;       /* Ctrl+I (not Tab) */
    case 10: if ((k >> 8) == 0x24) { WCommand(w, WM_JUSTIFY); return TRUE; } break;     /* Ctrl+J */
    case 12: WCommand(w, WM_LEFT); return TRUE;
    case 13: if ((k >> 8) == 0x32) return TRUE; break;
    case 14: WCommand(w, WM_NEW); return TRUE;
    case 15: WCommand(w, WM_OPEN); return TRUE;
    case 16: WCommand(w, WM_PRINT); return TRUE;
    case 18: WCommand(w, WM_RIGHT); return TRUE;
    case 19: WCommand(w, WM_SAVE); return TRUE;
    case 21: WCommand(w, WM_UNDER); return TRUE;
    case 22: WCommand(w, WM_PASTE); return TRUE;
    case 24: WCommand(w, WM_CUT); return TRUE;
    case 25: WCommand(w, WM_REDO); return TRUE;
    case 26: WCommand(w, WM_UNDO); return TRUE;
    }
    if (k == K_BACK) {
        if (d->Caret != d->Anchor) DelSel(w);
        else if (d->Caret > 0) {
            if (A_LIST(ParaAt(d, d->Caret)) && d->Caret == ParaStart(d, d->Caret)) { FormatParas(w, 0xC000, 0); return TRUE; }    /* (Word: the bullet goes first) */
            d->Anchor = d->Caret - 1; DelSel(w);
        }
        d->UMerge = FALSE;
        Changed(w); ShowCaret(w);
        return TRUE;
    }
    if (k == K_DEL) {
        if (d->Caret != d->Anchor) DelSel(w);
        else if (d->Caret < d->Len) { d->Anchor = d->Caret + 1; DelSel(w); }
        d->UMerge = FALSE;
        Changed(w); ShowCaret(w);
        return TRUE;
    }
    if (k == K_ENTER) {
        /* Enter on an empty list item ends the list */
        if (A_LIST(ParaAt(d, d->Caret)) && d->Caret == ParaStart(d, d->Caret) && (d->Caret >= d->Len || d->Text[d->Caret] == '\n')) { FormatParas(w, 0xC000, 0); return TRUE; }
        Insert(w, "\n", 1);
        return TRUE;
    }
    if (k == K_TAB) { Insert(w, "\t", 1); return TRUE; }
    if (ch >= 32 && ch != 127) { char s = (char)ch; Insert(w, &s, 1); return TRUE; }
    return FALSE;
}

void Scroll(WIN *w, long dy)
{
    WDOC FAR *d = D(w);
    RECT r = OfDoc(w);
    d->ScrollY += dy;
    if (d->ScrollY > d->DocH + r.h / 2 - (r.h - 16)) d->ScrollY = d->DocH + r.h / 2 - (r.h - 16);
    if (d->ScrollY < 0) d->ScrollY = 0;
    OfInvalidateDoc(w);
}

void DocMouse(WIN *w, int Ev, int x, int y)
{
    WDOC FAR *d = D(w);
    RECT r = OfDoc(w);
    int sx = x + r.x, sy = y + r.y;
    Ensure(d);
    if (Ev == M_MOVE) { CursorSet(x < r.w - 16 && y < r.h - 16 ? CUR_IBEAM : CUR_ARROW); return; }
    if (Ev == M_DOWN || Ev == M_DBL) {
        RECT vs = MkRect(r.x + r.w - 16, r.y, 16, r.h - 16), hs = MkRect(r.x, r.y + r.h - 16, r.w - 16, 16);
        int hit;
        if ((hit = ScrollbarHit(vs, TRUE, sx, sy, d->ScrollY, d->DocH + r.h / 2, r.h - 16)) != 0) {
            if (hit == -1) Scroll(w, -20); else if (hit == 1) Scroll(w, 20);
            else if (hit == -2) Scroll(w, -(r.h - 40)); else if (hit == 2) Scroll(w, r.h - 40);
            else { d->Dragging = 2; }
            return;
        }
        if ((hit = ScrollbarHit(hs, FALSE, sx, sy, d->ScrollX, TEXTW + 2 * LEFT, r.w - 16)) != 0) {
            d->ScrollX += hit < 0 ? -48 : 48;
            d->ScrollX = MAX(0, MIN(d->ScrollX, TEXTW + 2 * LEFT - (r.w - 16)));
            if (d->ScrollX < 0) d->ScrollX = 0;
            OfInvalidateDoc(w); Invalidate(OfExtra(w));
            return;
        }
        if (x >= r.w - 16 || y >= r.h - 16) return;
    }
    if (d->Dragging == 2) {     /* the scroll box, dragged */
        if (Ev == M_DRAG) {
            long range = d->DocH + r.h / 2 - (r.h - 16);
            if (range > 0) { d->ScrollY = (long)(y - 24) * range / MAX(1, r.h - 64); Scroll(w, 0); }
        }
        if (Ev == M_UP) d->Dragging = 0;
        return;
    }
    if (Ev == M_DOWN || Ev == M_DRAG || Ev == M_DBL) {
        long dy = (long)y + d->ScrollY;
        int k = 0;
        unsigned p;
        while (k + 1 < d->NLines && d->LY[k + 1] <= dy) k++;
        p = PosAt(d, k, x - LEFT + d->ScrollX);
        if (Ev == M_DBL) {
            unsigned a = p, b = p;
            while (a > 0 && isalnum((BYTE)d->Text[a - 1])) a--;
            while (b < d->Len && isalnum((BYTE)d->Text[b])) b++;
            while (b < d->Len && d->Text[b] == ' ') b++;
            d->Anchor = a; d->Caret = b;
        } else {
            d->Caret = p;
            if (Ev == M_DOWN && !(KeyShift() & SHIFT_ANY)) d->Anchor = p;
        }
        if (Ev == M_DRAG && (y < 0 || y > r.h - 16)) Scroll(w, y < 0 ? -16 : 16);
        d->UMerge = FALSE;
        ShowCaret(w);
    }
    if (Ev == M_RDOWN) {
        static MENUITEM pop[] = { { "Cu&t", WM_CUT, -1 }, { "&Copy", WM_COPY, -1 }, { "&Paste", WM_PASTE, -1 }, { "-" }, { "&Font...", WM_FONT, -1 },
                                  { "&Paragraph...", WM_PARA, -1 }, { "Bullets and &Numbering...", WM_BULLETS, -1 }, { NULL } };
        PopupMenu(w, pop, MouseX, MouseY, 0);
    }
}

void WTimer(WIN *w)
{
    WDOC FAR *d = D(w);
    int on = (int)((Ticks() / 9) & 1) == 0;
    if (on != d->CaretShown && w == Active && d->Caret == d->Anchor) {
        int k;
        RECT r = OfDoc(w);
        d->CaretShown = on;
        Ensure(d);
        k = LineOf(d, d->Caret);
        {
            int cx = r.x + LEFT - d->ScrollX + XOf(d, k, d->Caret);
            long y = d->LY[k] - d->ScrollY;
            if (y >= 0 && y < r.h) Invalidate(MkRect(cx - 1, r.y + (int)y, 3, d->LH[k]));
        }
    }
}

/* ------------------------------------------------------------------ opening and closing */
BOOL WClose(WIN *w)
{
    WDOC FAR *d = D(w);
    if (d->Dirty) {
        char n[96], t[40];
        int r;
        _fstrcpy(n, d->Path);
        if (!n[0]) sprintf(t, "Document%d", d->Untitled); else strcpy(t, BaseName(n));
        r = AskSaveChanges(w, "Apex Write", t);
        if (!r) return FALSE;
        if (r == 2 && !Save(w, FALSE)) return FALSE;
    }
    return TRUE;
}

void WDestroy(WIN *w)
{
    WDOC FAR *d = D(w);
    int i;
    for (i = 0; i < 8; i++) if (Docs[i] == w) Docs[i] = NULL;
    UndoFree(d);
    _ffree(d->Text); _ffree(d->Attr); _ffree(d->LStart); _ffree(d->LY); _ffree(d->LH); _ffree(d->LA); _ffree(d->LPage);
    _ffree(d);
    w->Data = NULL;
    for (i = 0; i < 8; i++) if (Docs[i]) { WSetTitle(Docs[i]); break; }
}

void WResized(WIN *w) { InvalidateWin(w); }

void OpenWrite(const char *Path)
{
    WIN *w;
    WDOC FAR *d;
    int slot, n = 0;
    for (slot = 0; slot < 8 && Docs[slot]; slot++) ;
    if (slot >= 8) { MessageBox(NULL, "Apex Write", "Apex Write has as many documents open as it can.\n\nClose one first.", ICO_WARN, MB_OK); return; }
    d = (WDOC FAR *)OAlloc(sizeof(WDOC));
    if (!d) goto nomem;
    _fmemset(d, 0, sizeof(WDOC));
    d->Touched = 0xFFFF; d->BarBits = 0xFFFF;
    d->Text = (char FAR *)OAlloc(WMAX + 1); d->Attr = (WORD FAR *)OAlloc((WMAX + 1) * 2);
    d->LStart = (unsigned FAR *)OAlloc(LMAX * 2); d->LY = (long FAR *)OAlloc(LMAX * 4);
    d->LH = (BYTE FAR *)OAlloc(LMAX); d->LA = (BYTE FAR *)OAlloc(LMAX); d->LPage = (BYTE FAR *)OAlloc(LMAX);
    if (!d->Text || !d->Attr || !d->LStart || !d->LY || !d->LH || !d->LA || !d->LPage) {
        if (d->Text) _ffree(d->Text);
        if (d->Attr) _ffree(d->Attr);
        if (d->LStart) _ffree(d->LStart);
        if (d->LY) _ffree(d->LY);
        if (d->LH) _ffree(d->LH);
        if (d->LA) _ffree(d->LA);
        if (d->LPage) _ffree(d->LPage);
        _ffree(d);
        goto nomem;
    }
    for (n = 0; n < 8; n++) if (Docs[n]) break;
    w = WinCreate("Apex Write", ICO_WRITE, 16 + slot * 22, 16 + slot * 22, MIN(ScreenW - 40, TEXTW + 2 * LEFT + 2 * FRAME + 40), MIN(WorkArea.h - 40, 560), WS_NORMAL);
    if (!w) { _ffree(d->Text); _ffree(d->Attr); _ffree(d->LStart); _ffree(d->LY); _ffree(d->LH); _ffree(d->LA); _ffree(d->LPage); _ffree(d); return; }
    Docs[slot] = w;
    w->Menu = WMenu;
    WinLayout(w);
    d->Typing = DEFATTR; d->EndPara = 0;
    d->Ruler = TRUE;
    d->F.Bar[0] = WBar1; d->F.Bar[1] = WBar2; d->F.NBars = 2; d->F.ExtraH = 22; d->F.Status = TRUE;
    d->F.IsOn = IsOn; d->F.IsGrey = IsGrey; d->F.DocPaint = DocPaint; d->F.DocMouse = DocMouse;
    d->F.ExtraPaint = RulerPaint; d->F.StatusPaint = StatusPaint; d->F.AppTimer = WTimer;
    d->Untitled = ++UntitledN;
    d->Stale = TRUE;
    OfInit(w, &d->F);
    w->Command = WCommand; w->Key = WKey; w->Close = WClose; w->Destroy = WDestroy; w->Resized = WResized;
    w->MinW = 300; w->MinH = 200;
    OfCombo(w, 1, 0, WM_STYLE, 100, StyleNames, 5);
    OfCombo(w, 1, 1, WM_FACE, 128, FaceNames, NFACES)->Value = FACE_SERIF;
    OfCombo(w, 1, 2, WM_SIZE, 44, PtNames, NPT)->Value = 1;
    w->Focus = -1;
    WView[1].Flags = MF_CHECK; WView[0].Flags = MF_CHECK;
    if (!ExtPresent) WTools[2].Text = NULL;         /* (the reminder: Apex Office 97 Extensions') */
    WSetTitle(w);
    WinShow(w);
    if (Path) Load(w, Path);
    ShowCaret(w);
    return;
nomem:
    MessageBox(NULL, "Apex Write", "There isn't enough memory to open another document.\n\nClose a document or another program and try again.", ICO_ERROR, MB_OK);
}

/* a document's start, as plain text (Office Manager's preview) */
BOOL WritePeek(const char *Path, char FAR *Out, unsigned Max)
{
    FILE *f = fopen(Path, "rb");
    char sig[4];
    unsigned i = 0;
    int c;
    if (!f) return FALSE;
    if (fread(sig, 1, 4, f) == 4 && !memcmp(sig, "AWD1", 4)) fseek(f, 10, SEEK_SET); else fseek(f, 0, SEEK_SET);
    while (i + 1 < Max && (c = fgetc(f)) != EOF) { if (c == '\r') continue; Out[i++] = (char)(c == '\n' || c >= 32 ? c : ' '); }
    Out[i] = 0;
    fclose(f);
    return TRUE;
}
