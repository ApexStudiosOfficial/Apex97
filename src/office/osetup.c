/*
 * osetup.c - Apex Office 97 Setup: installs Apex Office 97 from its floppy disks, the way office suites
 * were installed in 1997. A deep blue screen with the title across the top; then a dialog at a time:
 *
 *   Welcome - Name and Organization - (confirm) - Product Key - Product ID - Folder -
 *   Installation type (Typical, Custom, Minimum) - [Custom's options] - copying (with "billboards"
 *   about the programs, and the disks asked for) - done.
 *
 * Apex97 hands the computer over to it (A:\SETUP from the Run box or Explorer: Disk 1's APEX97.APP
 * says it's one of Apex97's own programs), and Setup starts Apex97 again when it's finished. It also
 * runs from the APEX-DOS prompt, once Apex97 is installed (it uses Apex97's drivers, fonts and icons).
 *
 * SETUP.INF on Disk 1: "disk,NAME,size" for each file; a disk is known by its DISKn.TAG.
 * Apex Office 97 is free software under the GNU GPL, version 2 or later.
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

static char Source[80], Dest[64] = "C:\\APEXOFF", User[24], RegName[48], RegOrg[48], Key[16], ProductId[32];
static BOOL FromApex97;
static BIGPIC Back;
static int Billboard = -1;
static int Kind = 0;            /* 0 Typical, 1 Custom, 2 Minimum */
static BOOL Comp[7] = { TRUE, TRUE, TRUE, TRUE, TRUE, TRUE, TRUE };
static const char *CompNames[7] = { "Apex Write", "Apex Books", "Apex Show", "Apex Mail", "Apex Base", "Sample documents", "Office Shortcut Bar" };
static const char *CompDesc[7] = { "The word processor", "The worksheet: figures and charts", "Slides to present", "Messages, calendar, contacts and tasks",
                                   "Tables of records, queries, forms and reports", "A letter and a budget to start from", "Buttons for the programs at the top of the screen" };
static const int CompIcon[7] = { ICO_WRITE, ICO_BOOKS, ICO_SHOW, ICO_MAIL, ICO_BASE, ICO_AWD, ICO_OFFICE };

typedef struct { int Disk; char Name[13]; DWORD Size; } SFILE;
static SFILE Files[24];
static int NFiles;
static DWORD Total;

/* ------------------------------------------------------------------ the backdrop */
static const char *const Boards[][3] = {
    { "Apex Write", "Letters, reports and everything in between.", "Fonts, bullets, a spelling check and word count: your words, looking their best." },
    { "Apex Books", "Let the worksheet do the sums.", "Type the figures; the formulas follow them. Charts in a click." },
    { "Apex Show", "Say it with slides.", "Start with the AutoContent Wizard, pick a design, then present full screen." },
    { "Apex Mail", "Everyone at this computer, one message away.", "Plus your calendar, the people you know and a list of things to do." },
    { "Apex Base", "Organize anything.", "Tables of records, queries to find them, forms to fill and reports to print." } };
static const int BoardIcon[] = { ICO_WRITE, ICO_BOOKS, ICO_SHOW, ICO_MAIL, ICO_BASE };

static void BackPaint(WIN *w)
{
    (void)w;
    if (Back.Band[0]) BigDraw(&Back, 0, 0);
    else FillRect(Clip.x, Clip.y, Clip.w, Clip.h, C_NAVY);
    if (FontTitle.Bits && Clip.y < 70) {
        DrawTextScaled(&FontTitle, 19, 9, "Apex Office 97 Setup", C_BLACK, 2);
        DrawTextScaled(&FontTitle, 16, 6, "Apex Office 97 Setup", C_WHITE, 2);
    }
    if (Billboard >= 0) {       /* a billboard: what the program you're waiting for does */
        RECT b = MkRect(70, 90, ScreenW - 140, 150);
        FillRect(b.x + 6, b.y + 6, b.w, b.h, C_BLACK);
        FillRect(b.x, b.y, b.w, b.h, C_WHITE);
        FillRect(b.x, b.y, 8, b.h, C_NAVY);
        DrawPic(&Icon32[BoardIcon[Billboard]], b.x + 24, b.y + 20);
        DrawTextScaled(&FontBold, b.x + 70, b.y + 18, Boards[Billboard][0], C_NAVY, 2);
        DrawText(&FontBold, b.x + 70, b.y + 60, Boards[Billboard][1], C_BLACK);
        DrawTextWrap(&FontUi, MkRect(b.x + 70, b.y + 84, b.w - 90, 60), Boards[Billboard][2], C_BLACK, TRUE);
    }
}

/* ------------------------------------------------------------------ the dialogs */
enum { R_NEXT = 1, R_BACK, R_EXIT };
static char Fld[3][64];
static int Radio;
static void DlgCmd(WIN *w, int Id)
{
    int i;
    for (i = 0; i < 3; i++) { CTRL *c = FindCtrl(w, 10 + i); if (c && c->Type == CT_EDIT) strncpy(Fld[i], c->Buf, 63); }
    for (i = 0; i < 7; i++) { CTRL *c = FindCtrl(w, 30 + i); if (c && c->Type == CT_CHECK) Comp[i] = c->Value != 0; }
    if (Id >= 20 && Id < 23) { Radio = Id - 20; w->Result = R_NEXT; WinDestroy(w); return; }     /* the big type buttons */
    if (Id == ID_OK || Id == R_NEXT) { w->Result = R_NEXT; WinDestroy(w); }
    else if (Id == R_BACK) { w->Result = R_BACK; WinDestroy(w); }
    else if (Id == ID_CANCEL || Id == R_EXIT) { w->Result = R_EXIT; WinDestroy(w); }
    else if (Id >= 30 && Id < 37) InvalidateClient(w, 0, w->Client.h - 60, w->Client.w, 30);
}
static BOOL DlgClose(WIN *w) { w->Result = R_EXIT; return TRUE; }

static const char *Text1;
static int Icon1 = -1;
static void TextPaint(WIN *w)
{
    RECT c = w->Client;
    FillRect(c.x, c.y, c.w, c.h, Sc.Face);
    if (Icon1 >= 0) DrawPic(&Icon32[Icon1], c.x + 14, c.y + 14);
    if (Text1) DrawTextWrap(&FontUi, MkRect(c.x + (Icon1 >= 0 ? 60 : 14), c.y + 14, c.w - (Icon1 >= 0 ? 74 : 28), c.h - 60), Text1, Sc.Text, TRUE);
}

static WIN *Dlg(const char *Title, int W, int H)
{
    WIN *w = WinCreate(Title, -1, 0, 0, 2 * FRAME + W, 2 * FRAME + CAPTION + H, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
    if (!w) return NULL;
    WinCenter(w);
    w->R.y += 40; WinLayout(w);
    w->Command = DlgCmd; w->Close = DlgClose; w->Paint = TextPaint;
    return w;
}

static BOOL ConfirmExit(void)
{
    return MessageBox(NULL, "Apex Office 97 Setup", "Apex Office 97 isn't completely installed. If you exit Setup now,\nyou'll need to run it again to use Apex Office 97.\n\nDo you want to exit Setup?", ICO_QUESTION, MB_YESNO) == ID_YES;
}

static int Welcome(void)
{
    WIN *w = Dlg("Apex Office 97 Setup", 440, 200);
    Text1 = "Welcome to the Apex Office 97 installation program.\n\n"
            "Setup can't install files that are in use. Apex97 has closed your other programs for you; "
            "anything you were working on was saved first.\n\n"
            "Apex Office 97 is free software: you may copy it, change it and give it away, under the terms "
            "of the GNU General Public License.";
    Icon1 = ICO_OFFICE;
    AddCtrl(w, CT_BUTTON, R_NEXT, 120, 168, 90, 24, "&Continue")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, R_EXIT, 230, 168, 90, 24, "E&xit Setup");
    WinShow(w);
    return RunModal(w);
}

static int NameDialog(void)
{
    WIN *w = Dlg("Name and Organization Information", 400, 196);
    Text1 = "Type your full name below. You can also type the name of your organization.\n\nSetup uses this information when it installs Apex Office 97.";
    Icon1 = ICO_KEY;
    AddCtrl(w, CT_LABEL, 0, 60, 106, 90, 16, "&Name:");
    AddCtrl(w, CT_EDIT, 10, 150, 102, 236, 22, RegName);
    AddCtrl(w, CT_LABEL, 0, 60, 134, 90, 16, "&Organization:");
    AddCtrl(w, CT_EDIT, 11, 150, 130, 236, 22, RegOrg);
    AddCtrl(w, CT_BUTTON, ID_OK, 156, 166, 80, 24, "OK")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, ID_CANCEL, 246, 166, 80, 24, "Cancel");
    strcpy(Fld[0], RegName); strcpy(Fld[1], RegOrg);
    WinShow(w);
    if (RunModal(w) != R_NEXT) return R_EXIT;
    strncpy(RegName, Fld[0], 47); strncpy(RegOrg, Fld[1], 47);
    return R_NEXT;
}

static int ConfirmName(void)
{
    static char t[200];
    WIN *w = Dlg("Confirm Name and Organization Information", 400, 150);
    sprintf(t, "Please verify that this information is correct:\n\n      Name:  %s\n      Organization:  %s", RegName, RegOrg[0] ? RegOrg : "(none)");
    Text1 = t; Icon1 = ICO_QUESTION;
    AddCtrl(w, CT_BUTTON, ID_OK, 120, 118, 80, 24, "OK")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, R_BACK, 210, 118, 80, 24, "&Change");
    WinShow(w);
    return RunModal(w);
}

/* the Product Key: three figures, a dash, seven figures that add up to a multiple of 7 (as the period's
   software did it: a check anyone could do by hand). Disk 1's README.TXT has one. */
static BOOL KeyOK(const char *k)
{
    int i, sum = 0;
    if (strlen(k) != 11 || k[3] != '-') return FALSE;
    for (i = 0; i < 11; i++) if (i != 3 && !isdigit((BYTE)k[i])) return FALSE;
    for (i = 4; i < 11; i++) sum += k[i] - '0';
    return sum % 7 == 0 && sum > 0;
}
static int KeyDialog(void)
{
    for (;;) {
        WIN *w = Dlg("Product Key", 400, 150);
        CTRL *c;
        Text1 = "Type the 10-figure Product Key from the label on Disk 1 (or from README.TXT on it).";
        Icon1 = ICO_KEY;
        AddCtrl(w, CT_LABEL, 0, 60, 66, 90, 16, "Product &Key:");
        c = AddCtrl(w, CT_EDIT, 10, 150, 62, 120, 22, Key);
        (void)c;
        AddCtrl(w, CT_BUTTON, ID_OK, 156, 116, 80, 24, "OK")->Flags |= CF_DEFAULT;
        AddCtrl(w, CT_BUTTON, ID_CANCEL, 246, 116, 80, 24, "Cancel");
        w->Focus = 1;
        strcpy(Fld[0], Key);
        WinShow(w);
        if (RunModal(w) != R_NEXT) return R_EXIT;
        strncpy(Key, Fld[0], 15);
        if (strlen(Key) == 10 && isdigit((BYTE)Key[3])) { memmove(Key + 4, Key + 3, 8); Key[3] = '-'; }     /* (typed without the dash) */
        if (KeyOK(Key)) break;
        MessageBox(NULL, "Product Key", "The Product Key isn't valid. Check that you typed it right:\nthree figures, a dash, then seven figures.", ICO_WARN, MB_OK);
    }
    {
        static char t[160];
        WIN *w = Dlg("Apex Office 97 Setup", 400, 156);
        sprintf(ProductId, "53197-%s-%05u", Key, (unsigned)(Ticks() % 100000UL));
        sprintf(t, "Your Product ID is:\n\n      %s\n\nWrite it down: you'll need it if you ask for help with Apex Office 97. (Help, About shows it too.)", ProductId);
        Text1 = t; Icon1 = ICO_INFO;
        AddCtrl(w, CT_BUTTON, ID_OK, 160, 126, 80, 24, "OK")->Flags |= CF_DEFAULT;
        WinShow(w);
        return RunModal(w) == R_EXIT ? R_EXIT : R_NEXT;
    }
}

static int FolderDialog(void)
{
    static char t[200];
    for (;;) {
        WIN *w = Dlg("Apex Office 97 Setup", 420, 150);
        int r;
        sprintf(t, "Setup will install Apex Office 97 in this folder:\n\n      %s\n\nTo put it somewhere else, click Change Folder.", Dest);
        Text1 = t; Icon1 = ICO_FOLDER;
        AddCtrl(w, CT_BUTTON, ID_OK, 90, 118, 80, 24, "OK")->Flags |= CF_DEFAULT;
        AddCtrl(w, CT_BUTTON, R_BACK, 180, 118, 110, 24, "Change &Folder...");
        AddCtrl(w, CT_BUTTON, R_EXIT, 300, 118, 90, 24, "E&xit Setup");
        WinShow(w);
        r = RunModal(w);
        if (r != R_BACK) return r;
        {
            char d[64];
            strcpy(d, Dest);
            if (InputBox(NULL, "Change Folder", "Path:", d, sizeof(d)) && d[0]) {
                strupr(d);
                if (strlen(d) < 3 || d[1] != ':' || d[2] != '\\') MessageBox(NULL, "Change Folder", "Type a whole path, such as C:\\APEXOFF.", ICO_WARN, MB_OK);
                else strcpy(Dest, d);
            }
        }
    }
}

static void TypePaint(WIN *w)
{
    static const char *desc[] = { "The programs most people use, with the sample documents.", "Choose which parts to install.", "The programs only: the least disk space." };
    static const char *name[] = { "Typical", "Custom", "Minimum" };
    RECT c = w->Client;
    int i;
    FillRect(c.x, c.y, c.w, c.h, Sc.Face);
    DrawText(&FontUi, c.x + 14, c.y + 12, "To choose the type of installation you want, click one of the buttons.", Sc.Text);
    for (i = 0; i < 3; i++) {
        int y = c.y + 40 + i * 56;
        DrawText(&FontBold, c.x + 90, y + 4, name[i], Sc.Text);
        DrawText(&FontUi, c.x + 90, y + 22, desc[i], Sc.Text);
    }
}
static int TypeDialog(void)
{
    WIN *w = Dlg("Apex Office 97 Setup", 440, 230);
    int i, r;
    w->Paint = TypePaint;
    for (i = 0; i < 3; i++) AddCtrl(w, CT_BUTTON, 20 + i, 18, 40 + i * 56, 60, 44, i == 0 ? "T&ypical" : i == 1 ? "&Custom" : "&Minimum");
    AddCtrl(w, CT_BUTTON, R_EXIT, 330, 206 - 6, 96, 24, "E&xit Setup");
    WinShow(w);
    r = RunModal(w);
    if (r == R_NEXT) Kind = Radio;
    return r;
}

static DWORD FreeKB(void)
{
    struct diskfree_t df;
    if (_dos_getdiskfree(toupper((BYTE)Dest[0]) - 'A' + 1, &df)) return 0;
    return (DWORD)df.avail_clusters * df.sectors_per_cluster * df.bytes_per_sector / 1024;
}
static void CustomPaint(WIN *w)
{
    RECT c = w->Client;
    char s[80];
    FillRect(c.x, c.y, c.w, c.h, Sc.Face);
    DrawText(&FontUi, c.x + 14, c.y + 10, "In the Options list, select the parts you want installed; clear the ones you don't.", Sc.Text);
    sprintf(s, "Space required on %c:   %lu K", Dest[0], Total / 1024 + 64);
    DrawText(&FontUi, c.x + 14, c.y + c.h - 54, s, Sc.Text);
    sprintf(s, "Space available on %c:   %lu K", Dest[0], FreeKB());
    DrawText(&FontUi, c.x + 14, c.y + c.h - 36, s, Sc.Text);
}
static int CustomDialog(void)
{
    WIN *w = Dlg("Apex Office 97 - Custom", 440, 250);
    int i;
    w->Paint = CustomPaint;
    AddCtrl(w, CT_GROUP, 0, 12, 30, 416, 150, "Options");
    for (i = 0; i < 7; i++) {
        CTRL *c = AddCtrl(w, CT_CHECK, 30 + i, 24, 48 + i * 18, 170, 18, CompNames[i]);
        c->Value = Comp[i];
        AddCtrl(w, CT_LABEL, 0, 200, 50 + i * 18, 220, 16, CompDesc[i]);
    }
    AddCtrl(w, CT_BUTTON, R_NEXT, 244, 222, 90, 24, "&Continue")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, R_BACK, 340, 222, 90, 24, "< &Back");
    WinShow(w);
    (void)CompIcon;
    return RunModal(w);
}

/* ------------------------------------------------------------------ copying */
static WIN *Prog;
static int Pct;
static char Now[60];
static void ProgPaint(WIN *w)
{
    RECT c = w->Client, bar = MkRect(c.x + 14, c.y + 40, c.w - 28, 22);
    char s[8];
    int fill = (bar.w - 4) * Pct / 100;
    FillRect(c.x, c.y, c.w, c.h, Sc.Face);
    DrawTextFit(&FontUi, c.x + 14, c.y + 14, Now, Sc.Text, c.w - 28);
    Bevel(bar.x, bar.y, bar.w, bar.h, TRUE);
    FillRect(bar.x + 2, bar.y + 2, fill, bar.h - 4, C_NAVY);
    FillRect(bar.x + 2 + fill, bar.y + 2, bar.w - 4 - fill, bar.h - 4, C_WHITE);
    sprintf(s, "%d%%", Pct);
    DrawText(&FontBold, bar.x + (bar.w - TextWidth(&FontBold, s)) / 2, bar.y + 4, s, Pct > 50 ? C_WHITE : C_NAVY);
}
static void Pump(void) { int i; for (i = 0; i < 3; i++) RunStep(); }
static void SetProgress(int p, const char *Text)
{
    if (Text && strcmp(Now, Text)) { strncpy(Now, Text, 59); InvalidateClient(Prog, 0, 0, Prog->Client.w, 36); }
    {   /* the billboards turn over every few seconds while it copies */
        static DWORD last;
        if (!last) last = Ticks();
        if (Billboard >= 0 && Ticks() - last > 100) { last = Ticks(); Billboard = (Billboard + 1) % 5; Invalidate(MkRect(0, 80, ScreenW, 180)); }
    }
    if (p != Pct) { Pct = p; InvalidateClient(Prog, 14, 40, Prog->Client.w - 28, 22); }
    Pump();
}

static BOOL HaveDisk(int Disk)
{
    char p[96];
    sprintf(p, "%s\\DISK%d.TAG", Source, Disk);
    return access(p, 0) == 0;
}
static BOOL InsertDisk(int Disk)
{
    while (!HaveDisk(Disk)) {
        char m[120];
        sprintf(m, "Please insert the disk labeled\n\n      Apex Office 97 Disk %d\n\ninto drive %c:, then click OK.", Disk, Source[0]);
        SoundPlay(SND_EXCLAMATION);
        if (MessageBox(NULL, "Insert Disk", m, ICO_INFO, MB_OKCANCEL) != ID_OK && ConfirmExit()) return FALSE;
    }
    return TRUE;
}

static BOOL CopyOne(const char *Name, DWORD *Done)
{
    char from[96], to[96];
    FILE *a, *b;
    static BYTE buf[8192];
    size_t n;
    sprintf(from, "%s\\%s", Source, Name);
    sprintf(to, "%s\\%s", Dest, Name);
    for (;;) {
        a = fopen(from, "rb");
        b = a ? fopen(to, "wb") : NULL;
        if (a && b) break;
        if (a) fclose(a);
        {
            char m[160];
            sprintf(m, "Setup can't copy %s.\n\n%s", Name, a ? "The disk you're installing to may be full or write-protected." : "The floppy disk may be damaged.");
            if (MessageBox(NULL, "Apex Office 97 Setup", m, ICO_ERROR, MB_OKCANCEL) != ID_OK) return FALSE;
        }
    }
    while ((n = fread(buf, 1, sizeof(buf), a)) > 0) {
        if (fwrite(buf, 1, n, b) != n) { fclose(a); fclose(b); MessageBox(NULL, "Apex Office 97 Setup", "The disk is full.", ICO_ERROR, MB_OK); return FALSE; }
        *Done += n;
        SetProgress((int)(*Done * 90 / (Total ? Total : 1)), NULL);
    }
    fclose(a); fclose(b);
    return TRUE;
}

/* the sample documents: a letter (Apex Write) and a budget (Apex Books) in My Documents */
static void Samples(void)
{
    static const char letter[] =
        "Apex Office 97\n\nDear friend,\n\nThis is a letter written in Apex Write. Change anything you like: click where you want to type, "
        "or select some words and click Bold, Italic or Underline on the toolbar. The boxes on the toolbar change the font and its size.\n\n"
        "When you're done, click Save. To start again with a blank page, click New.\n\nYours sincerely,\n\nThe Apex Office team";
    FILE *f;
    char p[96];
    mkdir("C:\\MYDOCS");
    if ((f = fopen("C:\\MYDOCS\\LETTER.AWD", "wb")) != NULL) {
        DWORD n = sizeof(letter) - 1;
        WORD endpara = 0, a, i;
        fwrite("AWD1", 1, 4, f); fwrite(&n, 4, 1, f); fwrite(&endpara, 2, 1, f);
        fwrite(letter, 1, (size_t)n, f);
        for (i = 0; i < n; i++) {
            /* the first line: the heading, big and bold, centred; the rest Liberation Serif 10 */
            BOOL head = i < 14;
            a = head ? (WORD)(0 | (5 << 2) | (1 << 5) | (4 << 8)) : (WORD)(1 | (1 << 2));
            if (i == 14) a |= 1 << 12;      /* (the heading's newline: centred) */
            fwrite(&a, 2, 1, f);
        }
        fclose(f);
    }
    if ((f = fopen("C:\\MYDOCS\\BUDGET.ABK", "w")) != NULL) {
        static const char *rows[][4] = { { "Household Budget", "", "", "" }, { "", "January", "February", "March" },
            { "Rent", "650", "650", "650" }, { "Food", "220", "245", "231" }, { "Power", "64", "71", "58" }, { "Phone", "38", "41", "36" },
            { "Fun", "90", "60", "120" } };
        int r, c;
        fprintf(f, "ABK1\nSHEET 0 Budget\nSHEET 1 Sheet2\nSHEET 2 Sheet3\nCOLW 0 0 90\n");
        for (r = 0; r < 7; r++) for (c = 0; c < 4; c++) if (rows[r][c][0])
            fprintf(f, "CELL 0 %d %d %d %d %d %d %d %d|%s\n", c, r, r >= 2 && c ? 2 : 0, r >= 2 && c ? 2 : 0, r == 1 ? 3 : 0, r < 2 ? 1 : 0, r == 0 ? 4 : 0, r == 1 ? 7 : 0, rows[r][c]);
        fprintf(f, "CELL 0 0 8 0 0 0 1 0 0|Total\n");
        for (c = 1; c < 4; c++) fprintf(f, "CELL 0 %d 8 2 2 0 1 0 0|=SUM(%c3:%c7)\n", c, 'A' + c, 'A' + c);
        fclose(f);
    }
    (void)p;
}

static BOOL Install(void)
{
    DWORD done = 0;
    int i, disk = 0;
    FILE *f;
    char p[96];
    Prog = WinCreate("Apex Office 97 Setup", -1, (ScreenW - 420) / 2, ScreenH - 150, 420, 2 * FRAME + CAPTION + 76, WS_CAPTION | WS_DIALOG | WS_NOTASK);
    Prog->Paint = ProgPaint;
    WinShow(Prog);
    Billboard = 0;
    Invalidate(MkRect(0, 80, ScreenW, 180));
    SetProgress(0, "Checking for the space Apex Office 97 needs...");
    if (FreeKB() < Total / 1024 + 64) {
        char m[160];
        sprintf(m, "There isn't enough space on drive %c: for Apex Office 97.\nIt needs %lu K; there's %lu K free.", Dest[0], Total / 1024 + 64, FreeKB());
        MessageBox(NULL, "Apex Office 97 Setup", m, ICO_ERROR, MB_OK);
        return FALSE;
    }
    mkdir(Dest);
    for (i = 0; i < NFiles; i++) {
        char t[60];
        if (Files[i].Disk != disk) {
            disk = Files[i].Disk;
            if (!HaveDisk(disk)) { SetProgress(Pct, "Waiting for a disk..."); if (!InsertDisk(disk)) return FALSE; }
        }
        sprintf(t, "Copying %s...", Files[i].Name);
        SetProgress(Pct, t);
        if (!CopyOne(Files[i].Name, &done)) return FALSE;
    }
    SetProgress(92, "Setting up Apex Office 97...");
    sprintf(p, "%s\\OFFICE.INI", Dest);
    if ((f = fopen(p, "w")) != NULL) {
        fprintf(f, "; Apex Office 97's settings\n[Office]\nName=%s\nOrganization=%s\nProductID=%s\nComponents=", RegName, RegOrg, ProductId);
        for (i = 0; i < 7; i++) if (Comp[i]) fputc("WBSMAXO"[i], f);
        fprintf(f, "\nVersion=1.0\n");
        fclose(f);
    }
    sprintf(p, "%s\\APEX97.APP", Dest);
    if ((f = fopen(p, "w")) != NULL) { fprintf(f, "OFFICE97.EXE\n"); fclose(f); }
    sprintf(p, "%s\\APEXOFF.PTH", HomeDir);          /* (so Apex97 knows where it is) */
    if ((f = fopen(p, "w")) != NULL) { fprintf(f, "%s\n", Dest); fclose(f); }
    if (Comp[5]) { SetProgress(96, "Putting the sample documents in My Documents..."); Samples(); }
    {   /* each person's mail folder is made when they first start Apex Mail */
        sprintf(p, "%s\\MAIL", Dest); mkdir(p);
    }
    SetProgress(100, "Done.");
    WinDestroy(Prog); Prog = NULL;
    Billboard = -1;
    Invalidate(MkRect(0, 0, ScreenW, ScreenH));
    return TRUE;
}

static BOOL ReadInf(void)
{
    char p[96], line[80];
    FILE *f;
    sprintf(p, "%s\\SETUP.INF", Source);
    if (!(f = fopen(p, "r"))) return FALSE;
    while (fgets(line, sizeof(line), f) && NFiles < 24) {
        SFILE *s = &Files[NFiles];
        if (line[0] == ';' || line[0] == '[') continue;
        if (sscanf(line, "%d,%12[^,],%lu", &s->Disk, s->Name, &s->Size) == 3) { Total += s->Size; NFiles++; }
    }
    fclose(f);
    return NFiles > 0;
}

/* back to Apex97 (or to the prompt) */
static void Leave(BOOL Installed)
{
    char exe[100], user[32];
    SoundDone();
    CrashDone();
    if (FromApex97) {
        sprintf(exe, "%s\\APEX97.EXE", HomeDir);
        sprintf(user, "/USER:%s", User[0] ? User : "-");
        execl(exe, exe, "/BACK", user, NULL);
    }
    GfxText();
    printf(Installed ? "Apex Office 97 is installed. Start Apex97, then click Start, Programs, Apex Office 97.\n" : "Apex Office 97 Setup was cancelled.\n");
    exit(0);
}

int main(int argc, char **argv)
{
    char *s, path[100];
    int i, step = 0;
    WIN *desk;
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
    if (!ReadInf()) { printf("Apex Office 97 Setup can't find SETUP.INF. Run SETUP from Apex Office 97 Disk 1.\n"); return 1; }
    SettingsLoad();
    sprintf(path, "%s\\APEX97.RES", HomeDir);
    if (access(path, 0)) { printf("Apex Office 97 needs Apex97: install Apex97 first (Apex97 Disk 1, SETUP).\n"); return 1; }
    if (!User[0]) strcpy(User, Set.LastUser);
    strcpy(RegName, User);
    GfxForceVga = TRUE;                 /* (Setup runs on the standard VGA driver, whatever the card: it always works) */
    if (!GfxInit(640, 480)) { printf("Apex Office 97 Setup needs a VGA (or better) video card.\n"); return 1; }
    if (!ResLoad(path)) { GfxText(); printf("Apex Office 97 Setup can't read %s.\n", path); return 1; }
    ApplyScheme();
    SoundInit();
    MouseInit();
    WorkArea = MkRect(0, 0, ScreenW, ScreenH);
    sprintf(path, "%s\\OSETUPBG.SYS", Source);
    BigLoad(path, &Back);
    desk = WinCreate("", -1, 0, 0, ScreenW, ScreenH, WS_DESKTOP | WS_NOTASK);
    desk->Paint = BackPaint;
    DesktopWin = desk;
    WinShow(desk);
    Invalidate(MkRect(0, 0, ScreenW, ScreenH));
    Flush();
    CursorShow();
    CrashInit();
    /* the steps; Back and Change go back one */
    for (;;) {
        int r = R_NEXT;
        switch (step) {
        case 0: r = Welcome(); break;
        case 1: r = NameDialog(); break;
        case 2: r = ConfirmName(); break;
        case 3: r = KeyDialog(); break;
        case 4: r = FolderDialog(); break;
        case 5: r = TypeDialog(); if (r == R_NEXT && Kind != 1) { int k; for (k = 0; k < 7; k++) Comp[k] = Kind == 0 || k < 5; step++; } break;
        case 6: r = CustomDialog(); break;
        case 7:
            if (Install()) {
                SoundPlay(SND_START);
                MessageBox(NULL, "Apex Office 97 Setup", FromApex97 ? "Apex Office 97 Setup was completed successfully.\n\nClick OK to go back to Apex97. You'll find the programs on the Start menu, under Programs, Apex Office 97."
                                                                 : "Apex Office 97 Setup was completed successfully.", ICO_INFO, MB_OK);
                Leave(TRUE);
            }
            if (ConfirmExit()) Leave(FALSE);
            step = 5;
            continue;
        }
        if (r == R_EXIT) { if (ConfirmExit()) Leave(FALSE); continue; }
        if (r == R_BACK) { if (step == 6) step = 5; else if (step == 2) step = 1; else if (step > 0) step--; continue; }
        step++;
    }
}
