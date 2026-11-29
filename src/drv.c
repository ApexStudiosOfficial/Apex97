/*
 * drv.c - Apex97's drivers and the hardware they're for: finding the cards (on the PCI bus through the
 * PCI BIOS, and the ISA ones by their ports), loading a .DRV file and calling into it.
 *
 * The drivers (see drivers/drv.h): S3.DRV (S3 Trio32, Trio64, ViRGE/DX), VOODOO3.DRV (3Dfx Voodoo3
 * 2000/3000, Banshee), VBE.DRV (any VESA card); SBLASTER.DRV (Sound Blaster Pro, 16, AWE32),
 * ES1371.DRV (Sound Blaster PCI 128), ADLIBG.DRV (AdLib Gold FM). Setup puts them in C:\APEX97 from
 * Disk 3; APEX97.INI says which to use, AUTO (the default) looking again at every start.
 */
#include "a97.h"
#include "../drivers/drv.h"
#include <dos.h>

char DisplayName[48] = "VESA Super VGA (BIOS)", SoundName[48] = "PC speaker";

/* ------------------------------------------------------------------ the PCI BIOS (INT 1Ah, B1xxh) */
BOOL PciPresent(void)
{
    static int known = -1;
    union REGS r;
    if (known >= 0) return known;
    r.x.ax = 0xB101; r.x.dx = 0;
    int86(0x1A, &r, &r);
    known = !r.x.cflag && r.h.ah == 0 && r.x.dx == 0x4350;     /* EDX "PCI ": DX "PC" */
    return known;
}

static BOOL PciFind(WORD Vendor, WORD Device, BYTE *Bus, BYTE *DevFn)
{
    union REGS r;
    if (!PciPresent()) return FALSE;
    r.x.ax = 0xB102; r.x.cx = Device; r.x.dx = Vendor; r.x.si = 0;
    int86(0x1A, &r, &r);
    if (r.x.cflag || r.h.ah) return FALSE;
    *Bus = r.h.bh; *DevFn = r.h.bl;
    return TRUE;
}

WORD PciRead16(BYTE Bus, BYTE DevFn, BYTE Reg)
{
    union REGS r;
    r.x.ax = 0xB109; r.h.bh = Bus; r.h.bl = DevFn; r.x.di = Reg;
    int86(0x1A, &r, &r);
    return r.x.cx;
}

void PciWrite16(BYTE Bus, BYTE DevFn, BYTE Reg, WORD v)
{
    union REGS r;
    r.x.ax = 0xB10C; r.h.bh = Bus; r.h.bl = DevFn; r.x.di = Reg; r.x.cx = v;
    int86(0x1A, &r, &r);
}

typedef struct { WORD Vendor, Device; const char *Driver, *Name; } KNOWN;

static BOOL FindKnown(const KNOWN *k, HWINFO *h)
{
    for (; k->Vendor; k++) {
        BYTE bus, df;
        if (!PciFind(k->Vendor, k->Device, &bus, &df)) continue;
        strcpy(h->Driver, k->Driver); strcpy(h->Name, k->Name);
        h->Bus = bus; h->DevFn = df; h->Vendor = k->Vendor; h->Device = k->Device;
        return TRUE;
    }
    return FALSE;
}

/* the first I/O-space base address register of a PCI card, from Reg (10h, 14h, 18h...) on */
static WORD PciIoBar(BYTE Bus, BYTE DevFn, BYTE From)
{
    BYTE r;
    for (r = From; r <= 0x24; r += 4) {
        WORD lo = PciRead16(Bus, DevFn, r);
        if (lo & 1) return lo & 0xFFFC;
    }
    return 0;
}

/* ------------------------------------------------------------------ the display card */
static const KNOWN Displays[] = {
    { 0x5333, 0x8810, "S3.DRV", "S3 Trio32" },
    { 0x5333, 0x8811, "S3.DRV", "S3 Trio64" },
    { 0x5333, 0x8812, "S3.DRV", "S3 Trio64UV+" },
    { 0x5333, 0x8814, "S3.DRV", "S3 Trio64UV+" },
    { 0x5333, 0x8A01, "S3.DRV", "S3 ViRGE/DX" },
    { 0x5333, 0x5631, "S3.DRV", "S3 ViRGE" },
    { 0x121A, 0x0005, "VOODOO3.DRV", "3Dfx Voodoo3 (2000/3000)" },
    { 0x121A, 0x0003, "VOODOO3.DRV", "3Dfx Voodoo Banshee" },
    { 0, 0, NULL, NULL }
};

static BYTE Cr(BYTE i) { outp(0x3D4, i); return (BYTE)inp(0x3D5); }

void DetectDisplay(HWINFO *h)
{
    memset(h, 0, sizeof(*h));
    h->DevFn = 0xFF;
    if (FindKnown(Displays, h)) {
        if (h->Vendor == 0x121A) h->Io = PciIoBar(h->Bus, h->DevFn, 0x18);
        if (h->Vendor == 0x5333 && h->Device == 0x8811 && (PciRead16(h->Bus, h->DevFn, 0x08) & 0xFF) >= 0x40) strcpy(h->Name, "S3 Trio64V+");
        return;
    }
    {   /* an S3 on the ISA or VESA local bus: its chip ID registers, once unlocked */
        BYTE l38, l39, id30;
        outp(0x3D4, 0x38); l38 = (BYTE)inp(0x3D5);
        outp(0x3D4, 0x39); l39 = (BYTE)inp(0x3D5);
        outp(0x3D4, 0x38); outp(0x3D5, 0x48);
        outp(0x3D4, 0x39); outp(0x3D5, 0xA5);
        id30 = Cr(0x30);
        if ((id30 & 0xF0) == 0xE0 && Cr(0x2D) == 0x88) {
            BYTE id = Cr(0x2E);
            strcpy(h->Driver, "S3.DRV");
            strcpy(h->Name, id == 0x10 ? "S3 Trio32" : id == 0x11 ? "S3 Trio64" : "S3 (Trio family)");
            return;
        }
        outp(0x3D4, 0x39); outp(0x3D5, l39);
        outp(0x3D4, 0x38); outp(0x3D5, l38);
    }
    strcpy(h->Driver, "VBE.DRV");
    strcpy(h->Name, "VESA Super VGA");
}

/* a 3D-only card: it draws no desktop, but Apex97 says it's there */
BOOL Detect3D(char *Name)
{
    BYTE bus, df;
    if (PciFind(0x121A, 0x0002, &bus, &df)) { strcpy(Name, "3Dfx Voodoo2 (3D only)"); return TRUE; }
    if (PciFind(0x121A, 0x0001, &bus, &df)) { strcpy(Name, "3Dfx Voodoo Graphics (3D only)"); return TRUE; }
    return FALSE;
}

/* ------------------------------------------------------------------ the sound card */
static const KNOWN Sounds[] = {
    { 0x1274, 0x5000, "ES1371.DRV", "Sound Blaster PCI 128 (ES1370)" },
    { 0x1274, 0x1371, "ES1371.DRV", "Sound Blaster PCI 128 (ES1371)" },
    { 0x1274, 0x5880, "ES1371.DRV", "Sound Blaster PCI 128 (CT5880)" },
    { 0x1102, 0x8938, "ES1371.DRV", "Sound Blaster PCI (EV1938)" },
    { 0, 0, NULL, NULL }
};

static WORD SbBase;
static int SbReset(WORD b)
{
    int i, k;
    outp(b + 6, 1);
    for (i = 0; i < 32; i++) inp(b + 6);
    outp(b + 6, 0);
    for (k = 0; k < 200; k++) {
        WORD n = 0xFFFF;
        while (!(inp(b + 0xE) & 0x80) && --n) ;
        if (n && inp(b + 0xA) == 0xAA) return 1;
    }
    return 0;
}
static int SbRead(void) { WORD n = 0xFFFF; while (!(inp(SbBase + 0xE) & 0x80) && --n) ; return n ? inp(SbBase + 0xA) : -1; }

static int OplPresent(void)
{
    BYTE s1, s2;
    int i;
#define OPL(r, v) { outp(0x388, r); for (i = 0; i < 6; i++) inp(0x388); outp(0x389, v); for (i = 0; i < 35; i++) inp(0x388); }
    OPL(4, 0x60); OPL(4, 0x80);
    s1 = (BYTE)inp(0x388);
    OPL(2, 0xFF); OPL(4, 0x21);
    for (i = 0; i < 200; i++) inp(0x388);
    s2 = (BYTE)inp(0x388);
    OPL(4, 0x60); OPL(4, 0x80);
    return (s1 & 0xE0) == 0 && (s2 & 0xE0) == 0xC0;
#undef OPL
}

void DetectSound(HWINFO *h)
{
    char *b = getenv("BLASTER");
    static const WORD ports[] = { 0x220, 0x240, 0x260, 0x280 };
    int i, found = 0;
    memset(h, 0, sizeof(*h));
    h->DevFn = 0xFF;
    if (FindKnown(Sounds, h)) {
        h->Io = PciIoBar(h->Bus, h->DevFn, 0x10);
        h->Irq = PciRead16(h->Bus, h->DevFn, 0x3C) & 0xFF;
        return;
    }
    if (b) {
        char *p = b;
        while (*p) { if ((*p & 0xDF) == 'A') { SbBase = (WORD)strtoul(p + 1, &p, 16); found = SbReset(SbBase); } else p++; }
    }
    for (i = 0; i < 4 && !found; i++) { SbBase = ports[i]; found = SbReset(SbBase); }
    if (found) {
        int major;
        WORD n = 0xFFFF;
        while ((inp(SbBase + 0xC) & 0x80) && --n) ;
        outp(SbBase + 0xC, 0xE1);
        major = SbRead(); SbRead();
        if (major >= 2) {
            BOOL awe = b && (strchr(b, 'E') || strchr(b, 'e'));
            strcpy(h->Driver, "SBLASTER.DRV");
            strcpy(h->Name, major >= 4 ? (awe ? "Sound Blaster AWE32" : "Sound Blaster 16") : major == 3 ? "Sound Blaster Pro" : "Sound Blaster 2.0");
            h->Io = SbBase;
            return;
        }
    }
    if (OplPresent()) { strcpy(h->Driver, "ADLIBG.DRV"); strcpy(h->Name, "AdLib Gold / FM synthesis"); return; }
    strcpy(h->Name, "PC speaker");
}

/* ------------------------------------------------------------------ loading and calling */
WORD DrvLoad(const char *Name)
{
    char path[96];
    FILE *f;
    long len;
    unsigned seg;
    DRVHEAD FAR *h;
    if (strchr(Name, '\\')) strcpy(path, Name); else sprintf(path, "%s\\%s", HomeDir, Name);
    if (!(f = fopen(path, "rb"))) return 0;
    fseek(f, 0, SEEK_END); len = ftell(f); fseek(f, 0, SEEK_SET);
    if (len < (long)sizeof(DRVHEAD) || len > 60000L) { fclose(f); return 0; }
    /* its segment: the file at 100h, room after it for its uninitialised data */
    if (_dos_allocmem((unsigned)((len + 0x100 + 4096 + 15) >> 4), &seg)) { fclose(f); return 0; }
    _fmemset(MK_FP(seg, 0), 0, (size_t)(len + 0x100 + 4096));
    if (fread(MK_FP(seg, 0x100), 1, (size_t)len, f) != (size_t)len) { fclose(f); _dos_freemem(seg); return 0; }
    fclose(f);
    h = (DRVHEAD FAR *)MK_FP(seg, 0x100);
    if (_fmemcmp(h->Sig, DRV_SIG, 8)) { _dos_freemem(seg); return 0; }
    return (WORD)seg;
}

void DrvFree(WORD Seg) { if (Seg) _dos_freemem(Seg); }

typedef int (__far *DRVFN)(WORD, WORD, WORD, WORD);
int DrvCall(WORD Seg, int Entry, WORD a, WORD b, WORD c, WORD d)
{
    DRVHEAD FAR *h = (DRVHEAD FAR *)MK_FP(Seg, 0x100);
    DRVFN fn;
    if (!Seg) return 0;
    fn = (DRVFN)MK_FP(Seg, h->Entry[Entry]);
    return fn(a, b, c, d);
}

void FAR *DrvIrqEntry(WORD Seg)
{
    DRVHEAD FAR *h = (DRVHEAD FAR *)MK_FP(Seg, 0x100);
    return h->IrqEntry ? MK_FP(Seg, h->IrqEntry) : NULL;
}

/* ------------------------------------------------------------------ the display driver */
static WORD DispSeg;
static char DispFile[13];
static HWINFO DispHw;
static BOOL DispDetected;
BOOL GfxTryBanks(WORD Seg);         /* gfx.c: uses the driver, if banks switched by it really work */

void DisplayAttach(WORD Gran, WORD WinOff, WORD WinSeg)
{
    static DISPINFO info;
    const char *want = Set.Display;
    int pass;
    if (!stricmp(want, "BIOS")) { GfxTryBanks(0); strcpy(DisplayName, "VESA Super VGA (BIOS)"); return; }
    if (!DispDetected) { DetectDisplay(&DispHw); DispDetected = TRUE; }
    for (pass = 0; pass < 2; pass++) {
        /* the driver for the card (or the one APEX97.INI names); if that fails, the VESA one */
        const char *file = pass ? "VBE.DRV" : !stricmp(want, "AUTO") ? DispHw.Driver : want;
        static char first[13];
        if (!pass) strcpy(first, file);
        else if (!stricmp(first, "VBE.DRV")) break;
        if (stricmp(file, DispFile)) {       /* a different driver: load it */
            GfxTryBanks(0);
            DrvFree(DispSeg);
            DispSeg = DrvLoad(file);
            strcpy(DispFile, DispSeg ? file : "");
        }
        if (!DispSeg) continue;
        memset(&info, 0, sizeof(info));
        info.Gran = Gran; info.WinFuncOff = WinOff; info.WinFuncSeg = WinSeg;
        info.PciBus = DispHw.Bus; info.PciDevFn = DispHw.DevFn;
        info.PciVendor = DispHw.Vendor; info.PciDevice = DispHw.Device; info.PciIo = DispHw.Io;
        if (DrvCall(DispSeg, 0, FP_OFF((void FAR *)&info), FP_SEG((void FAR *)&info), 0, 0) && GfxTryBanks(DispSeg)) {
            _fstrcpy(DisplayName, info.Name);
            return;
        }
        GfxTryBanks(0);
        DrvFree(DispSeg); DispSeg = 0; DispFile[0] = 0;
    }
    strcpy(DisplayName, DispHw.Name[0] ? DispHw.Name : "VESA Super VGA");
    strcat(DisplayName, " (BIOS)");
}

void DisplayDetach(void)
{
    GfxTryBanks(0);
    if (DispSeg) DrvCall(DispSeg, 2, 0, 0, 0, 0);
}
