/*
 * ES1371.DRV - Sound Blaster PCI 128 (Ensoniq AudioPCI): the ES1370, ES1371, ES1373 and Creative CT5880
 * chips. They have no Sound Blaster inside them (DOS games got one from a memory-resident emulator),
 * so this driver talks to the chip itself: DAC2 plays an 8-bit mono buffer by bus-master DMA, looping,
 * with an interrupt each half; the ES1370's AK4531 mixer or the ES1371's AC'97 codec is turned up, and
 * the ES1371's sample rate converter is set up as the Linux and ALSA drivers do.
 *
 * Registers (I/O base from PCI BAR 0): 00h control, 04h status, 0Ch memory page, 10h the ES1370's codec /
 * the ES1371's rate converter, 14h the ES1371's AC'97 codec, 20h serial control, 28h DAC2 sample count;
 * page 0Ch: 38h DAC2 buffer address, 3Ch DAC2 buffer size.
 */
#include "drvc.h"

#define HALF 2048
#define CTRL      0x00
#define STATUS    0x04
#define MEMPAGE   0x0C
#define SMPRATE   0x10              /* ES1371 */
#define CODEC1370 0x10
#define CODEC1371 0x14
#define SERIAL    0x20
#define DAC2COUNT 0x28
#define DAC2ADDR  0x38
#define DAC2SIZE  0x3C

#define DAC2_EN   0x00000020UL
#define CDC_EN    0x00000002UL      /* ES1370: the codec on */
#define P2_INT_EN 0x00000200UL
#define P2_PAUSE  0x00001000UL
#define P2_END_INC(o) (((DWORD)(o) & 7) << 19)
#define PCLKDIV(o) (((DWORD)(o) & 0x1FFF) << 16)

#define SRC_RAM_BUSY (1UL << 23)
#define SRC_RAM_WE   (1UL << 24)
#define SRC_DISABLE  (1UL << 22)
#define SRC_DIS_P1   (1UL << 21)
#define SRC_DIS_P2   (1UL << 20)
#define SRC_DIS_R1   (1UL << 19)
#define SRC_KEEP     (SRC_DISABLE | SRC_DIS_P1 | SRC_DIS_P2 | SRC_DIS_R1)
#define SMP_DAC1 0x70
#define SMP_DAC2 0x74
#define SMP_INT_REGS 0x01
#define SMP_TRUNC_N  0x00
#define SMP_VFREQ_FRAC 0x03
#define SMP_VOL_ADC  0x6C
#define SMP_VOL_DAC1 0x7C
#define SMP_VOL_DAC2 0x7E

static WORD Io, Irq, Is1370;
static DWORD Ctrl, Sctrl;
static BYTE FAR *DmaBuf;
static DWORD DmaPhys;
static BYTE FAR *Snd;
static volatile WORD SndLen, SndPos;
static BYTE FAR * volatile Next;        /* a buffer queued to follow (Media Player's streaming) */
static volatile WORD NextLen;
static volatile int NextHalf, Silent, Playing;

/* ------------------------------------------------------------------ the codecs */
static void Ak4531(BYTE Reg, BYTE Val)          /* ES1370: the AK4531 mixer */
{
    WORD n = 0xFFFF;
    while ((InD(Io + STATUS) & 0x400) && --n) ;  /* CSTAT: the codec busy */
    outpw(Io + CODEC1370, ((WORD)Reg << 8) | Val);
    IoDelay(20);
}

static void Ac97(BYTE Reg, WORD Val)            /* ES1371: the AC'97 codec */
{
    WORD n = 0xFFFF;
    while ((InD(Io + CODEC1371) & (1UL << 30)) && --n) ;     /* WIP */
    OutD(Io + CODEC1371, ((DWORD)(Reg & 0x7F) << 16) | Val);
    IoDelay(20);
}

/* ------------------------------------------------------------------ the ES1371's sample rate converter */
static DWORD SrcReady(void)
{
    WORD n;
    DWORD r = 0;
    for (n = 0; n < 0x1000; n++) { r = InD(Io + SMPRATE); if (!(r & SRC_RAM_BUSY)) break; }
    return r;
}
static void SrcWrite(WORD Reg, WORD Data)
{
    DWORD r = SrcReady() & SRC_KEEP;
    OutD(Io + SMPRATE, r | ((DWORD)(Reg & 0x7F) << 25) | Data | SRC_RAM_WE);
}
static WORD SrcRead(WORD Reg)
{
    DWORD t = SrcReady() & SRC_KEEP, r;
    WORD n;
    OutD(Io + SMPRATE, t | ((DWORD)(Reg & 0x7F) << 25));
    r = SrcReady();
    for (n = 0; n < 0x1000 && (r & 0x00870000UL) != 0x00010000UL; n++) r = InD(Io + SMPRATE);
    return (WORD)r;
}
static void SrcInit(void)
{
    WORD k;
    OutD(Io + SMPRATE, SRC_DISABLE);
    for (k = 0; k < 0x80; k++) SrcWrite(k, 0);
    SrcWrite(SMP_DAC1 + SMP_TRUNC_N, 16 << 4);
    SrcWrite(SMP_DAC1 + SMP_INT_REGS, 16 << 10);
    SrcWrite(SMP_DAC2 + SMP_TRUNC_N, 16 << 4);
    SrcWrite(SMP_DAC2 + SMP_INT_REGS, 16 << 10);
    SrcWrite(SMP_VOL_ADC, 1 << 12); SrcWrite(SMP_VOL_ADC + 1, 1 << 12);
    SrcWrite(SMP_VOL_DAC1, 1 << 12); SrcWrite(SMP_VOL_DAC1 + 1, 1 << 12);
    SrcWrite(SMP_VOL_DAC2, 1 << 12); SrcWrite(SMP_VOL_DAC2 + 1, 1 << 12);
    SrcReady();
    OutD(Io + SMPRATE, 0);
}
static void Dac2Rate(WORD Rate)
{
    DWORD freq = (((DWORD)Rate << 15) + 1500) / 3000, r;
    r = (SrcReady() & (SRC_DISABLE | SRC_DIS_P1 | SRC_DIS_R1)) | SRC_DIS_P2;
    OutD(Io + SMPRATE, r);
    SrcWrite(SMP_DAC2 + SMP_INT_REGS, (SrcRead(SMP_DAC2 + SMP_INT_REGS) & 0x00FF) | (WORD)((freq >> 5) & 0xFC00));
    SrcWrite(SMP_DAC2 + SMP_VFREQ_FRAC, (WORD)(freq & 0x7FFF));
    r = SrcReady() & (SRC_DISABLE | SRC_DIS_P1 | SRC_DIS_R1);
    OutD(Io + SMPRATE, r);
}

/* ------------------------------------------------------------------ playing */
static void Fill(int Half)
{
    BYTE FAR *d = DmaBuf + Half * HALF;
    WORD got = 0;
    while (got < HALF) {
        WORD n = SndLen - SndPos;
        if (!n) {
            if (!Next) break;
            Snd = Next; SndLen = NextLen; SndPos = 0; Next = 0;     /* on to the queued buffer, no gap */
            continue;
        }
        if (n > HALF - got) n = HALF - got;
        Copy(d + got, Snd + SndPos, n);
        SndPos += n; got += n;
    }
    if (got < HALF) Set(d + got, 0x80, HALF - got);
    if (!got) Silent++;
}
static void Halt(void)
{
    Playing = 0;
    Ctrl &= ~DAC2_EN;
    OutD(Io + CTRL, Ctrl);
    Sctrl &= ~P2_INT_EN;
    OutD(Io + SERIAL, Sctrl);
}

/* Init */
int Drv0(SNDINFO FAR *i)
{
    if (i->PciVendor != 0x1274 && i->PciVendor != 0x1102) return 0;
    switch (i->PciDevice) {
    case 0x5000: Is1370 = 1; Str(i->Name, "Sound Blaster PCI 128 (ES1370)"); break;
    case 0x1371: Str(i->Name, "Sound Blaster PCI 128 (ES1371)"); break;
    case 0x5880: Str(i->Name, "Sound Blaster PCI 128 (CT5880)"); break;
    case 0x8938: Str(i->Name, "Sound Blaster PCI (EV1938)"); break;
    default: return 0;
    }
    if (!i->PciIo || !i->PciIrq || i->PciIrq > 15) return 0;
    Io = i->PciIo; Irq = i->PciIrq;
    DmaBuf = i->DmaBuf; DmaPhys = i->DmaPhys;
    if (Is1370) {
        Ctrl = CDC_EN | PCLKDIV(1411200UL / 11025 - 2);
        OutD(Io + CTRL, Ctrl);
        Sctrl = 0;
        OutD(Io + SERIAL, Sctrl);
        Ak4531(0x16, 0x03);                     /* reset off, power on */
        Ak4531(0x17, 0x00);                     /* clocks */
        Ak4531(0x00, 0x00); Ak4531(0x01, 0x00);     /* master: 0 dB */
        Ak4531(0x02, 0x06); Ak4531(0x03, 0x06);     /* voice (the DACs): 0 dB */
        Ak4531(0x10, 0x00);                     /* output mixer: */
        Ak4531(0x11, 0x0C);                     /*   the voice in */
    } else {
        Ctrl = 0;
        OutD(Io + CTRL, Ctrl);
        Sctrl = 0;
        OutD(Io + SERIAL, Sctrl);
        OutD(Io + 0x18, 0);                     /* legacy (the SB emulation hooks): off */
        OutD(Io + STATUS, 1UL << 14);           /* the AC'97 link: a warm reset */
        IoDelay(40);
        OutD(Io + STATUS, 0);
        SrcInit();
        Ac97(0x00, 0);                          /* the codec reset */
        IoDelay(400);
        Ac97(0x02, 0x0000);                     /* master: 0 dB, on */
        Ac97(0x04, 0x0000);                     /* headphones */
        Ac97(0x18, 0x0808);                     /* PCM out: 0 dB, on */
    }
    i->Caps = CAP_PCM;
    i->IrqUsed = Irq;
    return 1;
}

/* Play */
int Drv1(BYTE FAR *Data, WORD Len, WORD Rate)
{
    Halt();
    Snd = Data; SndLen = Len; SndPos = 0; Silent = 0; NextHalf = 0; Next = 0;
    Fill(0); Fill(1);
    Silent = 0;
    if (Is1370) Ctrl = (Ctrl & ~PCLKDIV(0x1FFF)) | PCLKDIV(1411200UL / Rate - 2);
    else Dac2Rate(Rate);
    OutD(Io + MEMPAGE, 0x0C);                   /* the page with DAC2's buffer registers */
    OutD(Io + DAC2ADDR, DmaPhys);
    OutD(Io + DAC2SIZE, (2 * HALF) / 4 - 1);    /* in 32-bit words, less one */
    OutD(Io + DAC2COUNT, HALF - 1);             /* an interrupt each half (8-bit mono: a byte a sample) */
    Sctrl = (Sctrl & ~(P2_PAUSE | 0x0CUL | P2_END_INC(7))) | P2_END_INC(1);   /* 8-bit mono */
    OutD(Io + SERIAL, Sctrl);
    Sctrl |= P2_INT_EN;
    OutD(Io + SERIAL, Sctrl);
    Playing = 1;
    Ctrl |= DAC2_EN;
    OutD(Io + CTRL, Ctrl);
    return 1;
}
int Drv2(void) { Halt(); return 1; }
int Drv3(void) { return Playing; }
int Drv4(void) { Halt(); return 1; }
DRV_UNUSED(5) DRV_UNUSED(6)

/* Queue: Data to play when what's playing runs out; Len 0 asks whether the queue is empty */
void Cli(void);
#pragma aux Cli = "cli";
void Sti(void);
#pragma aux Sti = "sti";
int Drv7(BYTE FAR *Data, WORD Len)
{
    int r;
    Cli();
    if (!Len) r = Next == 0;
    else if (Next) r = 0;
    else { Next = Data; NextLen = Len; r = 1; }
    Sti();
    return r;
}

void DrvIrq(void)
{
    DWORD st = InD(Io + STATUS);
    if (st & 0x02) {                            /* DAC2 */
        OutD(Io + SERIAL, Sctrl & ~P2_INT_EN);  /* acknowledged by turning its interrupt off and on */
        OutD(Io + SERIAL, Sctrl);
        if (Playing) {
            Fill(NextHalf);
            NextHalf ^= 1;
            if (Silent >= 2) Halt();
        }
    }
    if (Irq >= 8) outp(0xA0, 0x20);
    outp(0x20, 0x20);
}
