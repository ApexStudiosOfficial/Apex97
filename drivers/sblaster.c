/*
 * SBLASTER.DRV - Sound Blaster Pro, Sound Blaster 16 and Sound Blaster AWE32 (and the Sound Blaster
 * 2.0, and the many cards that work like them): 8-bit sound by auto-init DMA, a buffer of two halves
 * played over and over, each half refilled from the interrupt handler when the card has played it.
 */
#include "drvc.h"

#define HALF 2048
static WORD Base = 0x220, Irq = 5, Dma = 1, Major, Minor;
static BYTE FAR *DmaBuf;
static DWORD DmaPhys;
static BYTE FAR *Snd;
static volatile WORD SndLen, SndPos;
static BYTE FAR * volatile Next;        /* a buffer queued to follow (Media Player's streaming) */
static volatile WORD NextLen;
static volatile int NextHalf, Silent, Playing;

static int DspWrite(BYTE v)
{
    WORD n = 0xFFFF;
    while ((inp(Base + 0xC) & 0x80) && --n) ;
    outp(Base + 0xC, v);
    return n != 0;
}
static int DspRead(void)
{
    WORD n = 0xFFFF;
    while (!(inp(Base + 0xE) & 0x80) && --n) ;
    return n ? inp(Base + 0xA) : -1;
}
static int DspReset(void)
{
    int i;
    outp(Base + 6, 1);
    IoDelay(16);
    outp(Base + 6, 0);
    for (i = 0; i < 200; i++) if (DspRead() == 0xAA) return 1;
    return 0;
}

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
    outp(0x0A, 4 | Dma);
    DspReset();
}

/* Init */
int Drv0(SNDINFO FAR *i)
{
    static const WORD ports[] = { 0x220, 0x240, 0x260, 0x280 };
    int k, found = 0;
    if (i->Base && i->Base != 0xFFFF) { Base = i->Base; found = DspReset(); }
    for (k = 0; k < 4 && !found; k++) { Base = ports[k]; found = DspReset(); }
    if (!found) return 0;
    if (i->Irq != 0xFFFF && i->Irq) Irq = i->Irq;
    if (i->Dma != 0xFFFF) Dma = i->Dma;
    DspWrite(0xE1);
    Major = DspRead(); Minor = DspRead();
    if (Major < 2) return 0;                         /* the first Sound Blaster can't loop a buffer */
    if (Major >= 4 && !i->HasBlaster) {             /* an SB16 says where it is in its mixer */
        BYTE q, d;
        outp(Base + 4, 0x80); q = (BYTE)inp(Base + 5);
        outp(Base + 4, 0x81); d = (BYTE)inp(Base + 5);
        if (q & 1) Irq = 2; else if (q & 2) Irq = 5; else if (q & 4) Irq = 7; else if (q & 8) Irq = 10;
        if (d & 1) Dma = 0; else if (d & 2) Dma = 1; else if (d & 8) Dma = 3;
    }
    if (Irq == 2) Irq = 9;
    if (Dma > 3) return 0;
    Str(i->Name, Major >= 4 ? (i->Awe ? "Sound Blaster AWE32" : "Sound Blaster 16") : Major == 3 ? "Sound Blaster Pro" : "Sound Blaster 2.0");
    i->Caps = CAP_PCM;
    i->IrqUsed = Irq;
    i->Base = Base; i->Irq = Irq; i->Dma = Dma;
    DmaBuf = i->DmaBuf; DmaPhys = i->DmaPhys;
    /* the mixer: wave and master up (the SB16's registers; the Pro's are the same two, a nibble a side) */
    if (Major >= 3) {
        outp(Base + 4, 0x22); outp(Base + 5, Major >= 4 ? 0xEE : 0xDD);
        outp(Base + 4, 0x04); outp(Base + 5, Major >= 4 ? 0xEE : 0xDD);
        if (Major == 3) { outp(Base + 4, 0x0E); outp(Base + 5, inp(Base + 5) & ~0x22); }   /* the Pro: mono, no filter */
    }
    return 1;
}

/* Play */
int Drv1(BYTE FAR *Data, WORD Len, WORD Rate)
{
    static const BYTE page[4] = { 0x87, 0x83, 0x81, 0x82 };
    WORD count = 2 * HALF - 1;
    Halt();
    Snd = Data; SndLen = Len; SndPos = 0; Silent = 0; NextHalf = 0; Next = 0;
    Fill(0); Fill(1);
    Silent = 0;
    outp(0x0A, 4 | Dma);
    outp(0x0C, 0);
    outp(0x0B, 0x58 | Dma);                     /* single, auto-init, memory to card */
    outp(Dma * 2, (BYTE)DmaPhys);
    outp(Dma * 2, (BYTE)(DmaPhys >> 8));
    outp(page[Dma], (BYTE)(DmaPhys >> 16));
    outp(Dma * 2 + 1, (BYTE)count);
    outp(Dma * 2 + 1, (BYTE)(count >> 8));
    outp(0x0A, Dma);
    DspWrite(0xD1);                             /* speaker on */
    DspWrite(0x40);                             /* the rate, as a time constant */
    DspWrite((BYTE)(256 - 1000000UL / Rate));
    Playing = 1;
    DspWrite(0x48);                             /* the block: a half */
    DspWrite((BYTE)(HALF - 1));
    DspWrite((BYTE)((HALF - 1) >> 8));
    DspWrite(0x1C);                             /* go: 8-bit auto-init */
    return 1;
}
int Drv2(void) { Halt(); return 1; }                /* Stop */
int Drv3(void) { return Playing; }                  /* Playing */
int Drv4(void) { Halt(); DspWrite(0xD3); return 1; }    /* Done: the speaker off too */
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
    inp(Base + 0xE);                            /* the 8-bit DMA interrupt, acknowledged */
    if (Playing) {
        Fill(NextHalf);
        NextHalf ^= 1;
        if (Silent >= 2) { DspWrite(0xDA); Playing = 0; }     /* both halves quiet: stop at this block's end */
    }
    if (Irq >= 8) outp(0xA0, 0x20);
    outp(0x20, 0x20);
}
