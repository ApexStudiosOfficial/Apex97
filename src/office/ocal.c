/*
 * ocal.c - Apex Calendar (Apex Office 97 Extensions): a month at a time, the day's events beside it; an
 * event has a time, a reminder (at the time, or minutes, hours or a day before) and, if you like, a
 * document - "finish the budget" - that the reminder offers to open in its Office program.
 *
 * The reminders come up while Apex Office is running (it looks once a minute) and while Apex97 is
 * (it reads the same file). Write, Books and Show have "Remind Me to Finish..." for the open document.
 */
#include "office/office.h"
#include "caldata.h"

BOOL ExtPresent = TRUE;

static CALEV FAR *Ev;           /* the events (loaded while the calendar's open, or a reminder's checked) */
static int NEv;
static char CalFile[96];
static WIN *CalWin;
static int ShowY, ShowM, PickD;            /* the month showing, the day picked */
#define MAXDAY 30                          /* (a day's list shows that many) */
static int DayEv[MAXDAY], NDay;            /* the picked day's events, in time order */
static char DayText[MAXDAY][44];
static const char *DayItems[MAXDAY];
static int DayIcons[MAXDAY];

static BOOL CalOpenData(void)
{
    if (!Ev) Ev = (CALEV FAR *)OAlloc(sizeof(CALEV) * MAXEV);
    if (!Ev) return FALSE;
    CalPath(CalFile, OfficeDir, UserName);
    NEv = CalLoad(CalFile, Ev, MAXEV);
    return TRUE;
}
static void CalDropData(void) { if (Ev && !CalWin) { _ffree(Ev); Ev = NULL; } }
static void CalToday(int *Y, int *M, int *D) { struct dosdate_t d; _dos_getdate(&d); *Y = d.year; *M = d.month; *D = d.day; }

/* ------------------------------------------------------------------ an event's dialog */
static const char *RemindNames[] = { "None", "At the time", "5 minutes before", "15 minutes before", "1 hour before", "1 day before" };
static const int RemindMins[] = { -1, 0, 5, 15, 60, 1440 };
static CALEV EvEdit;            /* the event the dialog shows; what OK leaves */

/* "11/30/1997" (or 11/30/97) and "9:30", "9:30 PM", "21:30" */
static BOOL ParseDate(const char *s, int *Y, int *M, int *D)
{
    if (sscanf(s, "%d/%d/%d", M, D, Y) != 3) return FALSE;
    if (*Y < 100) *Y += *Y < 80 ? 2000 : 1900;
    return *Y >= 1980 && *Y < 2100 && *M >= 1 && *M <= 12 && *D >= 1 && *D <= CalDaysIn(*Y, *M);
}
static BOOL ParseTime(const char *s, int *H, int *Mi)
{
    *Mi = 0;
    if (sscanf(s, "%d:%d", H, Mi) < 1) return FALSE;
    if ((strchr(s, 'p') || strchr(s, 'P')) && *H < 12) *H += 12;
    if ((strchr(s, 'a') || strchr(s, 'A')) && *H == 12) *H = 0;
    return *H >= 0 && *H < 24 && *Mi >= 0 && *Mi < 60;
}

void EvCommand(WIN *w, int Id)
{
    if (Id == 20) {             /* Browse for a document */
        static char p[96] = "C:\\MYDOCS\\";
        CTRL *c = FindCtrl(w, 14);
        if (FileDialog(w, FALSE, "Choose a Document", "*.*", p)) { EditSet(c, p); CtrlInvalidate(w, c); }
        return;
    }
    if (Id == ID_OK) {
        CALEV e = EvEdit;
        if (!FindCtrl(w, 10)->Buf[0]) { MessageBox(w, "Apex Calendar", "Type what the event is.", ICO_INFO, MB_OK); return; }
        if (!ParseDate(FindCtrl(w, 11)->Buf, &e.Y, &e.M, &e.D)) { MessageBox(w, "Apex Calendar", "Type the date as month/day/year: 12/24/1997.", ICO_WARN, MB_OK); return; }
        if (!ParseTime(FindCtrl(w, 12)->Buf, &e.H, &e.Mi)) { MessageBox(w, "Apex Calendar", "Type the time as 9:30 AM, or 21:30.", ICO_WARN, MB_OK); return; }
        strncpy(e.Title, FindCtrl(w, 10)->Buf, 47); e.Title[47] = 0;
        { char *p; while ((p = strchr(e.Title, '|')) != NULL) *p = '/'; }
        strncpy(e.Doc, FindCtrl(w, 14)->Buf, 79); e.Doc[79] = 0;
        e.Remind = RemindMins[FindCtrl(w, 13)->Value];
        if (FindCtrl(w, 13)->Value == 1 && EvEdit.Remind < -1) e.Remind = EvEdit.Remind;
        e.Done = (BYTE)(FindCtrl(w, 15)->Value != 0);
        if (e.Remind != EvEdit.Remind || CalMins(e.Y, e.M, e.D, e.H, e.Mi) != CalMins(EvEdit.Y, EvEdit.M, EvEdit.D, EvEdit.H, EvEdit.Mi)) e.Fired = 0;
        EvEdit = e;
        w->Result = ID_OK; WinDestroy(w);
    }
    if (Id == ID_CANCEL) { w->Result = ID_CANCEL; WinDestroy(w); }
}

static BOOL EventDialog(WIN *Owner, CALEV *e, BOOL New)
{
    WIN *w = WinCreate(New ? "New Event" : "Event", ICO_XCAL, 0, 0, 2 * FRAME + 360, 2 * FRAME + CAPTION + 236, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
    CTRL *c;
    char d[16], t[12];
    int k;
    if (!w) return FALSE;
    WinCenter(w);
    EvEdit = *e;
    w->Owner = Owner; w->Command = EvCommand;
    AddCtrl(w, CT_LABEL, 0, 14, 16, 80, 16, "&What:");
    AddCtrl(w, CT_EDIT, 10, 96, 12, 250, 22, e->Title);
    sprintf(d, "%d/%d/%d", e->M, e->D, e->Y);
    AddCtrl(w, CT_LABEL, 0, 14, 48, 80, 16, "&Date:");
    AddCtrl(w, CT_EDIT, 11, 96, 44, 100, 22, d);
    sprintf(t, "%d:%02d %s", e->H % 12 ? e->H % 12 : 12, e->Mi, e->H < 12 ? "AM" : "PM");
    AddCtrl(w, CT_LABEL, 0, 210, 48, 40, 16, "&Time:");
    AddCtrl(w, CT_EDIT, 12, 256, 44, 90, 22, t);
    AddCtrl(w, CT_LABEL, 0, 14, 80, 80, 16, "&Remind me:");
    c = AddCtrl(w, CT_COMBO, 13, 96, 76, 180, 22, ""); c->Items = RemindNames; c->Count = 6; c->Value = 0;
    for (k = 0; k < 6; k++) if (RemindMins[k] == e->Remind) c->Value = k;
    if (e->Remind < -1) c->Value = 1;         /* (snoozed past its time: "at the time", as it were) */
    AddCtrl(w, CT_GROUP, 0, 12, 108, 336, 80, "A document to finish (if any)");
    c = AddCtrl(w, CT_EDIT, 14, 24, 130, 230, 22, e->Doc);
    AddCtrl(w, CT_BUTTON, 20, 262, 129, 74, 24, "&Browse...");
    AddCtrl(w, CT_LABEL, 0, 24, 160, 316, 16, "The reminder offers to open it in its Office program.");
    AddCtrl(w, CT_CHECK, 15, 14, 202, 120, 20, "Do&ne")->Value = e->Done;
    AddCtrl(w, CT_BUTTON, ID_OK, 186, 200, 76, 24, "OK")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, ID_CANCEL, 270, 200, 76, 24, "Cancel");
    w->Focus = 1;
    if (RunModal(w) != ID_OK) return FALSE;
    *e = EvEdit;
    return TRUE;
}

/* ------------------------------------------------------------------ the calendar window */
#define CELLW 40
#define CELLH 34
static RECT MonthRect(WIN *w) { return MkRect(w->Client.x + 8, w->Client.y + 36, 7 * CELLW, 7 * CELLH - 10); }

static void DayList(WIN *w)
{
    int i, j;
    CTRL *c = FindCtrl(w, 30);
    NDay = 0;
    for (i = 0; i < NEv; i++) if (Ev[i].Y == ShowY && Ev[i].M == ShowM && Ev[i].D == PickD && NDay < MAXDAY) DayEv[NDay++] = i;
    for (i = 0; i < NDay; i++) for (j = i + 1; j < NDay; j++) {
        CALEV FAR *a = &Ev[DayEv[i]], FAR *b = &Ev[DayEv[j]];
        if (b->H * 60 + b->Mi < a->H * 60 + a->Mi) { int t = DayEv[i]; DayEv[i] = DayEv[j]; DayEv[j] = t; }
    }
    for (i = 0; i < NDay; i++) {
        CALEV FAR *e = &Ev[DayEv[i]];
        sprintf(DayText[i], "%2d:%02d %s  %s%.24Fs", e->H % 12 ? e->H % 12 : 12, e->Mi, e->H < 12 ? "AM" : "PM", e->Done ? "(done) " : "", e->Title);
        DayItems[i] = DayText[i];
        DayIcons[i] = e->Doc[0] ? ICO_DOC : e->Remind != -1 ? ICO_XTIMER : ICO_XCAL;
        if (DayIcons[i] == ICO_XTIMER && !Icon16[ICO_XTIMER].Bits) DayIcons[i] = ICO_CLOCK;
    }
    c->Items = DayItems; c->Icons = DayIcons; c->Count = NDay;
    if (c->Value >= NDay) c->Value = NDay - 1;
    if (c->Value < 0 && NDay) c->Value = 0;
    InvalidateWin(w);
}

void CalPaint(WIN *w)
{
    RECT c = w->Client, m = MonthRect(w);
    static const char *wd[7] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
    char s[40];
    int d, first = CalWeekday(ShowY, ShowM, 1), n = CalDaysIn(ShowY, ShowM), ty, tm, td, k;
    CalToday(&ty, &tm, &td);
    FillRect(c.x, c.y, c.w, c.h, Sc.Face);
    sprintf(s, "%s %d", CalMonths[ShowM - 1], ShowY);
    DrawTextCenter(&FontBold, MkRect(m.x, c.y + 6, m.w, 18), s, C_NAVY);
    DrawSunken(MkRect(m.x - 2, m.y - 2, m.w + 4, m.h + 4), Sc.Window);
    FillRect(m.x, m.y, m.w, 20, C_NAVY);
    for (k = 0; k < 7; k++) DrawTextCenter(&FontBold, MkRect(m.x + k * CELLW, m.y + 2, CELLW, 16), wd[k], C_WHITE);
    for (d = 1; d <= n; d++) {
        int cell = first + d - 1, x = m.x + (cell % 7) * CELLW, y = m.y + 22 + (cell / 7) * CELLH;
        BOOL pick = d == PickD, today = ShowY == ty && ShowM == tm && d == td, has = FALSE;
        for (k = 0; k < NEv; k++) if (Ev[k].Y == ShowY && Ev[k].M == ShowM && Ev[k].D == d) { has = TRUE; break; }
        if (pick) FillRect(x + 1, y + 1, CELLW - 2, CELLH - 2, Sc.Highlight);
        if (today) FrameRect(x + 1, y + 1, CELLW - 2, CELLH - 2, C_RED);
        sprintf(s, "%d", d);
        DrawText(&FontBold, x + 4, y + 3, s, pick ? Sc.HighlightText : (cell % 7 == 0 ? C_MAROON : Sc.WindowText));
        if (has) FillRect(x + CELLW - 12, y + CELLH - 10, 7, 5, pick ? C_YELLOW : C_RED);
    }
    for (k = 1; k < 7; k++) VLine(m.x + k * CELLW, m.y + 20, m.h - 20, CUBE(4, 4, 4));
    for (k = 0; k < 6; k++) HLine(m.x, m.y + 20 + k * CELLH + 2, m.w, CUBE(4, 4, 4));
    sprintf(s, "%s %d, %d", CalMonths[ShowM - 1], PickD, ShowY);
    DrawText(&FontBold, c.x + 8 + 7 * CELLW + 16, c.y + 40, s, Sc.Text);
}

static void CalGo(WIN *w, int Y, int M, int D)
{
    if (M < 1) { M = 12; Y--; }
    if (M > 12) { M = 1; Y++; }
    ShowY = Y; ShowM = M; PickD = MAX(1, MIN(D, CalDaysIn(Y, M)));
    DayList(w);
}

void CalMouse(WIN *w, int Ev_, int x, int y)
{
    RECT m = MonthRect(w);
    int cx = x + w->Client.x - m.x, cy = y + w->Client.y - m.y - 22;
    if ((Ev_ == M_DOWN || Ev_ == M_DBL) && cx >= 0 && cx < m.w && cy >= 0) {
        int cell = (cy / CELLH) * 7 + cx / CELLW, d = cell - CalWeekday(ShowY, ShowM, 1) + 1;
        if (d >= 1 && d <= CalDaysIn(ShowY, ShowM)) { CalGo(w, ShowY, ShowM, d); if (Ev_ == M_DBL) w->Command(w, 31); }
    }
}

BOOL CalKey(WIN *w, int k)
{
    int n = CalDaysIn(ShowY, ShowM);
    if (k == K_LEFT) { if (PickD > 1) CalGo(w, ShowY, ShowM, PickD - 1); else CalGo(w, ShowY, ShowM - 1, 31); return TRUE; }
    if (k == K_RIGHT) { if (PickD < n) CalGo(w, ShowY, ShowM, PickD + 1); else CalGo(w, ShowY, ShowM + 1, 1); return TRUE; }
    if (k == K_PGUP) { CalGo(w, ShowY, ShowM - 1, PickD); return TRUE; }
    if (k == K_PGDN) { CalGo(w, ShowY, ShowM + 1, PickD); return TRUE; }
    return FALSE;
}

static void CalSaveAll(WIN *w) { if (!CalSave(CalFile, Ev, NEv)) MessageBox(w, "Apex Calendar", "Apex Calendar can't save its events (the disk may be full).", ICO_ERROR, MB_OK); }

void CalCommand(WIN *w, int Id)
{
    CTRL *l = FindCtrl(w, 30);
    int sel = l->Value >= 0 && l->Value < NDay ? DayEv[l->Value] : -1;
    switch (Id) {
    case 21: CalGo(w, ShowY, ShowM - 1, PickD); break;
    case 22: CalGo(w, ShowY, ShowM + 1, PickD); break;
    case 23: { int y, m, d; CalToday(&y, &m, &d); CalGo(w, y, m, d); break; }
    case 31: {          /* New Event */
        CALEV e;
        if (NEv >= MAXEV) { MessageBox(w, "Apex Calendar", "The calendar is full: delete some old events first.", ICO_INFO, MB_OK); break; }
        memset(&e, 0, sizeof(e));
        e.Y = ShowY; e.M = ShowM; e.D = PickD; e.H = 9; e.Remind = 15;
        if (EventDialog(w, &e, TRUE)) { _fmemcpy(&Ev[NEv++], &e, sizeof(e)); CalSaveAll(w); CalGo(w, e.Y, e.M, e.D); }
        break; }
    case 32: case 30 + 10000:   /* Open (edit) */
        if (sel >= 0) {
            CALEV e;
            _fmemcpy(&e, &Ev[sel], sizeof(e));
            if (EventDialog(w, &e, FALSE)) { _fmemcpy(&Ev[sel], &e, sizeof(e)); CalSaveAll(w); CalGo(w, e.Y, e.M, e.D); }
        }
        break;
    case 33:            /* Delete */
        if (sel >= 0 && MessageBox(w, "Apex Calendar", "Delete this event?", ICO_QUESTION, MB_YESNO) == ID_YES) {
            _fmemmove(&Ev[sel], &Ev[sel + 1], (NEv - sel - 1) * sizeof(CALEV));
            NEv--; CalSaveAll(w); DayList(w);
        }
        break;
    case 34:            /* Open the document */
        if (sel >= 0 && Ev[sel].Doc[0]) { char p[80]; _fstrcpy(p, Ev[sel].Doc); OpenByName(p); }
        break;
    case 40: WinClose(w); break;
    case 41: OfficeAbout(w, "Apex Calendar", ICO_XCAL); break;
    }
}

void CalDestroy(WIN *w) { (void)w; CalWin = NULL; CalDropData(); }

static MENUITEM CalFileM[] = { { "&New Event...\tCtrl+N", 31, -1 }, { "&Open Event", 32, -1 }, { "&Delete Event", 33, -1 }, { "-" }, { "E&xit", 40, -1 }, { NULL } };
static MENUITEM CalGoM[] = { { "&Today", 23, -1 }, { "&Previous Month\tPgUp", 21, -1 }, { "&Next Month\tPgDn", 22, -1 }, { NULL } };
static MENUITEM CalHelpM[] = { { "&About Apex Calendar", 41, -1 }, { NULL } };
static MENU CalMenu[] = { { "&File", CalFileM }, { "&Go", CalGoM }, { "&Help", CalHelpM }, { NULL } };

void OpenCalendar(void)
{
    WIN *w;
    CTRL *c;
    int y, m, d, rx = 8 + 7 * CELLW + 16;
    if (CalWin) { WinActivate(CalWin); return; }
    if (!CalOpenData()) { MessageBox(NULL, "Apex Calendar", "There isn't enough memory for Apex Calendar.", ICO_ERROR, MB_OK); return; }
    w = WinCreate("Apex Calendar", ICO_XCAL, 40, 40, 2 * FRAME + rx + 250, 2 * FRAME + CAPTION + MENUH + 7 * CELLH + 40, WS_CAPTION | WS_MINBOX | WS_CLOSEBOX);
    if (!w) { CalDropData(); return; }
    CalWin = w;
    w->Menu = CalMenu;
    w->Paint = CalPaint; w->Mouse = CalMouse; w->Key = CalKey; w->Command = CalCommand; w->Destroy = CalDestroy;
    WinLayout(w);
    AddCtrl(w, CT_BUTTON, 21, 8, 6, 26, 22, "<");
    AddCtrl(w, CT_BUTTON, 22, 8 + 7 * CELLW - 26, 6, 26, 22, ">");
    AddCtrl(w, CT_BUTTON, 23, rx, 6, 70, 22, "&Today");
    c = AddCtrl(w, CT_LIST, 30, rx, 62, 234, 7 * CELLH - 72, ""); c->Value = 0;
    AddCtrl(w, CT_BUTTON, 31, rx, 7 * CELLH - 2, 76, 24, "&New...");
    AddCtrl(w, CT_BUTTON, 32, rx + 80, 7 * CELLH - 2, 76, 24, "&Open...");
    AddCtrl(w, CT_BUTTON, 33, rx + 160, 7 * CELLH - 2, 74, 24, "&Delete");
    AddCtrl(w, CT_BUTTON, 34, rx, 7 * CELLH + 26, 234, 24, "Open the &Document");
    CalToday(&y, &m, &d);
    CalGo(w, y, m, d);
    WinShow(w);
}

/* ------------------------------------------------------------------ reminders */
void RemPaint(WIN *w) { FillRect(w->Client.x, w->Client.y, w->Client.w, w->Client.h, Sc.Face); }
void RemCommand(WIN *w, int Id) { w->Result = Id; WinDestroy(w); }

/* once a minute (Apex Office's taskbar): the first reminder that's due, if any */
void CalTick(void)
{
    static BOOL busy;
    char text[200], when[24], path[96];
    CALEV e;
    WIN *w;
    if (busy) return;
    busy = TRUE;
    CalPath(path, OfficeDir, UserName);
    if (!CalTakeDue(path, &e)) { busy = FALSE; return; }       /* (a line at a time: no memory wanted) */
    if (CalWin && CalOpenData()) DayList(CalWin);               /* (the open calendar: as the file is now) */
    sprintf(when, "%d:%02d %s", e.H % 12 ? e.H % 12 : 12, e.Mi, e.H < 12 ? "AM" : "PM");
    sprintf(text, "%s\n\n%s %s, %d/%d/%d.%s%s", e.Title, e.Remind > 0 ? "Coming up at" : "Now:", when, e.M, e.D, e.Y,
            e.Doc[0] ? "\n\nTo finish: " : "", e.Doc[0] ? BaseName(e.Doc) : "");
    SoundPlay(SND_NOTIFY);
    w = WinCreate("Apex Calendar Reminder", ICO_XCAL, 0, 0, 2 * FRAME + 340, 2 * FRAME + CAPTION + 150, WS_CAPTION | WS_DIALOG | WS_NOTASK);
    if (w) {
        int r;
        WinCenter(w);
        w->Paint = RemPaint; w->Command = RemCommand;
        AddCtrl(w, CT_ICON, 0, 14, 14, 32, 32, "")->Value = ICO_XCAL;
        AddCtrl(w, CT_LABEL, 0, 60, 14, 266, 90, text);
        if (e.Doc[0]) AddCtrl(w, CT_BUTTON, 50, 14, 116, 110, 24, "&Open Document")->Flags |= CF_DEFAULT;
        AddCtrl(w, CT_BUTTON, 51, 134, 116, 90, 24, "&Snooze");
        AddCtrl(w, CT_BUTTON, 52, 234, 116, 90, 24, "&Dismiss")->Flags |= e.Doc[0] ? 0 : CF_DEFAULT;
        r = RunModal(w);
        if (r == 51) {          /* again in 5 minutes */
            CalSnooze(path, &e, 5);
            if (CalWin && CalOpenData()) DayList(CalWin);
        }
        if (r == 50) OpenByName(e.Doc);
    }
    busy = FALSE;
}

/* "Remind Me to Finish...": an event for the document, tomorrow at 9 */
void CalRemindDoc(WIN *Owner, const char *Path)
{
    CALEV e;
    int y, m, d;
    if (!Path || !Path[0]) { MessageBox(Owner, "Remind Me to Finish", "Save the document first, so the reminder can open it.", ICO_INFO, MB_OK); return; }
    if (!CalOpenData()) return;
    memset(&e, 0, sizeof(e));
    CalToday(&y, &m, &d);
    if (++d > CalDaysIn(y, m)) { d = 1; if (++m > 12) { m = 1; y++; } }
    e.Y = y; e.M = m; e.D = d; e.H = 9; e.Remind = 0;
    sprintf(e.Title, "Finish %s", BaseName(Path));
    strncpy(e.Doc, Path, 79);
    if (NEv < MAXEV && EventDialog(Owner, &e, TRUE)) {
        _fmemcpy(&Ev[NEv++], &e, sizeof(e));
        CalSave(CalFile, Ev, NEv);
        if (CalWin) DayList(CalWin);
    }
    CalDropData();
}
