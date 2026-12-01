/*
 * encyc.c - Apex Encyclopedia: articles on science, nature, the human body, space, history, places,
 * the arts and how things work, with pictures, read in reader.c's window - and a front page (a fact a
 * day, the subjects), a timeline of history to step through, and Brain Teaser, a quiz on what's in it.
 * Every article and picture was made for Apex Encyclopedia.
 */
#include "progs/xapp.h"
#include "progs/refview.h"
#include "progs/reader.h"
#include <dos.h>

enum { EN_TIMELINE = RD_OWN, EN_QUIZ };
static int Fact = -1, Feature = -1;
static RECT SubjR[REF_GROUPS], FeatR, FactR;
static int NSubj, SubjG[REF_GROUPS];

static int Special(const char *Name)
{
    int g, i;
    for (g = 0; g < Db.NGroups; g++) if (!stricmp(Db.Groups[g], Name)) break;
    if (g >= Db.NGroups) return -1;
    for (i = 0; i < Db.N; i++) if (Db.E[i].Group == g) return i;
    return -1;
}

/* ------------------------------------------------------------------ the front page */
static void Home(RECT r)
{
    static const BYTE cols[] = { CUBE(0, 2, 5), CUBE(1, 4, 1), CUBE(5, 1, 1), CUBE(1, 1, 3), CUBE(4, 2, 0), CUBE(0, 3, 3), CUBE(3, 0, 3), CUBE(4, 4, 0), CUBE(2, 2, 2) };
    int g, x, y, n = 0, i;
    char t[48];
    FillRect(r.x, r.y, r.w, r.h, C_WHITE);
    FillRect(r.x, r.y, r.w, 54, CUBE(0, 1, 3));
    DrawText(FontBig.Bits ? &FontBig : &FontBold, r.x + 16, r.y + 8, "Apex Encyclopedia", C_WHITE);
    DrawText(&FontUi, r.x + 18, r.y + 34, "Look it up, read around it, learn something new.", CUBE(4, 4, 5));
    DrawPic(&Icon32[ICO_ENCYC], r.x + r.w - 48, r.y + 11);
    /* the subjects */
    y = r.y + 66;
    DrawText(&FontBold, r.x + 16, y, "Subjects", CUBE(0, 1, 3));
    y += 20; x = r.x + 16;
    NSubj = 0;
    for (g = 0; g < Db.NGroups; g++) {
        int c = 0, tw;
        if (Db.Groups[g][0] == '~') continue;
        for (i = 0; i < Db.N; i++) c += Db.E[i].Group == g;
        sprintf(t, "%s (%d)", Db.Groups[g], c);
        tw = MAX(130, TextWidth(&FontBold, t) + 20);
        if (x + tw > r.x + r.w - 10) { x = r.x + 16; y += 32; }
        FillRect(x, y, tw, 26, cols[n % 9]); Bevel1(x, y, tw, 26, FALSE);
        DrawText(&FontBold, x + 10, y + 6, t, C_WHITE);
        SubjR[NSubj] = MkRect(x - r.x, y - r.y, tw, 26); SubjG[NSubj++] = g;
        x += tw + 8; n++;
    }
    y += 44;
    /* a fact, and an article to read */
    if (Fact < 0) {
        int k = 0, tries = 0;
        int fg = -1;
        for (g = 0; g < Db.NGroups; g++) if (!stricmp(Db.Groups[g], "~Facts")) fg = g;
        do { k = Rand(Db.N); } while (fg >= 0 && Db.E[k].Group != fg && ++tries < 400);
        Fact = fg >= 0 && Db.E[k].Group == fg ? k : -1;
        tries = 0;
        do { Feature = Rand(Db.N); } while ((Db.Groups[Db.E[Feature].Group][0] == '~' || !Db.E[Feature].Pic[0]) && ++tries < 400);
    }
    if (Fact >= 0) {
        char FAR *ft = RefText(&Db, Fact);
        char buf[400];
        RECT fr;
        FillRect(r.x + 16, y, r.w - 32, 2, CUBE(4, 4, 5));
        y += 10;
        DrawText(&FontBold, r.x + 16, y, "Did you know?", CUBE(4, 1, 0));
        y += 20;
        if (ft) {
            int k = 0;
            while (ft[k] == '\n') k++;
            _fstrncpy(buf, ft + k, 399); buf[399] = 0;
            fr = MkRect(r.x + 16, y, r.w - 32, 200);
            y += DrawTextWrap(&FontUi, fr, buf, C_BLACK, TRUE) + 12;
            _ffree(ft);
        }
        FactR = MkRect(0, 0, 0, 0);
    }
    if (Feature >= 0) {
        char ft[40];
        _fstrcpy(ft, Db.E[Feature].Title);
        DrawText(&FontBold, r.x + 16, y, "Read about:", CUBE(0, 1, 3));
        DrawText(&FontBold, r.x + 110, y, ft, C_BLUE);
        HLine(r.x + 110, y + FontBold.Height, TextWidth(&FontBold, ft), C_BLUE);
        FeatR = MkRect(110, y - r.y, TextWidth(&FontBold, ft), FontBold.Height + 2);
        y += 28;
    }
    DrawText(&FontUi, r.x + 16, MAX(y, r.y + r.h - 40), "Type in Find on the left, or pick a subject; Timeline and Brain Teaser are at the top.", C_GREY);
}
static void HomeClick(int x, int y)
{
    int i;
    for (i = 0; i < NSubj; i++) if (RectHit(&SubjR[i], x, y)) {
        CTRL *c = FindCtrl(RdWin, 13);
        if (c) { c->Value = SubjG[i] + 1; RdWin->Command(RdWin, 13); CtrlInvalidate(RdWin, c); }
        return;
    }
    if (Feature >= 0 && RectHit(&FeatR, x, y)) RdGo(Feature, TRUE);
}

/* ------------------------------------------------------------------ the timeline */
typedef struct { int Year; char Text[72]; char Art[32]; } TEVENT;
static TEVENT FAR *Ev;
static int NEv, TlTop;
static WIN *TlWin;
static void TlLoad(void)
{
    int i = Special("~Timeline");
    char FAR *t;
    char line[160];
    int k = 0, n;
    if (Ev || i < 0 || (t = RefText(&Db, i)) == NULL) return;
    if ((Ev = (TEVENT FAR *)_fmalloc(sizeof(TEVENT) * 200)) == NULL) { _ffree(t); return; }
    NEv = 0;
    while (t[k] && NEv < 200) {
        char *a, *b;
        n = 0;
        while (t[k] && t[k] != '\n' && n < 159) line[n++] = t[k++];
        line[n] = 0;
        if (t[k] == '\n') k++;
        a = strchr(line, '|'); if (!a) continue;
        *a++ = 0; b = strchr(a, '|'); if (b) *b++ = 0;
        Ev[NEv].Year = atoi(line);
        _fstrncpy(Ev[NEv].Text, a, 71); Ev[NEv].Text[71] = 0;
        if (b) { _fstrncpy(Ev[NEv].Art, b, 31); Ev[NEv].Art[31] = 0; } else Ev[NEv].Art[0] = 0;
        NEv++;
    }
    _ffree(t);
}
#define TLROW 22
static int TlRows(WIN *w) { return (w->Client.h - 50) / TLROW; }
void TlPaint(WIN *w)
{
    RECT c = w->Client;
    int i, y = c.y + 40, n = TlRows(w);
    FillRect(c.x, c.y, c.w, c.h, C_WHITE);
    FillRect(c.x, c.y, c.w, 32, CUBE(1, 0, 2));
    DrawText(&FontBold, c.x + 12, c.y + 8, "Timeline of history - click an event to read about it", C_WHITE);
    VLine(c.x + 92, c.y + 34, c.h - 34, CUBE(3, 3, 4));
    for (i = TlTop; i < NEv && i < TlTop + n; i++, y += TLROW) {
        char yr[16], tx[72];
        int yv = Ev[i].Year;
        if (yv < 0) sprintf(yr, "%d BC", -yv); else sprintf(yr, "%d", yv);
        DrawText(&FontBold, c.x + 84 - TextWidth(&FontBold, yr), y, yr, CUBE(3, 0, 0));
        Ellipse(c.x + 88, y + 4, 9, 9, Ev[i].Art[0] ? CUBE(0, 2, 5) : C_GREY, TRUE);
        _fstrcpy(tx, Ev[i].Text);
        DrawTextFit(&FontUi, c.x + 104, y, tx, Ev[i].Art[0] ? C_BLUE : C_BLACK, c.w - 130);
    }
    DrawScrollbar(MkRect(c.x + c.w - 18, c.y + 34, 16, c.h - 36), TRUE, TlTop, NEv, n);
}
void TlMouse(WIN *w, int Ev_, int x, int y)
{
    RECT sb = MkRect(w->Client.w - 18, 34, 16, w->Client.h - 36);
    int n = TlRows(w);
    if (Ev_ != M_DOWN && Ev_ != M_DBL) return;
    if (RectHit(&sb, x, y)) {
        int h = ScrollbarHit(MkRect(sb.x + w->Client.x, sb.y + w->Client.y, sb.w, sb.h), TRUE, x + w->Client.x, y + w->Client.y, TlTop, NEv, n);
        if (h == -1) TlTop--; else if (h == 1) TlTop++; else if (h == -2) TlTop -= n; else if (h == 2) TlTop += n; else if (h == 3) TlTop = (int)((long)(y - sb.y) * NEv / MAX(1, sb.h));
    } else if (y >= 40) {
        int i = TlTop + (y - 40) / TLROW;
        if (i < NEv && Ev[i].Art[0]) { char a[32]; _fstrcpy(a, Ev[i].Art); RdGoTitle(a); if (RdWin) WinActivate(RdWin); }
    }
    if (TlTop > NEv - n) TlTop = NEv - n;
    if (TlTop < 0) TlTop = 0;
    InvalidateWin(w);
}
BOOL TlKey(WIN *w, int k)
{
    int n = TlRows(w);
    if (k == K_DOWN) TlTop++; else if (k == K_UP) TlTop--; else if (k == K_PGDN) TlTop += n; else if (k == K_PGUP) TlTop -= n;
    else if (k == K_HOME) TlTop = 0; else if (k == K_END) TlTop = NEv;
    else return FALSE;
    if (TlTop > NEv - n) TlTop = NEv - n;
    if (TlTop < 0) TlTop = 0;
    InvalidateWin(w);
    return TRUE;
}
void TlDestroy(WIN *w) { (void)w; TlWin = NULL; }
static void Timeline(void)
{
    WIN *w;
    if (TlWin) { WinActivate(TlWin); return; }
    TlLoad();
    if (!NEv) return;
    w = WinCreate("Timeline", ICO_CLOCK, 40, 30, MIN(ScreenW - 60, 560), MIN(WorkArea.h - 40, 420), WS_NORMAL);
    if (!w) return;
    TlWin = w;
    w->MinW = 300; w->MinH = 200;
    w->Paint = TlPaint; w->Mouse = TlMouse; w->Key = TlKey; w->Destroy = TlDestroy; w->Resized = InvalidateWin;
    WinShow(w);
}

/* ------------------------------------------------------------------ Brain Teaser: ten questions */
typedef struct { char Q[100], A[4][40], Art[32]; int Right; } QUES;
static QUES FAR *Qs;
static int NQ, Order[10], QNow, QScore, QAnswered = -1;
static WIN *QuizWin;
static void QLoad(void)
{
    int i = Special("~Quiz");
    char FAR *t;
    char line[300];
    int k = 0, n;
    if (Qs || i < 0 || (t = RefText(&Db, i)) == NULL) return;
    if ((Qs = (QUES FAR *)_fmalloc(sizeof(QUES) * 120)) == NULL) { _ffree(t); return; }
    while (t[k] && NQ < 120) {
        char *f[7];
        int nf = 0;
        n = 0;
        while (t[k] && t[k] != '\n' && n < 299) line[n++] = t[k++];
        line[n] = 0;
        if (t[k] == '\n') k++;
        f[nf++] = line;
        { char *p = line; while ((p = strchr(p, '|')) != NULL && nf < 7) { *p++ = 0; f[nf++] = p; } }
        if (nf < 6) continue;
        {
            QUES q;
            int a;
            memset(&q, 0, sizeof(q));
            strncpy(q.Q, f[0], 99);
            for (a = 0; a < 4; a++) strncpy(q.A[a], f[1 + a], 39);
            q.Right = atoi(f[5]) - 1;
            if (nf > 6) strncpy(q.Art, f[6], 31);
            _fmemcpy(&Qs[NQ++], &q, sizeof(q));
        }
    }
    _ffree(t);
}
static void QDeal(void)
{
    int i, j;
    for (i = 0; i < 10; i++) {
        int k, dup;
        do { k = Rand(NQ); dup = 0; for (j = 0; j < i; j++) dup |= Order[j] == k; } while (dup && NQ > 10);
        Order[i] = k;
    }
    QNow = 0; QScore = 0; QAnswered = -1;
}
static void QShow(WIN *w)
{
    QUES q;
    int a;
    _fmemcpy(&q, &Qs[Order[QNow]], sizeof(q));
    for (a = 0; a < 4; a++) { CTRL *c = FindCtrl(w, 10 + a); CtrlSetText(w, 10 + a, q.A[a]); c->Flags &= ~CF_GREY; }
    FindCtrl(w, 20)->Flags |= CF_HIDDEN; FindCtrl(w, 21)->Flags |= CF_HIDDEN;
    InvalidateWin(w);
}
void QPaint(WIN *w)
{
    RECT c = w->Client;
    QUES q;
    char t[60];
    FillRect(c.x, c.y, c.w, c.h, Sc.Face);
    FillRect(c.x, c.y, c.w, 30, CUBE(3, 0, 2));
    sprintf(t, "Question %d of 10          Score: %d", MIN(QNow + 1, 10), QScore);
    DrawText(&FontBold, c.x + 12, c.y + 7, t, C_WHITE);
    if (QNow >= 10) {
        sprintf(t, "You scored %d out of 10.", QScore);
        DrawText(FontBig.Bits ? &FontBig : &FontBold, c.x + 20, c.y + 60, t, CUBE(0, 1, 3));
        DrawText(&FontUi, c.x + 20, c.y + 100, QScore >= 9 ? "Brilliant!" : QScore >= 6 ? "Well done." : "Read around and try again.", C_BLACK);
        return;
    }
    _fmemcpy(&q, &Qs[Order[QNow]], sizeof(q));
    DrawTextWrap(&FontBold, MkRect(c.x + 16, c.y + 44, c.w - 32, 60), q.Q, C_BLACK, TRUE);
    if (QAnswered >= 0) DrawText(&FontBold, c.x + 16, c.y + 236, QAnswered == q.Right ? "Right!" : "Not quite - the answer's in blue.", QAnswered == q.Right ? CUBE(0, 3, 0) : C_MAROON);
}
void QCtrlCol(WIN *w) { (void)w; }
void QCommand(WIN *w, int Id)
{
    if (Id >= 10 && Id < 14 && QAnswered < 0 && QNow < 10) {
        QUES q;
        int a;
        _fmemcpy(&q, &Qs[Order[QNow]], sizeof(q));
        QAnswered = Id - 10;
        if (QAnswered == q.Right) { QScore++; SoundPlay(SND_NOTIFY); } else SoundPlay(SND_DEFAULT);
        for (a = 0; a < 4; a++) if (a != q.Right) FindCtrl(w, 10 + a)->Flags |= CF_GREY;
        FindCtrl(w, 20)->Flags &= ~CF_HIDDEN;
        if (q.Art[0]) FindCtrl(w, 21)->Flags &= ~CF_HIDDEN;
        InvalidateWin(w);
    }
    if (Id == 20) {             /* the next question */
        QNow++; QAnswered = -1;
        if (QNow >= 10) {
            int a;
            for (a = 0; a < 4; a++) FindCtrl(w, 10 + a)->Flags |= CF_HIDDEN;
            FindCtrl(w, 20)->Flags |= CF_HIDDEN; FindCtrl(w, 21)->Flags |= CF_HIDDEN; FindCtrl(w, 22)->Flags &= ~CF_HIDDEN;
            InvalidateWin(w);
        } else QShow(w);
    }
    if (Id == 21) { char a[32]; _fstrcpy(a, Qs[Order[QNow]].Art); RdGoTitle(a); if (RdWin) WinActivate(RdWin); }
    if (Id == 22) {             /* again */
        int a;
        QDeal();
        for (a = 0; a < 4; a++) FindCtrl(w, 10 + a)->Flags &= ~CF_HIDDEN;
        FindCtrl(w, 22)->Flags |= CF_HIDDEN;
        QShow(w);
    }
}
void QDestroy(WIN *w) { (void)w; QuizWin = NULL; }
static void Quiz(void)
{
    WIN *w;
    int a;
    if (QuizWin) { WinActivate(QuizWin); return; }
    QLoad();
    if (NQ < 4) return;
    w = WinCreate("Brain Teaser", ICO_HELP, 0, 0, 2 * FRAME + 440, 2 * FRAME + CAPTION + 300, WS_CAPTION | WS_CLOSEBOX | WS_MINBOX);
    if (!w) return;
    QuizWin = w;
    WinCenter(w);
    w->Paint = QPaint; w->Command = QCommand; w->Destroy = QDestroy;
    for (a = 0; a < 4; a++) AddCtrl(w, CT_BUTTON, 10 + a, 16, 100 + a * 32, 408, 26, "");
    AddCtrl(w, CT_BUTTON, 20, 316, 262, 108, 26, "&Next")->Flags |= CF_HIDDEN | CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, 21, 176, 262, 132, 26, "&Read About It")->Flags |= CF_HIDDEN;
    AddCtrl(w, CT_BUTTON, 22, 316, 262, 108, 26, "&Play Again")->Flags |= CF_HIDDEN;
    QDeal();
    QShow(w);
    WinShow(w);
}

/* ------------------------------------------------------------------ the program */
static MENUITEM Tools[] = { { "&Timeline", EN_TIMELINE, -1 }, { "&Brain Teaser", EN_QUIZ, -1 }, { NULL } };
static void Cmd(WIN *w, int Id) { (void)w; if (Id == EN_TIMELINE) Timeline(); if (Id == EN_QUIZ) Quiz(); }
static READER Enc = { "Apex Encyclopedia", ICO_ENCYC, "ENCYC.DAT", FALSE, "All Subjects", Home, HomeClick, "&Tools", Tools,
    2, { "Timeline", "Brain Teaser" }, { EN_TIMELINE, EN_QUIZ }, Cmd };

static void Open(const char *Arg) { (void)Arg; OpenReader(&Enc); }
static MENUITEM Start[] = { { "Apex &Encyclopedia", 4000, ICO_ENCYC }, { "&Timeline", 4001, ICO_CLOCK }, { "&Brain Teaser", 4002, ICO_HELP }, { NULL } };
static void StartCmd(int Id) { if (!OpenReader(&Enc)) return; if (Id == 4001) Timeline(); if (Id == 4002) Quiz(); }

XAPP App = { "Apex Encyclopedia", ICO_ENCYC, NULL, Start, StartCmd, Open,
    "Apex Encyclopedia has articles on science, nature, the human body, space, history, the world's places, "
    "the arts and how things work, many with pictures.\n\n"
    "Type in Find (the list goes to the articles that start that way) or pick a subject; Search looks for a word in every article. "
    "Click an article to read it; See Also goes on to others, and Back goes back.\n\n"
    "Timeline steps through history, and Brain Teaser asks ten questions on what's in the encyclopedia." };
