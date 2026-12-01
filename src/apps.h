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
enum { CPL_DISPLAY, CPL_MOUSE, CPL_DATETIME, CPL_SYSTEM, CPL_SOUNDS, CPL_THEMES, CPL_COLORS, CPL_ADDREMOVE, CPL_MULTIMEDIA, CPL_TASKBAR, CPL_COUNT };
void OpenDisplay(void);
void OpenDisplayAt(int Page);               /* 1 Background, 2 Screen Saver, 3 Colors, 4 Settings, 5 Plus! */
void OpenColors(void);
/* the taskbar and the Start menu (taskbar.c, shell.c) */
#define MAXUSER 12
extern char UserName_[MAXUSER][32], UserPath[MAXUSER][80];
extern int UserIcon[MAXUSER];        /* (a program's own icon, from its Setup; -1 the kind of file's) */
extern int NUser;
void StartUserLoad(void);
void StartUserSave(void);
void RecentClear(void);
void OpenTaskbarProps(void);
void OpenTaskList(void);
void WinArrange(int How);                   /* 0 cascade, 1 tile, 2 minimize all */
void TaskListKey(void);                     /* Ctrl+Alt+Del: the Task List; with it up, a restart */
void OpenSysMon(void);
void OpenAddRemove(void);
void OpenMultimedia(void);
void OpenSystem(void);
void OpenVolume(void);                      /* the tray's volume slider */
DWORD XmsFreeKB(void);
void OpenHelp(void);
void OpenAbout(WIN *Owner, const char *Program, int Icon);
unsigned long FreeMemory(void);             /* bytes free for programs (DOS and the far heap) */
void OpenFile(const char *Path);            /* by its kind: a folder, a program, text, a picture */
void RunDos(const char *Command);
BOOL HxPath(char *Out);                     /* HX's loader, if Windows program support is installed */
void RunProgram(const char *Path);         /* a DOS program, or a Windows one through HX */
void OpenOffice(const char *Path);          /* an Apex Office 97 document (or NULL: which program is in Tag) */
BOOL OfficeInstalled(void);
BOOL OfficeExtensions(char *Dir);            /* Apex Office 97 Extensions installed (Dir: the Office folder, or NULL) */
void RemindCheck(void);                     /* (remind.c, once a minute) Apex Calendar's reminders that are due */
void OfficeRun(const char *Exe, const char *Arg);    /* shell.c: hands the screen to Apex Office 97, then back */
extern char FAR *Clipboard;
extern unsigned ClipLen;           /* leaves the desktop for a DOS program, then comes back */
void ShutDownDialog(void);
void RecentAdd(const char *Path);

/* the Garbage Bin (C:\APEX97\GARBAGE) */
BOOL BinDelete(const char *Path);           /* moves a file there */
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
int WallList(const char **Items, char (*Files)[13], char (*Names)[32], int Max);
void CursorsReload(void);
#endif
