/*
 * notepad.c - Notepad: plain text files up to 32 KB.
 */
#include "apps.h"
#include <ctype.h>

#define NPMAX 32000
typedef struct {
    char FAR *Buf;
    unsigned Len, Caret, Anchor;        /* Anchor == Caret: nothing selected */
    int Top, Left;                      /* the first line shown, the first column shown */
    BOOL Dirty, Wrap;
    char Path[96];
    char Find[64];
} NOTEPAD;
#define N(w) ((NOTEPAD FAR *)(w)->Data)

char FAR *Clipboard;
unsigned ClipLen;

enum { NP_NEW = 1, NP_OPEN, NP_SAVE, NP_SAVEAS, NP_EXIT, NP_CUT, NP_COPY, NP_PASTE, NP_DEL, NP_SELALL, NP_TIME, NP_WRAP,
       NP_FIND, NP_NEXT, NP_ABOUT, NP_HELP };
static MENUITEM NpFile[] = { { "&New", NP_NEW, -1 }, { "&Open...", NP_OPEN, -1 }, { "&Save", NP_SAVE, -1 }, { "Save &As...", NP_SAVEAS, -1 },
    { "-", 0, -1 }, { "E&xit", NP_EXIT, -1 }, { NULL } };
static MENUITEM NpEdit[] = { { "Cu&t\tCtrl+X", NP_CUT, -1 }, { "&Copy\tCtrl+C", NP_COPY, -1 }, { "&Paste\tCtrl+V", NP_PASTE, -1 },
    { "De&lete\tDel", NP_DEL, -1 }, { "-", 0, -1 }, { "Select &All", NP_SELALL, -1 }, { "Time/&Date\tF5", NP_TIME, -1 },
    { "-", 0, -1 }, { "&Word Wrap", NP_WRAP, -1 }, { NULL } };
static MENUITEM NpSearch[] = { { "&Find...", NP_FIND, -1 }, { "Find &Next\tF3", NP_NEXT, -1 }, { NULL } };
static MENUITEM NpHelp[] = { { "&Help Topics", NP_HELP, -1 }, { "-", 0, -1 }, { "&About Notepad", NP_ABOUT, -1 }, { NULL } };
static MENU NpMenu[] = { { "&File", NpFile }, { "&Edit", NpEdit }, { "&Search", NpSearch }, { "&Help", NpHelp }, { NULL } };

static RECT TextArea(WIN *w) { return MkRect(w->Client.x + 2, w->Client.y + 2, w->Client.w - 4 - 16, w->Client.h - 4); }
static int CharW(void) { return FontFixed.Width['M']; }
static int LineH(void) { return FontFixed.Height; }
static int Cols(WIN *w) { return MAX((TextArea(w).w - 4) / CharW(), 1); }
static int Rows(WIN *w) { return MAX(TextArea(w).h / LineH(), 1); }

/* the start of the line after the one starting at s (with word wrap, a long line breaks) */
static unsigned NextLine(WIN *w, unsigned s)
{
    NOTEPAD FAR *n = N(w);
    unsigned i = s, cols = (unsigned)Cols(w), lastSpace = 0;
    while (i < n->Len && n->Buf[i] != '\n') {
        if (n->Wrap) {
            if (n->Buf[i] == ' ') lastSpace = i + 1;
            if (i - s >= cols) return lastSpace > s ? lastSpace : i;
        }
        i++;
    }
    return i < n->Len ? i + 1 : n->Len + 1;     /* past the end: no more lines */
}

static unsigned LineEnd(WIN *w, unsigned s)
{
    NOTEPAD FAR *n = N(w);
    unsigned e = NextLine(w, s);
    if (e > n->Len) return n->Len;
    if (e > s && n->Buf[e - 1] == '\n') e--;
    if (e > s && n->Buf[e - 1] == '\r') e--;
    return e;
}

/* where offset `at` is: its line number and the line's start */
static int LineOf(WIN *w, unsigned at, unsigned *Start)
{
    unsigned s = 0, nx;
    int line = 0;
    while ((nx = NextLine(w, s)) <= at && nx <= N(w)->Len) { s = nx; line++; }
    if (Start) *Start = s;
    return line;
}

static unsigned LineStart(WIN *w, int Line)
{
    unsigned s = 0;
    while (Line-- > 0) { unsigned nx = NextLine(w, s); if (nx > N(w)->Len) break; s = nx; }
    return s;
}

static int LineCount(WIN *w) { return LineOf(w, N(w)->Len, NULL) + 1; }

static void Visible(WIN *w)
{
    NOTEPAD FAR *n = N(w);
    unsigned s;
    int line = LineOf(w, n->Caret, &s), col = (int)(n->Caret - s);
    if (line < n->Top) n->Top = line;
    if (line >= n->Top + Rows(w)) n->Top = line - Rows(w) + 1;
    if (!n->Wrap) {
        if (col < n->Left) n->Left = MAX(col - 8, 0);
        if (col >= n->Left + Cols(w)) n->Left = col - Cols(w) + 8;
    } else n->Left = 0;
}

static void NpPaint(WIN *w)
{
    NOTEPAD FAR *n = N(w);
    RECT a = TextArea(w), keep = Clip, cl;
    unsigned s = LineStart(w, n->Top), lo = MIN(n->Anchor, n->Caret), hi = MAX(n->Anchor, n->Caret);
    int row;
    static char line[200];
    DrawSunken(MkRect(w->Client.x, w->Client.y, w->Client.w - 16, w->Client.h), Sc.Window);
    if (RectAnd(&cl, &keep, &a)) {
        SetClip(cl);
        for (row = 0; row < Rows(w) + 1 && s <= n->Len; row++) {
            unsigned e = LineEnd(w, s), i, k = 0;
            int y = a.y + row * LineH(), x = a.x + 2;
            for (i = s + n->Left; i < e && k < sizeof(line) - 1; i++) line[k++] = n->Buf[i] == '\t' ? ' ' : n->Buf[i];
            line[k] = 0;
            if (hi > lo && hi > s && lo <= e) {         /* the selection on this line */
                unsigned a0 = MAX(lo, s + n->Left), a1 = MIN(hi, e);
                if (a1 > a0 || (hi > e && lo <= e)) {
                    int sx = x + (int)(a0 - s - n->Left) * CharW(), sw = (int)(a1 - a0) * CharW() + (hi > e ? CharW() / 2 : 0);
                    FillRect(sx, y, sw, LineH(), Sc.Highlight);
                    DrawText(&FontFixed, x, y, line, Sc.WindowText);
                    {
                        RECT k2 = Clip, sel = MkRect(sx, y, sw, LineH()), c2;
                        if (RectAnd(&c2, &k2, &sel)) { SetClip(c2); DrawText(&FontFixed, x, y, line, Sc.HighlightText); }
                        Clip = k2;
                    }
                } else DrawText(&FontFixed, x, y, line, Sc.WindowText);
            } else DrawText(&FontFixed, x, y, line, Sc.WindowText);
            if (w == Active && n->Caret >= s && n->Caret <= e && (int)(n->Caret - s) >= n->Left)
                VLine(x + (int)(n->Caret - s - n->Left) * CharW(), y, LineH(), Sc.WindowText);
            {
                unsigned nx = NextLine(w, s);
                if (nx > n->Len) break;
                s = nx;
            }
        }
    }
    Clip = keep;
    DrawScrollbar(MkRect(w->Client.x + w->Client.w - 16, w->Client.y, 16, w->Client.h), TRUE, n->Top, LineCount(w), Rows(w));
}

static void Changed(WIN *w)
{
    NOTEPAD FAR *n = N(w);
    if (!n->Dirty) n->Dirty = TRUE;
    Visible(w);
    Invalidate(w->Client);
}

/* only the rows that changed, lines a to b (or to the bottom), when the view hasn't moved: on a slow
   computer a keystroke repaints a line, not the window */
static void Refresh(WIN *w, int OldTop, int OldLeft, int a, int b, BOOL ToEnd)
{
    NOTEPAD FAR *n = N(w);
    RECT t = TextArea(w);
    int r0, r1;
    if (n->Top != OldTop || n->Left != OldLeft) { Invalidate(w->Client); return; }
    if (a > b) { int k = a; a = b; b = k; }
    r0 = MAX(a - n->Top, 0);
    r1 = ToEnd ? Rows(w) : MIN(b - n->Top, Rows(w));
    if (r1 >= r0) Invalidate(MkRect(t.x, t.y + r0 * LineH(), t.w, (r1 - r0 + 1) * LineH()));
    if (ToEnd) Invalidate(MkRect(w->Client.x + w->Client.w - 16, w->Client.y, 16, w->Client.h));    /* (the scroll bar: the lines may have changed) */
}

static void SetTitle(WIN *w)
{
    NOTEPAD FAR *n = N(w);
    char t[64], p[96];
    _fstrcpy(p, n->Path);
    sprintf(t, "%s - Notepad", p[0] ? (strrchr(p, '\\') ? strrchr(p, '\\') + 1 : p) : "Untitled");
    WinSetTitle(w, t);
}

static void DelSel(WIN *w)
{
    NOTEPAD FAR *n = N(w);
    unsigned lo = MIN(n->Anchor, n->Caret), hi = MAX(n->Anchor, n->Caret);
    if (hi == lo) return;
    _fmemmove(n->Buf + lo, n->Buf + hi, n->Len - hi);
    n->Len -= hi - lo;
    n->Caret = n->Anchor = lo;
}

static void Insert(WIN *w, const char FAR *s, unsigned k)
{
    NOTEPAD FAR *n = N(w);
    DelSel(w);
    if (n->Len + k > NPMAX) { MessageBox(w, "Notepad", "This file is too large for Notepad (32 KB).", ICO_WARN, MB_OK); return; }
    _fmemmove(n->Buf + n->Caret + k, n->Buf + n->Caret, n->Len - n->Caret);
    _fmemcpy(n->Buf + n->Caret, s, k);
    n->Len += k;
    n->Caret += k; n->Anchor = n->Caret;
}

static void CopySel(WIN *w)
{
    NOTEPAD FAR *n = N(w);
    unsigned lo = MIN(n->Anchor, n->Caret), hi = MAX(n->Anchor, n->Caret);
    if (hi == lo) return;
    if (Clipboard) _ffree(Clipboard);
    Clipboard = (char FAR *)_fmalloc(hi - lo);
    if (!Clipboard) { ClipLen = 0; return; }
    _fmemcpy(Clipboard, n->Buf + lo, hi - lo);
    ClipLen = hi - lo;
}

static BOOL Load(WIN *w, const char *Path)
{
    NOTEPAD FAR *n = N(w);
    FILE *f = fopen(Path, "rb");
    static char buf[1024];
    unsigned k;
    if (!f) { MessageBox(w, "Notepad", "Notepad can't open this file.", ICO_ERROR, MB_OK); return FALSE; }
    n->Len = 0;
    while ((k = (unsigned)fread(buf, 1, sizeof(buf), f)) > 0) {
        unsigned i;
        for (i = 0; i < k && n->Len < NPMAX; i++) if (buf[i] != '\r' && buf[i] != 0x1A) n->Buf[n->Len++] = buf[i];
        if (n->Len >= NPMAX) { MessageBox(w, "Notepad", "This file is too large for Notepad. Only the first 32 KB is shown.", ICO_WARN, MB_OK); break; }
    }
    fclose(f);
    n->Caret = n->Anchor = 0; n->Top = n->Left = 0; n->Dirty = FALSE;
    _fstrncpy(n->Path, Path, 95);
    SetTitle(w);
    Invalidate(w->Client);
    return TRUE;
}

static BOOL Save(WIN *w, BOOL As)
{
    NOTEPAD FAR *n = N(w);
    char path[96];
    FILE *f;
    unsigned i;
    _fstrcpy(path, n->Path);
    if (As || !path[0]) {
        if (!path[0]) sprintf(path, "%s\\UNTITLED.TXT", MyDocs);
        if (!FileDialog(w, TRUE, "Save As", "*.TXT", path)) return FALSE;
    }
    f = fopen(path, "wb");
    if (!f) { MessageBox(w, "Notepad", "The file couldn't be saved. The disk may be full or write-protected.", ICO_ERROR, MB_OK); return FALSE; }
    for (i = 0; i < n->Len; i++) { if (n->Buf[i] == '\n') fputc('\r', f); fputc(n->Buf[i], f); }
    fclose(f);
    _fstrcpy(n->Path, path);
    n->Dirty = FALSE;
    SetTitle(w);
    RecentAdd(path);
    return TRUE;
}

/* "Do you want to save the changes?": FALSE if the person cancelled */
static BOOL AskSave(WIN *w)
{
    NOTEPAD FAR *n = N(w);
    char m[140], p[96];
    int r;
    if (!n->Dirty) return TRUE;
    _fstrcpy(p, n->Path);
    sprintf(m, "The text in the %s file has changed.\n\nDo you want to save the changes?", p[0] ? (strrchr(p, '\\') ? strrchr(p, '\\') + 1 : p) : "Untitled");
    r = MessageBox(w, "Notepad", m, ICO_WARN, MB_YESNOCANCEL);
    if (r == ID_CANCEL) return FALSE;
    if (r == ID_YES) return Save(w, FALSE);
    return TRUE;
}

static void FindNext(WIN *w)
{
    NOTEPAD FAR *n = N(w);
    char f[64];
    unsigned i, k;
    _fstrcpy(f, n->Find);
    k = (unsigned)strlen(f);
    if (!k) return;
    for (i = n->Caret; i + k <= n->Len; i++) {
        unsigned j;
        for (j = 0; j < k && toupper((BYTE)n->Buf[i + j]) == toupper((BYTE)f[j]); j++) ;
        if (j == k) { n->Anchor = i; n->Caret = i + k; Visible(w); Invalidate(w->Client); return; }
    }
    {
        char m[100];
        sprintf(m, "Cannot find \"%s\"", f);
        MessageBox(w, "Notepad", m, ICO_INFO, MB_OK);
    }
}

static void NpCommand(WIN *w, int Id)
{
    NOTEPAD FAR *n = N(w);
    char path[96];
    switch (Id) {
    case NP_NEW: if (AskSave(w)) { n->Len = n->Caret = n->Anchor = 0; n->Top = n->Left = 0; n->Path[0] = 0; n->Dirty = FALSE; SetTitle(w); Invalidate(w->Client); } break;
    case NP_OPEN:
        if (!AskSave(w)) break;
        _fstrcpy(path, n->Path);
        if (!path[0]) sprintf(path, "%s\\", MyDocs);
        if (FileDialog(w, FALSE, "Open", "*.TXT", path)) { Load(w, path); RecentAdd(path); }
        break;
    case NP_SAVE: Save(w, FALSE); break;
    case NP_SAVEAS: Save(w, TRUE); break;
    case NP_EXIT: WinClose(w); break;
    case NP_CUT: CopySel(w); DelSel(w); Changed(w); break;
    case NP_COPY: CopySel(w); break;
    case NP_PASTE: if (Clipboard && ClipLen) { Insert(w, Clipboard, ClipLen); Changed(w); } break;
    case NP_DEL: if (n->Anchor != n->Caret) { DelSel(w); Changed(w); } break;
    case NP_SELALL: n->Anchor = 0; n->Caret = n->Len; Invalidate(w->Client); break;
    case NP_TIME: {
        struct dosdate_t d;
        struct dostime_t t;
        char s[32];
        int h;
        _dos_getdate(&d); _dos_gettime(&t);
        h = t.hour % 12;
        sprintf(s, "%d:%02d %s %d/%d/%d", h ? h : 12, t.minute, t.hour < 12 ? "AM" : "PM", d.month, d.day, d.year);
        Insert(w, (char FAR *)s, (unsigned)strlen(s));
        Changed(w);
        break; }
    case NP_WRAP: n->Wrap = !n->Wrap; NpEdit[8].Flags = n->Wrap ? MF_CHECK : 0; n->Top = 0; Visible(w); Invalidate(w->Client); break;
    case NP_FIND: {
        char f[64];
        _fstrcpy(f, n->Find);
        if (InputBox(w, "Find", "Find what:", f, sizeof(f))) { _fstrcpy(n->Find, f); FindNext(w); }
        break; }
    case NP_NEXT: if (n->Find[0]) FindNext(w); else NpCommand(w, NP_FIND); break;
    case NP_ABOUT: OpenAbout(w, "Notepad", ICO_NOTEPAD); break;
    case NP_HELP: OpenHelp(); break;
    }
}

static unsigned At(WIN *w, int x, int y)
{
    NOTEPAD FAR *n = N(w);
    RECT a = TextArea(w);
    int row = (y + w->Client.y - a.y) / LineH(), col = (x + w->Client.x - a.x - 2 + CharW() / 2) / CharW();
    unsigned s, e;
    if (row < 0) row = 0;
    s = LineStart(w, n->Top + row);
    e = LineEnd(w, s);
    if (col < 0) col = 0;
    return MIN(s + n->Left + (unsigned)col, e);
}

static void NpMouse(WIN *w, int Ev, int x, int y)
{
    NOTEPAD FAR *n = N(w);
    if (x >= w->Client.w - 16) {
        if (Ev == M_DOWN || Ev == M_DBL) {
            RECT sb = MkRect(w->Client.x + w->Client.w - 16, w->Client.y, 16, w->Client.h);
            int h = ScrollbarHit(sb, TRUE, x + w->Client.x, y + w->Client.y, n->Top, LineCount(w), Rows(w)), max = MAX(LineCount(w) - Rows(w), 0);
            if (h == -1) n->Top--; else if (h == 1) n->Top++; else if (h == -2) n->Top -= Rows(w); else if (h == 2) n->Top += Rows(w);
            if (n->Top > max) n->Top = max;
            if (n->Top < 0) n->Top = 0;
            Invalidate(w->Client);
        }
        return;
    }
    if (Ev == M_MOVE) { CursorSet(CUR_IBEAM); return; }
    if (Ev == M_DOWN) { n->Caret = n->Anchor = At(w, x, y); if (KeyShift() & SHIFT_ANY) n->Anchor = n->Anchor; Invalidate(w->Client); }
    if (Ev == M_DRAG) { unsigned c = At(w, x, y); if (c != n->Caret) { n->Caret = c; Visible(w); Invalidate(w->Client); } }
    if (Ev == M_DBL) {      /* a word */
        unsigned a = At(w, x, y), b = a;
        while (a > 0 && isalnum((BYTE)n->Buf[a - 1])) a--;
        while (b < n->Len && isalnum((BYTE)n->Buf[b])) b++;
        n->Anchor = a; n->Caret = b;
        Invalidate(w->Client);
    }
    if (Ev == M_RDOWN) PopupMenu(w, NpEdit, MouseX, MouseY, 0);
}

static BOOL NpKey(WIN *w, int k)
{
    NOTEPAD FAR *n = N(w);
    BYTE ch = (BYTE)(k & 0xFF);
    BOOL shift = (KeyShift() & SHIFT_ANY) != 0, ctrl = (KeyShift() & SHIFT_CTRL) != 0, moved = TRUE;
    unsigned s, c = n->Caret;
    int line = LineOf(w, c, &s), col = (int)(c - s);
    switch (k) {
    case K_LEFT: if (c > 0) c--; break;
    case K_RIGHT: if (c < n->Len) c++; break;
    case K_HOME: c = ctrl ? 0 : s; break;
    case K_END: c = ctrl ? n->Len : LineEnd(w, s); break;
    case 0x7700: c = 0; break;                  /* Ctrl+Home */
    case 0x7500: c = n->Len; break;             /* Ctrl+End */
    case K_UP: case K_DOWN: case K_PGUP: case K_PGDN: {
        int to = line + (k == K_UP ? -1 : k == K_DOWN ? 1 : k == K_PGUP ? -Rows(w) : Rows(w)), last = LineCount(w) - 1;
        unsigned ls;
        if (to < 0) to = 0;
        if (to > last) to = last;
        ls = LineStart(w, to);
        c = MIN(ls + (unsigned)col, LineEnd(w, ls));
        if (k == K_PGUP || k == K_PGDN) { n->Top += to - line; if (n->Top < 0) n->Top = 0; }
        break; }
    default: moved = FALSE;
    }
    if (moved) {
        int top = n->Top, left = n->Left, la = LineOf(w, n->Anchor, NULL), lb;
        if (k == K_PGUP || k == K_PGDN) top = -1;      /* (it scrolled itself above) */
        n->Caret = c;
        if (!shift) n->Anchor = c;
        Visible(w);
        lb = LineOf(w, c, NULL);         /* (the new anchor is the caret, or the old anchor) */
        Refresh(w, top, left, MIN(MIN(la, line), lb), MAX(MAX(la, line), lb), FALSE);
        return TRUE;
    }
    if (k == K_F5) { NpCommand(w, NP_TIME); return TRUE; }
    if (k == 0x3D00) { NpCommand(w, NP_NEXT); return TRUE; }        /* F3 */
    if (ch == 3) { NpCommand(w, NP_COPY); return TRUE; }
    if (ch == 24) { NpCommand(w, NP_CUT); return TRUE; }
    if (ch == 22) { NpCommand(w, NP_PASTE); return TRUE; }
    if (ch == 1) { NpCommand(w, NP_SELALL); return TRUE; }
    if (ch == 19) { NpCommand(w, NP_SAVE); return TRUE; }          /* Ctrl+S */
    {   /* an edit: within one line (a letter typed or rubbed out, no word wrap), just that line */
        int top = n->Top, left = n->Left, from = LineOf(w, MIN(n->Anchor, n->Caret), NULL);
        BOOL one = !n->Wrap && n->Anchor == n->Caret, done = TRUE;
        if (k == K_BACK) {
            if (n->Anchor != n->Caret) DelSel(w);
            else if (n->Caret > 0) { one = one && n->Buf[n->Caret - 1] != '\n'; from = LineOf(w, n->Caret - 1, NULL); n->Anchor = n->Caret - 1; DelSel(w); }
        } else if (k == K_DEL) {
            if (n->Anchor != n->Caret) DelSel(w);
            else if (n->Caret < n->Len) { one = one && n->Buf[n->Caret] != '\n'; n->Anchor = n->Caret + 1; DelSel(w); }
        } else if (k == K_ENTER) { Insert(w, (char FAR *)"\n", 1); one = FALSE; }
        else if (k == K_TAB) { char t = '\t'; Insert(w, (char FAR *)&t, 1); }
        else if (ch >= 32 && ch != 127) { char t = (char)ch; Insert(w, (char FAR *)&t, 1); }
        else done = FALSE;
        if (done) {
            if (!n->Dirty) n->Dirty = TRUE;
            Visible(w);
            Refresh(w, top, left, from, LineOf(w, n->Caret, NULL), !one);
            return TRUE;
        }
    }
    return FALSE;
}

static BOOL NpClose(WIN *w) { return AskSave(w); }
static void NpDestroy(WIN *w) { _ffree(N(w)->Buf); _ffree(w->Data); }

void OpenNotepad(const char *Path)
{
    static int cascade;
    WIN *w = WinCreate("Notepad", ICO_NOTEPAD, 90 + cascade * 20, 40 + cascade * 20, 460, 320, WS_NORMAL);
    NOTEPAD FAR *n;
    cascade = (cascade + 1) % 5;
    if (!w) return;
    n = (NOTEPAD FAR *)_fmalloc(sizeof(NOTEPAD));
    if (n) { _fmemset(n, 0, sizeof(NOTEPAD)); n->Buf = (char FAR *)_fmalloc(NPMAX + 16); }
    if (!n || !n->Buf) { if (n) _ffree(n); free(w); MessageBox(NULL, "Notepad", "There isn't enough memory to start Notepad.", ICO_ERROR, MB_OK); return; }
    w->Data = n;
    w->Menu = NpMenu;
    w->Paint = NpPaint; w->Mouse = NpMouse; w->Key = NpKey; w->Command = NpCommand; w->Close = NpClose; w->Destroy = NpDestroy;
    w->Resized = InvalidateWin;
    WinLayout(w);
    SetTitle(w);
    if (Path) Load(w, Path);
    WinShow(w);
}
