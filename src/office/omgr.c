/*
 * omgr.c - Office Manager (Apex Office 97 Extensions): where the Office programs start from, as the
 * all-in-one suites of the day had it. Office Programs: a big button for each, saying what it's for.
 * Existing Documents: what's in My Documents, with a look at the one picked - a letter's first lines, a
 * worksheet's top corner (worked out), a presentation's first slide, a database's tables - before it's
 * opened. Apex Office starts with it when it's started on its own.
 */
#include "office/office.h"

static WIN *MgrWin;
typedef struct { int Icon; const char *Name, *What; int Which; } MPROG;
static const MPROG Progs[] = {
    { ICO_WRITE, "Apex Write", "Letters, reports, anything you write", 0 },
    { ICO_BOOKS, "Apex Books", "Worksheets: figures that add themselves up", 1 },
    { ICO_SHOW, "Apex Show", "Slides to present, full screen", 2 },
    { ICO_MAIL, "Apex Mail", "Messages, and your contacts and tasks", 3 },
    { ICO_BASE, "Apex Base", "Tables of records, queries and reports", 4 },
    { ICO_XCAL, "Apex Calendar", "Events, and reminders to finish things", 5 },
    { ICO_XCALC, "Apex Calc", "A calculator that works with Apex Books", 6 },
    { ICO_XTIMER, "Apex Timer", "A timer with a bell, for the desk", 7 } };
#define NPROGS 8
static int ProgPick;

#define MAXDOCS 60
static char DocName[MAXDOCS][13];
static const char *DocItems[MAXDOCS];
static int DocIcons[MAXDOCS], NDocs, PeekFor = -1, PeekKind;
static char FAR *PeekText;          /* a document's start; a database's tables; a slide's text */
static char PeekCells[8][6][14];
static char PeekTitle[80];
static char Buf[700];               /* (the preview's text, near, for drawing; and reading it) */
static int PeekDesign, PeekSlides;

static void MgrRun(int Which)
{
    switch (Which) {
    case 0: OpenWrite(NULL); break;
    case 1: OpenBooks(NULL); break;
    case 2: OpenShow(NULL); break;
    case 3: OpenMail(); break;
    case 4: OpenBase(NULL); break;
    case 5: OpenCalendar(); break;
    case 6: OpenXCalc(); break;
    case 7: OpenTimer(); break;
    }
}

static int KindOf(const char *Name)     /* 0 Write, 1 Books, 2 Show, 4 Base, -1 not Office's */
{
    const char *e = strrchr(Name, '.');
    if (!e) return -1;
    if (!stricmp(e, ".AWD") || !stricmp(e, ".TXT")) return 0;
    if (!stricmp(e, ".ABK") || !stricmp(e, ".CSV")) return 1;
    if (!stricmp(e, ".ASH")) return 2;
    if (!stricmp(e, ".ABS")) return 4;
    return -1;
}

static void MgrScan(WIN *w)
{
    struct find_t f;
    char spec[64];
    static const int icons[] = { ICO_AWD, ICO_ABK, ICO_ASH, 0, ICO_ABS };
    int i, j;
    NDocs = 0;
    sprintf(spec, "%s\\*.*", MyDocs);
    if (_dos_findfirst(spec, _A_NORMAL | _A_ARCH | _A_RDONLY, &f) == 0) do {
        int k = KindOf(f.name);
        if (k < 0 || NDocs >= MAXDOCS) continue;
        strcpy(DocName[NDocs], f.name);
        DocIcons[NDocs] = icons[k];
        NDocs++;
    } while (_dos_findnext(&f) == 0);
    for (i = 0; i < NDocs; i++) for (j = i + 1; j < NDocs; j++) if (strcmp(DocName[j], DocName[i]) < 0) {
        char t[13]; int ic; strcpy(t, DocName[i]); strcpy(DocName[i], DocName[j]); strcpy(DocName[j], t);
        ic = DocIcons[i]; DocIcons[i] = DocIcons[j]; DocIcons[j] = ic;
    }
    for (i = 0; i < NDocs; i++) DocItems[i] = DocName[i];
    { CTRL *c = FindCtrl(w, 30); c->Items = DocItems; c->Icons = DocIcons; c->Count = NDocs; if (c->Value >= NDocs) c->Value = NDocs - 1; if (c->Value < 0 && NDocs) c->Value = 0; }
    PeekFor = -1;
    InvalidateWin(w);
}

/* the picked document, read for its preview (once) */
static void MgrPeek(int i)
{
    char p[80];
    if (i == PeekFor || i < 0 || i >= NDocs) return;
    PeekFor = i;
    sprintf(p, "%s\\%s", MyDocs, DocName[i]);
    PeekKind = KindOf(DocName[i]);
    if (!PeekText) PeekText = (char FAR *)OAlloc(700);
    if (!PeekText) { PeekKind = -1; return; }
    PeekText[0] = 0;
    CursorSet(CUR_WAIT);
    switch (PeekKind) {
    case 0: if (!WritePeek(p, PeekText, 700)) PeekKind = -1; break;
    case 1: memset(PeekCells, 0, sizeof(PeekCells)); if (!BooksPeek(p, PeekCells, 8)) PeekKind = -1; break;
    case 2: Buf[0] = 0; if (ShowPeek(p, PeekTitle, Buf, &PeekDesign, &PeekSlides)) { Buf[199] = 0; _fstrcpy(PeekText, Buf); } else PeekKind = -1; break;
    case 4: if (BasePeek(p, Buf, 600)) _fstrcpy(PeekText, Buf); else PeekKind = -1; break;
    }
    CursorSet(CUR_ARROW);
}

static void DrawPreview(WIN *w, RECT r)
{
    CTRL *l = FindCtrl(w, 30);
    RECT in = RectInflate(r, -2);
    RECT keep = Clip, cl;
    DrawSunken(r, C_WHITE);
    if (!RectAnd(&cl, &keep, &in)) return;
    SetClip(cl);
    if (l->Value < 0 || l->Value >= NDocs) { DrawTextCenter(&FontUi, in, "(nothing in My Documents)", Sc.Shadow); Clip = keep; return; }
    MgrPeek(l->Value);
    if (PeekKind == 0) {                /* a letter: its first lines, wrapped, on a page */
        _fstrncpy(Buf, PeekText, 699); Buf[699] = 0;
        DrawTextWrap(&FontUi, MkRect(in.x + 10, in.y + 8, in.w - 20, in.h - 12), Buf, C_BLACK, TRUE);
    } else if (PeekKind == 1) {         /* a worksheet's corner */
        int rr, cc, cw = (in.w - 24) / 6;
        FillRect(in.x, in.y, in.w, 16, C_SILVER);
        for (cc = 0; cc < 6; cc++) { char h[2]; h[0] = (char)('A' + cc); h[1] = 0; DrawTextCenter(&FontUi, MkRect(in.x + 24 + cc * cw, in.y, cw, 16), h, C_BLACK); VLine(in.x + 24 + cc * cw, in.y, in.h, CUBE(4, 4, 4)); }
        for (rr = 0; rr < 8; rr++) {
            char n[4];
            int y = in.y + 16 + rr * 17;
            sprintf(n, "%d", rr + 1);
            FillRect(in.x, y, 24, 17, C_SILVER); DrawTextCenter(&FontUi, MkRect(in.x, y, 24, 17), n, C_BLACK);
            HLine(in.x, y + 16, in.w, CUBE(4, 4, 4));
            for (cc = 0; cc < 6; cc++) DrawTextFit(&FontUi, in.x + 27 + cc * cw, y + 2, PeekCells[rr][cc], C_BLACK, cw - 5);
        }
    } else if (PeekKind == 2) {         /* the first slide, small */
        static const BYTE back[] = { C_WHITE, C_NAVY, CUBE(5, 4, 2), CUBE(5, 5, 4), CUBE(0, 2, 1), C_BLACK };
        static const BYTE title[] = { C_NAVY, C_YELLOW, C_MAROON, C_GREEN, CUBE(5, 5, 3), C_AQUA };
        RECT s = MkRect(in.x + 12, in.y + 10, in.w - 24, (in.w - 24) * 3 / 4);
        char n[24];
        FillRect(s.x + 4, s.y + 4, s.w, s.h, C_BLACK);
        FillRect(s.x, s.y, s.w, s.h, back[PeekDesign % 6]);
        DrawTextCenter(&FontBold, MkRect(s.x, s.y + 12, s.w, 20), PeekTitle, title[PeekDesign % 6]);
        _fstrncpy(Buf, PeekText, 199); Buf[199] = 0;
        DrawTextWrap(&FontUi, MkRect(s.x + 14, s.y + 40, s.w - 28, s.h - 48), Buf, PeekDesign == 1 || PeekDesign == 5 ? C_WHITE : C_BLACK, TRUE);
        sprintf(n, "%d slide%s", PeekSlides, PeekSlides == 1 ? "" : "s");
        DrawText(&FontUi, in.x + 12, s.y + s.h + 10, n, C_BLACK);
    } else if (PeekKind == 4) {
        _fstrncpy(Buf, PeekText, 599); Buf[599] = 0;
        DrawPic(&Icon32[ICO_BASE], in.x + 10, in.y + 10);
        DrawTextWrap(&FontUi, MkRect(in.x + 50, in.y + 12, in.w - 60, in.h - 20), Buf, C_BLACK, TRUE);
    } else DrawTextCenter(&FontUi, in, "(no preview)", Sc.Shadow);
    Clip = keep;
}

/* the Office Programs tab: a row for each, its icon big, what it's for */
static void DrawProgs(WIN *w, RECT r)
{
    int i, rh = (r.h - 8) / 4, cw = (r.w - 8) / 2;
    FillRect(r.x, r.y, r.w, r.h, Sc.Face);
    for (i = 0; i < NPROGS; i++) {
        RECT b = MkRect(r.x + 4 + (i / 4) * cw, r.y + 4 + (i % 4) * rh, cw - 4, rh - 4);
        BOOL on = i == ProgPick, have = Icon32[Progs[i].Icon].Bits != NULL;
        FillRect(b.x, b.y, b.w, b.h, on ? Sc.Highlight : Sc.Face);
        Bevel(b.x, b.y, b.w, b.h, FALSE);
        if (have) DrawPic(&Icon32[Progs[i].Icon], b.x + 8, b.y + (b.h - 32) / 2);
        DrawText(&FontBold, b.x + 48, b.y + 8, Progs[i].Name, on ? Sc.HighlightText : Sc.Text);
        DrawTextWrap(&FontUi, MkRect(b.x + 48, b.y + 26, b.w - 54, b.h - 28), Progs[i].What, on ? Sc.HighlightText : Sc.Text, TRUE);
    }
    (void)w;
}

void MgrCtrlDraw(WIN *w, CTRL *c, RECT r)
{
    if (c->Id == 20) DrawProgs(w, r);
    if (c->Id == 31) DrawPreview(w, r);
}

void MgrMouse(WIN *w, int Ev, int x, int y)
{
    CTRL *c = FindCtrl(w, 20);
    if ((Ev == M_DOWN || Ev == M_DBL) && !(c->Flags & CF_HIDDEN) && RectHit(&c->R, x, y)) {
        int rh = (c->R.h - 8) / 4, cw = (c->R.w - 8) / 2, col = (x - c->R.x - 4) / MAX(cw, 1), row = (y - c->R.y - 4) / MAX(rh, 1);
        int i = col * 4 + row;
        if (col < 0 || col > 1 || row < 0 || row > 3) return;
        ProgPick = i; CtrlInvalidate(w, c);
        if (Ev == M_DBL) MgrRun(Progs[i].Which);
    }
}

void MgrCommand(WIN *w, int Id);
BOOL MgrKey(WIN *w, int k)
{
    CTRL *t = FindCtrl(w, 5), *c = FindCtrl(w, 20);
    if (t->Value == 1) {                /* (the documents: the list, whatever has the focus) */
        CTRL *l = FindCtrl(w, 30);
        int v = l->Value;
        if (k == K_DOWN && v < NDocs - 1) v++;
        else if (k == K_UP && v > 0) v--;
        else if (k == K_HOME) v = 0;
        else if (k == K_END) v = NDocs - 1;
        else if (k == K_ENTER && v >= 0) { MgrCommand(w, 32); return TRUE; }
        else return FALSE;
        if (v != l->Value) { l->Value = v; CtrlInvalidate(w, l); CtrlInvalidate(w, FindCtrl(w, 31)); }
        return TRUE;
    }
    if (t->Value != 0) return FALSE;
    if (k == K_DOWN) { ProgPick = (ProgPick + 1) % NPROGS; CtrlInvalidate(w, c); return TRUE; }
    if (k == K_UP) { ProgPick = (ProgPick + NPROGS - 1) % NPROGS; CtrlInvalidate(w, c); return TRUE; }
    if (k == K_RIGHT || k == K_LEFT) { ProgPick = (ProgPick + 4) % NPROGS; CtrlInvalidate(w, c); return TRUE; }
    if (k == K_ENTER) { MgrRun(Progs[ProgPick].Which); return TRUE; }
    return FALSE;
}

void MgrCommand(WIN *w, int Id)
{
    CTRL *l = FindCtrl(w, 30);
    char p[80];
    switch (Id) {
    case 5: if (FindCtrl(w, 5)->Value == 1) MgrScan(w); break;
    case 21: MgrRun(Progs[ProgPick].Which); break;
    case 30: CtrlInvalidate(w, FindCtrl(w, 31)); break;
    case 32: case 30 + 10000:
        if (l->Value >= 0 && l->Value < NDocs) { sprintf(p, "%s\\%s", MyDocs, DocName[l->Value]); OpenByName(p); }
        break;
    case 33: if (l->Value >= 0 && l->Value < NDocs) { sprintf(p, "%s\\%s", MyDocs, DocName[l->Value]); CalRemindDoc(w, p); } break;
    case 34: MgrScan(w); break;
    case 40: WinClose(w); break;
    case 41: OfficeAbout(w, "Office Manager", ICO_XMGR); break;
    case 42: OfficeHelp(w, "Office Manager"); break;
    }
}

void MgrDestroy(WIN *w) { (void)w; MgrWin = NULL; if (PeekText) { _ffree(PeekText); PeekText = NULL; } }

static const char *MgrTabs[] = { "Office Programs", "Existing Documents" };
static MENUITEM MgrFile[] = { { "&Open Document", 32, -1 }, { "Remind Me to &Finish...", 33, -1 }, { "-" }, { "E&xit", 40, -1 }, { NULL } };
static MENUITEM MgrHelp[] = { { "Apex Office &Help", 42, -1 }, { "-" }, { "&About Office Manager", 41, -1 }, { NULL } };
static MENU MgrMenu[] = { { "&File", MgrFile }, { "&Help", MgrHelp }, { NULL } };

void OpenManager(void)
{
    WIN *w;
    CTRL *c;
    if (MgrWin) { WinRestore(MgrWin); WinActivate(MgrWin); return; }
    w = WinCreate("Office Manager", ICO_XMGR, 30, 30, 2 * FRAME + 520, 2 * FRAME + CAPTION + MENUH + 360, WS_CAPTION | WS_MINBOX | WS_CLOSEBOX);
    if (!w) return;
    MgrWin = w;
    w->Menu = MgrMenu;
    w->Command = MgrCommand; w->Destroy = MgrDestroy; w->CtrlDraw = MgrCtrlDraw; w->Mouse = MgrMouse; w->Key = MgrKey;
    WinLayout(w);
    CtrlPage = 0;
    c = AddCtrl(w, CT_TABS, 5, 8, 8, 504, 344, ""); c->Items = MgrTabs; c->Count = 2;
    CtrlPage = 1;
    AddCtrl(w, CT_LABEL, 0, 20, 36, 480, 16, "Double-click a program to start it.")->Flags |= CF_BOLD;
    AddCtrl(w, CT_CUSTOM, 20, 20, 56, 480, 252, "");
    AddCtrl(w, CT_BUTTON, 21, 396, 316, 104, 24, "&Start")->Flags |= CF_DEFAULT;
    CtrlPage = 2;
    AddCtrl(w, CT_LABEL, 0, 20, 36, 200, 16, "In My Documents:")->Flags |= CF_BOLD;
    c = AddCtrl(w, CT_LIST, 30, 20, 56, 180, 252, ""); c->Value = 0;
    AddCtrl(w, CT_CUSTOM, 31, 212, 56, 288, 252, "");
    AddCtrl(w, CT_BUTTON, 32, 212, 316, 92, 24, "&Open");
    AddCtrl(w, CT_BUTTON, 33, 310, 316, 126, 24, "Remind &Me...");
    AddCtrl(w, CT_BUTTON, 34, 20, 316, 92, 24, "&Refresh");
    CtrlPage = 0;
    TabsShow(w, 1);
    WinShow(w);
}
