/*
 * arcade.c - Apex Arcade: five fast games, all Apex Studios' own.
 *
 *   Star Rocks     steer a little ship among tumbling rocks and shoot them to pieces
 *   Brick Blaster  keep the ball up with the paddle and knock down the wall
 *   Maze Muncher   eat every seed in the maze before the Gloomies catch you
 *   Sky Raiders    a fleet of saucers comes down: shoot them before they land
 *   Road Hopper    hop across the road and the river to the five ponds
 *
 * Each draws into a 320 x 200 picture of its own, shown at that size or doubled (Game, Double Size), a
 * frame each tick of the clock (18 a second); the keys held down steer (KeyHeld, from crash.c's hook).
 */
#include "progs/xapp.h"
#include <math.h>

#define GW 320
#define GH 200
enum { SC_ESC = 1, SC_SPACE = 0x39, SC_LEFT = 0x4B, SC_RIGHT = 0x4D, SC_UP = 0x48, SC_DOWN = 0x50, SC_CTRL = 0x1D, SC_Z = 0x2C, SC_X = 0x2D };

typedef struct {
    const char *Name; int Icon;
    void (*Init)(void);         /* a new game */
    void (*Step)(void);         /* a frame */
    void (*Draw)(CANVAS *c);
    const char *How;
} AGAME;

static CANVAS Cv;
static WIN *Cab;                /* the cabinet: the window */
static int Cur = -1;            /* the game in it */
static int Scale = 1;
static long Score, Hi[5];
static int Lives, Level, Frame, Over, Paused, Ready;    /* Ready: frames of "get ready" left */
static BYTE Was[128];           /* taps the frame before didn't use (a quick tap still steers a frame) */
static BOOL Pressed(int sc) { if (KeyHit[sc]) { KeyHit[sc] = 0; return TRUE; } return FALSE; }
static BOOL Held(int sc) { return KeyHeld[sc] != 0 || KeyHit[sc] || Was[sc]; }      /* (Was: a tap between two frames still steers one) */

static void CText(int x, int y, const char *s, BYTE c) { CanvasText(&Cv, &FontBold, x + 1, y + 1, s, C_BLACK); CanvasText(&Cv, &FontBold, x, y, s, c); }
static void CCenter(int y, const char *s, BYTE c) { CText((GW - TextWidth(&FontBold, s)) / 2, y, s, c); }
static void Dots(const char **Rows, int n, int x, int y, const char *Map, const BYTE *Cols)
{
    int i, j;
    for (j = 0; j < n; j++) for (i = 0; Rows[j][i]; i++) {
        const char *m = strchr(Map, Rows[j][i]);
        if (m && Rows[j][i] != '.') { int xx = x + i, yy = y + j; if (xx >= 0 && yy >= 0 && xx < GW && yy < GH) Cv.Px[(unsigned)yy * GW + xx] = Cols[m - Map]; }
    }
}
static int SinT[32], CosT[32];          /* x 64 */
static void Trig(void) { int i; for (i = 0; i < 32; i++) { SinT[i] = (int)(64.0 * sin(i * 3.14159265 / 16)); CosT[i] = (int)(64.0 * cos(i * 3.14159265 / 16)); } }
static void AddScore(long n) { Score += n; if (Score > Hi[Cur]) Hi[Cur] = Score; }

/* ======================================================================== Star Rocks */
#define MAXROCK 24
typedef struct { int X, Y, VX, VY, Size, Shape; } ROCK;     /* positions x 16 */
static ROCK Rock[MAXROCK];
static int NRock;
static int ShX, ShY, ShVX, ShVY, ShDir, ShSafe, ShDead;
static int BuX[6], BuY[6], BuVX[6], BuVY[6], BuLife[6];
static void RockAdd(int x, int y, int size)
{
    ROCK *r;
    int d;
    if (NRock >= MAXROCK) return;
    r = &Rock[NRock++];
    d = Rand(32);
    r->X = x; r->Y = y; r->Size = size; r->Shape = Rand(4);
    r->VX = CosT[d] * (5 - size + Level / 2) / 6; r->VY = SinT[d] * (5 - size + Level / 2) / 6;
}
static void RocksLevel(void)
{
    int k;
    NRock = 0;
    for (k = 0; k < 3 + Level; k++) RockAdd(Rand(2) ? 0 : (GW - 1) * 16, Rand(GH) * 16, 3);
}
static void ShipReset(void) { ShX = GW * 8; ShY = GH * 8; ShVX = ShVY = 0; ShDir = 24; ShSafe = 40; ShDead = 0; }
static void RocksInit(void) { int i; ShipReset(); for (i = 0; i < 6; i++) BuLife[i] = 0; RocksLevel(); }
static void Wrap(int *x, int *y) { if (*x < 0) *x += GW * 16; if (*x >= GW * 16) *x -= GW * 16; if (*y < 0) *y += GH * 16; if (*y >= GH * 16) *y -= GH * 16; }
static int RockR(int s) { return s == 3 ? 16 : s == 2 ? 9 : 5; }
static void RocksStep(void)
{
    int i, j;
    if (ShDead) { if (--ShDead == 0) { if (Lives > 0) ShipReset(); else Over = 1; } }
    else {
        if (Held(SC_LEFT)) ShDir = (ShDir + 31) & 31;
        if (Held(SC_RIGHT)) ShDir = (ShDir + 1) & 31;
        if (Held(SC_UP)) { ShVX += CosT[ShDir] / 6; ShVY += SinT[ShDir] / 6; }
        ShVX = ShVX * 31 / 32; ShVY = ShVY * 31 / 32;
        if (ShVX > 64) ShVX = 64; if (ShVX < -64) ShVX = -64; if (ShVY > 64) ShVY = 64; if (ShVY < -64) ShVY = -64;
        ShX += ShVX; ShY += ShVY; Wrap(&ShX, &ShY);
        if (ShSafe) ShSafe--;
        if (Pressed(SC_SPACE) || Pressed(SC_CTRL))
            for (i = 0; i < 6; i++) if (!BuLife[i]) {
                BuX[i] = ShX + CosT[ShDir] * 2; BuY[i] = ShY + SinT[ShDir] * 2; BuVX[i] = CosT[ShDir] * 2 + ShVX; BuVY[i] = SinT[ShDir] * 2 + ShVY; BuLife[i] = 22;
                break;
            }
    }
    for (i = 0; i < 6; i++) if (BuLife[i]) { BuX[i] += BuVX[i]; BuY[i] += BuVY[i]; Wrap(&BuX[i], &BuY[i]); BuLife[i]--; }
    for (i = 0; i < NRock; i++) { Rock[i].X += Rock[i].VX; Rock[i].Y += Rock[i].VY; Wrap(&Rock[i].X, &Rock[i].Y); }
    /* hits */
    for (i = 0; i < NRock; i++) {
        ROCK r = Rock[i];
        int rr = RockR(r.Size), hit = 0;
        for (j = 0; j < 6 && !hit; j++) if (BuLife[j]) {
            long dx = (BuX[j] - r.X) / 16, dy = (BuY[j] - r.Y) / 16;
            if (dx * dx + dy * dy <= (long)rr * rr) { hit = 1; BuLife[j] = 0; }
        }
        if (!hit && !ShDead && !ShSafe) {
            long dx = (ShX - r.X) / 16, dy = (ShY - r.Y) / 16;
            if (dx * dx + dy * dy <= (long)(rr + 4) * (rr + 4)) { hit = 2; ShDead = 30; Lives--; SoundPlay(SND_CRITICAL); }
        }
        if (hit) {
            Rock[i] = Rock[--NRock];
            AddScore(r.Size == 3 ? 20 : r.Size == 2 ? 50 : 100);
            if (r.Size > 1) { RockAdd(r.X, r.Y, r.Size - 1); RockAdd(r.X, r.Y, r.Size - 1); }
            i--;
        }
    }
    if (!NRock) { Level++; RocksLevel(); Ready = 30; }
}
static void RocksDraw(CANVAS *c)
{
    static const signed char shape[4][8] = { { 10, 8, 10, 9, 10, 7, 9, 10 }, { 9, 10, 7, 10, 9, 10, 8, 10 }, { 10, 10, 8, 9, 10, 8, 10, 9 }, { 8, 10, 10, 9, 7, 10, 10, 9 } };
    int i, k;
    CanvasFill(c, 0, 0, GW, GH, C_BLACK);
    for (i = 0; i < 40; i++) c->Px[(unsigned)((i * 37) % GH) * GW + (i * 71) % GW] = i % 3 ? C_GREY : C_WHITE;
    for (i = 0; i < NRock; i++) {
        int x = Rock[i].X / 16, y = Rock[i].Y / 16, r = RockR(Rock[i].Size), px = 0, py = 0;
        for (k = 0; k <= 8; k++) {
            int d = (k & 7) * 4, rr = r * shape[Rock[i].Shape][k & 7] / 10, nx = x + CosT[d] * rr / 64, ny = y + SinT[d] * rr / 64;
            if (k) CanvasLine(c, px, py, nx, ny, CUBE(4, 3, 2));
            px = nx; py = ny;
        }
    }
    for (i = 0; i < 6; i++) if (BuLife[i]) CanvasFill(c, BuX[i] / 16, BuY[i] / 16, 2, 2, C_YELLOW);
    if (!ShDead && (!ShSafe || (Frame & 2))) {
        int x = ShX / 16, y = ShY / 16, d = ShDir;
        int ax = x + CosT[d] * 8 / 64, ay = y + SinT[d] * 8 / 64;
        int bx = x + CosT[(d + 13) & 31] * 6 / 64, by = y + SinT[(d + 13) & 31] * 6 / 64;
        int cx = x + CosT[(d + 19) & 31] * 6 / 64, cy = y + SinT[(d + 19) & 31] * 6 / 64;
        CanvasLine(c, ax, ay, bx, by, C_WHITE); CanvasLine(c, ax, ay, cx, cy, C_WHITE); CanvasLine(c, bx, by, cx, cy, C_AQUA);
        if (Held(SC_UP) && (Frame & 1)) CanvasLine(c, (bx + cx) / 2, (by + cy) / 2, x - CosT[d] * 9 / 64, y - SinT[d] * 9 / 64, CUBE(5, 3, 0));
    } else if (ShDead) for (k = 0; k < 8; k++) CanvasFill(c, ShX / 16 + CosT[k * 4] * (30 - ShDead) / 64, ShY / 16 + SinT[k * 4] * (30 - ShDead) / 64, 2, 2, C_YELLOW);
}

/* ======================================================================== Brick Blaster */
#define BCOLS 10
#define BROWS 6
static BYTE Brick[BROWS][BCOLS];
static int PadX, BallX, BallY, BallVX, BallVY, Stuck, MouseLast = -1;
static void BricksLevel(void) { memset(Brick, 1, sizeof(Brick)); if (Level > 1) { int r; for (r = 0; r < BROWS; r++) if ((r + Level) % 4 == 0) Brick[r][Level % BCOLS] = 0; } }
static void BallReset(void) { Stuck = 1; BallVX = 24 + Level * 2; BallVY = -(30 + Level * 3); }
static void BricksInit(void) { PadX = GW / 2 - 20; BricksLevel(); BallReset(); }
static void BricksStep(void)
{
    int nx, ny, r, c, left = 0;
    int mx = MouseX - (Cab ? Cab->Client.x : 0);
    if (Held(SC_LEFT)) PadX -= 7;
    if (Held(SC_RIGHT)) PadX += 7;
    if (Cab && mx != MouseLast && mx >= 0 && mx < GW * Scale && RectHit(&Cab->Client, MouseX, MouseY)) { PadX = mx / Scale - 20; }
    MouseLast = mx;
    if (PadX < 0) PadX = 0; if (PadX > GW - 40) PadX = GW - 40;
    if (Stuck) {
        BallX = (PadX + 20) * 16; BallY = 180 * 16;
        if (Pressed(SC_SPACE) || ((MouseButtons & 1) && Cab && RectHit(&Cab->Client, MouseX, MouseY))) Stuck = 0;
        return;
    }
    nx = BallX + BallVX; ny = BallY + BallVY;
    if (nx < 0 || nx >= (GW - 3) * 16) { BallVX = -BallVX; nx = BallX; }
    if (ny < 14 * 16) { BallVY = -BallVY; ny = BallY; }
    /* the bricks: 30 x 8 each, from y 30 */
    r = (ny / 16 - 30) / 10; c = (nx / 16) / 32;
    if (ny / 16 >= 30 && r >= 0 && r < BROWS && c >= 0 && c < BCOLS && Brick[r][c]) {
        Brick[r][c] = 0; AddScore(10 * (BROWS - r));
        if ((BallY / 16 - 30) / 10 != r || BallY / 16 < 30) BallVY = -BallVY; else BallVX = -BallVX;
        ny = BallY; nx = BallX;
        SoundPlay(SND_DEFAULT);
    }
    /* the paddle */
    if (BallVY > 0 && ny / 16 >= 182 && ny / 16 <= 188 && nx / 16 + 3 >= PadX && nx / 16 <= PadX + 40) {
        int off = nx / 16 + 1 - (PadX + 20);
        BallVY = -BallVY;
        BallVX = off * 3 + (BallVX > 0 ? 4 : -4);
        if (BallVX > 60) BallVX = 60; if (BallVX < -60) BallVX = -60;
        ny = 181 * 16;
    }
    BallX = nx; BallY = ny;
    if (BallY / 16 > GH) { Lives--; SoundPlay(SND_CRITICAL); if (Lives <= 0) Over = 1; else BallReset(); }
    for (r = 0; r < BROWS; r++) for (c = 0; c < BCOLS; c++) left += Brick[r][c];
    if (!left) { Level++; BricksLevel(); BallReset(); Ready = 30; }
}
static void BricksDraw(CANVAS *cv)
{
    static const BYTE rowc[BROWS] = { CUBE(5, 0, 0), CUBE(5, 2, 0), CUBE(5, 4, 0), CUBE(1, 4, 1), CUBE(0, 2, 5), CUBE(3, 1, 4) };
    int r, c;
    CanvasFill(cv, 0, 0, GW, GH, CUBE(0, 0, 1));
    CanvasFill(cv, 0, 12, GW, 2, CUBE(2, 2, 3));
    for (r = 0; r < BROWS; r++) for (c = 0; c < BCOLS; c++) if (Brick[r][c]) {
        CanvasFill(cv, c * 32 + 1, 30 + r * 10, 30, 8, rowc[r]);
        CanvasFill(cv, c * 32 + 1, 30 + r * 10, 30, 1, CUBE(5, 5, 4));
    }
    CanvasFill(cv, PadX, 184, 40, 5, CUBE(3, 4, 5)); CanvasFill(cv, PadX + 2, 185, 36, 1, C_WHITE);
    CanvasFill(cv, BallX / 16, BallY / 16, 4, 4, C_WHITE);
    if (Stuck && !Over && !Ready) CCenter(140, "Space (or a click) sends the ball", C_WHITE);
}

/* ======================================================================== Maze Muncher */
static const char *MazeMap[12] = {
    "####################",
    "#o.......##.......o#",
    "#.##.###.##.###.##.#",
    "#..................#",
    "#.##.#.######.#.##.#",
    "#....#...GG...#....#",
    "####.### #### ###.##",
    "#........ P .......#",
    "#.##.###.##.###.##.#",
    "#o.#............#.o#",
    "##...##.####.##...##",
    "####################" };
static char Maze[12][21];
static int MPx, MPy, MDir, MWant, Seeds, Scared;
static int GhX[3], GhY[3], GhDir[3], GhHome[2];
static const int DX4[] = { 1, 0, -1, 0 }, DY4[] = { 0, 1, 0, -1 };       /* right, down, left, up */
static BOOL MOpen(int cx, int cy) { if (cx < 0 || cx >= 20 || cy < 0 || cy >= 12) return FALSE; return Maze[cy][cx] != '#'; }
static void MazeLevel(void)
{
    int x, y;
    Seeds = 0;
    for (y = 0; y < 12; y++) for (x = 0; x < 20; x++) {
        char ch = MazeMap[y][x];
        Maze[y][x] = ch == 'P' || ch == 'G' ? ' ' : ch;
        if (ch == '.' || ch == 'o') Seeds++;
        if (ch == 'P') { MPx = x * 16; MPy = y * 16; }
        if (ch == 'G') { GhHome[0] = x * 16; GhHome[1] = y * 16; }
    }
}
static void MazeActors(void)
{
    int k, x, y;
    for (y = 0; y < 12; y++) for (x = 0; x < 20; x++) if (MazeMap[y][x] == 'P') { MPx = x * 16; MPy = y * 16; }
    MDir = MWant = 2;
    for (k = 0; k < 3; k++) { GhX[k] = 144 + (k % 2) * 16; GhY[k] = 80; GhDir[k] = k & 1 ? 0 : 2; }
    Scared = 0;
}
static void MazeInit(void) { MazeLevel(); MazeActors(); }
static void MazeStep(void)
{
    int k, sp = 4;
    if (Held(SC_RIGHT)) MWant = 0; else if (Held(SC_DOWN)) MWant = 1; else if (Held(SC_LEFT)) MWant = 2; else if (Held(SC_UP)) MWant = 3;
    if (MPx % 16 == 0 && MPy % 16 == 0) {
        int cx = MPx / 16, cy = MPy / 16;
        char *m = &Maze[cy][cx];
        if (*m == '.') { *m = ' '; Seeds--; AddScore(10); }
        if (*m == 'o') { *m = ' '; Seeds--; AddScore(50); Scared = 110; }
        if (MOpen(cx + DX4[MWant], cy + DY4[MWant])) MDir = MWant;
        if (!MOpen(cx + DX4[MDir], cy + DY4[MDir])) sp = 0;
    } else if ((MWant ^ MDir) == 2) MDir = MWant;       /* (turning right round: any time) */
    MPx += DX4[MDir] * sp; MPy += DY4[MDir] * sp;
    if (Scared) Scared--;
    for (k = 0; k < 3; k++) {
        int gs = Scared ? 2 : (Level > 2 ? 4 : (Frame % 4 ? 4 : 0));
        if (GhX[k] % 16 == 0 && GhY[k] % 16 == 0) {
            int cx = GhX[k] / 16, cy = GhY[k] / 16, d, best = -1;
            long bv = Scared ? -1 : 0x7FFFFFFFL;
            for (d = 0; d < 4; d++) {
                long dx, dy, v;
                if ((d ^ GhDir[k]) == 2 || !MOpen(cx + DX4[d], cy + DY4[d])) continue;
                dx = cx + DX4[d] - MPx / 16; dy = cy + DY4[d] - MPy / 16;
                v = dx * dx + dy * dy + (k == 2 ? Rand(30) : k * Rand(6));
                if (Scared ? v > bv : v < bv) { bv = v; best = d; }
            }
            if (best < 0) best = GhDir[k] ^ 2;
            if (Rand(8) == 0 && k == 1) { int d2 = Rand(4); if ((d2 ^ GhDir[k]) != 2 && MOpen(cx + DX4[d2], cy + DY4[d2])) best = d2; }
            GhDir[k] = best;
        }
        if (gs == 2 && (GhX[k] % 4 || GhY[k] % 4)) gs = 2;
        GhX[k] += DX4[GhDir[k]] * gs; GhY[k] += DY4[GhDir[k]] * gs;
        if (abs(GhX[k] - MPx) < 12 && abs(GhY[k] - MPy) < 12) {
            if (Scared) { AddScore(200); GhX[k] = GhHome[0]; GhY[k] = GhHome[1]; GhDir[k] = 2; SoundPlay(SND_DEFAULT); }
            else { Lives--; SoundPlay(SND_CRITICAL); if (Lives <= 0) Over = 1; else { MazeActors(); Ready = 30; } return; }
        }
    }
    if (!Seeds) { Level++; MazeInit(); Ready = 30; }
}
static void MazeDraw(CANVAS *c)
{
    static const char *muncher[2][12] = {
        { "....####....", "..########..", ".##########.", "####W#######", "#########...", "#######.....", "#######.....", "#########...", "############", ".##########.", "..########..", "....####...." },
        { "....####....", "..########..", ".##########.", "####W#######", "############", "############", "############", "############", "############", ".##########.", "..########..", "....####...." } };
    static const char *gloomy[12] = {
        "....####....", "..########..", ".##########.", ".#WW####WW#.", "##WK####WK##", "############", "############", "############", "############", "############", "##.##..##.##", "#...#..#...#" };
    int x, y, k;
    BYTE wall = CUBE(0, 1, 5);
    CanvasFill(c, 0, 0, GW, GH, C_BLACK);
    for (y = 0; y < 12; y++) for (x = 0; x < 20; x++) {
        char ch = Maze[y][x];
        if (ch == '#') { CanvasFill(c, x * 16 + 2, y * 16 + 2, 12, 12, CUBE(0, 0, 2)); CanvasFill(c, x * 16 + 1, y * 16 + 1, 14, 1, wall); CanvasFill(c, x * 16 + 1, y * 16 + 14, 14, 1, wall); CanvasFill(c, x * 16 + 1, y * 16 + 1, 1, 14, wall); CanvasFill(c, x * 16 + 14, y * 16 + 1, 1, 14, wall); }
        else if (ch == '.') CanvasFill(c, x * 16 + 7, y * 16 + 7, 2, 2, CUBE(5, 4, 3));
        else if (ch == 'o' && (Frame & 4)) CanvasDisc(c, x * 16 + 8, y * 16 + 8, 3, CUBE(5, 2, 4));
    }
    {
        static const BYTE pc[] = { CUBE(1, 5, 1), C_WHITE };
        const char *rows[12];
        int open = (MPx + MPy) / 4 % 2, i;
        for (i = 0; i < 12; i++) {
            static char rot[12][13];
            int j;
            for (j = 0; j < 12; j++) {
                int sx = j, sy = i;
                switch (MDir) { case 2: sx = 11 - j; break; case 1: sx = i; sy = j; break; case 3: sx = i; sy = 11 - j; break; }
                rot[i][j] = muncher[open][sy][sx];
            }
            rot[i][12] = 0; rows[i] = rot[i];
        }
        Dots(rows, 12, MPx + 2, MPy + 2, "#W", pc);
    }
    for (k = 0; k < 3; k++) {
        static const BYTE body[3] = { CUBE(4, 0, 4), CUBE(5, 2, 0), CUBE(0, 3, 4) };
        BYTE gc[3];
        gc[0] = Scared ? (Scared < 30 && (Frame & 2) ? C_WHITE : CUBE(1, 1, 5)) : body[k]; gc[1] = C_WHITE; gc[2] = CUBE(0, 0, 1);
        Dots(gloomy, 12, GhX[k] + 2, GhY[k] + 2, "#WK", gc);
    }
}

/* ======================================================================== Sky Raiders */
#define RAIDC 8
#define RAIDR 4
static BYTE Raider[RAIDR][RAIDC];
static int RaidX, RaidY, RaidDX, GunX, ShotX, ShotY, BombX[4], BombY[4], RaidAnim;
static void RaidLevel(void) { memset(Raider, 1, sizeof(Raider)); RaidX = 20; RaidY = 22 + MIN(Level - 1, 5) * 6; RaidDX = 1; ShotY = -1; { int i; for (i = 0; i < 4; i++) BombY[i] = -1; } }
static void RaidInit(void) { GunX = GW / 2 - 8; RaidLevel(); }
static void RaidStep(void)
{
    int r, c, left = 0, minx = 999, maxx = -1, maxy = -1, i, speed;
    if (Held(SC_LEFT)) GunX -= 4;
    if (Held(SC_RIGHT)) GunX += 4;
    if (GunX < 0) GunX = 0; if (GunX > GW - 16) GunX = GW - 16;
    if ((Pressed(SC_SPACE) || Pressed(SC_CTRL)) && ShotY < 0) { ShotX = GunX + 7; ShotY = 178; }
    if (ShotY >= 0) { ShotY -= 7; if (ShotY < 0) ShotY = -1; }
    for (r = 0; r < RAIDR; r++) for (c = 0; c < RAIDC; c++) if (Raider[r][c]) {
        int x = RaidX + c * 30, y = RaidY + r * 18;
        left++;
        minx = MIN(minx, x); maxx = MAX(maxx, x + 16); maxy = MAX(maxy, y + 10);
        if (ShotY >= 0 && ShotX >= x && ShotX < x + 16 && ShotY >= y && ShotY < y + 10) { Raider[r][c] = 0; ShotY = -1; AddScore(10 * (RAIDR - r) + 10); SoundPlay(SND_DEFAULT); }
    }
    if (!left) { Level++; RaidLevel(); Ready = 30; return; }
    speed = 1 + (32 - left) / 10 + Level / 3;
    if (Frame % 2 == 0) {
        RaidX += RaidDX * speed;
        RaidAnim ^= 1;
        if ((RaidDX > 0 && maxx + speed >= GW - 4) || (RaidDX < 0 && minx - speed <= 4)) { RaidDX = -RaidDX; RaidY += 6; }
    }
    if (maxy >= 172) { Lives = 0; Over = 1; SoundPlay(SND_CRITICAL); return; }
    /* bombs */
    if (Rand(12 - MIN(Level, 8)) == 0) {
        c = Rand(RAIDC);
        for (r = RAIDR - 1; r >= 0; r--) if (Raider[r][c]) {
            for (i = 0; i < 4; i++) if (BombY[i] < 0) { BombX[i] = RaidX + c * 30 + 7; BombY[i] = RaidY + r * 18 + 10; break; }
            break;
        }
    }
    for (i = 0; i < 4; i++) if (BombY[i] >= 0) {
        BombY[i] += 3 + Level / 3;
        if (BombY[i] >= 180 && BombY[i] < 192 && BombX[i] >= GunX && BombX[i] < GunX + 16) { BombY[i] = -1; Lives--; SoundPlay(SND_CRITICAL); if (Lives <= 0) Over = 1; else Ready = 20; }
        else if (BombY[i] >= GH) BombY[i] = -1;
    }
}
static void RaidDraw(CANVAS *cv)
{
    static const char *saucer[2][10] = {
        { "......##........", "....######......", "...########.....", "..##W##W##W##...", ".##############.", "################", "..##..####..##..", ".##..........##.", "................", "................" },
        { "......##........", "....######......", "...########.....", "..##W##W##W##...", ".##############.", "################", "...##.####.##...", "..##........##..", "................", "................" } };
    static const char *gun[10] = { ".......##.......", ".......##.......", "......####......", "..############..", ".##############.", "################", "################", "################", "................", "................" };
    static const BYTE rowc[RAIDR] = { CUBE(5, 1, 4), CUBE(1, 4, 5), CUBE(5, 4, 1), CUBE(1, 5, 2) };
    int r, c, i;
    CanvasFill(cv, 0, 0, GW, GH, CUBE(0, 0, 1));
    for (i = 0; i < 30; i++) cv->Px[(unsigned)((i * 53) % 170) * GW + (i * 97) % GW] = C_GREY;
    for (r = 0; r < RAIDR; r++) for (c = 0; c < RAIDC; c++) if (Raider[r][c]) {
        BYTE col[2];
        col[0] = rowc[r]; col[1] = C_WHITE;
        Dots(saucer[RaidAnim], 10, RaidX + c * 30, RaidY + r * 18, "#W", col);
    }
    { BYTE gc[1]; gc[0] = CUBE(1, 5, 1); Dots(gun, 10, GunX, 182, "#", gc); }
    CanvasFill(cv, 0, 193, GW, 2, CUBE(1, 3, 1));
    if (ShotY >= 0) CanvasFill(cv, ShotX, ShotY, 2, 6, C_YELLOW);
    for (i = 0; i < 4; i++) if (BombY[i] >= 0) { CanvasFill(cv, BombX[i], BombY[i], 2, 5, CUBE(5, 2, 0)); }
}

/* ======================================================================== Road Hopper */
#define LANES 13
#define LH 15
typedef struct { int Speed; int Kind; int Len; int Gap; int Off; } LANE;      /* Kind 0 safe, 1 road, 2 river, 3 the ponds; Off x 16 */
static LANE Lane[LANES];
static int FrX, FrY, FrDead, FrSub, Pond[5], Ponds;
static void HopLevel(void)
{
    static const int kinds[LANES] = { 3, 2, 2, 2, 2, 2, 0, 1, 1, 1, 1, 1, 0 };
    int i;
    for (i = 0; i < LANES; i++) {
        LANE *l = &Lane[i];
        l->Kind = kinds[i];
        l->Speed = (l->Kind == 1 || l->Kind == 2) ? ((i % 2) ? 1 : -1) * (8 + (i * 5) % 12 + Level * 3) : 0;
        l->Len = l->Kind == 2 ? 40 + (i * 13) % 30 : l->Kind == 1 ? (i % 3 == 0 ? 34 : 18) : 0;
        l->Gap = l->Kind == 2 ? 50 + (i * 7) % 30 - MIN(Level * 4, 20) : 60 + (i * 11) % 40 - MIN(Level * 4, 24);
        l->Off = Rand(200) * 16;
    }
    memset(Pond, 0, sizeof(Pond)); Ponds = 0;
}
static void FrogReset(void) { FrX = GW / 2 - 8; FrY = (LANES - 1) * LH; FrDead = 0; }
static void HopInit(void) { HopLevel(); FrogReset(); }
static BOOL OnThing(LANE *l, int x)     /* a car or log covers x? */
{
    int per = l->Len + l->Gap, p = ((x - l->Off / 16) % per + per) % per;
    return p < l->Len;
}
static void HopStep(void)
{
    int i, row;
    for (i = 0; i < LANES; i++) { Lane[i].Off += Lane[i].Speed; }
    if (FrDead) { if (--FrDead == 0) { if (Lives > 0) FrogReset(); else Over = 1; } return; }
    if (Pressed(SC_UP)) FrY -= LH;
    if (Pressed(SC_DOWN) && FrY < (LANES - 1) * LH) FrY += LH;
    if (Pressed(SC_LEFT)) FrX -= 16;
    if (Pressed(SC_RIGHT)) FrX += 16;
    if (FrX < 0) FrX = 0; if (FrX > GW - 16) FrX = GW - 16;
    row = FrY / LH;
    if (Pressed(SC_UP)) AddScore(5);
    if (row < 0) row = 0;
    if (Lane[row].Kind == 2) {          /* the river: on a log, carried with it; off one, in the water */
        if (!OnThing(&Lane[row], FrX + 8)) { FrDead = 24; Lives--; SoundPlay(SND_CRITICAL); return; }
        FrSub += Lane[row].Speed; FrX += FrSub / 16; FrSub %= 16;
        if (FrX < -4 || FrX > GW - 12) { FrDead = 24; Lives--; SoundPlay(SND_CRITICAL); return; }
    }
    if (Lane[row].Kind == 1 && (OnThing(&Lane[row], FrX + 3) || OnThing(&Lane[row], FrX + 13))) { FrDead = 24; Lives--; SoundPlay(SND_CRITICAL); return; }
    if (Lane[row].Kind == 3) {          /* the ponds: five gaps along the top */
        int p = (FrX + 8) / 64;
        if (p >= 0 && p < 5 && !Pond[p] && (FrX + 8) % 64 >= 16 && (FrX + 8) % 64 < 48) {
            Pond[p] = 1; Ponds++; AddScore(200); SoundPlay(SND_NOTIFY);
            if (Ponds == 5) { Level++; AddScore(500); HopLevel(); Ready = 30; }
            FrogReset();
        } else { FrDead = 24; Lives--; SoundPlay(SND_CRITICAL); }
    }
}
static void HopDraw(CANVAS *cv)
{
    static const char *frog[12] = { "..##......##....", ".#WW#....#WW#...", ".#WK######WK#...", "..##########....", ".############...", "##.########.##..", "#..########..#..", "...##.##.##.....", "..##......##....", ".##........##...", "................", "................" };
    int i, x;
    for (i = 0; i < LANES; i++) {
        LANE *l = &Lane[i];
        int y = i * LH;
        BYTE bg = l->Kind == 0 ? CUBE(2, 1, 3) : l->Kind == 1 ? CUBE(1, 1, 1) : l->Kind == 2 ? CUBE(0, 1, 4) : CUBE(0, 3, 0);
        CanvasFill(cv, 0, y, GW, LH, bg);
        if (l->Kind == 1) for (x = (Frame * 0) % 20; x < GW; x += 20) CanvasFill(cv, x, y + LH - 1, 10, 1, CUBE(4, 4, 2));
        if (l->Kind == 3) for (x = 0; x < 5; x++) { CanvasFill(cv, x * 64 + 16, y + 2, 32, LH - 2, CUBE(0, 1, 4)); if (Pond[x]) { BYTE fc[3]; fc[0] = CUBE(1, 5, 1); fc[1] = C_WHITE; fc[2] = C_BLACK; Dots(frog, 12, x * 64 + 24, y + 2, "#WK", fc); } }
        if (l->Kind == 1 || l->Kind == 2) {
            int per = l->Len + l->Gap, start = ((l->Off / 16) % per + per) % per - per;
            for (x = start; x < GW; x += per) {
                if (l->Kind == 2) { CanvasFill(cv, x, y + 2, l->Len, LH - 4, CUBE(3, 2, 0)); CanvasFill(cv, x + 2, y + 4, l->Len - 4, 1, CUBE(4, 3, 1)); }
                else {
                    BYTE cc = i % 3 == 0 ? CUBE(5, 4, 0) : i % 3 == 1 ? CUBE(5, 0, 0) : CUBE(0, 3, 5);
                    CanvasFill(cv, x, y + 3, l->Len, LH - 6, cc); CanvasFill(cv, x + 3, y + 1, l->Len - 6, 2, C_BLACK); CanvasFill(cv, x + 3, y + LH - 3, l->Len - 6, 2, C_BLACK);
                    CanvasFill(cv, x + (l->Speed > 0 ? l->Len - 6 : 2), y + 4, 4, LH - 8, CUBE(4, 5, 5));
                }
            }
        }
    }
    if (!FrDead || (Frame & 2)) { BYTE fc[3]; fc[0] = FrDead ? CUBE(5, 0, 0) : CUBE(1, 5, 1); fc[1] = C_WHITE; fc[2] = C_BLACK; Dots(frog, 12, FrX, FrY + 2, "#WK", fc); }
}

/* ======================================================================== the cabinet */
static AGAME Games[5] = {
    { "Star Rocks", ICO_G_ROCKS, RocksInit, RocksStep, RocksDraw,
      "Shoot the rocks to pieces before they hit you.\n\nLeft and Right turn the ship, Up pushes it forward, Space fires. "
      "A big rock breaks into two smaller ones; the smallest go for good. The ship goes round off one side of the screen and back on the other." },
    { "Brick Blaster", ICO_G_BRICKS, BricksInit, BricksStep, BricksDraw,
      "Knock down the whole wall with the ball.\n\nLeft and Right move the paddle (or the mouse does); Space or a click sends the ball off. "
      "Where the ball hits the paddle decides which way it goes: the ends send it out wide. Don't let it past you." },
    { "Maze Muncher", ICO_G_MUNCH, MazeInit, MazeStep, MazeDraw,
      "Eat every seed in the maze while the three Gloomies hunt you.\n\nThe arrow keys steer. "
      "The big pink berries turn the Gloomies blue for a while: then you can eat them, and they float home." },
    { "Sky Raiders", ICO_G_RAIDERS, RaidInit, RaidStep, RaidDraw,
      "The saucers come down a row at a time: shoot them all before they land.\n\nLeft and Right move the cannon, Space fires (one shot at a time). "
      "Dodge the bombs they drop. The fewer are left, the faster they go." },
    { "Road Hopper", ICO_G_FROG, HopInit, HopStep, HopDraw,
      "Get the frog across the road and the river to the five ponds at the top.\n\nEach arrow key is one hop. "
      "Keep out of the traffic; in the river, ride the logs - the water's too deep to swim. Fill all five ponds to go on." } };

static void HiLoad(void)
{
    char p[100];
    FILE *f;
    AppDataPath(p, "x.HI");
    if ((f = fopen(p, "r")) != NULL) { fscanf(f, "%ld %ld %ld %ld %ld", &Hi[0], &Hi[1], &Hi[2], &Hi[3], &Hi[4]); fclose(f); }
}
static void HiSave(void)
{
    char p[100];
    FILE *f;
    AppDataPath(p, "x.HI");
    if ((f = fopen(p, "w")) != NULL) { fprintf(f, "%ld %ld %ld %ld %ld\n", Hi[0], Hi[1], Hi[2], Hi[3], Hi[4]); fclose(f); }
}

static void NewGame(void)
{
    if (Cur < 0) return;
    Score = 0; Lives = 3; Level = 1; Over = 0; Paused = 0; Ready = 30; Frame = 0;
    Games[Cur].Init();
}

static void Render(void)
{
    char s[60];
    Games[Cur].Draw(&Cv);
    sprintf(s, "%06ld", Score); CText(4, 1, s, C_WHITE);
    sprintf(s, "HI %06ld", Hi[Cur]); CText(GW / 2 - 34, 1, s, CUBE(5, 4, 2));
    sprintf(s, "L%d", Level); CText(GW - 60, 1, s, C_AQUA);
    { int i; for (i = 0; i < Lives && i < 5; i++) CanvasFill(&Cv, GW - 30 + i * 6, 5, 4, 4, CUBE(1, 5, 1)); }
    if (Over == 1) { CCenter(80, "GAME OVER", C_RED); CCenter(100, "F2 or Space plays again", C_WHITE); }
    else if (Over == 2) { CCenter(70, Games[Cur].Name, C_YELLOW); CCenter(96, "Press Space to play", C_WHITE); CCenter(116, "(Help, How to Play says how)", C_GREY); }
    else if (Paused) CCenter(90, "PAUSED - P goes on", C_WHITE);
    else if (Ready) { sprintf(s, "LEVEL %d - GET READY", Level); CCenter(90, s, C_YELLOW); }
}

static void CabShowCanvas(WIN *w)
{
    int j;
    if (Scale == 1) { CanvasShow(&Cv, w, 0, 0); return; }
    {
        static BYTE row[GW * 2];
        for (j = 0; j < GH; j++) {
            const BYTE FAR *s = Cv.Px + (unsigned)j * GW;
            int i;
            for (i = 0; i < GW; i++) row[i * 2] = row[i * 2 + 1] = s[i];
            BlitRow(w->Client.x, w->Client.y + j * 2, GW * 2, row, FALSE);
            BlitRow(w->Client.x, w->Client.y + j * 2 + 1, GW * 2, row, FALSE);
        }
    }
}
void CabPaint(WIN *w) { if (Cur >= 0 && Cv.Px) { Render(); CabShowCanvas(w); } }

void CabTimer(WIN *w)
{
    static DWORD last;
    DWORD t = Ticks();
    if (t == last || Cur < 0 || !Cv.Px || w != Active || w->Minimized) { if (w != Active) memset(Was, 0, sizeof(Was)); return; }
    last = t;
    Frame++;
    if (Over) {
        if (Pressed(SC_SPACE)) { if (Over == 1) HiSave(); NewGame(); }
    } else if (!Paused) {
        if (Ready) Ready--;
        else {
            int ol = Lives;
            Games[Cur].Step();
            if (Over == 1 || (Lives < ol && Lives <= 0)) { Over = 1; HiSave(); }
        }
    }
    { int i; for (i = 0; i < 128; i++) { Was[i] = KeyHit[i]; KeyHit[i] = 0; } }
    InvalidateClient(w, 0, 0, GW * Scale, GH * Scale);
}

enum { A_NEW = 300, A_PAUSE, A_DOUBLE, A_CLOSE, A_HOW, A_ABOUT, A_GAME = 320 };
static MENUITEM CabGame[] = { { "&New Game\tF2", A_NEW, -1 }, { "&Pause\tP", A_PAUSE, -1 }, { "&Double Size", A_DOUBLE, -1 }, { "-" },
    { "Star &Rocks", A_GAME + 0, -1 }, { "&Brick Blaster", A_GAME + 1, -1 }, { "&Maze Muncher", A_GAME + 2, -1 }, { "&Sky Raiders", A_GAME + 3, -1 }, { "Road &Hopper", A_GAME + 4, -1 },
    { "-" }, { "&Close", A_CLOSE, -1 }, { NULL } };
static MENUITEM CabHelp[] = { { "&How to Play", A_HOW, -1 }, { "-" }, { "&About Apex Arcade", A_ABOUT, -1 }, { NULL } };
static MENU CabMenu[] = { { "&Game", CabGame }, { "&Help", CabHelp }, { NULL } };

static void PlayGame(int g);
static void CabSize(WIN *w)
{
    int cw = GW * Scale, ch = GH * Scale;
    WinMove(w, w->R.x, w->R.y, 2 * FRAME + cw, 2 * FRAME + CAPTION + MENUH + ch);
    if (w->R.x + w->R.w > ScreenW) WinMove(w, MAX(0, ScreenW - w->R.w), w->R.y, w->R.w, w->R.h);
    if (w->R.y + w->R.h > WorkArea.h) WinMove(w, w->R.x, MAX(0, WorkArea.h - w->R.h), w->R.w, w->R.h);
    InvalidateWin(w);
}
void CabCommand(WIN *w, int Id)
{
    if (Id == A_NEW) { NewGame(); Over = 0; }
    if (Id == A_PAUSE && !Over) Paused = !Paused;
    if (Id == A_DOUBLE) { Scale = Scale == 1 ? 2 : 1; if (Scale == 2 && (GW * 2 + 2 * FRAME > ScreenW || GH * 2 + 60 > WorkArea.h)) Scale = 1; CabSize(w); }
    if (Id >= A_GAME && Id < A_GAME + 5) PlayGame(Id - A_GAME);
    if (Id == A_CLOSE) WinClose(w);
    if (Id == A_HOW && Cur >= 0) MessageBox(w, Games[Cur].Name, Games[Cur].How, Games[Cur].Icon, MB_OK);
    if (Id == A_ABOUT) AppAbout(w);
}
BOOL CabKey(WIN *w, int k)
{
    int a = k & 0xFF;
    if (k == K_F2) { CabCommand(w, A_NEW); return TRUE; }
    if (a == 'p' || a == 'P') { CabCommand(w, A_PAUSE); return TRUE; }
    if (k == K_ESC) { if (!Over) Paused = 1; return TRUE; }
    /* the keys the games steer by: theirs, not the window's */
    return k == K_LEFT || k == K_RIGHT || k == K_UP || k == K_DOWN || a == ' ';
}
BOOL CabClose(WIN *w) { (void)w; HiSave(); return TRUE; }
void CabDestroy(WIN *w) { (void)w; Cab = NULL; CanvasFree(&Cv); }

static void PlayGame(int g)
{
    WIN *w = Cab;
    if (g < 0 || g > 4) g = 0;
    if (!w) {
        int cw, ch;
        if (!Cv.Px && !CanvasMake(&Cv, GW, GH)) { MessageBox(NULL, "Apex Arcade", "There isn't enough memory for the arcade.", ICO_ERROR, MB_OK); return; }
        Scale = ScreenW >= 1024 ? 2 : 1;
        cw = GW * Scale; ch = GH * Scale;
        w = WinCreate("Apex Arcade", Games[g].Icon, MAX(0, (ScreenW - cw) / 2 - FRAME), MAX(0, (WorkArea.h - ch) / 2 - 40), 2 * FRAME + cw, 2 * FRAME + CAPTION + MENUH + ch, WS_CAPTION | WS_MINBOX | WS_CLOSEBOX);
        if (!w) return;
        Cab = w;
        w->Menu = CabMenu;
        w->Paint = CabPaint; w->Timer = CabTimer; w->Command = CabCommand; w->Key = CabKey; w->Close = CabClose; w->Destroy = CabDestroy;
        WinLayout(w);
        WinShow(w);
    }
    Cur = g;
    w->Icon = Games[g].Icon;
    { char t[64]; sprintf(t, "Apex Arcade - %s", Games[g].Name); WinSetTitle(w, t); }
    NewGame();
    Over = 2;                   /* (the title, until Space) */
    WinActivate(w);
    InvalidateWin(w);
}

/* ------------------------------------------------------------------ the chooser */
static WIN *Hall;
static int HallHot = -1;
static const char *Blurbs[] = { "Shoot the tumbling rocks to pieces.", "Knock down the wall with the ball.", "Eat the seeds, dodge the Gloomies.",
    "Stop the saucers before they land.", "Hop over the road and the river." };
void HallPaint(WIN *w)
{
    RECT c = w->Client;
    int i;
    char s[40];
    FillRect(c.x, c.y, c.w, c.h, CUBE(0, 0, 1));
    DrawText(FontBig.Bits ? &FontBig : &FontBold, c.x + 12, c.y + 8, "Apex Arcade", CUBE(5, 4, 0));
    for (i = 0; i < 5; i++) {
        int y = c.y + 48 + i * 46;
        if (i == HallHot) FillRect(c.x + 6, y - 4, c.w - 12, 44, CUBE(1, 0, 3));
        DrawPic(&Icon32[Games[i].Icon], c.x + 14, y);
        DrawText(&FontBold, c.x + 56, y + 2, Games[i].Name, C_WHITE);
        DrawText(&FontUi, c.x + 56, y + 18, Blurbs[i], CUBE(3, 4, 5));
        sprintf(s, "Best: %ld", Hi[i]);
        DrawText(&FontUi, c.x + c.w - 90, y + 2, s, CUBE(5, 4, 2));
    }
}
void HallMouse(WIN *w, int Ev, int x, int y)
{
    int i = (y - 44) / 46;
    if (y < 44 || i > 4) i = -1;
    if (i != HallHot && (Ev == M_DOWN || Ev == M_DBL)) { HallHot = i; InvalidateWin(w); }
    if ((Ev == M_DBL || Ev == M_UP) && i >= 0 && i == HallHot) PlayGame(i);
    (void)x;
}
BOOL HallKey(WIN *w, int k)
{
    if (k == K_DOWN) HallHot = HallHot < 4 ? HallHot + 1 : 4;
    else if (k == K_UP) HallHot = HallHot > 0 ? HallHot - 1 : 0;
    else if (k == K_ENTER && HallHot >= 0) { PlayGame(HallHot); return TRUE; }
    else return FALSE;
    InvalidateWin(w);
    return TRUE;
}
void HallDestroy(WIN *w) { (void)w; Hall = NULL; }
static void OpenHall(void)
{
    WIN *w;
    if (Hall) { WinRestore(Hall); WinActivate(Hall); return; }
    w = WinCreate("Apex Arcade", ICO_ARCADE, MAX(0, (ScreenW - 400) / 2), MAX(0, (WorkArea.h - 300) / 2), 2 * FRAME + 400, 2 * FRAME + CAPTION + 48 + 5 * 46 + 6, WS_CAPTION | WS_MINBOX | WS_CLOSEBOX);
    if (!w) return;
    Hall = w;
    w->Paint = HallPaint; w->Mouse = HallMouse; w->Key = HallKey; w->Destroy = HallDestroy;
    WinShow(w);
}

static void Open(const char *Arg)
{
    Trig();
    HiLoad();
    if (!strnicmp(Arg, "/GAME:", 6)) PlayGame(atoi(Arg + 6)); else OpenHall();
}
static MENUITEM Start[] = { { "Star &Rocks", 4000, ICO_G_ROCKS }, { "&Brick Blaster", 4001, ICO_G_BRICKS }, { "&Maze Muncher", 4002, ICO_G_MUNCH },
    { "&Sky Raiders", 4003, ICO_G_RAIDERS }, { "Road &Hopper", 4004, ICO_G_FROG }, { "-", 0, -1 }, { "The &Arcade", 4005, ICO_ARCADE }, { NULL } };
static void StartCmd(int Id) { if (Id >= 4000 && Id <= 4004) PlayGame(Id - 4000); if (Id == 4005) OpenHall(); }

XAPP App = { "Apex Arcade", ICO_ARCADE, NULL, Start, StartCmd, Open,
    "Five arcade games: Star Rocks, Brick Blaster, Maze Muncher, Sky Raiders and Road Hopper.\n\n"
    "Pick one in the arcade's window (or on the Start menu here). The arrow keys steer and Space fires in all of them; "
    "P pauses, F2 starts again. Game, Double Size shows the game twice as big (on a quick computer).\n\n"
    "Each game keeps your best score." };
