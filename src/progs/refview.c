/*
 * refview.c - the reading part of Apex Shelves and Apex Encyclopedia: a book of entries in one text
 * file beside the program -
 *
 *     #A GROUP (a book, a subject)
 *     @Title|PICTURE|See also;See also         an entry; its text follows, up to the next @ or #
 *     A paragraph runs on until a blank line.
 *     ## A heading
 *     * a point in a list
 *
 * - its index read once (each entry's title, group and where its text starts), the text read when it's
 * shown; and a view that draws an entry: its title, its picture, its paragraphs wrapped to the width,
 * scrolled, and its "see also" links.
 */
#include "progs/xapp.h"
#include "progs/refview.h"
#include <ctype.h>

BOOL RefOpen(REFDB *db, const char *File)
{
    FILE *f;
    char line[300];
    long off = 0;
    int cur = -1;
    memset(db, 0, sizeof(*db));
    sprintf(db->Path, "%s\\%s", AppDir, File);
    if ((f = fopen(db->Path, "rb")) == NULL) return FALSE;
    db->E = (REFENT FAR *)_fmalloc(sizeof(REFENT) * REF_MAX);
    if (!db->E) { fclose(f); return FALSE; }
    while (fgets(line, sizeof(line), f)) {
        long here = off;
        off += strlen(line);
        if (line[0] == '#' && line[1] != '#' && db->NGroups < REF_GROUPS) {
            line[strcspn(line, "\r\n")] = 0;
            strncpy(db->Groups[db->NGroups], line + 1 + (line[1] == ' '), sizeof(db->Groups[0]) - 1);
            db->NGroups++;
            if (cur >= 0) { db->E[cur].Len = (WORD)MIN(65000L, here - db->E[cur].Off); cur = -1; }
        } else if (line[0] == '@' && db->N < REF_MAX) {
            REFENT e;
            char *p = line + 1, *bar;
            line[strcspn(line, "\r\n")] = 0;
            memset(&e, 0, sizeof(e));
            if (cur >= 0) db->E[cur].Len = (WORD)MIN(65000L, here - db->E[cur].Off);
            bar = strchr(p, '|'); if (bar) *bar = 0;
            strncpy(e.Title, p, sizeof(e.Title) - 1);
            if (bar) {
                p = bar + 1; bar = strchr(p, '|'); if (bar) *bar = 0;
                strncpy(e.Pic, p, sizeof(e.Pic) - 1);
                if (bar) strncpy(e.See, bar + 1, sizeof(e.See) - 1);
            }
            e.Group = (BYTE)MAX(0, db->NGroups - 1);
            e.Off = off;
            cur = db->N;
            _fmemcpy(&db->E[db->N++], &e, sizeof(e));
        }
    }
    if (cur >= 0) db->E[cur].Len = (WORD)MIN(65000L, off - db->E[cur].Off);
    fclose(f);
    return db->N > 0;
}

void RefClose(REFDB *db) { if (db->E) _ffree(db->E); db->E = NULL; db->N = 0; }

int RefFind(REFDB *db, const char *Title)
{
    int i;
    for (i = 0; i < db->N; i++) { char t[40]; _fstrcpy(t, db->E[i].Title); if (!stricmp(t, Title)) return i; }
    return -1;
}

char FAR *RefText(REFDB *db, int i)
{
    FILE *f;
    char FAR *t;
    unsigned n;
    if (i < 0 || i >= db->N || (f = fopen(db->Path, "rb")) == NULL) return NULL;
    n = MIN(db->E[i].Len, 16000);
    if ((t = (char FAR *)_fmalloc(n + 1)) == NULL) { fclose(f); return NULL; }
    fseek(f, db->E[i].Off, SEEK_SET);
    {
        static char buf[512];
        unsigned got = 0;
        while (got < n) {
            unsigned k = fread(buf, 1, MIN(sizeof(buf), n - got), f);
            if (!k) break;
            _fmemcpy(t + got, buf, k); got += k;
        }
        n = got;
    }
    fclose(f);
    t[n] = 0;
    { unsigned a, b; for (a = b = 0; a < n; a++) if (t[a] != '\r') t[b++] = t[a]; t[b] = 0; }     /* (no CRs) */
    return t;
}

/* does the entry's text have the word in it (any case)? - a search of the whole book */
BOOL RefTextHas(REFDB *db, int i, const char *Word)
{
    char FAR *t = RefText(db, i);
    char w[40];
    BOOL yes = FALSE;
    unsigned k, n;
    if (!t) return FALSE;
    strncpy(w, Word, 39); w[39] = 0; strlwr(w);
    n = strlen(w);
    for (k = 0; t[k] && !yes; k++) {
        unsigned j;
        for (j = 0; j < n && tolower((BYTE)t[k + j]) == w[j]; j++) {}
        if (j == n) yes = TRUE;
    }
    _ffree(t);
    return yes;
}

/* ------------------------------------------------------------------ the view */
void RefViewShow(REFVIEW *v, int i)
{
    if (v->Text) _ffree(v->Text);
    v->Text = NULL;
    AppFreePic(&v->Pic);
    v->Cur = i; v->Scroll = 0; v->Height = 0;
    if (i < 0) return;
    v->Text = RefText(v->Db, i);
    if (v->Db->E[i].Pic[0]) { char p[16]; _fstrcpy(p, v->Db->E[i].Pic); strcat(p, ".PIC"); AppLoadPic(p, &v->Pic); }
}

void RefViewFree(REFVIEW *v) { RefViewShow(v, -1); }

/* the entry drawn in r (or, Draw FALSE, only measured): its height */
static int Lay(REFVIEW *v, RECT r, BOOL Draw)
{
    int y = r.y - v->Scroll, x = r.x + 12, w = r.w - 24;
    char t[40], line[600];
    REFENT FAR *e;
    const char FAR *p;
    v->NLinks = 0;
    if (v->Cur < 0 || !v->Text) return 0;
    e = &v->Db->E[v->Cur];
    _fstrcpy(t, e->Title);
    if (Draw) DrawText(FontBig.Bits ? &FontBig : &FontBold, x, y + 8, t, CUBE(0, 1, 3));
    y += 8 + (FontBig.Bits ? FontBig.Height : FontBold.Height) + 2;
    if (Draw) { DrawText(&FontUi, x, y, v->Db->Groups[e->Group], C_GREY); HLine(x, y + FontUi.Height + 3, w, CUBE(3, 3, 4)); }
    y += FontUi.Height + 10;
    if (v->Pic.Bits) {
        int px = x + (w - v->Pic.W) / 2;
        if (Draw) { DrawPic(&v->Pic, px, y); FrameRect(px - 1, y - 1, v->Pic.W + 2, v->Pic.H + 2, C_GREY); }
        y += v->Pic.H + 12;
    }
    /* the paragraphs */
    p = v->Text;
    while (*p) {
        int n = 0;
        const FONT *f = &FontUi;
        int ix = 0;
        BYTE col = C_BLACK;
        while (*p == '\n') p++;
        if (!*p) break;
        while (*p && *p != '\n' && n < (int)sizeof(line) - 2) line[n++] = *p++;      /* (a line: a paragraph) */
        line[n] = 0;
        if (*p == '\n') p++;
        if (line[0] == '#' && line[1] == '#') { memmove(line, line + 3, strlen(line + 2)); f = &FontBold; col = CUBE(0, 1, 3); y += 4; }
        else if (line[0] == '*' && line[1] == ' ') { line[0] = ' '; ix = 14; if (Draw) FillRect(x + 4, y + f->Height / 2 - 1, 4, 4, CUBE(0, 2, 4)); }
        {
            RECT pr = MkRect(x + ix, y, w - ix, 4000);
            int h = DrawTextWrap(f, pr, line + (ix ? 2 : 0), col, Draw && y < r.y + r.h && y + 600 > r.y);
            y += h + (ix ? 2 : *p == '\n' || !*p ? 8 : 3);        /* (more room before a blank line) */
        }
    }
    /* see also */
    if (e->See[0]) {
        char see[64], *s, *nx;
        _fstrcpy(see, e->See);
        y += 4;
        if (Draw) DrawText(&FontBold, x, y, "See also:", C_BLACK);
        y += FontBold.Height + 4;
        for (s = see; s && *s && v->NLinks < 6; s = nx) {
            int tw;
            nx = strchr(s, ';'); if (nx) *nx++ = 0;
            tw = TextWidth(&FontUi, s);
            if (Draw) { DrawText(&FontUi, x + 14, y, s, C_BLUE); HLine(x + 14, y + FontUi.Height, tw, C_BLUE); }
            v->Links[v->NLinks] = MkRect(x + 14, y + v->Scroll, tw, FontUi.Height + 2);     /* (kept unscrolled) */
            strncpy(v->LinkT[v->NLinks], s, 39); v->LinkT[v->NLinks][39] = 0;
            v->NLinks++;
            y += FontUi.Height + 4;
        }
    }
    return y + v->Scroll - r.y + 16;
}

void RefViewPaint(REFVIEW *v, RECT r)
{
    RECT keep = Clip, c, sb = MkRect(r.x + r.w - 18, r.y + 2, 16, r.h - 4), in = MkRect(r.x + 2, r.y + 2, r.w - 22, r.h - 4);
    DrawSunken(r, C_WHITE);
    if (!v->Height && v->Cur >= 0) v->Height = Lay(v, in, FALSE);
    if (v->Scroll > v->Height - in.h) v->Scroll = MAX(0, v->Height - in.h);
    if (RectAnd(&c, &keep, &in)) { SetClip(c); Lay(v, in, TRUE); SetClip(keep); }
    DrawScrollbar(sb, TRUE, v->Scroll, MAX(v->Height, 1), in.h);
    v->View = in;
}

/* a click in the view: the scroll bar, or a link (its title in Out); TRUE if it was a link */
BOOL RefViewClick(REFVIEW *v, RECT r, int sx, int sy, char *Out)
{
    RECT sb = MkRect(r.x + r.w - 18, r.y + 2, 16, r.h - 4);
    int i, page = r.h - 24;
    if (RectHit(&sb, sx, sy)) {
        int h = ScrollbarHit(sb, TRUE, sx, sy, v->Scroll, MAX(v->Height, 1), r.h - 4);
        if (h == -1) v->Scroll -= 20; else if (h == 1) v->Scroll += 20; else if (h == -2) v->Scroll -= page; else if (h == 2) v->Scroll += page;
        else if (h == 3) v->Scroll = (int)((long)(sy - sb.y) * v->Height / MAX(1, sb.h));
        if (v->Scroll < 0) v->Scroll = 0;
        return FALSE;
    }
    for (i = 0; i < v->NLinks; i++) {
        RECT l = v->Links[i];
        l.y -= v->Scroll;
        if (RectHit(&l, sx, sy)) { strcpy(Out, v->LinkT[i]); return TRUE; }
    }
    return FALSE;
}

BOOL RefViewKey(REFVIEW *v, int k, int Page)
{
    if (k == K_DOWN) v->Scroll += 20;
    else if (k == K_UP) v->Scroll -= 20;
    else if (k == K_PGDN || (k & 0xFF) == ' ') v->Scroll += Page;
    else if (k == K_PGUP) v->Scroll -= Page;
    else if (k == K_HOME) v->Scroll = 0;
    else if (k == K_END) v->Scroll = v->Height;
    else return FALSE;
    if (v->Scroll < 0) v->Scroll = 0;
    return TRUE;
}
