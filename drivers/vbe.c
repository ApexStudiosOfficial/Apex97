/*
 * VBE.DRV - any VESA Super VGA card: banks switched by a direct far call to the VESA BIOS's window
 * function (the way VESA meant it to be done quickly), not through INT 10h each time.
 */
#include "drvc.h"

static WORD WinOff, WinSeg, Step;

/* calls the window function: BX 0 (window A), DX the window position in granularity units. The flags
   are kept around it: some BIOSes' window functions (SeaBIOS's, for one) come back with interrupts off. */
void WinCall(WORD Off, WORD Seg, WORD Pos);
#pragma aux WinCall = ".386" "pushad" "pushf" "pop di" "push dx" "push ax" "mov dx, bx" "mov si, sp" "xor bx, bx" "call dword ptr ss:[si]" "add sp, 4" "push di" "popf" "popad" \
    parm [ax] [dx] [bx] modify [ax bx cx dx si di];

int Drv0(DISPINFO FAR *i)
{
    if (!i->WinFuncSeg) return 0;
    WinOff = i->WinFuncOff; WinSeg = i->WinFuncSeg;
    Step = i->Gran ? 64 / i->Gran : 1;
    Str(i->Name, "VESA Super VGA");
    return 1;
}
int Drv1(WORD Bank) { WinCall(WinOff, WinSeg, Bank * Step); return 1; }
DRV_UNUSED(2) DRV_UNUSED(3) DRV_UNUSED(4) DRV_UNUSED(5) DRV_UNUSED(6) DRV_UNUSED(7)
void DrvIrq(void) { }
