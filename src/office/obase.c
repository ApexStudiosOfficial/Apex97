/*
 * obase.c - Apex Base, the database: tables of records (each field Text, Number, Currency, Date, Yes/No
 * or AutoNumber), queries that pick and sort records, forms that show one record at a time, and reports
 * laid out on the page. One database is open at a time, in its Database window, as in 1997; a record is
 * saved the moment you leave it (there's no Save to forget). Databases are .ABS files.
 */
#include "office/office.h"

#define MAXT 8          /* tables */
#define MAXF 12         /* fields in a table */
#define MAXR 250        /* records in a table */
#define MAXQ 8
#define MAXO 8          /* forms, reports */
#define DROWH 18

enum { FT_TEXT, FT_NUMBER, FT_CURRENCY, FT_DATE, FT_YESNO, FT_AUTO, NTYPES };
static const char *TypeNames[NTYPES] = { "Text", "Number", "Currency", "Date/Time", "Yes/No", "AutoNumber" };
enum { OP_EQ, OP_LT, OP_GT, OP_LE, OP_GE, OP_NE, OP_CONTAINS, OP_BEGINS, NOPS };
static const char *OpNames[NOPS] = { "=", "<", ">", "<=", ">=", "<>", "contains", "begins with" };
enum { TAB_TABLES, TAB_QUERIES, TAB_FORMS, TAB_REPORTS };
static const char *TabNames[] = { "Tables", "Queries", "Forms", "Reports" };
static const int TabIcons[] = { ICO_TABLE, ICO_QUERY, ICO_FORM, ICO_REPORT };

typedef struct { char Name[20]; BYTE Type, Width; char Desc[40]; } FIELD;
typedef struct { char Name[24]; int NF, NR; FIELD F[MAXF]; char FAR * FAR *Cell; long NextId; } TABLE;
typedef struct { char Name[24]; int Table; WORD Fields; int CritField, Op; char Value[32]; int SortField, Desc; } QUERY;
typedef struct { char Name[24]; int Source; } OBJ;      /* a form or report: of a table (or 100 + a query) */
typedef struct {
    TABLE T[MAXT]; int NT;
    QUERY Q[MAXQ]; int NQ;
    OBJ Form[MAXO]; int NFm;
    OBJ Rep[MAXO]; int NRp;
    char Path[96];
} DB;
static DB FAR *Db;
static WIN *DbWin;
static int DbTab, DbSel;

#define CELL(t, r, f) ((t)->Cell[(long)(r) * MAXF + (f)])

/* ------------------------------------------------------------------ the data */
const char FAR *Val(TABLE FAR *t, int r, int f) { char FAR *c = CELL(t, r, f); return c ? c : (char FAR *)""; }
void SetVal(TABLE FAR *t, int r, int f, const char FAR *s)
{
    char FAR *c = CELL(t, r, f);
    if (c) _ffree(c);
    CELL(t, r, f) = NULL;
    if (s && *s) { c = (char FAR *)OAlloc(_fstrlen(s) + 1); if (c) _fstrcpy(c, s); CELL(t, r, f) = c; }
}
BOOL TableInit(TABLE FAR *t)
{
    t->Cell = (char FAR * FAR *)OAlloc((unsigned)(sizeof(char FAR *) * MAXR * MAXF));
    if (!t->Cell) return FALSE;
    _fmemset(t->Cell, 0, sizeof(char FAR *) * MAXR * MAXF);
    return TRUE;
}
void TableFree(TABLE FAR *t)
{
    int r, f;
    if (!t->Cell) return;
    for (r = 0; r < t->NR; r++) for (f = 0; f < MAXF; f++) if (CELL(t, r, f)) _ffree(CELL(t, r, f));
    _ffree(t->Cell); t->Cell = NULL;
}
void DbFree(void)
{
    int i;
    if (!Db) return;
    for (i = 0; i < Db->NT; i++) TableFree(&Db->T[i]);
    _ffree(Db); Db = NULL;
}

int AddRecord(TABLE FAR *t)
{
    int f, r;
    if (t->NR >= MAXR) return -1;
    r = t->NR++;
    for (f = 0; f < t->NF; f++) {
        CELL(t, r, f) = NULL;
        if (t->F[f].Type == FT_AUTO) { char n[12]; sprintf(n, "%ld", ++t->NextId); SetVal(t, r, f, n); }
        if (t->F[f].Type == FT_YESNO) SetVal(t, r, f, "No");
    }
    return r;
}
void DelRecord(TABLE FAR *t, int r)
{
    int f;
    for (f = 0; f < MAXF; f++) if (CELL(t, r, f)) _ffree(CELL(t, r, f));
    _fmemmove(&CELL(t, r, 0), &CELL(t, r + 1, 0), (long)(t->NR - r - 1) * MAXF * sizeof(char FAR *));
    t->NR--;
    for (f = 0; f < MAXF; f++) CELL(t, t->NR, f) = NULL;
}

/* a value as typed, checked against its field's type (Out: as stored); FALSE with a reason */
BOOL CheckValue(int Type, const char *In, char *Out, const char **Why)
{
    char *end;
    strcpy(Out, In);
    while (*Out == ' ') memmove(Out, Out + 1, strlen(Out));
    if (!Out[0]) return TRUE;
    switch (Type) {
    case FT_NUMBER: case FT_CURRENCY: {
        char t[40]; int k = 0; const char *p = Out; double d;
        while (*p && k < 39) { if (*p != '$' && *p != ',') t[k++] = *p; p++; }
        t[k] = 0;
        d = strtod(t, &end);
        if (*end) { *Why = "The value you entered isn't a number."; return FALSE; }
        if (Type == FT_CURRENCY) sprintf(Out, "%.2f", d); else sprintf(Out, "%.10g", d);
        return TRUE; }
    case FT_DATE: {
        int m, d, y;
        if (sscanf(Out, "%d/%d/%d", &m, &d, &y) != 3 || m < 1 || m > 12 || d < 1 || d > 31) { *Why = "Type the date as month/day/year (11/30/97)."; return FALSE; }
        if (y < 100) y += y < 50 ? 2000 : 1900;
        sprintf(Out, "%d/%d/%d", m, d, y);
        return TRUE; }
    case FT_YESNO: strcpy(Out, (toupper((BYTE)Out[0]) == 'Y' || Out[0] == '1' || toupper((BYTE)Out[0]) == 'T') ? "Yes" : "No"); return TRUE;
    case FT_AUTO: *Why = "An AutoNumber field is numbered by Apex Base: it can't be typed in."; return FALSE;
    }
    return TRUE;
}
void BsShown(int Type, const char FAR *v, char *Out)
{
    if (Type == FT_CURRENCY && *v) {
        char t[32]; double d; char *p; int k, n, intlen, o = 0;
        _fstrncpy(t, v, 31); t[31] = 0;
        d = strtod(t, NULL);
        sprintf(t, "%.2f", d < 0 ? -d : d);
        p = strchr(t, '.'); intlen = (int)(p - t);
        if (d < 0) Out[o++] = '(';
        Out[o++] = '$';
        for (k = 0; k < intlen; k++) { Out[o++] = t[k]; n = intlen - k - 1; if (n && n % 3 == 0) Out[o++] = ','; }
        strcpy(Out + o, p);
        if (d < 0) strcat(Out, ")");
        return;
    }
    _fstrncpy(Out, v, 63); Out[63] = 0;
}

/* compare two values of a type: <0, 0, >0 */
long DateNum(const char FAR *v) { int m = 0, d = 0, y = 0; char t[20]; _fstrncpy(t, v, 19); t[19] = 0; sscanf(t, "%d/%d/%d", &m, &d, &y); return y * 10000L + m * 100 + d; }
int Compare(int Type, const char FAR *a, const char FAR *b)
{
    char x[64], y[64];
    if (Type == FT_NUMBER || Type == FT_CURRENCY || Type == FT_AUTO) {
        double p, q;
        _fstrncpy(x, a, 63); x[63] = 0; _fstrncpy(y, b, 63); y[63] = 0;
        p = strtod(x, NULL); q = strtod(y, NULL);
        return p < q ? -1 : p > q;
    }
    if (Type == FT_DATE) { long p = DateNum(a), q = DateNum(b); return p < q ? -1 : p > q; }
    _fstrncpy(x, a, 63); x[63] = 0; _fstrncpy(y, b, 63); y[63] = 0;
    return stricmp(x, y);
}

/* a query's records: their numbers in the table, in order */
int RunQuery(QUERY FAR *q, int *Out, int Max)
{
    TABLE FAR *t = &Db->T[q->Table];
    int r, n = 0, i, j;
    for (r = 0; r < t->NR && n < Max; r++) {
        if (q->CritField >= 0 && q->CritField < t->NF && q->Value[0]) {
            const char FAR *v = Val(t, r, q->CritField);
            char lv[64], lq[32], *found;
            int c;
            const char *why;
            char qv[64];
            int ty = t->F[q->CritField].Type;
            _fstrncpy(lv, v, 63); lv[63] = 0; _fstrcpy(lq, q->Value);
            if (q->Op == OP_CONTAINS || q->Op == OP_BEGINS) {
                strlwr(lv); strlwr(lq);
                found = strstr(lv, lq);
                if (!found || (q->Op == OP_BEGINS && found != lv)) continue;
            } else {
                if (!CheckValue(ty == FT_AUTO ? FT_NUMBER : ty, lq, qv, &why)) strcpy(qv, lq);
                c = Compare(ty, v, qv);
                if ((q->Op == OP_EQ && c) || (q->Op == OP_NE && !c) || (q->Op == OP_LT && c >= 0) || (q->Op == OP_GT && c <= 0) ||
                    (q->Op == OP_LE && c > 0) || (q->Op == OP_GE && c < 0)) continue;
            }
        }
        Out[n++] = r;
    }
    if (q->SortField >= 0 && q->SortField < t->NF)
        for (i = 0; i < n; i++) for (j = i + 1; j < n; j++) {
            int c = Compare(t->F[q->SortField].Type, Val(t, Out[i], q->SortField), Val(t, Out[j], q->SortField));
            if (q->Desc ? c < 0 : c > 0) { int x = Out[i]; Out[i] = Out[j]; Out[j] = x; }
        }
    return n;
}

/* ------------------------------------------------------------------ the file */
void Clean(const char FAR *s, char *Out, int Max)     /* (no tabs or line ends in a stored value) */
{
    int k = 0;
    for (; *s && k < Max - 1; s++) Out[k++] = (*s == '\t' || *s == '\n' || *s == '\r') ? ' ' : *s;
    Out[k] = 0;
}

BOOL DbSave(void)
{
    FILE *f;
    int i, r, k;
    char p[96], s[200];
    if (!Db) return FALSE;
    _fstrcpy(p, Db->Path);
    if (!(f = fopen(p, "w"))) return FALSE;
    fprintf(f, "ABS1\n");
    for (i = 0; i < Db->NT; i++) {
        TABLE FAR *t = &Db->T[i];
        TABLE hd;
        _fmemcpy(&hd, t, sizeof(TABLE));
        fprintf(f, "TABLE\t%s\t%ld\n", hd.Name, hd.NextId);
        for (k = 0; k < hd.NF; k++) fprintf(f, "FIELD\t%s\t%d\t%d\t%s\n", hd.F[k].Name, hd.F[k].Type, hd.F[k].Width, hd.F[k].Desc);
        for (r = 0; r < hd.NR; r++) {
            fputs("ROW", f);
            for (k = 0; k < hd.NF; k++) { Clean(Val(t, r, k), s, sizeof(s)); fprintf(f, "\t%s", s); }
            fputc('\n', f);
        }
    }
    for (i = 0; i < Db->NQ; i++) { QUERY q; _fmemcpy(&q, &Db->Q[i], sizeof(q)); fprintf(f, "QUERY\t%s\t%d\t%u\t%d\t%d\t%d\t%d\t%s\n", q.Name, q.Table, q.Fields, q.CritField, q.Op, q.SortField, q.Desc, q.Value); }
    for (i = 0; i < Db->NFm; i++) { OBJ o; _fmemcpy(&o, &Db->Form[i], sizeof(o)); fprintf(f, "FORM\t%s\t%d\n", o.Name, o.Source); }
    for (i = 0; i < Db->NRp; i++) { OBJ o; _fmemcpy(&o, &Db->Rep[i], sizeof(o)); fprintf(f, "REPORT\t%s\t%d\n", o.Name, o.Source); }
    k = ferror(f);
    fclose(f);
    if (k) MessageBox(NULL, "Apex Base", "The disk is full: Apex Base couldn't save the database.", ICO_ERROR, MB_OK);
    return !k;
}

char *Next(char **p)         /* the next tab-separated part */
{
    char *s = *p, *t;
    if (!s) return "";
    t = strchr(s, '\t');
    if (t) { *t = 0; *p = t + 1; } else *p = NULL;
    return s;
}

BOOL DbLoad(const char *Path)
{
    FILE *f = fopen(Path, "r");
    static char line[1200];
    TABLE FAR *t = NULL;
    if (!f) return FALSE;
    if (!fgets(line, sizeof(line), f) || strncmp(line, "ABS1", 4)) { fclose(f); return FALSE; }
    while (fgets(line, sizeof(line), f)) {
        char *p = line, *kind;
        line[strcspn(line, "\r\n")] = 0;
        kind = Next(&p);
        if (!strcmp(kind, "TABLE") && Db->NT < MAXT) {
            t = &Db->T[Db->NT];
            _fmemset(t, 0, sizeof(TABLE));
            if (!TableInit(t)) break;
            Db->NT++;
            _fstrncpy(t->Name, Next(&p), 23);
            t->NextId = atol(Next(&p));
        } else if (!strcmp(kind, "FIELD") && t && t->NF < MAXF) {
            FIELD FAR *fd = &t->F[t->NF++];
            _fstrncpy(fd->Name, Next(&p), 19);
            fd->Type = (BYTE)MIN(NTYPES - 1, atoi(Next(&p)));
            fd->Width = (BYTE)MAX(40, MIN(250, atoi(Next(&p))));
            _fstrncpy(fd->Desc, Next(&p), 39);
        } else if (!strcmp(kind, "ROW") && t && t->NR < MAXR) {
            int r = t->NR++, k;
            for (k = 0; k < t->NF; k++) { CELL(t, r, k) = NULL; SetVal(t, r, k, Next(&p)); }
        } else if (!strcmp(kind, "QUERY") && Db->NQ < MAXQ) {
            QUERY FAR *q = &Db->Q[Db->NQ++];
            _fstrncpy(q->Name, Next(&p), 23); q->Table = atoi(Next(&p)); q->Fields = (WORD)atol(Next(&p)); q->CritField = atoi(Next(&p));
            q->Op = atoi(Next(&p)); q->SortField = atoi(Next(&p)); q->Desc = atoi(Next(&p)); _fstrncpy(q->Value, Next(&p), 31);
            if (q->Table < 0 || q->Table >= Db->NT) Db->NQ--;
        } else if ((!strcmp(kind, "FORM") && Db->NFm < MAXO) || (!strcmp(kind, "REPORT") && Db->NRp < MAXO)) {
            OBJ FAR *o = kind[0] == 'F' ? &Db->Form[Db->NFm++] : &Db->Rep[Db->NRp++];
            _fstrncpy(o->Name, Next(&p), 23); o->Source = atoi(Next(&p));
        }
    }
    fclose(f);
    _fstrcpy(Db->Path, Path);
    return TRUE;
}

/* ------------------------------------------------------------------ a source of records: a table, or a query's */
typedef struct { int Table, Query; int *Rows; int N; } SRC;
void SrcOpen(SRC *s, int Source)
{
    static int rows[4][MAXR];
    static int slot;
    s->Rows = rows[slot++ % 4];
    if (Source >= 100) { s->Query = Source - 100; s->Table = Db->Q[s->Query].Table; s->N = RunQuery(&Db->Q[s->Query], s->Rows, MAXR); }
    else { int r; s->Query = -1; s->Table = Source; s->N = Db->T[Source].NR; for (r = 0; r < s->N; r++) s->Rows[r] = r; }
}
BOOL SrcShows(SRC *s, int f) { return s->Query < 0 || (Db->Q[s->Query].Fields & (1 << f)); }
void SrcName(int Source, char *Out) { if (Source >= 100) _fstrcpy(Out, Db->Q[Source - 100].Name); else _fstrcpy(Out, Db->T[Source].Name); }
void BsRefresh(void);

/* ------------------------------------------------------------------ the datasheet: a table's (or query's) records in rows */
enum { DS_FIRST = 300, DS_PREV, DS_NEXT, DS_LAST, DS_NEW, DS_DEL, DS_CLOSE, DS_FIND, DS_SORTUP, DS_SORTDOWN, DS_DESIGN, DS_PRINT };
static MENUITEM DsFile[] = { { "&Print...", DS_PRINT, -1 }, { "-" }, { "&Close", DS_CLOSE, -1 }, { NULL } };
static MENUITEM DsRecords[] = { { "&New Record", DS_NEW, -1 }, { "&Delete Record", DS_DEL, -1 }, { "-" }, { "Sort &Ascending", DS_SORTUP, -1 },
    { "Sort &Descending", DS_SORTDOWN, -1 }, { "-" }, { "&Find...", DS_FIND, -1 }, { NULL } };
static MENU DsMenu[] = { { "&File", DsFile }, { "&Records", DsRecords }, { NULL } };
static const TBITEM DsBar[] = { { TB_DESIGN, DS_DESIGN }, { TBSEP }, { TB_PRINT, DS_PRINT }, { TBSEP }, { TB_SORTUP, DS_SORTUP }, { TB_SORTDOWN, DS_SORTDOWN },
    { TB_FILTER, DS_FIND }, { TBSEP }, { TB_NEWRECORD, DS_NEW }, { TB_DELRECORD, DS_DEL }, { TBSEP }, { TB_HELP, 999 }, { TBEND } };

typedef struct {
    OFRAME F;
    int Source;
    SRC S;
    int Row, Col, Top, Left;            /* Row == S.N: the new record's row */
    BOOL Editing, ReadOnly;
    char Edit[128];
    int Caret;
    BOOL Form;                          /* a form: one record at a time */
} SHEET;
#define SHT(w) ((SHEET FAR *)(w)->Data)

int VisFields(SHEET FAR *s, int *Out)
{
    TABLE FAR *t = &Db->T[s->S.Table];
    int f, n = 0;
    for (f = 0; f < t->NF; f++) if (SrcShows(&s->S, f)) Out[n++] = f;
    return n;
}

void BsCommit(WIN *w)
{
    SHEET FAR *s = SHT(w);
    TABLE FAR *t = &Db->T[s->S.Table];
    int vis[MAXF], n = VisFields(s, vis), f, r;
    char out[128];
    const char *why = NULL;
    if (!s->Editing) return;
    s->Editing = FALSE;
    if (s->Col >= n) return;
    f = vis[s->Col];
    if (!CheckValue(t->F[f].Type, s->Edit, out, &why)) { MessageBox(w, "Apex Base", why, ICO_WARN, MB_OK); return; }
    if (s->Row >= s->S.N) {     /* typing in the new row makes a record */
        if (!out[0]) return;
        if ((r = AddRecord(t)) < 0) { MessageBox(w, "Apex Base", "A table can hold 250 records.", ICO_WARN, MB_OK); return; }
        s->S.Rows[s->S.N++] = r;
    }
    r = s->S.Rows[s->Row];
    SetVal(t, r, f, out);
    DbSave();
    BsRefresh();
}

RECT GridArea(WIN *w) { RECT d = OfDoc(w); return MkRect(d.x, d.y, d.w - 16, d.h - 20); }
int GridRows(WIN *w) { return MAX(1, (GridArea(w).h - DROWH) / DROWH); }

void NavBar(WIN *w, RECT d, int Cur, int Total)
{
    int y = d.y + d.h - 20, x = d.x + 4, i;
    char s[32];
    (void)w;
    FillRect(d.x, y, d.w, 20, Sc.Face);
    DrawText(&FontUi, x, y + 3, "Record:", Sc.Text);
    x += 50;
    for (i = 0; i < 5; i++) {
        int bx = x + (i < 2 ? i * 18 : 2 * 18 + 50 + (i - 2) * 18);
        Bevel1(bx, y + 2, 17, 16, FALSE);
        switch (i) {
        case 0: VLine(bx + 5, y + 6, 8, C_BLACK); /* fall through */
        case 1: { int k; for (k = 0; k < 4; k++) VLine(bx + 7 + k + (i == 1) - 1, y + 10 - k, 2 * k + 1, C_BLACK); } break;
        case 2: case 3: { int k; for (k = 0; k < 4; k++) VLine(bx + 10 - k - (i == 3), y + 10 - k, 2 * k + 1, C_BLACK); if (i == 3) VLine(bx + 11, y + 6, 8, C_BLACK); } break;
        case 4: { int k; for (k = 0; k < 4; k++) VLine(bx + 8 - k, y + 10 - k, 2 * k + 1, C_BLACK); DrawText(&FontBold, bx + 9, y + 1, "*", C_BLACK); } break;
        }
    }
    FillRect(x + 37, y + 2, 48, 16, C_WHITE);
    Bevel1(x + 36, y + 1, 50, 18, TRUE);
    sprintf(s, "%d", Cur + 1);
    DrawText(&FontUi, x + 40, y + 3, s, Sc.Text);
    sprintf(s, "of %d", Total);
    DrawText(&FontUi, x + 2 * 18 + 50 + 3 * 18 + 8, y + 3, s, Sc.Text);
}

void SheetPaint(WIN *w, RECT d)
{
    SHEET FAR *s = SHT(w);
    TABLE FAR *t = &Db->T[s->S.Table];
    RECT g = GridArea(w), keep = Clip, cl;
    int vis[MAXF], n = VisFields(s, vis), i, k, x, y;
    char v[70];
    FillRect(d.x, d.y, d.w, d.h, C_WHITE);
    if (s->Form) {      /* the form: a label and a box for each field */
        int r = s->Row < s->S.N ? s->S.Rows[s->Row] : -1;
        FillRect(d.x, d.y, d.w, d.h - 20, Sc.Face);
        { char nm[24]; SrcName(s->Source, nm); ODrawText(FACE_SANS, 4, ST_BOLD, d.x + 14, d.y + 8, nm, 23, C_NAVY); }
        for (i = 0; i < n; i++) {
            int f = vis[i];
            y = d.y + 44 + i * 30;
            if (y + 24 > d.y + d.h - 20) break;
            _fstrcpy(v, t->F[f].Name); strcat(v, ":");
            DrawText(&FontUi, d.x + 14, y + 4, v, Sc.Text);
            FillRect(d.x + 130, y, d.w - 150, 22, C_WHITE);
            Bevel1(d.x + 129, y - 1, d.w - 148, 24, TRUE);
            if (s->Editing && s->Col == i) {
                DrawText(&FontUi, d.x + 134, y + 4, s->Edit, C_BLACK);
                if ((Ticks() / 9) & 1) {} else VLine(d.x + 134 + TextWidthN(&FontUi, s->Edit, s->Caret), y + 3, 16, C_BLACK);
            } else if (r >= 0) {
                BsShown(t->F[f].Type, Val(t, r, f), v);
                if (t->F[f].Type == FT_YESNO) { Bevel1(d.x + 134, y + 4, 14, 14, TRUE); FillRect(d.x + 135, y + 5, 12, 12, C_WHITE); if (v[0] == 'Y') { Line(d.x + 137, y + 10, d.x + 140, y + 13, C_BLACK); Line(d.x + 140, y + 13, d.x + 145, y + 7, C_BLACK); } }
                else DrawTextFit(&FontUi, d.x + 134, y + 4, v, C_BLACK, d.w - 160);
            }
            if (s->Col == i && !s->Editing) FrameRect(d.x + 129, y - 1, d.w - 148, 24, C_NAVY);
        }
        NavBar(w, d, s->Row, s->S.N);
        return;
    }
    if (!RectAnd(&cl, &keep, &g)) goto nav;
    SetClip(cl);
    /* the field names */
    Bevel1(g.x, g.y, 20, DROWH, FALSE);
    FillRect(g.x + 1, g.y + 1, 18, DROWH - 2, Sc.Face);
    for (i = s->Left, x = g.x + 20; i < n && x < g.x + g.w; x += t->F[vis[i]].Width, i++) {
        int cw = t->F[vis[i]].Width;
        Bevel1(x, g.y, cw, DROWH, FALSE);
        FillRect(x + 1, g.y + 1, cw - 2, DROWH - 2, Sc.Face);
        _fstrcpy(v, t->F[vis[i]].Name);
        DrawTextFit(&FontUi, x + 4, g.y + 2, v, Sc.Text, cw - 6);
    }
    /* the records, then the new one */
    for (k = s->Top, y = g.y + DROWH; k <= s->S.N && y < g.y + g.h; k++, y += DROWH) {
        int r = k < s->S.N ? s->S.Rows[k] : -1;
        BOOL cur = k == s->Row;
        if (k == s->S.N && s->ReadOnly) break;
        Bevel1(g.x, y, 20, DROWH, FALSE);
        FillRect(g.x + 1, y + 1, 18, DROWH - 2, Sc.Face);
        if (cur) { int a; for (a = 0; a < 4; a++) VLine(g.x + 7 + a, y + 5 + a, 9 - 2 * a, C_BLACK); }
        else if (k == s->S.N) DrawText(&FontBold, g.x + 6, y + 2, "*", C_BLACK);
        for (i = s->Left, x = g.x + 20; i < n && x < g.x + g.w; x += t->F[vis[i]].Width, i++) {
            int f = vis[i], cw = t->F[f].Width;
            HLine(x, y + DROWH - 1, cw, C_SILVER);
            VLine(x + cw - 1, y, DROWH, C_SILVER);
            if (cur && i == s->Col && s->Editing) {
                FillRect(x, y, cw - 1, DROWH - 1, C_WHITE);
                DrawText(&FontUi, x + 3, y + 2, s->Edit, C_BLACK);
                if (!((Ticks() / 9) & 1)) VLine(x + 3 + TextWidthN(&FontUi, s->Edit, s->Caret), y + 2, DROWH - 4, C_BLACK);
                continue;
            }
            if (cur && i == s->Col) FillRect(x, y, cw - 1, DROWH - 1, Sc.Highlight);
            if (r < 0) { if (t->F[f].Type == FT_AUTO && i == 0) DrawText(&FontUi, x + 3, y + 2, "(AutoNumber)", Sc.Shadow); continue; }
            BsShown(t->F[f].Type, Val(t, r, f), v);
            if (t->F[f].Type == FT_YESNO) {
                int bx = x + cw / 2 - 6;
                Bevel1(bx, y + 3, 12, 12, TRUE); FillRect(bx + 1, y + 4, 10, 10, C_WHITE);
                if (v[0] == 'Y') { Line(bx + 2, y + 8, bx + 4, y + 11, C_BLACK); Line(bx + 4, y + 11, bx + 9, y + 5, C_BLACK); }
            } else {
                BOOL right = t->F[f].Type == FT_NUMBER || t->F[f].Type == FT_CURRENCY || t->F[f].Type == FT_AUTO;
                int tw = TextWidth(&FontUi, v);
                DrawTextFit(&FontUi, right ? x + cw - 4 - MIN(tw, cw - 6) : x + 3, y + 2, v, cur && i == s->Col ? Sc.HighlightText : C_BLACK, cw - 6);
            }
        }
    }
    Clip = keep;
nav:
    DrawScrollbar(MkRect(d.x + d.w - 16, d.y, 16, d.h - 20), TRUE, s->Top, s->S.N + 1, GridRows(w));
    NavBar(w, d, s->Row, s->S.N);
}

void SheetGo(WIN *w, int Row, int Col)
{
    SHEET FAR *s = SHT(w);
    int vis[MAXF], n = VisFields(s, vis), last = s->ReadOnly ? s->S.N - 1 : s->S.N;
    BsCommit(w);
    s->Row = MAX(0, MIN(last, Row)); s->Col = MAX(0, MIN(n - 1, Col));
    if (s->Row < s->Top) s->Top = s->Row;
    if (!s->Form && s->Row >= s->Top + GridRows(w)) s->Top = s->Row - GridRows(w) + 1;
    OfInvalidateDoc(w);
}

void SheetEdit(WIN *w, BOOL Fresh)
{
    SHEET FAR *s = SHT(w);
    TABLE FAR *t = &Db->T[s->S.Table];
    int vis[MAXF], n = VisFields(s, vis), f;
    if (s->ReadOnly || s->Col >= n) return;
    f = vis[s->Col];
    if (t->F[f].Type == FT_AUTO) return;
    if (t->F[f].Type == FT_YESNO) {     /* a tick box: just flips */
        int r;
        if (s->Row >= s->S.N) { if ((r = AddRecord(t)) < 0) return; s->S.Rows[s->S.N++] = r; }
        r = s->S.Rows[s->Row];
        SetVal(t, r, f, Val(t, r, f)[0] == 'Y' ? "No" : "Yes");
        DbSave(); BsRefresh();
        return;
    }
    s->Editing = TRUE;
    if (Fresh || s->Row >= s->S.N) s->Edit[0] = 0;
    else { char v[70]; BsShown(t->F[f].Type == FT_CURRENCY ? FT_TEXT : t->F[f].Type, Val(t, s->S.Rows[s->Row], f), v); strcpy(s->Edit, v); }
    s->Caret = (int)strlen(s->Edit);
    OfInvalidateDoc(w);
}

void SheetSort(WIN *w, BOOL Down)
{
    SHEET FAR *s = SHT(w);
    TABLE FAR *t = &Db->T[s->S.Table];
    int vis[MAXF], n = VisFields(s, vis), i, j, f;
    BsCommit(w);
    if (s->Col >= n) return;
    f = vis[s->Col];
    for (i = 0; i < s->S.N; i++) for (j = i + 1; j < s->S.N; j++) {
        int c = Compare(t->F[f].Type, Val(t, s->S.Rows[i], f), Val(t, s->S.Rows[j], f));
        if (Down ? c < 0 : c > 0) { int x = s->S.Rows[i]; s->S.Rows[i] = s->S.Rows[j]; s->S.Rows[j] = x; }
    }
    OfInvalidateDoc(w);
}

void PrintSource(WIN *w, int Source);
void OpenDesign(int Table);
void SheetCommand(WIN *w, int Id)
{
    SHEET FAR *s = SHT(w);
    TABLE FAR *t = &Db->T[s->S.Table];
    switch (Id) {
    case DS_FIRST: SheetGo(w, 0, s->Col); break;
    case DS_PREV: SheetGo(w, s->Row - 1, s->Col); break;
    case DS_NEXT: SheetGo(w, s->Row + 1, s->Col); break;
    case DS_LAST: SheetGo(w, s->S.N - 1, s->Col); break;
    case DS_NEW: if (!s->ReadOnly) SheetGo(w, s->S.N, 0); break;
    case DS_DEL:
        BsCommit(w);
        if (s->ReadOnly || s->Row >= s->S.N) break;
        if (MessageBox(w, "Apex Base", "You are about to delete 1 record.\n\nIf you click Yes, you won't be able to undo this.\nAre you sure?", ICO_WARN, MB_YESNO) != ID_YES) break;
        DelRecord(t, s->S.Rows[s->Row]);
        DbSave(); BsRefresh();
        break;
    case DS_CLOSE: WinClose(w); break;
    case DS_SORTUP: SheetSort(w, FALSE); break;
    case DS_SORTDOWN: SheetSort(w, TRUE); break;
    case DS_PRINT: BsCommit(w); PrintSource(w, s->Source); break;
    case DS_DESIGN: if (s->Source < 100) { int tb = s->Source; WinClose(w); OpenDesign(tb); } else MessageBox(w, "Apex Base", "Change a query from the Database window: select it, then click Design.", ICO_INFO, MB_OK); break;
    case DS_FIND: {
        static char f[40];
        int vis[MAXF], n = VisFields(s, vis), k;
        if (!InputBox(w, "Find", "Find what (in the current field):", f, sizeof(f)) || !f[0] || s->Col >= n) break;
        for (k = 1; k <= s->S.N; k++) {
            int row = (s->Row + k) % s->S.N;
            char v[70], lf[40];
            BsShown(t->F[vis[s->Col]].Type, Val(t, s->S.Rows[row], vis[s->Col]), v);
            strlwr(v); strcpy(lf, f); strlwr(lf);
            if (strstr(v, lf)) { SheetGo(w, row, s->Col); return; }
        }
        MessageBox(w, "Apex Base", "Apex Base finished searching the records. The search item wasn't found.", ICO_INFO, MB_OK);
        break; }
    case 999: OfficeHelp(w, "Apex Base"); break;
    }
}

BOOL SheetKey(WIN *w, int k)
{
    SHEET FAR *s = SHT(w);
    BYTE ch = (BYTE)(k & 0xFF);
    int vis[MAXF], n = VisFields(s, vis);
    if (s->Editing) {
        int len = (int)strlen(s->Edit);
        if (k == K_ESC) { s->Editing = FALSE; OfInvalidateDoc(w); return TRUE; }
        if (k == K_ENTER || k == K_TAB) { SheetGo(w, s->Form ? s->Row : s->Row + (k == K_ENTER && !s->Form), s->Col + (k == K_TAB || s->Form)); if (s->Form && k == K_ENTER && s->Col == n - 1) SheetGo(w, s->Row + 1, 0); return TRUE; }
        if (k == K_UP || k == K_DOWN) { SheetGo(w, s->Row + (k == K_DOWN ? 1 : -1), s->Col); return TRUE; }
        if (k == K_LEFT) { if (s->Caret > 0) s->Caret--; }
        else if (k == K_RIGHT) { if (s->Caret < len) s->Caret++; }
        else if (k == K_HOME) s->Caret = 0;
        else if (k == K_END) s->Caret = len;
        else if (k == K_BACK) { if (s->Caret > 0) { memmove(s->Edit + s->Caret - 1, s->Edit + s->Caret, len - s->Caret + 1); s->Caret--; } }
        else if (k == K_DEL) { if (s->Caret < len) memmove(s->Edit + s->Caret, s->Edit + s->Caret + 1, len - s->Caret); }
        else if (ch >= 32 && ch != 127 && len < 120) { memmove(s->Edit + s->Caret + 1, s->Edit + s->Caret, len - s->Caret + 1); s->Edit[s->Caret++] = (char)ch; }
        else return FALSE;
        OfInvalidateDoc(w);
        return TRUE;
    }
    switch (k) {
    case K_UP: SheetGo(w, s->Form ? s->Row : s->Row - 1, s->Form ? s->Col - 1 : s->Col); return TRUE;
    case K_DOWN: SheetGo(w, s->Form ? s->Row : s->Row + 1, s->Form ? s->Col + 1 : s->Col); return TRUE;
    case K_LEFT: case K_STAB: SheetGo(w, s->Row, s->Col - 1); return TRUE;
    case K_RIGHT: case K_TAB: SheetGo(w, s->Row, s->Col + 1); return TRUE;
    case K_PGUP: SheetGo(w, s->Row - (s->Form ? 1 : GridRows(w)), s->Col); return TRUE;
    case K_PGDN: SheetGo(w, s->Row + (s->Form ? 1 : GridRows(w)), s->Col); return TRUE;
    case K_HOME: SheetGo(w, s->Row, 0); return TRUE;
    case K_END: SheetGo(w, s->Row, n - 1); return TRUE;
    case K_F2: case K_ENTER: SheetEdit(w, FALSE); return TRUE;
    case K_DEL: SheetCommand(w, DS_DEL); return TRUE;
    }
    if (ch == ' ' && s->Col < n && Db->T[s->S.Table].F[vis[s->Col]].Type == FT_YESNO) { SheetEdit(w, FALSE); return TRUE; }
    if (ch >= 32 && ch != 127 && !s->ReadOnly) {
        SheetEdit(w, TRUE);
        if (s->Editing) { s->Edit[0] = (char)ch; s->Edit[1] = 0; s->Caret = 1; OfInvalidateDoc(w); }
        return TRUE;
    }
    return FALSE;
}

void SheetMouse(WIN *w, int Ev, int x, int y)
{
    SHEET FAR *s = SHT(w);
    TABLE FAR *t = &Db->T[s->S.Table];
    RECT d = OfDoc(w);
    int vis[MAXF], n = VisFields(s, vis), i, cx;
    if (Ev != M_DOWN && Ev != M_DBL) return;
    if (y >= d.h - 20) {        /* the record buttons */
        int bx = 54, k;
        for (k = 0; k < 5; k++) {
            int b = bx + (k < 2 ? k * 18 : 2 * 18 + 50 + (k - 2) * 18);
            if (x >= b && x < b + 17) { SheetCommand(w, k == 0 ? DS_FIRST : k == 1 ? DS_PREV : k == 2 ? DS_NEXT : k == 3 ? DS_LAST : DS_NEW); return; }
        }
        return;
    }
    if (s->Form) {
        int k = (y - 44) / 30;
        if (y >= 44 && k >= 0 && k < n) { SheetGo(w, s->Row, k); if (Ev == M_DBL || t->F[vis[k]].Type == FT_YESNO) SheetEdit(w, FALSE); else SheetEdit(w, FALSE); }
        return;
    }
    if (x >= d.w - 16) {
        int hit = ScrollbarHit(MkRect(d.x + d.w - 16, d.y, 16, d.h - 20), TRUE, x + d.x, y + d.y, s->Top, s->S.N + 1, GridRows(w));
        s->Top = MAX(0, MIN(s->S.N, s->Top + (hit < 0 ? -GridRows(w) / 2 - 1 : GridRows(w) / 2 + 1)));
        OfInvalidateDoc(w);
        return;
    }
    if (y < DROWH) return;
    for (i = s->Left, cx = 20; i < n; cx += t->F[vis[i]].Width, i++)
        if (x >= cx && x < cx + t->F[vis[i]].Width) {
            SheetGo(w, s->Top + (y - DROWH) / DROWH, i);
            if (Ev == M_DBL || t->F[vis[i]].Type == FT_YESNO) SheetEdit(w, FALSE);
            return;
        }
    if (x < 20) SheetGo(w, s->Top + (y - DROWH) / DROWH, s->Col);
}

void SheetTimer(WIN *w) { SHEET FAR *s = SHT(w); if (s->Editing && w->Tag++ % 9 == 0) OfInvalidateDoc(w); }
BOOL SheetClose(WIN *w) { BsCommit(w); return TRUE; }
void SheetDestroy(WIN *w) { _ffree(w->Data); w->Data = NULL; }

void OpenSheet(int Source, BOOL Form)
{
    SHEET FAR *s = (SHEET FAR *)OAlloc(sizeof(SHEET));
    WIN *w;
    char t[48], nm[24];
    if (!s) return;
    _fmemset(s, 0, sizeof(SHEET));
    s->Source = Source; s->Form = Form;
    SrcOpen(&s->S, Source);
    s->ReadOnly = Source >= 100;
    SrcName(Source, nm);
    sprintf(t, "%s : %s", nm, Form ? "Form" : Source >= 100 ? "Select Query" : "Table");
    w = WinCreate(t, Form ? ICO_FORM : Source >= 100 ? ICO_QUERY : ICO_TABLE, 70 + (int)(Ticks() % 6) * 16, 50 + (int)(Ticks() % 6) * 14,
                  MIN(ScreenW - 90, Form ? 460 : 560), MIN(WorkArea.h - 70, Form ? 380 : 340), WS_NORMAL);
    if (!w) { _ffree(s); return; }
    if (!Form) w->Menu = DsMenu;
    WinLayout(w);
    s->F.Bar[0] = DsBar; s->F.NBars = Form ? 0 : 1;
    s->F.DocPaint = SheetPaint; s->F.DocMouse = SheetMouse; s->F.AppTimer = SheetTimer;
    OfInit(w, &s->F);
    w->Command = SheetCommand; w->Key = SheetKey; w->Close = SheetClose; w->Destroy = SheetDestroy; w->Resized = InvalidateWin;
    w->MinW = 300; w->MinH = 200;
    WinShow(w);
}

/* every open sheet, after the data changed */
void BsRefresh(void)
{
    int i;
    for (i = 0; i < NWins; i++) {
        WIN *w = Wins[i];
        if (w->Paint && w->Command == SheetCommand && w->Data) {
            SHEET FAR *s = SHT(w);
            int row = s->Row;
            SrcOpen(&s->S, s->Source);
            if (row > s->S.N) row = s->S.N;
            s->Row = row;
            OfInvalidateDoc(w);
        }
    }
    if (DbWin) Invalidate(DbWin->Client);
}

/* ------------------------------------------------------------------ the report: a page */
typedef struct { int Source, Top; } REPORTW;
void ReportPaint(WIN *w)
{
    REPORTW FAR *rp = (REPORTW FAR *)w->Data;
    RECT c = w->Client, pg;
    SRC s;
    TABLE FAR *t;
    int vis[MAXF], n = 0, f, k, x, y;
    char nm[24], v[70], d[40];
    if (!Db) return;
    SrcOpen(&s, rp->Source);
    t = &Db->T[s.Table];
    for (f = 0; f < t->NF; f++) if (SrcShows(&s, f)) vis[n++] = f;
    FillRect(c.x, c.y, c.w, c.h, Sc.Shadow);
    pg = MkRect(c.x + 16, c.y + 12 - rp->Top, c.w - 32, 1000);
    FillRect(pg.x, pg.y, pg.w, pg.h, C_WHITE);
    SrcName(rp->Source, nm);
    ODrawText(FACE_SERIF, 5, ST_BOLD | ST_ITALIC, pg.x + 24, pg.y + 20, nm, 23, C_BLACK);
    FmtDate(d, TRUE);
    DrawText(&FontUi, pg.x + pg.w - 24 - TextWidth(&FontUi, d), pg.y + 30, d, C_BLACK);
    y = pg.y + 64;
    HLine(pg.x + 24, y - 4, pg.w - 48, C_BLACK); HLine(pg.x + 24, y - 3, pg.w - 48, C_BLACK);
    for (k = 0, x = pg.x + 24; k < n; x += t->F[vis[k]].Width, k++) { _fstrcpy(v, t->F[vis[k]].Name); ODrawText(FACE_SANS, 1, ST_BOLD, x, y, v, 60, C_NAVY); }
    y += 20;
    HLine(pg.x + 24, y - 2, pg.w - 48, C_GREY);
    for (k = 0; k < s.N && y < c.y + c.h; k++, y += 18) {
        int i;
        for (i = 0, x = pg.x + 24; i < n; x += t->F[vis[i]].Width, i++) {
            BsShown(t->F[vis[i]].Type, Val(t, s.Rows[k], vis[i]), v);
            DrawTextFit(&FontUi, x, y, v, C_BLACK, t->F[vis[i]].Width - 6);
        }
    }
    y += 10;
    HLine(pg.x + 24, y, pg.w - 48, C_BLACK);
    sprintf(v, "%d record%s", s.N, s.N == 1 ? "" : "s");
    DrawText(&FontUi, pg.x + 24, y + 6, v, C_BLACK);
    DrawText(&FontUi, pg.x + pg.w - 24 - TextWidth(&FontUi, "Page 1 of 1"), y + 6, "Page 1 of 1", C_BLACK);
}
void ReportCmd(WIN *w, int Id) { REPORTW FAR *rp = (REPORTW FAR *)w->Data; if (Id == 1) PrintSource(w, rp->Source); if (Id == 2) WinClose(w); }
BOOL ReportKey(WIN *w, int k)
{
    REPORTW FAR *rp = (REPORTW FAR *)w->Data;
    if (k == K_DOWN || k == K_PGDN) rp->Top += k == K_DOWN ? 18 : 200;
    else if (k == K_UP || k == K_PGUP) rp->Top = MAX(0, rp->Top - (k == K_UP ? 18 : 200));
    else return FALSE;
    Invalidate(w->Client);
    return TRUE;
}
static MENUITEM RpFile[] = { { "&Print...", 1, -1 }, { "-" }, { "&Close", 2, -1 }, { NULL } };
static MENU RpMenu[] = { { "&File", RpFile }, { NULL } };
void ReportDestroy(WIN *w) { _ffree(w->Data); w->Data = NULL; }
void OpenReport(int Source)
{
    REPORTW FAR *rp = (REPORTW FAR *)OAlloc(sizeof(REPORTW));
    WIN *w;
    char t[48], nm[24];
    if (!rp) return;
    rp->Source = Source; rp->Top = 0;
    SrcName(Source, nm);
    sprintf(t, "%s : Report", nm);
    w = WinCreate(t, ICO_REPORT, 80, 40, MIN(ScreenW - 100, 600), MIN(WorkArea.h - 50, 440), WS_NORMAL);
    if (!w) { _ffree(rp); return; }
    w->Data = rp; w->Menu = RpMenu; WinLayout(w);
    w->Paint = ReportPaint; w->Command = ReportCmd; w->Key = ReportKey; w->Destroy = ReportDestroy; w->Resized = InvalidateWin;
    WinShow(w);
}

void PrintSource(WIN *w, int Source)
{
    SRC s;
    TABLE FAR *t;
    char FAR *out = (char FAR *)OAlloc(16000);
    unsigned n = 0;
    int vis[MAXF], nv = 0, f, k, i;
    char nm[24], v[70];
    if (!out) return;
    SrcOpen(&s, Source);
    t = &Db->T[s.Table];
    for (f = 0; f < t->NF; f++) if (SrcShows(&s, f)) vis[nv++] = f;
    SrcName(Source, nm);
    n += sprintf(out + n, "%s\n\n", nm);
    for (k = -1; k < s.N && n < 15500; k++) {
        for (i = 0; i < nv; i++) {
            int cw = t->F[vis[i]].Width / 7, m;
            if (k < 0) _fstrcpy(v, t->F[vis[i]].Name); else BsShown(t->F[vis[i]].Type, Val(t, s.Rows[k], vis[i]), v);
            v[MIN(cw, 69)] = 0;
            for (m = 0; v[m]; m++) out[n++] = v[m];
            for (; m <= cw; m++) out[n++] = ' ';
        }
        out[n++] = '\n';
    }
    OfficePrint(w, nm, out, n);
    _ffree(out);
}

/* ------------------------------------------------------------------ table design */
typedef struct { int Table, Sel; } DESIGN;
enum { TD_ADD = 400, TD_EDIT, TD_DEL, TD_CLOSE, TD_KEY };
static MENUITEM TdFile[] = { { "&Close", TD_CLOSE, -1 }, { NULL } };
static MENUITEM TdEdit[] = { { "&Add Field...", TD_ADD, -1 }, { "&Change Field...", TD_EDIT, -1 }, { "&Delete Field", TD_DEL, -1 }, { NULL } };
static MENU TdMenu[] = { { "&File", TdFile }, { "&Edit", TdEdit }, { NULL } };

void BsDesignPaint(WIN *w)
{
    DESIGN FAR *dz = (DESIGN FAR *)w->Data;
    TABLE FAR *t = &Db->T[dz->Table];
    RECT c = w->Client;
    int i, y;
    char v[48];
    static const char *heads[] = { "Field Name", "Data Type", "Description" };
    static const int xs[] = { 20, 170, 290 };
    FillRect(c.x, c.y, c.w, c.h, Sc.Face);
    FillRect(c.x + 4, c.y + 4, c.w - 8, c.h - 70, C_WHITE);
    for (i = 0; i < 3; i++) { Bevel1(c.x + 4 + xs[i] - (i ? 0 : 16), c.y + 4, (i < 2 ? xs[i + 1] : c.w - 8) - xs[i] + (i ? 0 : 16), 18, FALSE); DrawText(&FontUi, c.x + 8 + xs[i], c.y + 6, heads[i], Sc.Text); }
    for (i = 0, y = c.y + 22; i < MAXF; i++, y += 18) {
        HLine(c.x + 4, y + 17, c.w - 8, C_SILVER);
        Bevel1(c.x + 4, y, 16, 18, FALSE);
        if (i == dz->Sel) { int a; for (a = 0; a < 4; a++) VLine(c.x + 8 + a, y + 5 + a, 9 - 2 * a, C_BLACK); FillRect(c.x + 20, y, c.w - 28, 17, Sc.Highlight); }
        if (i >= t->NF) continue;
        _fstrcpy(v, t->F[i].Name); DrawText(&FontUi, c.x + 8 + xs[0], y + 2, v, i == dz->Sel ? Sc.HighlightText : C_BLACK);
        DrawText(&FontUi, c.x + 8 + xs[1], y + 2, TypeNames[t->F[i].Type], i == dz->Sel ? Sc.HighlightText : C_BLACK);
        _fstrcpy(v, t->F[i].Desc); DrawTextFit(&FontUi, c.x + 8 + xs[2], y + 2, v, i == dz->Sel ? Sc.HighlightText : C_BLACK, c.w - xs[2] - 20);
    }
    DrawText(&FontUi, c.x + 8, c.y + c.h - 58, "Double-click a field to change it. A field's name can be up to 19 characters.", Sc.Text);
}

static char FName[20], FDesc[40];
static int FType;
void FieldCmd(WIN *w, int Id)
{
    CTRL *c;
    if ((c = FindCtrl(w, 10))) strncpy(FName, c->Buf, 19);
    if ((c = FindCtrl(w, 12))) strncpy(FDesc, c->Buf, 39);
    if ((c = FindCtrl(w, 11)) && c->Value >= 0) FType = c->Value;
    if (Id == ID_OK || Id == ID_CANCEL) { w->Result = Id; WinDestroy(w); }
}
BOOL FieldDialog(WIN *Owner, const char *Title)
{
    WIN *w = WinCreate(Title, -1, 0, 0, 2 * FRAME + 360, 2 * FRAME + CAPTION + 130, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
    CTRL *c;
    if (!w) return FALSE;
    WinCenter(w);
    w->Owner = Owner; w->Command = FieldCmd;
    AddCtrl(w, CT_LABEL, 0, 12, 14, 84, 16, "Field &name:");
    AddCtrl(w, CT_EDIT, 10, 100, 10, 160, 22, FName);
    AddCtrl(w, CT_LABEL, 0, 12, 44, 84, 16, "Data &type:");
    c = AddCtrl(w, CT_COMBO, 11, 100, 40, 160, 22, ""); c->Items = TypeNames; c->Count = NTYPES; c->Value = FType;
    AddCtrl(w, CT_LABEL, 0, 12, 74, 84, 16, "&Description:");
    AddCtrl(w, CT_EDIT, 12, 100, 70, 248, 22, FDesc);
    AddCtrl(w, CT_BUTTON, ID_OK, 272, 10, 76, 23, "OK")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, ID_CANCEL, 272, 38, 76, 23, "Cancel");
    w->Focus = 1;
    WinShow(w);
    return RunModal(w) == ID_OK && FName[0];
}

void DesignCmd(WIN *w, int Id)
{
    DESIGN FAR *dz = (DESIGN FAR *)w->Data;
    TABLE FAR *t = &Db->T[dz->Table];
    switch (Id) {
    case TD_ADD:
        if (t->NF >= MAXF) { MessageBox(w, "Apex Base", "A table can have 12 fields.", ICO_WARN, MB_OK); break; }
        FName[0] = FDesc[0] = 0; FType = FT_TEXT;
        if (FieldDialog(w, "Add Field")) {
            FIELD FAR *f = &t->F[t->NF];
            int r;
            _fstrcpy(f->Name, FName); f->Type = (BYTE)FType; _fstrcpy(f->Desc, FDesc); f->Width = FType == FT_YESNO ? 60 : FType == FT_TEXT ? 120 : 90;
            for (r = 0; r < t->NR; r++) { CELL(t, r, t->NF) = NULL; if (FType == FT_AUTO) { char n[12]; sprintf(n, "%ld", ++t->NextId); SetVal(t, r, t->NF, n); } }
            t->NF++;
            dz->Sel = t->NF - 1;
            DbSave(); BsRefresh(); Invalidate(w->Client);
        }
        break;
    case TD_EDIT:
        if (dz->Sel < 0 || dz->Sel >= t->NF) break;
        _fstrcpy(FName, t->F[dz->Sel].Name); _fstrcpy(FDesc, t->F[dz->Sel].Desc); FType = t->F[dz->Sel].Type;
        if (FieldDialog(w, "Change Field")) {
            _fstrcpy(t->F[dz->Sel].Name, FName); _fstrcpy(t->F[dz->Sel].Desc, FDesc); t->F[dz->Sel].Type = (BYTE)FType;
            DbSave(); BsRefresh(); Invalidate(w->Client);
        }
        break;
    case TD_DEL:
        if (dz->Sel < 0 || dz->Sel >= t->NF) break;
        if (MessageBox(w, "Apex Base", "Delete this field, and everything in it?", ICO_WARN, MB_YESNO) != ID_YES) break;
        {
            int r, f = dz->Sel;
            for (r = 0; r < t->NR; r++) { if (CELL(t, r, f)) _ffree(CELL(t, r, f)); _fmemmove(&CELL(t, r, f), &CELL(t, r, f + 1), (MAXF - f - 1) * sizeof(char FAR *)); CELL(t, r, MAXF - 1) = NULL; }
            _fmemmove(&t->F[f], &t->F[f + 1], (t->NF - f - 1) * sizeof(FIELD));
            t->NF--;
            for (r = 0; r < Db->NQ; r++) if (Db->Q[r].Table == dz->Table) { WORD m = Db->Q[r].Fields; Db->Q[r].Fields = (WORD)((m & ((1 << f) - 1)) | ((m >> 1) & ~((1 << f) - 1))); }
            DbSave(); BsRefresh(); Invalidate(w->Client);
        }
        break;
    case TD_CLOSE: WinClose(w); break;
    }
}
void DesignMouse(WIN *w, int Ev, int x, int y)
{
    DESIGN FAR *dz = (DESIGN FAR *)w->Data;
    int i = (y - 22) / 18;
    if (Ev != M_DOWN && Ev != M_DBL) return;
    if (y < 22 || i >= MAXF) return;
    dz->Sel = i;
    Invalidate(w->Client);
    if (Ev == M_DBL) DesignCmd(w, i < Db->T[dz->Table].NF ? TD_EDIT : TD_ADD);
    (void)x;
}
BOOL DesignKey(WIN *w, int k)
{
    DESIGN FAR *dz = (DESIGN FAR *)w->Data;
    if (k == K_UP && dz->Sel > 0) dz->Sel--;
    else if (k == K_DOWN && dz->Sel < MAXF - 1) dz->Sel++;
    else if (k == K_ENTER) { DesignCmd(w, dz->Sel < Db->T[dz->Table].NF ? TD_EDIT : TD_ADD); return TRUE; }
    else if (k == K_DEL) { DesignCmd(w, TD_DEL); return TRUE; }
    else return FALSE;
    Invalidate(w->Client);
    return TRUE;
}
void DesignDestroy(WIN *w) { _ffree(w->Data); w->Data = NULL; }
void OpenDesign(int Table)
{
    DESIGN FAR *dz = (DESIGN FAR *)OAlloc(sizeof(DESIGN));
    WIN *w;
    char t[48], nm[24];
    if (!dz) return;
    dz->Table = Table; dz->Sel = 0;
    _fstrcpy(nm, Db->T[Table].Name);
    sprintf(t, "%s : Table", nm);
    w = WinCreate(t, ICO_TABLE, 90, 60, 2 * FRAME + 470, 2 * FRAME + CAPTION + MENUH + 22 + MAXF * 18 + 74, WS_CAPTION | WS_CLOSEBOX | WS_MINBOX);
    if (!w) { _ffree(dz); return; }
    w->Data = dz; w->Menu = TdMenu; WinLayout(w);
    w->Paint = BsDesignPaint; w->Command = DesignCmd; w->Mouse = DesignMouse; w->Key = DesignKey; w->Destroy = DesignDestroy;
    AddCtrl(w, CT_BUTTON, TD_ADD, 8, w->Client.h - 34, 96, 25, "&Add Field...");
    AddCtrl(w, CT_BUTTON, TD_EDIT, 110, w->Client.h - 34, 96, 25, "&Change...");
    AddCtrl(w, CT_BUTTON, TD_DEL, 212, w->Client.h - 34, 96, 25, "&Delete");
    w->Focus = -1;
    WinShow(w);
}

/* ------------------------------------------------------------------ queries */
static QUERY QEdit;
void QueryCmd(WIN *w, int Id)
{
    CTRL *c;
    int i;
    TABLE FAR *t;
    if ((c = FindCtrl(w, 10))) _fstrncpy(QEdit.Name, c->Buf, 23);
    if ((c = FindCtrl(w, 11)) && c->Value >= 0 && c->Value != QEdit.Table) { QEdit.Table = c->Value; QEdit.Fields = 0xFFFF; w->Result = 50; WinDestroy(w); return; }
    if (!Db) goto rest;
    t = &Db->T[QEdit.Table];
    for (i = 0; i < t->NF; i++) if ((c = FindCtrl(w, 20 + i))) { if (c->Value) QEdit.Fields |= 1 << i; else QEdit.Fields &= ~(1 << i); }
rest:
    if ((c = FindCtrl(w, 12)) && c->Value >= 0) QEdit.CritField = c->Value - 1;
    if ((c = FindCtrl(w, 13)) && c->Value >= 0) QEdit.Op = c->Value;
    if ((c = FindCtrl(w, 14))) strncpy(QEdit.Value, c->Buf, 31);
    if ((c = FindCtrl(w, 15)) && c->Value >= 0) QEdit.SortField = c->Value - 1;
    if ((c = FindCtrl(w, 16)) && c->Value >= 0) QEdit.Desc = c->Value;
    if (Id == 13 + 10000) Id = ID_OK;           /* (Enter or a double-click in the list) */
    if (Id == ID_OK || Id == ID_CANCEL) { w->Result = Id; WinDestroy(w); }
}
BOOL QueryDialog(WIN *Owner)
{
    static const char *tables[MAXT], *fields[MAXF + 1];
    static char tn[MAXT][24], fn[MAXF + 1][20];
    static const char *orders[] = { "Ascending", "Descending" };
    for (;;) {
        WIN *w = WinCreate("Query Design", -1, 0, 0, 2 * FRAME + 470, 2 * FRAME + CAPTION + 300, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
        TABLE FAR *t;
        CTRL *c;
        int i, r;
        if (!w) return FALSE;
        WinCenter(w);
        w->Owner = Owner; w->Command = QueryCmd;
        for (i = 0; i < Db->NT; i++) { _fstrcpy(tn[i], Db->T[i].Name); tables[i] = tn[i]; }
        t = &Db->T[QEdit.Table];
        strcpy(fn[0], "(none)"); fields[0] = fn[0];
        for (i = 0; i < t->NF; i++) { _fstrcpy(fn[i + 1], t->F[i].Name); fields[i + 1] = fn[i + 1]; }
        AddCtrl(w, CT_LABEL, 0, 12, 14, 90, 16, "Query &name:");
        { char q[24]; _fstrcpy(q, QEdit.Name); AddCtrl(w, CT_EDIT, 10, 110, 10, 180, 22, q); }
        AddCtrl(w, CT_LABEL, 0, 12, 44, 90, 16, "From &table:");
        c = AddCtrl(w, CT_COMBO, 11, 110, 40, 180, 22, ""); c->Items = tables; c->Count = Db->NT; c->Value = QEdit.Table;
        AddCtrl(w, CT_GROUP, 0, 12, 72, 210, 210, "Show these fields");
        for (i = 0; i < t->NF; i++) { c = AddCtrl(w, CT_CHECK, 20 + i, 22, 90 + i * 15, 190, 15, fn[i + 1]); c->Value = (QEdit.Fields >> i) & 1; }
        AddCtrl(w, CT_GROUP, 0, 232, 72, 226, 110, "Only records where");
        c = AddCtrl(w, CT_COMBO, 12, 242, 92, 206, 22, ""); c->Items = fields; c->Count = t->NF + 1; c->Value = QEdit.CritField + 1;
        c = AddCtrl(w, CT_COMBO, 13, 242, 120, 100, 22, ""); c->Items = OpNames; c->Count = NOPS; c->Value = QEdit.Op;
        { char q[32]; _fstrcpy(q, QEdit.Value); AddCtrl(w, CT_EDIT, 14, 242, 148, 206, 22, q); }
        AddCtrl(w, CT_GROUP, 0, 232, 188, 226, 64, "Sort by");
        c = AddCtrl(w, CT_COMBO, 15, 242, 206, 120, 22, ""); c->Items = fields; c->Count = t->NF + 1; c->Value = QEdit.SortField + 1;
        c = AddCtrl(w, CT_COMBO, 16, 366, 206, 82, 22, ""); c->Items = orders; c->Count = 2; c->Value = QEdit.Desc;
        AddCtrl(w, CT_BUTTON, ID_OK, 300, 10, 76, 23, "OK")->Flags |= CF_DEFAULT;
        AddCtrl(w, CT_BUTTON, ID_CANCEL, 382, 10, 76, 23, "Cancel");
        WinShow(w);
        r = RunModal(w);
        if (r == 50) continue;      /* another table: the dialog again, with its fields */
        return r == ID_OK && QEdit.Name[0];
    }
}

/* ------------------------------------------------------------------ the Database window */
enum { DB_NEW = 500, DB_OPENDB, DB_CLOSE, DB_EXIT, DB_OPENOBJ, DB_DESIGN, DB_NEWOBJ, DB_DELOBJ, DB_RENAME, DB_HELP, DB_ABOUT, DB_TAB = 520 };
static MENUITEM DbFile[] = { { "&New Database...\tCtrl+N", DB_NEW, -1 }, { "&Open Database...\tCtrl+O", DB_OPENDB, -1 }, { "&Close", DB_CLOSE, -1 }, { "-" },
    { "E&xit", DB_EXIT, -1 }, { NULL } };
static MENUITEM DbEdit[] = { { "&Delete\tDel", DB_DELOBJ, -1 }, { "Rena&me...", DB_RENAME, -1 }, { NULL } };
static MENUITEM DbInsert[] = { { "&Table", DB_TAB + 0, -1 }, { "&Query", DB_TAB + 1, -1 }, { "&Form", DB_TAB + 2, -1 }, { "&Report", DB_TAB + 3, -1 }, { NULL } };
static MENUITEM DbHelp[] = { { "Apex Base &Help", DB_HELP, -1 }, { "-" }, { "&About Apex Base", DB_ABOUT, -1 }, { NULL } };
static MENU DbMenu[] = { { "&File", DbFile }, { "&Edit", DbEdit }, { "&Insert", DbInsert }, { "&Help", DbHelp }, { NULL } };
static const TBITEM DbBar[] = { { TB_NEW, DB_NEW }, { TB_OPEN, DB_OPENDB }, { TBSEP }, { TB_PRINT, 0 }, { TBSEP }, { TB_TABLE, DB_TAB + 0 },
    { TB_DESIGN, DB_DESIGN }, { TB_DATASHEET, DB_OPENOBJ }, { TB_DELETE, DB_DELOBJ }, { TBSEP }, { TB_HELP, DB_HELP }, { TBEND } };

static OFRAME DbFrame;
int ObjCount(void) { return DbTab == TAB_TABLES ? Db->NT : DbTab == TAB_QUERIES ? Db->NQ : DbTab == TAB_FORMS ? Db->NFm : Db->NRp; }
void ObjName(int k, char *Out)
{
    if (DbTab == TAB_TABLES) _fstrcpy(Out, Db->T[k].Name);
    else if (DbTab == TAB_QUERIES) _fstrcpy(Out, Db->Q[k].Name);
    else if (DbTab == TAB_FORMS) _fstrcpy(Out, Db->Form[k].Name);
    else _fstrcpy(Out, Db->Rep[k].Name);
}

void DbPaint(WIN *w, RECT d)
{
    int i, x = d.x + 8, n;
    (void)w;
    FillRect(d.x, d.y, d.w, d.h, Sc.Face);
    if (!Db) return;
    /* the tabs */
    for (i = 0; i < 4; i++) {
        int tw = TextWidth(&FontUi, TabNames[i]) + 32;
        BOOL on = i == DbTab;
        RECT t = MkRect(x, d.y + 8 - on * 2, tw, 22 + on * 2);
        FillRect(t.x, t.y, t.w, t.h, Sc.Face);
        HLine(t.x + 2, t.y, t.w - 4, Sc.Light); VLine(t.x, t.y + 2, t.h - 2, Sc.Light); VLine(t.x + t.w - 1, t.y + 2, t.h - 2, Sc.Dark);
        PutPixel(t.x + 1, t.y + 1, Sc.Light); PutPixel(t.x + t.w - 2, t.y + 1, Sc.Dark);
        DrawPic(&Icon16[TabIcons[i]], t.x + 6, t.y + 3);
        DrawText(&FontUi, t.x + 26, t.y + 4, TabNames[i], Sc.Text);
        x += tw;
    }
    {
        RECT p = MkRect(d.x + 8, d.y + 30, d.w - 16, d.h - 38), l = MkRect(p.x + 10, p.y + 10, p.w - 120, p.h - 20);
        HLine(p.x, p.y, p.w, Sc.Light); VLine(p.x, p.y, p.h, Sc.Light); HLine(p.x, p.y + p.h - 1, p.w, Sc.Dark); VLine(p.x + p.w - 1, p.y, p.h, Sc.Dark);
        {   /* (the tab joins the page) */
            int tx = d.x + 8, k;
            for (k = 0; k < DbTab; k++) tx += TextWidth(&FontUi, TabNames[k]) + 32;
            HLine(tx + 1, p.y, TextWidth(&FontUi, TabNames[DbTab]) + 30, Sc.Face);
        }
        FillRect(l.x, l.y, l.w, l.h, C_WHITE);
        Bevel(l.x - 2, l.y - 2, l.w + 4, l.h + 4, TRUE);
        n = ObjCount();
        for (i = 0; i < n; i++) {
            char nm[24];
            int ix = l.x + 6 + (i % MAX(1, l.w / 160)) * 160, iy = l.y + 6 + (i / MAX(1, l.w / 160)) * 22;
            ObjName(i, nm);
            DrawPic(&Icon16[TabIcons[DbTab]], ix, iy);
            if (i == DbSel) FillRect(ix + 20, iy, TextWidth(&FontUi, nm) + 6, 17, Sc.Highlight);
            DrawText(&FontUi, ix + 23, iy + 2, nm, i == DbSel ? Sc.HighlightText : C_BLACK);
        }
    }
}

void NewObject(WIN *w)
{
    char nm[24];
    switch (DbTab) {
    case TAB_TABLES: {
        TABLE FAR *t;
        if (Db->NT >= MAXT) { MessageBox(w, "Apex Base", "A database can have 8 tables.", ICO_WARN, MB_OK); return; }
        sprintf(nm, "Table%d", Db->NT + 1);
        if (!InputBox(w, "New Table", "Table name:", nm, sizeof(nm)) || !nm[0]) return;
        t = &Db->T[Db->NT];
        _fmemset(t, 0, sizeof(TABLE));
        if (!TableInit(t)) return;
        _fstrcpy(t->Name, nm);
        /* Access's suggestion: an ID to tell the records apart */
        _fstrcpy(t->F[0].Name, "ID"); t->F[0].Type = FT_AUTO; t->F[0].Width = 50; _fstrcpy(t->F[0].Desc, "Numbered by Apex Base");
        t->NF = 1;
        Db->NT++;
        DbSave();
        DbSel = Db->NT - 1;
        Invalidate(w->Client);
        OpenDesign(Db->NT - 1);
        break; }
    case TAB_QUERIES:
        if (!Db->NT) { MessageBox(w, "Apex Base", "Make a table first: a query picks records from one.", ICO_INFO, MB_OK); return; }
        if (Db->NQ >= MAXQ) { MessageBox(w, "Apex Base", "A database can have 8 queries.", ICO_WARN, MB_OK); return; }
        _fmemset(&QEdit, 0, sizeof(QEdit));
        sprintf(QEdit.Name, "Query%d", Db->NQ + 1);
        QEdit.Fields = 0xFFFF; QEdit.CritField = -1; QEdit.SortField = -1; QEdit.Table = MAX(0, DbSel < Db->NT ? 0 : 0);
        if (!QueryDialog(w)) return;
        _fmemcpy(&Db->Q[Db->NQ++], &QEdit, sizeof(QUERY));
        DbSave();
        DbSel = Db->NQ - 1;
        Invalidate(w->Client);
        OpenSheet(100 + Db->NQ - 1, FALSE);
        break;
    case TAB_FORMS: case TAB_REPORTS: {
        /* AutoForm / AutoReport: of a table or query, picked from a list */
        static const char *items[MAXT + MAXQ];
        static char names[MAXT + MAXQ][32];
        static int src[MAXT + MAXQ];
        int n = 0, i, k;
        OBJ FAR *o;
        if (!Db->NT) { MessageBox(w, "Apex Base", "Make a table first.", ICO_INFO, MB_OK); return; }
        if ((DbTab == TAB_FORMS ? Db->NFm : Db->NRp) >= MAXO) { MessageBox(w, "Apex Base", "There can be 8 of each.", ICO_WARN, MB_OK); return; }
        for (i = 0; i < Db->NT; i++) { char t[24]; _fstrcpy(t, Db->T[i].Name); sprintf(names[n], "Table: %s", t); items[n] = names[n]; src[n++] = i; }
        for (i = 0; i < Db->NQ; i++) { char t[24]; _fstrcpy(t, Db->Q[i].Name); sprintf(names[n], "Query: %s", t); items[n] = names[n]; src[n++] = 100 + i; }
        {
            WIN *d = WinCreate(DbTab == TAB_FORMS ? "New Form (AutoForm)" : "New Report (AutoReport)", -1, 0, 0, 2 * FRAME + 320, 2 * FRAME + CAPTION + 210, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
            CTRL *c;
            if (!d) return;
            WinCenter(d);
            d->Owner = w; d->Command = QueryCmd;
            AddCtrl(d, CT_LABEL, 0, 12, 10, 290, 16, "Choose the table or query its records come from:");
            c = AddCtrl(d, CT_LIST, 13, 12, 30, 200, 160, ""); c->Items = items; c->Count = n; c->Value = 0;
            AddCtrl(d, CT_BUTTON, ID_OK, 228, 30, 76, 23, "OK")->Flags |= CF_DEFAULT;
            AddCtrl(d, CT_BUTTON, ID_CANCEL, 228, 58, 76, 23, "Cancel");
            QEdit.Op = 0;
            WinShow(d);
            if (RunModal(d) != ID_OK) return;
            k = QEdit.Op;       /* (QueryCmd keeps the list's choice there) */
        }
        if (k < 0 || k >= n) return;
        SrcName(src[k], nm);
        o = DbTab == TAB_FORMS ? &Db->Form[Db->NFm++] : &Db->Rep[Db->NRp++];
        _fstrcpy(o->Name, nm); o->Source = src[k];
        DbSave();
        Invalidate(w->Client);
        if (DbTab == TAB_FORMS) OpenSheet(o->Source, TRUE); else OpenReport(o->Source);
        break; }
    }
}

void OpenObject(WIN *w, BOOL Design)
{
    if (DbSel < 0 || DbSel >= ObjCount()) { if (!ObjCount()) NewObject(w); return; }
    switch (DbTab) {
    case TAB_TABLES: if (Design) OpenDesign(DbSel); else OpenSheet(DbSel, FALSE); break;
    case TAB_QUERIES:
        if (Design) { _fmemcpy(&QEdit, &Db->Q[DbSel], sizeof(QEdit)); if (QueryDialog(w)) { _fmemcpy(&Db->Q[DbSel], &QEdit, sizeof(QEdit)); DbSave(); BsRefresh(); } }
        else OpenSheet(100 + DbSel, FALSE);
        break;
    case TAB_FORMS: OpenSheet(Db->Form[DbSel].Source, TRUE); break;
    case TAB_REPORTS: OpenReport(Db->Rep[DbSel].Source); break;
    }
}

BOOL CloseDbChildren(void)
{
    int i;
    for (i = NWins - 1; i >= 0; i--) {
        WIN *w = Wins[i];
        if (w->Command == SheetCommand || w->Command == DesignCmd || w->Command == ReportCmd) { WinClose(w); Flush(); }
    }
    return TRUE;
}

void DbTitle(WIN *w)
{
    char t[64], p[96];
    _fstrcpy(p, Db ? Db->Path : (char FAR *)"");
    if (p[0]) { char *dot; strcpy(t, BaseName(p)); if ((dot = strrchr(t, '.')) != NULL) *dot = 0; strcat(t, " : Database"); }
    else strcpy(t, "Apex Base");
    WinSetTitle(w, t);
}

BOOL StartNew(WIN *w, BOOL Wizard);
BOOL OpenDb(WIN *w, const char *Path)
{
    DB FAR *old = Db;
    Db = (DB FAR *)OAlloc(sizeof(DB));
    if (!Db) { Db = old; MessageBox(w, "Apex Base", "There isn't enough memory to open the database.", ICO_ERROR, MB_OK); return FALSE; }
    _fmemset(Db, 0, sizeof(DB));
    if (!DbLoad(Path)) {
        int i;
        for (i = 0; i < Db->NT; i++) TableFree(&Db->T[i]);
        _ffree(Db); Db = old;
        MessageBox(w, "Apex Base", "That isn't an Apex Base database.", ICO_ERROR, MB_OK);
        return FALSE;
    }
    if (old) {
        DB FAR *now = Db;
        Db = old;
        CloseDbChildren();
        DbFree();
        Db = now;
    }
    DbTab = TAB_TABLES; DbSel = 0;
    DbTitle(w);
    Invalidate(w->Client);
    return TRUE;
}

void DbCommand(WIN *w, int Id)
{
    switch (Id) {
    case DB_NEW: StartNew(w, FALSE); break;
    case DB_OPENDB: { static char p[96] = ""; if (!p[0]) sprintf(p, "%s\\*.ABS", MyDocs); if (FileDialog(w, FALSE, "Open", "*.ABS", p)) OpenDb(w, p); break; }
    case DB_CLOSE: case DB_EXIT: WinClose(w); break;
    case DB_OPENOBJ: if (Db) OpenObject(w, FALSE); break;
    case DB_DESIGN: if (Db) OpenObject(w, TRUE); break;
    case DB_NEWOBJ: if (Db) NewObject(w); break;
    case DB_DELOBJ:
        if (!Db || DbSel < 0 || DbSel >= ObjCount()) break;
        {
            char nm[24], m[80];
            ObjName(DbSel, nm);
            sprintf(m, "Do you want to delete the %s '%s'?", DbTab == TAB_TABLES ? "table" : DbTab == TAB_QUERIES ? "query" : DbTab == TAB_FORMS ? "form" : "report", nm);
            if (MessageBox(w, "Apex Base", m, ICO_WARN, MB_YESNO) != ID_YES) break;
            CloseDbChildren();
            if (DbTab == TAB_TABLES) {
                int i, k = DbSel;
                TableFree(&Db->T[k]);
                _fmemmove(&Db->T[k], &Db->T[k + 1], (Db->NT - k - 1) * sizeof(TABLE));
                Db->NT--;
                for (i = Db->NQ - 1; i >= 0; i--) { if (Db->Q[i].Table == k) { _fmemmove(&Db->Q[i], &Db->Q[i + 1], (Db->NQ - i - 1) * sizeof(QUERY)); Db->NQ--; } else if (Db->Q[i].Table > k) Db->Q[i].Table--; }
                for (i = Db->NFm - 1; i >= 0; i--) if (Db->Form[i].Source == k || Db->Form[i].Source >= 100) { _fmemmove(&Db->Form[i], &Db->Form[i + 1], (Db->NFm - i - 1) * sizeof(OBJ)); Db->NFm--; } else if (Db->Form[i].Source > k) Db->Form[i].Source--;
                for (i = Db->NRp - 1; i >= 0; i--) if (Db->Rep[i].Source == k || Db->Rep[i].Source >= 100) { _fmemmove(&Db->Rep[i], &Db->Rep[i + 1], (Db->NRp - i - 1) * sizeof(OBJ)); Db->NRp--; } else if (Db->Rep[i].Source > k) Db->Rep[i].Source--;
            } else if (DbTab == TAB_QUERIES) { _fmemmove(&Db->Q[DbSel], &Db->Q[DbSel + 1], (Db->NQ - DbSel - 1) * sizeof(QUERY)); Db->NQ--; }
            else if (DbTab == TAB_FORMS) { _fmemmove(&Db->Form[DbSel], &Db->Form[DbSel + 1], (Db->NFm - DbSel - 1) * sizeof(OBJ)); Db->NFm--; }
            else { _fmemmove(&Db->Rep[DbSel], &Db->Rep[DbSel + 1], (Db->NRp - DbSel - 1) * sizeof(OBJ)); Db->NRp--; }
            DbSel = 0;
            DbSave();
            Invalidate(w->Client);
        }
        break;
    case DB_RENAME:
        if (!Db || DbSel < 0 || DbSel >= ObjCount()) break;
        {
            char nm[24];
            ObjName(DbSel, nm);
            if (!InputBox(w, "Rename", "New name:", nm, sizeof(nm)) || !nm[0]) break;
            if (DbTab == TAB_TABLES) _fstrcpy(Db->T[DbSel].Name, nm); else if (DbTab == TAB_QUERIES) _fstrcpy(Db->Q[DbSel].Name, nm);
            else if (DbTab == TAB_FORMS) _fstrcpy(Db->Form[DbSel].Name, nm); else _fstrcpy(Db->Rep[DbSel].Name, nm);
            DbSave();
            Invalidate(w->Client);
        }
        break;
    case DB_HELP: OfficeHelp(w, "Apex Base"); break;
    case DB_ABOUT: OfficeAbout(w, "Apex Base", ICO_BASE); break;
    default:
        if (Id >= DB_TAB && Id < DB_TAB + 4 && Db) { DbTab = Id - DB_TAB; DbSel = 0; Invalidate(w->Client); NewObject(w); }
    }
}

void DbMouse(WIN *w, int Ev, int x, int y)
{
    RECT d = OfDoc(w);
    int i, tx = 8;
    if (!Db || (Ev != M_DOWN && Ev != M_DBL)) return;
    if (y >= 6 && y < 30) {
        for (i = 0; i < 4; i++) { int tw = TextWidth(&FontUi, TabNames[i]) + 32; if (x >= tx && x < tx + tw) { DbTab = i; DbSel = 0; Invalidate(w->Client); return; } tx += tw; }
        return;
    }
    {
        RECT l = MkRect(18, 40, d.w - 16 - 120, d.h - 58);
        int cols = MAX(1, l.w / 160);
        if (x >= l.x && x < l.x + l.w && y >= l.y && y < l.y + l.h) {
            int k = ((y - l.y - 6) / 22) * cols + (x - l.x - 6) / 160;
            DbSel = k < ObjCount() ? k : -1;
            Invalidate(w->Client);
            if (Ev == M_DBL && DbSel >= 0) OpenObject(w, FALSE);
        }
    }
}

BOOL DbKey(WIN *w, int k)
{
    BYTE ch = (BYTE)(k & 0xFF);
    if (ch == 14) { DbCommand(w, DB_NEW); return TRUE; }
    if (ch == 15) { DbCommand(w, DB_OPENDB); return TRUE; }
    if (!Db) return FALSE;
    if (k == K_DEL) { DbCommand(w, DB_DELOBJ); return TRUE; }
    if (k == K_ENTER) { OpenObject(w, FALSE); return TRUE; }
    if (k == K_DOWN || k == K_RIGHT) { if (DbSel < ObjCount() - 1) DbSel++; Invalidate(w->Client); return TRUE; }
    if (k == K_UP || k == K_LEFT) { if (DbSel > 0) DbSel--; Invalidate(w->Client); return TRUE; }
    if (k == 0x7600 || k == 0x8400) { DbTab = (DbTab + (k == 0x7600 ? 1 : 3)) % 4; DbSel = 0; Invalidate(w->Client); return TRUE; }
    return FALSE;
}

BOOL DbClose(WIN *w) { CloseDbChildren(); (void)w; return TRUE; }
void DbDestroy(WIN *w) { DbFree(); DbWin = NULL; (void)w; }

/* ------------------------------------------------------------------ starting: the opening dialog, the Database Wizard */
static int StartPick;
void BsStartCmd(WIN *w, int Id)
{
    int i;
    for (i = 0; i < 3; i++) { CTRL *c = FindCtrl(w, 20 + i); if (c && c->Value) StartPick = i; }
    if (Id == ID_OK || Id == ID_CANCEL) { w->Result = Id; WinDestroy(w); }
}
void BsStartPaint(WIN *w)
{
    RECT c = w->Client;
    FillRect(c.x, c.y, c.w, c.h, Sc.Face);
    Bevel1(c.x + 10, c.y + 24, 250, 150, TRUE);
    DrawText(&FontUi, c.x + 14, c.y + 8, "Create a New Database Using", Sc.Text);
    DrawPic(&Icon32[ICO_BASE], c.x + 20, c.y + 34);
    DrawPic(&Icon32[ICO_WIZARD], c.x + 20, c.y + 80);
    DrawPic(&Icon32[ICO_FOLDER], c.x + 20, c.y + 128);
}

/* the wizard's databases: tables with fields, and a few records to start with */
static const char *const Wizards[] = { "Address Book", "Book Collection", "Household Inventory" };
static const char *const WizTables[3] = {
    "Addresses|ID:5|First Name:0|Last Name:0|Address:0|City:0|Phone:0|Birthday:3|Christmas Card:4",
    "Books|ID:5|Title:0|Author:0|Published:1|Price:2|Read It:4",
    "Items|ID:5|Item:0|Room:0|Bought:3|Value:2|Insured:4" };
static const char *const WizRows[3][3] = {
    { "Ada|Hopper|12 Elm Street|Springfield|555-0142|3/14/1960|Yes", "Grace|Lovelace|8 Oak Avenue|Riverside|555-0199|12/9/1955|No", "Alan|Babbage|41 Pine Road|Lakeside|555-0123|6/23/1972|Yes" },
    { "The Long Road|M. Fisher|1994|12.95|Yes", "Paper Moons|J. Alder|1988|8.50|No", "A Field Guide to Clouds|R. Quill|1996|24.00|Yes" },
    { "Television|Living Room|11/26/1996|399.00|Yes", "Bicycle|Garage|5/2/1995|229.99|No", "Grandfather Clock|Hall|1/15/1990|1200.00|Yes" } };

BOOL Wizard(WIN *w, int Kind)
{
    TABLE FAR *t;
    char spec[200], *p, *part;
    int r;
    t = &Db->T[0];
    _fmemset(t, 0, sizeof(TABLE));
    if (!TableInit(t)) return FALSE;
    Db->NT = 1;
    strcpy(spec, WizTables[Kind]);
    p = spec;
    part = strtok(p, "|");
    _fstrcpy(t->Name, part);
    while ((part = strtok(NULL, "|")) != NULL && t->NF < MAXF) {
        char *colon = strchr(part, ':');
        FIELD FAR *f = &t->F[t->NF++];
        *colon = 0;
        _fstrcpy(f->Name, part); f->Type = (BYTE)atoi(colon + 1);
        f->Width = f->Type == FT_AUTO ? 40 : f->Type == FT_YESNO ? 90 : f->Type == FT_TEXT ? 110 : 80;
    }
    for (r = 0; r < 3; r++) {
        int k = AddRecord(t), f = 1;
        strcpy(spec, WizRows[Kind][r]);
        for (part = strtok(spec, "|"); part && f < t->NF; part = strtok(NULL, "|"), f++) SetVal(t, k, f, part);
    }
    /* a form and a report to go with it */
    _fstrcpy(Db->Form[0].Name, Db->T[0].Name); Db->Form[0].Source = 0; Db->NFm = 1;
    _fstrcpy(Db->Rep[0].Name, Db->T[0].Name); Db->Rep[0].Source = 0; Db->NRp = 1;
    (void)w;
    return TRUE;
}

BOOL StartNew(WIN *w, BOOL WizardToo)
{
    static char p[96];
    int kind = -1;
    if (WizardToo) {
        static int pick;
        WIN *d = WinCreate("Database Wizard", -1, 0, 0, 2 * FRAME + 340, 2 * FRAME + CAPTION + 150, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
        CTRL *c;
        if (!d) return FALSE;
        WinCenter(d);
        d->Owner = w; d->Command = QueryCmd;
        AddCtrl(d, CT_LABEL, 0, 12, 10, 300, 16, "What kind of database do you want?");
        c = AddCtrl(d, CT_LIST, 13, 12, 30, 220, 100, ""); c->Items = (const char **)Wizards; c->Count = 3; c->Value = 0;
        AddCtrl(d, CT_BUTTON, ID_OK, 248, 30, 76, 23, "Next >")->Flags |= CF_DEFAULT;
        AddCtrl(d, CT_BUTTON, ID_CANCEL, 248, 58, 76, 23, "Cancel");
        QEdit.Op = 0;
        WinShow(d);
        if (RunModal(d) != ID_OK) return FALSE;
        kind = QEdit.Op; (void)pick;
    }
    sprintf(p, "%s\\%s.ABS", MyDocs, kind >= 0 ? (kind == 0 ? "ADDRESS" : kind == 1 ? "BOOKS" : "HOUSE") : "DB1");
    if (!FileDialog(w, TRUE, "File New Database", "*.ABS", p)) return FALSE;
    if (!strchr(BaseName(p), '.')) strcat(p, ".ABS");
    if (Db) { CloseDbChildren(); DbFree(); }
    Db = (DB FAR *)OAlloc(sizeof(DB));
    if (!Db) { MessageBox(w, "Apex Base", "There isn't enough memory for a new database.", ICO_ERROR, MB_OK); return FALSE; }
    _fmemset(Db, 0, sizeof(DB));
    _fstrcpy(Db->Path, p);
    if (kind >= 0) Wizard(w, kind);
    if (!DbSave()) { MessageBox(w, "Apex Base", "Apex Base can't make the database there.", ICO_ERROR, MB_OK); DbFree(); return FALSE; }
    DbTab = TAB_TABLES; DbSel = 0;
    DbTitle(w);
    Invalidate(w->Client);
    if (kind >= 0) OpenSheet(100 - 100 + 0, TRUE);
    return TRUE;
}

void OpenBase(const char *Path)
{
    WIN *w;
    if (DbWin) { WinActivate(DbWin); if (Path) OpenDb(DbWin, Path); return; }
    w = WinCreate("Apex Base", ICO_BASE, 40, 30, 2 * FRAME + 470, 2 * FRAME + CAPTION + MENUH + TBH + 1 + 260, WS_NORMAL);
    if (!w) return;
    DbWin = w;
    w->Menu = DbMenu;
    WinLayout(w);
    _fmemset(&DbFrame, 0, sizeof(DbFrame));
    DbFrame.Bar[0] = DbBar; DbFrame.NBars = 1;
    DbFrame.DocPaint = DbPaint; DbFrame.DocMouse = DbMouse;
    OfInit(w, (OFRAME FAR *)&DbFrame);
    w->Command = DbCommand; w->Key = DbKey; w->Close = DbClose; w->Destroy = DbDestroy; w->Resized = InvalidateWin;
    w->MinW = 380; w->MinH = 260;
    {
        int bx = w->Client.w - 100, by = OfTop(w) + 40;
        AddCtrl(w, CT_BUTTON, DB_OPENOBJ, bx, by, 84, 24, "&Open");
        AddCtrl(w, CT_BUTTON, DB_DESIGN, bx, by + 30, 84, 24, "&Design");
        AddCtrl(w, CT_BUTTON, DB_NEWOBJ, bx, by + 60, 84, 24, "&New");
    }
    w->Focus = -1;
    WinShow(w);
    if (Path) { if (!OpenDb(w, Path)) WinClose(w); return; }
    Flush();
    {
        static const char *items[] = { "&Blank Database", "Database &Wizard", "&Open an Existing Database" };
        WIN *d = WinCreate("Apex Base", -1, 0, 0, 2 * FRAME + 360, 2 * FRAME + CAPTION + 184, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
        int i;
        if (!d) return;
        WinCenter(d);
        d->Owner = w; d->Paint = BsStartPaint; d->Command = BsStartCmd;
        for (i = 0; i < 3; i++) AddCtrl(d, CT_RADIO, 20 + i, 62, 40 + i * 47, 190, 20, items[i])->Value = i == 0;
        AddCtrl(d, CT_BUTTON, ID_OK, 272, 24, 76, 23, "OK")->Flags |= CF_DEFAULT;
        AddCtrl(d, CT_BUTTON, ID_CANCEL, 272, 52, 76, 23, "Cancel");
        StartPick = 0;
        WinShow(d);
        if (RunModal(d) != ID_OK) return;
        if (StartPick == 2) DbCommand(w, DB_OPENDB); else StartNew(w, StartPick == 1);
    }
}

/* a database's tables and their records (Office Manager's preview), a line each */
BOOL BasePeek(const char *Path, char *Out, int Max)
{
    FILE *f = fopen(Path, "r");
    static char line[400];
    char tname[24] = "";
    int rows = 0, fields = 0, n = 0;
    if (!f) return FALSE;
    Out[0] = 0;
    if (!fgets(line, sizeof(line), f) || strncmp(line, "ABS1", 4)) { fclose(f); return FALSE; }
    for (;;) {
        BOOL more = fgets(line, sizeof(line), f) != NULL;
        if (!more || !strncmp(line, "TABLE\t", 6)) {
            if (tname[0] && n + 60 < Max) n += sprintf(Out + n, "Table %s: %d field%s, %d record%s\n", tname, fields, fields == 1 ? "" : "s", rows, rows == 1 ? "" : "s");
            if (!more) break;
            sscanf(line + 6, "%23[^\t\n]", tname); rows = fields = 0;
        } else if (!strncmp(line, "FIELD\t", 6)) fields++;
        else if (!strncmp(line, "ROW", 3)) rows++;
        else if (!strncmp(line, "QUERY\t", 6) && n + 40 < Max) { char q[24] = ""; sscanf(line + 6, "%23[^\t\n]", q); n += sprintf(Out + n, "Query %s\n", q); }
    }
    fclose(f);
    return TRUE;
}
