/*
 * display.c - Display Properties, as Windows 95 had it: a tab each for the Background (the wallpaper),
 * the Screen Saver, the Colors (the scheme, every part's colour - any colour at all, through Other... -
 * and the desktop's pattern), the Settings (colours, screen size) and, once Apex Plus! 97 is installed,
 * Plus! (desktop icons, large icons, dragging whole windows, smooth fonts, icons in all their colours,
 * stretched wallpaper). Control Panel's Colors opens it at the Colors tab.
 */
#include "apps.h"
#include <ctype.h>

BOOL ShellResize(void);

enum { P_BACK = 1, P_SAVER, P_COLORS, P_SETTINGS, P_PLUS };
enum { ID_TABS = 5, ID_APPLY = 3,
       ID_WALL = 40, ID_WALLMODE, ID_PREVIEW_MON,
       ID_SAVER = 50, ID_WAIT, ID_STEXT, ID_SPREVIEW,
       ID_SCHEME = 60, ID_ITEM, ID_OTHER, ID_PATTERN, ID_COLPREVIEW, ID_SWATCH = 70,
       ID_SIZE = 30, ID_DEPTH,
       ID_ICONS = 90, ID_CHANGEICON = 94, ID_DEFICON, ID_FULLDRAG, ID_LARGE, ID_SMOOTH, ID_HICOL, ID_STRETCH };

static SETTINGS DispOld;
static const char *WallItems[40];
static char WallFiles[40][13], WallNames[40][32];
static int NWall, DeskPick;
static const char *WallModes[] = { "Centre", "Tile", "Stretch" };
static const char *SchemeNames[] = { "Apex Standard", "Teal", "Slate", "Rose", "High Contrast", "The Theme's Own", "Custom (your own)" };
static const char *PatternNames[] = { "(None)", "Dots", "Checks", "Boxes", "Diamonds", "Stars", "Squares", "Lines" };
static const char *SizeNames[] = { "640 x 480", "800 x 600", "1024 x 768", "1280 x 720", "1280 x 1024" };
static const int SizeWidths[] = { 640, 800, 1024, 1280, 1280 }, SizeHeights[] = { 480, 600, 768, 720, 1024 };
#define NSIZES 5
static const char *DepthNames[] = { "2 colours (mono)", "16 colours", "256 colours" };
static const int Depths[] = { 2, 16, 256 };
static const char *TabNames[] = { "Background", "Screen Saver", "Colors", "Settings", "Plus!" };
/* the parts of the screen whose colours can be chosen, and which of SCHEME's colours each is (0: the desktop) */
static const char *ItemNames[] = { "Desktop", "Window", "Window text", "Menu", "Menu text", "Active title bar", "Active title bar (fades to)",
                                   "Active title text", "Inactive title bar", "Inactive title bar (fades to)", "Inactive title text",
                                   "3D objects", "3D objects' text", "Selected items", "Selected items' text" };
static const int ItemField[] = { 0, 12, 13, 14, 15, 6, 16, 7, 8, 17, 9, 1, 5, 10, 11 };
#define NITEMS 15
static const char *DeskIconNames[] = { "My Computer", "My Documents", "Garbage Bin (empty)", "Garbage Bin (full)" };
static const int DeskIconOwn[] = { ICO_COMPUTER, ICO_DOCUMENTS, ICO_BIN, ICO_BINFULL };

static int SizeIndex(void) { int k; for (k = 0; k < NSIZES; k++) if (SizeWidths[k] == Set.Width && SizeHeights[k] == Set.Height) return k; return 0; }
static int DepthIndex(void) { int k; for (k = 0; k < 3; k++) if (Depths[k] == Set.Depth) return k; return 1; }
static int DispPage(WIN *w) { return FindCtrl(w, ID_TABS)->Value + 1; }

/* ------------------------------------------------------------------ the pictures on the tabs */
/* a monitor with the desktop on its screen, as the settings now are */
static void DrawMonitor(RECT m, int Page)
{
    RECT r = MkRect(m.x + (m.w - 160) / 2, m.y + 10, 160, 112), s;
    SCHEME keep = Sc;
    int y;
    FillRect(r.x - 10, r.y - 8, r.w + 20, r.h + 18, Sc.Face);
    Bevel(r.x - 10, r.y - 8, r.w + 20, r.h + 18, FALSE);
    FillRect(r.x + r.w / 2 - 24, r.y + r.h + 10, 48, 5, Sc.Shadow);
    FillRect(r.x + r.w / 2 - 34, r.y + r.h + 15, 68, 4, Sc.Face); Bevel(r.x + r.w / 2 - 34, r.y + r.h + 15, 68, 4, FALSE);
    Bevel1(r.x - 2, r.y - 2, r.w + 4, r.h + 4, TRUE);
    if (Page == P_SAVER) {       /* the screen saver: black, its name drifting across */
        FillRect(r.x, r.y, r.w, r.h, C_BLACK);
        if (Set.Saver > 0) DrawTextCenter(&FontBold, MkRect(r.x, r.y + 40, r.w, 20), SaverNames[Set.Saver], Set.SaverColour);
        return;
    }
    ApplyScheme();
    FillRect(r.x, r.y, r.w, r.h, Sc.Desktop);
    if (Set.Wallpaper[0] && WallShown()) { RECT keepc = Clip, c; if (RectAnd(&c, &keepc, &r)) { SetClip(c); WallPaint(r); } Clip = keepc; }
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

/* the Colors tab's picture: two windows, a menu, some text, a message box - in the scheme as it now is */
static void DrawAppearance(RECT r)
{
    SCHEME keep = Sc;
    RECT a, b, m;
    int x;
    ApplyScheme();
    FillRect(r.x, r.y, r.w, r.h, Sc.Desktop);
    Bevel1(r.x - 1, r.y - 1, r.w + 2, r.h + 2, TRUE);
    a = MkRect(r.x + 10, r.y + 8, r.w - 60, 60);           /* the inactive window */
    FillRect(a.x, a.y, a.w, a.h, Sc.Face); Bevel(a.x, a.y, a.w, a.h, FALSE);
    for (x = 0; x < a.w - 6; x++) VLine(a.x + 3 + x, a.y + 3, 16, x * 4 < (a.w - 6) * 3 ? Sc.InactiveTitle : Sc.InactiveRight);
    DrawText(&FontBold, a.x + 7, a.y + 5, "Inactive Window", Sc.InactiveText);
    b = MkRect(r.x + 26, r.y + 32, r.w - 50, 100);          /* the active one, with a menu bar */
    FillRect(b.x, b.y, b.w, b.h, Sc.Face); Bevel(b.x, b.y, b.w, b.h, FALSE);
    for (x = 0; x < b.w - 6; x++) VLine(b.x + 3 + x, b.y + 3, 16, x * 4 < (b.w - 6) * 3 ? Sc.Title : Sc.TitleRight);
    DrawText(&FontBold, b.x + 7, b.y + 5, "Active Window", Sc.TitleText);
    m = MkRect(b.x + 3, b.y + 21, b.w - 6, 18);
    FillRect(m.x, m.y, m.w, m.h, Sc.Menu);
    DrawText(&FontUi, m.x + 6, m.y + 3, "Normal", Sc.MenuText);
    DrawText(&FontUi, m.x + 56, m.y + 3, "Disabled", Sc.Shadow);
    FillRect(m.x + 112, m.y + 1, 56, m.h - 2, Sc.Highlight);
    DrawText(&FontUi, m.x + 116, m.y + 3, "Selected", Sc.HighlightText);
    DrawSunken(MkRect(b.x + 6, b.y + 42, b.w - 12, b.h - 48), Sc.Window);
    DrawText(&FontUi, b.x + 12, b.y + 48, "Window Text", Sc.WindowText);
    a = MkRect(r.x + 60, r.y + 98, 150, 52);                /* a message box */
    FillRect(a.x, a.y, a.w, a.h, Sc.Face); Bevel(a.x, a.y, a.w, a.h, FALSE);
    for (x = 0; x < a.w - 6; x++) VLine(a.x + 3 + x, a.y + 3, 14, x * 4 < (a.w - 6) * 3 ? Sc.Title : Sc.TitleRight);
    DrawText(&FontBold, a.x + 7, a.y + 4, "Message Box", Sc.TitleText);
    DrawText(&FontUi, a.x + 8, a.y + 20, "Message Text", Sc.Text);
    DrawButton(MkRect(a.x + a.w / 2 - 25, a.y + 32, 50, 16), "OK", FALSE, TRUE, FALSE, FALSE);
    Sc = keep;
}

/* the Plus! tab's desktop icons, side by side; the one chosen framed */
static void DrawDeskIcons(WIN *w, RECT r)
{
    int k;
    FillRect(r.x, r.y, r.w, r.h, Sc.Desktop);
    Bevel1(r.x - 1, r.y - 1, r.w + 2, r.h + 2, TRUE);
    for (k = 0; k < 4; k++) {
        RECT c = MkRect(r.x + 6 + k * (r.w - 12) / 4, r.y + 6, (r.w - 12) / 4, r.h - 12);
        int ico = Set.DeskIcon[k] >= 0 ? Set.DeskIcon[k] : DeskIconOwn[k];
        BOOL sel = k == DeskPick;
        if (sel) DrawPicDim(&Icon32[ico], c.x + (c.w - 32) / 2, c.y + 2, Sc.Highlight); else DrawPic(&Icon32[ico], c.x + (c.w - 32) / 2, c.y + 2);
        DrawTextWrap(&FontUi, MkRect(c.x + 2, c.y + 38, c.w - 4, 30), DeskIconNames[k], sel ? Sc.HighlightText : C_WHITE, TRUE);
        if (sel) DotFrame(c.x, c.y, c.w, c.h, C_WHITE);
    }
    (void)w;
}

void DispCtrlDraw(WIN *w, CTRL *c, RECT r)
{
    if (c->Id == ID_PREVIEW_MON) DrawMonitor(r, DispPage(w));
    else if (c->Id == ID_COLPREVIEW) DrawAppearance(r);
    else if (c->Id == ID_ICONS) DrawDeskIcons(w, r);
}

void DispMouse(WIN *w, int Ev, int x, int y)
{
    CTRL *c = FindCtrl(w, ID_ICONS);
    if ((Ev == M_DOWN || Ev == M_DBL) && c && !(c->Flags & CF_HIDDEN) && RectHit(&c->R, x, y)) {
        DeskPick = MIN(3, MAX(0, (x - c->R.x - 6) * 4 / MAX(c->R.w - 12, 1)));
        CtrlInvalidate(w, c);
        if (Ev == M_DBL) w->Command(w, ID_CHANGEICON);
    }
}

/* ------------------------------------------------------------------ the colour picker */
/* Other...: any colour, by red, green and blue (on the screen: the nearest it can show) */
static int PickRgb[3];
void PickPaint(WIN *w)
{
    RECT c = w->Client, s = MkRect(c.x + 230, c.y + 20, 70, 60);
    FillRect(c.x, c.y, c.w, c.h, Sc.Face);
    Bevel1(s.x - 1, s.y - 1, s.w + 2, s.h + 2, TRUE);
    FillRect(s.x, s.y, s.w, s.h, NearestColor((BYTE)PickRgb[0], (BYTE)PickRgb[1], (BYTE)PickRgb[2]));
    DrawText(&FontUi, s.x, s.y + s.h + 6, "Color|Solid", Sc.Text);
}
void PickCommand(WIN *w, int Id)
{
    int k;
    for (k = 0; k < 3; k++) {
        CTRL *sl = FindCtrl(w, 10 + k), *ed = FindCtrl(w, 20 + k);
        if (Id == 10 + k) { PickRgb[k] = sl->Value; sprintf(ed->Buf, "%d", PickRgb[k]); ed->Caret = (int)strlen(ed->Buf); CtrlInvalidate(w, ed); InvalidateClient(w, 228, 18, 74, 64); }
        if (Id == 20 + k) { PickRgb[k] = MAX(0, MIN(255, atoi(ed->Buf))); sl->Value = PickRgb[k]; CtrlInvalidate(w, sl); InvalidateClient(w, 228, 18, 74, 64); }
    }
    if (Id >= 30 && Id < 30 + 48) {     /* the basic colours */
        BYTE r, g, b;
        PaletteRGB((BYTE)FindCtrl(w, Id)->Value, &r, &g, &b);
        PickRgb[0] = r; PickRgb[1] = g; PickRgb[2] = b;
        for (k = 0; k < 3; k++) { FindCtrl(w, 10 + k)->Value = PickRgb[k]; sprintf(FindCtrl(w, 20 + k)->Buf, "%d", PickRgb[k]); }
        InvalidateWin(w);
    }
    if (Id == ID_OK || Id == ID_CANCEL) { w->Result = Id; WinDestroy(w); }
}
static BOOL PickColour(WIN *Owner, BYTE *Rgb)
{
    static const char *names[] = { "&Red:", "&Green:", "&Blue:" };
    WIN *w = WinCreate("Color", -1, 0, 0, 2 * FRAME + 320, 2 * FRAME + CAPTION + 262, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
    int k;
    if (!w) return FALSE;
    WinCenter(w);
    w->Owner = Owner; w->Paint = PickPaint; w->Command = PickCommand;
    for (k = 0; k < 3; k++) PickRgb[k] = Rgb[k];
    AddCtrl(w, CT_LABEL, 0, 12, 6, 200, 16, "Basic colors:");
    for (k = 0; k < 48; k++) {          /* the 16, then the cube's brighter ones */
        CTRL *c = AddCtrl(w, CT_SWATCH, 30 + k, 12 + (k % 8) * 25, 24 + (k / 8) * 19, 22, 17, "");
        static const int lv[4] = { 0, 2, 4, 5 };
        int j = k - 16;
        c->Value = k < 16 ? k : CUBE(lv[j & 3], lv[(j >> 2) & 3], (j >> 4) ? 5 : 2);
    }
    for (k = 0; k < 3; k++) {
        char v[8];
        CTRL *sl;
        AddCtrl(w, CT_LABEL, 0, 12, 148 + k * 28, 50, 16, names[k]);
        sl = AddCtrl(w, CT_SLIDER, 10 + k, 64, 144 + k * 28, 180, 22, ""); sl->Min = 0; sl->Max = 255; sl->Value = PickRgb[k];
        sprintf(v, "%d", PickRgb[k]);
        AddCtrl(w, CT_EDIT, 20 + k, 252, 144 + k * 28, 52, 22, v);
    }
    AddCtrl(w, CT_BUTTON, ID_OK, 140, 232, 76, 23, "OK")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, ID_CANCEL, 226, 232, 76, 23, "Cancel");
    WinShow(w);
    if (RunModal(w) != ID_OK) return FALSE;
    for (k = 0; k < 3; k++) Rgb[k] = (BYTE)PickRgb[k];
    return TRUE;
}

/* a colour for the item: the scheme becomes your own (from the one showing), then that part changes */
static void SetItemColour(WIN *w, BYTE r, BYTE g, BYTE b)
{
    int it = FindCtrl(w, ID_ITEM)->Value, f = ItemField[it], k;
    if (f == 0) { Set.Desktop = NearestColor(r, g, b); return; }
    if (Set.Scheme != 6) {
        BYTE *d = (BYTE *)&Sc;
        ApplyScheme();
        for (k = 0; k < 18; k++) PaletteRGB(d[k], &Set.Rgb[k][0], &Set.Rgb[k][1], &Set.Rgb[k][2]);
        Set.Scheme = 6;
        FindCtrl(w, ID_SCHEME)->Value = 6; CtrlInvalidate(w, FindCtrl(w, ID_SCHEME));
    }
    Set.Rgb[f][0] = r; Set.Rgb[f][1] = g; Set.Rgb[f][2] = b;
    if (f == 1) {       /* 3D objects: their light and shadow follow */
        Set.Rgb[2][0] = (BYTE)(r + (255 - r) * 2 / 3); Set.Rgb[2][1] = (BYTE)(g + (255 - g) * 2 / 3); Set.Rgb[2][2] = (BYTE)(b + (255 - b) * 2 / 3);
        Set.Rgb[3][0] = (BYTE)(r / 2); Set.Rgb[3][1] = (BYTE)(g / 2); Set.Rgb[3][2] = (BYTE)(b / 2);
        Set.Rgb[4][0] = (BYTE)(r / 6); Set.Rgb[4][1] = (BYTE)(g / 6); Set.Rgb[4][2] = (BYTE)(b / 6);
    }
}

static void ShowItemColour(WIN *w)
{
    int it = FindCtrl(w, ID_ITEM)->Value, f = ItemField[it], k;
    SCHEME keep = Sc;
    BYTE now;
    ApplyScheme();
    now = ((BYTE *)&Sc)[f];
    Sc = keep;
    for (k = 0; k < 16; k++) {
        CTRL *c = FindCtrl(w, ID_SWATCH + k);
        int was = c->Flags & CF_DEFAULT;
        if (c->Value == now) c->Flags |= CF_DEFAULT; else c->Flags &= ~CF_DEFAULT;
        if ((c->Flags & CF_DEFAULT) != was) CtrlInvalidate(w, c);
    }
}

/* ------------------------------------------------------------------ Change Icon */
static int IconChoice[ICO_SAVER + 1];
void IcoCommand(WIN *w, int Id)
{
    if (Id == 10) InvalidateClient(w, 210, 20, 90, 80);      /* (the one chosen, shown large) */
    if (Id == ID_OK || Id == 10 + 10000) { w->Result = ID_OK; WinDestroy(w); }
    if (Id == ID_CANCEL) { w->Result = ID_CANCEL; WinDestroy(w); }
}
void IcoPaint(WIN *w)
{
    CTRL *l = FindCtrl(w, 10);
    RECT c = w->Client;
    FillRect(c.x, c.y, c.w, c.h, Sc.Face);
    if (l->Value >= 0) { DrawText(&FontUi, c.x + 220, c.y + 30, "Looks like:", Sc.Text); DrawPic(&Icon32[IconChoice[l->Value]], c.x + 240, c.y + 52); }
}
static int ChangeIcon(WIN *Owner, int Now)
{
    WIN *w = WinCreate("Change Icon", -1, 0, 0, 2 * FRAME + 310, 2 * FRAME + CAPTION + 250, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
    CTRL *c;
    int k, n = 0;
    static const char *names[ICO_SAVER + 1];
    static const char *const label[] = { "Computer", "Garbage bin", "Full bin", "Folder", "Open folder", "Floppy disk", "Hard disk", "Document", "Text",
        "Program", "Batch file", "Picture", "Notepad", "Paint", "Calculator", "Mines", "Prompt", "Control panel", "Display", "Mouse", "Clock",
        "System", "Explorer", "Help", "Run", "Shut down", "Programs", "Documents", "Settings", "Find", "Information", "Warning", "Error",
        "Question", "Cards", "Speaker", "Keyboard", "Media player", "Sound", "Key", "Themes", "Screen saver" };
    if (!w) return Now;
    WinCenter(w);
    w->Owner = Owner; w->Command = IcoCommand; w->Paint = IcoPaint;
    for (k = 0; k <= ICO_SAVER && k < (int)(sizeof(label) / sizeof(label[0])); k++) if (Icon32[k].Bits) { IconChoice[n] = k; names[n] = label[k]; n++; }
    AddCtrl(w, CT_LABEL, 0, 12, 8, 200, 16, "&Current icon:");
    c = AddCtrl(w, CT_LIST, 10, 12, 28, 196, 180, "");
    c->Items = names; c->Count = n; c->Icons = IconChoice; c->Value = 0;
    for (k = 0; k < n; k++) if (IconChoice[k] == Now) c->Value = k;
    c->Top = MAX(0, c->Value - 4);
    AddCtrl(w, CT_BUTTON, ID_OK, 138, 220, 76, 23, "OK")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, ID_CANCEL, 222, 220, 76, 23, "Cancel");
    w->Focus = 1;
    WinShow(w);
    if (RunModal(w) != ID_OK) return Now;
    return IconChoice[c->Value];
}

/* ------------------------------------------------------------------ "Do you want to keep this setting?" */
static char KeepText[80];
static DWORD KeepStart;
void KeepTimer(WIN *w)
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
void KeepCommand(WIN *w, int Id) { if (Id == ID_YES || Id == ID_NO) { w->Result = Id; FindCtrl(w, 5)->Long = NULL; WinDestroy(w); } }
BOOL KeepClose(WIN *w) { w->Result = ID_NO; FindCtrl(w, 5)->Long = NULL; return TRUE; }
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

/* ------------------------------------------------------------------ the dialog */
static void Refresh(WIN *w, int Id) { CTRL *c = FindCtrl(w, Id); if (c) CtrlInvalidate(w, c); }

/* everything as it now stands put into effect, and saved */
static void DispApply(WIN *w)
{
    int k = FindCtrl(w, ID_SIZE)->Value, depth = Depths[FindCtrl(w, ID_DEPTH)->Value];
    BOOL icons = Set.HiIcons != DispOld.HiIcons || Set.LargeIcons != DispOld.LargeIcons || memcmp(Set.DeskIcon, DispOld.DeskIcon, sizeof(Set.DeskIcon));
    ApplyScheme();
    if (SizeWidths[k] != Set.Width || SizeHeights[k] != Set.Height || depth != Set.Depth) {
        int ow = DispOld.Width, oh = DispOld.Height, od = DispOld.Depth;
        Set.Width = SizeWidths[k]; Set.Height = SizeHeights[k]; Set.Depth = depth;
        if (MessageBox(w, "Display Properties", "Apex97 will now change the display settings.\n\nIf the screen doesn't look right, wait 15 seconds\nand the old settings come back.", ICO_INFO, MB_OKCANCEL) == ID_OK) {
            if (!ShellResize()) {
                Set.Width = ow; Set.Height = oh; Set.Depth = od; ShellResize();
                MessageBox(w, "Display Properties", "Your video card can't show that screen size.", ICO_WARN, MB_OK);
            } else if (!KeepSetting()) { Set.Width = ow; Set.Height = oh; Set.Depth = od; ShellResize(); }
        } else { Set.Width = ow; Set.Height = oh; Set.Depth = od; }
        FindCtrl(w, ID_SIZE)->Value = SizeIndex(); FindCtrl(w, ID_DEPTH)->Value = DepthIndex();
        InvalidateWin(w);
    }
    if (icons) { CursorSet(CUR_WAIT); IconsRefresh(); CursorSet(CUR_ARROW); }
    SettingsSave();
    DispOld = Set;
    Invalidate(MkRect(0, 0, ScreenW, ScreenH));
}

static void DispRevert(void)
{
    BOOL icons = Set.HiIcons != DispOld.HiIcons || Set.LargeIcons != DispOld.LargeIcons || memcmp(Set.DeskIcon, DispOld.DeskIcon, sizeof(Set.DeskIcon));
    Set = DispOld;
    ApplyScheme(); WallReload();
    if (icons) IconsRefresh();
    Invalidate(MkRect(0, 0, ScreenW, ScreenH));
}

void DispCommand(WIN *w, int Id)
{
    CTRL *c = FindCtrl(w, Id);
    switch (Id) {
    case ID_TABS: break;
    case ID_WALL: case ID_WALLMODE: {
        int k = FindCtrl(w, ID_WALL)->Value;
        if (k <= 0) Set.Wallpaper[0] = 0; else strcpy(Set.Wallpaper, WallFiles[k]);
        Set.WallMode = FindCtrl(w, ID_WALLMODE)->Value;
        CursorSet(CUR_WAIT); WallReload(); CursorSet(CUR_ARROW);
        Refresh(w, ID_PREVIEW_MON);
        break; }
    case ID_SAVER: Set.Saver = c->Value; Refresh(w, ID_PREVIEW_MON); break;
    case ID_WAIT: { int v = atoi(c->Buf); if (v > 0 && v < 100) Set.SaverWait = v; break; }
    case ID_STEXT: strncpy(Set.SaverText, c->Buf, 39); break;
    case ID_SPREVIEW: SaverRun(Set.Saver ? Set.Saver : 1); break;
    case ID_SCHEME: Set.Scheme = c->Value; ShowItemColour(w); Refresh(w, ID_COLPREVIEW); break;
    case ID_ITEM: ShowItemColour(w); break;
    case ID_OTHER: {
        BYTE rgb[3];
        SCHEME keep = Sc;
        int f = ItemField[FindCtrl(w, ID_ITEM)->Value];
        ApplyScheme();
        PaletteRGB(((BYTE *)&Sc)[f], &rgb[0], &rgb[1], &rgb[2]);
        Sc = keep;
        if (PickColour(w, rgb)) { SetItemColour(w, rgb[0], rgb[1], rgb[2]); ShowItemColour(w); Refresh(w, ID_COLPREVIEW); }
        break; }
    case ID_PATTERN: Set.Pattern = c->Value; Refresh(w, ID_COLPREVIEW); break;
    case ID_CHANGEICON: {
        int now = Set.DeskIcon[DeskPick] >= 0 ? Set.DeskIcon[DeskPick] : DeskIconOwn[DeskPick];
        Set.DeskIcon[DeskPick] = ChangeIcon(w, now);
        if (Set.DeskIcon[DeskPick] == DeskIconOwn[DeskPick]) Set.DeskIcon[DeskPick] = -1;
        Refresh(w, ID_ICONS);
        break; }
    case ID_DEFICON: Set.DeskIcon[DeskPick] = -1; Refresh(w, ID_ICONS); break;
    case ID_FULLDRAG: Set.FullDrag = c->Value; break;
    case ID_LARGE: Set.LargeIcons = c->Value; break;
    case ID_SMOOTH: Set.FontSmooth = c->Value; break;
    case ID_HICOL: Set.HiIcons = c->Value; break;
    case ID_STRETCH: Set.WallMode = c->Value ? 2 : 0; FindCtrl(w, ID_WALLMODE)->Value = Set.WallMode; CursorSet(CUR_WAIT); WallReload(); CursorSet(CUR_ARROW); break;
    case ID_OK: DispApply(w); WinDestroy(w); break;
    case ID_APPLY: DispApply(w); break;
    case ID_CANCEL: DispRevert(); WinDestroy(w); break;
    default:
        if (Id >= ID_SWATCH && Id < ID_SWATCH + 16) {
            BYTE r, g, b;
            PaletteRGB((BYTE)c->Value, &r, &g, &b);
            SetItemColour(w, r, g, b);
            Refresh(w, ID_COLPREVIEW);
        }
    }
}

/* the close box: if anything was changed, apply it or not (Yes, No), or stay (Cancel) */
BOOL DispClose(WIN *w)
{
    int k = FindCtrl(w, ID_SIZE)->Value, depth = Depths[FindCtrl(w, ID_DEPTH)->Value];
    BOOL changed = memcmp(&Set, &DispOld, sizeof(Set)) != 0 || SizeWidths[k] != Set.Width || SizeHeights[k] != Set.Height || depth != Set.Depth;
    if (changed) {
        int r = MessageBox(w, "Display Properties", "Do you want to apply the changes you made?", ICO_QUESTION, MB_YESNOCANCEL);
        if (r == ID_CANCEL) return FALSE;
        if (r == ID_YES) { DispApply(w); return TRUE; }
    }
    DispRevert();
    return TRUE;
}

void DispPaint(WIN *w) { FillRect(w->Client.x, w->Client.y, w->Client.w, w->Client.h, Sc.Face); }

void OpenDisplayAt(int Page)
{
    WIN *w;
    CTRL *c;
    int i, tw, plus = ThemesInstalled();
    BOOL vga = GfxIsVga();
    w = WinCreate("Display Properties", ICO_DISPLAY, 0, 0, 2 * FRAME + 400, 2 * FRAME + CAPTION + 404, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG);
    if (!w) return;
    WinCenter(w);
    DispOld = Set;
    DeskPick = 0;
    w->Paint = DispPaint; w->Command = DispCommand; w->Close = DispClose; w->CtrlDraw = DispCtrlDraw; w->Mouse = DispMouse;
    CtrlPage = 0;
    c = AddCtrl(w, CT_TABS, ID_TABS, 8, 8, 384, 356, ""); c->Items = TabNames; c->Count = plus ? 5 : 4;
    tw = 384 - 24;
    /* Background */
    CtrlPage = P_BACK;
    AddCtrl(w, CT_CUSTOM, ID_PREVIEW_MON, 20, 34, tw, 150, "");
    AddCtrl(w, CT_LABEL, 0, 20, 196, 160, 16, "&Wallpaper:");
    NWall = WallList(WallItems, WallFiles, WallNames, 40);
    c = AddCtrl(w, CT_LIST, ID_WALL, 20, 214, 200, 132, ""); c->Items = WallItems; c->Count = NWall; c->Value = 0;
    for (i = 1; i < NWall; i++) if (!stricmp(WallFiles[i], Set.Wallpaper)) c->Value = i;
    c->Top = MAX(0, c->Value - 6);
    AddCtrl(w, CT_LABEL, 0, 236, 196, 140, 16, "&Display:");
    c = AddCtrl(w, CT_COMBO, ID_WALLMODE, 236, 214, 136, 22, ""); c->Items = WallModes; c->Count = 3; c->Value = Set.WallMode;
    AddCtrl(w, CT_LABEL, 0, 236, 250, 140, 80, "The pattern and the desktop's colour are on the Colors tab.");
    /* Screen Saver */
    CtrlPage = P_SAVER;
    AddCtrl(w, CT_CUSTOM, ID_PREVIEW_MON, 20, 34, tw, 150, "");
    AddCtrl(w, CT_GROUP, 0, 20, 192, tw, 150, "Screen Saver");
    c = AddCtrl(w, CT_COMBO, ID_SAVER, 34, 214, 200, 22, ""); c->Items = SaverNames; c->Count = SAVER_COUNT; c->Value = Set.Saver;
    AddCtrl(w, CT_BUTTON, ID_SPREVIEW, 246, 213, 110, 24, "Pre&view");
    AddCtrl(w, CT_LABEL, 0, 34, 250, 50, 16, "&Wait:");
    { char m[8]; sprintf(m, "%d", Set.SaverWait); AddCtrl(w, CT_EDIT, ID_WAIT, 84, 246, 40, 22, m); }
    AddCtrl(w, CT_LABEL, 0, 132, 250, 70, 16, "minutes");
    AddCtrl(w, CT_LABEL, 0, 34, 282, 90, 16, "&Marquee text:");
    AddCtrl(w, CT_EDIT, ID_STEXT, 130, 278, 226, 22, Set.SaverText);
    AddCtrl(w, CT_LABEL, 0, 34, 308, 322, 30, "It starts when the mouse and keyboard haven't been used for that long; move the mouse to stop it.");
    /* Colors */
    CtrlPage = P_COLORS;
    AddCtrl(w, CT_CUSTOM, ID_COLPREVIEW, 22, 36, tw - 4, 158, "");
    AddCtrl(w, CT_LABEL, 0, 20, 202, 70, 16, "&Scheme:");
    c = AddCtrl(w, CT_COMBO, ID_SCHEME, 90, 199, 282, 22, ""); c->Items = SchemeNames; c->Count = 7; c->Value = Set.Scheme;
    AddCtrl(w, CT_LABEL, 0, 20, 232, 70, 16, "&Item:");
    c = AddCtrl(w, CT_COMBO, ID_ITEM, 90, 229, 200, 22, ""); c->Items = ItemNames; c->Count = NITEMS; c->Value = 0;
    AddCtrl(w, CT_LABEL, 0, 20, 260, 70, 16, "Color:");
    for (i = 0; i < 16; i++) { c = AddCtrl(w, CT_SWATCH, ID_SWATCH + i, 90 + (i % 8) * 25, 258 + (i / 8) * 19, 22, 17, ""); c->Value = i; }
    AddCtrl(w, CT_BUTTON, ID_OTHER, 298, 258, 74, 24, "&Other...");
    AddCtrl(w, CT_LABEL, 0, 20, 306, 70, 16, "&Pattern:");
    c = AddCtrl(w, CT_COMBO, ID_PATTERN, 90, 303, 200, 22, ""); c->Items = PatternNames; c->Count = 8; c->Value = Set.Pattern;
    AddCtrl(w, CT_LABEL, 0, 20, 332, 352, 16, vga || Set.Depth != 256 ? "(In 16 colours, other colours are mixed from the 16.)" : "(The screen shows the nearest of its 256 colours.)");
    /* Settings */
    CtrlPage = P_SETTINGS;
    AddCtrl(w, CT_CUSTOM, ID_PREVIEW_MON, 20, 34, tw, 150, "");
    AddCtrl(w, CT_GROUP, 0, 20, 192, 172, 66, "Color palette");
    c = AddCtrl(w, CT_COMBO, ID_DEPTH, 32, 216, 148, 22, ""); c->Items = DepthNames; c->Count = vga ? 2 : 3; c->Value = MIN(DepthIndex(), c->Count - 1);
    AddCtrl(w, CT_GROUP, 0, 200, 192, 172, 66, "Desktop area");
    c = AddCtrl(w, CT_COMBO, ID_SIZE, 212, 216, 148, 22, ""); c->Items = SizeNames; c->Count = vga ? 1 : NSIZES; c->Value = SizeIndex();
    AddCtrl(w, CT_LABEL, 0, 20, 270, 352, 16, "Display:");
    c = AddCtrl(w, CT_LABEL, 0, 80, 270, 292, 16, DisplayName); c->Flags |= CF_FIT;
    AddCtrl(w, CT_LABEL, 0, 20, 296, 352, 40, vga ? "The standard VGA driver shows 640 x 480, in 16 colours or black and white." : "A change of size or colours is tried first: if the screen doesn't look right, the old settings come back by themselves.");
    /* Plus! */
    if (plus) {
        CtrlPage = P_PLUS;
        AddCtrl(w, CT_GROUP, 0, 20, 32, tw, 150, "Desktop icons");
        AddCtrl(w, CT_CUSTOM, ID_ICONS, 32, 52, tw - 24, 86, "");
        AddCtrl(w, CT_BUTTON, ID_CHANGEICON, 160, 146, 104, 24, "&Change Icon...");
        AddCtrl(w, CT_BUTTON, ID_DEFICON, 272, 146, 88, 24, "&Default Icon");
        AddCtrl(w, CT_GROUP, 0, 20, 190, tw, 156, "Visual settings");
        AddCtrl(w, CT_CHECK, ID_LARGE, 34, 210, 330, 20, "Use &large icons")->Value = Set.LargeIcons;
        AddCtrl(w, CT_CHECK, ID_FULLDRAG, 34, 236, 330, 20, "Show window contents while &dragging")->Value = Set.FullDrag;
        AddCtrl(w, CT_CHECK, ID_SMOOTH, 34, 262, 330, 20, "Smooth &edges of screen fonts")->Value = Set.FontSmooth;
        AddCtrl(w, CT_CHECK, ID_HICOL, 34, 288, 330, 20, "Show icons using all possible &colors")->Value = Set.HiIcons;
        AddCtrl(w, CT_CHECK, ID_STRETCH, 34, 314, 330, 20, "&Stretch desktop wallpaper to fit the screen")->Value = Set.WallMode == 2;
    }
    CtrlPage = 0;
    AddCtrl(w, CT_BUTTON, ID_OK, 152, 374, 76, 23, "OK")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, ID_CANCEL, 234, 374, 76, 23, "Cancel");
    AddCtrl(w, CT_BUTTON, ID_APPLY, 316, 374, 76, 23, "&Apply");
    if (Page < 1 || Page > (plus ? 5 : 4)) Page = 1;
    FindCtrl(w, ID_TABS)->Value = Page - 1;
    TabsShow(w, Page);
    ShowItemColour(w);
    WinShow(w);
}

void OpenDisplay(void) { OpenDisplayAt(P_BACK); }
void OpenColors(void) { OpenDisplayAt(P_COLORS); }
