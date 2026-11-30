/*
 * psetup.c - Apex Plus! 97 Setup: puts the desktop themes (their wallpaper, pointers, icons, screen
 * savers and sounds) into Apex97, from the Apex Plus! 97 floppy disks. A wizard, as the add-on packs of
 * 1997-98 had: a picture down the left, Back and Next, over a starry backdrop.
 *
 *   Welcome - License - Product Key - which themes - ready - copying (the disks asked for) - finished
 *
 * It's an Apex97 program, run from Apex97 (Disk 1's APEX97.APP says so). Apex97 hands the computer
 * over to it with the desktop left on the screen; Setup keeps the taskbar and puts its starry backdrop
 * over the desktop's icons, the wizard on that. At the end it hands back to Apex97 the same way (with
 * Desktop Themes open, if you like).
 *
 * SETUP.INF on Disk 1: "disk,NAME,size,folder,theme" for each file: folder THEMES or MEDIA (in Apex97's
 * folder), theme the number of the theme it belongs to (-1: always).
 * Apex Plus! 97 is free software under the GNU GPL, version 2 or later.
 */
#include "a97.h"
#include "wm.h"
#include <direct.h>
#include <process.h>
#include <io.h>
#include <dos.h>
#include <ctype.h>

char FAR *Clipboard;
unsigned ClipLen;
BOOL ShellResize(void) { return TRUE; }

#define NTHEME 11
static const char *ThemeNames[NTHEME] = { "Cyberspace", "Deep Space", "Ocean Floor", "Rainforest", "Haunted Manor", "Memphis Party",
                                          "Circuit Board", "Arcade", "Dinosaurs", "Desert Highway", "Mainframe" };
static const char *ThemeBlurbs[NTHEME] = {
    "Neon grids to the horizon, a sunset in stripes, synthesizers.",
    "Stars, a ringed planet, a rocket for your documents; a starfield to fly through.",
    "Sunlight through the water, coral, a treasure chest; fish swim by while you're away.",
    "Leaves on leaves, a parrot on a branch; birdsong and a marimba.",
    "A full moon over the manor. Bats, a cauldron, an organ in a minor key.",
    "Squiggles, triangles and confetti, the way design looked this decade.",
    "The inside of your computer: chips, traces, gold pins, and pipes.",
    "Pixel invaders, a blocky pointer and sounds in square waves.",
    "A volcano, ferns and a long-neck; pterosaurs fly across the screen.",
    "A road to the sunset between the mesas. Guitar twang.",
    "Green on black, code raining down, the modem singing." };

static char Source[80], Dest[80], User[24], Key[16], ProductId[32];
static BOOL FromApex97, OpenAfter = TRUE, Accepted;
static BOOL Want[NTHEME] = { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 };

typedef struct { int Disk, Theme; char Name[13], Folder[9]; DWORD Size; } SFILE;
static SFILE Files[200];
static int NFiles;

static DWORD Needed(void)
{
    DWORD t = 0;
    int i;
    for (i = 0; i < NFiles; i++) if (Files[i].Theme < 0 || Want[Files[i].Theme]) t += Files[i].Size;
    return t;
}

/* ------------------------------------------------------------------ the wizard */
enum { P_WELCOME, P_LICENSE, P_KEY, P_THEMES, P_READY, P_COPY, P_DONE };
enum { ID_BACK = 101, ID_NEXT, ID_ACCEPT = 110, ID_KEY, ID_OPEN, ID_ALL, ID_NONE, ID_T0 = 120 };
static WIN *Wiz;
static int Page = -1, Pct, LastTheme;
static BOOL Done, Cancelled;
static char Now[64], Heading[64];
static const char *Body;
#define LX 166          /* the page's left edge (the picture is to its left) */

static const char License[] =
    "Apex Plus! 97 is free software; you can redistribute it and/or modify it under the terms of the "
    "GNU General Public License as published by the Free Software Foundation; either version 2 of the "
    "License, or (at your option) any later version.\n\n"
    "Apex Plus! 97 is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even "
    "the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public "
    "License (COPYING, on Disk 1) for more details.";

static void ClearCtrls(WIN *w)
{
    int i;
    for (i = 0; i < w->NCtrl; i++) {
        if (w->Ctrl[i].Type == CT_EDIT && w->Ctrl[i].Buf) { free(w->Ctrl[i].Buf); w->Ctrl[i].Buf = NULL; }
        if (w->Ctrl[i].Long && w->Ctrl[i].Long != License) free(w->Ctrl[i].Long);
        w->Ctrl[i].Long = NULL;
    }
    w->NCtrl = 0; w->Focus = -1;
}

/* the picture down the left: a deep gradient, the themes icon large, the name */
static void WizPaint(WIN *w)
{
    RECT c = w->Client, left = MkRect(c.x, c.y, 150, c.h - 46);
    int i, j, y, k;
    if (RectOverlap(&left, &Clip)) {    /* (only when it shows: VGA is slow) */
        static const BYTE band[6] = { CUBE(2, 0, 3), CUBE(1, 0, 3), CUBE(1, 0, 2), CUBE(0, 0, 2), CUBE(0, 1, 2), CUBE(0, 1, 3) };
        PIC *p = &Icon32[ICO_THEMES];
        static BYTE row[96];
        for (k = 0; k < 6; k++) { int y0 = left.h * k / 6, y1 = left.h * (k + 1) / 6; FillRect(c.x, c.y + y0, 150, y1 - y0, band[k]); }
        if (p->Bits) for (j = 0; j < 32; j++) {      /* the icon, three times its size */
            for (i = 0; i < 32; i++) row[i * 3] = row[i * 3 + 1] = row[i * 3 + 2] = p->Bits[j * 32 + i];
            for (y = 0; y < 3; y++) BlitRow(c.x + 27, c.y + 30 + j * 3 + y, 96, (BYTE FAR *)row, TRUE);
        }
        DrawTextScaled(&FontBold, c.x + 20, c.y + 140, "Apex", C_WHITE, 2);
        DrawTextScaled(&FontBold, c.x + 20, c.y + 170, "Plus! 97", C_YELLOW, 2);
    }
    FillRect(c.x + 150, c.y, c.w - 150, c.h, Sc.Face);
    FillRect(c.x, c.y + c.h - 46, 150, 46, Sc.Face);
    HLine(c.x + 8, c.y + c.h - 40, c.w - 16, Sc.Shadow);
    HLine(c.x + 8, c.y + c.h - 39, c.w - 16, Sc.Light);
    if (Heading[0]) DrawText(&FontBold, c.x + LX, c.y + 14, Heading, Sc.Text);
    if (Body) DrawTextWrap(&FontUi, MkRect(c.x + LX, c.y + 40, c.w - LX - 14, 120), Body, Sc.Text, TRUE);
    if (Page == P_THEMES) {
        char s[60];
        sprintf(s, "Space needed: %lu K", Needed() / 1024 + 16);
        DrawText(&FontBold, c.x + LX, c.y + 212, ThemeNames[LastTheme], Sc.Text);
        DrawTextWrap(&FontUi, MkRect(c.x + LX, c.y + 228, c.w - LX - 14, 30), ThemeBlurbs[LastTheme], Sc.Text, TRUE);
        DrawText(&FontUi, c.x + LX, c.y + 262, s, Sc.Text);
    }
    if (Page == P_COPY) {
        RECT bar = MkRect(c.x + LX, c.y + 150, c.w - LX - 14, 22);
        char s[8];
        int fill = (bar.w - 4) * Pct / 100;
        DrawTextFit(&FontUi, c.x + LX, c.y + 128, Now, Sc.Text, bar.w);
        Bevel(bar.x, bar.y, bar.w, bar.h, TRUE);
        FillRect(bar.x + 2, bar.y + 2, fill, bar.h - 4, C_NAVY);
        FillRect(bar.x + 2 + fill, bar.y + 2, bar.w - 4 - fill, bar.h - 4, C_WHITE);
        sprintf(s, "%d%%", Pct);
        DrawText(&FontBold, bar.x + (bar.w - TextWidth(&FontBold, s)) / 2, bar.y + 4, s, Pct > 50 ? C_WHITE : C_NAVY);
    }
}

static BOOL KeyOK(const char *k)
{
    int i, sum = 0;
    if (strlen(k) != 11 || k[3] != '-') return FALSE;
    for (i = 0; i < 11; i++) if (i != 3 && !isdigit((BYTE)k[i])) return FALSE;
    for (i = 4; i < 11; i++) sum += k[i] - '0';
    return sum % 7 == 0 && sum > 0;
}

static void Buttons(WIN *w, BOOL back, BOOL next, const char *NextText)
{
    CTRL *c;
    int y = w->Client.h - 32;
    c = AddCtrl(w, CT_BUTTON, ID_BACK, w->Client.w - 274, y, 84, 24, "< &Back"); if (!back) c->Flags |= CF_GREY;
    c = AddCtrl(w, CT_BUTTON, ID_NEXT, w->Client.w - 190, y, 84, 24, NextText); c->Flags |= CF_DEFAULT; if (!next) c->Flags |= CF_GREY;
    c = AddCtrl(w, CT_BUTTON, ID_CANCEL, w->Client.w - 96, y, 84, 24, "Cancel"); if (Page == P_DONE || Page == P_COPY) c->Flags |= CF_GREY;
    if (next && w->Focus < 0 || (w->Focus >= 0 && w->Ctrl[w->Focus].Type == CT_BUTTON)) w->Focus = next ? w->NCtrl - 2 : -1;     /* Enter: Next */
}

static void ShowPage(int p)
{
    WIN *w = Wiz;
    int i;
    static char ready[400];
    Page = p;
    ClearCtrls(w);
    Body = NULL; Heading[0] = 0;
    switch (p) {
    case P_WELCOME:
        strcpy(Heading, "Welcome to Apex Plus! 97 Setup");
        Body = "This program puts Apex Plus! 97 into Apex97: eleven desktop themes, each with its own wallpaper, "
               "colours, mouse pointers, icons, screen saver and sounds; and Desktop Themes, to choose between them.\n\n"
               "Setup will ask for Disk 2 when it needs it.\n\nClick Next to go on.";
        Buttons(w, FALSE, TRUE, "&Next >");
        break;
    case P_LICENSE:
        strcpy(Heading, "License Agreement");
        Body = "Please read the following. To install Apex Plus! 97, you must accept it.";
        { CTRL *c = AddCtrl(w, CT_LABEL, 0, LX, 74, w->Client.w - LX - 14, 160, ""); c->Long = (char *)License; c->Flags |= CF_SUNKEN; }
        AddCtrl(w, CT_CHECK, ID_ACCEPT, LX, 244, 280, 18, "I &accept the agreement")->Value = Accepted;
        Buttons(w, TRUE, Accepted, "&Next >");
        break;
    case P_KEY:
        strcpy(Heading, "Product Key");
        Body = "Type the 10-figure Product Key from the label on Disk 1 (README.TXT on that disk has it too).";
        AddCtrl(w, CT_LABEL, 0, LX, 104, 90, 16, "Product &Key:");
        AddCtrl(w, CT_EDIT, ID_KEY, LX + 90, 100, 120, 22, Key);
        w->Focus = 1;
        Buttons(w, TRUE, TRUE, "&Next >");
        break;
    case P_THEMES:
        strcpy(Heading, "Desktop Themes");
        Body = "Tick the themes you want. (The screen savers and Desktop Themes come with any of them.)";
        for (i = 0; i < NTHEME; i++) AddCtrl(w, CT_CHECK, ID_T0 + i, LX + (i / 6) * 160, 76 + (i % 6) * 22, 156, 18, ThemeNames[i])->Value = Want[i];
        AddCtrl(w, CT_BUTTON, ID_ALL, LX + 160, 76 + 5 * 22, 70, 22, "&All");
        AddCtrl(w, CT_BUTTON, ID_NONE, LX + 236, 76 + 5 * 22, 70, 22, "N&one");
        Buttons(w, TRUE, TRUE, "&Next >");
        break;
    case P_READY: {
        int n = 0;
        for (i = 0; i < NTHEME; i++) n += Want[i];
        strcpy(Heading, "Ready to Install");
        sprintf(ready, "Setup is ready to put %d desktop theme%s into Apex97, in:\n\n      %s\\THEMES\n      %s\\MEDIA (the sounds)\n\n"
                       "Your Product ID is %s.\n\nClick Install to begin, or Back to change anything.", n, n == 1 ? "" : "s", Dest, Dest, ProductId);
        Body = ready;
        Buttons(w, TRUE, n > 0, "&Install");
        break; }
    case P_COPY:
        strcpy(Heading, "Installing Apex Plus! 97");
        Body = "Please wait while Setup copies the files.";
        Buttons(w, FALSE, FALSE, "&Next >");
        break;
    case P_DONE:
        strcpy(Heading, "Apex Plus! 97 is installed");
        Body = "Setup has finished.\n\nTo choose a theme later: Start, Settings, Desktop Themes (or Desktop Themes in Control Panel).\n\nClick Finish to go back to Apex97.";
        AddCtrl(w, CT_CHECK, ID_OPEN, LX, 210, 280, 18, "&Open Desktop Themes now")->Value = OpenAfter;
        Buttons(w, FALSE, TRUE, "&Finish");
        break;
    }
    InvalidateWin(w);
}

static BOOL ConfirmExit(void)
{
    return MessageBox(Wiz, "Apex Plus! 97 Setup", "Apex Plus! 97 isn't installed yet. If you exit Setup now, you'll need\nto run it again to get the desktop themes.\n\nDo you want to exit Setup?", ICO_QUESTION, MB_YESNO) == ID_YES;
}

static void WizCommand(WIN *w, int Id)
{
    CTRL *c;
    int i;
    if ((c = FindCtrl(w, ID_KEY)) != NULL) strncpy(Key, c->Buf, 15);
    for (i = 0; i < NTHEME; i++) if ((c = FindCtrl(w, ID_T0 + i)) != NULL) Want[i] = c->Value != 0;
    if ((c = FindCtrl(w, ID_OPEN)) != NULL) OpenAfter = c->Value != 0;
    if (Id == ID_ACCEPT) {
        Accepted = FindCtrl(w, ID_ACCEPT)->Value != 0;
        c = FindCtrl(w, ID_NEXT); c->Flags = Accepted ? CF_DEFAULT : CF_DEFAULT | CF_GREY; CtrlInvalidate(w, c);
        return;
    }
    if (Id == ID_ALL || Id == ID_NONE) { for (i = 0; i < NTHEME; i++) { Want[i] = Id == ID_ALL; FindCtrl(w, ID_T0 + i)->Value = Want[i]; } InvalidateWin(w); return; }
    if (Id >= ID_T0 && Id < ID_T0 + NTHEME) { LastTheme = Id - ID_T0; InvalidateClient(w, LX, 208, w->Client.w - LX, 72); return; }
    if (Id == ID_BACK && Page > 0) { ShowPage(Page - 1); return; }
    if (Id == ID_CANCEL) { if (Page != P_COPY && Page != P_DONE && ConfirmExit()) { Cancelled = TRUE; Done = TRUE; } return; }
    if (Id == ID_NEXT || Id == ID_OK) {
        if (FindCtrl(w, ID_NEXT)->Flags & CF_GREY) return;
        switch (Page) {
        case P_KEY:
            if (strlen(Key) == 10 && isdigit((BYTE)Key[3])) { memmove(Key + 4, Key + 3, 8); Key[3] = '-'; }
            if (!KeyOK(Key)) { MessageBox(w, "Product Key", "The Product Key isn't valid. Check that you typed it right:\nthree figures, a dash, then seven figures.", ICO_WARN, MB_OK); return; }
            sprintf(ProductId, "53298-%s-%05u", Key, (unsigned)(Ticks() % 100000UL));
            break;
        case P_DONE: Done = TRUE; return;
        }
        ShowPage(Page + 1);
    }
}
static BOOL WizClose(WIN *w) { (void)w; WizCommand(Wiz, ID_CANCEL); return FALSE; }

/* ------------------------------------------------------------------ copying */
static void Pump(void) { int i; for (i = 0; i < 3; i++) RunStep(); }
static void SetProgress(int p, const char *Text)
{
    if (Text && strcmp(Now, Text)) { strncpy(Now, Text, 63); InvalidateClient(Wiz, LX, 124, Wiz->Client.w - LX, 24); }
    if (p != Pct) { Pct = p; InvalidateClient(Wiz, LX, 150, Wiz->Client.w - LX, 22); }
    Pump();
}

static BOOL HaveDisk(int Disk) { char p[96]; sprintf(p, "%s\\DISK%d.TAG", Source, Disk); return access(p, 0) == 0; }
static BOOL InsertDisk(int Disk)
{
    while (!HaveDisk(Disk)) {
        char m[120];
        sprintf(m, "Please insert the disk labeled\n\n      Apex Plus! 97 Disk %d\n\ninto drive %c:, then click OK.", Disk, Source[0]);
        SoundPlay(SND_EXCLAMATION);
        if (MessageBox(Wiz, "Insert Disk", m, ICO_INFO, MB_OKCANCEL) != ID_OK && ConfirmExit()) return FALSE;
    }
    return TRUE;
}

static BOOL CopyOne(const SFILE *s, DWORD *Done_, DWORD Total)
{
    char from[96], to[96];
    FILE *a, *b;
    static BYTE buf[8192];
    size_t n;
    sprintf(from, "%s\\%s", Source, s->Name);
    sprintf(to, "%s\\%s\\%s", Dest, s->Folder, s->Name);
    for (;;) {
        a = fopen(from, "rb");
        b = a ? fopen(to, "wb") : NULL;
        if (a && b) break;
        if (a) fclose(a);
        {
            char m[160];
            sprintf(m, "Setup can't copy %s.\n\n%s", s->Name, a ? "The hard disk may be full." : "The floppy disk may be damaged.");
            if (MessageBox(Wiz, "Apex Plus! 97 Setup", m, ICO_ERROR, MB_OKCANCEL) != ID_OK) return FALSE;
        }
    }
    while ((n = fread(buf, 1, sizeof(buf), a)) > 0) {
        if (fwrite(buf, 1, n, b) != n) { fclose(a); fclose(b); MessageBox(Wiz, "Apex Plus! 97 Setup", "The disk is full.", ICO_ERROR, MB_OK); return FALSE; }
        *Done_ += n;
        SetProgress((int)(*Done_ * 96 / (Total ? Total : 1)), NULL);
    }
    fclose(a); fclose(b);
    return TRUE;
}

static BOOL Install(void)
{
    DWORD done = 0, total = Needed();
    int i, disk = 0;
    char p[96];
    FILE *f;
    struct diskfree_t df;
    if (!_dos_getdiskfree(toupper((BYTE)Dest[0]) - 'A' + 1, &df) && (DWORD)df.avail_clusters * df.sectors_per_cluster * df.bytes_per_sector < total + 32768UL) {
        MessageBox(Wiz, "Apex Plus! 97 Setup", "There isn't enough space on the hard disk for these themes.\nChoose fewer of them, or make some room.", ICO_ERROR, MB_OK);
        return FALSE;
    }
    sprintf(p, "%s\\THEMES", Dest); mkdir(p);
    sprintf(p, "%s\\MEDIA", Dest); mkdir(p);
    for (i = 0; i < NFiles; i++) {
        SFILE *s = &Files[i];
        char t[64];
        if (s->Theme >= 0 && !Want[s->Theme]) continue;
        if (s->Disk != disk) {
            disk = s->Disk;
            if (!HaveDisk(disk)) { SetProgress(Pct, "Waiting for a disk..."); if (!InsertDisk(disk)) return FALSE; }
        }
        if (s->Theme >= 0) sprintf(t, "%s: %s", ThemeNames[s->Theme], s->Name); else sprintf(t, "Copying %s...", s->Name);
        SetProgress(Pct, t);
        if (!CopyOne(s, &done, total)) return FALSE;
    }
    SetProgress(98, "Finishing...");
    sprintf(p, "%s\\THEMES\\PLUS.INI", Dest);
    if ((f = fopen(p, "w")) != NULL) {
        fprintf(f, "; Apex Plus! 97\n[Plus]\nProductID=%s\nThemes=", ProductId);
        for (i = 0; i < NTHEME; i++) if (Want[i]) fprintf(f, "%s%s", i ? "," : "", ThemeNames[i]);
        fprintf(f, "\nVersion=1.0\n");
        fclose(f);
    }
    sprintf(p, "%s\\UNINST", Dest); mkdir(p);          /* (what Add/Remove Programs takes away again) */
    sprintf(p, "%s\\UNINST\\PLUS.UNI", Dest);
    if ((f = fopen(p, "w")) != NULL) {
        fprintf(f, "; Apex Plus! 97 (Add/Remove Programs)\nName=Apex Plus! 97\nIcon=%d\n", ICO_THEMES);
        for (i = 0; i < NFiles; i++) if (Files[i].Theme < 0 || Want[Files[i].Theme]) fprintf(f, "File=%s\\%s\\%s\n", Dest, Files[i].Folder, Files[i].Name);
        fprintf(f, "File=%s\\THEMES\\PLUS.INI\n", Dest);
        fclose(f);
    }
    SetProgress(100, "Done.");
    return TRUE;
}

static BOOL ReadInf(void)
{
    char p[96], line[80];
    FILE *f;
    sprintf(p, "%s\\SETUP.INF", Source);
    if (!(f = fopen(p, "r"))) return FALSE;
    while (fgets(line, sizeof(line), f) && NFiles < 200) {
        SFILE *s = &Files[NFiles];
        if (line[0] == ';' || line[0] == '[') continue;
        if (sscanf(line, "%d,%12[^,],%lu,%8[^,],%d", &s->Disk, s->Name, &s->Size, s->Folder, &s->Theme) == 5) NFiles++;
    }
    fclose(f);
    return NFiles > 0;
}

static void Leave(BOOL Installed)
{
    char exe[100], user[32];
    ClearCtrls(Wiz);                    /* (the license text isn't the window's to free) */
    DeskHandOver();                     /* the desktop left on the screen for Apex97 */
    SoundDone();
    CrashDone();
    sprintf(exe, "%s\\APEX97.EXE", Dest);
    sprintf(user, "/USER:%s", User[0] ? User : "-");
    if (Installed && OpenAfter) execl(exe, exe, "/BACK", user, "/THEMES", NULL);
    execl(exe, exe, "/BACK", user, NULL);
    GfxText();
    printf("Apex Plus! 97 Setup couldn't start Apex97 again (%s).\n", exe);
    exit(0);
}

int main(int argc, char **argv)
{
    char *s, path[100];
    int i;
    strncpy(Source, argv[0], sizeof(Source) - 1);
    s = strrchr(Source, '\\');
    if (s) *s = 0; else getcwd(Source, sizeof(Source));
    strcpy(HomeDir, "C:\\APEX97");
    for (i = 1; i < argc; i++)
        if (!stricmp(argv[i], "/APEX97") && i + 2 < argc) {
            FromApex97 = TRUE;
            strncpy(HomeDir, argv[i + 1], sizeof(HomeDir) - 1);
            if (strcmp(argv[i + 2], "-")) strncpy(User, argv[i + 2], sizeof(User) - 1);
            i += 2;
        }
    strcpy(Dest, HomeDir);
    if (!FromApex97) {
        printf("Apex Plus! 97 Setup runs in Apex97.\n\nStart Apex97, click Start, then Run, and type %s\\SETUP.\n", Source);
        return 1;
    }
    if (!ReadInf()) { GfxText(); printf("Apex Plus! 97 Setup can't find SETUP.INF. Run SETUP from Apex Plus! 97 Disk 1.\n"); return 1; }
    SettingsLoad();
    sprintf(path, "%s\\APEX97.RES", HomeDir);
    if (!GfxInit(Set.Width, Set.Height) && !GfxInit(640, 480)) { GfxText(); printf("Apex Plus! 97 Setup can't show Apex97's screen: %s\n", GfxWhy); return 1; }
    ResWant48 = DeskWants48;            /* (the desktop's large icons, if they're on) */
    if (!ResLoad(path)) { GfxText(); printf("Apex Plus! 97 Setup can't read %s.\n", path); return 1; }
    ApplyScheme();
    DeskLoadLooks();
    SoundInit();
    MouseInit();
    DeskTakeOver();                     /* Apex97's desktop, as Apex97 left it on the screen */
    sprintf(path, "%s\\PLUSBG.WAL", Source);
    SetupBackdrop(path, "Apex Plus! 97", "Desktop themes, screen savers, sounds, pointers and icons for Apex97");
    Wiz = WinCreate("Apex Plus! 97 Setup", ICO_THEMES, 0, 0, 2 * FRAME + 500, 2 * FRAME + CAPTION + 330, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG);
    WinCenter(Wiz);
    if (Wiz->R.y < 74 && Wiz->R.h + 74 <= WorkArea.h) { Wiz->R.y = 74; WinLayout(Wiz); }   /* (below the backdrop's title) */
    Wiz->Paint = WizPaint; Wiz->Command = WizCommand; Wiz->Close = WizClose;
    ShowPage(P_WELCOME);
    WinShow(Wiz);
    WinActivate(Wiz);
    Flush();
    CursorShow();
    CrashInit();
    for (;;) {
        while (!Done && Page != P_COPY) RunStep();
        if (Cancelled) Leave(FALSE);
        if (Page == P_COPY) {
            if (Install()) { SoundPlay(SND_START); ShowPage(P_DONE); continue; }
            if (ConfirmExit()) Leave(FALSE);
            ShowPage(P_THEMES);
            continue;
        }
        if (Done) Leave(TRUE);
    }
}
