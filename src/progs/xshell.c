/*
 * xshell.c - the start and end of each program that comes on disks of its own. Apex97 starts it as
 *
 *     PROGRAM.EXE /APEX97 <Apex97's folder> <user> /RUN
 *
 * (Apex97 hands it the screen, as it does Apex Office 97). It keeps Apex97's desktop as it was - wallpaper,
 * icons, colours - with a taskbar of its own whose Start menu is the program's, and when its last window
 * closes it starts Apex97 again (/BACK). Started from the APEX-DOS prompt instead, it goes back there.
 * These programs are free software under the GNU GPL, version 2 or later.
 */
#include "progs/xapp.h"
#include <process.h>
#include <direct.h>
#include <dos.h>
#include <time.h>
#include <malloc.h>
#include <stddef.h>

char AppDir[80], UserName[24];
char MyDocs[] = "C:\\MYDOCS";
char FAR *Clipboard;
unsigned ClipLen;
static BOOL FromApex97, Leaving;
BOOL ShellResize(void) { return TRUE; }

/* ------------------------------------------------------------------ the desktop: Apex97's, as it looks */
static void DeskPaint(WIN *w) { DeskDraw(); (void)w; }

/* ------------------------------------------------------------------ the Start menu: the program's, then Close */
enum { XS_ABOUT = 3900, XS_HELP, XS_CLOSE };
static MENUITEM StartItems[24];
static char CloseText[48];

static BOOL StartOpen(void) { return OpenMenu && OpenMenu->Owner == TaskbarWin; }
static void ShowStart(void)
{
    WIN *p;
    int n = 0, i;
    if (StartOpen()) { CloseMenus(); return; }
    CloseMenus();
    if (App.Start) for (i = 0; App.Start[i].Text && n < 18; i++) { StartItems[n] = App.Start[i]; StartItems[n].Flags |= MF_BIG; n++; }
    if (n) { StartItems[n].Text = "-"; StartItems[n].Id = 0; StartItems[n].Icon = -1; StartItems[n].Sub = NULL; StartItems[n].Flags = 0; n++; }
    StartItems[n].Text = "&Help"; StartItems[n].Id = XS_HELP; StartItems[n].Icon = ICO_HELP; StartItems[n].Sub = NULL; StartItems[n].Flags = MF_BIG; n++;
    StartItems[n].Text = "-"; StartItems[n].Id = 0; StartItems[n].Icon = -1; StartItems[n].Sub = NULL; StartItems[n].Flags = 0; n++;
    sprintf(CloseText, "&Close %s", App.Name);
    StartItems[n].Text = CloseText; StartItems[n].Id = XS_CLOSE; StartItems[n].Icon = ICO_SHUTDOWN; StartItems[n].Sub = NULL; StartItems[n].Flags = MF_BIG; n++;
    StartItems[n].Text = NULL;
    p = PopupMenu(TaskbarWin, StartItems, 2, 0, 22);
    if (!p) return;
    p->R.y = ScreenH - TASKH - p->R.h + 3;
    WinLayout(p);
    InvalidateWin(p);
    InvalidateWin(TaskbarWin);
}

static BOOL AnyWindows(void)
{
    int i;
    for (i = 0; i < NWins; i++) if (!(Wins[i]->Flags & (WS_DESKTOP | WS_TOPMOST | WS_POPUP | WS_NOTASK))) return TRUE;
    return FALSE;
}

BOOL AppLeave(void)
{
    int i;
    for (i = NWins - 1; i >= 0; i--) {
        WIN *w = Wins[i];
        if (w->Flags & (WS_DESKTOP | WS_TOPMOST | WS_POPUP)) continue;
        WinClose(w);
        Flush();
    }
    if (AnyWindows()) return FALSE;
    Leaving = TRUE;
    return TRUE;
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
static void TaskCommand(WIN *w, int Id)
{
    (void)w;
    if (Id == XS_CLOSE) AppLeave();
    else if (Id == XS_HELP) AppHelp(NULL);
    else if (Id == XS_ABOUT) AppAbout(NULL);
    else if (App.Command) App.Command(Id);
}
static void TaskTimer(WIN *w)
{
    if (TaskClockTick()) Invalidate(MkRect(w->R.x + w->R.w - 70, w->R.y, 70, w->R.h));
    TaskbarAutoHide();
}
static void XTaskbarChanged(void) { if (TaskbarWin) InvalidateWin(TaskbarWin); }

/* ------------------------------------------------------------------ about, help */
static unsigned long FreeMem(void)
{
    struct _heapinfo h;
    unsigned dos = 0;
    unsigned long fr = 0;
    _dos_allocmem(0xFFFF, &dos);
    h._pentry = NULL;
    while (_fheapwalk(&h) == _HEAPOK) if (h._useflag == _FREEENTRY) fr += h._size;
    return (unsigned long)dos * 16 + fr;
}

void AppAbout(WIN *Owner)
{
    char text[400];
    sprintf(text, "%s\nVersion 4.0, for Apex97\n\nThis product is licensed to:\n    %s\n\n"
                  "Copyright (C) 1997 Apex Studios.\nFree software under the GNU GPL.\nFree memory: %lu KB",
            App.Name, UserName[0] ? UserName : "(no name)", FreeMem() / 1024);
    MessageBox(Owner, App.Name, text, App.Icon, MB_OK);
}

void AppHelp(WIN *Owner)
{
    char t[60];
    sprintf(t, "%s Help", App.Name);
    MessageBox(Owner, t, App.Help ? App.Help : App.Name, ICO_HELP, MB_OK);
}

/* ------------------------------------------------------------------ odds and ends */
static unsigned long Seed = 1;
void RandSeed(void) { Seed = (unsigned long)time(NULL) ^ Ticks() * 2654435761UL; }
int Rand(int n) { Seed = Seed * 1103515245UL + 12345UL; return n > 0 ? (int)((Seed >> 16) % (unsigned long)n) : 0; }

void AppDataPath(char *Out, const char *Name)
{
    /* the user's own: <folder>\<user>.<extension> (each person who logs on has theirs) */
    const char *dot = strrchr(Name, '.');
    char u[9];
    int i;
    for (i = 0; i < 8 && UserName[i]; i++) u[i] = UserName[i];
    u[i] = 0;
    if (!u[0]) strcpy(u, "DEFAULT");
    sprintf(Out, "%s\\%s%s", AppDir, u, dot ? dot : ".DAT");
}

/* a picture file of the program's own: "PIC1", width, height (words), then the rows, one byte a pixel,
   packed in runs (a byte n < 128: n+1 pixels as they are; n >= 128: the next byte n-125 times) */
BOOL AppLoadPic(const char *File, PIC *p)
{
    char path[100], hdr[4];
    FILE *f;
    WORD w, h;
    long n, i = 0;
    p->Bits = NULL; p->W = p->H = 0;
    sprintf(path, "%s\\%s", AppDir, File);
    if ((f = fopen(path, "rb")) == NULL) return FALSE;
    if (fread(hdr, 1, 4, f) != 4 || memcmp(hdr, "PIC1", 4) || fread(&w, 2, 1, f) != 1 || fread(&h, 2, 1, f) != 1) { fclose(f); return FALSE; }
    n = (long)w * h;
    if (n > 65000L || (p->Bits = (BYTE FAR *)_fmalloc((unsigned)n)) == NULL) { fclose(f); return FALSE; }
    while (i < n) {
        int c = fgetc(f), k;
        if (c == EOF) break;
        if (c < 128) { for (k = 0; k <= c && i < n; k++) { int v = fgetc(f); p->Bits[i++] = (BYTE)v; } }
        else { int v = fgetc(f); for (k = 0; k < c - 125 && i < n; k++) p->Bits[i++] = (BYTE)v; }
    }
    fclose(f);
    p->W = w; p->H = h;
    return TRUE;
}
void AppFreePic(PIC *p) { if (p->Bits) _ffree(p->Bits); p->Bits = NULL; }

/* ------------------------------------------------------------------ canvases */
BOOL CanvasMake(CANVAS *c, int W, int H)
{
    c->W = W; c->H = H;
    c->Px = (long)W * H < 65000L ? (BYTE FAR *)_fmalloc((unsigned)W * H) : NULL;
    return c->Px != NULL;
}
void CanvasFree(CANVAS *c) { if (c->Px) _ffree(c->Px); c->Px = NULL; }
void CanvasFill(CANVAS *c, int x, int y, int w, int h, BYTE Col)
{
    int j;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > c->W) w = c->W - x;
    if (y + h > c->H) h = c->H - y;
    if (w <= 0 || h <= 0) return;
    for (j = 0; j < h; j++) _fmemset(c->Px + (unsigned)(y + j) * c->W + x, Col, w);
}
void CanvasPic(CANVAS *c, const PIC *p, int x, int y)
{
    int i, j;
    if (!p->Bits) return;
    for (j = 0; j < p->H; j++) {
        int yy = y + j;
        const BYTE FAR *s = p->Bits + (unsigned)j * p->W;
        BYTE FAR *d;
        if (yy < 0 || yy >= c->H) continue;
        d = c->Px + (unsigned)yy * c->W;
        for (i = 0; i < p->W; i++) {
            int xx = x + i;
            if (xx >= 0 && xx < c->W && s[i] != C_CLEAR) d[xx] = s[i];
        }
    }
}
static void CPut(CANVAS *c, int x, int y, BYTE Col) { if (x >= 0 && y >= 0 && x < c->W && y < c->H) c->Px[(unsigned)y * c->W + x] = Col; }
void CanvasLine(CANVAS *c, int x0, int y0, int x1, int y1, BYTE Col)
{
    int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (;;) {
        int e2;
        CPut(c, x0, y0, Col);
        if (x0 == x1 && y0 == y1) break;
        e2 = 2 * e;
        if (e2 >= dy) { e += dy; x0 += sx; }
        if (e2 <= dx) { e += dx; y0 += sy; }
    }
}
void CanvasDisc(CANVAS *c, int cx, int cy, int r, BYTE Col)
{
    int y;
    for (y = -r; y <= r; y++) {
        int x = 0;
        while ((x + 1) * (x + 1) + y * y <= r * r + r) x++;
        CanvasFill(c, cx - x, cy + y, 2 * x + 1, 1, Col);
    }
}
void CanvasText(CANVAS *c, const FONT *f, int x, int y, const char *s, BYTE Col)
{
    for (; *s; s++) {
        BYTE ch = (BYTE)*s;
        int w = f->Width[ch], bpr = (w + 7) / 8, i, j;
        const BYTE FAR *g = f->Bits + f->Offset[ch];
        for (j = 0; j < f->Height; j++, g += bpr)
            for (i = 0; i < w; i++) if (g[i >> 3] & (0x80 >> (i & 7))) CPut(c, x + i, y + j, Col);
        x += w;
    }
}
void CanvasShow(CANVAS *c, WIN *w, int x, int y)
{
    int j;
    for (j = 0; j < c->H; j++) BlitRow(w->Client.x + x, w->Client.y + y + j, c->W, c->Px + (unsigned)j * c->W, FALSE);
}

/* ------------------------------------------------------------------ starting, leaving */
static void ShellKey(int k)
{
    if (k == K_CTRLESC && (KeyShift() & SHIFT_CTRL)) { ShowStart(); if (OpenMenu) OpenMenu->Hot = 0; }
}

/* the icons a program shows (Apex97's others stay in the file: the memory is for the program) */
static BOOL WantIcon(int Kind, int Id)
{
    if (Kind == 1) return TRUE;                     /* the fonts */
    if (Kind == 4) return Id == 0;                  /* the Start button's logo */
    if (Kind == 5) return FALSE;
    return Id == ICO_INFO || Id == ICO_WARN || Id == ICO_ERROR || Id == ICO_QUESTION || Id == ICO_HELP || Id == ICO_SHUTDOWN ||
           Id == ICO_FOLDER || Id == ICO_FOLDEROPEN || Id == ICO_DOC || Id == ICO_TEXT || Id == ICO_APP || Id == ICO_IMAGE ||
           Id == ICO_CALENDAR || Id == ICO_ABK || Id == ICO_FLOPPY || Id == ICO_HARDDISK || Id == ICO_FIND || Id == ICO_CLOCK ||
           Id == ICO_COMPUTER || Id == ICO_DOCUMENTS || Id == ICO_BIN || Id == ICO_BINFULL || Id == ICO_DOS || Id == ICO_EXPLORER ||
           Id == ICO_SOUND || (Id >= ICO_SHELVES && Id < ICO_COUNT);
}

static void GoBack(void)
{
    char exe[100], user[32];
    if (FromApex97) { DeskHandOver(); WallFree(); }
    SoundDone();
    CrashDone();
    if (FromApex97) {
        sprintf(exe, "%s\\APEX97.EXE", HomeDir);
        sprintf(user, "/USER:%s", UserName[0] ? UserName : "-");
        execl(exe, exe, "/BACK", user, NULL);
    }
    GfxText();
    if (FromApex97) printf("%s couldn't start Apex97 again (%s\\APEX97.EXE).\n", App.Name, HomeDir);
    exit(0);
}

int main(int argc, char **argv)
{
    int i;
    char *s, path[100];
    const char *arg = "";
    strncpy(AppDir, argv[0], sizeof(AppDir) - 1);
    s = strrchr(AppDir, '\\');
    if (s) *s = 0; else getcwd(AppDir, sizeof(AppDir));
    strcpy(HomeDir, "C:\\APEX97");
    for (i = 1; i < argc; i++) {
        if (!stricmp(argv[i], "/APEX97") && i + 2 < argc) {
            FromApex97 = TRUE;
            strncpy(HomeDir, argv[i + 1], sizeof(HomeDir) - 1);
            if (strcmp(argv[i + 2], "-")) strncpy(UserName, argv[i + 2], sizeof(UserName) - 1);
            i += 2;
        } else if (stricmp(argv[i], "/RUN")) arg = argv[i];
    }
    SettingsLoad();
    if (!UserName[0]) strcpy(UserName, Set.LastUser);
    if (!GfxInit(Set.Width, Set.Height) && !GfxInit(640, 480)) {
        printf("%s needs Apex97's display settings: %s\n", App.Name, GfxWhy);
        return 1;
    }
    sprintf(path, "%s\\APEX97.RES", HomeDir);
    ResWant48 = DeskWants48;
    ResWant = WantIcon;
    if (!ResLoad(path)) { GfxText(); printf("%s can't read %s (Apex97 needs to be installed).\n", App.Name, path); return 1; }
    if (App.Res) { sprintf(path, "%s\\%s", AppDir, App.Res); ResLoad(path); }
    ApplyScheme();
    DeskShowIcons = FromApex97;
    DeskSpriteWanted = FALSE;
    DeskLoadLooks();
    SoundInit();
    MouseInit();
    RandSeed();
    WorkArea = MkRect(0, 0, ScreenW, ScreenH - TASKH);
    DesktopWin = WinCreate("Desktop", -1, 0, 0, ScreenW, ScreenH, WS_DESKTOP | WS_NOTASK);
    DesktopWin->Paint = DeskPaint;
    WinShow(DesktopWin);
    TaskbarWin = WinCreate("Taskbar", -1, 0, ScreenH - TASKH, ScreenW, TASKH, WS_TOPMOST | WS_NOTASK);
    TaskbarWin->Paint = TaskPaint; TaskbarWin->Mouse = TaskMouse; TaskbarWin->Timer = TaskTimer; TaskbarWin->Command = TaskCommand;
    WinShow(TaskbarWin);
    TaskbarPlace();
    TaskTimer(TaskbarWin);
    TaskbarChanged = XTaskbarChanged;
    ShellHook = ShellKey;
    if (GfxKept) InvalidateWin(TaskbarWin);
    else Invalidate(MkRect(0, 0, ScreenW, ScreenH));
    Flush();
    CursorShow();
    CrashInit();
    atexit(CrashDone);
    App.Open(arg);
    {
        BOOL had = FALSE;
        while (!Leaving) {
            RunStep();
            if (AnyWindows()) had = TRUE;
            else if (had && !OpenMenu) Leaving = TRUE;
        }
    }
    GoBack();
    return 0;
}
