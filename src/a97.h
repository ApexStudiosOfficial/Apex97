/*
 * a97.h - Apex97: a 16-bit desktop in the style of Windows 95, running on APEX-DOS.
 *
 * Real mode, OpenWatcom large model. 640x480 (or 800x600) in 256 colours through VESA BIOS
 * banked video memory; a software mouse cursor over INT 33h; one EXE holding the desktop and
 * its programs, drawing straight to the screen (each window only where nothing covers it).
 *
 * Apex97 is free software under the GNU GPL, version 2 or later.
 */
#ifndef A97_H
#define A97_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dos.h>
#include <i86.h>
#include <conio.h>
#include <malloc.h>

#define APEX97_VERSION "4.0"
#define FAR __far
typedef unsigned char  BYTE;
typedef unsigned short WORD;
typedef unsigned long  DWORD;
typedef int BOOL;
#define TRUE  1
#define FALSE 0
#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#endif

typedef struct { int x, y, w, h; } RECT;
RECT MkRect(int x, int y, int w, int h);
BOOL RectHit(const RECT *r, int x, int y);
BOOL RectAnd(RECT *out, const RECT *a, const RECT *b);     /* FALSE if they don't overlap */
BOOL RectOverlap(const RECT *a, const RECT *b);
RECT RectUnion(const RECT *a, const RECT *b);
RECT RectInflate(RECT r, int d);

/* ------------------------------------------------------------------ colours: the palette indexes */
/* 0-15 the 16 classic colours, 16-231 a 6x6x6 cube, 232-253 greys, 254 the logo's moving bar, 255 see-through */
enum {
    C_BLACK, C_MAROON, C_GREEN, C_OLIVE, C_NAVY, C_PURPLE, C_TEAL, C_SILVER,
    C_GREY, C_RED, C_LIME, C_YELLOW, C_BLUE, C_FUCHSIA, C_AQUA, C_WHITE,
    C_CUBE = 16, C_GREYS = 232, C_ANIM = 254, C_CLEAR = 255
};
#define CUBE(r, g, b) (C_CUBE + (r) * 36 + (g) * 6 + (b))       /* r, g, b: 0..5 */
BYTE NearestColor(BYTE r, BYTE g, BYTE b);
void PaletteRGB(BYTE i, BYTE *r, BYTE *g, BYTE *b);    /* what colour a palette entry is */

/* the colour scheme (Control Panel's Display can change it) */
typedef struct {
    BYTE Desktop, Face, Light, Shadow, Dark, Text, Title, TitleText, InactiveTitle, InactiveText,
         Highlight, HighlightText, Window, WindowText, Menu, MenuText, TitleRight, InactiveRight;
} SCHEME;
extern SCHEME Sc;

/* ------------------------------------------------------------------ the screen */
extern int ScreenW, ScreenH;
extern RECT Clip;               /* every drawing call is cut to this */
BOOL GfxInit(int Width, int Height);  /* in the colours Set.Depth says (2, 16, 256) */
extern char GfxWhy[200];      /* why GfxInit failed */
extern BOOL GfxForceVga;        /* the standard VGA driver (640 x 480, 16 colours) whatever the card */
BOOL GfxIsVga(void);
BOOL GfxFixedColours(void);      /* VGA or high colour: a palette change doesn't change what's drawn */
int GfxHeight(int Width);       /* the usual height for a width: 640: 480, 800: 600, 1024: 768, 1280: 720 */
void GfxText(void);             /* back to 80x25 text */
void GfxHandOver(void);         /* about to start a program in this one's place: it may keep the screen as it is */
extern BOOL GfxKept;            /* GfxInit kept the screen as the program before left it (nothing to redraw) */
void GfxPalette(void);
extern BOOL PalHold;
void SetPaletteEntry(BYTE i, BYTE r, BYTE g, BYTE b);       /* 0..255 each */
void SetClip(RECT r);
/* painting off the screen (the window manager's): OffBegin a piece no bigger than OffRows rows allow,
   draw it as usual, OffEnd puts it on the screen */
WORD OffAlloc(void);
void OffFree(void);
int OffRows(int w);
void OffBegin(RECT r);
void OffEnd(void);
void FillRect(int x, int y, int w, int h, BYTE c);
void HLine(int x, int y, int w, BYTE c);
void VLine(int x, int y, int h, BYTE c);
void PutPixel(int x, int y, BYTE c);
BYTE GetPixel(int x, int y);
void FrameRect(int x, int y, int w, int h, BYTE c);
void XorFrame(int x, int y, int w, int h);                   /* the dragging outline (drawn twice: gone) */
void DotFrame(int x, int y, int w, int h, BYTE c);          /* the focus rectangle */
void Bevel(int x, int y, int w, int h, BOOL Sunken);        /* a 2-pixel 3D edge, Windows 95 style */
void Bevel1(int x, int y, int w, int h, BOOL Sunken);       /* a 1-pixel one */
void BlitRow(int x, int y, int w, const BYTE FAR *Src, BOOL Clear);   /* 8-bit pixels; C_CLEAR skipped if Clear */
void ReadRow(int x, int y, int w, BYTE FAR *Dst);
void Line(int x0, int y0, int x1, int y1, BYTE c);
void Ellipse(int x, int y, int w, int h, BYTE c, BOOL Filled);
void FloodFill(int x, int y, BYTE c, RECT Area);

/* ------------------------------------------------------------------ pictures: icons, bitmaps */
typedef struct { int W, H; BYTE FAR *Bits; } PIC;
void DrawPic(const PIC *p, int x, int y);
void DrawPicDim(const PIC *p, int x, int y, BYTE Tint);      /* selected icons: every other pixel tinted */

/* ------------------------------------------------------------------ text */
extern BOOL Smooth;             /* big fonts' edges smoothed (Apex Plus! 97; Set.FontSmooth) */
typedef struct {
    int Height, Ascent;
    BYTE Width[256];
    WORD Offset[256];       /* into Bits: each glyph's columns, Height bits each (packed rows) */
    BYTE FAR *Bits;
} FONT;
extern FONT FontUi, FontBold, FontFixed, FontBig, FontTitle;     /* FontBig: Setup's serif headings */
int TextWidth(const FONT *f, const char *s);
int TextWidthN(const FONT *f, const char *s, int n);
void DrawText(const FONT *f, int x, int y, const char *s, BYTE c);      /* y: the top of the line */
void DrawTextN(const FONT *f, int x, int y, const char *s, int n, BYTE c);
void DrawTextFit(const FONT *f, int x, int y, const char *s, BYTE c, int MaxW);   /* "..." if too long */
void DrawTextScaled(const FONT *f, int x, int y, const char *s, BYTE c, int Scale);   /* each dot Scale x Scale */
void DrawTextCenter(const FONT *f, RECT r, const char *s, BYTE c);
int DrawTextWrap(const FONT *f, RECT r, const char *s, BYTE c, BOOL Draw);       /* returns the height used */
void DrawUnderline(const FONT *f, int x, int y, const char *s, BYTE c);  /* "&File": the F underlined */

/* ------------------------------------------------------------------ the mouse and keyboard */
extern int MouseX, MouseY, MouseButtons, MousePresses;
BOOL MouseInit(void);
void MouseRead(void);
BOOL MousePresent(void);
void CursorShow(void);
void CursorHide(void);
void CursorSet(int Shape);              /* CUR_ARROW, CUR_WAIT, CUR_SIZEH... */
enum { CUR_ARROW, CUR_WAIT, CUR_IBEAM, CUR_SIZEWE, CUR_SIZENS, CUR_SIZENWSE, CUR_SIZENESW, CUR_CROSS, CUR_COUNT };
BOOL CursorLoad(const char *Path);      /* a set of pointers (.APC); NULL: Apex97's own again */
void CursorTick(void);                  /* the animated ones move on */
BOOL CursorPreview(int Shape, int Frame, int x, int y, int Scale);   /* draw one (Desktop Themes' pointer list) */
int KeyRead(void);                      /* 0 if none; otherwise the BIOS scan code << 8 | ASCII */
int KeyShift(void);                     /* the BIOS shift flags */
DWORD Ticks(void);                      /* 18.2 a second */
#define K_ENTER 0x1C0D
#define K_ESC   0x011B
#define K_TAB   0x0F09
#define K_STAB  0x0F00
#define K_BACK  0x0E08
#define K_UP    0x4800
#define K_DOWN  0x5000
#define K_LEFT  0x4B00
#define K_RIGHT 0x4D00
#define K_HOME  0x4700
#define K_END   0x4F00
#define K_PGUP  0x4900
#define K_PGDN  0x5100
#define K_DEL   0x5300
#define K_INS   0x5200
#define K_F1    0x3B00
#define K_F2    0x3C00
#define K_F4    0x3E00
#define K_F5    0x3F00
#define K_ALTF4 0x6B00
#define K_CTRLESC 0x011B
#define K_CTRLALTDEL 0xFFFE    /* (not from the BIOS: see crash.c) */
#define SHIFT_ANY 0x03
#define SHIFT_CTRL 0x04
#define SHIFT_ALT 0x08

/* ------------------------------------------------------------------ resources (APEX97.RES) */
enum {
    ICO_COMPUTER, ICO_BIN, ICO_BINFULL, ICO_FOLDER, ICO_FOLDEROPEN, ICO_FLOPPY, ICO_HARDDISK, ICO_DOC, ICO_TEXT,
    ICO_APP, ICO_BAT, ICO_IMAGE, ICO_NOTEPAD, ICO_PAINT, ICO_CALC, ICO_MINES, ICO_DOS, ICO_CPANEL, ICO_DISPLAY,
    ICO_MOUSE, ICO_CLOCK, ICO_SYSTEM, ICO_EXPLORER, ICO_HELP, ICO_RUN, ICO_SHUTDOWN, ICO_PROGRAMS, ICO_DOCUMENTS,
    ICO_SETTINGS, ICO_FIND, ICO_INFO, ICO_WARN, ICO_ERROR, ICO_QUESTION, ICO_SOLITAIRE, ICO_SOUND, ICO_KEYBOARD,
    ICO_MPLAYER, ICO_WAV, ICO_KEY, ICO_THEMES, ICO_SAVER,
    /* Apex Office 97 */
    ICO_WRITE, ICO_BOOKS, ICO_SHOW, ICO_MAIL, ICO_BASE, ICO_AWD, ICO_ABK, ICO_ASH, ICO_ABS, ICO_OFFICE, ICO_INBOX,
    ICO_CALENDAR, ICO_CONTACTS, ICO_TASKS, ICO_SENT, ICO_OUTBOX, ICO_TABLE, ICO_QUERY, ICO_FORM, ICO_REPORT,
    ICO_WIZARD, ICO_TEMPLATE,
    ICO_XCAL, ICO_XCALC, ICO_XTIMER, ICO_XMGR,      /* Apex Office 97 Extensions: Calendar, Calc, Timer, Office Manager */
    ICO_SHELVES, ICO_ENCYC, ICO_CASH, ICO_ARCADE, ICO_GAMEPACK,    /* the programs on disks of their own */
    ICO_G_PATIENCE, ICO_G_TILES, ICO_G_REVERSI, ICO_G_PIPES, ICO_G_LIGHTS,      /* Apex Entertainment Pack's games */
    ICO_G_ROCKS, ICO_G_BRICKS, ICO_G_MUNCH, ICO_G_RAIDERS, ICO_G_FROG,          /* Apex Arcade's */
    ICO_COUNT
};
extern PIC Icon32[ICO_COUNT], Icon16[ICO_COUNT], Icon48[ICO_COUNT];   /* (48: Apex Plus! 97's large icons, when they're on) */
extern BOOL ResIconsOnly;
extern BOOL (*ResWant48)(int Id);
extern PIC LogoSmall, StartLogo, WizardArt;   /* the Start button's mark; the start and shut-down screens */
BOOL ResLoad(const char *Path);
extern int ResIcons;
extern BOOL (*ResWant)(int Kind, int Id);
extern PIC *ResPics5;            /* (set before ResLoad: kind 5 pictures, Apex Office's toolbar buttons) */
extern int ResPics5N;
BOOL ShowLogo(const char *Name);     /* LOGO.SYS and the shut-down screens, from HomeDir */
void LogoTick(int Step);
typedef struct { int W, H, Scale, BandRows; BYTE FAR *Band[16]; } BIGPIC;
BOOL BigLoad(const char *Name, BIGPIC *p);
BOOL BigLoadEx(const char *Name, BIGPIC *p, int Shrink);   /* Shrink 2: half the size (a preview) */
void BigDraw(BIGPIC *p, int x, int y);
void BigFree(BIGPIC *p);
typedef struct { int W, H; WORD Len; BYTE FAR *Data; } PACKPIC;     /* kept packed, unpacked as drawn */
BOOL PackLoad(const char *Name, PACKPIC *p);
void PackFree(PACKPIC *p);
BOOL PackRow(PACKPIC *p, int Y, BYTE *Out);    /* row Y (quickest going down) */
void PackForget(void);
BYTE FAR *ResLendRing(void);          /* (the picture loader's 4 KB, for another unpacker between pictures) */

/* ------------------------------------------------------------------ settings (APEX97.INI) */
typedef struct {
    int Width, Height;      /* the screen size: 640 x 480, 800 x 600, 1024 x 768, 1280 x 720, 1280 x 1024 */
    int Depth;              /* colours: 2 (black and white), 16 or 256 */
    int Scheme;             /* 0 Apex Standard, 1 Teal, 2 Slate, 3 Rose, 4 High Contrast, 5 a theme's own */
    BYTE Desktop;           /* the desktop colour */
    int Pattern;            /* 0 none, 1.. a pattern */
    int DoubleClick;        /* ticks */
    int Sounds;
    int ShowClock;
    int ShowTips;           /* the Welcome box at start-up */
    char Display[13];       /* the display driver: AUTO, BIOS, or S3.DRV, VOODOO3.DRV, VBE.DRV */
    char Sound[13];         /* the sound driver: AUTO, SPEAKER, or SBLASTER.DRV, ES1371.DRV, ADLIBG.DRV */
    char EventWav[10][13];
    int Logon;              /* the log-on box at start-up */
    char LastUser[24];  /* a .WAV in HomeDir\MEDIA for each sound event; "" Apex97's own, "-" none */
    /* the desktop's looks (Apex Plus! 97's desktop themes set them all at once) */
    char Wallpaper[13];     /* a .WAL picture in HomeDir\THEMES ("" none) */
    int WallMode;           /* 0 centred, 1 tiled, 2 stretched to fill the screen */
    char Cursors[13];       /* a set of mouse pointers (.APC in THEMES; "" Apex97's own) */
    char Icons[13];         /* a set of desktop icons (.AIC in THEMES; "" Apex97's own) */
    int Saver;              /* the screen saver: 0 none, 1.. SaverNames */
    int SaverWait;          /* minutes before it starts */
    char SaverText[40];     /* what the Marquee says */
    BYTE SaverColour;       /* its main colour */
    BYTE Custom[18];        /* Scheme 5's colours, in the order of SCHEME */
    char Theme[32];         /* the last desktop theme applied */
    BYTE Rgb[18][3];        /* Scheme 6 (Custom): each of SCHEME's colours as red, green, blue (the nearest the screen has) */
    /* Apex Plus! 97's visual settings (Display, Plus! tab) */
    int FullDrag;           /* windows move and size with their contents, not an outline */
    int LargeIcons;         /* the desktop's icons at 48 x 48 */
    int FontSmooth;         /* the big fonts' edges smoothed */
    int HiIcons;            /* icons in all the colours (256), not the standard 16 */
    int DeskIcon[4];        /* My Computer, My Documents, the Bin empty and full: an icon (-1 their own) */
    /* the taskbar (Taskbar Properties) */
    int TaskOnTop;          /* always on top of windows */
    int TaskAutoHide;       /* tucked away until the pointer reaches the bottom */
    int SmallStart;         /* the Start menu with small icons */
    /* Multimedia */
    int Volume, WaveVolume; /* 0..15 (the Sound Blaster 16's mixer) */
    int VolumeIcon;         /* the speaker in the tray opens a volume slider */
} SETTINGS;
extern SETTINGS Set;
extern char HomeDir[80];
extern char UserName[24];   /* who's logged on ("" nobody) */    /* where APEX97.EXE is */
void SettingsLoad(void);
void SettingsSave(void);
void ApplyScheme(void);

/* ------------------------------------------------------------------ drivers (drv.c) and the hardware */
typedef struct {
    char Driver[13];        /* the .DRV that drives it ("" none) */
    char Name[48];
    BYTE Bus, DevFn;        /* on the PCI bus (DevFn 0xFF: not PCI) */
    WORD Vendor, Device, Io, Irq;
} HWINFO;
BOOL PciPresent(void);
WORD PciRead16(BYTE Bus, BYTE DevFn, BYTE Reg);
void PciWrite16(BYTE Bus, BYTE DevFn, BYTE Reg, WORD v);
void DetectDisplay(HWINFO *h);          /* the 2D card */
BOOL Detect3D(char *Name);              /* a 3D-only card (a Voodoo or Voodoo2) */
void DetectSound(HWINFO *h);
WORD DrvLoad(const char *Name);         /* from HomeDir: its segment, or 0 */
void DrvFree(WORD Seg);
int DrvCall(WORD Seg, int Entry, WORD a, WORD b, WORD c, WORD d);
void FAR *DrvIrqEntry(WORD Seg);
extern char DisplayName[48], SoundName[48];
void DisplayAttach(WORD Gran, WORD WinOff, WORD WinSeg);   /* gfx.c, after each mode set */

/* ------------------------------------------------------------------ crashes (crash.c) */
void CrashInit(void);           /* the blue screen for exceptions and hangs, from now on */
void CrashDone(void);
void CrashAlive(void);          /* the event loop's still going (wm.c calls it) */
extern volatile BYTE KeyHeld[128], KeyHit[128];     /* the keys held down now, and pressed since last looked at, by scan code (crash.c's keyboard hook) */
extern const char *CrashWhat;       /* what the window manager was doing, and for which window: for the blue screen */
extern const char FAR *CrashWin;
extern volatile BOOL CtrlAltDel;    /* Ctrl+Alt+Del was pressed (the event loop hands it to the shell as K_CTRLALTDEL) */
void BlueScreen(const char *What, const char *Detail);     /* doesn't come back: the computer restarts */

/* ------------------------------------------------------------------ sound */
void SoundInit(void);
void SoundVolume(void);         /* Set.Volume and Set.WaveVolume onto the card's mixer */
extern WORD SoundClipMax;
void SoundPlay(int Which);  /* SND_START, SND_EXIT, SND_DING, SND_ERROR */
void SoundStop(void);
void SoundTick(void);
void SoundPlayWait(int Which);
void SoundWait(void);           /* until the sound playing now ends */
void SoundDone(void);           /* before leaving the graphics screen: the Sound Blaster let go */
const char *SoundCard(void);    /* "Sound Blaster 16 (220h, IRQ 5, DMA 1)" or NULL: the PC speaker */
/* the events with sounds (the order of APEX97.SND, and of the Sounds list in Control Panel) */
enum { SND_START, SND_EXIT, SND_CRITICAL, SND_EXCLAMATION, SND_DEFAULT, SND_ERROR, SND_NOTIFY, SND_ASTERISK,
       SND_QUESTION, SND_EMPTYBIN, SND_COUNT };
extern const char *SoundEvents[SND_COUNT];
BOOL SoundPlayFile(const char *Path);   /* a .WAV (its start, up to 60000 bytes once made 8-bit mono) */
BOOL SoundCanPlayWav(void);             /* a sound card that plays digital sound */
typedef struct { DWORD DataPos, DataLen; WORD Rate, Channels, Bits, Frame, Step, OutRate; } WAVINFO;
BOOL WavOpen(const char *Path, WAVINFO *w);
/* Media Player: one .WAV at a time, streamed from the disk */
BOOL MediaOpen(const char *Path);
BOOL MediaPlay(void);
void MediaPause(void);
void MediaStop(void);
void MediaSeek(DWORD Sample);
DWORD MediaLength(void);                /* in samples (of MediaRate a second) */
DWORD MediaPosition(void);
WORD MediaRate(void);
int MediaState(void);                   /* 0 stopped, 1 playing, 2 paused */
BOOL MediaBusy(void);
#endif
