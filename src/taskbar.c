/*
 * taskbar.c - the taskbar's own settings (Taskbar Properties: Taskbar Options, Start Menu Programs), the
 * Task List (as the older Windows had it: Ctrl+Alt+Del, Ctrl+Shift+Esc, or a double-click on the
 * desktop), arranging the windows, and System Monitor (the processor, memory and screen over time).
 */
#include "apps.h"
#include <direct.h>

/* ------------------------------------------------------------------ arranging the windows */
static int Arrangeable(WIN **Out)
{
    int i, n = 0;
    for (i = 0; i < NWins; i++) {
        WIN *w = Wins[i];
        if (w->Visible && !(w->Flags & (WS_NOTASK | WS_POPUP | WS_DESKTOP | WS_TOPMOST | WS_DIALOG))) Out[n++] = w;
    }
    return n;
}

void WinArrange(int How)
{
    static WIN *list[MAXWIN];
    int n = Arrangeable(list), i;
    for (i = 0; i < n; i++) {
        WIN *w = list[i];
        if (How == 2) { if (!w->Minimized) WinMinimize(w); continue; }
        if (w->Minimized) WinRestore(w);
        if (w->Maximized) WinMaximize(w, FALSE);
        if (How == 0) {         /* cascade: each a step down and to the right of the one before */
            int ww = WorkArea.w * 2 / 3, hh = WorkArea.h * 2 / 3, step = CAPTION + 6;
            WinMove(w, WorkArea.x + (i * step) % MAX(WorkArea.w - ww, 1), WorkArea.y + (i * step) % MAX(WorkArea.h - hh, 1), ww, hh);
        } else {                /* tile: side by side, in rows */
            int cols = n <= 3 ? n : (n + 1) / 2, rows = (n + cols - 1) / cols;
            int ww = WorkArea.w / cols, hh = WorkArea.h / rows;
            WinMove(w, WorkArea.x + (i % cols) * ww, WorkArea.y + (i / cols) * hh, ww, hh);
        }
        if (w->Resized) w->Resized(w);
    }
    if (n) WinActivate(list[n - 1]);
}

/* ------------------------------------------------------------------ the Task List */
static WIN *TaskListWin;
static WIN *TlWins[MAXWIN];
static const char *TlNames[MAXWIN];
static int TlIcons[MAXWIN], TlN;

static void TlFill(WIN *w)
{
    CTRL *c = FindCtrl(w, 10);
    int i;
    TlN = 0;
    for (i = NWins - 1; i >= 0; i--) {
        WIN *x = Wins[i];
        if (x == w || !x->Visible || (x->Flags & (WS_NOTASK | WS_POPUP | WS_DESKTOP | WS_TOPMOST))) continue;
        TlWins[TlN] = x; TlNames[TlN] = x->Title; TlIcons[TlN] = x->Icon >= 0 ? x->Icon : ICO_APP; TlN++;
    }
    c->Items = TlNames; c->Icons = TlIcons; c->Count = TlN;
    if (c->Value >= TlN) c->Value = TlN - 1;
    if (c->Value < 0 && TlN) c->Value = 0;
    CtrlInvalidate(w, c);
}

void TlCommand(WIN *w, int Id)
{
    CTRL *c = FindCtrl(w, 10);
    WIN *t = c->Value >= 0 && c->Value < TlN ? TlWins[c->Value] : NULL;
    switch (Id) {
    case 11: case 10 + 10000:          /* Switch To (or a double-click) */
        WinDestroy(w);
        if (t) { if (t->Minimized) WinRestore(t); WinActivate(t); }
        break;
    case 12:                           /* End Task: it's asked to close (it may ask to save) */
        if (t) { WinClose(t); Flush(); TlFill(w); }
        break;
    case ID_CANCEL: WinDestroy(w); break;
    case 13: WinDestroy(w); WinArrange(0); break;
    case 14: WinDestroy(w); WinArrange(1); break;
    case 15: WinDestroy(w); WinArrange(2); break;
    }
}
void TlDestroy(WIN *w) { (void)w; TaskListWin = NULL; }

void OpenTaskList(void)
{
    WIN *w;
    CTRL *c;
    if (TaskListWin) { WinActivate(TaskListWin); return; }
    w = WinCreate("Task List", -1, 0, 0, 2 * FRAME + 330, 2 * FRAME + CAPTION + 230, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
    if (!w) return;
    TaskListWin = w;
    WinCenter(w);
    w->Command = TlCommand; w->Destroy = TlDestroy;
    c = AddCtrl(w, CT_LIST, 10, 10, 10, 310, 132, "");
    c->Value = 0;
    AddCtrl(w, CT_BUTTON, 11, 10, 150, 96, 23, "&Switch To")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, 12, 117, 150, 96, 23, "&End Task");
    AddCtrl(w, CT_BUTTON, ID_CANCEL, 224, 150, 96, 23, "Cancel");
    AddCtrl(w, CT_BUTTON, 13, 10, 180, 96, 23, "&Cascade");
    AddCtrl(w, CT_BUTTON, 14, 117, 180, 96, 23, "&Tile");
    AddCtrl(w, CT_BUTTON, 15, 224, 180, 96, 23, "&Minimize All");
    AddCtrl(w, CT_LABEL, 0, 10, 208, 310, 16, "Ctrl+Alt+Del again restarts the computer.");
    TlFill(w);
    w->Focus = 0;
    WinShow(w);
}

/* Ctrl+Alt+Del: the Task List; pressed again while it's up, the computer restarts (anything unsaved is lost) */
void TaskListKey(void)
{
    if (TaskListWin) {
        void (__far *reset)(void) = (void (__far *)(void))MK_FP(0xFFFF, 0x0000);
        SoundDone(); CrashDone(); GfxText();
        *(WORD __far *)MK_FP(0x40, 0x72) = 0x1234;
        outp(0x64, 0xFE);
        reset();
    }
    OpenTaskList();
}

/* ------------------------------------------------------------------ Taskbar Properties */
static const char *TbTabs[] = { "Taskbar Options", "Start Menu Programs" };
static SETTINGS TbOld;
static const char *ProgNames[MAXUSER];
static int ProgIcons[MAXUSER];

static void TbPreview(WIN *w, RECT r)
{
    /* a little desktop: the Start menu open, big or small, over the taskbar (or a window over it) */
    RECT bar = MkRect(r.x, r.y + r.h - 18, r.w, 18), m;
    int i, rows = 6, ih = Set.SmallStart ? 12 : 18;
    static const char *items[] = { "Programs", "Documents", "Settings", "Find", "Help", "Run..." };
    FillRect(r.x, r.y, r.w, r.h, Sc.Desktop);
    Bevel1(r.x - 1, r.y - 1, r.w + 2, r.h + 2, TRUE);
    if (!Set.TaskOnTop) {        /* a window over the taskbar */
        RECT x = MkRect(r.x + 90, r.y + 30, r.w - 100, r.h - 32);
        FillRect(x.x, x.y, x.w, x.h, Sc.Face); Bevel(x.x, x.y, x.w, x.h, FALSE);
        FillRect(x.x + 3, x.y + 3, x.w - 6, 12, Sc.Title);
    }
    if (Set.TaskAutoHide) bar = MkRect(r.x, r.y + r.h - 2, r.w, 2);
    FillRect(bar.x, bar.y, bar.w, bar.h, Sc.Face); HLine(bar.x, bar.y, bar.w, Sc.Light);
    if (!Set.TaskAutoHide) {
        Bevel(bar.x + 2, bar.y + 3, 40, 13, TRUE);
        DrawText(&FontBold, bar.x + 7, bar.y + 3, "Start", Sc.Text);
        if (Set.ShowClock) { Bevel1(bar.x + bar.w - 46, bar.y + 3, 44, 13, TRUE); DrawText(&FontUi, bar.x + bar.w - 40, bar.y + 3, "9:41", Sc.Text); }
        if (!Set.TaskOnTop) { RECT x = MkRect(r.x + 90, r.y + 30, r.w - 100, r.h - 32); FillRect(x.x, bar.y, x.w, bar.h, Sc.Face); Bevel(x.x, x.y, x.w, x.h, FALSE); }
    }
    m = MkRect(r.x + 2, bar.y - rows * ih - 6, Set.SmallStart ? 96 : 112, rows * ih + 6);
    FillRect(m.x, m.y, m.w, m.h, Sc.Menu); Bevel(m.x, m.y, m.w, m.h, FALSE);
    if (!Set.SmallStart) FillRect(m.x + 3, m.y + 3, 14, m.h - 6, Sc.Shadow);
    for (i = 0; i < rows; i++) {
        int x = m.x + (Set.SmallStart ? 6 : 22), y = m.y + 3 + i * ih;
        if (Set.SmallStart) DrawPic(&Icon16[i == 0 ? ICO_PROGRAMS : i == 1 ? ICO_DOCUMENTS : i == 2 ? ICO_SETTINGS : i == 3 ? ICO_FIND : i == 4 ? ICO_HELP : ICO_RUN], x - 2, y - 2);
        DrawText(&FontUi, x + (Set.SmallStart ? 16 : 0), y + (ih - FontUi.Height) / 2, items[i], Sc.MenuText);
    }
    (void)w;
}
void TbCtrlDraw(WIN *w, CTRL *c, RECT r) { if (c->Id == 20) TbPreview(w, r); }

static void TbFill(WIN *w)
{
    CTRL *c = FindCtrl(w, 30);
    int i;
    for (i = 0; i < NUser; i++) { ProgNames[i] = UserName_[i]; FileKind(UserPath[i], &ProgIcons[i]); if (UserIcon[i] >= 0 && UserIcon[i] < ICO_COUNT) ProgIcons[i] = UserIcon[i]; }
    c->Items = ProgNames; c->Icons = ProgIcons; c->Count = NUser;
    if (c->Value >= NUser) c->Value = NUser - 1;
    CtrlInvalidate(w, c);
}

static void TbApply(void) { SettingsSave(); TbOld = Set; TaskbarPlace(); Invalidate(MkRect(0, 0, ScreenW, ScreenH)); }

void TbCommand(WIN *w, int Id)
{
    CTRL *c = FindCtrl(w, Id);
    switch (Id) {
    case 21: Set.TaskOnTop = c->Value; CtrlInvalidate(w, FindCtrl(w, 20)); break;
    case 22: Set.TaskAutoHide = c->Value; CtrlInvalidate(w, FindCtrl(w, 20)); break;
    case 23: Set.SmallStart = c->Value; CtrlInvalidate(w, FindCtrl(w, 20)); break;
    case 24: Set.ShowClock = c->Value; CtrlInvalidate(w, FindCtrl(w, 20)); break;
    case 31: {          /* Add: a program, then its name on the menu */
        static char path[96] = "C:\\";
        char name[32];
        if (NUser >= MAXUSER) { MessageBox(w, "Taskbar Properties", "The Programs menu has as many of your own programs as it can hold.", ICO_INFO, MB_OK); break; }
        if (!FileDialog(w, FALSE, "Add a Program to the Start Menu", "*.*", path)) break;
        {
            const char *b = strrchr(path, '\\');
            strncpy(name, b ? b + 1 : path, 31); name[31] = 0;
            if (strchr(name, '.')) *strchr(name, '.') = 0;
            strlwr(name + (name[0] ? 1 : 0));
        }
        if (!InputBox(w, "Select a Title for the Program", "Type a name for the shortcut:", name, sizeof(name)) || !name[0]) break;
        strcpy(UserName_[NUser], name); strncpy(UserPath[NUser], path, 79); UserIcon[NUser] = -1; NUser++;
        StartUserSave(); StartUserLoad(); TbFill(w);
        break; }
    case 32: {          /* Remove */
        CTRL *l = FindCtrl(w, 30);
        int k = l->Value, i;
        char m[96];
        if (k < 0 || k >= NUser) break;
        sprintf(m, "Take \"%s\" off the Programs menu?\n\n(The program itself stays where it is.)", UserName_[k]);
        if (MessageBox(w, "Remove Shortcut", m, ICO_QUESTION, MB_YESNO) != ID_YES) break;
        for (i = k; i < NUser - 1; i++) { strcpy(UserName_[i], UserName_[i + 1]); strcpy(UserPath[i], UserPath[i + 1]); UserIcon[i] = UserIcon[i + 1]; }
        NUser--;
        StartUserSave(); StartUserLoad(); TbFill(w);
        break; }
    case 33: RecentClear(); MessageBox(w, "Taskbar Properties", "The Documents menu has been cleared.", ICO_INFO, MB_OK); break;
    case ID_OK: TbApply(); WinDestroy(w); break;
    case 3: TbApply(); break;
    case ID_CANCEL: Set = TbOld; TaskbarPlace(); WinDestroy(w); break;
    }
}
BOOL TbClose(WIN *w) { (void)w; Set = TbOld; TaskbarPlace(); return TRUE; }

void OpenTaskbarProps(void)
{
    WIN *w = WinCreate("Taskbar Properties", ICO_SETTINGS, 0, 0, 2 * FRAME + 380, 2 * FRAME + CAPTION + 344, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG);
    CTRL *c;
    if (!w) return;
    WinCenter(w);
    TbOld = Set;
    StartUserLoad();
    w->Command = TbCommand; w->Close = TbClose; w->CtrlDraw = TbCtrlDraw;
    CtrlPage = 0;
    c = AddCtrl(w, CT_TABS, 5, 8, 8, 364, 296, ""); c->Items = TbTabs; c->Count = 2;
    CtrlPage = 1;
    AddCtrl(w, CT_CUSTOM, 20, 24, 38, 332, 140, "");
    AddCtrl(w, CT_CHECK, 21, 24, 190, 320, 20, "Always on &top")->Value = Set.TaskOnTop;
    AddCtrl(w, CT_CHECK, 22, 24, 214, 320, 20, "A&uto hide")->Value = Set.TaskAutoHide;
    AddCtrl(w, CT_CHECK, 23, 24, 238, 320, 20, "Show &small icons in Start menu")->Value = Set.SmallStart;
    AddCtrl(w, CT_CHECK, 24, 24, 262, 320, 20, "Show &Clock")->Value = Set.ShowClock;
    CtrlPage = 2;
    AddCtrl(w, CT_GROUP, 0, 20, 34, 340, 176, "Customize Start Menu");
    AddCtrl(w, CT_LABEL, 0, 32, 54, 316, 30, "Your own programs on the Programs menu: add one, or take one off.");
    c = AddCtrl(w, CT_LIST, 30, 32, 88, 214, 112, ""); c->Value = 0;
    AddCtrl(w, CT_BUTTON, 31, 256, 88, 92, 23, "&Add...");
    AddCtrl(w, CT_BUTTON, 32, 256, 118, 92, 23, "&Remove...");
    AddCtrl(w, CT_GROUP, 0, 20, 218, 340, 76, "Documents Menu");
    AddCtrl(w, CT_LABEL, 0, 32, 238, 210, 44, "The documents you opened lately, on the Start menu.");
    AddCtrl(w, CT_BUTTON, 33, 256, 246, 92, 23, "&Clear");
    CtrlPage = 0;
    AddCtrl(w, CT_BUTTON, ID_OK, 132, 314, 76, 23, "OK")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, ID_CANCEL, 214, 314, 76, 23, "Cancel");
    AddCtrl(w, CT_BUTTON, 3, 296, 314, 76, 23, "&Apply");
    TbFill(w);
    TabsShow(w, 1);
    WinShow(w);
}

/* ------------------------------------------------------------------ System Monitor */
#define HIST 60
enum { SM_CPU, SM_MEM, SM_XMS, SM_PAINT, SM_CHARTS };
static const char *SmNames[SM_CHARTS] = { "Processor usage (%)", "Free memory for programs (KB)", "Free extended memory (KB)", "Screen updates a second" };
typedef struct {
    long Hist[SM_CHARTS][HIST];
    int N;
    long Max[SM_CHARTS];
    DWORD LastTick, LastSteps, LastPaints, BestRate;
    int View;           /* 0 line charts, 1 bar charts, 2 numbers */
} SYSMON;
#define SM(w) ((SYSMON FAR *)(w)->Data)

DWORD XmsFreeKB(void)
{
    union REGS r;
    struct SREGS s;
    void (__far *xms)(void);
    WORD kb = 0;
    r.x.ax = 0x4300; int86(0x2F, &r, &r);
    if (r.h.al != 0x80) return 0;
    segread(&s);
    r.x.ax = 0x4310; int86x(0x2F, &r, &r, &s);
    xms = (void (__far *)(void))MK_FP(s.es, r.x.bx);
    _asm {
        mov ah, 8
        call dword ptr xms
        mov kb, dx
    }
    return kb;
}

static void SmSample(WIN *w)
{
    SYSMON FAR *m = SM(w);
    DWORD t = Ticks(), dt = t - m->LastTick;
    long v[SM_CHARTS];
    int k;
    DWORD rate, paints;
    if (dt < 18) return;
    rate = (StepCount - m->LastSteps) * 18 / dt;            /* times round the loop a second: fewer when busy */
    paints = (PaintCount - m->LastPaints) * 18 / dt;
    m->LastTick = t; m->LastSteps = StepCount; m->LastPaints = PaintCount;
    if (rate > m->BestRate) m->BestRate = rate;
    v[SM_CPU] = m->BestRate ? 100 - (long)(rate * 100 / m->BestRate) : 0;
    if (v[SM_CPU] < 0) v[SM_CPU] = 0;
    v[SM_MEM] = (long)(FreeMemory() / 1024);
    v[SM_XMS] = (long)XmsFreeKB();
    v[SM_PAINT] = (long)paints;
    for (k = 0; k < SM_CHARTS; k++) {
        _fmemmove(&m->Hist[k][0], &m->Hist[k][1], (HIST - 1) * sizeof(long));
        m->Hist[k][HIST - 1] = v[k];
        if (k == SM_CPU) m->Max[k] = 100;
        else if (v[k] > m->Max[k]) { long s = 10; while (s < v[k]) s *= 2; m->Max[k] = s; }
    }
    if (m->N < HIST) m->N++;
    InvalidateWin(w);
}
void SmTimer(WIN *w) { SmSample(w); }

void SmPaint(WIN *w)
{
    SYSMON FAR *m = SM(w);
    RECT c = w->Client;
    int k, rows = SM_CHARTS, ph = (c.h - 4) / rows;
    FillRect(c.x, c.y, c.w, c.h, Sc.Face);
    for (k = 0; k < rows; k++) {
        RECT p = MkRect(c.x + 4, c.y + 4 + k * ph, c.w - 8, ph - 4), g = MkRect(p.x + 4, p.y + 18, p.w - 8, p.h - 22);
        char s[48];
        long now = m->Hist[k][HIST - 1], mx = MAX(m->Max[k], 1);
        int i;
        Bevel(p.x, p.y, p.w, p.h, FALSE);
        DrawText(&FontBold, p.x + 6, p.y + 3, SmNames[k], Sc.Text);
        sprintf(s, "%ld", now);
        DrawText(&FontUi, p.x + p.w - 8 - TextWidth(&FontUi, s), p.y + 3, s, Sc.Text);
        if (g.h < 6) continue;
        FillRect(g.x, g.y, g.w, g.h, C_BLACK);
        for (i = 1; i < 4; i++) HLine(g.x, g.y + g.h * i / 4, g.w, CUBE(0, 2, 0));
        if (m->View == 2) {         /* the number, big */
            DrawTextScaled(&FontBold, g.x + 8, g.y + (g.h - 2 * FontBold.Height) / 2, s, C_LIME, 2);
        } else if (m->View == 1) {  /* a bar for now */
            int bh = (int)((long)g.h * MIN(now, mx) / mx);
            FillRect(g.x + g.w / 2 - 20, g.y + g.h - bh, 40, bh, C_LIME);
        } else {                    /* the last minute, a line */
            int px = -1, py = 0;
            for (i = HIST - m->N; i < HIST; i++) {
                long v = MIN(m->Hist[k][i], mx);
                int x = g.x + (int)((long)(g.w - 1) * i / (HIST - 1)), y = g.y + g.h - 1 - (int)((long)(g.h - 1) * v / mx);
                if (px >= 0) Line(px, py, x, y, C_LIME);
                px = x; py = y;
            }
        }
        sprintf(s, "%ld", mx);
        DrawText(&FontUi, g.x + 2, g.y + 1, s, CUBE(0, 4, 0));
    }
}

static MENUITEM SmFile[] = { { "E&xit", 2001, -1 }, { NULL } };
static MENUITEM SmView[] = { { "&Line Charts", 2010, -1 }, { "&Bar Charts", 2011, -1 }, { "&Numeric Charts", 2012, -1 }, { NULL } };
static MENUITEM SmHelp[] = { { "&About System Monitor", 2020, -1 }, { NULL } };
static MENU SmMenu[] = { { "&File", SmFile }, { "&View", SmView }, { "&Help", SmHelp }, { NULL } };

void SmCommand(WIN *w, int Id)
{
    int k;
    if (Id == 2001) WinClose(w);
    if (Id >= 2010 && Id <= 2012) { SM(w)->View = Id - 2010; for (k = 0; k < 3; k++) SmView[k].Flags = k == Id - 2010 ? MF_RADIO : 0; InvalidateWin(w); }
    if (Id == 2020) OpenAbout(w, "System Monitor", ICO_SYSTEM);
}
void SmDestroy(WIN *w) { _ffree(w->Data); }

void OpenSysMon(void)
{
    WIN *w = WinCreate("System Monitor", ICO_SYSTEM, 40, 30, 380, 2 * FRAME + CAPTION + MENUH + 4 * 78 + 4, WS_NORMAL);
    SYSMON FAR *m;
    int k;
    if (!w) return;
    m = (SYSMON FAR *)_fmalloc(sizeof(SYSMON));
    if (!m) { free(w); MessageBox(NULL, "System Monitor", "There isn't enough memory to start System Monitor.", ICO_ERROR, MB_OK); return; }
    _fmemset(m, 0, sizeof(SYSMON));
    m->LastTick = Ticks(); m->LastSteps = StepCount; m->LastPaints = PaintCount;
    w->Data = m;
    w->Menu = SmMenu;
    for (k = 0; k < 3; k++) SmView[k].Flags = k == 0 ? MF_RADIO : 0;
    w->MinW = 240; w->MinH = 200;
    w->Paint = SmPaint; w->Timer = SmTimer; w->Command = SmCommand; w->Destroy = SmDestroy; w->Resized = InvalidateWin;
    WinShow(w);
}
