/*
 * explorer.c - My Computer, folders (Apex Explorer), the Garbage Bin and Find.
 */
#include "apps.h"
#include <direct.h>
#include <io.h>
#include <ctype.h>

#define MAXITEM 256
typedef struct {
    char Name[13];
    BYTE Icon, Dir, Drive;
    DWORD Size;
    WORD Date, Time;
    char Orig[48];          /* the Garbage Bin: where it came from */
} ITEM;

typedef struct {
    char Path[80];          /* "" My Computer; otherwise a folder */
    int Bin;                /* the Garbage Bin */
    ITEM Items[MAXITEM];
    int N, Sel, Top, View;  /* View: 0 large icons, 1 details */
    char Status[64];
} EXPL;

#define E(w) ((EXPL FAR *)(w)->Data)
enum { EX_OPEN = 1, EX_DELETE, EX_RENAME, EX_NEWFOLDER, EX_NEWTEXT, EX_PROPS, EX_CLOSE, EX_UP, EX_REFRESH,
       EX_LARGE, EX_DETAILS, EX_ABOUT, EX_RESTORE, EX_EMPTY, EX_SELALL };

static MENUITEM FileItems[] = {
    { "&Open", EX_OPEN, -1 }, { "-", 0, -1 }, { "New &Folder", EX_NEWFOLDER, -1 }, { "New &Text Document", EX_NEWTEXT, -1 }, { "-", 0, -1 },
    { "&Delete", EX_DELETE, -1 }, { "Rena&me", EX_RENAME, -1 }, { "P&roperties", EX_PROPS, -1 }, { "-", 0, -1 }, { "&Close", EX_CLOSE, -1 }, { NULL } };
static MENUITEM ViewItems[] = {
    { "Lar&ge Icons", EX_LARGE, -1, NULL, MF_RADIO }, { "&Details", EX_DETAILS, -1 }, { "-", 0, -1 },
    { "&Up One Level", EX_UP, -1 }, { "&Refresh", EX_REFRESH, -1 }, { NULL } };
static MENUITEM HelpItems[] = { { "&About Apex Explorer", EX_ABOUT, -1 }, { NULL } };
static MENU ExplMenu[] = { { "&File", FileItems }, { "&View", ViewItems }, { "&Help", HelpItems }, { NULL } };
static MENUITEM BinFile[] = { { "&Restore", EX_RESTORE, -1 }, { "&Delete", EX_DELETE, -1 }, { "-", 0, -1 },
    { "Empty Garbage &Bin", EX_EMPTY, -1 }, { "-", 0, -1 }, { "&Close", EX_CLOSE, -1 }, { NULL } };
static MENU BinMenu[] = { { "&File", BinFile }, { "&View", ViewItems }, { "&Help", HelpItems }, { NULL } };
static MENUITEM ItemPopup[] = { { "&Open", EX_OPEN, -1 }, { "-", 0, -1 }, { "&Delete", EX_DELETE, -1 }, { "Rena&me", EX_RENAME, -1 }, { "-", 0, -1 }, { "P&roperties", EX_PROPS, -1 }, { NULL } };
static MENUITEM BackPopup[] = { { "&View", 0, -1, NULL, MF_GREY }, { "-", 0, -1 }, { "&Refresh", EX_REFRESH, -1 }, { "-", 0, -1 },
    { "New &Folder", EX_NEWFOLDER, -1 }, { "New &Text Document", EX_NEWTEXT, -1 }, { NULL } };

/* ------------------------------------------------------------------ kinds of file */
const char *FileKind(const char *Name, int *Icon)
{
    const char *dot = strrchr(Name, '.');
    char ext[4] = "";
    if (dot && strlen(dot) <= 4) { strcpy(ext, dot + 1); strupr(ext); }
    if (!strcmp(ext, "TXT") || !strcmp(ext, "LOG") || !strcmp(ext, "DOC") && 0) { *Icon = ICO_TEXT; return "Text Document"; }
    if (!strcmp(ext, "INI") || !strcmp(ext, "CFG") || !strcmp(ext, "INF")) { *Icon = ICO_TEXT; return "Configuration Settings"; }
    if (!strcmp(ext, "EXE") || !strcmp(ext, "COM")) { *Icon = ICO_APP; return "Application"; }
    if (!strcmp(ext, "BAT")) { *Icon = ICO_BAT; return "Batch File"; }
    if (!strcmp(ext, "BMP")) { *Icon = ICO_IMAGE; return "Bitmap Image"; }
    if (!strcmp(ext, "WAV")) { *Icon = ICO_WAV; return "Wave Sound"; }
    if (!strcmp(ext, "SYS") || !strcmp(ext, "DLL") || !strcmp(ext, "RES")) { *Icon = ICO_SYSTEM; return "System File"; }
    if (!strcmp(ext, "AWD")) { *Icon = ICO_DOC; return "Apex Write Document"; }
    if (!strcmp(ext, "ABK")) { *Icon = ICO_DOC; return "Apex Books Worksheet"; }
    if (!strcmp(ext, "ASH")) { *Icon = ICO_DOC; return "Apex Show Presentation"; }
    if (!strcmp(ext, "ABS")) { *Icon = ICO_DOC; return "Apex Base Database"; }
    *Icon = ICO_DOC;
    if (ext[0]) { static char k[24]; sprintf(k, "%s File", ext); return k; }
    return "File";
}

static BOOL DriveThere(int d)
{
    union REGS r;
    if (d == 1) {       /* A: if the BIOS has a floppy drive */
        int86(0x11, &r, &r);
        return (r.x.ax & 1) != 0;
    }
    r.x.ax = 0x4409; r.h.bl = (BYTE)d;
    intdos(&r, &r);
    return !(r.x.cflag && r.x.ax == 0x0F);
}

/* ------------------------------------------------------------------ the Garbage Bin */
static char BinDir[80];
static const char *Bin(void)
{
    if (!BinDir[0]) { sprintf(BinDir, "%s\\GARBAGE", HomeDir); _mkdir(BinDir); }
    return BinDir;
}

BOOL BinHasItems(void)
{
    struct find_t f;
    char spec[96];
    sprintf(spec, "%s\\*.*", Bin());
    if (_dos_findfirst(spec, _A_NORMAL | _A_ARCH | _A_RDONLY, &f) == 0) do {
        if (stricmp(f.name, "INFO.TXT")) return TRUE;
    } while (_dos_findnext(&f) == 0);
    return FALSE;
}

BOOL BinDelete(const char *Path)
{
    char dest[96], name[16];
    FILE *f;
    long n = 0;
    if (toupper(Path[0]) != 'C') return remove(Path) == 0;        /* floppies: gone for good, as in Windows */
    do sprintf(name, "DG%06ld.%s", n++, strrchr(Path, '.') ? strrchr(Path, '.') + 1 : "");
    while (sprintf(dest, "%s\\%s", Bin(), name), access(dest, 0) == 0 && n < 30000);
    if (rename(Path, dest) != 0) return FALSE;
    sprintf(dest, "%s\\INFO.TXT", Bin());
    f = fopen(dest, "a");
    if (f) { fprintf(f, "%s|%s\n", name, Path); fclose(f); }
    Invalidate(MkRect(0, 0, 100, ScreenH));      /* the desktop's bin icon fills */
    return TRUE;
}

static void BinOrig(EXPL FAR *e)
{
    char path[96], line[140];
    FILE *f;
    int i;
    sprintf(path, "%s\\INFO.TXT", Bin());
    f = fopen(path, "r");
    if (!f) return;
    while (fgets(line, sizeof(line), f)) {
        char *bar = strchr(line, '|'), *nl = strchr(line, '\n');
        if (!bar) continue;
        *bar = 0;
        if (nl) *nl = 0;
        for (i = 0; i < e->N; i++) if (!stricmp(e->Items[i].Name, line)) _fstrncpy(e->Items[i].Orig, bar + 1, 47);
    }
    fclose(f);
}

/* ------------------------------------------------------------------ reading a folder */
static void Fill(WIN *w)
{
    EXPL FAR *e = E(w);
    struct find_t f;
    char spec[96], path[80];
    int pass;
    e->N = 0; e->Sel = -1; e->Top = 0;
    if (!e->Path[0]) {
        int d;
        for (d = 1; d <= 26 && e->N < 8; d++) {
            ITEM FAR *it;
            if (d == 2 || !DriveThere(d)) continue;
            it = &e->Items[e->N++];
            sprintf(spec, "%c:", 'A' + d - 1);
            _fstrcpy(it->Name, d == 1 ? "3\xBD Floppy (A:)" : spec);
            if (d != 1) { char t[13]; sprintf(t, "(%c:)", 'A' + d - 1); _fstrcpy(it->Name, t); }
            it->Icon = d == 1 ? ICO_FLOPPY : ICO_HARDDISK; it->Dir = 1; it->Drive = (BYTE)('A' + d - 1);
        }
        { ITEM FAR *it = &e->Items[e->N++]; _fstrcpy(it->Name, "Control Panel"); it->Icon = ICO_CPANEL; it->Dir = 2; it->Drive = 0; }
        sprintf(e->Status, "%d object(s)", e->N);
        return;
    }
    _fstrcpy(path, e->Path);
    sprintf(spec, "%s%s*.*", path, path[strlen(path) - 1] == '\\' ? "" : "\\");
    for (pass = 0; pass < 2; pass++) {
        if (_dos_findfirst(spec, _A_SUBDIR | _A_NORMAL | _A_ARCH | _A_RDONLY, &f) != 0) continue;
        do {
            ITEM FAR *it;
            int icon;
            BOOL dir = (f.attrib & _A_SUBDIR) != 0;
            if (f.name[0] == '.' || dir != (pass == 0) || e->N >= MAXITEM) continue;
            if (e->Bin && !stricmp(f.name, "INFO.TXT")) continue;
            it = &e->Items[e->N++];
            _fstrcpy(it->Name, f.name);
            it->Dir = (BYTE)dir; it->Size = f.size; it->Date = f.wr_date; it->Time = f.wr_time; it->Drive = 0; it->Orig[0] = 0;
            if (dir) icon = ICO_FOLDER; else FileKind(f.name, &icon);
            it->Icon = (BYTE)icon;
        } while (_dos_findnext(&f) == 0);
    }
    if (e->Bin) BinOrig(e);
    {
        struct diskfree_t d;
        DWORD total = 0;
        int i;
        for (i = 0; i < e->N; i++) total += e->Items[i].Size;
        if (_dos_getdiskfree(toupper(path[0]) - 'A' + 1, &d) == 0)
            sprintf(e->Status, "%d object(s)   %luKB    Free: %luKB", e->N, total / 1024,
                    (DWORD)d.avail_clusters * d.sectors_per_cluster * d.bytes_per_sector / 1024);
        else sprintf(e->Status, "%d object(s)", e->N);
    }
}

static void Title(WIN *w)
{
    EXPL FAR *e = E(w);
    char t[64];
    if (e->Bin) WinSetTitle(w, "Garbage Bin");
    else if (!e->Path[0]) WinSetTitle(w, "My Computer");
    else {
        _fstrcpy(t, e->Path);
        if (strlen(t) > 3) { char *s = strrchr(t, '\\'); WinSetTitle(w, s ? s + 1 : t); }
        else { t[2] = 0; { char u[16]; sprintf(u, "(%s)", t); WinSetTitle(w, u); } }
    }
    w->Icon = e->Bin ? ICO_BIN : !e->Path[0] ? ICO_COMPUTER : ICO_FOLDEROPEN;
}

static void Go(WIN *w, const char *Path)
{
    EXPL FAR *e = E(w);
    _fstrncpy(e->Path, Path, 79);
    Fill(w);
    Title(w);
    Invalidate(w->Client);
}

/* ------------------------------------------------------------------ drawing */
#define CELLW 76
#define CELLH 64
static RECT Area(WIN *w) { return MkRect(w->Client.x + 2, w->Client.y + 2, w->Client.w - 4, w->Client.h - 4 - 20); }
static int Cols(WIN *w) { RECT a = Area(w); return MAX((a.w - 16) / CELLW, 1); }
static int RowsShown(WIN *w) { RECT a = Area(w); return E(w)->View ? (a.h - 18) / 16 : MAX(a.h / CELLH, 1); }
static int TotalRows(WIN *w) { EXPL FAR *e = E(w); return e->View ? e->N : (e->N + Cols(w) - 1) / Cols(w); }

static void ItemRect(WIN *w, int i, RECT *r)
{
    EXPL FAR *e = E(w);
    RECT a = Area(w);
    if (e->View) *r = MkRect(a.x, a.y + 18 + (i - e->Top) * 16, a.w - 16, 16);
    else *r = MkRect(a.x + (i % Cols(w)) * CELLW, a.y + 4 + (i / Cols(w) - e->Top) * CELLH, CELLW, CELLH);
}

static void ExplPaint(WIN *w)
{
    EXPL FAR *e = E(w);
    RECT a = Area(w), keep = Clip, cl, sb;
    int i;
    char name[64];
    DrawSunken(RectInflate(a, 2), Sc.Window);
    if (RectAnd(&cl, &keep, &a)) {
        SetClip(cl);
        if (e->View) {      /* the column headings */
            static const char *heads[4] = { "Name", "Size", "Type", "Modified" };
            static const int xs[4] = { 0, 150, 220, 360 };
            int k;
            for (k = 0; k < 4; k++) {
                int x = a.x + xs[k], ww = k < 3 ? xs[k + 1] - xs[k] : a.w - xs[k];
                FillRect(x, a.y, ww, 17, Sc.Face); Bevel1(x, a.y, ww, 17, FALSE);
                DrawText(&FontUi, x + 4, a.y + 2, heads[k], Sc.Text);
            }
        }
        for (i = 0; i < e->N; i++) {
            ITEM FAR *it = &e->Items[i];
            RECT r;
            BOOL sel = i == e->Sel;
            _fstrcpy(name, e->Bin && it->Orig[0] ? (strrchr(it->Orig, '\\') ? strrchr(it->Orig, '\\') + 1 : it->Orig) : it->Name);
            ItemRect(w, i, &r);
            if (!RectOverlap(&r, &cl)) continue;
            if (e->View) {
                char t[32];
                const char *kind;
                int ic;
                DrawPic(&Icon16[it->Icon], r.x + 2, r.y);
                if (sel) FillRect(r.x + 20, r.y, TextWidth(&FontUi, name) + 4, 16, Sc.Highlight);
                DrawText(&FontUi, r.x + 22, r.y + 1, name, sel ? Sc.HighlightText : Sc.WindowText);
                if (!it->Dir) { sprintf(t, "%luKB", (it->Size + 1023) / 1024); DrawText(&FontUi, r.x + 214 - TextWidth(&FontUi, t), r.y + 1, t, Sc.WindowText); }
                kind = it->Dir == 1 ? (it->Drive ? "Disk" : "File Folder") : it->Dir == 2 ? "System Folder" : FileKind(name, &ic);
                DrawTextFit(&FontUi, r.x + 224, r.y + 1, kind, Sc.WindowText, 132);
                if (it->Date) {
                    int h = (it->Time >> 11) % 12;
                    sprintf(t, "%u/%u/%02u %u:%02u %s", (it->Date >> 5) & 15, it->Date & 31, (1980 + (it->Date >> 9)) % 100, h ? h : 12, (it->Time >> 5) & 63, (it->Time >> 11) < 12 ? "AM" : "PM");
                    DrawText(&FontUi, r.x + 364, r.y + 1, t, Sc.WindowText);
                }
            } else {
                int tw = TextWidth(&FontUi, name), tx;
                if (sel) DrawPicDim(&Icon32[it->Icon], r.x + (CELLW - 32) / 2, r.y + 2, Sc.Highlight);
                else DrawPic(&Icon32[it->Icon], r.x + (CELLW - 32) / 2, r.y + 2);
                if (tw > CELLW - 4) tw = CELLW - 4;
                tx = r.x + (CELLW - tw) / 2;
                if (sel) FillRect(tx - 2, r.y + 37, tw + 4, FontUi.Height + 1, Sc.Highlight);
                DrawTextFit(&FontUi, tx, r.y + 37, name, sel ? Sc.HighlightText : Sc.WindowText, CELLW - 4);
            }
        }
    }
    Clip = keep;
    sb = MkRect(a.x + a.w - 16, a.y + (e->View ? 17 : 0), 16, a.h - (e->View ? 17 : 0));
    if (TotalRows(w) > RowsShown(w)) DrawScrollbar(sb, TRUE, e->Top, TotalRows(w), RowsShown(w));
    /* the status bar */
    {
        RECT s = MkRect(w->Client.x, w->Client.y + w->Client.h - 20, w->Client.w, 20);
        FillRect(s.x, s.y, s.w, s.h, Sc.Face);
        Bevel1(s.x + 2, s.y + 2, s.w - 4, s.h - 3, TRUE);
        DrawText(&FontUi, s.x + 6, s.y + 4, e->Status, Sc.Text);
    }
}

static int HitItem(WIN *w, int x, int y)
{
    EXPL FAR *e = E(w);
    int i;
    for (i = 0; i < e->N; i++) {
        RECT r;
        ItemRect(w, i, &r);
        if (!e->View) r = MkRect(r.x + 4, r.y, CELLW - 8, CELLH - 10);
        if (RectHit(&r, x + w->Client.x, y + w->Client.y)) return i;
    }
    return -1;
}

static void Select(WIN *w, int i)
{
    EXPL FAR *e = E(w);
    int rows = RowsShown(w), row;
    if (i < 0 || i >= e->N) { e->Sel = -1; Invalidate(w->Client); return; }
    e->Sel = i;
    row = e->View ? i : i / Cols(w);
    if (row < e->Top) e->Top = row;
    if (row >= e->Top + rows) e->Top = row - rows + 1;
    Invalidate(w->Client);
}

/* ------------------------------------------------------------------ doing things */
static void FullPath(WIN *w, int i, char *out)
{
    EXPL FAR *e = E(w);
    char p[80], n[13];
    _fstrcpy(p, e->Path); _fstrcpy(n, e->Items[i].Name);
    sprintf(out, "%s%s%s", p, p[strlen(p) - 1] == '\\' ? "" : "\\", n);
}

static void OpenItem(WIN *w, int i)
{
    EXPL FAR *e = E(w);
    char path[96];
    if (i < 0) return;
    if (!e->Path[0]) {
        if (e->Items[i].Dir == 2) { OpenControlPanel(); return; }
        sprintf(path, "%c:\\", e->Items[i].Drive);
        {
            struct diskfree_t d;
            CursorSet(CUR_WAIT);
            if (_dos_getdiskfree(e->Items[i].Drive - 'A' + 1, &d) != 0) {
                char m[80];
                SetDefaultCursor(CUR_ARROW);
                sprintf(m, "%c:\\ is not accessible.\n\nThe device is not ready.", e->Items[i].Drive);
                MessageBox(w, path, m, ICO_ERROR, MB_OK);
                return;
            }
            SetDefaultCursor(CUR_ARROW);
        }
        Go(w, path);
        return;
    }
    FullPath(w, i, path);
    if (e->Bin) { MessageBox(w, "Garbage Bin", "To use this file, restore it first (File, Restore).", ICO_INFO, MB_OK); return; }
    if (e->Items[i].Dir) { Go(w, path); return; }
    OpenFile(path);
}

static void Up(WIN *w)
{
    EXPL FAR *e = E(w);
    char p[80], *s;
    if (!e->Path[0] || e->Bin) return;
    _fstrcpy(p, e->Path);
    if (strlen(p) <= 3) { Go(w, ""); return; }
    s = strrchr(p, '\\');
    if (s == p + 2) s[1] = 0; else *s = 0;
    Go(w, p);
}

static void Delete(WIN *w)
{
    EXPL FAR *e = E(w);
    char path[96], m[160], name[13];
    if (e->Sel < 0 || !e->Path[0]) return;
    _fstrcpy(name, e->Items[e->Sel].Name);
    FullPath(w, e->Sel, path);
    if (e->Bin) {
        sprintf(m, "Are you sure you want to delete '%s' for good?", name);
        if (MessageBox(w, "Confirm File Delete", m, ICO_WARN, MB_YESNO) != ID_YES) return;
        remove(path);
    } else if (e->Items[e->Sel].Dir) {
        sprintf(m, "Are you sure you want to remove the folder '%s'?", name);
        if (MessageBox(w, "Confirm Folder Delete", m, ICO_WARN, MB_YESNO) != ID_YES) return;
        if (rmdir(path) != 0) { MessageBox(w, "Error Deleting Folder", "Apex97 can only remove folders that are empty.\n\nDelete the files in it first.", ICO_ERROR, MB_OK); return; }
    } else {
        sprintf(m, toupper(path[0]) == 'C' ? "Are you sure you want to send '%s' to the Garbage Bin?" : "Are you sure you want to delete '%s'?", name);
        if (MessageBox(w, "Confirm File Delete", m, ICO_WARN, MB_YESNO) != ID_YES) return;
        if (!BinDelete(path)) { MessageBox(w, "Error Deleting File", "The file couldn't be deleted. It may be read-only or in use.", ICO_ERROR, MB_OK); return; }
    }
    Fill(w);
    Invalidate(w->Client);
}

static void Restore(WIN *w)
{
    EXPL FAR *e = E(w);
    char from[96], to[48];
    if (!e->Bin || e->Sel < 0) return;
    FullPath(w, e->Sel, from);
    _fstrcpy(to, e->Items[e->Sel].Orig);
    if (!to[0] || rename(from, to) != 0) { MessageBox(w, "Garbage Bin", "The file couldn't be put back where it was.", ICO_ERROR, MB_OK); return; }
    Fill(w);
    Invalidate(w->Client);
    Invalidate(MkRect(0, 0, 100, ScreenH));
}

static void Empty(WIN *w)
{
    struct find_t f;
    char spec[96], p[96];
    if (MessageBox(w, "Confirm Delete", "Are you sure you want to delete everything in the Garbage Bin?", ICO_WARN, MB_YESNO) != ID_YES) return;
    sprintf(spec, "%s\\*.*", Bin());
    if (_dos_findfirst(spec, _A_NORMAL | _A_ARCH | _A_RDONLY, &f) == 0) do {
        sprintf(p, "%s\\%s", Bin(), f.name);
        remove(p);
    } while (_dos_findnext(&f) == 0);
    SoundPlay(SND_EMPTYBIN);
    Fill(w);
    Invalidate(w->Client);
    Invalidate(MkRect(0, 0, 100, ScreenH));
}

static void Props(WIN *w)
{
    EXPL FAR *e = E(w);
    char m[240], name[13], path[96];
    const char *kind;
    int ic;
    if (e->Sel < 0) {
        if (!e->Path[0]) { OpenApplet(CPL_SYSTEM); return; }
        sprintf(m, "%s", e->Status);
        MessageBox(w, "Properties", m, ICO_FOLDER, MB_OK);
        return;
    }
    _fstrcpy(name, e->Items[e->Sel].Name);
    if (!e->Path[0]) {
        struct diskfree_t d;
        if (e->Items[e->Sel].Dir == 2) { OpenControlPanel(); return; }
        if (_dos_getdiskfree(e->Items[e->Sel].Drive - 'A' + 1, &d) == 0) {
            DWORD c = (DWORD)d.sectors_per_cluster * d.bytes_per_sector;
            sprintf(m, "%s\n\nUsed space:  %lu KB\nFree space:  %lu KB\nCapacity:     %lu KB", name, (DWORD)(d.total_clusters - d.avail_clusters) * c / 1024,
                    (DWORD)d.avail_clusters * c / 1024, (DWORD)d.total_clusters * c / 1024);
        } else strcpy(m, "The disk isn't ready.");
        MessageBox(w, "Properties", m, e->Items[e->Sel].Icon, MB_OK);
        return;
    }
    FullPath(w, e->Sel, path);
    kind = e->Items[e->Sel].Dir ? "File Folder" : FileKind(name, &ic);
    sprintf(m, "%s\n\nType:      %s\nLocation:  %s\nSize:        %lu bytes", name, kind, path, e->Items[e->Sel].Size);
    MessageBox(w, "Properties", m, e->Items[e->Sel].Icon, MB_OK);
}

static void ExplCommand(WIN *w, int Id)
{
    EXPL FAR *e = E(w);
    char buf[64], p[96];
    switch (Id) {
    case EX_OPEN: OpenItem(w, e->Sel); break;
    case EX_DELETE: Delete(w); break;
    case EX_RENAME:
        if (e->Sel < 0 || !e->Path[0] || e->Bin) break;
        _fstrcpy(buf, e->Items[e->Sel].Name);
        if (InputBox(w, "Rename", "New name:", buf, 13)) {
            char to[96];
            FullPath(w, e->Sel, p);
            _fstrcpy(to, e->Path);
            sprintf(to + strlen(to), "%s%s", to[strlen(to) - 1] == '\\' ? "" : "\\", buf);
            if (rename(p, to) != 0) MessageBox(w, "Error Renaming File", "The file couldn't be renamed. Names can have up to 8 letters, a dot and 3 more.", ICO_ERROR, MB_OK);
            Fill(w); Invalidate(w->Client);
        }
        break;
    case EX_NEWFOLDER: case EX_NEWTEXT:
        if (!e->Path[0] || e->Bin) break;
        strcpy(buf, Id == EX_NEWFOLDER ? "NEWFOLDR" : "NEWTEXT.TXT");
        if (InputBox(w, Id == EX_NEWFOLDER ? "New Folder" : "New Text Document", "Name:", buf, 13)) {
            _fstrcpy(p, e->Path);
            sprintf(p + strlen(p), "%s%s", p[strlen(p) - 1] == '\\' ? "" : "\\", buf);
            if (Id == EX_NEWFOLDER) { if (_mkdir(p) != 0) MessageBox(w, "New Folder", "The folder couldn't be made.", ICO_ERROR, MB_OK); }
            else { FILE *f = fopen(p, "wb"); if (f) fclose(f); else MessageBox(w, "New Text Document", "The file couldn't be made.", ICO_ERROR, MB_OK); }
            Fill(w); Invalidate(w->Client);
        }
        break;
    case EX_PROPS: Props(w); break;
    case EX_CLOSE: WinClose(w); break;
    case EX_UP: Up(w); break;
    case EX_REFRESH: Fill(w); Invalidate(w->Client); break;
    case EX_LARGE: case EX_DETAILS:
        e->View = Id == EX_DETAILS; e->Top = 0;
        ViewItems[0].Flags = e->View ? 0 : MF_RADIO; ViewItems[1].Flags = e->View ? MF_RADIO : 0;
        Invalidate(w->Client);
        break;
    case EX_ABOUT: OpenAbout(w, "Apex Explorer", ICO_EXPLORER); break;
    case EX_RESTORE: Restore(w); break;
    case EX_EMPTY: Empty(w); break;
    }
}

static void ExplMouse(WIN *w, int Ev, int x, int y)
{
    EXPL FAR *e = E(w);
    RECT a = Area(w), sb = MkRect(a.x + a.w - 16, a.y + (e->View ? 17 : 0), 16, a.h - (e->View ? 17 : 0));
    int i;
    if ((Ev == M_DOWN || Ev == M_DBL) && TotalRows(w) > RowsShown(w) && RectHit(&sb, x + w->Client.x, y + w->Client.y)) {
        int h = ScrollbarHit(sb, TRUE, x + w->Client.x, y + w->Client.y, e->Top, TotalRows(w), RowsShown(w)), max = TotalRows(w) - RowsShown(w);
        if (h == -1) e->Top--; else if (h == 1) e->Top++; else if (h == -2) e->Top -= RowsShown(w); else if (h == 2) e->Top += RowsShown(w);
        if (e->Top > max) e->Top = max;
        if (e->Top < 0) e->Top = 0;
        Invalidate(w->Client);
        return;
    }
    if (Ev == M_DOWN || Ev == M_RDOWN || Ev == M_DBL) {
        i = HitItem(w, x, y);
        if (i != e->Sel) Select(w, i);
        if (Ev == M_DBL && i >= 0) OpenItem(w, i);
        if (Ev == M_RDOWN) PopupMenu(w, i >= 0 ? (e->Bin ? BinFile : ItemPopup) : BackPopup, MouseX, MouseY, 0);
    }
}

static BOOL ExplKey(WIN *w, int k)
{
    EXPL FAR *e = E(w);
    int step = e->View ? 1 : Cols(w);
    switch (k) {
    case K_ENTER: OpenItem(w, e->Sel); return TRUE;
    case K_BACK: Up(w); return TRUE;
    case K_DEL: Delete(w); return TRUE;
    case K_F2: ExplCommand(w, EX_RENAME); return TRUE;
    case K_F5: ExplCommand(w, EX_REFRESH); return TRUE;
    case K_RIGHT: if (!e->View) { Select(w, MIN(e->Sel + 1, e->N - 1)); return TRUE; } break;
    case K_LEFT: if (!e->View) { Select(w, MAX(e->Sel - 1, 0)); return TRUE; } break;
    case K_DOWN: Select(w, e->Sel < 0 ? 0 : MIN(e->Sel + step, e->N - 1)); return TRUE;
    case K_UP: Select(w, MAX(e->Sel - step, 0)); return TRUE;
    case K_HOME: Select(w, 0); return TRUE;
    case K_END: Select(w, e->N - 1); return TRUE;
    }
    return FALSE;
}

static void ExplDestroy(WIN *w) { _ffree(w->Data); }

static WIN *NewExplorer(const char *Path, int Bin_)
{
    WIN *w;
    EXPL FAR *e;
    static int cascade;
    w = WinCreate("", ICO_FOLDEROPEN, 60 + cascade * 24, 30 + cascade * 24, 470, 320, WS_NORMAL);
    cascade = (cascade + 1) % 6;
    if (!w) return NULL;
    e = (EXPL FAR *)_fmalloc(sizeof(EXPL));
    if (!e) { free(w); MessageBox(NULL, "Apex Explorer", "There isn't enough memory to open another window.\n\nClose a window and try again.", ICO_ERROR, MB_OK); return NULL; }
    _fmemset(e, 0, sizeof(EXPL));
    w->Data = e;
    e->Bin = Bin_;
    w->Menu = Bin_ ? BinMenu : ExplMenu;
    w->MinW = 220; w->MinH = 150;
    w->Paint = ExplPaint; w->Mouse = ExplMouse; w->Key = ExplKey; w->Command = ExplCommand; w->Destroy = ExplDestroy;
    w->Resized = InvalidateWin;
    WinLayout(w);
    CursorSet(CUR_WAIT);
    Go(w, Bin_ ? Bin() : Path);
    SetDefaultCursor(CUR_ARROW);
    WinShow(w);
    return w;
}

void OpenExplorer(const char *Path) { NewExplorer(Path ? Path : "", 0); }
void OpenBin(void) { NewExplorer(Bin(), 1); }

/* ------------------------------------------------------------------ Find */
typedef struct { char *Found[100]; int N; } FINDDATA;
#define F(w) ((FINDDATA *)(w)->Data)

static BOOL Match(const char *Pat, const char *Name)
{
    /* a part of the name, or a wildcard like *.TXT */
    char p[16], n[16];
    strncpy(p, Pat, 15); p[15] = 0; strupr(p);
    strncpy(n, Name, 15); n[15] = 0; strupr(n);
    if (p[0] == '*' && p[1] == '.') { const char *d = strrchr(n, '.'); return !strcmp(p, "*.*") || (d && !strcmp(d + 1, p + 2)); }
    return strstr(n, p) != NULL;
}

static void Search(WIN *w, const char *Dir, const char *Pat, int Depth)
{
    struct find_t f;
    char spec[96], sub[96];
    FINDDATA *d = F(w);
    if (Depth > 8 || d->N >= 100) return;
    sprintf(spec, "%s%s*.*", Dir, Dir[strlen(Dir) - 1] == '\\' ? "" : "\\");
    if (_dos_findfirst(spec, _A_SUBDIR | _A_NORMAL | _A_ARCH | _A_RDONLY, &f) != 0) return;
    do {
        if (f.name[0] == '.') continue;
        sprintf(sub, "%s%s%s", Dir, Dir[strlen(Dir) - 1] == '\\' ? "" : "\\", f.name);
        if (Match(Pat, f.name) && d->N < 100) d->Found[d->N++] = strdup(sub);
        if (f.attrib & _A_SUBDIR) Search(w, sub, Pat, Depth + 1);     /* each listing keeps its place in its own find_t */
    } while (_dos_findnext(&f) == 0);
}

static void FindCommand(WIN *w, int Id)
{
    FINDDATA *d = F(w);
    CTRL *list = FindCtrl(w, 30);
    int i;
    if (Id == 10) {
        CTRL *name = FindCtrl(w, 11), *in = FindCtrl(w, 12);
        char status[40];
        if (!name->Buf[0]) return;
        for (i = 0; i < d->N; i++) free(d->Found[i]);
        d->N = 0;
        SetDefaultCursor(CUR_WAIT);
        Search(w, in->Buf[0] ? in->Buf : "C:\\", name->Buf, 0);
        SetDefaultCursor(CUR_ARROW);
        list->Items = (const char **)d->Found; list->Count = d->N; list->Value = -1; list->Top = 0;
        sprintf(status, "%d file(s) found", d->N);
        CtrlSetText(w, 31, status);
        CtrlInvalidate(w, list);
    }
    if (Id == 10030 && list->Value >= 0) OpenFile(d->Found[list->Value]);
    if (Id == ID_CANCEL) WinClose(w);
}

static void FindDestroy(WIN *w)
{
    FINDDATA *d = F(w);
    int i;
    for (i = 0; i < d->N; i++) free(d->Found[i]);
    free(d);
}

void OpenFind(void)
{
    WIN *w = WinCreate("Find: All Files", ICO_FIND, 80, 60, 460, 330, WS_CAPTION | WS_CLOSEBOX | WS_MINBOX | WS_DIALOG);
    if (!w) return;
    w->Data = calloc(1, sizeof(FINDDATA));
    if (!w->Data) { free(w); return; }
    w->Command = FindCommand; w->Destroy = FindDestroy;
    AddCtrl(w, CT_LABEL, 0, 12, 14, 70, 16, "&Named:");
    AddCtrl(w, CT_EDIT, 11, 84, 10, 240, 22, "");
    AddCtrl(w, CT_LABEL, 0, 12, 44, 70, 16, "&Look in:");
    AddCtrl(w, CT_EDIT, 12, 84, 40, 240, 22, "C:\\");
    AddCtrl(w, CT_BUTTON, 10, 344, 10, 92, 23, "F&ind Now")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, ID_CANCEL, 344, 40, 92, 23, "Close");
    AddCtrl(w, CT_LIST, 30, 10, 76, 428, 192, "");
    AddCtrl(w, CT_LABEL, 31, 12, 274, 300, 16, "Type part of a file name (or *.TXT), then Find Now.");
    w->Focus = 1;
    WinShow(w);
}

/* ------------------------------------------------------------------ opening a file by its kind */
void OpenFile(const char *Path)
{
    const char *dot = strrchr(Path, '.');
    char ext[4] = "";
    struct find_t f;
    if (_dos_findfirst(Path, _A_SUBDIR | _A_NORMAL | _A_ARCH | _A_RDONLY, &f) == 0 && (f.attrib & _A_SUBDIR)) { OpenExplorer(Path); return; }
    if (dot && strlen(dot) <= 4) { strcpy(ext, dot + 1); strupr(ext); }
    if (!strcmp(ext, "TXT") || !strcmp(ext, "INI") || !strcmp(ext, "LOG") || !strcmp(ext, "CFG") || !strcmp(ext, "INF") || !strcmp(ext, "BAT") && 0) { RecentAdd(Path); OpenNotepad(Path); return; }
    if (!strcmp(ext, "BMP")) { RecentAdd(Path); OpenPaint(Path); return; }
    if (!strcmp(ext, "WAV")) { RecentAdd(Path); OpenMediaPlayer(Path); return; }
    if (!strcmp(ext, "EXE") || !strcmp(ext, "COM") || !strcmp(ext, "BAT")) { RunProgram(Path); return; }
    if (!strcmp(ext, "AWD") || !strcmp(ext, "ABK") || !strcmp(ext, "ASH") || !strcmp(ext, "ABS")) { RecentAdd(Path); OpenOffice(Path); return; }
    {
        char m[160];
        sprintf(m, "Apex97 doesn't know which program opens '%s'.\n\nOpen it in Notepad?", strrchr(Path, '\\') ? strrchr(Path, '\\') + 1 : Path);
        if (MessageBox(NULL, "Open With", m, ICO_QUESTION, MB_YESNO) == ID_YES) OpenNotepad(Path);
    }
}
