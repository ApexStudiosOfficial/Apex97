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

/* ------------------------------------------------------------------ the desktop (how it looks: desk.c) */
#define Desk DeskIcons
#define NDESK DESK_COUNT
/* before anyone's logged on, the desktop is just its colour: no icons, no taskbar */
#define LoggedOn DeskShowIcons

static void DeskPaint(WIN *w) { DeskDraw(); (void)w; }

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
    int hit;
    if (!LoggedOn) return;
    hit = DeskIconAt(x, y);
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
       SM_FIND, SM_DOCS, SM_DISPLAY, SM_MPLAYER, SM_SCANDISK, SM_LOGOFF, SM_OWRITE, SM_OBOOKS, SM_OSHOW, SM_OMAIL, SM_OBASE, SM_OMGR, SM_OCAL, SM_OCALC, SM_OTIMER, SM_THEMES, SM_TASKBAR, SM_TASKLIST, SM_SYSMON, SM_RECENT = 1100, SM_USER = 1200 };
static MENUITEM ToolItems[] = { { "ScanDisk", SM_SCANDISK, ICO_HARDDISK }, { "System Monitor", SM_SYSMON, ICO_SYSTEM }, { "Task List", SM_TASKLIST, ICO_APP }, { NULL } };
static MENU SysTools = { "System Tools", ToolItems };
static MENUITEM AccItems[] = { { "System Tools", 0, ICO_PROGRAMS, &SysTools }, { "Calculator", SM_CALC, ICO_CALC },
    { "Media Player", SM_MPLAYER, ICO_MPLAYER }, { "Notepad", SM_NOTEPAD, ICO_NOTEPAD }, { "Paint", SM_PAINT, ICO_PAINT }, { NULL } };
static MENU Accessories = { "Accessories", AccItems };
static MENUITEM GameItems[] = { { "Minesweeper", SM_MINES, ICO_MINES }, { NULL } };
static MENU Games = { "Games", GameItems };
static MENUITEM OfficeItems[] = { { "Apex Write", SM_OWRITE, ICO_WRITE }, { "Apex Books", SM_OBOOKS, ICO_BOOKS }, { "Apex Show", SM_OSHOW, ICO_SHOW },
    { "Apex Mail", SM_OMAIL, ICO_MAIL }, { "Apex Base", SM_OBASE, ICO_BASE }, { NULL, 0, -1 },
    /* (Apex Office 97 Extensions, once they're installed: [5] becomes a separator) */
    { "Office Manager", SM_OMGR, ICO_XMGR }, { "Apex Calendar", SM_OCAL, ICO_XCAL }, { "Apex Calc", SM_OCALC, ICO_XCALC },
    { "Apex Timer", SM_OTIMER, ICO_XTIMER }, { NULL } };
static MENU OfficeMenu = { "Apex Office 97", OfficeItems };
static MENUITEM ProgItems[6 + MAXUSER + 1] = {
    { "Apex Office 97", 0, ICO_OFFICE, &OfficeMenu, 0 },
    { "Accessories", 0, ICO_PROGRAMS, &Accessories }, { "Games", 0, ICO_PROGRAMS, &Games },
    { "APEX-DOS Prompt", SM_DOS, ICO_DOS }, { "Apex Explorer", SM_EXPLORER, ICO_EXPLORER }, { NULL } };
#define NPROGFIXED 5
static MENU Programs = { "Programs", ProgItems };
static MENUITEM DocItems[8] = { { "My Documents", SM_DOCS, ICO_DOCUMENTS }, { NULL } };
static MENU Documents = { "Documents", DocItems };
static MENUITEM SetItems[] = { { "&Control Panel", SM_CPANEL, ICO_CPANEL }, { "&Taskbar...", SM_TASKBAR, ICO_SETTINGS }, { "&Display", SM_DISPLAY, ICO_DISPLAY }, { NULL }, { NULL } };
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

/* your own programs on the Programs menu (Taskbar Properties adds them): HomeDir\STARTMNU.INI, Name=Path */
char UserName_[MAXUSER][32], UserPath[MAXUSER][80];
int UserIcon[MAXUSER];
int NUser;
void StartUserLoad(void)
{
    char p[96], line[120];
    FILE *f;
    int i;
    NUser = 0;
    sprintf(p, "%s\\STARTMNU.INI", HomeDir);
    if ((f = fopen(p, "r")) != NULL) {
        while (NUser < MAXUSER && fgets(line, sizeof(line), f)) {
            char *e = strchr(line, '=');
            line[strcspn(line, "\r\n")] = 0;
            if (!e || line[0] == ';' || line[0] == '[') continue;
            *e = 0;
            strncpy(UserName_[NUser], line, 31); UserName_[NUser][31] = 0;
            strncpy(UserPath[NUser], e + 1, 79); UserPath[NUser][79] = 0;
            UserIcon[NUser] = -1;
            if ((e = strchr(UserPath[NUser], '|')) != NULL) { *e = 0; UserIcon[NUser] = atoi(e + 1); }     /* (Name=Path|icon: a program's own) */
            NUser++;
        }
        fclose(f);
    }
    for (i = 0; i < NUser; i++) {
        MENUITEM *m = &ProgItems[NPROGFIXED + i];
        int icon = ICO_APP;
        FileKind(UserPath[i], &icon);
        if (UserIcon[i] >= 0 && UserIcon[i] < ICO_COUNT) icon = UserIcon[i];
        m->Text = UserName_[i]; m->Id = SM_USER + i; m->Icon = icon; m->Sub = NULL; m->Flags = 0;
    }
    ProgItems[NPROGFIXED + NUser].Text = NULL;
}
void StartUserSave(void)
{
    char p[96];
    FILE *f;
    int i;
    sprintf(p, "%s\\STARTMNU.INI", HomeDir);
    if ((f = fopen(p, "w")) == NULL) return;
    fprintf(f, "; your programs on the Start menu (Taskbar Properties): Name=Path\n");
    for (i = 0; i < NUser; i++) {
        if (UserIcon[i] >= 0) fprintf(f, "%s=%s|%d\n", UserName_[i], UserPath[i], UserIcon[i]);
        else fprintf(f, "%s=%s\n", UserName_[i], UserPath[i]);
    }
    fclose(f);
}
void RecentClear(void) { NRecent = 0; DocItems[1].Text = NULL; }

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
    OfficeItems[5].Text = OfficeExtensions(NULL) ? "-" : NULL;          /* (and its Extensions) */
    if (ThemesInstalled()) { SetItems[3].Text = "Desktop &Themes"; SetItems[3].Id = SM_THEMES; SetItems[3].Icon = ICO_THEMES; }    /* (and Apex Plus! 97) */
    else SetItems[3].Text = NULL;
    StartUserLoad();
    {   /* big icons and the banner, or small ones (Taskbar Properties) */
        int i;
        for (i = 0; StartItems[i].Text; i++) if (StartItems[i].Text[0] != '-') StartItems[i].Flags = Set.SmallStart ? 0 : MF_BIG;
    }
    CloseMenus();
    p = PopupMenu(TaskbarWin, StartItems, 2, 0, Set.SmallStart ? 0 : 22);
    if (!p) return;
    p->R.y = ScreenH - TASKH - p->R.h + 3;
    WinLayout(p);
    InvalidateWin(p);
    InvalidateWin(TaskbarWin);
}

/* ------------------------------------------------------------------ the taskbar */
static void TaskPaint(WIN *w) { TaskbarDraw(w, StartOpen()); }

static MENUITEM BarMenu[] = { { "&Cascade", 921, -1, NULL, 0 }, { "Tile &Horizontally", 922, -1, NULL, 0 }, { "&Minimize All Windows", 923, -1, NULL, 0 },
    { "-", 0, -1, NULL, 0 }, { "&Task List...", 924, -1, NULL, 0 }, { "P&roperties", 925, -1, NULL, 0 }, { NULL } };

static void TaskMouse(WIN *w, int Ev, int x, int y)
{
    if (Ev == M_RDOWN) { PopupMenu(w, BarMenu, MouseX, MouseY, 0); return; }
    if (Ev != M_DOWN && Ev != M_DBL) return;
    if (x < 60) { ShowStart(); return; }
    if (TaskbarClick(w, x)) return;
    if (Set.ShowClock && x >= w->R.w - 70) {
        if (x < w->R.w - 50 && Set.VolumeIcon) OpenVolume(); else OpenApplet(CPL_DATETIME);
    }
    (void)y;
}

static void TaskTimer(WIN *w)
{
    if (TaskClockTick()) Invalidate(MkRect(w->R.x + w->R.w - 70, w->R.y, 70, w->R.h));
    if (LoggedOn) TaskbarAutoHide();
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
            if (OfficeExtensions(NULL)) {
                if (!strcmp(up, "OFFICE") || !strcmp(up, "MANAGER")) { OpenOffice("/MANAGER"); return; }
                if (!strcmp(up, "CALENDAR")) { OpenOffice("/CALENDAR"); return; }
                if (!strcmp(up, "TIMER")) { OpenOffice("/TIMER"); return; }
                if (!strcmp(up, "APEXCALC") || !strcmp(up, "XCALC")) { OpenOffice("/XCALC"); return; }
            }
        }
        /* (to see the blue screen: a divide error, or a hang) */
        if (!strcmp(up, "CRASHTEST")) { volatile int z = 0; volatile int q = 1 / z; (void)q; return; }
        if (!strcmp(up, "HANGTEST")) { for (;;) ; }
        if (!strcmp(up, "GFXBENCH")) { extern void GfxBench(void); GfxBench(); return; }
        if (!strcmp(up, "SCANDISK")) { char sd[100]; sprintf(sd, "%s\\SCANDISK.EXE C:", HomeDir); RunDos(sd); return; }
        if (!strcmp(up, "MINES") || !strcmp(up, "WINMINE") || !strcmp(up, "MINESWEEPER")) { OpenMines(); return; }
        if (!strcmp(up, "CONTROL")) { OpenControlPanel(); return; }
        if (!strcmp(up, "DISPLAY") || !strcmp(up, "DESK.CPL")) { OpenApplet(CPL_DISPLAY); return; }
        if (!strcmp(up, "TASKMAN") || !strcmp(up, "TASKLIST")) { OpenTaskList(); return; }
        if (!strcmp(up, "SYSMON")) { OpenSysMon(); return; }
        if (!strcmp(up, "TASKBAR")) { OpenTaskbarProps(); return; }
        if (!strcmp(up, "COLORS") || !strcmp(up, "COLOURS")) { OpenColors(); return; }
        if (!strcmp(up, "APPWIZ") || !strcmp(up, "APPWIZ.CPL")) { OpenAddRemove(); return; }
        if (!strcmp(up, "MMSYS") || !strcmp(up, "MMSYS.CPL") || !strcmp(up, "MULTIMEDIA")) { OpenMultimedia(); return; }
        if (!strcmp(up, "SYSDM") || !strcmp(up, "SYSDM.CPL") || !strcmp(up, "SYSTEM")) { OpenSystem(); return; }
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

/* A DOS program (or the prompt) gets the whole of conventional memory: Apex97 closes its windows (each may
   ask to save), then hands the computer to a batch file that runs the program and starts Apex97 again
   afterwards (/BACK: no start-up screen, still logged on) - as Windows 95's MS-DOS mode did. Only if DOS
   can't do that does Apex97 stay in memory around it. */
static BOOL CloseAll(void);
void RunDos(const char *Command)
{
    char *comspec = getenv("COMSPEC"), bat[96], exe[96];
    const char *cs = comspec ? comspec : "C:\\COMMAND.COM";
    FILE *f;
    CloseMenus();
    if (!CloseAll()) return;
    SettingsSave();
    sprintf(bat, "%s\\DOSRUN.BAT", HomeDir);
    sprintf(exe, "%s\\APEX97.EXE", HomeDir);
    if ((f = fopen(bat, "w")) != NULL) {
        fprintf(f, "@echo off\r\nrem Apex97: a DOS program, then back to Apex97\r\ncls\r\n");
        if (!Command) fprintf(f, "echo.\r\necho Type EXIT and press ENTER to return to Apex97.\r\necho.\r\n%s\r\n", cs);
        else fprintf(f, "call %s\r\necho.\r\necho Press any key to return to Apex97.\r\npause >nul\r\n", Command);
        fprintf(f, "%s /BACK /USER:%s\r\n", exe, UserName[0] ? UserName : "-");
        fclose(f);
        WallFree(); OffFree();
        SoundDone(); CrashDone(); GfxText();
        execl(cs, cs, "/C", bat, NULL);
        /* (only if DOS couldn't) */
        SoundInit(); CrashInit();
        Resume();
        return;
    }
    WallFree(); OffFree();              /* (the DOS program gets their memory) */
    SoundDone(); CrashDone(); GfxText();
    if (!Command) {
        printf("\nType EXIT and press ENTER to return to Apex97.\n\n");
        spawnl(P_WAIT, cs, cs, NULL);
    } else {
        spawnl(P_WAIT, cs, cs, "/C", Command, NULL);
        printf("\nPress any key to return to Apex97.");
        while (!KeyRead()) ;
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
    DeskHandOver();                     /* (it keeps the screen as it is: the desktop stays) */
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
    DesktopWin->R = MkRect(0, 0, ScreenW, ScreenH); WinLayout(DesktopWin);
    TaskbarPlace();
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
        if (how == 3) { Dimmed = FALSE; Invalidate(MkRect(0, 0, ScreenW, ScreenH)); }     /* (the log-on comes up bright) */
        Flush();
        ShutDown(how);
        return;
    }
    if (Id == ID_NO) WinDestroy(w);
    if (Id == 13) OpenHelp();
}

/* the screen darkens behind Shut Down, wiped down from the top a band at a time (each band in step
   with the monitor's refresh, so it takes the same half second on any computer) */
static void DimWipe(void)
{
    int band = MAX(8, ScreenH / 30), y;
    WORD n;
    DWORD start;
    Flush();
    CursorHide();
    start = Ticks();
    for (y = 0; y < ScreenH; y += band) {
        DimRect(MkRect(0, y, ScreenW, MIN(band, ScreenH - y)));
        n = 0;
        while ((inp(0x3DA) & 8) && --n) ;              /* the end of this refresh, */
        while (!(inp(0x3DA) & 8) && --n) ;             /* the start of the next (n: a card that never says) */
        while (Ticks() - start < (DWORD)(y + band) * 9 / ScreenH) ;   /* (and never quicker than half a second: some
                                                                          emulated cards don't keep time with the refresh) */
    }
    SetClip(MkRect(0, 0, ScreenW, ScreenH));
    Dimmed = TRUE;
    CursorShow();
}

void ShutDownDialog(void)
{
    WIN *w;
    CTRL *c;
    if (Dimmed) return;                 /* (it's up already) */
    CloseMenus();
    DimWipe();
    w = WinCreate("Shut Down Apex97", -1, 0, 0, 420, 220, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
    if (!w) { Dimmed = FALSE; Invalidate(MkRect(0, 0, ScreenW, ScreenH)); return; }
    DimUnder = w;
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
    Dimmed = FALSE; DimUnder = NULL;    /* (No: the screen as it was) */
    Invalidate(MkRect(0, 0, ScreenW, ScreenH));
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
    case SM_OMGR: OpenOffice("/MANAGER"); break;
    case SM_OCAL: OpenOffice("/CALENDAR"); break;
    case SM_OCALC: OpenOffice("/XCALC"); break;
    case SM_OTIMER: OpenOffice("/TIMER"); break;
    case SM_TASKBAR: case 925: OpenTaskbarProps(); break;
    case 921: case 922: case 923: WinArrange(Id - 921); break;
    case 924: OpenTaskList(); break;
    case SM_TASKLIST: OpenTaskList(); break;
    case SM_SYSMON: OpenSysMon(); break;
    default:
        if (Id >= SM_RECENT && Id < SM_RECENT + 6) OpenFile(Recent[Id - SM_RECENT]);
        if (Id >= SM_USER && Id < SM_USER + NUser) OpenFile(UserPath[Id - SM_USER]);
    }
}

/* each tick: the screen saver, when it's time (the check here, in the part of Apex97 always in memory;
   the saver itself only comes in when it runs) */
static void ShellIdle(void)
{
    static DWORD lastCal;
    if (Set.Saver > 0 && Ticks() - InputTick > (DWORD)Set.SaverWait * 1092UL) SaverRun(Set.Saver);
    if (Ticks() - lastCal >= 1092UL && LoggedOn && !OpenMenu) { lastCal = Ticks(); RemindCheck(); }     /* (Apex Calendar's reminders) */
}

static void ShellKey(int k)
{
    if (k == K_CTRLALTDEL) { TaskListKey(); return; }      /* (the Task List; again, and the computer restarts) */
    if (!LoggedOn) return;
    if (k == 0x011B && (KeyShift() & SHIFT_CTRL) && (KeyShift() & SHIFT_ANY)) { OpenTaskList(); return; }   /* Ctrl+Shift+Esc */
    if ((k == 0x011B && (KeyShift() & SHIFT_CTRL))) { ShowStart(); if (OpenMenu) { OpenMenu->Hot = 0; } return; }
    if (k == K_ALTF4) ShutDownDialog();
}

/* ------------------------------------------------------------------ starting */
static BOOL A97Icons(int Kind, int Id) { return (Kind != 2 && Kind != 3) || Id <= ICO_OFFICE || (Id >= ICO_XCAL && Id <= ICO_GAMEPACK); }
static BOOL Back;
static char BackUser[24], RunAfter[96];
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
        if (!strnicmp(argv[i], "/RUN:", 5)) strncpy(RunAfter, argv[i] + 5, sizeof(RunAfter) - 1);     /* (a Setup: "Start it now") */
    }
    ResWant48 = DeskWants48;            /* (the desktop's large icons, if they're on) */
    ResWant = A97Icons;                 /* (Apex Office's own icons stay in the file) */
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
        PalHold = !GfxKept;             /* (back from a program that left the desktop on the screen: nothing to hide) */
        GfxPalette();
        if (PalHold && !GfxFixedColours()) for (i = 0; i < 256; i++) SetPaletteEntry((BYTE)i, 0, 0, 0);
        ApplyScheme();
        ThemesStart();                  /* the wallpaper, pointers, icons */
        IdleHook = ShellIdle;           /* (and the screen saver) */
        WorkArea = MkRect(0, 0, ScreenW, ScreenH - TASKH);
        DesktopWin = WinCreate("Desktop", -1, 0, 0, ScreenW, ScreenH, WS_DESKTOP | WS_NOTASK);
        DesktopWin->Paint = DeskPaint; DesktopWin->Mouse = DeskMouse; DesktopWin->Key = DeskKey; DesktopWin->Command = DeskCommand;
        WinShow(DesktopWin);
        TaskbarWin = WinCreate("Taskbar", -1, 0, ScreenH - TASKH, ScreenW, TASKH, WS_TOPMOST | WS_NOTASK);
        TaskbarWin->Paint = TaskPaint; TaskbarWin->Mouse = TaskMouse; TaskbarWin->Timer = TaskTimer; TaskbarWin->Command = TaskCommand;
        WinShow(TaskbarWin);
        if (Set.Logon && !Back) { LoggedOn = FALSE; TaskbarWin->Visible = FALSE; }      /* nothing but the colour till log-on */
        TaskbarPlace();
        TaskTimer(TaskbarWin);
        TaskbarChanged = TaskbarRepaint;
        ShellHook = ShellKey;
        if (GfxKept) InvalidateWin(TaskbarWin);     /* (the desktop's already there, drawn the same) */
        else Invalidate(MkRect(0, 0, ScreenW, ScreenH));
        Flush();
        if (PalHold) { PalHold = FALSE; GfxPalette(); }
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
    if (RunAfter[0]) RunProgram(RunAfter);
    RunLoop(&Quit);
    SoundDone();
    GfxText();
    return 0;
}
