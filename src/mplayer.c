/*
 * mplayer.c - Media Player: plays a .WAV file (PCM, 8 or 16 bits, mono or stereo) through the sound
 * card's driver, streamed from the disk; a position slider to move about in it, Play, Pause, Stop.
 */
#include "a97.h"
#include "apps.h"

enum { MP_OPEN = 1, MP_EXIT, MP_ABOUT, MP_PLAY = 10, MP_PAUSE, MP_STOP, MP_POS = 20, MP_TIME = 21, MP_NAME = 22 };

static MENUITEM MpFile[] = { { "&Open...\tCtrl+O", MP_OPEN, -1 }, { "-", 0, -1 }, { "E&xit", MP_EXIT, -1 }, { NULL } };
static MENUITEM MpHelp[] = { { "&About Media Player", MP_ABOUT, -1 }, { NULL } };
static MENU MpMenu[] = { { "&File", MpFile }, { "&Help", MpHelp }, { NULL } };

static WIN *Player;
static char MpPath[96], MpTime[40], MpName[80];

static void FmtTime(char *Out, DWORD Samples)
{
    WORD r = MediaRate() ? MediaRate() : 11025;
    DWORD tenths = Samples * 10 / r;
    sprintf(Out, "%lu:%02lu.%lu", tenths / 600, tenths / 10 % 60, tenths % 10);
}

static void MpUpdate(WIN *w)
{
    CTRL *s = FindCtrl(w, MP_POS);
    DWORD len = MediaLength(), pos = MediaPosition();
    char a[16], b[16], t[40];
    int v = len ? (int)(pos * 1000 / len) : 0;
    if (s && v != s->Value && !(MouseButtons & 1)) { s->Value = v; CtrlInvalidate(w, s); }     /* (not while it's dragged) */
    FmtTime(a, pos); FmtTime(b, len);
    sprintf(t, "%s / %s", a, b);
    if (strcmp(t, MpTime)) { strcpy(MpTime, t); InvalidateClient(w, 30, 8, 290, 36); }
}

static void MpLoad(WIN *w, const char *Path)
{
    char *base;
    if (!MediaOpen(Path)) {
        MessageBox(w, "Media Player", "That isn't a sound file Media Player can play.\n\nIt plays .WAV files: PCM, 8 or 16 bits, mono or stereo.", ICO_WARN, MB_OK);
        return;
    }
    strcpy(MpPath, Path);
    base = strrchr(MpPath, '\\');
    sprintf(MpName, "%s", base ? base + 1 : MpPath);
    sprintf(w->Title, "%.40s - Media Player", MpName);
    InvalidateWin(w);
    if (TaskbarChanged) TaskbarChanged();
    MpUpdate(w);
}

static void MpPlay(WIN *w)
{
    if (!MpPath[0]) { char p[96] = ""; if (FileDialog(w, FALSE, "Open", "*.WAV", p)) MpLoad(w, p); if (!MpPath[0]) return; }
    if (!SoundCanPlayWav()) {
        MessageBox(w, "Media Player", "Media Player needs a sound card that plays digital sound: a Sound Blaster\n(Pro, 16 or AWE32) or a Sound Blaster PCI 128.", ICO_INFO, MB_OK);
        return;
    }
    MediaPlay();
}

static void MpCommand(WIN *w, int Id)
{
    switch (Id) {
    case MP_OPEN: { char p[96] = ""; if (FileDialog(w, FALSE, "Open", "*.WAV", p)) { MpLoad(w, p); MpPlay(w); } break; }
    case MP_EXIT: WinClose(w); break;
    case MP_ABOUT: OpenAbout(w, "Media Player", ICO_MPLAYER); break;
    case MP_PLAY: MpPlay(w); break;
    case MP_PAUSE: if (MediaState() == 1) MediaPause(); else if (MediaState() == 2) MediaPlay(); break;
    case MP_STOP: MediaStop(); MpUpdate(w); break;
    case MP_POS: {
        CTRL *s = FindCtrl(w, MP_POS);
        MediaSeek(MediaLength() * (DWORD)s->Value / 1000);
        MpUpdate(w);
        break; }
    }
}

static BOOL MpKey(WIN *w, int Key)
{
    if ((Key & 0xFF) == 15) { MpCommand(w, MP_OPEN); return TRUE; }      /* Ctrl+O */
    if ((Key & 0xFF) == ' ') { MpCommand(w, MediaState() == 1 ? MP_PAUSE : MP_PLAY); return TRUE; }
    return FALSE;
}

static void MpTimer(WIN *w) { MpUpdate(w); }
static void MpDestroy(WIN *w) { MediaStop(); Player = NULL; (void)w; }

static void MpPaint(WIN *w)
{
    /* the display: a dark panel with the file's name and the time */
    RECT c = w->Client;
    int x = c.x + 10, y = c.y + 8;
    FillRect(x, y, c.w - 20, 36, C_BLACK);
    Bevel1(x - 1, y - 1, c.w - 18, 38, TRUE);
    DrawPic(&Icon16[ICO_WAV], x + 6, y + 10);
    DrawTextFit(&FontUi, x + 28, y + 4, MpName[0] ? MpName : "(no file: File, Open...)", C_LIME, c.w - 60);
    DrawText(&FontFixed, x + 28, y + 19, MpTime, C_LIME);
}

void OpenMediaPlayer(const char *Path)
{
    WIN *w;
    if (Player) { WinActivate(Player); if (Path) { MediaStop(); MpLoad(Player, Path); MpPlay(Player); } return; }
    w = WinCreate("Media Player", ICO_MPLAYER, 120, 90, 2 * FRAME + 340, 2 * FRAME + CAPTION + MENUH + 124, WS_CAPTION | WS_CLOSEBOX | WS_MINBOX | WS_DIALOG);
    if (!w) return;
    Player = w;
    w->Menu = MpMenu;
    WinLayout(w);
    w->Command = MpCommand; w->Key = MpKey; w->Timer = MpTimer; w->Destroy = MpDestroy; w->Paint = MpPaint;
    MpName[0] = 0; MpPath[0] = 0; strcpy(MpTime, "0:00.0 / 0:00.0");
    {
        CTRL *s = AddCtrl(w, CT_SLIDER, MP_POS, 8, 50, 324, 22, "");
        s->Min = 0; s->Max = 1000; s->Value = 0;
    }
    AddCtrl(w, CT_BUTTON, MP_PLAY, 10, 82, 70, 25, "&Play");
    AddCtrl(w, CT_BUTTON, MP_PAUSE, 86, 82, 70, 25, "Pa&use");
    AddCtrl(w, CT_BUTTON, MP_STOP, 162, 82, 70, 25, "&Stop");
    AddCtrl(w, CT_BUTTON, MP_OPEN, 252, 82, 80, 25, "&Open...");
    WinShow(w);
    if (Path) { MpLoad(w, Path); MpPlay(w); }
}
