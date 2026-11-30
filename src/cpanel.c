/*
 * cpanel.c - the Control Panel and its applets: Display, Mouse, Date/Time, Sounds, System.
 */
#include "apps.h"
#include <ctype.h>

BOOL ShellResize(void);

/* ------------------------------------------------------------------ the Control Panel window */
static const struct { const char *Name; int Icon, Which; } Applets[] = {
    { "Date/Time", ICO_CLOCK, CPL_DATETIME }, { "Display", ICO_DISPLAY, CPL_DISPLAY }, { "Mouse", ICO_MOUSE, CPL_MOUSE },
    { "Sounds", ICO_SOUND, CPL_SOUNDS }, { "System", ICO_SYSTEM, CPL_SYSTEM },
    { "Desktop Themes", ICO_THEMES, CPL_THEMES },        /* (once Apex Plus! 97 is installed) */
};
static int NAPPLET = 5;

static RECT AppletRect(WIN *w, int i) { int cols = MAX((w->Client.w - 8) / 80, 1); return MkRect(w->Client.x + 6 + (i % cols) * 80, w->Client.y + 6 + (i / cols) * 66, 80, 62); }

static void CpPaint(WIN *w)
{
    int i;
    FillRect(w->Client.x, w->Client.y, w->Client.w, w->Client.h, Sc.Window);
    Bevel(w->Client.x, w->Client.y, w->Client.w, w->Client.h, TRUE);
    for (i = 0; i < NAPPLET; i++) {
        RECT r = AppletRect(w, i);
        BOOL sel = i == w->Tag;
        int tw = TextWidth(&FontUi, Applets[i].Name);
        if (sel) DrawPicDim(&Icon32[Applets[i].Icon], r.x + 24, r.y + 4, Sc.Highlight); else DrawPic(&Icon32[Applets[i].Icon], r.x + 24, r.y + 4);
        if (sel) FillRect(r.x + (r.w - tw) / 2 - 2, r.y + 39, tw + 4, FontUi.Height + 1, Sc.Highlight);
        DrawText(&FontUi, r.x + (r.w - tw) / 2, r.y + 39, Applets[i].Name, sel ? Sc.HighlightText : Sc.WindowText);
    }
}

static void CpMouse(WIN *w, int Ev, int x, int y)
{
    int i;
    if (Ev != M_DOWN && Ev != M_DBL) return;
    for (i = 0; i < NAPPLET; i++) {
        RECT r = AppletRect(w, i);
        if (RectHit(&r, x + w->Client.x, y + w->Client.y)) {
            if (w->Tag != i) { w->Tag = i; InvalidateWin(w); }
            if (Ev == M_DBL) OpenApplet(Applets[i].Which);
            return;
        }
    }
    if (w->Tag != -1) { w->Tag = -1; InvalidateWin(w); }
}

static BOOL CpKey(WIN *w, int k)
{
    if (k == K_ENTER && w->Tag >= 0) { OpenApplet(Applets[w->Tag].Which); return TRUE; }
    if (k == K_RIGHT || k == K_DOWN) { w->Tag = MIN(w->Tag + 1, NAPPLET - 1); InvalidateWin(w); return TRUE; }
    if (k == K_LEFT || k == K_UP) { w->Tag = MAX(w->Tag - 1, 0); InvalidateWin(w); return TRUE; }
    return FALSE;
}

void OpenControlPanel(void)
{
    WIN *w = WinCreate("Control Panel", ICO_CPANEL, 100, 60, 440, 240, WS_NORMAL);
    if (!w) return;
    NAPPLET = ThemesInstalled() ? 6 : 5;
    w->Tag = -1;
    w->Paint = CpPaint; w->Mouse = CpMouse; w->Key = CpKey; w->Resized = InvalidateWin;
    WinShow(w);
}

/* ------------------------------------------------------------------ Display */
static const char *SchemeNames[] = { "Apex Standard", "Teal", "Slate", "Rose", "High Contrast", "The Theme's Own" };
static const char *PatternNames[] = { "(None)", "Dots", "Checks", "Boxes", "Diamonds", "Stars", "Squares", "Lines" };
static const BYTE DeskColors[12] = { C_TEAL, C_NAVY, C_BLACK, C_GREEN, C_MAROON, C_PURPLE, C_GREY, CUBE(0, 2, 3), CUBE(2, 0, 2), CUBE(1, 2, 1), CUBE(3, 1, 1), CUBE(1, 1, 2) };
static SETTINGS DispOld;
static const char *WallItems[40];
static char WallFiles[40][13], WallNames[40][32];
static int NWall;
static const char *WallModes[] = { "Centre", "Tile", "Stretch" };

static void DispPreview(WIN *w)
{
    /* a small screen: the desktop, a window in the chosen scheme */
    RECT r = MkRect(w->Client.x + 110, w->Client.y + 12, 160, 112), s;
    SCHEME keep = Sc;
    int y;
    FillRect(w->Client.x, w->Client.y, w->Client.w, w->Client.h, Sc.Face);
    FillRect(r.x - 10, r.y - 8, r.w + 20, r.h + 26, Sc.Face);
    Bevel(r.x - 10, r.y - 8, r.w + 20, r.h + 18, FALSE);
    FillRect(r.x + r.w / 2 - 20, r.y + r.h + 10, 40, 6, Sc.Shadow);
    Bevel1(r.x - 2, r.y - 2, r.w + 4, r.h + 4, TRUE);
    ApplyScheme();
    FillRect(r.x, r.y, r.w, r.h, Sc.Desktop);
    if (Set.Wallpaper[0] && WallShown()) WallPaint(r);
    else if (Set.Pattern) for (y = r.y; y < r.y + r.h; y += 2) { int x; for (x = r.x + (y & 2); x < r.x + r.w; x += 4) PutPixel(x, y, C_BLACK); }
    s = MkRect(r.x + 18, r.y + 18, 120, 70);
    FillRect(s.x, s.y, s.w, s.h, Sc.Face); Bevel(s.x, s.y, s.w, s.h, FALSE);
    FillRect(s.x + 3, s.y + 3, s.w - 6, 12, Sc.Title);
    DrawText(&FontUi, s.x + 6, s.y + 3, "Window", Sc.TitleText);
    FillRect(s.x + 5, s.y + 20, s.w - 10, s.h - 26, Sc.Window);
    DrawText(&FontUi, s.x + 9, s.y + 24, "Text", Sc.WindowText);
    FillRect(r.x, r.y + r.h - 9, r.w, 9, Sc.Face);
    FillRect(r.x + 2, r.y + r.h - 7, 18, 6, Sc.Face); Bevel1(r.x + 2, r.y + r.h - 7, 18, 6, FALSE);
    Sc = keep;
}

static void DispRefresh(WIN *w) { InvalidateClient(w, 90, 0, 200, 150); }

/* "Do you want to keep this setting?" - and if nobody answers in 15 seconds (the screen may be blank),
   no */
static const char *SizeNames[] = { "640 x 480", "800 x 600", "1024 x 768", "1280 x 720", "1280 x 1024" };
static const int SizeWidths[] = { 640, 800, 1024, 1280, 1280 }, SizeHeights[] = { 480, 600, 768, 720, 1024 };
#define NSIZES 5
static const char *DepthNames[] = { "2 colours (mono)", "16 colours", "256 colours" };
static const int Depths[] = { 2, 16, 256 };
static int SizeIndex(void) { int k; for (k = 0; k < NSIZES; k++) if (SizeWidths[k] == Set.Width && SizeHeights[k] == Set.Height) return k; return 0; }
static int DepthIndex(void) { int k; for (k = 0; k < 3; k++) if (Depths[k] == Set.Depth) return k; return 1; }
static char KeepText[80];
static DWORD KeepStart;

static void KeepTimer(WIN *w)
{
    long left = 15 - (long)((Ticks() - KeepStart) * 10 / 182);
    CTRL *c = FindCtrl(w, 5);
    static long shown;
    if (left <= 0) { w->Result = ID_NO; c->Long = NULL; WinDestroy(w); return; }
    if (c && left != shown) {
        shown = left;
        sprintf(KeepText, "Do you want to keep this setting?\n\nThe old one comes back in %ld second%s.", left, left == 1 ? "" : "s");
        CtrlInvalidate(w, c);
    }
}
static void KeepCommand(WIN *w, int Id) { if (Id == ID_YES || Id == ID_NO) { w->Result = Id; FindCtrl(w, 5)->Long = NULL; WinDestroy(w); } }
static BOOL KeepClose(WIN *w) { w->Result = ID_NO; FindCtrl(w, 5)->Long = NULL; return TRUE; }    /* (KeepText isn't the window's to free) */

static BOOL KeepSetting(void)
{
    WIN *w = WinCreate("Monitor Settings", -1, 0, 0, 2 * FRAME + 300, 2 * FRAME + CAPTION + 112, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
    if (!w) return FALSE;
    WinCenter(w);
    KeepStart = Ticks();
    w->Timer = KeepTimer; w->Command = KeepCommand; w->Close = KeepClose;
    AddCtrl(w, CT_ICON, 0, 14, 14, 32, 32, "")->Value = ICO_QUESTION;
    strcpy(KeepText, "Do you want to keep this setting?\n\nThe old one comes back in 15 seconds.");
    AddCtrl(w, CT_LABEL, 5, 58, 14, 230, 50, "")->Long = KeepText;
    AddCtrl(w, CT_BUTTON, ID_YES, 70, 76, 76, 23, "&Yes")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, ID_NO, 154, 76, 76, 23, "&No");
    return RunModal(w) == ID_YES;
}

static void DispCommand(WIN *w, int Id)
{
    switch (Id) {
    case 10: Set.Pattern = FindCtrl(w, 10)->Value; DispRefresh(w); break;
    case 11: Set.Scheme = FindCtrl(w, 11)->Value; DispRefresh(w); break;
    case 30: break;
    case 40: case 41: {
        int k = FindCtrl(w, 40)->Value;
        if (k <= 0) Set.Wallpaper[0] = 0; else strcpy(Set.Wallpaper, WallFiles[k]);
        Set.WallMode = FindCtrl(w, 41)->Value;
        CursorSet(CUR_WAIT); WallReload(); CursorSet(CUR_ARROW);
        DispRefresh(w);
        break; }
    case 42: OpenSaverDialog(w); break;
    case ID_OK: case 3: {
        int k = FindCtrl(w, 30)->Value, depth = Depths[FindCtrl(w, 31)->Value];
        ApplyScheme();
        if (SizeWidths[k] != Set.Width || SizeHeights[k] != Set.Height || depth != Set.Depth) {
            int ow = DispOld.Width, oh = DispOld.Height, od = DispOld.Depth;
            Set.Width = SizeWidths[k]; Set.Height = SizeHeights[k]; Set.Depth = depth;
            if (MessageBox(w, "Display Properties", "Apex97 will now change the display settings.\n\nIf the screen doesn't look right, wait 15 seconds\nand the old settings come back.", ICO_INFO, MB_OKCANCEL) == ID_OK) {
                if (!ShellResize()) {           /* the card can't: back as it was */
                    Set.Width = ow; Set.Height = oh; Set.Depth = od; ShellResize();
                    MessageBox(w, "Display Properties", "Your video card can't show that screen size.", ICO_WARN, MB_OK);
                } else if (!KeepSetting()) { Set.Width = ow; Set.Height = oh; Set.Depth = od; ShellResize(); }
            } else { Set.Width = ow; Set.Height = oh; Set.Depth = od; }
            FindCtrl(w, 30)->Value = SizeIndex(); FindCtrl(w, 31)->Value = DepthIndex();
            InvalidateWin(w);
        }
        SettingsSave();
        DispOld = Set;
        Invalidate(MkRect(0, 0, ScreenW, ScreenH));
        if (Id == ID_OK) WinDestroy(w);
        break; }
    case ID_CANCEL: Set = DispOld; ApplyScheme(); WallReload(); Invalidate(MkRect(0, 0, ScreenW, ScreenH)); WinDestroy(w); break;
    default:
        if (Id >= 50 && Id < 62) { Set.Desktop = DeskColors[Id - 50]; DispRefresh(w); }
    }
}

static void DispPaintAll(WIN *w) { DispPreview(w); }

/* the close box: if anything was changed, apply it or not (Yes, No), or stay (Cancel) */
static BOOL DispClose(WIN *w)
{
    int k = FindCtrl(w, 30)->Value, depth = Depths[FindCtrl(w, 31)->Value];
    BOOL changed = memcmp(&Set, &DispOld, sizeof(Set)) != 0 || SizeWidths[k] != Set.Width || SizeHeights[k] != Set.Height || depth != Set.Depth;
    if (changed) {
        int r = MessageBox(w, "Display Properties", "Do you want to apply the changes you made?", ICO_QUESTION, MB_YESNOCANCEL);
        if (r == ID_CANCEL) return FALSE;
        if (r == ID_YES) { DispCommand(w, 3); return TRUE; }      /* (as Apply: saved, the screen redrawn) */
    }
    Set = DispOld; ApplyScheme(); WallReload(); Invalidate(MkRect(0, 0, ScreenW, ScreenH));
    return TRUE;
}

static void OpenDisplay(void)
{
    WIN *w = WinCreate("Display Properties", ICO_DISPLAY, 0, 0, 2 * FRAME + 380, 2 * FRAME + CAPTION + 404, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG);
    CTRL *c;
    int i;
    if (!w) return;
    WinCenter(w);
    DispOld = Set;
    w->Paint = DispPaintAll; w->Command = DispCommand; w->Close = DispClose;
    AddCtrl(w, CT_GROUP, 0, 10, 148, 172, 114, "Background");
    AddCtrl(w, CT_LABEL, 0, 20, 166, 60, 16, "&Pattern:");
    c = AddCtrl(w, CT_COMBO, 10, 20, 184, 150, 22, ""); c->Items = PatternNames; c->Count = 8; c->Value = Set.Pattern;
    AddCtrl(w, CT_LABEL, 0, 20, 206, 150, 16, "Colour:");
    for (i = 0; i < 12; i++) {       /* two rows of six colours */
        c = AddCtrl(w, CT_SWATCH, 50 + i, 20 + (i % 6) * 25, 224 + (i / 6) * 19, 22, 17, "");
        c->Value = DeskColors[i];
        if (DeskColors[i] == Set.Desktop) c->Flags |= CF_DEFAULT;
    }
    AddCtrl(w, CT_GROUP, 0, 192, 148, 176, 114, "Appearance");
    AddCtrl(w, CT_LABEL, 0, 202, 166, 60, 16, "&Scheme:");
    c = AddCtrl(w, CT_COMBO, 11, 202, 182, 156, 22, ""); c->Items = SchemeNames; c->Count = Set.Custom[1] != Set.Custom[5] ? 6 : 5; c->Value = Set.Scheme;
    AddCtrl(w, CT_LABEL, 0, 202, 210, 160, 16, "Wa&llpaper:");
    NWall = WallList(WallItems, WallFiles, WallNames, 40);
    c = AddCtrl(w, CT_COMBO, 40, 202, 228, 100, 22, ""); c->Items = WallItems; c->Count = NWall; c->Value = 0;
    for (i = 1; i < NWall; i++) if (!stricmp(WallFiles[i], Set.Wallpaper)) c->Value = i;
    c = AddCtrl(w, CT_COMBO, 41, 306, 228, 56, 22, ""); c->Items = WallModes; c->Count = 3; c->Value = Set.WallMode;
    AddCtrl(w, CT_GROUP, 0, 10, 268, 358, 66, "Settings");
    AddCtrl(w, CT_LABEL, 0, 20, 284, 120, 16, "&Colours:");
    c = AddCtrl(w, CT_COMBO, 31, 20, 302, 168, 22, ""); c->Items = DepthNames; c->Count = GfxIsVga() ? 2 : 3; c->Value = MIN(DepthIndex(), c->Count - 1);
    AddCtrl(w, CT_LABEL, 0, 202, 284, 120, 16, "Screen a&rea:");
    c = AddCtrl(w, CT_COMBO, 30, 202, 302, 156, 22, ""); c->Items = SizeNames; c->Count = GfxIsVga() ? 1 : NSIZES; c->Value = SizeIndex();
    AddCtrl(w, CT_BUTTON, 42, 12, 342, 110, 23, "Screen Sa&ver...");
    AddCtrl(w, CT_BUTTON, ID_OK, 120, 374, 76, 23, "OK")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, ID_CANCEL, 204, 374, 76, 23, "Cancel");
    AddCtrl(w, CT_BUTTON, 3, 288, 374, 76, 23, "&Apply");
    AddCtrl(w, CT_LABEL, 0, 132, 340, 236, 30, GfxIsVga() ? "Standard VGA: 640 x 480, in 16 colours or black and white." : "Choose a background, a window scheme, the colours and the screen size.");
    WinShow(w);
}


/* ------------------------------------------------------------------ Mouse */
static int MouseOldDbl;
static void MouseCommand(WIN *w, int Id)
{
    if (Id == 10) { Set.DoubleClick = 20 - FindCtrl(w, 10)->Value; }
    if (Id == ID_OK) { SettingsSave(); WinDestroy(w); }
    if (Id == ID_CANCEL) { Set.DoubleClick = MouseOldDbl; WinDestroy(w); }
}

static void MouseTest(WIN *w, int Ev, int x, int y)
{
    RECT t = MkRect(240, 40, 60, 60);
    if (Ev == M_DBL && RectHit(&t, x, y)) { w->Tag = !w->Tag; InvalidateClient(w, t.x, t.y, t.w, t.h); }
}

static void MousePaint(WIN *w)
{
    RECT t = MkRect(w->Client.x + 240, w->Client.y + 40, 60, 60);
    FillRect(w->Client.x, w->Client.y, w->Client.w, w->Client.h, Sc.Face);
    Bevel1(t.x, t.y, t.w, t.h, TRUE);
    FillRect(t.x + 1, t.y + 1, t.w - 2, t.h - 2, Sc.Window);
    DrawPic(&Icon32[w->Tag ? ICO_FOLDEROPEN : ICO_FOLDER], t.x + 14, t.y + 14);
}

static void OpenMouse(void)
{
    WIN *w = WinCreate("Mouse Properties", ICO_MOUSE, 0, 0, 2 * FRAME + 330, 2 * FRAME + CAPTION + 200, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG);
    CTRL *c;
    if (!w) return;
    WinCenter(w);
    MouseOldDbl = Set.DoubleClick;
    w->Paint = MousePaint; w->Command = MouseCommand; w->Mouse = MouseTest;
    AddCtrl(w, CT_GROUP, 0, 10, 10, 212, 110, "Double-click speed");
    AddCtrl(w, CT_LABEL, 0, 20, 34, 40, 16, "Slow");
    AddCtrl(w, CT_LABEL, 0, 180, 34, 40, 16, "Fast");
    c = AddCtrl(w, CT_SLIDER, 10, 20, 52, 196, 24, ""); c->Min = 2; c->Max = 18; c->Value = 20 - Set.DoubleClick;
    AddCtrl(w, CT_LABEL, 0, 20, 84, 196, 30, "Double-click the folder to try it.");
    AddCtrl(w, CT_LABEL, 0, 234, 108, 80, 16, "Test area");
    AddCtrl(w, CT_BUTTON, ID_OK, 156, 160, 76, 23, "OK")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, ID_CANCEL, 240, 160, 76, 23, "Cancel");
    WinShow(w);
}

/* ------------------------------------------------------------------ Date/Time */
static void ClockPaint(WIN *w)
{
    struct dostime_t t;
    int cx = w->Client.x + 250, cy = w->Client.y + 80, i;
    static const int s60[16] = { 0, 105, 208, 309, 407, 500, 588, 669, 743, 809, 866, 914, 951, 978, 995, 1000 };
    FillRect(w->Client.x, w->Client.y, w->Client.w, w->Client.h, Sc.Face);
    Ellipse(cx - 56, cy - 56, 113, 113, Sc.Window, TRUE);
    Ellipse(cx - 56, cy - 56, 113, 113, Sc.Shadow, FALSE);
    _dos_gettime(&t);
    for (i = 0; i < 12; i++) {
        int a = i * 5, sx, sy;
        int q = a / 15, r = a % 15;
        int sn = q == 0 ? s60[r] : q == 1 ? s60[15 - r] : q == 2 ? -s60[r] : -s60[15 - r];
        int cs = q == 0 ? s60[15 - r] : q == 1 ? -s60[r] : q == 2 ? -s60[15 - r] : s60[r];
        sx = cx + 48 * sn / 1000; sy = cy - 48 * cs / 1000;
        FillRect(sx - 1, sy - 1, 3, 3, C_NAVY);
    }
    {
        int hands[3][2], k;
        hands[0][0] = (t.hour % 12) * 5 + t.minute / 12; hands[0][1] = 28;
        hands[1][0] = t.minute; hands[1][1] = 40; hands[2][0] = t.second; hands[2][1] = 46;
        for (k = 0; k < 3; k++) {
            int a = hands[k][0] % 60, len = hands[k][1], q = a / 15, r = a % 15;
            int sn = q == 0 ? s60[r] : q == 1 ? s60[15 - r] : q == 2 ? -s60[r] : -s60[15 - r];
            int cs = q == 0 ? s60[15 - r] : q == 1 ? -s60[r] : q == 2 ? -s60[15 - r] : s60[r];
            int ex = cx + len * sn / 1000, ey = cy - len * cs / 1000;
            Line(cx, cy, ex, ey, k == 2 ? C_RED : C_BLACK);
            if (k < 2) { Line(cx + 1, cy, ex + 1, ey, C_BLACK); Line(cx, cy + 1, ex, ey + 1, C_BLACK); }
        }
    }
}

static void ClockTimer(WIN *w)
{
    struct dostime_t t;
    _dos_gettime(&t);
    if (t.second != w->Result) { w->Result = t.second; InvalidateClient(w, 190, 20, 120, 120); }
}

static void DateCommand(WIN *w, int Id)
{
    if (Id == ID_OK || Id == 3) {
        unsigned m, d, y, h, mi;
        char ap[4] = "";
        struct dosdate_t dd;
        struct dostime_t tt;
        if (sscanf(FindCtrl(w, 10)->Buf, "%u/%u/%u", &m, &d, &y) == 3 && m >= 1 && m <= 12 && d >= 1 && d <= 31 && y >= 1980 && y <= 2099) {
            dd.month = (BYTE)m; dd.day = (BYTE)d; dd.year = (WORD)y;
            _dos_setdate(&dd);
        } else { MessageBox(w, "Date/Time", "Type the date as month/day/year, such as 11/29/2026.", ICO_WARN, MB_OK); return; }
        if (sscanf(FindCtrl(w, 11)->Buf, "%u:%u %3s", &h, &mi, ap) >= 2 && mi < 60) {
            if (toupper(ap[0]) == 'P' && h < 12) h += 12;
            if (toupper(ap[0]) == 'A' && h == 12) h = 0;
            if (h < 24) { tt.hour = (BYTE)h; tt.minute = (BYTE)mi; tt.second = 0; tt.hsecond = 0; _dos_settime(&tt); }
        } else { MessageBox(w, "Date/Time", "Type the time as hours:minutes, such as 3:45 PM.", ICO_WARN, MB_OK); return; }
        InvalidateWin(w);
        if (TaskbarWin) InvalidateWin(TaskbarWin);
        if (Id == ID_OK) WinDestroy(w);
    }
    if (Id == ID_CANCEL) WinDestroy(w);
}

static void OpenDateTime(void)
{
    WIN *w = WinCreate("Date/Time Properties", ICO_CLOCK, 0, 0, 2 * FRAME + 330, 2 * FRAME + CAPTION + 210, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG);
    struct dosdate_t d;
    struct dostime_t t;
    char s[32];
    int h;
    if (!w) return;
    WinCenter(w);
    w->Paint = ClockPaint; w->Timer = ClockTimer; w->Command = DateCommand;
    _dos_getdate(&d); _dos_gettime(&t);
    AddCtrl(w, CT_LABEL, 0, 12, 20, 140, 16, "&Date (month/day/year):");
    sprintf(s, "%u/%u/%u", d.month, d.day, d.year);
    AddCtrl(w, CT_EDIT, 10, 12, 40, 150, 22, s);
    AddCtrl(w, CT_LABEL, 0, 12, 76, 140, 16, "&Time:");
    h = t.hour % 12;
    sprintf(s, "%u:%02u %s", h ? h : 12, t.minute, t.hour < 12 ? "AM" : "PM");
    AddCtrl(w, CT_EDIT, 11, 12, 96, 150, 22, s);
    AddCtrl(w, CT_BUTTON, ID_OK, 72, 170, 76, 23, "OK")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, ID_CANCEL, 156, 170, 76, 23, "Cancel");
    AddCtrl(w, CT_BUTTON, 3, 240, 170, 76, 23, "&Apply");
    WinShow(w);
}

/* ------------------------------------------------------------------ Sounds */
/* Sounds: each event's sound - Apex97's own, none, or a .WAV from MEDIA */
static char WavNames[26][13];
static const char *WavItems[26];
static int NWav;
static SETTINGS SndOld;

static void ListWavs(void)
{
    struct find_t f;
    char spec[96];
    NWav = 0;
    WavItems[NWav++] = "(Apex97's own)";
    WavItems[NWav++] = "(None)";
    sprintf(spec, "%s\\MEDIA\\*.WAV", HomeDir);
    if (_dos_findfirst(spec, _A_NORMAL | _A_ARCH | _A_RDONLY, &f) == 0) do {
        strcpy(WavNames[NWav], f.name);
        WavItems[NWav] = WavNames[NWav];
        NWav++;
    } while (NWav < 26 && _dos_findnext(&f) == 0);
}

static int WavChoice(int Event)
{
    int k;
    if (!Set.EventWav[Event][0]) return 0;
    if (Set.EventWav[Event][0] == '-') return 1;
    for (k = 2; k < NWav; k++) if (!stricmp(WavNames[k], Set.EventWav[Event])) return k;
    return 0;
}

static void SoundsCommand(WIN *w, int Id)
{
    int ev = FindCtrl(w, 10)->Value;
    if (Id == 10 && ev >= 0) { CTRL *c = FindCtrl(w, 12); c->Value = WavChoice(ev); CtrlInvalidate(w, c); }
    if (Id == 12 && ev >= 0) {
        int k = FindCtrl(w, 12)->Value;
        strcpy(Set.EventWav[ev], k == 0 ? "" : k == 1 ? "-" : WavNames[k]);
    }
    if (Id == 20 && ev >= 0) { int keep = Set.Sounds; Set.Sounds = 1; SoundPlay(ev); Set.Sounds = keep; }
    if (Id == 11) Set.Sounds = FindCtrl(w, 11)->Value;
    if (Id == ID_OK) { SettingsSave(); WinDestroy(w); }
    if (Id == ID_CANCEL) { Set = SndOld; WinDestroy(w); }
}
static BOOL SoundsClose(WIN *w) { Set = SndOld; (void)w; return TRUE; }

static void OpenSounds(void)
{
    WIN *w = WinCreate("Sounds Properties", ICO_SOUND, 0, 0, 2 * FRAME + 330, 2 * FRAME + CAPTION + 300, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG);
    CTRL *c;
    if (!w) return;
    WinCenter(w);
    SndOld = Set;
    ListWavs();
    w->Command = SoundsCommand; w->Close = SoundsClose;
    AddCtrl(w, CT_LABEL, 0, 12, 12, 200, 16, "&Events:");
    c = AddCtrl(w, CT_LIST, 10, 12, 30, 300, 150, ""); c->Items = SoundEvents; c->Count = SND_COUNT; c->Value = 0;
    AddCtrl(w, CT_LABEL, 0, 12, 190, 60, 16, "S&ound:");
    c = AddCtrl(w, CT_COMBO, 12, 12, 208, 200, 22, ""); c->Items = WavItems; c->Count = NWav; c->Value = WavChoice(0);
    AddCtrl(w, CT_BUTTON, 20, 222, 207, 90, 23, "&Play");
    c = AddCtrl(w, CT_CHECK, 11, 12, 236, 300, 18, "&Play sounds"); c->Value = Set.Sounds;
    AddCtrl(w, CT_BUTTON, ID_OK, 156, 260, 76, 23, "OK")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, ID_CANCEL, 240, 260, 76, 23, "Cancel");
    WinShow(w);
}

/* ------------------------------------------------------------------ System */
static int CpuType(void)
{
    /* 386 or 486 (and later): the 486 can set the AC flag (bit 18) */
    int is486 = 0;
    _asm {
        .386
        pushfd
        pop eax
        mov ecx, eax
        xor eax, 40000h
        push eax
        popfd
        pushfd
        pop eax
        xor eax, ecx
        push ecx
        popfd
        and eax, 40000h
        jz done
        mov is486, 1
    done:
    }
    return is486 ? 486 : 386;
}

static DWORD XmsKB(void)
{
    union REGS r;
    struct SREGS s;
    void (__far *xms)(void);
    WORD kb = 0;
    r.x.ax = 0x4300; int86(0x2F, &r, &r);
    if (r.h.al != 0x80) return 0;
    segread(&s);
    r.x.ax = 0x4310; int86x(0x2F, &r, &r, &s);
    xms = (void (__far *)(void))MK_FP(s.es, r.x.bx);
    _asm {
        mov ah, 8
        call dword ptr xms
        mov kb, dx
    }
    return kb;
}

static void OpenSystem(void)
{
    char m[600], cpu[32];
    union REGS r;
    unsigned kb;
    int86(0x12, &r, &r);
    kb = r.x.ax;
    sprintf(cpu, "%s", CpuType() == 486 ? "80486 or later" : "80386");
    {
        char dos[32], three[64] = "";
        if (Detect3D(three + 10)) memcpy(three, "\n\n3D:\n    ", 10);
        r.x.ax = 0x3000; intdos(&r, &r);
        sprintf(dos, "%u.%u", r.h.al, r.h.ah);
        sprintf(m, "System:\n    Apex97 " APEX97_VERSION "\n    APEX-DOS 1.0 (reports DOS %s)\n\nComputer:\n    %s processor\n    %u KB conventional memory\n    %lu KB extended memory (XMS) in all\n\nDisplay:\n    %s\n    %d x %d, 256 colours\n\nSound:\n    %s%s\n\nMouse: %s",
                dos, cpu, kb, XmsKB(), DisplayName, ScreenW, ScreenH, SoundName, three, MousePresent() ? "found" : "none");
    }
    MessageBox(NULL, "System Properties", m, ICO_SYSTEM, MB_OK);
}

void OpenApplet(int Which)
{
    switch (Which) {
    case CPL_DISPLAY: OpenDisplay(); break;
    case CPL_MOUSE: OpenMouse(); break;
    case CPL_DATETIME: OpenDateTime(); break;
    case CPL_SOUNDS: OpenSounds(); break;
    case CPL_SYSTEM: OpenSystem(); break;
    case CPL_THEMES: OpenThemes(); break;
    }
}
