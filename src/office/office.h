/*
 * office.h - Apex Office 97: Apex Write, Apex Books, Apex Show, Apex Mail and Apex Base, one program
 * (OFFICE97.EXE) built on Apex97's own windows, drawing and sound.
 *
 * Apex97 hands the computer over to it (there isn't the memory for both at once) and it hands it back
 * when the last of its windows closes; meanwhile it shows the desktop and a taskbar of its own, so it
 * all looks like Apex97 still. Apex Office 97 is free software under the GNU GPL, version 2 or later.
 */
#ifndef OFFICE_H
#define OFFICE_H
#include "a97.h"
#include "wm.h"
#include "office/tbglyph.h"
#include <ctype.h>

#define OFFICE_VERSION "4.0"
extern char OfficeDir[80];
extern char MyDocs[];                   /* C:\MYDOCS */              /* where OFFICE97.EXE is (C:\APEXOFF) */
extern char UserName[24];
extern PIC TbPic[TB_COUNT];             /* the toolbar buttons */
extern char FAR *Clipboard;             /* plain text, shared by the programs */
extern unsigned ClipLen;
void OfficeAbout(WIN *Owner, const char *Program, int Icon);
void OfficeHelp(WIN *Owner, const char *Program);
void OfficeTaskbar(void);               /* the taskbar's buttons changed */
const char *OfficeProductId(void);

/* the programs */
void OpenWrite(const char *Path);
void OpenBooks(const char *Path);
void OpenShow(const char *Path);
void OpenMail(void);
void OpenBase(const char *Path);
void OpenByName(const char *Path);      /* by the file's kind */

/* ------------------------------------------------------------------ Apex Office 97 Extensions (their own disk:
   Setup puts in an OFFICE97.EXE with them inside; without them, noext.c answers for them) */
extern BOOL ExtPresent;                 /* the Extensions are in this OFFICE97.EXE */
void OpenCalendar(void);                /* Apex Calendar */
void OpenXCalc(void);                   /* Apex Calc (with Apex Books) */
void OpenTimer(void);                   /* Apex Timer */
void OpenManager(void);                 /* Office Manager */
void CalTick(void);                     /* once a minute: any reminder that's due */
void CalRemindDoc(WIN *Owner, const char *Path);    /* "Remind Me to Finish...": a reminder for a document */
/* what the Extensions need from the programs (obooks.c, owrite.c, oshow.c, obase.c) */
WIN *BooksTop(void);                    /* the Apex Books window in front, or NULL */
int BooksSelection(WIN *w, double *Vals, int Max, char *Range, int *Count);   /* the numbers selected (how many); Range "B2:B6" */
BOOL BooksPlace(WIN *w, const char *Src);           /* into the cell below (or right of) the selection */
BOOL WritePeek(const char *Path, char FAR *Out, unsigned Max);         /* a document's start, as text */
BOOL BooksPeek(const char *Path, char (*Cells)[6][14], int Rows);        /* a worksheet's top left, as shown */
BOOL ShowPeek(const char *Path, char *Title, char *Body, int *Design, int *Slides);
BOOL BasePeek(const char *Path, char *Out, int Max);                   /* its tables and how many records */

/* ------------------------------------------------------------------ the document fonts (OFONTS.RES) */
enum { FACE_SANS, FACE_SERIF, FACE_MONO, NFACES };
#define ST_BOLD   1
#define ST_ITALIC 2
#define ST_UNDER  4
#define NPT 7
extern const char *FaceNames[NFACES];
extern const int PtSizes[NPT];
extern const char *PtNames[NPT];
void FAR *OAlloc(unsigned Size);        /* _fmalloc, the font cache emptied first if it must be */
void OFontFlush(void);
FONT *OFont(int Face, int PtIndex, int Style);          /* never NULL (FontUi if it can't load) */
FONT *OFontPx(int Face, int Px, int Style, int *Scale); /* the nearest to Px pixels high; Scale 2 when doubled */
int OTextWidth(int Face, int PtIndex, int Style, const char FAR *s, int n);
void ODrawText(int Face, int PtIndex, int Style, int x, int y, const char FAR *s, int n, BYTE c);   /* y: the top */
void DrawTextBig(FONT *f, int Scale, int x, int y, const char FAR *s, int n, BYTE c);

/* ------------------------------------------------------------------ the program frame: toolbars, status bar */
typedef struct { int Glyph, Id; } TBITEM;
#define TBSEP   (-1)                    /* a separator */
#define TBEND   (-2)                    /* the end of a toolbar */
#define TBSLOT(w) (-1000 - (w))         /* room for a control (a combo box) the program adds, w wide */
#define TBH 26                          /* a toolbar's height */
#define STATUSH 20

typedef struct OFRAME {
    const TBITEM *Bar[3];
    int NBars;
    int ExtraH;                         /* a band under the toolbars the program draws (a ruler, the formula bar) */
    BOOL Status;
    char StatusText[100];
    int HotBar, HotItem, DownBar, DownItem;
    BOOL (*IsOn)(WIN *w, int Id);       /* a button held in (bold, the alignment) */
    BOOL (*IsGrey)(WIN *w, int Id);
    void (*DocPaint)(WIN *w, RECT r);   /* r: the document's area, on the screen */
    void (*DocMouse)(WIN *w, int Ev, int x, int y);     /* x, y from the document area's top left */
    void (*ExtraPaint)(WIN *w, RECT r);
    void (*ExtraMouse)(WIN *w, int Ev, int x, int y);
    void (*StatusPaint)(WIN *w, RECT r);
    void (*AppTimer)(WIN *w);
} OFRAME;
#define OF(w) ((OFRAME FAR *)(w)->Data)

void OfInit(WIN *w, OFRAME FAR *f);    /* w->Data = f, and the frame's Paint, Mouse and Timer */
RECT OfDoc(WIN *w);                     /* the document's area, on the screen */
RECT OfExtra(WIN *w);
int OfTop(WIN *w);                      /* the client y where the extra band starts */
void OfSlot(WIN *w, int Bar, int Nth, int *x, int *y);     /* where the Nth slot of a toolbar is (client) */
void OfSetStatus(WIN *w, const char *Text);
void OfInvalidateDoc(WIN *w);
void OfInvalidateBars(WIN *w);
void OfDrawGlyph(int Glyph, int x, int y, BOOL Grey);
CTRL *OfCombo(WIN *w, int Bar, int Nth, int Id, int Width, const char **Items, int Count);

/* ------------------------------------------------------------------ a plain-text editing box (Mail, Show) */
typedef struct {
    char FAR *Buf;
    unsigned Len, Cap, Caret, Anchor;
    int Face, Pt, Style, Scale;         /* the font (Scale 1 or 2) */
    BYTE Colour, Back;
    int Top;                            /* the first line shown */
    BOOL Centre, Bullets, ReadOnly;
    int DirtyY;                         /* after TbxKey: how far down r the change starts (repaint from there) */
} TEXTBOX;
BOOL TbxInit(TEXTBOX *t, unsigned Cap, const char FAR *Text);
void TbxFree(TEXTBOX *t);
void TbxSet(TEXTBOX *t, const char FAR *Text);
void TbxPaint(TEXTBOX *t, RECT r, BOOL Focus);          /* r on the screen */
BOOL TbxKey(TEXTBOX *t, RECT r, int Key);               /* TRUE if it used the key (and changed: redraw) */
void TbxMouse(TEXTBOX *t, RECT r, int Ev, int x, int y);    /* x, y on the screen */
int TbxHeight(TEXTBOX *t, int Width);
extern BOOL TbxCaretOn;

/* ------------------------------------------------------------------ little helpers */
void FmtDate(char *Out, BOOL Long);     /* today: "11/29/97" or "Saturday, November 29, 1997" */
void FmtTime(char *Out);
BOOL OfficePrint(WIN *Owner, const char *Title, const char FAR *Text, unsigned Len);   /* plain text to the printer (LPT1) */
int PickColour(WIN *Owner, int x, int y);                /* one of the 16; -1 none */
extern const char *ColourNames[16];
BOOL AskSaveChanges(WIN *Owner, const char *Program, const char *Name);   /* FALSE: Cancel */
const char *BaseName(const char *Path);
int ODialogRun(WIN *w);                 /* RunModal, but with Enter and Esc */
#endif
