/*
 * cpanel.c - the Control Panel and its applets: Display, Mouse, Date/Time, Sounds, System.
 */
#include "apps.h"
#include <ctype.h>

BOOL ShellResize(void);

/* ------------------------------------------------------------------ the Control Panel window */
static const struct { const char *Name; int Icon, Which; } Applets[] = {
    { "Add/Remove Programs", ICO_APP, CPL_ADDREMOVE }, { "Colors", ICO_PAINT, CPL_COLORS }, { "Date/Time", ICO_CLOCK, CPL_DATETIME },
    { "Display", ICO_DISPLAY, CPL_DISPLAY }, { "Mouse", ICO_MOUSE, CPL_MOUSE }, { "Multimedia", ICO_MPLAYER, CPL_MULTIMEDIA },
    { "Sounds", ICO_SOUND, CPL_SOUNDS }, { "System", ICO_SYSTEM, CPL_SYSTEM }, { "Taskbar", ICO_SETTINGS, CPL_TASKBAR },
    { "Desktop Themes", ICO_THEMES, CPL_THEMES },        /* (once Apex Plus! 97 is installed) */
};
static int NAPPLET = 9;

RECT AppletRect(WIN *w, int i) { int cols = MAX((w->Client.w - 8) / 86, 1); return MkRect(w->Client.x + 6 + (i % cols) * 86, w->Client.y + 6 + (i / cols) * 74, 86, 70); }

void CpPaint(WIN *w)
{
    int i;
    FillRect(w->Client.x, w->Client.y, w->Client.w, w->Client.h, Sc.Window);
    Bevel(w->Client.x, w->Client.y, w->Client.w, w->Client.h, TRUE);
    for (i = 0; i < NAPPLET; i++) {
        RECT r = AppletRect(w, i);
        BOOL sel = i == w->Tag;
        int tw = TextWidth(&FontUi, Applets[i].Name);
        if (sel) DrawPicDim(&Icon32[Applets[i].Icon], r.x + 24, r.y + 4, Sc.Highlight); else DrawPic(&Icon32[Applets[i].Icon], r.x + 24, r.y + 4);
        if (tw > r.w - 4 && strchr(Applets[i].Name, ' ')) {     /* two lines */
            const char *sp = strrchr(Applets[i].Name, ' ');
            int n = (int)(sp - Applets[i].Name), w1 = TextWidthN(&FontUi, Applets[i].Name, n), w2 = TextWidth(&FontUi, sp + 1), mw = MAX(w1, w2);
            if (sel) FillRect(r.x + (r.w - mw) / 2 - 2, r.y + 39, mw + 4, 2 * FontUi.Height + 1, Sc.Highlight);
            DrawTextN(&FontUi, r.x + (r.w - w1) / 2, r.y + 39, Applets[i].Name, n, sel ? Sc.HighlightText : Sc.WindowText);
            DrawText(&FontUi, r.x + (r.w - w2) / 2, r.y + 39 + FontUi.Height, sp + 1, sel ? Sc.HighlightText : Sc.WindowText);
        } else {
            if (sel) FillRect(r.x + (r.w - tw) / 2 - 2, r.y + 39, tw + 4, FontUi.Height + 1, Sc.Highlight);
            DrawText(&FontUi, r.x + (r.w - tw) / 2, r.y + 39, Applets[i].Name, sel ? Sc.HighlightText : Sc.WindowText);
        }
    }
}

void CpMouse(WIN *w, int Ev, int x, int y)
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

BOOL CpKey(WIN *w, int k)
{
    if (k == K_ENTER && w->Tag >= 0) { OpenApplet(Applets[w->Tag].Which); return TRUE; }
    if (k == K_RIGHT || k == K_DOWN) { w->Tag = MIN(w->Tag + 1, NAPPLET - 1); InvalidateWin(w); return TRUE; }
    if (k == K_LEFT || k == K_UP) { w->Tag = MAX(w->Tag - 1, 0); InvalidateWin(w); return TRUE; }
    return FALSE;
}

void OpenControlPanel(void)
{
    WIN *w;
    int j;
    for (j = 0; j < NWins; j++) if (!strcmp(Wins[j]->Title, "Control Panel")) { WinRestore(Wins[j]); WinActivate(Wins[j]); return; }
    w = WinCreate("Control Panel", ICO_CPANEL, 80, 50, 440, 300, WS_NORMAL);
    if (!w) return;
    NAPPLET = ThemesInstalled() ? 10 : 9;
    w->Tag = -1;
    w->Paint = CpPaint; w->Mouse = CpMouse; w->Key = CpKey; w->Resized = InvalidateWin;
    WinShow(w);
}

/* ------------------------------------------------------------------ Mouse */
static int MouseOldDbl;
void MouseCommand(WIN *w, int Id)
{
    if (Id == 10) { Set.DoubleClick = 20 - FindCtrl(w, 10)->Value; }
    if (Id == ID_OK) { SettingsSave(); WinDestroy(w); }
    if (Id == ID_CANCEL) { Set.DoubleClick = MouseOldDbl; WinDestroy(w); }
}

void MouseTest(WIN *w, int Ev, int x, int y)
{
    RECT t = MkRect(240, 40, 60, 60);
    if (Ev == M_DBL && RectHit(&t, x, y)) { w->Tag = !w->Tag; InvalidateClient(w, t.x, t.y, t.w, t.h); }
}

void MousePaint(WIN *w)
{
    RECT t = MkRect(w->Client.x + 240, w->Client.y + 40, 60, 60);
    FillRect(w->Client.x, w->Client.y, w->Client.w, w->Client.h, Sc.Face);
    Bevel1(t.x, t.y, t.w, t.h, TRUE);
    FillRect(t.x + 1, t.y + 1, t.w - 2, t.h - 2, Sc.Window);
    DrawPic(&Icon32[w->Tag ? ICO_FOLDEROPEN : ICO_FOLDER], t.x + 14, t.y + 14);
}

void OpenMouse(void)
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
void ClockPaint(WIN *w)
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

void ClockTimer(WIN *w)
{
    struct dostime_t t;
    _dos_gettime(&t);
    if (t.second != w->Result) { w->Result = t.second; InvalidateClient(w, 190, 20, 120, 120); }
}

void DateCommand(WIN *w, int Id)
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

void OpenDateTime(void)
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

void ListWavs(void)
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

int WavChoice(int Event)
{
    int k;
    if (!Set.EventWav[Event][0]) return 0;
    if (Set.EventWav[Event][0] == '-') return 1;
    for (k = 2; k < NWav; k++) if (!stricmp(WavNames[k], Set.EventWav[Event])) return k;
    return 0;
}

void SoundsCommand(WIN *w, int Id)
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
BOOL SoundsClose(WIN *w) { Set = SndOld; (void)w; return TRUE; }

void OpenSounds(void)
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
int CpuType(void)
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

/* (an applet that's open already comes to the front: a second copy would share the first's settings) */
static const struct { int Which; const char *Title; } AppletWins[] = {
    { CPL_DISPLAY, "Display Properties" }, { CPL_COLORS, "Display Properties" }, { CPL_MOUSE, "Mouse Properties" },
    { CPL_DATETIME, "Date/Time Properties" }, { CPL_SOUNDS, "Sounds Properties" }, { CPL_SYSTEM, "System Properties" },
    { CPL_THEMES, "Desktop Themes" }, { CPL_ADDREMOVE, "Add/Remove Programs Properties" },
    { CPL_MULTIMEDIA, "Multimedia Properties" }, { CPL_TASKBAR, "Taskbar Properties" }
};
void OpenApplet(int Which)
{
    int i, j;
    for (i = 0; i < (int)(sizeof(AppletWins) / sizeof(AppletWins[0])); i++)
        if (AppletWins[i].Which == Which)
            for (j = 0; j < NWins; j++)
                if (!strcmp(Wins[j]->Title, AppletWins[i].Title)) { WinRestore(Wins[j]); WinActivate(Wins[j]); return; }
    switch (Which) {
    case CPL_DISPLAY: OpenDisplay(); break;
    case CPL_MOUSE: OpenMouse(); break;
    case CPL_DATETIME: OpenDateTime(); break;
    case CPL_SOUNDS: OpenSounds(); break;
    case CPL_SYSTEM: OpenSystem(); break;
    case CPL_THEMES: OpenThemes(); break;
    case CPL_COLORS: OpenColors(); break;
    case CPL_ADDREMOVE: OpenAddRemove(); break;
    case CPL_MULTIMEDIA: OpenMultimedia(); break;
    case CPL_TASKBAR: OpenTaskbarProps(); break;
    }
}
