/*
 * run.c - starting programs from Apex97: DOS programs (Apex97 steps aside for them), Windows
 * programs (through the HX DOS Extender, when it's installed) and Apex Office 97.
 */
#include "apps.h"
#include <io.h>
#include <process.h>

/* what kind of program a file is: 0 DOS, 1 Windows 3.x (16-bit, NE), 2 Windows 95 (32-bit, PE), -1 can't read */
static int ProgramKind(const char *Path)
{
    FILE *f = fopen(Path, "rb");
    BYTE mz[64], sig[4];
    DWORD at;
    int kind = 0;
    if (!f) return -1;
    if (fread(mz, 1, 64, f) == 64 && mz[0] == 'M' && mz[1] == 'Z' && *(WORD *)(mz + 0x18) >= 0x40) {
        at = *(DWORD *)(mz + 0x3C);
        if (at > 0x40 && fseek(f, (long)at, SEEK_SET) == 0 && fread(sig, 1, 4, f) == 4) {
            if (sig[0] == 'P' && sig[1] == 'E' && !sig[2] && !sig[3]) kind = 2;
            else if (sig[0] == 'N' && sig[1] == 'E') kind = 1;
        }
    }
    fclose(f);
    return kind;
}

/* the HX DOS Extender (Apex97's Windows program support), if Setup put it in */
static BOOL HxPath(char *Out)
{
    sprintf(Out, "%s\\HX\\DPMILD32.EXE", HomeDir);
    return access(Out, 0) == 0;
}

void RunProgram(const char *Path)
{
    int kind = ProgramKind(Path);
    char cmd[200], hx[96];
    if (kind == 1) {
        MessageBox(NULL, "Apex97", "This is a program for Windows 3.x (16-bit).\n\nApex97 can't run Windows 3.x programs yet.", ICO_WARN, MB_OK);
        return;
    }
    if (kind == 2) {
        if (!HxPath(hx)) {
            MessageBox(NULL, "Apex97", "This is a program for Windows 95.\n\nTo run Windows programs, install Apex97's Windows\nprogram support (the HX DOS Extender) with Apex97 Setup.", ICO_WARN, MB_OK);
            return;
        }
        sprintf(cmd, "%s %s", hx, Path);
        RunDos(cmd);
        return;
    }
    RunDos(Path);
}

/* ------------------------------------------------------------------ Apex Office 97 */
static BOOL OfficePath(char *Out)
{
    sprintf(Out, "C:\\APEXOFF\\OFFICE97.EXE");
    return access(Out, 0) == 0;
}

BOOL OfficeInstalled(void) { char p[96]; return OfficePath(p); }

/* Apex Office 97 is a program of its own: Apex97 hands the screen to it and comes back after */
void OpenOffice(const char *Arg)
{
    char exe[96];
    if (!OfficePath(exe)) { MessageBox(NULL, "Apex97", "Apex Office 97 isn't installed.\n\nRun SETUP from Apex Office 97 Disk 1 to install it.", ICO_INFO, MB_OK); return; }
    OfficeRun(exe, Arg);
}
