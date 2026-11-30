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
static const NOTE Start[]    = { {523, 3}, {659, 3}, {784, 3}, {1047, 5}, {0, 2}, {988, 2}, {1047, 2}, {1319, 7}, {0, 0} };
static const NOTE Exit[]     = { {1047, 3}, {784, 3}, {659, 3}, {523, 6}, {0, 0} };
static const NOTE Critical[] = { {440, 2}, {0, 1}, {311, 2}, {0, 1}, {220, 6}, {0, 0} };
static const NOTE Exclaim[]  = { {880, 2}, {1175, 5}, {0, 0} };
static const NOTE Default[]  = { {1319, 2}, {1047, 3}, {0, 0} };
static const NOTE Error[]    = { {220, 3}, {0, 1}, {185, 5}, {0, 0} };
static const NOTE Notify[]   = { {784, 2}, {988, 2}, {1175, 4}, {0, 0} };
static const NOTE Asterisk[] = { {1568, 2}, {2093, 5}, {0, 0} };
static const NOTE Question[] = { {659, 3}, {784, 5}, {0, 0} };
static const NOTE EmptyBin[] = { {150, 1}, {0, 1}, {120, 1}, {0, 1}, {180, 1}, {90, 3}, {0, 0} };
static const NOTE * const Tunes[SND_COUNT] = { Start, Exit, Critical, Exclaim, Default, Error, Notify, Asterisk, Question, EmptyBin };
const char *SoundEvents[SND_COUNT] = { "Start Apex97", "Exit Apex97", "Critical Stop", "Exclamation", "Default Beep",
    "Error", "Notify", "Asterisk", "Question", "Empty Garbage Bin" };

static const NOTE *Playing;
static int Left;
static void MediaTick(void);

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
WORD SoundClipMax = 60000U;     /* the event sounds' buffer (Apex Office keeps it smaller) */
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
    if (Info.Caps & CAP_PCM) SndClip = (BYTE FAR *)_fmalloc(SoundClipMax);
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
    MediaStop();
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
    if (fread(ent, 4, 2, f) != 2) { fclose(f); return FALSE; }
    fseek(f, (long)ent[0], SEEK_SET);
    SndClipLen = (WORD)fread(SndClip, 1, (size_t)MIN(ent[1], (DWORD)SoundClipMax), f);
    fclose(f);
    SndClipRate = hdr[0];
    SndClipNo = Which;
    return TRUE;
}

void SoundPlay(int Which)
{
    if (!Set.Sounds || Which < 0 || Which >= SND_COUNT) return;
    if (MediaBusy()) return;                /* Media Player has the sound card */
    SoundStop();
    if (Set.EventWav[Which][0] == '-') return;          /* (none) */
    if (Set.EventWav[Which][0] && SndSeg && (Info.Caps & CAP_PCM)) {
        char path[96];
        sprintf(path, "%s\\MEDIA\\%s", HomeDir, Set.EventWav[Which]);
        if (SoundPlayFile(path)) return;
    }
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
    MediaTick();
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

/* ------------------------------------------------------------------ .WAV files
   RIFF WAVE, PCM, 8 or 16 bits, mono or stereo, any rate: made 8-bit unsigned mono for the sound card,
   every other frame dropped above 24000 a second (the Sound Blaster's ordinary 8-bit playback tops out
   around there). */
BOOL WavOpen(const char *Path, WAVINFO *w)
{
    FILE *f = fopen(Path, "rb");
    char id[4];
    DWORD len;
    BOOL fmt = FALSE;
    memset(w, 0, sizeof(*w));
    if (!f) return FALSE;
    if (fread(id, 1, 4, f) != 4 || memcmp(id, "RIFF", 4) || fread(&len, 4, 1, f) != 1 || fread(id, 1, 4, f) != 4 || memcmp(id, "WAVE", 4)) { fclose(f); return FALSE; }
    while (fread(id, 1, 4, f) == 4 && fread(&len, 4, 1, f) == 1) {
        long next = ftell(f) + (long)len + (long)(len & 1);
        if (!memcmp(id, "fmt ", 4)) {
            WORD tag, ch, align, bits;
            DWORD rate, bps;
            fread(&tag, 2, 1, f); fread(&ch, 2, 1, f); fread(&rate, 4, 1, f); fread(&bps, 4, 1, f); fread(&align, 2, 1, f); fread(&bits, 2, 1, f);
            if (tag != 1 || (ch != 1 && ch != 2) || (bits != 8 && bits != 16) || rate < 4000 || rate > 48000UL) { fclose(f); return FALSE; }
            w->Channels = ch; w->Bits = bits; w->Rate = (WORD)rate;
            fmt = TRUE;
        } else if (!memcmp(id, "data", 4) && fmt) {
            w->DataPos = ftell(f); w->DataLen = len;
            w->Frame = (WORD)(w->Channels * (w->Bits / 8));
            w->Step = w->Rate > 24000 ? 2 : 1;
            w->OutRate = w->Rate / w->Step;
            fclose(f);
            return w->Frame != 0;
        }
        fseek(f, next, SEEK_SET);
    }
    fclose(f);
    return FALSE;
}

/* raw frames to 8-bit mono, every Step-th */
static WORD WavConvert(const WAVINFO *w, const BYTE FAR *Raw, WORD RawLen, BYTE FAR *Out)
{
    WORD i, n = 0, stride = w->Frame * w->Step;
    for (i = 0; i + w->Frame <= RawLen; i += stride) {
        int v;
        if (w->Bits == 8) v = w->Channels == 2 ? (Raw[i] + Raw[i + 1]) / 2 : Raw[i];
        else {
            int a = (signed char)Raw[i + 1];
            if (w->Channels == 2) a = (a + (signed char)Raw[i + 3]) / 2;
            v = a + 128;
        }
        Out[n++] = (BYTE)v;
    }
    return n;
}

static BYTE FAR *RawBuf;
static BOOL RawAlloc(void) { if (!RawBuf) RawBuf = (BYTE FAR *)_fmalloc(16384U); return RawBuf != NULL; }

/* a whole (short) sound from a .WAV: its first 60000 bytes once converted */
BOOL SoundPlayFile(const char *Path)
{
    WAVINFO w;
    FILE *f;
    DWORD left;
    WORD out = 0;
    if (!SndSeg || !(Info.Caps & CAP_PCM) || !SndClip || !RawAlloc() || !WavOpen(Path, &w)) return FALSE;
    if (!(f = fopen(Path, "rb"))) return FALSE;
    fseek(f, (long)w.DataPos, SEEK_SET);
    left = w.DataLen;
    while (left && (DWORD)out + 8192 < SoundClipMax) {
        WORD want = (WORD)MIN(left, 16384UL - 16384UL % (w.Frame * w.Step)), got;
        got = (WORD)fread(RawBuf, 1, want, f);
        if (!got) break;
        out += WavConvert(&w, RawBuf, got, SndClip + out);
        left -= got;
    }
    fclose(f);
    SndClipNo = -1;                     /* the event sounds' buffer now holds this */
    SoundStop();
    DrvCall(SndSeg, 1, FP_OFF(SndClip), FP_SEG(SndClip), out, w.OutRate);
    return TRUE;
}

BOOL SoundCanPlayWav(void) { return SndSeg && (Info.Caps & CAP_PCM); }

/* ------------------------------------------------------------------ Media Player's playing: a file streamed
   Two buffers of 8 KB: the driver plays one with the other queued behind it (entry 7); each tick, once
   the queue's empty (the first buffer played out), that buffer is filled from the file and queued. */
#define MCHUNK 8192
static WAVINFO MWav;
static char MPath[96];
static FILE *MFile;
static BYTE FAR *MBuf[2];
static int MState;                  /* 0 stopped, 1 playing, 2 paused */
static int MNext;                   /* the buffer to fill next */
static BOOL MEnd;                   /* the file's all been read */
static DWORD MPos, MStartTick;      /* where play (re)started, in output samples, and when */
static DWORD MFed;                  /* bytes of the data read so far */

BOOL MediaBusy(void) { return MState == 1; }
int MediaState(void) { return MState; }

static WORD MediaFill(int k)
{
    WORD want, got;
    DWORD left = MWav.DataLen - MFed;
    if (!left) { MEnd = TRUE; return 0; }
    want = (WORD)MIN(left, (DWORD)MCHUNK * MWav.Frame * MWav.Step);
    if (want > 16384U) want = 16384U - 16384U % (MWav.Frame * MWav.Step);
    got = (WORD)fread(RawBuf, 1, want, MFile);
    if (!got) { MEnd = TRUE; return 0; }
    MFed += got;
    if (MFed >= MWav.DataLen) MEnd = TRUE;
    return WavConvert(&MWav, RawBuf, got, MBuf[k]);
}

void MediaStop(void)
{
    if (MState == 1 && SndSeg) DrvCall(SndSeg, 2, 0, 0, 0, 0);
    MState = 0; MPos = 0;
    if (MFile) { fclose(MFile); MFile = NULL; }
}

BOOL MediaOpen(const char *Path)
{
    MediaStop();
    if (!WavOpen(Path, &MWav)) return FALSE;
    strcpy(MPath, Path);
    return TRUE;
}

DWORD MediaLength(void) { return MWav.Frame ? MWav.DataLen / MWav.Frame / MWav.Step : 0; }    /* in output samples */
WORD MediaRate(void) { return MWav.OutRate; }

DWORD MediaPosition(void)
{
    DWORD p = MPos;
    if (MState == 1) p += (Ticks() - MStartTick) * MWav.OutRate * 10 / 182;
    return MIN(p, MediaLength());
}

BOOL MediaPlay(void)
{
    WORD n;
    if (!SoundCanPlayWav() || !MPath[0] || MState == 1) return FALSE;
    if (!RawAlloc()) return FALSE;
    if (!MBuf[0]) MBuf[0] = (BYTE FAR *)_fmalloc(MCHUNK);
    if (!MBuf[1]) MBuf[1] = (BYTE FAR *)_fmalloc(MCHUNK);
    if (!MBuf[0] || !MBuf[1]) return FALSE;
    if (MPos >= MediaLength()) MPos = 0;
    if (!MFile && !(MFile = fopen(MPath, "rb"))) return FALSE;
    MFed = MPos * MWav.Step * MWav.Frame;
    fseek(MFile, (long)(MWav.DataPos + MFed), SEEK_SET);
    MEnd = FALSE;
    Playing = NULL; Tone(0);
    n = MediaFill(0);
    if (!n) return FALSE;
    DrvCall(SndSeg, 1, FP_OFF(MBuf[0]), FP_SEG(MBuf[0]), n, MWav.OutRate);
    MNext = 1;
    if (!MEnd && (n = MediaFill(1)) != 0) { DrvCall(SndSeg, 7, FP_OFF(MBuf[1]), FP_SEG(MBuf[1]), n, 0); MNext = 0; }
    MState = 1;
    MStartTick = Ticks();
    return TRUE;
}

void MediaPause(void)
{
    if (MState != 1) return;
    MPos = MediaPosition();
    DrvCall(SndSeg, 2, 0, 0, 0, 0);
    MState = 2;
}

void MediaSeek(DWORD Sample)
{
    BOOL was = MState == 1;
    if (was) DrvCall(SndSeg, 2, 0, 0, 0, 0);
    MPos = MIN(Sample, MediaLength());
    if (was) { MState = 2; MediaPlay(); }
}

static void MediaTick(void)
{
    if (MState != 1 || !SndSeg) return;
    if (!DrvCall(SndSeg, 3, 0, 0, 0, 0)) {          /* played out */
        MState = 0; MPos = 0;
        if (MFile) { fclose(MFile); MFile = NULL; }
        return;
    }
    if (!MEnd && DrvCall(SndSeg, 7, 0, 0, 0, 0)) {  /* the queue's empty: the buffer behind it is free */
        WORD n = MediaFill(MNext);
        if (n) { DrvCall(SndSeg, 7, FP_OFF(MBuf[MNext]), FP_SEG(MBuf[MNext]), n, 0); MNext ^= 1; }
    }
}
