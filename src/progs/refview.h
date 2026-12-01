/* refview.h - Apex Shelves' and Apex Encyclopedia's books (refview.c) */
#ifndef REFVIEW_H
#define REFVIEW_H
#define REF_MAX 900
#define REF_GROUPS 16
typedef struct { char Title[36]; BYTE Group; char Pic[9]; long Off; WORD Len; char See[64]; } REFENT;
typedef struct { int N; REFENT FAR *E; char Groups[REF_GROUPS][28]; int NGroups; char Path[100]; } REFDB;
BOOL RefOpen(REFDB *db, const char *File);     /* the book beside the program */
void RefClose(REFDB *db);
int RefFind(REFDB *db, const char *Title);      /* an entry by its title, or -1 */
char FAR *RefText(REFDB *db, int i);            /* its text (_ffree it) */
BOOL RefTextHas(REFDB *db, int i, const char *Word);

typedef struct {
    REFDB *Db;
    int Cur, Scroll, Height;
    char FAR *Text;
    PIC Pic;
    RECT Links[6]; char LinkT[6][40]; int NLinks;
    RECT View;
} REFVIEW;
void RefViewShow(REFVIEW *v, int i);           /* an entry in it (-1 none) */
void RefViewFree(REFVIEW *v);
void RefViewPaint(REFVIEW *v, RECT r);         /* drawn in r (on the screen), with its scroll bar */
BOOL RefViewClick(REFVIEW *v, RECT r, int sx, int sy, char *Out);  /* TRUE: a link was clicked, its title in Out */
BOOL RefViewKey(REFVIEW *v, int k, int Page);   /* the keys that scroll it */
#endif
