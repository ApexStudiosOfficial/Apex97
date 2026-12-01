/*
 * xsetup.c - Setup for the Apex programs that come on floppy disks of their own (Apex Office 97
 * Extensions, and the programs after it): an Apex97 program, a wizard over its backdrop on Apex97's
 * desktop - Welcome, License, where it goes, copying (each disk asked for), finished - driven by
 * SETUP.INF on Disk 1:
 *
 *   [Setup]
 *   Name=Apex Office 97 Extensions       what it's called
 *   Icon=74                              its icon (a97.h's ICO_ number)
 *   Blurb=...                            what the Welcome page says it is
 *   Folder=C:\APEXSHLF                   where it goes; *OFFICE: Apex Office 97's folder (it must be there)
 *   Backdrop=EXTBG.WAL                   the picture behind (on Disk 1)
 *   Keep=OFFICE97.EXE                    a file it replaces: kept as .OLD, and put back if it's removed
 *   Marker=EXTEND.INI                    a file it writes, to say it's installed
 *   Menu=Apex Shelves|APEXSHLF.EXE       a Start menu entry (Programs), the program in its folder
 *   Run=APEXSHLF.EXE                     what "Start it now" runs (from its folder)
 *   [files]
 *   disk,NAME,size
 *
 * It writes HomeDir\UNINST\<name>.UNI for Add/Remove Programs, and hands back to Apex97 at the end.
 * These programs are free software under the GNU GPL, version 2 or later.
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

static char Source[80], Dest[80], User[24], Name[48], Blurb[400], Backdrop[13], Keep[13], Marker[13], RunWhat[40];
static char MenuName[4][32], MenuExe[4][40];
static int NMenu, Icon = ICO_APP;
static BOOL InOffice, FromApex97, RunAfter = TRUE, Accepted;
typedef struct { int Disk; char Name[13]; DWORD Size; } SFILE;
static SFILE Files[200];
static int NFiles;
static DWORD Total;

/* ------------------------------------------------------------------ SETUP.INF */
static BOOL ReadInf(void)
{
    char p[96], line[440];
    FILE *f;
    BOOL files = FALSE;
    sprintf(p, "%s\\SETUP.INF", Source);
    if (!(f = fopen(p, "r"))) return FALSE;
    while (fgets(line, sizeof(line), f)) {
        char *v = strchr(line, '=');
        line[strcspn(line, "\r\n")] = 0;
        if (line[0] == ';' || !line[0]) continue;
        if (!stricmp(line, "[files]")) { files = TRUE; continue; }
        if (line[0] == '[') { files = FALSE; continue; }
        if (files) {
            SFILE *s = &Files[NFiles];
            if (NFiles < 200 && sscanf(line, "%d,%12[^,],%lu", &s->Disk, s->Name, &s->Size) == 3) { Total += s->Size; NFiles++; }
            continue;
        }
        if (!v) continue;
        *v++ = 0;
        if (!stricmp(line, "Name")) strncpy(Name, v, 47);
        else if (!stricmp(line, "Icon")) Icon = atoi(v);
        else if (!stricmp(line, "Blurb")) { char *q; strncpy(Blurb, v, 399); while ((q = strstr(Blurb, "\\n")) != NULL) { q[0] = '\n'; memmove(q + 1, q + 2, strlen(q + 2) + 1); } }
        else if (!stricmp(line, "Folder")) { if (!stricmp(v, "*OFFICE")) InOffice = TRUE; else strncpy(Dest, v, 79); }
        else if (!stricmp(line, "Backdrop")) strncpy(Backdrop, v, 12);
        else if (!stricmp(line, "Keep")) strncpy(Keep, v, 12);
        else if (!stricmp(line, "Marker")) strncpy(Marker, v, 12);
        else if (!stricmp(line, "Run")) strncpy(RunWhat, v, 39);
        else if (!stricmp(line, "Menu") && NMenu < 4) {
            char *bar = strchr(v, '|');
            if (bar) { *bar = 0; strncpy(MenuName[NMenu], v, 31); strncpy(MenuExe[NMenu], bar + 1, 39); NMenu++; }
        }
    }
    fclose(f);
    if (Icon < 0 || Icon >= ICO_COUNT) Icon = ICO_APP;
    return NFiles > 0 && Name[0];
}

/* Apex Office 97's folder (HomeDir\APEXOFF.PTH says), if it's installed */
static BOOL OfficeDir(char *Out)
{
    char p[96], e[96];
    FILE *f;
    strcpy(Out, "C:\\APEXOFF");
    sprintf(p, "%s\\APEXOFF.PTH", HomeDir);
    if ((f = fopen(p, "r")) != NULL) { if (fgets(Out, 79, f)) Out[strcspn(Out, "\r\n ")] = 0; fclose(f); }
    sprintf(e, "%s\\OFFICE97.EXE", Out);
    return access(e, 0) == 0;
}

/* ------------------------------------------------------------------ the wizard */
enum { P_WELCOME, P_LICENSE, P_FOLDER, P_READY, P_COPY, P_DONE };
enum { ID_BACK = 101, ID_NEXT, ID_ACCEPT = 110, ID_FOLDER, ID_RUN };
static WIN *Wiz;
static int Page = -1, Pct;
static BOOL Done, Cancelled;
static char Now[64], Heading[64], BodyBuf[500];
#define LX 166

static const char License[] =
    "This program is free software; you can redistribute it and/or modify it under the terms of the "
    "GNU General Public License as published by the Free Software Foundation; either version 2 of the "
    "License, or (at your option) any later version.\n\n"
    "It is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the "
    "implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public "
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

/* the picture down the left: a gradient, the program's icon three times its size, its name */
void XWizPaint(WIN *w)
{
    RECT c = w->Client, left = MkRect(c.x, c.y, 150, c.h - 46);
    int i, j, y, k;
    if (RectOverlap(&left, &Clip)) {
        static const BYTE band[6] = { CUBE(0, 2, 2), CUBE(0, 2, 1), CUBE(0, 1, 1), CUBE(0, 1, 2), CUBE(0, 2, 3), CUBE(0, 3, 3) };
        PIC *p = &Icon32[Icon];
        static BYTE row[96];
        for (k = 0; k < 6; k++) { int y0 = left.h * k / 6, y1 = left.h * (k + 1) / 6; FillRect(c.x, c.y + y0, 150, y1 - y0, band[k]); }
        if (p->Bits) for (j = 0; j < 32; j++) {
            for (i = 0; i < 32; i++) row[i * 3] = row[i * 3 + 1] = row[i * 3 + 2] = p->Bits[j * 32 + i];
            for (y = 0; y < 3; y++) BlitRow(c.x + 27, c.y + 26 + j * 3 + y, 96, (BYTE FAR *)row, TRUE);
        }
        DrawTextWrap(&FontBold, MkRect(c.x + 12, c.y + 136, 130, 100), Name, C_WHITE, TRUE);
    }
    FillRect(c.x + 150, c.y, c.w - 150, c.h, Sc.Face);
    FillRect(c.x, c.y + c.h - 46, 150, 46, Sc.Face);
    HLine(c.x + 8, c.y + c.h - 40, c.w - 16, Sc.Shadow);
    HLine(c.x + 8, c.y + c.h - 39, c.w - 16, Sc.Light);
    if (Heading[0]) DrawText(&FontBold, c.x + LX, c.y + 14, Heading, Sc.Text);
    if (BodyBuf[0]) DrawTextWrap(&FontUi, MkRect(c.x + LX, c.y + 40, c.w - LX - 14, Page == P_LICENSE ? 30 : 170), BodyBuf, Sc.Text, TRUE);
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

static void Buttons(WIN *w, BOOL back, BOOL next, const char *NextText)
{
    CTRL *c;
    int y = w->Client.h - 32;
    c = AddCtrl(w, CT_BUTTON, ID_BACK, w->Client.w - 274, y, 84, 24, "< &Back"); if (!back) c->Flags |= CF_GREY;
    c = AddCtrl(w, CT_BUTTON, ID_NEXT, w->Client.w - 190, y, 84, 24, NextText); c->Flags |= CF_DEFAULT; if (!next) c->Flags |= CF_GREY;
    c = AddCtrl(w, CT_BUTTON, ID_CANCEL, w->Client.w - 96, y, 84, 24, "Cancel"); if (Page == P_DONE || Page == P_COPY) c->Flags |= CF_GREY;
    if (w->Focus < 0 || w->Ctrl[w->Focus].Type == CT_BUTTON) w->Focus = next ? w->NCtrl - 2 : -1;
}

static void ShowPage(int p)
{
    WIN *w = Wiz;
    Page = p;
    ClearCtrls(w);
    BodyBuf[0] = 0; Heading[0] = 0;
    switch (p) {
    case P_WELCOME:
        sprintf(Heading, "Welcome to %s Setup", Name);
        sprintf(BodyBuf, "%s\n\nSetup will ask for each of its disks when it needs it.\n\nClick Next to go on.", Blurb);
        Buttons(w, FALSE, TRUE, "&Next >");
        break;
    case P_LICENSE:
        strcpy(Heading, "License Agreement");
        strcpy(BodyBuf, "Please read the following. To install, you must accept it.");
        { CTRL *c = AddCtrl(w, CT_LABEL, 0, LX, 74, w->Client.w - LX - 14, 160, ""); c->Long = (char *)License; c->Flags |= CF_SUNKEN; }
        AddCtrl(w, CT_CHECK, ID_ACCEPT, LX, 244, 280, 18, "I &accept the agreement")->Value = Accepted;
        Buttons(w, TRUE, Accepted, "&Next >");
        break;
    case P_FOLDER:
        strcpy(Heading, "Choose Destination Folder");
        if (InOffice) sprintf(BodyBuf, "%s goes into Apex Office 97's folder:\n\n      %s\n\n%s", Name, Dest, Keep[0] ? "It brings a new Apex Office 97 program with it; the old one is kept, and comes back if you remove this with Add/Remove Programs." : "");
        else {
            strcpy(BodyBuf, "Setup will put the program in this folder. To put it somewhere else, type another.");
            AddCtrl(w, CT_LABEL, 0, LX, 100, 80, 16, "&Folder:");
            AddCtrl(w, CT_EDIT, ID_FOLDER, LX + 60, 96, w->Client.w - LX - 74, 22, Dest);
            w->Focus = 1;
        }
        Buttons(w, TRUE, TRUE, "&Next >");
        break;
    case P_READY:
        strcpy(Heading, "Ready to Install");
        sprintf(BodyBuf, "Setup is ready to put %s in:\n\n      %s\n\nIt needs about %lu K of disk space.\n\nClick Install to begin, or Back to change anything.", Name, Dest, Total / 1024 + 16);
        Buttons(w, TRUE, TRUE, "&Install");
        break;
    case P_COPY:
        sprintf(Heading, "Installing %s", Name);
        strcpy(BodyBuf, "Please wait while Setup copies the files.");
        Buttons(w, FALSE, FALSE, "&Next >");
        break;
    case P_DONE:
        sprintf(Heading, "%s is installed", Name);
        strcpy(BodyBuf, NMenu ? "Setup has finished. You'll find it on the Start menu, under Programs.\n\nClick Finish to go back to Apex97." :
                                "Setup has finished.\n\nClick Finish to go back to Apex97.");
        if (RunWhat[0]) AddCtrl(w, CT_CHECK, ID_RUN, LX, 210, 280, 18, "&Start it now")->Value = RunAfter;
        Buttons(w, FALSE, TRUE, "&Finish");
        break;
    }
    InvalidateWin(w);
}

static BOOL ConfirmExit(void)
{
    char m[160];
    sprintf(m, "%s isn't installed yet. If you exit Setup now, you'll need\nto run it again to install it.\n\nDo you want to exit Setup?", Name);
    return MessageBox(Wiz, "Setup", m, ICO_QUESTION, MB_YESNO) == ID_YES;
}

void XWizCommand(WIN *w, int Id)
{
    CTRL *c;
    if ((c = FindCtrl(w, ID_FOLDER)) != NULL) { strncpy(Dest, c->Buf, 79); strupr(Dest); }
    if ((c = FindCtrl(w, ID_RUN)) != NULL) RunAfter = c->Value != 0;
    if (Id == ID_ACCEPT) {
        Accepted = FindCtrl(w, ID_ACCEPT)->Value != 0;
        c = FindCtrl(w, ID_NEXT); c->Flags = Accepted ? CF_DEFAULT : CF_DEFAULT | CF_GREY; CtrlInvalidate(w, c);
        return;
    }
    if (Id == ID_BACK && Page > 0) { ShowPage(Page - 1); return; }
    if (Id == ID_CANCEL) { if (Page != P_COPY && Page != P_DONE && ConfirmExit()) { Cancelled = TRUE; Done = TRUE; } return; }
    if (Id == ID_NEXT || Id == ID_OK) {
        if (FindCtrl(w, ID_NEXT)->Flags & CF_GREY) return;
        if (Page == P_FOLDER && (strlen(Dest) < 3 || Dest[1] != ':' || Dest[2] != '\\')) { MessageBox(w, "Setup", "Type a whole path, such as C:\\APEXSHLF.", ICO_WARN, MB_OK); return; }
        if (Page == P_DONE) { Done = TRUE; return; }
        ShowPage(Page + 1);
    }
}
BOOL XWizClose(WIN *w) { (void)w; XWizCommand(Wiz, ID_CANCEL); return FALSE; }

/* ------------------------------------------------------------------ copying */
static void SetProgress(int p, const char *Text)
{
    int i;
    if (Text && strcmp(Now, Text)) { strncpy(Now, Text, 63); InvalidateClient(Wiz, LX, 124, Wiz->Client.w - LX, 24); }
    if (p != Pct) { Pct = p; InvalidateClient(Wiz, LX, 150, Wiz->Client.w - LX, 22); }
    for (i = 0; i < 3; i++) RunStep();
}
static BOOL HaveDisk(int Disk) { char p[96]; sprintf(p, "%s\\DISK%d.TAG", Source, Disk); return access(p, 0) == 0; }
static BOOL InsertDisk(int Disk)
{
    while (!HaveDisk(Disk)) {
        char m[140];
        sprintf(m, "Please insert the disk labeled\n\n      %s Disk %d\n\ninto drive %c:, then click OK.", Name, Disk, Source[0]);
        SoundPlay(SND_EXCLAMATION);
        if (MessageBox(Wiz, "Insert Disk", m, ICO_INFO, MB_OKCANCEL) != ID_OK && ConfirmExit()) return FALSE;
    }
    return TRUE;
}
static BOOL CopyOne(const char *File, DWORD *Done_)
{
    char from[96], to[96];
    FILE *a, *b;
    static BYTE buf[8192];
    size_t n;
    sprintf(from, "%s\\%s", Source, File);
    sprintf(to, "%s\\%s", Dest, File);
    for (;;) {
        a = fopen(from, "rb");
        b = a ? fopen(to, "wb") : NULL;
        if (a && b) break;
        if (a) fclose(a);
        {
            char m[160];
            sprintf(m, "Setup can't copy %s.\n\n%s", File, a ? "The hard disk may be full." : "The floppy disk may be damaged.");
            if (MessageBox(Wiz, "Setup", m, ICO_ERROR, MB_OKCANCEL) != ID_OK) return FALSE;
        }
    }
    while ((n = fread(buf, 1, sizeof(buf), a)) > 0) {
        if (fwrite(buf, 1, n, b) != n) { fclose(a); fclose(b); MessageBox(Wiz, "Setup", "The disk is full.", ICO_ERROR, MB_OK); return FALSE; }
        *Done_ += n;
        SetProgress((int)(*Done_ * 94 / (Total ? Total : 1)), NULL);
    }
    fclose(a); fclose(b);
    return TRUE;
}

static BOOL Install(void)
{
    DWORD done = 0;
    int i, disk = 0;
    char p[96], q[96];
    FILE *f;
    struct diskfree_t df;
    if (!_dos_getdiskfree(toupper((BYTE)Dest[0]) - 'A' + 1, &df) && (DWORD)df.avail_clusters * df.sectors_per_cluster * df.bytes_per_sector < Total + 32768UL) {
        MessageBox(Wiz, "Setup", "There isn't enough space on the hard disk.", ICO_ERROR, MB_OK);
        return FALSE;
    }
    mkdir(Dest);
    if (Keep[0]) {          /* the file it replaces, kept */
        sprintf(p, "%s\\%s", Dest, Keep); strcpy(q, p); strcpy(strrchr(q, '.') ? strrchr(q, '.') : q + strlen(q), ".OLD");
        if (access(q, 0)) rename(p, q);
    }
    for (i = 0; i < NFiles; i++) {
        char t[64];
        if (Files[i].Disk != disk) {
            disk = Files[i].Disk;
            if (!HaveDisk(disk)) { SetProgress(Pct, "Waiting for a disk..."); if (!InsertDisk(disk)) return FALSE; }
        }
        sprintf(t, "Copying %s...", Files[i].Name);
        SetProgress(Pct, t);
        if (!CopyOne(Files[i].Name, &done)) return FALSE;
    }
    SetProgress(96, "Finishing...");
    if (Marker[0]) {
        sprintf(p, "%s\\%s", Dest, Marker);
        if ((f = fopen(p, "w")) != NULL) { fprintf(f, "; %s\n[Installed]\nName=%s\nVersion=1.0\n", Name, Name); fclose(f); }
    }
    if (NMenu) {            /* onto the Programs menu (Apex97's STARTMNU.INI, where Taskbar Properties keeps yours) */
        sprintf(p, "%s\\STARTMNU.INI", HomeDir);
        if ((f = fopen(p, "a")) != NULL) { for (i = 0; i < NMenu; i++) fprintf(f, "%s=%s\\%s|%d\n", MenuName[i], Dest, MenuExe[i], Icon); fclose(f); }
    }
    if (!InOffice) {        /* (its programs are Apex97's: Apex97 hands the screen to them rather than going to DOS) */
        sprintf(p, "%s\\APEX97.APP", Dest);
        if ((f = fopen(p, "w")) != NULL) {
            for (i = 0; i < NMenu; i++) fprintf(f, "%s\n", MenuExe[i]);
            if (RunWhat[0]) fprintf(f, "%s\n", RunWhat);
            fclose(f);
        }
    }
    {   /* what Add/Remove Programs needs to take it away again */
        char base[9];
        int k = 0;
        for (i = 0; Name[i] && k < 8; i++) if (isalnum((BYTE)Name[i])) base[k++] = (char)toupper((BYTE)Name[i]);
        base[k] = 0;
        sprintf(p, "%s\\UNINST", HomeDir); mkdir(p);
        sprintf(p, "%s\\UNINST\\%s.UNI", HomeDir, base);
        if ((f = fopen(p, "w")) != NULL) {
            fprintf(f, "; %s (Add/Remove Programs)\nName=%s\nIcon=%d\n", Name, Name, Icon);
            for (i = 0; i < NFiles; i++) if (!Keep[0] || stricmp(Files[i].Name, Keep)) fprintf(f, "File=%s\\%s\n", Dest, Files[i].Name);
            if (Keep[0]) { sprintf(q, "%s\\%s", Dest, Keep); fprintf(f, "Restore=%s\n", q); }
            if (Marker[0]) fprintf(f, "File=%s\\%s\n", Dest, Marker);
            if (!InOffice) fprintf(f, "File=%s\\APEX97.APP\n", Dest);
            for (i = 0; i < NMenu; i++) fprintf(f, "Menu=%s\n", MenuName[i]);
            if (!InOffice) fprintf(f, "Dir=%s\n", Dest);
            fclose(f);
        }
    }
    SetProgress(100, "Done.");
    return TRUE;
}

/* ------------------------------------------------------------------ back to Apex97 */
static void Leave(BOOL Installed)
{
    char exe[100], user[32], run[96];
    ClearCtrls(Wiz);
    DeskHandOver();
    SoundDone();
    CrashDone();
    sprintf(exe, "%s\\APEX97.EXE", HomeDir);
    sprintf(user, "/USER:%s", User[0] ? User : "-");
    if (Installed && RunAfter && RunWhat[0]) {      /* (Apex97 starts it: /RUN) */
        sprintf(run, "/RUN:%s\\%s", Dest, RunWhat);
        execl(exe, exe, "/BACK", user, run, NULL);
    }
    execl(exe, exe, "/BACK", user, NULL);
    GfxText();
    printf("Setup couldn't start Apex97 again (%s).\n", exe);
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
    if (!FromApex97) {
        printf("This Setup runs in Apex97.\n\nStart Apex97, click Start, then Run, and type %s\\SETUP.\n", Source);
        return 1;
    }
    if (!ReadInf()) { printf("Setup can't read SETUP.INF on Disk 1.\n"); return 1; }
    SettingsLoad();
    if (InOffice && !OfficeDir(Dest)) Dest[0] = 0;
    if (!Dest[0] && !InOffice) strcpy(Dest, "C:\\APEXPROG");
    sprintf(path, "%s\\APEX97.RES", HomeDir);
    if (!GfxInit(Set.Width, Set.Height) && !GfxInit(640, 480)) { GfxText(); printf("Setup can't show Apex97's screen: %s\n", GfxWhy); return 1; }
    ResWant48 = DeskWants48;
    if (!ResLoad(path)) { GfxText(); printf("Setup can't read %s.\n", path); return 1; }
    ApplyScheme();
    DeskLoadLooks();
    SoundInit();
    MouseInit();
    DeskTakeOver();
    sprintf(path, "%s\\%s", Source, Backdrop);
    SetupBackdrop(path, Name, NULL);
    Wiz = WinCreate(Name, Icon, 0, 0, 2 * FRAME + 500, 2 * FRAME + CAPTION + 330, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG);
    WinCenter(Wiz);
    if (Wiz->R.y < 74 && Wiz->R.h + 74 <= WorkArea.h) { Wiz->R.y = 74; WinLayout(Wiz); }
    Wiz->Paint = XWizPaint; Wiz->Command = XWizCommand; Wiz->Close = XWizClose;
    ShowPage(P_WELCOME);
    WinShow(Wiz);
    WinActivate(Wiz);
    Flush();
    CursorShow();
    CrashInit();
    if (InOffice && !Dest[0]) {
        MessageBox(Wiz, "Setup", "Apex Office 97 isn't installed.\n\nInstall Apex Office 97 first (its Disk 1, SETUP), then run this Setup again.", ICO_WARN, MB_OK);
        Leave(FALSE);
    }
    for (;;) {
        while (!Done && Page != P_COPY) RunStep();
        if (Cancelled) Leave(FALSE);
        if (Page == P_COPY) {
            if (Install()) { SoundPlay(SND_START); ShowPage(P_DONE); continue; }
            if (ConfirmExit()) Leave(FALSE);
            ShowPage(P_READY);
            continue;
        }
        if (Done) Leave(TRUE);
    }
}
