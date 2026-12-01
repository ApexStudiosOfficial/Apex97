/*
 * obooks.c - Apex Books, the worksheet: three sheets of 26 columns by 200 rows; numbers, text and
 * formulas (=A1*2, =SUM(B2:B9), IF, AVERAGE, MIN, MAX, ROUND...), recalculated as you type; number
 * formats, bold and italic, alignment, colours, column widths; AutoSum, sorting, filling down, inserting
 * and deleting rows and columns (the formulas follow), and a chart of the figures. Workbooks are .ABK
 * (and .CSV for plain values).
 */
#include "office/office.h"
#include <math.h>

#define NCOLS 26
#define NROWS 200
#define NSHEETS 3
#define MAXCELLS 1200
#define ROWH 17
#define HEADW 34
#define NOCELL 0xFFFF

enum { FM_GENERAL, FM_NUMBER, FM_CURRENCY, FM_PERCENT, FM_COMMA };
enum { AL_GENERAL, AL_LEFT, AL_CENTRE, AL_RIGHT };
enum { K_EMPTY, K_NUM, K_TEXT, K_ERR };

typedef struct {
    BYTE Sheet, Col; WORD Row;
    BYTE Fmt, Dec, Align, Style, Fore, Back;
    char FAR *Src;
    double Val;
    char FAR *Str;              /* a text result */
    BYTE Kind, Busy;
    WORD Pass;
} CELL;

typedef struct { BYTE t; double n; char s[64]; } VAL;

enum { BK_NEW = 1, BK_OPEN, BK_CLOSE, BK_SAVE, BK_SAVEAS, BK_PRINT, BK_EXIT, BK_UNDO, BK_CUT, BK_COPY, BK_PASTE,
       BK_FILLDOWN, BK_FILLRIGHT, BK_CLEARALL, BK_CLEARFMT, BK_CLEAR, BK_DELROW, BK_DELCOL, BK_FIND,
       BK_FORMULABAR, BK_INSROW, BK_INSCOL, BK_CHART, BK_FUNCTION, BK_FMTCELLS, BK_COLWIDTH, BK_AUTOFIT,
       BK_SORTUP, BK_SORTDOWN, BK_HELP, BK_ABOUT, BK_BOLD, BK_ITALIC, BK_UNDER, BK_LEFT, BK_CENTRE, BK_RIGHT,
       BK_MERGE, BK_CURRENCY, BK_PERCENT, BK_COMMA, BK_DECINC, BK_DECDEC, BK_SUM, BK_FILL, BK_FORE, BK_SELALL,
       BK_RENAME, BK_FACE = 60, BK_SIZE, BK_XCALC = 70, BK_REMIND };

static MENUITEM BFile[] = { { "&New...\tCtrl+N", BK_NEW, -1 }, { "&Open...\tCtrl+O", BK_OPEN, -1 }, { "&Close", BK_CLOSE, -1 }, { "-" },
    { "&Save\tCtrl+S", BK_SAVE, -1 }, { "Save &As...", BK_SAVEAS, -1 }, { "-" }, { "&Print...\tCtrl+P", BK_PRINT, -1 }, { "-" }, { "E&xit", BK_EXIT, -1 }, { NULL } };
static MENUITEM BFillItems[] = { { "&Down\tCtrl+D", BK_FILLDOWN, -1 }, { "&Right\tCtrl+R", BK_FILLRIGHT, -1 }, { NULL } };
static MENU BFillMenu = { "Fill", BFillItems };
static MENUITEM BClearItems[] = { { "&All", BK_CLEARALL, -1 }, { "&Formats", BK_CLEARFMT, -1 }, { "&Contents\tDel", BK_CLEAR, -1 }, { NULL } };
static MENU BClearMenu = { "Clear", BClearItems };
static MENUITEM BEdit[] = { { "&Undo\tCtrl+Z", BK_UNDO, -1 }, { "-" }, { "Cu&t\tCtrl+X", BK_CUT, -1 }, { "&Copy\tCtrl+C", BK_COPY, -1 },
    { "&Paste\tCtrl+V", BK_PASTE, -1 }, { "F&ill", 0, -1, &BFillMenu }, { "Cle&ar", 0, -1, &BClearMenu }, { "-" },
    { "&Delete Row", BK_DELROW, -1 }, { "Delete Co&lumn", BK_DELCOL, -1 }, { "-" }, { "&Find...\tCtrl+F", BK_FIND, -1 }, { NULL } };
static MENUITEM BView[] = { { "&Formula Bar", BK_FORMULABAR, -1, NULL, MF_CHECK }, { NULL } };
static MENUITEM BInsert[] = { { "&Rows", BK_INSROW, -1 }, { "&Columns", BK_INSCOL, -1 }, { "-" }, { "C&hart...", BK_CHART, -1 },
    { "&Function...", BK_FUNCTION, -1 }, { "-" }, { "Rena&me Sheet...", BK_RENAME, -1 }, { NULL } };
static MENUITEM BFormat[] = { { "C&ells...\tCtrl+1", BK_FMTCELLS, -1 }, { "Column &Width...", BK_COLWIDTH, -1 }, { "&AutoFit Column", BK_AUTOFIT, -1 }, { NULL } };
static MENUITEM BData[] = { { "Sort &Ascending", BK_SORTUP, -1 }, { "Sort &Descending", BK_SORTDOWN, -1 },
    { "-" }, { "Apex &Calc...\tCtrl+Shift+C", BK_XCALC, -1 }, { "Remind Me to &Finish...", BK_REMIND, -1 }, { NULL } };
static MENUITEM BHelp[] = { { "Apex Books &Help", BK_HELP, -1 }, { "-" }, { "&About Apex Books", BK_ABOUT, -1 }, { NULL } };
static MENU BMenu[] = { { "&File", BFile }, { "&Edit", BEdit }, { "&View", BView }, { "&Insert", BInsert }, { "F&ormat", BFormat },
    { "&Data", BData }, { "&Help", BHelp }, { NULL } };

static const TBITEM BBar1[] = { { TB_NEW, BK_NEW }, { TB_OPEN, BK_OPEN }, { TB_SAVE, BK_SAVE }, { TBSEP }, { TB_PRINT, BK_PRINT }, { TBSEP },
    { TB_CUT, BK_CUT }, { TB_COPY, BK_COPY }, { TB_PASTE, BK_PASTE }, { TBSEP }, { TB_UNDO, BK_UNDO }, { TBSEP },
    { TB_SUM, BK_SUM }, { TB_FX, BK_FUNCTION }, { TB_SORTUP, BK_SORTUP }, { TB_SORTDOWN, BK_SORTDOWN }, { TBSEP }, { TB_CHART, BK_CHART },
    { TBSEP }, { TB_HELP, BK_HELP }, { TBEND } };
static const TBITEM BBar2[] = { { TB_BOLD, BK_BOLD }, { TB_ITALIC, BK_ITALIC }, { TB_UNDERLINE, BK_UNDER }, { TBSEP },
    { TB_ALEFT, BK_LEFT }, { TB_ACENTER, BK_CENTRE }, { TB_ARIGHT, BK_RIGHT }, { TB_MERGE, BK_MERGE }, { TBSEP },
    { TB_CURRENCY, BK_CURRENCY }, { TB_PERCENT, BK_PERCENT }, { TB_COMMA, BK_COMMA }, { TB_DECINC, BK_DECINC }, { TB_DECDEC, BK_DECDEC },
    { TBSEP }, { TB_BORDERS, BK_FMTCELLS }, { TB_FILLCOLOR, BK_FILL }, { TB_FONTCOLOR, BK_FORE }, { TBEND } };

typedef struct {
    OFRAME F;
    WORD FAR *Grid;                 /* [sheet][row][col]: a cell's number in Cells, or NOCELL */
    CELL FAR *Cells;
    int NCells;
    BYTE ColW[NSHEETS][NCOLS];
    char SheetName[NSHEETS][16];
    int Sheet;
    int CurC, CurR, AncC, AncR;     /* the active cell, the other corner of the selection */
    int TopR, LeftC;
    BOOL Editing, EditFresh;
    char Edit[128];
    int EditCaret;
    BOOL Dirty, ShowBar;
    char Path[96];
    int Untitled;
    WORD Pass;
    /* undo: one cell's previous contents */
    int UC, UR, US; char USrc[128]; BOOL UHave;
    int DragCol, DragX, Selecting, PointFrom;
    BOOL CaretOn;
} BOOK;
#define B(w) ((BOOK FAR *)(w)->Data)

static int UntitledN;
static BOOK FAR *Cur;           /* the workbook being calculated */

/* ------------------------------------------------------------------ cells */
WORD FAR *Slot(BOOK FAR *b, int s, int r, int c) { return &b->Grid[((long)s * NROWS + r) * NCOLS + c]; }
CELL FAR *CellAt(BOOK FAR *b, int s, int r, int c)
{
    WORD i;
    if (r < 0 || r >= NROWS || c < 0 || c >= NCOLS) return NULL;
    i = *Slot(b, s, r, c);
    return i == NOCELL ? NULL : &b->Cells[i];
}

CELL FAR *CellMake(BOOK FAR *b, int s, int r, int c)
{
    CELL FAR *e = CellAt(b, s, r, c);
    int i;
    if (e) return e;
    for (i = 0; i < b->NCells; i++) if (b->Cells[i].Kind == K_EMPTY && !b->Cells[i].Src && b->Cells[i].Sheet == 0xFF) break;
    if (i >= b->NCells) { if (b->NCells >= MAXCELLS) return NULL; i = b->NCells++; }
    e = &b->Cells[i];
    _fmemset(e, 0, sizeof(CELL));
    e->Sheet = (BYTE)s; e->Row = (WORD)r; e->Col = (BYTE)c;
    *Slot(b, s, r, c) = (WORD)i;
    return e;
}

void CellFree(BOOK FAR *b, CELL FAR *e)
{
    if (!e) return;
    if (e->Src) _ffree(e->Src);
    if (e->Str) _ffree(e->Str);
    *Slot(b, e->Sheet, e->Row, e->Col) = NOCELL;
    _fmemset(e, 0, sizeof(CELL));
    e->Sheet = 0xFF;
}

void SetSrc(BOOK FAR *b, int s, int r, int c, const char *Src)
{
    CELL FAR *e = CellAt(b, s, r, c);
    if (!Src[0]) {      /* emptied: the cell stays only for its format */
        if (!e) return;
        if (e->Src) { _ffree(e->Src); e->Src = NULL; }
        if (!e->Fmt && !e->Style && !e->Align && !e->Fore && !e->Back) CellFree(b, e);
        return;
    }
    if (!(e = CellMake(b, s, r, c))) return;
    if (e->Src) _ffree(e->Src);
    e->Src = (char FAR *)OAlloc(strlen(Src) + 1);
    if (e->Src) _fstrcpy(e->Src, Src);
}

void GetSrc(BOOK FAR *b, int s, int r, int c, char *Out, int Max)
{
    CELL FAR *e = CellAt(b, s, r, c);
    Out[0] = 0;
    if (e && e->Src) { _fstrncpy(Out, e->Src, Max - 1); Out[Max - 1] = 0; }
}

void ColName(int c, char *Out) { Out[0] = (char)('A' + c); Out[1] = 0; }
void RefName(int c, int r, char *Out) { sprintf(Out, "%c%d", 'A' + c, r + 1); }

/* ------------------------------------------------------------------ formulas */
static const char *P;           /* where the parser is */
static int ES;                  /* the sheet the formula is on */
static int Err;                 /* 0, or which error: 1 #DIV/0!  2 #VALUE!  3 #NAME?  4 #REF!  5 #CIRC! */
static const char *ErrText[] = { "", "#DIV/0!", "#VALUE!", "#NAME?", "#REF!", "#CIRC!" };

void Eval(CELL FAR *e);
void Expr(VAL *v);
void Skip(void) { while (*P == ' ') P++; }

BOOL ParseRef(const char **pp, int *c, int *r)
{
    const char *p = *pp;
    int col, row = 0;
    if (*p == '$') p++;
    if (!isalpha((BYTE)*p)) return FALSE;
    col = toupper((BYTE)*p) - 'A'; p++;
    if (isalpha((BYTE)*p)) return FALSE;
    if (*p == '$') p++;
    if (!isdigit((BYTE)*p)) return FALSE;
    while (isdigit((BYTE)*p)) row = row * 10 + (*p++ - '0');
    if (isalpha((BYTE)*p) || *p == '(') return FALSE;
    *c = col; *r = row - 1; *pp = p;
    return TRUE;
}

void CellVal(int c, int r, VAL *v)
{
    CELL FAR *e;
    v->t = K_NUM; v->n = 0; v->s[0] = 0;
    if (c < 0 || c >= NCOLS || r < 0 || r >= NROWS) { Err = 4; return; }
    e = CellAt(Cur, ES, r, c);
    if (!e || !e->Src) { v->t = K_EMPTY; return; }
    Eval(e);
    if (e->Kind == K_ERR) { if (!Err) Err = (int)e->Val; return; }
    if (e->Kind == K_TEXT) { v->t = K_TEXT; _fstrncpy(v->s, e->Str ? e->Str : (char FAR *)"", 63); v->s[63] = 0; }
    else v->n = e->Val;
}

double Num(VAL *v)
{
    if (v->t == K_TEXT) { char *end; double d = strtod(v->s, &end); if (*end || !v->s[0]) { if (!Err) Err = 2; return 0; } return d; }
    return v->n;
}

/* a function's arguments: ranges and values, folded by Kind */
enum { F_SUM, F_AVG, F_MIN, F_MAX, F_COUNT };
void Fold(int Kind, VAL *out)
{
    double acc = Kind == F_MIN ? 1e300 : Kind == F_MAX ? -1e300 : 0;
    long n = 0;
    for (;;) {
        int c1, r1, c2, r2;
        const char *save;
        Skip();
        save = P;
        if (ParseRef(&P, &c1, &r1) && *P == ':' && (P++, ParseRef(&P, &c2, &r2))) {
            int r, c;
            for (r = MIN(r1, r2); r <= MAX(r1, r2); r++)
                for (c = MIN(c1, c2); c <= MAX(c1, c2); c++) {
                    VAL v;
                    CellVal(c, r, &v);
                    if (v.t != K_NUM) continue;
                    n++;
                    if (Kind == F_MIN) { if (v.n < acc) acc = v.n; }
                    else if (Kind == F_MAX) { if (v.n > acc) acc = v.n; }
                    else acc += v.n;
                }
        } else {
            VAL v;
            P = save;
            Expr(&v);
            if (v.t == K_NUM || v.t == K_TEXT) {
                double d = Num(&v);
                n++;
                if (Kind == F_MIN) { if (d < acc) acc = d; }
                else if (Kind == F_MAX) { if (d > acc) acc = d; }
                else acc += d;
            }
        }
        Skip();
        if (*P == ',') { P++; continue; }
        break;
    }
    if (*P == ')') P++; else if (!Err) Err = 2;
    out->t = K_NUM;
    switch (Kind) {
    case F_AVG: if (!n) { Err = 1; out->n = 0; } else out->n = acc / n; break;
    case F_COUNT: out->n = (double)n; break;
    case F_MIN: case F_MAX: out->n = n ? acc : 0; break;
    default: out->n = acc;
    }
}

void Args(VAL *a, int Max, int *n)
{
    *n = 0;
    Skip();
    if (*P == ')') { P++; return; }
    for (;;) {
        if (*n < Max) Expr(&a[(*n)++]); else { VAL t; Expr(&t); }
        Skip();
        if (*P == ',') { P++; continue; }
        if (*P == ')') P++; else if (!Err) Err = 2;
        break;
    }
}

void Factor(VAL *v)
{
    Skip();
    v->t = K_NUM; v->n = 0; v->s[0] = 0;
    if (*P == '(') { P++; Expr(v); Skip(); if (*P == ')') P++; return; }
    if (*P == '-') { P++; Factor(v); v->n = -Num(v); v->t = K_NUM; return; }
    if (*P == '+') { P++; Factor(v); return; }
    if (*P == '"') {
        int k = 0;
        P++;
        while (*P && *P != '"') { if (k < 63) v->s[k++] = *P; P++; }
        if (*P == '"') P++;
        v->s[k] = 0; v->t = K_TEXT;
        return;
    }
    if (isdigit((BYTE)*P) || *P == '.') {
        char *end;
        v->n = strtod(P, &end); P = end;
        if (*P == '%') { P++; v->n /= 100; }
        return;
    }
    {
        int c, r;
        const char *q = P;
        if (ParseRef(&q, &c, &r)) { P = q; CellVal(c, r, v); if (v->t == K_EMPTY) { v->t = K_NUM; v->n = 0; } return; }
    }
    if (isalpha((BYTE)*P)) {
        char name[12];
        int k = 0;
        while (isalpha((BYTE)*P) && k < 11) name[k++] = (char)toupper((BYTE)*P++);
        name[k] = 0;
        Skip();
        if (!strcmp(name, "PI")) { if (*P == '(') { P++; Skip(); if (*P == ')') P++; } v->n = 3.14159265358979; return; }
        if (!strcmp(name, "TRUE")) { v->n = 1; return; }
        if (!strcmp(name, "FALSE")) { v->n = 0; return; }
        if (*P != '(') { Err = 3; return; }
        P++;
        if (!strcmp(name, "SUM")) { Fold(F_SUM, v); return; }
        if (!strcmp(name, "AVERAGE")) { Fold(F_AVG, v); return; }
        if (!strcmp(name, "MIN")) { Fold(F_MIN, v); return; }
        if (!strcmp(name, "MAX")) { Fold(F_MAX, v); return; }
        if (!strcmp(name, "COUNT")) { Fold(F_COUNT, v); return; }
        {
            VAL a[3];
            int n;
            Args(a, 3, &n);
            if (!strcmp(name, "ABS") && n == 1) { v->n = fabs(Num(&a[0])); return; }
            if (!strcmp(name, "INT") && n == 1) { v->n = floor(Num(&a[0])); return; }
            if (!strcmp(name, "SQRT") && n == 1) { double d = Num(&a[0]); if (d < 0) Err = 2; else v->n = sqrt(d); return; }
            if (!strcmp(name, "ROUND") && n >= 1) {
                double d = Num(&a[0]), m = pow(10.0, n > 1 ? floor(Num(&a[1])) : 0);
                v->n = (d < 0 ? -floor(-d * m + 0.5) : floor(d * m + 0.5)) / m;
                return;
            }
            if (!strcmp(name, "IF") && n >= 2) {
                *v = Num(&a[0]) != 0 ? a[1] : (n > 2 ? a[2] : a[1]);
                if (Num(&a[0]) == 0 && n < 3) { v->t = K_NUM; v->n = 0; }
                return;
            }
            if (!strcmp(name, "AND")) { int i; v->n = 1; for (i = 0; i < n; i++) if (Num(&a[i]) == 0) v->n = 0; return; }
            if (!strcmp(name, "OR")) { int i; v->n = 0; for (i = 0; i < n; i++) if (Num(&a[i]) != 0) v->n = 1; return; }
            if (!strcmp(name, "NOT") && n == 1) { v->n = Num(&a[0]) == 0; return; }
            if (!strcmp(name, "LEN") && n == 1) { v->n = a[0].t == K_TEXT ? strlen(a[0].s) : 0; return; }
            if ((!strcmp(name, "UPPER") || !strcmp(name, "LOWER")) && n == 1) {
                *v = a[0]; v->t = K_TEXT;
                if (a[0].t == K_NUM) sprintf(v->s, "%g", a[0].n);
                if (name[0] == 'U') strupr(v->s); else strlwr(v->s);
                return;
            }
            Err = 3;
        }
        return;
    }
    Err = 2;
}

void Power(VAL *v)
{
    Factor(v);
    Skip();
    while (*P == '^') { VAL b; P++; Factor(&b); v->n = pow(Num(v), Num(&b)); v->t = K_NUM; Skip(); }
}

void Term(VAL *v)
{
    Power(v);
    for (;;) {
        VAL b;
        char op;
        Skip();
        op = *P;
        if (op != '*' && op != '/') return;
        P++; Power(&b);
        if (op == '*') v->n = Num(v) * Num(&b);
        else { double d = Num(&b); if (d == 0) { if (!Err) Err = 1; v->n = 0; } else v->n = Num(v) / d; }
        v->t = K_NUM;
    }
}

void Sum(VAL *v)
{
    Term(v);
    for (;;) {
        VAL b;
        char op;
        Skip();
        op = *P;
        if (op == '&') {        /* text joined */
            char t[64];
            P++; Term(&b);
            if (v->t == K_NUM) sprintf(t, "%g", v->n); else strcpy(t, v->s);
            if (b.t == K_NUM) sprintf(t + strlen(t), "%.*g", 60 - (int)strlen(t) > 0 ? 15 : 1, b.n); else strncat(t, b.s, 63 - strlen(t));
            strcpy(v->s, t); v->t = K_TEXT;
            continue;
        }
        if (op != '+' && op != '-') return;
        P++; Term(&b);
        v->n = op == '+' ? Num(v) + Num(&b) : Num(v) - Num(&b);
        v->t = K_NUM;
    }
}

void Expr(VAL *v)
{
    char op[3];
    VAL b;
    Sum(v);
    Skip();
    op[0] = op[1] = op[2] = 0;
    if (*P == '=' || *P == '<' || *P == '>') {
        op[0] = *P++;
        if ((op[0] == '<' && (*P == '=' || *P == '>')) || (op[0] == '>' && *P == '=')) op[1] = *P++;
        Sum(&b);
        {
            int cmp;
            if (v->t == K_TEXT || b.t == K_TEXT) cmp = stricmp(v->t == K_TEXT ? v->s : "", b.t == K_TEXT ? b.s : "");
            else cmp = Num(v) < Num(&b) ? -1 : Num(v) > Num(&b);
            v->t = K_NUM;
            if (!strcmp(op, "=")) v->n = cmp == 0;
            else if (!strcmp(op, "<>")) v->n = cmp != 0;
            else if (!strcmp(op, "<")) v->n = cmp < 0;
            else if (!strcmp(op, ">")) v->n = cmp > 0;
            else if (!strcmp(op, "<=")) v->n = cmp <= 0;
            else v->n = cmp >= 0;
        }
    }
}

void Eval(CELL FAR *e)
{
    char src[128];
    if (e->Pass == Cur->Pass) return;
    if (e->Busy) { e->Kind = K_ERR; e->Val = 5; return; }      /* it depends on itself */
    if (e->Str) { _ffree(e->Str); e->Str = NULL; }
    if (!e->Src) { e->Kind = K_EMPTY; e->Pass = Cur->Pass; return; }
    _fstrncpy(src, e->Src, 127); src[127] = 0;
    if (src[0] == '=') {
        VAL v;
        int save = ES, saveErr = Err;
        const char *saveP = P;
        e->Busy = 1;
        ES = e->Sheet; Err = 0; P = src + 1;
        Expr(&v);
        Skip();
        if (*P && !Err) Err = 2;
        e->Busy = 0;
        if (Err) { e->Kind = K_ERR; e->Val = Err; }
        else if (v.t == K_TEXT) { e->Kind = K_TEXT; e->Str = (char FAR *)OAlloc(strlen(v.s) + 1); if (e->Str) _fstrcpy(e->Str, v.s); }
        else { e->Kind = K_NUM; e->Val = v.n; }
        ES = save; Err = saveErr; P = saveP;
    } else {
        char *end;
        double d;
        const char *s = src;
        BOOL pct = FALSE;
        char clean[128];
        int k = 0;
        /* a number as people type them: $1,234.50  12%  -3 */
        while (*s && k < 127) { if (*s != ',' && *s != '$') clean[k++] = *s; s++; }
        clean[k] = 0;
        if (k && clean[k - 1] == '%') { clean[--k] = 0; pct = TRUE; }
        d = strtod(clean, &end);
        if (k && !*end && (isdigit((BYTE)clean[0]) || clean[0] == '-' || clean[0] == '.')) { e->Kind = K_NUM; e->Val = pct ? d / 100 : d; }
        else { e->Kind = K_TEXT; e->Str = (char FAR *)OAlloc(strlen(src) + 1); if (e->Str) _fstrcpy(e->Str, src[0] == '\'' ? src + 1 : src); }
    }
    e->Pass = Cur->Pass;
}

void Recalc(BOOK FAR *b)
{
    int s, r, c;
    Cur = b;
    b->Pass++;
    if (!b->Pass) b->Pass = 1;
    /* top to bottom, left to right: a running total down a column then works out a cell at a time
       (rather than each one reaching back up through all those above it) */
    for (s = 0; s < NSHEETS; s++) for (r = 0; r < NROWS; r++) for (c = 0; c < NCOLS; c++) {
        WORD i = *Slot(b, s, r, c);
        if (i != NOCELL) Eval(&b->Cells[i]);
    }
}

/* what a cell shows */
void Shown(BOOK FAR *b, CELL FAR *e, char *Out, int Max)
{
    Out[0] = 0;
    if (!e || !e->Src) return;
    Cur = b;
    Eval(e);
    if (e->Kind == K_ERR) { strcpy(Out, ErrText[(int)e->Val % 6]); return; }
    if (e->Kind == K_TEXT) { if (e->Str) { _fstrncpy(Out, e->Str, Max - 1); Out[Max - 1] = 0; } return; }
    {
        double v = e->Val;
        int dec = e->Dec;
        char num[48], *p;
        switch (e->Fmt) {
        case FM_GENERAL:
            sprintf(num, "%.10g", v);
            if (strlen(num) > 11) sprintf(num, "%.5g", v);
            strcpy(Out, num);
            return;
        case FM_PERCENT: v *= 100; break;
        }
        sprintf(num, "%.*f", dec, fabs(v));
        if (e->Fmt == FM_CURRENCY || e->Fmt == FM_COMMA) {     /* the thousands, with commas */
            char t[48];
            int n, i, k = 0, intlen;
            p = strchr(num, '.');
            intlen = p ? (int)(p - num) : (int)strlen(num);
            for (i = 0; i < intlen; i++) { t[k++] = num[i]; n = intlen - i - 1; if (n && n % 3 == 0) t[k++] = ','; }
            strcpy(t + k, num + intlen);
            strcpy(num, t);
        }
        if (e->Fmt == FM_CURRENCY) sprintf(Out, v < 0 ? "($%s)" : "$%s", num);
        else sprintf(Out, "%s%s%s", v < 0 ? "-" : "", num, e->Fmt == FM_PERCENT ? "%" : "");
    }
}

/* ------------------------------------------------------------------ references, moved */
/* the formula's references shifted: by (dc, dr) where they aren't held with $ (a paste), or, for an
   inserted (n > 0) or deleted (n < 0) row or column at At, those after it */
enum { RW_OFFSET, RW_ROWS, RW_COLS };
void Rewrite(const char FAR *Src, char *Out, int Mode, int a, int b2)
{
    const char FAR *p = Src;
    int k = 0;
    BOOL inq = FALSE;
    if (*p != '=') { _fstrncpy(Out, Src, 127); Out[127] = 0; return; }
    while (*p && k < 120) {
        char tmp[16];
        const char *q;
        int c, r, i = 0;
        BOOL dc, dr;
        if (*p == '"') inq = !inq;
        if (inq || !(isalpha((BYTE)*p) || *p == '$') || (k > 0 && (isalnum((BYTE)Out[k - 1])))) { Out[k++] = *p++; continue; }
        while (p[i] && i < 15 && (isalnum((BYTE)p[i]) || p[i] == '$')) { tmp[i] = p[i]; i++; }
        tmp[i] = 0;
        q = tmp;
        if (!ParseRef(&q, &c, &r) || *q || p[i] == '(') { while (i--) Out[k++] = *p++; continue; }
        dc = tmp[0] == '$'; dr = strchr(tmp + 1, '$') != NULL;
        if (Mode == RW_OFFSET) { if (!dc) c += a; if (!dr) r += b2; }
        else if (Mode == RW_ROWS) { if (b2 > 0 && r >= a) r += b2; else if (b2 < 0) { if (r >= a && r < a - b2) r = -1000; else if (r >= a) r += b2; } }
        else { if (b2 > 0 && c >= a) c += b2; else if (b2 < 0) { if (c >= a && c < a - b2) c = -1000; else if (c >= a) c += b2; } }
        if (c < 0 || r < 0 || c >= NCOLS || r >= NROWS) k += sprintf(Out + k, "#REF!");
        else k += sprintf(Out + k, "%s%c%s%d", dc ? "$" : "", 'A' + c, dr ? "$" : "", r + 1);
        p += i;
    }
    Out[k] = 0;
}

/* ------------------------------------------------------------------ the grid on the screen */
int ColX(BOOK FAR *b, int c)       /* from the grid's left (after the row numbers) */
{
    int x = 0, i;
    for (i = b->LeftC; i < c; i++) x += b->ColW[b->Sheet][i];
    return x;
}
RECT GridRect(WIN *w) { RECT d = OfDoc(w); return MkRect(d.x, d.y, d.w - 16, d.h - 17); }

int VisRows(WIN *w) { RECT g = GridRect(w); return (g.h - ROWH) / ROWH; }
int VisCols(WIN *w)
{
    BOOK FAR *b = B(w);
    RECT g = GridRect(w);
    int x = HEADW, c = b->LeftC, n = 0;
    while (c < NCOLS && x + b->ColW[b->Sheet][c] <= g.w) { x += b->ColW[b->Sheet][c]; c++; n++; }
    return MAX(1, n);
}

void SelBox(BOOK FAR *b, int *c0, int *r0, int *c1, int *r1)
{
    *c0 = MIN(b->CurC, b->AncC); *c1 = MAX(b->CurC, b->AncC);
    *r0 = MIN(b->CurR, b->AncR); *r1 = MAX(b->CurR, b->AncR);
}

FONT *CellFont(CELL FAR *e) { return (e && e->Style & 3) ? OFont(FACE_SANS, 1, e->Style & 3) : OFont(FACE_SANS, 1, 0); }

void DrawGrid(WIN *w, RECT d)
{
    BOOK FAR *b = B(w);
    RECT g = GridRect(w), keep = Clip, cl;
    int r, c, x, y, c0, r0, c1, r1;
    static char s[80];
    SelBox(b, &c0, &r0, &c1, &r1);
    FillRect(d.x, d.y, d.w, d.h, C_WHITE);
    if (!RectAnd(&cl, &keep, &g)) goto bars;
    SetClip(cl);
    /* the column letters */
    FillRect(g.x, g.y, g.w, ROWH, Sc.Face);
    FillRect(g.x, g.y, HEADW, g.h, Sc.Face);
    Bevel1(g.x, g.y, HEADW, ROWH, FALSE);
    for (c = b->LeftC, x = g.x + HEADW; c < NCOLS && x < g.x + g.w; x += b->ColW[b->Sheet][c], c++) {
        int cw = b->ColW[b->Sheet][c];
        BOOL in = c >= c0 && c <= c1;
        ColName(c, s);
        Bevel1(x, g.y, cw, ROWH, in);
        DrawText(in ? &FontBold : &FontUi, x + (cw - TextWidth(&FontUi, s)) / 2, g.y + 2, s, Sc.Text);
    }
    /* the rows */
    for (r = b->TopR, y = g.y + ROWH; r < NROWS && y < g.y + g.h; r++, y += ROWH) {
        BOOL in = r >= r0 && r <= r1;
        sprintf(s, "%d", r + 1);
        Bevel1(g.x, y, HEADW, ROWH, in);
        DrawText(in ? &FontBold : &FontUi, g.x + (HEADW - TextWidth(&FontUi, s)) / 2, y + 2, s, Sc.Text);
        for (c = b->LeftC, x = g.x + HEADW; c < NCOLS && x < g.x + g.w; x += b->ColW[b->Sheet][c], c++) {
            int cw = b->ColW[b->Sheet][c];
            CELL FAR *e = CellAt(b, b->Sheet, r, c);
            BOOL sel = r >= r0 && r <= r1 && c >= c0 && c <= c1 && !(r == b->CurR && c == b->CurC) && (r0 != r1 || c0 != c1);
            BYTE bg = sel ? C_NAVY : e && e->Back ? (BYTE)e->Back : C_WHITE;
            if (bg != C_WHITE) FillRect(x, y, cw - 1, ROWH - 1, bg);
            HLine(x, y + ROWH - 1, cw, C_SILVER);
            VLine(x + cw - 1, y, ROWH, C_SILVER);
            if (b->Editing && r == b->CurR && c == b->CurC) continue;
            if (e && e->Src) {
                FONT *f = CellFont(e);
                int tw, tx, al = e->Align, spill = cw;
                Shown(b, e, s, sizeof(s));
                tw = TextWidth(f, s);
                if (al == AL_GENERAL) al = e->Kind == K_NUM ? AL_RIGHT : e->Kind == K_ERR ? AL_CENTRE : AL_LEFT;
                if (e->Kind == K_NUM && e->Fmt == FM_GENERAL && tw > cw - 4) {     /* general: fewer figures, to fit */
                    int prec;
                    for (prec = 9; prec > 1 && tw > cw - 4; prec--) { sprintf(s, "%.*g", prec, e->Val); tw = TextWidth(f, s); }
                }
                if (e->Kind == K_NUM && tw > cw - 4) { int i; for (i = 0; i < 79 && (i + 1) * f->Width['#'] < cw - 4; i++) s[i] = '#'; s[i] = 0; tw = TextWidth(f, s); }
                /* text runs on over empty cells to its right */
                if (e->Kind == K_TEXT && al == AL_LEFT) { int cc = c + 1; while (cc < NCOLS && tw > spill - 4 && !CellAt(b, b->Sheet, r, cc)) spill += b->ColW[b->Sheet][cc++]; }
                tx = al == AL_RIGHT ? x + cw - 3 - tw : al == AL_CENTRE ? x + (cw - tw) / 2 : x + 3;
                {
                    RECT k2 = Clip, cc2, cr = MkRect(x + 1, y, spill - 2, ROWH - 1);
                    if (RectAnd(&cc2, &k2, &cr)) {
                        SetClip(cc2);
                        DrawText(f, tx, y + 2, s, sel ? C_WHITE : (BYTE)e->Fore);
                        if (e->Style & ST_UNDER) HLine(tx, y + 2 + f->Ascent + 1, tw, sel ? C_WHITE : (BYTE)e->Fore);
                        Clip = k2;
                    }
                }
                if (spill > cw) {       /* (the grid line under the spilled text goes) */
                    x += 0;
                }
            }
        }
    }
    /* the active cell: a heavy border, the fill handle at its corner */
    if (b->CurR >= b->TopR && b->CurC >= b->LeftC) {
        int ax = g.x + HEADW + ColX(b, b->CurC) - 1, ay = g.y + ROWH + (b->CurR - b->TopR) * ROWH - 1, aw = b->ColW[b->Sheet][b->CurC] + 1;
        FrameRect(ax, ay, aw, ROWH + 1, C_BLACK);
        FrameRect(ax + 1, ay + 1, aw - 2, ROWH - 1, C_BLACK);
        if (!b->Editing) FillRect(ax + aw - 3, ay + ROWH - 2, 5, 5, C_BLACK);
        if (b->Editing) {      /* the edit, in the cell */
            FONT *f = CellFont(CellAt(b, b->Sheet, b->CurR, b->CurC));
            int tw = TextWidth(f, b->Edit), ew = MAX(aw - 4, tw + 8);
            FillRect(ax + 2, ay + 2, ew, ROWH - 3, C_WHITE);
            DrawText(f, ax + 4, ay + 3, b->Edit, C_BLACK);
            if (b->CaretOn) VLine(ax + 4 + TextWidthN(f, b->Edit, b->EditCaret), ay + 3, ROWH - 5, C_BLACK);
        }
    }
    Clip = keep;
bars:
    /* the sheet tabs, then the scroll bars */
    {
        int ty = d.y + d.h - 17, i, tx = d.x + 66;
        FillRect(d.x, ty, d.w, 17, Sc.Face);
        HLine(d.x, ty, d.w, Sc.Shadow);
        for (i = 0; i < 4; i++) {
            int k, bx = d.x + 2 + i * 16;
            Bevel1(bx, ty + 2, 15, 14, FALSE);
            for (k = 0; k < 4; k++) VLine(i < 2 ? bx + 5 + k : bx + 9 - k, ty + 9 - k, 2 * k + 1, Sc.Text);
        }
        for (i = 0; i < NSHEETS; i++) {
            int tw = TextWidth(i == b->Sheet ? &FontBold : &FontUi, b->SheetName[i]) + 16;
            BYTE f = i == b->Sheet ? C_WHITE : Sc.Face;
            FillRect(tx, ty + 1, tw, 14, f);
            Line(tx, ty + 1, tx + 4, ty + 15, Sc.Dark); Line(tx + tw, ty + 1, tx + tw - 4, ty + 15, Sc.Dark);
            HLine(tx + 4, ty + 15, tw - 8, Sc.Dark);
            DrawText(i == b->Sheet ? &FontBold : &FontUi, tx + 8, ty + 1, b->SheetName[i], Sc.Text);
            tx += tw - 2;
        }
        DrawScrollbar(MkRect(d.x + d.w / 2, ty + 1, d.w / 2 - 16, 16), FALSE, b->LeftC, NCOLS, VisCols(w));
        DrawScrollbar(MkRect(d.x + d.w - 16, d.y, 16, d.h - 17), TRUE, b->TopR, NROWS, VisRows(w));
        FillRect(d.x + d.w - 16, ty + 1, 16, 16, Sc.Face);
    }
}

/* the formula bar: the cell's name, then what's in it */
void BarPaint(WIN *w, RECT r)
{
    BOOK FAR *b = B(w);
    char n[16], src[128];
    FillRect(r.x, r.y, r.w, r.h, Sc.Face);
    RefName(b->CurC, b->CurR, n);
    if (b->CurC != b->AncC || b->CurR != b->AncR) {
        int c0, r0, c1, r1;
        SelBox(b, &c0, &r0, &c1, &r1);
        sprintf(n, "%dR x %dC", r1 - r0 + 1, c1 - c0 + 1);
    }
    FillRect(r.x + 4, r.y + 2, 80, r.h - 4, C_WHITE);
    Bevel1(r.x + 4, r.y + 2, 80, r.h - 4, TRUE);
    DrawText(&FontUi, r.x + 8, r.y + 5, n, Sc.Text);
    if (b->Editing) {     /* cancel and enter */
        DrawText(&FontBold, r.x + 94, r.y + 5, "X", C_RED);
        HLine(r.x + 110, r.y + 12, 3, C_GREEN); Line(r.x + 112, r.y + 14, r.x + 118, r.y + 7, C_GREEN);
    }
    DrawText(&FontBold, r.x + 128, r.y + 5, "=", b->Editing ? Sc.Text : Sc.Shadow);
    FillRect(r.x + 140, r.y + 2, r.w - 144, r.h - 4, C_WHITE);
    Bevel1(r.x + 140, r.y + 2, r.w - 144, r.h - 4, TRUE);
    if (b->Editing) strcpy(src, b->Edit); else GetSrc(b, b->Sheet, b->CurR, b->CurC, src, sizeof(src));
    DrawTextFit(&FontUi, r.x + 144, r.y + 5, src, Sc.Text, r.w - 152);
}

void BkStatusPaint(WIN *w, RECT r)
{
    BOOK FAR *b = B(w);
    int c0, r0, c1, r1, rr, cc, n = 0;
    double sum = 0;
    char s[60];
    Bevel1(r.x + 2, r.y + 2, r.w - 200, r.h - 3, TRUE);
    DrawText(&FontUi, r.x + 6, r.y + 4, b->Editing ? (b->EditFresh ? "Enter" : "Edit") : "Ready", Sc.Text);
    SelBox(b, &c0, &r0, &c1, &r1);
    Cur = b;
    for (rr = r0; rr <= r1; rr++) for (cc = c0; cc <= c1; cc++) {
        CELL FAR *e = CellAt(b, b->Sheet, rr, cc);
        if (e && e->Src) { Eval(e); if (e->Kind == K_NUM) { sum += e->Val; n++; } }
    }
    Bevel1(r.x + r.w - 196, r.y + 2, 194, r.h - 3, TRUE);
    if (n > 1 || (n == 1 && (r0 != r1 || c0 != c1))) { sprintf(s, "Sum=%.10g", sum); DrawText(&FontUi, r.x + r.w - 190, r.y + 4, s, Sc.Text); }
}

/* ------------------------------------------------------------------ moving about */
void Refresh(WIN *w) { OfInvalidateDoc(w); Invalidate(OfExtra(w)); Invalidate(MkRect(w->Client.x, w->Client.y + w->Client.h - STATUSH, w->Client.w, STATUSH)); }

void InView(WIN *w)
{
    BOOK FAR *b = B(w);
    int vr = VisRows(w);
    if (b->CurR < b->TopR) b->TopR = b->CurR;
    if (b->CurR >= b->TopR + vr) b->TopR = b->CurR - vr + 1;
    if (b->CurC < b->LeftC) b->LeftC = b->CurC;
    while (b->CurC >= b->LeftC + VisCols(w) && b->LeftC < b->CurC) b->LeftC++;
}

void BTitle(WIN *w)
{
    BOOK FAR *b = B(w);
    char t[64], p[96];
    _fstrcpy(p, b->Path);
    if (p[0]) sprintf(t, "Apex Books - %s", BaseName(p)); else sprintf(t, "Apex Books - Book%d", b->Untitled);
    WinSetTitle(w, t);
}

void Modified(WIN *w)
{
    BOOK FAR *b = B(w);
    if (!b->Dirty) { b->Dirty = TRUE; }
    Recalc(b);
    Refresh(w);
}

void Commit(WIN *w)
{
    BOOK FAR *b = B(w);
    if (!b->Editing) return;
    GetSrc(b, b->Sheet, b->CurR, b->CurC, b->USrc, sizeof(b->USrc));
    b->UC = b->CurC; b->UR = b->CurR; b->US = b->Sheet; b->UHave = TRUE;
    SetSrc(b, b->Sheet, b->CurR, b->CurC, b->Edit);
    b->Editing = FALSE;
    Modified(w);
}

void Go(WIN *w, int c, int r, BOOL Extend)
{
    BOOK FAR *b = B(w);
    Commit(w);
    b->CurC = MAX(0, MIN(NCOLS - 1, c)); b->CurR = MAX(0, MIN(NROWS - 1, r));
    if (!Extend) { b->AncC = b->CurC; b->AncR = b->CurR; }
    InView(w);
    Refresh(w);
}

void StartEdit(WIN *w, BOOL Fresh)
{
    BOOK FAR *b = B(w);
    b->Editing = TRUE; b->EditFresh = Fresh;
    if (Fresh) b->Edit[0] = 0;
    else GetSrc(b, b->Sheet, b->CurR, b->CurC, b->Edit, sizeof(b->Edit));
    b->EditCaret = (int)strlen(b->Edit);
    b->AncC = b->CurC; b->AncR = b->CurR;
    b->CaretOn = TRUE;
    Refresh(w);
}

/* ------------------------------------------------------------------ the selection's cells changed */
typedef void (*CELLFN)(CELL FAR *e, int Arg);
void ForSel(WIN *w, CELLFN f, int Arg)
{
    BOOK FAR *b = B(w);
    int c0, r0, c1, r1, r, c;
    Commit(w);
    SelBox(b, &c0, &r0, &c1, &r1);
    for (r = r0; r <= r1; r++) for (c = c0; c <= c1; c++) { CELL FAR *e = CellMake(b, b->Sheet, r, c); if (e) f(e, Arg); }
    Modified(w);
}
void FnStyle(CELL FAR *e, int a) { e->Style ^= a; }
void FnStyleOn(CELL FAR *e, int a) { e->Style |= a; }
void FnStyleOff(CELL FAR *e, int a) { e->Style &= ~a; }
void FnAlign(CELL FAR *e, int a) { e->Align = (BYTE)a; }
void FnFmt(CELL FAR *e, int a) { e->Fmt = (BYTE)a; if (a == FM_PERCENT) e->Dec = 0; else if (a != FM_GENERAL && !e->Dec) e->Dec = 2; }
void FnDec(CELL FAR *e, int a) { if (e->Fmt == FM_GENERAL) { e->Fmt = FM_NUMBER; e->Dec = 1; } e->Dec = (BYTE)MAX(0, MIN(8, e->Dec + a)); }
void FnBack(CELL FAR *e, int a) { e->Back = (BYTE)(a == C_WHITE ? 0 : a); }
void FnFore(CELL FAR *e, int a) { e->Fore = (BYTE)a; }
void FnClearFmt(CELL FAR *e, int a) { e->Fmt = e->Dec = e->Align = e->Style = e->Fore = e->Back = 0; (void)a; }

void ClearSel(WIN *w, BOOL Contents, BOOL Formats)
{
    BOOK FAR *b = B(w);
    int c0, r0, c1, r1, r, c;
    Commit(w);
    SelBox(b, &c0, &r0, &c1, &r1);
    for (r = r0; r <= r1; r++) for (c = c0; c <= c1; c++) {
        CELL FAR *e = CellAt(b, b->Sheet, r, c);
        if (!e) continue;
        if (Formats) FnClearFmt(e, 0);
        if (Contents) SetSrc(b, b->Sheet, r, c, "");
        else if (!e->Src && Formats) CellFree(b, e);
    }
    Modified(w);
}

/* the cells' clipboard: sources and formats (and, for other programs, the shown values as text) */
static struct { BYTE C, R, Fmt, Dec, Align, Style, Fore, Back; char Src[64]; } FAR *CellClip;
static int ClipCells, ClipW, ClipH;
void CopySel(WIN *w, BOOL Cut)
{
    BOOK FAR *b = B(w);
    int c0, r0, c1, r1, r, c, n = 0;
    unsigned tl = 0;
    char s[80];
    Commit(w);
    SelBox(b, &c0, &r0, &c1, &r1);
    if (!CellClip) CellClip = OAlloc(400 * sizeof(*CellClip));
    if (!CellClip) return;
    if (Clipboard) _ffree(Clipboard);
    Clipboard = (char FAR *)OAlloc(4000); ClipLen = 0;
    for (r = r0; r <= r1; r++) {
        for (c = c0; c <= c1; c++) {
            CELL FAR *e = CellAt(b, b->Sheet, r, c);
            if (e && n < 400) {
                CellClip[n].C = (BYTE)(c - c0); CellClip[n].R = (BYTE)(r - r0);
                CellClip[n].Fmt = e->Fmt; CellClip[n].Dec = e->Dec; CellClip[n].Align = e->Align; CellClip[n].Style = e->Style;
                CellClip[n].Fore = e->Fore; CellClip[n].Back = e->Back;
                CellClip[n].Src[0] = 0;
                if (e->Src) { _fstrncpy(CellClip[n].Src, e->Src, 63); CellClip[n].Src[63] = 0; }
                n++;
            }
            Shown(b, e, s, sizeof(s));
            if (Clipboard && tl + strlen(s) + 2 < 4000) { _fstrcpy(Clipboard + tl, s); tl += (unsigned)strlen(s); Clipboard[tl++] = c < c1 ? '\t' : '\n'; }
        }
    }
    ClipLen = tl;
    ClipCells = n; ClipW = c1 - c0 + 1; ClipH = r1 - r0 + 1;
    /* (the origin, for adjusting references) */
    ClipCells |= 0;
    if (Cut) ClearSel(w, TRUE, TRUE);
    CellClip[399].C = (BYTE)c0; CellClip[399].R = (BYTE)r0;
}

void PasteSel(WIN *w)
{
    BOOK FAR *b = B(w);
    int i, oc, or_;
    char s[128];
    if (!CellClip || !ClipCells) {
        /* plain text from another program: into the active cell */
        if (Clipboard && ClipLen) {
            unsigned n = MIN(ClipLen, 120), k;
            for (k = 0; k < n && Clipboard[k] != '\n' && Clipboard[k] != '\t'; k++) s[k] = Clipboard[k];
            s[k] = 0;
            SetSrc(b, b->Sheet, b->CurR, b->CurC, s);
            Modified(w);
        }
        return;
    }
    Commit(w);
    oc = CellClip[399].C; or_ = CellClip[399].R;
    for (i = 0; i < ClipCells && i < 399; i++) {
        int c = b->CurC + CellClip[i].C, r = b->CurR + CellClip[i].R;
        CELL FAR *e;
        if (c >= NCOLS || r >= NROWS) continue;
        Rewrite(CellClip[i].Src, s, RW_OFFSET, b->CurC - oc, b->CurR - or_);
        SetSrc(b, b->Sheet, r, c, s);
        if ((e = CellMake(b, b->Sheet, r, c)) != NULL) {
            e->Fmt = CellClip[i].Fmt; e->Dec = CellClip[i].Dec; e->Align = CellClip[i].Align; e->Style = CellClip[i].Style;
            e->Fore = CellClip[i].Fore; e->Back = CellClip[i].Back;
        }
    }
    b->AncC = MIN(NCOLS - 1, b->CurC + ClipW - 1); b->AncR = MIN(NROWS - 1, b->CurR + ClipH - 1);
    Modified(w);
}

void FillSel(WIN *w, BOOL Down)
{
    BOOK FAR *b = B(w);
    int c0, r0, c1, r1, r, c;
    char src[128], out[128];
    Commit(w);
    SelBox(b, &c0, &r0, &c1, &r1);
    if (Down && r0 == r1 && r0 > 0) r0--;           /* one cell: from the one above, as Ctrl+D does */
    if (!Down && c0 == c1 && c0 > 0) c0--;
    if (Down) for (c = c0; c <= c1; c++) {
        CELL FAR *s0 = CellAt(b, b->Sheet, r0, c);
        GetSrc(b, b->Sheet, r0, c, src, sizeof(src));
        for (r = r0 + 1; r <= r1; r++) {
            CELL FAR *e;
            Rewrite(src, out, RW_OFFSET, 0, r - r0);
            SetSrc(b, b->Sheet, r, c, out);
            if (s0 && (e = CellMake(b, b->Sheet, r, c)) != NULL) { e->Fmt = s0->Fmt; e->Dec = s0->Dec; e->Align = s0->Align; e->Style = s0->Style; }
            s0 = CellAt(b, b->Sheet, r0, c);
        }
    } else for (r = r0; r <= r1; r++) {
        CELL FAR *s0 = CellAt(b, b->Sheet, r, c0);
        GetSrc(b, b->Sheet, r, c0, src, sizeof(src));
        for (c = c0 + 1; c <= c1; c++) {
            CELL FAR *e;
            Rewrite(src, out, RW_OFFSET, c - c0, 0);
            SetSrc(b, b->Sheet, r, c, out);
            if (s0 && (e = CellMake(b, b->Sheet, r, c)) != NULL) { e->Fmt = s0->Fmt; e->Dec = s0->Dec; e->Align = s0->Align; e->Style = s0->Style; }
            s0 = CellAt(b, b->Sheet, r, c0);
        }
    }
    Modified(w);
}

/* rows or columns put in (n > 0) or taken out (n < 0) at At: the cells move, every formula follows */
void Shift(WIN *w, BOOL Rows, int At, int n)
{
    BOOK FAR *b = B(w);
    int i;
    char out[128];
    Commit(w);
    /* the cells themselves */
    for (i = 0; i < b->NCells; i++) {
        CELL FAR *e = &b->Cells[i];
        int k;
        if (e->Sheet != b->Sheet) continue;
        k = Rows ? e->Row : e->Col;
        if (n < 0 && k >= At && k < At - n) { CellFree(b, e); continue; }
        if (k >= At) {
            int nk = k + n;
            *Slot(b, e->Sheet, e->Row, e->Col) = NOCELL;
            if (nk >= (Rows ? NROWS : NCOLS)) { e->Sheet = 0xFF; if (e->Src) _ffree(e->Src); if (e->Str) _ffree(e->Str); e->Src = e->Str = NULL; continue; }
            if (Rows) e->Row = (WORD)nk; else e->Col = (BYTE)nk;
        }
    }
    for (i = 0; i < b->NCells; i++) {      /* (put back in the grid after all have moved) */
        CELL FAR *e = &b->Cells[i];
        if (e->Sheet != b->Sheet) continue;
        *Slot(b, e->Sheet, e->Row, e->Col) = (WORD)i;
    }
    /* the formulas */
    for (i = 0; i < b->NCells; i++) {
        CELL FAR *e = &b->Cells[i];
        if (e->Sheet != b->Sheet || !e->Src || e->Src[0] != '=') continue;
        Rewrite(e->Src, out, Rows ? RW_ROWS : RW_COLS, At, n);
        _ffree(e->Src);
        e->Src = (char FAR *)OAlloc(strlen(out) + 1);
        if (e->Src) _fstrcpy(e->Src, out);
    }
    if (!Rows && n < 0) { int c; for (c = At; c < NCOLS; c++) b->ColW[b->Sheet][c] = c - n < NCOLS ? b->ColW[b->Sheet][c - n] : 64; }
    if (!Rows && n > 0) { int c; for (c = NCOLS - 1; c >= At + n; c--) b->ColW[b->Sheet][c] = b->ColW[b->Sheet][c - n]; for (c = At; c < At + n; c++) b->ColW[b->Sheet][c] = 64; }
    Modified(w);
}

/* sort the selection's rows by its first column */
void SortSel(WIN *w, BOOL Down)
{
    BOOK FAR *b = B(w);
    int c0, r0, c1, r1, i, j, c;
    Commit(w);
    SelBox(b, &c0, &r0, &c1, &r1);
    if (r0 == r1) {     /* one cell: the block of filled rows around it */
        while (r0 > 0 && CellAt(b, b->Sheet, r0 - 1, b->CurC)) r0--;
        while (r1 + 1 < NROWS && CellAt(b, b->Sheet, r1 + 1, b->CurC)) r1++;
        c0 = b->CurC; c1 = b->CurC;
        while (c0 > 0 && CellAt(b, b->Sheet, r0, c0 - 1)) c0--;
        while (c1 + 1 < NCOLS && CellAt(b, b->Sheet, r0, c1 + 1)) c1++;
        if (r0 > 0) {}
    }
    Recalc(b);
    for (i = r0; i < r1; i++)       /* (a selection sort: few rows) */
        for (j = i + 1; j <= r1; j++) {
            CELL FAR *a = CellAt(b, b->Sheet, i, b->CurC), FAR *d2 = CellAt(b, b->Sheet, j, b->CurC);
            int cmp;
            char sa[80], sb[80];
            if (!a || !a->Src) cmp = (d2 && d2->Src) ? 1 : 0;
            else if (!d2 || !d2->Src) cmp = -1;
            else if (a->Kind == K_NUM && d2->Kind == K_NUM) cmp = a->Val < d2->Val ? -1 : a->Val > d2->Val;
            else if (a->Kind == K_NUM) cmp = -1;
            else if (d2->Kind == K_NUM) cmp = 1;
            else { Shown(b, a, sa, 80); Shown(b, d2, sb, 80); cmp = stricmp(sa, sb); }
            if (Down && ((a && a->Src) && (d2 && d2->Src))) cmp = -cmp;
            if (cmp > 0) for (c = c0; c <= c1; c++) {     /* the rows swap */
                WORD *sa_ = NULL, x = *Slot(b, b->Sheet, i, c), y = *Slot(b, b->Sheet, j, c);
                (void)sa_;
                *Slot(b, b->Sheet, i, c) = y; *Slot(b, b->Sheet, j, c) = x;
                if (x != NOCELL) b->Cells[x].Row = (WORD)j;
                if (y != NOCELL) b->Cells[y].Row = (WORD)i;
            }
        }
    Modified(w);
}

/* ------------------------------------------------------------------ files */
void Clear(BOOK FAR *b)
{
    int i;
    for (i = 0; i < b->NCells; i++) { if (b->Cells[i].Src) _ffree(b->Cells[i].Src); if (b->Cells[i].Str) _ffree(b->Cells[i].Str); }
    b->NCells = 0;
    _fmemset(b->Grid, 0xFF, (size_t)NSHEETS * NROWS * NCOLS * 2);
    for (i = 0; i < NSHEETS; i++) { int c; for (c = 0; c < NCOLS; c++) b->ColW[i][c] = 64; sprintf(b->SheetName[i], "Sheet%d", i + 1); }
}

BOOL BSave(WIN *w, BOOL As)
{
    BOOK FAR *b = B(w);
    char p[96], s[140];
    FILE *f;
    int i, sh, c;
    BOOL csv;
    Commit(w);
    _fstrcpy(p, b->Path);
    if (As || !p[0]) {
        if (!p[0]) sprintf(p, "%s\\Book%d.ABK", MyDocs, b->Untitled);
        if (!FileDialog(w, TRUE, "Save As", "*.ABK", p)) return FALSE;
        if (!strchr(BaseName(p), '.')) strcat(p, ".ABK");
    }
    csv = strlen(p) > 4 && !stricmp(p + strlen(p) - 4, ".CSV");
    if (!(f = fopen(p, "w"))) { MessageBox(w, "Apex Books", "Apex Books can't save the workbook there.", ICO_ERROR, MB_OK); return FALSE; }
    if (csv) {
        int r, last = -1, lastc = -1;
        for (i = 0; i < b->NCells; i++) if (b->Cells[i].Sheet == b->Sheet && b->Cells[i].Src) { last = MAX(last, b->Cells[i].Row); lastc = MAX(lastc, b->Cells[i].Col); }
        for (r = 0; r <= last; r++) {
            for (c = 0; c <= lastc; c++) {
                Shown(b, CellAt(b, b->Sheet, r, c), s, sizeof(s));
                if (strchr(s, ',')) fprintf(f, "\"%s\"", s); else fputs(s, f);
                if (c < lastc) fputc(',', f);
            }
            fputc('\n', f);
        }
    } else {
        fprintf(f, "ABK1\n");
        for (sh = 0; sh < NSHEETS; sh++) {
            fprintf(f, "SHEET %d %s\n", sh, b->SheetName[sh]);
            for (c = 0; c < NCOLS; c++) if (b->ColW[sh][c] != 64) fprintf(f, "COLW %d %d %d\n", sh, c, b->ColW[sh][c]);
        }
        for (i = 0; i < b->NCells; i++) {
            CELL FAR *e = &b->Cells[i];
            if (e->Sheet == 0xFF) continue;
            s[0] = 0;
            if (e->Src) _fstrncpy(s, e->Src, 130);
            fprintf(f, "CELL %d %d %d %d %d %d %d %d %d|%s\n", e->Sheet, e->Col, e->Row, e->Fmt, e->Dec, e->Align, e->Style, e->Fore, e->Back, s);
        }
        /* (and what the top corner's sums come to, for Office Manager's look at it: it doesn't work them out) */
        for (i = 0; i < b->NCells; i++) {
            CELL FAR *e = &b->Cells[i];
            if (e->Sheet != 0 || e->Row >= 8 || e->Col >= 6 || !e->Src || e->Src[0] != '=') continue;
            Shown(b, e, s, sizeof(s));
            s[13] = 0;
            fprintf(f, "SHOWN %d %d|%s\n", e->Col, e->Row, s);
        }
    }
    if (ferror(f)) { fclose(f); MessageBox(w, "Apex Books", "The disk is full: the workbook wasn't saved.", ICO_ERROR, MB_OK); return FALSE; }
    fclose(f);
    _fstrcpy(b->Path, p);
    b->Dirty = FALSE;
    BTitle(w);
    return TRUE;
}

BOOL BLoad(WIN *w, const char *Path)
{
    BOOK FAR *b = B(w);
    FILE *f = fopen(Path, "r");
    static char line[200];
    BOOL csv = strlen(Path) > 4 && !stricmp(Path + strlen(Path) - 4, ".CSV");
    int r = 0;
    if (!f) { MessageBox(w, "Apex Books", "Apex Books can't open that file.", ICO_ERROR, MB_OK); return FALSE; }
    CursorSet(CUR_WAIT);
    Clear(b);
    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (csv) {
            char *p = line, cell[128];
            int c = 0;
            while (*p && c < NCOLS && r < NROWS) {
                int k = 0;
                if (*p == '"') { p++; while (*p && *p != '"' && k < 127) cell[k++] = *p++; if (*p == '"') p++; }
                else while (*p && *p != ',' && k < 127) cell[k++] = *p++;
                cell[k] = 0;
                SetSrc(b, 0, r, c, cell);
                if (*p == ',') p++;
                c++;
            }
            r++;
        } else if (!strncmp(line, "SHEET ", 6)) {
            int sh; char nm[20];
            if (sscanf(line + 6, "%d %15s", &sh, nm) == 2 && sh >= 0 && sh < NSHEETS) strcpy(b->SheetName[sh], nm);
        } else if (!strncmp(line, "COLW ", 5)) {
            int sh, c, cw;
            if (sscanf(line + 5, "%d %d %d", &sh, &c, &cw) == 3 && sh >= 0 && sh < NSHEETS && c >= 0 && c < NCOLS) b->ColW[sh][c] = (BYTE)MAX(8, MIN(250, cw));
        } else if (!strncmp(line, "CELL ", 5)) {
            int v[9];
            char *bar = strchr(line, '|');
            if (bar && sscanf(line + 5, "%d %d %d %d %d %d %d %d %d", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7], &v[8]) == 9 &&
                v[0] >= 0 && v[0] < NSHEETS && v[1] >= 0 && v[1] < NCOLS && v[2] >= 0 && v[2] < NROWS) {
                CELL FAR *e;
                SetSrc(b, v[0], v[2], v[1], bar + 1);
                if ((e = CellMake(b, v[0], v[2], v[1])) != NULL) {
                    e->Fmt = (BYTE)v[3]; e->Dec = (BYTE)v[4]; e->Align = (BYTE)v[5]; e->Style = (BYTE)v[6]; e->Fore = (BYTE)v[7]; e->Back = (BYTE)v[8];
                }
            }
        }
    }
    fclose(f);
    _fstrcpy(b->Path, Path);
    b->Dirty = FALSE;
    b->CurC = b->CurR = b->AncC = b->AncR = b->TopR = b->LeftC = 0; b->Sheet = 0;
    Recalc(b);
    CursorSet(CUR_ARROW);
    BTitle(w);
    InvalidateWin(w);
    return TRUE;
}

/* ------------------------------------------------------------------ the chart: a window of its own */
typedef struct { WIN *Book; int Sheet, C0, R0, C1, R1, Type; } CHART;
static const char *ChartTypes[] = { "Column", "Line", "Pie" };
static const BYTE SeriesCol[] = { C_NAVY, C_RED, C_GREEN, C_YELLOW, C_PURPLE, C_TEAL, C_OLIVE, C_GREY };

BOOL Exists(WIN *w) { int i; for (i = 0; i < NWins; i++) if (Wins[i] == w) return TRUE; return FALSE; }

void ChartPaint(WIN *w)
{
    CHART FAR *ch = (CHART FAR *)w->Data;
    RECT c = w->Client;
    BOOK FAR *b;
    int r, k, nser, ncat, labcol, x, y;
    double mx = 0, mn = 0, tot = 0;
    char s[64];
    FillRect(c.x, c.y, c.w, c.h, C_WHITE);
    if (!Exists(ch->Book)) { DrawText(&FontUi, c.x + 10, c.y + 10, "(The workbook has been closed.)", C_BLACK); return; }
    b = B(ch->Book);
    Cur = b;
    /* the first column is the labels if it's text */
    {
        CELL FAR *e = CellAt(b, ch->Sheet, ch->R0, ch->C0);
        if (!e) e = CellAt(b, ch->Sheet, ch->R0 + 1, ch->C0);
        if (e) Eval(e);
        labcol = ch->C1 > ch->C0 && (!e || e->Kind != K_NUM);
    }
    nser = ch->C1 - ch->C0 + 1 - labcol; ncat = ch->R1 - ch->R0 + 1;
    if (nser > 8) nser = 8;
    if (ch->Type == 2) nser = 1;
    for (r = 0; r < ncat; r++) for (k = 0; k < nser; k++) {
        CELL FAR *e = CellAt(b, ch->Sheet, ch->R0 + r, ch->C0 + labcol + k);
        double v = 0;
        if (e && e->Src) { Eval(e); if (e->Kind == K_NUM) v = e->Val; }
        if (v > mx) mx = v;
        if (v < mn) mn = v;
        if (k == 0) tot += fabs(v);
    }
    if (mx == mn) mx = mn + 1;
    sprintf(s, "%s", b->SheetName[ch->Sheet]);
    DrawText(&FontBold, c.x + (c.w - TextWidth(&FontBold, s)) / 2, c.y + 6, s, C_BLACK);
    if (ch->Type == 2) {        /* pie: slices, as wedges of lines from the middle */
        int cx = c.x + c.w / 2 - 60, cy = c.y + c.h / 2 + 6, rad = MIN(c.w - 160, c.h - 50) / 2;
        double a = 0;
        if (rad < 10 || tot <= 0) return;
        for (r = 0; r < ncat; r++) {
            CELL FAR *e = CellAt(b, ch->Sheet, ch->R0 + r, ch->C0 + labcol);
            double v = 0, a2, t;
            if (e && e->Src) { Eval(e); if (e->Kind == K_NUM) v = fabs(e->Val); }
            a2 = a + v / tot * 6.2831853;
            for (t = a; t < a2; t += 0.012) Line(cx, cy, cx + (int)(cos(t) * rad), cy + (int)(sin(t) * rad), SeriesCol[r % 8]);
            a = a2;
            FillRect(c.x + c.w - 110, c.y + 30 + r * 16, 10, 10, SeriesCol[r % 8]);
            s[0] = 0;
            if (labcol) Shown(b, CellAt(b, ch->Sheet, ch->R0 + r, ch->C0), s, 20); else sprintf(s, "%d", r + 1);
            DrawText(&FontUi, c.x + c.w - 96, c.y + 28 + r * 16, s, C_BLACK);
        }
        Ellipse(cx - rad, cy - rad, 2 * rad, 2 * rad, C_BLACK, FALSE);
        return;
    }
    {
        RECT p = MkRect(c.x + 50, c.y + 28, c.w - 160, c.h - 56);
        int base, i;
        if (p.w < 20 || p.h < 20) return;
        FillRect(p.x, p.y, p.w, p.h, C_SILVER);
        FrameRect(p.x, p.y, p.w, p.h, C_BLACK);
        base = p.y + p.h - (int)((0 - mn) / (mx - mn) * p.h);
        for (i = 0; i <= 4; i++) {      /* the value lines and their figures */
            int yy = p.y + p.h - p.h * i / 4;
            sprintf(s, "%.4g", mn + (mx - mn) * i / 4);
            HLine(p.x, yy, p.w, C_GREY);
            DrawText(&FontUi, p.x - 6 - TextWidth(&FontUi, s), yy - 6, s, C_BLACK);
        }
        HLine(p.x, base, p.w, C_BLACK);
        for (r = 0; r < ncat; r++) {
            int gx = p.x + p.w * r / ncat, gw = p.w / ncat;
            for (k = 0; k < nser; k++) {
                CELL FAR *e = CellAt(b, ch->Sheet, ch->R0 + r, ch->C0 + labcol + k);
                double v = 0;
                int vy;
                if (e && e->Src) { Eval(e); if (e->Kind == K_NUM) v = e->Val; }
                vy = p.y + p.h - (int)((v - mn) / (mx - mn) * p.h);
                if (ch->Type == 0) {
                    int bw = MAX(2, (gw - 8) / nser), bx = gx + 4 + k * bw;
                    FillRect(bx, MIN(vy, base), bw - 1, abs(base - vy) + 1, SeriesCol[k]);
                    FrameRect(bx, MIN(vy, base), bw - 1, abs(base - vy) + 1, C_BLACK);
                } else {
                    x = gx + gw / 2; y = vy;
                    if (r > 0) {
                        CELL FAR *e2 = CellAt(b, ch->Sheet, ch->R0 + r - 1, ch->C0 + labcol + k);
                        double v2 = 0;
                        if (e2 && e2->Src) { Eval(e2); if (e2->Kind == K_NUM) v2 = e2->Val; }
                        Line(x - gw, p.y + p.h - (int)((v2 - mn) / (mx - mn) * p.h), x, y, SeriesCol[k]);
                    }
                    FillRect(x - 2, y - 2, 5, 5, SeriesCol[k]);
                }
            }
            s[0] = 0;
            if (labcol) Shown(b, CellAt(b, ch->Sheet, ch->R0 + r, ch->C0), s, 20); else sprintf(s, "%d", r + 1);
            DrawTextFit(&FontUi, gx + (gw - MIN(gw, TextWidth(&FontUi, s))) / 2, p.y + p.h + 4, s, C_BLACK, gw);
        }
        for (k = 0; k < nser; k++) {        /* the legend: each series' heading, if it has one */
            FillRect(c.x + c.w - 100, c.y + 40 + k * 16, 10, 10, SeriesCol[k]);
            sprintf(s, "Series %d", k + 1);
            if (ch->R0 > 0) { CELL FAR *h = CellAt(b, ch->Sheet, ch->R0 - 1, ch->C0 + labcol + k); if (h && h->Src) Shown(b, h, s, 20); }
            DrawText(&FontUi, c.x + c.w - 86, c.y + 38 + k * 16, s, C_BLACK);
        }
    }
}
static MENUITEM ChType[] = { { "&Column", 1, -1 }, { "&Line", 2, -1 }, { "&Pie", 3, -1 }, { NULL } };
static MENU ChMenu[] = { { "&Chart Type", ChType }, { NULL } };
void ChartCmd(WIN *w, int Id) { CHART FAR *ch = (CHART FAR *)w->Data; if (Id >= 1 && Id <= 3) { ch->Type = Id - 1; Invalidate(w->Client); } }
void ChartDestroy(WIN *w) { _ffree(w->Data); w->Data = NULL; }
void ChartTimer(WIN *w) { if (w->Tag++ % 18 == 0) Invalidate(w->Client); }       /* (it follows the figures) */

void OpenChart(WIN *bw)
{
    BOOK FAR *b = B(bw);
    CHART FAR *ch;
    WIN *w;
    int c0, r0, c1, r1, t;
    SelBox(b, &c0, &r0, &c1, &r1);
    if (c0 == c1 && r0 == r1) { MessageBox(bw, "Chart", "Select the figures to chart first (with their labels in the first column, and headings above).", ICO_INFO, MB_OK); return; }
    {
        static const char *types[3];
        types[0] = ChartTypes[0]; types[1] = ChartTypes[1]; types[2] = ChartTypes[2];
        t = 0;
    }
    ch = (CHART FAR *)OAlloc(sizeof(CHART));
    if (!ch) return;
    /* headings in the first row of the selection: the series' names, and not charted */
    {
        CELL FAR *h = CellAt(b, b->Sheet, r0, c1);
        Cur = b;
        if (h && h->Src) { Eval(h); if (h->Kind == K_TEXT && r1 > r0) r0++; }
    }
    ch->Book = bw; ch->Sheet = b->Sheet; ch->C0 = c0; ch->R0 = r0; ch->C1 = c1; ch->R1 = r1; ch->Type = t;
    w = WinCreate("Chart", ICO_BOOKS, bw->R.x + 60, bw->R.y + 60, 460, 320, WS_NORMAL);
    if (!w) { _ffree(ch); return; }
    w->Data = ch; w->Menu = ChMenu; WinLayout(w);
    w->Paint = ChartPaint; w->Command = ChartCmd; w->Destroy = ChartDestroy; w->Timer = ChartTimer; w->Resized = InvalidateWin;
    { char t2[48]; char p[96]; _fstrcpy(p, b->Path); sprintf(t2, "Chart - %s", p[0] ? BaseName(p) : "Book"); WinSetTitle(w, t2); }
    WinShow(w);
}

/* ------------------------------------------------------------------ dialogs */
static int FmtPick, DecPick;
void FmtCmd(WIN *w, int Id)
{
    CTRL *c;
    if ((c = FindCtrl(w, 10)) && c->Value >= 0) FmtPick = c->Value;
    if ((c = FindCtrl(w, 11)) && c->Value >= 0) DecPick = c->Value;
    if (Id == ID_OK || Id == ID_CANCEL) { w->Result = Id; WinDestroy(w); }
}
void FormatCells(WIN *bw)
{
    static const char *fmts[] = { "General", "Number", "Currency", "Percentage", "Comma" };
    static const char *decs[] = { "0", "1", "2", "3", "4", "5", "6" };
    BOOK FAR *b = B(bw);
    CELL FAR *e = CellAt(b, b->Sheet, b->CurR, b->CurC);
    WIN *w = WinCreate("Format Cells", -1, 0, 0, 2 * FRAME + 320, 2 * FRAME + CAPTION + 150, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
    CTRL *c;
    if (!w) return;
    WinCenter(w);
    w->Owner = bw; w->Command = FmtCmd;
    FmtPick = e ? e->Fmt : 0; DecPick = e ? e->Dec : 2;
    AddCtrl(w, CT_LABEL, 0, 12, 10, 100, 16, "&Category:");
    c = AddCtrl(w, CT_LIST, 10, 12, 28, 130, 100, ""); c->Items = fmts; c->Count = 5; c->Value = FmtPick;
    AddCtrl(w, CT_LABEL, 0, 154, 10, 120, 16, "&Decimal places:");
    c = AddCtrl(w, CT_COMBO, 11, 154, 28, 60, 22, ""); c->Items = decs; c->Count = 7; c->Value = DecPick;
    AddCtrl(w, CT_BUTTON, ID_OK, 232, 80, 76, 23, "OK")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, ID_CANCEL, 232, 108, 76, 23, "Cancel");
    WinShow(w);
    if (RunModal(w) == ID_OK) {
        BOOK FAR *bb = B(bw);
        int c0, r0, c1, r1, r, cc;
        SelBox(bb, &c0, &r0, &c1, &r1);
        for (r = r0; r <= r1; r++) for (cc = c0; cc <= c1; cc++) { CELL FAR *x = CellMake(bb, bb->Sheet, r, cc); if (x) { x->Fmt = (BYTE)FmtPick; x->Dec = (BYTE)DecPick; } }
        Modified(bw);
    }
}

void FunctionDialog(WIN *w)
{
    static const char *fns[] = { "SUM(number1, number2, ...)", "AVERAGE(number1, ...)", "MIN(number1, ...)", "MAX(number1, ...)",
        "COUNT(value1, ...)", "IF(test, if_true, if_false)", "ROUND(number, places)", "ABS(number)", "INT(number)", "SQRT(number)",
        "AND(test1, ...)", "OR(test1, ...)", "NOT(test)", "LEN(text)", "UPPER(text)", "LOWER(text)", "PI()" };
    static char pick[64];
    BOOK FAR *b = B(w);
    WIN *d = WinCreate("Paste Function", -1, 0, 0, 2 * FRAME + 340, 2 * FRAME + CAPTION + 220, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
    CTRL *c;
    int r;
    if (!d) return;
    WinCenter(d);
    d->Owner = w; d->Command = FmtCmd;
    AddCtrl(d, CT_LABEL, 0, 12, 10, 200, 16, "Function &name:");
    c = AddCtrl(d, CT_LIST, 10, 12, 28, 230, 180, ""); c->Items = fns; c->Count = 17; c->Value = 0;
    AddCtrl(d, CT_BUTTON, ID_OK, 252, 28, 76, 23, "OK")->Flags |= CF_DEFAULT;
    AddCtrl(d, CT_BUTTON, ID_CANCEL, 252, 56, 76, 23, "Cancel");
    FmtPick = 0;
    WinShow(d);
    r = RunModal(d);
    if (r != ID_OK && r != 10 + 10000) return;
    strcpy(pick, fns[FmtPick]);
    *strchr(pick, '(') = 0;
    if (!b->Editing) StartEdit(w, TRUE);
    if (!b->Edit[0]) strcpy(b->Edit, "=");
    strcat(b->Edit, pick); strcat(b->Edit, "(");
    b->EditCaret = (int)strlen(b->Edit);
    Refresh(w);
}

/* ------------------------------------------------------------------ commands */
void AutoSum(WIN *w)
{
    BOOK FAR *b = B(w);
    int r = b->CurR - 1, top;
    char ref1[8], ref2[8];
    Commit(w);
    Cur = b;
    while (r >= 0 && !CellAt(b, b->Sheet, r, b->CurC)) r--;
    if (r < 0) {        /* nothing above: the row to the left */
        int c = b->CurC - 1, left;
        while (c >= 0 && !CellAt(b, b->Sheet, b->CurR, c)) c--;
        if (c < 0) { StartEdit(w, TRUE); strcpy(b->Edit, "=SUM()"); b->EditCaret = 5; Refresh(w); return; }
        left = c;
        while (left > 0 && CellAt(b, b->Sheet, b->CurR, left - 1)) left--;
        RefName(left, b->CurR, ref1); RefName(c, b->CurR, ref2);
    } else {
        top = r;
        while (top > 0 && CellAt(b, b->Sheet, top - 1, b->CurC)) {
            CELL FAR *e = CellAt(b, b->Sheet, top - 1, b->CurC);
            Eval(e);
            if (e->Kind != K_NUM) break;
            top--;
        }
        RefName(b->CurC, top, ref1); RefName(b->CurC, r, ref2);
    }
    StartEdit(w, TRUE);
    sprintf(b->Edit, "=SUM(%s:%s)", ref1, ref2);
    b->EditCaret = (int)strlen(b->Edit);
    Refresh(w);
}

BOOL BClose(WIN *w);
void BCommand0(WIN *w, int Id);
/* (the Extensions' commands first) */
void BCommand(WIN *w, int Id)
{
    if (Id == BK_XCALC) { Commit(w); OpenXCalc(); return; }
    if (Id == BK_REMIND) { char p[96]; Commit(w); _fstrcpy(p, B(w)->Path); CalRemindDoc(w, p); return; }
    BCommand0(w, Id);
}

void BCommand0(WIN *w, int Id)
{
    BOOK FAR *b = B(w);
    CELL FAR *e = CellAt(b, b->Sheet, b->CurR, b->CurC);
    switch (Id) {
    case BK_NEW: OpenBooks(NULL); break;
    case BK_OPEN: {
        static char p[96] = "";
        if (!p[0]) sprintf(p, "%s\\*.ABK", MyDocs);
        if (FileDialog(w, FALSE, "Open", "*.ABK", p)) { if (!b->Dirty && !b->NCells && !b->Path[0]) BLoad(w, p); else OpenBooks(p); }
        break; }
    case BK_CLOSE: case BK_EXIT: WinClose(w); break;
    case BK_SAVE: BSave(w, FALSE); break;
    case BK_SAVEAS: BSave(w, TRUE); break;
    case BK_PRINT: {
        /* the sheet as plain text: each column as wide as it shows */
        char FAR *t = (char FAR *)OAlloc(16000);
        unsigned n = 0;
        int r, c, last = -1, lastc = -1, i;
        char s[80], p[96];
        if (!t) break;
        for (i = 0; i < b->NCells; i++) if (b->Cells[i].Sheet == b->Sheet && b->Cells[i].Src) { last = MAX(last, b->Cells[i].Row); lastc = MAX(lastc, b->Cells[i].Col); }
        for (r = 0; r <= last && n < 15800; r++) {
            for (c = 0; c <= lastc && n < 15800; c++) {
                int cw = b->ColW[b->Sheet][c] / 7, k;
                Shown(b, CellAt(b, b->Sheet, r, c), s, sizeof(s));
                s[MIN(cw, 79)] = 0;
                for (k = 0; s[k]; k++) t[n++] = s[k];
                for (; k <= cw; k++) t[n++] = ' ';
            }
            t[n++] = '\n';
        }
        _fstrcpy(p, b->Path);
        OfficePrint(w, p[0] ? BaseName(p) : "this sheet", t, n);
        _ffree(t);
        break; }
    case BK_UNDO:
        if (!b->UHave) { MessageBox(w, "Apex Books", "There's nothing to undo.", ICO_INFO, MB_OK); break; }
        {
            char now[128];
            GetSrc(b, b->US, b->UR, b->UC, now, sizeof(now));
            SetSrc(b, b->US, b->UR, b->UC, b->USrc);
            strcpy(b->USrc, now);
            b->Sheet = b->US; b->CurC = b->AncC = b->UC; b->CurR = b->AncR = b->UR;
            InView(w);
            Modified(w);
        }
        break;
    case BK_CUT: CopySel(w, TRUE); break;
    case BK_COPY: CopySel(w, FALSE); break;
    case BK_PASTE: PasteSel(w); break;
    case BK_FILLDOWN: FillSel(w, TRUE); break;
    case BK_FILLRIGHT: FillSel(w, FALSE); break;
    case BK_CLEARALL: ClearSel(w, TRUE, TRUE); break;
    case BK_CLEARFMT: ClearSel(w, FALSE, TRUE); break;
    case BK_CLEAR: ClearSel(w, TRUE, FALSE); break;
    case BK_INSROW: Shift(w, TRUE, MIN(b->CurR, b->AncR), abs(b->CurR - b->AncR) + 1); break;
    case BK_INSCOL: Shift(w, FALSE, MIN(b->CurC, b->AncC), abs(b->CurC - b->AncC) + 1); break;
    case BK_DELROW: Shift(w, TRUE, MIN(b->CurR, b->AncR), -(abs(b->CurR - b->AncR) + 1)); break;
    case BK_DELCOL: Shift(w, FALSE, MIN(b->CurC, b->AncC), -(abs(b->CurC - b->AncC) + 1)); break;
    case BK_FIND: {
        static char find[40];
        int i, k;
        if (!InputBox(w, "Find", "Find what:", find, sizeof(find)) || !find[0]) break;
        for (k = 1; k <= NROWS * NCOLS; k++) {
            int pos = (b->CurR * NCOLS + b->CurC + k) % (NROWS * NCOLS), r = pos / NCOLS, c = pos % NCOLS;
            char s[80], low[80], f2[40];
            CELL FAR *x = CellAt(b, b->Sheet, r, c);
            if (!x || !x->Src) continue;
            Shown(b, x, s, sizeof(s));
            strcpy(low, s); strlwr(low); strcpy(f2, find); strlwr(f2);
            if (strstr(low, f2)) { Go(w, c, r, FALSE); i = 1; goto found; }
        }
        MessageBox(w, "Apex Books", "Apex Books can't find what you're looking for.", ICO_INFO, MB_OK);
found:  (void)i;
        break; }
    case BK_FORMULABAR:
        b->ShowBar = !b->ShowBar; b->F.ExtraH = b->ShowBar ? 24 : 0;
        BView[0].Flags = b->ShowBar ? MF_CHECK : 0;
        Invalidate(w->Client);
        break;
    case BK_CHART: Commit(w); OpenChart(w); break;
    case BK_FUNCTION: FunctionDialog(w); break;
    case BK_FMTCELLS: Commit(w); FormatCells(w); break;
    case BK_COLWIDTH: {
        char s[8];
        sprintf(s, "%d", b->ColW[b->Sheet][b->CurC] / 7);
        if (InputBox(w, "Column Width", "Column width (characters):", s, sizeof(s))) {
            int v = atoi(s);
            if (v > 0 && v < 36) { b->ColW[b->Sheet][b->CurC] = (BYTE)(v * 7 + 1); b->Dirty = TRUE; Refresh(w); }
        }
        break; }
    case BK_AUTOFIT: {
        int r, mx = 20;
        char s[80];
        for (r = 0; r < NROWS; r++) { CELL FAR *x = CellAt(b, b->Sheet, r, b->CurC); if (x && x->Src) { Shown(b, x, s, 80); mx = MAX(mx, TextWidth(CellFont(x), s) + 8); } }
        b->ColW[b->Sheet][b->CurC] = (BYTE)MIN(250, mx); b->Dirty = TRUE; Refresh(w);
        break; }
    case BK_SORTUP: SortSel(w, FALSE); break;
    case BK_SORTDOWN: SortSel(w, TRUE); break;
    case BK_HELP: OfficeHelp(w, "Apex Books"); break;
    case BK_ABOUT: OfficeAbout(w, "Apex Books", ICO_BOOKS); break;
    case BK_BOLD: ForSel(w, (e && (e->Style & ST_BOLD)) ? FnStyleOff : FnStyleOn, ST_BOLD); break;
    case BK_ITALIC: ForSel(w, (e && (e->Style & ST_ITALIC)) ? FnStyleOff : FnStyleOn, ST_ITALIC); break;
    case BK_UNDER: ForSel(w, (e && (e->Style & ST_UNDER)) ? FnStyleOff : FnStyleOn, ST_UNDER); break;
    case BK_LEFT: ForSel(w, FnAlign, e && e->Align == AL_LEFT ? AL_GENERAL : AL_LEFT); break;
    case BK_CENTRE: case BK_MERGE: ForSel(w, FnAlign, e && e->Align == AL_CENTRE ? AL_GENERAL : AL_CENTRE); break;
    case BK_RIGHT: ForSel(w, FnAlign, e && e->Align == AL_RIGHT ? AL_GENERAL : AL_RIGHT); break;
    case BK_CURRENCY: ForSel(w, FnFmt, FM_CURRENCY); break;
    case BK_PERCENT: ForSel(w, FnFmt, FM_PERCENT); break;
    case BK_COMMA: ForSel(w, FnFmt, FM_COMMA); break;
    case BK_DECINC: ForSel(w, FnDec, 1); break;
    case BK_DECDEC: ForSel(w, FnDec, -1); break;
    case BK_SUM: AutoSum(w); break;
    case BK_FILL: { int c = PickColour(w, MouseX - 40, MouseY + 12); if (c >= 0) ForSel(w, FnBack, c); break; }
    case BK_FORE: { int c = PickColour(w, MouseX - 40, MouseY + 12); if (c >= 0) ForSel(w, FnFore, c); break; }
    case BK_SELALL: Commit(w); b->AncC = 0; b->AncR = 0; b->CurC = NCOLS - 1; b->CurR = NROWS - 1; Refresh(w); break;
    case BK_RENAME: {
        char s[16];
        strcpy(s, b->SheetName[b->Sheet]);
        if (InputBox(w, "Rename Sheet", "Name:", s, sizeof(s)) && s[0]) { char *q; for (q = s; *q; q++) if (*q == ' ') *q = '_'; strcpy(b->SheetName[b->Sheet], s); b->Dirty = TRUE; Refresh(w); }
        break; }
    }
    (void)FnStyle;
}

BOOL BkIsOn(WIN *w, int Id)
{
    BOOK FAR *b = B(w);
    CELL FAR *e = CellAt(b, b->Sheet, b->CurR, b->CurC);
    if (!e) return FALSE;
    switch (Id) {
    case BK_BOLD: return (e->Style & ST_BOLD) != 0;
    case BK_ITALIC: return (e->Style & ST_ITALIC) != 0;
    case BK_UNDER: return (e->Style & ST_UNDER) != 0;
    case BK_LEFT: return e->Align == AL_LEFT;
    case BK_CENTRE: return e->Align == AL_CENTRE;
    case BK_RIGHT: return e->Align == AL_RIGHT;
    case BK_CURRENCY: return e->Fmt == FM_CURRENCY;
    case BK_PERCENT: return e->Fmt == FM_PERCENT;
    case BK_COMMA: return e->Fmt == FM_COMMA;
    }
    return FALSE;
}
BOOL BkIsGrey(WIN *w, int Id)
{
    BOOK FAR *b = B(w);
    if (Id == BK_UNDO) return !b->UHave;
    if (Id == BK_PASTE) return !ClipCells && !(Clipboard && ClipLen);
    return FALSE;
}

/* ------------------------------------------------------------------ the keyboard */
BOOL BKey(WIN *w, int k)
{
    BOOK FAR *b = B(w);
    BYTE ch = (BYTE)(k & 0xFF);
    BOOL shift = (KeyShift() & SHIFT_ANY) != 0, ctrl = (KeyShift() & SHIFT_CTRL) != 0;
    int vr = VisRows(w);
    if (b->Editing) {
        int n = (int)strlen(b->Edit);
        b->CaretOn = TRUE;
        if (k == K_ESC) { b->Editing = FALSE; Refresh(w); return TRUE; }
        if (k == K_ENTER) { Go(w, b->CurC, b->CurR + (shift ? -1 : 1), FALSE); return TRUE; }
        if (k == K_TAB || k == K_STAB) { Go(w, b->CurC + (k == K_TAB ? 1 : -1), b->CurR, FALSE); return TRUE; }
        if (b->EditFresh && (k == K_UP || k == K_DOWN || ((k == K_LEFT || k == K_RIGHT) && !(n && b->Edit[0] == '=')))) {
            /* typing in a fresh cell: the arrows finish it and move on, as in Excel */
            Go(w, b->CurC + (k == K_RIGHT) - (k == K_LEFT), b->CurR + (k == K_DOWN) - (k == K_UP), FALSE);
            return TRUE;
        }
        if (k == K_LEFT) { if (b->EditCaret > 0) b->EditCaret--; }
        else if (k == K_RIGHT) { if (b->EditCaret < n) b->EditCaret++; }
        else if (k == K_HOME) b->EditCaret = 0;
        else if (k == K_END) b->EditCaret = n;
        else if (k == K_BACK) { if (b->EditCaret > 0) { memmove(b->Edit + b->EditCaret - 1, b->Edit + b->EditCaret, n - b->EditCaret + 1); b->EditCaret--; } }
        else if (k == K_DEL) { if (b->EditCaret < n) memmove(b->Edit + b->EditCaret, b->Edit + b->EditCaret + 1, n - b->EditCaret); }
        else if (ch >= 32 && ch != 127 && n < 120) { memmove(b->Edit + b->EditCaret + 1, b->Edit + b->EditCaret, n - b->EditCaret + 1); b->Edit[b->EditCaret++] = (char)ch; }
        else return FALSE;
        Refresh(w);
        return TRUE;
    }
    switch (k) {
    case K_UP: Go(w, b->CurC, b->CurR - 1, shift); return TRUE;
    case K_DOWN: case K_ENTER: Go(w, b->CurC, b->CurR + (k == K_ENTER && shift ? -1 : 1), shift && k != K_ENTER); return TRUE;
    case K_LEFT: case K_STAB: Go(w, b->CurC - 1, b->CurR, shift && k == K_LEFT); return TRUE;
    case K_RIGHT: case K_TAB: Go(w, b->CurC + 1, b->CurR, shift && k == K_RIGHT); return TRUE;
    case K_HOME: Go(w, 0, ctrl ? 0 : b->CurR, shift); return TRUE;
    case 0x7700: Go(w, 0, 0, shift); return TRUE;
    case K_PGUP: b->TopR = MAX(0, b->TopR - vr); Go(w, b->CurC, b->CurR - vr, shift); return TRUE;
    case K_PGDN: b->TopR = MIN(NROWS - vr, b->TopR + vr); Go(w, b->CurC, b->CurR + vr, shift); return TRUE;
    case K_F2: StartEdit(w, FALSE); return TRUE;
    case K_DEL: ClearSel(w, TRUE, FALSE); return TRUE;
    case 0x7600: b->Sheet = (b->Sheet + 1) % NSHEETS; Refresh(w); return TRUE;        /* Ctrl+PgDn */
    case 0x8400: b->Sheet = (b->Sheet + NSHEETS - 1) % NSHEETS; Refresh(w); return TRUE;
    }
    switch (ch) {
    case 1: BCommand(w, BK_SELALL); return TRUE;
    case 2: BCommand(w, BK_BOLD); return TRUE;
    case 3: BCommand(w, shift && ExtPresent ? BK_XCALC : BK_COPY); return TRUE;
    case 4: BCommand(w, BK_FILLDOWN); return TRUE;
    case 6: BCommand(w, BK_FIND); return TRUE;
    case 9: if ((k >> 8) == 0x17) { BCommand(w, BK_ITALIC); return TRUE; } break;
    case 14: BCommand(w, BK_NEW); return TRUE;
    case 15: BCommand(w, BK_OPEN); return TRUE;
    case 16: BCommand(w, BK_PRINT); return TRUE;
    case 18: BCommand(w, BK_FILLRIGHT); return TRUE;
    case 19: BCommand(w, BK_SAVE); return TRUE;
    case 21: BCommand(w, BK_UNDER); return TRUE;
    case 22: BCommand(w, BK_PASTE); return TRUE;
    case 24: BCommand(w, BK_CUT); return TRUE;
    case 26: BCommand(w, BK_UNDO); return TRUE;
    }
    if (ctrl && ch == '1') { BCommand(w, BK_FMTCELLS); return TRUE; }
    if (ch >= 32 && ch != 127) {       /* typing: a fresh entry in the cell */
        StartEdit(w, TRUE);
        b->Edit[0] = (char)ch; b->Edit[1] = 0; b->EditCaret = 1;
        Refresh(w);
        return TRUE;
    }
    return FALSE;
}

/* ------------------------------------------------------------------ the mouse */
BOOL CellHit(WIN *w, int x, int y, int *c, int *r)
{
    BOOK FAR *b = B(w);
    int cx = HEADW, cc = b->LeftC;
    if (y < ROWH || x < HEADW) return FALSE;
    *r = b->TopR + (y - ROWH) / ROWH;
    while (cc < NCOLS && cx + b->ColW[b->Sheet][cc] <= x) cx += b->ColW[b->Sheet][cc++];
    if (cc >= NCOLS || *r >= NROWS) return FALSE;
    *c = cc;
    return TRUE;
}

BOOL PointMode(BOOK FAR *b)
{
    int n = (int)strlen(b->Edit);
    return b->Editing && b->Edit[0] == '=' && n && strchr("=+-*/(,:<>&^", b->Edit[b->EditCaret - 1 >= 0 ? b->EditCaret - 1 : 0]) && b->EditCaret == n;
}

void BkDocMouse(WIN *w, int Ev, int x, int y)
{
    BOOK FAR *b = B(w);
    RECT d = OfDoc(w), g = GridRect(w);
    int c, r, sx = x + d.x, sy = y + d.y;
    if (Ev == M_MOVE) {
        /* over a column heading's edge: the sizing arrows */
        int cx = HEADW, cc = b->LeftC, edge = 0;
        if (y < ROWH) while (cc < NCOLS && cx < g.w) { cx += b->ColW[b->Sheet][cc++]; if (abs(x - cx) < 3) edge = 1; }
        CursorSet(edge ? CUR_SIZEWE : y < g.h && x < g.w ? CUR_CROSS : CUR_ARROW);
        return;
    }
    if (b->DragCol >= 0) {
        if (Ev == M_DRAG || Ev == M_UP) {
            int nw = b->ColW[b->Sheet][b->DragCol] + (x - b->DragX);
            if (nw >= 8 && nw <= 250) { b->ColW[b->Sheet][b->DragCol] = (BYTE)nw; b->DragX = x; Refresh(w); }
        }
        if (Ev == M_UP) { b->DragCol = -1; b->Dirty = TRUE; }
        return;
    }
    if (Ev == M_DOWN || Ev == M_DBL) {
        int hit;
        RECT vs = MkRect(d.x + d.w - 16, d.y, 16, d.h - 17), hs = MkRect(d.x + d.w / 2, d.y + d.h - 16, d.w / 2 - 16, 16);
        if ((hit = ScrollbarHit(vs, TRUE, sx, sy, b->TopR, NROWS, VisRows(w))) != 0) {
            int vr = VisRows(w);
            b->TopR += hit == -1 ? -1 : hit == 1 ? 1 : hit == -2 ? -vr : hit == 2 ? vr : 0;
            if (hit == 3) b->TopR = (int)((long)(y - 16) * NROWS / MAX(1, d.h - 50));
            b->TopR = MAX(0, MIN(NROWS - vr, b->TopR));
            Refresh(w); return;
        }
        if ((hit = ScrollbarHit(hs, FALSE, sx, sy, b->LeftC, NCOLS, VisCols(w))) != 0) {
            b->LeftC += hit < 0 ? -1 : 1;
            b->LeftC = MAX(0, MIN(NCOLS - 1, b->LeftC));
            Refresh(w); return;
        }
        if (y >= d.h - 17) {        /* the sheet tabs */
            int i, tx = 66;
            if (x < 66) return;
            for (i = 0; i < NSHEETS; i++) {
                int tw = TextWidth(i == b->Sheet ? &FontBold : &FontUi, b->SheetName[i]) + 16;
                if (x >= tx && x < tx + tw) { Commit(w); b->Sheet = i; b->CurC = b->CurR = b->AncC = b->AncR = 0; b->TopR = b->LeftC = 0; if (Ev == M_DBL) BCommand(w, BK_RENAME); Refresh(w); return; }
                tx += tw - 2;
            }
            return;
        }
        if (y < ROWH) {     /* a column's heading: its edge to size it, else the whole column */
            int cx = HEADW, cc = b->LeftC;
            while (cc < NCOLS && cx < g.w) { cx += b->ColW[b->Sheet][cc]; if (abs(x - cx) < 3) { b->DragCol = cc; b->DragX = x; return; } cc++; }
            if (CellHit(w, x, ROWH, &c, &r)) { Commit(w); b->CurC = b->AncC = c; b->CurR = b->TopR; b->AncR = NROWS - 1; b->CurR = 0; b->AncR = NROWS - 1; Refresh(w); }
            return;
        }
        if (x < HEADW) {     /* a row's number: the whole row */
            r = b->TopR + (y - ROWH) / ROWH;
            if (r < NROWS) { Commit(w); b->CurR = b->AncR = r; b->CurC = 0; b->AncC = NCOLS - 1; Refresh(w); }
            return;
        }
    }
    if (!CellHit(w, x, y, &c, &r)) return;
    if (Ev == M_DOWN || Ev == M_DBL) {
        if (PointMode(b)) {     /* a formula being typed: the clicked cell goes into it */
            char ref[8];
            RefName(c, r, ref);
            strcat(b->Edit, ref);
            b->EditCaret = (int)strlen(b->Edit);
            b->PointFrom = b->EditCaret - (int)strlen(ref);
            b->Selecting = 2;
            b->AncC = c; b->AncR = r;
            Refresh(w);
            return;
        }
        if (Ev == M_DBL && c == b->CurC && r == b->CurR) { StartEdit(w, FALSE); return; }
        Go(w, c, r, (KeyShift() & SHIFT_ANY) != 0);
        b->Selecting = 1;
        return;
    }
    if (Ev == M_DRAG && b->Selecting == 1) {
        if (c != b->CurC || r != b->CurR) { b->CurC = c; b->CurR = r; Refresh(w); }
        return;
    }
    if (Ev == M_DRAG && b->Selecting == 2) {     /* a range pointed at: A1:B4 */
        char ref1[8], ref2[8];
        RefName(b->AncC, b->AncR, ref1);
        RefName(c, r, ref2);
        b->Edit[b->PointFrom] = 0;
        if (c == b->AncC && r == b->AncR) strcat(b->Edit, ref1);
        else { strcat(b->Edit, ref1); strcat(b->Edit, ":"); strcat(b->Edit, ref2); }
        b->EditCaret = (int)strlen(b->Edit);
        Refresh(w);
        return;
    }
    if (Ev == M_UP) b->Selecting = 0;
    if (Ev == M_RDOWN) {
        static MENUITEM pop[] = { { "Cu&t", BK_CUT, -1 }, { "&Copy", BK_COPY, -1 }, { "&Paste", BK_PASTE, -1 }, { "-" },
            { "&Insert Rows", BK_INSROW, -1 }, { "&Delete Rows", BK_DELROW, -1 }, { "Clear Co&ntents", BK_CLEAR, -1 }, { "-" },
            { "&Format Cells...", BK_FMTCELLS, -1 }, { NULL } };
        PopupMenu(w, pop, MouseX, MouseY, 0);
    }
}

void ExtraMouse(WIN *w, int Ev, int x, int y)
{
    BOOK FAR *b = B(w);
    if (Ev != M_DOWN) return;
    if (b->Editing && x >= 90 && x < 106) { b->Editing = FALSE; Refresh(w); return; }       /* X: cancel */
    if (b->Editing && x >= 106 && x < 124) { Commit(w); return; }                           /* tick: enter */
    if (x >= 140 && !b->Editing) StartEdit(w, FALSE);
    (void)y;
}

void BTimer(WIN *w)
{
    BOOK FAR *b = B(w);
    BOOL on = ((Ticks() / 9) & 1) == 0;
    if (b->Editing && on != b->CaretOn && w == Active) { b->CaretOn = on; OfInvalidateDoc(w); }
}

/* ------------------------------------------------------------------ opening and closing */
BOOL BClose(WIN *w)
{
    BOOK FAR *b = B(w);
    Commit(w);
    if (b->Dirty) {
        char p[96], t[40];
        int r;
        _fstrcpy(p, b->Path);
        if (p[0]) strcpy(t, BaseName(p)); else sprintf(t, "Book%d", b->Untitled);
        r = AskSaveChanges(w, "Apex Books", t);
        if (!r) return FALSE;
        if (r == 2 && !BSave(w, FALSE)) return FALSE;
    }
    return TRUE;
}

void BDestroy(WIN *w)
{
    BOOK FAR *b = B(w);
    Clear(b);
    _ffree(b->Grid); _ffree(b->Cells); _ffree(b);
    w->Data = NULL;
}

void OpenBooks(const char *Path)
{
    BOOK FAR *b = (BOOK FAR *)OAlloc(sizeof(BOOK));
    WIN *w;
    static int at;
    if (!b) goto nomem;
    _fmemset(b, 0, sizeof(BOOK));
    b->Grid = (WORD FAR *)OAlloc((size_t)NSHEETS * NROWS * NCOLS * 2);
    b->Cells = (CELL FAR *)OAlloc(sizeof(CELL) * MAXCELLS);
    if (!b->Grid || !b->Cells) { if (b->Grid) _ffree(b->Grid); if (b->Cells) _ffree(b->Cells); _ffree(b); goto nomem; }
    Clear(b);
    at = (at + 1) % 6;
    w = WinCreate("Apex Books", ICO_BOOKS, 24 + at * 22, 20 + at * 22, MIN(ScreenW - 40, 620), MIN(WorkArea.h - 30, 470), WS_NORMAL);
    if (!w) { _ffree(b->Grid); _ffree(b->Cells); _ffree(b); return; }
    w->Menu = BMenu;
    WinLayout(w);
    b->F.Bar[0] = BBar1; b->F.Bar[1] = BBar2; b->F.NBars = 2; b->F.ExtraH = 24; b->F.Status = TRUE;
    b->F.IsOn = BkIsOn; b->F.IsGrey = BkIsGrey; b->F.DocPaint = DrawGrid; b->F.DocMouse = BkDocMouse;
    b->F.ExtraPaint = BarPaint; b->F.ExtraMouse = ExtraMouse; b->F.StatusPaint = BkStatusPaint; b->F.AppTimer = BTimer;
    b->ShowBar = TRUE; b->DragCol = -1; b->Pass = 1;
    b->Untitled = ++UntitledN;
    OfInit(w, &b->F);
    w->Command = BCommand; w->Key = BKey; w->Close = BClose; w->Destroy = BDestroy; w->Resized = InvalidateWin;
    w->MinW = 300; w->MinH = 200;
    w->Focus = -1;
    BView[0].Flags = MF_CHECK;
    if (!ExtPresent) BData[2].Text = NULL;          /* (Apex Calc and the reminder: the Extensions') */
    BTitle(w);
    WinShow(w);
    if (Path) BLoad(w, Path);
    return;
nomem:
    MessageBox(NULL, "Apex Books", "There isn't enough memory to open another workbook.\n\nClose something and try again.", ICO_ERROR, MB_OK);
}

/* ------------------------------------------------------------------ for the Extensions: Apex Calc, Office Manager */
WIN *BooksTop(void)
{
    int i;
    for (i = NWins - 1; i >= 0; i--) if (Wins[i]->Command == BCommand && Wins[i]->Visible) return Wins[i];
    return NULL;
}

/* the numbers in the selection (or, a single cell chosen, the run of numbers above it): how many there
   are; Range "B2:B6", *Count the cells looked at */
int BooksSelection(WIN *w, double *Vals, int Max, char *Range, int *Count)
{
    BOOK FAR *b = B(w);
    int c0, r0, c1, r1, r, c, n = 0;
    char a[8], z[8];
    Commit(w);
    Cur = b;
    SelBox(b, &c0, &r0, &c1, &r1);
    if (c0 == c1 && r0 == r1) {     /* one cell: the numbers above it, as AutoSum takes them */
        r1 = r0 - 1;
        while (r1 >= 0 && !CellAt(b, b->Sheet, r1, c0)) r1--;
        r0 = r1;
        while (r0 > 0) { CELL FAR *e = CellAt(b, b->Sheet, r0 - 1, c0); if (!e) break; Eval(e); if (e->Kind != K_NUM) break; r0--; }
        if (r1 < 0) { *Count = 0; Range[0] = 0; return 0; }
    }
    *Count = 0;
    for (r = r0; r <= r1; r++) for (c = c0; c <= c1; c++) {
        CELL FAR *e = CellAt(b, b->Sheet, r, c);
        (*Count)++;
        if (!e) continue;
        Eval(e);
        if (e->Kind == K_NUM && n < Max) Vals[n++] = e->Val;
    }
    RefName(c0, r0, a); RefName(c1, r1, z);
    sprintf(Range, "%s:%s", a, z);
    return n;
}

/* the answer into the cell below the selection (a row of cells: to the right of it) */
BOOL BooksPlace(WIN *w, const char *Src)
{
    BOOK FAR *b = B(w);
    int c0, r0, c1, r1, r, c;
    Commit(w);
    SelBox(b, &c0, &r0, &c1, &r1);
    if (c0 == c1 && r0 == r1) { r = r0; c = c0; }          /* (one cell chosen: the numbers were above it) */
    else if (r0 == r1 && c1 > c0) { r = r0; c = c1 + 1; }  /* a row */
    else { r = r1 + 1; c = c0; }                           /* a column (or a block: under its first column) */
    if (r >= NROWS || c >= NCOLS) return FALSE;
    SetSrc(b, b->Sheet, r, c, Src);
    Recalc(b);
    b->CurC = b->AncC = c; b->CurR = b->AncR = r;
    InView(w);
    Modified(w);
    Refresh(w);
    WinActivate(w);
    return TRUE;
}

/* a workbook's top left, as Books would show it (Office Manager's preview) */
BOOL BooksPeek(const char *Path, char (*Cells)[6][14], int Rows)
{
    /* (read lightly - no workbook made: Office Manager may be short of memory, with Books open too) */
    FILE *f = fopen(Path, "r");
    static char line[200];
    BOOL csv = strlen(Path) > 4 && !stricmp(Path + strlen(Path) - 4, ".CSV");
    int r = 0, v[9];
    if (!f) return FALSE;
    while (fgets(line, sizeof(line), f)) {
        char *bar = strchr(line, '|');
        line[strcspn(line, "\r\n")] = 0;
        if (csv) {
            char *p = line;
            int c = 0, k;
            if (r >= Rows) break;
            while (*p && c < 6) {
                k = 0;
                if (*p == '"') { p++; while (*p && *p != '"') { if (k < 13) Cells[r][c][k++] = *p; p++; } if (*p == '"') p++; }
                else while (*p && *p != ',') { if (k < 13) Cells[r][c][k++] = *p; p++; }
                Cells[r][c][k] = 0;
                if (*p == ',') p++;
                c++;
            }
            r++;
        } else if (bar && !strncmp(line, "CELL ", 5) && sscanf(line + 5, "%d %d %d", &v[0], &v[1], &v[2]) == 3) {
            if (v[0] == 0 && v[1] >= 0 && v[1] < 6 && v[2] >= 0 && v[2] < Rows) { strncpy(Cells[v[2]][v[1]], bar + 1, 13); Cells[v[2]][v[1]][13] = 0; }
        } else if (bar && !strncmp(line, "SHOWN ", 6) && sscanf(line + 6, "%d %d", &v[1], &v[2]) == 2) {
            if (v[1] >= 0 && v[1] < 6 && v[2] >= 0 && v[2] < Rows) { strncpy(Cells[v[2]][v[1]], bar + 1, 13); Cells[v[2]][v[1]][13] = 0; }
        }
    }
    fclose(f);
    return TRUE;
}
