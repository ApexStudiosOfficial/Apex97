/*
 * cash.c - Apex Cash: your money, account by account. Checking, savings, credit cards and cash; each
 * account's register of payments and deposits with a running balance; categories, transfers between
 * accounts, bills that come round again (and a word when they're due), a monthly budget, and reports
 * drawn as charts - where the money goes, what came in against what went out, the budget against
 * what was spent. Everything is kept in the user's own file in the program's folder (<user>.ACS),
 * and the register can go to Apex Books as a .CSV.
 */
#include "progs/xapp.h"
#include <ctype.h>
#include <dos.h>
#include <math.h>

/* ------------------------------------------------------------------ the money */
#define MAXACCT 12
#define MAXTR   800
#define MAXCAT  40
#define MAXBILL 30
#define CAT_TRANSFER (-2)
#define CAT_NONE (-1)

typedef struct { char Name[24]; int Kind; long Opening; } ACCT;     /* Kind: 0 checking, 1 savings, 2 credit card, 3 cash */
typedef struct {
    int Y; BYTE M, D;
    signed char Acct, Cat, Other;   /* Other: a transfer's other account */
    BYTE Cleared;
    WORD Id, Link;                  /* Link: a transfer's other half */
    long Amount;                    /* cents: + in, - out */
    char Payee[28], Memo[28];
} TRANS;
typedef struct { char Name[24]; BYTE Income; long Budget; } CAT;
typedef struct { char Payee[28]; long Amount; signed char Cat, Acct; int Y; BYTE M, D; BYTE Every; } BILL;   /* Amount: + in, - out */

static ACCT Acct[MAXACCT];
static int NAcct;
static TRANS FAR *Tr;
static int NTr;
static WORD NextId = 1;
static CAT Cat[MAXCAT];
static int NCat;
static BILL Bill[MAXBILL];
static int NBill;
static BOOL Dirty;
static char DataPath[100];

static const char *KindNames[] = { "Checking", "Savings", "Credit Card", "Cash" };
static const char *EveryNames[] = { "Just once", "Every week", "Every month", "Every 3 months", "Every year" };

static const char *DefaultCats[] = {
    "+Salary", "+Interest", "+Gifts Received", "+Other Income",
    "Groceries", "Rent or Mortgage", "Utilities", "Telephone", "Car", "Fuel", "Dining Out", "Entertainment",
    "Clothing", "Medical", "Insurance", "Education", "Gifts Given", "Travel", "Household", "Taxes", "Charity",
    "Pets", "Hobbies", "Other Spending", NULL };

/* ------------------------------------------------------------------ figures */
static void Money(char *Out, long c)
{
    char t[24], *p = t + sizeof(t) - 1;
    unsigned long v = c < 0 ? (unsigned long)(-c) : (unsigned long)c;
    int n = 0;
    *p = 0;
    *--p = (char)('0' + v % 10); v /= 10;
    *--p = (char)('0' + v % 10); v /= 10;
    *--p = '.';
    do { if (n && n % 3 == 0) *--p = ','; *--p = (char)('0' + v % 10); v /= 10; n++; } while (v);
    *--p = '$';
    if (c < 0) *--p = '-';
    strcpy(Out, p);
}

static BOOL ParseMoney(const char *s, long *Out)
{
    long whole = 0, cents = 0;
    int dec = -1;
    BOOL neg = FALSE, any = FALSE;
    for (; *s; s++) {
        if (*s == '-' || *s == '(') neg = TRUE;
        else if (*s == '.') { if (dec >= 0) return FALSE; dec = 0; }
        else if (isdigit((BYTE)*s)) {
            any = TRUE;
            if (dec < 0) { whole = whole * 10 + (*s - '0'); if (whole > 9999999L) return FALSE; }
            else if (dec < 2) { cents = cents * 10 + (*s - '0'); dec++; }
        } else if (*s != '$' && *s != ',' && *s != ' ' && *s != ')') return FALSE;
    }
    if (!any) return FALSE;
    if (dec == 1) cents *= 10;
    *Out = (whole * 100 + cents) * (neg ? -1 : 1);
    return TRUE;
}

static long DayNum(int y, int m, int d)     /* days since 1/1/1900, for comparing and adding */
{
    static const int cum[] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
    long n = (long)(y - 1900) * 365 + (y - 1901) / 4 + cum[m - 1] + d;
    if (m > 2 && y % 4 == 0 && (y % 100 || y % 400 == 0)) n++;
    return n;
}
static int DaysIn(int y, int m) { static const int dm[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 }; return m == 2 && y % 4 == 0 && (y % 100 || y % 400 == 0) ? 29 : dm[m - 1]; }
static void Today(int *y, int *m, int *d) { struct dosdate_t t; _dos_getdate(&t); *y = t.year; *m = t.month; *d = t.day; }
static BOOL ParseDate(const char *s, int *y, int *m, int *d)
{
    int a, b, c;
    if (sscanf(s, "%d/%d/%d", &a, &b, &c) != 3) return FALSE;
    if (c < 100) c += 2000;
    if (a < 1 || a > 12 || c < 1980 || c > 2099 || b < 1 || b > DaysIn(c, a)) return FALSE;
    *m = a; *d = b; *y = c;
    return TRUE;
}
static void DateText(char *Out, int y, int m, int d) { sprintf(Out, "%d/%d/%d", m, d, y); }
static void AddDays(int *y, int *m, int *d, int n)
{
    *d += n;
    while (*d > DaysIn(*y, *m)) { *d -= DaysIn(*y, *m); if (++*m > 12) { *m = 1; ++*y; } }
}
static void AddMonths(int *y, int *m, int *d, int n)
{
    *m += n;
    while (*m > 12) { *m -= 12; ++*y; }
    if (*d > DaysIn(*y, *m)) *d = DaysIn(*y, *m);
}

static const char *CatName(int c) { return c == CAT_TRANSFER ? "(Transfer)" : c >= 0 && c < NCat ? Cat[c].Name : ""; }

static long Balance(int a, BOOL ClearedOnly)
{
    long b = a >= 0 && a < NAcct ? Acct[a].Opening : 0;
    int i;
    for (i = 0; i < NTr; i++) if (Tr[i].Acct == a && (!ClearedOnly || Tr[i].Cleared)) b += Tr[i].Amount;
    return b;
}

/* ------------------------------------------------------------------ the file (<user>.ACS: lines) */
static void DefaultCategories(void)
{
    int i;
    NCat = 0;
    for (i = 0; DefaultCats[i] && NCat < MAXCAT; i++) {
        const char *n = DefaultCats[i];
        Cat[NCat].Income = n[0] == '+';
        strcpy(Cat[NCat].Name, n + (n[0] == '+'));
        Cat[NCat].Budget = 0;
        NCat++;
    }
}

static void Field(char **p, char *Out, int Len)
{
    char *e = strchr(*p, '|');
    int n;
    if (!e) e = *p + strlen(*p);
    n = MIN((int)(e - *p), Len - 1);
    memcpy(Out, *p, n); Out[n] = 0;
    *p = *e ? e + 1 : e;
}

static BOOL Load(void)
{
    FILE *f = fopen(DataPath, "r");
    char line[200];
    NAcct = NTr = NBill = 0;
    DefaultCategories();
    if (!f) return FALSE;
    NCat = 0;
    while (fgets(line, sizeof(line), f)) {
        char *p = line + 2, t[32];
        line[strcspn(line, "\r\n")] = 0;
        if (line[0] == 'A' && line[1] == ' ' && NAcct < MAXACCT) {
            ACCT *a = &Acct[NAcct];
            Field(&p, a->Name, sizeof(a->Name)); Field(&p, t, 8); a->Kind = atoi(t) & 3; Field(&p, t, 16); a->Opening = atol(t);
            NAcct++;
        } else if (line[0] == 'C' && line[1] == ' ' && NCat < MAXCAT) {
            CAT *c = &Cat[NCat];
            Field(&p, c->Name, sizeof(c->Name)); Field(&p, t, 8); c->Income = (BYTE)atoi(t); Field(&p, t, 16); c->Budget = atol(t);
            NCat++;
        } else if (line[0] == 'T' && line[1] == ' ' && NTr < MAXTR) {
            TRANS e;
            memset(&e, 0, sizeof(e));
            Field(&p, t, 16); { int y, m, d; if (sscanf(t, "%d-%d-%d", &y, &m, &d) == 3) { e.Y = y; e.M = (BYTE)m; e.D = (BYTE)d; } }
            Field(&p, t, 8); e.Acct = (signed char)atoi(t);
            Field(&p, t, 8); e.Cat = (signed char)atoi(t);
            Field(&p, t, 8); e.Other = (signed char)atoi(t);
            Field(&p, t, 8); e.Cleared = (BYTE)atoi(t);
            Field(&p, t, 8); e.Id = (WORD)atoi(t);
            Field(&p, t, 8); e.Link = (WORD)atoi(t);
            Field(&p, t, 16); e.Amount = atol(t);
            Field(&p, e.Payee, sizeof(e.Payee)); Field(&p, e.Memo, sizeof(e.Memo));
            if (e.Id >= NextId) NextId = e.Id + 1;
            if (e.Acct >= 0 && e.Acct < NAcct) _fmemcpy(&Tr[NTr++], &e, sizeof(e));
        } else if (line[0] == 'B' && line[1] == ' ' && NBill < MAXBILL) {
            BILL *b = &Bill[NBill];
            memset(b, 0, sizeof(*b));
            Field(&p, b->Payee, sizeof(b->Payee)); Field(&p, t, 16); b->Amount = atol(t);
            Field(&p, t, 8); b->Cat = (signed char)atoi(t); Field(&p, t, 8); b->Acct = (signed char)atoi(t);
            Field(&p, t, 16); { int y, m, d; if (sscanf(t, "%d-%d-%d", &y, &m, &d) == 3) { b->Y = y; b->M = (BYTE)m; b->D = (BYTE)d; } }
            Field(&p, t, 8); b->Every = (BYTE)atoi(t);
            NBill++;
        }
    }
    fclose(f);
    if (!NCat) DefaultCategories();
    return TRUE;
}

static BOOL Save(void)
{
    FILE *f = fopen(DataPath, "w");
    int i;
    if (!f) return FALSE;
    fprintf(f, "; Apex Cash - %s's accounts\n", UserName[0] ? UserName : "your");
    for (i = 0; i < NAcct; i++) fprintf(f, "A %s|%d|%ld\n", Acct[i].Name, Acct[i].Kind, Acct[i].Opening);
    for (i = 0; i < NCat; i++) fprintf(f, "C %s|%d|%ld\n", Cat[i].Name, Cat[i].Income, Cat[i].Budget);
    for (i = 0; i < NTr; i++) {
        TRANS e;
        _fmemcpy(&e, &Tr[i], sizeof(e));
        fprintf(f, "T %04d-%02d-%02d|%d|%d|%d|%d|%u|%u|%ld|%s|%s\n", e.Y, e.M, e.D, e.Acct, e.Cat, e.Other, e.Cleared, e.Id, e.Link, e.Amount, e.Payee, e.Memo);
    }
    for (i = 0; i < NBill; i++) fprintf(f, "B %s|%ld|%d|%d|%04d-%02d-%02d|%d\n", Bill[i].Payee, Bill[i].Amount, Bill[i].Cat, Bill[i].Acct, Bill[i].Y, Bill[i].M, Bill[i].D, Bill[i].Every);
    if (fclose(f)) return FALSE;
    Dirty = FALSE;
    return TRUE;
}

/* transactions in date order (an insertion sort: they're nearly in order already) */
static void SortTr(void)
{
    int i, j;
    for (i = 1; i < NTr; i++) {
        TRANS t;
        long k;
        _fmemcpy(&t, &Tr[i], sizeof(t));
        k = DayNum(t.Y, t.M, t.D);
        for (j = i - 1; j >= 0 && DayNum(Tr[j].Y, Tr[j].M, Tr[j].D) > k; j--) _fmemcpy(&Tr[j + 1], &Tr[j], sizeof(t));
        _fmemcpy(&Tr[j + 1], &t, sizeof(t));
    }
}
static int FindId(WORD id) { int i; for (i = 0; i < NTr; i++) if (Tr[i].Id == id) return i; return -1; }
static void DeleteAt(int i) { if (i < 0 || i >= NTr) return; _fmemmove(&Tr[i], &Tr[i + 1], (NTr - i - 1) * sizeof(TRANS)); NTr--; }

/* ------------------------------------------------------------------ the main window */
static WIN *Main;
static int CurAcct;
static int Sel = -1, Top;           /* the register: the picked row, the first shown (rows: this account's) */
static int Rows[MAXTR], NRows;      /* this account's transactions (indexes in Tr), in date order */

enum { CM_NEWACCT = 100, CM_RENACCT, CM_DELACCT, CM_EXPORT, CM_EXIT, CM_NEWTR, CM_EDITTR, CM_DELTR, CM_TRANSFER, CM_CLEAR,
       CM_BILLS, CM_REPORTS, CM_BUDGET, CM_CATS, CM_HELP, CM_ABOUT, CM_SAVE };

#define ACCW 150
#define TOOLH 30
#define HEADH 18
#define ROWH 17
#define STATH 22

static void MakeRows(void)
{
    int i;
    NRows = 0;
    for (i = 0; i < NTr; i++) if (Tr[i].Acct == CurAcct) Rows[NRows++] = i;
    if (Sel >= NRows) Sel = NRows - 1;
}

static RECT RegRect(WIN *w) { return MkRect(w->Client.x + ACCW + 4, w->Client.y + TOOLH, w->Client.w - ACCW - 4, w->Client.h - TOOLH - STATH); }
static int RegShown(WIN *w) { RECT r = RegRect(w); return MAX(1, (r.h - HEADH - 4) / ROWH); }

static void Changed(void) { Dirty = TRUE; Save(); MakeRows(); if (Main) InvalidateWin(Main); }

static void ScrollTo(WIN *w, int row)
{
    int n = RegShown(w);
    if (row < 0) return;
    if (row < Top) Top = row;
    if (row >= Top + n) Top = row - n + 1;
    if (Top < 0) Top = 0;
}

static void CashPaint(WIN *w)
{
    RECT c = w->Client, ar = MkRect(c.x, c.y + TOOLH, ACCW, c.h - TOOLH - STATH), rr = RegRect(w);
    int i, y, n = RegShown(w);
    long bal;
    char t[32], u[32];
    int colx[6], pw;
    FillRect(c.x, c.y, c.w, TOOLH, Sc.Face);
    HLine(c.x, c.y + TOOLH - 2, c.w, Sc.Shadow); HLine(c.x, c.y + TOOLH - 1, c.w, Sc.Light);
    /* the columns: the payee's takes what's left */
    pw = MAX(80, rr.w - 22 - (70 + 116 + 86 + 86 + 92 + 16));
    colx[0] = 6; colx[1] = 76; colx[2] = colx[1] + pw + 6; colx[3] = colx[2] + 116; colx[4] = colx[3] + 86; colx[5] = colx[4] + 86;
    /* the accounts */
    DrawSunken(ar, C_WHITE);
    DrawText(&FontBold, ar.x + 8, ar.y + 6, "Accounts", CUBE(0, 1, 3));
    for (i = 0; i < NAcct; i++) {
        RECT ir = MkRect(ar.x + 4, ar.y + 26 + i * 34, ar.w - 8, 32);
        BOOL on = i == CurAcct;
        if (on) FillRect(ir.x, ir.y, ir.w, ir.h, Sc.Highlight);
        DrawTextFit(&FontBold, ir.x + 4, ir.y + 2, Acct[i].Name, on ? Sc.HighlightText : C_BLACK, ir.w - 8);
        Money(t, Balance(i, FALSE));
        sprintf(u, "%s  %s", KindNames[Acct[i].Kind], t);
        DrawTextFit(&FontUi, ir.x + 4, ir.y + 17, u, on ? Sc.HighlightText : (Balance(i, FALSE) < 0 ? C_MAROON : C_GREY), ir.w - 8);
    }
    {
        long all = 0;
        for (i = 0; i < NAcct; i++) all += Balance(i, FALSE);
        Money(t, all);
        y = ar.y + ar.h - 40;
        HLine(ar.x + 6, y, ar.w - 12, Sc.Shadow);
        DrawText(&FontUi, ar.x + 8, y + 5, "All accounts:", C_BLACK);
        DrawText(&FontBold, ar.x + 8, y + 20, t, all < 0 ? C_MAROON : CUBE(0, 2, 0));
    }
    /* the register */
    DrawSunken(rr, C_WHITE);
    FillRect(rr.x + 2, rr.y + 2, rr.w - 4, HEADH, Sc.Face);
    HLine(rr.x + 2, rr.y + 2 + HEADH, rr.w - 4, Sc.Shadow);
    {
        static const char *heads[] = { "Date", "Payee", "Category", "Payment", "Deposit", "Balance" };
        for (i = 0; i < 6; i++) DrawText(&FontBold, rr.x + colx[i] + (i >= 3 ? 10 : 0), rr.y + 4, heads[i], C_BLACK);
    }
    bal = NAcct ? Acct[CurAcct].Opening : 0;
    for (i = 0; i < Top && i < NRows; i++) bal += Tr[Rows[i]].Amount;
    for (i = Top, y = rr.y + HEADH + 4; i < NRows && i < Top + n; i++, y += ROWH) {
        TRANS FAR *e = &Tr[Rows[i]];
        BOOL on = i == Sel;
        BYTE fg = on ? Sc.HighlightText : C_BLACK;
        char pay[40], cat[40];
        bal += e->Amount;
        if (on) FillRect(rr.x + 2, y - 1, rr.w - 20, ROWH, Sc.Highlight);
        else if (i & 1) FillRect(rr.x + 2, y - 1, rr.w - 20, ROWH, CUBE(5, 5, 4));
        DateText(t, e->Y, e->M, e->D);
        DrawText(&FontUi, rr.x + colx[0], y + 1, t, fg);
        _fstrcpy(pay, e->Payee);
        DrawTextFit(&FontUi, rr.x + colx[1], y + 1, pay, fg, pw);
        if (e->Cat == CAT_TRANSFER && e->Other >= 0 && e->Other < NAcct) sprintf(cat, "[%s]", Acct[e->Other].Name);
        else strcpy(cat, CatName(e->Cat));
        DrawTextFit(&FontUi, rr.x + colx[2], y + 1, cat, fg, 110);
        Money(t, e->Amount < 0 ? -e->Amount : e->Amount);
        DrawText(&FontUi, rr.x + colx[e->Amount < 0 ? 3 : 4] + 76 - TextWidth(&FontUi, t), y + 1, t, on ? fg : e->Amount < 0 ? C_MAROON : CUBE(0, 2, 0));
        Money(t, bal);
        DrawText(&FontUi, rr.x + colx[5] + 80 - TextWidth(&FontUi, t), y + 1, t, on ? fg : bal < 0 ? C_RED : C_BLACK);
        if (e->Cleared) DrawText(&FontBold, rr.x + colx[5] + 86, y + 1, "C", on ? fg : CUBE(0, 2, 0));
    }
    if (!NRows) DrawText(&FontUi, rr.x + 12, rr.y + HEADH + 12, NAcct ? "No transactions yet. Click New to enter one." : "Make an account first: File, New Account.", C_GREY);
    DrawScrollbar(MkRect(rr.x + rr.w - 18, rr.y + HEADH + 3, 16, rr.h - HEADH - 5), TRUE, Top, NRows, n);
    /* the status line */
    FillRect(c.x, c.y + c.h - STATH, c.w, STATH, Sc.Face);
    if (NAcct) {
        char a[32], b[32], s[120];
        Money(a, Balance(CurAcct, FALSE)); Money(b, Balance(CurAcct, TRUE));
        sprintf(s, "%s:  balance %s     cleared %s     %d transaction%s", Acct[CurAcct].Name, a, b, NRows, NRows == 1 ? "" : "s");
        DrawText(&FontUi, c.x + 8, c.y + c.h - STATH + 4, s, C_BLACK);
    }
}

static int RowAt(WIN *w, int y) { RECT rr = RegRect(w); int r = (y + w->Client.y - rr.y - HEADH - 3) / ROWH; return y + w->Client.y < rr.y + HEADH + 3 ? -1 : Top + r; }

static void TrDialog(int Row);
static void CashMouse(WIN *w, int Ev, int x, int y)
{
    RECT rr = RegRect(w);
    int sx = x + w->Client.x, sy = y + w->Client.y;
    if (Ev != M_DOWN && Ev != M_DBL) return;
    if (sx < w->Client.x + ACCW && sy > w->Client.y + TOOLH + 24) {
        int i = (sy - (w->Client.y + TOOLH + 26)) / 34;
        if (i >= 0 && i < NAcct && i != CurAcct) { CurAcct = i; Sel = -1; Top = 0; MakeRows(); InvalidateWin(w); }
        return;
    }
    if (RectHit(&rr, sx, sy)) {
        RECT sb = MkRect(rr.x + rr.w - 18, rr.y + HEADH + 3, 16, rr.h - HEADH - 5);
        if (RectHit(&sb, sx, sy)) {
            int h = ScrollbarHit(sb, TRUE, sx, sy, Top, NRows, RegShown(w)), n = RegShown(w);
            if (h == -1) Top--; else if (h == 1) Top++; else if (h == -2) Top -= n; else if (h == 2) Top += n;
            else if (h == 3) Top = (int)((long)(sy - sb.y) * NRows / MAX(1, sb.h));
            if (Top > NRows - n) Top = NRows - n;
            if (Top < 0) Top = 0;
            InvalidateWin(w);
            return;
        }
        {
            int r = RowAt(w, y);
            if (r >= 0 && r < NRows) {
                Sel = r;
                InvalidateClient(w, ACCW, TOOLH, w->Client.w - ACCW, w->Client.h - TOOLH);
                if (Ev == M_DBL) TrDialog(Sel);
            }
        }
    }
}

static BOOL CashKey(WIN *w, int k)
{
    int n = RegShown(w);
    if (k == K_DOWN && Sel < NRows - 1) Sel++;
    else if (k == K_UP && Sel > 0) Sel--;
    else if (k == K_PGDN) Sel = MIN(NRows - 1, Sel + n);
    else if (k == K_PGUP) Sel = MAX(0, Sel - n);
    else if (k == K_HOME) Sel = 0;
    else if (k == K_END) Sel = NRows - 1;
    else if (k == K_INS) { w->Command(w, CM_NEWTR); return TRUE; }
    else if (k == K_DEL) { w->Command(w, CM_DELTR); return TRUE; }
    else if (k == K_ENTER) { w->Command(w, CM_EDITTR); return TRUE; }
    else if ((k & 0xFF) == ' ') { w->Command(w, CM_CLEAR); return TRUE; }
    else if (k == K_TAB) { CurAcct = NAcct ? (CurAcct + 1) % NAcct : 0; Sel = -1; Top = 0; MakeRows(); InvalidateWin(w); return TRUE; }
    else return FALSE;
    ScrollTo(w, Sel);
    InvalidateClient(w, ACCW, TOOLH, w->Client.w - ACCW, w->Client.h - TOOLH);
    return TRUE;
}

/* ------------------------------------------------------------------ dialogs */
void CashDlgPaint(WIN *w) { FillRect(w->Client.x, w->Client.y, w->Client.w, w->Client.h, Sc.Face); }
static WIN *Dlg(const char *Title, int ww, int hh)
{
    WIN *w = WinCreate(Title, ICO_CASH, 0, 0, 2 * FRAME + ww, 2 * FRAME + CAPTION + hh, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG);
    if (!w) return NULL;
    w->Owner = Main;
    WinCenter(w);
    w->Paint = CashDlgPaint;
    return w;
}
static void OkCancel(WIN *w, int x, int y)
{
    AddCtrl(w, CT_BUTTON, ID_OK, x, y, 80, 24, "OK")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, ID_CANCEL, x + 88, y, 80, 24, "Cancel");
}

static const char *CatItems[MAXCAT + 1];
static int CatOrder[MAXCAT + 1];      /* the combo's item -> category (-1 none) */
static int CatCount(BOOL WithNone)
{
    int i, n = 0;
    if (WithNone) { CatItems[n] = "(none)"; CatOrder[n++] = CAT_NONE; }
    for (i = 0; i < NCat; i++) { CatItems[n] = Cat[i].Name; CatOrder[n++] = i; }
    return n;
}
static int CatIndex(int c, int n) { int i; for (i = 0; i < n; i++) if (CatOrder[i] == c) return i; return 0; }

/* a new transaction (Row -1) or one changed */
static TRANS Ed;
static BOOL EdNew;
void TrCommand(WIN *w, int Id)
{
    if (Id == 12) {         /* a category picked: income ones are deposits */
        int c = CatOrder[MAX(0, FindCtrl(w, 12)->Value)];
        if (c >= 0) { FindCtrl(w, 20)->Value = !Cat[c].Income; FindCtrl(w, 21)->Value = Cat[c].Income; CtrlInvalidate(w, FindCtrl(w, 20)); CtrlInvalidate(w, FindCtrl(w, 21)); }
    }
    if (Id == 20 || Id == 21) { FindCtrl(w, 20)->Value = Id == 20; FindCtrl(w, 21)->Value = Id == 21; CtrlInvalidate(w, FindCtrl(w, 20)); CtrlInvalidate(w, FindCtrl(w, 21)); }
    if (Id == ID_OK) {
        int y, m, d;
        long amt;
        if (!ParseDate(FindCtrl(w, 10)->Buf, &y, &m, &d)) { MessageBox(w, "Apex Cash", "Type the date as month/day/year, such as 12/1/1997.", ICO_WARN, MB_OK); return; }
        if (!ParseMoney(FindCtrl(w, 13)->Buf, &amt) || amt == 0) { MessageBox(w, "Apex Cash", "Type the amount, such as 42.50.", ICO_WARN, MB_OK); return; }
        if (amt < 0) amt = -amt;
        Ed.Y = y; Ed.M = (BYTE)m; Ed.D = (BYTE)d;
        strncpy(Ed.Payee, FindCtrl(w, 11)->Buf, sizeof(Ed.Payee) - 1); Ed.Payee[sizeof(Ed.Payee) - 1] = 0;
        strncpy(Ed.Memo, FindCtrl(w, 14)->Buf, sizeof(Ed.Memo) - 1); Ed.Memo[sizeof(Ed.Memo) - 1] = 0;
        if (Ed.Cat != CAT_TRANSFER) Ed.Cat = (signed char)CatOrder[MAX(0, FindCtrl(w, 12)->Value)];
        Ed.Amount = FindCtrl(w, 21)->Value ? amt : -amt;
        Ed.Cleared = (BYTE)FindCtrl(w, 15)->Value;
        w->Result = ID_OK; WinDestroy(w);
    }
    if (Id == ID_CANCEL) { w->Result = ID_CANCEL; WinDestroy(w); }
}

/* the category last used with a payee (typing a payee you've paid before fills it in) */
static int LastCat(const char *Payee)
{
    int i;
    for (i = NTr - 1; i >= 0; i--) { char p[28]; _fstrcpy(p, Tr[i].Payee); if (!stricmp(p, Payee) && Tr[i].Cat != CAT_TRANSFER) return Tr[i].Cat; }
    return -3;
}
static BOOL TrKey(WIN *w, int k)
{
    /* leaving the payee: its usual category */
    if ((k == K_TAB || k == K_ENTER) && w->Focus >= 0 && w->Ctrl[w->Focus].Id == 11) {
        int c = LastCat(FindCtrl(w, 11)->Buf), n = CatCount(TRUE);
        if (c >= -1 && FindCtrl(w, 12)) { FindCtrl(w, 12)->Value = CatIndex(c, n); TrCommand(w, 12); CtrlInvalidate(w, FindCtrl(w, 12)); }
    }
    return FALSE;
}

static void TrDialog(int Row)
{
    WIN *w;
    CTRL *c;
    char t[32];
    int n, i;
    EdNew = Row < 0 || Row >= NRows;
    if (!NAcct) { MessageBox(Main, "Apex Cash", "Make an account first: File, New Account.", ICO_INFO, MB_OK); return; }
    if (EdNew) {
        int y, m, d;
        memset(&Ed, 0, sizeof(Ed));
        Today(&y, &m, &d); Ed.Y = y; Ed.M = (BYTE)m; Ed.D = (BYTE)d;
        Ed.Acct = (signed char)CurAcct; Ed.Cat = CAT_NONE; Ed.Other = -1; Ed.Amount = -1;
    } else _fmemcpy(&Ed, &Tr[Rows[Row]], sizeof(Ed));
    if (!EdNew && Ed.Cat == CAT_TRANSFER) { MessageBox(Main, "Apex Cash", "This is a transfer between accounts.\n\nTo change it, delete it and make the transfer again.", ICO_INFO, MB_OK); return; }
    w = Dlg(EdNew ? "New Transaction" : "Edit Transaction", 380, 250);
    if (!w) return;
    w->Command = TrCommand; w->Key = TrKey;
    AddCtrl(w, CT_LABEL, 0, 12, 14, 80, 16, "&Date:");
    DateText(t, Ed.Y, Ed.M, Ed.D);
    AddCtrl(w, CT_EDIT, 10, 96, 10, 110, 22, t);
    AddCtrl(w, CT_LABEL, 0, 12, 44, 80, 16, "&Payee:");
    AddCtrl(w, CT_EDIT, 11, 96, 40, 270, 22, Ed.Payee);
    AddCtrl(w, CT_LABEL, 0, 12, 74, 80, 16, "Ca&tegory:");
    n = CatCount(TRUE);
    c = AddCtrl(w, CT_COMBO, 12, 96, 70, 200, 22, ""); c->Items = CatItems; c->Count = n; c->Value = CatIndex(Ed.Cat, n);
    AddCtrl(w, CT_LABEL, 0, 12, 104, 80, 16, "&Amount:");
    if (Ed.Amount != -1) { Money(t, Ed.Amount < 0 ? -Ed.Amount : Ed.Amount); for (i = 0; t[i]; i++) if (t[i] == '$') { memmove(t + i, t + i + 1, strlen(t + i)); break; } } else t[0] = 0;
    AddCtrl(w, CT_EDIT, 13, 96, 100, 110, 22, t);
    AddCtrl(w, CT_RADIO, 20, 220, 96, 100, 18, "Pa&yment")->Value = Ed.Amount < 0;
    AddCtrl(w, CT_RADIO, 21, 220, 114, 100, 18, "D&eposit")->Value = Ed.Amount > 0;
    AddCtrl(w, CT_LABEL, 0, 12, 144, 80, 16, "&Memo:");
    AddCtrl(w, CT_EDIT, 14, 96, 140, 270, 22, Ed.Memo);
    AddCtrl(w, CT_CHECK, 15, 96, 172, 220, 18, "C&leared (on the bank's statement)")->Value = Ed.Cleared;
    OkCancel(w, 198, 210);
    w->Focus = EdNew ? 3 : 1;
    if (RunModal(w) != ID_OK) return;
    if (EdNew) {
        if (NTr >= MAXTR) { MessageBox(Main, "Apex Cash", "Apex Cash can't hold any more transactions.", ICO_WARN, MB_OK); return; }
        Ed.Id = NextId++;
        _fmemcpy(&Tr[NTr++], &Ed, sizeof(Ed));
    } else _fmemcpy(&Tr[Rows[Row]], &Ed, sizeof(Ed));
    SortTr();
    Changed();
    for (i = 0; i < NRows; i++) if (Tr[Rows[i]].Id == Ed.Id) Sel = i;
    ScrollTo(Main, Sel);
}

/* ------------------------------------------------------------------ accounts */
static int AcctDlgKind;
void AcctCommand(WIN *w, int Id)
{
    if (Id == ID_OK) {
        long v;
        if (!FindCtrl(w, 10)->Buf[0]) { MessageBox(w, "Apex Cash", "Give the account a name.", ICO_WARN, MB_OK); return; }
        if (!ParseMoney(FindCtrl(w, 12)->Buf[0] ? FindCtrl(w, 12)->Buf : "0", &v)) { MessageBox(w, "Apex Cash", "Type the balance, such as 1250.00.", ICO_WARN, MB_OK); return; }
        w->Result = ID_OK;
        AcctDlgKind = FindCtrl(w, 11)->Value;
        WinDestroy(w);
        return;
    }
    if (Id == ID_CANCEL) { w->Result = ID_CANCEL; WinDestroy(w); }
}
/* (the dialog's edits are gone once it closes: the account dialog keeps its answers here first) */
static char AcName[24], AcBal[24];
void AcctCommand2(WIN *w, int Id)
{
    if (Id == ID_OK) { strncpy(AcName, FindCtrl(w, 10)->Buf, 23); AcName[23] = 0; strncpy(AcBal, FindCtrl(w, 12)->Buf, 23); AcBal[23] = 0; }
    AcctCommand(w, Id);
}

static void NewAccount(void)
{
    WIN *w;
    long v;
    if (NAcct >= MAXACCT) { MessageBox(Main, "Apex Cash", "Apex Cash holds 12 accounts.", ICO_WARN, MB_OK); return; }
    w = Dlg("New Account", 340, 150);
    if (!w) return;
    {
        CTRL *c;
        w->Command = AcctCommand2;
        AddCtrl(w, CT_LABEL, 0, 12, 14, 110, 16, "Account &name:");
        AddCtrl(w, CT_EDIT, 10, 126, 10, 200, 22, NAcct ? "" : "Checking");
        AddCtrl(w, CT_LABEL, 0, 12, 44, 110, 16, "&Kind:");
        c = AddCtrl(w, CT_COMBO, 11, 126, 40, 140, 22, ""); c->Items = KindNames; c->Count = 4; c->Value = 0;
        AddCtrl(w, CT_LABEL, 0, 12, 74, 110, 16, "&Balance now:");
        AddCtrl(w, CT_EDIT, 12, 126, 70, 110, 22, "0.00");
        OkCancel(w, 158, 112);
        w->Focus = 1;
    }
    if (RunModal(w) != ID_OK) return;
    ParseMoney(AcBal[0] ? AcBal : "0", &v);
    strcpy(Acct[NAcct].Name, AcName);
    Acct[NAcct].Kind = AcctDlgKind;
    Acct[NAcct].Opening = v;
    CurAcct = NAcct++;
    Sel = -1; Top = 0;
    Changed();
}

static void RenameAccount(void)
{
    WIN *w;
    long v;
    char t[24];
    if (!NAcct) return;
    w = Dlg("Account", 340, 150);
    if (!w) return;
    {
        CTRL *c;
        w->Command = AcctCommand2;
        AddCtrl(w, CT_LABEL, 0, 12, 14, 110, 16, "Account &name:");
        AddCtrl(w, CT_EDIT, 10, 126, 10, 200, 22, Acct[CurAcct].Name);
        AddCtrl(w, CT_LABEL, 0, 12, 44, 110, 16, "&Kind:");
        c = AddCtrl(w, CT_COMBO, 11, 126, 40, 140, 22, ""); c->Items = KindNames; c->Count = 4; c->Value = Acct[CurAcct].Kind;
        AddCtrl(w, CT_LABEL, 0, 12, 74, 110, 16, "&Opening balance:");
        Money(t, Acct[CurAcct].Opening);
        { char *d = strchr(t, '$'); if (d) memmove(d, d + 1, strlen(d)); }
        AddCtrl(w, CT_EDIT, 12, 126, 70, 110, 22, t);
        OkCancel(w, 158, 112);
        w->Focus = 1;
    }
    if (RunModal(w) != ID_OK) return;
    ParseMoney(AcBal[0] ? AcBal : "0", &v);
    strcpy(Acct[CurAcct].Name, AcName);
    Acct[CurAcct].Kind = AcctDlgKind;
    Acct[CurAcct].Opening = v;
    Changed();
}

static void DeleteAccount(void)
{
    char m[120];
    int i;
    if (!NAcct) return;
    sprintf(m, "Delete the account \"%s\" and its %d transaction%s?\n\nThis can't be undone.", Acct[CurAcct].Name, NRows, NRows == 1 ? "" : "s");
    if (MessageBox(Main, "Apex Cash", m, ICO_QUESTION, MB_YESNO) != ID_YES) return;
    for (i = NTr - 1; i >= 0; i--) {
        if (Tr[i].Acct == CurAcct) DeleteAt(i);
        else if (Tr[i].Cat == CAT_TRANSFER && Tr[i].Other == CurAcct) { Tr[i].Cat = CAT_NONE; Tr[i].Other = -1; }
    }
    for (i = 0; i < NTr; i++) {
        if (Tr[i].Acct > CurAcct) Tr[i].Acct--;
        if (Tr[i].Other > CurAcct) Tr[i].Other--;
    }
    for (i = 0; i < NBill; i++) { if (Bill[i].Acct == CurAcct) Bill[i].Acct = 0; else if (Bill[i].Acct > CurAcct) Bill[i].Acct--; }
    memmove(&Acct[CurAcct], &Acct[CurAcct + 1], (NAcct - CurAcct - 1) * sizeof(ACCT));
    NAcct--;
    CurAcct = 0; Sel = -1; Top = 0;
    Changed();
}

/* ------------------------------------------------------------------ transfers */
static const char *AcctItems[MAXACCT];
static char XfAmt[24], XfDate[16], XfMemo[28];
static int XfFrom, XfTo;
void XfCommand(WIN *w, int Id)
{
    if (Id == ID_OK) {
        long v;
        int y, m, d;
        if (!ParseDate(FindCtrl(w, 10)->Buf, &y, &m, &d)) { MessageBox(w, "Apex Cash", "Type the date as month/day/year.", ICO_WARN, MB_OK); return; }
        if (!ParseMoney(FindCtrl(w, 13)->Buf, &v) || v <= 0) { MessageBox(w, "Apex Cash", "Type the amount to move.", ICO_WARN, MB_OK); return; }
        if (FindCtrl(w, 11)->Value == FindCtrl(w, 12)->Value) { MessageBox(w, "Apex Cash", "Pick two different accounts.", ICO_WARN, MB_OK); return; }
        strcpy(XfDate, FindCtrl(w, 10)->Buf); strcpy(XfAmt, FindCtrl(w, 13)->Buf); strncpy(XfMemo, FindCtrl(w, 14)->Buf, 27); XfMemo[27] = 0;
        XfFrom = FindCtrl(w, 11)->Value; XfTo = FindCtrl(w, 12)->Value;
        w->Result = ID_OK; WinDestroy(w);
    }
    if (Id == ID_CANCEL) { w->Result = ID_CANCEL; WinDestroy(w); }
}
static void Transfer(void)
{
    WIN *w;
    CTRL *c;
    char t[16];
    int i, y, m, d;
    long v;
    TRANS a, b;
    if (NAcct < 2) { MessageBox(Main, "Apex Cash", "A transfer needs two accounts: make another first (File, New Account).", ICO_INFO, MB_OK); return; }
    for (i = 0; i < NAcct; i++) AcctItems[i] = Acct[i].Name;
    w = Dlg("Transfer Money", 360, 210);
    if (!w) return;
    w->Command = XfCommand;
    Today(&y, &m, &d); DateText(t, y, m, d);
    AddCtrl(w, CT_LABEL, 0, 12, 14, 90, 16, "&Date:"); AddCtrl(w, CT_EDIT, 10, 110, 10, 110, 22, t);
    AddCtrl(w, CT_LABEL, 0, 12, 44, 90, 16, "&From:");
    c = AddCtrl(w, CT_COMBO, 11, 110, 40, 200, 22, ""); c->Items = AcctItems; c->Count = NAcct; c->Value = CurAcct;
    AddCtrl(w, CT_LABEL, 0, 12, 74, 90, 16, "&To:");
    c = AddCtrl(w, CT_COMBO, 12, 110, 70, 200, 22, ""); c->Items = AcctItems; c->Count = NAcct; c->Value = CurAcct ? 0 : 1;
    AddCtrl(w, CT_LABEL, 0, 12, 104, 90, 16, "&Amount:"); AddCtrl(w, CT_EDIT, 13, 110, 100, 110, 22, "");
    AddCtrl(w, CT_LABEL, 0, 12, 134, 90, 16, "&Memo:"); AddCtrl(w, CT_EDIT, 14, 110, 130, 230, 22, "");
    OkCancel(w, 176, 172);
    w->Focus = 7;
    if (RunModal(w) != ID_OK) return;
    if (NTr + 2 > MAXTR) return;
    ParseDate(XfDate, &y, &m, &d); ParseMoney(XfAmt, &v); if (v < 0) v = -v;
    memset(&a, 0, sizeof(a));
    a.Y = y; a.M = (BYTE)m; a.D = (BYTE)d; a.Cat = CAT_TRANSFER; strcpy(a.Memo, XfMemo);
    b = a;
    a.Acct = (signed char)XfFrom; a.Other = (signed char)XfTo; a.Amount = -v; sprintf(a.Payee, "Transfer to %.15s", Acct[XfTo].Name);
    b.Acct = (signed char)XfTo; b.Other = (signed char)XfFrom; b.Amount = v; sprintf(b.Payee, "Transfer from %.13s", Acct[XfFrom].Name);
    a.Id = NextId++; b.Id = NextId++; a.Link = b.Id; b.Link = a.Id;
    _fmemcpy(&Tr[NTr++], &a, sizeof(a)); _fmemcpy(&Tr[NTr++], &b, sizeof(b));
    SortTr();
    Changed();
}

/* ------------------------------------------------------------------ bills */
static WIN *BillWin;
static char BillText[MAXBILL][64];
static const char *BillItems[MAXBILL];
static void BillSort(void)
{
    int i, j;
    for (i = 1; i < NBill; i++) {
        BILL t = Bill[i];
        long k = DayNum(t.Y, t.M, t.D);
        for (j = i - 1; j >= 0 && DayNum(Bill[j].Y, Bill[j].M, Bill[j].D) > k; j--) Bill[j + 1] = Bill[j];
        Bill[j + 1] = t;
    }
}
static void BillList(WIN *w)
{
    CTRL *l = FindCtrl(w, 10);
    int i, y, m, d;
    long today;
    Today(&y, &m, &d); today = DayNum(y, m, d);
    BillSort();
    for (i = 0; i < NBill; i++) {
        char a[24], dt[16];
        long due = DayNum(Bill[i].Y, Bill[i].M, Bill[i].D);
        Money(a, Bill[i].Amount < 0 ? -Bill[i].Amount : Bill[i].Amount);
        DateText(dt, Bill[i].Y, Bill[i].M, Bill[i].D);
        sprintf(BillText[i], "%-10s %s  %s%s %s", dt, due < today ? "(late)" : due <= today + 3 ? "(soon)" : "", Bill[i].Payee, Bill[i].Amount > 0 ? " - in" : "", a);
        BillItems[i] = BillText[i];
    }
    l->Items = BillItems; l->Count = NBill;
    if (l->Value >= NBill) l->Value = NBill - 1;
    CtrlInvalidate(w, l);
}

static BILL EB;
void BillEdCommand(WIN *w, int Id)
{
    if (Id == ID_OK) {
        long v;
        int y, m, d;
        if (!FindCtrl(w, 10)->Buf[0]) { MessageBox(w, "Apex Cash", "Who is the bill to (or from)?", ICO_WARN, MB_OK); return; }
        if (!ParseMoney(FindCtrl(w, 11)->Buf, &v) || v == 0) { MessageBox(w, "Apex Cash", "Type the amount.", ICO_WARN, MB_OK); return; }
        if (!ParseDate(FindCtrl(w, 14)->Buf, &y, &m, &d)) { MessageBox(w, "Apex Cash", "Type the date it's next due, month/day/year.", ICO_WARN, MB_OK); return; }
        strncpy(EB.Payee, FindCtrl(w, 10)->Buf, 27); EB.Payee[27] = 0;
        if (v < 0) v = -v;
        EB.Cat = (signed char)CatOrder[MAX(0, FindCtrl(w, 12)->Value)];
        EB.Amount = EB.Cat >= 0 && Cat[EB.Cat].Income ? v : -v;
        EB.Acct = (signed char)MAX(0, FindCtrl(w, 13)->Value);
        EB.Y = y; EB.M = (BYTE)m; EB.D = (BYTE)d;
        EB.Every = (BYTE)MAX(0, FindCtrl(w, 15)->Value);
        w->Result = ID_OK; WinDestroy(w);
    }
    if (Id == ID_CANCEL) { w->Result = ID_CANCEL; WinDestroy(w); }
}
static BOOL BillEdit(BILL *b, const char *Title)
{
    WIN *w = Dlg(Title, 360, 240);
    CTRL *c;
    char t[24];
    int n, i;
    if (!w) return FALSE;
    w->Owner = BillWin;
    w->Command = BillEdCommand;
    EB = *b;
    for (i = 0; i < NAcct; i++) AcctItems[i] = Acct[i].Name;
    AddCtrl(w, CT_LABEL, 0, 12, 14, 90, 16, "&Pay to:"); AddCtrl(w, CT_EDIT, 10, 110, 10, 230, 22, b->Payee);
    if (b->Amount) { Money(t, b->Amount < 0 ? -b->Amount : b->Amount); memmove(t, t + 1, strlen(t)); } else t[0] = 0;
    AddCtrl(w, CT_LABEL, 0, 12, 44, 90, 16, "&Amount:"); AddCtrl(w, CT_EDIT, 11, 110, 40, 110, 22, t);
    n = CatCount(TRUE);
    AddCtrl(w, CT_LABEL, 0, 12, 74, 90, 16, "Ca&tegory:");
    c = AddCtrl(w, CT_COMBO, 12, 110, 70, 200, 22, ""); c->Items = CatItems; c->Count = n; c->Value = CatIndex(b->Cat, n);
    AddCtrl(w, CT_LABEL, 0, 12, 104, 90, 16, "From a&ccount:");
    c = AddCtrl(w, CT_COMBO, 13, 110, 100, 200, 22, ""); c->Items = AcctItems; c->Count = NAcct; c->Value = MAX(0, b->Acct);
    DateText(t, b->Y, b->M, b->D);
    AddCtrl(w, CT_LABEL, 0, 12, 134, 90, 16, "&Next due:"); AddCtrl(w, CT_EDIT, 14, 110, 130, 110, 22, t);
    AddCtrl(w, CT_LABEL, 0, 12, 164, 90, 16, "&How often:");
    c = AddCtrl(w, CT_COMBO, 15, 110, 160, 160, 22, ""); c->Items = EveryNames; c->Count = 5; c->Value = b->Every;
    OkCancel(w, 176, 202);
    w->Focus = 1;
    if (RunModal(w) != ID_OK) return FALSE;
    *b = EB;
    return TRUE;
}

static void PayBill(int i)
{
    BILL *b = &Bill[i];
    TRANS e;
    int y = b->Y, m = b->M, d = b->D;
    if (NTr >= MAXTR || b->Acct >= NAcct) return;
    memset(&e, 0, sizeof(e));
    e.Y = b->Y; e.M = b->M; e.D = b->D;
    e.Acct = b->Acct; e.Cat = b->Cat; e.Other = -1; e.Amount = b->Amount;
    strcpy(e.Payee, b->Payee); strcpy(e.Memo, "Bill");
    e.Id = NextId++;
    _fmemcpy(&Tr[NTr++], &e, sizeof(e));
    switch (b->Every) {             /* the next one; once-only bills go */
    case 0: memmove(b, b + 1, (NBill - i - 1) * sizeof(BILL)); NBill--; break;
    case 1: AddDays(&y, &m, &d, 7); break;
    case 2: AddMonths(&y, &m, &d, 1); break;
    case 3: AddMonths(&y, &m, &d, 3); break;
    case 4: y++; if (m == 2 && d == 29) d = 28; break;
    }
    if (b->Every) { b->Y = y; b->M = (BYTE)m; b->D = (BYTE)d; }
    SortTr();
    Changed();
}

void BillPaint(WIN *w)
{
    FillRect(w->Client.x, w->Client.y, w->Client.w, w->Client.h, Sc.Face);
    DrawText(&FontUi, w->Client.x + 12, w->Client.y + 10, "Bills and regular deposits, the next due first:", C_BLACK);
}
void BillCommand(WIN *w, int Id)
{
    CTRL *l = FindCtrl(w, 10);
    int i = l->Value;
    if (Id == 11) {
        BILL b;
        int y, m, d;
        if (NBill >= MAXBILL) return;
        memset(&b, 0, sizeof(b)); Today(&y, &m, &d); b.Y = y; b.M = (BYTE)m; b.D = (BYTE)d; b.Every = 2; b.Cat = CAT_NONE; b.Acct = (signed char)CurAcct;
        if (BillEdit(&b, "New Bill")) { Bill[NBill++] = b; Changed(); BillList(w); }
    }
    if ((Id == 12 || Id == 10 + 10000) && i >= 0 && i < NBill) { if (BillEdit(&Bill[i], "Edit Bill")) { Changed(); BillList(w); } }
    if (Id == 13 && i >= 0 && i < NBill) {
        char m[100];
        sprintf(m, "Delete the bill to %s?", Bill[i].Payee);
        if (MessageBox(w, "Apex Cash", m, ICO_QUESTION, MB_YESNO) == ID_YES) { memmove(&Bill[i], &Bill[i + 1], (NBill - i - 1) * sizeof(BILL)); NBill--; Changed(); BillList(w); }
    }
    if (Id == 14 && i >= 0 && i < NBill) {
        char m[120], a[24];
        Money(a, Bill[i].Amount < 0 ? -Bill[i].Amount : Bill[i].Amount);
        sprintf(m, "Enter %s %s %s in %s's register now?", a, Bill[i].Amount < 0 ? "paid to" : "from", Bill[i].Payee, Acct[MIN(Bill[i].Acct, NAcct - 1)].Name);
        if (MessageBox(w, "Pay Bill", m, ICO_QUESTION, MB_YESNO) == ID_YES) { PayBill(i); BillList(w); }
    }
    if (Id == ID_CANCEL || Id == 15) WinDestroy(w);
}
void BillDestroy(WIN *w) { (void)w; BillWin = NULL; }
static void Bills(void)
{
    WIN *w;
    if (BillWin) { WinActivate(BillWin); return; }
    if (!NAcct) { MessageBox(Main, "Apex Cash", "Make an account first: File, New Account.", ICO_INFO, MB_OK); return; }
    w = WinCreate("Bills", ICO_CASH, 0, 0, 2 * FRAME + 470, 2 * FRAME + CAPTION + 270, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG);
    if (!w) return;
    BillWin = w;
    WinCenter(w);
    w->Paint = BillPaint; w->Command = BillCommand; w->Destroy = BillDestroy;
    AddCtrl(w, CT_LIST, 10, 12, 30, 340, 228, "")->Value = 0;
    AddCtrl(w, CT_BUTTON, 14, 362, 30, 96, 24, "&Pay Now")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, 11, 362, 64, 96, 24, "&New Bill...");
    AddCtrl(w, CT_BUTTON, 12, 362, 94, 96, 24, "&Edit...");
    AddCtrl(w, CT_BUTTON, 13, 362, 124, 96, 24, "&Delete");
    AddCtrl(w, CT_BUTTON, 15, 362, 234, 96, 24, "&Close");
    BillList(w);
    w->Focus = 0;
    WinShow(w);
}

static void BillsDueCheck(void)
{
    int i, y, m, d, n = 0;
    long today;
    Today(&y, &m, &d); today = DayNum(y, m, d);
    for (i = 0; i < NBill; i++) if (DayNum(Bill[i].Y, Bill[i].M, Bill[i].D) <= today + 3) n++;
    if (n) {
        char t[100];
        sprintf(t, "%d bill%s due in the next three days (or already late).\n\nLook at them now?", n, n == 1 ? " is" : "s are");
        if (MessageBox(Main, "Apex Cash", t, ICO_CASH, MB_YESNO) == ID_YES) Bills();
    }
}

/* ------------------------------------------------------------------ the budget */
static WIN *BudWin;
static char BudText[MAXCAT][72];
static const char *BudItems[MAXCAT];
static int BudCat[MAXCAT], NBud;
static long Spent(int c, int y, int m)
{
    long s = 0;
    int i;
    for (i = 0; i < NTr; i++) if (Tr[i].Cat == c && Tr[i].Y == y && Tr[i].M == m) s -= Tr[i].Amount;
    return s;
}
static void BudList(WIN *w)
{
    CTRL *l = FindCtrl(w, 10);
    int i, y, m, d;
    Today(&y, &m, &d);
    NBud = 0;
    for (i = 0; i < NCat; i++) if (!Cat[i].Income) {
        char a[24], b[24];
        long s = Spent(i, y, m);
        Money(a, Cat[i].Budget); Money(b, s);
        if (Cat[i].Budget) sprintf(BudText[NBud], "%s: %s of %s%s", Cat[i].Name, b, a, s > Cat[i].Budget ? " - over!" : "");
        else sprintf(BudText[NBud], "%s: %s (no budget)", Cat[i].Name, b);
        BudItems[NBud] = BudText[NBud]; BudCat[NBud] = i; NBud++;
    }
    l->Items = BudItems; l->Count = NBud;
    CtrlInvalidate(w, l);
}
void BudPaint(WIN *w)
{
    char t[80];
    int y, m, d;
    static const char *mn[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
    long tb = 0, ts = 0;
    int i;
    Today(&y, &m, &d);
    FillRect(w->Client.x, w->Client.y, w->Client.w, w->Client.h, Sc.Face);
    sprintf(t, "Your budget for a month, and what's been spent in %s %d:", mn[m - 1], y);
    DrawText(&FontUi, w->Client.x + 12, w->Client.y + 8, t, C_BLACK);
    DrawText(&FontUi, w->Client.x + 12, w->Client.y + 26, "(each category: spent so far, of its budget)", C_GREY);
    for (i = 0; i < NCat; i++) if (!Cat[i].Income) { tb += Cat[i].Budget; ts += Spent(i, y, m); }
    {
        char a[24], b[24];
        Money(a, tb); Money(b, ts);
        sprintf(t, "Altogether: budget %s, spent %s", a, b);
        DrawText(&FontBold, w->Client.x + 12, w->Client.y + w->Client.h - 22, t, ts > tb && tb ? C_MAROON : C_BLACK);
    }
}
void BudCommand(WIN *w, int Id)
{
    CTRL *l = FindCtrl(w, 10);
    if ((Id == 11 || Id == 10 + 10000) && l->Value >= 0 && l->Value < NBud) {
        char t[24], p[80];
        int c = BudCat[l->Value];
        long v;
        Money(t, Cat[c].Budget); memmove(t, t + 1, strlen(t));
        sprintf(p, "How much a month for %s?", Cat[c].Name);
        if (InputBox(w, "Budget", p, t, 20) && ParseMoney(t, &v)) { Cat[c].Budget = v < 0 ? -v : v; Changed(); BudList(w); InvalidateWin(w); }
    }
    if (Id == 12 || Id == ID_CANCEL) WinDestroy(w);
}
void BudDestroy(WIN *w) { (void)w; BudWin = NULL; }
static void Budget(void)
{
    WIN *w;
    if (BudWin) { WinActivate(BudWin); return; }
    w = WinCreate("Monthly Budget", ICO_CASH, 0, 0, 2 * FRAME + 470, 2 * FRAME + CAPTION + 330, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG);
    if (!w) return;
    BudWin = w;
    WinCenter(w);
    w->Paint = BudPaint; w->Command = BudCommand; w->Destroy = BudDestroy;
    AddCtrl(w, CT_LIST, 10, 12, 46, 340, 250, "")->Value = 0;
    AddCtrl(w, CT_BUTTON, 11, 362, 46, 96, 24, "&Set...")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, 12, 362, 272, 96, 24, "&Close");
    BudList(w);
    w->Focus = 0;
    WinShow(w);
}

/* ------------------------------------------------------------------ categories */
static WIN *CatWin;
static const char *CatNames2[MAXCAT];
void CatsPaint(WIN *w) { FillRect(w->Client.x, w->Client.y, w->Client.w, w->Client.h, Sc.Face); }
static void CatsList(WIN *w)
{
    static char t[MAXCAT][32];
    CTRL *l = FindCtrl(w, 10);
    int i;
    for (i = 0; i < NCat; i++) { sprintf(t[i], "%s%s", Cat[i].Name, Cat[i].Income ? "  (income)" : ""); CatNames2[i] = t[i]; }
    l->Items = CatNames2; l->Count = NCat;
    CtrlInvalidate(w, l);
}
void CatsCommand(WIN *w, int Id)
{
    CTRL *l = FindCtrl(w, 10);
    char t[24];
    if (Id == 11 && NCat < MAXCAT) {
        t[0] = 0;
        if (InputBox(w, "New Category", "The new category's name:", t, 22) && t[0]) {
            strcpy(Cat[NCat].Name, t);
            Cat[NCat].Income = (BYTE)(MessageBox(w, "New Category", "Is it money coming in (income)?", ICO_QUESTION, MB_YESNO) == ID_YES);
            Cat[NCat].Budget = 0; NCat++;
            Changed(); CatsList(w);
        }
    }
    if (Id == 12 && l->Value >= 0 && l->Value < NCat) {
        strcpy(t, Cat[l->Value].Name);
        if (InputBox(w, "Rename Category", "Its new name:", t, 22) && t[0]) { strcpy(Cat[l->Value].Name, t); Changed(); CatsList(w); }
    }
    if (Id == 13 && l->Value >= 0 && l->Value < NCat) {
        int c = l->Value, i;
        char m[100];
        sprintf(m, "Delete the category \"%s\"?\n\nIts transactions keep their amounts, with no category.", Cat[c].Name);
        if (MessageBox(w, "Apex Cash", m, ICO_QUESTION, MB_YESNO) == ID_YES) {
            for (i = 0; i < NTr; i++) { if (Tr[i].Cat == c) Tr[i].Cat = CAT_NONE; else if (Tr[i].Cat > c) Tr[i].Cat--; }
            for (i = 0; i < NBill; i++) { if (Bill[i].Cat == c) Bill[i].Cat = CAT_NONE; else if (Bill[i].Cat > c) Bill[i].Cat--; }
            memmove(&Cat[c], &Cat[c + 1], (NCat - c - 1) * sizeof(CAT)); NCat--;
            Changed(); CatsList(w);
        }
    }
    if (Id == 14 || Id == ID_CANCEL) WinDestroy(w);
}
void CatsDestroy(WIN *w) { (void)w; CatWin = NULL; }
static void Categories(void)
{
    WIN *w;
    if (CatWin) { WinActivate(CatWin); return; }
    w = WinCreate("Categories", ICO_CASH, 0, 0, 2 * FRAME + 380, 2 * FRAME + CAPTION + 300, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG);
    if (!w) return;
    CatWin = w; WinCenter(w);
    w->Paint = CatsPaint; w->Command = CatsCommand; w->Destroy = CatsDestroy;
    AddCtrl(w, CT_LIST, 10, 12, 12, 250, 276, "")->Value = 0;
    AddCtrl(w, CT_BUTTON, 11, 272, 12, 96, 24, "&New...");
    AddCtrl(w, CT_BUTTON, 12, 272, 42, 96, 24, "&Rename...");
    AddCtrl(w, CT_BUTTON, 13, 272, 72, 96, 24, "&Delete");
    AddCtrl(w, CT_BUTTON, 14, 272, 264, 96, 24, "&Close");
    CatsList(w);
    WinShow(w);
}

/* ------------------------------------------------------------------ reports: charts */
static WIN *RepWin;
static int RepPeriod;           /* 0 this month, 1 this year, 2 all of it */
static const BYTE SliceCol[] = { CUBE(5, 1, 1), CUBE(1, 2, 5), CUBE(1, 4, 1), CUBE(5, 4, 0), CUBE(3, 1, 4), CUBE(0, 4, 4), CUBE(5, 2, 0), CUBE(2, 2, 2), CUBE(5, 2, 4), CUBE(2, 4, 5), CUBE(4, 4, 2), CUBE(1, 1, 2) };
static const char *PeriodNames[] = { "This month", "This year", "Everything" };

static BOOL InPeriod(TRANS FAR *e, int y, int m)
{
    if (RepPeriod == 0) return e->Y == y && e->M == m;
    if (RepPeriod == 1) return e->Y == y;
    return TRUE;
}

/* atan2 without the maths chip: a quarter-turn's 256 steps from a table of the tangent */
static int Angle1024(int dx, int dy)        /* 0..1023 round from 3 o'clock, clockwise (screen y down) */
{
    static int tab[257];
    static BOOL made;
    int ax = abs(dx), ay = abs(dy), a, lo, hi;
    long r;
    if (!made) {
        int i;
        for (i = 0; i <= 256; i++) { double t = (i * 3.14159265 / 2.0) / 256.0; tab[i] = i == 256 ? 32767 : (int)MIN(32767.0, 1024.0 * sin(t) / cos(t)); }
        made = TRUE;
    }
    if (!ax && !ay) return 0;
    r = ax ? (long)ay * 1024 / ax : 32767;
    if (r > 32767) r = 32767;
    lo = 0; hi = 256;
    while (lo < hi) { int mid = (lo + hi) / 2; if (tab[mid] < r) lo = mid + 1; else hi = mid; }
    a = lo;
    if (dx >= 0 && dy >= 0) return a;
    if (dx < 0 && dy >= 0) return 512 - a;
    if (dx < 0) return 512 + a;
    return (1024 - a) & 1023;
}

static long Pie[MAXCAT];
static int PieCat[MAXCAT], NPie;
static void PieData(int y, int m)
{
    int i, j;
    long t[MAXCAT];
    memset(t, 0, sizeof(t));
    for (i = 0; i < NTr; i++) if (Tr[i].Amount < 0 && Tr[i].Cat >= 0 && !Cat[Tr[i].Cat].Income && InPeriod(&Tr[i], y, m)) t[Tr[i].Cat] -= Tr[i].Amount;
    NPie = 0;
    for (i = 0; i < NCat; i++) if (t[i] > 0) { Pie[NPie] = t[i]; PieCat[NPie++] = i; }
    for (i = 1; i < NPie; i++) for (j = i; j > 0 && Pie[j] > Pie[j - 1]; j--) { long a = Pie[j]; int c = PieCat[j]; Pie[j] = Pie[j - 1]; PieCat[j] = PieCat[j - 1]; Pie[j - 1] = a; PieCat[j - 1] = c; }
    if (NPie > 12) { long rest = 0; for (i = 11; i < NPie; i++) rest += Pie[i]; Pie[11] = rest; PieCat[11] = -1; NPie = 12; }
}

static void DrawPie(RECT r, int y, int m)
{
    CANVAS cv;
    int R = MIN(r.w / 2 - 150, r.h / 2 - 10), i, x, yy;
    long total = 0, acc = 0;
    int ends[12];
    if (R > 110) R = 110;
    PieData(y, m);
    for (i = 0; i < NPie; i++) total += Pie[i];
    if (!total) { DrawTextCenter(&FontUi, r, "Nothing spent in this time.", C_GREY); return; }
    for (i = 0; i < NPie; i++) { acc += Pie[i]; ends[i] = (int)(acc * 1024 / total); }
    if (R < 20) return;
    if (!CanvasMake(&cv, 2 * R + 1, 2 * R + 1)) { DrawTextCenter(&FontUi, r, "There isn't enough memory to draw the chart.", C_GREY); return; }
    CanvasFill(&cv, 0, 0, cv.W, cv.H, Sc.Face);
    for (yy = -R; yy <= R; yy++)
        for (x = -R; x <= R; x++) {
            if ((long)x * x + (long)yy * yy > (long)R * R) continue;
            {
                int a = (Angle1024(x, yy) + 256) & 1023, k = 0;     /* (from 12 o'clock) */
                while (k < NPie - 1 && a >= ends[k]) k++;
                cv.Px[(unsigned)(yy + R) * cv.W + x + R] = SliceCol[k % 12];
            }
        }
    {
        int cx = r.x + 20 + R, cy = r.y + r.h / 2;
        int j;
        for (j = 0; j < cv.H; j++) BlitRow(cx - R, cy - R + j, cv.W, cv.Px + (unsigned)j * cv.W, FALSE);
        Ellipse(cx - R, cy - R, 2 * R + 1, 2 * R + 1, C_BLACK, FALSE);
        CanvasFree(&cv);
        /* the key */
        for (i = 0; i < NPie; i++) {
            char a[24], t[64];
            int ky = r.y + 12 + i * 20, kx = cx + R + 30;
            FillRect(kx, ky + 2, 12, 12, SliceCol[i % 12]); FrameRect(kx, ky + 2, 12, 12, C_BLACK);
            Money(a, Pie[i]);
            sprintf(t, "%s  %s  (%ld%%)", PieCat[i] >= 0 ? Cat[PieCat[i]].Name : "Everything else", a, Pie[i] * 100 / total);
            DrawText(&FontUi, kx + 18, ky + 1, t, C_BLACK);
        }
    }
}

static void DrawBars(RECT r, int y, int m)
{
    /* the last six months: what came in (green) beside what went out (red) */
    long in[6], out[6], top = 1;
    int k, i, bw, gx;
    static const char *mn[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    for (k = 0; k < 6; k++) {
        int yy = y, mm = m - (5 - k);
        while (mm < 1) { mm += 12; yy--; }
        in[k] = out[k] = 0;
        for (i = 0; i < NTr; i++) if (Tr[i].Y == yy && Tr[i].M == mm && Tr[i].Cat != CAT_TRANSFER) { if (Tr[i].Amount > 0) in[k] += Tr[i].Amount; else out[k] -= Tr[i].Amount; }
        top = MAX(top, MAX(in[k], out[k]));
    }
    gx = r.x + 70;
    bw = (r.w - 100) / 6;
    {
        char t[24];
        Money(t, top); DrawText(&FontUi, r.x + 4, r.y + 10, t, C_GREY);
        HLine(gx, r.y + 16, r.w - 90, CUBE(4, 4, 4));
        HLine(gx, r.y + r.h - 40, r.w - 90, C_BLACK);
        DrawText(&FontUi, r.x + 4, r.y + r.h - 46, "$0", C_GREY);
    }
    for (k = 0; k < 6; k++) {
        int x = gx + k * bw + 10, hh = r.h - 56, yy = y, mm = m - (5 - k), hi, ho;
        while (mm < 1) { mm += 12; yy--; }
        hi = (int)(in[k] * hh / top); ho = (int)(out[k] * hh / top);
        FillRect(x, r.y + r.h - 40 - hi, bw / 2 - 6, hi, CUBE(1, 4, 1)); FrameRect(x, r.y + r.h - 40 - hi, bw / 2 - 6, hi + 1, C_BLACK);
        FillRect(x + bw / 2 - 6, r.y + r.h - 40 - ho, bw / 2 - 6, ho, CUBE(5, 1, 1)); FrameRect(x + bw / 2 - 6, r.y + r.h - 40 - ho, bw / 2 - 6, ho + 1, C_BLACK);
        DrawText(&FontUi, x + bw / 2 - 18, r.y + r.h - 34, mn[mm - 1], C_BLACK);
    }
    FillRect(r.x + r.w - 170, r.y + r.h - 18, 12, 12, CUBE(1, 4, 1)); DrawText(&FontUi, r.x + r.w - 154, r.y + r.h - 19, "In", C_BLACK);
    FillRect(r.x + r.w - 110, r.y + r.h - 18, 12, 12, CUBE(5, 1, 1)); DrawText(&FontUi, r.x + r.w - 94, r.y + r.h - 19, "Out", C_BLACK);
}

static void DrawBudget(RECT r, int y, int m)
{
    int i, n = 0, rowh = 20;
    long top = 1;
    for (i = 0; i < NCat; i++) if (!Cat[i].Income && (Cat[i].Budget || Spent(i, y, m))) top = MAX(top, MAX(Cat[i].Budget, Spent(i, y, m)));
    for (i = 0; i < NCat; i++) {
        long s, b;
        int yy, wb, ws, bx = r.x + 140, bwid = r.w - 240;
        char t[24];
        if (Cat[i].Income) continue;
        s = Spent(i, y, m); b = Cat[i].Budget;
        if (!s && !b) continue;
        yy = r.y + 8 + n * rowh;
        if (yy + rowh > r.y + r.h) break;
        DrawTextFit(&FontUi, r.x + 8, yy + 2, Cat[i].Name, C_BLACK, 128);
        wb = (int)(b * bwid / top); ws = (int)(s * bwid / top);
        FillRect(bx, yy + 2, ws, 8, b && s > b ? CUBE(5, 1, 1) : CUBE(1, 3, 5));
        if (b) { FrameRect(bx, yy + 11, MAX(1, wb), 5, C_BLACK); FillRect(bx + 1, yy + 12, MAX(0, wb - 2), 3, CUBE(4, 4, 4)); }
        Money(t, s);
        DrawText(&FontUi, bx + bwid + 8, yy + 2, t, b && s > b ? C_MAROON : C_BLACK);
        n++;
    }
    if (!n) DrawTextCenter(&FontUi, r, "Set a budget (View, Budget) and spend a little: they show here.", C_GREY);
    else DrawText(&FontUi, r.x + 8, r.y + r.h - 18, "Bars: spent this month (red when it's over).  Boxes: the budget.", C_GREY);
}

void RepCtrlDraw(WIN *w, CTRL *c, RECT r)
{
    int y, m, d;
    (void)w;
    Today(&y, &m, &d);
    FillRect(r.x, r.y, r.w, r.h, Sc.Face);
    if (c->Id != 20) return;
    switch (FindCtrl(w, 5)->Value) {
    case 0: DrawPie(r, y, m); break;
    case 1: DrawBars(r, y, m); break;
    case 2: DrawBudget(r, y, m); break;
    }
}
void RepPaint(WIN *w) { FillRect(w->Client.x, w->Client.y, w->Client.w, w->Client.h, Sc.Face); }
void RepCommand(WIN *w, int Id)
{
    if (Id == 5) { CtrlInvalidate(w, FindCtrl(w, 20)); { CTRL *p = FindCtrl(w, 6); if (FindCtrl(w, 5)->Value == 0) p->Flags &= ~CF_HIDDEN; else p->Flags |= CF_HIDDEN; InvalidateWin(w); } }
    if (Id == 6) { RepPeriod = FindCtrl(w, 6)->Value; CtrlInvalidate(w, FindCtrl(w, 20)); }
    if (Id == 7) {          /* the chart to Apex Books, as figures */
        char p[96];
        FILE *f;
        int y, m, d, i;
        Today(&y, &m, &d);
        PieData(y, m);
        sprintf(p, "%s\\SPENDING.CSV", MyDocs);
        if ((f = fopen(p, "w")) != NULL) {
            fprintf(f, "Category,Spent\n");
            for (i = 0; i < NPie; i++) fprintf(f, "\"%s\",%ld.%02ld\n", PieCat[i] >= 0 ? Cat[PieCat[i]].Name : "Everything else", Pie[i] / 100, Pie[i] % 100);
            fclose(f);
            MessageBox(w, "Apex Cash", "The spending figures are in My Documents as SPENDING.CSV:\nApex Books opens it.", ICO_INFO, MB_OK);
        }
    }
    if (Id == ID_CANCEL || Id == 8) WinDestroy(w);
}
void RepDestroy(WIN *w) { (void)w; RepWin = NULL; }
static void Reports(void)
{
    static const char *tabs[] = { "Where It Goes", "In and Out", "Budget" };
    WIN *w;
    CTRL *c;
    if (RepWin) { WinActivate(RepWin); return; }
    w = WinCreate("Apex Cash Reports", ICO_CASH, 0, 0, 2 * FRAME + 560, 2 * FRAME + CAPTION + 330, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG);
    if (!w) return;
    RepWin = w; WinCenter(w);
    w->Paint = RepPaint; w->Command = RepCommand; w->Destroy = RepDestroy; w->CtrlDraw = RepCtrlDraw;
    c = AddCtrl(w, CT_TABS, 5, 8, 8, 544, 284, ""); c->Items = tabs; c->Count = 3; c->Value = 0;
    AddCtrl(w, CT_CUSTOM, 20, 18, 36, 524, 248, "");
    c = AddCtrl(w, CT_COMBO, 6, 8, 298, 140, 22, ""); c->Items = PeriodNames; c->Count = 3; c->Value = RepPeriod;
    AddCtrl(w, CT_BUTTON, 7, 330, 298, 120, 24, "To Apex &Books");
    AddCtrl(w, CT_BUTTON, 8, 458, 298, 94, 24, "&Close");
    WinShow(w);
}

/* ------------------------------------------------------------------ export */
static void Export(void)
{
    char p[96], d[16], a[24];
    FILE *f;
    int i;
    sprintf(p, "%s\\CASH.CSV", MyDocs);
    if (!FileDialog(Main, TRUE, "Export to Apex Books", "*.CSV", p)) return;
    if ((f = fopen(p, "w")) == NULL) { MessageBox(Main, "Apex Cash", "Apex Cash couldn't write that file.", ICO_ERROR, MB_OK); return; }
    fprintf(f, "Date,Account,Payee,Category,Amount,Memo\n");
    for (i = 0; i < NTr; i++) {
        TRANS e;
        _fmemcpy(&e, &Tr[i], sizeof(e));
        DateText(d, e.Y, e.M, e.D);
        sprintf(a, "%s%ld.%02ld", e.Amount < 0 ? "-" : "", labs(e.Amount) / 100, labs(e.Amount) % 100);
        fprintf(f, "%s,\"%s\",\"%s\",\"%s\",%s,\"%s\"\n", d, Acct[e.Acct].Name, e.Payee, e.Cat == CAT_TRANSFER ? "Transfer" : CatName(e.Cat), a, e.Memo);
    }
    fclose(f);
    MessageBox(Main, "Apex Cash", "The transactions are saved. Open the file in Apex Books to work with the figures.", ICO_INFO, MB_OK);
}

/* ------------------------------------------------------------------ the main window's menus and buttons */
static MENUITEM FileItems[] = { { "&New Account...", CM_NEWACCT, -1 }, { "Account &Details...", CM_RENACCT, -1 }, { "&Delete Account...", CM_DELACCT, -1 },
    { "-" }, { "&Export to Apex Books...", CM_EXPORT, -1 }, { "-" }, { "E&xit", CM_EXIT, -1 }, { NULL } };
static MENUITEM EditItems[] = { { "&New Transaction\tIns", CM_NEWTR, -1 }, { "&Edit Transaction\tEnter", CM_EDITTR, -1 }, { "&Delete Transaction\tDel", CM_DELTR, -1 },
    { "-" }, { "&Transfer Money...", CM_TRANSFER, -1 }, { "Mark &Cleared\tSpace", CM_CLEAR, -1 }, { NULL } };
static MENUITEM ViewItems[] = { { "&Bills...", CM_BILLS, -1 }, { "&Reports...", CM_REPORTS, -1 }, { "B&udget...", CM_BUDGET, -1 }, { "-" }, { "&Categories...", CM_CATS, -1 }, { NULL } };
static MENUITEM HelpItems[] = { { "Apex Cash &Help", CM_HELP, -1 }, { "-" }, { "&About Apex Cash", CM_ABOUT, -1 }, { NULL } };
static MENU CashMenu[] = { { "&File", FileItems }, { "&Edit", EditItems }, { "&View", ViewItems }, { "&Help", HelpItems }, { NULL } };

void CashCommand(WIN *w, int Id)
{
    switch (Id) {
    case CM_NEWACCT: NewAccount(); break;
    case CM_RENACCT: RenameAccount(); break;
    case CM_DELACCT: DeleteAccount(); break;
    case CM_EXPORT: Export(); break;
    case CM_EXIT: WinClose(w); break;
    case CM_NEWTR: TrDialog(-1); break;
    case CM_EDITTR: if (Sel >= 0) TrDialog(Sel); break;
    case CM_DELTR:
        if (Sel >= 0 && Sel < NRows) {
            int i = Rows[Sel], k;
            TRANS e;
            _fmemcpy(&e, &Tr[i], sizeof(e));
            if (MessageBox(w, "Apex Cash", e.Cat == CAT_TRANSFER ? "Delete this transfer (from both accounts)?" : "Delete this transaction?", ICO_QUESTION, MB_YESNO) != ID_YES) break;
            DeleteAt(i);
            if (e.Cat == CAT_TRANSFER && (k = FindId(e.Link)) >= 0) DeleteAt(k);
            Changed();
        }
        break;
    case CM_TRANSFER: Transfer(); break;
    case CM_CLEAR: if (Sel >= 0 && Sel < NRows) { Tr[Rows[Sel]].Cleared = !Tr[Rows[Sel]].Cleared; Changed(); } break;
    case CM_BILLS: Bills(); break;
    case CM_REPORTS: Reports(); break;
    case CM_BUDGET: Budget(); break;
    case CM_CATS: Categories(); break;
    case CM_HELP: AppHelp(w); break;
    case CM_ABOUT: AppAbout(w); break;
    }
}

void CashResized(WIN *w)
{
    int i;
    for (i = 0; i < w->NCtrl; i++) (void)i;
    InvalidateWin(w);
}
BOOL CashClose(WIN *w) { (void)w; if (Dirty) Save(); return TRUE; }
void CashDestroy(WIN *w) { (void)w; Main = NULL; if (BillWin) WinDestroy(BillWin); if (BudWin) WinDestroy(BudWin); if (RepWin) WinDestroy(RepWin); if (CatWin) WinDestroy(CatWin); }

static void OpenCash(const char *Arg)
{
    WIN *w;
    static const char *bt[] = { "New", "Edit", "Delete", "Transfer", "Bills", "Reports", "Budget" };
    static const int bid[] = { CM_NEWTR, CM_EDITTR, CM_DELTR, CM_TRANSFER, CM_BILLS, CM_REPORTS, CM_BUDGET };
    int i;
    (void)Arg;
    if (Main) { WinActivate(Main); return; }
    if (!Tr && (Tr = (TRANS FAR *)_fmalloc(sizeof(TRANS) * MAXTR)) == NULL) { MessageBox(NULL, "Apex Cash", "There isn't enough memory for Apex Cash.", ICO_ERROR, MB_OK); return; }
    AppDataPath(DataPath, "CASH.ACS");
    Load();
    SortTr();
    w = WinCreate("Apex Cash", ICO_CASH, 20, 16, MIN(ScreenW - 40, 2 * FRAME + 800), MIN(WorkArea.h - 30, 2 * FRAME + CAPTION + MENUH + 460), WS_NORMAL);
    if (!w) return;
    Main = w;
    w->Menu = CashMenu;
    w->MinW = 600; w->MinH = 300;
    w->Paint = CashPaint; w->Mouse = CashMouse; w->Key = CashKey; w->Command = CashCommand; w->Close = CashClose; w->Destroy = CashDestroy; w->Resized = CashResized;
    WinLayout(w);
    for (i = 0; i < 7; i++) AddCtrl(w, CT_BUTTON, bid[i], 6 + i * 78, 3, 74, 23, bt[i]);
    CurAcct = 0;
    MakeRows();
    Sel = NRows - 1; Top = 0;
    ScrollTo(w, Sel);
    w->Focus = -1;
    WinShow(w);
    WinActivate(w);
    Flush();
    if (!NAcct) {
        MessageBox(w, "Welcome to Apex Cash", "Apex Cash keeps track of your money: what's in each account, where it goes, and the bills to come.\n\n"
                   "To start, make your first account - your checking account, say - with the balance it has now.", ICO_CASH, MB_OK);
        NewAccount();
    } else BillsDueCheck();
}

static MENUITEM StartMenu[] = { { "&Account Register", 4000, ICO_CASH }, { "&Bills", 4001, ICO_CALENDAR }, { "&Reports", 4002, ICO_IMAGE }, { "B&udget", 4003, ICO_ABK }, { NULL } };
static void StartCmd(int Id)
{
    if (Id == 4000) OpenCash("");
    if (!Main) return;
    if (Id == 4001) Bills();
    if (Id == 4002) Reports();
    if (Id == 4003) Budget();
}

XAPP App = { "Apex Cash", ICO_CASH, NULL, StartMenu, StartCmd, OpenCash,
    "Apex Cash keeps your accounts.\n\n"
    "The accounts are on the left; click one to see its register: each payment and deposit, with the balance after it. "
    "New (or Ins) enters a transaction; double-click one (or Enter) to change it; Space marks it cleared when it's on the bank's statement.\n\n"
    "Transfer moves money between your accounts. Bills keeps the payments that come round again and tells you when they're due; "
    "Pay Now puts one in the register. Budget sets what you mean to spend each month on each category, and Reports draws "
    "where the money goes, what came in against what went out, and the budget against the spending.\n\n"
    "File, Export puts the transactions in a file Apex Books opens." };
