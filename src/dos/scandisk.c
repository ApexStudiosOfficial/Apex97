/*
 * SCANDISK - Apex ScanDisk: checks a FAT12, FAT16 or FAT32 drive and fixes what it can (APEX-DOS).
 *
 *   SCANDISK [drive:] [/AUTOFIX] [/CHECKONLY] [/SURFACE] [/NOSURFACE] [/SETUP]
 *     /AUTOFIX    fixes problems without asking
 *     /CHECKONLY  only looks, fixes nothing
 *     /SURFACE    also reads every cluster of the disk (the surface scan) without asking
 *     /NOSURFACE  doesn't offer the surface scan
 *     /SETUP      as Apex97 Setup runs it: checks, no surface scan, goes on by itself if all is well
 *
 * It checks, in turn: the media descriptor; that the copies of the file allocation table agree; the
 * directories (names, where files start, chains that run into free or bad clusters, files whose size
 * doesn't match their clusters, clusters two files share); then the free space, for clusters marked as
 * used that no file owns ("lost clusters"); and, if asked, the surface.
 *
 * Exit code: 0 no problems, 1 problems left as they were, 2 problems fixed, 3 couldn't check the drive.
 *
 * Disk access goes through DOS's FAT32-aware absolute read and write (INT 21h, AX=7305h), which APEX-DOS
 * has for every drive. Written for APEX-DOS; GPL v2 or later, like the rest of APEX-DOS.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <dos.h>
#include <i86.h>
#include <conio.h>
#include <malloc.h>
#include <bios.h>

#define FAR __far

typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef unsigned long DWORD;

/* ------------------------------------------------------------------ the screen (80 x 25 text, straight to video memory) */
#define BLUE_BG   0x17          /* grey on blue: the page */
#define BLUE_HI   0x1F          /* white on blue */
#define BLUE_YEL  0x1E
#define BAR       0x70          /* black on grey: the title bar and the dialog boxes */
#define BAR_HI    0x7F
#define BTN       0x2F          /* white on green... */
static WORD FAR *Vid;

static void Put(int x, int y, const char *s, BYTE a)
{
    WORD FAR *p = Vid + y * 80 + x;
    while (*s && x++ < 80) *p++ = (WORD)((BYTE)*s++ | (a << 8));
}
static void Fill(int x, int y, int w, int h, char c, BYTE a)
{
    int i, j;
    for (j = 0; j < h; j++) for (i = 0; i < w; i++) Vid[(y + j) * 80 + x + i] = (WORD)((BYTE)c | (a << 8));
}
static void Center(int y, const char *s, BYTE a) { Put((80 - (int)strlen(s)) / 2, y, s, a); }
static void Cursor(int on)
{
    union REGS r;
    r.h.ah = 1; r.x.cx = on ? 0x0607 : 0x2000;
    int86(0x10, &r, &r);
}
static int Key(void)
{
    union REGS r;
    r.h.ah = 0;
    int86(0x16, &r, &r);
    return r.h.al ? r.h.al : 0x100 | r.h.ah;
}
static int KeyReady(void) { return _bios_keybrd(_KEYBRD_READY) != 0; }

/* a box with a shadow, Windows 95 ScanDisk style */
static void Box(int x, int y, int w, int h, const char *Title)
{
    int j;
    Fill(x, y, w, h, ' ', BAR);
    Fill(x + 1, y, w - 2, 1, '\xC4', BAR); Fill(x + 1, y + h - 1, w - 2, 1, '\xC4', BAR);
    for (j = 1; j < h - 1; j++) { Put(x, y + j, "\xB3", BAR); Put(x + w - 1, y + j, "\xB3", BAR); }
    Put(x, y, "\xDA", BAR); Put(x + w - 1, y, "\xBF", BAR); Put(x, y + h - 1, "\xC0", BAR); Put(x + w - 1, y + h - 1, "\xD9", BAR);
    if (Title) { char t[80]; sprintf(t, " %s ", Title); Put(x + (w - (int)strlen(t)) / 2, y, t, BAR); }
    for (j = 1; j <= h; j++) { Vid[(y + j) * 80 + x + w] = (Vid[(y + j) * 80 + x + w] & 0x00FF) | 0x0800; Vid[(y + j) * 80 + x + w + 1] = (Vid[(y + j) * 80 + x + w + 1] & 0x00FF) | 0x0800; }
    for (j = 2; j < w + 2; j++) Vid[(y + h) * 80 + x + j] = (Vid[(y + h) * 80 + x + j] & 0x00FF) | 0x0800;
}

/* a message with buttons; Left/Right or Tab choose, Enter presses; returns the button's index */
static int Ask(const char *Title, const char *Text, const char * const *Buttons, int N, int Default)
{
    static WORD save[80 * 25];
    int lines = 1, w = 0, cur = 0, x, y, bw = 0, i, sel = Default;
    const char *s;
    char line[80];
    _fmemcpy((WORD FAR *)save, Vid, sizeof(save));
    for (s = Text; *s; s++) { if (*s == '\n') { lines++; if (cur > w) w = cur; cur = 0; } else cur++; }
    if (cur > w) w = cur;
    for (i = 0; i < N; i++) bw += (int)strlen(Buttons[i]) + 6;
    if (bw > w) w = bw;
    w += 6; x = (80 - w) / 2; y = 14 - lines / 2;     /* below the list of checks */
    if (y + lines + 7 > 24) y = 24 - lines - 7;
    Box(x, y, w, lines + 6, Title);
    for (i = 0, s = Text; i < lines; i++) {
        const char *e = strchr(s, '\n');
        int n = e ? (int)(e - s) : (int)strlen(s);
        memcpy(line, s, n); line[n] = 0;
        Put(x + 3, y + 2 + i, line, BAR);
        s = e ? e + 1 : s + n;
    }
    for (;;) {
        int bx = x + (w - bw) / 2 + 1, k;
        for (i = 0; i < N; i++) {
            char b[40];
            sprintf(b, "< %s >", Buttons[i]);
            Put(bx, y + lines + 3, b, i == sel ? 0x1F : BAR);           /* the chosen one: white on blue */
            bx += (int)strlen(b) + 2;
        }
        k = Key();
        if (k == 13) break;
        if (k == 27) { sel = N - 1; break; }
        if (k == 9 || k == 0x14D) sel = (sel + 1) % N;
        if (k == 0x10F || k == 0x14B) sel = (sel + N - 1) % N;
        for (i = 0; i < N; i++) if (toupper(k) == toupper(Buttons[i][0])) { sel = i; goto done; }
    }
done:
    _fmemcpy(Vid, (WORD FAR *)save, sizeof(save));
    return sel;
}

/* ------------------------------------------------------------------ the disk */
static int Drive;                       /* 1 = A: */
static WORD SecSize, SecPerClu, Reserved, RootEnts, FatType;
static BYTE NFats, Media;
static DWORD TotalSec, FatSec, RootSec, RootStart, DataStart, MaxClu, RootClu, CluBytes;
static int Fix = 0, CheckOnly = 0, SetupMode = 0, Surface = -1;
static unsigned Problems, Fixed;

#pragma pack(1)
typedef struct { DWORD Start; WORD Count; void FAR *Buf; } DISKIO;
#pragma pack()

static int Io(DWORD Lba, WORD Count, void FAR *Buf, int Write)
{
    static DISKIO p;
    union REGS r;
    struct SREGS s;
    p.Start = Lba; p.Count = Count; p.Buf = Buf;
    segread(&s);
    r.x.ax = 0x7305; r.x.cx = 0xFFFF; r.h.dl = (BYTE)Drive; r.x.si = Write ? 1 : 0;
    s.ds = FP_SEG((void FAR *)&p); r.x.bx = FP_OFF((void FAR *)&p);
    int86x(0x21, &r, &r, &s);
    return !r.x.cflag;
}

/* the FAT, a sector at a time, with a small cache; changes go to every copy */
#define NCACHE 8
static BYTE FAR *CacheBuf[NCACHE];
static DWORD CacheSec[NCACHE];
static BYTE CacheDirty[NCACHE];
static unsigned CacheAge[NCACHE], Clock;

static BYTE FAR *FatSector(DWORD s)
{
    int i, old = 0;
    for (i = 0; i < NCACHE; i++) if (CacheSec[i] == s) { CacheAge[i] = ++Clock; return CacheBuf[i]; }
    for (i = 1; i < NCACHE; i++) if (CacheAge[i] < CacheAge[old]) old = i;
    if (CacheDirty[old]) {
        int k;
        for (k = 0; k < NFats; k++) Io(Reserved + k * FatSec + CacheSec[old], 1, CacheBuf[old], 1);
        CacheDirty[old] = 0;
    }
    CacheSec[old] = s; CacheAge[old] = ++Clock;
    if (!Io(Reserved + s, 1, CacheBuf[old], 0)) _fmemset(CacheBuf[old], 0, SecSize);
    return CacheBuf[old];
}
static void FatFlush(void)
{
    int i, k;
    for (i = 0; i < NCACHE; i++) if (CacheDirty[i]) {
        for (k = 0; k < NFats; k++) Io(Reserved + k * FatSec + CacheSec[i], 1, CacheBuf[i], 1);
        CacheDirty[i] = 0;
    }
}
static void Dirty(DWORD s) { int i; for (i = 0; i < NCACHE; i++) if (CacheSec[i] == s) CacheDirty[i] = 1; }

static DWORD FatGet(DWORD c)
{
    if (FatType == 12) {
        DWORD o = c + c / 2;
        WORD v = FatSector(o / SecSize)[(WORD)(o % SecSize)];
        v |= (WORD)FatSector((o + 1) / SecSize)[(WORD)((o + 1) % SecSize)] << 8;
        return (c & 1) ? v >> 4 : v & 0xFFF;
    }
    if (FatType == 16) {
        BYTE FAR *p = FatSector(c * 2 / SecSize) + (WORD)(c * 2 % SecSize);
        return p[0] | ((WORD)p[1] << 8);
    }
    {
        BYTE FAR *p = FatSector(c * 4 / SecSize) + (WORD)(c * 4 % SecSize);
        return (p[0] | ((DWORD)p[1] << 8) | ((DWORD)p[2] << 16) | ((DWORD)p[3] << 24)) & 0x0FFFFFFFUL;
    }
}
static void FatSet(DWORD c, DWORD v)
{
    if (FatType == 12) {
        DWORD o = c + c / 2;
        BYTE FAR *a = FatSector(o / SecSize) + (WORD)(o % SecSize);
        if (c & 1) *a = (BYTE)((*a & 0x0F) | ((v & 0x0F) << 4)); else *a = (BYTE)v;
        Dirty(o / SecSize);
        a = FatSector((o + 1) / SecSize) + (WORD)((o + 1) % SecSize);
        if (c & 1) *a = (BYTE)(v >> 4); else *a = (BYTE)((*a & 0xF0) | ((v >> 8) & 0x0F));
        Dirty((o + 1) / SecSize);
    } else if (FatType == 16) {
        BYTE FAR *p = FatSector(c * 2 / SecSize) + (WORD)(c * 2 % SecSize);
        p[0] = (BYTE)v; p[1] = (BYTE)(v >> 8);
        Dirty(c * 2 / SecSize);
    } else {
        BYTE FAR *p = FatSector(c * 4 / SecSize) + (WORD)(c * 4 % SecSize);
        p[0] = (BYTE)v; p[1] = (BYTE)(v >> 8); p[2] = (BYTE)(v >> 16); p[3] = (BYTE)((p[3] & 0xF0) | ((v >> 24) & 0x0F));
        Dirty(c * 4 / SecSize);
    }
}
static DWORD EndMark(void) { return FatType == 12 ? 0xFFF : FatType == 16 ? 0xFFFF : 0x0FFFFFFFUL; }
static int IsEnd(DWORD v) { return v >= (FatType == 12 ? 0xFF8UL : FatType == 16 ? 0xFFF8UL : 0x0FFFFFF8UL); }
static int IsBad(DWORD v) { return v == (FatType == 12 ? 0xFF7UL : FatType == 16 ? 0xFFF7UL : 0x0FFFFFF7UL); }
static int InRange(DWORD c) { return c >= 2 && c <= MaxClu + 1; }

/* which clusters the files and folders own: a bit each */
static BYTE __huge *Owned;
static int Mark(DWORD c)                /* TRUE if it was free to take */
{
    BYTE __huge *b = Owned + (c >> 3);
    BYTE m = (BYTE)(1 << (c & 7));
    if (*b & m) return 0;
    *b |= m;
    return 1;
}
static int IsMarked(DWORD c) { return (Owned[c >> 3] >> (c & 7)) & 1; }

static DWORD CluLba(DWORD c) { return DataStart + (c - 2) * SecPerClu; }

/* ------------------------------------------------------------------ the checking screen */
static const char *Steps[] = { "Media descriptor", "File allocation tables", "Directory structure", "File system", "Free space", "Surface scan" };
static int StepState[6];                /* 0 to do, 1 doing, 2 done, 3 skipped */
static char DriveName[3] = "C:";

static void DrawSteps(void)
{
    int i;
    for (i = 0; i < 6; i++) {
        const char *mark = StepState[i] == 2 ? " \xFB " : StepState[i] == 1 ? " \xAF " : StepState[i] == 3 ? " - " : "   ";
        Put(14, 7 + i, mark, BLUE_HI);
        Put(18, 7 + i, Steps[i], StepState[i] == 1 ? BLUE_HI : BLUE_BG);
    }
}
static void Progress(DWORD Done, DWORD Total)
{
    int w = 50, n = Total ? (int)(Done * w / Total) : w, pct = Total ? (int)(Done * 100 / Total) : 100;
    char t[8];
    if (n > w) n = w;
    Fill(15, 17, n, 1, '\xDB', BLUE_YEL);
    Fill(15 + n, 17, w - n, 1, '\xB0', BLUE_BG);
    sprintf(t, "%3d%%", pct > 100 ? 100 : pct);
    Put(67, 17, t, BLUE_HI);
}
static void Status(const char *s) { Fill(0, 24, 80, 1, ' ', BAR); Put(1, 24, s, BAR); }

static void Screen(void)
{
    char t[80];
    Fill(0, 0, 80, 25, ' ', BLUE_BG);
    Fill(0, 0, 80, 1, ' ', BAR);
    Center(0, "Apex ScanDisk", BAR);
    sprintf(t, "ScanDisk is now checking the following areas of drive %s", DriveName);
    Put(10, 4, t, BLUE_HI);
    DrawSteps();
    Fill(14, 16, 52, 3, ' ', BLUE_BG);
    Status("Esc=Stop");
}

static int Stopped(void)
{
    static const char * const yn[] = { "Yes", "No" };
    if (!KeyReady()) return 0;
    if (Key() != 27) return 0;
    return Ask("Apex ScanDisk", "Do you want to stop checking this drive?", yn, 2, 1) == 0;
}

/* a problem found: asks (or not) whether to fix it */
static int Problem(const char *Text)
{
    static const char * const fs[] = { "Fix It", "Don't Fix" };
    Problems++;
    if (CheckOnly) return 0;
    if (Fix) return 1;
    return Ask("Problem Found", Text, fs, 2, 0) == 0;
}

/* ------------------------------------------------------------------ the checks */
static int ReadBoot(void)
{
    static BYTE b[4096];
    DWORD clusters, rootBytes;
    if (!Io(0, 1, (void FAR *)b, 0)) return 0;
    SecSize = b[11] | (b[12] << 8);
    SecPerClu = b[13];
    Reserved = b[14] | (b[15] << 8);
    NFats = b[16];
    RootEnts = b[17] | (b[18] << 8);
    TotalSec = b[19] | (b[20] << 8);
    Media = b[21];
    FatSec = b[22] | (b[23] << 8);
    if (!TotalSec) TotalSec = b[32] | ((DWORD)b[33] << 8) | ((DWORD)b[34] << 16) | ((DWORD)b[35] << 24);
    if (!FatSec) {
        FatSec = b[36] | ((DWORD)b[37] << 8) | ((DWORD)b[38] << 16) | ((DWORD)b[39] << 24);
        RootClu = b[44] | ((DWORD)b[45] << 8) | ((DWORD)b[46] << 16) | ((DWORD)b[47] << 24);
    }
    if (SecSize < 512 || SecSize > 4096 || !SecPerClu || !NFats || !FatSec) return 0;
    rootBytes = (DWORD)RootEnts * 32;
    RootSec = (rootBytes + SecSize - 1) / SecSize;
    RootStart = Reserved + NFats * FatSec;
    DataStart = RootStart + RootSec;
    clusters = (TotalSec - DataStart) / SecPerClu;
    MaxClu = clusters;
    FatType = clusters < 4085 ? 12 : clusters < 65525UL ? 16 : 32;
    CluBytes = (DWORD)SecSize * SecPerClu;
    return 1;
}

static void CheckMedia(void)
{
    DWORD v = FatGet(0);
    if ((BYTE)v != Media) {
        char t[120];
        sprintf(t, "The media descriptor in the file allocation table (%02Xh)\ndoesn't match the drive's (%02Xh).", (BYTE)v, Media);
        if (Problem(t)) { FatSet(0, (v & ~0xFFUL) | Media); Fixed++; }
    }
}

static int CheckFats(void)
{
    BYTE FAR *a, FAR *b;
    DWORD s;
    int k, differ = 0;
    if (NFats < 2) return 1;
    a = (BYTE FAR *)_fmalloc(SecSize); b = (BYTE FAR *)_fmalloc(SecSize);
    if (!a || !b) return 1;
    for (s = 0; s < FatSec && !differ; s++) {
        if ((s & 31) == 0) { Progress(s, FatSec); if (Stopped()) return 0; }
        if (!Io(Reserved + s, 1, a, 0)) continue;
        for (k = 1; k < NFats; k++) if (Io(Reserved + k * FatSec + s, 1, b, 0) && _fmemcmp(a, b, SecSize)) differ = 1;
    }
    Progress(1, 1);
    if (differ && Problem("The copies of the file allocation table on this drive\ndon't match. ScanDisk can make them match, using the first.")) {
        for (s = 0; s < FatSec; s++) {
            if ((s & 31) == 0) Progress(s, FatSec);
            if (Io(Reserved + s, 1, a, 0)) for (k = 1; k < NFats; k++) Io(Reserved + k * FatSec + s, 1, a, 1);
        }
        Fixed++;
    }
    _ffree(a); _ffree(b);
    return 1;
}

/* the folders still to look at: their first clusters (0: FAT12/16's root) */
#define MAXDIRS 2048
static DWORD FAR *Queue;
static int QHead, QTail;
static DWORD Files, Dirs, FileBytes, DirClusters, FileClusters;

static void EntryName(BYTE FAR *e, char *out)
{
    int i, n = 0;
    for (i = 0; i < 8 && e[i] != ' '; i++) out[n++] = e[i];
    if (e[8] != ' ') { out[n++] = '.'; for (i = 8; i < 11 && e[i] != ' '; i++) out[n++] = e[i]; }
    out[n] = 0;
}

static int ValidName(BYTE FAR *e)
{
    int i;
    static const char bad[] = "\"*+,/:;<=>?[\\]|";
    for (i = 0; i < 11; i++) {
        BYTE c = e[i];
        if (i == 0 && c == 0x05) continue;
        if (c < 0x20 || strchr(bad, c) || (c >= 'a' && c <= 'z')) return 0;
    }
    return e[0] != ' ';
}

/* follows a file's chain: marks it owned, mends it if it runs into trouble; returns how many clusters */
static DWORD Chain(DWORD c, const char *Name, int *Cut)
{
    DWORD n = 0, prev = 0;
    char t[160];
    *Cut = 0;
    while (1) {
        DWORD next;
        if (!InRange(c)) {
            sprintf(t, "%s has an invalid cluster in its chain.\nScanDisk can end the file at its last good cluster.", Name);
            if (Problem(t)) { if (prev) FatSet(prev, EndMark()); Fixed++; *Cut = 1; }
            break;
        }
        if (!Mark(c)) {
            sprintf(t, "%s shares clusters with another file\n(they're cross-linked). ScanDisk can end this file\nwhere it meets the other; check both afterwards.", Name);
            if (Problem(t)) { if (prev) FatSet(prev, EndMark()); Fixed++; *Cut = 1; }
            break;
        }
        n++;
        next = FatGet(c);
        if (IsEnd(next)) break;
        if (next == 0 || IsBad(next)) {
            sprintf(t, "%s's chain runs into a %s cluster.\nScanDisk can end the file there.", Name, next ? "bad" : "free");
            if (Problem(t)) { FatSet(c, EndMark()); Fixed++; }
            break;
        }
        if (n > MaxClu) break;
        prev = c; c = next;
    }
    return n;
}

static int CheckDir(DWORD Start, BYTE FAR *Buf)
{
    DWORD c = Start, secs, lba;
    int root = Start == 0, depthGuard = 0;
    char name[16], t[200];
    for (;;) {
        int changed = 0;
        WORD k, per;
        if (root) { lba = RootStart; secs = RootSec; }
        else { lba = CluLba(c); secs = SecPerClu; }
        if (secs * SecSize > 32768UL) secs = 32768UL / SecSize;
        if (!Io(lba, (WORD)secs, Buf, 0)) return 1;
        per = (WORD)(secs * SecSize / 32);
        for (k = 0; k < per; k++) {
            BYTE FAR *e = Buf + k * 32;
            BYTE attr = e[11];
            DWORD first, size, need, have;
            int cut;
            if (e[0] == 0) goto last;
            if (e[0] == 0xE5 || attr == 0x0F || (attr & 0x08)) continue;
            if (e[0] == '.') continue;
            EntryName(e, name);
            if (!ValidName(e)) {
                sprintf(t, "The name of an entry in a folder (\"%s\") isn't valid.\nScanDisk can rename it.", name);
                if (Problem(t)) { static unsigned nfix; char nn[12]; sprintf(nn, "FIX%05u   ", nfix++); _fmemcpy(e, nn, 11); changed = 1; Fixed++; EntryName(e, name); }
            }
            first = e[26] | ((WORD)e[27] << 8);
            if (FatType == 32) first |= ((DWORD)(e[20] | (e[21] << 8))) << 16;
            size = e[28] | ((DWORD)e[29] << 8) | ((DWORD)e[30] << 16) | ((DWORD)e[31] << 24);
            if (attr & 0x10) {
                Dirs++;
                if (!InRange(first)) {
                    sprintf(t, "The folder %s starts at a cluster that doesn't exist.\nScanDisk can't mend it; it will be left alone.", name);
                    Problems++;
                    { static const char * const ok[] = { "OK" }; if (!Fix && !CheckOnly) Ask("Problem Found", t, ok, 1, 0); }
                    continue;
                }
                DirClusters += Chain(first, name, &cut);
                if (QTail < MAXDIRS) Queue[QTail++] = first;
                continue;
            }
            Files++;
            FileBytes += size;
            if (!first) {
                if (size) {
                    sprintf(t, "%s says it holds %lu bytes but has no clusters.\nScanDisk can set its size to 0.", name, size);
                    if (Problem(t)) { e[28] = e[29] = e[30] = e[31] = 0; changed = 1; Fixed++; }
                }
                continue;
            }
            have = Chain(first, name, &cut);
            FileClusters += have;
            need = (size + CluBytes - 1) / CluBytes;
            if (have < need) {
                sprintf(t, "%s is %lu bytes, but its clusters hold only %lu.\nScanDisk can shorten its size to match.", name, size, have * CluBytes);
                if (Problem(t)) { size = have * CluBytes; e[28] = (BYTE)size; e[29] = (BYTE)(size >> 8); e[30] = (BYTE)(size >> 16); e[31] = (BYTE)(size >> 24); changed = 1; Fixed++; }
            } else if (have > need && need) {
                sprintf(t, "%s has more clusters than its size needs.\nScanDisk can free the extra ones.", name);
                if (Problem(t)) {
                    DWORD x = first, j;
                    for (j = 1; j < need; j++) x = FatGet(x);
                    { DWORD extra = FatGet(x); FatSet(x, EndMark());
                      while (InRange(extra)) { DWORD nx = FatGet(extra); FatSet(extra, 0); Owned[extra >> 3] &= (BYTE)~(1 << (extra & 7)); if (IsEnd(nx) || !nx) break; extra = nx; } }
                    Fixed++;
                }
            }
        }
        if (changed && !CheckOnly) Io(lba, (WORD)secs, Buf, 1);
        if (root) return 1;
        c = FatGet(c);
        if (IsEnd(c) || !InRange(c) || ++depthGuard > 65000U) return 1;
    }
last:
    return 1;
}

static int CheckDirs(void)
{
    BYTE FAR *buf = (BYTE FAR *)_fmalloc(32768U);
    DWORD done = 0;
    int cut;
    Queue = (DWORD FAR *)_fmalloc(MAXDIRS * sizeof(DWORD));
    if (!buf || !Queue) return 1;
    QHead = QTail = 0;
    if (FatType == 32) { DirClusters += Chain(RootClu, "The root folder", &cut); Queue[QTail++] = RootClu; }
    else Queue[QTail++] = 0;
    while (QHead < QTail) {
        if (!CheckDir(Queue[QHead++], buf)) break;
        done++;
        Progress(QHead, QTail);
        if (Stopped()) { _ffree(buf); return 0; }
    }
    Progress(1, 1);
    _ffree(buf);
    return 1;
}

static DWORD FreeClu, BadClu, LostClu;

static int CheckFree(void)
{
    DWORD c, lost = 0;
    FreeClu = BadClu = 0;
    for (c = 2; c <= MaxClu + 1; c++) {
        DWORD v;
        if ((c & 1023) == 0) { Progress(c, MaxClu); if (Stopped()) return 0; }
        v = FatGet(c);
        if (v == 0) { FreeClu++; continue; }
        if (IsBad(v)) { BadClu++; continue; }
        if (!IsMarked(c)) lost++;
    }
    Progress(1, 1);
    LostClu = lost;
    if (lost) {
        char t[200];
        sprintf(t, "ScanDisk found %lu lost cluster%s: %lu bytes marked as used\nthat no file or folder owns. ScanDisk can free them.", lost, lost == 1 ? "" : "s", lost * CluBytes);
        if (Problem(t)) {
            for (c = 2; c <= MaxClu + 1; c++) {
                DWORD v;
                if ((c & 1023) == 0) Progress(c, MaxClu);
                v = FatGet(c);
                if (v && !IsBad(v) && !IsMarked(c)) FatSet(c, 0);
            }
            FreeClu += lost;
            Fixed++;
        }
    }
    return 1;
}

static int SurfaceScan(void)
{
    BYTE FAR *buf = (BYTE FAR *)_fmalloc((size_t)CluBytes);
    DWORD c, unread = 0;
    char t[80];
    if (!buf) return 1;
    for (c = 2; c <= MaxClu + 1; c++) {
        if ((c & 63) == 0) {
            Progress(c, MaxClu);
            sprintf(t, "Cluster %lu of %lu", c - 1, MaxClu); Status(t);
            if (Stopped()) { _ffree(buf); return 0; }
        }
        if (!Io(CluLba(c), SecPerClu, buf, 0)) {
            DWORD v = FatGet(c);
            unread++;
            if (v == 0) {           /* free: simply marked bad so nothing uses it */
                Problems++;
                if (!CheckOnly) { FatSet(c, EndMark() - 8); Fixed++; }
            } else {
                sprintf(t, "Cluster %lu can't be read. A file is using it.", c);
                Problems++;
                { static const char * const ok[] = { "OK" }; if (!Fix && !CheckOnly) Ask("Surface Scan", t, ok, 1, 0); }
            }
        }
    }
    Progress(1, 1);
    _ffree(buf);
    return 1;
}

/* ------------------------------------------------------------------ the end: the results */
static void Commas(DWORD v, char *out)
{
    char t[16];
    int n, i, j = 0;
    sprintf(t, "%lu", v);
    n = (int)strlen(t);
    for (i = 0; i < n; i++) { out[j++] = t[i]; if ((n - i - 1) % 3 == 0 && i < n - 1) out[j++] = ','; }
    out[j] = 0;
}

static void Results(void)
{
    char a[24], t[80];
    DWORD total = MaxClu * CluBytes, avail = FreeClu * CluBytes;
    int y = 5;
    Fill(0, 1, 80, 23, ' ', BLUE_BG);
    sprintf(t, "ScanDisk finished checking drive %s", DriveName); Put(10, 3, t, BLUE_HI);
    if (!Problems) Put(10, 4, "ScanDisk did not find any problems on this drive.", BLUE_HI);
    else if (Fixed) { sprintf(t, "ScanDisk found %u problem%s and fixed %u.", Problems, Problems == 1 ? "" : "s", Fixed); Put(10, 4, t, BLUE_YEL); }
    else { sprintf(t, "ScanDisk found %u problem%s and left %s as %s.", Problems, Problems == 1 ? "" : "s", Problems == 1 ? "it" : "them", Problems == 1 ? "it was" : "they were"); Put(10, 4, t, BLUE_YEL); }
    y = 7;
#define ROW(v, label) { Commas(v, a); sprintf(t, "%15s %s", a, label); Put(12, y++, t, BLUE_BG); }
    ROW(total, "bytes total disk space");
    ROW(BadClu * CluBytes, "bytes in bad sectors");
    ROW(DirClusters * CluBytes, "bytes in folders");
    ROW(FileClusters * CluBytes, "bytes in user files");
    ROW(avail, "bytes available on disk");
    y++;
    ROW(CluBytes, "bytes in each allocation unit");
    ROW(MaxClu, "total allocation units on disk");
    ROW(FreeClu, "available allocation units");
    y++;
    sprintf(t, "%lu files and %lu folders; FAT%u", Files, Dirs, FatType); Put(16, y, t, BLUE_BG);
}

int main(int argc, char **argv)
{
    int i;
    union REGS r;
    for (i = 1; i < argc; i++) {
        char *a = argv[i];
        if (a[0] && a[1] == ':') { Drive = toupper(a[0]) - 'A' + 1; continue; }
        if (!stricmp(a, "/AUTOFIX")) Fix = 1;
        else if (!stricmp(a, "/CHECKONLY")) CheckOnly = 1;
        else if (!stricmp(a, "/SURFACE")) Surface = 1;
        else if (!stricmp(a, "/NOSURFACE")) Surface = 0;
        else if (!stricmp(a, "/SETUP")) { SetupMode = 1; Surface = 0; CheckOnly = 1; }
        else if (!strcmp(a, "/?")) {
            printf("Apex ScanDisk: checks a drive and fixes the problems it finds.\n\n"
                   "SCANDISK [drive:] [/AUTOFIX] [/CHECKONLY] [/SURFACE] [/NOSURFACE]\n\n"
                   "  /AUTOFIX    fixes problems without asking\n  /CHECKONLY  only looks; fixes nothing\n"
                   "  /SURFACE    also reads the whole disk surface\n  /NOSURFACE  skips the surface scan\n");
            return 0;
        }
    }
    if (!Drive) { r.h.ah = 0x19; int86(0x21, &r, &r); Drive = r.h.al + 1; }
    DriveName[0] = (char)('A' + Drive - 1);
    { r.x.ax = 0x0F00; int86(0x10, &r, &r); Vid = (WORD FAR *)MK_FP(r.h.al == 7 ? 0xB000 : 0xB800, 0); }
    if (!ReadBoot()) { printf("ScanDisk can't read drive %s. (Is it a FAT drive, and is there a disk in it?)\n", DriveName); return 3; }
    for (i = 0; i < NCACHE; i++) { CacheBuf[i] = (BYTE FAR *)_fmalloc(SecSize); CacheSec[i] = 0xFFFFFFFFUL; if (!CacheBuf[i]) { printf("ScanDisk: not enough memory.\n"); return 3; } }
    Owned = (BYTE __huge *)halloc((long)(MaxClu / 8 + 2), 1);
    if (!Owned) { printf("ScanDisk: not enough memory to check a drive this big.\n"); return 3; }
    Cursor(0);
    Screen();
    {
        int ok = 1;
        int step;
        for (step = 0; step < 6 && ok; step++) {
            if (step == 5) {
                if (Surface == 0) { StepState[5] = 3; break; }
                if (Surface < 0) {
                    static const char * const yn[] = { "Yes", "No" };
                    if (Ask("Apex ScanDisk", "The folders and files are checked.\n\nDo you want ScanDisk to do a surface scan now? It reads\nthe whole disk, which can take a while.", yn, 2, 1) != 0) { StepState[5] = 3; break; }
                }
            }
            StepState[step] = 1; DrawSteps();
            Status("Esc=Stop");
            switch (step) {
            case 0: CheckMedia(); break;
            case 1: ok = CheckFats(); break;
            case 2: ok = CheckDirs(); break;
            case 3: break;                      /* the file system: the chains, checked with the folders */
            case 4: ok = CheckFree(); break;
            case 5: ok = SurfaceScan(); break;
            }
            StepState[step] = 2; DrawSteps();
        }
        FatFlush();
        DrawSteps();
        if (!ok) Problems += 0;
    }
    Results();
    if (SetupMode && !Problems) {
        DWORD t0, far *clock = (DWORD far *)MK_FP(0x40, 0x6C);
        Status("ScanDisk did not find any problems. Setup is continuing...");
        t0 = *clock; while (*clock - t0 < 36) if (KeyReady()) { Key(); break; }
    } else {
        Status(SetupMode ? "Press ENTER to go back to Setup." : "Press ENTER to finish.");
        while (Key() != 13) ;
    }
    Fill(0, 0, 80, 25, ' ', 0x07);
    { union REGS q; q.h.ah = 2; q.h.bh = 0; q.x.dx = 0; int86(0x10, &q, &q); }
    Cursor(1);
    return Problems ? (Fixed ? 2 : 1) : 0;
}
