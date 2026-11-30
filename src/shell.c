/*
 * shell.c - Apex97 itself: starting up, the desktop and its icons, the taskbar, the Start menu,
 * Run, Shut Down, the APEX-DOS Prompt, Help and the Welcome screen.
 */
#include "apps.h"
#include <process.h>
#include <direct.h>
#include <time.h>
#include <ctype.h>
#include <malloc.h>

char MyDocs[] = "C:\\MYDOCS";

/* ------------------------------------------------------------------ the desktop */
typedef struct { const char *Name; int Icon; int Kind; } DESKICON;
enum { DI_COMPUTER, DI_DOCS, DI_BIN, DI_DOS, DI_EXPLORER };
static DESKICON Desk[] = {
    { "My Computer", ICO_COMPUTER, DI_COMPUTER },
    { "My Documents", ICO_DOCUMENTS, DI_DOCS },
    { "Garbage Bin", ICO_BIN, DI_BIN },
    { "APEX-DOS Prompt", ICO_DOS, DI_DOS },
    { "Apex Explorer", ICO_EXPLORER, DI_EXPLORER },
};
#define NDESK (sizeof(Desk) / sizeof(Desk[0]))
static int DeskSel = -1;

static RECT DeskIconRect(int i) { return MkRect(8, 8 + i * 72, 76, 66); }

static const BYTE Patterns[8][8] = {
    {0}, {0x88, 0x00, 0x22, 0x00, 0x88, 0x00, 0x22, 0x00}, {0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55},
    {0x00, 0x7E, 0x42, 0x5A, 0x5A, 0x42, 0x7E, 0x00}, {0x81, 0x42, 0x24, 0x18, 0x18, 0x24, 0x42, 0x81},
    {0x10, 0x38, 0x7C, 0xFE, 0x7C, 0x38, 0x10, 0x00}, {0xF0, 0xF0, 0xF0, 0xF0, 0x0F, 0x0F, 0x0F, 0x0F}, {0x80, 0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01},
};

/* before anyone's logged on, the desktop is just its colour: no icons, no taskbar */
static BOOL LoggedOn = TRUE;

static void DeskPaint(WIN *w)
{
    int i;
    BOOL wall = WallShown();
    FillRect(Clip.x, Clip.y, Clip.w, Clip.h, Sc.Desktop);
    if (wall) WallPaint(MkRect(0, 0, ScreenW, ScreenH));
    else if (Set.Pattern > 0) {
        static BYTE line[1288];
        int x, y;
        for (y = Clip.y; y < Clip.y + Clip.h; y++) {      /* a row at a time, not a pixel */
            BYTE row = Patterns[Set.Pattern][y & 7];
            if (!row) continue;
            for (x = Clip.x; x < Clip.x + Clip.w && x - Clip.x < 1280; x++) line[x - Clip.x] = row & (0x80 >> (x & 7)) ? C_BLACK : C_CLEAR;
            BlitRow(Clip.x, y, Clip.w, (BYTE FAR *)line, TRUE);
        }
    }
    for (i = 0; LoggedOn && i < (int)NDESK; i++) {
        RECT r = DeskIconRect(i);
        int tw = TextWidth(&FontUi, Desk[i].Name), icon = Desk[i].Icon;
        BOOL sel = i == DeskSel;
        if (!RectOverlap(&r, &Clip)) continue;
        if (Desk[i].Kind == DI_BIN && BinHasItems()) icon = ICO_BINFULL;
        if (wall && !sel) {     /* over a wallpaper, the names on the desktop's colour */
            const char *sp = strchr(Desk[i].Name, ' ');
            if (tw > r.w && sp) {
                int n = (int)(sp - Desk[i].Name), w1 = TextWidthN(&FontUi, Desk[i].Name, n), w2 = TextWidth(&FontUi, sp + 1), mw = MAX(w1, w2);
                FillRect(r.x + (r.w - mw) / 2 - 1, r.y + 35, mw + 2, 2 * FontUi.Height + 2, Sc.Desktop);
            } else FillRect(r.x + (r.w - tw) / 2 - 1, r.y + 35, tw + 2, FontUi.Height + 2, Sc.Desktop);
        }
        if (sel) DrawPicDim(&Icon32[icon], r.x + (r.w - 32) / 2, r.y, Sc.Highlight);
        else DrawPic(&Icon32[icon], r.x + (r.w - 32) / 2, r.y);
        if (tw > r.w) {     /* two lines */
            const char *sp = strchr(Desk[i].Name, ' ');
            int n = sp ? (int)(sp - Desk[i].Name) : (int)strlen(Desk[i].Name);
            int w1 = TextWidthN(&FontUi, Desk[i].Name, n), w2 = TextWidth(&FontUi, Desk[i].Name + n + 1);
            if (sel) { FillRect(r.x + (r.w - MAX(w1, w2)) / 2 - 2, r.y + 35, MAX(w1, w2) + 4, 2 * FontUi.Height + 2, Sc.Highlight); }
            DrawTextN(&FontUi, r.x + (r.w - w1) / 2, r.y + 36, Desk[i].Name, n, sel ? Sc.HighlightText : C_WHITE);
            DrawText(&FontUi, r.x + (r.w - w2) / 2, r.y + 36 + FontUi.Height, Desk[i].Name + n + 1, sel ? Sc.HighlightText : C_WHITE);
        } else {
            if (sel) FillRect(r.x + (r.w - tw) / 2 - 2, r.y + 35, tw + 4, FontUi.Height + 2, Sc.Highlight);
            DrawText(&FontUi, r.x + (r.w - tw) / 2, r.y + 36, Desk[i].Name, sel ? Sc.HighlightText : C_WHITE);
        }
    }
    (void)w;
}

static void DeskOpen(int i)
{
    switch (Desk[i].Kind) {
    case DI_COMPUTER: OpenExplorer(""); break;
    case DI_DOCS: _mkdir(MyDocs); OpenExplorer(MyDocs); break;
    case DI_BIN: OpenBin(); break;
    case DI_DOS: RunDos(NULL); break;
    case DI_EXPLORER: OpenExplorer("C:\\"); break;
    }
}

static void DeskSelect(int i)
{
    if (i == DeskSel) return;
    if (DeskSel >= 0) Invalidate(DeskIconRect(DeskSel));
    DeskSel = i;
    if (i >= 0) Invalidate(DeskIconRect(i));
}

static MENUITEM DeskMenu[] = {
    { "Arrange &Icons", 0, -1, NULL, MF_GREY }, { "Line &up Icons", 0, -1, NULL, MF_GREY }, { "-", 0, -1, NULL, 0 },
    { "&Refresh", 901, -1, NULL, 0 }, { "-", 0, -1, NULL, 0 }, { "P&roperties", 902, -1, NULL, 0 }, { NULL }
};
static MENUITEM IconMenu[] = { { "&Open", 911, -1, NULL, 0 }, { "-", 0, -1, NULL, 0 }, { "P&roperties", 912, -1, NULL, 0 }, { NULL } };

static void DeskMouse(WIN *w, int Ev, int x, int y)
{
    int i, hit = -1;
    if (!LoggedOn) return;
    for (i = 0; i < (int)NDESK; i++) { RECT r = DeskIconRect(i); if (RectHit(&r, x, y)) hit = i; }
    if (Ev == M_DOWN || Ev == M_RDOWN) DeskSelect(hit);
    if (Ev == M_DBL && hit >= 0) DeskOpen(hit);
    if (Ev == M_RDOWN) PopupMenu(w, hit >= 0 ? IconMenu : DeskMenu, MouseX, MouseY, 0);
}

static BOOL DeskKey(WIN *w, int k)
{
    if (!LoggedOn) return TRUE;
    (void)w;
    if (DeskSel < 0) return FALSE;
    if (k == K_ENTER) { DeskOpen(DeskSel); return TRUE; }
    if (k == K_DOWN && DeskSel < (int)NDESK - 1) { DeskSelect(DeskSel + 1); return TRUE; }
    if (k == K_UP && DeskSel > 0) { DeskSelect(DeskSel - 1); return TRUE; }
    return FALSE;
}

static void DeskCommand(WIN *w, int Id)
{
    (void)w;
    if (Id == 901) Invalidate(MkRect(0, 0, ScreenW, ScreenH));
    if (Id == 902) OpenApplet(CPL_DISPLAY);
    if (Id == 911 && DeskSel >= 0) DeskOpen(DeskSel);
    if (Id == 912 && DeskSel >= 0) {
        if (Desk[DeskSel].Kind == DI_COMPUTER) OpenApplet(CPL_SYSTEM);
        else MessageBox(NULL, Desk[DeskSel].Name, Desk[DeskSel].Kind == DI_BIN ? "The Garbage Bin keeps the files you delete\nuntil you empty it." : Desk[DeskSel].Name, ICO_INFO, MB_OK);
    }
}

/* ------------------------------------------------------------------ the Start menu */
char LogOffText[40] = "&Log Off...";
static void LogOff(void);
enum { SM_NOTEPAD = 1000, SM_PAINT, SM_CALC, SM_MINES, SM_DOS, SM_EXPLORER, SM_CPANEL, SM_HELP, SM_RUN, SM_SHUTDOWN,
       SM_FIND, SM_DOCS, SM_DISPLAY, SM_MPLAYER, SM_SCANDISK, SM_LOGOFF, SM_OWRITE, SM_OBOOKS, SM_OSHOW, SM_OMAIL, SM_OBASE, SM_THEMES, SM_RECENT = 1100 };
static MENUITEM ToolItems[] = { { "ScanDisk", SM_SCANDISK, ICO_HARDDISK }, { NULL } };
static MENU SysTools = { "System Tools", ToolItems };
static MENUITEM AccItems[] = { { "System Tools", 0, ICO_PROGRAMS, &SysTools }, { "Calculator", SM_CALC, ICO_CALC },
    { "Media Player", SM_MPLAYER, ICO_MPLAYER }, { "Notepad", SM_NOTEPAD, ICO_NOTEPAD }, { "Paint", SM_PAINT, ICO_PAINT }, { NULL } };
static MENU Accessories = { "Accessories", AccItems };
static MENUITEM GameItems[] = { { "Minesweeper", SM_MINES, ICO_MINES }, { NULL } };
static MENU Games = { "Games", GameItems };
static MENUITEM OfficeItems[] = { { "Apex Write", SM_OWRITE, ICO_WRITE }, { "Apex Books", SM_OBOOKS, ICO_BOOKS }, { "Apex Show", SM_OSHOW, ICO_SHOW },
    { "Apex Mail", SM_OMAIL, ICO_MAIL }, { "Apex Base", SM_OBASE, ICO_BASE }, { NULL } };
static MENU OfficeMenu = { "Apex Office 97", OfficeItems };
static MENUITEM ProgItems[] = {
    { "Apex Office 97", 0, ICO_OFFICE, &OfficeMenu, 0 },
    { "Accessories", 0, ICO_PROGRAMS, &Accessories }, { "Games", 0, ICO_PROGRAMS, &Games },
    { "APEX-DOS Prompt", SM_DOS, ICO_DOS }, { "Apex Explorer", SM_EXPLORER, ICO_EXPLORER }, { NULL } };
static MENU Programs = { "Programs", ProgItems };
static MENUITEM DocItems[8] = { { "My Documents", SM_DOCS, ICO_DOCUMENTS }, { NULL } };
static MENU Documents = { "Documents", DocItems };
static MENUITEM SetItems[] = { { "&Control Panel", SM_CPANEL, ICO_CPANEL }, { "&Display", SM_DISPLAY, ICO_DISPLAY }, { NULL }, { NULL } };
static MENU Settings = { "Settings", SetItems };
static MENUITEM FindItems[] = { { "&Files or Folders...", SM_FIND, ICO_FIND }, { NULL } };
static MENU FindMenu = { "Find", FindItems };
static MENUITEM StartItems[] = {
    { "&Programs", 0, ICO_PROGRAMS, &Programs, MF_BIG }, { "&Documents", 0, ICO_DOCUMENTS, &Documents, MF_BIG },
    { "&Settings", 0, ICO_SETTINGS, &Settings, MF_BIG }, { "&Find", 0, ICO_FIND, &FindMenu, MF_BIG },
    { "&Help", SM_HELP, ICO_HELP, NULL, MF_BIG }, { "&Run...", SM_RUN, ICO_RUN, NULL, MF_BIG }, { "-", 0, -1, NULL, 0 },
    { LogOffText, SM_LOGOFF, ICO_KEY, NULL, MF_BIG }, { "Sh&ut Down...", SM_SHUTDOWN, ICO_SHUTDOWN, NULL, MF_BIG }, { NULL } };

static char Recent[6][80];
static int NRecent;

void RecentAdd(const char *Path)
{
    int i;
    for (i = 0; i < NRecent; i++) if (!stricmp(Recent[i], Path)) break;
    if (i == NRecent) { if (NRecent < 6) NRecent++; i = NRecent - 1; }
    for (; i > 0; i--) strcpy(Recent[i], Recent[i - 1]);
    strncpy(Recent[0], Path, 79);
    for (i = 0; i < NRecent; i++) {
        const char *n = strrchr(Recent[i], '\\');
        int icon;
        FileKind(Recent[i], &icon);
        DocItems[i + 2].Text = n ? n + 1 : Recent[i];
        DocItems[i + 2].Id = SM_RECENT + i; DocItems[i + 2].Icon = icon; DocItems[i + 2].Sub = NULL; DocItems[i + 2].Flags = 0;
    }
    DocItems[1].Text = "-"; DocItems[1].Id = 0; DocItems[1].Icon = -1;
    DocItems[NRecent + 2].Text = NULL;
}

static BOOL StartOpen(void) { return OpenMenu && OpenMenu->Owner == TaskbarWin && OpenMenu->Tag > 0; }

static void ShowStart(void)
{
    WIN *p;
    if (StartOpen()) { CloseMenus(); return; }
    Programs.Items = OfficeInstalled() ? ProgItems : ProgItems + 1;     /* (Apex Office 97, when it's installed) */
    if (ThemesInstalled()) { SetItems[2].Text = "Desktop &Themes"; SetItems[2].Id = SM_THEMES; SetItems[2].Icon = ICO_THEMES; }    /* (and Apex Plus! 97) */
    else SetItems[2].Text = NULL;
    CloseMenus();
    p = PopupMenu(TaskbarWin, StartItems, 2, 0, 22);
    if (!p) return;
    p->R.y = ScreenH - TASKH - p->R.h + 3;
    WinLayout(p);
    InvalidateWin(p);
    InvalidateWin(TaskbarWin);
}

/* ------------------------------------------------------------------ the taskbar */
static WIN *TaskWins[MAXWIN];
static int NTask;
static char ClockText[12];

static void TaskList(void)
{
    int i;
    NTask = 0;
    for (i = 0; i < NWins; i++) {
        WIN *w = Wins[i];
        if (w->Visible && !(w->Flags & (WS_NOTASK | WS_POPUP | WS_DESKTOP | WS_TOPMOST))) TaskWins[NTask++] = w;
    }
}

static int TaskButtonW(void)
{
    int avail = ScreenW - 64 - 72;
    if (!NTask) return 0;
    return MIN(160, avail / NTask);
}

static void TaskPaint(WIN *w)
{
    RECT r = w->R;
    int i, bw, x;
    FillRect(r.x, r.y, r.w, r.h, Sc.Face);
    HLine(r.x, r.y, r.w, Sc.Face);
    HLine(r.x, r.y + 1, r.w, Sc.Light);
    /* Start */
    {
        RECT b = MkRect(r.x + 2, r.y + 4, 56, 22);
        BOOL down = StartOpen();
        FillRect(b.x, b.y, b.w, b.h, Sc.Face);
        Bevel(b.x, b.y, b.w, b.h, down);
        DrawPic(&LogoSmall, b.x + 4 + down, b.y + 3 + down);
        DrawText(&FontBold, b.x + 23 + down, b.y + 5 + down, "Start", Sc.Text);
        if (down) DotFrame(b.x + 3, b.y + 3, b.w - 6, b.h - 6, Sc.Text);
    }
    TaskList();
    bw = TaskButtonW();
    x = r.x + 62;
    for (i = 0; i < NTask; i++) {
        WIN *t = TaskWins[i];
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
        } else FillRect(b.x, b.y, b.w, b.h, Sc.Face);
        Bevel(b.x, b.y, b.w, b.h, on);
        if (t->Icon >= 0) DrawPic(&Icon16[t->Icon], b.x + 4 + on, b.y + 3 + on);
        DrawTextFit(on ? &FontBold : &FontUi, b.x + 23 + on, b.y + 5 + on, t->Title, Sc.Text, b.w - 28);
        x += bw;
    }
    /* the tray: the speaker and the clock */
    if (Set.ShowClock) {
        RECT t = MkRect(r.x + r.w - 70, r.y + 4, 68, 22);
        Bevel1(t.x, t.y, t.w, t.h, TRUE);
        DrawPic(&Icon16[ICO_SOUND], t.x + 3, t.y + 3);
        DrawText(&FontUi, t.x + t.w - 6 - TextWidth(&FontUi, ClockText), t.y + 5, ClockText, Sc.Text);
    }
}

static void TaskMouse(WIN *w, int Ev, int x, int y)
{
    int i, bw;
    if (Ev != M_DOWN && Ev != M_DBL) return;
    if (x < 60) { ShowStart(); return; }
    TaskList();
    bw = TaskButtonW();
    i = (x - 62) / MAX(bw, 1);
    if (x >= 62 && i >= 0 && i < NTask) {
        WIN *t = TaskWins[i];
        if (t == Active && !t->Minimized) WinMinimize(t);
        else if (t->Minimized) WinRestore(t);
        else WinActivate(t);
        InvalidateWin(w);
    }
    if (x >= w->R.w - 70) OpenApplet(CPL_DATETIME);
    (void)y;
}

static void TaskTimer(WIN *w)
{
    struct dostime_t t;
    char s[12];
    int h;
    _dos_gettime(&t);
    h = t.hour % 12;
    sprintf(s, "%d:%02d %s", h ? h : 12, t.minute, t.hour < 12 ? "AM" : "PM");
    if (strcmp(s, ClockText)) { strcpy(ClockText, s); Invalidate(MkRect(w->R.x + w->R.w - 70, w->R.y, 70, w->R.h)); }
}

static void TaskbarRepaint(void) { if (TaskbarWin) InvalidateWin(TaskbarWin); }

/* ------------------------------------------------------------------ Run, Help, About */
static void OpenWelcome(void);
static void RunDialog(void)
{
    static char cmd[80];
    if (!InputBox(NULL, "Run", "Type the name of a program, folder or document, and Apex97 will open it for you.", cmd, sizeof(cmd))) return;
    if (!cmd[0]) return;
    {
        char up[80], *sp;
        struct find_t f;
        strcpy(up, cmd);
        strupr(up);
        if (!strcmp(up, "NOTEPAD")) { OpenNotepad(NULL); return; }
        if (!strcmp(up, "PAINT") || !strcmp(up, "PBRUSH") || !strcmp(up, "MSPAINT")) { OpenPaint(NULL); return; }
        if (!strcmp(up, "CALC")) { OpenCalc(); return; }
        if (!strcmp(up, "WELCOME")) { OpenWelcome(); return; }
        if (!strcmp(up, "MPLAYER")) { OpenMediaPlayer(NULL); return; }
        if (OfficeInstalled()) {
            if (!strcmp(up, "WRITE")) { OpenOffice("/WRITE"); return; }
            if (!strcmp(up, "BOOKS")) { OpenOffice("/BOOKS"); return; }
            if (!strcmp(up, "SHOW")) { OpenOffice("/SHOW"); return; }
            if (!strcmp(up, "MAIL")) { OpenOffice("/MAIL"); return; }
            if (!strcmp(up, "BASE")) { OpenOffice("/BASE"); return; }
        }
        /* (to see the blue screen: a divide error, or a hang) */
        if (!strcmp(up, "CRASHTEST")) { volatile int z = 0; volatile int q = 1 / z; (void)q; return; }
        if (!strcmp(up, "HANGTEST")) { for (;;) ; }
        if (!strcmp(up, "GFXBENCH")) { extern void GfxBench(void); GfxBench(); return; }
        if (!strcmp(up, "SCANDISK")) { char sd[100]; sprintf(sd, "%s\\SCANDISK.EXE C:", HomeDir); RunDos(sd); return; }
        if (!strcmp(up, "MINES") || !strcmp(up, "WINMINE") || !strcmp(up, "MINESWEEPER")) { OpenMines(); return; }
        if (!strcmp(up, "CONTROL")) { OpenControlPanel(); return; }
        if (!strcmp(up, "DISPLAY") || !strcmp(up, "DESK.CPL")) { OpenApplet(CPL_DISPLAY); return; }
        if (!strcmp(up, "THEMES") || !strcmp(up, "THEMES.EXE")) { OpenThemes(); return; }
        if (!strcmp(up, "WINVER") || !strcmp(up, "ABOUT")) { OpenAbout(NULL, "Apex97", ICO_COMPUTER); return; }
        if (!strcmp(up, "SAVER") || !strcmp(up, "SCRNSAVE")) { SaverRun(Set.Saver ? Set.Saver : 1); return; }
        if (!strcmp(up, "EXPLORER")) { OpenExplorer("C:\\"); return; }
        if (!strcmp(up, "COMMAND") || !strcmp(up, "CMD") || !strcmp(up, "DOS")) { RunDos(NULL); return; }
        sp = strchr(up, ' ');
        if (sp) *sp = 0;
        if ((strlen(up) == 2 && up[1] == ':') || (strlen(up) == 3 && up[1] == ':' && up[2] == '\\')) { if (!up[2]) strcat(up, "\\"); OpenExplorer(up); return; }
        if (_dos_findfirst(up, _A_SUBDIR | _A_NORMAL | _A_RDONLY | _A_ARCH, &f) == 0) {
            if (f.attrib & _A_SUBDIR) { OpenExplorer(up); return; }
            if (!sp) { OpenFile(up); return; }
        }
        {   /* (a program of Apex97's own, typed without its .EXE: A:\SETUP) */
            char exe[100];
            sprintf(exe, "%s.EXE", up);
            if (!sp && !strchr(strrchr(up, '\\') ? strrchr(up, '\\') : up, '.') && _dos_findfirst(exe, _A_NORMAL | _A_RDONLY | _A_ARCH, &f) == 0 && IsApexApp(exe)) { OfficeRun(exe, "/RUN"); return; }
        }
        RunDos(cmd);
    }
}

static const char HelpText[] =
    "Welcome to Apex97 Help.\n\n"
    "To start a program: click Start, point to Programs, then click the program. "
    "Notepad, Paint and Calculator are in Accessories, Minesweeper in Games.\n\n"
    "To open a document: double-click it in My Computer, My Documents or Apex Explorer.\n\n"
    "To switch between windows: click its button on the taskbar at the bottom of the screen. "
    "Click a window's button again to minimize it.\n\n"
    "To move a window: drag its title bar. To resize it: drag an edge or corner. "
    "The buttons at the top right minimize, maximize and close it.\n\n"
    "To delete a file: select it and press DEL. It goes to the Garbage Bin until you empty it.\n\n"
    "To run DOS programs: click APEX-DOS Prompt; type EXIT to come back to Apex97.\n\n"
    "To change the colours, the background or the screen size: open Display in the Control Panel.\n\n"
    "Before you turn off the computer, click Start, then Shut Down.";

static void HelpPaint(WIN *w)
{
    RECT r = w->Client;
    FillRect(r.x, r.y, r.w, r.h, Sc.Window);
    FillRect(r.x, r.y, r.w, 40, CUBE(4, 4, 5));
    DrawPic(&Icon32[ICO_HELP], r.x + 8, r.y + 4);
    DrawText(&FontBold, r.x + 50, r.y + 13, "Apex97 Help Topics", Sc.WindowText);
    DrawTextWrap(&FontUi, MkRect(r.x + 14, r.y + 52, r.w - 28, r.h - 60), HelpText, Sc.WindowText, TRUE);
}

void OpenHelp(void)
{
    WIN *w = WinCreate("Apex97 Help", ICO_HELP, 70, 40, 440, 400, WS_NORMAL);
    if (!w) return;
    w->Paint = HelpPaint;
    w->Resized = InvalidateWin;
    WinShow(w);
}

/* what's free: DOS's largest block, and the gaps in the far heap */
unsigned long FreeMemory(void)
{
    struct _heapinfo h;
    unsigned dos = 0;
    unsigned long fr = 0;
    _dos_allocmem(0xFFFF, &dos);
    h._pentry = NULL;
    while (_fheapwalk(&h) == _HEAPOK) if (h._useflag == _FREEENTRY) fr += h._size;
    return (unsigned long)dos * 16 + fr;
}

void OpenAbout(WIN *Owner, const char *Program, int Icon)
{
    char text[400];
    union REGS r;
    unsigned kb;
    int86(0x12, &r, &r);
    kb = r.x.ax;
    sprintf(text, "%s\nApex97 version " APEX97_VERSION "\n\nApex97 runs on APEX-DOS, which is based on FreeDOS.\n"
                  "Copyright (C) 2026 Apex Studios. Free software under the GNU GPL.\n\n"
                  "Conventional memory: %u KB\nFree for programs: %lu KB", Program, kb, FreeMemory() / 1024);
    MessageBox(Owner, Program, text, Icon, MB_OK);
}

/* ------------------------------------------------------------------ the Welcome screen */
static const char * const Tips[] = {
    "To open a program, click the Start button, and then point to Programs.",
    "You can switch between programs with the buttons on the taskbar.",
    "Drag a window's title bar to move it, or its edge to make it bigger.",
    "Select a file and press DEL to put it in the Garbage Bin.",
    "Right-click the desktop to change the colours and the background.",
    "APEX-DOS Prompt lets you run DOS programs. Type EXIT to come back.",
    "To see this Welcome box again, click Start, click Run, and type WELCOME.",
    "ScanDisk checks your hard disk for problems. Click Start, click Run, and type SCANDISK.",
};
static int TipAt;

static void WelcomePaint(WIN *w)
{
    RECT c = w->Client;
    FillRect(c.x, c.y, c.w, c.h, Sc.Face);
    DrawText(&FontBold, c.x + 16, c.y + 12, "Welcome to Apex97", Sc.Text);
    HLine(c.x + 16, c.y + 30, c.w - 140, Sc.Shadow); HLine(c.x + 16, c.y + 31, c.w - 140, Sc.Light);
    FillRect(c.x + 16, c.y + 42, c.w - 140, 150, CUBE(5, 5, 4));
    Bevel1(c.x + 16, c.y + 42, c.w - 140, 150, TRUE);
    DrawPic(&Icon32[ICO_INFO], c.x + 26, c.y + 52);
    DrawText(&FontBold, c.x + 68, c.y + 58, "Did you know...", Sc.Text);
    DrawTextWrap(&FontUi, MkRect(c.x + 68, c.y + 82, c.w - 220, 100), Tips[TipAt], Sc.Text, TRUE);
}

static void WelcomeCommand(WIN *w, int Id)
{
    /* (its own numbers start at 101: 1 and 2 are OK and Cancel, which Enter and Esc press) */
    if (Id == 101) { TipAt = (TipAt + 1) % (int)(sizeof(Tips) / sizeof(Tips[0])); InvalidateClient(w, 16, 42, w->Client.w - 140, 150); }
    if (Id == 102) OpenHelp();
    if (Id == 103 || Id == ID_CANCEL) WinClose(w);
    if (Id == 104) { Set.ShowTips = !FindCtrl(w, 104)->Value; SettingsSave(); }
}

static void OpenWelcome(void)
{
    WIN *w = WinCreate("Welcome", ICO_INFO, 0, 0, 470, 270, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG);
    if (!w) return;
    WinCenter(w);
    w->Paint = WelcomePaint;
    w->Command = WelcomeCommand;
    AddCtrl(w, CT_BUTTON, 103, 350, 42, 96, 23, "Close")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, 101, 350, 72, 96, 23, "&Next Tip");
    AddCtrl(w, CT_BUTTON, 102, 350, 102, 96, 23, "Apex97 &Help");
    AddCtrl(w, CT_CHECK, 104, 16, 204, 300, 18, "&Don't show this on startup")->Value = !Set.ShowTips;
    TipAt = (int)(Ticks() % (sizeof(Tips) / sizeof(Tips[0])));
    WinShow(w);
}

/* ------------------------------------------------------------------ leaving for DOS */
static void Resume(void);

void RunDos(const char *Command)
{
    char *comspec = getenv("COMSPEC");
    CloseMenus();
    SettingsSave();
    WallFree(); OffFree();              /* (the DOS program gets their memory) */
    SoundDone(); CrashDone(); GfxText();
    if (!Command) {
        printf("\nType EXIT and press ENTER to return to Apex97.\n\n");
        spawnl(P_WAIT, comspec ? comspec : "C:\\COMMAND.COM", comspec ? comspec : "C:\\COMMAND.COM", NULL);
    } else {
        int rc;
        rc = spawnl(P_WAIT, comspec ? comspec : "C:\\COMMAND.COM", comspec ? comspec : "C:\\COMMAND.COM", "/C", Command, NULL);
        printf("\nPress any key to return to Apex97.");
        while (!KeyRead()) ;
        (void)rc;
    }
    Resume();
}

static void Resume(void)
{
    if (!GfxInit(Set.Width, Set.Height) && !GfxInit(640, 480)) { printf("Apex97 can't go back to the graphics screen.\n"); exit(1); }
    ApplyScheme();
    MouseInit();
    SoundInit();
    CrashInit();
    WallReload();
    SoundPlay(SND_NOTIFY);              /* back from DOS */
    WorkArea = MkRect(0, 0, ScreenW, ScreenH - TASKH);
    Invalidate(MkRect(0, 0, ScreenW, ScreenH));
}

static BOOL CloseAll(void);
/* Apex Office 97 needs the memory Apex97 is using: Apex97 closes its windows (each may ask to save),
   then hands over to it (DOS loads it in Apex97's place); Office starts Apex97 again when it's done,
   with /BACK */
void OfficeRun(const char *Exe, const char *Arg)
{
    char user[24];
    CloseMenus();
    if (!CloseAll()) return;
    SettingsSave();
    CursorHide();
    WallFree(); OffFree();
    SoundDone();
    CrashDone();
    strcpy(user, UserName[0] ? UserName : "-");
    execl(Exe, Exe, "/APEX97", HomeDir, user, Arg && Arg[0] ? Arg : "/RUN", NULL);
    /* (only if DOS couldn't) */
    GfxPalette();
    Resume();
    CursorShow();
    MessageBox(NULL, "Apex97", "Apex97 couldn't start Apex Office 97.\n\nThere may not be enough memory, or it needs installing again.", ICO_ERROR, MB_OK);
}

/* the screen size changes (Display): the desktop and taskbar follow */
BOOL ShellResize(void)
{
    int i;
    BOOL ok = TRUE;
    if (!GfxInit(Set.Width, Set.Height)) { ok = FALSE; Set.Width = 640; Set.Height = 480; GfxInit(640, 480); }
    MouseInit();
    WorkArea = MkRect(0, 0, ScreenW, ScreenH - TASKH);
    DesktopWin->R = MkRect(0, 0, ScreenW, ScreenH); WinLayout(DesktopWin);
    TaskbarWin->R = MkRect(0, ScreenH - TASKH, ScreenW, TASKH); WinLayout(TaskbarWin);
    for (i = 0; i < NWins; i++) {
        WIN *w = Wins[i];
        if (w == DesktopWin || w == TaskbarWin) continue;      /* placed above */
        if (w->Maximized) { w->Maximized = FALSE; WinMaximize(w, TRUE); }
        else if (w->R.x + 40 > ScreenW || w->R.y + 20 > WorkArea.h) { w->R.x = 20; w->R.y = 20; WinLayout(w); }
    }
    Invalidate(MkRect(0, 0, ScreenW, ScreenH));
    return ok;
}

/* ------------------------------------------------------------------ shutting down */
static void PowerOff(void)
{
    union REGS r;
    r.x.ax = 0x5301; r.x.bx = 0; int86(0x15, &r, &r);          /* APM: connect, version 1.1, power off */
    r.x.ax = 0x530E; r.x.bx = 0; r.x.cx = 0x0101; int86(0x15, &r, &r);
    r.x.ax = 0x5308; r.x.bx = 1; r.x.cx = 1; int86(0x15, &r, &r);
    r.x.ax = 0x5307; r.x.bx = 1; r.x.cx = 3; int86(0x15, &r, &r);
}

static void Reboot(void)
{
    void (__far *reset)(void) = (void (__far *)(void))MK_FP(0xFFFF, 0);
    *(WORD __far *)MK_FP(0x40, 0x72) = 0x1234;
    _disable();
    reset();
}

static void Wait(int t) { DWORD s = Ticks(); while (Ticks() - s < (DWORD)t) ; }

/* every program is asked to close (Notepad asks about unsaved changes); FALSE if one says no */
static BOOL CloseAll(void)
{
    int i;
    for (i = NWins - 1; i >= 0; i--) {
        WIN *w = Wins[i];
        if (w->Flags & (WS_DESKTOP | WS_TOPMOST | WS_POPUP)) continue;
        if (w->Close && !w->Close(w)) return FALSE;
    }
    for (i = NWins - 1; i >= 0; i--) {
        WIN *w = Wins[i];
        if (!(w->Flags & (WS_DESKTOP | WS_TOPMOST | WS_POPUP))) WinDestroy(w);
    }
    return TRUE;
}

static void ShutDown(int How);

/* the desktop with or without its icons and taskbar */
static void ShowShell(BOOL On)
{
    LoggedOn = On;
    TaskbarWin->Visible = On;
    Invalidate(MkRect(0, 0, ScreenW, ScreenH));
    Flush();
}

/* the log-on box over a bare desktop; Cancel closes Apex97 (back to APEX-DOS) */
static void LogOnOrLeave(BOOL AtStart)
{
    ShowShell(FALSE);
    if (!LogOn(AtStart)) { ShutDown(2); return; }
    ShowShell(TRUE);
    SoundPlay(SND_START);
}

/* Log Off: everything closed, then the log-on box again */
static void LogOff(void)
{
    char m[100];
    sprintf(m, "Are you sure you want to log off%s%s?", UserName[0] ? ", " : "", UserName);
    if (MessageBox(NULL, "Log Off Apex97", m, ICO_QUESTION, MB_YESNO) != ID_YES) return;
    if (!CloseAll()) return;
    SettingsSave();
    SoundPlayWait(SND_EXIT);
    LogOnOrLeave(FALSE);
}

static void ShutDown(int How)
{
    if (How == 3) { if (CloseAll()) { SettingsSave(); SoundPlayWait(SND_EXIT); LogOnOrLeave(FALSE); } return; }
    if (!CloseAll()) return;
    CrashDone();                        /* (the last screen waits for ever, on purpose) */
    SettingsSave();
    CursorHide();
    SoundPlayWait(SND_EXIT);
    ShowLogo("LOGOS.SYS");
    Wait(30);
    if (How == 2) { SoundDone(); GfxText(); exit(0); }      /* APEX-DOS mode */
    if (How == 1) { SoundDone(); GfxText(); Reboot(); }
    ShowLogo("LOGOW.SYS");
    SoundDone();
    PowerOff();
    for (;;) ;
}

static void ShutCommand(WIN *w, int Id)
{
    if (Id == ID_YES) {
        int how = FindCtrl(w, 11)->Value ? 1 : FindCtrl(w, 12)->Value ? 2 : FindCtrl(w, 14)->Value ? 3 : 0;
        WinDestroy(w);
        Flush();
        ShutDown(how);
        return;
    }
    if (Id == ID_NO) WinDestroy(w);
    if (Id == 13) OpenHelp();
}

void ShutDownDialog(void)
{
    WIN *w = WinCreate("Shut Down Apex97", -1, 0, 0, 420, 220, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
    CTRL *c;
    if (!w) return;
    WinCenter(w);
    w->Command = ShutCommand;
    c = AddCtrl(w, CT_ICON, 0, 16, 16, 32, 32, ""); c->Value = ICO_SHUTDOWN;
    AddCtrl(w, CT_LABEL, 0, 64, 14, 300, 16, "Are you sure you want to:");
    c = AddCtrl(w, CT_RADIO, 10, 72, 38, 300, 18, "&Shut down the computer?"); c->Value = 1;
    AddCtrl(w, CT_RADIO, 11, 72, 58, 300, 18, "&Restart the computer?");
    AddCtrl(w, CT_RADIO, 12, 72, 78, 300, 18, "Restart in &APEX-DOS mode?");
    AddCtrl(w, CT_RADIO, 14, 72, 98, 330, 18, "&Close all programs and log on as a different user?");
    AddCtrl(w, CT_BUTTON, ID_YES, 118, 144, 76, 23, "&Yes")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, ID_NO, 202, 144, 76, 23, "&No");
    AddCtrl(w, CT_BUTTON, 13, 286, 144, 76, 23, "&Help");
    w->Focus = 2;
    RunModal(w);
}

/* ------------------------------------------------------------------ the Start menu's commands */
static void TaskCommand(WIN *w, int Id)
{
    (void)w;
    InvalidateWin(TaskbarWin);
    switch (Id) {
    case SM_NOTEPAD: OpenNotepad(NULL); break;
    case SM_PAINT: OpenPaint(NULL); break;
    case SM_CALC: OpenCalc(); break;
    case SM_MINES: OpenMines(); break;
    case SM_DOS: RunDos(NULL); break;
    case SM_EXPLORER: OpenExplorer("C:\\"); break;
    case SM_CPANEL: OpenControlPanel(); break;
    case SM_DISPLAY: OpenApplet(CPL_DISPLAY); break;
    case SM_THEMES: OpenThemes(); break;
    case SM_HELP: OpenHelp(); break;
    case SM_RUN: RunDialog(); break;
    case SM_FIND: OpenFind(); break;
    case SM_DOCS: _mkdir(MyDocs); OpenExplorer(MyDocs); break;
    case SM_SHUTDOWN: ShutDownDialog(); break;
    case SM_MPLAYER: OpenMediaPlayer(NULL); break;
    case SM_SCANDISK: { char sd[100]; sprintf(sd, "%s\\SCANDISK.EXE C:", HomeDir); RunDos(sd); break; }
    case SM_LOGOFF: LogOff(); break;
    case SM_OWRITE: OpenOffice("/WRITE"); break;
    case SM_OBOOKS: OpenOffice("/BOOKS"); break;
    case SM_OSHOW: OpenOffice("/SHOW"); break;
    case SM_OMAIL: OpenOffice("/MAIL"); break;
    case SM_OBASE: OpenOffice("/BASE"); break;
    default: if (Id >= SM_RECENT && Id < SM_RECENT + 6) OpenFile(Recent[Id - SM_RECENT]);
    }
}

static void ShellKey(int k)
{
    if (!LoggedOn) return;
    if ((k == 0x011B && (KeyShift() & SHIFT_CTRL))) { ShowStart(); if (OpenMenu) { OpenMenu->Hot = 0; } return; }
    if (k == K_ALTF4) ShutDownDialog();
}

/* ------------------------------------------------------------------ starting */
static BOOL Back;
static char BackUser[24];
int main(int argc, char **argv)
{
    int i;
    BOOL logo = TRUE, themes = FALSE;
    char *s;
    strncpy(HomeDir, argv[0], sizeof(HomeDir) - 1);
    s = strrchr(HomeDir, '\\');
    if (s) *s = 0; else getcwd(HomeDir, sizeof(HomeDir));
    for (i = 1; i < argc; i++) {
        if (!stricmp(argv[i], "/NOLOGO")) logo = FALSE;
        if (!stricmp(argv[i], "/BACK")) { logo = FALSE; Back = TRUE; }       /* back from Apex Office 97 */
        if (!strnicmp(argv[i], "/USER:", 6)) strncpy(BackUser, argv[i] + 6, sizeof(BackUser) - 1);
        if (!stricmp(argv[i], "/THEMES")) themes = TRUE;             /* (from Apex Plus! 97 Setup) */
    }
    ResIcons = ICO_OFFICE + 1;          /* (Apex Office's own icons stay in the file) */
    SettingsLoad();
    if (!GfxInit(Set.Width, Set.Height) && !GfxInit(640, 480)) {
        printf("Apex97 needs a video card with VESA Super VGA (640 x 480, 256 colours).\n"
               "%s\n\n"
               "Plain VGA can't show 256 colours at 640 x 480. S3, Cirrus Logic, 3Dfx and the\n"
               "VirtualBox, VMware and QEMU cards have VESA; an older card may need a VESA\n"
               "driver loaded first (a VESA TSR such as UNIVBE).\n", GfxWhy);
        return 1;
    }
    {
        char path[96];
        BOOL mouse;
        sprintf(path, "%s\\APEX97.RES", HomeDir);
        SoundInit();
        if (logo && ShowLogo("LOGO.SYS")) {             /* the rest loads behind it */
            DWORD until = Ticks() + 64;
            ResLoad(path);
            mouse = MouseInit();
            for (i = 0; Ticks() < until; i++) { DWORD t = Ticks(); LogoTick(i); while (Ticks() == t) ; }
        } else mouse = MouseInit();
        if (!FontUi.Bits && !ResLoad(path)) { SoundDone(); GfxText(); printf("Apex97 can't read %s.\n", path); return 1; }
        /* the desktop is drawn behind the logo (its colours held back), then shown all at once */
        PalHold = TRUE;
        GfxPalette();
        if (!GfxFixedColours()) for (i = 0; i < 256; i++) SetPaletteEntry((BYTE)i, 0, 0, 0);
        ApplyScheme();
        ThemesStart();                  /* the wallpaper, pointers, icons; the screen saver */
        WorkArea = MkRect(0, 0, ScreenW, ScreenH - TASKH);
        DesktopWin = WinCreate("Desktop", -1, 0, 0, ScreenW, ScreenH, WS_DESKTOP | WS_NOTASK);
        DesktopWin->Paint = DeskPaint; DesktopWin->Mouse = DeskMouse; DesktopWin->Key = DeskKey; DesktopWin->Command = DeskCommand;
        WinShow(DesktopWin);
        TaskbarWin = WinCreate("Taskbar", -1, 0, ScreenH - TASKH, ScreenW, TASKH, WS_TOPMOST | WS_NOTASK);
        TaskbarWin->Paint = TaskPaint; TaskbarWin->Mouse = TaskMouse; TaskbarWin->Timer = TaskTimer; TaskbarWin->Command = TaskCommand;
        WinShow(TaskbarWin);
        if (Set.Logon && !Back) { LoggedOn = FALSE; TaskbarWin->Visible = FALSE; }      /* nothing but the colour till log-on */
        TaskTimer(TaskbarWin);
        TaskbarChanged = TaskbarRepaint;
        ShellHook = ShellKey;
        Invalidate(MkRect(0, 0, ScreenW, ScreenH));
        Flush();
        PalHold = FALSE;
        GfxPalette();
        if (!Set.Logon && !Back) SoundPlay(SND_START);      /* (with a log-on, the sound comes after it) */
        CursorShow();
        if (!mouse)
            MessageBox(NULL, "Apex97", "Apex97 can't find a mouse.\n\nAdd CTMOUSE to AUTOEXEC.BAT (APEX-DOS Setup can do this),\nthen restart. Until then: Ctrl+Esc opens the Start menu,\nTab and the arrow keys move around.", ICO_WARN, MB_OK);
    }
    CrashInit();                        /* from here on, a crash or a hang gets the blue screen */
    atexit(CrashDone);
    if (Back) LogOnAs(strcmp(BackUser, "-") ? BackUser : "");         /* still logged on, from before Apex Office */
    else {
        if (Set.Logon) LogOnOrLeave(TRUE);  /* "Welcome to Apex97": a name and password (Cancel: back to APEX-DOS) */
        if (Set.ShowTips) OpenWelcome();
    }
    if (themes) OpenThemes();           /* (Apex Plus! 97 Setup asked for Desktop Themes) */
    RunLoop(&Quit);
    SoundDone();
    GfxText();
    return 0;
}
