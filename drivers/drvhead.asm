; drvhead.asm - the start of every Apex97 driver (.DRV): the header Apex97 reads, and the far entry
; points, each of which sets DS to the driver's segment and calls the C function DrvN.
; Built like a .COM file: code and data in one segment, from offset 100h.
;
; Apex97 is free software under the GNU GPL, version 2 or later.
        .386
DGROUP  group _TEXT, CONST, CONST2, _DATA, _BSS

_TEXT   segment word public use16 'CODE'
        assume cs:DGROUP, ds:DGROUP
        extrn Drv0_:near, Drv1_:near, Drv2_:near, Drv3_:near, Drv4_:near, Drv5_:near, Drv6_:near, Drv7_:near
        extrn DrvIrq_:near
        org 100h
        public _start, __DOSseg__, _cstart_
__DOSseg__:
_cstart_:
_start:
        db 'A97DRV1', 0
        dw E0, E1, E2, E3, E4, E5, E6, E7
        dw IrqStub

THUNK   macro n
E&n:    push ds
        push es
        push si
        push di
        push ax
        mov ax, cs
        mov ds, ax
        pop ax
        cld
        call Drv&n&_
        pop di
        pop si
        pop es
        pop ds
        retf
        endm

        THUNK 0
        THUNK 1
        THUNK 2
        THUNK 3
        THUNK 4
        THUNK 5
        THUNK 6
        THUNK 7

; the interrupt handler (sound drivers): every register kept, DS the driver's
IrqStub:
        pushad
        push ds
        push es
        mov ax, cs
        mov ds, ax
        cld
        call DrvIrq_
        pop es
        pop ds
        popad
        iret
_TEXT   ends

CONST   segment word public use16 'DATA'
CONST   ends
CONST2  segment word public use16 'DATA'
CONST2  ends
_DATA   segment word public use16 'DATA'
_DATA   ends
_BSS    segment word public use16 'BSS'
_BSS    ends
        end _start
