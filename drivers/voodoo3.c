/*
 * VOODOO3.DRV - 3Dfx Voodoo3 2000 and 3000 (and the Voodoo Banshee, the same 2D core): the bank goes
 * into vgaInit1 (I/O base + 2Ch), whose bits 9-0 are the VESA write aperture and 19-10 the read
 * aperture, in 32 KB steps. (The Voodoo2 has no 2D part, so it needs no driver here: the desktop runs
 * on the card beside it.)
 */
#include "drvc.h"

static WORD Io;

int Drv0(DISPINFO FAR *i)
{
    if (i->PciVendor != 0x121A || !i->PciIo) return 0;
    switch (i->PciDevice) {
    case 0x0003: Str(i->Name, "3Dfx Voodoo Banshee"); break;
    case 0x0005: Str(i->Name, "3Dfx Voodoo3 (2000/3000)"); break;
    case 0x0009: Str(i->Name, "3Dfx Voodoo4/5"); break;
    default: return 0;
    }
    Io = i->PciIo;
    return 1;
}

int Drv1(WORD Bank)
{
    DWORD a = (DWORD)Bank * 2;          /* 64 KB = two 32 KB steps */
    DWORD v = InD(Io + 0x2C);
    OutD(Io + 0x2C, (v & 0xFFF00000UL) | a | (a << 10));
    return 1;
}
int Drv2(void) { Drv1(0); return 1; }
DRV_UNUSED(3) DRV_UNUSED(4) DRV_UNUSED(5) DRV_UNUSED(6) DRV_UNUSED(7)
void DrvIrq(void) { }
