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

/* ------------------------------------------------------------------ the desktop */
static const BYTE Patterns[8][8] = {
    { 0 }, { 0x88, 0x22, 0x88, 0x22, 0x88, 0x22, 0x88, 0x22 }, { 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55 },
    { 0x80, 0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01 }, { 0xFF, 0x80, 0x80, 0x80, 0xFF, 0x08, 0x08, 0x08 },
    { 0x18, 0x24, 0x42, 0x81, 0x81, 0x42, 0x24, 0x18 }, { 0x10, 0x38, 0x7C, 0xFE, 0x7C, 0x38, 0x10, 0x00 },
    { 0x00, 0x66, 0x66, 0x00, 0x00, 0x66, 0x66, 0x00 } };

static void DeskPaint(WIN *w)
{
    FillRect(Clip.x, Clip.y, Clip.w, Clip.h, Sc.Desktop);
    if (Set.Pattern > 0 && Set.Pattern < 8) {
        static BYTE line[1288];
        int x, y;
        for (y = Clip.y; y < Clip.y + Clip.h; y++) {
            BYTE row = Patterns[Set.Pattern][y & 7];
            if (!row) continue;
            for (x = Clip.x; x < Clip.x + Clip.w && x - Clip.x < 1280; x++) line[x - Clip.x] = row & (0x80 >> (x & 7)) ? C_BLACK : C_CLEAR;
            BlitRow(Clip.x, y, Clip.w, (BYTE FAR *)line, TRUE);
        }
    }
    (void)w;
}

/* ------------------------------------------------------------------ the Start menu */
enum { OS_WRITE = 3000, OS_BOOKS, OS_SHOW, OS_MAIL, OS_BASE, OS_OPEN, OS_BACK, OS_HELP };
static MENUITEM StartItems[] = {
    { "Apex &Write", OS_WRITE, ICO_WRITE, NULL, MF_BIG }, { "Apex &Books", OS_BOOKS, ICO_BOOKS, NULL, MF_BIG },
    { "Apex &Show", OS_SHOW, ICO_SHOW, NULL, MF_BIG }, { "Apex &Mail", OS_MAIL, ICO_MAIL, NULL, MF_BIG },
    { "Apex B&ase", OS_BASE, ICO_BASE, NULL, MF_BIG }, { "-", 0, -1, NULL, 0 },
    { "&Open Office Document...", OS_OPEN, ICO_FOLDEROPEN, NULL, MF_BIG }, { "Apex Office &Help", OS_HELP, ICO_HELP, NULL, MF_BIG },
    { "-", 0, -1, NULL, 0 }, { "&Close Apex Office", OS_BACK, ICO_SHUTDOWN, NULL, MF_BIG }, { NULL } };

static BOOL StartOpen(void) { return OpenMenu && OpenMenu->Owner == TaskbarWin; }
static void ShowStart(void)
{
    WIN *p;
    if (StartOpen()) { CloseMenus(); return; }
    CloseMenus();
    p = PopupMenu(TaskbarWin, StartItems, 2, 0, 22);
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
    case OS_HELP: OfficeHelp(NULL, "Apex Office 97"); break;
    case OS_OPEN: {
        static char p[96] = "";
        if (FileDialog(NULL, FALSE, "Open Office Document", "*.*", p)) OpenByName(p);
        break; }
    case OS_BACK: if (CloseAll()) Leaving = TRUE; break;
    }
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
static int TaskButtonW(void) { int avail = ScreenW - 64 - 72; return NTask ? MIN(160, avail / NTask) : 0; }

static void TaskPaint(WIN *w)
{
    RECT r = w->R;
    int i, bw, x;
    FillRect(r.x, r.y, r.w, r.h, Sc.Face);
    HLine(r.x, r.y + 1, r.w, Sc.Light);
    {
        RECT b = MkRect(r.x + 2, r.y + 4, 56, 22);
        BOOL down = StartOpen();
        Bevel(b.x, b.y, b.w, b.h, down);
        DrawPic(&LogoSmall, b.x + 4 + down, b.y + 3 + down);
        DrawText(&FontBold, b.x + 23 + down, b.y + 5 + down, "Start", Sc.Text);
    }
    TaskList();
    bw = TaskButtonW();
    x = r.x + 62;
    for (i = 0; i < NTask; i++) {
        WIN *t = TaskWins[i];
        BOOL on = t == Active && !t->Minimized;
        RECT b = MkRect(x, r.y + 4, bw - 3, 22);
        if (on) {
            static BYTE row[168];
            int yy, xx;
            for (yy = b.y + 2; yy < b.y + b.h - 2; yy++) {
                for (xx = 0; xx < b.w - 4 && xx < 168; xx++) row[xx] = ((xx + yy) & 1) ? Sc.Face : Sc.Light;
                BlitRow(b.x + 2, yy, MIN(b.w - 4, 168), (BYTE FAR *)row, FALSE);
            }
        }
        Bevel(b.x, b.y, b.w, b.h, on);
        if (t->Icon >= 0) DrawPic(&Icon16[t->Icon], b.x + 4 + on, b.y + 3 + on);
        DrawTextFit(on ? &FontBold : &FontUi, b.x + 23 + on, b.y + 5 + on, t->Title, Sc.Text, b.w - 28);
        x += bw;
    }
    {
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
    (void)y;
}

static void TaskCommand(WIN *w, int Id) { StartCommand(Id); (void)w; }

static void TaskTimer(WIN *w)
{
    char s[12];
    FmtTime(s);
    if (strcmp(s, ClockText)) { strcpy(ClockText, s); Invalidate(MkRect(w->R.x + w->R.w - 70, w->R.y, 70, w->R.h)); }
}

void OfficeTaskbar(void) { if (TaskbarWin) InvalidateWin(TaskbarWin); }

/* ------------------------------------------------------------------ the Office Shortcut Bar: a strip of
   buttons, one a program, at the top right of the screen */
static WIN *ShortBar;
static int ShortHot = -1;
static const int ShortIcons[] = { ICO_OFFICE, ICO_WRITE, ICO_BOOKS, ICO_SHOW, ICO_MAIL, ICO_BASE };
static const int ShortIds[] = { 0, OS_WRITE, OS_BOOKS, OS_SHOW, OS_MAIL, OS_BASE };
static const char *ShortTips[] = { "Apex Office 97", "New Apex Write document", "New Apex Books workbook",
                                   "New Apex Show presentation", "Apex Mail", "New Apex Base database" };

static void ShortPaint(WIN *w)
{
    RECT r = w->R;
    int i;
    FillRect(r.x, r.y, r.w, r.h, Sc.Face);
    Bevel(r.x, r.y, r.w, r.h, FALSE);
    for (i = 0; i < 6; i++) {
        int x = r.x + 4 + i * 26 + (i > 0) * 6, y = r.y + 4;
        if (i == ShortHot && i > 0) Bevel1(x - 2, y - 2, 24, 24, (MouseButtons & 1) != 0);
        DrawPic(&Icon16[ShortIcons[i]], x + 2, y + 2);
    }
    VLine(r.x + 31, r.y + 4, 20, Sc.Shadow); VLine(r.x + 32, r.y + 4, 20, Sc.Light);
}

static void ShortMouse(WIN *w, int Ev, int x, int y)
{
    int i = x < 30 ? 0 : (x - 10) / 26;
    if (y < 0 || y > w->R.h || i > 5) i = -1;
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
           Id == ICO_FOLDER || Id == ICO_FOLDEROPEN || Id == ICO_BIN || Id >= ICO_WRITE;
}

static void GoBack(void)
{
    char exe[100], user[32];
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
    ResWant = WantIcon;
    if (!ResLoad(path)) { GfxText(); printf("Apex Office 97 can't read %s (Apex97 needs to be installed).\n", path); return 1; }
    ResPics5 = TbPic; ResPics5N = TB_COUNT;
    sprintf(path, "%s\\OFFICE.RES", OfficeDir);
    ResLoad(path);
    ApplyScheme();
    if (Set.Cursors[0]) { sprintf(path, "%s\\THEMES\\%s", HomeDir, Set.Cursors); CursorLoad(path); }     /* (the desktop theme's pointers) */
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
    ShortBar = WinCreate("Office Shortcut Bar", -1, ScreenW - 176, 0, 172, 28, WS_TOPMOST | WS_NOTASK);
    ShortBar->Paint = ShortPaint; ShortBar->Mouse = ShortMouse; ShortBar->Timer = ShortTimer;
    WinShow(ShortBar);
    TaskTimer(TaskbarWin);
    TaskbarChanged = OfficeTaskbar;
    ShellHook = ShellKey;
    Invalidate(MkRect(0, 0, ScreenW, ScreenH));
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
    } else if (open && open[0]) OpenByName(open);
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
