/*
 * crash.c - when Apex97 can't go on: a blue screen, then the computer restarts (a key, or by itself after
 * 15 seconds) rather than sitting there hung.
 *
 * It's shown for a fatal processor exception in Apex97 (divide error, INT 0; invalid instruction, INT 6),
 * and when Apex97 stops responding: the timer interrupt checks that the event loop has come round in the
 * last 20 seconds (it doesn't while a DOS program or Apex Office has the screen). DOS's critical-error
 * prompt ("Abort, Retry, Fail?", which would scribble over the graphics screen) is answered Fail, so a
 * missing floppy is just a file that can't be opened.
 */
#include "a97.h"
#include <bios.h>

static void (__interrupt __far *Old0)(), (__interrupt __far *Old6)(), (__interrupt __far *Old8)();
static BOOL Hooked;
static volatile DWORD AliveAt;          /* the BIOS tick count when the event loop last came round */
static volatile int Crashing;
#define BIOS_TICKS (*(volatile DWORD __far *)MK_FP(0x40, 0x6C))
#define HANG_TICKS (18 * 20)

void CrashAlive(void) { AliveAt = BIOS_TICKS; }

static void Reboot(void)
{
    void (__far *reset)(void) = (void (__far *)(void))MK_FP(0xFFFF, 0x0000);
    *(WORD __far *)MK_FP(0x40, 0x72) = 0x1234;      /* a warm start: no memory test */
    outp(0x64, 0xFE);                               /* the keyboard controller pulses the reset line */
    { long i; for (i = 0; i < 200000L; i++) ; }
    reset();                                        /* or start the BIOS again ourselves */
}

static void Put(int x, int y, const char *s, BYTE a)
{
    WORD __far *v = (WORD __far *)MK_FP(0xB800, (y * 80 + x) * 2);
    while (*s) *v++ = (WORD)((BYTE)*s++ | (a << 8));
}

/* the blue screen; doesn't come back */
void BlueScreen(const char *What, const char *Detail)
{
    union REGS r;
    int i, left = -1;
    DWORD start;
    char line[80];
    Crashing = 1;
    outp(0x20, 0x20);                       /* (if it was the timer that noticed: let it tick again) */
    _enable();
    outp(0x61, inp(0x61) & 0xFC);           /* the speaker off */
    outp(0x21, 0xFC); outp(0xA1, 0xFF);     /* only the timer and keyboard interrupts now */
    GfxText();
    r.h.ah = 1; r.x.cx = 0x2000; int86(0x10, &r, &r);      /* no cursor */
    for (i = 0; i < 25; i++) Put(0, i, "                                                                                ", 0x1F);
    Put(36, 6, " Apex97 ", 0x71);
    Put(6, 9, What, 0x1F);
    if (Detail) Put(6, 10, Detail, 0x1F);
    Put(6, 12, "Apex97 can't go on, and any work you hadn't saved has been lost.", 0x1F);
    Put(6, 14, "*  Press any key to restart your computer.", 0x1F);
    Put(6, 16, "*  Or wait: your computer restarts by itself in 15 seconds.", 0x1F);
    start = BIOS_TICKS;
    while (_bios_keybrd(_KEYBRD_READY)) _bios_keybrd(_KEYBRD_READ);
    for (;;) {
        int s = 15 - (int)((BIOS_TICKS - start) * 10 / 182);
        if (s != left) {
            left = s;
            sprintf(line, "Restarting in %2d second%s...  ", s, s == 1 ? "" : "s");
            Put(28, 20, line, 0x1E);
        }
        if (s <= 0 || _bios_keybrd(_KEYBRD_READY)) break;
    }
    Reboot();
}

static void __interrupt __far DivideError(union INTPACK r)
{
    char d[80];
    sprintf(d, "A fatal exception 00 (divide error) at %04X:%04X in APEX97.EXE.", r.w.cs, r.w.ip);
    BlueScreen("An error has occurred in Apex97.", d);
}

static void __interrupt __far BadOpcode(union INTPACK r)
{
    char d[80];
    sprintf(d, "A fatal exception 06 (invalid instruction) at %04X:%04X in APEX97.EXE.", r.w.cs, r.w.ip);
    BlueScreen("An error has occurred in Apex97.", d);
}

static void __interrupt __far TimerTick(void)
{
    if (Hooked && !Crashing && AliveAt && BIOS_TICKS - AliveAt > HANG_TICKS) {
        Crashing = 1;
        BlueScreen("Apex97 has stopped responding.", "Nothing has happened for 20 seconds: Apex97 seems to be stuck.");
    }
    _chain_intr(Old8);
}

static int __far CritError(unsigned Dev, unsigned Code, unsigned __far *Header)
{
    (void)Dev; (void)Code; (void)Header;
    return _HARDERR_FAIL;
}

void CrashInit(void)
{
    if (Hooked) return;
    Old0 = _dos_getvect(0); Old6 = _dos_getvect(6); Old8 = _dos_getvect(8);
    _dos_setvect(0, (void (__interrupt __far *)())DivideError);
    _dos_setvect(6, (void (__interrupt __far *)())BadOpcode);
    CrashAlive();
    _dos_setvect(8, TimerTick);
    _harderr(CritError);
    Hooked = TRUE;
}

/* before a DOS program has the computer (its own errors are its own), and when Apex97 leaves */
void CrashDone(void)
{
    if (!Hooked) return;
    Hooked = FALSE;
    _dos_setvect(8, Old8); _dos_setvect(6, Old6); _dos_setvect(0, Old0);
}
