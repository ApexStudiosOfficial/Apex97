/*
 * cpl2.c - more of Control Panel: Add/Remove Programs, Multimedia (the volume, the devices) and System
 * Properties (General, Device Manager, Performance); and the taskbar's volume control.
 *
 * What's installed is known from HomeDir\UNINST\*.UNI, which each Setup writes: Name=, Icon=, then the
 * File= and Dir= it put there (Dir= last, emptied first). Apex Office 97 and Apex Plus! 97 installed by
 * an older Setup have no record; they're found where they are.
 */
#include "apps.h"
#include <direct.h>
#include <io.h>

/* ------------------------------------------------------------------ Add/Remove Programs */
#define MAXPROG 16
typedef struct { char Name[40]; char Uni[80]; int Icon; int Kind; } PROG;     /* Kind 0 a record, 1 Office (none), 2 Plus (none) */
static PROG Progs[MAXPROG];
static const char *ProgList[MAXPROG];
static int ProgIcon[MAXPROG], NProg;

static void ArScan(void)
{
    struct find_t f;
    char spec[96];
    BOOL office = FALSE, plus = FALSE;
    NProg = 0;
    sprintf(spec, "%s\\UNINST\\*.UNI", HomeDir);
    if (_dos_findfirst(spec, _A_NORMAL | _A_ARCH | _A_RDONLY, &f) == 0) do {
        PROG *p = &Progs[NProg];
        FILE *u;
        char line[100];
        sprintf(p->Uni, "%s\\UNINST\\%s", HomeDir, f.name);
        strcpy(p->Name, f.name); p->Icon = ICO_APP; p->Kind = 0;
        if ((u = fopen(p->Uni, "r")) != NULL) {
            while (fgets(line, sizeof(line), u)) {
                line[strcspn(line, "\r\n")] = 0;
                if (!strncmp(line, "Name=", 5)) { strncpy(p->Name, line + 5, 39); p->Name[39] = 0; }
                if (!strncmp(line, "Icon=", 5)) p->Icon = atoi(line + 5);
            }
            fclose(u);
        }
        if (!stricmp(f.name, "OFFICE.UNI")) office = TRUE;
        if (!stricmp(f.name, "PLUS.UNI")) plus = TRUE;
        if (++NProg >= MAXPROG - 2) break;
    } while (_dos_findnext(&f) == 0);
    if (!office && OfficeInstalled()) { PROG *p = &Progs[NProg++]; strcpy(p->Name, "Apex Office 97"); p->Icon = ICO_OFFICE; p->Kind = 1; p->Uni[0] = 0; }
    if (!plus && ThemesInstalled()) { PROG *p = &Progs[NProg++]; strcpy(p->Name, "Apex Plus! 97"); p->Icon = ICO_THEMES; p->Kind = 2; p->Uni[0] = 0; }
    {   /* in name order */
        int i, j;
        for (i = 0; i < NProg; i++) for (j = i + 1; j < NProg; j++) if (stricmp(Progs[j].Name, Progs[i].Name) < 0) { PROG t = Progs[i]; Progs[i] = Progs[j]; Progs[j] = t; }
        for (i = 0; i < NProg; i++) { ProgList[i] = Progs[i].Name; ProgIcon[i] = Progs[i].Icon >= 0 && Progs[i].Icon < ICO_COUNT && Icon16[Progs[i].Icon].Bits ? Progs[i].Icon : ICO_APP; }
    }
}

/* every file in a folder deleted, then the folder */
static void Empty(const char *Dir)
{
    struct find_t f;
    char spec[96], p[96];
    sprintf(spec, "%s\\*.*", Dir);
    if (_dos_findfirst(spec, _A_NORMAL | _A_ARCH | _A_RDONLY | _A_HIDDEN, &f) == 0) do {
        sprintf(p, "%s\\%s", Dir, f.name);
        _dos_setfileattr(p, _A_NORMAL);
        remove(p);
    } while (_dos_findnext(&f) == 0);
    rmdir(Dir);
}

static BOOL ArRemove(PROG *p)
{
    char line[100];
    FILE *u;
    if (p->Kind == 1) {         /* Apex Office 97 from an older Setup: its folder (APEXOFF.PTH says where) */
        char d[80] = "C:\\APEXOFF", pth[96];
        sprintf(pth, "%s\\APEXOFF.PTH", HomeDir);
        if ((u = fopen(pth, "r")) != NULL) { if (fgets(d, sizeof(d), u)) d[strcspn(d, "\r\n ")] = 0; fclose(u); }
        sprintf(line, "%s\\MAIL", d); Empty(line);
        Empty(d);
        remove(pth);
        return TRUE;
    }
    if (p->Kind == 2) {         /* Apex Plus! 97 from an older Setup: the themes folder */
        sprintf(line, "%s\\THEMES", HomeDir); Empty(line);
    } else if ((u = fopen(p->Uni, "r")) != NULL) {
        static char dirs[8][80];
        int nd = 0, i;
        while (fgets(line, sizeof(line), u)) {
            line[strcspn(line, "\r\n")] = 0;
            if (!strncmp(line, "File=", 5)) { _dos_setfileattr(line + 5, _A_NORMAL); remove(line + 5); }
            if (!strncmp(line, "Dir=", 4) && nd < 8) strcpy(dirs[nd++], line + 4);
            if (!strncmp(line, "Restore=", 8)) {       /* a file it replaced: the one kept (.OLD) goes back */
                char old[96], *e;
                strcpy(old, line + 8); e = strrchr(old, '.'); if (e) strcpy(e, ".OLD");
                if (!access(old, 0)) { remove(line + 8); rename(old, line + 8); }
            }
            if (!strncmp(line, "Menu=", 5)) {          /* its entry on the Programs menu */
                int i;
                StartUserLoad();
                for (i = 0; i < NUser; i++) if (!stricmp(UserName_[i], line + 5)) {
                    for (; i < NUser - 1; i++) { strcpy(UserName_[i], UserName_[i + 1]); strcpy(UserPath[i], UserPath[i + 1]); UserIcon[i] = UserIcon[i + 1]; }
                    NUser--; StartUserSave(); break;
                }
            }
        }
        fclose(u);
        for (i = nd - 1; i >= 0; i--) Empty(dirs[i]);
        remove(p->Uni);
    }
    /* a desktop theme's pieces that went with it */
    if (Set.Wallpaper[0] || Set.Cursors[0] || Set.Icons[0]) {
        char t[96];
        sprintf(t, "%s\\THEMES\\%s", HomeDir, Set.Wallpaper); if (Set.Wallpaper[0] && access(t, 0)) Set.Wallpaper[0] = 0;
        sprintf(t, "%s\\THEMES\\%s", HomeDir, Set.Cursors); if (Set.Cursors[0] && access(t, 0)) { Set.Cursors[0] = 0; CursorsReload(); }
        sprintf(t, "%s\\THEMES\\%s", HomeDir, Set.Icons); if (Set.Icons[0] && access(t, 0)) { Set.Icons[0] = 0; IconsReload(); }
        if (Set.Scheme == 5) Set.Scheme = 0;
        WallReload(); ApplyScheme(); SettingsSave();
        Invalidate(MkRect(0, 0, ScreenW, ScreenH));
    }
    return TRUE;
}

static void ArFill(WIN *w)
{
    CTRL *c = FindCtrl(w, 10);
    ArScan();
    c->Items = ProgList; c->Icons = ProgIcon; c->Count = NProg;
    if (c->Value >= NProg) c->Value = NProg - 1;
    if (c->Value < 0 && NProg) c->Value = 0;
    if (NProg) FindCtrl(w, 12)->Flags &= ~CF_GREY; else FindCtrl(w, 12)->Flags |= CF_GREY;
    InvalidateWin(w);
}

static void HxInstall(WIN *w);
static void HxStatus(WIN *w);

void ArCommand(WIN *w, int Id)
{
    CTRL *c = FindCtrl(w, 10);
    if (Id == 11) {             /* Install...: a floppy's Setup */
        if (MessageBox(w, "Install Program From Floppy Disk", "Insert the program's first installation floppy disk\ninto drive A, then click OK.", ICO_FLOPPY, MB_OKCANCEL) != ID_OK) return;
        if (!access("A:\\SETUP.EXE", 0)) { WinDestroy(w); RunProgram("A:\\SETUP.EXE"); }
        else if (!access("A:\\INSTALL.EXE", 0)) { WinDestroy(w); RunProgram("A:\\INSTALL.EXE"); }
        else MessageBox(w, "Install Program From Floppy Disk", "There's no installation program (SETUP or INSTALL) on the disk in drive A.", ICO_WARN, MB_OK);
        return;
    }
    if (Id == 12 && c->Value >= 0 && c->Value < NProg) {
        char m[120];
        PROG *p = &Progs[c->Value];
        sprintf(m, "Are you sure you want to remove '%s' and all of its parts?", p->Name);
        if (MessageBox(w, "Confirm File Deletion", m, ICO_QUESTION, MB_YESNO) != ID_YES) return;
        CursorSet(CUR_WAIT);
        ArRemove(p);
        CursorSet(CUR_ARROW);
        sprintf(m, "'%s' has been removed.", p->Name);
        MessageBox(w, "Remove Programs", m, ICO_INFO, MB_OK);
        ArFill(w);
        return;
    }
    if (Id == 43) HxInstall(w);
    if (Id == 44 && MessageBox(w, "Windows Program Support", "Remove Windows program support (the HX DOS Extender)?", ICO_QUESTION, MB_YESNO) == ID_YES) {
        char d[96]; sprintf(d, "%s\\HX", HomeDir); Empty(d); HxStatus(w);
    }
    if (Id == ID_OK || Id == ID_CANCEL) WinDestroy(w);
}

/* the Apex97 Setup tab: Windows program support (the HX DOS Extender, freeware by Japheth; not on Apex97's
   disks - from a disk or folder that has its runtime files) */
static void HxStatus(WIN *w)
{
    char p[96];
    BOOL on = HxPath(p);
    CTRL *c = FindCtrl(w, 42);
    strcpy(c->Text, on ? "Installed, in C:\\APEX97\\HX." : "Not installed.");
    if (on) FindCtrl(w, 44)->Flags &= ~CF_GREY; else FindCtrl(w, 44)->Flags |= CF_GREY;
    InvalidateWin(w);
}

static BOOL CopyFile(const char *From, const char *To)
{
    static BYTE buf[4096];
    FILE *a = fopen(From, "rb"), *b;
    size_t n;
    if (!a) return FALSE;
    if (!(b = fopen(To, "wb"))) { fclose(a); return FALSE; }
    while ((n = fread(buf, 1, sizeof(buf), a)) > 0) if (fwrite(buf, 1, n, b) != n) { fclose(a); fclose(b); return FALSE; }
    fclose(a); fclose(b);
    return TRUE;
}

static void HxInstall(WIN *w)
{
    static char from[64] = "A:\\";
    char spec[96], dir[96], a[96], b[96], m[160];
    struct find_t f;
    int n = 0;
    if (!InputBox(w, "Install Windows Program Support", "Where are the HX DOS Extender's runtime files (DPMILD32.EXE,\nHDPMI32.EXE, DKRNL32.DLL ...)? A floppy disk or a folder:", from, sizeof(from)) || !from[0]) return;
    if (from[strlen(from) - 1] == '\\') from[strlen(from) - 1] = 0;
    sprintf(spec, "%s\\DPMILD32.EXE", from);
    if (access(spec, 0)) {
        sprintf(spec, "%s\\BIN\\DPMILD32.EXE", from);
        if (access(spec, 0)) { MessageBox(w, "Install Windows Program Support", "DPMILD32.EXE isn't there (nor in a BIN folder there).\n\nHX's runtime package (HXRT) has it.", ICO_WARN, MB_OK); return; }
        strcat(from, "\\BIN");
    }
    sprintf(dir, "%s\\HX", HomeDir); mkdir(dir);
    CursorSet(CUR_WAIT);
    sprintf(spec, "%s\\*.*", from);
    if (_dos_findfirst(spec, _A_NORMAL | _A_ARCH | _A_RDONLY, &f) == 0) do {
        const char *e = strrchr(f.name, '.');
        if (!e || (stricmp(e, ".EXE") && stricmp(e, ".DLL") && stricmp(e, ".OVL") && stricmp(e, ".BIN"))) continue;
        sprintf(a, "%s\\%s", from, f.name); sprintf(b, "%s\\%s", dir, f.name);
        if (CopyFile(a, b)) n++;
    } while (_dos_findnext(&f) == 0);
    CursorSet(CUR_ARROW);
    sprintf(m, "%d file%s copied. Windows 95 programs now start from Explorer or Run,\nApex97 stepping aside while they run.", n, n == 1 ? "" : "s");
    MessageBox(w, "Install Windows Program Support", m, ICO_INFO, MB_OK);
    HxStatus(w);
}

static const char *ArTabs[] = { "Install/Uninstall", "Apex97 Setup" };
void OpenAddRemove(void)
{
    WIN *w = WinCreate("Add/Remove Programs Properties", ICO_APP, 0, 0, 2 * FRAME + 380, 2 * FRAME + CAPTION + 356, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG);
    CTRL *c;
    if (!w) return;
    WinCenter(w);
    w->Command = ArCommand;
    CtrlPage = 0;
    c = AddCtrl(w, CT_TABS, 5, 8, 8, 364, 308, ""); c->Items = ArTabs; c->Count = 2;
    CtrlPage = 1;
    AddCtrl(w, CT_ICON, 0, 22, 40, 32, 32, "")->Value = ICO_FLOPPY;
    AddCtrl(w, CT_LABEL, 0, 66, 40, 290, 32, "To install a new program from a floppy disk, click Install.");
    AddCtrl(w, CT_BUTTON, 11, 266, 80, 90, 23, "&Install...");
    AddCtrl(w, CT_ICON, 0, 22, 120, 32, 32, "")->Value = ICO_APP;
    AddCtrl(w, CT_LABEL, 0, 66, 120, 290, 44, "The following programs can be removed by Apex97. To remove one, select it and click Remove.");
    c = AddCtrl(w, CT_LIST, 10, 22, 168, 334, 108, ""); c->Value = 0;
    AddCtrl(w, CT_BUTTON, 12, 266, 284, 90, 23, "&Remove...");
    CtrlPage = 2;
    AddCtrl(w, CT_ICON, 0, 22, 40, 32, 32, "")->Value = ICO_APP;
    AddCtrl(w, CT_LABEL, 0, 66, 40, 290, 44, "Windows program support runs programs made for Windows 95 (32-bit) through the HX DOS Extender.");
    AddCtrl(w, CT_GROUP, 0, 22, 92, 334, 130, "Windows program support");
    AddCtrl(w, CT_LABEL, 42, 36, 112, 306, 16, "");
    AddCtrl(w, CT_LABEL, 0, 36, 134, 306, 44, "HX is freeware by Japheth, not part of Apex97: get its runtime package (HXRT), then install it from that disk or folder.");
    AddCtrl(w, CT_BUTTON, 43, 36, 186, 130, 23, "&Install from Disk...");
    AddCtrl(w, CT_BUTTON, 44, 176, 186, 90, 23, "Re&move");
    AddCtrl(w, CT_LABEL, 0, 22, 232, 334, 60, "Console programs run full screen in text; programs with windows need HX's GUI support too, and a 386 with enough extended memory.");
    CtrlPage = 0;
    AddCtrl(w, CT_BUTTON, ID_OK, 214, 326, 76, 23, "OK")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, ID_CANCEL, 296, 326, 76, 23, "Cancel");
    ArFill(w);
    HxStatus(w);
    TabsShow(w, 1);
    WinShow(w);
}

/* ------------------------------------------------------------------ Multimedia */
static SETTINGS MmOld;
static const char *MmTabs[] = { "Audio", "Advanced" };
static const char *MmDev[8];
static int MmDevIcon[8], NMmDev;
static char MmLine[4][64];

void MmCommand(WIN *w, int Id)
{
    CTRL *c = FindCtrl(w, Id);
    switch (Id) {
    case 20: Set.Volume = c->Value; SoundVolume(); break;
    case 21: Set.WaveVolume = c->Value; SoundVolume(); SoundPlay(SND_NOTIFY); break;
    case 22: Set.VolumeIcon = c->Value; break;
    case 23: OpenVolume(); break;
    case ID_OK: SettingsSave(); WinDestroy(w); break;
    case 3: SettingsSave(); MmOld = Set; break;
    case ID_CANCEL: Set = MmOld; SoundVolume(); WinDestroy(w); break;
    case 31 + 10000: case 31: {
        CTRL *l = FindCtrl(w, 30);
        if (l->Value >= 0 && l->Value < NMmDev) MessageBox(w, "Multimedia Properties", MmDev[l->Value], MmDevIcon[l->Value], MB_OK);
        break; }
    }
}
BOOL MmClose(WIN *w) { (void)w; Set = MmOld; SoundVolume(); return TRUE; }

void OpenMultimedia(void)
{
    WIN *w = WinCreate("Multimedia Properties", ICO_MPLAYER, 0, 0, 2 * FRAME + 360, 2 * FRAME + CAPTION + 330, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG);
    CTRL *c;
    const char *card = SoundCard();
    BOOL sb = card && !strnicmp(card, "Sound Blaster", 13);
    if (!w) return;
    WinCenter(w);
    MmOld = Set;
    w->Command = MmCommand; w->Close = MmClose;
    CtrlPage = 0;
    c = AddCtrl(w, CT_TABS, 5, 8, 8, 344, 282, ""); c->Items = MmTabs; c->Count = 2;
    CtrlPage = 1;
    AddCtrl(w, CT_GROUP, 0, 20, 34, 320, 176, "Playback");
    AddCtrl(w, CT_ICON, 0, 32, 54, 32, 32, "")->Value = ICO_SOUND;
    AddCtrl(w, CT_LABEL, 0, 76, 54, 80, 16, "&Volume:");
    c = AddCtrl(w, CT_SLIDER, 20, 156, 50, 170, 24, ""); c->Min = 0; c->Max = 15; c->Value = Set.Volume;
    AddCtrl(w, CT_LABEL, 0, 76, 86, 80, 16, "&Wave:");
    c = AddCtrl(w, CT_SLIDER, 21, 156, 82, 170, 24, ""); c->Min = 0; c->Max = 15; c->Value = Set.WaveVolume;
    AddCtrl(w, CT_LABEL, 0, 76, 118, 250, 16, "Preferred device:");
    c = AddCtrl(w, CT_LABEL, 0, 76, 136, 250, 16, card ? card : "PC speaker"); c->Flags |= CF_FIT | CF_BOLD;
    if (!sb) { FindCtrl(w, 20)->Flags |= CF_GREY; FindCtrl(w, 21)->Flags |= CF_GREY; AddCtrl(w, CT_LABEL, 0, 76, 156, 250, 30, "(The volume is set on a Sound Blaster's mixer.)"); }
    AddCtrl(w, CT_CHECK, 22, 32, 182, 300, 20, "&Show volume control on the taskbar")->Value = Set.VolumeIcon;
    AddCtrl(w, CT_GROUP, 0, 20, 216, 320, 66, "Recording");
    AddCtrl(w, CT_LABEL, 0, 32, 238, 296, 32, "Apex97 plays sound; recording isn't offered.");
    CtrlPage = 2;
    AddCtrl(w, CT_LABEL, 0, 20, 36, 300, 16, "Multimedia &devices:");
    NMmDev = 0;
    sprintf(MmLine[0], "Audio: %s", card ? card : "PC speaker"); MmDev[NMmDev] = MmLine[0]; MmDevIcon[NMmDev++] = ICO_SOUND;
    sprintf(MmLine[1], "MIDI and FM music: %s", sb ? "OPL FM synthesis (on the card)" : "PC speaker tones"); MmDev[NMmDev] = MmLine[1]; MmDevIcon[NMmDev++] = ICO_WAV;
    sprintf(MmLine[2], "Mixer: %s", sb ? "Sound Blaster mixer" : "none"); MmDev[NMmDev] = MmLine[2]; MmDevIcon[NMmDev++] = ICO_SETTINGS;
    sprintf(MmLine[3], "Media Player: .WAV sounds"); MmDev[NMmDev] = MmLine[3]; MmDevIcon[NMmDev++] = ICO_MPLAYER;
    c = AddCtrl(w, CT_LIST, 30, 20, 54, 320, 190, ""); c->Items = MmDev; c->Icons = MmDevIcon; c->Count = NMmDev; c->Value = 0;
    AddCtrl(w, CT_BUTTON, 31, 248, 252, 92, 23, "P&roperties");
    CtrlPage = 0;
    AddCtrl(w, CT_BUTTON, ID_OK, 112, 300, 76, 23, "OK")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, ID_CANCEL, 194, 300, 76, 23, "Cancel");
    AddCtrl(w, CT_BUTTON, 3, 276, 300, 76, 23, "&Apply");
    TabsShow(w, 1);
    WinShow(w);
}

/* ------------------------------------------------------------------ the taskbar's volume control */
static WIN *VolWin;
void VolCommand(WIN *w, int Id)
{
    CTRL *c = FindCtrl(w, Id);
    static int before = -1;
    if (Id == 10) { Set.Volume = c->Value; if (Set.Volume) FindCtrl(w, 11)->Value = 0; SoundVolume(); CtrlInvalidate(w, FindCtrl(w, 11)); }
    if (Id == 11) {
        if (c->Value) { before = Set.Volume; Set.Volume = 0; }
        else Set.Volume = before >= 0 ? before : 12;
        FindCtrl(w, 10)->Value = Set.Volume; CtrlInvalidate(w, FindCtrl(w, 10));
        SoundVolume();
    }
    if (Id == ID_OK) WinClose(w);
}
BOOL VolClose(WIN *w) { (void)w; SettingsSave(); return TRUE; }
void VolDestroy(WIN *w) { (void)w; VolWin = NULL; }
void OpenVolume(void)
{
    WIN *w;
    CTRL *c;
    if (VolWin) { WinClose(VolWin); return; }
    w = WinCreate("Volume", ICO_SOUND, ScreenW - 200, ScreenH - TASKH - 120, 2 * FRAME + 190, 2 * FRAME + CAPTION + 84, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
    if (!w) return;
    VolWin = w;
    w->Command = VolCommand; w->Close = VolClose; w->Destroy = VolDestroy;
    AddCtrl(w, CT_LABEL, 0, 10, 8, 80, 16, "Volume:");
    c = AddCtrl(w, CT_SLIDER, 10, 10, 26, 170, 24, ""); c->Min = 0; c->Max = 15; c->Value = Set.Volume;
    AddCtrl(w, CT_CHECK, 11, 10, 56, 80, 20, "&Mute")->Value = Set.Volume == 0;
    AddCtrl(w, CT_BUTTON, ID_OK, 110, 54, 70, 23, "Close");
    WinShow(w);
}

/* ------------------------------------------------------------------ System Properties */
static const char *SysTabs[] = { "General", "Device Manager", "Performance" };
#define MAXDEV 40
static char DevText[MAXDEV][56];
static const char *DevList[MAXDEV];
static int DevIcon[MAXDEV], NDev;

int CpuType(void);
static void Dev(int Icon, const char *Fmt, const char *a)
{
    if (NDev >= MAXDEV) return;
    sprintf(DevText[NDev], Fmt, a);
    DevList[NDev] = DevText[NDev]; DevIcon[NDev] = Icon; NDev++;
}

static const char *PciName(WORD v, WORD d, BYTE cls)
{
    static char s[48];
    const char *vn = v == 0x8086 ? "Intel" : v == 0x5333 ? "S3" : v == 0x121A ? "3Dfx" : v == 0x1274 ? "Ensoniq" : v == 0x1013 ? "Cirrus Logic" :
                     v == 0x1234 ? "QEMU/Bochs" : v == 0x1106 ? "VIA" : v == 0x10EC ? "Realtek" : v == 0x1022 ? "AMD" : v == 0x80EE ? "VirtualBox" : "Device";
    const char *cn = cls == 0x06 ? "bridge" : cls == 0x03 ? "display adapter" : cls == 0x04 ? "multimedia device" : cls == 0x01 ? "disk controller" :
                     cls == 0x02 ? "network adapter" : cls == 0x0C ? "serial bus controller" : "device";
    sprintf(s, "%s %s (%04X:%04X)", vn, cn, v, d);
    (void)d;
    return s;
}

static void DevScan(void)
{
    int i;
    union REGS r;
    WORD equip;
    char t[48];
    const char *card = SoundCard();
    NDev = 0;
    Dev(ICO_COMPUTER, "Computer: %s processor", CpuType() == 486 ? "80486 or later" : "80386");
    int86(0x11, &r, &r); equip = r.x.ax;
    Dev(ICO_CALC, "    Maths coprocessor: %s", equip & 2 ? "present" : "none (worked out in software)");
    Dev(ICO_DISPLAY, "Display adapters", "");
    Dev(ICO_DISPLAY, "    %s", DisplayName);
    Dev(ICO_SOUND, "Sound, video and game controllers", "");
    Dev(ICO_SOUND, "    %s", card ? card : "PC speaker");
    Dev(ICO_MOUSE, "Mouse", "");
    Dev(ICO_MOUSE, "    %s", MousePresent() ? "Mouse (through its DOS driver)" : "None found");
    Dev(ICO_HARDDISK, "Disk drives", "");
    sprintf(t, "%d", ((equip >> 6) & 3) + 1);
    if (equip & 1) Dev(ICO_FLOPPY, "    Floppy disk drives: %s", t);
    for (i = 3; i <= 8; i++) { struct diskfree_t df; char n[24]; if (_dos_getdiskfree(i, &df) == 0) { sprintf(n, "Hard disk %c:", 'A' + i - 1); Dev(ICO_HARDDISK, "    %s", n); } else break; }
    Dev(ICO_KEYBOARD, "Ports (COM & LPT)", "");
    for (i = 0; i < 4; i++) { WORD p = *(WORD __far *)MK_FP(0x40, i * 2); if (p) { sprintf(t, "COM%d (%Xh)", i + 1, p); Dev(ICO_KEYBOARD, "    Communications port %s", t); } }
    for (i = 0; i < 3; i++) { WORD p = *(WORD __far *)MK_FP(0x40, 8 + i * 2); if (p) { sprintf(t, "LPT%d (%Xh)", i + 1, p); Dev(ICO_KEYBOARD, "    Printer port %s", t); } }
    Dev(ICO_SYSTEM, "System devices", "");
    if (PciPresent()) {
        int dev;
        Dev(ICO_SYSTEM, "    %s", "PCI bus");
        for (dev = 0; dev < 32; dev++) {
            BYTE df = (BYTE)(dev << 3);
            WORD v = PciRead16(0, df, 0), d;
            if (v == 0xFFFF || v == 0) continue;
            d = PciRead16(0, df, 2);
            Dev(ICO_SYSTEM, "        %s", PciName(v, d, (BYTE)(PciRead16(0, df, 0x0A) >> 8)));
        }
    } else Dev(ICO_SYSTEM, "    %s", "ISA bus (no PCI)");
    Dev(ICO_CLOCK, "    %s", "System timer, real-time clock");
    Dev(ICO_KEYBOARD, "    %s", "Keyboard controller");
}

void SysCommand(WIN *w, int Id)
{
    if (Id == 31 || Id == 30 + 10000) {
        CTRL *l = FindCtrl(w, 30);
        if (l->Value >= 0 && l->Value < NDev) {
            char m[120];
            const char *s = DevList[l->Value];
            while (*s == ' ') s++;
            sprintf(m, "%s\n\nThis device is working properly.", s);
            MessageBox(w, "Device Properties", m, DevIcon[l->Value], MB_OK);
        }
    }
    if (Id == 32) { DevScan(); CtrlInvalidate(w, FindCtrl(w, 30)); }
    if (Id == ID_OK || Id == ID_CANCEL) WinDestroy(w);
}

void OpenSystem(void)
{
    static char gen[360], perf[420];
    WIN *w = WinCreate("System Properties", ICO_SYSTEM, 0, 0, 2 * FRAME + 380, 2 * FRAME + CAPTION + 356, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG);
    CTRL *c;
    union REGS r;
    unsigned kb;
    char dos[16];
    if (!w) return;
    WinCenter(w);
    w->Command = SysCommand;
    int86(0x12, &r, &r); kb = r.x.ax;
    r.x.ax = 0x3000; intdos(&r, &r);
    sprintf(dos, "%u.%u", r.h.al, r.h.ah);
    CtrlPage = 0;
    c = AddCtrl(w, CT_TABS, 5, 8, 8, 364, 308, ""); c->Items = SysTabs; c->Count = 3;
    CtrlPage = 1;
    AddCtrl(w, CT_ICON, 0, 40, 60, 32, 32, "")->Value = ICO_COMPUTER;
    sprintf(gen, "System:\n    Apex97 " APEX97_VERSION "\n    APEX-DOS 1.0 (reports DOS %s)\n\nRegistered to:\n    %s\n\nComputer:\n    %s processor\n    %u KB conventional memory\n    %lu KB extended memory (XMS) free",
            dos, UserName[0] ? UserName : "(nobody logged on)", CpuType() == 486 ? "80486 or later" : "80386", kb, XmsFreeKB());
    AddCtrl(w, CT_LABEL, 0, 120, 44, 240, 250, gen);
    CtrlPage = 2;
    DevScan();
    c = AddCtrl(w, CT_LIST, 30, 20, 38, 340, 236, ""); c->Items = DevList; c->Icons = DevIcon; c->Count = NDev; c->Value = 0;
    AddCtrl(w, CT_BUTTON, 31, 20, 282, 92, 23, "P&roperties");
    AddCtrl(w, CT_BUTTON, 32, 118, 282, 92, 23, "R&efresh");
    CtrlPage = 3;
    AddCtrl(w, CT_GROUP, 0, 20, 34, 340, 190, "Performance status");
    sprintf(perf, "Memory:\t%u KB\nFree for programs:\t%lu KB\nExtended memory free:\t%lu KB\nFile system:\tFAT (DOS)\nVirtual memory:\tnot used\n"
                  "Programs' code:\tbrought in as it's needed\nDisplay:\t%d x %d, %d colours\nScreen updates:\tdrawn off the screen first\n\nYour system is configured for optimal performance.",
            kb, FreeMemory() / 1024, XmsFreeKB(), ScreenW, ScreenH, Set.Depth);
    { char *p; while ((p = strchr(perf, '\t')) != NULL) *p = ' '; }
    AddCtrl(w, CT_LABEL, 0, 34, 54, 316, 164, perf);
    CtrlPage = 0;
    AddCtrl(w, CT_BUTTON, ID_OK, 214, 326, 76, 23, "OK")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, ID_CANCEL, 296, 326, 76, 23, "Cancel");
    TabsShow(w, 1);
    WinShow(w);
}
