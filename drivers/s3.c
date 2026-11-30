/*
 * S3.DRV - S3 Trio32 (86C732), Trio64 (86C764, and the Trio64V+) and ViRGE/DX: the bank is put
 * straight into the chip's CPU base address registers (CR35 bits 0-3, CR51 bits 2-3), in 64 KB units;
 * and when the card's BIOS has no VESA functions, the 256-colour mode is set here (entries 3 and 4).
 */
#include "drvc.h"

static WORD Chip;

static BYTE Cr(BYTE i) { outp(0x3D4, i); return (BYTE)inp(0x3D5); }
static void CrSet(BYTE i, BYTE v) { outp(0x3D4, i); outp(0x3D5, v); }

int Drv0(DISPINFO FAR *i)
{
    WORD id;
    BYTE rev;
    CrSet(0x38, 0x48);              /* unlock the S3 registers */
    CrSet(0x39, 0xA5);
    id = ((WORD)Cr(0x2D) << 8) | Cr(0x2E);
    rev = Cr(0x2F);
    if (i->PciVendor == 0x5333) id = i->PciDevice;     /* the PCI ID, when there is one, says it best */
    Chip = id;
    switch (id) {
    case 0x8810: Str(i->Name, "S3 Trio32"); break;
    case 0x8811: Str(i->Name, rev >= 0x40 ? "S3 Trio64V+" : "S3 Trio64"); break;
    case 0x8812: case 0x8814: Str(i->Name, "S3 Trio64UV+"); break;
    case 0x8A01: Str(i->Name, "S3 ViRGE/DX"); break;
    case 0x5631: Str(i->Name, "S3 ViRGE"); break;
    default: CrSet(0x39, 0x5A); CrSet(0x38, 0x00); return 0;
    }
    CrSet(0x31, (BYTE)(Cr(0x31) | 0x01));              /* banks on (the mode set has usually done it) */
    return 1;
}

int Drv1(WORD Bank)
{
    CrSet(0x35, (BYTE)((Cr(0x35) & 0xF0) | (Bank & 0x0F)));
    CrSet(0x51, (BYTE)((Cr(0x51) & 0xF3) | ((Bank >> 2) & 0x0C)));
    return 1;
}
int Drv2(void) { Drv1(0); return 1; }

/* ------------------------------------------------------------------ setting the mode without the BIOS
   Many S3 cards' BIOSes have no VESA functions (they came with a VESA TSR on the driver disk instead),
   so for those Apex97 sets 640 x 480 or 800 x 600 in 256 colours itself, the way Linux's s3fb driver
   does: standard VGA registers to known values, the S3's enhanced 8-bit mode, the timings, the pixel
   clock from the chip's PLL. Unlike s3fb it keeps the 64 KB window at A0000h (banked, CR31 bit 0)
   rather than the linear frame buffer, so Apex97 draws as it does through VESA. Apex97 has set BIOS
   mode 13h first. */
static BYTE Seq(BYTE i) { outp(0x3C4, i); return (BYTE)inp(0x3C5); }
static void SeqSet(BYTE i, BYTE v) { outp(0x3C4, i); outp(0x3C5, v); }
static void SeqMask(BYTE i, BYTE v, BYTE m) { SeqSet(i, (BYTE)((Seq(i) & ~m) | (v & m))); }
static void CrMask(BYTE i, BYTE v, BYTE m) { CrSet(i, (BYTE)((Cr(i) & ~m) | (v & m))); }
static void Gfx(BYTE i, BYTE v) { outp(0x3CE, i); outp(0x3CF, v); }
static void Attr(BYTE i, BYTE v) { inp(0x3DA); outp(0x3C0, i); outp(0x3C0, v); inp(0x3DA); outp(0x3C0, 0x20); }

/* a value spread over bits of several CRTC registers, lowest bits first (as svga_wcrt_multi) */
typedef struct { BYTE Reg, Lo, Hi; } REGSET;
static void CrMulti(const REGSET *r, DWORD v)
{
    for (; r->Reg != 0xFF; r++) {
        BYTE val = Cr(r->Reg), b;
        for (b = r->Lo; b <= r->Hi; b++) {
            BYTE bit = (BYTE)(1 << b);
            val &= ~bit;
            if (v & 1) val |= bit;
            v >>= 1;
        }
        CrSet(r->Reg, val);
    }
}
static const REGSET HTotal[] = { {0x00, 0, 7}, {0x5D, 0, 0}, {0xFF} };
static const REGSET HDisplay[] = { {0x01, 0, 7}, {0x5D, 1, 1}, {0xFF} };
static const REGSET HBlankStart[] = { {0x02, 0, 7}, {0x5D, 2, 2}, {0xFF} };
static const REGSET HBlankEnd[] = { {0x03, 0, 4}, {0x05, 7, 7}, {0xFF} };
static const REGSET HSyncStart[] = { {0x04, 0, 7}, {0x5D, 4, 4}, {0xFF} };
static const REGSET HSyncEnd[] = { {0x05, 0, 4}, {0xFF} };
static const REGSET VTotal[] = { {0x06, 0, 7}, {0x07, 0, 0}, {0x07, 5, 5}, {0x5E, 0, 0}, {0xFF} };
static const REGSET VDisplay[] = { {0x12, 0, 7}, {0x07, 1, 1}, {0x07, 6, 6}, {0x5E, 1, 1}, {0xFF} };
static const REGSET VBlankStart[] = { {0x15, 0, 7}, {0x07, 3, 3}, {0x09, 5, 5}, {0x5E, 2, 2}, {0xFF} };
static const REGSET VBlankEnd[] = { {0x16, 0, 7}, {0xFF} };
static const REGSET VSyncStart[] = { {0x10, 0, 7}, {0x07, 2, 2}, {0x07, 7, 7}, {0x5E, 4, 4}, {0xFF} };
static const REGSET VSyncEnd[] = { {0x11, 0, 3}, {0xFF} };
static const REGSET LineCompare[] = { {0x18, 0, 7}, {0x07, 4, 4}, {0x09, 6, 6}, {0x5E, 6, 6}, {0xFF} };
static const REGSET StartAddr[] = { {0x0D, 0, 7}, {0x0C, 0, 7}, {0x69, 0, 4}, {0xFF} };
static const REGSET Offset[] = { {0x13, 0, 7}, {0x51, 4, 5}, {0xFF} };
static const REGSET Dtpc[] = { {0x3B, 0, 7}, {0x5D, 6, 6}, {0xFF} };

/* the VESA timings: 640 x 480 at 60 Hz (25.175 MHz, both syncs negative), 800 x 600 at 60 Hz
   (40 MHz, both positive); the PLL's M, N, R worked out for the S3's 14.318 MHz reference */
typedef struct { WORD X, Right, HSync, Left, Y, Lower, VSync, Upper; BYTE NegSync, M, N, R, Mux; } TIMING;
static const TIMING T640 = { 640, 16, 96, 48, 480, 10, 2, 33, 1, 127, 9, 3, 0 };
static const TIMING T800 = { 800, 40, 128, 88, 600, 1, 4, 23, 0, 123, 11, 2, 0 };
/* 1024 x 768 at 60 Hz (65 MHz, syncs negative) and 1280 x 720 at 60 Hz (74.25 MHz, positive): over
   50 MHz, so 8-bit pixels go two at a time to the DAC (CR67 bit 4, SR15 bit 4, SR18 bit 7), as s3fb */
static const TIMING T1024 = { 1024, 24, 136, 160, 768, 3, 6, 29, 1, 118, 13, 1, 1 };
static const TIMING T1280 = { 1280, 110, 40, 220, 720, 5, 5, 20, 0, 83, 8, 1, 1 };
/* 1280 x 1024 at 60 Hz (108 MHz, positive) */
static const TIMING T1280L = { 1280, 48, 112, 248, 1024, 1, 3, 38, 0, 121, 8, 1, 1 };

/* the card's memory in KB (CR36 bits 5-7, as the BIOS found it) */
static DWORD MemKB(void)
{
    switch (Cr(0x36) >> 5) {
    case 0: return 4096;
    case 2: return 3072;
    case 4: return 2048;
    case 6: return 1024;
    case 7: return 512;
    }
    return 1024;
}

int Drv3(WORD Width, WORD Height)      /* SetMode */
{
    const TIMING *t = Width == 800 ? &T800 : Width == 1024 ? &T1024 : Width == 1280 ? (Height == 1024 ? &T1280L : &T1280) : &T640;
    WORD htotal, hsstart, v, i;
    DWORD vt;
    BYTE misc;
    CrSet(0x38, 0x48); CrSet(0x39, 0xA5); SeqSet(0x08, 0x06);
    if ((DWORD)t->X * t->Y > MemKB() * 1024UL) return 0;     /* not enough memory on the card for it */
    CrMask(0x11, 0x00, 0x80);                           /* the CRTC's first registers writable */
    SeqMask(0x01, 0x20, 0x20); CrMask(0x17, 0x00, 0x80);    /* the screen off while it's done */
    /* the standard registers to known values */
    /* (as the S3's own VESA BIOS leaves them for mode 101h: 256-colour shift and 8-bit attribute colour,
       chain 4, so a byte in the window is a pixel and banks are 64 KB; the enhanced mode below makes the
       chip ignore the halved dot clock these mean on a plain VGA) */
    Gfx(0, 0); Gfx(1, 0); Gfx(2, 0); Gfx(3, 0); Gfx(4, 0); Gfx(5, 0x40); Gfx(6, 0x05); Gfx(7, 0x0F); Gfx(8, 0xFF);
    for (i = 0; i < 16; i++) Attr((BYTE)i, (BYTE)i);
    Attr(0x10, 0x41); Attr(0x11, 0x00); Attr(0x12, 0x0F); Attr(0x13, 0x00); Attr(0x14, 0x00);
    SeqSet(0x01, 0x21); SeqSet(0x02, 0x0F); SeqSet(0x03, 0x00); SeqSet(0x04, 0x0E);
    CrMask(0x03, 0x80, 0x80); CrSet(0x08, 0); CrMask(0x09, 0, 0x1F); CrSet(0x14, 0); CrSet(0x17, 0x63);   /* (sync stays off) */
    CrMulti(LineCompare, 0xFFFFFFFFUL);
    CrMulti(StartAddr, 0);
    CrMask(0x31, 0x00, 0x30); CrMask(0x51, 0x00, 0x03);      /* the start address's high bits too (CR31, CR51) */
    /* the whole of the card's memory shown, not just the first 256 KB over and over: VGA BIOSes leave the
       old 256 KB wrap on (CR32 bit 6), and at 1280 x 720 the screen needs 900 KB */
    CrMask(0x32, 0x00, 0x40);
    /* S3: no linear frame buffer (the window at A0000h, banked), memory past 256 KB on */
    CrMask(0x58, 0x00, 0x10);
    CrMask(0x31, 0x09, 0x09);
    CrMask(0x33, 0x00, 0x08); CrMask(0x43, 0x00, 0x05);
    CrMask(0x5D, 0x00, 0x28);
    CrMulti(Offset, (DWORD)t->X * 8 / 64);              /* a row: X bytes, in 8-byte units */
    CrSet(0x54, 0x18); CrSet(0x60, 0xFF); CrSet(0x61, 0xFF); CrSet(0x62, 0xFF);    /* FIFO */
    CrSet(0x3A, 0x35);                                  /* enhanced (8-bit) mode */
    Attr(0x33, 0x00);
    CrMask(0x09, 0x00, 0x80); CrMask(0x42, 0x00, 0x20);     /* no double scan, not interlaced */
    CrMask(0x45, 0x00, 0x01); CrMask(0x67, 0x00, 0x0C);     /* no hardware cursor, no streams */
    if (Chip == 0x8A01) {                               /* the ViRGE/DX */
        WORD q = (t->X + 7) / 8;
        CrSet(0x86, 0x80);
        CrSet(0x91, (BYTE)q); CrSet(0x90, (BYTE)((q >> 8) | 0x80));
        CrSet(0x66, 0x81);
    }
    CrSet(0x34, 0x10);                                  /* data transfer position control on */
    CrMask(0x31, 0x00, 0x40);
    CrMask(0x08, 0x00, 0x60);
    /* 8 bits a pixel; multiplexed over 50 MHz */
    CrMask(0x50, 0x00, 0x30);
    CrMask(0x05, 0x20, 0x60);
    CrMask(0x67, t->Mux ? 0x10 : 0x00, 0xF0);
    outp(0x3C6, 0xFF);
    SeqMask(0x15, t->Mux ? 0x10 : 0x00, 0x10); SeqMask(0x18, t->Mux ? 0x80 : 0x00, 0x80);
    /* the pixel clock */
    misc = (BYTE)inp(0x3CC);
    outp(0x3C2, misc | 0x0C);
    SeqSet(0x12, (BYTE)((t->N - 2) | (t->R << 5)));
    SeqSet(0x13, (BYTE)(t->M - 2));
    IoDelay(2000);
    { BYTE r = Seq(0x15); SeqSet(0x15, (BYTE)(r & ~0x20)); SeqSet(0x15, (BYTE)(r | 0x20)); SeqSet(0x15, (BYTE)(r & ~0x20)); }
    /* the timings */
    v = t->X + t->Left + t->Right + t->HSync;
    CrMulti(HTotal, v / 8 - 5);
    CrMulti(HDisplay, t->X / 8 - 1);
    CrMulti(HBlankStart, t->X / 8 - 1 + 1);
    CrMulti(HBlankEnd, v / 8 - 1 - 1);
    CrMulti(HSyncStart, (t->X + t->Right) / 8);
    CrMulti(HSyncEnd, (t->X + t->Right + t->HSync) / 8);
    vt = (DWORD)t->Y + t->Upper + t->Lower + t->VSync;
    CrMulti(VTotal, vt - 2);
    CrMulti(VDisplay, t->Y - 1);
    CrMulti(VBlankStart, t->Y);
    CrMulti(VBlankEnd, vt - 2);
    CrMulti(VSyncStart, t->Y + t->Lower);
    CrMulti(VSyncEnd, t->Y + t->Lower + t->VSync);
    misc = (BYTE)inp(0x3CC);
    misc = t->NegSync ? (BYTE)(misc | 0xC0) : (BYTE)(misc & ~0xC0);
    outp(0x3C2, misc | 0x03);                           /* colour I/O addresses, memory on */
    htotal = v / 8 - 5;
    CrSet(0x3C, (BYTE)((htotal + 1) / 2));
    hsstart = (t->X + t->Right) / 8;
    {
        WORD d = (htotal + hsstart + 1) / 2 + 2;
        if (d < hsstart + 4) d = hsstart + 4;
        if (d > htotal + 1) d = htotal + 1;
        CrMulti(Dtpc, d);
    }
    Drv1(0);
    CrMask(0x17, 0x80, 0x80); SeqMask(0x01, 0x00, 0x20);    /* the screen on */
    return 1;
}

int Drv4(void)                          /* Leave: back to how the BIOS's text modes expect the chip */
{
    Drv1(0);
    CrMask(0x3A, 0x00, 0x30);           /* enhanced mode off */
    CrMask(0x31, 0x00, 0x49);
    CrMask(0x67, 0x00, 0xF0);
    CrMask(0x50, 0x00, 0x30);
    CrSet(0x5D, 0); CrSet(0x5E, 0); CrSet(0x69, 0);
    CrMask(0x51, 0x00, 0x30);
    CrSet(0x34, 0x00);
    outp(0x3C2, (BYTE)(inp(0x3CC) & ~0x0C));            /* the fixed 25 MHz clock */
    return 1;
}
DRV_UNUSED(5) DRV_UNUSED(6) DRV_UNUSED(7)
void DrvIrq(void) { }
