/* reader.h - the reading window of Apex Shelves and Apex Encyclopedia (reader.c) */
#ifndef READER_H
#define READER_H
enum { RD_BACK = 500, RD_HOME, RD_RANDOM, RD_CLOSE, RD_HELP, RD_ABOUT, RD_OWN = 520 };
typedef struct {
    const char *Name; int Icon;
    const char *File;               /* the book, beside the program */
    BOOL Shelf;                     /* the books as spines on a shelf (Shelves); otherwise a subject list (Encyclopedia) */
    const char *AllName;            /* the list's "everything" ("All Subjects") */
    void (*Home)(RECT r);           /* the front page (drawn in r), or NULL */
    void (*HomeClick)(int x, int y);
    const char *MenuTitle; MENUITEM *Menu;      /* a menu of the program's own */
    int NButtons; const char *Button[4]; int ButtonId[4];
    void (*Command)(WIN *w, int Id);
} READER;
extern REFDB Db;
extern WIN *RdWin;
BOOL OpenReader(READER *r);
void RdGo(int i, BOOL Remember);    /* show an entry (-1 the front page) */
void RdGoTitle(const char *Title);
#endif
