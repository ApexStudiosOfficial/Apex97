/*
 * drv.h - Apex97's drivers (.DRV files): what Apex97 and a driver hand each other.
 *
 * A driver is a small program in one 64 KB segment (built like a .COM file), loaded by Apex97 at
 * offset 100h of memory it sets aside. At 100h is a header: "A97DRV1", 0, then the offsets of its
 * entry points, each called with a far call; arguments go in AX, DX, BX, CX (OpenWatcom's register
 * convention), a far pointer taking two of them (offset in AX, segment in DX). Each entry sets DS to
 * the driver's own segment and goes back with RETF.
 *
 *   Display drivers (KIND_DISPLAY): the video card's own bank switching, much quicker than the BIOS.
 *     0 Init(DISPINFO far *)  1 if this is the card it drives (and the driver works on it)
 *     1 SetBank(WORD bank)    bank in 64 KB units
 *     2 Done()
 *     3 SetMode(WORD width)   640 or 800: sets 256 colours itself, for a card whose BIOS has no VESA
 *                             (Apex97 has set BIOS mode 13h first); 0 if it can't (S3.DRV can)
 *     4 Leave()               before the BIOS sets a text mode again, after SetMode
 *   Sound drivers (KIND_SOUND):
 *     0 Init(SNDINFO far *)   1 if the card is there
 *     1 Play(BYTE far *data, WORD length, WORD rate)   8-bit unsigned mono (CAP_PCM)
 *     2 Stop()
 *     3 Playing()             1 while a sound plays
 *     4 Done()                quiet, the card left as it was found
 *     5 Tick()                once a timer tick (18.2 a second): for tunes on an FM chip
 *     6 Notes(NOTE far *)     a tune (CAP_FM)
 *     7 Queue(BYTE far *data, WORD length)   to play straight after what's playing (CAP_PCM);
 *                             1 if taken, 0 if one's already waiting; length 0: 1 if none is waiting
 *   The header's IrqEntry is a sound driver's interrupt handler; Apex97 puts it in the vector table
 *   for SNDINFO.Irq and takes it out again.
 *
 * Apex97 is free software under the GNU GPL, version 2 or later.
 */
#ifndef DRV_H
#define DRV_H

#define DRV_SIG "A97DRV1"
enum { KIND_DISPLAY = 1, KIND_SOUND = 2 };
#define CAP_PCM 1
#define CAP_FM  2

#pragma pack(1)
typedef struct {
    char Sig[8];
    unsigned short Entry[8];        /* offsets of the far entry points */
    unsigned short IrqEntry;        /* a sound driver's interrupt handler (0: none) */
} DRVHEAD;

typedef struct {
    /* from Apex97 */
    unsigned short Gran;            /* the VESA window's granularity, KB */
    unsigned short WinFuncOff, WinFuncSeg;    /* the VESA BIOS's window function (0: none) */
    unsigned char PciBus, PciDevFn;   /* the card on the PCI bus (PciDevFn 0xFF: not PCI) */
    unsigned short PciVendor, PciDevice;
    unsigned short PciIo;           /* an I/O base address from the card's PCI registers, or 0 */
    /* from the driver */
    char Name[48];
} DISPINFO;

typedef struct {
    /* from Apex97 (what it knows: the BLASTER setting, the PCI card) */
    unsigned short Base, Irq, Dma;  /* 0 / 0xFFFF: unknown */
    unsigned char HasBlaster;       /* a BLASTER variable was there */
    unsigned char Awe;              /* ...with an E (EMU8000) setting in it: an AWE32 */
    unsigned char PciBus, PciDevFn;
    unsigned short PciVendor, PciDevice, PciIo, PciIrq;
    unsigned char __far *DmaBuf;    /* 8 KB that doesn't cross a 64 KB boundary (for DMA) */
    unsigned long DmaPhys;
    /* from the driver */
    unsigned short Caps;            /* CAP_PCM, CAP_FM */
    unsigned short IrqUsed;         /* the IRQ its handler wants (0xFFFF: none) */
    char Name[48];
} SNDINFO;

typedef struct { unsigned short Hz; unsigned char Ticks; } NOTE;    /* Hz 0: a rest; Ticks 0: the end */
#pragma pack()
#endif
