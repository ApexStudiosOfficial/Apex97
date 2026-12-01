/*
 * reader.c - the window Apex Shelves and Apex Encyclopedia are read in: the books (or subjects) along the
 * top, a Find box and the list of entries down the left, the entry itself on the right; Back, and
 * searching the words of every entry. Each program fills in a READER: its book file, its own buttons
 * and menu entries, and (the encyclopedia) a front page.
 */
#include "progs/xapp.h"
#include "progs/refview.h"
#include "progs/reader.h"
#include <ctype.h>

REFDB Db;
static REFVIEW View;
static READER *Rd;
WIN *RdWin;
static int Group = -1;                  /* the book picked (-1 all of them) */
static int Shown[REF_MAX], NShown;      /* the list: entries */
static const char *Items[REF_MAX];
static char FAR *ItemText;              /* (their titles, "Book: title" when searching every book) */
static char LastFind[40];
static int Hist[24], NHist;
static BOOL Searched;                   /* the list is a search's results */
static int ShelfHot = -1;

#define LEFTW 200
#define TOPH (Rd->Shelf ? 62 : 32)

static BOOL Hidden(int g) { return g >= 0 && g < Db.NGroups && Db.Groups[g][0] == '~'; }

static void FillList(const char *Find, BOOL Text)
{
    CTRL *l = FindCtrl(RdWin, 11);
    int i, n = 0;
    char w[40];
    strncpy(w, Find, 39); w[39] = 0; strlwr(w);
    if (Text) { CursorSet(CUR_WAIT); }
    for (i = 0; i < Db.N && n < REF_MAX; i++) {
        char t[40];
        if (Hidden(Db.E[i].Group)) continue;
        if (Group >= 0 && Db.E[i].Group != Group && !Text) continue;
        if (Text && Group >= 0 && Db.E[i].Group != Group) continue;
        _fstrcpy(t, Db.E[i].Title);
        if (w[0]) {
            char lt[40];
            strcpy(lt, t); strlwr(lt);
            if (Text) { if (!strstr(lt, w) && !RefTextHas(&Db, i, w)) continue; }
            else if (strncmp(lt, w, strlen(w)) && !(strlen(w) > 2 && strstr(lt, w))) continue;
        }
        Shown[n] = i;
        if (Group < 0 && Rd->Shelf) sprintf(t, "%.12s: %.22s", Db.Groups[Db.E[i].Group], Db.E[i].Title);
        _fstrcpy(ItemText + n * 40, t);
        Items[n] = (const char *)(ItemText + n * 40);
        n++;
    }
    if (Text) SetDefaultCursor(CUR_ARROW);
    NShown = n;
    l->Items = Items; l->Count = n; l->Top = 0;
    l->Value = -1;
    for (i = 0; i < n; i++) if (Shown[i] == View.Cur) l->Value = i;
    Searched = Text;
    CtrlInvalidate(RdWin, l);
    InvalidateClient(RdWin, 0, TOPH, LEFTW, 22);
}

static RECT ViewRect(WIN *w) { return MkRect(w->Client.x + LEFTW + 4, w->Client.y + TOPH, w->Client.w - LEFTW - 6, w->Client.h - TOPH - 2); }

void RdGo(int i, BOOL Remember)
{
    CTRL *l;
    int k;
    if (Remember && View.Cur >= 0 && NHist < 24) Hist[NHist++] = View.Cur;
    RefViewShow(&View, i);
    if (RdWin) {
        char t[80];
        l = FindCtrl(RdWin, 11);
        l->Value = -1;
        for (k = 0; k < NShown; k++) if (Shown[k] == i) { l->Value = k; if (k < l->Top || k >= l->Top + 10) l->Top = MAX(0, k - 3); }
        CtrlInvalidate(RdWin, l);
        if (i >= 0) { char tt[40]; _fstrcpy(tt, Db.E[i].Title); sprintf(t, "%s - %s", Rd->Name, tt); } else strcpy(t, Rd->Name);
        WinSetTitle(RdWin, t);
        InvalidateWin(RdWin);
    }
}
void RdGoTitle(const char *Title) { int i = RefFind(&Db, Title); if (i >= 0) RdGo(i, TRUE); }

static void SetGroup(int g)
{
    Group = g;
    if (FindCtrl(RdWin, 13)) FindCtrl(RdWin, 13)->Value = g + 1;
    LastFind[0] = 0;
    EditSet(FindCtrl(RdWin, 10), "");
    FillList("", FALSE);
    InvalidateClient(RdWin, 0, 0, RdWin->Client.w, TOPH);
}

/* ------------------------------------------------------------------ drawing */
static void ShelfPaint(WIN *w)
{
    /* the books on a shelf, their spines to click */
    RECT c = w->Client;
    int i, x = c.x + 8, n = 0;
    FillRect(c.x, c.y, c.w, TOPH, CUBE(2, 1, 0));
    FillRect(c.x, c.y + TOPH - 8, c.w, 8, CUBE(3, 2, 1)); HLine(c.x, c.y + TOPH - 8, c.w, CUBE(4, 3, 2));
    for (i = -1; i < Db.NGroups; i++) {
        static const BYTE cols[] = { CUBE(4, 0, 0), CUBE(0, 1, 4), CUBE(0, 3, 1), CUBE(4, 3, 0), CUBE(3, 0, 3), CUBE(0, 3, 3), CUBE(4, 1, 0), CUBE(1, 1, 3) };
        const char *t = i < 0 ? "All Books" : Db.Groups[i];
        int tw = TextWidth(&FontBold, t) + 20, on = i == Group;
        BYTE col = i < 0 ? CUBE(2, 2, 2) : cols[n++ % 8];
        if (i >= 0 && Hidden(i)) continue;
        FillRect(x, c.y + (on ? 4 : 8), tw, TOPH - 16 + (on ? 4 : 0), col);
        VLine(x, c.y + (on ? 4 : 8), TOPH - 16 + (on ? 4 : 0), C_BLACK); VLine(x + tw - 1, c.y + (on ? 4 : 8), TOPH - 16 + (on ? 4 : 0), C_BLACK);
        HLine(x, c.y + (on ? 4 : 8), tw, C_BLACK);
        HLine(x + 3, c.y + (on ? 10 : 14), tw - 6, CUBE(5, 4, 1)); HLine(x + 3, c.y + TOPH - (on ? 14 : 14), tw - 6, CUBE(5, 4, 1));
        DrawText(&FontBold, x + 10, c.y + (on ? 18 : 22), t, on ? CUBE(5, 5, 3) : C_WHITE);
        x += tw + 4;
        if (x > c.x + c.w - 40) break;
    }
}

void RdPaint(WIN *w)
{
    RECT c = w->Client, vr = ViewRect(w);
    char t[60];
    if (Rd->Shelf) ShelfPaint(w);
    else { FillRect(c.x, c.y, c.w, TOPH, Sc.Face); HLine(c.x, c.y + TOPH - 2, c.w, Sc.Shadow); HLine(c.x, c.y + TOPH - 1, c.w, Sc.Light); }
    FillRect(c.x, c.y + TOPH, LEFTW + 4, c.h - TOPH, Sc.Face);
    if (Searched) sprintf(t, "%d found", NShown); else sprintf(t, "%d entr%s", NShown, NShown == 1 ? "y" : "ies");
    DrawText(&FontUi, c.x + 8, c.y + c.h - 18, t, C_GREY);
    if (View.Cur < 0 && Rd->Home) { DrawSunken(vr, C_WHITE); { RECT keep = Clip, in = MkRect(vr.x + 2, vr.y + 2, vr.w - 4, vr.h - 4), cc; if (RectAnd(&cc, &keep, &in)) { SetClip(cc); Rd->Home(in); SetClip(keep); } } }
    else RefViewPaint(&View, vr);
}

/* ------------------------------------------------------------------ input */
void RdMouse(WIN *w, int Ev, int x, int y)
{
    int sx = x + w->Client.x, sy = y + w->Client.y;
    RECT vr = ViewRect(w);
    char link[48];
    if (Ev != M_DOWN && Ev != M_DBL) return;
    if (Rd->Shelf && y < TOPH) {
        int i, xx = 8;
        for (i = -1; i < Db.NGroups; i++) {
            const char *t = i < 0 ? "All Books" : Db.Groups[i];
            int tw = TextWidth(&FontBold, t) + 20;
            if (i >= 0 && Hidden(i)) continue;
            if (x >= xx && x < xx + tw) { if (i != Group) SetGroup(i); return; }
            xx += tw + 4;
        }
        return;
    }
    if (RectHit(&vr, sx, sy)) {
        if (View.Cur < 0 && Rd->HomeClick) { Rd->HomeClick(sx - vr.x - 2, sy - vr.y - 2); return; }
        if (RefViewClick(&View, vr, sx, sy, link)) RdGoTitle(link);
        else InvalidateClient(w, vr.x - w->Client.x, vr.y - w->Client.y, vr.w, vr.h);
    }
    (void)ShelfHot;
}

BOOL RdKey(WIN *w, int k)
{
    RECT vr = ViewRect(w);
    CTRL *f = FindCtrl(w, 10);
    if (k == K_ENTER && w->Focus >= 0 && &w->Ctrl[w->Focus] == f) { strcpy(LastFind, f->Buf); FillList(f->Buf, FALSE); if (NShown && f->Buf[0]) RdGo(Shown[0], TRUE); return TRUE; }
    if ((k & 0xFF) == 8 && (KeyShift() & SHIFT_ALT)) { w->Command(w, RD_BACK); return TRUE; }
    if (w->Focus >= 0 && w->Ctrl[w->Focus].Type == CT_EDIT) return FALSE;
    if (w->Focus >= 0 && w->Ctrl[w->Focus].Type == CT_LIST && (k == K_UP || k == K_DOWN || k == K_PGUP || k == K_PGDN || k == K_HOME || k == K_END)) return FALSE;
    if (RefViewKey(&View, k, vr.h - 30)) { InvalidateClient(w, vr.x - w->Client.x, vr.y - w->Client.y, vr.w, vr.h); return TRUE; }
    return FALSE;
}

void RdTimer(WIN *w)
{
    /* the list follows what's typed in Find, as it's typed */
    CTRL *f = FindCtrl(w, 10);
    if (f && strcmp(f->Buf, LastFind) && !Searched) { strcpy(LastFind, f->Buf); FillList(f->Buf, FALSE); }
    else if (f && strcmp(f->Buf, LastFind) && Searched && !f->Buf[0]) { LastFind[0] = 0; FillList("", FALSE); }
}

void RdCommand(WIN *w, int Id)
{
    CTRL *l = FindCtrl(w, 11);
    switch (Id) {
    case 11: if (l->Value >= 0 && l->Value < NShown && Shown[l->Value] != View.Cur) RdGo(Shown[l->Value], TRUE); break;
    case 12: {      /* search the words of every entry */
        CTRL *f = FindCtrl(w, 10);
        if (!f->Buf[0]) { MessageBox(w, Rd->Name, "Type a word in Find, then click Search to look for it in every entry.", Rd->Icon, MB_OK); break; }
        strcpy(LastFind, f->Buf);
        FillList(f->Buf, TRUE);
        if (!NShown) MessageBox(w, Rd->Name, "No entry has that word in it.", Rd->Icon, MB_OK);
        else RdGo(Shown[0], TRUE);
        break; }
    case 13: SetGroup(FindCtrl(w, 13)->Value - 1); break;
    case RD_BACK: if (NHist) { RdGo(Hist[--NHist], FALSE); } else if (Rd->Home) RdGo(-1, FALSE); break;
    case RD_HOME: if (Rd->Home) RdGo(-1, TRUE); break;
    case RD_RANDOM: {
        int i, tries = 0;
        do { i = Rand(Db.N); } while (Hidden(Db.E[i].Group) && ++tries < 100);
        RdGo(i, TRUE);
        break; }
    case RD_CLOSE: WinClose(w); break;
    case RD_HELP: AppHelp(w); break;
    case RD_ABOUT: AppAbout(w); break;
    default: if (Rd->Command) Rd->Command(w, Id); break;
    }
}

void RdResized(WIN *w)
{
    CTRL *l = FindCtrl(w, 11);
    if (l) { l->R.h = w->Client.h - l->R.y - 22; }
    InvalidateWin(w);
}
void RdDestroy(WIN *w) { (void)w; RdWin = NULL; RefViewFree(&View); }

/* ------------------------------------------------------------------ opening */
static MENUITEM RdFile[] = { { "&Back\tAlt+Backspace", RD_BACK, -1 }, { "&Front Page", RD_HOME, -1 }, { "&Any Entry", RD_RANDOM, -1 }, { "-" }, { "&Close", RD_CLOSE, -1 }, { NULL } };
static MENUITEM RdHelp[] = { { "&Help", RD_HELP, -1 }, { "-" }, { "&About", RD_ABOUT, -1 }, { NULL } };
static MENU RdMenu[4];
static const char *GroupNames[REF_GROUPS + 1];

BOOL OpenReader(READER *r)
{
    WIN *w;
    CTRL *c;
    int i, bx = 8, ng = 0;
    Rd = r;
    if (RdWin) { WinRestore(RdWin); WinActivate(RdWin); return TRUE; }
    if (!Db.E) {
        CursorSet(CUR_WAIT);
        if (!RefOpen(&Db, r->File)) { SetDefaultCursor(CUR_ARROW); MessageBox(NULL, r->Name, "The book's file is missing: install the program again.", ICO_ERROR, MB_OK); return FALSE; }
        SetDefaultCursor(CUR_ARROW);
    }
    if (!ItemText && (ItemText = (char FAR *)_fmalloc(40U * REF_MAX)) == NULL) return FALSE;
    View.Db = &Db; View.Cur = -1;
    RdMenu[0].Title = "&Go"; RdMenu[0].Items = RdFile;
    RdMenu[1].Title = r->MenuTitle; RdMenu[1].Items = r->Menu;
    RdMenu[2].Title = "&Help"; RdMenu[2].Items = RdHelp;
    RdMenu[3].Title = NULL;
    if (!r->Menu) { RdMenu[1] = RdMenu[2]; RdMenu[2].Title = NULL; }
    if (!r->Home) { RdFile[1].Flags = MF_GREY; }
    w = WinCreate(r->Name, r->Icon, 10, 8, MIN(ScreenW - 20, 2 * FRAME + 760), MIN(WorkArea.h - 16, 2 * FRAME + CAPTION + MENUH + 520), WS_NORMAL);
    if (!w) return FALSE;
    RdWin = w;
    w->Menu = RdMenu;
    w->MinW = 520; w->MinH = 320;
    w->Paint = RdPaint; w->Mouse = RdMouse; w->Key = RdKey; w->Command = RdCommand; w->Timer = RdTimer; w->Resized = RdResized; w->Destroy = RdDestroy;
    WinLayout(w);
    AddCtrl(w, CT_LABEL, 0, 8, TOPH + 8, 40, 16, "&Find:");
    AddCtrl(w, CT_EDIT, 10, 44, TOPH + 4, LEFTW - 44 - 62, 22, "");
    AddCtrl(w, CT_BUTTON, 12, LEFTW - 58, TOPH + 4, 58, 23, "&Search");
    if (!r->Shelf) {
        GroupNames[ng++] = r->AllName;
        for (i = 0; i < Db.NGroups && i < REF_GROUPS; i++) GroupNames[ng++] = Hidden(i) ? "-" : Db.Groups[i];
        c = AddCtrl(w, CT_COMBO, 13, 8, TOPH + 32, LEFTW - 8, 22, ""); c->Items = GroupNames; c->Count = ng; c->Value = 0;
    }
    c = AddCtrl(w, CT_LIST, 11, 8, TOPH + (r->Shelf ? 32 : 60), LEFTW - 8, w->Client.h - TOPH - (r->Shelf ? 32 : 60) - 22, "");
    if (!r->Shelf) {     /* the buttons along the top */
        AddCtrl(w, CT_BUTTON, RD_BACK, bx, 4, 64, 23, "Back"); bx += 68;
        if (r->Home) { AddCtrl(w, CT_BUTTON, RD_HOME, bx, 4, 76, 23, "Front Page"); bx += 80; }
        for (i = 0; i < r->NButtons; i++) { AddCtrl(w, CT_BUTTON, r->ButtonId[i], bx, 4, 84, 23, r->Button[i]); bx += 88; }
        AddCtrl(w, CT_BUTTON, RD_RANDOM, bx, 4, 84, 23, "Any Entry");
    }
    Group = -1;
    FillList("", FALSE);
    w->Focus = 1;
    WinShow(w);
    if (!r->Home && Db.N) RdGo(Shown[0], FALSE);
    return TRUE;
}
