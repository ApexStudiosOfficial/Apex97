/*
 * apps.h - Apex97's programs: what the shell can open.
 */
#ifndef APPS_H
#define APPS_H
#include "wm.h"

void OpenNotepad(const char *Path);
void OpenPaint(const char *Path);
void OpenCalc(void);
void OpenMines(void);
void OpenMediaPlayer(const char *Path);     /* a .WAV, or NULL */
BOOL LogOn(BOOL AtStart);
void LogOnAs(const char *Name);
BOOL IsApexApp(const char *Path);                  /* the Welcome to Apex97 log-on box; FALSE: Cancel */
void OpenExplorer(const char *Path);        /* "" or NULL: My Computer */
void OpenBin(void);
void OpenFind(void);
void OpenControlPanel(void);
void OpenApplet(int Which);                 /* CPL_DISPLAY, ... */
enum { CPL_DISPLAY, CPL_MOUSE, CPL_DATETIME, CPL_SYSTEM, CPL_SOUNDS, CPL_THEMES, CPL_COUNT };
void OpenHelp(void);
void OpenAbout(WIN *Owner, const char *Program, int Icon);
unsigned long FreeMemory(void);             /* bytes free for programs (DOS and the far heap) */
void OpenFile(const char *Path);            /* by its kind: a folder, a program, text, a picture */
void RunDos(const char *Command);
void RunProgram(const char *Path);         /* a DOS program, or a Windows one through HX */
void OpenOffice(const char *Path);          /* an Apex Office 97 document (or NULL: which program is in Tag) */
BOOL OfficeInstalled(void);
void OfficeRun(const char *Exe, const char *Arg);    /* shell.c: hands the screen to Apex Office 97, then back */
extern char FAR *Clipboard;
extern unsigned ClipLen;           /* leaves the desktop for a DOS program, then comes back */
void ShutDownDialog(void);
void RecentAdd(const char *Path);

/* the Garbage Bin (C:\APEX97\GARBAGE) */
BOOL BinDelete(const char *Path);           /* moves a file there */
BOOL BinHasItems(void);
extern char MyDocs[];
const char *FileKind(const char *Name, int *Icon);

/* the desktop's looks (themes.c): wallpaper, icon and pointer sets, screen savers, Desktop Themes */
#define SAVER_COUNT 9
extern const char *SaverNames[SAVER_COUNT];
void ThemesStart(void);                     /* the wallpaper, pointers, icons and screen saver the settings say */
BOOL ThemesInstalled(void);                 /* Apex Plus! 97's themes are in HomeDir\THEMES */
void OpenThemes(void);                      /* Desktop Themes */
void OpenSaverDialog(WIN *Owner);
void SaverRun(int Which);
void WallReload(void);
void WallFree(void);
BOOL WallShown(void);
void WallPaint(RECT Scr);                   /* the wallpaper, as if Scr were the screen, where Clip allows */
int WallList(const char **Items, char (*Files)[13], char (*Names)[32], int Max);
void IconsReload(void);
void CursorsReload(void);
#endif
