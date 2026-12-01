/*
 * oshell.c - OFFICE97.EXE starting and ending: Apex97 starts it as
 *
 *     OFFICE97.EXE /APEX97 <Apex97's folder> <user> [/WRITE | /BOOKS | /SHOW | /MAIL | /BASE | a document]
 *
 * and it takes over the screen: the desktop's colour and pattern, a taskbar of its own (Start: the Office
 * programs, and back to Apex97), and the Office Shortcut Bar at the top right. When the last program
 * closes, it starts Apex97 again in its place (/BACK: no start-up screen, no log-on). Started from the
 * APEX-DOS prompt instead, it goes back to the prompt.
 */
#include "office/office.h"
#include <process.h>
#include <direct.h>

char OfficeDir[80], UserName[24];
char MyDocs[] = "C:\\MYDOCS";
char FAR *Clipboard;
unsigned ClipLen;
static BOOL FromApex97, Leaving;
static char ProductId[32];

/* ------------------------------------------------------------------ the desktop: Apex97's, as it looks
   (desk.c) - the icons, wallpaper and all, so starting Office changes nothing on the screen but its windows */
static void DeskPaint(WIN *w) { DeskDraw(); (void)w; }

/* ------------------------------------------------------------------ the Start menu */
enum { OS_WRITE = 3000, OS_BOOKS, OS_SHOW, OS_MAIL, OS_BASE, OS_OPEN, OS_BACK, OS_HELP, OS_MGR, OS_CAL, OS_XCALC, OS_TIMER };
static MENUITEM StartItems[] = {
    { "Apex &Write", OS_WRITE, ICO_WRITE, NULL, MF_BIG }, { "Apex &Books", OS_BOOKS, ICO_BOOKS, NULL, MF_BIG },
    { "Apex &Show", OS_SHOW, ICO_SHOW, NULL, MF_BIG }, { "Apex &Mail", OS_MAIL, ICO_MAIL, NULL, MF_BIG },
    { "Apex B&ase", OS_BASE, ICO_BASE, NULL, MF_BIG }, { "-", 0, -1, NULL, 0 },
    { "&Open Office Document...", OS_OPEN, ICO_FOLDEROPEN, NULL, MF_BIG }, { "Apex Office &Help", OS_HELP, ICO_HELP, NULL, MF_BIG },
    { "-", 0, -1, NULL, 0 }, { "&Close Apex Office", OS_BACK, ICO_SHUTDOWN, NULL, MF_BIG }, { NULL } };

/* with the Extensions: theirs too */
static MENUITEM XStartItems[] = {
    { "Office &Manager", OS_MGR, ICO_XMGR, NULL, MF_BIG }, { "-", 0, -1, NULL, 0 },
    { "Apex &Write", OS_WRITE, ICO_WRITE, NULL, MF_BIG }, { "Apex &Books", OS_BOOKS, ICO_BOOKS, NULL, MF_BIG },
    { "Apex &Show", OS_SHOW, ICO_SHOW, NULL, MF_BIG }, { "Apex &Mail", OS_MAIL, ICO_MAIL, NULL, MF_BIG },
    { "Apex B&ase", OS_BASE, ICO_BASE, NULL, MF_BIG }, { "-", 0, -1, NULL, 0 },
    { "Apex &Calendar", OS_CAL, ICO_XCAL, NULL, MF_BIG }, { "Apex Ca&lc", OS_XCALC, ICO_XCALC, NULL, MF_BIG }, { "Apex &Timer", OS_TIMER, ICO_XTIMER, NULL, MF_BIG },
    { "-", 0, -1, NULL, 0 },
    { "&Open Office Document...", OS_OPEN, ICO_FOLDEROPEN, NULL, MF_BIG }, { "Apex Office &Help", OS_HELP, ICO_HELP, NULL, MF_BIG },
    { "-", 0, -1, NULL, 0 }, { "&Close Apex Office", OS_BACK, ICO_SHUTDOWN, NULL, MF_BIG }, { NULL } };

static BOOL StartOpen(void) { return OpenMenu && OpenMenu->Owner == TaskbarWin; }
static void ShowStart(void)
{
    WIN *p;
    if (StartOpen()) { CloseMenus(); return; }
    CloseMenus();
    p = PopupMenu(TaskbarWin, ExtPresent ? XStartItems : StartItems, 2, 0, 22);
    if (!p) return;
    p->R.y = ScreenH - TASKH - p->R.h + 3;
    WinLayout(p);
    InvalidateWin(p);
    InvalidateWin(TaskbarWin);
}

static BOOL AnyPrograms(void)
{
    int i;
    for (i = 0; i < NWins; i++) if (!(Wins[i]->Flags & (WS_DESKTOP | WS_TOPMOST | WS_POPUP | WS_NOTASK))) return TRUE;
    return FALSE;
}

/* every program asked to close (each may ask to save); TRUE if they all did */
static BOOL CloseAll(void)
{
    int i;
    for (i = NWins - 1; i >= 0; i--) {
        WIN *w = Wins[i];
        if (w->Flags & (WS_DESKTOP | WS_TOPMOST | WS_POPUP)) continue;
        WinClose(w);
        Flush();
    }
    return !AnyPrograms();
}

void OpenByName(const char *Path)
{
    const char *dot = strrchr(Path, '.');
    char ext[4] = "";
    if (dot && strlen(dot) <= 4) { strcpy(ext, dot + 1); strupr(ext); }
    if (!strcmp(ext, "ABK") || !strcmp(ext, "CSV")) OpenBooks(Path);
    else if (!strcmp(ext, "ASH")) OpenShow(Path);
    else if (!strcmp(ext, "ABS")) OpenBase(Path);
    else OpenWrite(Path);
}

static void StartCommand(int Id)
{
    switch (Id) {
    case OS_WRITE: OpenWrite(NULL); break;
    case OS_BOOKS: OpenBooks(NULL); break;
    case OS_SHOW: OpenShow(NULL); break;
    case OS_MAIL: OpenMail(); break;
    case OS_BASE: OpenBase(NULL); break;
    case OS_MGR: OpenManager(); break;
    case OS_CAL: OpenCalendar(); break;
    case OS_XCALC: OpenXCalc(); break;
    case OS_TIMER: OpenTimer(); break;
    case OS_HELP: OfficeHelp(NULL, "Apex Office 97"); break;
    case OS_OPEN: {
        static char p[96] = "";
        if (FileDialog(NULL, FALSE, "Open Office Document", "*.*", p)) OpenByName(p);
        break; }
    case OS_BACK: if (CloseAll()) Leaving = TRUE; break;
    }
}

/* ------------------------------------------------------------------ the taskbar */
static void TaskPaint(WIN *w) { TaskbarDraw(w, StartOpen()); }

static void TaskMouse(WIN *w, int Ev, int x, int y)
{
    if (Ev != M_DOWN && Ev != M_DBL) return;
    if (x < 60) { ShowStart(); return; }
    TaskbarClick(w, x);
    (void)y;
}

static void TaskCommand(WIN *w, int Id) { StartCommand(Id); (void)w; }

static void TaskTimer(WIN *w)
{
    static DWORD lastCal;
    if (TaskClockTick()) Invalidate(MkRect(w->R.x + w->R.w - 70, w->R.y, 70, w->R.h));
    if (ExtPresent && Ticks() - lastCal >= 1092UL && !OpenMenu) { lastCal = Ticks(); CalTick(); }      /* (Apex Calendar's reminders, once a minute) */
    TaskbarAutoHide();
}

void OfficeTaskbar(void) { if (TaskbarWin) InvalidateWin(TaskbarWin); }

/* ------------------------------------------------------------------ the Office Shortcut Bar: a strip of
   buttons, one a program, at the top right of the screen */
static WIN *ShortBar;
static int ShortHot = -1;
static const int ShortIcons[] = { ICO_OFFICE, ICO_WRITE, ICO_BOOKS, ICO_SHOW, ICO_MAIL, ICO_BASE, ICO_XMGR, ICO_XCAL, ICO_XCALC, ICO_XTIMER };
static const int ShortIds[] = { 0, OS_WRITE, OS_BOOKS, OS_SHOW, OS_MAIL, OS_BASE, OS_MGR, OS_CAL, OS_XCALC, OS_TIMER };
#define NSHORT (ExtPresent ? 10 : 6)
static const char *ShortTips[] = { "Apex Office 97", "New Apex Write document", "New Apex Books workbook",
                                   "New Apex Show presentation", "Apex Mail", "New Apex Base database" };

static void ShortPaint(WIN *w)
{
    RECT r = w->R;
    int i;
    FillRect(r.x, r.y, r.w, r.h, Sc.Face);
    Bevel(r.x, r.y, r.w, r.h, FALSE);
    for (i = 0; i < NSHORT; i++) {
        int x = r.x + 4 + i * 26 + (i > 0) * 6, y = r.y + 4;
        if (i == ShortHot && i > 0) Bevel1(x - 2, y - 2, 24, 24, (MouseButtons & 1) != 0);
        DrawPic(&Icon16[ShortIcons[i]], x + 2, y + 2);
    }
    VLine(r.x + 31, r.y + 4, 20, Sc.Shadow); VLine(r.x + 32, r.y + 4, 20, Sc.Light);
}

static void ShortMouse(WIN *w, int Ev, int x, int y)
{
    int i = x < 30 ? 0 : (x - 10) / 26;
    if (y < 0 || y > w->R.h || i >= NSHORT) i = -1;
    if (i != ShortHot) { ShortHot = i; InvalidateWin(w); }
    if (Ev == M_UP && i > 0) StartCommand(ShortIds[i]);
    if (Ev == M_DOWN || Ev == M_UP) InvalidateWin(w);
    if (Ev == M_MOVE && i >= 0) {}
    (void)ShortTips;
}

static void ShortTimer(WIN *w)
{
    if (ShortHot >= 0 && !RectHit(&w->R, MouseX, MouseY)) { ShortHot = -1; InvalidateWin(w); }
}

/* ------------------------------------------------------------------ about, help */
const char *OfficeProductId(void)
{
    if (!ProductId[0]) {
        char p[96], line[80];
        FILE *f;
        strcpy(ProductId, "(not registered)");
        sprintf(p, "%s\\OFFICE.INI", OfficeDir);
        if ((f = fopen(p, "r")) != NULL) {
            while (fgets(line, sizeof(line), f)) if (!strncmp(line, "ProductID=", 10)) { sscanf(line + 10, "%30[^\r\n]", ProductId); }
            fclose(f);
        }
    }
    return ProductId;
}

static char RegName[48], RegOrg[48];
static void RegLoad(void)
{
    char p[96], line[100];
    FILE *f;
    sprintf(p, "%s\\OFFICE.INI", OfficeDir);
    strcpy(RegName, UserName);
    if ((f = fopen(p, "r")) != NULL) {
        while (fgets(line, sizeof(line), f)) {
            if (!strncmp(line, "Name=", 5)) sscanf(line + 5, "%46[^\r\n]", RegName);
            if (!strncmp(line, "Organization=", 13)) sscanf(line + 13, "%46[^\r\n]", RegOrg);
        }
        fclose(f);
    }
}

/* the memory still to be had: DOS's, and what the heap has free */
unsigned long OfficeFree(void)
{
    struct _heapinfo h;
    unsigned dos = 0;
    unsigned long fr = 0;
    _dos_allocmem(0xFFFF, &dos);
    h._pentry = NULL;
    while (_fheapwalk(&h) == _HEAPOK) if (h._useflag == _FREEENTRY) fr += h._size;
    return (unsigned long)dos * 16 + fr;
}

void OfficeAbout(WIN *Owner, const char *Program, int Icon)
{
    char text[480];
    sprintf(text, "%s\nPart of Apex Office 97, version " OFFICE_VERSION "\n\n"
                  "This product is licensed to:\n    %s\n    %s\n\nProduct ID: %s\n\n"
                  "Copyright (C) 2026 Apex Studios.\nFree software under the GNU GPL.\nFree memory: %lu KB",
            Program, RegName[0] ? RegName : "(no name)", RegOrg, OfficeProductId(), OfficeFree() / 1024);
    MessageBox(Owner, Program, text, Icon, MB_OK);
}

void OfficeHelp(WIN *Owner, const char *Program)
{
    char text[700];
    sprintf(text, "%s Help\n\n"
            "Apex Write - letters, reports and other documents (.AWD).\n"
            "Apex Books - worksheets that add up figures for you (.ABK).\n"
            "Apex Show - slides to present, full screen (.ASH).\n"
            "Apex Mail - messages to the other people on this computer,\n    and your calendar, contacts and tasks.\n"
            "Apex Base - tables of records, with queries, forms and reports (.ABS).\n\n"
            "Each program's toolbar buttons do the things you do most;\n"
            "the menus have everything. Point at a button to see it raise.\n\n"
            "To go back to Apex97, close the programs (or click Start,\nthen Close Apex Office).", Program);
    MessageBox(Owner, Program, text, ICO_HELP, MB_OK);
}

/* ------------------------------------------------------------------ starting, leaving */
static void ShellKey(int k)
{
    if (k == K_CTRLESC && (KeyShift() & SHIFT_CTRL)) { ShowStart(); if (OpenMenu) OpenMenu->Hot = 0; }
}

/* the icons Office shows (the rest of Apex97's stay in the file: memory is for the documents) */
static BOOL WantIcon(int Kind, int Id)
{
    if (Kind == 1) return Id < 3;       /* the window fonts (not the big ones) */
    if (Kind == 4) return Id == 0;      /* the Start button's logo (not the Start menu's banner or Setup's picture) */
    if (Kind == 3) return TRUE;         /* the small ones: menus, lists, the taskbar */
    return Id == ICO_INFO || Id == ICO_WARN || Id == ICO_ERROR || Id == ICO_QUESTION || Id == ICO_HELP || Id == ICO_KEY ||
           Id == ICO_FOLDER || Id == ICO_FOLDEROPEN || Id == ICO_BIN || (Id >= ICO_WRITE && Id <= ICO_XMGR) ||
           Id == ICO_COMPUTER || Id == ICO_DOCUMENTS || Id == ICO_BINFULL || Id == ICO_DOS || Id == ICO_EXPLORER;    /* (the desktop's) */
}

static void GoBack(void)
{
    char exe[100], user[32];
    if (FromApex97) {                   /* the screen left as Apex97's desktop, for it to keep */
        DeskHandOver();
        ShortBar = NULL;
        WallFree();
    }
    SoundDone();
    CrashDone();
    if (FromApex97) {
        sprintf(exe, "%s\\APEX97.EXE", HomeDir);
        sprintf(user, "/USER:%s", UserName[0] ? UserName : "-");
        execl(exe, exe, "/BACK", user, NULL);
        /* (only if it couldn't) */
    }
    GfxText();
    if (FromApex97) printf("Apex Office 97 couldn't start Apex97 again (%s\\APEX97.EXE).\n", HomeDir);
    exit(0);
}

int main(int argc, char **argv)
{
    int i;
    char *s, path[100];
    const char *open = NULL;
    strncpy(OfficeDir, argv[0], sizeof(OfficeDir) - 1);
    s = strrchr(OfficeDir, '\\');
    if (s) *s = 0; else getcwd(OfficeDir, sizeof(OfficeDir));
    strcpy(HomeDir, "C:\\APEX97");
    for (i = 1; i < argc; i++) {
        if (!stricmp(argv[i], "/APEX97") && i + 2 < argc) {
            FromApex97 = TRUE;
            strncpy(HomeDir, argv[i + 1], sizeof(HomeDir) - 1);
            if (strcmp(argv[i + 2], "-")) strncpy(UserName, argv[i + 2], sizeof(UserName) - 1);
            i += 2;
        } else open = argv[i];
    }
    SettingsLoad();
    if (!UserName[0]) strcpy(UserName, Set.LastUser);
    if (!GfxInit(Set.Width, Set.Height) && !GfxInit(640, 480)) {
        printf("Apex Office 97 needs Apex97's display settings: %s\n", GfxWhy);
        return 1;
    }
    sprintf(path, "%s\\APEX97.RES", HomeDir);
    ResWant48 = DeskWants48;            /* (the desktop's large icons, if they're on) */
    ResWant = WantIcon;
    if (!ResLoad(path)) { GfxText(); printf("Apex Office 97 can't read %s (Apex97 needs to be installed).\n", path); return 1; }
    ResPics5 = TbPic; ResPics5N = TB_COUNT;
    sprintf(path, "%s\\OFFICE.RES", OfficeDir);
    ResLoad(path);
    ApplyScheme();
    DeskShowIcons = FromApex97;         /* Apex97's desktop: its wallpaper, its icons (the desktop theme's), its pointers */
    DeskSpriteWanted = FALSE;
    DeskLoadLooks();
    SoundInit();
    MouseInit();
    RegLoad();
    WorkArea = MkRect(0, 0, ScreenW, ScreenH - TASKH);
    DesktopWin = WinCreate("Desktop", -1, 0, 0, ScreenW, ScreenH, WS_DESKTOP | WS_NOTASK);
    DesktopWin->Paint = DeskPaint;
    WinShow(DesktopWin);
    TaskbarWin = WinCreate("Taskbar", -1, 0, ScreenH - TASKH, ScreenW, TASKH, WS_TOPMOST | WS_NOTASK);
    TaskbarWin->Paint = TaskPaint; TaskbarWin->Mouse = TaskMouse; TaskbarWin->Timer = TaskTimer; TaskbarWin->Command = TaskCommand;
    WinShow(TaskbarWin);
    ShortBar = WinCreate("Office Shortcut Bar", -1, ScreenW - 18 - NSHORT * 26, 0, 14 + NSHORT * 26, 28, WS_TOPMOST | WS_NOTASK);
    ShortBar->Paint = ShortPaint; ShortBar->Mouse = ShortMouse; ShortBar->Timer = ShortTimer;
    WinShow(ShortBar);
    TaskbarPlace();                     /* (Taskbar Properties: on top or not, tucked away or not) */
    TaskTimer(TaskbarWin);
    TaskbarChanged = OfficeTaskbar;
    ShellHook = ShellKey;
    if (GfxKept) { InvalidateWin(TaskbarWin); InvalidateWin(ShortBar); }  /* (Apex97 left its desktop on the screen) */
    else Invalidate(MkRect(0, 0, ScreenW, ScreenH));
    Flush();
    CursorShow();
    CrashInit();
    atexit(CrashDone);
    if (open && open[0] == '/') {
        if (!stricmp(open, "/WRITE")) OpenWrite(NULL);
        else if (!stricmp(open, "/BOOKS")) OpenBooks(NULL);
        else if (!stricmp(open, "/SHOW")) OpenShow(NULL);
        else if (!stricmp(open, "/MAIL")) OpenMail();
        else if (!stricmp(open, "/BASE")) OpenBase(NULL);
        else if (!stricmp(open, "/MANAGER")) OpenManager();
        else if (!stricmp(open, "/CALENDAR")) OpenCalendar();
        else if (!stricmp(open, "/XCALC")) OpenXCalc();
        else if (!stricmp(open, "/TIMER")) OpenTimer();
        else if (ExtPresent) OpenManager(); else OpenWrite(NULL);
    } else if (open && open[0]) OpenByName(open);
    else if (ExtPresent) OpenManager();
    else OpenWrite(NULL);
    /* the loop: until Close Apex Office, or the last program closes */
    {
        BOOL had = FALSE;
        while (!Leaving) {
            RunStep();
            if (AnyPrograms()) had = TRUE;
            else if (had && !OpenMenu) Leaving = TRUE;
        }
    }
    GoBack();
    return 0;
}
