/*
 * sound.c - Apex97's sounds, through a sound driver: SBLASTER.DRV (Sound Blaster Pro, 16, AWE32),
 * ES1371.DRV (Sound Blaster PCI 128) and others play APEX97.SND's digital sounds; ADLIBG.DRV plays the
 * tunes on an FM chip (AdLib Gold). Without a sound card, the tunes play on the PC speaker.
 * Every sound is Apex97's own.
 */
#include "a97.h"
#include "../drivers/drv.h"
#include <dos.h>

/* ------------------------------------------------------------------ the tunes (the PC speaker, FM) */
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

/* ------------------------------------------------------------------ the driver */
static BOOL Started;
static WORD SndSeg;                 /* the driver's segment (0: the speaker) */
static SNDINFO Info;
static HWINFO Hw;
static BYTE FAR *DmaRaw, FAR *SndClip;
static int SndClipNo = -1;
static WORD SndClipLen, SndClipRate;
static void (__interrupt __far *OldVec)(void);
static int HookedIrq = -1;
static BYTE OldMask;

static int IrqVector(int Irq) { return Irq < 8 ? 8 + Irq : 0x70 + Irq - 8; }

static void Hook(int Irq, void FAR *Handler)
{
    OldVec = _dos_getvect(IrqVector(Irq));
    _dos_setvect(IrqVector(Irq), (void (__interrupt __far *)(void))Handler);
    if (Irq < 8) { OldMask = (BYTE)inp(0x21); outp(0x21, OldMask & ~(1 << Irq)); }
    else { OldMask = (BYTE)inp(0xA1); outp(0xA1, OldMask & ~(1 << (Irq - 8))); outp(0x21, inp(0x21) & ~4); }
    HookedIrq = Irq;
}

static void Unhook(void)
{
    int irq = HookedIrq;
    if (irq < 0) return;
    if (irq < 8) outp(0x21, (inp(0x21) & ~(1 << irq)) | (OldMask & (1 << irq)));
    else outp(0xA1, (inp(0xA1) & ~(1 << (irq - 8))) | (OldMask & (1 << (irq - 8))));
    _dos_setvect(IrqVector(irq), OldVec);
    HookedIrq = -1;
}

/* 8 KB for DMA, not across a 64 KB boundary (the DMA chip can't cross one) */
static BOOL DmaAlloc(void)
{
    DWORD p;
    if (DmaRaw) return TRUE;
    DmaRaw = (BYTE FAR *)_fmalloc(16384U);
    if (!DmaRaw) return FALSE;
    p = ((DWORD)FP_SEG(DmaRaw) << 4) + FP_OFF(DmaRaw);
    if ((p & 0xFFFF) + 8192 > 0x10000UL) p = (p + 0xFFFF) & ~0xFFFFUL;
    Info.DmaPhys = p;
    Info.DmaBuf = (BYTE FAR *)MK_FP((WORD)(p >> 4), (WORD)(p & 15));
    return TRUE;
}

static BOOL TryDriver(const char *File)
{
    char *b = getenv("BLASTER");
    if (!*File) return FALSE;
    SndSeg = DrvLoad(File);
    if (!SndSeg) return FALSE;
    memset(&Info, 0, sizeof(Info));
    DmaRaw = NULL;
    if (!DmaAlloc()) { DrvFree(SndSeg); SndSeg = 0; return FALSE; }
    Info.Base = Info.Irq = Info.Dma = 0xFFFF;
    if (b) {
        char *p = b;
        Info.HasBlaster = 1;
        while (*p) {
            char c = (char)(*p & 0xDF);
            if (c == 'A') Info.Base = (WORD)strtoul(p + 1, &p, 16);
            else if (c == 'I') Info.Irq = (WORD)strtoul(p + 1, &p, 10);
            else if (c == 'D') Info.Dma = (WORD)strtoul(p + 1, &p, 10);
            else { if (c == 'E') Info.Awe = 1; p++; }
        }
    }
    Info.PciBus = Hw.Bus; Info.PciDevFn = Hw.DevFn; Info.PciVendor = Hw.Vendor; Info.PciDevice = Hw.Device;
    Info.PciIo = Hw.Io; Info.PciIrq = Hw.Irq;
    if (Hw.DevFn != 0xFF && Hw.Vendor) PciWrite16(Hw.Bus, Hw.DevFn, 0x04, PciRead16(Hw.Bus, Hw.DevFn, 0x04) | 5);   /* I/O and bus mastering on */
    if (!DrvCall(SndSeg, 0, FP_OFF((void FAR *)&Info), FP_SEG((void FAR *)&Info), 0, 0)) {
        DrvFree(SndSeg); SndSeg = 0;
        _ffree(DmaRaw); DmaRaw = NULL;
        return FALSE;
    }
    if (Info.IrqUsed != 0xFFFF && Info.IrqUsed < 16 && DrvIrqEntry(SndSeg)) Hook(Info.IrqUsed, DrvIrqEntry(SndSeg));
    if (Info.Caps & CAP_PCM) SndClip = (BYTE FAR *)_fmalloc(60000U);
    _fstrcpy(SoundName, Info.Name);
    return TRUE;
}

void SoundInit(void)
{
    Playing = NULL; Tone(0);
    if (Started) return;
    Started = TRUE;
    strcpy(SoundName, "PC speaker");
    if (!stricmp(Set.Sound, "SPEAKER")) return;
    DetectSound(&Hw);
    if (!Set.Sound[0] || !stricmp(Set.Sound, "AUTO")) {
        if (TryDriver(Hw.Driver)) return;
        if (strcmp(Hw.Driver, "SBLASTER.DRV") && TryDriver("SBLASTER.DRV")) return;
        if (strcmp(Hw.Driver, "ADLIBG.DRV")) TryDriver("ADLIBG.DRV");
    } else TryDriver(Set.Sound);
}

const char *SoundCard(void)
{
    static HWINFO h;
    if (SndSeg) return SoundName;
    DetectSound(&h);                    /* (Setup: no drivers yet, just what's there) */
    return h.Driver[0] ? h.Name : NULL;
}

void SoundStop(void)
{
    Playing = NULL; Tone(0);
    if (SndSeg) DrvCall(SndSeg, 2, 0, 0, 0, 0);
}

void SoundDone(void)
{
    SoundStop();
    if (!SndSeg) { Started = FALSE; return; }
    DrvCall(SndSeg, 4, 0, 0, 0, 0);
    Unhook();
    DrvFree(SndSeg); SndSeg = 0;
    if (DmaRaw) _ffree(DmaRaw);
    if (SndClip) _ffree(SndClip);
    DmaRaw = SndClip = NULL;
    SndClipNo = -1;
    Started = FALSE;
}

/* APEX97.SND: "A97SND1", 0, the rate (WORD), the count (WORD), then for each sound its offset and
   length (DWORDs), then the sounds: 8-bit unsigned, mono */
static BOOL LoadClip(int Which)
{
    char path[96], sig[8];
    WORD hdr[2];
    DWORD ent[2];
    FILE *f;
    if (Which == SndClipNo) return TRUE;
    if (!SndClip) return FALSE;
    sprintf(path, "%s\\APEX97.SND", HomeDir);
    if (!(f = fopen(path, "rb"))) return FALSE;
    if (fread(sig, 1, 8, f) != 8 || memcmp(sig, "A97SND1", 7) || fread(hdr, 2, 2, f) != 2 || Which >= (int)hdr[1]) { fclose(f); return FALSE; }
    fseek(f, 12L + Which * 8L, SEEK_SET);
    if (fread(ent, 4, 2, f) != 2 || ent[1] > 60000UL) { fclose(f); return FALSE; }
    fseek(f, (long)ent[0], SEEK_SET);
    SndClipLen = (WORD)fread(SndClip, 1, (size_t)ent[1], f);
    fclose(f);
    SndClipRate = hdr[0];
    SndClipNo = Which;
    return TRUE;
}

void SoundPlay(int Which)
{
    if (!Set.Sounds || Which < 0 || Which >= SND_COUNT) return;
    SoundStop();
    if (SndSeg && (Info.Caps & CAP_PCM) && LoadClip(Which)) {
        DrvCall(SndSeg, 1, FP_OFF(SndClip), FP_SEG(SndClip), SndClipLen, SndClipRate);
        return;
    }
    if (SndSeg && (Info.Caps & CAP_FM)) {
        DrvCall(SndSeg, 6, FP_OFF((void FAR *)Tunes[Which]), FP_SEG((void FAR *)Tunes[Which]), 0, 0);
        return;
    }
    Playing = Tunes[Which];
    Left = Playing->Ticks;
    Tone(Playing->Hz);
}

/* called once a tick by the event loop */
void SoundTick(void)
{
    if (SndSeg && (Info.Caps & CAP_FM)) DrvCall(SndSeg, 5, 0, 0, 0, 0);
    if (!Playing) return;
    if (--Left > 0) return;
    Playing++;
    if (!Playing->Ticks) { SoundStop(); return; }
    Left = Playing->Ticks;
    Tone(Playing->Hz);
}

static BOOL Busy(void) { return Playing || (SndSeg && DrvCall(SndSeg, 3, 0, 0, 0, 0)); }

void SoundWait(void)
{
    DWORD t, until = Ticks() + 18 * 8;
    while (Busy() && Ticks() < until) { t = Ticks(); while (Ticks() == t) ; SoundTick(); }
}

/* the whole sound, waiting (for when Apex97 is about to leave the screen) */
void SoundPlayWait(int Which)
{
    SoundPlay(Which);
    SoundWait();
}
