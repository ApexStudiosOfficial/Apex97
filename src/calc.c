/*
 * calc.c - Calculator (Standard) and Minesweeper.
 */
#include "apps.h"
#include <math.h>
#include <ctype.h>

/* ================================================================== Calculator */
typedef struct {
    char Disp[32];
    double Acc, Mem;
    char Op;                /* the pending + - * / (0 none) */
    BOOL Fresh;             /* the next digit starts a new number */
    BOOL Error;
} CALC;
#define C(w) ((CALC *)(w)->Data)

static const char *Keys[] = {
    "MC", "7", "8", "9", "/", "sqrt",
    "MR", "4", "5", "6", "*", "%",
    "MS", "1", "2", "3", "-", "1/x",
    "M+", "0", "+/-", ".", "+", "=",
};

static void Show(WIN *w, double v)
{
    CALC *c = C(w);
    if (v != v || v > 1e15 || v < -1e15) { strcpy(c->Disp, "Overflow."); c->Error = TRUE; }
    else {
        sprintf(c->Disp, "%.12g", v);
        if (!strchr(c->Disp, '.') && !strchr(c->Disp, 'e')) strcat(c->Disp, ".");
    }
    CtrlSetText(w, 50, c->Disp);
}

static double Value(WIN *w) { return atof(C(w)->Disp); }

static void Apply(WIN *w)
{
    CALC *c = C(w);
    double v = Value(w);
    switch (c->Op) {
    case '+': c->Acc += v; break;
    case '-': c->Acc -= v; break;
    case '*': c->Acc *= v; break;
    case '/': if (v == 0) { strcpy(c->Disp, "Cannot divide by zero."); c->Error = TRUE; c->Op = 0; CtrlSetText(w, 50, c->Disp); return; } c->Acc /= v; break;
    default: c->Acc = v;
    }
    c->Op = 0;
    Show(w, c->Acc);
}

static void Press(WIN *w, const char *k)
{
    CALC *c = C(w);
    if (c->Error && strcmp(k, "C") && strcmp(k, "CE")) return;
    if (isdigit((BYTE)k[0]) || !strcmp(k, ".")) {
        /* what's been typed, shown with a point at the end until it has one of its own */
        static char typed[20];
        if (c->Fresh) { typed[0] = 0; c->Fresh = FALSE; }
        if (k[0] == '.') { if (!strchr(typed, '.') && strlen(typed) < 18) strcat(typed, typed[0] ? "." : "0."); }
        else if (strlen(typed) < 16) { if (!strcmp(typed, "0")) typed[0] = 0; strcat(typed, k); }
        if (!typed[0]) strcpy(c->Disp, "0.");
        else if (strchr(typed, '.')) strcpy(c->Disp, typed);
        else sprintf(c->Disp, "%s.", typed);
        CtrlSetText(w, 50, c->Disp);
        return;
    }
    if (!strcmp(k, "+") || !strcmp(k, "-") || !strcmp(k, "*") || !strcmp(k, "/")) {
        if (!c->Fresh) Apply(w); else if (!c->Op) c->Acc = Value(w);
        c->Op = k[0]; c->Fresh = TRUE;
        return;
    }
    if (!strcmp(k, "=")) { Apply(w); c->Fresh = TRUE; return; }
    if (!strcmp(k, "C")) { c->Acc = 0; c->Op = 0; c->Error = FALSE; strcpy(c->Disp, "0."); c->Fresh = TRUE; CtrlSetText(w, 50, c->Disp); return; }
    if (!strcmp(k, "CE")) { c->Error = FALSE; strcpy(c->Disp, "0."); c->Fresh = TRUE; CtrlSetText(w, 50, c->Disp); return; }
    if (!strcmp(k, "Back")) {
        size_t n = strlen(c->Disp);
        if (c->Fresh || n < 2) return;
        if (c->Disp[n - 1] == '.') { c->Disp[n - 2] = 0; strcat(c->Disp, "."); }      /* "123." to "12." */
        else c->Disp[n - 1] = 0;
        if (!strcmp(c->Disp, ".")) strcpy(c->Disp, "0.");
        c->Fresh = TRUE;            /* (typing goes on as a new number: simpler, and safe) */
        CtrlSetText(w, 50, c->Disp);
        return;
    }
    if (!strcmp(k, "+/-")) { Show(w, -Value(w)); return; }
    if (!strcmp(k, "sqrt")) { double v = Value(w); if (v < 0) { strcpy(c->Disp, "Invalid input for function."); c->Error = TRUE; CtrlSetText(w, 50, c->Disp); } else Show(w, sqrt(v)); c->Fresh = TRUE; return; }
    if (!strcmp(k, "1/x")) { double v = Value(w); if (v == 0) { strcpy(c->Disp, "Cannot divide by zero."); c->Error = TRUE; CtrlSetText(w, 50, c->Disp); } else Show(w, 1 / v); c->Fresh = TRUE; return; }
    if (!strcmp(k, "%")) { Show(w, c->Acc * Value(w) / 100); c->Fresh = TRUE; return; }
    if (!strcmp(k, "MC")) { c->Mem = 0; CtrlSetText(w, 51, ""); return; }
    if (!strcmp(k, "MR")) { Show(w, c->Mem); c->Fresh = TRUE; return; }
    if (!strcmp(k, "MS")) { c->Mem = Value(w); CtrlSetText(w, 51, c->Mem ? "M" : ""); c->Fresh = TRUE; return; }
    if (!strcmp(k, "M+")) { c->Mem += Value(w); CtrlSetText(w, 51, c->Mem ? "M" : ""); c->Fresh = TRUE; return; }
}

static void CalcCommand(WIN *w, int Id)
{
    if (Id >= 100 && Id < 124) Press(w, Keys[Id - 100]);
    if (Id == 130) Press(w, "Back");
    if (Id == 131) Press(w, "CE");
    if (Id == 132) Press(w, "C");
    if (Id == 140) OpenAbout(w, "Calculator", ICO_CALC);
    if (Id == 141) {
        char t[32];
        strcpy(t, C(w)->Disp);
        if (Clipboard) _ffree(Clipboard);
        Clipboard = (char FAR *)_fmalloc(strlen(t) + 1);
        if (Clipboard) { _fstrcpy(Clipboard, t); ClipLen = strlen(t); }
    }
}

static BOOL CalcKey(WIN *w, int k)
{
    BYTE ch = (BYTE)(k & 0xFF);
    char s[2] = { 0, 0 };
    if (isdigit(ch) || ch == '.' || ch == '+' || ch == '-' || ch == '*' || ch == '/') { s[0] = (char)ch; Press(w, s); return TRUE; }
    if (ch == '=' || k == K_ENTER) { Press(w, "="); return TRUE; }
    if (k == K_ESC) { Press(w, "C"); return TRUE; }
    if (k == K_BACK) { Press(w, "Back"); return TRUE; }
    if (k == K_DEL) { Press(w, "CE"); return TRUE; }
    if (ch == 3) { CalcCommand(w, 141); return TRUE; }
    return FALSE;
}

static MENUITEM CalcEdit[] = { { "&Copy\tCtrl+C", 141, -1 }, { NULL } };
static MENUITEM CalcHelp[] = { { "&About Calculator", 140, -1 }, { NULL } };
static MENU CalcMenu[] = { { "&Edit", CalcEdit }, { "&Help", CalcHelp }, { NULL } };

void OpenCalc(void)
{
    WIN *w = WinCreate("Calculator", ICO_CALC, 180, 80, 2 * FRAME + 252, 2 * FRAME + CAPTION + MENUH + 216, WS_CAPTION | WS_CLOSEBOX | WS_MINBOX | WS_DIALOG);
    CALC *c;
    int i;
    CTRL *d;
    if (!w) return;
    c = (CALC *)calloc(1, sizeof(CALC));
    if (!c) { free(w); return; }
    w->Data = c;
    w->Menu = CalcMenu;
    WinLayout(w);
    strcpy(c->Disp, "0.");
    c->Fresh = TRUE;
    w->Command = CalcCommand; w->Key = CalcKey;
    d = AddCtrl(w, CT_LABEL, 50, 10, 8, 232, 24, "0."); d->Flags |= CF_SUNKEN | CF_RIGHT;
    d = AddCtrl(w, CT_LABEL, 51, 12, 42, 28, 26, ""); d->Flags |= CF_SUNKEN | CF_CENTER;
    AddCtrl(w, CT_BUTTON, 130, 52, 42, 60, 26, "Back");
    AddCtrl(w, CT_BUTTON, 131, 116, 42, 60, 26, "CE");
    AddCtrl(w, CT_BUTTON, 132, 180, 42, 60, 26, "C");
    for (i = 0; i < 24; i++) {
        int col = i % 6, row = i / 6;
        int x = col == 0 ? 12 : 52 + (col - 1) * 38;
        if (col == 0) x = 12;
        AddCtrl(w, CT_BUTTON, 100 + i, x, 78 + row * 32, col == 0 ? 34 : 34, 28, Keys[i]);
    }
    w->Focus = -1;
    WinShow(w);
}

/* ================================================================== Minesweeper */
typedef struct {
    int W, H, Mines, Level;
    BYTE Cell[30 * 24];         /* bit 0-3: mines around; 16 mine; 32 open; 64 flag */
    int Open, Flags, Time;
    DWORD Start;
    int State;                  /* 0 ready, 1 playing, 2 won, 3 lost */
    BOOL Pressing;
    int PressX, PressY;
} MINES;
#define M(w) ((MINES *)(w)->Data)
#define MCELL 16

static RECT FaceRect(WIN *w) { return MkRect(w->Client.x + w->Client.w / 2 - 13, w->Client.y + 14, 26, 26); }
static RECT Field(WIN *w) { return MkRect(w->Client.x + 12, w->Client.y + 54, M(w)->W * MCELL, M(w)->H * MCELL); }

static void Seg(int x, int y, int n)
{
    /* one digit on a red seven-segment display */
    static const BYTE segs[11] = { 0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F, 0x40 };
    BYTE s = segs[n < 0 ? 10 : n];
    BYTE on = C_RED, off = C_MAROON;
    FillRect(x, y, 13, 23, C_BLACK);
    FillRect(x + 2, y + 1, 9, 2, s & 1 ? on : off);
    FillRect(x + 10, y + 2, 2, 9, s & 2 ? on : off);
    FillRect(x + 10, y + 12, 2, 9, s & 4 ? on : off);
    FillRect(x + 2, y + 20, 9, 2, s & 8 ? on : off);
    FillRect(x + 1, y + 12, 2, 9, s & 16 ? on : off);
    FillRect(x + 1, y + 2, 2, 9, s & 32 ? on : off);
    FillRect(x + 2, y + 10, 9, 2, s & 64 ? on : off);
}

static void Counter(int x, int y, int v)
{
    if (v > 999) v = 999;
    if (v < -99) v = -99;
    Bevel1(x - 1, y - 1, 41, 25, TRUE);
    if (v < 0) { Seg(x, y, -1); v = -v; Seg(x + 13, y, v / 10); Seg(x + 26, y, v % 10); }
    else { Seg(x, y, v / 100); Seg(x + 13, y, v / 10 % 10); Seg(x + 26, y, v % 10); }
}

static void Smiley(RECT r, int Mood, BOOL Down)
{
    int cx = r.x + 13 + Down, cy = r.y + 13 + Down;
    FillRect(r.x, r.y, r.w, r.h, Sc.Face);
    Bevel(r.x, r.y, r.w, r.h, Down);
    Ellipse(cx - 8, cy - 8, 17, 17, C_YELLOW, TRUE);
    Ellipse(cx - 8, cy - 8, 17, 17, C_BLACK, FALSE);
    if (Mood == 3) {    /* lost: X eyes */
        Line(cx - 5, cy - 4, cx - 3, cy - 2, C_BLACK); Line(cx - 3, cy - 4, cx - 5, cy - 2, C_BLACK);
        Line(cx + 3, cy - 4, cx + 5, cy - 2, C_BLACK); Line(cx + 5, cy - 4, cx + 3, cy - 2, C_BLACK);
        HLine(cx - 3, cy + 4, 7, C_BLACK); PutPixel(cx - 4, cy + 5, C_BLACK); PutPixel(cx + 4, cy + 5, C_BLACK);
    } else if (Mood == 2) {     /* won: sunglasses */
        HLine(cx - 7, cy - 3, 15, C_BLACK); FillRect(cx - 6, cy - 3, 5, 3, C_BLACK); FillRect(cx + 2, cy - 3, 5, 3, C_BLACK);
        HLine(cx - 3, cy + 4, 7, C_BLACK); PutPixel(cx - 4, cy + 3, C_BLACK); PutPixel(cx + 4, cy + 3, C_BLACK);
    } else {
        FillRect(cx - 4, cy - 4, 2, 2, C_BLACK); FillRect(cx + 3, cy - 4, 2, 2, C_BLACK);
        if (Mood == 4) Ellipse(cx - 2, cy + 2, 5, 5, C_BLACK, FALSE);       /* oh! */
        else { HLine(cx - 3, cy + 4, 7, C_BLACK); PutPixel(cx - 4, cy + 3, C_BLACK); PutPixel(cx + 4, cy + 3, C_BLACK); }
    }
}

static void DrawCell(WIN *w, int i, int j)
{
    MINES *m = M(w);
    RECT f = Field(w);
    int x = f.x + i * MCELL, y = f.y + j * MCELL;
    BYTE c = m->Cell[j * m->W + i];
    static const BYTE numc[9] = { 0, C_BLUE, C_GREEN, C_RED, C_NAVY, C_MAROON, C_TEAL, C_BLACK, C_GREY };
    BOOL pressed = m->Pressing && m->PressX == i && m->PressY == j && !(c & 64);
    if (c & 32 || pressed) {
        FillRect(x, y, MCELL, MCELL, (c & 16) && m->State == 3 && (c & 128) ? C_RED : Sc.Face);
        HLine(x, y, MCELL, Sc.Shadow); VLine(x, y, MCELL, Sc.Shadow);
        if (c & 16) {
            Ellipse(x + 3, y + 3, 11, 11, C_BLACK, TRUE);
            HLine(x + 1, y + 8, 15, C_BLACK); VLine(x + 8, y + 1, 15, C_BLACK);
            FillRect(x + 5, y + 5, 2, 2, C_WHITE);
        } else if (c & 15) {
            char s[2];
            s[0] = (char)('0' + (c & 15)); s[1] = 0;
            DrawText(&FontBold, x + 5, y + 2, s, numc[c & 15]);
        }
    } else {
        FillRect(x, y, MCELL, MCELL, Sc.Face);
        Bevel(x, y, MCELL, MCELL, FALSE);
        if (c & 64) {       /* a flag */
            FillRect(x + 5, y + 3, 5, 5, C_RED); VLine(x + 9, y + 3, 9, C_BLACK);
            HLine(x + 6, y + 11, 6, C_BLACK); HLine(x + 4, y + 12, 10, C_BLACK);
            if (m->State == 3 && !(c & 16)) { Line(x + 2, y + 2, x + 13, y + 13, C_RED); Line(x + 13, y + 2, x + 2, y + 13, C_RED); }
        } else if (m->State == 3 && (c & 16)) {
            Ellipse(x + 3, y + 3, 11, 11, C_BLACK, TRUE);
        }
    }
}

static void MinesPaint(WIN *w)
{
    MINES *m = M(w);
    RECT c = w->Client, f = Field(w);
    int i, j;
    FillRect(c.x, c.y, c.w, c.h, Sc.Face);
    Bevel(c.x, c.y, c.w, c.h, FALSE);
    Bevel(c.x + 8, c.y + 8, c.w - 16, 38, TRUE);
    Counter(c.x + 16, c.y + 15, m->Mines - m->Flags);
    Counter(c.x + c.w - 56, c.y + 15, m->Time);
    Smiley(FaceRect(w), m->Pressing ? 4 : m->State, FALSE);
    Bevel(f.x - 3, f.y - 3, f.w + 6, f.h + 6, TRUE);
    for (j = 0; j < m->H; j++) for (i = 0; i < m->W; i++) {
        RECT r = MkRect(f.x + i * MCELL, f.y + j * MCELL, MCELL, MCELL);
        if (RectOverlap(&r, &Clip)) DrawCell(w, i, j);
    }
}

static void NewGame(WIN *w, int Level)
{
    MINES *m = M(w);
    static const int lw[3] = { 9, 16, 30 }, lh[3] = { 9, 16, 16 }, lm[3] = { 10, 40, 99 };
    int ww, hh;
    m->Level = Level; m->W = lw[Level]; m->H = lh[Level]; m->Mines = lm[Level];
    memset(m->Cell, 0, sizeof(m->Cell));
    m->Open = m->Flags = m->Time = 0; m->State = 0; m->Pressing = FALSE;
    ww = m->W * MCELL + 24 + 2 * FRAME; hh = m->H * MCELL + 66 + 2 * FRAME + CAPTION + MENUH;
    if (w->R.w != ww || w->R.h != hh) { w->MinW = ww; w->MinH = hh; WinMove(w, w->R.x, w->R.y, ww, hh); }
    else Invalidate(w->Client);
}

static void Lay(WIN *w, int sx, int sy)
{
    MINES *m = M(w);
    int k = 0, i, j;
    srand((unsigned)Ticks());
    while (k < m->Mines) {
        int x = rand() % m->W, y = rand() % m->H;
        if ((m->Cell[y * m->W + x] & 16) || (abs(x - sx) <= 1 && abs(y - sy) <= 1)) continue;
        m->Cell[y * m->W + x] |= 16; k++;
    }
    for (j = 0; j < m->H; j++) for (i = 0; i < m->W; i++) {
        int n = 0, a, b;
        for (b = -1; b <= 1; b++) for (a = -1; a <= 1; a++) {
            int x = i + a, y = j + b;
            if (x >= 0 && y >= 0 && x < m->W && y < m->H && (m->Cell[y * m->W + x] & 16)) n++;
        }
        m->Cell[j * m->W + i] |= (BYTE)n;
    }
    m->State = 1; m->Start = Ticks();
}

static void Reveal(WIN *w, int x, int y)
{
    MINES *m = M(w);
    static int stack[30 * 24][2];
    int sp = 0;
    stack[sp][0] = x; stack[sp][1] = y; sp++;
    while (sp > 0) {
        BYTE *c;
        sp--;
        x = stack[sp][0]; y = stack[sp][1];
        c = &m->Cell[y * m->W + x];
        if (*c & (32 | 64)) continue;
        *c |= 32;
        m->Open++;
        if (*c & 16) {
            *c |= 128;
            m->State = 3;
            SoundPlay(SND_CRITICAL);
            Invalidate(w->Client);
            return;
        }
        if ((*c & 15) == 0) {
            int a, b;
            for (b = -1; b <= 1; b++) for (a = -1; a <= 1; a++) {
                int nx = x + a, ny = y + b;
                if (nx >= 0 && ny >= 0 && nx < m->W && ny < m->H && !(m->Cell[ny * m->W + nx] & 32) && sp < 30 * 24) { stack[sp][0] = nx; stack[sp][1] = ny; sp++; }
            }
        }
    }
    if (m->Open == m->W * m->H - m->Mines) {
        int i;
        m->State = 2;
        for (i = 0; i < m->W * m->H; i++) if (m->Cell[i] & 16) m->Cell[i] |= 64;
        m->Flags = m->Mines;
        SoundPlay(SND_NOTIFY);
    }
    Invalidate(w->Client);
}

static void MinesMouse(WIN *w, int Ev, int x, int y)
{
    MINES *m = M(w);
    RECT f = Field(w), face = FaceRect(w);
    int sx = x + w->Client.x, sy = y + w->Client.y, i = (sx - f.x) / MCELL, j = (sy - f.y) / MCELL;
    BOOL in = RectHit(&f, sx, sy);
    if (Ev == M_DOWN && RectHit(&face, sx, sy)) { NewGame(w, m->Level); return; }
    if (m->State >= 2) return;
    if (Ev == M_RDOWN && in) {
        BYTE *c = &m->Cell[j * m->W + i];
        if (*c & 32) return;
        *c ^= 64;
        m->Flags += (*c & 64) ? 1 : -1;
        Invalidate(MkRect(f.x + i * MCELL, f.y + j * MCELL, MCELL, MCELL));
        InvalidateClient(w, 0, 0, w->Client.w, 50);
        return;
    }
    if ((Ev == M_DOWN || Ev == M_DBL || Ev == M_DRAG) && in) {
        if (!m->Pressing || m->PressX != i || m->PressY != j) {
            if (m->Pressing) Invalidate(MkRect(f.x + m->PressX * MCELL, f.y + m->PressY * MCELL, MCELL, MCELL));
            m->Pressing = TRUE; m->PressX = i; m->PressY = j;
            Invalidate(MkRect(f.x + i * MCELL, f.y + j * MCELL, MCELL, MCELL));
            Invalidate(face);
        }
        return;
    }
    if (Ev == M_UP) {
        BOOL was = m->Pressing;
        m->Pressing = FALSE;
        Invalidate(face);
        if (!was || !in) { Invalidate(w->Client); return; }
        if (m->State == 0) Lay(w, i, j);
        Reveal(w, i, j);
    }
}

static void MinesTimer(WIN *w)
{
    MINES *m = M(w);
    if (m->State == 1) {
        int t = (int)((Ticks() - m->Start) * 10 / 182) + 1;
        if (t != m->Time && t <= 999) { m->Time = t; InvalidateClient(w, w->Client.w - 60, 10, 50, 30); }
    }
}

static MENUITEM MinesGame[] = { { "&New\tF2", 200, -1 }, { "-", 0, -1 }, { "&Beginner", 201, -1, NULL, MF_CHECK }, { "&Intermediate", 202, -1 },
    { "&Expert", 203, -1 }, { "-", 0, -1 }, { "E&xit", 204, -1 }, { NULL } };
static MENUITEM MinesHelp[] = { { "&How to Play", 206, -1 }, { "-", 0, -1 }, { "&About Minesweeper", 205, -1 }, { NULL } };
static MENU MinesMenu[] = { { "&Game", MinesGame }, { "&Help", MinesHelp }, { NULL } };

static void MinesCommand(WIN *w, int Id)
{
    int i;
    if (Id == 200) NewGame(w, M(w)->Level);
    if (Id >= 201 && Id <= 203) { for (i = 0; i < 3; i++) MinesGame[2 + i].Flags = i == Id - 201 ? MF_CHECK : 0; NewGame(w, Id - 201); }
    if (Id == 204) WinClose(w);
    if (Id == 205) OpenAbout(w, "Minesweeper", ICO_MINES);
    if (Id == 206) MessageBox(w, "How to Play", "Find the mines without stepping on one.\n\nClick a square to open it. A number tells how many\nmines touch that square. Right-click to put a flag\nwhere you think a mine is. Open every square without\na mine to win.", ICO_MINES, MB_OK);
}

static BOOL MinesKey(WIN *w, int k) { if (k == K_F2) { NewGame(w, M(w)->Level); return TRUE; } return FALSE; }

void OpenMines(void)
{
    WIN *w = WinCreate("Minesweeper", ICO_MINES, 200, 60, 200, 200, WS_CAPTION | WS_CLOSEBOX | WS_MINBOX | WS_DIALOG);
    if (!w) return;
    w->Data = calloc(1, sizeof(MINES));
    if (!w->Data) { free(w); return; }
    w->Menu = MinesMenu;
    w->Paint = MinesPaint; w->Mouse = MinesMouse; w->Timer = MinesTimer; w->Command = MinesCommand; w->Key = MinesKey;
    WinLayout(w);
    NewGame(w, 0);
    WinShow(w);
}
