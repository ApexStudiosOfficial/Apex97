/*
 * otimer.c - Apex Timer (Apex Office 97 Extensions): a kitchen timer for the desk. Set the minutes and
 * seconds (or click a preset), Start; the big figures count down while you work in the other Office
 * programs, and at zero its own bell rings (BELL.WAV, in the Office folder) - three times, or until you
 * stop it - and a box says so.
 */
#include "office/office.h"

static WIN *TmWin;
static long Left, Set_;             /* seconds left; what it was set to */
static BOOL Running;
static DWORD LastTick;
static int TickFrac;                /* (18.2 ticks a second: tenths of a tick) */
static int Rings;                   /* bells still to ring */
static DWORD RingAt;

static void TmUp(WIN *Owner);
static void TmShow(WIN *w) { InvalidateClient(w, 0, 0, w->Client.w, 96); }

void TmPaint(WIN *w)
{
    RECT c = w->Client, d = MkRect(c.x + 12, c.y + 10, c.w - 24, 78);
    char s[12];
    int tw;
    FillRect(c.x, c.y, c.w, c.h, Sc.Face);
    DrawSunken(d, C_BLACK);
    sprintf(s, "%02ld:%02ld", Left / 60, Left % 60);
    tw = TextWidth(&FontBold, s) * 4;
    DrawTextScaled(&FontBold, d.x + (d.w - tw) / 2, d.y + (d.h - FontBold.Height * 4) / 2, s,
                   Left == 0 && Set_ ? C_RED : Running ? C_LIME : CUBE(0, 3, 0), 4);
}

static void Ring(void)
{
    char p[96];
    sprintf(p, "%s\\BELL.WAV", OfficeDir);
    if (!SoundPlayFile(p)) SoundPlay(SND_EXCLAMATION);
    RingAt = Ticks();
}

void TmTimer(WIN *w)
{
    DWORD t = Ticks();
    if (Rings && t - RingAt >= 40) { if (--Rings) Ring(); }
    if (!Running) { LastTick = t; return; }
    TickFrac += (int)(t - LastTick) * 10;
    LastTick = t;
    if (TickFrac < 182) return;
    while (TickFrac >= 182 && Left > 0) { TickFrac -= 182; Left--; }
    TmShow(w);
    if (Left <= 0) {
        Running = FALSE;
        CtrlSetText(w, 20, "&Start");
        Rings = 3; Ring();
        WinRestore(w);
        TmUp(w);
    }
}

/* "Time's up!": a box of its own (not waited on: this is the timer's tick) - OK stops the bell */
void UpCommand(WIN *w, int Id) { if (Id == ID_OK) { Rings = 0; SoundStop(); WinDestroy(w); } }
void UpPaint(WIN *w) { FillRect(w->Client.x, w->Client.y, w->Client.w, w->Client.h, Sc.Face); }
static void TmUp(WIN *Owner)
{
    WIN *w = WinCreate("Apex Timer", ICO_XTIMER, 0, 0, 2 * FRAME + 240, 2 * FRAME + CAPTION + 90, WS_CAPTION | WS_DIALOG | WS_NOTASK);
    if (!w) return;
    WinCenter(w);
    w->Owner = Owner; w->Command = UpCommand; w->Paint = UpPaint;
    AddCtrl(w, CT_ICON, 0, 14, 14, 32, 32, "")->Value = ICO_XTIMER;
    AddCtrl(w, CT_LABEL, 0, 60, 18, 170, 20, "Time's up!")->Flags |= CF_BOLD;
    AddCtrl(w, CT_BUTTON, ID_OK, 82, 56, 76, 24, "OK")->Flags |= CF_DEFAULT;
    w->Focus = 2;
    WinShow(w);
}

static void TmFromEdits(WIN *w)
{
    long m = atol(FindCtrl(w, 10)->Buf), s = atol(FindCtrl(w, 11)->Buf);
    if (m < 0) m = 0;
    if (m > 999) m = 999;
    if (s < 0) s = 0;
    if (s > 59) s = 59;
    Left = Set_ = m * 60 + s;
}

static void TmToEdits(WIN *w)
{
    char t[8];
    sprintf(t, "%ld", Set_ / 60); EditSet(FindCtrl(w, 10), t);
    sprintf(t, "%ld", Set_ % 60); EditSet(FindCtrl(w, 11), t);
    CtrlInvalidate(w, FindCtrl(w, 10)); CtrlInvalidate(w, FindCtrl(w, 11));
}

void TmCommand(WIN *w, int Id)
{
    static const int presets[] = { 1, 3, 5, 10, 15, 30 };
    if (Id >= 30 && Id < 36) { Running = FALSE; Set_ = Left = presets[Id - 30] * 60L; TmToEdits(w); CtrlSetText(w, 20, "&Start"); TmShow(w); return; }
    switch (Id) {
    case 10: case 11: if (!Running) { TmFromEdits(w); TmShow(w); } break;
    case 20:            /* Start / Pause */
        Rings = 0;
        if (!Running) {
            if (!Left || Left == Set_) TmFromEdits(w);
            if (!Left) { MessageBox(w, "Apex Timer", "Set the minutes and seconds first.", ICO_INFO, MB_OK); return; }
            Running = TRUE; LastTick = Ticks(); TickFrac = 0;
            CtrlSetText(w, 20, "&Pause");
        } else { Running = FALSE; CtrlSetText(w, 20, "&Start"); }
        TmShow(w);
        break;
    case 21: Running = FALSE; Rings = 0; Left = Set_; CtrlSetText(w, 20, "&Start"); TmShow(w); break;     /* Reset */
    case 22: Rings = 1; Ring(); break;                  /* (the bell, to hear it) */
    case 40: WinClose(w); break;
    case 41: OfficeAbout(w, "Apex Timer", ICO_XTIMER); break;
    }
}

BOOL TmClose(WIN *w)
{
    if (Running && MessageBox(w, "Apex Timer", "The timer's still running. Close it anyway?", ICO_QUESTION, MB_YESNO) != ID_YES) return FALSE;
    return TRUE;
}
void TmDestroy(WIN *w) { (void)w; TmWin = NULL; Running = FALSE; Rings = 0; }

static MENUITEM TmFile[] = { { "&Start / Pause", 20, -1 }, { "&Reset", 21, -1 }, { "&Test the Bell", 22, -1 }, { "-" }, { "&Close", 40, -1 }, { NULL } };
static MENUITEM TmHelp[] = { { "&About Apex Timer", 41, -1 }, { NULL } };
static MENU TmMenu[] = { { "&Timer", TmFile }, { "&Help", TmHelp }, { NULL } };

void OpenTimer(void)
{
    WIN *w;
    static const char *pn[] = { "1 min", "3 min", "5 min", "10 min", "15 min", "30 min" };
    int i;
    char t[8];
    if (TmWin) { WinRestore(TmWin); WinActivate(TmWin); return; }
    w = WinCreate("Apex Timer", ICO_XTIMER, ScreenW - 300, WorkArea.h - 300, 2 * FRAME + 280, 2 * FRAME + CAPTION + MENUH + 210, WS_CAPTION | WS_MINBOX | WS_CLOSEBOX);
    if (!w) return;
    TmWin = w;
    w->Menu = TmMenu;
    w->Paint = TmPaint; w->Timer = TmTimer; w->Command = TmCommand; w->Close = TmClose; w->Destroy = TmDestroy;
    WinLayout(w);
    if (!Set_) Set_ = Left = 5 * 60;
    sprintf(t, "%ld", Set_ / 60);
    AddCtrl(w, CT_LABEL, 0, 14, 104, 60, 16, "&Minutes:");
    AddCtrl(w, CT_EDIT, 10, 74, 100, 44, 22, t);
    sprintf(t, "%ld", Set_ % 60);
    AddCtrl(w, CT_LABEL, 0, 132, 104, 60, 16, "S&econds:");
    AddCtrl(w, CT_EDIT, 11, 196, 100, 44, 22, t);
    for (i = 0; i < 6; i++) AddCtrl(w, CT_BUTTON, 30 + i, 12 + (i % 3) * 86, 130 + (i / 3) * 26, 82, 23, pn[i]);
    AddCtrl(w, CT_BUTTON, 20, 12, 186, 126, 24, Running ? "&Pause" : "&Start")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, 21, 142, 186, 126, 24, "&Reset");
    LastTick = Ticks();
    WinShow(w);
}
