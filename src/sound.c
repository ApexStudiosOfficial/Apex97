/*
 * sound.c - Apex97's sounds, on the PC speaker: short tunes played a note per timer tick, so the
 * desktop keeps going while they play. (Every PC has a speaker; the tunes are Apex97's own.)
 */
#include "a97.h"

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

void SoundInit(void) { Playing = NULL; Tone(0); }

void SoundStop(void) { Playing = NULL; Tone(0); }

void SoundPlay(int Which)
{
    if (!Set.Sounds || Which < 0 || Which >= SND_COUNT) return;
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

/* the whole tune, waiting (for when Apex97 is about to leave the screen) */
void SoundPlayWait(int Which)
{
    DWORD t;
    SoundPlay(Which);
    while (Playing) { t = Ticks(); while (Ticks() == t) ; SoundTick(); }
}
