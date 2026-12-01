/*
 * gfx.c - Apex97's screen: VESA 256-colour modes through banked video memory, the palette,
 * clipped drawing, text, pictures and a software mouse cursor.
 */
#include "a97.h"
#include <bios.h>
#include "../drivers/drv.h"

int ScreenW, ScreenH;
RECT Clip;
SCHEME Sc;
static WORD Pitch, WinSeg = 0xA000, BankStep = 1;
static BOOL Planar;             /* the standard VGA driver: mode 12h, four planes, 16 colours */
static BOOL Hi;                 /* a 15/16-bit mode (a size with no 256-colour mode): colours worked out as drawn */
static BOOL Reduce;             /* 16 or 2 colours in a 256-colour (or high-colour) mode: each colour dithered from them */
static BOOL Mono;               /* 2 colours: black and white */
static WORD Pal16[256], BasePix[16];     /* (high colour: each of the 256, and each of the 16) */
static BYTE RBits, RPos, GBits, GPos, BBits, BPos;
static int CurBank = -1;

/* video memory a 32-bit word at a time (386 instructions in 16-bit code): each access to the card costs
   much the same whatever its size, so a quarter as many is up to four times as fast */
void FastSet(void FAR *d, BYTE c, WORD n);
#pragma aux FastSet = ".386" "push eax" "mov ah, al" "mov dx, ax" "shl eax, 16" "mov ax, dx" "mov dx, cx" "shr cx, 2" "rep stosd" "mov cx, dx" "and cx, 3" "rep stosb" "pop eax" \
    parm [es di] [al] [cx] modify [ax cx dx di];
void FastSetW(void FAR *d, WORD v, WORD n);       /* n 16-bit words */
#pragma aux FastSetW = ".386" "push eax" "mov dx, ax" "shl eax, 16" "mov ax, dx" "mov dx, cx" "shr cx, 1" "rep stosd" "mov cx, dx" "and cx, 1" "rep stosw" "pop eax" \
    parm [es di] [ax] [cx] modify [ax cx dx di];
void FastCopy(void FAR *d, const void FAR *s, WORD n);
#pragma aux FastCopy = ".386" "push ds" "mov ds, dx" "mov ax, cx" "shr cx, 2" "rep movsd" "mov cx, ax" "and cx, 3" "rep movsb" "pop ds" \
    parm [es di] [dx si] [cx] modify [ax cx si di];
void TransCopy(void FAR *d, const void FAR *s, WORD n);  /* bytes but C_CLEAR (255) ones */
#pragma aux TransCopy = "push ds" "mov ds, dx" "jcxz done" "next: lodsb" "cmp al, 0FFh" "je skip" "mov es:[di], al" "skip: inc di" "loop next" "done: pop ds" \
    parm [es di] [dx si] [cx] modify [ax cx si di];

/* ------------------------------------------------------------------ rectangles */
RECT MkRect(int x, int y, int w, int h) { RECT r; r.x = x; r.y = y; r.w = w; r.h = h; return r; }
BOOL RectHit(const RECT *r, int x, int y) { return x >= r->x && y >= r->y && x < r->x + r->w && y < r->y + r->h; }
BOOL RectAnd(RECT *o, const RECT *a, const RECT *b)
{
    int x0 = MAX(a->x, b->x), y0 = MAX(a->y, b->y);
    int x1 = MIN(a->x + a->w, b->x + b->w), y1 = MIN(a->y + a->h, b->y + b->h);
    if (x1 <= x0 || y1 <= y0) { o->x = o->y = o->w = o->h = 0; return FALSE; }
    o->x = x0; o->y = y0; o->w = x1 - x0; o->h = y1 - y0;
    return TRUE;
}
BOOL RectOverlap(const RECT *a, const RECT *b) { RECT t; return RectAnd(&t, a, b); }
RECT RectUnion(const RECT *a, const RECT *b)
{
    RECT r;
    int x1, y1;
    if (a->w <= 0 || a->h <= 0) return *b;
    if (b->w <= 0 || b->h <= 0) return *a;
    r.x = MIN(a->x, b->x); r.y = MIN(a->y, b->y);
    x1 = MAX(a->x + a->w, b->x + b->w); y1 = MAX(a->y + a->h, b->y + b->h);
    r.w = x1 - r.x; r.h = y1 - r.y;
    return r;
}
RECT RectInflate(RECT r, int d) { r.x -= d; r.y -= d; r.w += 2 * d; r.h += 2 * d; return r; }

/* ------------------------------------------------------------------ the video mode */
#pragma pack(1)
typedef struct {
    char Sig[4]; WORD Version; DWORD Oem; DWORD Caps; WORD FAR *Modes; WORD Memory;
    BYTE Rest[492];
} VBE_INFO;
typedef struct {
    WORD Attr; BYTE WinA, WinB; WORD Gran, WinSize, SegA, SegB; DWORD WinFunc; WORD Pitch;
    WORD W, H; BYTE CharW, CharH, Planes, Bpp, Banks, Model, BankSize, Pages, Res;
    BYTE Rest[225];
} VBE_MODE;
#pragma pack()
static VBE_INFO Info;
static VBE_MODE Mode;

static BOOL ModeInfo(WORD m)
{
    union REGS r;
    struct SREGS s;
    segread(&s);
    r.x.ax = 0x4F01; r.x.cx = m;
    s.es = FP_SEG((void FAR *)&Mode); r.x.di = FP_OFF((void FAR *)&Mode);
    int86x(0x10, &r, &r, &s);
    return r.x.ax == 0x004F;
}

/* why GfxInit failed, for the message: what the VESA BIOS said */
char GfxWhy[200];
static WORD WinNo;              /* the window that's written through: 0 (A), or 1 (B) on cards whose A only reads */
static WORD NativeSeg;          /* a display driver that set the mode itself (no VESA BIOS) */
static int (__far *BankFn)(WORD, WORD, WORD, WORD);
char NativeName[48];

/* no VESA BIOS: a driver for the card may set the mode itself (S3.DRV does, for S3 cards) */
static BOOL NativeInit(int Width, int Height)
{
    static DISPINFO info;
    HWINFO hw;
    union REGS r;
    WORD seg = NativeSeg;
    if (!seg) {
        DetectDisplay(&hw);
        if (!hw.Driver[0] || !stricmp(hw.Driver, "VBE.DRV")) return FALSE;
        if (!(seg = DrvLoad(hw.Driver))) {
            sprintf(GfxWhy + strlen(GfxWhy), "\nIt's a %s: %s, which Apex97 can drive itself, isn't here.", hw.Name, hw.Driver);
            return FALSE;
        }
        memset(&info, 0, sizeof(info));
        info.PciBus = hw.Bus; info.PciDevFn = hw.DevFn; info.PciVendor = hw.Vendor; info.PciDevice = hw.Device; info.PciIo = hw.Io;
        if (!DrvCall(seg, 0, FP_OFF((void FAR *)&info), FP_SEG((void FAR *)&info), 0, 0)) { DrvFree(seg); return FALSE; }
        sprintf(NativeName, "%Fs (mode set by Apex97)", (char FAR *)info.Name);
    }
    r.x.ax = 0x0013;                    /* a plain VGA graphics mode to start from */
    int86(0x10, &r, &r);
    if (!DrvCall(seg, 3, (WORD)Width, (WORD)Height, 0, 0)) {
        sprintf(GfxWhy + strlen(GfxWhy), "\nThe %Fs can't show %d x %d (not enough video memory?).", (char FAR *)info.Name, Width, Height);
        DrvFree(seg); NativeSeg = 0; return FALSE;
    }
    NativeSeg = seg;
    ScreenW = Width; ScreenH = Height;
    Pitch = (WORD)Width;
    WinNo = 0; WinSeg = 0xA000; BankStep = 1;
    BankFn = (int (__far *)(WORD, WORD, WORD, WORD))MK_FP(seg, ((WORD FAR *)MK_FP(seg, 0x108))[1]);
    CurBank = -1;
    Clip = MkRect(0, 0, ScreenW, ScreenH);
    strcpy(DisplayName, NativeName);
    GfxPalette();
    return TRUE;
}

static BOOL VgaInit(void);
static BOOL GfxVesa(int Width, int h);
BOOL GfxForceVga;               /* Setup: always the standard VGA driver */

/* the height that goes with each width Apex97 offers */
int GfxHeight(int Width) { return Width == 800 ? 600 : Width == 1024 ? 768 : Width == 1280 ? 720 : 480; }

/* Handing the screen over: a program Apex97 starts in its place (Apex Office 97, the Setups), or Apex97
   started again by one, finds the screen just as it was left - the same mode, the desktop on it - and
   keeps it rather than setting the mode again (which would blank it). What it needs to know is left in
   the BIOS's inter-program area (0040:00F0, 16 bytes kept for just this): a mark, the size, the
   pointer's place. */
typedef struct { WORD Mark, W, H, X, Y, Kind; } HANDOVER;
#define HANDMARK 0x3941         /* "A9" */
#define ICA ((HANDOVER FAR *)MK_FP(0x40, 0xF0))
static HANDOVER Handed;         /* what was left, taken at the first GfxInit */
static BOOL HandTaken;
BOOL GfxKept;                   /* the screen was kept as it was handed over */
static WORD ModeKind(void) { return (WORD)((Planar ? 1 : 0) | (Hi ? 2 : 0) | (Reduce ? 4 : 0) | (Mono ? 8 : 0)); }

void GfxHandOver(void)
{
    HANDOVER h;
    h.Mark = HANDMARK; h.W = (WORD)ScreenW; h.H = (WORD)ScreenH; h.X = (WORD)MouseX; h.Y = (WORD)MouseY; h.Kind = ModeKind();
    if (NativeSeg) h.Mark = 0;          /* (a driver that set the mode itself sets it again) */
    _fmemcpy(ICA, &h, sizeof(h));
}

/* the mode the card is in now: the one Apex97 would set? */
static BOOL KeepMode(WORD Want, int Width, int Height)
{
    union REGS r;
    if (Handed.Mark != HANDMARK || Handed.W != (WORD)Width || Handed.H != (WORD)Height) return FALSE;
    if (Want == 0x12) { r.h.ah = 0x0F; int86(0x10, &r, &r); return (r.h.al & 0x7F) == 0x12; }
    r.x.ax = 0x4F03; int86(0x10, &r, &r);
    return r.x.ax == 0x004F && (r.x.bx & 0x1FF) == (Want & 0x1FF);
}

BOOL GfxInit(int Width, int Height)
{
    BOOL ok;
    if (!HandTaken) { HandTaken = TRUE; _fmemcpy(&Handed, ICA, sizeof(Handed)); ICA->Mark = 0; }
    GfxKept = FALSE;
    Planar = FALSE; Hi = FALSE; Reduce = FALSE;
    Mono = Set.Depth == 2;
    if (GfxForceVga || !stricmp(Set.Display, "VGA")) return VgaInit();
    ok = GfxVesa(Width, Height);
    if (!ok && Width == 640) ok = VgaInit();        /* the last resort: every card does VGA */
    else if (ok && Set.Depth != 256) { Reduce = TRUE; GfxPalette(); }
    if (GfxKept && Handed.Kind != ModeKind()) GfxKept = FALSE;      /* (the same mode, drawn another way: start afresh) */
    Handed.Mark = 0;                    /* (only the first time: a later change of size sets the mode) */
    return ok;
}

static BOOL GfxVesa(int Width, int h)
{
    union REGS r;
    struct SREGS s;
    WORD found = 0, m, std = Width == 800 ? 0x103 : Width == 1024 ? 0x105 : Width == 1280 ? (h == 1024 ? 0x107 : 0) : 0x101;
    int i, listed = 0;
    BOOL known = FALSE;         /* the mode's size is known from its mode information */
    segread(&s);
    GfxWhy[0] = 0;
    memset(&Info, 0, sizeof(Info));
    memcpy(Info.Sig, "VBE2", 4);
    r.x.ax = 0x4F00;
    s.es = FP_SEG((void FAR *)&Info); r.x.di = FP_OFF((void FAR *)&Info);
    int86x(0x10, &r, &r, &s);
    if (r.x.ax != 0x004F || memcmp(Info.Sig, "VESA", 4)) {
        sprintf(GfxWhy, "The video card has no VESA BIOS (INT 10h 4F00h gave %04Xh).", r.x.ax);
        return NativeInit(Width, h);
    }
    /* any mode of the right size in 256 colours, from the card's list (its own numbers come first,
       then the standard one); a mode without the optional size information, or one whose size is
       blank, counts if it's the standard number (101h, 103h): VESA 1.0 and 1.1 BIOSes leave it out */
    for (i = 0; Info.Modes && Info.Modes[i] != 0xFFFF && i < 200; i++) {
        m = Info.Modes[i];
        if (m == std) listed = 1;
        if (!ModeInfo(m) || !(Mode.Attr & 1)) continue;
        if ((Mode.Attr & 2) && Mode.Bpp == 8 && Mode.W == Width && Mode.H == h && Mode.Planes <= 1 && Mode.Model != 3) { found = m; known = TRUE; break; }
    }
    if (!found && std && ModeInfo(std)) {
        if ((Mode.Attr & 2) && Mode.W == Width && Mode.Bpp == 8) { found = std; known = TRUE; }
        else if (!(Mode.Attr & 2) || !Mode.W) found = std;     /* the standard number, size left out */
    }
    if (!found && listed && std) found = std;
    if (!found) {
        sprintf(GfxWhy, "VESA %d.%d BIOS, but no %d x %d mode in 256 colours (%s).", Info.Version >> 8, Info.Version & 0xFF,
                Width, h, listed ? "101h/103h listed, not usable" : "not in its list of modes");
        if (NativeInit(Width, h)) return TRUE;
        /* no 256 colours at this size: a high-colour one (1280 x 720 is only offered so, on most BIOSes) */
        for (i = 0; Info.Modes && Info.Modes[i] != 0xFFFF && i < 200; i++) {
            m = Info.Modes[i];
            if (!ModeInfo(m) || (Mode.Attr & 3) != 3) continue;
            if ((Mode.Bpp == 16 || Mode.Bpp == 15) && Mode.Model == 6 && Mode.W == Width && Mode.H == h && Mode.Rest[0]) { found = m; known = TRUE; break; }
        }
        if (!found) return FALSE;
        Hi = TRUE;
        RBits = Mode.Rest[0]; RPos = Mode.Rest[1]; GBits = Mode.Rest[2]; GPos = Mode.Rest[3]; BBits = Mode.Rest[4]; BPos = Mode.Rest[5];
    }
    if (!ModeInfo(found)) memset(&Mode, 0, sizeof(Mode));
    if (KeepMode(found, Width, h)) { GfxKept = TRUE; r.x.ax = 0x004F; }
    else { r.x.ax = 0x4F02; r.x.bx = found; int86(0x10, &r, &r); }
    if (r.x.ax != 0x004F) {
        sprintf(GfxWhy, "VESA %d.%d BIOS: setting mode %Xh failed (%04Xh).", Info.Version >> 8, Info.Version & 0xFF, found, r.x.ax);
        return FALSE;
    }
    ScreenW = known ? Mode.W : Width; ScreenH = known ? Mode.H : h;
    Pitch = Mode.Pitch >= ScreenW * (Hi ? 2 : 1) ? Mode.Pitch : (WORD)(ScreenW * (Hi ? 2 : 1));
    /* the window to draw through: A if it can be read and written, else B if that can */
    WinNo = 0;
    if ((Mode.WinA & 7) != 7 && (Mode.WinB & 7) == 7) WinNo = 1;
    WinSeg = WinNo ? (Mode.SegB ? Mode.SegB : 0xA000) : (Mode.SegA ? Mode.SegA : 0xA000);
    BankStep = Mode.Gran && Mode.Gran <= 64 ? (WORD)(64 / Mode.Gran) : 1;
    CurBank = -1;
    Clip = MkRect(0, 0, ScreenW, ScreenH);
    DisplayAttach(Mode.Gran && Mode.Gran <= 64 ? Mode.Gran : 64, WinNo ? 0 : (WORD)(Mode.WinFunc & 0xFFFF), WinNo ? 0 : (WORD)(Mode.WinFunc >> 16));
    GfxPalette();
    return TRUE;
}

void GfxText(void)
{
    union REGS r;
    ICA->Mark = 0;
    if (NativeSeg && !Planar) { BankFn = NULL; DrvCall(NativeSeg, 4, 0, 0, 0, 0); }
    Planar = FALSE; Hi = FALSE;
    r.x.ax = 0x0003;
    int86(0x10, &r, &r);
}

/* banks: through the display driver if there is one (a register or two on the card), else the BIOS */

static void BiosBank(int b)
{
    union REGS r;
    r.x.ax = 0x4F05; r.x.bx = WinNo; r.x.dx = (WORD)(b * BankStep);
    int86(0x10, &r, &r);
}

DWORD BankSwitches;             /* (counted, for GFXBENCH) */
static void SetBank(int b)
{
    if (b == CurBank) return;
    CurBank = b;
    BankSwitches++;
    if (BankFn) BankFn((WORD)b, 0, 0, 0);
    else BiosBank(b);
}

/* takes on a display driver (Seg 0: none), if the banks it switches are the ones the BIOS switches:
   bytes written through it at the start of banks 1 and 2 must read back through the BIOS */
BOOL GfxTryBanks(WORD Seg)
{
    BYTE FAR *p = (BYTE FAR *)MK_FP(WinSeg, 0);
    BYTE keep1, keep2, got1, got2;
    BOOL ok;
    BankFn = NULL;
    CurBank = -1;
    if (!Seg) return TRUE;
    if ((DWORD)Pitch * ScreenH < 3UL * 65536UL) return FALSE;
    BiosBank(1); keep1 = *p;
    BiosBank(2); keep2 = *p;
    {
        int (__far *fn)(WORD, WORD, WORD, WORD) = (int (__far *)(WORD, WORD, WORD, WORD))MK_FP(Seg, ((WORD FAR *)MK_FP(Seg, 0x108))[1]);
        fn(1, 0, 0, 0); *p = 0x5A;
        fn(2, 0, 0, 0); *p = 0xA5;
        BiosBank(1); got1 = *p; *p = keep1;
        BiosBank(2); got2 = *p; *p = keep2;
        ok = got1 == 0x5A && got2 == 0xA5;
        if (ok) BankFn = fn;
    }
    BiosBank(0);
    CurBank = 0;
    return ok;
}

/* ------------------------------------------------------------------ the palette */
static const BYTE Base16[16][3] = {
    {0,0,0},{128,0,0},{0,128,0},{128,128,0},{0,0,128},{128,0,128},{0,128,128},{192,192,192},
    {128,128,128},{255,0,0},{0,255,0},{255,255,0},{0,0,255},{255,0,255},{0,255,255},{255,255,255}
};
static BYTE PalR[256], PalG[256], PalB[256];
static void MapColour(int i);
static WORD HiColour(BYTE r, BYTE g, BYTE b);
static BOOL HiStale;
void SetPaletteEntry(BYTE i, BYTE r, BYTE g, BYTE b)
{
    if (Planar || Reduce) { PalR[i] = r; PalG[i] = g; PalB[i] = b; MapColour(i); return; }     /* 16 or 2 colours: the DAC keeps the 16 */
    if (Hi) { PalR[i] = r; PalG[i] = g; PalB[i] = b; Pal16[i] = HiColour(r, g, b); HiStale = TRUE; return; }
    outp(0x3C8, i);
    outp(0x3C9, r >> 2); outp(0x3C9, g >> 2); outp(0x3C9, b >> 2);
}

BOOL PalHold;            /* TRUE: GfxPalette only works the colours out (the desktop is drawn behind the logo) */

void GfxPalette(void)
{
    int i;
    for (i = 0; i < 256; i++) {
        BYTE r, g, b;
        if (i < 16) { r = Base16[i][0]; g = Base16[i][1]; b = Base16[i][2]; }
        else if (i < C_GREYS) { int k = i - C_CUBE; r = (BYTE)(k / 36 * 51); g = (BYTE)(k / 6 % 6 * 51); b = (BYTE)(k % 6 * 51); }
        else if (i < C_ANIM) { r = g = b = (BYTE)(8 + (i - C_GREYS) * 11); }
        else { r = 0; g = 0; b = 0; }
        PalR[i] = r; PalG[i] = g; PalB[i] = b;
        if (Planar || Reduce) MapColour(i);
        if (Hi) { Pal16[i] = HiColour(r, g, b); HiStale = TRUE; }
        else if (!Planar && !Reduce && !PalHold) SetPaletteEntry((BYTE)i, r, g, b);
    }
    if (Hi) for (i = 0; i < 16; i++) BasePix[i] = HiColour(Base16[i][0], Base16[i][1], Base16[i][2]);
    else if (Planar || Reduce) for (i = 0; i < 16; i++) { outp(0x3C8, i); outp(0x3C9, Base16[i][0] >> 2); outp(0x3C9, Base16[i][1] >> 2); outp(0x3C9, Base16[i][2] >> 2); }
}

void PaletteRGB(BYTE i, BYTE *r, BYTE *g, BYTE *b) { *r = PalR[i]; *g = PalG[i]; *b = PalB[i]; }

BYTE NearestColor(BYTE r, BYTE g, BYTE b)
{
    int i, best = 0;
    long bd = 0x7FFFFFFFL;
    for (i = 0; i < C_ANIM; i++) {
        long dr = (long)PalR[i] - r, dg = (long)PalG[i] - g, db = (long)PalB[i] - b;
        long d = dr * dr * 3 + dg * dg * 4 + db * db * 2;
        if (d < bd) { bd = d; best = i; }
    }
    return (BYTE)best;
}


/* ------------------------------------------------------------------ standard VGA: 640 x 480, 16 colours
   The VGA driver every card has (Setup uses it, and Apex97 falls back on it): mode 12h, four bit planes.
   Each of Apex97's 256 colours is shown as a 4 x 4 ordered dither of two of the 16, worked out from the
   palette (so even the start-up screens come out recognisably); colours 0-15 are the 16 themselves. */
static BYTE __near MapA[256], __near MapB[256], __near MapL[256];      /* (near: looked up for every pixel) */
static volatile BYTE Latched;   /* a read into it fills the VGA's latches (and can't be optimised away) */    /* two of the 16, and how many of 16 dots are the second */
static const BYTE Bayer[4][4] = { {0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5} };
#define VGACOL(c, x, y) (Bayer[(y) & 3][(x) & 3] < MapL[c] ? MapB[c] : MapA[c])
BOOL GfxIsVga(void) { return Planar; }

static void Gr(BYTE i, BYTE v) { outp(0x3CE, i); outp(0x3CF, v); }
static void SeqW(BYTE i, BYTE v) { outp(0x3C4, i); outp(0x3C5, v); }

static int Near16(int r, int g, int b)
{
    int i, best = 0;
    long bd = 0x7FFFFFFFL;
    for (i = 0; i < 16; i++) {
        long dr = (long)Base16[i][0] - r, dg = (long)Base16[i][1] - g, db = (long)Base16[i][2] - b;
        long d = dr * dr * 3 + dg * dg * 4 + db * db * 2;
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

static void MapColour(int i)
{
    int r = PalR[i], g = PalG[i], b = PalB[i], a, c, t;
    long num, den;
    if (Mono) {
        /* black and white: by brightness, with more contrast than straight (so the grey of the windows
           is white, the navy of a title black, and the text on them stays clear); between, a dither */
        long lum = (r * 30L + g * 59L + b * 11L) / 100;
        if (i < 16 && r == Base16[i][0] && g == Base16[i][1] && b == Base16[i][2]) {     /* the 16 themselves: solid */
            MapA[i] = MapB[i] = (BYTE)(lum > 140 ? 15 : 0); MapL[i] = 0;
            return;
        }
        t = (int)((lum - 64) * 16 / (176 - 64));
        MapA[i] = 0; MapB[i] = 15; MapL[i] = (BYTE)MAX(0, MIN(16, t));
        if (MapL[i] == 16) { MapA[i] = 15; MapL[i] = 0; }
        return;
    }
    if (i < 16 && r == Base16[i][0] && g == Base16[i][1] && b == Base16[i][2]) { MapA[i] = MapB[i] = (BYTE)i; MapL[i] = 0; return; }
    a = Near16(r, g, b);
    /* the second colour: on the far side of the wanted one from the first */
    c = Near16(MAX(0, MIN(255, 2 * r - Base16[a][0])), MAX(0, MIN(255, 2 * g - Base16[a][1])), MAX(0, MIN(255, 2 * b - Base16[a][2])));
    MapA[i] = (BYTE)a; MapB[i] = (BYTE)c; MapL[i] = 0;
    if (c == a) return;
    num = (long)(r - Base16[a][0]) * (Base16[c][0] - Base16[a][0]) + (long)(g - Base16[a][1]) * (Base16[c][1] - Base16[a][1]) + (long)(b - Base16[a][2]) * (Base16[c][2] - Base16[a][2]);
    den = (long)(Base16[c][0] - Base16[a][0]) * (Base16[c][0] - Base16[a][0]) + (long)(Base16[c][1] - Base16[a][1]) * (Base16[c][1] - Base16[a][1]) + (long)(Base16[c][2] - Base16[a][2]) * (Base16[c][2] - Base16[a][2]);
    t = den ? (int)((num * 16 + den / 2) / den) : 0;
    MapL[i] = (BYTE)MAX(0, MIN(16, t));
}

static BOOL VgaInit(void)
{
    union REGS r;
    int i;
    if (KeepMode(0x12, 640, 480)) GfxKept = TRUE;
    else { r.x.ax = 0x0012; int86(0x10, &r, &r); }
    r.h.ah = 0x0F; int86(0x10, &r, &r);
    if ((r.h.al & 0x7F) != 0x12) { strcat(GfxWhy, " No VGA either."); return FALSE; }
    inp(0x3DA);
    for (i = 0; i < 16; i++) { outp(0x3C0, i); outp(0x3C0, i); }     /* attribute palette: colour i is DAC entry i */
    outp(0x3C0, 0x20);
    Planar = TRUE;
    ScreenW = 640; ScreenH = 480; Pitch = 80;
    Clip = MkRect(0, 0, ScreenW, ScreenH);
    Gr(3, 0); Gr(5, 0); Gr(8, 0xFF); SeqW(2, 0x0F);
    strcpy(DisplayName, "Standard VGA (16 colours)");
    GfxPalette();
    return TRUE;
}

/* a row of pixels (already clipped): colour c dithered, or from Src (C_CLEAR skipped if Clear).
   The row's bytes are worked out first, four planes each; then whole bytes go a plane at a time (the
   plane chosen once for the row, not once a byte: every OUT is slow, and slower still in a virtual
   machine); only the bytes at the ends, or with see-through pixels, need the bit mask and the latches. */
static BYTE RowPl[4][82], RowMask[82];
static void PlanarRow(int x, int y, int w, BYTE c, const BYTE FAR *Src, BOOL Clear)
{
    int x1 = x + w, g0 = x >> 3, g1 = (x1 - 1) >> 3, g, k, partial = 0;
    volatile BYTE FAR *v = (volatile BYTE FAR *)MK_FP(0xA000, (WORD)(y * 80));
    const BYTE *bay = Bayer[y & 3];
    for (g = g0; g <= g1; g++) {
        BYTE p0 = 0, p1 = 0, p2 = 0, p3 = 0, mask = 0, bit = 0x80;
        int j, px = g << 3;
        for (j = 0; j < 8; j++, px++, bit >>= 1) {
            BYTE ci, col;
            if (px < x || px >= x1) continue;
            ci = Src ? Src[px - x] : c;
            if (Src && Clear && ci == C_CLEAR) continue;
            col = bay[px & 3] < MapL[ci] ? MapB[ci] : MapA[ci];
            if (col & 1) p0 |= bit;
            if (col & 2) p1 |= bit;
            if (col & 4) p2 |= bit;
            if (col & 8) p3 |= bit;
            mask |= bit;
        }
        RowPl[0][g - g0] = p0; RowPl[1][g - g0] = p1; RowPl[2][g - g0] = p2; RowPl[3][g - g0] = p3;
        RowMask[g - g0] = mask;
        if (mask && mask != 0xFF) partial = 1;
    }
    /* whole bytes: a plane at a time */
    Gr(8, 0xFF);
    for (k = 0; k < 4; k++) {
        SeqW(2, (BYTE)(1 << k));
        for (g = g0; g <= g1; g++) if (RowMask[g - g0] == 0xFF) v[g] = RowPl[k][g - g0];
    }
    /* the rest: the bit mask, the latches loaded from the byte first */
    if (partial) for (g = g0; g <= g1; g++) {
        BYTE m = RowMask[g - g0];
        if (!m || m == 0xFF) continue;
        Gr(8, m);
        Latched = v[g];
        for (k = 0; k < 4; k++) { SeqW(2, (BYTE)(1 << k)); v[g] = RowPl[k][g - g0]; }
    }
    SeqW(2, 0x0F); Gr(8, 0xFF);
}

static BYTE PlanarGet(int x, int y)
{
    WORD off = (WORD)(y * 80 + (x >> 3));
    BYTE bit = (BYTE)(0x80 >> (x & 7)), c = 0;
    int k;
    for (k = 0; k < 4; k++) { Gr(4, (BYTE)k); if (*(BYTE FAR *)MK_FP(0xA000, off) & bit) c |= (BYTE)(1 << k); }
    return c;
}

static void PlanarRead(int x, int y, int w, BYTE FAR *Dst)
{
    int i = 0;
    while (i < w) {                         /* a byte (8 pixels) at a time: its four planes */
        int px = x + i, k, j, n = 8 - (px & 7);
        WORD off = (WORD)(y * 80 + (px >> 3));
        BYTE pl[4];
        for (k = 0; k < 4; k++) { Gr(4, (BYTE)k); pl[k] = *(BYTE FAR *)MK_FP(0xA000, off); }
        if (n > w - i) n = w - i;
        for (j = 0; j < n; j++) {
            BYTE bit = (BYTE)(0x80 >> ((px + j) & 7)), c = 0;
            for (k = 0; k < 4; k++) if (pl[k] & bit) c |= (BYTE)(1 << k);
            Dst[i + j] = c;
        }
        i += n;
    }
}

static void PlanarXor(int x, int y, int w)
{
    int x1 = x + w, gx;
    Gr(3, 0x18);                                        /* XOR with the latches */
    for (gx = x & ~7; gx < x1; gx += 8) {
        BYTE mask = 0;
        int j;
        volatile BYTE FAR *v = (volatile BYTE FAR *)MK_FP(0xA000, (WORD)(y * 80 + (gx >> 3)));
        for (j = 0; j < 8; j++) if (gx + j >= x && gx + j < x1) mask |= (BYTE)(0x80 >> j);
        Gr(8, mask);
        Latched = *v;
        *v = 0xFF;
    }
    Gr(3, 0); Gr(8, 0xFF);
}

/* ------------------------------------------------------------------ high colour (15 or 16 bits a pixel)
   For a size the card only has in high colour (1280 x 720 on most VESA BIOSes): each of Apex97's 256
   colours is turned into the mode's pixel as it's drawn; reading the screen back turns pixels into
   colours again through a small table. */
static WORD HiKey[512];
static BYTE HiVal[512], HiUsed[512];

static WORD HiColour(BYTE r, BYTE g, BYTE b)
{
    return (WORD)(((WORD)(r >> (8 - RBits)) << RPos) | ((WORD)(g >> (8 - GBits)) << GPos) | ((WORD)(b >> (8 - BBits)) << BPos));
}
static int HiSlot(WORD w) { return (int)(((WORD)(w * 40503U) >> 7) & 511); }
static BYTE HiIndex(WORD w)
{
    int k;
    if (HiStale) {
        int i;
        memset(HiUsed, 0, sizeof(HiUsed));
        for (i = 0; i < 256; i++) {             /* the lowest colour number wins for a shared pixel */
            for (k = HiSlot(Pal16[i]); HiUsed[k] && HiKey[k] != Pal16[i]; k = (k + 1) & 511) ;
            if (!HiUsed[k]) { HiUsed[k] = 1; HiKey[k] = Pal16[i]; HiVal[k] = (BYTE)i; }
        }
        HiStale = FALSE;
    }
    for (k = HiSlot(w); HiUsed[k]; k = (k + 1) & 511) if (HiKey[k] == w) return HiVal[k];
    return 0;
}

static BYTE BaseIndex(WORD w) { int i; for (i = 0; i < 16; i++) if (BasePix[i] == w) return (BYTE)i; return 0; }

/* a row of pixels (clipped): one colour, or from Src (C_CLEAR skipped if Clear), or read into Dst, or inverted */
enum { HI_FILL, HI_BLIT, HI_READ, HI_XOR };
static void HiRow(int Op, int x, int y, int w, BYTE c, const BYTE FAR *Src, BOOL Clear, BYTE FAR *Dst)
{
    DWORD off = (DWORD)y * Pitch + (DWORD)x * 2;
    const WORD *pt = Reduce ? BasePix : Pal16;      /* (16 or 2 colours: the pixels are 0-15 already) */
    WORD v = pt[c];
    while (w > 0) {
        WORD o = (WORD)(off & 0xFFFF);
        DWORD room = (0x10000UL - o) / 2;       /* (32768 at a bank's start: too big for an int) */
        int n = room < (DWORD)w ? (int)room : w, i;
        WORD FAR *d = (WORD FAR *)MK_FP(WinSeg, o);
        SetBank((int)(off >> 16));
        switch (Op) {
        case HI_FILL: FastSetW(d, v, (WORD)n); break;
        case HI_BLIT: for (i = 0; i < n; i++) if (!Clear || Src[i] != C_CLEAR) d[i] = pt[Src[i]]; Src += n; break;
        case HI_READ: for (i = 0; i < n; i++) Dst[i] = Reduce ? BaseIndex(d[i]) : HiIndex(d[i]); Dst += n; break;
        case HI_XOR: for (i = 0; i < n; i++) d[i] ^= 0x7BEF; break;
        }
        w -= n; off += (DWORD)n * 2;
    }
}
BOOL GfxFixedColours(void) { return Planar || Hi || Reduce; }     /* colours become pixels as they're drawn (not a palette) */

/* ------------------------------------------------------------------ drawing off the screen
   The window manager paints into a strip of memory and then puts each finished row on the screen in one
   go: every pixel is written to video memory once, after it's final, so nothing is seen being built
   (a background, then what's on it), and the slow trip over the bus is one sequential copy. While it's
   on, everything drawn lands in the strip: OffR is the part of the screen it holds, a row OffR.w long. */
static BYTE FAR *OffBuf;
static WORD OffSize;
static RECT OffR;
static BOOL OffOn;
static BOOL OffRaw;             /* the strip holds the screen's own pixels (an 8-bit mode: 16 colours dithered
                                   as drawn, just as onto the screen); else colours, turned into pixels at the end */
static BOOL RawBlit;            /* BlitRow: the pixels are the screen's own already (the cursor putting back what was under it) */
#define OFFP(px, py) (OffBuf + (WORD)((py) - OffR.y) * (WORD)OffR.w + (WORD)((px) - OffR.x))

/* the strip, made once: 32 rows of the screen (up to 32 K), fewer if memory's short */
WORD OffAlloc(void)
{
    WORD want = (WORD)MIN(32000L, (long)ScreenW * 32);
    if (OffBuf) return OffSize;
    while (want >= (WORD)ScreenW * 8U && (OffBuf = (BYTE FAR *)_fmalloc(want)) == NULL) want /= 2;
    OffSize = OffBuf ? want : 0;
    return OffSize;
}
void OffFree(void) { if (OffBuf) _ffree(OffBuf); OffBuf = NULL; OffSize = 0; OffOn = FALSE; }

/* how many rows of a w-wide piece the strip holds */
int OffRows(int w) { return OffBuf && w > 0 ? (int)(OffSize / (WORD)w) : 0; }

void OffBegin(RECT r)
{
    OffR = r;
    OffOn = OffBuf != NULL && (long)r.w * r.h <= (long)OffSize && r.w > 0 && r.h > 0;
    if (OffOn) Clip = r;
    OffRaw = OffOn && !Planar && !Hi;
}

static BOOL CursorIn(RECT r);
static void CursorErase(void);
static void CursorDraw(void);
static int CursorDepth;
/* the strip, onto the screen (the pointer lifted off first only if it's in the way) */
void OffEnd(void)
{
    int j;
    BOOL lift;
    if (!OffOn) return;
    OffOn = FALSE;
    Clip = OffR;
    lift = CursorDepth == 0 && CursorIn(OffR);
    if (lift) CursorErase();
    RawBlit = OffRaw;
    for (j = 0; j < OffR.h; j++) BlitRow(OffR.x, OffR.y + j, OffR.w, OFFP(OffR.x, OffR.y + j), FALSE);
    RawBlit = FALSE;
    if (lift) CursorDraw();
    Clip = MkRect(0, 0, ScreenW, ScreenH);
}

/* ------------------------------------------------------------------ drawing */
void SetClip(RECT r)
{
    RECT s = OffOn ? OffR : MkRect(0, 0, ScreenW, ScreenH);
    RectAnd(&Clip, &r, &s);
}

/* 16 or 2 colours in a 256-colour mode: a row's colours dithered from them (C_CLEAR kept) */
static BYTE __near RedBuf[1288];
static const BYTE FAR *ReduceRow(int x, int y, int w, BYTE c, const BYTE FAR *Src)
{
    const BYTE *bay = Bayer[y & 3];
    BYTE th[4];
    BYTE *o = RedBuf;
    int i;
    if (w > 1280) w = 1280;
    for (i = 0; i < 4; i++) th[i] = bay[(x + i) & 3];      /* the dither's thresholds, from this row's start */
    if (!Src) { for (i = 0; i < w; i++) o[i] = th[i & 3] < MapL[c] ? MapB[c] : MapA[c]; }
    else for (i = 0; i < w; i++) {
        BYTE ci = Src[i];
        if (ci == C_CLEAR) o[i] = C_CLEAR;
        else { BYTE l = MapL[ci]; o[i] = l && th[i & 3] < l ? MapB[ci] : MapA[ci]; }
    }
    return (const BYTE FAR *)RedBuf;
}

/* 8-bit pixels to the screen, banked (already clipped) */
static void Raw8(int x, int y, int w, const BYTE FAR *Src, BOOL Clear)
{
    DWORD off = (DWORD)y * Pitch + (DWORD)x;
    while (w > 0) {
        WORD o = (WORD)(off & 0xFFFF);
        DWORD room = 0x10000UL - o;
        int n = (DWORD)w < room ? w : (int)room;
        BYTE FAR *d = (BYTE FAR *)MK_FP(WinSeg, o);
        SetBank((int)(off >> 16));
        if (!Clear) FastCopy(d, Src, (WORD)n);
        else TransCopy(d, Src, (WORD)n);
        Src += n; w -= n; off += n;
    }
}

/* a run of pixels on one row, already clipped */
static void Span(int x, int y, int w, BYTE c)
{
    DWORD off = (DWORD)y * Pitch + (DWORD)x;
    if (OffOn) {
        if (OffRaw && Reduce) {
            if (MapL[c]) { FastCopy(OFFP(x, y), ReduceRow(x, y, w, c, NULL), (WORD)w); return; }
            c = MapA[c];
        }
        FastSet(OFFP(x, y), c, (WORD)w);
        return;
    }
    if (Planar) { PlanarRow(x, y, w, c, NULL, FALSE); return; }
    if (Reduce) {       /* a colour of its own: the dither; one of the 16, just that */
        if (MapL[c]) {
            const BYTE FAR *r = ReduceRow(x, y, w, c, NULL);
            if (Hi) HiRow(HI_BLIT, x, y, w, 0, r, FALSE, NULL); else Raw8(x, y, w, r, FALSE);
            return;
        }
        c = MapA[c];
    }
    if (Hi) { HiRow(HI_FILL, x, y, w, c, NULL, FALSE, NULL); return; }
    while (w > 0) {
        WORD o = (WORD)(off & 0xFFFF);
        DWORD room = 0x10000UL - o;
        int n = (DWORD)w < room ? w : (int)room;
        SetBank((int)(off >> 16));
        FastSet(MK_FP(WinSeg, o), c, (WORD)n);
        w -= n; off += n;
    }
}

void HLine(int x, int y, int w, BYTE c)
{
    int x1 = x + w;
    if (y < Clip.y || y >= Clip.y + Clip.h) return;
    if (x < Clip.x) x = Clip.x;
    if (x1 > Clip.x + Clip.w) x1 = Clip.x + Clip.w;
    if (x1 > x) Span(x, y, x1 - x, c);
}

void FillRect(int x, int y, int w, int h, BYTE c)
{
    RECT r = MkRect(x, y, w, h), o;
    int j;
    if (!RectAnd(&o, &r, &Clip)) return;
    for (j = 0; j < o.h; j++) Span(o.x, o.y + j, o.w, c);
}

void PutPixel(int x, int y, BYTE c)
{
    DWORD off;
    if (!RectHit(&Clip, x, y)) return;
    if (OffOn) { *OFFP(x, y) = OffRaw && Reduce ? VGACOL(c, x, y) : c; return; }
    if (Planar) { BYTE one = MapA[c]; PlanarRow(x, y, 1, 0, (BYTE FAR *)&one, FALSE); return; }    /* (MapA of 0-15 is itself) */
    if (Reduce) c = VGACOL(c, x, y);
    if (Hi) { HiRow(HI_FILL, x, y, 1, c, NULL, FALSE, NULL); return; }
    off = (DWORD)y * Pitch + (DWORD)x;
    SetBank((int)(off >> 16));
    *(BYTE FAR *)MK_FP(WinSeg, (WORD)(off & 0xFFFF)) = c;
}

BYTE GetPixel(int x, int y)
{
    DWORD off;
    if (x < 0 || y < 0 || x >= ScreenW || y >= ScreenH) return 0;
    if (OffOn && RectHit(&OffR, x, y)) return *OFFP(x, y);
    if (Planar) return PlanarGet(x, y);
    if (Hi) { BYTE b; HiRow(HI_READ, x, y, 1, 0, NULL, FALSE, (BYTE FAR *)&b); return b; }
    off = (DWORD)y * Pitch + (DWORD)x;
    SetBank((int)(off >> 16));
    return *(BYTE FAR *)MK_FP(WinSeg, (WORD)(off & 0xFFFF));
}

void VLine(int x, int y, int h, BYTE c)
{
    DWORD off;
    int y1 = y + h;
    if (OffOn) {                        /* down the strip */
        BYTE FAR *d;
        BOOL dith = OffRaw && Reduce && MapL[c];
        if (OffRaw && Reduce && !dith) c = MapA[c];
        if (x < Clip.x || x >= Clip.x + Clip.w) return;
        if (y < Clip.y) y = Clip.y;
        if (y1 > Clip.y + Clip.h) y1 = Clip.y + Clip.h;
        for (d = y < y1 ? OFFP(x, y) : NULL; y < y1; y++, d += OffR.w) *d = dith ? VGACOL(c, x, y) : c;
        return;
    }
    if (Planar || Hi || (Reduce && MapL[c])) { FillRect(x, y, 1, h, c); return; }
    if (Reduce) c = MapA[c];
    if (x < Clip.x || x >= Clip.x + Clip.w) return;
    if (y < Clip.y) y = Clip.y;
    if (y1 > Clip.y + Clip.h) y1 = Clip.y + Clip.h;
    off = (DWORD)y * Pitch + (DWORD)x;
    for (; y < y1; y++, off += Pitch) {     /* straight down the screen, the bank changed only as it's crossed */
        SetBank((int)(off >> 16));
        *(BYTE FAR *)MK_FP(WinSeg, (WORD)off) = c;
    }
}
void FrameRect(int x, int y, int w, int h, BYTE c)
{
    HLine(x, y, w, c); HLine(x, y + h - 1, w, c);
    VLine(x, y + 1, h - 2, c); VLine(x + w - 1, y + 1, h - 2, c);
}

/* a run of one row inverted (clipped), straight in video memory */
static void XorSpan(int x, int y, int w)
{
    DWORD off;
    int x1 = x + w;
    if (y < Clip.y || y >= Clip.y + Clip.h) return;
    if (x < Clip.x) x = Clip.x;
    if (x1 > Clip.x + Clip.w) x1 = Clip.x + Clip.w;
    if (x1 <= x) return;
    w = x1 - x;
    if (OffOn) { BYTE FAR *d = OFFP(x, y); while (w--) *d++ ^= 0x0F; return; }
    if (Planar) { PlanarXor(x, y, w); return; }
    if (Hi) { HiRow(HI_XOR, x, y, w, 0, NULL, FALSE, NULL); return; }
    off = (DWORD)y * Pitch + (DWORD)x;
    while (w > 0) {
        WORD o = (WORD)(off & 0xFFFF);
        DWORD room = 0x10000UL - o;
        int n = (DWORD)w < room ? w : (int)room, i;
        BYTE FAR *d = (BYTE FAR *)MK_FP(WinSeg, o);
        SetBank((int)(off >> 16));
        for (i = 0; i < n; i++) d[i] ^= 0x0F;
        w -= n; off += n;
    }
}

/* the dragging outline, 2 pixels thick: row by row from the top, so the video bank changes only a
   few times (each change is a BIOS call) */
void XorFrame(int x, int y, int w, int h)
{
    int r;
    RECT old = Clip;
    SetClip(MkRect(0, 0, ScreenW, ScreenH));
    for (r = y; r < y + h; r++) {
        if (r < y + 2 || r >= y + h - 2) XorSpan(x, r, w);
        else { XorSpan(x, r, 2); XorSpan(x + w - 2, r, 2); }
    }
    Clip = old;
}

void DotFrame(int x, int y, int w, int h, BYTE c)
{
    int i;
    for (i = 0; i < w; i += 2) { PutPixel(x + i, y, c); PutPixel(x + i, y + h - 1, c); }
    for (i = 0; i < h; i += 2) { PutPixel(x, y + i, c); PutPixel(x + w - 1, y + i, c); }
}

void Bevel(int x, int y, int w, int h, BOOL Sunken)
{
    if (!Sunken) {
        HLine(x, y, w - 1, Sc.Face); VLine(x, y, h - 1, Sc.Face);
        HLine(x + 1, y + 1, w - 3, Sc.Light); VLine(x + 1, y + 1, h - 3, Sc.Light);
        HLine(x, y + h - 1, w, Sc.Dark); VLine(x + w - 1, y, h, Sc.Dark);
        HLine(x + 1, y + h - 2, w - 2, Sc.Shadow); VLine(x + w - 2, y + 1, h - 2, Sc.Shadow);
    } else {
        HLine(x, y, w - 1, Sc.Shadow); VLine(x, y, h - 1, Sc.Shadow);
        HLine(x + 1, y + 1, w - 3, Sc.Dark); VLine(x + 1, y + 1, h - 3, Sc.Dark);
        HLine(x, y + h - 1, w, Sc.Light); VLine(x + w - 1, y, h, Sc.Light);
        HLine(x + 1, y + h - 2, w - 2, Sc.Face); VLine(x + w - 2, y + 1, h - 2, Sc.Face);
    }
}

void Bevel1(int x, int y, int w, int h, BOOL Sunken)
{
    BYTE a = Sunken ? Sc.Shadow : Sc.Light, b = Sunken ? Sc.Light : Sc.Shadow;
    HLine(x, y, w - 1, a); VLine(x, y, h - 1, a);
    HLine(x, y + h - 1, w, b); VLine(x + w - 1, y, h, b);
}

void BlitRow(int x, int y, int w, const BYTE FAR *Src, BOOL Clear)
{
    int x1 = x + w, skip = 0;
    if (y < Clip.y || y >= Clip.y + Clip.h) return;
    if (x < Clip.x) { skip = Clip.x - x; x = Clip.x; }
    if (x1 > Clip.x + Clip.w) x1 = Clip.x + Clip.w;
    if (x1 <= x) return;
    Src += skip;
    w = x1 - x;
    if (OffOn) {
        if (OffRaw && Reduce && !RawBlit) Src = ReduceRow(x, y, w, 0, Src);
        if (Clear) TransCopy(OFFP(x, y), Src, (WORD)w); else FastCopy(OFFP(x, y), Src, (WORD)w);
        return;
    }
    if (Planar) { PlanarRow(x, y, w, 0, Src, Clear); return; }
    if (Reduce && !RawBlit) Src = ReduceRow(x, y, w, 0, Src);
    if (Hi) { HiRow(HI_BLIT, x, y, w, 0, Src, Clear, NULL); return; }
    Raw8(x, y, w, Src, Clear);
}

void ReadRow(int x, int y, int w, BYTE FAR *Dst)
{
    DWORD off = (DWORD)y * Pitch + (DWORD)x;
    if (OffOn && y >= OffR.y && y < OffR.y + OffR.h && x >= OffR.x && x + w <= OffR.x + OffR.w) { FastCopy(Dst, OFFP(x, y), (WORD)w); return; }
    if (Planar) { PlanarRead(x, y, w, Dst); return; }
    if (Hi) { HiRow(HI_READ, x, y, w, 0, NULL, FALSE, Dst); return; }
    while (w > 0) {
        WORD o = (WORD)(off & 0xFFFF);
        DWORD room = 0x10000UL - o;
        int n = (DWORD)w < room ? w : (int)room;
        SetBank((int)(off >> 16));
        FastCopy(Dst, MK_FP(WinSeg, o), (WORD)n);
        Dst += n; w -= n; off += n;
    }
}

void Line(int x0, int y0, int x1, int y1, BYTE c)
{
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        int e2;
        PutPixel(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void Ellipse(int x, int y, int w, int h, BYTE c, BOOL Filled)
{
    long a = w / 2, b = h / 2, cx = x + a, cy = y + b;
    long px, py, a2 = a * a, b2 = b * b;
    if (a <= 0 || b <= 0) { FillRect(x, y, MAX(w, 1), MAX(h, 1), c); return; }
    for (py = -b; py <= b; py++) {
        /* the half-width of this row: a * sqrt(1 - py^2 / b^2) */
        long t = a2 - a2 * py * py / b2, lo = 0, hi = a;
        while (lo < hi) { long m = (lo + hi + 1) / 2; if (m * m <= t) lo = m; else hi = m - 1; }
        px = lo;
        if (Filled) HLine((int)(cx - px), (int)(cy + py), (int)(2 * px + 1), c);
        else {
            PutPixel((int)(cx - px), (int)(cy + py), c);
            PutPixel((int)(cx + px), (int)(cy + py), c);
        }
    }
    if (!Filled) {      /* the top and bottom need filling in where the curve is flat */
        for (px = -a; px <= a; px++) {
            long t = b2 - b2 * px * px / a2, lo = 0, hi = b;
            while (lo < hi) { long m = (lo + hi + 1) / 2; if (m * m <= t) lo = m; else hi = m - 1; }
            PutPixel((int)(cx + px), (int)(cy - lo), c);
            PutPixel((int)(cx + px), (int)(cy + lo), c);
        }
    }
}

/* scanline flood fill, inside Area (screen coordinates) */
void FloodFill(int x, int y, BYTE c, RECT Area)
{
    int (FAR *stack)[2];                /* (made when it's wanted: Paint's alone) */
    int sp = 0;
    BYTE old;
    RECT keep = Clip;
    if (!RectHit(&Area, x, y)) return;
    old = GetPixel(x, y);
    if (old == c) return;
    if ((stack = (int (FAR *)[2])_fmalloc(1200 * 2 * sizeof(int))) == NULL) return;
    SetClip(Area);
    stack[sp][0] = x; stack[sp][1] = y; sp++;
    while (sp > 0) {
        int lx, rx, i;
        sp--;
        x = stack[sp][0]; y = stack[sp][1];
        if (GetPixel(x, y) != old) continue;
        lx = x; rx = x;
        while (lx > Area.x && GetPixel(lx - 1, y) == old) lx--;
        while (rx < Area.x + Area.w - 1 && GetPixel(rx + 1, y) == old) rx++;
        HLine(lx, y, rx - lx + 1, c);
        for (i = -1; i <= 1; i += 2) {
            int ny = y + i, xx;
            BOOL in = FALSE;
            if (ny < Area.y || ny >= Area.y + Area.h) continue;
            for (xx = lx; xx <= rx; xx++) {
                BOOL m = GetPixel(xx, ny) == old;
                if (m && !in && sp < 1200) { stack[sp][0] = xx; stack[sp][1] = ny; sp++; }
                in = m;
            }
        }
    }
    Clip = keep;
    _ffree(stack);
}

/* ------------------------------------------------------------------ pictures */
void DrawPic(const PIC *p, int x, int y)
{
    int j, j0, j1;
    if (!p->Bits || x >= Clip.x + Clip.w || x + p->W <= Clip.x) return;
    j0 = MAX(0, Clip.y - y); j1 = MIN(p->H, Clip.y + Clip.h - y);     /* (only the rows inside) */
    for (j = j0; j < j1; j++) BlitRow(x, y + j, p->W, p->Bits + (DWORD)j * p->W, TRUE);
}

void DrawPicDim(const PIC *p, int x, int y, BYTE Tint)
{
    int i, j;
    static BYTE row[64];
    if (!p->Bits || p->W > 64) return;
    for (j = 0; j < p->H; j++) {
        const BYTE FAR *s = p->Bits + (DWORD)j * p->W;
        for (i = 0; i < p->W; i++) row[i] = s[i] != C_CLEAR && ((i + j) & 1) ? Tint : s[i];
        BlitRow(x, y + j, p->W, (BYTE FAR *)row, TRUE);
    }
}

/* ------------------------------------------------------------------ text */
int TextWidthN(const FONT *f, const char *s, int n)
{
    int w = 0;
    for (; n > 0 && *s; s++, n--) w += f->Width[(BYTE)*s];
    return w;
}
int TextWidth(const FONT *f, const char *s) { return TextWidthN(f, s, 0x7FFF); }

/* text: a whole line of it a row of pixels at a time (one BlitRow a row, not one a run of each letter:
   the calls cost far more than the pixels) */
static BYTE __near TextRow[1288];
/* Apex Plus! 97's smooth fonts: in the big ones, each empty pixel in a stair-step's corner (set pixels on
   two sides of it, at right angles) gets a colour part-way between the text's and what's behind it, which
   takes the jaggedness off curves and slopes. In the strip, in 256 colours (the screen's own colours are
   at hand there to mix between); the mixes are remembered, the nearest colour being slow to find. */
BOOL Smooth;
static struct { BYTE Fg, Bg, Out, Ok; } MixCache[256];
static BYTE Mix(BYTE fg, BYTE bg)
{
    int h = (fg * 31 + bg * 7) & 255;
    if (!MixCache[h].Ok || MixCache[h].Fg != fg || MixCache[h].Bg != bg) {
        MixCache[h].Fg = fg; MixCache[h].Bg = bg; MixCache[h].Ok = 1;
        MixCache[h].Out = NearestColor((BYTE)((PalR[fg] * 2 + PalR[bg] * 3) / 5), (BYTE)((PalG[fg] * 2 + PalG[bg] * 3) / 5), (BYTE)((PalB[fg] * 2 + PalB[bg] * 3) / 5));
    }
    return MixCache[h].Out;
}
static BOOL GlyphBit(const BYTE FAR *g, int stride, int w, int h, int i, int r) { return i >= 0 && i < w && r >= 0 && r < h && (g[r * stride + (i >> 3)] & (0x80 >> (i & 7))); }
static void SmoothGlyph(const FONT *f, BYTE ch, int cx, int y, int j, int j1, int x0, int x1, BYTE c)
{
    int w = f->Width[ch], stride = (w + 7) >> 3, h = f->Height, r, i;
    const BYTE FAR *g = f->Bits + f->Offset[ch];
    if (c >= C_ANIM) return;
    for (r = j; r < j1; r++) {
        BYTE FAR *d = OffBuf + (WORD)(y + r - OffR.y) * (WORD)OffR.w + (WORD)(cx - OffR.x);
        for (i = 0; i < w; i++) {
            BOOL l, rt, u, dn;
            if (cx + i < x0 || cx + i >= x1 || GlyphBit(g, stride, w, h, i, r)) continue;
            l = GlyphBit(g, stride, w, h, i - 1, r); rt = GlyphBit(g, stride, w, h, i + 1, r);
            u = GlyphBit(g, stride, w, h, i, r - 1); dn = GlyphBit(g, stride, w, h, i, r + 1);
            if ((l || rt) && (u || dn) && !(l && rt) && !(u && dn)) d[i] = Mix(c, d[i]);
        }
    }
}

void DrawTextN(const FONT *f, int x, int y, const char *s, int n, BYTE c)
{
    int len, total = 0, x0, x1, j, j1;
    if (!f->Bits) return;
    if (y >= Clip.y + Clip.h || y + f->Height <= Clip.y || x >= Clip.x + Clip.w) return;
    for (len = 0; len < n && s[len]; len++) total += f->Width[(BYTE)s[len]];
    x0 = MAX(x, Clip.x); x1 = MIN(x + total, Clip.x + Clip.w);
    if (x1 - x0 > 1280) x1 = x0 + 1280;
    if (x1 <= x0) return;
    j = MAX(0, Clip.y - y); j1 = MIN(f->Height, Clip.y + Clip.h - y);
    if (Reduce && !MapL[c] && !Hi && (!OffOn || OffRaw)) c = MapA[c];     /* (one of the 16 itself: written as it is) */
    if (OffOn && !(OffRaw && Reduce && MapL[c])) {                        /* into the strip: as straight to the screen below, with no banks */
        BYTE FAR *base;
        int cx = x, k, r, i, bb;
        base = OffBuf + (WORD)(y + j - OffR.y) * (WORD)OffR.w - (WORD)OffR.x;
        for (k = 0; k < len && cx < x1; k++) {
            BYTE ch = (BYTE)s[k];
            int w = f->Width[ch], stride = (w + 7) >> 3;
            if (w && cx + w > x0) {
                const BYTE FAR *g = f->Bits + f->Offset[ch] + j * stride;
                BYTE FAR *d = base + (WORD)cx;
                BOOL whole = cx >= x0 && cx + w <= x1;
                for (r = j; r < j1; r++, g += stride, d += OffR.w) {
                    if (whole) {
                        for (bb = 0; bb < w; bb += 8) {
                            BYTE bits = g[bb >> 3];
                            BYTE FAR *q = d + bb;
                            for (i = 0; bits; i++, bits <<= 1) if (bits & 0x80) q[i] = c;
                        }
                    } else {
                        BYTE bits = 0;
                        for (i = 0; i < w; i++, bits <<= 1) {
                            if (!(i & 7)) bits = g[i >> 3];
                            if ((bits & 0x80) && cx + i >= x0 && cx + i < x1) d[i] = c;
                        }
                    }
                }
                if (Smooth && f->Height >= 16 && OffRaw && !Reduce) SmoothGlyph(f, ch, cx, y, j, j1, x0, x1, c);
            }
            cx += w;
        }
        return;
    }
    if (!OffOn && !Planar && !Hi && (!Reduce || !MapL[c])) {
        /* the usual case: one solid colour, every row of it in one bank of video memory; then a letter at
           a time, straight to the screen, down its rows */
        DWORD a = (DWORD)(y + j) * Pitch + (DWORD)x0, b = (DWORD)(y + j1 - 1) * Pitch + (DWORD)(x1 - 1);
        if ((a >> 16) == (b >> 16)) {
            BYTE FAR *base;
            int cx = x, k;
            SetBank((int)(a >> 16));
            base = (BYTE FAR *)MK_FP(WinSeg, (WORD)((WORD)a - x0));
            for (k = 0; k < len && cx < x1; k++) {
                BYTE ch = (BYTE)s[k];
                int w = f->Width[ch], stride = (w + 7) >> 3, r, i, bb;
                if (w && cx + w > x0) {
                    const BYTE FAR *g = f->Bits + f->Offset[ch] + j * stride;
                    BYTE FAR *d = base + cx;
                    BOOL whole = cx >= x0 && cx + w <= x1;
                    for (r = j; r < j1; r++, g += stride, d += Pitch) {
                        if (whole) {
                            for (bb = 0; bb < w; bb += 8) {
                                BYTE bits = g[bb >> 3];
                                BYTE FAR *q = d + bb;
                                for (i = 0; bits; i++, bits <<= 1) if (bits & 0x80) q[i] = c;
                            }
                        } else {
                            BYTE bits = 0;
                            for (i = 0; i < w; i++, bits <<= 1) {
                                if (!(i & 7)) bits = g[i >> 3];
                                if ((bits & 0x80) && cx + i >= x0 && cx + i < x1) d[i] = c;
                            }
                        }
                    }
                }
                cx += w;
            }
            return;
        }
    }
    for (; j < j1; j++) {
        int cx = x, k, any = 0;
        BYTE FAR *dst;                  /* where pixel px of the row goes: dst[px] */
        BOOL direct = FALSE;
        if (!OffOn && !Planar && !Hi && (!Reduce || !MapL[c])) {   /* one solid colour, the row in one bank: straight to the screen */
            DWORD off = (DWORD)(y + j) * Pitch + (DWORD)x0;
            WORD o = (WORD)off;
            if ((DWORD)o + (WORD)(x1 - x0) <= 0x10000UL) {
                SetBank((int)(off >> 16));
                dst = (BYTE FAR *)MK_FP(WinSeg, (WORD)(o - x0));
                direct = TRUE;
            }
        }
        if (!direct) { memset(TextRow, C_CLEAR, x1 - x0); dst = (BYTE FAR *)TextRow - x0; }
        for (k = 0; k < len && cx < x1; k++) {
            BYTE ch = (BYTE)s[k];
            int w = f->Width[ch], i, b;
            if (w && cx + w > x0) {
                const BYTE FAR *g = f->Bits + f->Offset[ch] + j * ((w + 7) >> 3);
                if (cx >= x0 && cx + w <= x1) {         /* the whole letter: a byte of its bits at a time */
                    BYTE FAR *o = dst + cx;
                    for (b = 0; b < w; b += 8, o += 8) {
                        BYTE bits = g[b >> 3];
                        for (i = 0; bits; i++, bits <<= 1) if (bits & 0x80) { o[i] = c; any = 1; }
                    }
                } else {                                /* cut by the edge */
                    BYTE bits = 0;
                    for (i = 0; i < w; i++, bits <<= 1) {
                        int px = cx + i;
                        if (!(i & 7)) bits = g[i >> 3];
                        if (!(bits & 0x80) || px < x0) continue;
                        if (px >= x1) break;
                        dst[px] = c; any = 1;
                    }
                }
            }
            cx += w;
        }
        if (any && !direct) BlitRow(x0, y + j, x1 - x0, (BYTE FAR *)TextRow, TRUE);
    }
}
void DrawText(const FONT *f, int x, int y, const char *s, BYTE c) { DrawTextN(f, x, y, s, 0x7FFF, c); }

void DrawTextScaled(const FONT *f, int x, int y, const char *s, BYTE c, int Scale)
{
    for (; *s; s++) {
        BYTE ch = (BYTE)*s;
        int w = f->Width[ch], bpr = (w + 7) / 8, i, j;
        const BYTE FAR *g = f->Bits + f->Offset[ch];
        for (j = 0; j < f->Height; j++, g += bpr)
            for (i = 0; i < w; i++) if (g[i >> 3] & (0x80 >> (i & 7))) FillRect(x + i * Scale, y + j * Scale, Scale, Scale, c);
        x += w * Scale;
    }
}

void DrawTextFit(const FONT *f, int x, int y, const char *s, BYTE c, int MaxW)
{
    int n = (int)strlen(s), dots = TextWidth(f, "...");
    if (TextWidth(f, s) <= MaxW) { DrawText(f, x, y, s, c); return; }
    while (n > 0 && TextWidthN(f, s, n) + dots > MaxW) n--;
    DrawTextN(f, x, y, s, n, c);
    DrawText(f, x + TextWidthN(f, s, n), y, "...", c);
}

void DrawTextCenter(const FONT *f, RECT r, const char *s, BYTE c)
{
    DrawText(f, r.x + (r.w - TextWidth(f, s)) / 2, r.y + (r.h - f->Height) / 2, s, c);
}

/* words wrapped to r.w; '\n' starts a new line */
int DrawTextWrap(const FONT *f, RECT r, const char *s, BYTE c, BOOL Draw)
{
    int y = r.y;
    while (*s) {
        int n = 0, last = 0;
        while (s[n] && s[n] != '\n') {
            if (s[n] == ' ') last = n;
            if (TextWidthN(f, s, n + 1) > r.w) { if (last) n = last; break; }
            n++;
        }
        if (!n && s[0] && s[0] != '\n') n = 1;
        if (Draw) DrawTextN(f, r.x, y, s, n, c);
        y += f->Height + 1;
        s += n;
        if (*s == ' ' || *s == '\n') s++;
    }
    return y - r.y;
}

/* "&File": draws "File" with the F underlined */
void DrawUnderline(const FONT *f, int x, int y, const char *s, BYTE c)
{
    const char *amp = strchr(s, '&');
    if (!amp) { DrawText(f, x, y, s, c); return; }
    DrawTextN(f, x, y, s, (int)(amp - s), c);
    x += TextWidthN(f, s, (int)(amp - s));
    if (amp[1]) {
        int w = f->Width[(BYTE)amp[1]];
        DrawTextN(f, x, y, amp + 1, 1, c);
        HLine(x, y + f->Ascent + 1, w - 1, c);
        DrawText(f, x + w, y, amp + 2, c);
    }
}

/* ------------------------------------------------------------------ the mouse cursor */
int MouseX, MouseY, MouseButtons;
int MousePresses;                       /* left-button presses since the last look (a quick tap can fall between looks) */
static int CursorDepth = 1, CursorX, CursorY, CursorShape;
static BYTE Under[20 * 16];
static BOOL HaveMouse;

/* 16 x 20: '.' see-through, 'X' black, 'o' white */
static const char * const Shapes[CUR_COUNT][21] = {
    {   /* the arrow */
        "Xo..............", "XXo.............", "XoXo............", "XooXo...........", "XoooXo..........",
        "XooooXo.........", "XoooooXo........", "XooooooXo.......", "XoooooooXo......", "XooooooooXo.....",
        "XoooooXXXXXo....", "XooXooXo........", "XoXoXooXo.......", "XXo.XooXo.......", "Xo...XooXo......",
        "o....XooXo......", ".....XXXX.......", "................", "................", "................", "00" },
    {   /* the hourglass */
        "XXXXXXXXXXXo....", "XoooooooooXo....", ".XoooooooXo.....", ".XoXoXoXoXo.....", ".XooXoXoXoo.....",
        "..XooXoXo.......", "...XooXo........", "....XoXo........", "....XooXo.......", "...XooooXo......",
        "..XooooooXo.....", ".XooooXoooXo....", ".XoooXoXooXo....", ".XooXoXoXoXo....", "XoooooooooXo....",
        "XXXXXXXXXXXo....", "................", "................", "................", "................", "00" },
    {   /* the I-beam */
        "XXX.XXX.........", "...X............", "...X............", "...X............", "...X............",
        "...X............", "...X............", "...X............", "...X............", "...X............",
        "...X............", "...X............", "...X............", "...X............", "XXX.XXX.........",
        "................", "................", "................", "................", "................", "37" },
    {   /* left-right */
        "................", "................", "................", "................", "...X......X.....",
        "..XX......XX....", ".XoXXXXXXXXoX...", "XoooooooooooX...", ".XoXXXXXXXXoX...", "..XX......XX....",
        "...X......X.....", "................", "................", "................", "................",
        "................", "................", "................", "................", "................", "C7" },
    {   /* up-down */
        "....X...........", "...XoX..........", "..XoooX.........", ".XXXoXXX........", "...XoX..........",
        "...XoX..........", "...XoX..........", "...XoX..........", "...XoX..........", "...XoX..........",
        ".XXXoXXX........", "..XoooX.........", "...XoX..........", "....X...........", "................",
        "................", "................", "................", "................", "................", "46" },
    {   /* diagonal \ */
        "XXXXXX..........", "XooooX..........", "XoooX...........", "XooXoX..........", "XoX.XoX.........",
        "XX...XoX........", ".......XoX...XX.", "........XoX.XoX.", ".........XoXooX.", "..........XoooX.",
        ".........XooooX.", ".........XXXXXX.", "................", "................", "................",
        "................", "................", "................", "................", "................", "75" },
    {   /* diagonal / */
        ".........XXXXXX.", ".........XooooX.", "..........XoooX.", ".........XoXooX.", "........XoX.XoX.",
        ".......XoX...XX.", "XX...XoX........", "XoX.XoX.........", "XooXoX..........", "XoooX...........",
        "XooooX..........", "XXXXXX..........", "................", "................", "................",
        "................", "................", "................", "................", "................", "75" },
    {   /* crosshair */
        ".......X........", ".......X........", ".......X........", ".......X........", ".......X........",
        ".......X........", "................", "XXXXXX...XXXXXX.", "................", ".......X........",
        ".......X........", ".......X........", ".......X........", ".......X........", ".......X........",
        "................", "................", "................", "................", "................", "77" },
};

/* a set of pointers (Apex Plus! 97's themes): any shape may have its own, in the 16 classic colours,
   and up to 8 frames that turn over (an animated pointer). "A97CUR1", 0, then for each shape: frames
   (0: Apex97's own), the hot spot's x and y, then each frame's 16 x 20 pixels (255 see-through). */
static BYTE FAR *SetBits[CUR_COUNT];
static BYTE SetFrames[CUR_COUNT], SetHot[CUR_COUNT][2];
static int CursorFrame;

BOOL CursorLoad(const char *Path)
{
    FILE *f;
    char sig[8];
    int k;
    CursorHide();
    for (k = 0; k < CUR_COUNT; k++) { if (SetBits[k]) _ffree(SetBits[k]); SetBits[k] = NULL; SetFrames[k] = 0; }
    CursorFrame = 0;
    if (!Path || !Path[0] || (f = fopen(Path, "rb")) == NULL) { CursorShow(); return Path == NULL || !Path[0]; }
    if (fread(sig, 1, 8, f) != 8 || memcmp(sig, "A97CUR1", 7)) { fclose(f); CursorShow(); return FALSE; }
    for (k = 0; k < CUR_COUNT; k++) {
        BYTE h[3];
        static BYTE buf[320];
        int i;
        if (fread(h, 1, 3, f) != 3) break;
        if (!h[0]) continue;
        if (h[0] > 8) h[0] = 8;
        SetBits[k] = (BYTE FAR *)_fmalloc(320U * h[0]);
        for (i = 0; i < h[0]; i++) {
            if (fread(buf, 1, 320, f) != 320) break;
            if (SetBits[k]) _fmemcpy(SetBits[k] + 320U * i, buf, 320);
        }
        if (SetBits[k]) { SetFrames[k] = h[0]; SetHot[k][0] = h[1]; SetHot[k][1] = h[2]; }
    }
    fclose(f);
    CursorShow();
    return TRUE;
}

/* in black and white, each of the 16 colours as black or white */
static BYTE MonoOf(BYTE c) { static const BYTE light[16] = { 0, 0, 0, 1, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 }; return c < 16 && light[c] ? C_WHITE : C_BLACK; }

/* one row of a shape's pixels, as palette indexes (C_CLEAR see-through) */
static void ShapeRow(int Shape, int Frame, int j, BYTE *row)
{
    int i;
    if (SetFrames[Shape]) {
        BYTE FAR *b = SetBits[Shape] + 320U * (Frame % SetFrames[Shape]) + j * 16;
        for (i = 0; i < 16; i++) { BYTE c = b[i]; row[i] = c >= 16 ? C_CLEAR : Set.Depth == 2 ? MonoOf(c) : c; }
        return;
    }
    for (i = 0; i < 16; i++) {
        char p = Shapes[Shape][j][i];
        row[i] = p == 'X' ? C_BLACK : p == 'o' ? C_WHITE : C_CLEAR;
    }
}

BOOL CursorPreview(int Shape, int Frame, int x, int y, int Scale)
{
    int i, j, k;
    static BYTE row[16], big[64];
    if (Scale < 1 || Scale > 4) Scale = 1;
    for (j = 0; j < 20; j++) {
        ShapeRow(Shape, Frame, j, row);
        for (i = 0; i < 16 * Scale; i++) big[i] = row[i / Scale];
        RawBlit = TRUE;
        for (k = 0; k < Scale; k++) BlitRow(x, y + j * Scale + k, 16 * Scale, (BYTE FAR *)big, TRUE);
        RawBlit = FALSE;
    }
    return SetFrames[Shape] > 1;
}

void CursorTick(void)
{
    static DWORD last;
    DWORD t = Ticks();
    if (SetFrames[CursorShape] < 2 || t - last < 3) return;
    last = t;
    CursorHide();
    CursorFrame++;
    CursorShow();
}

static void HotSpot(int Shape, int *hx, int *hy)
{
    const char *h = Shapes[Shape][20];
    if (SetFrames[Shape]) { *hx = SetHot[Shape][0]; *hy = SetHot[Shape][1]; return; }
    *hx = h[0] >= 'A' ? h[0] - 'A' + 10 : h[0] - '0';
    *hy = h[1] >= 'A' ? h[1] - 'A' + 10 : h[1] - '0';
}

static BOOL CursorIn(RECT r)
{
    RECT c = MkRect(CursorX, CursorY, 16, 20);
    return RectOverlap(&c, &r);
}

static void CursorDraw(void)
{
    int j, hx, hy;
    RECT keep = Clip;
    BOOL off = OffOn;
    static BYTE row[16];
    OffOn = FALSE;
    HotSpot(CursorShape, &hx, &hy);
    CursorX = MouseX - hx; CursorY = MouseY - hy;
    Clip = MkRect(0, 0, ScreenW, ScreenH);
    for (j = 0; j < 20; j++) {
        int y = CursorY + j, x0 = MAX(CursorX, 0), x1 = MIN(CursorX + 16, ScreenW);
        if (y < 0 || y >= ScreenH || x1 <= x0) continue;
        ReadRow(x0, y, x1 - x0, (BYTE FAR *)Under + j * 16 + (x0 - CursorX));      /* what's under it, kept */
        ShapeRow(CursorShape, CursorFrame, j, row);
        RawBlit = TRUE;         /* (black and white are 0 and 15 whatever the colours) */
        BlitRow(CursorX, y, 16, (BYTE FAR *)row, TRUE);
        RawBlit = FALSE;
    }
    Clip = keep;
    OffOn = off;
}

static void CursorErase(void)
{
    int j;
    RECT keep = Clip;
    BOOL off = OffOn;
    OffOn = FALSE;
    Clip = MkRect(0, 0, ScreenW, ScreenH);
    for (j = 0; j < 20; j++) {
        int x0 = MAX(CursorX, 0), x1 = MIN(CursorX + 16, ScreenW);
        if (CursorY + j < 0 || CursorY + j >= ScreenH || x1 <= x0) continue;
        RawBlit = TRUE;
        BlitRow(x0, CursorY + j, x1 - x0, (BYTE FAR *)Under + j * 16 + (x0 - CursorX), FALSE);
        RawBlit = FALSE;
    }
    Clip = keep;
    OffOn = off;
}

void CursorHide(void) { if (CursorDepth++ == 0) CursorErase(); }
void CursorShow(void) { if (CursorDepth > 0 && --CursorDepth == 0) CursorDraw(); }
void CursorSet(int Shape)
{
    if (Shape == CursorShape) return;
    CursorHide();
    CursorShape = Shape;
    CursorShow();
}

/* The pointer moves by the mouse's own counts (INT 33h function 0Bh) rather than by the position the
   driver works out: in a VESA mode the driver doesn't know, it rounds that to a text-mode grid of 8 pixels
   and keeps to a range it chose itself. So Apex97 adds up the movement itself, pixel by pixel. */
static int MouseFracX, MouseFracY;
BOOL MouseInit(void)
{
    union REGS r;
    r.x.ax = 0;
    int86(0x33, &r, &r);
    HaveMouse = r.x.ax == 0xFFFF;
    if (!HaveMouse) return FALSE;
    CursorHide();                               /* it may be on the screen already: moved, not copied */
    r.x.ax = 7; r.x.cx = 0; r.x.dx = ScreenW - 1; int86(0x33, &r, &r);
    r.x.ax = 8; r.x.cx = 0; r.x.dx = ScreenH - 1; int86(0x33, &r, &r);
    r.x.ax = 0x0B; int86(0x33, &r, &r);         /* forget any movement so far */
    r.x.ax = 5; r.x.bx = 0; int86(0x33, &r, &r);    /* and any clicks */
    MouseX = ScreenW / 2; MouseY = ScreenH / 2;
    if (GfxKept && Handed.X < (WORD)ScreenW && Handed.Y < (WORD)ScreenH) { MouseX = Handed.X; MouseY = Handed.Y; Handed.X = 0xFFFF; }    /* (where it was) */
    MouseFracX = MouseFracY = 0;
    CursorShow();
    return TRUE;
}

BOOL MousePresent(void) { return HaveMouse; }

/* one pixel a count: the mouse driver (and the PS/2 mouse itself) already speeds up quick moves */
static int Accel(int d, int *frac) { (void)frac; return d; }

void MouseRead(void)
{
    union REGS r;
    int x, y;
    if (!HaveMouse) return;
    r.x.ax = 0x0B;
    int86(0x33, &r, &r);
    x = MouseX + Accel((short)r.x.cx, &MouseFracX);
    y = MouseY + Accel((short)r.x.dx, &MouseFracY);
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x >= ScreenW) x = ScreenW - 1;
    if (y >= ScreenH) y = ScreenH - 1;
    r.x.ax = 5; r.x.bx = 0;             /* the buttons, and the left one's presses since the last look, at once */
    int86(0x33, &r, &r);
    MousePresses = MIN(r.x.bx, 2);
    MouseButtons = r.x.ax & 3;
    if (x != MouseX || y != MouseY) {
        if (CursorDepth == 0) { CursorErase(); MouseX = x; MouseY = y; CursorDraw(); }
        else { MouseX = x; MouseY = y; }
    }
}

int KeyRead(void)
{
    unsigned k;
    if (!_bios_keybrd(_NKEYBRD_READY)) return 0;
    k = _bios_keybrd(_NKEYBRD_READ);
    if ((k & 0xFF) == 0xE0) k &= 0xFF00;       /* the grey keys */
    /* (Shift with an arrow key: some BIOSes give the keypad's digit, as if Num Lock were on - it's the arrow,
       with Shift, that's meant: a selection made with the keys) */
    else if ((k >> 8) >= 0x47 && (k >> 8) <= 0x53 && (k >> 8) != 0x4A && (k >> 8) != 0x4E && (KeyShift() & 3) && !(KeyShift() & 0x20)) k &= 0xFF00;
    return (int)k;
}

int KeyShift(void) { return *(BYTE FAR *)MK_FP(0x40, 0x17); }
DWORD Ticks(void) { return *(volatile DWORD FAR *)MK_FP(0x40, 0x6C); }
