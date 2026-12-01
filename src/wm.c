/*
 * wm.c - Apex97's window manager: the window stack, painting (top window first, each pixel
 * once), the mouse and keyboard, menus, controls and dialogs.
 */
#include "wm.h"
#include <malloc.h>
#include <direct.h>
#include <ctype.h>

WIN *Wins[MAXWIN];
int NWins;
WIN *Active, *DesktopWin, *TaskbarWin, *OpenMenu;
BOOL Quit;
RECT WorkArea;
void (*ShellHook)(int Key);
void (*TaskbarChanged)(void);

static WIN *Modal[8];
static int NModal;
static int ModalResult;
static WIN *MenuBarWin;     /* the window whose menu bar has a menu open */
static int MenuBarIndex = -1;
static int DefaultCursor = CUR_ARROW;

/* ------------------------------------------------------------------ the window stack */
static int Layer(WIN *w)
{
    if (w->Flags & WS_DESKTOP) return 0;
    if (w->Flags & WS_POPUP) return 3;
    if (w->Flags & WS_TOPMOST) return 2;
    return 1;
}

static int IndexOf(WIN *w)
{
    int i;
    for (i = 0; i < NWins; i++) if (Wins[i] == w) return i;
    return -1;
}

static BOOL Exists(WIN *w) { return IndexOf(w) >= 0; }
BOOL WinExists(WIN *w) { return IndexOf(w) >= 0; }
static BOOL Shown(WIN *w) { return w->Visible && !w->Minimized; }

static void Insert(WIN *w)
{
    int at = NWins, i;
    while (at > 0 && Layer(Wins[at - 1]) > Layer(w)) at--;
    for (i = NWins; i > at; i--) Wins[i] = Wins[i - 1];
    Wins[at] = w;
    NWins++;
}

static void Remove(WIN *w)
{
    int i = IndexOf(w);
    if (i < 0) return;
    for (; i < NWins - 1; i++) Wins[i] = Wins[i + 1];
    NWins--;
}

static int CaptionH(WIN *w) { return (w->Flags & WS_TOOL) ? 13 : CAPTION; }

void WinLayout(WIN *w)
{
    int top = 0, f = (w->Flags & (WS_CAPTION | WS_SIZE | WS_DIALOG)) ? FRAME : 0;
    if (w->Flags & WS_POPUP) f = 0;
    if (w->Flags & WS_CAPTION) top += CaptionH(w);
    if (w->Menu) top += MENUH;
    w->Client = MkRect(w->R.x + f, w->R.y + f + top, w->R.w - 2 * f, w->R.h - 2 * f - top);
}

WIN *WinCreate(const char *Title, int Icon, int x, int y, int ww, int hh, int Flags)
{
    WIN *w;
    if (NWins >= MAXWIN) return NULL;
    w = (WIN *)calloc(1, sizeof(WIN));
    if (!w) return NULL;
    strncpy(w->Title, Title ? Title : "", sizeof(w->Title) - 1);
    w->Icon = Icon; w->Flags = Flags;
    w->R = MkRect(x, y, ww, hh);
    w->MinW = 120; w->MinH = 60;
    w->Focus = -1;
    w->Hot = -1;
    WinLayout(w);
    return w;
}

/* a window whose layer changed (its flags): moved to it */
void WinRelayer(WIN *w) { if (Exists(w)) { Remove(w); Insert(w); InvalidateWin(w); } }

void WinShow(WIN *w)
{
    if (!Exists(w)) Insert(w);
    w->Visible = TRUE;
    WinLayout(w);
    InvalidateWin(w);
    if (!(w->Flags & (WS_POPUP | WS_DESKTOP | WS_TOPMOST))) WinActivate(w);
    if (TaskbarChanged) TaskbarChanged();
}

void WinCenter(WIN *w)
{
    w->R.x = (ScreenW - w->R.w) / 2;
    w->R.y = (WorkArea.h - w->R.h) / 2;
    if (w->R.y < 0) w->R.y = 0;
    WinLayout(w);
}

void InvalidateWin(WIN *w) { Invalidate(w->R); }
void InvalidateClient(WIN *w, int x, int y, int ww, int hh) { Invalidate(MkRect(w->Client.x + x, w->Client.y + y, ww, hh)); }

static WIN *TopNormal(void)
{
    int i;
    for (i = NWins - 1; i >= 0; i--) {
        WIN *w = Wins[i];
        if (Shown(w) && Layer(w) == 1) return w;
    }
    return NULL;
}

void WinActivate(WIN *w)
{
    WIN *old = Active;
    if (w && (w->Flags & (WS_POPUP | WS_DESKTOP | WS_TOPMOST))) return;
    if (w && IndexOf(w) >= 0) {
        int i = IndexOf(w);
        /* to the top of its layer */
        if (i < NWins - 1 && Layer(Wins[i + 1]) == Layer(w)) { Remove(w); Insert(w); InvalidateWin(w); }
    }
    Active = w;
    if (old != w) {
        if (old && Exists(old)) InvalidateWin(old);
        if (w) InvalidateWin(w);
        if (TaskbarChanged) TaskbarChanged();
    }
}

/* (the mouse's state: here, as a closed window has to be let go of) */
enum { DRAG_NONE, DRAG_MOVE, DRAG_SIZE };
static int DragMode, DragEdges, DragDX, DragDY;
static RECT DragRect;
static WIN *DragWin, *Capture;
static int OldButtons;
static DWORD LastClick;
static int LastX, LastY;
static WIN *LastClickWin;
static int PressedButton = -1;   /* the caption button held down: 0 close, 1 min, 2 max */
static WIN *PressedWin;

void WinDestroy(WIN *w)
{
    int i;
    if (!Exists(w)) return;
    if (w == DimUnder) DimUnder = NULL;
    if (w == OpenMenu || (OpenMenu && w->Owner == OpenMenu->Owner && (w->Flags & WS_POPUP))) { /* nothing */ }
    if (OpenMenu && OpenMenu->Owner == w) CloseMenus();
    if (NModal && Modal[NModal - 1] == w) ModalResult = w->Result;
    InvalidateWin(w);
    Remove(w);
    if (Capture == w) Capture = NULL;
    if (PressedWin == w) PressedWin = NULL;
    if (LastClickWin == w) LastClickWin = NULL;
    if (DragWin == w) DragMode = DRAG_NONE, DragWin = NULL;
    CrashWhat = "closing"; CrashWin = w->Title;
    if (w->Destroy) w->Destroy(w);
    for (i = 0; i < w->NCtrl; i++) {
        if (w->Ctrl[i].Type == CT_EDIT && w->Ctrl[i].Buf) free(w->Ctrl[i].Buf);
        if (w->Ctrl[i].Long) free(w->Ctrl[i].Long);
    }
    if (Active == w) {
        Active = NULL;
        if (w->Owner && Exists(w->Owner) && !(w->Owner->Flags & (WS_POPUP | WS_TOPMOST | WS_DESKTOP))) WinActivate(w->Owner);
        else WinActivate(TopNormal());
    }
    if (w->Ctrl) free(w->Ctrl);
    free(w);
    if (TaskbarChanged) TaskbarChanged();
}

void WinClose(WIN *w)
{
    CrashWhat = "closing"; CrashWin = w->Title;
    if (w->Close && !w->Close(w)) return;
    WinDestroy(w);
}

void WinMove(WIN *w, int x, int y, int ww, int hh)
{
    RECT old = w->R;
    if (ww < w->MinW) ww = w->MinW;
    if (hh < w->MinH) hh = w->MinH;
    w->R = MkRect(x, y, ww, hh);
    WinLayout(w);
    Invalidate(old);
    InvalidateWin(w);
    if ((old.w != ww || old.h != hh) && w->Resized) w->Resized(w);
}

void WinMinimize(WIN *w)
{
    w->Minimized = TRUE;
    InvalidateWin(w);
    if (Active == w) { Active = NULL; WinActivate(TopNormal()); }
    if (TaskbarChanged) TaskbarChanged();
}

void WinRestore(WIN *w)
{
    w->Minimized = FALSE;
    InvalidateWin(w);
    WinActivate(w);
}

void WinMaximize(WIN *w, BOOL On)
{
    if (On == w->Maximized) return;
    if (On) {
        w->Restore = w->R;
        w->Maximized = TRUE;
        WinMove(w, WorkArea.x - FRAME, WorkArea.y - FRAME, WorkArea.w + 2 * FRAME, WorkArea.h + 2 * FRAME);
    } else {
        w->Maximized = FALSE;
        WinMove(w, w->Restore.x, w->Restore.y, w->Restore.w, w->Restore.h);
    }
}

void WinSetTitle(WIN *w, const char *Title)
{
    strncpy(w->Title, Title, sizeof(w->Title) - 1);
    w->Title[sizeof(w->Title) - 1] = 0;
    Invalidate(MkRect(w->R.x, w->R.y, w->R.w, FRAME + CAPTION));
    if (TaskbarChanged) TaskbarChanged();
}

/* ------------------------------------------------------------------ painting */
static RECT Dirty[16];
static int NDirty;

void Invalidate(RECT r)
{
    int i;
    RECT s = MkRect(0, 0, ScreenW, ScreenH);
    if (!RectAnd(&r, &r, &s)) return;
    for (i = 0; i < NDirty; i++) {
        RECT u;
        if (RectOverlap(&Dirty[i], &r)) {
            u = RectUnion(&Dirty[i], &r);
            /* merging two far-apart pieces would repaint a lot: only if it's not much bigger */
            if ((long)u.w * u.h <= (long)Dirty[i].w * Dirty[i].h + (long)r.w * r.h + 4000L) { Dirty[i] = u; return; }
        }
    }
    if (NDirty < 16) { Dirty[NDirty++] = r; return; }
    for (i = 1; i < NDirty; i++) Dirty[0] = RectUnion(&Dirty[0], &Dirty[i]);
    Dirty[0] = RectUnion(&Dirty[0], &r);
    NDirty = 1;
}

/* a minus b: up to four pieces */
static int Subtract(RECT a, RECT b, RECT *out)
{
    RECT i;
    int n = 0;
    if (!RectAnd(&i, &a, &b)) { out[0] = a; return 1; }
    if (i.y > a.y) out[n++] = MkRect(a.x, a.y, a.w, i.y - a.y);
    if (i.y + i.h < a.y + a.h) out[n++] = MkRect(a.x, i.y + i.h, a.w, a.y + a.h - i.y - i.h);
    if (i.x > a.x) out[n++] = MkRect(a.x, i.y, i.x - a.x, i.h);
    if (i.x + i.w < a.x + a.w) out[n++] = MkRect(i.x + i.w, i.y, a.x + a.w - i.x - i.w, i.h);
    return n;
}

static void CaptionButton(int x, int y, int Kind, BOOL Pressed, BOOL Grey)
{
    int cx;
    BYTE c = Grey ? Sc.Shadow : C_BLACK;
    FillRect(x, y, 16, 14, Sc.Face);
    Bevel(x, y, 16, 14, Pressed);
    if (Pressed) { x++; y++; }
    cx = x + 4;
    switch (Kind) {
    case 0:     /* close: an X */
        { int i;
          for (i = 0; i < 7; i++) {
              PutPixel(cx + i, y + 3 + i, c); PutPixel(cx + i + 1, y + 3 + i, c);
              PutPixel(cx + 6 - i, y + 3 + i, c); PutPixel(cx + 7 - i, y + 3 + i, c);
          } }
        break;
    case 1: FillRect(cx, y + 9, 6, 2, c); break;                         /* minimize */
    case 2: FrameRect(cx - 1, y + 2, 9, 9, c); HLine(cx - 1, y + 3, 9, c); break;   /* maximize */
    case 3: FrameRect(cx + 1, y + 2, 6, 5, c); HLine(cx + 1, y + 3, 6, c);       /* restore */
            FillRect(cx - 1, y + 5, 6, 5, Sc.Face); FrameRect(cx - 1, y + 5, 6, 5, c); HLine(cx - 1, y + 6, 6, c); break;
    }
}


static RECT ButtonRect(WIN *w, int Kind)
{
    int ch = CaptionH(w), bw = ch == CAPTION ? 16 : 12, bh = ch == CAPTION ? 14 : 10;
    int y = w->R.y + FRAME + (ch - 1 - bh) / 2, right = w->R.x + w->R.w - FRAME - 2;
    if (Kind == 0) return MkRect(right - bw, y, bw, bh);
    if (Kind == 2) return MkRect(right - bw - 2 - bw, y, bw, bh);
    return MkRect(right - bw - 2 - bw - bw, y, bw, bh);
}

static void DrawMenuBar(WIN *w)
{
    int i, x = w->R.x + FRAME + 6, y = w->R.y + FRAME + ((w->Flags & WS_CAPTION) ? CaptionH(w) : 0);
    FillRect(w->R.x + FRAME, y, w->R.w - 2 * FRAME, MENUH, Sc.Menu);
    for (i = 0; w->Menu[i].Title; i++) {
        int tw = TextWidth(&FontUi, w->Menu[i].Title) - (strchr(w->Menu[i].Title, '&') ? FontUi.Width['&'] : 0);
        BOOL open = MenuBarWin == w && MenuBarIndex == i;
        if (open) { FillRect(x - 6, y + 1, tw + 12, MENUH - 2, Sc.Highlight); }
        DrawUnderline(&FontUi, x, y + 3, w->Menu[i].Title, open ? Sc.HighlightText : Sc.MenuText);
        x += tw + 12;
    }
}

static int MenuBarHit(WIN *w, int mx, int my, int *Left)
{
    int i, x = w->R.x + FRAME, y = w->R.y + FRAME + ((w->Flags & WS_CAPTION) ? CaptionH(w) : 0);
    if (!w->Menu || my < y || my >= y + MENUH) return -1;
    for (i = 0; w->Menu[i].Title; i++) {
        int tw = TextWidth(&FontUi, w->Menu[i].Title) - (strchr(w->Menu[i].Title, '&') ? FontUi.Width['&'] : 0) + 12;
        if (mx >= x && mx < x + tw) { if (Left) *Left = x; return i; }
        x += tw;
    }
    return -1;
}

static void DrawFrame(WIN *w)
{
    RECT r = w->R;
    if (w->Flags & WS_POPUP) return;
    if ((w->Flags & (WS_CAPTION | WS_SIZE | WS_DIALOG)) && !(Clip.x >= r.x + FRAME && Clip.x + Clip.w <= r.x + r.w - FRAME && Clip.y >= r.y + FRAME && Clip.y + Clip.h <= r.y + r.h - FRAME)) {
        Bevel(r.x, r.y, r.w, r.h, FALSE);
        FrameRect(r.x + 2, r.y + 2, r.w - 4, r.h - 4, Sc.Face);
        FrameRect(r.x + 3, r.y + 3, r.w - 6, r.h - 6, Sc.Face);
    }
    if ((w->Flags & WS_CAPTION) && Clip.y < r.y + FRAME + CaptionH(w) && Clip.y + Clip.h > r.y + FRAME) {
        BOOL on = w == Active || (NModal && Modal[NModal - 1] == w);
        int ch = CaptionH(w), cx = r.x + FRAME, cy = r.y + FRAME, cw = r.w - 2 * FRAME, tx = cx + 3;
        BYTE bg = on ? Sc.Title : Sc.InactiveTitle, fg = on ? Sc.TitleText : Sc.InactiveText;
        int k;
        /* a two-band caption: the colour, fading a little to the right */
        FillRect(cx, cy, cw, ch - 1, bg);
        FillRect(cx + cw * 3 / 4, cy, cw - cw * 3 / 4, ch - 1, on ? Sc.TitleRight : Sc.InactiveRight);
        for (k = 0; k < 6; k++) {       /* a dithered seam between the two */
            int x = cx + cw * 3 / 4 - 6 + k, y;
            for (y = cy + (k & 1); y < cy + ch - 1; y += 2) PutPixel(x, y, on ? Sc.TitleRight : Sc.InactiveRight);
        }
        HLine(cx, cy + ch - 1, cw, Sc.Face);
        if (w->Icon >= 0 && ch == CAPTION) { DrawPic(&Icon16[w->Icon], cx + 1, cy + 1); tx = cx + 20; }
        DrawTextFit(&FontBold, tx, cy + (ch - 1 - FontBold.Height) / 2, w->Title, fg, cw - (tx - cx) - 56);
        if (w->Flags & WS_CLOSEBOX) { RECT b = ButtonRect(w, 0); CaptionButton(b.x, b.y, 0, PressedWin == w && PressedButton == 0, FALSE); }
        if (w->Flags & (WS_MAXBOX | WS_MINBOX)) {
            RECT b = ButtonRect(w, 2);
            CaptionButton(b.x, b.y, w->Maximized ? 3 : 2, PressedWin == w && PressedButton == 2, !(w->Flags & WS_MAXBOX));
            b = ButtonRect(w, 1);
            CaptionButton(b.x, b.y, 1, PressedWin == w && PressedButton == 1, !(w->Flags & WS_MINBOX));
        }
    }
    if (w->Menu) {
        int my = r.y + FRAME + ((w->Flags & WS_CAPTION) ? CaptionH(w) : 0);
        if (Clip.y < my + MENUH && Clip.y + Clip.h > my) DrawMenuBar(w);
    }
}

static void PaintWindowPart(WIN *w, RECT part)
{
    RECT c;
    int i;
    SetClip(part);
    DrawFrame(w);
    if (!RectAnd(&c, &w->Client, &part)) return;
    SetClip(c);
    CrashWhat = "drawing"; CrashWin = w->Title;
    if (w->Paint) w->Paint(w);
    else FillRect(w->Client.x, w->Client.y, w->Client.w, w->Client.h, Sc.Face);
    for (i = 0; i < w->NCtrl; i++) {
        CTRL *k = &w->Ctrl[i];
        RECT r = MkRect(w->Client.x + k->R.x - 2, w->Client.y + k->R.y - 2, k->R.w + 4, k->R.h + 4);
        if ((k->Flags & CF_HIDDEN) || !RectOverlap(&r, &c)) continue;       /* (only those in the piece being painted) */
        SetClip(c);
        DrawCtrl(w, k);
    }
}

/* the screen darkened behind a window (Shut Down): every other pixel black, as Windows 95 did it */
BOOL Dimmed;
WIN *DimUnder;
void DimRect(RECT r)
{
    static BYTE row[1288];
    int x, y;
    if (r.w > 1280) r.w = 1280;
    SetClip(r);
    for (y = r.y; y < r.y + r.h; y++) {
        for (x = 0; x < r.w; x++) row[x] = ((r.x + x + y) & 1) ? C_BLACK : C_CLEAR;
        BlitRow(r.x, y, r.w, (BYTE FAR *)row, TRUE);
    }
}
/* not darkened: the window it's behind (and what opened over it), menus; once that's gone, dialogs */
static BOOL Undimmed(int i)
{
    WIN *w = Wins[i];
    int d;
    if (w->Flags & WS_POPUP) return TRUE;
    if (!DimUnder) return (w->Flags & WS_DIALOG) != 0;
    d = IndexOf(DimUnder);
    return d >= 0 && i >= d && !(w->Flags & WS_TOPMOST);
}

static void PaintRegion(RECT R)
{
    static RECT a[80], b[80];
    int n = 1, i, k;
    a[0] = R;
    for (i = NWins - 1; i >= 0 && n > 0; i--) {
        WIN *w = Wins[i];
        int m = 0;
        BOOL dim;
        if (!Shown(w)) continue;
        dim = Dimmed && !Undimmed(i);
        for (k = 0; k < n; k++) {
            RECT p;
            if (RectAnd(&p, &a[k], &w->R)) {
                PaintWindowPart(w, p);
                if (dim) DimRect(p);
                if (m < 72) m += Subtract(a[k], w->R, b + m);
            } else if (m < 79) b[m++] = a[k];
        }
        memcpy(a, b, m * sizeof(RECT));
        n = m;
    }
    for (k = 0; k < n; k++) { SetClip(a[k]); FillRect(a[k].x, a[k].y, a[k].w, a[k].h, Sc.Desktop); if (Dimmed) DimRect(a[k]); }
}

/* each piece to be painted, a strip at a time off the screen, then onto it: nothing is seen half-drawn
   (with no memory for the strip, straight onto the screen, the pointer out of the way) */
BOOL PaintDirect;               /* (a test: paint straight onto the screen) */
void Flush(void)
{
    if (!NDirty) return;
    PaintCount++;
    if (!PaintDirect && OffAlloc()) {
        while (NDirty) {
            RECT r = Dirty[--NDirty];
            int rows = OffRows(r.w), y;
            if (rows < 1) { CursorHide(); PaintRegion(r); CursorShow(); continue; }
            for (y = r.y; y < r.y + r.h; y += rows) {
                RECT band = MkRect(r.x, y, r.w, MIN(rows, r.y + r.h - y));
                OffBegin(band);
                PaintRegion(band);
                OffEnd();
                CrashAlive();
            }
        }
        SetClip(MkRect(0, 0, ScreenW, ScreenH));
        return;
    }
    CursorHide();
    while (NDirty) {
        RECT r = Dirty[--NDirty];
        PaintRegion(r);
    }
    SetClip(MkRect(0, 0, ScreenW, ScreenH));
    CursorShow();
}

/* ------------------------------------------------------------------ controls */
int CtrlPage;

/* a tabbed dialog: tab Page's controls shown, the others' hidden (and the focus off them) */
void TabsShow(WIN *w, int Page)
{
    int i;
    for (i = 0; i < w->NCtrl; i++) {
        CTRL *c = &w->Ctrl[i];
        if (!c->Page) continue;
        if (c->Page == Page) c->Flags &= ~CF_HIDDEN; else c->Flags |= CF_HIDDEN;
    }
    if (w->Focus >= 0 && w->Focus < w->NCtrl && (w->Ctrl[w->Focus].Flags & CF_HIDDEN)) w->Focus = -1;
    InvalidateWin(w);
}

CTRL *AddCtrl(WIN *w, int Type, int Id, int x, int y, int ww, int hh, const char *Text)
{
    static CTRL spare;          /* (one too many: somewhere harmless to put it, not a NULL to write through) */
    CTRL *c;
    if (!w->Ctrl) w->Ctrl = (CTRL *)calloc(MAXCTRL, sizeof(CTRL));
    c = w->Ctrl && w->NCtrl < MAXCTRL ? &w->Ctrl[w->NCtrl++] : &spare;
    memset(c, 0, sizeof(*c));
    c->Type = Type; c->Id = Id; c->R = MkRect(x, y, ww, hh);
    c->Page = CtrlPage;
    strncpy(c->Text, Text ? Text : "", sizeof(c->Text) - 1);
    if (Text && strlen(Text) >= sizeof(c->Text)) c->Long = strdup(Text);
    c->SelFrom = -1;
    if (Type == CT_EDIT) {
        c->BufLen = 128;
        c->Buf = (char *)calloc(1, c->BufLen + 1);
        if (Text) EditSet(c, Text);
    }
    if (Type == CT_LIST || Type == CT_COMBO) c->Value = -1;
    if (w->Focus < 0 && (Type == CT_EDIT || Type == CT_LIST || Type == CT_BUTTON)) w->Focus = w->NCtrl - 1;
    return c;
}

CTRL *FindCtrl(WIN *w, int Id)
{
    int i;
    for (i = 0; i < w->NCtrl; i++) if (w->Ctrl[i].Id == Id) return &w->Ctrl[i];
    return NULL;
}

void CtrlInvalidate(WIN *w, CTRL *c) { InvalidateClient(w, c->R.x - 2, c->R.y - 2, c->R.w + 4, c->R.h + 4); }

void CtrlSetText(WIN *w, int Id, const char *Text)
{
    CTRL *c = FindCtrl(w, Id);
    if (!c) return;
    if (c->Type == CT_EDIT) EditSet(c, Text);
    else {
        strncpy(c->Text, Text, sizeof(c->Text) - 1); c->Text[sizeof(c->Text) - 1] = 0;
        if (c->Long) { free(c->Long); c->Long = NULL; }
        if (strlen(Text) >= sizeof(c->Text)) c->Long = strdup(Text);
    }
    CtrlInvalidate(w, c);
}

void EditSet(CTRL *c, const char *Text)
{
    if (!c->Buf) return;
    strncpy(c->Buf, Text, c->BufLen);
    c->Buf[c->BufLen] = 0;
    c->Caret = (int)strlen(c->Buf);
    c->Scroll = 0;
    c->SelFrom = -1;
}

void DrawSunken(RECT r, BYTE Fill)
{
    FillRect(r.x + 2, r.y + 2, r.w - 4, r.h - 4, Fill);
    Bevel(r.x, r.y, r.w, r.h, TRUE);
}

void DrawButton(RECT r, const char *Text, BOOL Pressed, BOOL Default, BOOL Focus, BOOL Grey)
{
    int off = Pressed ? 1 : 0, tw = TextWidth(&FontUi, Text) - (strchr(Text, '&') ? FontUi.Width['&'] : 0);
    FillRect(r.x, r.y, r.w, r.h, Sc.Face);
    if (Default) { FrameRect(r.x, r.y, r.w, r.h, C_BLACK); r = RectInflate(r, -1); }
    if (Pressed && Default) FrameRect(r.x, r.y, r.w, r.h, Sc.Shadow);
    else Bevel(r.x, r.y, r.w, r.h, Pressed);
    if (Grey) {
        DrawUnderline(&FontUi, r.x + (r.w - tw) / 2 + 1, r.y + (r.h - FontUi.Height) / 2 + 1, Text, Sc.Light);
        DrawUnderline(&FontUi, r.x + (r.w - tw) / 2, r.y + (r.h - FontUi.Height) / 2, Text, Sc.Shadow);
    } else DrawUnderline(&FontUi, r.x + (r.w - tw) / 2 + off, r.y + (r.h - FontUi.Height) / 2 + off, Text, Sc.Text);
    if (Focus) DotFrame(r.x + 3, r.y + 3, r.w - 6, r.h - 6, Sc.Text);
}

void DrawCheck(int x, int y, BOOL On, BOOL Radio, BOOL Grey)
{
    if (Radio) {
        static const char *ring[12] = { "....SSSS....", "..SSDDDDSS..", ".SDD....DDL.", ".SD......FL.", "SD........FL", "SD........FL",
                                       "SD........FL", "SD........FL", ".SD......FL.", ".SFF....FFL.", "..LLFFFFLL..", "....LLLL...." };
        int i, j;
        for (j = 0; j < 12; j++)
            for (i = 0; i < 12; i++) {
                char p = ring[j][i];
                BYTE c = p == 'S' ? Sc.Shadow : p == 'D' ? Sc.Dark : p == 'L' ? Sc.Light : p == 'F' ? Sc.Face : (Grey ? Sc.Face : Sc.Window);
                if (p == '.' && (i < 2 || i > 9 || j < 2 || j > 9) && !((i >= 2 && i <= 9) && (j >= 1 && j <= 10)) && !((j >= 2 && j <= 9) && (i >= 1 && i <= 10))) continue;
                PutPixel(x + i, y + j, c);
            }
        if (On) { FillRect(x + 4, y + 5, 4, 2, Sc.WindowText); FillRect(x + 5, y + 4, 2, 4, Sc.WindowText); }
    } else {
        int i;
        FillRect(x + 2, y + 2, 9, 9, Grey ? Sc.Face : Sc.Window);
        Bevel(x, y, 13, 13, TRUE);
        if (On) for (i = 0; i < 7; i++) {
            int yy = i < 3 ? 5 + i : 7 - (i - 2) + 2;
            yy = i < 3 ? y + 5 + i : y + 7 - (i - 3) + 1;
            FillRect(x + 3 + i, yy - 1, 1, 3, Grey ? Sc.Shadow : Sc.WindowText);
        }
    }
}

void DrawScrollbar(RECT r, BOOL Vertical, long Pos, long Range, long Page)
{
    int len = Vertical ? r.h : r.w, bs = 16, track = len - 2 * bs, thumb, at, i;
    FillRect(r.x, r.y, r.w, r.h, Sc.Face);
    /* the dithered track */
    {   /* a row at a time (the pattern is the same both ways: a checkerboard) */
        static BYTE row[1288];
        int j, k;
        for (j = 0; j < r.h; j++) {
            for (k = 0; k < r.w && k < 1280; k++) row[k] = ((j + k) & 1) ? C_CLEAR : Sc.Light;
            BlitRow(r.x, r.y + j, MIN(r.w, 1280), (BYTE FAR *)row, TRUE);
        }
        (void)i;
    }
    /* the arrows */
    for (i = 0; i < 2; i++) {
        int bx = Vertical ? r.x : (i ? r.x + r.w - bs : r.x), by = Vertical ? (i ? r.y + r.h - bs : r.y) : r.y, k;
        FillRect(bx, by, Vertical ? r.w : bs, Vertical ? bs : r.h, Sc.Face);
        Bevel(bx, by, Vertical ? r.w : bs, Vertical ? bs : r.h, FALSE);
        for (k = 0; k < 4; k++) {
            if (Vertical) HLine(bx + r.w / 2 - k, i ? by + 6 + 3 - k : by + 6 + k, 2 * k + 1, Range > Page ? Sc.Text : Sc.Shadow);
            else VLine(i ? bx + 6 + 3 - k : bx + 6 + k, by + r.h / 2 - k, 2 * k + 1, Range > Page ? Sc.Text : Sc.Shadow);
        }
    }
    if (Range <= Page || track < 8) return;
    thumb = (int)(track * Page / Range);
    if (thumb < 8) thumb = 8;
    at = (int)((long)(track - thumb) * Pos / (Range - Page));
    if (Vertical) { FillRect(r.x, r.y + bs + at, r.w, thumb, Sc.Face); Bevel(r.x, r.y + bs + at, r.w, thumb, FALSE); }
    else { FillRect(r.x + bs + at, r.y, thumb, r.h, Sc.Face); Bevel(r.x + bs + at, r.y, thumb, r.h, FALSE); }
}

int ScrollbarHit(RECT r, BOOL Vertical, int x, int y, long Pos, long Range, long Page)
{
    int len = Vertical ? r.h : r.w, bs = 16, track = len - 2 * bs, thumb, at, p = Vertical ? y - r.y : x - r.x;
    if (!RectHit(&r, x, y)) return 0;
    if (p < bs) return -1;
    if (p >= len - bs) return 1;
    if (Range <= Page) return 0;
    thumb = (int)(track * Page / Range);
    if (thumb < 8) thumb = 8;
    at = bs + (int)((long)(track - thumb) * Pos / (Range - Page));
    if (p < at) return -2;
    if (p >= at + thumb) return 2;
    return 3;
}

static BOOL CaretOn = TRUE;

static void DrawEdit(WIN *w, CTRL *c, RECT r)
{
    int tx, i, n;
    char shown[130];
    BOOL focus = w->Focus >= 0 && &w->Ctrl[w->Focus] == c && (w == Active || (NModal && Modal[NModal - 1] == w));
    BOOL grey = (c->Flags & CF_GREY) != 0;
    DrawSunken(r, grey ? Sc.Face : Sc.Window);
    n = (int)strlen(c->Buf);
    for (i = 0; i < n && i < 128; i++) shown[i] = (c->Flags & CF_PASSWORD) ? '*' : c->Buf[i];
    shown[i] = 0;
    /* keep the caret in view */
    if (c->Caret < c->Scroll) c->Scroll = c->Caret;
    while (c->Scroll < c->Caret && TextWidthN(&FontUi, shown + c->Scroll, c->Caret - c->Scroll) > r.w - 8) c->Scroll++;
    tx = r.x + 4;
    {
        RECT keep = Clip, in = MkRect(r.x + 2, r.y + 2, r.w - 4, r.h - 4), cl;
        if (RectAnd(&cl, &keep, &in)) {
            SetClip(cl);
            if (c->SelFrom >= 0 && c->SelFrom != c->Caret && focus) {
                int a = MIN(c->SelFrom, c->Caret), b = MAX(c->SelFrom, c->Caret);
                int ax = tx + TextWidthN(&FontUi, shown + c->Scroll, MAX(a - c->Scroll, 0)), bx = tx + TextWidthN(&FontUi, shown + c->Scroll, b - c->Scroll);
                FillRect(ax, r.y + 3, bx - ax, r.h - 6, Sc.Highlight);
                DrawText(&FontUi, tx, r.y + (r.h - FontUi.Height) / 2, shown + c->Scroll, grey ? Sc.Shadow : Sc.WindowText);
                SetClip(MkRect(ax, r.y, bx - ax, r.h)); RectAnd(&Clip, &Clip, &cl);
                DrawText(&FontUi, tx, r.y + (r.h - FontUi.Height) / 2, shown + c->Scroll, Sc.HighlightText);
                SetClip(cl);
            } else DrawText(&FontUi, tx, r.y + (r.h - FontUi.Height) / 2, shown + c->Scroll, grey ? Sc.Shadow : Sc.WindowText);
            if (focus && CaretOn) VLine(tx + TextWidthN(&FontUi, shown + c->Scroll, c->Caret - c->Scroll), r.y + 3, r.h - 6, Sc.WindowText);
        }
        Clip = keep;
    }
}

static int ListRows(CTRL *c) { return (c->R.h - 4) / 16; }

static void DrawList(WIN *w, CTRL *c, RECT r)
{
    int rows = ListRows(c), i, sbw = c->Count > rows ? 16 : 0;
    RECT keep = Clip, in, cl;
    BOOL focus = w->Focus >= 0 && &w->Ctrl[w->Focus] == c;
    DrawSunken(r, Sc.Window);
    in = MkRect(r.x + 2, r.y + 2, r.w - 4 - sbw, r.h - 4);
    if (RectAnd(&cl, &keep, &in)) {
        SetClip(cl);
        for (i = 0; i < rows && c->Top + i < c->Count; i++) {
            int k = c->Top + i, y = r.y + 2 + i * 16, x = r.x + 4;
            BOOL sel = k == c->Value;
            if (c->Icons) { DrawPic(&Icon16[c->Icons[k]], x, y); x += 20; }
            if (sel) FillRect(x - 2, y, TextWidth(&FontUi, c->Items[k]) + 4, 16, Sc.Highlight);
            DrawText(&FontUi, x, y + 1, c->Items[k], sel ? Sc.HighlightText : Sc.WindowText);
            if (sel && focus) DotFrame(x - 2, y, TextWidth(&FontUi, c->Items[k]) + 4, 16, Sc.Window);
        }
    }
    Clip = keep;
    if (sbw) DrawScrollbar(MkRect(r.x + r.w - 2 - sbw, r.y + 2, sbw, r.h - 4), TRUE, c->Top, c->Count, rows);
}

void DrawCtrl(WIN *w, CTRL *c)
{
    RECT r = MkRect(w->Client.x + c->R.x, w->Client.y + c->R.y, c->R.w, c->R.h);
    BOOL grey = (c->Flags & CF_GREY) != 0;
    BOOL focus = w->Focus >= 0 && &w->Ctrl[w->Focus] == c;
    switch (c->Type) {
    case CT_BUTTON:
        DrawButton(r, c->Text, c->Value, (c->Flags & CF_DEFAULT) != 0, focus, grey);
        break;
    case CT_LABEL:
        if (c->Flags & CF_SUNKEN) { DrawSunken(r, Sc.Window); r = RectInflate(r, -3); }
        if (c->Flags & CF_FIT)               /* one line (a path): "..." if it's too long */
            DrawTextFit(&FontUi, r.x + 1, r.y + (r.h - FontUi.Height) / 2, c->Long ? c->Long : c->Text, Sc.Text, r.w - 2);
        else if (c->Flags & CF_RIGHT) DrawText(c->Flags & CF_BOLD ? &FontBold : &FontUi, r.x + r.w - TextWidth(&FontUi, c->Text) - 2, r.y + (r.h - FontUi.Height) / 2, c->Text, Sc.Text);
        else if (c->Flags & CF_CENTER) DrawTextCenter(c->Flags & CF_BOLD ? &FontBold : &FontUi, r, c->Text, Sc.Text);
        else if (!c->Long && r.h < 2 * FontUi.Height && strchr(c->Text, '&')) DrawUnderline(c->Flags & CF_BOLD ? &FontBold : &FontUi, r.x, r.y + (r.h - FontUi.Height) / 2, c->Text, grey ? Sc.Shadow : Sc.Text);
        else DrawTextWrap(c->Flags & CF_BOLD ? &FontBold : &FontUi, r, c->Long ? c->Long : c->Text, grey ? Sc.Shadow : Sc.Text, TRUE);
        break;
    case CT_EDIT: DrawEdit(w, c, r); break;
    case CT_CHECK: case CT_RADIO:
        DrawCheck(r.x, r.y + (r.h - 12) / 2, c->Value, c->Type == CT_RADIO, grey);
        DrawUnderline(&FontUi, r.x + 18, r.y + (r.h - FontUi.Height) / 2, c->Text, grey ? Sc.Shadow : Sc.Text);
        if (focus) DotFrame(r.x + 16, r.y + (r.h - FontUi.Height) / 2 - 1, TextWidth(&FontUi, c->Text) + 4, FontUi.Height + 2, Sc.Text);
        break;
    case CT_LIST: DrawList(w, c, r); break;
    case CT_GROUP:
        FrameRect(r.x, r.y + 6, r.w - 1, r.h - 6, Sc.Shadow);
        FrameRect(r.x + 1, r.y + 7, r.w - 1, r.h - 6, Sc.Light);
        if (c->Text[0]) {
            int tw = TextWidth(&FontUi, c->Text);
            FillRect(r.x + 6, r.y, tw + 4, FontUi.Height, Sc.Face);
            DrawText(&FontUi, r.x + 8, r.y, c->Text, Sc.Text);
        }
        break;
    case CT_ICON: DrawPic(&Icon32[c->Value], r.x, r.y); break;
    case CT_BOX: Bevel(r.x, r.y, r.w, r.h, TRUE); break;
    case CT_CUSTOM: if (w->CtrlDraw) w->CtrlDraw(w, c, r); break;
    case CT_TABS: {     /* the tabs along the top, the chosen one up and joined to the page below */
        int k, x = r.x + 2;
        RECT pg = MkRect(r.x, r.y + 20, r.w, r.h - 20);
        FillRect(pg.x, pg.y, pg.w, pg.h, Sc.Face);
        Bevel(pg.x, pg.y, pg.w, pg.h, FALSE);
        for (k = 0; k < c->Count; k++) {
            int tw = TextWidth(&FontUi, c->Items[k]) + 16;
            BOOL on = k == c->Value;
            RECT t = MkRect(on ? x - 2 : x, on ? r.y : r.y + 2, on ? tw + 4 : tw, on ? 22 : 18);
            FillRect(t.x, t.y, t.w, t.h, Sc.Face);
            HLine(t.x + 2, t.y, t.w - 4, Sc.Light); VLine(t.x, t.y + 2, t.h - 2, Sc.Light); PutPixel(t.x + 1, t.y + 1, Sc.Light);
            VLine(t.x + t.w - 1, t.y + 2, t.h - 2, Sc.Dark); VLine(t.x + t.w - 2, t.y + 1, t.h - 1, Sc.Shadow); PutPixel(t.x + t.w - 2, t.y + 1, Sc.Dark);
            if (on) FillRect(t.x + 1, pg.y, t.w - 3, 2, Sc.Face);
            DrawUnderline(&FontUi, x + 8, t.y + (on ? 4 : 3), c->Items[k], Sc.Text);
            if (on && focus) DotFrame(x + 5, t.y + 3, tw - 10, FontUi.Height + 2, Sc.Text);
            x += tw;
        }
        break; }
    case CT_SWATCH:
        Bevel1(r.x, r.y, r.w, r.h, TRUE);
        FillRect(r.x + 1, r.y + 1, r.w - 2, r.h - 2, (BYTE)c->Value);
        if (c->Flags & CF_DEFAULT) { FrameRect(r.x - 1, r.y - 1, r.w + 2, r.h + 2, Sc.Text); FrameRect(r.x + 1, r.y + 1, r.w - 2, r.h - 2, Sc.Window); }
        break;
    case CT_COMBO: {
        RECT b = MkRect(r.x + r.w - 18, r.y + 2, 16, r.h - 4);
        int k;
        DrawSunken(r, Sc.Window);
        if (c->Value >= 0 && c->Value < c->Count) {
            if (focus) FillRect(r.x + 3, r.y + 3, r.w - 22, r.h - 6, Sc.Highlight);
            DrawTextFit(&FontUi, r.x + 5, r.y + (r.h - FontUi.Height) / 2, c->Items[c->Value], focus ? Sc.HighlightText : Sc.WindowText, r.w - 26);
        }
        FillRect(b.x, b.y, b.w, b.h, Sc.Face);
        Bevel(b.x, b.y, b.w, b.h, (c->Flags & CF_OPEN) != 0);
        for (k = 0; k < 4; k++) HLine(b.x + 8 - 3 + k, b.y + b.h / 2 - 1 + k, 7 - 2 * k, Sc.Text);
        break; }
    case CT_SLIDER: {
        int range = MAX(c->Max - c->Min, 1), x = r.x + 6 + (int)((long)(r.w - 12) * (c->Value - c->Min) / range);
        FillRect(r.x, r.y, r.w, r.h, Sc.Face);         /* (the thumb's old place) */
        Bevel(r.x + 4, r.y + r.h / 2 - 2, r.w - 8, 4, TRUE);
        FillRect(x - 5, r.y + 2, 11, r.h - 4, Sc.Face);
        Bevel(x - 5, r.y + 2, 11, r.h - 4, FALSE);
        if (focus) DotFrame(r.x, r.y, r.w, r.h, Sc.Text);
        break; }
    }
}

static void Notify(WIN *w, int Id) { CrashWhat = "a command"; CrashWin = w->Title; if (w->Command) w->Command(w, Id); }

static void SetFocus(WIN *w, int i)
{
    if (w->Focus == i) return;
    if (w->Focus >= 0 && w->Focus < w->NCtrl) CtrlInvalidate(w, &w->Ctrl[w->Focus]);
    w->Focus = i;
    if (i >= 0) {
        CTRL *c = &w->Ctrl[i];
        if (c->Type == CT_EDIT) { c->SelFrom = 0; c->Caret = (int)strlen(c->Buf); }
        CtrlInvalidate(w, c);
    }
}

static BOOL Focusable(CTRL *c)
{
    return !(c->Flags & (CF_GREY | CF_HIDDEN)) && (c->Type == CT_BUTTON || c->Type == CT_EDIT || c->Type == CT_CHECK
            || c->Type == CT_RADIO || c->Type == CT_LIST || c->Type == CT_COMBO || c->Type == CT_SLIDER);
}

static CTRL *PressedCtrl;
static WIN *PressedCtrlWin;

static void ComboPick(WIN *w, CTRL *c, int Id);
static MENUITEM ComboItems[24];
static CTRL *ComboCtrl;
static WIN *ComboWin;

static void ComboOpen(WIN *w, CTRL *c)
{
    int i, n = MIN(c->Count, 23);
    WIN *p;
    for (i = 0; i < n; i++) { ComboItems[i].Text = c->Items[i]; ComboItems[i].Id = 30000 + i; ComboItems[i].Icon = -1; ComboItems[i].Sub = NULL; ComboItems[i].Flags = 0; }
    ComboItems[n].Text = NULL;
    ComboCtrl = c; ComboWin = w;
    c->Flags |= CF_OPEN;
    CtrlInvalidate(w, c);
    p = PopupMenu(w, ComboItems, w->Client.x + c->R.x, w->Client.y + c->R.y + c->R.h, 0);
    if (p && p->R.w < c->R.w) { p->R.w = c->R.w; WinLayout(p); InvalidateWin(p); }
}

static void ComboPick(WIN *w, CTRL *c, int Id)
{
    if (!c || !w || !Exists(w)) return;
    c->Value = Id - 30000;
    c->Flags &= ~CF_OPEN;
    CtrlInvalidate(w, c);
    Notify(w, c->Id);
}

/* the mouse on a window's controls: TRUE if a control took it */
static BOOL CtrlMouse(WIN *w, int Ev, int x, int y)
{
    int i;
    if (Ev == M_DOWN || Ev == M_DBL) {
        for (i = w->NCtrl - 1; i >= 0; i--) {
            CTRL *c = &w->Ctrl[i];
            if ((c->Flags & (CF_HIDDEN | CF_GREY)) || !RectHit(&c->R, x, y)) continue;
            if (c->Type == CT_TABS && y >= c->R.y + 22) continue;       /* (a click on the page goes to what's on it) */
            if (c->Type == CT_LABEL || c->Type == CT_GROUP || c->Type == CT_ICON || c->Type == CT_BOX || c->Type == CT_CUSTOM) continue;
            if (Focusable(c)) SetFocus(w, i);
            switch (c->Type) {
            case CT_BUTTON: c->Value = 1; PressedCtrl = c; PressedCtrlWin = w; CtrlInvalidate(w, c); break;
            case CT_SWATCH: {
                int k;
                for (k = 0; k < w->NCtrl; k++) if (w->Ctrl[k].Type == CT_SWATCH && (w->Ctrl[k].Flags & CF_DEFAULT)) { w->Ctrl[k].Flags &= ~CF_DEFAULT; CtrlInvalidate(w, &w->Ctrl[k]); }
                c->Flags |= CF_DEFAULT; CtrlInvalidate(w, c); Notify(w, c->Id);
                break; }
            case CT_CHECK: c->Value = !c->Value; CtrlInvalidate(w, c); Notify(w, c->Id); break;
            case CT_RADIO: {
                int k;
                for (k = i; k > 0 && w->Ctrl[k - 1].Type == CT_RADIO; k--) ;
                for (; k < w->NCtrl && w->Ctrl[k].Type == CT_RADIO; k++) if (w->Ctrl[k].Value) { w->Ctrl[k].Value = 0; CtrlInvalidate(w, &w->Ctrl[k]); }
                c->Value = 1; CtrlInvalidate(w, c); Notify(w, c->Id);
                break; }
            case CT_EDIT: {
                int px = x - c->R.x - 4, k = c->Scroll, n = (int)strlen(c->Buf);
                while (k < n && TextWidthN(&FontUi, c->Buf + c->Scroll, k - c->Scroll + 1) - FontUi.Width[(BYTE)c->Buf[k]] / 2 < px) k++;
                c->Caret = k; c->SelFrom = Ev == M_DBL ? 0 : -1;
                if (Ev == M_DBL) c->Caret = n;
                CaretOn = TRUE;
                CtrlInvalidate(w, c);
                break; }
            case CT_LIST: {
                int rows = ListRows(c);
                if (c->Count > rows && x >= c->R.x + c->R.w - 18) {
                    int h = ScrollbarHit(MkRect(c->R.x + c->R.w - 18, c->R.y + 2, 16, c->R.h - 4), TRUE, x, y, c->Top, c->Count, rows);
                    if (h == -1) c->Top--; else if (h == 1) c->Top++; else if (h == -2) c->Top -= rows; else if (h == 2) c->Top += rows;
                    if (c->Top > c->Count - rows) c->Top = c->Count - rows;
                    if (c->Top < 0) c->Top = 0;
                } else {
                    int k = c->Top + (y - c->R.y - 2) / 16;
                    if (k >= 0 && k < c->Count) {
                        c->Value = k;
                        Notify(w, c->Id);
                        if (Ev == M_DBL) Notify(w, c->Id + 10000);
                    }
                }
                CtrlInvalidate(w, c);
                break; }
            case CT_COMBO: ComboOpen(w, c); break;
            case CT_TABS: {
                int k, tx = c->R.x + 2;
                if (y >= c->R.y + 22) return FALSE;          /* (the page: for the controls on it) */
                for (k = 0; k < c->Count; k++) {
                    int tw = TextWidth(&FontUi, c->Items[k]) + 16;
                    if (x >= tx && x < tx + tw && k != c->Value) { c->Value = k; TabsShow(w, k + 1); Notify(w, c->Id); }
                    tx += tw;
                }
                break; }
            case CT_SLIDER: PressedCtrl = c; PressedCtrlWin = w; /* falls into the drag below */
                c->Value = c->Min + (int)((long)(x - c->R.x - 6) * (c->Max - c->Min) / MAX(c->R.w - 12, 1));
                if (c->Value < c->Min) c->Value = c->Min;
                if (c->Value > c->Max) c->Value = c->Max;
                CtrlInvalidate(w, c); Notify(w, c->Id);
                break;
            }
            return TRUE;
        }
        return FALSE;
    }
    if (PressedCtrl && PressedCtrlWin == w) {
        CTRL *c = PressedCtrl;
        if (c->Type == CT_BUTTON) {
            BOOL in = RectHit(&c->R, x, y);
            if (Ev == M_UP) {
                c->Value = 0; PressedCtrl = NULL; CtrlInvalidate(w, c);
                if (in) Notify(w, c->Id);
            } else if (in != c->Value) { c->Value = in; CtrlInvalidate(w, c); }
        } else if (c->Type == CT_SLIDER) {
            int v = c->Min + (int)((long)(x - c->R.x - 6) * (c->Max - c->Min) / MAX(c->R.w - 12, 1));
            if (v < c->Min) v = c->Min;
            if (v > c->Max) v = c->Max;
            if (v != c->Value) { c->Value = v; CtrlInvalidate(w, c); Notify(w, c->Id); }
            if (Ev == M_UP) PressedCtrl = NULL;
        }
        return TRUE;
    }
    return FALSE;
}

/* the keyboard on a window's controls */
static BOOL CtrlKey(WIN *w, int k)
{
    CTRL *c = w->Focus >= 0 && w->Focus < w->NCtrl ? &w->Ctrl[w->Focus] : NULL;
    BYTE ch = (BYTE)(k & 0xFF);
    int i;
    if (k == 0x9400) k = K_TAB;          /* (Ctrl+Tab, as the BIOS gives it) */
    if ((k == K_TAB || k == K_STAB) && (KeyShift() & SHIFT_CTRL)) {      /* Ctrl+Tab: the next tab */
        for (i = 0; i < w->NCtrl; i++) if (w->Ctrl[i].Type == CT_TABS && w->Ctrl[i].Count) {
            CTRL *t = &w->Ctrl[i];
            t->Value = (t->Value + (k == K_TAB ? 1 : t->Count - 1)) % t->Count;
            TabsShow(w, t->Value + 1); Notify(w, t->Id);
            return TRUE;
        }
    }
    if (k == K_TAB || k == K_STAB) {
        int n = w->NCtrl, at = w->Focus;
        for (i = 0; i < n; i++) {
            at = (at + (k == K_TAB ? 1 : n - 1)) % n;
            if (at < 0) at += n;
            if (Focusable(&w->Ctrl[at])) {
                /* a group of radio buttons is one stop: its chosen one */
                if (w->Ctrl[at].Type == CT_RADIO && !w->Ctrl[at].Value) continue;
                SetFocus(w, at);
                return TRUE;
            }
        }
        return TRUE;
    }
    if (c && c->Type == CT_EDIT && !(c->Flags & CF_GREY)) {
        int n = (int)strlen(c->Buf);
        BOOL shift = (KeyShift() & SHIFT_ANY) != 0, changed = FALSE;
        if (k == K_LEFT || k == K_RIGHT || k == K_HOME || k == K_END) {
            if (shift && c->SelFrom < 0) c->SelFrom = c->Caret;
            if (!shift) c->SelFrom = -1;
            if (k == K_LEFT && c->Caret > 0) c->Caret--;
            if (k == K_RIGHT && c->Caret < n) c->Caret++;
            if (k == K_HOME) c->Caret = 0;
            if (k == K_END) c->Caret = n;
            CaretOn = TRUE; CtrlInvalidate(w, c);
            return TRUE;
        }
        if (k == K_BACK || k == K_DEL || (ch >= 32 && ch != 127)) {
            if (c->SelFrom >= 0 && c->SelFrom != c->Caret) {
                int a = MIN(c->SelFrom, c->Caret), b = MAX(c->SelFrom, c->Caret);
                memmove(c->Buf + a, c->Buf + b, n - b + 1);
                c->Caret = a; n -= b - a; changed = TRUE;
                if (k == K_BACK || k == K_DEL) k = 0;
            }
            c->SelFrom = -1;
            if (k == K_BACK && c->Caret > 0) { memmove(c->Buf + c->Caret - 1, c->Buf + c->Caret, n - c->Caret + 1); c->Caret--; changed = TRUE; }
            else if (k == K_DEL && c->Caret < n) { memmove(c->Buf + c->Caret, c->Buf + c->Caret + 1, n - c->Caret); changed = TRUE; }
            else if (k && k != K_BACK && k != K_DEL && n < c->BufLen) {
                memmove(c->Buf + c->Caret + 1, c->Buf + c->Caret, n - c->Caret + 1);
                c->Buf[c->Caret++] = (char)ch; changed = TRUE;
            }
            CaretOn = TRUE; CtrlInvalidate(w, c);
            if (changed) Notify(w, c->Id);
            return TRUE;
        }
    }
    if (c && (c->Type == CT_LIST || c->Type == CT_COMBO) && c->Count) {
        int rows = c->Type == CT_LIST ? ListRows(c) : 1, v = c->Value;
        if (k == K_UP) v--; else if (k == K_DOWN) v++; else if (k == K_HOME) v = 0; else if (k == K_END) v = c->Count - 1;
        else if (k == K_PGUP) v -= rows; else if (k == K_PGDN) v += rows;
        else if (k == K_ENTER && c->Type == CT_LIST && c->Value >= 0) { Notify(w, c->Id + 10000); return TRUE; }
        else goto other;
        if (v < 0) v = 0;
        if (v >= c->Count) v = c->Count - 1;
        c->Value = v;
        if (c->Type == CT_LIST) {
            if (v < c->Top) c->Top = v;
            if (v >= c->Top + rows) c->Top = v - rows + 1;
        }
        CtrlInvalidate(w, c); Notify(w, c->Id);
        return TRUE;
    }
    if (c && c->Type == CT_SLIDER && (k == K_LEFT || k == K_RIGHT)) {
        int v = c->Value + (k == K_RIGHT ? 1 : -1);
        if (v >= c->Min && v <= c->Max) { c->Value = v; CtrlInvalidate(w, c); Notify(w, c->Id); }
        return TRUE;
    }
other:
    if (c && ch == ' ' && (c->Type == CT_BUTTON || c->Type == CT_CHECK || c->Type == CT_RADIO)) {
        if (c->Type == CT_CHECK) { c->Value = !c->Value; CtrlInvalidate(w, c); }
        if (c->Type == CT_RADIO) { c->Value = 1; CtrlInvalidate(w, c); }
        Notify(w, c->Id);
        return TRUE;
    }
    if (c && c->Type == CT_RADIO && (k == K_UP || k == K_DOWN || k == K_LEFT || k == K_RIGHT)) {
        int d = (k == K_UP || k == K_LEFT) ? -1 : 1, j = w->Focus + d;
        if (j >= 0 && j < w->NCtrl && w->Ctrl[j].Type == CT_RADIO) {
            c->Value = 0; CtrlInvalidate(w, c);
            w->Ctrl[j].Value = 1; SetFocus(w, j); Notify(w, w->Ctrl[j].Id);
        }
        return TRUE;
    }
    if (k == K_ENTER) {
        if (c && c->Type == CT_BUTTON) { Notify(w, c->Id); return TRUE; }
        for (i = 0; i < w->NCtrl; i++) if ((w->Ctrl[i].Flags & CF_DEFAULT) && !(w->Ctrl[i].Flags & CF_GREY)) { Notify(w, w->Ctrl[i].Id); return TRUE; }
    }
    if (k == K_ESC && FindCtrl(w, ID_CANCEL)) { Notify(w, ID_CANCEL); return TRUE; }
    /* Alt+letter (or the letter in a dialog): the control with that letter underlined */
    if (ch == 0 || (w->Flags & WS_DIALOG)) {
        static const char row[] = "qwertyuiop....asdfghjkl.....zxcvbnm";
        char want = 0;
        if (ch >= 'a' && ch <= 'z' && (w->Flags & WS_DIALOG) && !(c && c->Type == CT_EDIT)) want = (char)ch;
        else if (!ch && (k >> 8) >= 0x10 && (k >> 8) - 0x10 < (int)sizeof(row) - 1) want = row[(k >> 8) - 0x10];
        if (want && want != '.') {
            for (i = 0; want && want != '.' && i < w->NCtrl; i++) {
                const char *a = strchr(w->Ctrl[i].Text, '&');
                if (a && tolower((BYTE)a[1]) == want && !(w->Ctrl[i].Flags & (CF_GREY | CF_HIDDEN))) {
                    CTRL *t = &w->Ctrl[i];
                    if (t->Type == CT_LABEL && i + 1 < w->NCtrl) { SetFocus(w, i + 1); return TRUE; }
                    if (Focusable(t)) SetFocus(w, i);
                    if (t->Type == CT_CHECK) { t->Value = !t->Value; CtrlInvalidate(w, t); }
                    if (t->Type == CT_RADIO) { int q; for (q = 0; q < w->NCtrl; q++) if (w->Ctrl[q].Type == CT_RADIO && w->Ctrl[q].Value) { w->Ctrl[q].Value = 0; CtrlInvalidate(w, &w->Ctrl[q]); } t->Value = 1; CtrlInvalidate(w, t); }
                    if (t->Type != CT_EDIT && t->Type != CT_LIST) Notify(w, t->Id);
                    return TRUE;
                }
            }
        }
    }
    return FALSE;
}

/* ------------------------------------------------------------------ popup menus */
static int ItemHeight(WIN *p, MENUITEM *it) { return it->Text[0] == '-' ? 8 : p->ItemH; }

static void PopupPaint(WIN *p)
{
    int i, y = p->R.y + 3, banner = p->Tag;
    RECT r = p->R;
    FillRect(r.x, r.y, r.w, r.h, Sc.Menu);
    Bevel(r.x, r.y, r.w, r.h, FALSE);
    if (banner) {
        RECT keep = Clip, b = MkRect(r.x + 3, r.y + 3, banner, r.h - 6), cl;
        FillRect(b.x, b.y, b.w, b.h, C_GREY);
        if (RectAnd(&cl, &keep, &b)) {
            SetClip(cl);
            DrawPic(&StartLogo, b.x, b.y + b.h - StartLogo.H);
            Clip = keep;
        }
    }
    for (i = 0; p->Items[i].Text; i++) {
        MENUITEM *it = &p->Items[i];
        int h = ItemHeight(p, it), x = r.x + 3 + banner, w = r.w - 6 - banner;
        BOOL hot = i == p->Hot && it->Text[0] != '-';
        BOOL grey = (it->Flags & MF_GREY) != 0;
        BYTE fg = hot ? Sc.HighlightText : Sc.MenuText;
        if (it->Text[0] == '-') {
            HLine(x + 1, y + 3, w - 2, Sc.Shadow); HLine(x + 1, y + 4, w - 2, Sc.Light);
            y += h;
            continue;
        }
        if (hot) FillRect(x, y, w, h, Sc.Highlight);
        if (it->Icon >= 0) {
            if (p->ItemH >= 30) DrawPic(&Icon32[it->Icon], x + 4, y + (h - 32) / 2);
            else DrawPic(&Icon16[it->Icon], x + 3, y + (h - 16) / 2);
        } else if (it->Flags & (MF_CHECK | MF_RADIO)) {
            if (it->Flags & MF_RADIO) { FillRect(x + 7, y + h / 2 - 2, 5, 5, fg); FillRect(x + 6, y + h / 2 - 1, 7, 3, fg); }
            else { int k; for (k = 0; k < 7; k++) FillRect(x + 5 + k, y + h / 2 - (k < 3 ? -k : 4 - k) - 1, 1, 3, fg); }
        }
        {
            int tx = x + (p->ItemH >= 30 ? 44 : 22), ty = y + (h - FontUi.Height) / 2;
            char label[64];
            const char *tab = strchr(it->Text, '\t');
            strncpy(label, it->Text, sizeof(label) - 1); label[sizeof(label) - 1] = 0;
            if (tab) label[tab - it->Text] = 0;
            if (grey && !hot) DrawUnderline(&FontUi, tx + 1, ty + 1, label, Sc.Light);
            DrawUnderline(&FontUi, tx, ty, label, grey ? Sc.Shadow : fg);
            if (tab) {      /* the shortcut, on the right */
                int sx = x + w - 18 - TextWidth(&FontUi, tab + 1);
                if (grey && !hot) DrawText(&FontUi, sx + 1, ty + 1, tab + 1, Sc.Light);
                DrawText(&FontUi, sx, ty, tab + 1, grey ? Sc.Shadow : fg);
            }
        }
        if (it->Sub) {
            int k, ax = x + w - 10, ay = y + h / 2;
            for (k = 0; k < 4; k++) VLine(ax + k, ay - 3 + k, 7 - 2 * k, fg);
        }
        y += h;
    }
}

static int PopupHit(WIN *p, int x, int y)
{
    int i, yy = p->R.y + 3;
    if (!RectHit(&p->R, x, y)) return -1;
    for (i = 0; p->Items[i].Text; i++) {
        int h = ItemHeight(p, &p->Items[i]);
        if (y >= yy && y < yy + h) return p->Items[i].Text[0] == '-' ? -1 : i;
        yy += h;
    }
    return -1;
}

static int ItemTop(WIN *p, int k)
{
    int i, y = p->R.y + 3;
    for (i = 0; i < k; i++) y += ItemHeight(p, &p->Items[i]);
    return y;
}

WIN *PopupMenu(WIN *Owner, MENUITEM *Items, int x, int y, int Banner)
{
    WIN *p;
    int i, w = 0, h = 6, big = 0;
    for (i = 0; Items[i].Text; i++) if (Items[i].Flags & MF_BIG) big = 1;
    for (i = 0; Items[i].Text; i++) {
        int tw = TextWidth(&FontUi, Items[i].Text) + (big ? 44 : 22) + 30 + (strchr(Items[i].Text, '\t') ? 24 : 0);
        if (tw > w) w = tw;
        h += Items[i].Text[0] == '-' ? 8 : (big ? 34 : 18);
    }
    w += Banner + 6;
    if (w < 100) w = 100;
    if (x + w > ScreenW) x = ScreenW - w;
    if (y + h > ScreenH) y = ScreenH - h;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    p = WinCreate("", -1, x, y, w, h, WS_POPUP | WS_NOTASK);
    if (!p) return NULL;
    p->Items = Items; p->Owner = Owner; p->Tag = Banner; p->ItemH = big ? 34 : 18;
    p->Paint = PopupPaint;
    p->Hot = -1;
    if (!OpenMenu) OpenMenu = p;
    WinShow(p);
    return p;
}

static void CloseFrom(WIN *p)
{
    if (!p) return;
    if (p->SubPopup && Exists(p->SubPopup)) CloseFrom(p->SubPopup);
    p->SubPopup = NULL;
    if (Exists(p)) WinDestroy(p);
}

void CloseMenus(void)
{
    WIN *m = OpenMenu;
    OpenMenu = NULL;
    if (MenuBarWin) {
        WIN *w = MenuBarWin;
        MenuBarWin = NULL; MenuBarIndex = -1;
        if (Exists(w)) InvalidateWin(w);
    }
    if (ComboCtrl && ComboWin && Exists(ComboWin)) { ComboCtrl->Flags &= ~CF_OPEN; CtrlInvalidate(ComboWin, ComboCtrl); }
    ComboCtrl = NULL;
    CloseFrom(m);
}

static WIN *DeepestPopup(void)
{
    WIN *p = OpenMenu;
    while (p && p->SubPopup) p = p->SubPopup;
    return p;
}

/* just the item, not the whole menu */
static void InvalidateItem(WIN *p, int k)
{
    if (k < 0) return;
    Invalidate(MkRect(p->R.x + 2, ItemTop(p, k), p->R.w - 4, ItemHeight(p, &p->Items[k])));
}

static void PopupSetHot(WIN *p, int k)
{
    if (p->Hot == k) return;
    InvalidateItem(p, p->Hot);
    p->Hot = k;
    InvalidateItem(p, k);
    if (p->SubPopup) { CloseFrom(p->SubPopup); p->SubPopup = NULL; }
    if (k >= 0 && p->Items[k].Sub && !(p->Items[k].Flags & MF_GREY)) {
        WIN *s = PopupMenu(p->Owner, p->Items[k].Sub->Items, p->R.x + p->R.w - 3, ItemTop(p, k) - 3, 0);
        if (s) {
            if (s->R.x < p->R.x + p->R.w - 3) { s->R.x = p->R.x - s->R.w + 3; WinLayout(s); InvalidateWin(s); }
            p->SubPopup = s;
        }
    }
}

static void PopupChoose(WIN *p, int k)
{
    MENUITEM *it = &p->Items[k];
    WIN *owner = p->Owner;
    int id = it->Id;
    if (it->Flags & MF_GREY) return;
    if (it->Sub) { PopupSetHot(p, k); return; }
    {   /* closing the menus forgets the combo box: it's kept for the pick */
        CTRL *combo = ComboCtrl;
        WIN *cw = ComboWin;
        CloseMenus();
        if (id >= 30000 && id < 30100 && owner) { if (cw == owner) ComboPick(owner, combo, id); return; }
    }
    if (owner && owner->Command) { CrashWhat = "a menu command"; CrashWin = owner->Title; owner->Command(owner, id); }
}

/* a window's menu bar: open menu i under its title */
static void OpenBarMenu(WIN *w, int i)
{
    int left = 0, y = w->R.y + FRAME + ((w->Flags & WS_CAPTION) ? CaptionH(w) : 0) + MENUH - 1, j, x = w->R.x + FRAME;
    CloseMenus();
    for (j = 0; j < i; j++) x += TextWidth(&FontUi, w->Menu[j].Title) - (strchr(w->Menu[j].Title, '&') ? FontUi.Width['&'] : 0) + 12;
    left = x;
    MenuBarWin = w; MenuBarIndex = i;
    InvalidateWin(w);
    PopupMenu(w, w->Menu[i].Items, left, y, 0);
}

static void MenuKey(int k)
{
    WIN *p = DeepestPopup();
    int i, n;
    if (!p) return;
    for (n = 0; p->Items[n].Text; n++) ;
    if (k == K_ESC) {
        if (p != OpenMenu) { WIN *q = OpenMenu; while (q->SubPopup != p) q = q->SubPopup; CloseFrom(p); q->SubPopup = NULL; }
        else CloseMenus();
        return;
    }
    if (k == K_UP || k == K_DOWN) {
        int at = p->Hot;
        for (i = 0; i < n; i++) {
            at = (at + (k == K_DOWN ? 1 : n - 1) + (at < 0 && k == K_UP ? 1 : 0)) % n;
            if (p->Items[at].Text[0] != '-') break;
        }
        if (p->SubPopup) { CloseFrom(p->SubPopup); p->SubPopup = NULL; }
        InvalidateItem(p, p->Hot);
        p->Hot = at; InvalidateItem(p, at);
        return;
    }
    if (k == K_RIGHT) {
        if (p->Hot >= 0 && p->Items[p->Hot].Sub) { int h = p->Hot; p->Hot = -1; PopupSetHot(p, h); if (p->SubPopup) { p->SubPopup->Hot = 0; } return; }
        if (MenuBarWin) { WIN *w = MenuBarWin; int c = 0; while (w->Menu[c].Title) c++; OpenBarMenu(w, (MenuBarIndex + 1) % c); if (OpenMenu) { OpenMenu->Hot = 0; } }
        return;
    }
    if (k == K_LEFT) {
        if (p != OpenMenu) { WIN *q = OpenMenu; while (q->SubPopup != p) q = q->SubPopup; CloseFrom(p); q->SubPopup = NULL; InvalidateWin(q); return; }
        if (MenuBarWin) { WIN *w = MenuBarWin; int c = 0; while (w->Menu[c].Title) c++; OpenBarMenu(w, (MenuBarIndex + c - 1) % c); if (OpenMenu) OpenMenu->Hot = 0; }
        return;
    }
    if (k == K_ENTER) { if (p->Hot >= 0) PopupChoose(p, p->Hot); return; }
    if ((k & 0xFF) > ' ') {
        for (i = 0; i < n; i++) {
            const char *a = strchr(p->Items[i].Text, '&');
            char first = a ? a[1] : p->Items[i].Text[0];
            if (tolower((BYTE)first) == tolower(k & 0xFF)) { p->Hot = i; PopupChoose(p, i); return; }
        }
    }
}

/* ------------------------------------------------------------------ the mouse */

static WIN *WinAt(int x, int y)
{
    int i;
    for (i = NWins - 1; i >= 0; i--) if (Shown(Wins[i]) && RectHit(&Wins[i]->R, x, y)) return Wins[i];
    return NULL;
}

/* which edges of a sizable window are under the mouse: 1 left, 2 right, 4 top, 8 bottom */
static int Edges(WIN *w, int x, int y)
{
    int e = 0, g = FRAME + 2;
    if (!(w->Flags & WS_SIZE) || w->Maximized) return 0;
    if (x < w->R.x + FRAME) e |= 1;
    if (x >= w->R.x + w->R.w - FRAME) e |= 2;
    if (y < w->R.y + FRAME) e |= 4;
    if (y >= w->R.y + w->R.h - FRAME) e |= 8;
    if (e & 3) { if (y < w->R.y + g + 12) e |= 4; if (y >= w->R.y + w->R.h - g - 12) e |= 8; }
    if (e & 12) { if (x < w->R.x + g + 12) e |= 1; if (x >= w->R.x + w->R.w - g - 12) e |= 2; }
    return e;
}

static int EdgeCursor(int e)
{
    if (e == 5 || e == 10) return CUR_SIZENWSE;
    if (e == 6 || e == 9) return CUR_SIZENESW;
    if (e & 3) return CUR_SIZEWE;
    if (e & 12) return CUR_SIZENS;
    return DefaultCursor;
}

void SetDefaultCursor(int Shape) { DefaultCursor = Shape; CursorSet(Shape); }

static BOOL Blocked(WIN *w)
{
    WIN *m;
    if (!NModal) return FALSE;
    m = Modal[NModal - 1];
    if (w == m) return FALSE;
    if (w->Flags & WS_POPUP) return FALSE;
    return TRUE;
}

static void MouseEvent(void)
{
    int x = MouseX, y = MouseY, b = MouseButtons, pressed = b & ~OldButtons, released = OldButtons & ~b;
    WIN *w;
    OldButtons = b;

    /* moving or sizing a window: an outline follows the mouse */
    if (DragMode) {
        RECT n = DragRect;
        if (DragMode == DRAG_MOVE) { n.x = x - DragDX; n.y = y - DragDY; if (n.y < -FRAME) n.y = -FRAME; if (n.y > WorkArea.h - 8) n.y = WorkArea.h - 8; }
        else {
            RECT o = DragWin->R;
            if (DragEdges & 1) { n.x = MIN(x, o.x + o.w - DragWin->MinW); n.w = o.x + o.w - n.x; }
            if (DragEdges & 2) n.w = MAX(x - o.x + 1, DragWin->MinW);
            if (DragEdges & 4) { n.y = MIN(y, o.y + o.h - DragWin->MinH); n.h = o.y + o.h - n.y; }
            if (DragEdges & 8) n.h = MAX(y - o.y + 1, DragWin->MinH);
        }
        if (n.x != DragRect.x || n.y != DragRect.y || n.w != DragRect.w || n.h != DragRect.h) {
            if (Set.FullDrag) {         /* (Apex Plus! 97: the window itself moves, contents and all) */
                DragRect = n;
                if (Exists(DragWin)) WinMove(DragWin, n.x, n.y, n.w, n.h);
            } else {
                CursorHide();
                XorFrame(DragRect.x, DragRect.y, DragRect.w, DragRect.h);
                DragRect = n;
                XorFrame(DragRect.x, DragRect.y, DragRect.w, DragRect.h);
                CursorShow();
            }
        }
        if (released & 1) {
            if (!Set.FullDrag) {
                CursorHide();
                XorFrame(DragRect.x, DragRect.y, DragRect.w, DragRect.h);
                CursorShow();
            }
            DragMode = DRAG_NONE;
            if (Exists(DragWin) && !Set.FullDrag) WinMove(DragWin, DragRect.x, DragRect.y, DragRect.w, DragRect.h);
            CursorSet(DefaultCursor);
        }
        return;
    }

    /* a caption button held down */
    if (PressedWin) {
        RECT br;
        if (!Exists(PressedWin)) { PressedWin = NULL; return; }
        br = ButtonRect(PressedWin, PressedButton);
        if (released & 1) {
            WIN *pw = PressedWin;
            int k = PressedButton;
            PressedWin = NULL;
            Invalidate(br);
            if (RectHit(&br, x, y)) {
                if (k == 0) WinClose(pw);
                else if (k == 1) WinMinimize(pw);
                else WinMaximize(pw, !pw->Maximized);
            }
        }
        return;
    }

    /* a window that holds the mouse (a button or drawing in Paint) */
    if (Capture) {
        if (!Exists(Capture)) { Capture = NULL; return; }
        /* (a control's click may close the window: it's looked for again before its own handler's called) */
        if (!CtrlMouse(Capture, released & 1 ? M_UP : M_MOVE, x - Capture->Client.x, y - Capture->Client.y) && Exists(Capture) && Capture->Mouse) {
            CrashWhat = "the mouse"; CrashWin = Capture->Title;
            Capture->Mouse(Capture, released & 1 ? M_UP : M_DRAG, x - Capture->Client.x, y - Capture->Client.y);
        }
        if (released & 1) Capture = NULL;
        return;
    }

    w = WinAt(x, y);

    /* the open menus: hovering picks items, a click elsewhere closes them */
    if (OpenMenu) {
        if (w && (w->Flags & WS_POPUP)) {
            int k = PopupHit(w, x, y);
            if (k >= 0 && k != w->Hot) PopupSetHot(w, k);
            if ((released & 1) && k >= 0 && !(w->Items[k].Sub)) { PopupChoose(w, k); return; }
            return;
        }
        if (MenuBarWin && w == MenuBarWin) {
            int i = MenuBarHit(w, x, y, NULL);
            if (i >= 0 && i != MenuBarIndex) { OpenBarMenu(w, i); return; }
            if (i >= 0 && (pressed & 1)) { CloseMenus(); return; }
            if (i >= 0) return;
        }
        if (pressed & 3) {
            CloseMenus();
            if (w && w == TaskbarWin && w->Mouse && x < 60) return;     /* a click on Start just closes the menu */
        } else return;
    }

    if (!w) return;
    if (!(b & 1) && !pressed && !released) {
        int e = Blocked(w) ? 0 : Edges(w, x, y);
        CursorSet(e ? EdgeCursor(e) : DefaultCursor);
        if (w->Mouse && RectHit(&w->Client, x, y) && !Blocked(w)) w->Mouse(w, M_MOVE, x - w->Client.x, y - w->Client.y);
        return;
    }
    if (Blocked(w)) {
        if (pressed) { WIN *m = Modal[NModal - 1]; WinActivate(m); SoundPlay(SND_DEFAULT); }
        return;
    }
    if (pressed & 1) {
        BOOL dbl = w == LastClickWin && Ticks() - LastClick <= (DWORD)Set.DoubleClick && abs(x - LastX) < 4 && abs(y - LastY) < 4;
        int e = Edges(w, x, y), i;
        LastClick = dbl ? 0 : Ticks(); LastX = x; LastY = y; LastClickWin = w;
        if (!(w->Flags & (WS_POPUP | WS_DESKTOP | WS_TOPMOST)) && w != Active) WinActivate(w);
        if (w->Flags & WS_CAPTION) {
            int k;
            for (k = 0; k < 3; k++) {
                RECT br = ButtonRect(w, k);
                if (RectHit(&br, x, y) && ((k == 0 && (w->Flags & WS_CLOSEBOX)) || (k == 1 && (w->Flags & WS_MINBOX)) || (k == 2 && (w->Flags & WS_MAXBOX)))) {
                    PressedWin = w; PressedButton = k; Invalidate(br);
                    return;
                }
            }
        }
        if (e) {
            DragMode = DRAG_SIZE; DragEdges = e; DragWin = w; DragRect = w->R;
            if (!Set.FullDrag) { CursorHide(); XorFrame(DragRect.x, DragRect.y, DragRect.w, DragRect.h); CursorShow(); }
            return;
        }
        if ((w->Flags & WS_CAPTION) && y < w->R.y + FRAME + CaptionH(w) && y >= w->R.y) {
            if (dbl && (w->Flags & WS_MAXBOX)) { WinMaximize(w, !w->Maximized); return; }
            if (w->Maximized) return;
            DragMode = DRAG_MOVE; DragWin = w; DragRect = w->R; DragDX = x - w->R.x; DragDY = y - w->R.y;
            if (!Set.FullDrag) { CursorHide(); XorFrame(DragRect.x, DragRect.y, DragRect.w, DragRect.h); CursorShow(); }
            return;
        }
        if (w->Menu && (i = MenuBarHit(w, x, y, NULL)) >= 0) { OpenBarMenu(w, i); return; }
        if (RectHit(&w->Client, x, y)) {
            int cx = x - w->Client.x, cy = y - w->Client.y;
            if (CtrlMouse(w, dbl ? M_DBL : M_DOWN, cx, cy)) { Capture = w; return; }
            CrashWhat = dbl ? "a double-click" : "a click"; CrashWin = w->Title;
            if (w->Mouse) { w->Mouse(w, dbl ? M_DBL : M_DOWN, cx, cy); if (WinExists(w)) Capture = w; }
        }
        return;
    }
    if ((pressed & 2) && RectHit(&w->Client, x, y)) {
        if (!(w->Flags & (WS_POPUP | WS_DESKTOP | WS_TOPMOST)) && w != Active) WinActivate(w);
        CrashWhat = "a right-click"; CrashWin = w->Title;
        if (w->Mouse) w->Mouse(w, M_RDOWN, x - w->Client.x, y - w->Client.y);
    }
}

/* ------------------------------------------------------------------ the keyboard */
static void KeyEvent(int k)
{
    WIN *w;
    if (OpenMenu) { MenuKey(k); return; }
    if (ShellHook && (k == 0x011B && (KeyShift() & SHIFT_CTRL))) { ShellHook(k); return; }
    w = NModal ? Modal[NModal - 1] : Active;
    if (k == K_ALTF4) { if (w) WinClose(w); else if (ShellHook) ShellHook(k); return; }
    if (!w) { if (ShellHook) ShellHook(k); return; }
    /* Alt+letter opens a menu, Alt (or F10) the first */
    if (w->Menu && (k & 0xFF) == 0 && (k >> 8) >= 0x10 && (k >> 8) <= 0x32) {
        const char *row = "qwertyuiop....asdfghjkl.....zxcvbnm";
        int idx = (k >> 8) - 0x10, i;
        char want = idx < (int)strlen(row) ? row[idx] : 0;
        for (i = 0; want && want != '.' && w->Menu[i].Title; i++) {
            const char *a = strchr(w->Menu[i].Title, '&');
            if (a && tolower((BYTE)a[1]) == want) { OpenBarMenu(w, i); if (OpenMenu) { OpenMenu->Hot = 0; InvalidateWin(OpenMenu); } return; }
        }
    }
    if (w->Menu && k == 0x4400) { OpenBarMenu(w, 0); if (OpenMenu) OpenMenu->Hot = 0; return; }       /* F10 */
    CrashWhat = "a key"; CrashWin = w->Title;
    if (w->Key && w->Key(w, k)) return;
    if (CtrlKey(w, k)) return;
    if (k == K_ESC && (w->Flags & WS_DIALOG)) { WinClose(w); return; }
    if (ShellHook) ShellHook(k);
}

/* ------------------------------------------------------------------ the loop */
static DWORD LastTick;

DWORD InputTick;                /* when the mouse or the keyboard was last used */
void (*IdleHook)(void);         /* each tick (the screen saver watches the time since InputTick) */
DWORD StepCount, PaintCount;   /* times round the loop, and repaints (System Monitor) */
static void Step(void)
{
    int k;
    DWORD t;
    static int mx, my, mb;
    CrashAlive();
    MouseRead();
    t = Ticks();
    if (MouseX != mx || MouseY != my || MouseButtons != mb || !InputTick) { mx = MouseX; my = MouseY; mb = MouseButtons; InputTick = t; }
    if (MousePresses > 0) {
        /* clicks the looks missed - a tap that went down and up between two (a touch screen's, or a slow
           machine's while it draws): given as they came, so a double-click is one */
        int real = MouseButtons, extra = MousePresses - ((real & 1) && !(OldButtons & 1) ? 1 : 0);
        while (extra-- > 0) {
            if (OldButtons & 1) { MouseButtons = real & ~1; MouseEvent(); }
            MouseButtons = real | 1; MouseEvent();
            MouseButtons = real & ~1; MouseEvent();
        }
        MouseButtons = real;
    }
    MouseEvent();
    while ((k = KeyRead()) != 0) { InputTick = t; KeyEvent(k); }
    if (CtrlAltDel) { CtrlAltDel = FALSE; InputTick = t; if (ShellHook) ShellHook(K_CTRLALTDEL); }
    CursorTick();
    StepCount++;
    if (t != LastTick) {
        int i;
        static int blink;
        LastTick = t;
        for (i = 0; i < NWins; i++) if (Wins[i]->Timer && Shown(Wins[i])) { CrashWhat = "a timer"; CrashWin = Wins[i]->Title; Wins[i]->Timer(Wins[i]); }
        if (++blink >= 9) {      /* the caret blinks */
            WIN *w = NModal ? Modal[NModal - 1] : Active;
            blink = 0;
            CaretOn = !CaretOn;
            if (w && w->Focus >= 0 && w->Focus < w->NCtrl && w->Ctrl[w->Focus].Type == CT_EDIT) CtrlInvalidate(w, &w->Ctrl[w->Focus]);
        }
        SoundTick();
        if (IdleHook) { CrashWhat = "waiting"; CrashWin = NULL; IdleHook(); }
    }
    Flush();
}

void RunStep(void) { Step(); }

void RunLoop(BOOL *Done)
{
    while (!*Done) Step();
}

int RunModal(WIN *w)
{
    int result;
    if (NModal >= 8) return ID_CANCEL;
    Modal[NModal++] = w;
    ModalResult = ID_CANCEL;
    WinShow(w);
    WinActivate(w);
    while (Exists(w) && !Quit) Step();
    NModal--;
    result = ModalResult;
    return result;
}

/* ------------------------------------------------------------------ dialogs */
static void DlgCommand(WIN *w, int Id)
{
    if (Id == ID_OK || Id == ID_CANCEL || Id == ID_YES || Id == ID_NO) { w->Result = Id; WinDestroy(w); }
}

static BOOL DlgClose(WIN *w)
{
    w->Result = FindCtrl(w, ID_CANCEL) ? ID_CANCEL : (FindCtrl(w, ID_NO) && !FindCtrl(w, ID_CANCEL) ? ID_NO : ID_OK);
    return TRUE;
}

int MessageBox(WIN *Owner, const char *Title, const char *Text, int Icon, int Buttons)
{
    static const char *names[5][3] = { {0}, {"OK"}, {"OK", "Cancel"}, {"&Yes", "&No"}, {"&Yes", "&No", "Cancel"} };
    static const int ids[5][3] = { {0}, {ID_OK}, {ID_OK, ID_CANCEL}, {ID_YES, ID_NO}, {ID_YES, ID_NO, ID_CANCEL} };
    int nb = Buttons == MB_YESNOCANCEL ? 3 : Buttons == MB_OK ? 1 : 2, i;
    int tw = 0, th, ww, hh, bx;
    RECT tr;
    WIN *w;
    {   /* the text's size: wrapped at 360 */
        const char *s = Text;
        while (*s) {
            const char *e = strchr(s, '\n');
            int n = e ? (int)(e - s) : (int)strlen(s), lw = TextWidthN(&FontUi, s, n);
            if (lw > tw) tw = lw;
            s += n;
            if (*s) s++;
        }
        if (tw > 360) tw = 360;
        if (tw < 120) tw = 120;
    }
    tr = MkRect(0, 0, tw, 0);
    th = DrawTextWrap(&FontUi, tr, Text, 0, FALSE);
    ww = MAX(tw + (Icon >= 0 ? 72 : 32), nb * 82 + 20) + 2 * FRAME;
    hh = MAX(th, Icon >= 0 ? 34 : 0) + 72 + CAPTION + 2 * FRAME;
    w = WinCreate(Title, -1, 0, 0, ww, hh, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
    if (!w) return ID_CANCEL;
    WinCenter(w);
    w->Owner = Owner;
    w->Command = DlgCommand;
    w->Close = DlgClose;
    if (Icon >= 0) { CTRL *c = AddCtrl(w, CT_ICON, 0, 14, 14, 32, 32, ""); c->Value = Icon; }
    AddCtrl(w, CT_LABEL, 0, Icon >= 0 ? 60 : 16, th < 30 && Icon >= 0 ? 14 + (32 - th) / 2 : 16, tw + 4, th + 2, Text);
    bx = (w->Client.w - (nb * 82 - 6)) / 2;
    for (i = 0; i < nb; i++) {
        CTRL *c = AddCtrl(w, CT_BUTTON, ids[Buttons][i], bx + i * 82, w->Client.h - 34, 76, 23, names[Buttons][i]);
        if (i == 0) { c->Flags |= CF_DEFAULT; w->Focus = w->NCtrl - 1; }
    }
    SoundPlay(Icon == ICO_ERROR ? SND_CRITICAL : Icon == ICO_WARN ? SND_EXCLAMATION : Icon == ICO_INFO ? SND_ASTERISK :
              Icon == ICO_QUESTION ? SND_QUESTION : SND_DEFAULT);
    return RunModal(w);
}

BOOL InputBox(WIN *Owner, const char *Title, const char *Prompt, char *Buf, int Len)
{
    /* the prompt is wrapped to the dialog's width; the dialog grows down to fit it */
    int ph = DrawTextWrap(&FontUi, MkRect(0, 0, 330, 0), Prompt, 0, FALSE), r;
    WIN *w;
    CTRL *e;
    if (ph < FontUi.Height) ph = FontUi.Height;
    w = WinCreate(Title, -1, 0, 0, 360, 120 + ph, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
    if (!w) return FALSE;
    WinCenter(w);
    w->Owner = Owner; w->Command = DlgCommand; w->Close = DlgClose;
    AddCtrl(w, CT_LABEL, 0, 12, 12, 330, ph + 2, Prompt);
    e = AddCtrl(w, CT_EDIT, 100, 12, 22 + ph, 328, 22, Buf);
    w->Focus = w->NCtrl - 1;
    e->SelFrom = 0;
    AddCtrl(w, CT_BUTTON, ID_OK, 174, 58 + ph, 76, 23, "OK")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, ID_CANCEL, 256, 58 + ph, 76, 23, "Cancel");
    /* the text is read before the dialog goes */
    {
        static char keep[128];
        WIN *save = w;
        (void)save;
        Modal[NModal] = NULL;
        w->Destroy = NULL;
        r = ID_CANCEL;
        if (NModal < 8) {
            Modal[NModal++] = w;
            ModalResult = ID_CANCEL;
            WinShow(w); WinActivate(w);
            while (Exists(w) && !Quit) {
                strncpy(keep, e->Buf, sizeof(keep) - 1);
                Step();
            }
            NModal--;
            r = ModalResult;
        }
        if (r == ID_OK) { strncpy(Buf, keep, Len - 1); Buf[Len - 1] = 0; }
    }
    return r == ID_OK;
}

/* ------------------------------------------------------------------ the Open and Save As dialog */
typedef struct {
    char Dir[80], Filter[16];
    char *Names[200];
    int Icons[200];
    int Count;
    char Out[96];
} FILEDLG;
static FILEDLG *Fd;

static BOOL WildMatch(const char *pat, const char *name)
{
    /* "*.TXT" style, or "*.*" */
    const char *dot = strrchr(name, '.');
    if (!strcmp(pat, "*.*")) return TRUE;
    if (pat[0] == '*' && pat[1] == '.') return dot && !stricmp(dot + 1, pat + 2);
    return !stricmp(pat, name);
}

static void FdFill(WIN *w)
{
    struct find_t f;
    char spec[96];
    int i;
    CTRL *list = FindCtrl(w, 200);
    for (i = 0; i < Fd->Count; i++) free(Fd->Names[i]);
    Fd->Count = 0;
    sprintf(spec, "%s%s*.*", Fd->Dir, Fd->Dir[strlen(Fd->Dir) - 1] == '\\' ? "" : "\\");
    if (strlen(Fd->Dir) > 3) { Fd->Names[Fd->Count] = strdup(".."); Fd->Icons[Fd->Count++] = ICO_FOLDEROPEN; }
    /* folders first, then the matching files */
    if (_dos_findfirst(spec, _A_SUBDIR, &f) == 0) do {
        if ((f.attrib & _A_SUBDIR) && f.name[0] != '.' && Fd->Count < 200) { Fd->Names[Fd->Count] = strdup(f.name); Fd->Icons[Fd->Count++] = ICO_FOLDER; }
    } while (_dos_findnext(&f) == 0);
    if (_dos_findfirst(spec, _A_NORMAL | _A_RDONLY | _A_ARCH, &f) == 0) do {
        if (!(f.attrib & _A_SUBDIR) && WildMatch(Fd->Filter, f.name) && Fd->Count < 200) { Fd->Names[Fd->Count] = strdup(f.name); Fd->Icons[Fd->Count++] = ICO_DOC; }
    } while (_dos_findnext(&f) == 0);
    list->Items = (const char **)Fd->Names; list->Icons = Fd->Icons; list->Count = Fd->Count; list->Value = -1; list->Top = 0;
    CtrlSetText(w, 201, Fd->Dir);
    CtrlInvalidate(w, list);
}

static void FdCommand(WIN *w, int Id)
{
    CTRL *list = FindCtrl(w, 200), *name = FindCtrl(w, 202);
    if (Id == 200 && list->Value >= 0 && Fd->Icons[list->Value] == ICO_DOC) { EditSet(name, Fd->Names[list->Value]); CtrlInvalidate(w, name); }
    if (Id == 10200 && list->Value >= 0) {
        if (Fd->Icons[list->Value] != ICO_DOC) {
            if (!strcmp(Fd->Names[list->Value], "..")) { char *s = strrchr(Fd->Dir, '\\'); if (s) { if (s == Fd->Dir + 2) s[1] = 0; else *s = 0; } }
            else { if (Fd->Dir[strlen(Fd->Dir) - 1] != '\\') strcat(Fd->Dir, "\\"); strcat(Fd->Dir, Fd->Names[list->Value]); }
            FdFill(w);
            return;
        }
        Id = ID_OK;
    }
    if (Id == 203 || Id == 204) { sprintf(Fd->Dir, "%c:\\", Id == 203 ? 'A' : 'C'); FdFill(w); return; }
    if (Id == ID_OK) {
        char *n = name->Buf;
        if (!n[0]) return;
        if (n[1] == ':' || n[0] == '\\') strcpy(Fd->Out, n);
        else sprintf(Fd->Out, "%s%s%s", Fd->Dir, Fd->Dir[strlen(Fd->Dir) - 1] == '\\' ? "" : "\\", n);
        if (!strchr(n, '.') && strcmp(Fd->Filter, "*.*")) strcat(Fd->Out, Fd->Filter + 1);
        w->Result = ID_OK;
        WinDestroy(w);
        return;
    }
    if (Id == ID_CANCEL) { w->Result = ID_CANCEL; WinDestroy(w); }
}

BOOL FileDialog(WIN *Owner, BOOL Save, const char *Title, const char *Filter, char *Path)
{
    WIN *w = WinCreate(Title, -1, 0, 0, 400, 300, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
    int r, i;
    if (!w) return FALSE;
    Fd = (FILEDLG *)calloc(1, sizeof(FILEDLG));
    if (!Fd) { free(w); return FALSE; }
    strncpy(Fd->Filter, Filter, sizeof(Fd->Filter) - 1);
    if (Path[0] && strrchr(Path, '\\')) { strncpy(Fd->Dir, Path, sizeof(Fd->Dir) - 1); *strrchr(Fd->Dir, '\\') = 0; if (strlen(Fd->Dir) == 2) strcat(Fd->Dir, "\\"); }
    else getcwd(Fd->Dir, sizeof(Fd->Dir));
    WinCenter(w);
    w->Owner = Owner; w->Command = FdCommand; w->Close = DlgClose;
    AddCtrl(w, CT_LABEL, 0, 10, 10, 60, 16, Save ? "Save &in:" : "Look &in:");
    AddCtrl(w, CT_LABEL, 201, 70, 8, 210, 20, Fd->Dir)->Flags |= CF_SUNKEN | CF_FIT;
    AddCtrl(w, CT_BUTTON, 203, 288, 7, 44, 22, "A:");
    AddCtrl(w, CT_BUTTON, 204, 336, 7, 44, 22, "C:");
    AddCtrl(w, CT_LIST, 200, 10, 36, 370, 160, "");
    AddCtrl(w, CT_LABEL, 0, 10, 208, 70, 16, "File &name:");
    AddCtrl(w, CT_EDIT, 202, 84, 205, 200, 22, strrchr(Path, '\\') ? strrchr(Path, '\\') + 1 : Path);
    AddCtrl(w, CT_LABEL, 0, 10, 236, 280, 16, Filter);
    AddCtrl(w, CT_BUTTON, ID_OK, 300, 204, 80, 23, Save ? "&Save" : "&Open")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, ID_CANCEL, 300, 232, 80, 23, "Cancel");
    w->Focus = 6;
    FdFill(w);
    r = RunModal(w);
    if (r == ID_OK) strcpy(Path, Fd->Out);
    for (i = 0; i < Fd->Count; i++) free(Fd->Names[i]);
    free(Fd);
    Fd = NULL;
    return r == ID_OK;
}
