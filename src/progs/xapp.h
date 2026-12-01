/*
 * xapp.h - the programs that come on floppy disks of their own (Apex Shelves, Apex Encyclopedia, Apex Cash,
 * Apex Arcade, Apex Entertainment Pack): each its own .EXE, which Apex97 hands the screen to as it does
 * Apex Office 97, on Apex97's windows and drawing. xshell.c is their start and end - Apex97's desktop
 * kept as it was, a taskbar whose Start menu is the program's, and Apex97 again when it closes; each
 * program fills in an XAPP.
 */
#ifndef XAPP_H
#define XAPP_H
#include "a97.h"
#include "wm.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *Name;           /* "Apex Cash" */
    int Icon;                   /* its ICO_ */
    const char *Res;            /* its own pictures beside it (a .RES), or NULL */
    MENUITEM *Start;            /* its entries on the Start menu (Ids from 4000), or NULL */
    void (*Command)(int Id);    /* one of them chosen */
    void (*Open)(const char *Arg);  /* the first window (Arg: what Apex97 passed, or "") */
    const char *Help;           /* what Help says */
} XAPP;
extern XAPP App;                /* (each program's) */

extern char AppDir[80];         /* where the program is */
extern char MyDocs[];
void AppAbout(WIN *Owner);      /* About <program> */
void AppHelp(WIN *Owner);
BOOL AppLeave(void);            /* close everything and go back to Apex97 (FALSE: something wouldn't close) */
BOOL AppLoadPic(const char *File, PIC *p);  /* an uncompressed picture file of its own (W, H, then the pixels) */
void AppFreePic(PIC *p);
void AppDataPath(char *Out, const char *Name);  /* a file of the user's own: AppDir\<user>.<Name's extension>, or Name */
int Rand(int n);                /* 0..n-1 */
void RandSeed(void);

/* a picture made in memory (the games draw into one, then put it on the screen in a piece) */
typedef struct { int W, H; BYTE FAR *Px; } CANVAS;
BOOL CanvasMake(CANVAS *c, int W, int H);
void CanvasFree(CANVAS *c);
void CanvasFill(CANVAS *c, int x, int y, int w, int h, BYTE Col);
void CanvasPic(CANVAS *c, const PIC *p, int x, int y);         /* C_CLEAR see-through */
void CanvasLine(CANVAS *c, int x0, int y0, int x1, int y1, BYTE Col);
void CanvasDisc(CANVAS *c, int cx, int cy, int r, BYTE Col);
void CanvasText(CANVAS *c, const FONT *f, int x, int y, const char *s, BYTE Col);
void CanvasShow(CANVAS *c, WIN *w, int x, int y);              /* onto the window's client area (where it shows) */
#endif
