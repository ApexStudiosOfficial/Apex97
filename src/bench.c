/* bench.c - "GFXBENCH" in Run: times the drawing, for working on speed (writes BENCH.TXT) */
#include "a97.h"
#include "apps.h"

static DWORD Now(void)                  /* in PIT counts (1.19 MHz), from the BIOS ticks and the PIT */
{
    DWORD t;
    WORD c;
    _disable();
    outp(0x43, 0);
    c = inp(0x40); c |= (WORD)inp(0x40) << 8;
    t = Ticks();
    _enable();
    return t * 65536UL + (WORD)(65535U - c);
}
#define MS(a, b) ((b - a) / 1193UL)

void GfxBench(void)
{
    char path[96];
    FILE *f;
    DWORD a, b;
    int i;
    sprintf(path, "%s\\BENCH.TXT", HomeDir);
    f = fopen(path, "a");
    if (!f) return;
    fprintf(f, "--- %dx%d %s\n", ScreenW, ScreenH, DisplayName);
    { unsigned max = 0; _dos_allocmem(0xFFFF, &max); fprintf(f, "largest free block %u KB\n", max / 64); }
    CursorHide();
    a = Now(); for (i = 0; i < 5; i++) { SetClip(MkRect(0, 0, ScreenW, ScreenH)); FillRect(0, 0, ScreenW, ScreenH, (BYTE)(i + 1)); } b = Now();
    fprintf(f, "fill screen x5      %5lu ms\n", MS(a, b));
    a = Now(); for (i = 0; i < 400; i++) DrawText(&FontUi, (i % 4) * 200, (i / 4) * 5 % (ScreenH - 20), "The quick brown fox jumps over", C_BLACK); b = Now();
    fprintf(f, "text x400           %5lu ms\n", MS(a, b));
    a = Now(); for (i = 0; i < 400; i++) DrawPic(&Icon32[i % 20], (i % 20) * 32, (i / 20) * 20 % (ScreenH - 32)); b = Now();
    fprintf(f, "icons32 x400        %5lu ms\n", MS(a, b));
    a = Now(); for (i = 0; i < 400; i++) Bevel(i % 300, i % 200, 100, 40, i & 1); b = Now();
    fprintf(f, "bevel x400          %5lu ms\n", MS(a, b));
    CrashAlive();
    CursorShow();
    a = Now(); for (i = 0; i < 300; i++) { MouseX = 100 + i; MouseY = 100 + i % 50; CursorHide(); CursorShow(); } b = Now();
    fprintf(f, "cursor x300         %5lu ms\n", MS(a, b));
    {
        extern BOOL PaintDirect;
        int k;
        for (k = 0; k < 2; k++) {
            PaintDirect = k == 1;
            {
                extern DWORD BankSwitches;
                DWORD n0 = BankSwitches;
                a = Now(); for (i = 0; i < 3; i++) { Invalidate(MkRect(0, 0, ScreenW, ScreenH)); Flush(); CrashAlive(); } b = Now();
                fprintf(f, "repaint all x3 %s %5lu ms, %lu bank switches\n", k ? "direct " : "strip  ", MS(a, b), BankSwitches - n0);
            }
            a = Now(); for (i = 0; i < 20; i++) { Invalidate(MkRect(ScreenW / 4, ScreenH / 4, ScreenW / 2, ScreenH / 2)); Flush(); CrashAlive(); } b = Now();
            fprintf(f, "repaint 1/4 x20 %s %5lu ms\n", k ? "direct" : "strip ", MS(a, b));
        }
        PaintDirect = FALSE;
        fprintf(f, "strip %u bytes\n", OffAlloc());
        if (KeyShift() & 0x10)          /* (Scroll Lock: a long run of repaints, for a profiler to watch) */
            for (i = 0; i < 1000; i++) { Invalidate(MkRect(0, 0, ScreenW, ScreenH)); Flush(); CrashAlive(); }
    }
    fclose(f);
}
