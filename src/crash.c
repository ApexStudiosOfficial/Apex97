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

static void (__interrupt __far *Old0)(), (__interrupt __far *Old6)(), (__interrupt __far *Old8)(), (__interrupt __far *Old9)(), (__interrupt __far *Old15)();
volatile BOOL CtrlAltDel;              /* pressed (and kept from the BIOS, which would restart the computer) */
static BOOL Hooked;
static volatile DWORD AliveAt;          /* the BIOS tick count when the event loop last came round */
static volatile int Crashing;
static char CrashTrace[60];
#define BIOS_TICKS (*(volatile DWORD __far *)MK_FP(0x40, 0x6C))
#define HANG_TICKS (18 * 20)

void CrashAlive(void) { AliveAt = BIOS_TICKS; }
const char *CrashWhat;                  /* what the window manager was doing (the blue screen says) */
const char FAR *CrashWin;               /* and for which window (its title) */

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
    if (CrashTrace[0]) { sprintf(line, "Calls:%s", CrashTrace); Put(6, 22, line, 0x17); }
    if (CrashWhat) {
        char t[40];
        _fstrncpy(t, CrashWin ? CrashWin : "", 39); t[39] = 0;
        sprintf(line, "While: %s%s%s", CrashWhat, t[0] ? " - " : "", t);
        Put(6, 23, line, 0x17);
    }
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

/* (for the report: where, as the program's own addresses - the load segment taken off - and the calls
   it was in, from the stack frames; and what it was doing, for which window) */
static void Where(char *d, union INTPACK *r)
{
    WORD base = _psp + 0x10, bp = r->w.bp;
    int i;
    char t[40];
    sprintf(d, "%04X:%04X (%04X)", r->w.cs, r->w.ip, r->w.cs - base);
    CrashTrace[0] = 0;
    for (i = 0; i < 4 && bp && bp < 0xFFF8; i++) {
        WORD FAR *f = (WORD FAR *)MK_FP(FP_SEG((void FAR *)&i), bp & ~1);     /* (the stack it ran on: this one) */
        if (bp & 1) sprintf(t, " %04X:%04X", f[2] - base, f[1]);      /* (a far frame: BP was made odd) */
        else sprintf(t, " near:%04X", f[1]);
        strcat(CrashTrace, t);
        if (f[0] <= bp) break;
        bp = f[0];
    }
}

static void __interrupt __far DivideError(union INTPACK r)
{
    char d[100], w[40];
    Where(w, &r);
    sprintf(d, "A fatal exception 00 (divide error) at %s in APEX97.", w);
    BlueScreen("An error has occurred in Apex97.", d);
}

static void __interrupt __far BadOpcode(union INTPACK r)
{
    char d[100], w[40];
    Where(w, &r);
    sprintf(d, "A fatal exception 06 (invalid instruction) at %s in APEX97.", w);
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

/* Ctrl+Alt+Del: Apex97's Task List rather than a restart (as Windows 95 did); the event loop sees the
   flag. Pressed again while it's up, it's a restart. Every other key goes on to the BIOS. */
static void __interrupt __far KeyboardInt(void)
{
    /* (the port's read only with Ctrl and Alt down: on some machines - QEMU's, for one - reading it takes the
       byte, and the BIOS would get the next one, a grey key coming twice) */
    BYTE sh = *(BYTE __far *)MK_FP(0x40, 0x17), sc = (sh & 0x0C) == 0x0C && !CtrlAltDel ? (BYTE)inp(0x60) : 0;
    if (sc == 0x53 || sc == 0xE0) {     /* (the grey Del's E0 too: the BIOS mustn't see it) */
        BYTE a = (BYTE)inp(0x61);
        outp(0x61, a | 0x80); outp(0x61, a);           /* (taken: the XT way of saying so; harmless on an AT) */
        if (sc == 0x53) CtrlAltDel = TRUE;
        outp(0x20, 0x20);
        return;
    }
    _chain_intr(Old9);
}

/* the BIOS's keyboard hook (INT 15h, AH 4Fh: each scan code, before the BIOS acts on it - with the grey Del
   key the BIOS may take both bytes in one interrupt, past KeyboardInt): Ctrl+Alt+Del taken here too */
volatile BYTE KeyHeld[128];             /* the keys down now, by scan code (the arcade games steer by them) */
volatile BYTE KeyHit[128];              /* pressed since the game last looked (a tap quicker than a frame still counts) */
static void __interrupt __far Int15(union INTPACK r)
{
    BYTE sh = *(BYTE __far *)MK_FP(0x40, 0x17);
    if (r.h.ah == 0x4F && r.h.al != 0xE0 && r.h.al != 0xE1) { KeyHeld[r.h.al & 0x7F] = (BYTE)!(r.h.al & 0x80); if (!(r.h.al & 0x80)) KeyHit[r.h.al] = 1; }
    if (r.h.ah == 0x4F && (r.h.al & 0x7F) == 0x53 && (sh & 0x0C) == 0x0C) {
        if (!(r.h.al & 0x80) && !CtrlAltDel) { CtrlAltDel = TRUE; r.w.flags &= ~INTR_CF; return; }      /* (taken: the BIOS ignores it) */
        if (r.h.al & 0x80) { r.w.flags &= ~INTR_CF; return; }
    }
    _chain_intr(Old15);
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
    Old9 = _dos_getvect(9);
    _dos_setvect(9, KeyboardInt);
    Old15 = _dos_getvect(0x15);
    _dos_setvect(0x15, (void (__interrupt __far *)())Int15);
    _harderr(CritError);
    Hooked = TRUE;
}

/* before a DOS program has the computer (its own errors are its own), and when Apex97 leaves */
void CrashDone(void)
{
    if (!Hooked) return;
    Hooked = FALSE;
    _dos_setvect(0x15, Old15); _dos_setvect(9, Old9); _dos_setvect(8, Old8); _dos_setvect(6, Old6); _dos_setvect(0, Old0);
}
