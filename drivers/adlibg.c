/*
 * ADLIBG.DRV - the AdLib Gold (and any AdLib-style FM chip: the AdLib's OPL2, the OPL3 of the AdLib
 * Gold and later cards) at 388h: Apex97's tunes played on FM, a warm electric-piano voice for the
 * melody with a soft pad an octave below.
 *
 * The AdLib Gold's own control chip answers at 38Ah once it's been sent FFh; if it does, the card is
 * named as an AdLib Gold. Its digital side (the YMZ263) isn't used: the tunes are FM, as on the AdLib.
 */
#include "drvc.h"

#define PORT 0x388
static int Opl3, Gold;
static const NOTE FAR *Tune;
static int Left, On;

static void Reg(WORD Bank, BYTE r, BYTE v)
{
    WORD p = PORT + Bank * 2;
    outp(p, r); IoDelay(6);
    outp(p + 1, v); IoDelay(35);
}

static int Detect(void)
{
    BYTE s1, s2;
    Reg(0, 4, 0x60); Reg(0, 4, 0x80);
    s1 = (BYTE)inp(PORT);
    Reg(0, 2, 0xFF); Reg(0, 4, 0x21);
    IoDelay(200);
    s2 = (BYTE)inp(PORT);
    Reg(0, 4, 0x60); Reg(0, 4, 0x80);
    if ((s1 & 0xE0) != 0 || (s2 & 0xE0) != 0xC0) return 0;
    Opl3 = (s1 & 0x06) == 0;
    return 1;
}

/* a voice on channel c (0-8): op offsets from the OPL's register map */
static const BYTE OpMod[9] = { 0x00, 0x01, 0x02, 0x08, 0x09, 0x0A, 0x10, 0x11, 0x12 };
static void Voice(int c, BYTE ModChar, BYTE CarChar, BYTE ModLevel, BYTE CarLevel, BYTE ModAD, BYTE CarAD, BYTE ModSR, BYTE CarSR, BYTE Fb)
{
    BYTE m = OpMod[c], k = (BYTE)(m + 3);
    Reg(0, (BYTE)(0x20 + m), ModChar); Reg(0, (BYTE)(0x20 + k), CarChar);
    Reg(0, (BYTE)(0x40 + m), ModLevel); Reg(0, (BYTE)(0x40 + k), CarLevel);
    Reg(0, (BYTE)(0x60 + m), ModAD); Reg(0, (BYTE)(0x60 + k), CarAD);
    Reg(0, (BYTE)(0x80 + m), ModSR); Reg(0, (BYTE)(0x80 + k), CarSR);
    Reg(0, (BYTE)(0xE0 + m), 0); Reg(0, (BYTE)(0xE0 + k), 0);
    Reg(0, (BYTE)(0xC0 + c), (BYTE)(Fb | (Opl3 ? 0x30 : 0)));      /* OPL3: both speakers */
}

/* the AdLib Gold's control chip: FFh to 38Ah opens it; then 38Ah takes a register number and 38Bh its
   value. A register written and read back twice proves it's there (on a plain OPL3 those ports are the
   second register bank, which reads back nothing of the sort). FEh closes it again. */
static int GoldCheck(void)
{
    BYTE old, a, b;
    outp(0x38A, 0xFF); IoDelay(20);
    outp(0x38A, 0x09); IoDelay(20);
    old = (BYTE)inp(0x38B);
    outp(0x38B, 0x5A); IoDelay(20); a = (BYTE)inp(0x38B);
    outp(0x38B, 0xA5); IoDelay(20); b = (BYTE)inp(0x38B);
    outp(0x38B, old); IoDelay(20);
    outp(0x38A, 0xFE); IoDelay(20);
    return a == 0x5A && b == 0xA5;
}

static void KeyOff(int c) { Reg(0, (BYTE)(0xB0 + c), 0); }
static void KeyOn(int c, WORD Hz)
{
    /* F-number = Hz * 2^(20 - block) / 49716, block chosen to keep it under 1024 */
    int block = 0;
    DWORD f;
    for (;;) {
        f = ((DWORD)Hz << (20 - block)) / 49716UL;
        if (f < 1024 || block == 7) break;
        block++;
    }
    Reg(0, (BYTE)(0xA0 + c), (BYTE)f);
    Reg(0, (BYTE)(0xB0 + c), (BYTE)(0x20 | (block << 2) | ((f >> 8) & 3)));
}

static void Quiet(void) { int c; for (c = 0; c < 9; c++) KeyOff(c); }

static void Start(WORD Hz)
{
    KeyOff(0); KeyOff(1);
    if (!Hz) return;
    KeyOn(0, Hz);                               /* the melody */
    KeyOn(1, Hz / 2);                           /* the pad, an octave down */
}

/* Init */
int Drv0(SNDINFO FAR *i)
{
    if (!Detect()) return 0;
    Gold = GoldCheck();
    if (Opl3) Reg(1, 5, 1);                     /* OPL3 mode */
    Reg(0, 1, 0x20);                            /* waveforms allowed */
    Reg(0, 0xBD, 0);                            /* melodic mode */
    /* melody: an electric piano (a bright attack dying away) */
    Voice(0, 0x01, 0x01, 0x2A, 0x00, 0xF3, 0xF2, 0x54, 0x56, 0x02);
    /* pad: a soft organ-like tone, quieter */
    Voice(1, 0x21, 0x21, 0x2A, 0x0A, 0x96, 0x86, 0x26, 0x27, 0x0C);
    Str(i->Name, Gold ? "AdLib Gold (FM)" : Opl3 ? "OPL3 FM synthesis (AdLib Gold compatible)" : "AdLib FM synthesis");
    i->Caps = CAP_FM;
    i->IrqUsed = 0xFFFF;
    return 1;
}
int Drv1(void) { return 0; }                    /* no digital sound */
int Drv2(void) { Tune = 0; Quiet(); return 1; }     /* Stop */
int Drv3(void) { return Tune != 0; }                /* Playing */
int Drv4(void) { Tune = 0; Quiet(); return 1; }     /* Done */
int Drv5(void)                                      /* Tick */
{
    if (!Tune) return 0;
    if (--Left > 0) return 1;
    Tune++;
    if (!Tune->Ticks) { Tune = 0; KeyOff(0); KeyOff(1); return 0; }
    Left = Tune->Ticks;
    Start(Tune->Hz);
    return 1;
}
int Drv6(const NOTE FAR *Notes)                     /* Notes */
{
    Tune = Notes;
    Left = Tune->Ticks;
    Start(Tune->Hz);
    On = 1;
    return 1;
}
DRV_UNUSED(7)
void DrvIrq(void) { }
