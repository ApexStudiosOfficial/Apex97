/*
 * drvc.h - for the C part of an Apex97 driver: no C library, just the port instructions and a few
 * helpers. Every driver defines Drv0..Drv7 and DrvIrq (DRV_UNUSED fills in the ones it doesn't need).
 */
#ifndef DRVC_H
#define DRVC_H
#include <conio.h>
#include "drv.h"
#pragma intrinsic(inp, outp, inpw, outpw)
#pragma disable_message(202)
typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef unsigned long DWORD;
#define FAR __far
#define MKFP(s, o) ((void FAR *)(((DWORD)(s) << 16) | (WORD)(o)))

/* 32-bit port I/O (the PCI cards' registers) */
DWORD InD(WORD port);
#pragma aux InD = ".386" "in eax, dx" "push eax" "pop ax" "pop dx" parm [dx] value [dx ax];
void OutD(WORD port, DWORD v);
#pragma aux OutD = ".386" "push dx" "push ax" "pop eax" "mov dx, bx" "out dx, eax" parm [bx] [dx ax] modify [ax dx];

static void Copy(void FAR *d, const void FAR *s, WORD n) { BYTE FAR *a = d; const BYTE FAR *b = s; while (n--) *a++ = *b++; }
static void Set(void FAR *d, BYTE v, WORD n) { BYTE FAR *a = d; while (n--) *a++ = v; }
static void Str(char FAR *d, const char *s) { while ((*d++ = *s++) != 0) ; }
static void IoDelay(int n) { while (n--) inp(0x80); }

#define DRV_UNUSED(n) int Drv##n(void) { return 0; }
#endif
