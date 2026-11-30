/*
 * desk.c - Apex97's desktop as it looks: its colour, pattern or wallpaper, its icons (and the desktop
 * theme's set of them), and the taskbar.
 *
 * Apex97 draws it, and so do the Apex97 programs it hands the computer over to (Apex Office 97, Apex
 * Office 97 Setup, Apex Plus! 97 Setup): each keeps the screen as Apex97 left it and draws the same
 * desktop wherever one of its windows uncovers it, so nothing on the screen changes but the windows.
 */
#include "a97.h"
#include "wm.h"
#include <dos.h>

/* ------------------------------------------------------------------ the icons */
const DESKICON DeskIcons[DESK_COUNT] = {
    { "My Computer", ICO_COMPUTER, DI_COMPUTER },
    { "My Documents", ICO_DOCUMENTS, DI_DOCS },
    { "Garbage Bin", ICO_BIN, DI_BIN },
    { "APEX-DOS Prompt", ICO_DOS, DI_DOS },
    { "Apex Explorer", ICO_EXPLORER, DI_EXPLORER },
};
BOOL DeskShowIcons = TRUE;
int DeskSel = -1;

RECT DeskIconRect(int i) { return Set.LargeIcons ? MkRect(6, 6 + i * 88, 84, 84) : MkRect(8, 8 + i * 72, 76, 66); }

/* the icon each shows: its own, or the one Display's Plus! tab chose (My Computer, My Documents, the Bin) */
static int DeskIconOf(int i)
{
    const DESKICON *d = &DeskIcons[i];
    int k = d->Kind == DI_COMPUTER ? 0 : d->Kind == DI_DOCS ? 1 : d->Kind == DI_BIN ? 2 : -1;
    BOOL full = d->Kind == DI_BIN && BinHasItems();
    int icon = full ? ICO_BINFULL : d->Icon;
    if (full) k = 3;
    if (k >= 0 && Set.DeskIcon[k] >= 0 && Set.DeskIcon[k] < ICO_COUNT && Icon32[Set.DeskIcon[k]].Bits) icon = Set.DeskIcon[k];
    if (!Icon32[icon].Bits) icon = d->Icon;
    return icon;
}

/* the large (48 x 48) icons wanted: the desktop's, and what they were changed to */
BOOL DeskWants48(int Id)
{
    int i;
    for (i = 0; i < DESK_COUNT; i++) if (DeskIcons[i].Icon == Id) return TRUE;
    for (i = 0; i < 4; i++) if (Set.DeskIcon[i] == Id) return TRUE;
    return Id == ICO_BINFULL;
}
int DeskIconAt(int x, int y)
{
    int i;
    for (i = 0; i < DESK_COUNT; i++) { RECT r = DeskIconRect(i); if (RectHit(&r, x, y)) return i; }
    return -1;
}

BOOL BinHasItems(void)
{
    struct find_t f;
    char spec[96];
    sprintf(spec, "%s\\GARBAGE\\*.*", HomeDir);
    if (_dos_findfirst(spec, _A_NORMAL | _A_ARCH | _A_RDONLY, &f) == 0) do {
        if (stricmp(f.name, "INFO.TXT")) return TRUE;
    } while (_dos_findnext(&f) == 0);
    return FALSE;
}

/* ------------------------------------------------------------------ wallpaper */
static PACKPIC Wall;

void WallReload(void)
{
    char p[96];
    PackFree(&Wall);
    if (!Set.Wallpaper[0]) return;
    sprintf(p, "%s\\THEMES\\%s", HomeDir, Set.Wallpaper);
    if (!PackLoad(p, &Wall)) PackFree(&Wall);
}

void WallFree(void) { PackFree(&Wall); _fheapshrink(); }
BOOL WallShown(void) { return Wall.Data != NULL; }

/* a picture as it looks on the whole screen in Mode (0 centred, 1 tiled, 2 stretched), drawn into Scr
   (the screen itself, or a small one for a preview) where Clip allows */
void WallPaintPic(PACKPIC *p, int Mode, RECT Scr, BYTE Back)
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

void WallPaint(RECT Scr) { WallPaintPic(&Wall, Set.WallMode, Scr, Sc.Desktop); }

/* ------------------------------------------------------------------ icon sets */
/* "A97ICO1", 0, a count, then for each: its icon number (0xFFFF, 0xFFFE: the screen saver's flying
   object, two frames), 32 x 32 pixels, 16 x 16 pixels (C_CLEAR see-through). Only the icons this
   program loaded are replaced (Apex Office 97 keeps few). */
static BYTE FAR *Orig32[ICO_COUNT], FAR *Orig16[ICO_COUNT];
PIC DeskSprite[2];

static BYTE FAR *Dup(const BYTE *b, unsigned n) { BYTE FAR *d = (BYTE FAR *)_fmalloc(n); if (d) _fmemcpy(d, b, n); return d; }

static void IconsRestore(void)
{
    int k;
    for (k = 0; k < ICO_COUNT; k++) {
        if (Orig32[k]) { _ffree(Icon32[k].Bits); Icon32[k].Bits = Orig32[k]; Orig32[k] = NULL; }
        if (Orig16[k]) { _ffree(Icon16[k].Bits); Icon16[k].Bits = Orig16[k]; Orig16[k] = NULL; }
    }
    for (k = 0; k < 2; k++) { if (DeskSprite[k].Bits) _ffree(DeskSprite[k].Bits); DeskSprite[k].Bits = NULL; }
}

/* Want: NULL, all of them into Icon32/Icon16 (and the sprite); or 3 PICs for a preview (My Computer, My
   Documents, the Bin) */
BOOL AicRead(const char *Name, PIC *Want)
{
    char p[96], sig[8];
    FILE *f;
    WORD n, i, id;
    static BYTE b32[1024], b16[256];
    sprintf(p, "%s\\THEMES\\%s", HomeDir, Name);
    if ((f = fopen(p, "rb")) == NULL) return FALSE;
    if (fread(sig, 1, 8, f) != 8 || memcmp(sig, "A97ICO1", 7) || fread(&n, 2, 1, f) != 1) { fclose(f); return FALSE; }
    for (i = 0; i < n; i++) {
        if (fread(&id, 2, 1, f) != 1 || fread(b32, 1, 1024, f) != 1024 || fread(b16, 1, 256, f) != 256) break;
        if (Want) {
            int k = id == ICO_COMPUTER ? 0 : id == ICO_DOCUMENTS ? 1 : id == ICO_BIN ? 2 : -1;
            if (k >= 0 && !Want[k].Bits) { Want[k].W = Want[k].H = 32; Want[k].Bits = Dup(b32, 1024); }
        } else if (id >= 0xFFFE) {
            PIC *s = &DeskSprite[0xFFFF - id];
            if (!s->Bits && DeskSpriteWanted) { s->W = s->H = 32; s->Bits = Dup(b32, 1024); }
        } else if (id < ICO_COUNT && Icon32[id].Bits && !Orig32[id]) {
            BYTE FAR *a = Dup(b32, 1024), FAR *b = Icon16[id].Bits ? Dup(b16, 256) : NULL;
            if (a && (b || !Icon16[id].Bits)) {
                Orig32[id] = Icon32[id].Bits; Icon32[id].Bits = a;
                if (b) { Orig16[id] = Icon16[id].Bits; Icon16[id].Bits = b; }
            } else { if (a) _ffree(a); if (b) _ffree(b); }
        }
    }
    fclose(f);
    return TRUE;
}
BOOL DeskSpriteWanted = TRUE;

void IconsReload(void)
{
    IconsRestore();
    if (Set.Icons[0]) AicRead(Set.Icons, NULL);
}

/* the icons from APEX97.RES again, after Plus!'s settings changed: 16 or 256 colours, large or not (only
   those already loaded: Apex Office keeps few) */
void IconsRefresh(void)
{
    char p[96];
    static BYTE had[ICO_COUNT];
    int k;
    IconsRestore();
    for (k = 0; k < ICO_COUNT; k++) {
        had[k] = Icon32[k].Bits != NULL;
        if (Icon32[k].Bits) _ffree(Icon32[k].Bits);
        if (Icon16[k].Bits) _ffree(Icon16[k].Bits);
        if (Icon48[k].Bits) _ffree(Icon48[k].Bits);
        Icon32[k].Bits = Icon16[k].Bits = Icon48[k].Bits = NULL;
    }
    sprintf(p, "%s\\APEX97.RES", HomeDir);
    ResIconsOnly = TRUE;
    ResLoad(p);
    ResIconsOnly = FALSE;
    for (k = 0; k < ICO_COUNT; k++) if (!had[k] && Icon32[k].Bits) { _ffree(Icon32[k].Bits); Icon32[k].Bits = NULL; if (Icon16[k].Bits) { _ffree(Icon16[k].Bits); Icon16[k].Bits = NULL; } }
    if (Set.Icons[0]) AicRead(Set.Icons, NULL);
}

/* ------------------------------------------------------------------ the desktop */
static const BYTE Patterns[8][8] = {
    {0}, {0x88, 0x00, 0x22, 0x00, 0x88, 0x00, 0x22, 0x00}, {0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55},
    {0x00, 0x7E, 0x42, 0x5A, 0x5A, 0x42, 0x7E, 0x00}, {0x81, 0x42, 0x24, 0x18, 0x18, 0x24, 0x42, 0x81},
    {0x10, 0x38, 0x7C, 0xFE, 0x7C, 0x38, 0x10, 0x00}, {0xF0, 0xF0, 0xF0, 0xF0, 0x0F, 0x0F, 0x0F, 0x0F}, {0x80, 0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01},
};

/* the desktop where Clip says: its colour, the wallpaper or the pattern, the icons */
void DeskDraw(void)
{
    int i;
    BOOL wall = WallShown();
    FillRect(Clip.x, Clip.y, Clip.w, Clip.h, Sc.Desktop);
    if (wall) WallPaint(MkRect(0, 0, ScreenW, ScreenH));
    else if (Set.Pattern > 0 && Set.Pattern < 8) {
        static BYTE line[1288];
        int x, y;
        for (y = Clip.y; y < Clip.y + Clip.h; y++) {      /* a row at a time, not a pixel */
            BYTE row = Patterns[Set.Pattern][y & 7];
            if (!row) continue;
            for (x = Clip.x; x < Clip.x + Clip.w && x - Clip.x < 1280; x++) line[x - Clip.x] = row & (0x80 >> (x & 7)) ? C_BLACK : C_CLEAR;
            BlitRow(Clip.x, y, Clip.w, (BYTE FAR *)line, TRUE);
        }
    }
    for (i = 0; DeskShowIcons && i < DESK_COUNT; i++) {
        const DESKICON *d = &DeskIcons[i];
        RECT r = DeskIconRect(i);
        int tw = TextWidth(&FontUi, d->Name), icon, is = 32, ty = 36;
        BOOL sel = i == DeskSel;
        PIC *pic;
        if (!RectOverlap(&r, &Clip)) continue;
        icon = DeskIconOf(i);
        pic = &Icon32[icon];
        if (Set.LargeIcons && Icon48[icon].Bits) { pic = &Icon48[icon]; is = 48; ty = 52; }
        if (wall && !sel) {     /* over a wallpaper, the names on the desktop's colour */
            const char *sp = strchr(d->Name, ' ');
            if (tw > r.w && sp) {
                int n = (int)(sp - d->Name), w1 = TextWidthN(&FontUi, d->Name, n), w2 = TextWidth(&FontUi, sp + 1), mw = MAX(w1, w2);
                FillRect(r.x + (r.w - mw) / 2 - 1, r.y + ty - 1, mw + 2, 2 * FontUi.Height + 2, Sc.Desktop);
            } else FillRect(r.x + (r.w - tw) / 2 - 1, r.y + ty - 1, tw + 2, FontUi.Height + 2, Sc.Desktop);
        }
        if (sel) DrawPicDim(pic, r.x + (r.w - is) / 2, r.y, Sc.Highlight);
        else DrawPic(pic, r.x + (r.w - is) / 2, r.y);
        if (tw > r.w) {     /* two lines */
            const char *sp = strchr(d->Name, ' ');
            int n = sp ? (int)(sp - d->Name) : (int)strlen(d->Name);
            int w1 = TextWidthN(&FontUi, d->Name, n), w2 = TextWidth(&FontUi, d->Name + n + 1);
            if (sel) { FillRect(r.x + (r.w - MAX(w1, w2)) / 2 - 2, r.y + ty - 1, MAX(w1, w2) + 4, 2 * FontUi.Height + 2, Sc.Highlight); }
            DrawTextN(&FontUi, r.x + (r.w - w1) / 2, r.y + ty, d->Name, n, sel ? Sc.HighlightText : C_WHITE);
            DrawText(&FontUi, r.x + (r.w - w2) / 2, r.y + ty + FontUi.Height, d->Name + n + 1, sel ? Sc.HighlightText : C_WHITE);
        } else {
            if (sel) FillRect(r.x + (r.w - tw) / 2 - 2, r.y + ty - 1, tw + 4, FontUi.Height + 2, Sc.Highlight);
            DrawText(&FontUi, r.x + (r.w - tw) / 2, r.y + ty, d->Name, sel ? Sc.HighlightText : C_WHITE);
        }
    }
}

/* ------------------------------------------------------------------ the taskbar */
char TaskClock[12];

/* the windows with a button, in order */
int TaskWindows(WIN **Out)
{
    int i, n = 0;
    for (i = 0; i < NWins; i++) {
        WIN *w = Wins[i];
        if (w->Visible && !(w->Flags & (WS_NOTASK | WS_POPUP | WS_DESKTOP | WS_TOPMOST))) Out[n++] = w;
    }
    return n;
}

static int ButtonW(int n) { return n ? MIN(160, (ScreenW - 64 - 72) / n) : 0; }

/* the clock's text; TRUE if it changed */
BOOL TaskClockTick(void)
{
    struct dostime_t t;
    char s[12];
    int h;
    _dos_gettime(&t);
    h = t.hour % 12;
    sprintf(s, "%d:%02d %s", h ? h : 12, t.minute, t.hour < 12 ? "AM" : "PM");
    if (!strcmp(s, TaskClock)) return FALSE;
    strcpy(TaskClock, s);
    return TRUE;
}

void TaskbarDraw(WIN *w, BOOL StartDown)
{
    static WIN *list[MAXWIN];
    RECT r = w->R;
    int i, bw, x, n;
    FillRect(r.x, r.y, r.w, r.h, Sc.Face);
    HLine(r.x, r.y + 1, r.w, Sc.Light);
    {   /* Start */
        RECT b = MkRect(r.x + 2, r.y + 4, 56, 22);
        Bevel(b.x, b.y, b.w, b.h, StartDown);
        DrawPic(&LogoSmall, b.x + 4 + StartDown, b.y + 3 + StartDown);
        DrawText(&FontBold, b.x + 23 + StartDown, b.y + 5 + StartDown, "Start", Sc.Text);
        if (StartDown) DotFrame(b.x + 3, b.y + 3, b.w - 6, b.h - 6, Sc.Text);
    }
    n = TaskWindows(list);
    bw = ButtonW(n);
    x = r.x + 62;
    for (i = 0; i < n; i++) {
        WIN *t = list[i];
        BOOL on = t == Active && !t->Minimized;
        RECT b = MkRect(x, r.y + 4, bw - 3, 22);
        if (on) {   /* pressed, with a checked face */
            static BYTE row[168];
            int yy, xx;
            FillRect(b.x, b.y, b.w, b.h, Sc.Light);
            for (yy = b.y + 2; yy < b.y + b.h - 2; yy++) {     /* (a row at a time) */
                for (xx = 0; xx < b.w - 4 && xx < 168; xx++) row[xx] = ((xx + yy) & 1) ? C_CLEAR : Sc.Face;
                BlitRow(b.x + 2, yy, MIN(b.w - 4, 168), (BYTE FAR *)row, TRUE);
            }
        }
        Bevel(b.x, b.y, b.w, b.h, on);
        if (t->Icon >= 0 && Icon16[t->Icon].Bits) DrawPic(&Icon16[t->Icon], b.x + 4 + on, b.y + 3 + on);
        DrawTextFit(on ? &FontBold : &FontUi, b.x + 23 + on, b.y + 5 + on, t->Title, Sc.Text, b.w - 28);
        x += bw;
    }
    if (Set.ShowClock) {    /* the tray: the speaker and the clock */
        RECT t = MkRect(r.x + r.w - 70, r.y + 4, 68, 22);
        Bevel1(t.x, t.y, t.w, t.h, TRUE);
        DrawPic(&Icon16[ICO_SOUND], t.x + 3, t.y + 3);
        DrawText(&FontUi, t.x + t.w - 6 - TextWidth(&FontUi, TaskClock), t.y + 5, TaskClock, Sc.Text);
    }
}

/* a click at x on the taskbar's buttons: that window comes up, or goes down; TRUE if it was one */
BOOL TaskbarClick(WIN *w, int x)
{
    static WIN *list[MAXWIN];
    int n = TaskWindows(list), bw = ButtonW(n), i;
    if (x < 62 || !bw) return FALSE;
    i = (x - 62) / bw;
    if (i < 0 || i >= n) return FALSE;
    {
        WIN *t = list[i];
        if (t == Active && !t->Minimized) WinMinimize(t);
        else if (t->Minimized) WinRestore(t);
        else WinActivate(t);
    }
    InvalidateWin(w);
    return TRUE;
}

/* the taskbar's place (Taskbar Properties): on top of the windows or among them; tucked away (two pixels
   showing) or out */
static int TaskHidden = -1;          /* (-1: not yet known - tucked away from the start, with Auto hide) */
void TaskbarPlace(void)
{
    int flags = (Set.TaskOnTop ? WS_TOPMOST : WS_DESKTOP) | WS_NOTASK;
    if (!TaskbarWin) return;
    if (TaskHidden < 0) TaskHidden = Set.TaskAutoHide;
    if (!Set.TaskAutoHide) TaskHidden = FALSE;
    if (TaskbarWin->Flags != flags) { TaskbarWin->Flags = flags; WinRelayer(TaskbarWin); }
    WinMove(TaskbarWin, 0, TaskHidden ? ScreenH - 2 : ScreenH - TASKH, ScreenW, TASKH);
    WorkArea = MkRect(0, 0, ScreenW, Set.TaskOnTop && !Set.TaskAutoHide ? ScreenH - TASKH : ScreenH);
    InvalidateWin(TaskbarWin);
}

/* each tick, with Auto hide: out when the pointer reaches the bottom edge, away when it leaves */
void TaskbarAutoHide(void)
{
    BOOL want;
    if (!Set.TaskAutoHide || !TaskbarWin) return;
    want = MouseY >= ScreenH - 2 || OpenMenu != NULL || (!TaskHidden && MouseY >= ScreenH - TASKH - 6);
    if (want == TaskHidden) { TaskHidden = !want; TaskbarPlace(); }
}

/* ------------------------------------------------------------------ handing over */
/* everything but the desktop and taskbar gone from the screen (and an icon's highlight), ready for the
   next program to keep the screen as it is */
void DeskHandOver(void)
{
    int i;
    CloseMenus();
    for (i = NWins - 1; i >= 0; i--) if (Wins[i] != DesktopWin && Wins[i] != TaskbarWin) WinDestroy(Wins[i]);
    if (DeskSel >= 0) { Invalidate(DeskIconRect(DeskSel)); DeskSel = -1; }
    Flush();
    CursorHide();
    GfxHandOver();
}

/* ------------------------------------------------------------------ taking over */
/* the desktop theme's looks: its pointers, wallpaper and icons */
void DeskLoadLooks(void)
{
    char p[96];
    if (Set.Cursors[0]) { sprintf(p, "%s\\THEMES\\%s", HomeDir, Set.Cursors); CursorLoad(p); }
    WallReload();
    IconsReload();
}

static void BarPaint(WIN *w) { TaskbarDraw(w, FALSE); }
static void BarMouse(WIN *w, int Ev, int x, int y) { if (Ev == M_DOWN) TaskbarClick(w, x); (void)y; }
static void BarTimer(WIN *w) { if (TaskClockTick()) Invalidate(MkRect(w->R.x + w->R.w - 70, w->R.y, 70, w->R.h)); TaskbarAutoHide(); }
static void BarChanged(void) { if (TaskbarWin) InvalidateWin(TaskbarWin); }
static void DeskWinPaint(WIN *w) { DeskDraw(); (void)w; }

/* a program Apex97 handed over to (a Setup): Apex97's desktop and taskbar, as Apex97 left them on the
   screen (drawn afresh only if it wasn't kept) */
void DeskTakeOver(void)
{
    WorkArea = MkRect(0, 0, ScreenW, ScreenH - TASKH);
    DesktopWin = WinCreate("Desktop", -1, 0, 0, ScreenW, ScreenH, WS_DESKTOP | WS_NOTASK);
    DesktopWin->Paint = DeskWinPaint;
    WinShow(DesktopWin);
    TaskbarWin = WinCreate("Taskbar", -1, 0, ScreenH - TASKH, ScreenW, TASKH, WS_TOPMOST | WS_NOTASK);
    TaskbarWin->Paint = BarPaint; TaskbarWin->Mouse = BarMouse; TaskbarWin->Timer = BarTimer;
    WinShow(TaskbarWin);
    TaskClockTick();
    TaskbarChanged = BarChanged;
    TaskbarPlace();
    if (GfxKept) InvalidateWin(TaskbarWin);
    else Invalidate(MkRect(0, 0, ScreenW, ScreenH));
}

/* ------------------------------------------------------------------ a Setup's backdrop */
/* As the installers of the day did on Windows: a picture filling the screen above the desktop's icons,
   below Setup's own windows and the taskbar (it's in the desktop's layer, so a click never brings it
   up), with Setup's name across the top. The picture (a .WAL, 320 x 240) is stretched to fit. */
static PACKPIC Backdrop;
static const char *BackTitle, *BackLine;

static void BackdropPaint(WIN *w)
{
    RECT r = w->R;
    if (Backdrop.Data) WallPaintPic(&Backdrop, 2, r, C_NAVY);
    else FillRect(Clip.x, Clip.y, Clip.w, Clip.h, C_NAVY);
    if (FontTitle.Bits && Clip.y < r.y + 70) {
        DrawTextScaled(&FontTitle, r.x + 19, r.y + 9, BackTitle, C_BLACK, 2);
        DrawTextScaled(&FontTitle, r.x + 16, r.y + 6, BackTitle, C_WHITE, 2);
        if (BackLine) DrawText(&FontBold, r.x + 20, r.y + 52, BackLine, C_YELLOW);
    }
}

WIN *SetupBackdrop(const char *Picture, const char *Title, const char *Line)
{
    WIN *w = WinCreate(Title, -1, 0, 0, ScreenW, ScreenH - TASKH, WS_DESKTOP | WS_NOTASK);
    if (!w) return NULL;
    BackTitle = Title; BackLine = Line;
    if (!PackLoad(Picture, &Backdrop)) PackFree(&Backdrop);
    w->Paint = BackdropPaint;
    WinShow(w);
    return w;
}
