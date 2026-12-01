/*
 * wm.h - Apex97's windows: frames, menus, controls, dialogs and the event loop.
 */
#ifndef WM_H
#define WM_H
#include "a97.h"

#define FRAME   4               /* the sizing border, Windows 95 style */
#define CAPTION 18
#define MENUH   19
#define TASKH   28              /* the taskbar */
#define MAXWIN  32
#define MAXCTRL 72

typedef struct WIN WIN;

/* ------------------------------------------------------------------ menus */
typedef struct MENU MENU;
typedef struct {
    const char *Text;           /* NULL ends the list; "-" a separator; "&File" underlines the F */
    int Id;
    int Icon;                   /* -1: none */
    MENU *Sub;                  /* a submenu */
    int Flags;                  /* MF_GREY, MF_CHECK, MF_RADIO */
} MENUITEM;
struct MENU { const char *Title; MENUITEM *Items; };
#define MF_GREY  1
#define MF_CHECK 2
#define MF_RADIO 4
#define MF_BIG   8              /* the Start menu's big items */

/* ------------------------------------------------------------------ controls */
enum { CT_BUTTON, CT_LABEL, CT_EDIT, CT_CHECK, CT_RADIO, CT_LIST, CT_GROUP, CT_ICON, CT_COMBO, CT_SLIDER, CT_BOX, CT_SWATCH, CT_TABS, CT_CUSTOM };   /* TABS: Items the tabs' names, Value the one showing; CUSTOM: drawn by the window's CtrlDraw */
/* SWATCH: a colour (Value) to pick; Flags CF_DEFAULT when chosen */
typedef struct {
    int Type, Id;
    RECT R;                     /* in the client area */
    char Text[64];
    char *Long;                 /* a LABEL's text when it's longer than Text holds */
    int Value;                  /* checked; the list's selection; the slider's position */
    int Flags;                  /* CF_DEFAULT, CF_GREY, CF_HIDDEN, CF_PASSWORD, CF_BOLD, CF_CENTER */
    char *Buf; int BufLen;      /* EDIT: the text (and how much it holds); */
    int Caret, Scroll, SelFrom; /* EDIT: the caret, the first shown character, the selection's other end */
    const char **Items; int Count, Top;     /* LIST, COMBO */
    const int *Icons;           /* LIST: an icon each (or NULL) */
    int Min, Max;               /* SLIDER */
    int Page;                   /* on a tabbed dialog: the tab it's on (1..; 0 all of them) */
} CTRL;
#define CF_DEFAULT  1
#define CF_GREY     2
#define CF_HIDDEN   4
#define CF_PASSWORD 8
#define CF_BOLD     16
#define CF_CENTER   32
#define CF_RIGHT    64
#define CF_SUNKEN   128         /* a LABEL in a sunken box (Calculator's display, status bars) */
#define CF_OPEN     256         /* COMBO: its list is open */
#define CF_FIT      512         /* LABEL: one line, "..." if too long */

/* ------------------------------------------------------------------ windows */
#define WS_CAPTION   0x0001
#define WS_SIZE      0x0002
#define WS_MINBOX    0x0004
#define WS_MAXBOX    0x0008
#define WS_CLOSEBOX  0x0010
#define WS_POPUP     0x0020     /* no frame: menus, the Start menu */
#define WS_TOPMOST   0x0040     /* the taskbar */
#define WS_DESKTOP   0x0080
#define WS_NOTASK    0x0100     /* no taskbar button */
#define WS_DIALOG    0x0200     /* a dialog: a thin frame, no minimize or maximize */
#define WS_TOOL      0x0400     /* a small caption (Paint's tools) */
#define WS_NORMAL    (WS_CAPTION | WS_SIZE | WS_MINBOX | WS_MAXBOX | WS_CLOSEBOX)

enum { M_DOWN, M_UP, M_MOVE, M_DBL, M_RDOWN, M_RUP, M_DRAG };    /* the mouse, in client coordinates */

struct WIN {
    RECT R;                     /* the whole window, on the screen */
    RECT Client;                /* its inside, on the screen (worked out by WinLayout) */
    char Title[64];
    int Icon, Flags;
    BOOL Minimized, Maximized, Visible;
    RECT Restore;
    MENU *Menu;                 /* the menu bar: MENU entries up to one with Title NULL */
    CTRL *Ctrl;                 /* MAXCTRL of them, from the first one added (most windows have none) */
    int NCtrl, Focus;
    int MinW, MinH;
    void (*Paint)(WIN *w);                      /* draws the client area (Clip is already set) */
    void (*Mouse)(WIN *w, int Ev, int x, int y);
    BOOL (*Key)(WIN *w, int Key);               /* TRUE if it used the key */
    void (*Command)(WIN *w, int Id);            /* menus and controls */
    void (*Timer)(WIN *w);                      /* every tick (18 a second) if set */
    BOOL (*Close)(WIN *w);                      /* FALSE: stay open */
    void (*Destroy)(WIN *w);
    void (*Resized)(WIN *w);
    void (*CtrlDraw)(WIN *w, CTRL *c, RECT r);  /* draws its CT_CUSTOM controls (r: on the screen); clicks on them go to Mouse */
    void FAR *Data;
    WIN *Owner;                 /* a dialog's window; a popup menu's window */
    int Result;                 /* a dialog's answer */
    int Tag;                    /* the program's own use */
    /* popup menus */
    MENUITEM *Items;
    int Hot, ItemH;
    WIN *SubPopup;
};

extern WIN *Wins[MAXWIN];
extern int NWins;
extern WIN *Active, *DesktopWin, *TaskbarWin;
extern BOOL Quit;
extern RECT WorkArea;           /* the screen without the taskbar */

WIN *WinCreate(const char *Title, int Icon, int x, int y, int w, int h, int Flags);
void WinLayout(WIN *w);
void WinShow(WIN *w);
void WinRelayer(WIN *w);
BOOL WinExists(WIN *w);         /* still open */        /* after a change of WS_TOPMOST / WS_DESKTOP */
void WinClose(WIN *w);          /* asks Close() first */
void WinDestroy(WIN *w);
void WinActivate(WIN *w);
void WinMove(WIN *w, int x, int y, int ww, int hh);
void WinMinimize(WIN *w);
void WinMaximize(WIN *w, BOOL On);
void WinRestore(WIN *w);
void WinSetTitle(WIN *w, const char *Title);
void WinCenter(WIN *w);
void Invalidate(RECT r);
void InvalidateWin(WIN *w);
void InvalidateClient(WIN *w, int x, int y, int ww, int hh);    /* client coordinates */
void Flush(void);
void RunLoop(BOOL *Done);
void RunStep(void);             /* one time round the loop */       /* the event loop, until *Done */
int RunModal(WIN *w);
extern DWORD InputTick;
extern DWORD StepCount, PaintCount;     /* times round the event loop; repaints */         /* when the mouse or keyboard was last used (Ticks) */
extern void (*IdleHook)(void);  /* called each tick */           /* until w closes; its Result */
void SetDefaultCursor(int Shape);
extern void (*ShellHook)(int Key);      /* the shell's keys (the Start menu) */
extern void (*TaskbarChanged)(void);
extern BOOL Dimmed;             /* the screen darkened (every other pixel black) behind... */
extern WIN *DimUnder;           /* ...this window and what opens over it (NULL: behind dialogs) */
void DimRect(RECT r);           /* darken r, straight onto the screen or the strip */

/* controls */
CTRL *AddCtrl(WIN *w, int Type, int Id, int x, int y, int ww, int hh, const char *Text);
CTRL *FindCtrl(WIN *w, int Id);
void CtrlSetText(WIN *w, int Id, const char *Text);
void CtrlInvalidate(WIN *w, CTRL *c);
void EditSet(CTRL *c, const char *Text);
void DrawCtrl(WIN *w, CTRL *c);
void DrawButton(RECT r, const char *Text, BOOL Pressed, BOOL Default, BOOL Focus, BOOL Grey);
void DrawCheck(int x, int y, BOOL On, BOOL Radio, BOOL Grey);
void DrawScrollbar(RECT r, BOOL Vertical, long Pos, long Range, long Page);
int ScrollbarHit(RECT r, BOOL Vertical, int x, int y, long Pos, long Range, long Page);   /* -1 up, 1 down, -2 page up, 2 page down, 3 thumb */
void DrawSunken(RECT r, BYTE Fill);
void TabsShow(WIN *w, int Page);    /* a tabbed dialog: the controls of tab Page (1..) shown, the others hidden */
extern int CtrlPage;                   /* (AddCtrl gives each new control this Page) */

/* menus */
WIN *PopupMenu(WIN *Owner, MENUITEM *Items, int x, int y, int Banner);   /* Banner: the Start menu's side banner width */
void CloseMenus(void);
extern WIN *OpenMenu;

/* dialogs */
enum { MB_OK = 1, MB_OKCANCEL = 2, MB_YESNO = 3, MB_YESNOCANCEL = 4 };
enum { ID_OK = 1, ID_CANCEL = 2, ID_YES = 6, ID_NO = 7 };
int MessageBox(WIN *Owner, const char *Title, const char *Text, int Icon, int Buttons);
BOOL InputBox(WIN *Owner, const char *Title, const char *Prompt, char *Buf, int Len);
BOOL FileDialog(WIN *Owner, BOOL Save, const char *Title, const char *Filter, char *Path);

/* the desktop and taskbar as they look (desk.c): Apex97's, and the same in the programs it hands over to */
enum { DI_COMPUTER, DI_DOCS, DI_BIN, DI_DOS, DI_EXPLORER };
typedef struct { const char *Name; int Icon; int Kind; } DESKICON;
#define DESK_COUNT 5
extern const DESKICON DeskIcons[DESK_COUNT];
extern BOOL DeskShowIcons;      /* (not before log-on) */
extern int DeskSel;             /* the highlighted icon, or -1 */
RECT DeskIconRect(int i);
int DeskIconAt(int x, int y);
void DeskDraw(void);            /* where Clip says */
BOOL BinHasItems(void);
void WallReload(void);
void WallFree(void);
BOOL WallShown(void);
void WallPaint(RECT Scr);       /* the wallpaper, as if Scr were the screen, where Clip allows */
void WallPaintPic(PACKPIC *p, int Mode, RECT Scr, BYTE Back);
void IconsReload(void);         /* the desktop theme's icons, over those loaded */
void IconsRefresh(void);        /* all the icons again (16 or 256 colours, large or not) */
BOOL DeskWants48(int Id);       /* (ResWant48 for the desktop's large icons) */
BOOL AicRead(const char *Name, PIC *Want);
extern PIC DeskSprite[2];       /* the theme's flying object (screen saver) */
extern BOOL DeskSpriteWanted;
extern char TaskClock[12];
BOOL TaskClockTick(void);       /* TRUE: the clock's text changed */
int TaskWindows(WIN **Out);
void TaskbarDraw(WIN *w, BOOL StartDown);
BOOL TaskbarClick(WIN *w, int x);
void DeskLoadLooks(void);       /* the desktop theme's pointers, wallpaper and icons */
void DeskTakeOver(void);        /* a Setup: the desktop and taskbar windows, the screen kept as Apex97 left it */
WIN *SetupBackdrop(const char *Picture, const char *Title, const char *Line);   /* a Setup's picture over the desktop (under its windows) */
void TaskbarPlace(void);        /* the taskbar on top or not, tucked away or not, as Set says */
void TaskbarAutoHide(void);     /* (each tick) */
void DeskHandOver(void);        /* about to hand over: the screen tidied, the pointer off, the mode passed on */
#endif
