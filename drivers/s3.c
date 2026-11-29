/*
 * S3.DRV - S3 Trio32 (86C732), Trio64 (86C764, and the Trio64V+) and ViRGE/DX: the bank is put
 * straight into the chip's CPU base address registers (CR35 bits 0-3, CR51 bits 2-3), in 64 KB units.
 */
#include "drvc.h"

static BYTE Cr(BYTE i) { outp(0x3D4, i); return (BYTE)inp(0x3D5); }
static void CrSet(BYTE i, BYTE v) { outp(0x3D4, i); outp(0x3D5, v); }

int Drv0(DISPINFO FAR *i)
{
    WORD id;
    BYTE rev;
    CrSet(0x38, 0x48);              /* unlock the S3 registers */
    CrSet(0x39, 0xA5);
    id = ((WORD)Cr(0x2D) << 8) | Cr(0x2E);
    rev = Cr(0x2F);
    if (i->PciVendor == 0x5333) id = i->PciDevice;     /* the PCI ID, when there is one, says it best */
    switch (id) {
    case 0x8810: Str(i->Name, "S3 Trio32"); break;
    case 0x8811: Str(i->Name, rev >= 0x40 ? "S3 Trio64V+" : "S3 Trio64"); break;
    case 0x8812: case 0x8814: Str(i->Name, "S3 Trio64UV+"); break;
    case 0x8A01: Str(i->Name, "S3 ViRGE/DX"); break;
    case 0x5631: Str(i->Name, "S3 ViRGE"); break;
    default: CrSet(0x39, 0x5A); CrSet(0x38, 0x00); return 0;
    }
    CrSet(0x31, (BYTE)(Cr(0x31) | 0x01));              /* banks on (the mode set has usually done it) */
    return 1;
}

int Drv1(WORD Bank)
{
    CrSet(0x35, (BYTE)((Cr(0x35) & 0xF0) | (Bank & 0x0F)));
    CrSet(0x51, (BYTE)((Cr(0x51) & 0xF3) | ((Bank >> 2) & 0x0C)));
    return 1;
}
int Drv2(void) { Drv1(0); return 1; }
DRV_UNUSED(3) DRV_UNUSED(4) DRV_UNUSED(5) DRV_UNUSED(6) DRV_UNUSED(7)
void DrvIrq(void) { }
