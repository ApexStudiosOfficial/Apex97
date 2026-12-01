/*
 * oshow.c - Apex Show, the presentations program: slides from five layouts in six designs, made from
 * the AutoContent wizard, a design or a blank start; titles and bullet points typed straight onto the
 * slide; rectangles, ovals, lines and text boxes drawn on it; the slide, outline and slide sorter views;
 * and the slide show itself, full screen. Presentations are .ASH.
 */
#include "office/office.h"

#define MAXSLIDES 30
#define MAXSHAPES 8
#define SW 640                  /* a slide, in its own units */
#define SH 480

enum { LY_TITLE, LY_BULLETS, LY_TWOCOL, LY_TITLEONLY, LY_BLANK, NLAYOUTS };
enum { SH_RECT = 1, SH_OVAL, SH_LINE, SH_TEXT };
enum { V_SLIDE, V_OUTLINE, V_SORTER };
enum { PH_NONE = -1, PH_TITLE, PH_BODY, PH_BODY2 };     /* the placeholders; 10+ the shapes */

#pragma pack(1)
typedef struct { BYTE Type, Fill, Line, Pad; short X, Y, W, H; char Text[40]; } SHAPE;
typedef struct {
    BYTE Layout, NShapes, TStyle, BStyle;
    char Title[80];
    char Body[400];
    char Body2[200];
    SHAPE Sh[MAXSHAPES];
} SLIDE;
#pragma pack()

static const char *LayoutNames[NLAYOUTS] = { "Title Slide", "Bulleted List", "2 Column Text", "Title Only", "Blank" };
static const char *DesignNames[] = { "Plain", "Blue Horizon", "Sunrise", "Ledger", "Chalkboard", "Night Sky" };
#define NDESIGNS 6

enum { SM_NEW = 1, SM_OPEN, SM_CLOSE, SM_SAVE, SM_SAVEAS, SM_PRINT, SM_EXIT, SM_UNDO, SM_CUT, SM_COPY, SM_PASTE, SM_DELSLIDE,
       SM_DUPSLIDE, SM_SELALL, SM_VSLIDE, SM_VOUTLINE, SM_VSORTER, SM_VSHOW, SM_NEWSLIDE, SM_DATE, SM_TEXTBOX, SM_DESIGN, SM_LAYOUT,
       SM_HELP, SM_ABOUT, SM_BOLD, SM_ITALIC, SM_UNDER, SM_LEFT, SM_CENTRE, SM_ARROW, SM_RECT, SM_OVAL, SM_LINE, SM_FILL, SM_TEXTCOL,
       SM_PREV, SM_NEXT, SM_BULLETS, SM_REMIND = 90 };

static MENUITEM SFile[] = { { "&New...\tCtrl+N", SM_NEW, -1 }, { "&Open...\tCtrl+O", SM_OPEN, -1 }, { "&Close", SM_CLOSE, -1 }, { "-" },
    { "&Save\tCtrl+S", SM_SAVE, -1 }, { "Save &As...", SM_SAVEAS, -1 }, { "-" }, { "&Print...\tCtrl+P", SM_PRINT, -1 }, { "-" }, { "E&xit", SM_EXIT, -1 }, { NULL } };
static MENUITEM SEdit[] = { { "Cu&t\tCtrl+X", SM_CUT, -1 }, { "&Copy\tCtrl+C", SM_COPY, -1 }, { "&Paste\tCtrl+V", SM_PASTE, -1 }, { "-" },
    { "&Duplicate Slide", SM_DUPSLIDE, -1 }, { "De&lete Slide", SM_DELSLIDE, -1 }, { NULL } };
static MENUITEM SView[] = { { "&Slides", SM_VSLIDE, -1 }, { "&Outline", SM_VOUTLINE, -1 }, { "Sli&de Sorter", SM_VSORTER, -1 }, { "-" },
    { "Slide Sho&w\tF5", SM_VSHOW, -1 }, { NULL } };
static MENUITEM SInsert[] = { { "&New Slide...\tCtrl+M", SM_NEWSLIDE, -1 }, { "-" }, { "Date and &Time", SM_DATE, -1 }, { "Te&xt Box", SM_TEXTBOX, -1 }, { NULL } };
static MENUITEM SFormat[] = { { "Apply &Design...", SM_DESIGN, -1 }, { "Slide &Layout...", SM_LAYOUT, -1 }, { "-" }, { "&Bullet", SM_BULLETS, -1 }, { NULL } };
static MENUITEM SShow[] = { { "&View Show\tF5", SM_VSHOW, -1 }, { "-" }, { "Remind Me to &Finish...", SM_REMIND, -1 }, { NULL } };
static MENUITEM SHelp[] = { { "Apex Show &Help", SM_HELP, -1 }, { "-" }, { "&About Apex Show", SM_ABOUT, -1 }, { NULL } };
static MENU SMenu[] = { { "&File", SFile }, { "&Edit", SEdit }, { "&View", SView }, { "&Insert", SInsert }, { "F&ormat", SFormat },
    { "Sli&de Show", SShow }, { "&Help", SHelp }, { NULL } };

static const TBITEM SBar1[] = { { TB_NEW, SM_NEW }, { TB_OPEN, SM_OPEN }, { TB_SAVE, SM_SAVE }, { TBSEP }, { TB_PRINT, SM_PRINT }, { TBSEP },
    { TB_CUT, SM_CUT }, { TB_COPY, SM_COPY }, { TB_PASTE, SM_PASTE }, { TBSEP }, { TB_NEWSLIDE, SM_NEWSLIDE }, { TB_SLIDESHOW, SM_VSHOW },
    { TBSEP }, { TB_HELP, SM_HELP }, { TBEND } };
static const TBITEM SBar2[] = { { TB_BOLD, SM_BOLD }, { TB_ITALIC, SM_ITALIC }, { TB_UNDERLINE, SM_UNDER }, { TBSEP }, { TB_ALEFT, SM_LEFT },
    { TB_ACENTER, SM_CENTRE }, { TB_BULLETS, SM_BULLETS }, { TBSEP }, { TB_ARROW, SM_ARROW }, { TB_RECT, SM_RECT }, { TB_OVAL, SM_OVAL },
    { TB_LINE, SM_LINE }, { TB_TEXTBOX, SM_TEXTBOX }, { TBSEP }, { TB_FILLCOLOR, SM_FILL }, { TB_FONTCOLOR, SM_TEXTCOL }, { TBEND } };

typedef struct {
    OFRAME F;
    SLIDE FAR *S;
    int N, Cur, Design, View, Sel;      /* Sel: the selected placeholder or shape (10 + its number) */
    int Tool;                           /* a shape being drawn: SH_x, or 0 */
    BOOL Editing;                       /* typing into the selected placeholder (or text box) */
    TEXTBOX T;
    int DragMode, DX, DY, DX0, DY0;     /* 1 move a shape, 2 draw a new one */
    BOOL Dirty;
    char Path[96];
    int Untitled, SorterTop;
} SHOW;
#define S(w) ((SHOW FAR *)(w)->Data)
static int UntitledN;

/* ------------------------------------------------------------------ the designs */
typedef struct { BYTE Title, Text, Accent; } DCOL;
static const DCOL DCols[NDESIGNS] = {
    { C_NAVY, C_BLACK, C_BLUE }, { C_YELLOW, C_WHITE, C_AQUA }, { C_MAROON, C_BLACK, CUBE(5, 3, 0) },
    { C_GREEN, C_BLACK, C_OLIVE }, { CUBE(5, 5, 3), C_WHITE, CUBE(5, 4, 2) }, { C_AQUA, C_WHITE, C_YELLOW } };

/* a row of a smooth blend, dithered from the colour cube: r, g, b given in sixteenths of a cube step */
void GradRow(int x, int y, int w, int r16, int g16, int b16)
{
    static const BYTE bay[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    static BYTE row[1288];
    int i;
    if (w > 1280) w = 1280;
    for (i = 0; i < w; i++) {
        int t = bay[y & 3][(x + i) & 3];
        int r = r16 / 16 + ((r16 & 15) > t), g = g16 / 16 + ((g16 & 15) > t), b = b16 / 16 + ((b16 & 15) > t);
        row[i] = (BYTE)CUBE(MIN(r, 5), MIN(g, 5), MIN(b, 5));
    }
    BlitRow(x, y, w, (BYTE FAR *)row, FALSE);
}

/* the background, scaled into r (the slide's whole area) */
void DrawBack(int Design, RECT r)
{
    int y, i;
    RECT keep = Clip, cl;
    if (!RectAnd(&cl, &keep, &r)) return;
    SetClip(cl);
    switch (Design) {
    case 1:     /* a deep blue going down to teal, a lighter band at the top */
        for (y = MAX(0, Clip.y - r.y); y < r.h && r.y + y < Clip.y + Clip.h; y++) {
            long t = (long)y * 256 / MAX(1, r.h);      /* 0..255 down the slide */
            GradRow(MAX(r.x, Clip.x), r.y + y, MIN(r.x + r.w, Clip.x + Clip.w) - MAX(r.x, Clip.x), 0, (int)(t * 48 / 256), (int)(32 + t * 40 / 256));
        }
        FillRect(r.x, r.y + r.h * 24 / SH, r.w, MAX(1, r.h * 3 / SH), C_AQUA);
        break;
    case 2:     /* cream; an orange band across the top, a thin one under it */
        FillRect(r.x, r.y, r.w, r.h, CUBE(5, 5, 4));
        FillRect(r.x, r.y, r.w, r.h * 22 / SH, CUBE(5, 3, 0));
        FillRect(r.x, r.y + r.h * 26 / SH, r.w, MAX(1, r.h * 3 / SH), CUBE(4, 1, 0));
        break;
    case 3:     /* pale green ledger paper: ruled lines and a red margin */
        FillRect(r.x, r.y, r.w, r.h, CUBE(4, 5, 4));
        for (i = 1; i < 24; i++) HLine(r.x, r.y + r.h * i / 24, r.w, CUBE(3, 4, 3));
        VLine(r.x + r.w * 40 / SW, r.y, r.h, C_RED);
        break;
    case 4:     /* a chalkboard in a wooden frame */
        FillRect(r.x, r.y, r.w, r.h, CUBE(3, 2, 1));
        FillRect(r.x + r.w * 16 / SW, r.y + r.h * 16 / SH, r.w - r.w * 32 / SW, r.h - r.h * 32 / SH, CUBE(1, 2, 1));
        break;
    case 5:     /* night: black to navy, with stars */
        for (y = MAX(0, Clip.y - r.y); y < r.h && r.y + y < Clip.y + Clip.h; y++) {
            long t = (long)y * 256 / MAX(1, r.h);
            GradRow(MAX(r.x, Clip.x), r.y + y, MIN(r.x + r.w, Clip.x + Clip.w) - MAX(r.x, Clip.x), 0, (int)(t * 8 / 256), (int)(t * 36 / 256));
        }
        for (i = 0; i < 60; i++) {
            int sx = (int)((i * 2731L) % SW), sy = (int)((i * 1409L) % SH);
            PutPixel(r.x + sx * r.w / SW, r.y + sy * r.h / SH, i % 5 ? C_WHITE : C_YELLOW);
        }
        break;
    default:
        FillRect(r.x, r.y, r.w, r.h, C_WHITE);
        HLine(r.x + r.w / 16, r.y + r.h * 100 / SH, r.w - r.w / 8, C_NAVY);
    }
    Clip = keep;
}

/* the placeholders' places (in slide units) */
BOOL PhRect(int Layout, int Ph, RECT *r)
{
    switch (Layout) {
    case LY_TITLE:
        if (Ph == PH_TITLE) { *r = MkRect(60, 150, 520, 100); return TRUE; }
        if (Ph == PH_BODY) { *r = MkRect(100, 270, 440, 110); return TRUE; }
        return FALSE;
    case LY_BULLETS: case LY_TWOCOL:
        if (Ph == PH_TITLE) { *r = MkRect(40, 30, 560, 66); return TRUE; }
        if (Ph == PH_BODY) { *r = Layout == LY_BULLETS ? MkRect(50, 116, 540, 330) : MkRect(40, 116, 272, 330); return TRUE; }
        if (Ph == PH_BODY2 && Layout == LY_TWOCOL) { *r = MkRect(328, 116, 272, 330); return TRUE; }
        return FALSE;
    case LY_TITLEONLY:
        if (Ph == PH_TITLE) { *r = MkRect(40, 30, 560, 66); return TRUE; }
        return FALSE;
    }
    return FALSE;
}

char FAR *PhText(SLIDE FAR *s, int Ph) { return Ph == PH_TITLE ? s->Title : Ph == PH_BODY ? s->Body : s->Body2; }
unsigned PhCap(int Ph) { return Ph == PH_TITLE ? 79 : Ph == PH_BODY ? 399 : 199; }

/* a placeholder's font: the title larger; at the slide's scale (Scale256: 256 = full size) */
void PhFont(SLIDE FAR *s, int Ph, int Scale256, TEXTBOX *t)
{
    int px = Ph == PH_TITLE ? (s->Layout == LY_TITLE ? 44 : 38) : s->Layout == LY_TITLE ? 28 : 24, sc, k, best = 0;
    FONT *f;
    px = (int)((long)px * Scale256 / 256);
    f = OFontPx(Ph == PH_TITLE ? FACE_SERIF : FACE_SANS, px, 0, &sc);
    for (k = 0; k < NPT; k++) if (PtSizes[k] * 4 / 3 <= (sc > 1 ? px / 2 : px) + 1) best = k;
    t->Face = Ph == PH_TITLE ? FACE_SERIF : FACE_SANS; t->Pt = best; t->Scale = sc;
    t->Style = Ph == PH_TITLE ? s->TStyle & 7 : s->BStyle & 7;
    t->Centre = Ph == PH_TITLE ? !(s->TStyle & 0x10) : (s->Layout == LY_TITLE && !(s->BStyle & 0x10));
    t->Bullets = Ph != PH_TITLE && s->Layout != LY_TITLE && !(s->BStyle & 0x20);
    (void)f;
}

RECT Scaled(RECT r, RECT a) { return MkRect(a.x + (int)((long)r.x * a.w / SW), a.y + (int)((long)r.y * a.h / SH), (int)((long)r.w * a.w / SW), (int)((long)r.h * a.h / SH)); }

/* a whole slide drawn into a: the background, the shapes, the placeholders' text (Edit: the empty ones
   say "Click to add ...", and the one being typed into is the TEXTBOX) */
void DrawSlide(SHOW FAR *sh, SLIDE FAR *s, RECT a, BOOL Edit, BOOL Current)
{
    int ph, i;
    int scale = (int)((long)a.w * 256 / SW);
    static TEXTBOX t;
    static char buf[400];
    DCOL dc = DCols[sh->Design];
    DrawBack(sh->Design, a);
    /* the shapes */
    for (i = 0; i < s->NShapes; i++) {
        SHAPE FAR *p = &s->Sh[i];
        RECT r = Scaled(MkRect(p->X, p->Y, p->W, p->H), a);
        switch (p->Type) {
        case SH_RECT: case SH_TEXT:
            if (p->Fill != C_CLEAR) FillRect(r.x, r.y, r.w, r.h, p->Fill);
            if (p->Type == SH_RECT || (Edit && !p->Text[0])) FrameRect(r.x, r.y, r.w, r.h, p->Line);
            break;
        case SH_OVAL:
            if (p->Fill != C_CLEAR) Ellipse(r.x, r.y, r.w, r.h, p->Fill, TRUE);
            Ellipse(r.x, r.y, r.w, r.h, p->Line, FALSE);
            break;
        case SH_LINE: Line(a.x + (int)((long)p->X * a.w / SW), a.y + (int)((long)p->Y * a.h / SH), a.x + (int)((long)(p->X + p->W) * a.w / SW), a.y + (int)((long)(p->Y + p->H) * a.h / SH), p->Line); break;
        }
        if ((p->Type == SH_TEXT || p->Type == SH_RECT || p->Type == SH_OVAL) && (p->Text[0] || (Current && sh->Editing && sh->Sel == 10 + i))) {
            if (Current && sh->Editing && sh->Sel == 10 + i) TbxPaint(&sh->T, r, TRUE);
            else {
                t.Buf = buf; _fstrcpy(buf, p->Text); t.Len = (unsigned)strlen(buf); t.Cap = 399;
                t.Face = FACE_SANS; t.Style = 0; t.Colour = p->Type == SH_TEXT ? p->Line : (p->Fill == C_BLACK || p->Fill == C_NAVY ? C_WHITE : C_BLACK);
                t.Back = C_CLEAR; t.Top = 0; t.Centre = p->Type != SH_TEXT; t.Bullets = FALSE;
                { int sc; FONT *f = OFontPx(FACE_SANS, (int)(20L * scale / 256), 0, &sc); int k, best = 0; for (k = 0; k < NPT; k++) if (PtSizes[k] * 4 / 3 <= (int)(20L * scale / 256 / sc) + 1) best = k; t.Pt = best; t.Scale = sc; (void)f; }
                TbxPaint(&t, r, FALSE);
            }
        }
    }
    /* the placeholders */
    for (ph = PH_TITLE; ph <= PH_BODY2; ph++) {
        RECT pr, r;
        if (!PhRect(s->Layout, ph, &pr)) continue;
        r = Scaled(pr, a);
        if (Current && sh->Editing && sh->Sel == ph) {
            TbxPaint(&sh->T, r, TRUE);
        } else {
            char FAR *txt = PhText(s, ph);
            PhFont(s, ph, scale, &t);
            t.Back = C_CLEAR; t.Top = 0;
            t.Buf = buf;
            if (!txt[0] && Edit) {
                _fstrcpy(buf, ph == PH_TITLE ? "Click to add title" : s->Layout == LY_TITLE ? "Click to add sub-title" : "Click to add text");
                t.Colour = C_GREY; t.Bullets = FALSE;
                {   /* the dashed outline */
                    int k;
                    for (k = 0; k < r.w; k += 4) { PutPixel(r.x + k, r.y, C_GREY); PutPixel(r.x + k, r.y + r.h - 1, C_GREY); }
                    for (k = 0; k < r.h; k += 4) { PutPixel(r.x, r.y + k, C_GREY); PutPixel(r.x + r.w - 1, r.y + k, C_GREY); }
                }
            } else {
                _fstrcpy(buf, txt);
                t.Colour = ph == PH_TITLE ? dc.Title : dc.Text;
            }
            t.Len = (unsigned)strlen(buf); t.Cap = 399;
            if (ph == PH_TITLE) {       /* the title: in the middle of its box, up and down */
                int h = TbxHeight(&t, r.w - 4);
                if (h < r.h) r = MkRect(r.x, r.y + (r.h - h) / 2, r.w, h + 2);
            }
            TbxPaint(&t, r, FALSE);
        }
        if (Current && Edit && sh->Sel == ph) {      /* selected: the hatched frame */
            RECT f = RectInflate(r, 3);
            int k;
            for (k = 0; k < f.w; k += 2) { PutPixel(f.x + k, f.y, C_GREY); PutPixel(f.x + k, f.y + 1, C_GREY); PutPixel(f.x + k, f.y + f.h - 1, C_GREY); PutPixel(f.x + k, f.y + f.h - 2, C_GREY); }
            for (k = 0; k < f.h; k += 2) { PutPixel(f.x, f.y + k, C_GREY); PutPixel(f.x + 1, f.y + k, C_GREY); PutPixel(f.x + f.w - 1, f.y + k, C_GREY); PutPixel(f.x + f.w - 2, f.y + k, C_GREY); }
        }
    }
    /* a selected shape: its handles */
    if (Current && Edit && sh->Sel >= 10 && sh->Sel - 10 < s->NShapes) {
        SHAPE FAR *p = &s->Sh[sh->Sel - 10];
        RECT r = Scaled(MkRect(p->X, p->Y, p->W, p->H), a);
        int k;
        static const int hx[] = { 0, 1, 2, 0, 2, 0, 1, 2 }, hy[] = { 0, 0, 0, 1, 1, 2, 2, 2 };
        if (r.w < 0) { r.x += r.w; r.w = -r.w; }
        if (r.h < 0) { r.y += r.h; r.h = -r.h; }
        for (k = 0; k < 8; k++) { int x = r.x + r.w * hx[k] / 2 - 2, y = r.y + r.h * hy[k] / 2 - 2; FillRect(x, y, 5, 5, C_BLACK); FillRect(x + 1, y + 1, 3, 3, C_WHITE); }
    }
}

/* ------------------------------------------------------------------ the views */
RECT SlideArea(WIN *w)
{
    RECT d = OfDoc(w);
    int aw = d.w - 16 - 24, ah = d.h - 22 - 24, sw = aw, shh = (int)((long)aw * SH / SW);
    if (shh > ah) { shh = ah; sw = (int)((long)ah * SW / SH); }
    return MkRect(d.x + (d.w - 16 - sw) / 2, d.y + 12 + (ah - shh) / 2, sw, shh);
}

void ViewButtons(WIN *w, RECT d)
{
    SHOW FAR *sh = S(w);
    int i, y = d.y + d.h - 20;
    FillRect(d.x, y, d.w, 20, Sc.Face);
    HLine(d.x, y, d.w, Sc.Light);
    for (i = 0; i < 4; i++) {
        Bevel1(d.x + 2 + i * 22, y + 2, 21, 17, i == sh->View);
        if (i == 3) { FillRect(d.x + 8 + i * 22, y + 6, 10, 8, C_NAVY); FrameRect(d.x + 7 + i * 22, y + 5, 12, 10, C_BLACK); VLine(d.x + 12 + i * 22, y + 15, 3, C_BLACK); }
        else if (i == 2) { int k; for (k = 0; k < 4; k++) FillRect(d.x + 7 + i * 22 + (k % 2) * 6, y + 5 + (k / 2) * 6, 5, 4, C_NAVY); }
        else if (i == 1) { int k; for (k = 0; k < 4; k++) HLine(d.x + 7 + i * 22 + (k ? 3 : 0), y + 6 + k * 3, k ? 8 : 11, C_BLACK); }
        else { FrameRect(d.x + 6 + i * 22, y + 5, 13, 10, C_BLACK); HLine(d.x + 8 + i * 22, y + 8, 9, C_NAVY); }
    }
}

void SorterCell(WIN *w, int k, RECT *r)
{
    SHOW FAR *sh = S(w);
    RECT d = OfDoc(w);
    int cols = MAX(1, (d.w - 16 - 16) / 176), row = k / cols - sh->SorterTop;
    *r = MkRect(d.x + 16 + (k % cols) * 176, d.y + 14 + row * 150, 160, 120);
}

void ShDocPaint(WIN *w, RECT d)
{
    SHOW FAR *sh = S(w);
    RECT keep = Clip, cl, area = MkRect(d.x, d.y, d.w - 16, d.h - 20);
    int k;
    if (sh->View == V_SLIDE) {
        RECT a = SlideArea(w);
        FillRect(d.x, d.y, d.w, d.h, Sc.Shadow);
        FillRect(a.x + 5, a.y + 5, a.w, a.h, C_BLACK);         /* the slide's shadow */
        if (RectAnd(&cl, &keep, &area)) { SetClip(cl); DrawSlide(sh, &sh->S[sh->Cur], a, TRUE, TRUE); FrameRect(a.x - 1, a.y - 1, a.w + 2, a.h + 2, C_BLACK); }
    } else if (sh->View == V_SORTER) {
        FillRect(d.x, d.y, d.w, d.h, C_WHITE);
        if (RectAnd(&cl, &keep, &area)) {
            SetClip(cl);
            for (k = 0; k < sh->N; k++) {
                RECT r;
                char n[8];
                SorterCell(w, k, &r);
                if (r.y > d.y + d.h || r.y + r.h < d.y) continue;
                FillRect(r.x + 3, r.y + 3, r.w, r.h, C_GREY);
                DrawSlide(sh, &sh->S[k], r, FALSE, FALSE);
                FrameRect(r.x - 1, r.y - 1, r.w + 2, r.h + 2, C_BLACK);
                if (k == sh->Cur) { FrameRect(r.x - 4, r.y - 4, r.w + 8, r.h + 8, C_NAVY); FrameRect(r.x - 3, r.y - 3, r.w + 6, r.h + 6, C_NAVY); FrameRect(r.x - 2, r.y - 2, r.w + 4, r.h + 4, C_NAVY); }
                sprintf(n, "%d", k + 1);
                DrawText(&FontUi, r.x + r.w - TextWidth(&FontUi, n), r.y + r.h + 5, n, C_BLACK);
            }
        }
    } else {        /* the outline: each slide's title, its points under it */
        int y = d.y + 8 - sh->SorterTop * 20;
        FillRect(d.x, d.y, d.w, d.h, C_WHITE);
        if (RectAnd(&cl, &keep, &area)) {
            SetClip(cl);
            for (k = 0; k < sh->N && y < d.y + d.h; k++) {
                SLIDE FAR *s = &sh->S[k];
                char n[8], line[100];
                char FAR *p;
                int part;
                sprintf(n, "%d", k + 1);
                if (k == sh->Cur) FillRect(d.x + 4, y - 1, 4, 20, C_NAVY);
                DrawText(&FontUi, d.x + 12, y + 2, n, C_BLACK);
                FrameRect(d.x + 30, y + 3, 14, 11, C_BLACK); HLine(d.x + 32, y + 6, 10, C_NAVY);
                _fstrcpy(line, s->Title[0] ? s->Title : (char FAR *)"");
                ODrawText(FACE_SANS, 3, ST_BOLD, d.x + 52, y, line, 99, C_BLACK);
                y += 24;
                for (part = 0; part < 2; part++) {
                    p = part ? s->Body2 : s->Body;
                    while (*p) {
                        int i = 0;
                        while (*p && *p != '\n' && i < 98) line[i++] = *p++;
                        line[i] = 0;
                        if (*p == '\n') p++;
                        if (s->Layout != LY_TITLE) FillRect(d.x + 60, y + 7, 4, 4, C_BLACK);
                        ODrawText(FACE_SANS, 2, 0, d.x + 72, y, line, 98, C_BLACK);
                        y += 19;
                    }
                }
                y += 6;
            }
        }
    }
    Clip = keep;
    DrawScrollbar(MkRect(d.x + d.w - 16, d.y, 16, d.h - 20), TRUE, sh->View == V_SLIDE ? sh->Cur : sh->SorterTop, sh->View == V_SLIDE ? sh->N : MAX(sh->N, 1) + 2, 1);
    ViewButtons(w, d);
}

void ShStatusPaint(WIN *w, RECT r)
{
    SHOW FAR *sh = S(w);
    char s[60];
    Bevel1(r.x + 2, r.y + 2, 160, r.h - 3, TRUE);
    sprintf(s, sh->View == V_SORTER ? "Slide Sorter" : sh->View == V_OUTLINE ? "Outline" : "Slide %d of %d", sh->Cur + 1, sh->N);
    DrawText(&FontUi, r.x + 6, r.y + 4, s, Sc.Text);
    Bevel1(r.x + 166, r.y + 2, r.w - 168, r.h - 3, TRUE);
    DrawText(&FontUi, r.x + 170, r.y + 4, DesignNames[sh->Design], Sc.Text);
}

/* ------------------------------------------------------------------ editing */
void STitle(WIN *w)
{
    SHOW FAR *sh = S(w);
    char t[64], p[96];
    _fstrcpy(p, sh->Path);
    if (p[0]) sprintf(t, "Apex Show - %s", BaseName(p)); else sprintf(t, "Apex Show - Presentation%d", sh->Untitled);
    WinSetTitle(w, t);
}
void Redraw(WIN *w) { OfInvalidateDoc(w); Invalidate(MkRect(w->Client.x, w->Client.y + w->Client.h - STATUSH, w->Client.w, STATUSH)); OfInvalidateBars(w); }

void EndEdit(WIN *w)
{
    SHOW FAR *sh = S(w);
    SLIDE FAR *s = &sh->S[sh->Cur];
    if (!sh->Editing) return;
    sh->Editing = FALSE;
    if (sh->Sel >= 10) { _fstrncpy(s->Sh[sh->Sel - 10].Text, sh->T.Buf, 39); s->Sh[sh->Sel - 10].Text[39] = 0; }
    else if (sh->Sel >= 0) { char FAR *d = PhText(s, sh->Sel); unsigned cap = PhCap(sh->Sel); _fstrncpy(d, sh->T.Buf, cap); d[cap] = 0; }
    TbxFree(&sh->T);
    Redraw(w);
}

void BeginEdit(WIN *w, int Ph)
{
    SHOW FAR *sh = S(w);
    SLIDE FAR *s = &sh->S[sh->Cur];
    RECT a = SlideArea(w);
    EndEdit(w);
    sh->Sel = Ph;
    if (Ph >= 10) {
        int sc, k, best = 0, px = (int)(20L * a.w / SW);
        SHAPE FAR *p = &s->Sh[Ph - 10];
        if (!TbxInit(&sh->T, 39, p->Text)) return;
        OFontPx(FACE_SANS, px, 0, &sc);
        for (k = 0; k < NPT; k++) if (PtSizes[k] * 4 / 3 <= px / sc + 1) best = k;
        sh->T.Face = FACE_SANS; sh->T.Pt = best; sh->T.Scale = sc; sh->T.Centre = p->Type != SH_TEXT;
        sh->T.Colour = p->Type == SH_TEXT ? p->Line : C_BLACK; sh->T.Back = C_CLEAR;
    } else {
        if (!TbxInit(&sh->T, PhCap(Ph), PhText(s, Ph))) return;
        PhFont(s, Ph, (int)((long)a.w * 256 / SW), &sh->T);
        sh->T.Colour = Ph == PH_TITLE ? DCols[sh->Design].Title : DCols[sh->Design].Text;
        sh->T.Back = C_CLEAR;
    }
    sh->T.Caret = sh->T.Anchor = sh->T.Len;
    sh->Editing = TRUE;
    Redraw(w);
}

void ShChanged(WIN *w) { SHOW FAR *sh = S(w); sh->Dirty = TRUE; Redraw(w); }

void GoSlide(WIN *w, int k)
{
    SHOW FAR *sh = S(w);
    EndEdit(w);
    sh->Cur = MAX(0, MIN(sh->N - 1, k));
    sh->Sel = PH_NONE;
    Redraw(w);
}

BOOL AddSlide(WIN *w, int Layout, int At)
{
    SHOW FAR *sh = S(w);
    if (sh->N >= MAXSLIDES) { MessageBox(w, "Apex Show", "A presentation can have 30 slides.", ICO_WARN, MB_OK); return FALSE; }
    EndEdit(w);
    _fmemmove(&sh->S[At + 1], &sh->S[At], (sh->N - At) * sizeof(SLIDE));
    _fmemset(&sh->S[At], 0, sizeof(SLIDE));
    sh->S[At].Layout = (BYTE)Layout;
    sh->N++;
    sh->Cur = At; sh->Sel = PH_NONE;
    ShChanged(w);
    return TRUE;
}

/* ------------------------------------------------------------------ the dialogs: layouts, designs, starting */
static int Pick;
RECT PickCell(WIN *w, int k, int Cols) { return MkRect(w->Client.x + 12 + (k % Cols) * 108, w->Client.y + 30 + (k / Cols) * 104, 96, 72); }

void LayoutPaint(WIN *w)
{
    int k;
    FillRect(w->Client.x, w->Client.y, w->Client.w, w->Client.h, Sc.Face);
    DrawText(&FontUi, w->Client.x + 12, w->Client.y + 10, "Choose an AutoLayout:", Sc.Text);
    for (k = 0; k < NLAYOUTS; k++) {
        RECT r = PickCell(w, k, 3), pr;
        int ph;
        FillRect(r.x, r.y, r.w, r.h, C_WHITE);
        FrameRect(r.x, r.y, r.w, r.h, C_GREY);
        for (ph = 0; ph < 3; ph++) if (PhRect(k, ph, &pr)) {
            RECT s = Scaled(pr, r);
            if (ph == PH_TITLE) FillRect(s.x + s.w / 6, s.y + s.h / 2 - 2, s.w * 2 / 3, 4, C_NAVY);
            else { int i; for (i = 0; i < 4 && i * 8 + 4 < s.h; i++) { FillRect(s.x + 4, s.y + 4 + i * 8, 3, 3, C_BLACK); HLine(s.x + 10, s.y + 5 + i * 8, s.w - 16, C_GREY); } }
        }
        if (k == Pick) { FrameRect(r.x - 3, r.y - 3, r.w + 6, r.h + 6, C_NAVY); FrameRect(r.x - 2, r.y - 2, r.w + 4, r.h + 4, C_NAVY); }
        DrawText(&FontUi, r.x + (r.w - TextWidth(&FontUi, LayoutNames[k])) / 2, r.y + r.h + 6, LayoutNames[k], Sc.Text);
    }
}
void DesignPaint(WIN *w)
{
    int k;
    SHOW tmp;
    static SLIDE demo;
    FillRect(w->Client.x, w->Client.y, w->Client.w, w->Client.h, Sc.Face);
    DrawText(&FontUi, w->Client.x + 12, w->Client.y + 10, "Choose a design for your slides:", Sc.Text);
    _fmemset(&tmp, 0, sizeof(tmp));
    demo.Layout = LY_BULLETS; strcpy(demo.Title, "Title"); strcpy(demo.Body, "Point one\nPoint two");
    for (k = 0; k < NDESIGNS; k++) {
        RECT r = PickCell(w, k, 3);
        tmp.Design = k; tmp.Sel = PH_NONE;
        DrawSlide((SHOW FAR *)&tmp, (SLIDE FAR *)&demo, r, FALSE, FALSE);
        FrameRect(r.x, r.y, r.w, r.h, C_GREY);
        if (k == Pick) { FrameRect(r.x - 3, r.y - 3, r.w + 6, r.h + 6, C_NAVY); FrameRect(r.x - 2, r.y - 2, r.w + 4, r.h + 4, C_NAVY); }
        DrawText(&FontUi, r.x + (r.w - TextWidth(&FontUi, DesignNames[k])) / 2, r.y + r.h + 6, DesignNames[k], Sc.Text);
    }
}
void PickMouse(WIN *w, int Ev, int x, int y)
{
    int k, n = w->Tag;
    for (k = 0; k < n; k++) {
        RECT r = PickCell(w, k, 3);
        if (RectHit(&r, x + w->Client.x, y + w->Client.y)) {
            if (k != Pick) { Pick = k; Invalidate(w->Client); }
            if (Ev == M_DBL) { w->Result = ID_OK; WinDestroy(w); }
        }
    }
}
void PickCmd(WIN *w, int Id) { if (Id == ID_OK || Id == ID_CANCEL) { w->Result = Id; WinDestroy(w); } }
BOOL PickKey(WIN *w, int k)
{
    int n = w->Tag, o = Pick;
    if (k == K_LEFT && Pick > 0) Pick--;
    else if (k == K_RIGHT && Pick < n - 1) Pick++;
    else if (k == K_UP && Pick >= 3) Pick -= 3;
    else if (k == K_DOWN && Pick + 3 < n) Pick += 3;
    else return FALSE;
    if (o != Pick) Invalidate(w->Client);
    return TRUE;
}
int PickDialog(WIN *Owner, const char *Title, BOOL Designs, int Value)
{
    WIN *w = WinCreate(Title, -1, 0, 0, 2 * FRAME + 430, 2 * FRAME + CAPTION + 250, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
    if (!w) return -1;
    WinCenter(w);
    w->Owner = Owner; w->Paint = Designs ? DesignPaint : LayoutPaint; w->Mouse = PickMouse; w->Command = PickCmd; w->Key = PickKey;
    w->Tag = Designs ? NDESIGNS : NLAYOUTS;
    Pick = Value;
    AddCtrl(w, CT_BUTTON, ID_OK, 342, 30, 76, 23, "OK")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, ID_CANCEL, 342, 58, 76, 23, "Cancel");
    WinShow(w);
    return RunModal(w) == ID_OK ? Pick : -1;
}

/* the AutoContent wizard: what the talk is for, its title and who gives it */
static const char *Kinds[] = { "General", "Recommending a Strategy", "Selling a Product or Idea", "Training", "Reporting Progress", "Communicating Bad News" };
static const char *const KindSlides[6][6] = {
    { "Introduction|State the purpose of the discussion\nIdentify yourself", "Topics of Discussion|State the main ideas you'll be talking about",
      "Topic One|Details about this topic\nSupporting information and examples\nHow it relates to your audience", "Topic Two|Details about this topic\nSupporting information and examples",
      "Real Life|Give an example or real life story\nRelate it to the audience", "What This Means|Add a strong closing summary\nSay what you want the audience to do next" },
    { "Vision Statement|Where we want to be", "Goals and Objectives|What we're working toward\nHow we'll know we've got there",
      "Today|Where we stand now\nStrengths and weaknesses", "Strategy|How we get there\nThe choices we have\nThe one we recommend",
      "Cost|What it will take: money, people, time", "Recommendation|Summary of the decision\nThe next steps" },
    { "Objective|What we can do for you", "The Need|The customer's problem, as they see it", "Our Solution|The product or idea\nHow it meets the need",
      "Benefits|What the customer gains\nWhy it beats the alternatives", "Price and Delivery|What it costs\nWhen it can be ready", "Next Steps|What we'd like to happen now" },
    { "Training|What you'll learn today", "Overview|The topics\nHow the session will run", "Vocabulary|The terms you'll need\nWhat each one means",
      "Topic One|The ideas, step by step\nAn example", "Review|What we covered\nQuestions", "Where To Learn More|Books and other resources" },
    { "Progress Report|Period covered", "Summary|The headline: on track, ahead or behind", "Key Achievements|What's done",
      "Issues|What's slowing us down\nWhat we're doing about it", "Next Period|The plan from here", "Questions|" },
    { "The Situation|What has happened", "The Facts|What we know so far\nWhat we don't know yet", "The Effect|Who it affects, and how",
      "What We're Doing|The response\nWho is responsible", "Options|The choices we have from here", "Next Steps|What happens now, and when" } };

static char WzTitle[80], WzName[48];
static int WzKind, WzDesign;
void WzCmd(WIN *w, int Id)
{
    CTRL *c;
    if ((c = FindCtrl(w, 10)) && c->Value >= 0) WzKind = c->Value;
    if ((c = FindCtrl(w, 11))) strncpy(WzTitle, c->Buf, 79);
    if ((c = FindCtrl(w, 12))) strncpy(WzName, c->Buf, 47);
    if ((c = FindCtrl(w, 13)) && c->Value >= 0) WzDesign = c->Value;
    if (Id == ID_OK || Id == ID_CANCEL) { w->Result = Id; WinDestroy(w); }
}
void WzPaint(WIN *w)
{
    RECT c = w->Client;
    FillRect(c.x, c.y, c.w, c.h, Sc.Face);
    FillRect(c.x + 10, c.y + 10, 110, 200, C_NAVY);
    DrawPic(&Icon32[ICO_WIZARD], c.x + 49, c.y + 30);
    DrawText(&FontBold, c.x + 20, c.y + 80, "AutoContent", C_WHITE);
    DrawText(&FontBold, c.x + 20, c.y + 96, "Wizard", C_WHITE);
    DrawTextFit(&FontUi, c.x + 20, c.y + 124, "Starts you off with", C_WHITE, 96);
    DrawTextFit(&FontUi, c.x + 20, c.y + 140, "slides to fill in.", C_WHITE, 96);
}
BOOL AutoContent(WIN *w)
{
    SHOW FAR *sh = S(w);
    WIN *d = WinCreate("AutoContent Wizard", -1, 0, 0, 2 * FRAME + 470, 2 * FRAME + CAPTION + 250, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
    CTRL *c;
    int k;
    if (!d) return FALSE;
    WinCenter(d);
    d->Owner = w; d->Command = WzCmd; d->Paint = WzPaint;
    WzKind = 0; WzDesign = 1; strcpy(WzTitle, ""); strncpy(WzName, UserName, 47);
    AddCtrl(d, CT_LABEL, 0, 134, 10, 250, 16, "What type of presentation are you going to give?");
    c = AddCtrl(d, CT_LIST, 10, 134, 28, 200, 100, ""); c->Items = Kinds; c->Count = 6; c->Value = 0;
    AddCtrl(d, CT_LABEL, 0, 134, 138, 120, 16, "Presentation &title:");
    AddCtrl(d, CT_EDIT, 11, 254, 134, 200, 22, "");
    AddCtrl(d, CT_LABEL, 0, 134, 166, 120, 16, "Your &name:");
    AddCtrl(d, CT_EDIT, 12, 254, 162, 200, 22, WzName);
    AddCtrl(d, CT_LABEL, 0, 134, 194, 120, 16, "&Design:");
    c = AddCtrl(d, CT_COMBO, 13, 254, 190, 140, 22, ""); c->Items = DesignNames; c->Count = NDESIGNS; c->Value = 1;
    AddCtrl(d, CT_BUTTON, ID_OK, 380, 28, 76, 23, "Finish")->Flags |= CF_DEFAULT;
    AddCtrl(d, CT_BUTTON, ID_CANCEL, 380, 56, 76, 23, "Cancel");
    d->Focus = 3;       /* (the title) */
    WinShow(d);
    if (RunModal(d) != ID_OK) return FALSE;
    sh->N = 0;
    sh->Design = WzDesign;
    _fmemset(&sh->S[0], 0, sizeof(SLIDE));
    sh->S[0].Layout = LY_TITLE;
    _fstrcpy(sh->S[0].Title, WzTitle[0] ? WzTitle : Kinds[WzKind]);
    _fstrcpy(sh->S[0].Body, WzName);
    sh->N = 1;
    for (k = 0; k < 6; k++) {
        const char *t = KindSlides[WzKind][k], *bar = strchr(t, '|');
        SLIDE FAR *s = &sh->S[sh->N++];
        _fmemset(s, 0, sizeof(SLIDE));
        s->Layout = LY_BULLETS;
        _fstrncpy(s->Title, t, bar - t); s->Title[bar - t] = 0;
        _fstrcpy(s->Body, bar + 1);
    }
    sh->Cur = 0;
    return TRUE;
}

static int StartChoice;
void StartPaint(WIN *w)
{
    RECT c = w->Client;
    static const int icons[] = { ICO_WIZARD, ICO_TEMPLATE, ICO_ASH, ICO_FOLDEROPEN };
    int i;
    FillRect(c.x, c.y, c.w, c.h, Sc.Face);
    Bevel1(c.x + 10, c.y + 22, 260, 196, TRUE);
    DrawText(&FontUi, c.x + 14, c.y + 8, "Create a new presentation using", Sc.Text);
    for (i = 0; i < 4; i++) DrawPic(i == 3 ? &Icon32[ICO_FOLDER] : &Icon32[icons[i]], c.x + 20, c.y + 34 + i * 46 + (i == 3) * 4);
    HLine(c.x + 14, c.y + 170, 252, Sc.Shadow); HLine(c.x + 14, c.y + 171, 252, Sc.Light);
}
void StartCmd(WIN *w, int Id)
{
    int i;
    for (i = 0; i < 4; i++) { CTRL *c = FindCtrl(w, 20 + i); if (c && c->Value) StartChoice = i; }
    if (Id == ID_OK || Id == ID_CANCEL) { w->Result = Id; WinDestroy(w); }
}
int StartDialog(WIN *Owner)
{
    static const char *items[] = { "&AutoContent wizard", "&Template", "&Blank presentation", "&Open an existing presentation" };
    WIN *w = WinCreate("Apex Show", -1, 0, 0, 2 * FRAME + 370, 2 * FRAME + CAPTION + 228, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
    int i;
    if (!w) return -1;
    WinCenter(w);
    w->Owner = Owner; w->Paint = StartPaint; w->Command = StartCmd;
    for (i = 0; i < 4; i++) AddCtrl(w, CT_RADIO, 20 + i, 62, 40 + i * 46 + (i == 3) * 4, 200, 20, items[i])->Value = i == 0;
    AddCtrl(w, CT_BUTTON, ID_OK, 282, 22, 76, 23, "OK")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, ID_CANCEL, 282, 50, 76, 23, "Cancel");
    StartChoice = 0;
    WinShow(w);
    return RunModal(w) == ID_OK ? StartChoice : -1;
}

/* ------------------------------------------------------------------ files */
BOOL SSave(WIN *w, BOOL As)
{
    SHOW FAR *sh = S(w);
    char p[96];
    FILE *f;
    int k;
    WORD n;
    EndEdit(w);
    _fstrcpy(p, sh->Path);
    if (As || !p[0]) {
        if (!p[0]) sprintf(p, "%s\\Presentation%d.ASH", MyDocs, sh->Untitled);
        if (!FileDialog(w, TRUE, "Save As", "*.ASH", p)) return FALSE;
        if (!strchr(BaseName(p), '.')) strcat(p, ".ASH");
    }
    if (!(f = fopen(p, "wb"))) { MessageBox(w, "Apex Show", "Apex Show can't save the presentation there.", ICO_ERROR, MB_OK); return FALSE; }
    n = (WORD)sh->N;
    fwrite("ASH1", 1, 4, f); fwrite(&n, 2, 1, f); n = (WORD)sh->Design; fwrite(&n, 2, 1, f);
    for (k = 0; k < sh->N; k++) { static SLIDE s; _fmemcpy(&s, &sh->S[k], sizeof(SLIDE)); fwrite(&s, sizeof(SLIDE), 1, f); }
    if (ferror(f)) { fclose(f); MessageBox(w, "Apex Show", "The disk is full: the presentation wasn't saved.", ICO_ERROR, MB_OK); return FALSE; }
    fclose(f);
    _fstrcpy(sh->Path, p);
    sh->Dirty = FALSE;
    STitle(w);
    return TRUE;
}

BOOL SLoad(WIN *w, const char *Path)
{
    SHOW FAR *sh = S(w);
    FILE *f = fopen(Path, "rb");
    char sig[4];
    WORD n, d;
    int k;
    if (!f || fread(sig, 1, 4, f) != 4 || memcmp(sig, "ASH1", 4) || fread(&n, 2, 1, f) != 1 || fread(&d, 2, 1, f) != 1 || !n || n > MAXSLIDES) {
        if (f) fclose(f);
        MessageBox(w, "Apex Show", "That isn't an Apex Show presentation.", ICO_ERROR, MB_OK);
        return FALSE;
    }
    for (k = 0; k < (int)n; k++) { static SLIDE s; if (fread(&s, sizeof(SLIDE), 1, f) != 1) break; _fmemcpy(&sh->S[k], &s, sizeof(SLIDE)); }
    fclose(f);
    sh->N = k ? k : 1; sh->Design = d < NDESIGNS ? d : 0; sh->Cur = 0; sh->Sel = PH_NONE;
    _fstrcpy(sh->Path, Path);
    sh->Dirty = FALSE;
    STitle(w);
    Redraw(w);
    return TRUE;
}

/* ------------------------------------------------------------------ the slide show */
static WIN *ShowWin;
static int ShowAt;
void ShowPaint(WIN *w)
{
    SHOW FAR *sh = S((WIN *)w->Owner);
    int sw = ScreenW, shh = (int)((long)ScreenW * SH / SW);
    RECT a;
    if (shh > ScreenH) { shh = ScreenH; sw = (int)((long)ScreenH * SW / SH); }
    a = MkRect((ScreenW - sw) / 2, (ScreenH - shh) / 2, sw, shh);
    FillRect(0, 0, ScreenW, ScreenH, C_BLACK);
    if (ShowAt >= sh->N) { DrawText(&FontUi, 8, 8, "End of slide show, click to exit.", C_WHITE); return; }
    DrawSlide(sh, &sh->S[ShowAt], a, FALSE, FALSE);
}
void ShowStep(WIN *w, int d)
{
    SHOW FAR *sh = S((WIN *)w->Owner);
    if (ShowAt >= sh->N && d > 0) { WinDestroy(w); return; }
    ShowAt += d;
    if (ShowAt < 0) ShowAt = 0;
    Invalidate(w->R);
}
BOOL ShowKey(WIN *w, int k)
{
    if (k == K_ESC) { WinDestroy(w); return TRUE; }
    if (k == K_RIGHT || k == K_DOWN || k == K_PGDN || k == K_ENTER || (k & 0xFF) == ' ' || (k & 0xFF) == 'n' || (k & 0xFF) == 'N') { ShowStep(w, 1); return TRUE; }
    if (k == K_LEFT || k == K_UP || k == K_PGUP || k == K_BACK || (k & 0xFF) == 'p' || (k & 0xFF) == 'P') { ShowStep(w, -1); return TRUE; }
    if (k == K_HOME) { ShowAt = 0; Invalidate(w->R); return TRUE; }
    return TRUE;
}
void ShowMouse(WIN *w, int Ev, int x, int y) { if (Ev == M_DOWN) ShowStep(w, 1); else if (Ev == M_RDOWN) ShowStep(w, -1); (void)x; (void)y; }
void HideTopmost(BOOL Hide)       /* the taskbar and Shortcut Bar: out of the way while the show is on */
{
    int i;
    for (i = 0; i < NWins; i++) if (Wins[i]->Flags & WS_TOPMOST) Wins[i]->Visible = !Hide;
}
void ShowDestroy(WIN *w) { ShowWin = NULL; HideTopmost(FALSE); (void)w; Invalidate(MkRect(0, 0, ScreenW, ScreenH)); }
void SlideShow(WIN *w, int From)
{
    WIN *s;
    EndEdit(w);
    if (ShowWin) return;
    s = WinCreate("Slide Show", -1, 0, 0, ScreenW, ScreenH, WS_NOTASK);
    if (!s) return;
    s->Owner = w; s->Paint = ShowPaint; s->Key = ShowKey; s->Mouse = ShowMouse; s->Destroy = ShowDestroy;
    ShowAt = From; ShowWin = s;
    HideTopmost(TRUE);
    WinShow(s);
    WinActivate(s);
}

/* ------------------------------------------------------------------ commands */
BOOL SClose(WIN *w);
void SCommand0(WIN *w, int Id);
/* (the Extensions' commands first) */
void SCommand(WIN *w, int Id)
{
    if (Id == SM_REMIND) { char p[96]; _fstrcpy(p, S(w)->Path); CalRemindDoc(w, p); return; }
    SCommand0(w, Id);
}

void SCommand0(WIN *w, int Id)
{
    SHOW FAR *sh = S(w);
    SLIDE FAR *s = &sh->S[sh->Cur];
    switch (Id) {
    case SM_NEW: OpenShow(NULL); break;
    case SM_OPEN: {
        static char p[96] = "";
        if (!p[0]) sprintf(p, "%s\\*.ASH", MyDocs);
        if (FileDialog(w, FALSE, "Open", "*.ASH", p)) { if (!sh->Dirty && !sh->Path[0]) SLoad(w, p); else OpenShow(p); }
        break; }
    case SM_CLOSE: case SM_EXIT: WinClose(w); break;
    case SM_SAVE: SSave(w, FALSE); break;
    case SM_SAVEAS: SSave(w, TRUE); break;
    case SM_PRINT: {    /* the outline, as text */
        char FAR *t = (char FAR *)OAlloc(14000);
        unsigned n = 0;
        int k;
        char p[96];
        if (!t) break;
        EndEdit(w);
        for (k = 0; k < sh->N && n < 13000; k++) {
            char FAR *q;
            int part;
            n += sprintf(t + n, "%d. ", k + 1);
            for (q = sh->S[k].Title; *q && n < 13900; q++) t[n++] = *q;
            t[n++] = '\n';
            for (part = 0; part < 2; part++) {
                q = part ? sh->S[k].Body2 : sh->S[k].Body;
                if (*q) { t[n++] = ' '; t[n++] = ' '; t[n++] = '-'; t[n++] = ' '; }
                for (; *q && n < 13900; q++) { t[n++] = *q; if (*q == '\n' && q[1]) { t[n++] = ' '; t[n++] = ' '; t[n++] = '-'; t[n++] = ' '; } }
                if (n && t[n - 1] != '\n') t[n++] = '\n';
            }
            t[n++] = '\n';
        }
        _fstrcpy(p, sh->Path);
        OfficePrint(w, p[0] ? BaseName(p) : "this presentation", t, n);
        _ffree(t);
        break; }
    case SM_CUT: case SM_COPY: case SM_PASTE:
        if (sh->Editing) { TbxKey(&sh->T, MkRect(0, 0, 400, 100), Id == SM_CUT ? 24 : Id == SM_COPY ? 3 : 22); Redraw(w); }
        else if (Id != SM_PASTE && sh->Sel >= 10) {
            SHAPE FAR *p = &s->Sh[sh->Sel - 10];
            unsigned n = (unsigned)_fstrlen(p->Text);
            if (Clipboard) _ffree(Clipboard);
            Clipboard = (char FAR *)OAlloc(n + 1);
            if (Clipboard) { _fstrcpy(Clipboard, p->Text); ClipLen = n; }
            if (Id == SM_CUT) { _fmemmove(p, p + 1, (s->NShapes - (sh->Sel - 10) - 1) * sizeof(SHAPE)); s->NShapes--; sh->Sel = PH_NONE; ShChanged(w); }
        }
        break;
    case SM_DELSLIDE:
        EndEdit(w);
        if (sh->N <= 1) { _fmemset(&sh->S[0], 0, sizeof(SLIDE)); sh->S[0].Layout = LY_TITLE; ShChanged(w); break; }
        _fmemmove(&sh->S[sh->Cur], &sh->S[sh->Cur + 1], (sh->N - sh->Cur - 1) * sizeof(SLIDE));
        sh->N--;
        if (sh->Cur >= sh->N) sh->Cur = sh->N - 1;
        sh->Sel = PH_NONE;
        ShChanged(w);
        break;
    case SM_DUPSLIDE:
        if (AddSlide(w, s->Layout, sh->Cur + 1)) { _fmemcpy(&sh->S[sh->Cur], &sh->S[sh->Cur - 1], sizeof(SLIDE)); ShChanged(w); }
        break;
    case SM_VSLIDE: case SM_VOUTLINE: case SM_VSORTER:
        EndEdit(w);
        sh->View = Id == SM_VSLIDE ? V_SLIDE : Id == SM_VOUTLINE ? V_OUTLINE : V_SORTER;
        sh->SorterTop = 0;
        Redraw(w);
        break;
    case SM_VSHOW: SlideShow(w, sh->View == V_SLIDE ? sh->Cur : 0); break;
    case SM_NEWSLIDE: {
        int k = PickDialog(w, "New Slide", FALSE, sh->N == 0 ? LY_TITLE : LY_BULLETS);
        if (k >= 0) { AddSlide(w, k, sh->Cur + 1); sh->View = V_SLIDE; Redraw(w); }
        break; }
    case SM_DATE: {
        char d[40];
        FmtDate(d, TRUE);
        if (sh->Editing) { int i; for (i = 0; d[i]; i++) TbxKey(&sh->T, MkRect(0, 0, 400, 100), (BYTE)d[i]); ShChanged(w); }
        else if (s->NShapes < MAXSHAPES) {
            SHAPE FAR *p = &s->Sh[s->NShapes++];
            _fmemset(p, 0, sizeof(SHAPE));
            p->Type = SH_TEXT; p->X = 400; p->Y = 440; p->W = 220; p->H = 30; p->Fill = C_CLEAR; p->Line = DCols[sh->Design].Text;
            _fstrcpy(p->Text, d);
            ShChanged(w);
        }
        break; }
    case SM_DESIGN: { int k = PickDialog(w, "Apply Design", TRUE, sh->Design); if (k >= 0) { EndEdit(w); sh->Design = k; ShChanged(w); } break; }
    case SM_LAYOUT: { int k = PickDialog(w, "Slide Layout", FALSE, s->Layout); if (k >= 0) { EndEdit(w); s->Layout = (BYTE)k; sh->Sel = PH_NONE; ShChanged(w); } break; }
    case SM_HELP: OfficeHelp(w, "Apex Show"); break;
    case SM_ABOUT: OfficeAbout(w, "Apex Show", ICO_SHOW); break;
    case SM_BOLD: case SM_ITALIC: case SM_UNDER: case SM_LEFT: case SM_CENTRE: case SM_BULLETS: {
        int ph = sh->Sel, bit = Id == SM_BOLD ? ST_BOLD : Id == SM_ITALIC ? ST_ITALIC : Id == SM_UNDER ? ST_UNDER : Id == SM_BULLETS ? 0x20 : 0x10;
        BYTE FAR *st;
        if (ph < 0 || ph >= 10) ph = sh->Editing ? sh->Sel : PH_TITLE;
        if (ph >= 10) break;
        st = ph == PH_TITLE ? &s->TStyle : &s->BStyle;
        if (Id == SM_LEFT) *st |= 0x10;
        else if (Id == SM_CENTRE) *st &= ~0x10;
        else *st ^= bit;
        if (sh->Editing) { int sel = sh->Sel; unsigned c = sh->T.Caret; EndEdit(w); BeginEdit(w, sel); sh->T.Caret = sh->T.Anchor = MIN(c, sh->T.Len); }
        ShChanged(w);
        break; }
    case SM_ARROW: sh->Tool = 0; OfInvalidateBars(w); break;
    case SM_RECT: case SM_OVAL: case SM_LINE: case SM_TEXTBOX:
        EndEdit(w);
        sh->View = V_SLIDE;
        sh->Tool = Id == SM_RECT ? SH_RECT : Id == SM_OVAL ? SH_OVAL : Id == SM_LINE ? SH_LINE : SH_TEXT;
        Redraw(w);
        break;
    case SM_FILL: case SM_TEXTCOL:
        if (sh->Sel >= 10) {
            int c = PickColour(w, MouseX - 40, MouseY + 12);
            if (c >= 0) { if (Id == SM_FILL) s->Sh[sh->Sel - 10].Fill = (BYTE)c; else s->Sh[sh->Sel - 10].Line = (BYTE)c; ShChanged(w); }
        } else MessageBox(w, "Apex Show", "Select a shape first (click one), then choose its colour.", ICO_INFO, MB_OK);
        break;
    case SM_PREV: GoSlide(w, sh->Cur - 1); break;
    case SM_NEXT: GoSlide(w, sh->Cur + 1); break;
    }
}

BOOL ShIsOn(WIN *w, int Id)
{
    SHOW FAR *sh = S(w);
    SLIDE FAR *s = &sh->S[sh->Cur];
    int ph = sh->Sel >= 0 && sh->Sel < 10 ? sh->Sel : PH_TITLE;
    BYTE st = ph == PH_TITLE ? s->TStyle : s->BStyle;
    switch (Id) {
    case SM_BOLD: return (st & ST_BOLD) != 0;
    case SM_ITALIC: return (st & ST_ITALIC) != 0;
    case SM_UNDER: return (st & ST_UNDER) != 0;
    case SM_LEFT: return (st & 0x10) != 0;
    case SM_CENTRE: return !(st & 0x10);
    case SM_BULLETS: return ph != PH_TITLE && !(st & 0x20) && s->Layout != LY_TITLE;
    case SM_ARROW: return sh->Tool == 0;
    case SM_RECT: return sh->Tool == SH_RECT;
    case SM_OVAL: return sh->Tool == SH_OVAL;
    case SM_LINE: return sh->Tool == SH_LINE;
    case SM_TEXTBOX: return sh->Tool == SH_TEXT;
    }
    return FALSE;
}

/* ------------------------------------------------------------------ the keyboard and mouse */
BOOL SKey(WIN *w, int k)
{
    SHOW FAR *sh = S(w);
    SLIDE FAR *s = &sh->S[sh->Cur];
    BYTE ch = (BYTE)(k & 0xFF);
    if (k == 0x3F00) { SCommand(w, SM_VSHOW); return TRUE; }        /* F5 */
    if (ch == 13 && (k >> 8) == 0x32) { SCommand(w, SM_NEWSLIDE); return TRUE; }   /* Ctrl+M */
    if (ch == 14) { SCommand(w, SM_NEW); return TRUE; }
    if (ch == 15) { SCommand(w, SM_OPEN); return TRUE; }
    if (ch == 16) { SCommand(w, SM_PRINT); return TRUE; }
    if (ch == 19) { SCommand(w, SM_SAVE); return TRUE; }
    if (sh->Editing) {
        RECT a = SlideArea(w), pr;
        if (k == K_ESC) { EndEdit(w); return TRUE; }
        if (sh->Sel >= 10) { SHAPE FAR *p = &s->Sh[sh->Sel - 10]; pr = MkRect(p->X, p->Y, p->W, p->H); }
        else PhRect(s->Layout, sh->Sel, &pr);
        if (ch == 2) { SCommand(w, SM_BOLD); return TRUE; }
        if (ch == 9 && (k >> 8) == 0x17) { SCommand(w, SM_ITALIC); return TRUE; }
        if (ch == 21) { SCommand(w, SM_UNDER); return TRUE; }
        if (k == K_TAB) return TRUE;
        if (sh->Sel == PH_TITLE && k == K_ENTER) return TRUE;       /* (a title is one paragraph) */
        if (TbxKey(&sh->T, Scaled(pr, a), k)) {
            RECT b = RectInflate(Scaled(pr, a), 6);         /* (just the box being typed in, from the changed line, and below it for text that spills) */
            sh->Dirty = TRUE;
            b.y += sh->T.DirtyY;
            if (sh->View == V_SLIDE) Invalidate(MkRect(b.x, b.y, b.w, a.y + a.h - b.y + 6)); else OfInvalidateDoc(w);
            return TRUE;
        }
        return FALSE;
    }
    switch (k) {
    case K_PGUP: case K_UP: case K_LEFT: if (sh->View != V_OUTLINE || k == K_PGUP || k == K_UP) GoSlide(w, sh->Cur - 1); return TRUE;
    case K_PGDN: case K_DOWN: case K_RIGHT: GoSlide(w, sh->Cur + 1); return TRUE;
    case K_HOME: GoSlide(w, 0); return TRUE;
    case K_END: GoSlide(w, sh->N - 1); return TRUE;
    case K_DEL:
        if (sh->Sel >= 10) { _fmemmove(&s->Sh[sh->Sel - 10], &s->Sh[sh->Sel - 9], (s->NShapes - (sh->Sel - 10) - 1) * sizeof(SHAPE)); s->NShapes--; sh->Sel = PH_NONE; ShChanged(w); }
        else if (sh->Sel >= 0) { _fstrcpy(PhText(s, sh->Sel), ""); ShChanged(w); }
        else if (sh->View == V_SORTER) SCommand(w, SM_DELSLIDE);
        return TRUE;
    case K_ENTER: if (sh->View != V_SLIDE) { sh->View = V_SLIDE; Redraw(w); } else if (sh->Sel >= 0) BeginEdit(w, sh->Sel); return TRUE;
    }
    if (ch >= 32 && ch != 127 && sh->View == V_SLIDE) {     /* typing: into the selected placeholder, or the title */
        int ph = sh->Sel >= 0 ? sh->Sel : PH_TITLE;
        RECT pr;
        if (ph < 10 && !PhRect(s->Layout, ph, &pr)) return FALSE;
        BeginEdit(w, ph);
        if (sh->Editing) { if (sh->T.Len && ph < 10 && sh->Sel != ph) {} TbxKey(&sh->T, MkRect(0, 0, 500, 100), k); sh->Dirty = TRUE; OfInvalidateDoc(w); }
        return TRUE;
    }
    return FALSE;
}

int HitAt(SHOW FAR *sh, int sx, int sy)      /* slide units: what's there (the shapes on top) */
{
    SLIDE FAR *s = &sh->S[sh->Cur];
    int i, ph;
    for (i = s->NShapes - 1; i >= 0; i--) {
        SHAPE FAR *p = &s->Sh[i];
        int x0 = MIN(p->X, p->X + p->W), y0 = MIN(p->Y, p->Y + p->H), x1 = MAX(p->X, p->X + p->W), y1 = MAX(p->Y, p->Y + p->H);
        if (sx >= x0 - 4 && sx <= x1 + 4 && sy >= y0 - 4 && sy <= y1 + 4) return 10 + i;
    }
    for (ph = PH_TITLE; ph <= PH_BODY2; ph++) { RECT r; if (PhRect(s->Layout, ph, &r) && RectHit(&r, sx, sy)) return ph; }
    return PH_NONE;
}

void ShDocMouse(WIN *w, int Ev, int x, int y)
{
    SHOW FAR *sh = S(w);
    RECT d = OfDoc(w), a = SlideArea(w);
    SLIDE FAR *s = &sh->S[sh->Cur];
    int sx = x + d.x, sy = y + d.y, ux, uy;
    if (Ev == M_MOVE) { CursorSet(sh->Tool ? CUR_CROSS : CUR_ARROW); return; }
    if ((Ev == M_DOWN || Ev == M_DBL) && y >= d.h - 20) {      /* the view buttons */
        int i = (x - 2) / 22;
        if (i == 0) SCommand(w, SM_VSLIDE); else if (i == 1) SCommand(w, SM_VOUTLINE); else if (i == 2) SCommand(w, SM_VSORTER); else if (i == 3) SCommand(w, SM_VSHOW);
        return;
    }
    if ((Ev == M_DOWN || Ev == M_DBL) && x >= d.w - 16) {
        int hit = ScrollbarHit(MkRect(d.x + d.w - 16, d.y, 16, d.h - 20), TRUE, sx, sy, sh->Cur, sh->N, 1);
        if (sh->View == V_SLIDE) { if (hit < 0) GoSlide(w, sh->Cur - 1); else if (hit > 0) GoSlide(w, sh->Cur + 1); }
        else { sh->SorterTop = MAX(0, sh->SorterTop + (hit < 0 ? -1 : 1)); OfInvalidateDoc(w); }
        return;
    }
    if (sh->View == V_SORTER) {
        int k;
        if (Ev != M_DOWN && Ev != M_DBL) return;
        for (k = 0; k < sh->N; k++) {
            RECT r;
            SorterCell(w, k, &r);
            if (RectHit(&r, sx, sy)) { sh->Cur = k; if (Ev == M_DBL) sh->View = V_SLIDE; Redraw(w); return; }
        }
        return;
    }
    if (sh->View == V_OUTLINE) {
        if (Ev == M_DOWN || Ev == M_DBL) {      /* which slide's lines */
            int yy = 8 - sh->SorterTop * 20, k;
            for (k = 0; k < sh->N; k++) {
                char FAR *p;
                int lines = 0, part;
                for (part = 0; part < 2; part++) { p = part ? sh->S[k].Body2 : sh->S[k].Body; if (*p) lines++; for (; *p; p++) if (*p == '\n' && p[1]) lines++; }
                if (y >= yy && y < yy + 24 + lines * 19 + 6) { sh->Cur = k; if (Ev == M_DBL) sh->View = V_SLIDE; Redraw(w); return; }
                yy += 24 + lines * 19 + 6;
            }
        }
        return;
    }
    ux = (int)((long)(sx - a.x) * SW / MAX(1, a.w)); uy = (int)((long)(sy - a.y) * SH / MAX(1, a.h));
    if (sh->DragMode) {
        SHAPE FAR *p = &s->Sh[sh->Sel - 10];
        if (sh->DragMode == 1) { p->X = sh->DX0 + ux - sh->DX; p->Y = sh->DY0 + uy - sh->DY; }
        else { p->W = ux - p->X; p->H = uy - p->Y; }
        if (Ev == M_UP) {
            if (sh->DragMode == 2) {
                if (p->Type != SH_LINE) {   /* (drawn up or left: put the right way round) */
                    if (p->W < 0) { p->X += p->W; p->W = -p->W; }
                    if (p->H < 0) { p->Y += p->H; p->H = -p->H; }
                    if (p->W < 8) p->W = p->Type == SH_TEXT ? 200 : 80;
                    if (p->H < 8) p->H = p->Type == SH_TEXT ? 30 : 60;
                }
                sh->Tool = 0;
                if (p->Type == SH_TEXT) { sh->DragMode = 0; BeginEdit(w, sh->Sel); return; }
            }
            sh->DragMode = 0;
        }
        ShChanged(w);
        return;
    }
    if (Ev == M_DOWN || Ev == M_DBL) {
        int hit;
        if (sh->Tool) {     /* a new shape, drawn from here */
            SHAPE FAR *p;
            if (s->NShapes >= MAXSHAPES) { MessageBox(w, "Apex Show", "A slide can have 8 shapes.", ICO_INFO, MB_OK); sh->Tool = 0; return; }
            EndEdit(w);
            p = &s->Sh[s->NShapes++];
            _fmemset(p, 0, sizeof(SHAPE));
            p->Type = (BYTE)sh->Tool; p->X = ux; p->Y = uy;
            p->Fill = sh->Tool == SH_RECT ? CUBE(3, 4, 5) : sh->Tool == SH_OVAL ? CUBE(5, 5, 2) : C_CLEAR;
            p->Line = sh->Tool == SH_TEXT ? DCols[sh->Design].Text : C_BLACK;
            sh->Sel = 10 + s->NShapes - 1;
            sh->DragMode = 2;
            return;
        }
        hit = HitAt(sh, ux, uy);
        if (sh->Editing && hit == sh->Sel) {
            RECT pr;
            if (hit >= 10) { SHAPE FAR *p = &s->Sh[hit - 10]; pr = MkRect(p->X, p->Y, p->W, p->H); } else PhRect(s->Layout, hit, &pr);
            TbxMouse(&sh->T, Scaled(pr, a), Ev, sx, sy);
            OfInvalidateDoc(w);
            return;
        }
        EndEdit(w);
        sh->Sel = hit;
        if (hit >= 10) {
            SHAPE FAR *p = &s->Sh[hit - 10];
            if (Ev == M_DBL && (p->Type != SH_LINE)) { BeginEdit(w, hit); return; }
            sh->DragMode = 1; sh->DX = ux; sh->DY = uy; sh->DX0 = p->X; sh->DY0 = p->Y;
        } else if (hit >= 0) { BeginEdit(w, hit); return; }
        Redraw(w);
        return;
    }
    if (Ev == M_DRAG && sh->Editing && sh->Sel >= 0) {
        RECT pr;
        if (sh->Sel >= 10) { SHAPE FAR *p = &s->Sh[sh->Sel - 10]; pr = MkRect(p->X, p->Y, p->W, p->H); } else PhRect(s->Layout, sh->Sel, &pr);
        TbxMouse(&sh->T, Scaled(pr, a), Ev, sx, sy);
        OfInvalidateDoc(w);
    }
}

void STimer(WIN *w)
{
    SHOW FAR *sh = S(w);
    BOOL on = ((Ticks() / 9) & 1) == 0;
    if (sh->Editing && on != TbxCaretOn && w == Active && sh->View == V_SLIDE) { TbxCaretOn = on; OfInvalidateDoc(w); }
}

/* ------------------------------------------------------------------ opening and closing */
BOOL SClose(WIN *w)
{
    SHOW FAR *sh = S(w);
    EndEdit(w);
    if (sh->Dirty) {
        char p[96], t[40];
        int r;
        _fstrcpy(p, sh->Path);
        if (p[0]) strcpy(t, BaseName(p)); else sprintf(t, "Presentation%d", sh->Untitled);
        r = AskSaveChanges(w, "Apex Show", t);
        if (!r) return FALSE;
        if (r == 2 && !SSave(w, FALSE)) return FALSE;
    }
    if (ShowWin && (WIN *)ShowWin->Owner == w) WinDestroy(ShowWin);
    return TRUE;
}
void SDestroy(WIN *w) { SHOW FAR *sh = S(w); TbxFree(&sh->T); _ffree(sh->S); _ffree(sh); w->Data = NULL; }

void OpenShow(const char *Path)
{
    SHOW FAR *sh = (SHOW FAR *)OAlloc(sizeof(SHOW));
    WIN *w;
    static int at;
    if (!sh) goto nomem;
    _fmemset(sh, 0, sizeof(SHOW));
    sh->S = (SLIDE FAR *)OAlloc(sizeof(SLIDE) * MAXSLIDES);
    if (!sh->S) { _ffree(sh); goto nomem; }
    _fmemset(sh->S, 0, sizeof(SLIDE) * MAXSLIDES);
    sh->N = 1; sh->S[0].Layout = LY_TITLE; sh->Sel = PH_NONE;
    at = (at + 1) % 5;
    w = WinCreate("Apex Show", ICO_SHOW, 30 + at * 22, 18 + at * 22, MIN(ScreenW - 50, 640), MIN(WorkArea.h - 30, 500), WS_NORMAL);
    if (!w) { _ffree(sh->S); _ffree(sh); return; }
    w->Menu = SMenu;
    WinLayout(w);
    sh->F.Bar[0] = SBar1; sh->F.Bar[1] = SBar2; sh->F.NBars = 2; sh->F.Status = TRUE;
    sh->F.IsOn = ShIsOn; sh->F.DocPaint = ShDocPaint; sh->F.DocMouse = ShDocMouse; sh->F.StatusPaint = ShStatusPaint; sh->F.AppTimer = STimer;
    sh->Untitled = ++UntitledN;
    OfInit(w, &sh->F);
    w->Command = SCommand; w->Key = SKey; w->Close = SClose; w->Destroy = SDestroy; w->Resized = InvalidateWin;
    w->MinW = 360; w->MinH = 280;
    w->Focus = -1;
    STitle(w);
    if (!ExtPresent) SShow[1].Text = NULL;          /* (the reminder: Apex Office 97 Extensions') */
    WinShow(w);
    if (Path) { SLoad(w, Path); return; }
    Flush();
    switch (StartDialog(w)) {
    case 0: if (!AutoContent(w)) break; Redraw(w); break;
    case 1: { int k = PickDialog(w, "New Presentation", TRUE, 1); if (k >= 0) sh->Design = k; Redraw(w); break; }
    case 3: SCommand(w, SM_OPEN); break;
    case 2: { int k = PickDialog(w, "New Slide", FALSE, LY_TITLE); if (k >= 0) sh->S[0].Layout = (BYTE)k; Redraw(w); break; }
    }
    sh->Dirty = FALSE;
    return;
nomem:
    MessageBox(NULL, "Apex Show", "There isn't enough memory to open another presentation.", ICO_ERROR, MB_OK);
}

/* a presentation's first slide (Office Manager's preview) */
BOOL ShowPeek(const char *Path, char *Title, char *Body, int *Design, int *Slides)
{
    FILE *f = fopen(Path, "rb");
    char sig[4];
    WORD n, d;
    static SLIDE s;
    if (!f) return FALSE;
    if (fread(sig, 1, 4, f) != 4 || memcmp(sig, "ASH1", 4) || fread(&n, 2, 1, f) != 1 || fread(&d, 2, 1, f) != 1 || fread(&s, sizeof(SLIDE), 1, f) != 1) { fclose(f); return FALSE; }
    fclose(f);
    strncpy(Title, s.Title, 79); Title[79] = 0;
    strncpy(Body, s.Body, 199); Body[199] = 0;
    *Design = d < NDESIGNS ? d : 0; *Slides = n;
    return TRUE;
}
