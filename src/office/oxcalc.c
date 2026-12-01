/*
 * oxcalc.c - Apex Calc (Apex Office 97 Extensions): a desk calculator with a paper tape, that works with
 * Apex Books. Select some numbers in a worksheet (or just the cell under a column of them), open Apex
 * Calc (Data, Apex Calc, or the Office Shortcut Bar): it takes them and works out their sum, average,
 * smallest, largest, count or product; Place in Books puts that in the cell below them - a formula, so it
 * keeps up when the numbers change (or the number, if you'd rather). What you work out on the keys can
 * go there too.
 */
#include "office/office.h"

static WIN *XcWin;
static char Disp[24] = "0";         /* the number showing */
static double Acc;                  /* the left-hand side so far */
static int Op;                      /* +, -, *, / pending (0 none) */
static BOOL Fresh = TRUE;           /* the next key starts a new number */
static double Mem;
#define TAPEN 9
static char Tape[TAPEN][40];
static const char *TapeItems[TAPEN];
static int NTape;
/* from Apex Books */
static double BkVals[60];
static int BkN, BkCells;
static char BkRange[16];
static WIN *BkWin;
static const char *Funcs[] = { "Sum", "Average", "Smallest", "Largest", "Count", "Product" };
static const char *FuncNames[] = { "SUM", "AVERAGE", "MIN", "MAX", "COUNT", NULL };     /* (Books has no PRODUCT: that one goes in as the number) */

static void Fmt(double v, char *Out)
{
    if (v != v || v > 1e15 || v < -1e15) { strcpy(Out, "Error"); return; }
    sprintf(Out, "%.10g", v);
}
static double DispVal(void) { return atof(Disp); }

static void TapeAdd(const char *s)
{
    int i;
    if (NTape == TAPEN) { for (i = 1; i < TAPEN; i++) strcpy(Tape[i - 1], Tape[i]); NTape--; }
    strncpy(Tape[NTape], s, 39); Tape[NTape][39] = 0;
    NTape++;
    for (i = 0; i < NTape; i++) TapeItems[i] = Tape[i];
    if (XcWin) { CTRL *c = FindCtrl(XcWin, 60); c->Items = TapeItems; c->Count = NTape; c->Value = NTape - 1; CtrlInvalidate(XcWin, c); }
}

static double Apply(double a, int op, double b)
{
    switch (op) { case '+': return a + b; case '-': return a - b; case '*': return a * b; case '/': return b == 0 ? 1e300 * 10 : a / b; }
    return b;
}

static void Show(void) { if (XcWin) { CTRL *c = FindCtrl(XcWin, 50); strcpy(c->Text, Disp); CtrlInvalidate(XcWin, c); } }

static void Key(int k)
{
    char t[48];
    if ((k >= '0' && k <= '9') || k == '.') {
        if (Fresh) { strcpy(Disp, "0"); Fresh = FALSE; }
        if (k == '.' && strchr(Disp, '.')) return;
        if (strlen(Disp) >= 16) return;
        if (!strcmp(Disp, "0") && k != '.') Disp[0] = 0;
        { int n = (int)strlen(Disp); Disp[n] = (char)k; Disp[n + 1] = 0; }
    } else if (k == '+' || k == '-' || k == '*' || k == '/') {
        if (Op && !Fresh) { Acc = Apply(Acc, Op, DispVal()); Fmt(Acc, Disp); } else if (!Op) Acc = DispVal();
        sprintf(t, "%s %c", Disp, k); TapeAdd(t);
        Op = k; Fresh = TRUE;
    } else if (k == '=' || k == 13) {
        if (Op) {
            double b = DispVal(), r = Apply(Acc, Op, b);
            sprintf(t, "%s =", Disp); TapeAdd(t);
            Fmt(r, Disp); sprintf(t, "  %s", Disp); TapeAdd(t);
            Op = 0;
        }
        Fresh = TRUE;
    } else if (k == 'C') { strcpy(Disp, "0"); Acc = 0; Op = 0; Fresh = TRUE; TapeAdd("-----"); }
    else if (k == 'E') { strcpy(Disp, "0"); Fresh = TRUE; }
    else if (k == 'N') { if (strcmp(Disp, "0")) { if (Disp[0] == '-') memmove(Disp, Disp + 1, strlen(Disp)); else { memmove(Disp + 1, Disp, strlen(Disp) + 1); Disp[0] = '-'; } } }
    else if (k == '%') { Fmt(Op ? Acc * DispVal() / 100 : DispVal() / 100, Disp); Fresh = TRUE; }
    else if (k == 'B') { int n = (int)strlen(Disp); if (!Fresh && n > 1) Disp[n - 1] = 0; else strcpy(Disp, "0"); }
    else if (k == 'M') Mem += DispVal();
    else if (k == 'R') { Fmt(Mem, Disp); Fresh = TRUE; }
    Show();
}

/* the numbers chosen in Books, worked out by the function chosen */
static double BkAnswer(int f)
{
    double r = f == 2 ? 1e300 : f == 3 ? -1e300 : f == 5 ? 1 : 0;
    int i;
    for (i = 0; i < BkN; i++) {
        double v = BkVals[i];
        if (f == 0 || f == 1) r += v; else if (f == 2) { if (v < r) r = v; } else if (f == 3) { if (v > r) r = v; } else if (f == 5) r *= v;
    }
    if (f == 1) r = BkN ? r / BkN : 0;
    if (f == 4) r = BkN;
    if ((f == 2 || f == 3) && !BkN) r = 0;
    return r;
}

static void BkShow(WIN *w)
{
    CTRL *c = FindCtrl(w, 71);
    if (!BkWin || !WinExists(BkWin)) { BkWin = NULL; strcpy(c->Text, "Select numbers in Apex Books, then click Get Numbers."); }
    else if (!BkN) sprintf(c->Text, "No numbers in %s.", BkRange[0] ? BkRange : "the selection");
    else {
        char v[24];
        Fmt(BkAnswer(FindCtrl(w, 70)->Value), v);
        sprintf(c->Text, "%s of %s (%d number%s) = %s", Funcs[FindCtrl(w, 70)->Value], BkRange, BkN, BkN == 1 ? "" : "s", v);
    }
    CtrlInvalidate(w, c);
}

static void BkGet(WIN *w)
{
    BkWin = BooksTop();
    BkN = 0; BkRange[0] = 0;
    if (BkWin) BkN = BooksSelection(BkWin, BkVals, 60, BkRange, &BkCells);
    BkShow(w);
    if (BkN) { Fmt(BkAnswer(FindCtrl(w, 70)->Value), Disp); Fresh = TRUE; Show(); }
}

static void BkPlace(WIN *w, BOOL Typed)
{
    char src[40];
    int f = FindCtrl(w, 70)->Value;
    if (!BkWin || !WinExists(BkWin)) BkWin = BooksTop();
    if (!BkWin) { MessageBox(w, "Apex Calc", "Open a workbook in Apex Books first.", ICO_INFO, MB_OK); return; }
    if (!Typed && BkN && FuncNames[f] && !FindCtrl(w, 72)->Value) sprintf(src, "=%s(%s)", FuncNames[f], BkRange);    /* a formula: it keeps up */
    else Fmt(Typed || !BkN ? DispVal() : BkAnswer(f), src);
    if (!BooksPlace(BkWin, src)) MessageBox(w, "Apex Calc", "There's no room below the selection.", ICO_WARN, MB_OK);
    else { char t[48]; sprintf(t, "-> Books: %s", src); TapeAdd(t); }
}

static const char *const KeyText[] = { "MC", "7", "8", "9", "/", "C", "MR", "4", "5", "6", "*", "CE", "M+", "1", "2", "3", "-", "%", "+/-", "0", ".", "=", "+", "<-" };
static const char KeyCode[] = { 'Z', '7', '8', '9', '/', 'C', 'R', '4', '5', '6', '*', 'E', 'M', '1', '2', '3', '-', '%', 'N', '0', '.', '=', '+', 'B' };

void XcCommand(WIN *w, int Id)
{
    if (Id >= 100 && Id < 124) { int k = KeyCode[Id - 100]; if (k == 'Z') Mem = 0; else Key(k); return; }
    switch (Id) {
    case 70: BkShow(w); if (BkN) { Fmt(BkAnswer(FindCtrl(w, 70)->Value), Disp); Fresh = TRUE; Show(); } break;
    case 73: BkGet(w); break;
    case 74: BkPlace(w, FALSE); break;
    case 75: BkPlace(w, TRUE); break;
    case 80: WinClose(w); break;
    case 81: OfficeAbout(w, "Apex Calc", ICO_XCALC); break;
    case 82: if (Clipboard) _ffree(Clipboard); Clipboard = (char FAR *)OAlloc((unsigned)strlen(Disp) + 1); if (Clipboard) { _fstrcpy(Clipboard, Disp); ClipLen = (unsigned)strlen(Disp); } break;
    }
}

BOOL XcKey(WIN *w, int k)
{
    BYTE ch = (BYTE)(k & 0xFF);
    (void)w;
    if (strchr("0123456789.+-*/=%", ch) && ch) { Key(ch); return TRUE; }
    if (k == K_ENTER) { Key('='); return TRUE; }
    if (k == K_BACK) { Key('B'); return TRUE; }
    if (k == K_ESC) { Key('C'); return TRUE; }
    if (k == K_DEL) { Key('E'); return TRUE; }
    return FALSE;
}

void XcPaint(WIN *w) { FillRect(w->Client.x, w->Client.y, w->Client.w, w->Client.h, Sc.Face); }
void XcDestroy(WIN *w) { (void)w; XcWin = NULL; }

static MENUITEM XcEdit[] = { { "&Copy\tCtrl+C", 82, -1 }, { "-" }, { "&Close", 80, -1 }, { NULL } };
static MENUITEM XcHelp[] = { { "&About Apex Calc", 81, -1 }, { NULL } };
static MENU XcMenu[] = { { "&Edit", XcEdit }, { "&Help", XcHelp }, { NULL } };

void OpenXCalc(void)
{
    WIN *w;
    CTRL *c;
    int i;
    if (XcWin) { WinActivate(XcWin); BkGet(XcWin); return; }
    w = WinCreate("Apex Calc", ICO_XCALC, ScreenW - 420, 60, 2 * FRAME + 400, 2 * FRAME + CAPTION + MENUH + 330, WS_CAPTION | WS_MINBOX | WS_CLOSEBOX);
    if (!w) return;
    XcWin = w;
    w->Menu = XcMenu;
    w->Paint = XcPaint; w->Command = XcCommand; w->Key = XcKey; w->Destroy = XcDestroy;
    WinLayout(w);
    c = AddCtrl(w, CT_LABEL, 50, 10, 10, 220, 30, Disp); c->Flags |= CF_SUNKEN | CF_RIGHT | CF_BOLD;
    for (i = 0; i < 24; i++) {
        c = AddCtrl(w, CT_BUTTON, 100 + i, 10 + (i % 6) * 37, 50 + (i / 6) * 32, 34, 28, KeyText[i]);
    }
    AddCtrl(w, CT_LABEL, 0, 240, 10, 150, 16, "Tape:");
    c = AddCtrl(w, CT_LIST, 60, 240, 28, 150, 148, ""); c->Value = -1;
    AddCtrl(w, CT_GROUP, 0, 8, 186, 384, 136, "With Apex Books");
    AddCtrl(w, CT_LABEL, 0, 20, 210, 60, 16, "&Work out:");
    c = AddCtrl(w, CT_COMBO, 70, 86, 206, 120, 22, ""); c->Items = Funcs; c->Count = 6; c->Value = 0;
    AddCtrl(w, CT_BUTTON, 73, 216, 205, 164, 24, "&Get Numbers");
    c = AddCtrl(w, CT_LABEL, 71, 20, 238, 360, 30, ""); c->Flags |= CF_SUNKEN;
    AddCtrl(w, CT_CHECK, 72, 20, 274, 180, 18, "Place the &number, not a formula");
    AddCtrl(w, CT_BUTTON, 74, 20, 294, 176, 24, "&Place Below the Numbers");
    AddCtrl(w, CT_BUTTON, 75, 204, 294, 176, 24, "Place &What's Showing");
    for (i = 0; i < NTape; i++) TapeItems[i] = Tape[i];
    FindCtrl(w, 60)->Items = TapeItems; FindCtrl(w, 60)->Count = NTape;
    WinShow(w);
    BkGet(w);
}
