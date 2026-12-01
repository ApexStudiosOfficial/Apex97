/*
 * run.c - starting programs from Apex97: DOS programs (Apex97 steps aside for them), Windows
 * programs (through the HX DOS Extender, when it's installed) and Apex Office 97.
 */
#include "apps.h"
#include <io.h>
#include <process.h>

/* what kind of program a file is: 0 DOS, 1 Windows 3.x (16-bit, NE), 2 Windows 95 (32-bit, PE), -1 can't
   read. For a Windows 95 one, *Gui says whether it has windows (subsystem 2) or is a console program (3),
   and *Machine whether it's for a 386 (14Ch) at all */
static int PeSubsystem, PeMachine;
int ProgramKind(const char *Path)
{
    FILE *f = fopen(Path, "rb");
    BYTE mz[64], pe[24 + 70];
    DWORD at;
    int kind = 0;
    PeSubsystem = PeMachine = 0;
    if (!f) return -1;
    if (fread(mz, 1, 64, f) == 64 && mz[0] == 'M' && mz[1] == 'Z' && *(WORD *)(mz + 0x18) >= 0x40) {
        at = *(DWORD *)(mz + 0x3C);
        if (at > 0x40 && fseek(f, (long)at, SEEK_SET) == 0 && fread(pe, 1, sizeof(pe), f) >= 4) {
            if (pe[0] == 'P' && pe[1] == 'E' && !pe[2] && !pe[3]) {
                kind = 2;
                PeMachine = *(WORD *)(pe + 4);
                PeSubsystem = *(WORD *)(pe + 24 + 68);       /* (the optional header's Subsystem) */
            }
            else if (pe[0] == 'N' && pe[1] == 'E') kind = 1;
        }
    }
    fclose(f);
    return kind;
}

/* the HX DOS Extender (Apex97's Windows program support), if it's been installed (Add/Remove Programs,
   Apex97 Setup tab): its loader, and the DPMI server it runs on */
BOOL HxPath(char *Out)
{
    sprintf(Out, "%s\\HX\\DPMILD32.EXE", HomeDir);
    return access(Out, 0) == 0;
}

/* a Windows 95 program through HX: a little batch file in HX's folder loads the DPMI server (if there's
   one there and none is running), then the program; Apex97 steps aside for it as for a DOS program */
static void RunWin32(const char *Path)
{
    char bat[96], dir[96], cmd[200];
    FILE *f;
    sprintf(dir, "%s\\HX", HomeDir);
    sprintf(bat, "%s\\RUNWIN.BAT", dir);
    if ((f = fopen(bat, "w")) != NULL) {
        fprintf(f, "@echo off\r\nrem Apex97: a Windows program through the HX DOS Extender\r\nset PATH=%s;%%PATH%%\r\n", dir);
        sprintf(cmd, "%s\\HDPMI32.EXE", dir);
        if (access(cmd, 0) == 0) fprintf(f, "%s -r >nul\r\n", cmd);
        fprintf(f, "%s\\DPMILD32.EXE %%1 %%2 %%3 %%4 %%5\r\n", dir);
        fclose(f);
    }
    sprintf(cmd, "%s %s", bat, Path);
    RunDos(cmd);
}

/* a program made for Apex97 itself (Apex Office 97's Setup, say): its folder's APEX97.APP lists it. Such a
   program needs the computer to itself, so Apex97 hands over to it rather than stepping aside */
BOOL IsApexApp(const char *Path)
{
    char p[100], line[40], *slash;
    const char *name;
    FILE *f;
    BOOL yes = FALSE;
    strncpy(p, Path, 80); p[80] = 0;
    slash = strrchr(p, '\\');
    name = strrchr(Path, '\\') ? strrchr(Path, '\\') + 1 : Path;
    if (slash) strcpy(slash + 1, "APEX97.APP"); else strcpy(p, "APEX97.APP");
    if (!(f = fopen(p, "r"))) return FALSE;
    while (fgets(line, sizeof(line), f)) { line[strcspn(line, "\r\n ")] = 0; if (line[0] && !stricmp(line, name)) yes = TRUE; }
    fclose(f);
    return yes;
}

void RunProgram(const char *Path)
{
    int kind = ProgramKind(Path);
    char cmd[200], hx[96];
    (void)cmd;
    if (kind == 1) {
        MessageBox(NULL, "Apex97", "This is a program for Windows 3.x (16-bit).\n\nApex97 can't run Windows 3.x programs yet.", ICO_WARN, MB_OK);
        return;
    }
    if (kind == 2) {
        char gui[64];
        if (PeMachine && PeMachine != 0x14C) {
            MessageBox(NULL, "Apex97", "This Windows program isn't for this kind of processor (it's 64-bit, or for another computer).", ICO_ERROR, MB_OK);
            return;
        }
        if (!HxPath(hx)) {
            MessageBox(NULL, "Apex97", "This is a program for Windows 95.\n\nTo run Windows programs, install Apex97's Windows\nprogram support (the HX DOS Extender): Control Panel,\nAdd/Remove Programs, Apex97 Setup tab.", ICO_WARN, MB_OK);
            return;
        }
        sprintf(gui, "%s\\HX\\DUSER32.DLL", HomeDir);
        if (PeSubsystem == 2 && access(gui, 0) &&
            MessageBox(NULL, "Apex97", "This Windows program has windows of its own. HX's GUI support\n(DUSER32.DLL and the rest) isn't installed, so it may not start.\n\nTry it anyway?", ICO_QUESTION, MB_YESNO) != ID_YES) return;
        RunWin32(Path);
        return;
    }
    if (IsApexApp(Path)) { OfficeRun(Path, "/RUN"); return; }
    RunDos(Path);
}

/* ------------------------------------------------------------------ Apex Office 97 */
BOOL OfficePath(char *Out)
{
    /* where Office Setup put it: HomeDir\APEXOFF.PTH says (C:\APEXOFF unless it was changed) */
    char p[96], d[64] = "C:\\APEXOFF";
    FILE *f;
    sprintf(p, "%s\\APEXOFF.PTH", HomeDir);
    if ((f = fopen(p, "r")) != NULL) {
        if (fgets(d, sizeof(d), f)) { char *e = d + strlen(d); while (e > d && (e[-1] == '\n' || e[-1] == '\r' || e[-1] == ' ')) *--e = 0; }
        fclose(f);
        if (!d[0]) strcpy(d, "C:\\APEXOFF");
    }
    sprintf(Out, "%s\\OFFICE97.EXE", d);
    return access(Out, 0) == 0;
}

BOOL OfficeInstalled(void) { char p[96]; return OfficePath(p); }

/* Apex Office 97 Extensions: their Setup leaves EXTEND.INI in the Office folder; Out: that folder */
BOOL OfficeExtensions(char *Dir)
{
    char p[96], *s;
    if (!OfficePath(p)) return FALSE;
    s = strrchr(p, '\\'); if (s) *s = 0;
    if (Dir) strcpy(Dir, p);
    strcat(p, "\\EXTEND.INI");
    return access(p, 0) == 0;
}

/* Apex Office 97 is a program of its own: Apex97 hands the screen to it and comes back after */
void OpenOffice(const char *Arg)
{
    char exe[96];
    if (!OfficePath(exe)) { MessageBox(NULL, "Apex97", "Apex Office 97 isn't installed.\n\nRun SETUP from Apex Office 97 Disk 1 to install it.", ICO_INFO, MB_OK); return; }
    OfficeRun(exe, Arg && Arg[0] ? Arg : "/WRITE");
}
