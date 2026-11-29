/*
 * sound.c - Apex97's sounds. With a Sound Blaster (or a card that works like one: VirtualBox's and
 * VMware's SoundBlaster 16, PCem's, QEMU's sb16) they're digital, from APEX97.SND, played by DMA while
 * the desktop keeps going; otherwise short tunes on the PC speaker, a note per timer tick.
 * Every sound is Apex97's own.
 *
 * The Sound Blaster plays an 8 KB buffer of two halves over and over ("auto-init" DMA); each time it
 * finishes a half it raises its IRQ, and the handler here fills that half with what comes next.
 */
#include "a97.h"

/* ------------------------------------------------------------------ the PC speaker */
typedef struct { WORD Hz; BYTE Ticks; } NOTE;      /* Hz 0: a rest; Ticks 0 ends the tune */

static const NOTE Start[] = { {523, 3}, {659, 3}, {784, 3}, {1047, 5}, {0, 2}, {988, 2}, {1047, 2}, {1319, 7}, {0, 0} };
static const NOTE Exit[]  = { {1047, 3}, {784, 3}, {659, 3}, {523, 6}, {0, 0} };
static const NOTE Ding[]  = { {1319, 2}, {1047, 3}, {0, 0} };
static const NOTE Error[] = { {220, 3}, {0, 1}, {185, 5}, {0, 0} };
static const NOTE * const Tunes[SND_COUNT] = { Start, Exit, Ding, Error };

static const NOTE *Playing;
static int Left;

static void Tone(WORD Hz)
{
    if (!Hz) { outp(0x61, inp(0x61) & 0xFC); return; }
    {
        WORD div = (WORD)(1193180UL / Hz);
        outp(0x43, 0xB6);
        outp(0x42, div & 0xFF);
        outp(0x42, div >> 8);
        outp(0x61, inp(0x61) | 3);
    }
}

/* ------------------------------------------------------------------ the Sound Blaster */
#define HALF 2048
static BOOL Detected, HaveSb, Hooked;
static WORD SbBase = 0x220, SbRate = 11025;
static int SbIrq = 5, SbDma = 1, SbMajor;
static char SbName[48];
static void (__interrupt __far *OldVec)(void);
static BYTE OldMask;
static BYTE FAR *DmaRaw, FAR *DmaBuf;
static DWORD DmaPhys;
static BYTE FAR *Snd;              /* the sound playing now (up to 60000 bytes) */
static int SndNo = -1;
static volatile WORD SndLen, SndPos;
static volatile int NextHalf, Silent;
static volatile BOOL SbPlaying;

static BOOL DspWrite(BYTE v)
{
    WORD n = 0xFFFF;
    while ((inp(SbBase + 0xC) & 0x80) && --n) ;
    outp(SbBase + 0xC, v);
    return n != 0;
}

static int DspRead(void)
{
    WORD n = 0xFFFF;
    while (!(inp(SbBase + 0xE) & 0x80) && --n) ;
    return n ? inp(SbBase + 0xA) : -1;
}

static BOOL DspReset(void)
{
    int i;
    outp(SbBase + 6, 1);
    for (i = 0; i < 100; i++) inp(SbBase + 6);         /* a few microseconds */
    outp(SbBase + 6, 0);
    for (i = 0; i < 100; i++) if (DspRead() == 0xAA) return TRUE;
    return FALSE;
}

static void Fill(int Half)
{
    BYTE FAR *d = DmaBuf + Half * HALF;
    WORD n = SndLen - SndPos;
    if (n > HALF) n = HALF;
    if (n) _fmemcpy(d, Snd + SndPos, n);
    if (n < HALF) _fmemset(d + n, 0x80, HALF - n);
    SndPos += n;
    if (!n) Silent++;
}

static void __interrupt __far SbHandler(void)
{
    inp(SbBase + 0xE);                  /* the 8-bit DMA interrupt, acknowledged */
    if (SbPlaying) {
        Fill(NextHalf);
        NextHalf ^= 1;
        if (Silent >= 2) {              /* both halves quiet: the sound is over */
            DspWrite(0xDA);             /* stop at the end of this block */
            SbPlaying = FALSE;
        }
    }
    if (SbIrq >= 8) outp(0xA0, 0x20);
    outp(0x20, 0x20);
}

static int IrqVector(void) { return SbIrq < 8 ? 8 + SbIrq : 0x70 + SbIrq - 8; }

static void DmaStop(void) { outp(0x0A, 4 | SbDma); }

static void Detect(void)
{
    char *b = getenv("BLASTER");
    static const WORD Ports[] = { 0x220, 0x240, 0x260, 0x280 };
    int i;
    Detected = TRUE;
    if (b) {
        while (*b) {
            char c = (char)(*b++ & 0xDF);
            if (c == 'A') SbBase = (WORD)strtoul(b, &b, 16);
            else if (c == 'I') SbIrq = (int)strtoul(b, &b, 10);
            else if (c == 'D') SbDma = (int)strtoul(b, &b, 10);
        }
        HaveSb = DspReset();
    } else {
        for (i = 0; i < 4 && !HaveSb; i++) { SbBase = Ports[i]; HaveSb = DspReset(); }
    }
    if (!HaveSb || SbDma > 3) { HaveSb = FALSE; return; }
    DspWrite(0xE1);
    SbMajor = DspRead();
    DspRead();
    if (SbMajor >= 4 && !b) {           /* a Sound Blaster 16 says where it is in its mixer */
        BYTE irq, dma;
        outp(SbBase + 4, 0x80); irq = (BYTE)inp(SbBase + 5);
        outp(SbBase + 4, 0x81); dma = (BYTE)inp(SbBase + 5);
        if (irq & 1) SbIrq = 2; else if (irq & 2) SbIrq = 5; else if (irq & 4) SbIrq = 7; else if (irq & 8) SbIrq = 10;
        if (dma & 1) SbDma = 0; else if (dma & 2) SbDma = 1; else if (dma & 8) SbDma = 3;
    }
    if (SbIrq == 2) SbIrq = 9;
    sprintf(SbName, "%s (%Xh, IRQ %d, DMA %d)", SbMajor >= 4 ? "Sound Blaster 16" : SbMajor == 3 ? "Sound Blaster Pro" : "Sound Blaster",
            SbBase, SbIrq == 9 ? 2 : SbIrq, SbDma);
    if (SbMajor < 2) HaveSb = FALSE;    /* the first Sound Blaster can't loop a buffer */
}

const char *SoundCard(void)
{
    if (!Detected) Detect();
    return HaveSb ? SbName : NULL;
}

/* the DMA buffer: 2 halves, not across a 64 KB boundary (the DMA chip can't cross one) */
static BOOL DmaAlloc(void)
{
    DWORD p;
    if (DmaBuf) return TRUE;
    DmaRaw = (BYTE FAR *)_fmalloc(4 * HALF);
    if (!DmaRaw) return FALSE;
    p = ((DWORD)FP_SEG(DmaRaw) << 4) + FP_OFF(DmaRaw);
    if ((p & 0xFFFF) + 2 * HALF > 0x10000UL) p = (p + 0xFFFF) & ~0xFFFFUL;
    DmaPhys = p;
    DmaBuf = (BYTE FAR *)MK_FP((WORD)(p >> 4), (WORD)(p & 15));
    Snd = (BYTE FAR *)_fmalloc(60000U);
    if (!Snd) { _ffree(DmaRaw); DmaRaw = DmaBuf = NULL; return FALSE; }
    return TRUE;
}

void SoundInit(void)
{
    Playing = NULL; Tone(0);
    if (!Detected) Detect();
    if (!HaveSb || Hooked) return;
    if (!DmaAlloc()) { HaveSb = FALSE; return; }
    OldVec = _dos_getvect(IrqVector());
    _dos_setvect(IrqVector(), SbHandler);
    if (SbIrq < 8) { OldMask = (BYTE)inp(0x21); outp(0x21, OldMask & ~(1 << SbIrq)); }
    else { OldMask = (BYTE)inp(0xA1); outp(0xA1, OldMask & ~(1 << (SbIrq - 8))); outp(0x21, inp(0x21) & ~4); }
    Hooked = TRUE;
    if (SbMajor >= 4) {                 /* the SB16's mixer: master and wave up */
        outp(SbBase + 4, 0x22); outp(SbBase + 5, 0xEE);
        outp(SbBase + 4, 0x04); outp(SbBase + 5, 0xEE);
    }
}

static void SbStop(void)
{
    if (!Hooked) return;
    _disable();
    SbPlaying = FALSE;
    _enable();
    DmaStop();
    DspReset();
}

void SoundDone(void)
{
    SoundStop();
    if (!Hooked) return;
    SbStop();
    if (SbIrq < 8) outp(0x21, (inp(0x21) & ~(1 << SbIrq)) | (OldMask & (1 << SbIrq)));
    else outp(0xA1, (inp(0xA1) & ~(1 << (SbIrq - 8))) | (OldMask & (1 << (SbIrq - 8))));
    _dos_setvect(IrqVector(), OldVec);
    Hooked = FALSE;
    _ffree(DmaRaw); _ffree(Snd);
    DmaRaw = DmaBuf = Snd = NULL;
    SndNo = -1;
}

/* APEX97.SND: "A97SND1", 0, the rate (WORD), the count (WORD), then for each sound its offset and
   length (DWORDs), then the sounds: 8-bit unsigned, mono */
static BOOL LoadClip(int Which)
{
    char path[96], sig[8];
    WORD hdr[2];
    DWORD ent[2];
    FILE *f;
    if (Which == SndNo) return TRUE;
    sprintf(path, "%s\\APEX97.SND", HomeDir);
    if (!(f = fopen(path, "rb"))) return FALSE;
    if (fread(sig, 1, 8, f) != 8 || memcmp(sig, "A97SND1", 7) || fread(hdr, 2, 2, f) != 2 || Which >= (int)hdr[1]) { fclose(f); return FALSE; }
    fseek(f, 12L + Which * 8L, SEEK_SET);
    if (fread(ent, 4, 2, f) != 2 || ent[1] > 60000UL) { fclose(f); return FALSE; }
    fseek(f, (long)ent[0], SEEK_SET);
    SndLen = (WORD)fread(Snd, 1, (size_t)ent[1], f);   /* a far buffer: the large model's fread takes it */
    fclose(f);
    SbRate = hdr[0];
    SndNo = Which;
    return TRUE;
}

static BOOL SbPlay(int Which)
{
    static const BYTE Page[4] = { 0x87, 0x83, 0x81, 0x82 };
    WORD count = 2 * HALF - 1;
    if (!Hooked) return FALSE;
    SbStop();
    if (!LoadClip(Which)) return FALSE;
    SndPos = 0; Silent = 0; NextHalf = 0;
    Fill(0); Fill(1);
    Silent = 0;
    DmaStop();
    outp(0x0C, 0);                                       /* the flip-flop */
    outp(0x0B, 0x58 | SbDma);                            /* single, auto-init, memory to card */
    outp(SbDma * 2, (BYTE)(DmaPhys & 0xFF));
    outp(SbDma * 2, (BYTE)((DmaPhys >> 8) & 0xFF));
    outp(Page[SbDma], (BYTE)(DmaPhys >> 16));
    outp(SbDma * 2 + 1, count & 0xFF);
    outp(SbDma * 2 + 1, count >> 8);
    outp(0x0A, SbDma);                                   /* unmasked */
    DspWrite(0xD1);                                      /* speaker on */
    DspWrite(0x40);
    DspWrite((BYTE)(256 - 1000000UL / SbRate));
    SbPlaying = TRUE;
    DspWrite(0x48);                                      /* block: a half */
    DspWrite((HALF - 1) & 0xFF);
    DspWrite((HALF - 1) >> 8);
    DspWrite(0x1C);                                      /* go: 8-bit auto-init */
    return TRUE;
}

/* ------------------------------------------------------------------ either */
void SoundStop(void) { Playing = NULL; Tone(0); }

void SoundPlay(int Which)
{
    if (!Set.Sounds || Which < 0 || Which >= SND_COUNT) return;
    SoundStop();
    if (SbPlay(Which)) return;
    Playing = Tunes[Which];
    Left = Playing->Ticks;
    Tone(Playing->Hz);
}

/* called once a tick by the event loop */
void SoundTick(void)
{
    if (!Playing) return;
    if (--Left > 0) return;
    Playing++;
    if (!Playing->Ticks) { SoundStop(); return; }
    Left = Playing->Ticks;
    Tone(Playing->Hz);
}

void SoundWait(void)
{
    DWORD t, until = Ticks() + 18 * 8;
    while ((Playing || SbPlaying) && Ticks() < until) { t = Ticks(); while (Ticks() == t) ; SoundTick(); }
}

/* the whole sound, waiting (for when Apex97 is about to leave the screen) */
void SoundPlayWait(int Which)
{
    SoundPlay(Which);
    SoundWait();
}
