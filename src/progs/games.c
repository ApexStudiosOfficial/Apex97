/*
 * games.c - Apex Entertainment Pack: five games for a quiet moment.
 *
 *   Patience      the card game for one: build the four suits up from the aces
 *   Tile Garden   pairs of matching tiles taken off a two-storey heap, the free ones only
 *   Flip Side     black and white discs on a green board, against the computer
 *   Waterworks    turn the pipes until the water runs from the tap to the drain
 *   Switchboard   a lamp turns itself and its neighbours over: put them all out
 *
 * Every picture is drawn here (the cards, the tiles), all Apex Studios' own.
 */
#include "progs/xapp.h"

static WIN *GameWin(const char *Title, int Icon, int cw, int ch, MENU *Menu)
{
    int x = (ScreenW - cw) / 2, y = (WorkArea.h - ch) / 2 - 20;
    WIN *w = WinCreate(Title, Icon, MAX(0, x), MAX(0, y), 2 * FRAME + cw, 2 * FRAME + CAPTION + (Menu ? MENUH : 0) + ch, WS_CAPTION | WS_MINBOX | WS_CLOSEBOX);
    if (!w) return NULL;
    w->Menu = Menu;
    WinLayout(w);
    return w;
}
static void Status(WIN *w, const char *s)
{
    RECT c = w->Client;
    FillRect(c.x, c.y + c.h - 20, c.w, 20, Sc.Face);
    HLine(c.x, c.y + c.h - 20, c.w, Sc.Shadow); HLine(c.x, c.y + c.h - 19, c.w, Sc.Light);
    DrawText(&FontUi, c.x + 8, c.y + c.h - 16, s, C_BLACK);
}

/* the little pictures drawn from rows of dots: a suit, scaled up */
static const char *SuitDots[4][9] = {
    { "....#....", "...###...", "..#####..", ".#######.", "#########", "#########", ".##.#.##.", "....#....", "...###..." },     /* spades */
    { ".##...##.", "####.####", "#########", "#########", ".#######.", "..#####..", "...###...", "....#....", "........." },     /* hearts */
    { "....#....", "...###...", "..#####..", ".#######.", "#########", ".#######.", "..#####..", "...###...", "....#...." },     /* diamonds */
    { "...###...", "..#####..", "...###...", ".##.#.##.", "#########", ".##.#.##.", "....#....", "...###...", "........." } };   /* clubs */
static void DrawDots(const char **Rows, int n, int x, int y, int Scale, BYTE c)
{
    int i, j;
    for (j = 0; j < n; j++) for (i = 0; Rows[j][i]; i++) if (Rows[j][i] == '#') FillRect(x + i * Scale, y + j * Scale, Scale, Scale, c);
}

/* ======================================================================== Patience */
#define CW 58
#define CH 80
#define PGAP 66
enum { P_STOCK, P_WASTE, P_F0, P_T0 = 6, NPILES = 13 };
typedef struct { signed char C[NPILES][24]; signed char N[NPILES], Down[NPILES]; int Moves; } PSTATE;
static PSTATE Ps, PsUndo;
static BOOL PsCanUndo;
static WIN *PatWin;
static int SelPile = -1, SelIdx;
static const char *RankText[] = { "A", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K" };
#define SUIT(c) ((c) / 13)
#define RANK(c) ((c) % 13)
#define RED(c) (SUIT(c) == 1 || SUIT(c) == 2)

static void CardBack(int x, int y)
{
    int i;
    FillRect(x + 1, y + 1, CW - 2, CH - 2, C_WHITE);
    FrameRect(x, y, CW, CH, C_BLACK);
    FillRect(x + 2, y + 2, CW - 4, CH - 4, CUBE(0, 1, 4));
    for (i = 0; i < CW - 8 + CH - 8; i += 6) {      /* a lattice */
        Line(x + 4 + MAX(0, i - (CH - 9)), y + 4 + MIN(i, CH - 9), x + 4 + MIN(i, CW - 9), y + 4 + MAX(0, i - (CW - 9)), CUBE(1, 3, 5));
        Line(x + 4 + MAX(0, i - (CH - 9)), y + CH - 5 - MIN(i, CH - 9), x + 4 + MIN(i, CW - 9), y + CH - 5 - MAX(0, i - (CW - 9)), CUBE(1, 3, 5));
    }
    FrameRect(x + 4, y + 4, CW - 8, CH - 8, C_WHITE);
}
static void CardFace(int x, int y, int c, BOOL Sel)
{
    BYTE col = RED(c) ? CUBE(5, 0, 0) : C_BLACK;
    FillRect(x + 1, y + 1, CW - 2, CH - 2, Sel ? CUBE(4, 4, 5) : C_WHITE);
    FrameRect(x, y, CW, CH, Sel ? C_BLUE : C_BLACK);
    if (Sel) FrameRect(x + 1, y + 1, CW - 2, CH - 2, C_BLUE);
    DrawText(&FontBold, x + 4, y + 3, RankText[RANK(c)], col);
    DrawDots(SuitDots[SUIT(c)], 9, x + 4, y + 18, 1, col);
    if (RANK(c) >= 10) {    /* the court cards: a crown over the big suit */
        FillRect(x + 20, y + 26, 20, 4, CUBE(5, 4, 0));
        FillRect(x + 20, y + 21, 3, 5, CUBE(5, 4, 0)); FillRect(x + 28, y + 19, 3, 7, CUBE(5, 4, 0)); FillRect(x + 37, y + 21, 3, 5, CUBE(5, 4, 0));
        DrawText(&FontBold, x + CW - 12, y + CH - 18, RankText[RANK(c)], col);
        DrawDots(SuitDots[SUIT(c)], 9, x + 16, y + 34, 3, col);
    } else DrawDots(SuitDots[SUIT(c)], 9, x + 16, y + 30, 3, col);
}
static void Slot(int x, int y) { FrameRect(x, y, CW, CH, CUBE(0, 2, 0)); FrameRect(x + 1, y + 1, CW - 2, CH - 2, CUBE(0, 3, 0)); }

static int PileX(int p) { return 8 + (p == P_STOCK ? 0 : p == P_WASTE ? 1 : p < P_T0 ? p + 1 : p - P_T0) * PGAP; }
static int PileY(int p) { return p < P_T0 ? 8 : 100; }
/* a tableau pile's fan: face-down cards 5 apart, face-up ones as far apart as the room allows (up to 18) */
static void Fan(WIN *w, int p, int *dn, int *up)
{
    int n = Ps.N[p], d = Ps.Down[p], room = w->Client.h - 20 - 6 - PileY(p) - CH - d * 5;
    *dn = 5;
    *up = n - d > 1 ? MIN(18, MAX(6, room / (n - d - 1))) : 18;
}
static int CardY(WIN *w, int p, int i) { int dn, up; Fan(w, p, &dn, &up); return PileY(p) + MIN(i, Ps.Down[p]) * dn + MAX(0, i - Ps.Down[p]) * up; }

void PatPaint(WIN *w)
{
    RECT c = w->Client;
    int p, i;
    char s[80];
    FillRect(c.x, c.y, c.w, c.h - 20, CUBE(0, 3, 1));
    for (p = 0; p < NPILES; p++) {
        int x = c.x + PileX(p), y = c.y + PileY(p), n = Ps.N[p];
        if (p == P_WASTE + 0 && 0) continue;
        if (!n) { Slot(x, y); if (p == P_STOCK) { Ellipse(x + 17, y + 28, 24, 24, CUBE(0, 5, 1), FALSE); } continue; }
        if (p == P_STOCK) { CardBack(x, y); if (n > 8) CardBack(x + 2, y - 2); continue; }
        if (p < P_T0) { CardFace(x, y, Ps.C[p][n - 1], SelPile == p); continue; }
        for (i = 0; i < n; i++) {
            int yy = c.y + CardY(w, p, i);
            if (i < Ps.Down[p]) CardBack(x, yy); else CardFace(x, yy, Ps.C[p][i], SelPile == p && i >= SelIdx);
        }
    }
    sprintf(s, "Moves: %d     Click a card, then where it goes; double-click sends it up to its suit.", Ps.Moves);
    Status(w, s);
}

static void PatDeal(void)
{
    int deck[52], i, j, p, k = 0;
    for (i = 0; i < 52; i++) deck[i] = i;
    for (i = 51; i > 0; i--) { j = Rand(i + 1); p = deck[i]; deck[i] = deck[j]; deck[j] = p; }
    memset(&Ps, 0, sizeof(Ps));
    for (p = 0; p < 7; p++) {
        for (i = 0; i <= p; i++) Ps.C[P_T0 + p][i] = (signed char)deck[k++];
        Ps.N[P_T0 + p] = (signed char)(p + 1); Ps.Down[P_T0 + p] = (signed char)p;
    }
    for (i = 0; k < 52; i++) Ps.C[P_STOCK][i] = (signed char)deck[k++];
    Ps.N[P_STOCK] = (signed char)i;
    SelPile = -1; PsCanUndo = FALSE;
}

static BOOL CanPut(int c, int p)
{
    int n = Ps.N[p], top = n ? Ps.C[p][n - 1] : -1;
    if (p >= P_F0 && p < P_T0) return n ? SUIT(top) == SUIT(c) && RANK(c) == RANK(top) + 1 : RANK(c) == 0;
    if (p >= P_T0) return n ? (n > Ps.Down[p] && RED(c) != RED(top) && RANK(c) == RANK(top) - 1) : RANK(c) == 12;
    return FALSE;
}
static BOOL PatMove(int from, int idx, int to)
{
    int k, cnt = Ps.N[from] - idx;
    if (from == to || cnt <= 0) return FALSE;
    if (to >= P_F0 && to < P_T0 && cnt != 1) return FALSE;
    if (!CanPut(Ps.C[from][idx], to)) return FALSE;
    PsUndo = Ps; PsCanUndo = TRUE;
    for (k = 0; k < cnt; k++) Ps.C[to][Ps.N[to]++] = Ps.C[from][idx + k];
    Ps.N[from] = (signed char)idx;
    if (from >= P_T0 && Ps.Down[from] >= Ps.N[from] && Ps.N[from]) Ps.Down[from] = (signed char)(Ps.N[from] - 1);   /* the one under turns over */
    Ps.Moves++;
    return TRUE;
}
static void PatWon(WIN *w)
{
    int p;
    for (p = P_F0; p < P_T0; p++) if (Ps.N[p] != 13) return;
    InvalidateWin(w); Flush();
    SoundPlay(SND_START);
    if (MessageBox(w, "Patience", "You've done it: every suit is home!\n\nDeal again?", ICO_G_PATIENCE, MB_YESNO) == ID_YES) { PatDeal(); InvalidateWin(w); }
}
/* the pile (and card in it) at a point */
static int PatHit(WIN *w, int x, int y, int *Idx)
{
    int p, i;
    for (p = 0; p < NPILES; p++) {
        int px = PileX(p), py = PileY(p);
        if (x < px || x >= px + CW) continue;
        if (p < P_T0) { if (y >= py && y < py + CH) { *Idx = Ps.N[p] - 1; return p; } continue; }
        if (y < py) continue;
        for (i = Ps.N[p] - 1; i >= 0; i--) if (y >= CardY(w, p, i)) { if (y < CardY(w, p, i) + CH) { *Idx = i; return p; } break; }
        *Idx = -1; return p;            /* (below the pile: still the pile) */
    }
    return -1;
}
static BOOL ToFoundation(int p)
{
    int f;
    if (!Ps.N[p] || (p >= P_T0 && Ps.N[p] <= Ps.Down[p])) return FALSE;
    for (f = P_F0; f < P_T0; f++) if (PatMove(p, Ps.N[p] - 1, f)) return TRUE;
    return FALSE;
}
void PatMouse(WIN *w, int Ev, int x, int y)
{
    int idx = -1, p;
    if (Ev != M_DOWN && Ev != M_DBL) return;
    p = PatHit(w, x, y, &idx);
    if (p < 0) { if (SelPile >= 0) { SelPile = -1; InvalidateWin(w); } return; }
    if (p == P_STOCK) {
        PsUndo = Ps; PsCanUndo = TRUE;
        if (Ps.N[P_STOCK]) Ps.C[P_WASTE][Ps.N[P_WASTE]++] = Ps.C[P_STOCK][--Ps.N[P_STOCK]];
        else { while (Ps.N[P_WASTE]) Ps.C[P_STOCK][Ps.N[P_STOCK]++] = Ps.C[P_WASTE][--Ps.N[P_WASTE]]; }
        SelPile = -1; InvalidateWin(w); return;
    }
    if (Ev == M_DBL) {
        if (ToFoundation(p)) { SelPile = -1; InvalidateWin(w); PatWon(w); }
        return;
    }
    if (SelPile >= 0) {
        if (p != SelPile && PatMove(SelPile, SelIdx, p)) { SelPile = -1; InvalidateWin(w); PatWon(w); return; }
        if (p == SelPile && idx == SelIdx) { SelPile = -1; InvalidateWin(w); return; }
    }
    SelPile = -1;
    if (p >= P_T0 && idx >= 0 && idx < Ps.Down[p]) {
        if (idx == Ps.N[p] - 1) { PsUndo = Ps; PsCanUndo = TRUE; Ps.Down[p]--; }   /* a face-down card on top turns over */
    } else if (idx >= 0 && Ps.N[p] && (p >= P_T0 || idx == Ps.N[p] - 1)) { SelPile = p; SelIdx = idx; }
    InvalidateWin(w);
}

enum { G_NEW = 200, G_UNDO, G_CLOSE, G_HOW, G_ABOUT, G_HINT, G_SHUFFLE, G_LEVEL };
static MENUITEM PatGame[] = { { "&Deal\tF2", G_NEW, -1 }, { "&Undo\tCtrl+Z", G_UNDO, -1 }, { "-" }, { "&Close", G_CLOSE, -1 }, { NULL } };
static MENUITEM GameHelp[] = { { "&How to Play", G_HOW, -1 }, { "-" }, { "&About Apex Entertainment Pack", G_ABOUT, -1 }, { NULL } };
static MENU PatMenu[] = { { "&Game", PatGame }, { "&Help", GameHelp }, { NULL } };
void PatCommand(WIN *w, int Id)
{
    switch (Id) {
    case G_NEW: PatDeal(); InvalidateWin(w); break;
    case G_UNDO: if (PsCanUndo) { Ps = PsUndo; PsCanUndo = FALSE; SelPile = -1; InvalidateWin(w); } break;
    case G_CLOSE: WinClose(w); break;
    case G_HOW: MessageBox(w, "Patience", "Build each suit up, ace to king, on the four spaces at the top right.\n\n"
        "On the seven piles below, put a card on one a rank higher and of the other colour (a red 6 on a black 7); "
        "a run of cards moves together, and only a king goes in an empty pile.\n\n"
        "Click the pack at the top left to turn up a card. Click a card, then where you want it; double-click to send it up to its suit.", ICO_G_PATIENCE, MB_OK); break;
    case G_ABOUT: AppAbout(w); break;
    }
}
BOOL PatKey(WIN *w, int k)
{
    if (k == K_F2) { PatCommand(w, G_NEW); return TRUE; }
    if ((k & 0xFF) == 26) { PatCommand(w, G_UNDO); return TRUE; }
    return FALSE;
}
void PatDestroy(WIN *w) { (void)w; PatWin = NULL; }
static void OpenPatience(void)
{
    WIN *w;
    if (PatWin) { WinRestore(PatWin); WinActivate(PatWin); return; }
    w = GameWin("Patience", ICO_G_PATIENCE, 7 * PGAP + 8, MIN(WorkArea.h - 2 * FRAME - CAPTION - MENUH - 8, 430), PatMenu);
    if (!w) return;
    PatWin = w;
    w->Paint = PatPaint; w->Mouse = PatMouse; w->Command = PatCommand; w->Key = PatKey; w->Destroy = PatDestroy;
    PatDeal();
    WinShow(w);
}

/* ======================================================================== Tile Garden */
#define TW 34
#define TH 44
#define TD 4                    /* the depth of a tile's edge, each storey */
#define NTILE 72
typedef struct { signed char X, Y, Z; signed char Face; } TILE;     /* Face -1: gone */
static TILE Tile[NTILE], TileUndo[NTILE];
static int TSel = -1, TLeft, THintA = -1, THintB = -1, TUndoOk;
static WIN *TileWin;

static void TileLayout(void)
{
    int i = 0, x, y;
    for (y = 0; y < 6; y++) for (x = 0; x < 8; x++) { Tile[i].X = (signed char)x; Tile[i].Y = (signed char)y; Tile[i].Z = 0; i++; }
    for (y = 0; y < 4; y++) for (x = 0; x < 6; x++) { Tile[i].X = (signed char)(x + 1); Tile[i].Y = (signed char)(y + 1); Tile[i].Z = 1; i++; }
}
static BOOL Present(int x, int y, int z, const signed char *Gone)
{
    int i;
    for (i = 0; i < NTILE; i++) if (!Gone[i] && Tile[i].X == x && Tile[i].Y == y && Tile[i].Z == z) return TRUE;
    return FALSE;
}
static BOOL TileFree(int i, const signed char *Gone)
{
    TILE *t = &Tile[i];
    if (Present(t->X, t->Y, t->Z + 1, Gone)) return FALSE;
    return !Present(t->X - 1, t->Y, t->Z, Gone) || !Present(t->X + 1, t->Y, t->Z, Gone);
}
/* faces for the tiles still there, so that they can all come off: pairs are taken off two free places at a
   time (as a player would) and given the same face */
static BOOL TileFaces(void)
{
    signed char gone[NTILE];
    int faces[NTILE], nf = 0, i, tries;
    for (i = 0; i < NTILE; i++) gone[i] = Tile[i].Face < 0;
    for (i = 0; i < NTILE; i++) if (!gone[i]) faces[nf++] = Tile[i].Face;
    for (tries = 0; tries < 50; tries++) {
        signed char g[NTILE];
        int k, left = nf, fl[NTILE / 2], nfl = 0;
        memcpy(g, gone, sizeof(g));
        /* the faces as pairs, shuffled */
        {
            int f2[NTILE], n2 = nf, a, b;
            memcpy(f2, faces, sizeof(int) * nf);
            for (a = 0; a < n2; a++) for (b = a + 1; b < n2; b++) if (f2[a] == f2[b]) { fl[nfl++] = f2[a]; f2[b] = -99; f2[a] = -98; break; }
            for (a = nfl - 1; a > 0; a--) { b = Rand(a + 1); k = fl[a]; fl[a] = fl[b]; fl[b] = k; }
        }
        k = 0;
        while (left > 0) {
            int fr[NTILE], nfr = 0, a, b;
            for (i = 0; i < NTILE; i++) if (!g[i] && TileFree(i, g)) fr[nfr++] = i;
            if (nfr < 2) break;
            a = Rand(nfr); b = Rand(nfr - 1); if (b >= a) b++;
            Tile[fr[a]].Face = Tile[fr[b]].Face = (signed char)fl[k++];
            g[fr[a]] = g[fr[b]] = 1; left -= 2;
        }
        if (!left) return TRUE;
    }
    return FALSE;
}
static void TileNew(void)
{
    int i;
    TileLayout();
    for (i = 0; i < NTILE; i++) Tile[i].Face = (signed char)(i / 4);     /* 18 faces, four of each */
    TileFaces();
    TLeft = NTILE; TSel = THintA = THintB = -1; TUndoOk = 0;
}
static int TileSX(TILE *t) { return 14 + t->X * TW + t->Z * TD; }
static int TileSY(TILE *t) { return 14 + t->Y * TH - t->Z * TD; }

static void TileFace(int x, int y, int f)
{
    /* nine "pebbles" faces: 1 to 9 coloured dots; nine "reeds": 1 to 9 green stems */
    static const signed char pos[9][9][2] = {
        { {1, 1} }, { {0, 0}, {2, 2} }, { {0, 0}, {1, 1}, {2, 2} }, { {0, 0}, {2, 0}, {0, 2}, {2, 2} }, { {0, 0}, {2, 0}, {1, 1}, {0, 2}, {2, 2} },
        { {0, 0}, {2, 0}, {0, 1}, {2, 1}, {0, 2}, {2, 2} }, { {0, 0}, {2, 0}, {0, 1}, {1, 1}, {2, 1}, {0, 2}, {2, 2} },
        { {0, 0}, {1, 0}, {2, 0}, {0, 1}, {2, 1}, {0, 2}, {1, 2}, {2, 2} }, { {0, 0}, {1, 0}, {2, 0}, {0, 1}, {1, 1}, {2, 1}, {0, 2}, {1, 2}, {2, 2} } };
    int n = f % 9 + 1, k;
    if (f < 9) {
        static const BYTE cols[] = { CUBE(5, 0, 0), CUBE(0, 1, 5), CUBE(0, 3, 0) };
        for (k = 0; k < n; k++) {
            int cx = x + 6 + pos[n - 1][k][0] * 9, cy = y + 8 + pos[n - 1][k][1] * 11;
            Ellipse(cx, cy, 8, 8, cols[(k + f) % 3], TRUE); Ellipse(cx, cy, 8, 8, C_BLACK, FALSE);
        }
    } else {
        for (k = 0; k < n; k++) {
            int cx = x + 5 + (k % 5) * 5 + (n > 5 && k >= 5 ? 2 : 0), cy = y + 6 + (n > 5 ? (k / 5) * 15 : 6);
            FillRect(cx, cy, 3, 13, CUBE(0, 3, 0)); HLine(cx, cy + 6, 3, CUBE(0, 1, 0)); PutPixel(cx + 1, cy, CUBE(1, 5, 1));
        }
        if (f == 17) { Ellipse(x + 10, y + 26, 12, 10, CUBE(5, 1, 3), TRUE); }       /* (the nine: a flower at its foot) */
    }
}
void TilePaint(WIN *w)
{
    RECT c = w->Client;
    int z, i;
    char s[80];
    FillRect(c.x, c.y, c.w, c.h - 20, CUBE(0, 2, 2));
    for (z = 0; z < 2; z++)
        for (i = 0; i < NTILE; i++) {
            TILE *t = &Tile[i];
            int x, y;
            if (t->Face < 0 || t->Z != z) continue;
            x = c.x + TileSX(t); y = c.y + TileSY(t);
            FillRect(x - TD, y + TD, TW, TH, z ? CUBE(2, 1, 0) : CUBE(3, 2, 1));        /* the edge (darker for the storey above) */
            FillRect(x - TD + 1, y + TH - 1, TW - 2, TD, z ? CUBE(1, 1, 0) : CUBE(2, 1, 0));
            FillRect(x, y, TW - 1, TH - 1, i == TSel ? CUBE(5, 5, 2) : i == THintA || i == THintB ? CUBE(3, 5, 3) : z ? C_WHITE : CUBE(5, 5, 4));
            FrameRect(x, y, TW - 1, TH - 1, CUBE(2, 1, 0));
            HLine(x + 1, y + 1, TW - 3, C_WHITE); VLine(x + 1, y + 1, TH - 3, C_WHITE);
            TileFace(x, y, t->Face);
        }
    sprintf(s, "Tiles left: %d     Click two free tiles that match.", TLeft);
    Status(w, s);
}
static int TileAt(int x, int y)
{
    int z, i;
    for (z = 1; z >= 0; z--)
        for (i = NTILE - 1; i >= 0; i--) {
            TILE *t = &Tile[i];
            if (t->Face >= 0 && t->Z == z && x >= TileSX(t) && x < TileSX(t) + TW && y >= TileSY(t) && y < TileSY(t) + TH) return i;
        }
    return -1;
}
static void GoneOf(signed char *g) { int i; for (i = 0; i < NTILE; i++) g[i] = Tile[i].Face < 0; }
static BOOL TileFindPair(int *a, int *b)
{
    signed char g[NTILE];
    int i, j;
    GoneOf(g);
    for (i = 0; i < NTILE; i++) if (!g[i] && TileFree(i, g))
        for (j = i + 1; j < NTILE; j++) if (!g[j] && Tile[j].Face == Tile[i].Face && TileFree(j, g)) { *a = i; *b = j; return TRUE; }
    return FALSE;
}
void TileMouse(WIN *w, int Ev, int x, int y)
{
    int i;
    signed char g[NTILE];
    if (Ev != M_DOWN && Ev != M_DBL) return;
    i = TileAt(x, y);
    THintA = THintB = -1;
    if (i < 0) { TSel = -1; InvalidateWin(w); return; }
    GoneOf(g);
    if (!TileFree(i, g)) { SoundPlay(SND_DEFAULT); return; }
    if (TSel >= 0 && TSel != i && Tile[TSel].Face == Tile[i].Face) {
        memcpy(TileUndo, Tile, sizeof(Tile)); TUndoOk = 1;
        Tile[TSel].Face = Tile[i].Face = -1; TLeft -= 2; TSel = -1;
        InvalidateWin(w); Flush();
        if (!TLeft) {
            SoundPlay(SND_START);
            if (MessageBox(w, "Tile Garden", "The garden's clear - well done!\n\nPlay again?", ICO_G_TILES, MB_YESNO) == ID_YES) { TileNew(); InvalidateWin(w); }
        } else {
            int a, b;
            if (!TileFindPair(&a, &b) && MessageBox(w, "Tile Garden", "There are no more pairs to take.\n\nShuffle the tiles that are left?", ICO_G_TILES, MB_YESNO) == ID_YES) { TileFaces(); InvalidateWin(w); }
        }
        return;
    }
    TSel = TSel == i ? -1 : i;
    InvalidateWin(w);
}
static MENUITEM TileGame[] = { { "&New Game\tF2", G_NEW, -1 }, { "&Undo\tCtrl+Z", G_UNDO, -1 }, { "&Hint\tH", G_HINT, -1 }, { "&Shuffle", G_SHUFFLE, -1 }, { "-" }, { "&Close", G_CLOSE, -1 }, { NULL } };
static MENU TileMenu[] = { { "&Game", TileGame }, { "&Help", GameHelp }, { NULL } };
void TileCommand(WIN *w, int Id)
{
    int a, b;
    switch (Id) {
    case G_NEW: TileNew(); InvalidateWin(w); break;
    case G_UNDO: if (TUndoOk) { memcpy(Tile, TileUndo, sizeof(Tile)); TUndoOk = 0; TLeft += 2; TSel = -1; InvalidateWin(w); } break;
    case G_HINT: if (TileFindPair(&a, &b)) { THintA = a; THintB = b; TSel = -1; InvalidateWin(w); } else MessageBox(w, "Tile Garden", "No pairs are free: try Shuffle.", ICO_G_TILES, MB_OK); break;
    case G_SHUFFLE: TileFaces(); TSel = -1; InvalidateWin(w); break;
    case G_CLOSE: WinClose(w); break;
    case G_HOW: MessageBox(w, "Tile Garden", "Take the tiles off the garden in matching pairs.\n\n"
        "A tile is free when nothing is on top of it and it has no tile beside it on the left or on the right. "
        "Click two free tiles with the same face - the same number of pebbles, or of reeds - and they come off.\n\n"
        "Hint shows a pair; Shuffle deals the faces left again.", ICO_G_TILES, MB_OK); break;
    case G_ABOUT: AppAbout(w); break;
    }
}
BOOL TileKey(WIN *w, int k)
{
    if (k == K_F2) { TileCommand(w, G_NEW); return TRUE; }
    if ((k & 0xFF) == 26) { TileCommand(w, G_UNDO); return TRUE; }
    if ((k & 0xFF) == 'h' || (k & 0xFF) == 'H') { TileCommand(w, G_HINT); return TRUE; }
    return FALSE;
}
void TileDestroy(WIN *w) { (void)w; TileWin = NULL; }
static void OpenTiles(void)
{
    WIN *w;
    if (TileWin) { WinRestore(TileWin); WinActivate(TileWin); return; }
    w = GameWin("Tile Garden", ICO_G_TILES, 8 * TW + 30, 6 * TH + 30 + 20, TileMenu);
    if (!w) return;
    TileWin = w;
    w->Paint = TilePaint; w->Mouse = TileMouse; w->Command = TileCommand; w->Key = TileKey; w->Destroy = TileDestroy;
    TileNew();
    WinShow(w);
}

/* ======================================================================== Flip Side */
#define RC 38
static signed char Brd[8][8];       /* 0 empty, 1 black (you), 2 white (the computer) */
static int RTurn, RThinkAt;
static WIN *RevWin;
static int Flips(int r, int c, int who, BOOL Do)
{
    int dr, dc, total = 0;
    if (Brd[r][c]) return 0;
    for (dr = -1; dr <= 1; dr++) for (dc = -1; dc <= 1; dc++) {
        int rr = r + dr, cc = c + dc, n = 0;
        if (!dr && !dc) continue;
        while (rr >= 0 && rr < 8 && cc >= 0 && cc < 8 && Brd[rr][cc] == 3 - who) { rr += dr; cc += dc; n++; }
        if (n && rr >= 0 && rr < 8 && cc >= 0 && cc < 8 && Brd[rr][cc] == who) {
            total += n;
            if (Do) { int k; for (k = 1; k <= n; k++) Brd[r + dr * k][c + dc * k] = (signed char)who; }
        }
    }
    if (Do && total) Brd[r][c] = (signed char)who;
    return total;
}
static BOOL AnyMove(int who) { int r, c; for (r = 0; r < 8; r++) for (c = 0; c < 8; c++) if (Flips(r, c, who, FALSE)) return TRUE; return FALSE; }
static int Count(int who) { int r, c, n = 0; for (r = 0; r < 8; r++) for (c = 0; c < 8; c++) n += Brd[r][c] == who; return n; }
static void RevNew(void) { memset(Brd, 0, sizeof(Brd)); Brd[3][3] = Brd[4][4] = 2; Brd[3][4] = Brd[4][3] = 1; RTurn = 1; }
void RevPaint(WIN *w)
{
    RECT c = w->Client;
    int r, k;
    char s[80];
    FillRect(c.x, c.y, c.w, c.h - 20, Sc.Face);
    FillRect(c.x + 8, c.y + 8, 8 * RC + 2, 8 * RC + 2, CUBE(0, 1, 0));
    for (r = 0; r < 8; r++) for (k = 0; k < 8; k++) {
        int x = c.x + 9 + k * RC, y = c.y + 9 + r * RC;
        FillRect(x, y, RC - 1, RC - 1, CUBE(0, 3, 1));
        if (Brd[r][k]) {
            Ellipse(x + 4, y + 5, RC - 8, RC - 8, CUBE(0, 1, 0), TRUE);
            Ellipse(x + 3, y + 3, RC - 8, RC - 8, Brd[r][k] == 1 ? CUBE(0, 0, 0) : C_WHITE, TRUE);
            Ellipse(x + 3, y + 3, RC - 8, RC - 8, Brd[r][k] == 1 ? C_GREY : CUBE(3, 3, 3), FALSE);
        } else if (RTurn == 1 && Flips(r, k, 1, FALSE)) FillRect(x + RC / 2 - 2, y + RC / 2 - 2, 4, 4, CUBE(1, 4, 2));     /* where you can go */
    }
    {
        int x = c.x + 8 * RC + 24;
        Ellipse(x, c.y + 20, 24, 24, C_BLACK, TRUE); sprintf(s, "You: %d", Count(1)); DrawText(&FontBold, x + 32, c.y + 25, s, C_BLACK);
        Ellipse(x, c.y + 56, 24, 24, C_WHITE, TRUE); Ellipse(x, c.y + 56, 24, 24, C_GREY, FALSE); sprintf(s, "Apex97: %d", Count(2)); DrawText(&FontBold, x + 32, c.y + 61, s, C_BLACK);
    }
    Status(w, RTurn == 1 ? "Your move: click a green square (you're black)." : RTurn == 2 ? "Apex97 is thinking..." : "The game's over.");
}
static void RevEnd(WIN *w)
{
    char s[120];
    int a = Count(1), b = Count(2);
    RTurn = 0;
    InvalidateWin(w); Flush();
    sprintf(s, "%s\n\nYou %d, Apex97 %d.\n\nPlay again?", a > b ? "You win!" : a < b ? "Apex97 wins this time." : "It's a draw.", a, b);
    if (a > b) SoundPlay(SND_START);
    if (MessageBox(w, "Flip Side", s, ICO_G_REVERSI, MB_YESNO) == ID_YES) { RevNew(); InvalidateWin(w); }
}
static void RevNext(WIN *w, int Just)
{
    int other = 3 - Just;
    if (AnyMove(other)) RTurn = other;
    else if (AnyMove(Just)) RTurn = Just;       /* the other has to pass */
    else { RevEnd(w); return; }
    if (RTurn == 2) RThinkAt = (int)(Ticks() & 0x7FFF);
    InvalidateWin(w);
}
void RevMouse(WIN *w, int Ev, int x, int y)
{
    int r = (y - 9) / RC, c = (x - 9) / RC;
    if (Ev != M_DOWN || RTurn != 1 || x < 9 || y < 9 || r > 7 || c > 7) return;
    if (!Flips(r, c, 1, TRUE)) { SoundPlay(SND_DEFAULT); return; }
    RevNext(w, 1);
}
void RevTimer(WIN *w)
{
    /* the computer: corners first, then edges, away from the squares next to corners; most flips to break a tie */
    static const signed char wt[8][8] = {
        { 99, -8, 8, 6, 6, 8, -8, 99 }, { -8, -24, -4, -3, -3, -4, -24, -8 }, { 8, -4, 7, 4, 4, 7, -4, 8 }, { 6, -3, 4, 0, 0, 4, -3, 6 },
        { 6, -3, 4, 0, 0, 4, -3, 6 }, { 8, -4, 7, 4, 4, 7, -4, 8 }, { -8, -24, -4, -3, -3, -4, -24, -8 }, { 99, -8, 8, 6, 6, 8, -8, 99 } };
    int r, c, best = -9999, br = -1, bc = -1;
    if (RTurn != 2 || (int)((Ticks() & 0x7FFF) - RThinkAt) < 12) return;
    for (r = 0; r < 8; r++) for (c = 0; c < 8; c++) {
        int f = Flips(r, c, 2, FALSE);
        if (f) { int v = wt[r][c] * 4 + f + Rand(3); if (v > best) { best = v; br = r; bc = c; } }
    }
    if (br >= 0) Flips(br, bc, 2, TRUE);
    RevNext(w, 2);
}
static MENUITEM RevGame[] = { { "&New Game\tF2", G_NEW, -1 }, { "-" }, { "&Close", G_CLOSE, -1 }, { NULL } };
static MENU RevMenu[] = { { "&Game", RevGame }, { "&Help", GameHelp }, { NULL } };
void RevCommand(WIN *w, int Id)
{
    if (Id == G_NEW) { RevNew(); InvalidateWin(w); }
    if (Id == G_CLOSE) WinClose(w);
    if (Id == G_HOW) MessageBox(w, "Flip Side", "You're black; Apex97 is white.\n\n"
        "Put a disc where it closes in a line of white ones - across, down or slantwise - between it and one of yours: "
        "they all turn black. If you can't, Apex97 goes again.\n\nWhen neither of you can move, the one with more discs wins. "
        "The little green dots show where you can go; corners are worth having.", ICO_G_REVERSI, MB_OK);
    if (Id == G_ABOUT) AppAbout(w);
}
BOOL RevKey(WIN *w, int k) { if (k == K_F2) { RevCommand(w, G_NEW); return TRUE; } return FALSE; }
void RevDestroy(WIN *w) { (void)w; RevWin = NULL; }
static void OpenReversi(void)
{
    WIN *w;
    if (RevWin) { WinRestore(RevWin); WinActivate(RevWin); return; }
    w = GameWin("Flip Side", ICO_G_REVERSI, 8 * RC + 140, 8 * RC + 18 + 20, RevMenu);
    if (!w) return;
    RevWin = w;
    w->Paint = RevPaint; w->Mouse = RevMouse; w->Command = RevCommand; w->Key = RevKey; w->Timer = RevTimer; w->Destroy = RevDestroy;
    RevNew();
    WinShow(w);
}

/* ======================================================================== Waterworks */
#define PW 7
#define PH 6
#define PC 44
enum { PN = 1, PE = 2, PS = 4, PWW = 8 };
static BYTE Pipe[PH][PW], Wet[PH][PW];
static int SrcRow, DrainRow, PMoves, PLevel = 1;
static BOOL PDone;
static WIN *PipeWin;
static BYTE Rot(BYTE m) { return (BYTE)(((m << 1) | (m >> 3)) & 15); }
static void Flow(void)
{
    int qr[PW * PH], qc[PW * PH], h = 0, t = 0;
    memset(Wet, 0, sizeof(Wet));
    if (!(Pipe[SrcRow][0] & PWW)) return;
    Wet[SrcRow][0] = 1; qr[t] = SrcRow; qc[t++] = 0;
    while (h < t) {
        int r = qr[h], c = qc[h++], d;
        for (d = 0; d < 4; d++) {
            static const int dr[] = { -1, 0, 1, 0 }, dc[] = { 0, 1, 0, -1 };
            BYTE out = (BYTE)(1 << d), in = (BYTE)(1 << ((d + 2) & 3));
            int rr = r + dr[d], cc = c + dc[d];
            if (!(Pipe[r][c] & out) || rr < 0 || rr >= PH || cc < 0 || cc >= PW || Wet[rr][cc] || !(Pipe[rr][cc] & in)) continue;
            Wet[rr][cc] = 1; qr[t] = rr; qc[t++] = cc;
        }
    }
    PDone = Wet[DrainRow][PW - 1] && (Pipe[DrainRow][PW - 1] & PE);
}
static void PipeNew(void)
{
    /* a winding way from the tap (left) to the drain (right), then the rest filled in, then every piece turned */
    int r, c, path[PW * PH][2], n = 0, tries, plen;
    static const BYTE kinds[] = { PN | PS, PE | PWW, PN | PE, PE | PS, PS | PWW, PWW | PN, PN | PE | PS, PE | PS | PWW };
    for (tries = 0; tries < 200; tries++) {
        BYTE seen[PH][PW];
        memset(seen, 0, sizeof(seen));
        SrcRow = Rand(PH); r = SrcRow; c = 0; n = 0;
        path[n][0] = r; path[n][1] = c; n++; seen[r][c] = 1;
        while (c < PW - 1 || n < PW + PLevel) {
            int opts[4][2], no = 0, k;
            static const int dr[] = { -1, 0, 1, 0 }, dc[] = { 0, 1, 0, -1 };
            for (k = 0; k < 4; k++) {
                int rr = r + dr[k], cc = c + dc[k];
                if (rr >= 0 && rr < PH && cc >= 0 && cc < PW && !seen[rr][cc]) { opts[no][0] = rr; opts[no][1] = cc; no++; if (k == 1) { opts[no][0] = rr; opts[no][1] = cc; no++; } }
            }
            if (!no || n > PW * PH / 2 + PLevel) break;
            k = Rand(no); r = opts[k][0]; c = opts[k][1];
            seen[r][c] = 1; path[n][0] = r; path[n][1] = c; n++;
            if (c == PW - 1 && n >= PW + MIN(PLevel, 8)) break;
        }
        if (c == PW - 1) break;
    }
    DrainRow = r; plen = n;
    for (r = 0; r < PH; r++) for (c = 0; c < PW; c++) Pipe[r][c] = kinds[Rand(8)];
    {
        int k, last = plen - 1;
        for (k = 0; k <= last; k++) {
            int pr = path[k][0], pc = path[k][1];
            BYTE m = 0;
            if (k == 0) m |= PWW; else { int qr = path[k - 1][0], qc = path[k - 1][1]; m |= qr < pr ? PN : qr > pr ? PS : qc < pc ? PWW : PE; }
            if (k == last) m |= PE; else { int qr = path[k + 1][0], qc = path[k + 1][1]; m |= qr < pr ? PN : qr > pr ? PS : qc < pc ? PWW : PE; }
            Pipe[pr][pc] = m;
        }
    }
    for (r = 0; r < PH; r++) for (c = 0; c < PW; c++) { int k = Rand(4); while (k--) Pipe[r][c] = Rot(Pipe[r][c]); }
    PMoves = 0; PDone = FALSE;
    Flow();
    if (PDone) PipeNew();
}
void PipePaint(WIN *w)
{
    RECT cl = w->Client;
    int r, c;
    char s[80];
    int ox = cl.x + 30, oy = cl.y + 10;
    FillRect(cl.x, cl.y, cl.w, cl.h - 20, CUBE(1, 1, 1));
    /* the tap and the drain */
    FillRect(cl.x + 4, oy + SrcRow * PC + PC / 2 - 8, 26, 16, CUBE(3, 3, 4)); FillRect(cl.x + 8, oy + SrcRow * PC + PC / 2 - 14, 8, 8, CUBE(5, 0, 0));
    FillRect(ox + PW * PC, oy + DrainRow * PC + PC / 2 - 8, 22, 16, CUBE(3, 3, 4));
    FillRect(ox + PW * PC + 14, oy + DrainRow * PC + PC / 2 - 10, 8, 20, PDone ? CUBE(0, 2, 5) : C_BLACK);
    for (r = 0; r < PH; r++) for (c = 0; c < PW; c++) {
        int x = ox + c * PC, y = oy + r * PC;
        BYTE m = Pipe[r][c], col = Wet[r][c] ? CUBE(0, 3, 5) : CUBE(4, 4, 4);
        FillRect(x, y, PC - 1, PC - 1, CUBE(2, 2, 1));
        Bevel1(x, y, PC - 1, PC - 1, FALSE);
        FillRect(x + PC / 2 - 7, y + PC / 2 - 7, 14, 14, col);
        if (m & PN) FillRect(x + PC / 2 - 6, y, 12, PC / 2, col);
        if (m & PS) FillRect(x + PC / 2 - 6, y + PC / 2, 12, PC / 2 - 1, col);
        if (m & PWW) FillRect(x, y + PC / 2 - 6, PC / 2, 12, col);
        if (m & PE) FillRect(x + PC / 2, y + PC / 2 - 6, PC / 2 - 1, 12, col);
    }
    sprintf(s, "Level %d     Turns: %d     Click a pipe to turn it.", PLevel, PMoves);
    Status(w, s);
}
void PipeMouse(WIN *w, int Ev, int x, int y)
{
    int c = (x - 30) / PC, r = (y - 10) / PC;
    if ((Ev != M_DOWN && Ev != M_DBL && Ev != M_RDOWN) || PDone || x < 30 || y < 10 || r >= PH || c >= PW) return;
    if (Ev == M_RDOWN) { Pipe[r][c] = Rot(Rot(Rot(Pipe[r][c]))); } else Pipe[r][c] = Rot(Pipe[r][c]);
    PMoves++;
    Flow();
    InvalidateWin(w);
    if (PDone) {
        char s[120];
        Flush();
        SoundPlay(SND_START);
        sprintf(s, "The water's running! Level %d in %d turns.\n\nOn to level %d?", PLevel, PMoves, PLevel + 1);
        if (MessageBox(w, "Waterworks", s, ICO_G_PIPES, MB_YESNO) == ID_YES) { PLevel++; PipeNew(); InvalidateWin(w); }
    }
}
static MENUITEM PipeGame[] = { { "&New Puzzle\tF2", G_NEW, -1 }, { "&Back to Level 1", G_LEVEL, -1 }, { "-" }, { "&Close", G_CLOSE, -1 }, { NULL } };
static MENU PipeMenu[] = { { "&Game", PipeGame }, { "&Help", GameHelp }, { NULL } };
void PipeCommand(WIN *w, int Id)
{
    if (Id == G_NEW) { PipeNew(); InvalidateWin(w); }
    if (Id == G_LEVEL) { PLevel = 1; PipeNew(); InvalidateWin(w); }
    if (Id == G_CLOSE) WinClose(w);
    if (Id == G_HOW) MessageBox(w, "Waterworks", "Turn the pipes so the water runs from the red tap on the left to the drain on the right.\n\n"
        "Click a pipe to turn it a quarter round; right-click turns it back. The pipes the water reaches go blue. Each level's way is longer.", ICO_G_PIPES, MB_OK);
    if (Id == G_ABOUT) AppAbout(w);
}
BOOL PipeKey(WIN *w, int k) { if (k == K_F2) { PipeCommand(w, G_NEW); return TRUE; } return FALSE; }
void PipeDestroy(WIN *w) { (void)w; PipeWin = NULL; }
static void OpenPipes(void)
{
    WIN *w;
    if (PipeWin) { WinRestore(PipeWin); WinActivate(PipeWin); return; }
    w = GameWin("Waterworks", ICO_G_PIPES, PW * PC + 60, PH * PC + 20 + 20, PipeMenu);
    if (!w) return;
    PipeWin = w;
    w->Paint = PipePaint; w->Mouse = PipeMouse; w->Command = PipeCommand; w->Key = PipeKey; w->Destroy = PipeDestroy;
    PipeNew();
    WinShow(w);
}

/* ======================================================================== Switchboard */
#define LN 5
#define LC 52
static BYTE Lamp[LN][LN];
static int LLevel = 1, LMoves;
static WIN *LampWin;
static void Press(int r, int c)
{
    Lamp[r][c] ^= 1;
    if (r > 0) Lamp[r - 1][c] ^= 1;
    if (r < LN - 1) Lamp[r + 1][c] ^= 1;
    if (c > 0) Lamp[r][c - 1] ^= 1;
    if (c < LN - 1) Lamp[r][c + 1] ^= 1;
}
static BOOL AllOut(void) { int r, c; for (r = 0; r < LN; r++) for (c = 0; c < LN; c++) if (Lamp[r][c]) return FALSE; return TRUE; }
static void LampNew(void)
{
    int k;
    memset(Lamp, 0, sizeof(Lamp));
    do { for (k = 0; k < 2 + LLevel; k++) Press(Rand(LN), Rand(LN)); } while (AllOut());     /* (pressed from all-out: it can be undone) */
    LMoves = 0;
}
void LampPaint(WIN *w)
{
    RECT cl = w->Client;
    int r, c;
    char s[80];
    FillRect(cl.x, cl.y, cl.w, cl.h - 20, CUBE(1, 1, 1));
    for (r = 0; r < LN; r++) for (c = 0; c < LN; c++) {
        int x = cl.x + 12 + c * LC, y = cl.y + 12 + r * LC;
        BOOL on = Lamp[r][c];
        FillRect(x, y, LC - 6, LC - 6, on ? CUBE(5, 5, 1) : CUBE(1, 1, 2));
        Bevel(x, y, LC - 6, LC - 6, FALSE);
        if (on) { FillRect(x + 8, y + 8, LC - 22, LC - 22, CUBE(5, 5, 4)); }
    }
    sprintf(s, "Level %d     Presses: %d", LLevel, LMoves);
    Status(w, s);
}
void LampMouse(WIN *w, int Ev, int x, int y)
{
    int c = (x - 12) / LC, r = (y - 12) / LC;
    if ((Ev != M_DOWN && Ev != M_DBL) || x < 12 || y < 12 || r >= LN || c >= LN) return;
    Press(r, c); LMoves++;
    InvalidateWin(w);
    if (AllOut()) {
        char s[100];
        Flush();
        SoundPlay(SND_START);
        sprintf(s, "All out, in %d presses!\n\nOn to level %d?", LMoves, LLevel + 1);
        if (MessageBox(w, "Switchboard", s, ICO_G_LIGHTS, MB_YESNO) == ID_YES) LLevel++;
        LampNew(); InvalidateWin(w);
    }
}
static MENUITEM LampGame[] = { { "&New Board\tF2", G_NEW, -1 }, { "&Back to Level 1", G_LEVEL, -1 }, { "-" }, { "&Close", G_CLOSE, -1 }, { NULL } };
static MENU LampMenu[] = { { "&Game", LampGame }, { "&Help", GameHelp }, { NULL } };
void LampCommand(WIN *w, int Id)
{
    if (Id == G_NEW) { LampNew(); InvalidateWin(w); }
    if (Id == G_LEVEL) { LLevel = 1; LampNew(); InvalidateWin(w); }
    if (Id == G_CLOSE) WinClose(w);
    if (Id == G_HOW) MessageBox(w, "Switchboard", "Put every lamp out.\n\nPressing a lamp turns it over - on to off, off to on - "
        "and the lamps above, below and beside it too. Each level starts with more of a tangle.", ICO_G_LIGHTS, MB_OK);
    if (Id == G_ABOUT) AppAbout(w);
}
BOOL LampKey(WIN *w, int k) { if (k == K_F2) { LampCommand(w, G_NEW); return TRUE; } return FALSE; }
void LampDestroy(WIN *w) { (void)w; LampWin = NULL; }
static void OpenLamps(void)
{
    WIN *w;
    if (LampWin) { WinRestore(LampWin); WinActivate(LampWin); return; }
    w = GameWin("Switchboard", ICO_G_LIGHTS, LN * LC + 18, LN * LC + 18 + 20, LampMenu);
    if (!w) return;
    LampWin = w;
    w->Paint = LampPaint; w->Mouse = LampMouse; w->Command = LampCommand; w->Key = LampKey; w->Destroy = LampDestroy;
    LampNew();
    WinShow(w);
}

/* ======================================================================== the pack's window */
static WIN *Pack;
static const int PackIcons[] = { ICO_G_PATIENCE, ICO_G_TILES, ICO_G_REVERSI, ICO_G_PIPES, ICO_G_LIGHTS };
static const char *PackNames[] = { "Patience", "Tile Garden", "Flip Side", "Waterworks", "Switchboard" };
static const char *PackBlurbs[] = { "The card game for one: the four suits, ace to king.", "Matching pairs off a heap of tiles.",
    "Black against white on a green board.", "Turn the pipes to get the water through.", "Put out the lamps - they turn their neighbours too." };
static int PackHot = -1;
static void OpenGame(int i)
{
    switch (i) { case 0: OpenPatience(); break; case 1: OpenTiles(); break; case 2: OpenReversi(); break; case 3: OpenPipes(); break; case 4: OpenLamps(); break; }
}
void PackPaint(WIN *w)
{
    RECT c = w->Client;
    int i;
    FillRect(c.x, c.y, c.w, c.h, C_WHITE);
    FillRect(c.x, c.y, c.w, 40, CUBE(1, 0, 3));
    DrawText(FontBig.Bits ? &FontBig : &FontBold, c.x + 12, c.y + 8, "Apex Entertainment Pack", C_WHITE);
    for (i = 0; i < 5; i++) {
        int y = c.y + 50 + i * 46;
        if (i == PackHot) FillRect(c.x + 6, y - 4, c.w - 12, 44, CUBE(4, 4, 5));
        DrawPic(&Icon32[PackIcons[i]], c.x + 14, y);
        DrawText(&FontBold, c.x + 56, y + 2, PackNames[i], C_BLACK);
        DrawText(&FontUi, c.x + 56, y + 18, PackBlurbs[i], C_GREY);
    }
}
void PackMouse(WIN *w, int Ev, int x, int y)
{
    int i = (y - 46) / 46;
    if (y < 46 || i > 4) i = -1;
    if (i != PackHot && (Ev == M_DOWN || Ev == M_DBL)) { PackHot = i; InvalidateWin(w); }
    if ((Ev == M_DBL || Ev == M_UP) && i >= 0 && i == PackHot) OpenGame(i);
    (void)x;
}
BOOL PackKey(WIN *w, int k)
{
    if (k == K_DOWN) PackHot = PackHot < 4 ? PackHot + 1 : 4;
    else if (k == K_UP) PackHot = PackHot > 0 ? PackHot - 1 : 0;
    else if (k == K_ENTER && PackHot >= 0) { OpenGame(PackHot); return TRUE; }
    else return FALSE;
    InvalidateWin(w);
    return TRUE;
}
void PackDestroy(WIN *w) { (void)w; Pack = NULL; }
static void OpenPack(void)
{
    WIN *w;
    if (Pack) { WinRestore(Pack); WinActivate(Pack); return; }
    w = GameWin("Apex Entertainment Pack", ICO_GAMEPACK, 380, 50 + 5 * 46 + 6, NULL);
    if (!w) return;
    Pack = w;
    w->Paint = PackPaint; w->Mouse = PackMouse; w->Key = PackKey; w->Destroy = PackDestroy;
    WinShow(w);
}

static void Open(const char *Arg)
{
    if (!strnicmp(Arg, "/GAME:", 6)) OpenGame(atoi(Arg + 6));
    else OpenPack();
}
static MENUITEM Start[] = { { "&Patience", 4000, ICO_G_PATIENCE }, { "&Tile Garden", 4001, ICO_G_TILES }, { "&Flip Side", 4002, ICO_G_REVERSI },
    { "&Waterworks", 4003, ICO_G_PIPES }, { "&Switchboard", 4004, ICO_G_LIGHTS }, { "-", 0, -1 }, { "The &Games", 4005, ICO_GAMEPACK }, { NULL } };
static void StartCmd(int Id) { if (Id >= 4000 && Id <= 4004) OpenGame(Id - 4000); if (Id == 4005) OpenPack(); }

XAPP App = { "Apex Entertainment Pack", ICO_GAMEPACK, NULL, Start, StartCmd, Open,
    "Five games:\n\n"
    "Patience - the card game for one.\nTile Garden - pairs of tiles off a heap.\nFlip Side - discs against the computer.\n"
    "Waterworks - pipes to turn.\nSwitchboard - lamps to put out.\n\n"
    "Pick one in the pack's window (or on the Start menu here); each game's Help menu says how to play. "
    "F2 starts again in any of them." };
