/*
 * setup97.c - Apex97 Setup: the wizard that installs Apex97 from its floppy disks.
 *
 * It looks the way setup programs did in 1995: a dithered blue backdrop with "Apex97 Setup" in big
 * letters, and one wizard window with a picture down its left, < Back, Next > and Cancel:
 *
 *   Welcome - License - Folder - Options - Analyzing your computer - Ready - Copying files - Finished
 *
 * SETUP.INF on Disk 1 lists the files ("disk,NAME,size"); a disk is known by its DISKn.TAG file.
 * Setup needs APEX-DOS on drive C (it checks), VESA Super VGA and preferably the mouse driver;
 * everything also works from the keyboard (Tab, Enter, Esc, Alt+B / Alt+N).
 *
 * Apex97 is free software under the GNU GPL, version 2 or later.
 */
#include "wm.h"
#include <direct.h>
#include <process.h>
#include <io.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <ctype.h>

/* what the shared code expects from a program */
char FAR *Clipboard;
unsigned ClipLen;
BOOL ShellResize(void) { return TRUE; }

enum { PG_WELCOME, PG_LICENSE, PG_FOLDER, PG_OPTIONS, PG_ANALYZE, PG_READY, PG_COPY, PG_DONE };
enum { ID_BACK = 900, ID_NEXT, ID_CANCELSETUP, ID_ACCEPT, ID_DECLINE, ID_DIR, ID_AUTO, ID_DOCS, ID_SOUNDS, ID_RESTART, ID_NORESTART };

static BIGPIC Back;
static WIN *Wiz;
static int Page;
static char Source[4] = "A:";
static char Dest[64] = "C:\\APEX97";
static BOOL AutoStart = TRUE, MakeDocs = TRUE, Sounds = TRUE, Accepted = FALSE, Restart = TRUE;
static int Progress;            /* 0..100 */
static char Heading[48], Body[400], Status[80];
static char Found[8][64];
static int NFound;
static BOOL Done;

typedef struct { int Disk; char Name[13]; DWORD Size; char Sub[9]; } SFILE;    /* Sub: a folder under Apex97's */
static SFILE Files[64];
/* the drivers chosen for this computer's cards (from Disk 3), "" if none: VGA, the PC speaker */
static char DispDrv[13], SndDrv[13];
static int NFiles;
static DWORD Total;

/* ------------------------------------------------------------------ the backdrop */
static void BackPaint(WIN *w)
{
    (void)w;
    if (Back.Band[0]) BigDraw(&Back, (ScreenW - Back.W * Back.Scale) / 2, (ScreenH - Back.H * Back.Scale) / 2);
    else FillRect(Clip.x, Clip.y, Clip.w, Clip.h, C_NAVY);
    if (FontTitle.Bits && Clip.y < 60) {   /* the title, big, with a shadow */
        DrawTextScaled(&FontTitle, 16, 6, "Apex97 Setup", CUBE(0, 0, 1), 2);
        DrawTextScaled(&FontTitle, 13, 3, "Apex97 Setup", C_WHITE, 2);
    }
}

/* ------------------------------------------------------------------ the wizard window */
#define WZ_W 480
#define WZ_H 340
static void Rebuild(void);

static void WizPaint(WIN *w)
{
    RECT c = w->Client;
    int tx = c.x + 178, i;
    RECT pic = MkRect(c.x + 12, c.y + 12, 154, 254), cl;
    BOOL bar_ = Page == PG_ANALYZE || Page == PG_COPY;
    /* the page's grey, but not under the picture or inside the progress bar: each pixel is drawn once,
       so nothing flashes grey before it's drawn again */
    FillRect(c.x, c.y, c.w, 12, Sc.Face);
    FillRect(c.x, c.y + 12, 12, c.h - 12, Sc.Face);
    FillRect(c.x + 166, c.y + 12, 12, c.h - 12, Sc.Face);
    FillRect(c.x + 12, c.y + 266, 154, c.h - 266, Sc.Face);
    if (bar_) {
        FillRect(tx, c.y + 12, c.w - 178, 186, Sc.Face);
        FillRect(tx, c.y + 198, 2, 16, Sc.Face);
        FillRect(c.x + c.w - 14, c.y + 198, 14, 16, Sc.Face);
        FillRect(tx, c.y + 214, c.w - 178, c.h - 214, Sc.Face);
    } else FillRect(tx, c.y + 12, c.w - 178, c.h - 12, Sc.Face);
    /* the picture, sunk into the page (drawn only when it's been uncovered) */
    if (RectAnd(&cl, &Clip, &pic)) {
        Bevel1(pic.x, pic.y, pic.w, pic.h, TRUE);
        DrawPic(&WizardArt, c.x + 14, c.y + 14);
    }
    /* the heading, big, then the words */
    DrawText(FontBig.Bits ? &FontBig : &FontBold, tx, c.y + 12, Heading, Sc.Text);
    DrawTextWrap(&FontUi, MkRect(tx, c.y + 46, c.w - 190, 150), Body, Sc.Text, TRUE);
    if (Page == PG_ANALYZE || Page == PG_COPY) {
        RECT bar = MkRect(tx, c.y + 196, c.w - 192, 20);
        char pct[8];
        int fill = (int)((long)(bar.w - 4) * Progress / 100);
        DrawText(&FontUi, tx, c.y + 178, Page == PG_COPY ? Status : "Progress...", Sc.Text);
        Bevel(bar.x, bar.y, bar.w, bar.h, TRUE);
        FillRect(bar.x + 2, bar.y + 2, fill, bar.h - 4, C_NAVY);
        FillRect(bar.x + 2 + fill, bar.y + 2, bar.w - 4 - fill, bar.h - 4, C_WHITE);
        sprintf(pct, "%d%%", Progress);
        {   /* the percentage, white where the bar is under it */
            RECT keep = Clip, left = MkRect(bar.x + 2, bar.y, fill, bar.h), cl;
            DrawTextCenter(&FontUi, bar, pct, C_BLACK);
            if (RectAnd(&cl, &keep, &left)) { SetClip(cl); DrawTextCenter(&FontUi, bar, pct, C_WHITE); }
            Clip = keep;
        }
    }
    /* what Setup found: while it looks, the latest thing under the bar; then the lot */
    if (Page == PG_ANALYZE && NFound) DrawTextFit(&FontUi, tx, c.y + 224, Found[NFound - 1], Sc.Text, c.w - 192);
    if (Page == PG_READY) for (i = 0; i < NFound; i++) DrawTextFit(&FontUi, tx + 8, c.y + 130 + i * 15, Found[i], Sc.Text, c.w - 200);
    /* the line above the buttons */
    HLine(c.x + 10, c.y + c.h - 44, c.w - 20, Sc.Shadow);
    HLine(c.x + 10, c.y + c.h - 43, c.w - 20, Sc.Light);
}

static void Pump(void)
{
    /* keeps the screen and the mouse going during long work */
    MouseRead();
    Flush();
}

static void SetPage(int p);

/* only what changes: a new page leaves the frame and the picture alone; the bar, just the bar */
static void PageChanged(void) { InvalidateClient(Wiz, 168, 0, Wiz->Client.w - 168, Wiz->Client.h); }
static void BarChanged(BOOL Words)
{
    if (Words) InvalidateClient(Wiz, 178, 176, Wiz->Client.w - 178, 18);
    InvalidateClient(Wiz, 180, 198, Wiz->Client.w - 196, 16);
}

static BOOL ConfirmCancel(void)
{
    return MessageBox(Wiz, "Exit Setup", "Apex97 is not completely set up on your computer.\n\nIf you exit now, you will need to run Setup again\nto install Apex97. Are you sure you want to exit?", ICO_WARN, MB_YESNO) == ID_YES;
}

/* ------------------------------------------------------------------ the pages */
static void Buttons(BOOL BackOn, const char *NextText, BOOL NextOn, BOOL CancelOn)
{
    CTRL *b;
    RECT c = Wiz->Client;
    b = AddCtrl(Wiz, CT_BUTTON, ID_BACK, c.w - 266, c.h - 34, 80, 23, "< &Back"); if (!BackOn) b->Flags |= CF_GREY;
    b = AddCtrl(Wiz, CT_BUTTON, ID_NEXT, c.w - 186, c.h - 34, 80, 23, NextText); b->Flags |= CF_DEFAULT; if (!NextOn) b->Flags |= CF_GREY;
    b = AddCtrl(Wiz, CT_BUTTON, ID_CANCELSETUP, c.w - 94, c.h - 34, 80, 23, "Cancel"); if (!CancelOn) b->Flags |= CF_GREY;
    Wiz->Focus = NextOn ? Wiz->NCtrl - 2 : (CancelOn ? Wiz->NCtrl - 1 : -1);
}

static void Rebuild(void)
{
    CTRL *c;
    int x = 178;
    Wiz->NCtrl = 0; Wiz->Focus = -1;
    NFound = Page == PG_READY ? NFound : 0;
    switch (Page) {
    case PG_WELCOME:
        strcpy(Heading, "Welcome to Apex97 Setup");
        strcpy(Body, "This wizard installs Apex97 on your computer.\n\n"
                     "Apex97 is a desktop for APEX-DOS: windows, a Start menu, a taskbar, and programs like "
                     "Notepad, Paint, Calculator and Minesweeper.\n\n"
                     "Setup takes a few minutes. You'll need the Apex97 floppy disks.\n\n"
                     "To continue, click Next.");
        Buttons(FALSE, "&Next >", TRUE, TRUE);
        break;
    case PG_LICENSE:
        strcpy(Heading, "License Agreement");
        strcpy(Body, "Please read this agreement:");
        c = AddCtrl(Wiz, CT_LABEL, 0, x, 64, 284, 136, "Apex97 is free software: you can give it to others and change it under the terms of the GNU General Public License, version 2 or (as you choose) any later version.\n\nIt comes WITHOUT ANY WARRANTY, not even of being fit for a particular purpose. The licence is in COPYING on Disk 1.");
        c->Flags |= CF_SUNKEN;
        c = AddCtrl(Wiz, CT_RADIO, ID_ACCEPT, x, 206, 280, 18, "I &accept the agreement"); c->Value = Accepted;
        c = AddCtrl(Wiz, CT_RADIO, ID_DECLINE, x, 226, 280, 18, "I &don't accept the agreement"); c->Value = !Accepted;
        Buttons(TRUE, "&Next >", Accepted, TRUE);
        break;
    case PG_FOLDER:
        strcpy(Heading, "Choose Folder");
        strcpy(Body, "Setup will install Apex97 in this folder.\n\nTo install it somewhere else, type the name of another folder on drive C.");
        AddCtrl(Wiz, CT_LABEL, 0, x, 140, 200, 16, "&Folder:");
        AddCtrl(Wiz, CT_EDIT, ID_DIR, x, 158, 270, 22, Dest);
        Buttons(TRUE, "&Next >", TRUE, TRUE);
        Wiz->Focus = 1;
        break;
    case PG_OPTIONS:
        strcpy(Heading, "Setup Options");
        strcpy(Body, "Choose how you'd like Apex97 set up.");
        c = AddCtrl(Wiz, CT_CHECK, ID_AUTO, x, 74, 280, 18, "&Start Apex97 when the computer starts"); c->Value = AutoStart;
        AddCtrl(Wiz, CT_LABEL, 0, x + 18, 94, 262, 30, "Like Windows 95: the computer goes straight to the desktop. You can still use APEX-DOS.");
        c = AddCtrl(Wiz, CT_CHECK, ID_DOCS, x, 134, 280, 18, "Make a &My Documents folder (C:\\MYDOCS)"); c->Value = MakeDocs;
        c = AddCtrl(Wiz, CT_CHECK, ID_SOUNDS, x, 160, 280, 18, "&Play sounds (Sound Blaster or the PC speaker)"); c->Value = Sounds;
        Buttons(TRUE, "&Next >", TRUE, TRUE);
        break;
    case PG_ANALYZE:
        strcpy(Heading, "Analyzing Your Computer");
        strcpy(Body, "Setup is checking to see what kind of hardware is in your computer.\n\n"
                     "Note: This takes only a moment. If nothing happens for a long time, turn your computer off and on, and run Setup again.");
        Buttons(FALSE, "&Next >", FALSE, FALSE);
        break;
    case PG_READY:
        strcpy(Heading, "Start Copying Files");
        sprintf(Body, "Setup has finished checking your computer and is ready to install Apex97 in %s.\n\nThis is what it found:", Dest);
        Buttons(TRUE, "&Next >", TRUE, TRUE);
        break;
    case PG_COPY:
        strcpy(Heading, "Copying Files");
        strcpy(Body, "Setup is copying the Apex97 files to your computer.\n\nWhile you wait: Apex97's Start button is at the bottom left of the screen. Everything starts from there.");
        Buttons(FALSE, "&Next >", FALSE, TRUE);
        break;
    case PG_DONE:
        strcpy(Heading, "Apex97 Setup Is Complete");
        strcpy(Body, AutoStart ? "Apex97 is installed. When your computer restarts, Apex97 starts by itself.\n\nRemove any disks from the floppy drive first."
                                : "Apex97 is installed. To start it, type C:\\APEX97\\APEX97 at the APEX-DOS prompt.\n\nRemove any disks from the floppy drive first.");
        c = AddCtrl(Wiz, CT_RADIO, ID_RESTART, x, 150, 280, 18, "&Yes, restart my computer now."); c->Value = Restart;
        c = AddCtrl(Wiz, CT_RADIO, ID_NORESTART, x, 170, 280, 18, "N&o, I'll restart it later."); c->Value = !Restart;
        Buttons(FALSE, "&Finish", TRUE, FALSE);
        break;
    }
    PageChanged();
}

/* ------------------------------------------------------------------ analyzing */
static BOOL HasVesa(char *Name)
{
    static BYTE info[512];
    union REGS r;
    struct SREGS s;
    segread(&s);
    memcpy(info, "VBE2", 4);
    r.x.ax = 0x4F00; s.es = FP_SEG((void FAR *)info); r.x.di = FP_OFF((void FAR *)info);
    int86x(0x10, &r, &r, &s);
    if (r.x.ax != 0x004F) return FALSE;
    {
        char FAR *oem = *(char FAR * FAR *)(info + 6);
        int i;
        for (i = 0; i < 40 && oem && oem[i] >= 32; i++) Name[i] = oem[i];
        Name[i] = 0;
        sprintf(Name + strlen(Name), " (%u KB)", *(WORD *)(info + 18) * 64);
    }
    return TRUE;
}

static void Analyze(void)
{
    int i, k;
    for (i = 0; i < 6; i++) {
        char line[64] = "";
        union REGS r;
        for (k = 0; k < 20; k++) {
            DWORD t = Ticks();
            Progress = (i * 20 + k) * 5 / 6;
            BarChanged(FALSE);
            Pump();
            while (Ticks() == t) Pump();
        }
        switch (i) {
        case 0: {
            /* the video card, and the driver Setup will install for it: the card's own, the VESA one, or
               none (the standard VGA driver, 16 colours, built in) */
            char n[64];
            HWINFO h;
            BOOL vesa = HasVesa(n);
            DetectDisplay(&h);
            if (!strcmp(h.Driver, "S3.DRV") || !strcmp(h.Driver, "VOODOO3.DRV")) { strcpy(DispDrv, h.Driver); sprintf(line, "Video: %s (%s)", h.Name, h.Driver); }
            else if (vesa) { strcpy(DispDrv, "VBE.DRV"); sprintf(line, "Video: %s (VBE.DRV)", n); }
            else { DispDrv[0] = 0; strcpy(line, "Video: standard VGA (16 colours, built in)"); }
            if (NFound < 8 && Detect3D(n)) { char l2[64]; sprintf(l2, "3D: %s", n); strcpy(Found[NFound++], l2); }
            break; }
        case 1: strcpy(line, MousePresent() ? "Mouse: found" : "Mouse: none (load CTMOUSE)"); break;
        case 2: int86(0x12, &r, &r); sprintf(line, "Memory: %u KB conventional", r.x.ax); break;
        case 3: {
            struct diskfree_t d;
            if (_dos_getdiskfree(3, &d) == 0) sprintf(line, "Drive C: %lu KB free", (DWORD)d.avail_clusters * d.sectors_per_cluster * d.bytes_per_sector / 1024);
            else strcpy(line, "Drive C: not found");
            break; }
        case 5: {
            HWINFO h;
            DetectSound(&h);
            strcpy(SndDrv, h.Driver);
            if (h.Driver[0]) sprintf(line, "Sound: %s (%s)", h.Name, h.Driver); else strcpy(line, "Sound: PC speaker (no sound card found)");
            break; }
        case 4: strcpy(line, access("C:\\APEXDOS", 0) == 0 ? "APEX-DOS: found in C:\\APEXDOS" : "APEX-DOS: not found on drive C"); break;
        }
        if (NFound < 8) strcpy(Found[NFound++], line);
        InvalidateClient(Wiz, 178, 220, Wiz->Client.w - 178, 20);
    }
    Progress = 100;
    BarChanged(FALSE);
}

/* ------------------------------------------------------------------ copying */
static BOOL ReadInf(void)
{
    char path[24], line[80];
    FILE *f;
    sprintf(path, "%s\\SETUP.INF", Source);
    f = fopen(path, "r");
    if (!f) return FALSE;
    while (fgets(line, sizeof(line), f) && NFiles < 64) {
        unsigned d;
        char n[14];
        unsigned long sz;
        char sub[9];
        sub[0] = 0;
        if (line[0] == ';' || line[0] == '[') continue;
        if (sscanf(line, "%u,%13[^,],%lu,%8[^,\r\n]", &d, n, &sz, sub) < 3) continue;
        Files[NFiles].Disk = d; strcpy(Files[NFiles].Name, n); Files[NFiles].Size = sz; strcpy(Files[NFiles].Sub, sub);
        Total += sz;
        NFiles++;
    }
    fclose(f);
    return NFiles > 0;
}

static BOOL InsertDisk(int Disk)
{
    char tag[24], m[160];
    sprintf(tag, "%s\\DISK%d.TAG", Source, Disk);
    while (access(tag, 0) != 0) {
        sprintf(m, "Please insert the disk labeled 'Apex97 Disk %d'\ninto drive %c:, and then click OK.", Disk, Source[0]);
        if (MessageBox(Wiz, "Insert Disk", m, ICO_FLOPPY, MB_OKCANCEL) != ID_OK) {
            if (ConfirmCancel()) return FALSE;
        }
    }
    return TRUE;
}

static BOOL CopyOne(const char *From, const char *To, DWORD *Done_, DWORD Base)
{
    static char buf[4096];
    int in = open(From, O_RDONLY | O_BINARY), out;
    if (in < 0) return FALSE;
    out = open(To, O_WRONLY | O_BINARY | O_CREAT | O_TRUNC, S_IREAD | S_IWRITE);
    if (out < 0) { close(in); return FALSE; }
    for (;;) {
        int n = read(in, buf, sizeof(buf));
        if (n <= 0) break;
        if (write(out, buf, n) != n) { close(in); close(out); return FALSE; }
        *Done_ += n;
        Progress = (int)((Base + *Done_) * 100 / (Total ? Total : 1));
        BarChanged(FALSE);
        Pump();
    }
    {
        unsigned date, time;
        _dos_getftime(in, &date, &time);
        _dos_setftime(out, date, time);
    }
    close(in); close(out);
    return TRUE;
}

static void WriteStartup(void)
{
    /* AUTOEXEC.BAT: the mouse driver if it's missing, and Apex97 at the end */
    FILE *in = fopen("C:\\AUTOEXEC.BAT", "r"), *out;
    static char lines[40][100];
    int n = 0, i;
    BOOL mouse = FALSE;
    if (in) {
        while (n < 40 && fgets(lines[n], sizeof(lines[n]), in)) {
            char up[100];
            strcpy(up, lines[n]); strupr(up);
            if (strstr(up, "APEX97.EXE") || strstr(up, "REM APEX97")) continue;     /* an older Apex97 line */
            if (strstr(up, "CTMOUSE")) mouse = TRUE;
            n++;
        }
        fclose(in);
        remove("C:\\AUTOEXEC.A97");
        rename("C:\\AUTOEXEC.BAT", "C:\\AUTOEXEC.A97");
    }
    out = fopen("C:\\AUTOEXEC.BAT", "w");
    if (!out) return;
    if (!n) fprintf(out, "@ECHO OFF\nPROMPT $P$G\nPATH C:\\APEXDOS\n");
    for (i = 0; i < n; i++) fputs(lines[i], out);
    if (!mouse && access("C:\\APEXDOS\\CTMOUSE.COM", 0) == 0) fprintf(out, "LH C:\\APEXDOS\\CTMOUSE.COM\n");
    if (AutoStart) fprintf(out, "REM Apex97 starts here (Apex97 Setup put this in)\n%s\\APEX97.EXE\n", Dest);
    fclose(out);
    {   /* Apex97's settings: sounds on or off */
        char ini[96];
        FILE *f;
        sprintf(ini, "%s\\APEX97.INI", Dest);
        f = fopen(ini, "w");
        if (f) { fprintf(f, "[Apex97]\nWidth=640\nScheme=0\nDesktop=6\nPattern=0\nDoubleClick=8\nSounds=%d\nShowClock=1\nShowTips=1\n"
                            "; drivers: a .DRV file's name, VGA (the standard VGA driver), SPEAKER (no sound card)\nDisplay=%s\nSound=%s\n",
                            Sounds ? 1 : 0, DispDrv[0] ? DispDrv : "VGA", SndDrv[0] ? SndDrv : "SPEAKER"); fclose(f); }
    }
}

static BOOL CopyFiles(void)
{
    int i, disk = 1;
    DWORD base = 0;
    char from[32], to[96];
    _mkdir(Dest);
    for (i = 0; i < NFiles; i++)        /* the drivers left out don't count towards the bar */
        if (Files[i].Disk == 3 && stricmp(Files[i].Name, DispDrv) && stricmp(Files[i].Name, SndDrv)) Total -= Files[i].Size;
    for (i = 0; i < NFiles; i++) {
        DWORD done = 0;
        /* Disk 3, the drivers: only those for the cards found */
        if (Files[i].Disk == 3 && stricmp(Files[i].Name, DispDrv) && stricmp(Files[i].Name, SndDrv)) continue;
        if (Files[i].Disk != disk) {
            if (!InsertDisk(Files[i].Disk)) return FALSE;
            disk = Files[i].Disk;
        }
        sprintf(Status, "Copying %s...", Files[i].Name);
        BarChanged(TRUE);
        sprintf(from, "%s\\%s", Source, Files[i].Name);
        if (Files[i].Sub[0]) {          /* into a folder of its own (MEDIA) */
            sprintf(to, "%s\\%s", Dest, Files[i].Sub);
            _mkdir(to);
            sprintf(to, "%s\\%s\\%s", Dest, Files[i].Sub, Files[i].Name);
        } else sprintf(to, "%s\\%s", Dest, Files[i].Name);
        while (!CopyOne(from, to, &done, base)) {
            char m[160];
            int r;
            sprintf(m, "Setup couldn't copy %s.\n\nCheck that the right disk is in drive %c: and that drive C\nhas space left, then click Yes to try again (No skips it).", Files[i].Name, Source[0]);
            r = MessageBox(Wiz, "Copying Files", m, ICO_ERROR, MB_YESNOCANCEL);
            if (r == ID_NO) break;
            if (r == ID_CANCEL && ConfirmCancel()) return FALSE;
            done = 0;
        }
        base += Files[i].Size;
    }
    strcpy(Status, "Finishing up...");
    BarChanged(TRUE);
    Pump();
    if (MakeDocs) _mkdir("C:\\MYDOCS");
    WriteStartup();
    Progress = 100;
    return TRUE;
}

/* ------------------------------------------------------------------ moving between pages */
static void SetPage(int p)
{
    Page = p;
    Rebuild();
    Flush();
    if (p == PG_ANALYZE) { Analyze(); SetPage(PG_READY); return; }
    if (p == PG_COPY) {
        Progress = 0;
        if (!CopyFiles()) { Done = TRUE; return; }
        SetPage(PG_DONE);
    }
}

static void Restart_(void)
{
    void (__far *reset)(void) = (void (__far *)(void))MK_FP(0xFFFF, 0);
    *(WORD __far *)MK_FP(0x40, 0x72) = 0x1234;
    _disable();
    reset();
}

static void WizCommand(WIN *w, int Id)
{
    CTRL *c;
    (void)w;
    switch (Id) {
    case ID_ACCEPT: case ID_DECLINE:
        Accepted = Id == ID_ACCEPT;
        c = FindCtrl(Wiz, ID_NEXT);
        if (Accepted) c->Flags &= ~CF_GREY; else c->Flags |= CF_GREY;
        CtrlInvalidate(Wiz, c);
        if (Accepted) { int i; for (i = 0; i < Wiz->NCtrl; i++) if (Wiz->Ctrl[i].Id == ID_NEXT) Wiz->Focus = i; PageChanged(); }
        break;
    case ID_AUTO: AutoStart = FindCtrl(Wiz, ID_AUTO)->Value; break;
    case ID_DOCS: MakeDocs = FindCtrl(Wiz, ID_DOCS)->Value; break;
    case ID_SOUNDS: Sounds = FindCtrl(Wiz, ID_SOUNDS)->Value; break;
    case ID_RESTART: case ID_NORESTART: Restart = Id == ID_RESTART; break;
    case ID_BACK:
        if (Page == PG_READY) SetPage(PG_OPTIONS);
        else if (Page > PG_WELCOME) SetPage(Page - 1);
        break;
    case ID_NEXT:
        if ((c = FindCtrl(Wiz, ID_NEXT)) && (c->Flags & CF_GREY)) break;
        if (Page == PG_FOLDER) {
            char *d = FindCtrl(Wiz, ID_DIR)->Buf;
            strupr(d);
            if (strlen(d) < 4 || d[0] != 'C' || d[1] != ':' || d[2] != '\\') { MessageBox(Wiz, "Choose Folder", "Type a folder on drive C, such as C:\\APEX97.", ICO_WARN, MB_OK); break; }
            strncpy(Dest, d, sizeof(Dest) - 1);
        }
        if (Page == PG_DONE) {
            Done = TRUE;
            if (Restart) { SoundDone(); GfxText(); Restart_(); }
            break;
        }
        SetPage(Page + 1);
        break;
    case ID_CANCELSETUP: case ID_CANCEL:
        if ((c = FindCtrl(Wiz, ID_CANCELSETUP)) && (c->Flags & CF_GREY)) break;
        if (ConfirmCancel()) Done = TRUE;
        break;
    }
}

static BOOL WizKey(WIN *w, int k)
{
    (void)w;
    if (k == K_ESC) { WizCommand(Wiz, ID_CANCELSETUP); return TRUE; }
    if (k == 0x3000 || k == 0x3100) { WizCommand(Wiz, k == 0x3000 ? ID_BACK : ID_NEXT); return TRUE; }     /* Alt+B, Alt+N */
    return FALSE;
}

static BOOL WizClose(WIN *w) { (void)w; WizCommand(Wiz, ID_CANCELSETUP); return FALSE; }

/* like Windows 95 Setup: before anything else, a routine check of drive C with ScanDisk (SETUP /IS skips it) */
static BOOL RoutineCheck(void)
{
    char exe[96];
    int rc, k;
    sprintf(exe, "%s\\SCANDISK.EXE", HomeDir);
    if (access(exe, 0)) strcpy(exe, "C:\\APEXDOS\\SCANDISK.EXE");
    if (access(exe, 0)) return TRUE;
    printf("\nPlease wait while Setup initializes.\n\n"
           "Setup is now going to perform a routine check on your system.\n\n"
           "To continue, press ENTER. To quit Setup, press ESC.\n");
    while ((k = KeyRead()) != K_ENTER && k != K_ESC) ;
    if (k == K_ESC) return FALSE;
    rc = spawnl(P_WAIT, exe, exe, "C:", "/SETUP", NULL);
    if (rc == 1) {
        printf("\nScanDisk found problems on drive C. It's best to fix them before you\n"
               "install Apex97.\n\n"
               "To fix them now, press ENTER. To go on without fixing them, press SPACE.\n"
               "To quit Setup, press ESC.\n");
        while ((k = KeyRead()) != K_ENTER && k != K_ESC && (k & 0xFF) != ' ') ;
        if (k == K_ESC) return FALSE;
        if (k == K_ENTER) spawnl(P_WAIT, exe, exe, "C:", "/NOSURFACE", NULL);
    }
    return TRUE;
}

int main(int argc, char **argv)
{
    char *s;
    WIN *desk;
    int i;
    strncpy(HomeDir, argv[0], sizeof(HomeDir) - 1);
    s = strrchr(HomeDir, '\\');
    if (s) *s = 0; else getcwd(HomeDir, sizeof(HomeDir));
    Source[0] = HomeDir[0];
    Set.Sounds = 1; Set.DoubleClick = 8; Set.Desktop = C_NAVY;
    if (!ReadInf()) { printf("Apex97 Setup can't find SETUP.INF. Run SETUP from Apex97 Disk 1.\n"); return 1; }
    for (i = 1; i < argc && stricmp(argv[i], "/IS"); i++) ;
    if (i >= argc && !RoutineCheck()) { printf("\nApex97 Setup was cancelled.\n"); return 1; }
    {
        char res[96];
        sprintf(res, "%s\\APEX97.RES", HomeDir);
        GfxForceVga = TRUE;                 /* Setup runs on the standard VGA driver, whatever the card */
        if (!GfxInit(640, 480)) {
            printf("Apex97 Setup needs a VGA (or better) video card.\n");
            return 1;
        }
        if (!ResLoad(res)) { SoundDone(); GfxText(); printf("Apex97 Setup can't read %s.\n", res); return 1; }
    }
    ApplyScheme();
    Sc.Desktop = C_NAVY;
    SoundInit();
    WorkArea = MkRect(0, 0, ScreenW, ScreenH);
    BigLoad("SETUPBG.SYS", &Back);        /* (without it, plain blue) */
    desk = WinCreate("", -1, 0, 0, ScreenW, ScreenH, WS_DESKTOP | WS_NOTASK);
    desk->Paint = BackPaint;
    DesktopWin = desk;
    WinShow(desk);
    Wiz = WinCreate("Apex97 Setup Wizard", -1, (ScreenW - WZ_W) / 2, (ScreenH - WZ_H) / 2 + 16, WZ_W, WZ_H, WS_CAPTION | WS_DIALOG | WS_CLOSEBOX | WS_NOTASK);
    Wiz->Paint = WizPaint; Wiz->Command = WizCommand; Wiz->Key = WizKey; Wiz->Close = WizClose;
    WinShow(Wiz);
    Rebuild();
    Flush();
    CursorShow();
    if (!MouseInit()) { /* the keyboard works too */ }
    RunLoop(&Done);
    SoundDone();
    GfxText();
    printf(Page == PG_DONE ? "Apex97 Setup is complete. Restart the computer to start Apex97.\n" : "Apex97 Setup was cancelled.\n");
    return 0;
}
