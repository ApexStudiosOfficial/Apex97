/*
 * res.c - Apex97's resources (APEX97.RES: fonts, icons), the start and shut-down screens
 * (LOGO.SYS, LOGOS.SYS, LOGOW.SYS) and the settings (APEX97.INI).
 */
#include "a97.h"
#include <malloc.h>

FONT FontUi, FontBold, FontFixed, FontBig, FontTitle;
PIC Icon32[ICO_COUNT], Icon16[ICO_COUNT], Icon48[ICO_COUNT];
BOOL ResIconsOnly;              /* (ResLoad: just the icons, again - IconsRefresh) */
BOOL (*ResWant48)(int Id);      /* which 48 x 48 icons to load (the desktop's: desk.c) */
PIC LogoSmall, StartLogo, WizardArt;
SETTINGS Set;
char HomeDir[80];

static BOOL ReadN(FILE *f, void FAR *Dst, DWORD n)
{
    static char buf[1024];
    BYTE FAR *d = (BYTE FAR *)Dst;
    while (n > 0) {
        size_t k = n > sizeof(buf) ? sizeof(buf) : (size_t)n;
        if (fread(buf, 1, k, f) != k) return FALSE;
        _fmemcpy(d, buf, k);
        d += k; n -= k;
    }
    return TRUE;
}

/* (count, value) pairs into W x H pixels */
static BOOL LoadPic(FILE *f, DWORD Len, PIC *p)
{
    WORD wh[2];
    DWORD n, at = 0;
    if (fread(wh, 2, 2, f) != 2) return FALSE;
    p->W = wh[0]; p->H = wh[1];
    n = (DWORD)p->W * p->H;
    p->Bits = (BYTE FAR *)_fmalloc((size_t)n);
    if (!p->Bits) return FALSE;
    Len -= 4;
    while (Len >= 2) {
        int cnt = fgetc(f), val = fgetc(f);
        if (cnt < 0 || val < 0) return FALSE;
        Len -= 2;
        while (cnt-- > 0 && at < n) p->Bits[at++] = (BYTE)val;
    }
    return TRUE;
}

static BOOL LoadFont(FILE *f, DWORD Len, FONT *ft)
{
    WORD ha[2];
    if (fread(ha, 2, 2, f) != 2) return FALSE;
    ft->Height = ha[0]; ft->Ascent = ha[1];
    if (fread(ft->Width, 1, 256, f) != 256) return FALSE;
    if (fread(ft->Offset, 2, 256, f) != 256) return FALSE;
    Len -= 4 + 256 + 512;
    ft->Bits = (BYTE FAR *)_fmalloc((size_t)Len);
    if (!ft->Bits) return FALSE;
    return ReadN(f, ft->Bits, Len);
}

PIC *ResPics5;                   /* where kind 5 pictures go (Apex Office's toolbar buttons), and how many */
int ResPics5N;
int ResIcons = ICO_COUNT;
BOOL (*ResWant)(int Kind, int Id);     /* (if set: which icons to load) */        /* how many of the icons to load (Apex97 leaves out Office's own, to keep memory) */
BOOL ResLoad(const char *Path)
{
    FILE *f = fopen(Path, "rb");
    char sig[8];
    if (!f) return FALSE;
    if (fread(sig, 1, 8, f) != 8 || memcmp(sig, "A97RES01", 8)) { fclose(f); return FALSE; }
    for (;;) {
        WORD kind, id;
        DWORD len;
        long next;
        if (fread(&kind, 2, 1, f) != 1 || fread(&id, 2, 1, f) != 1 || fread(&len, 4, 1, f) != 1) break;
        next = ftell(f) + (long)len;
        /* the icons in the standard 16 colours (2, 3) or in all 256 (6, 7: Apex Plus! 97 turns them on);
           the 48 x 48 ones (8) only for Plus!'s large icons */
        if ((kind == 2 || kind == 3) && Set.HiIcons) kind = 0;
        else if (kind == 6 || kind == 7) kind = Set.HiIcons ? kind - 4 : 0;
        else if (kind == 8 && !Set.LargeIcons) kind = 0;
        if (ResIconsOnly && kind != 2 && kind != 3 && kind != 8) kind = 0;
        switch (kind) {
        case 8: if (id < ResIcons && ResWant48 && ResWant48(id)) LoadPic(f, len, &Icon48[id]); break;
        case 1: if (ResWant && !ResWant(1, id)) break;
            LoadFont(f, len, id == 0 ? &FontUi : id == 1 ? &FontBold : id == 2 ? &FontFixed : id == 3 ? &FontBig : &FontTitle); break;
        case 2: if (id < ResIcons && (!ResWant || ResWant(2, id))) LoadPic(f, len, &Icon32[id]); break;
        case 3: if (id < ResIcons && (!ResWant || ResWant(3, id))) LoadPic(f, len, &Icon16[id]); break;
        case 4: if (ResWant && !ResWant(4, id)) break;
            LoadPic(f, len, id == 0 ? &LogoSmall : id == 1 ? &StartLogo : &WizardArt); break;
        case 5: if (ResPics5 && id < ResPics5N) LoadPic(f, len, &ResPics5[id]); break;
        }
        fseek(f, next, SEEK_SET);
    }
    fclose(f);
    return FontUi.Bits != NULL || ResPics5 != NULL;
}

/* ------------------------------------------------------------------ the start and shut-down screens, pictures */
/* A97LOGO2: W, H, Scale (2: each pixel shown 2 x 2), Flags (1 a moving bar, 2 Apex97's own palette),
   the palette, then the pixels LZSS-packed (see tools/mkassets.py) */
typedef struct {
    FILE *F;                    /* from a file, or (F NULL) from memory: */
    BYTE FAR *Mem; WORD MemPos, MemLen;
    BYTE Ring[4096];
    int Pos, Flags, Bits, CopyLeft, CopyFrom;
} LZ;
static LZ LoadZ;                 /* (one for the screens and pictures loaded whole: they're never at once; and for a
                                    wallpaper's rows as they're drawn - which starts again after a load) */
#define PackZ LoadZ
static PACKPIC *PackOf;
static int LzGet(LZ *z) { if (z->F) return fgetc(z->F); return z->MemPos < z->MemLen ? z->Mem[z->MemPos++] : -1; }

static void LzByte(LZ *z, BYTE b) { z->Ring[z->Pos] = b; z->Pos = (z->Pos + 1) & 4095; }

static BOOL LzRead(LZ *z, BYTE *Out, int n)
{
    while (n > 0) {
        if (z->CopyLeft) {
            BYTE b = z->Ring[z->CopyFrom];
            z->CopyFrom = (z->CopyFrom + 1) & 4095;
            z->CopyLeft--;
            LzByte(z, b);
            *Out++ = b; n--;
            continue;
        }
        if (!z->Bits) {
            int f = LzGet(z);
            if (f < 0) return FALSE;
            z->Flags = f; z->Bits = 8;
        }
        z->Bits--;
        if (z->Flags & 1) {
            int b = LzGet(z);
            if (b < 0) return FALSE;
            LzByte(z, (BYTE)b);
            *Out++ = (BYTE)b; n--;
        } else {
            int lo = LzGet(z), hi = LzGet(z), off;
            if (lo < 0 || hi < 0) return FALSE;
            off = lo | ((hi >> 4) << 8);
            z->CopyLeft = (hi & 15) + 3;
            z->CopyFrom = (z->Pos - off) & 4095;
        }
        z->Flags >>= 1;
    }
    return TRUE;
}

typedef struct { WORD W, H; BYTE Scale, Flags; BYTE Pal[768]; } PICHDR;

static FILE *PicOpen(const char *Name, PICHDR *h)
{
    char path[96], sig[8];
    FILE *f;
    if (strchr(Name, '\\')) strcpy(path, Name); else sprintf(path, "%s\\%s", HomeDir, Name);
    f = fopen(path, "rb");
    if (!f) return NULL;
    if (fread(sig, 1, 8, f) != 8 || memcmp(sig, "A97LOGO2", 8) || fread(h, sizeof(*h), 1, f) != 1 || h->W > 640 || !h->Scale) { fclose(f); return NULL; }
    return f;
}

static int LogoBar;         /* the logo's moving strip: its palette is turned */
static BYTE BarPal[16][3];
static PICHDR LogoHdr;      /* the screen showing now: its palette, for fading */
static int LogoLevel = 16, LogoStep;

static void LogoPalette(void)
{
    int k;
    BYTE *p = LogoHdr.Pal;
    if (LogoHdr.Flags & 2) return;
    for (k = 0; k < 240; k++, p += 3) SetPaletteEntry((BYTE)k, (BYTE)(p[0] * LogoLevel / 16), (BYTE)(p[1] * LogoLevel / 16), (BYTE)(p[2] * LogoLevel / 16));
    LogoTick(LogoStep);
}

/* a start-up or shut-down screen: from HomeDir; at 800 x 600 the larger one (LOGO8.SYS...) fills the
   screen. */
static BYTE Scratch[1280];         /* (a row, while a picture's read or drawn: one at a time) */
BOOL ShowLogo(const char *Name)
{
    static PICHDR h;
    LZ *zp = &LoadZ;
    BYTE FAR *row, FAR *out;            /* (made for the while: the logo's shown seldom) */
    WORD FAR *xmap;
    FILE *f = NULL;
    int y, i, dy, vw, vh;
    char alt[16], *dot;
    /* the picture made for the screen: ...8 for 4:3 screens 800 wide and more, ...9 for 1280 x 720 (16:9) */
    strcpy(alt, Name);
    dot = strchr(alt, '.');
    if (dot && ScreenW * 9 == ScreenH * 16) { memmove(dot + 1, dot, strlen(dot) + 1); *dot = '9'; f = PicOpen(alt, &h); }
    if (!f && dot && ScreenW >= 800) { strcpy(alt, Name); dot = strchr(alt, '.'); memmove(dot + 1, dot, strlen(dot) + 1); *dot = '8'; f = PicOpen(alt, &h); }
    if (!f) f = PicOpen(Name, &h);
    if (!f) return FALSE;
    if ((row = (BYTE FAR *)_fmalloc(640 + 1280 + 1280 * 2)) == NULL) { fclose(f); return FALSE; }
    out = row + 640; xmap = (WORD FAR *)(row + 640 + 1280);
    PackOf = NULL;
    memset(zp, 0, sizeof(*zp));
    zp->F = f;
    LogoHdr = h;
    if (GfxFixedColours()) LogoPalette();          /* VGA: its colours are needed to choose the 16 for it */
    else if (!(h.Flags & 2)) for (i = 0; i < 256; i++) SetPaletteEntry((BYTE)i, 0, 0, 0);
    SetClip(MkRect(0, 0, ScreenW, ScreenH));
    /* stretched to fill the screen, every pixel from the nearest one in the picture */
    vw = h.W * h.Scale; vh = h.H * h.Scale;
    for (i = 0; i < ScreenW && i < 1280; i++) xmap[i] = (WORD)((long)i * vw / ScreenW / h.Scale);
    y = -1;
    for (dy = 0; dy < ScreenH; dy++) {
        int sy = (int)((long)dy * vh / ScreenH / h.Scale);
        while (y < sy) { if (!LzRead(zp, row, h.W)) { sy = -1; break; } y++; }
        if (sy < 0) break;
        for (i = 0; i < ScreenW && i < 1280; i++) out[i] = row[xmap[i]];
        BlitRow(0, dy, ScreenW, out, FALSE);
    }
    fclose(f);
    _ffree(row);
    LogoBar = h.Flags & 1;
    for (i = 0; i < 16; i++) { BarPal[i][0] = h.Pal[(240 + i) * 3]; BarPal[i][1] = h.Pal[(240 + i) * 3 + 1]; BarPal[i][2] = h.Pal[(240 + i) * 3 + 2]; }
    LogoLevel = 16; LogoStep = 0;
    LogoPalette();              /* drawn in the dark, then shown all at once */
    return TRUE;
}

/* a big picture kept in memory (Setup's backdrop): in bands of up to 64 KB */
BOOL BigLoad(const char *Name, BIGPIC *p) { return BigLoadEx(Name, p, 1); }

/* Shrink 2, 3...: every second (third...) pixel and row, for a small preview of a big picture */
BOOL BigLoadEx(const char *Name, BIGPIC *p, int Shrink)
{
    static PICHDR h;
    LZ *zp = &LoadZ;
    FILE *f = PicOpen(Name, &h);
    int y, w;
    memset(p, 0, sizeof(*p));
    if (!f) return FALSE;
    if (Shrink < 1) Shrink = 1;
    PackOf = NULL;
    memset(zp, 0, sizeof(*zp));
    zp->F = f;
    w = h.W / Shrink;
    p->W = w; p->H = h.H / Shrink; p->Scale = h.Scale;
    p->BandRows = (int)(60000L / w);
    for (y = 0; y < p->H * Shrink; y++) {
        int yy = y / Shrink, band = yy / p->BandRows, i;
        BYTE *row = Scratch;
        if (band >= 16) break;
        if (!p->Band[band]) {
            p->Band[band] = (BYTE FAR *)_fmalloc((size_t)MIN(p->BandRows, p->H - band * p->BandRows) * w);   /* (the last band: only the rows left) */
            if (!p->Band[band]) { BigFree(p); fclose(f); return FALSE; }
        }
        if (!LzRead(zp, row, h.W)) break;
        if (y % Shrink) continue;
        for (i = 1; i < w; i++) row[i] = row[i * Shrink];
        _fmemcpy(p->Band[band] + (DWORD)(yy % p->BandRows) * w, row, w);
    }
    fclose(f);
    return TRUE;
}

void BigDraw(BIGPIC *p, int x, int y)
{
    BYTE *wide = Scratch;
    int j, i;
    for (j = MAX(Clip.y, y); j < MIN(Clip.y + Clip.h, y + p->H * p->Scale); j++) {
        int sy = (j - y) / p->Scale;
        BYTE FAR *src = p->Band[sy / p->BandRows] + (DWORD)(sy % p->BandRows) * p->W;
        if (!p->Band[sy / p->BandRows]) continue;
        if (p->Scale == 2) { for (i = 0; i < p->W; i++) wide[2 * i] = wide[2 * i + 1] = src[i]; BlitRow(x, j, p->W * 2, (BYTE FAR *)wide, FALSE); }
        else BlitRow(x, j, p->W, src, FALSE);
    }
}

/* a picture kept packed in memory (a wallpaper: a few K rather than 75), unpacked a row at a time as
   it's drawn */
BOOL PackLoad(const char *Name, PACKPIC *p)
{
    static PICHDR h;
    FILE *f = PicOpen(Name, &h);
    long start, len;
    memset(p, 0, sizeof(*p));
    if (!f) return FALSE;
    start = ftell(f);
    fseek(f, 0, SEEK_END);
    len = ftell(f) - start;
    fseek(f, start, SEEK_SET);
    if (len <= 0 || len > 65000L || (p->Data = (BYTE FAR *)_fmalloc((size_t)len)) == NULL) { fclose(f); return FALSE; }
    {
        BYTE *buf = Scratch;
        long done = 0;
        while (done < len) {
            size_t n = fread(buf, 1, (size_t)MIN(1024L, len - done), f);
            if (!n) break;
            _fmemcpy(p->Data + done, buf, n);
            done += n;
        }
    }
    fclose(f);
    p->W = h.W; p->H = h.H; p->Len = (WORD)len;
    return TRUE;
}
static int PackY;
void PackFree(PACKPIC *p) { if (PackOf == p) PackOf = NULL; if (p->Data) _ffree(p->Data); memset(p, 0, sizeof(*p)); }
/* row Y of the picture into Out (W bytes): quickest going down a row or more at a time */
BOOL PackRow(PACKPIC *p, int Y, BYTE *Out)
{
    BYTE *skip = Scratch;
    if (!p->Data || Y < 0 || Y >= p->H) return FALSE;
    if (PackOf != p || Y < PackY) {      /* from the start again */
        memset(&PackZ, 0, sizeof(PackZ));
        PackZ.Mem = p->Data; PackZ.MemLen = p->Len;
        PackY = 0; PackOf = p;
    }
    while (PackY < Y) { if (!LzRead(&PackZ, skip, p->W)) return FALSE; PackY++; }
    if (!LzRead(&PackZ, Out, p->W)) return FALSE;
    PackY++;
    return TRUE;
}
void PackForget(void) { PackOf = NULL; }
/* (the loader's 4 KB ring, lent to another unpacker - Apex Office's fonts - between pictures) */
BYTE FAR *ResLendRing(void) { PackOf = NULL; return LoadZ.Ring; }

void BigFree(BIGPIC *p)
{
    int i;
    for (i = 0; i < 16; i++) if (p->Band[i]) { _ffree(p->Band[i]); p->Band[i] = NULL; }
}

/* one step of the logo's moving bar */
void LogoTick(int Step)
{
    int i;
    if (!LogoBar) return;
    LogoStep = Step;
    for (i = 0; i < 16; i++) {
        int k = (i + 16 - Step % 16) % 16;
        SetPaletteEntry((BYTE)(240 + i), (BYTE)(BarPal[k][0] * LogoLevel / 16), (BYTE)(BarPal[k][1] * LogoLevel / 16), (BYTE)(BarPal[k][2] * LogoLevel / 16));
    }
}

/* ------------------------------------------------------------------ settings */
static const char *IniPath(void)
{
    static char p[96];
    sprintf(p, "%s\\APEX97.INI", HomeDir);
    return p;
}

void SettingsLoad(void)
{
    FILE *f;
    char line[256];
    Set.Width = 640; Set.Height = 480; Set.Depth = 16; Set.Scheme = 0; Set.Desktop = C_TEAL; Set.Pattern = 0; Set.DoubleClick = 8; Set.Sounds = 1; Set.ShowClock = 1;
    Set.ShowTips = 1; strcpy(Set.Display, "AUTO"); strcpy(Set.Sound, "AUTO");
    memset(Set.EventWav, 0, sizeof(Set.EventWav));
    Set.Logon = 1; Set.LastUser[0] = 0;
    Set.Wallpaper[0] = Set.Cursors[0] = Set.Icons[0] = Set.Theme[0] = 0; Set.WallMode = 2;
    Set.Saver = 0; Set.SaverWait = 5; strcpy(Set.SaverText, "Apex97"); Set.SaverColour = C_YELLOW;
    memset(Set.Custom, 0, sizeof(Set.Custom));
    memset(Set.Rgb, 0, sizeof(Set.Rgb));
    Set.FullDrag = Set.LargeIcons = Set.FontSmooth = Set.HiIcons = 0;
    Set.DeskIcon[0] = Set.DeskIcon[1] = Set.DeskIcon[2] = Set.DeskIcon[3] = -1;
    Set.TaskOnTop = 1; Set.TaskAutoHide = 0; Set.SmallStart = 0;
    Set.Volume = 12; Set.WaveVolume = 12; Set.VolumeIcon = 1;
    f = fopen(IniPath(), "r");
    if (!f) return;
    while (fgets(line, sizeof(line), f)) {
        int v;
        if (sscanf(line, "Width=%d", &v) == 1 && (v == 640 || v == 800 || v == 1024 || v == 1280)) { Set.Width = v; Set.Height = GfxHeight(v); }
        else if (sscanf(line, "Height=%d", &v) == 1 && (v == GfxHeight(Set.Width) || (Set.Width == 1280 && v == 1024))) Set.Height = v;
        else if (sscanf(line, "Colours=%d", &v) == 1 && (v == 2 || v == 16 || v == 256)) Set.Depth = v;
        else if (sscanf(line, "Scheme=%d", &v) == 1 && v >= 0 && v < 7) Set.Scheme = v;
        else if (sscanf(line, "FullDrag=%d", &v) == 1) Set.FullDrag = v != 0;
        else if (sscanf(line, "LargeIcons=%d", &v) == 1) Set.LargeIcons = v != 0;
        else if (sscanf(line, "FontSmooth=%d", &v) == 1) Set.FontSmooth = v != 0;
        else if (sscanf(line, "HiIcons=%d", &v) == 1) Set.HiIcons = v != 0;
        else if (sscanf(line, "TaskOnTop=%d", &v) == 1) Set.TaskOnTop = v != 0;
        else if (sscanf(line, "TaskAutoHide=%d", &v) == 1) Set.TaskAutoHide = v != 0;
        else if (sscanf(line, "SmallStart=%d", &v) == 1) Set.SmallStart = v != 0;
        else if (sscanf(line, "Volume=%d", &v) == 1 && v >= 0 && v < 16) Set.Volume = v;
        else if (sscanf(line, "WaveVolume=%d", &v) == 1 && v >= 0 && v < 16) Set.WaveVolume = v;
        else if (sscanf(line, "VolumeIcon=%d", &v) == 1) Set.VolumeIcon = v != 0;
        else if (sscanf(line, "DeskIcon%d=", &v) == 1 && v >= 0 && v < 4) { char *e = strchr(line, '='); Set.DeskIcon[v] = atoi(e + 1); }
        else if (!strncmp(line, "Rgb=", 4)) {
            char *p = line + 4; int k;
            for (k = 0; k < 54 && *p; k++) { ((BYTE *)Set.Rgb)[k] = (BYTE)strtol(p, &p, 10); while (*p == ',' || *p == ' ') p++; }
        }
        else if (sscanf(line, "Desktop=%d", &v) == 1 && v >= 0 && v < 254) Set.Desktop = (BYTE)v;
        else if (sscanf(line, "Pattern=%d", &v) == 1 && v >= 0 && v < 8) Set.Pattern = v;
        else if (sscanf(line, "DoubleClick=%d", &v) == 1 && v > 1 && v < 30) Set.DoubleClick = v;
        else if (sscanf(line, "Sounds=%d", &v) == 1) Set.Sounds = v != 0;
        else if (sscanf(line, "ShowClock=%d", &v) == 1) Set.ShowClock = v != 0;
        else if (sscanf(line, "ShowTips=%d", &v) == 1) Set.ShowTips = v != 0;
        else if (!strncmp(line, "Display=", 8)) sscanf(line + 8, "%12s", Set.Display);
        else if (!strncmp(line, "Sound=", 6)) sscanf(line + 6, "%12s", Set.Sound);
        else if (sscanf(line, "Logon=%d", &v) == 1) Set.Logon = v != 0;
        else if (!strncmp(line, "LastUser=", 9)) { strncpy(Set.LastUser, line + 9, 23); Set.LastUser[23] = 0; Set.LastUser[strcspn(Set.LastUser, "\r\n")] = 0; }
        else if (!strncmp(line, "Wallpaper=", 10)) { Set.Wallpaper[0] = 0; sscanf(line + 10, "%12s", Set.Wallpaper); }
        else if (sscanf(line, "WallMode=%d", &v) == 1 && v >= 0 && v < 3) Set.WallMode = v;
        else if (!strncmp(line, "Cursors=", 8)) { Set.Cursors[0] = 0; sscanf(line + 8, "%12s", Set.Cursors); }
        else if (!strncmp(line, "Icons=", 6)) { Set.Icons[0] = 0; sscanf(line + 6, "%12s", Set.Icons); }
        else if (sscanf(line, "Saver=%d", &v) == 1 && v >= 0 && v < 20) Set.Saver = v;
        else if (sscanf(line, "SaverWait=%d", &v) == 1 && v > 0 && v < 100) Set.SaverWait = v;
        else if (sscanf(line, "SaverColour=%d", &v) == 1 && v >= 0 && v < 254) Set.SaverColour = (BYTE)v;
        else if (!strncmp(line, "SaverText=", 10)) { strncpy(Set.SaverText, line + 10, 39); Set.SaverText[39] = 0; Set.SaverText[strcspn(Set.SaverText, "\r\n")] = 0; }
        else if (!strncmp(line, "Theme=", 6)) { strncpy(Set.Theme, line + 6, 31); Set.Theme[31] = 0; Set.Theme[strcspn(Set.Theme, "\r\n")] = 0; }
        else if (!strncmp(line, "Colors=", 7)) {
            char *p = line + 7; int k;
            for (k = 0; k < 18 && *p; k++) { Set.Custom[k] = (BYTE)strtol(p, &p, 10); while (*p == ',' || *p == ' ') p++; }
        }
        else if (sscanf(line, "Event%d=", &v) == 1 && v >= 0 && v < 10) { char *e = strchr(line, '='); sscanf(e + 1, "%12s", Set.EventWav[v]); }
    }
    fclose(f);
}

void SettingsSave(void)
{
    FILE *f = fopen(IniPath(), "w");
    if (!f) return;
    fprintf(f, "[Apex97]\nWidth=%d\nHeight=%d\nColours=%d\nScheme=%d\nDesktop=%d\nPattern=%d\nDoubleClick=%d\nSounds=%d\nShowClock=%d\nShowTips=%d\n"
               "; drivers: a .DRV file's name, AUTO (found each start), VGA (the standard VGA driver), SPEAKER\nDisplay=%s\nSound=%s\n",
            Set.Width, Set.Height, Set.Depth, Set.Scheme, Set.Desktop, Set.Pattern, Set.DoubleClick, Set.Sounds, Set.ShowClock, Set.ShowTips, Set.Display, Set.Sound);
    {   /* the sound for each event, where it isn't Apex97's own: a .WAV in MEDIA, or - for none */
        int k;
        for (k = 0; k < 10; k++) if (Set.EventWav[k][0]) fprintf(f, "Event%d=%s\n", k, Set.EventWav[k]);
        fprintf(f, "Logon=%d\nLastUser=%s\n", Set.Logon, Set.LastUser);
        fprintf(f, "; the desktop's looks (Desktop Themes sets them)\nWallpaper=%s\nWallMode=%d\nCursors=%s\nIcons=%s\nSaver=%d\nSaverWait=%d\nSaverText=%s\nSaverColour=%d\nTheme=%s\nColors=",
                Set.Wallpaper, Set.WallMode, Set.Cursors, Set.Icons, Set.Saver, Set.SaverWait, Set.SaverText, Set.SaverColour, Set.Theme);
        for (k = 0; k < 18; k++) fprintf(f, k ? ",%d" : "%d", Set.Custom[k]);
        fprintf(f, "\n; your own colour scheme (red, green, blue of each part)\nRgb=");
        for (k = 0; k < 54; k++) fprintf(f, k ? ",%d" : "%d", ((BYTE *)Set.Rgb)[k]);
        fprintf(f, "\n; Apex Plus! 97's visual settings\nFullDrag=%d\nLargeIcons=%d\nFontSmooth=%d\nHiIcons=%d\n", Set.FullDrag, Set.LargeIcons, Set.FontSmooth, Set.HiIcons);
        for (k = 0; k < 4; k++) fprintf(f, "DeskIcon%d=%d\n", k, Set.DeskIcon[k]);
        fprintf(f, "; the taskbar\nTaskOnTop=%d\nTaskAutoHide=%d\nSmallStart=%d\n; sound\nVolume=%d\nWaveVolume=%d\nVolumeIcon=%d\n",
                Set.TaskOnTop, Set.TaskAutoHide, Set.SmallStart, Set.Volume, Set.WaveVolume, Set.VolumeIcon);
    }
    fclose(f);
}

/* the colour schemes: Apex Standard (grey and navy, the classic look), Teal, Slate, Rose, High Contrast */
void ApplyScheme(void)
{
    Sc.Face = C_SILVER; Sc.Light = C_WHITE; Sc.Shadow = C_GREY; Sc.Dark = C_BLACK; Sc.Text = C_BLACK;
    Sc.Window = C_WHITE; Sc.WindowText = C_BLACK; Sc.Menu = C_SILVER; Sc.MenuText = C_BLACK;
    Sc.Title = C_NAVY; Sc.TitleRight = CUBE(0, 2, 4); Sc.TitleText = C_WHITE;
    Sc.InactiveTitle = C_GREY; Sc.InactiveRight = CUBE(3, 3, 3); Sc.InactiveText = C_SILVER;
    Sc.Highlight = C_NAVY; Sc.HighlightText = C_WHITE;
    switch (Set.Scheme) {
    case 1: Sc.Title = C_TEAL; Sc.TitleRight = CUBE(0, 4, 4); Sc.Highlight = C_TEAL; break;
    case 2: Sc.Face = CUBE(3, 3, 4); Sc.Shadow = CUBE(1, 1, 2); Sc.Menu = Sc.Face; Sc.Title = CUBE(1, 1, 2); Sc.TitleRight = CUBE(2, 3, 4); Sc.Highlight = CUBE(1, 1, 2); break;
    case 3: Sc.Face = CUBE(5, 4, 4); Sc.Shadow = CUBE(3, 2, 2); Sc.Menu = Sc.Face; Sc.Title = C_MAROON; Sc.TitleRight = CUBE(4, 1, 2); Sc.Highlight = C_MAROON; break;
    case 4: Sc.Face = C_BLACK; Sc.Light = C_WHITE; Sc.Shadow = C_WHITE; Sc.Dark = C_WHITE; Sc.Text = C_WHITE; Sc.Window = C_BLACK;
            Sc.WindowText = C_WHITE; Sc.Menu = C_BLACK; Sc.MenuText = C_WHITE; Sc.Title = C_PURPLE; Sc.TitleRight = C_PURPLE;
            Sc.Highlight = C_TEAL; Sc.InactiveTitle = C_GREEN; Sc.InactiveRight = C_GREEN; Sc.InactiveText = C_WHITE; break;
    case 5: if (Set.Custom[1] != Set.Custom[5]) { BYTE *d = (BYTE *)&Sc; int k; for (k = 1; k < 18; k++) d[k] = Set.Custom[k]; } break;   /* a theme's */
    case 6: { BYTE *d = (BYTE *)&Sc; int k; for (k = 1; k < 18; k++) d[k] = NearestColor(Set.Rgb[k][0], Set.Rgb[k][1], Set.Rgb[k][2]); } break;   /* your own */
    }
    Sc.Desktop = Set.Desktop;
    Smooth = Set.FontSmooth && Set.Depth == 256;
}
