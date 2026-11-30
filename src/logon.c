/*
 * logon.c - "Welcome to Apex97": a user name and password at start-up (and after Log Off).
 *
 * Users are kept in USERS.INI next to APEX97.EXE, a line each: the name, then a check value worked out
 * from the name and the password (not the password itself). As on Windows 95, this keeps honest people
 * honest: it isn't security, since anyone at the computer can start APEX-DOS instead. Cancel closes
 * Apex97 and goes back to APEX-DOS. A name that hasn't logged on before is offered a place in USERS.INI.
 */
#include "a97.h"
#include "apps.h"
#include <ctype.h>

char UserName[24];
static char LName[24], LPass[32], LPass2[32];

/* the check value: FNV-1a over "Apex97", the name in capitals, and the password */
static DWORD PassHash(const char *Name, const char *Pass)
{
    DWORD h = 2166136261UL;
    const char *s;
    for (s = "Apex97\x01"; *s; s++) { h ^= (BYTE)*s; h *= 16777619UL; }
    for (s = Name; *s; s++) { h ^= (BYTE)toupper(*s); h *= 16777619UL; }
    h ^= 1; h *= 16777619UL;
    for (s = Pass; *s; s++) { h ^= (BYTE)*s; h *= 16777619UL; }
    return h;
}

static void UsersPath(char *p) { sprintf(p, "%s\\USERS.INI", HomeDir); }

static BOOL UserFind(const char *Name, DWORD *Hash)
{
    char path[96], line[80];
    FILE *f;
    UsersPath(path);
    if (!(f = fopen(path, "r"))) return FALSE;
    while (fgets(line, sizeof(line), f)) {
        char *eq = strchr(line, '=');
        if (!eq || line[0] == ';' || line[0] == '[') continue;
        *eq = 0;
        if (!stricmp(line, Name)) { *Hash = strtoul(eq + 1, NULL, 16); fclose(f); return TRUE; }
    }
    fclose(f);
    return FALSE;
}

static void UserSave(const char *Name, DWORD Hash)
{
    char path[96], line[80];
    static char keep[40][80];
    int n = 0, i;
    FILE *f;
    UsersPath(path);
    if ((f = fopen(path, "r")) != NULL) {
        while (n < 40 && fgets(line, sizeof(line), f)) {
            char *eq = strchr(line, '=');
            if (line[0] == '[' || line[0] == ';') continue;
            if (eq) { *eq = 0; if (!stricmp(line, Name)) continue; *eq = '='; }
            strcpy(keep[n++], line);
        }
        fclose(f);
    }
    if (!(f = fopen(path, "w"))) return;
    fprintf(f, "; Apex97's users: a name, and a check value for the password (not the password)\n[Users]\n");
    for (i = 0; i < n; i++) fputs(keep[i], f);
    fprintf(f, "%s=%08lX\n", Name, Hash);
    fclose(f);
}

/* ------------------------------------------------------------------ the boxes */
static void LogCommand(WIN *w, int Id)
{
    if (Id == ID_OK) {
        CTRL *n = FindCtrl(w, 100), *p = FindCtrl(w, 101), *q = FindCtrl(w, 102);
        if (n) { strncpy(LName, n->Buf, 23); LName[23] = 0; }
        if (p) { strncpy(LPass, p->Buf, 31); LPass[31] = 0; }
        if (q) { strncpy(LPass2, q->Buf, 31); LPass2[31] = 0; }
        w->Result = ID_OK; WinDestroy(w);
    }
    if (Id == ID_CANCEL) { w->Result = ID_CANCEL; WinDestroy(w); }
}
static BOOL LogClose(WIN *w) { w->Result = ID_CANCEL; return TRUE; }

static int LogBox(BOOL Confirm)
{
    WIN *w = WinCreate(Confirm ? "Set Apex97 Password" : "Welcome to Apex97", -1, 0, 0, 2 * FRAME + 400, 2 * FRAME + CAPTION + (Confirm ? 150 : 160),
                       WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
    CTRL *c;
    if (!w) return ID_CANCEL;
    WinCenter(w);
    w->Command = LogCommand; w->Close = LogClose;
    AddCtrl(w, CT_ICON, 0, 14, 16, 32, 32, "")->Value = ICO_KEY;
    if (!Confirm) {
        AddCtrl(w, CT_LABEL, 0, 60, 14, 230, 32, "Type a user name and password to log on to Apex97.");
        AddCtrl(w, CT_LABEL, 0, 60, 58, 80, 16, "&User name:");
        c = AddCtrl(w, CT_EDIT, 100, 142, 54, 148, 22, Set.LastUser);
        c->Caret = (int)strlen(c->Buf);
        AddCtrl(w, CT_LABEL, 0, 60, 88, 80, 16, "&Password:");
        c = AddCtrl(w, CT_EDIT, 101, 142, 84, 148, 22, ""); c->Flags |= CF_PASSWORD;
        w->Focus = Set.LastUser[0] ? w->NCtrl - 1 : w->NCtrl - 3;
        AddCtrl(w, CT_LABEL, 0, 60, 118, 230, 30, "Tip: leave the password blank to log on without one.");
    } else {
        char m[80];
        sprintf(m, "Type the password for %s again, to confirm it.", LName);
        AddCtrl(w, CT_LABEL, 0, 60, 14, 230, 32, "")->Long = strdup(m);       /* (the window frees it) */
        AddCtrl(w, CT_LABEL, 0, 60, 64, 80, 16, "&Confirm:");
        c = AddCtrl(w, CT_EDIT, 102, 142, 60, 148, 22, ""); c->Flags |= CF_PASSWORD;
        w->Focus = w->NCtrl - 1;
    }
    AddCtrl(w, CT_BUTTON, ID_OK, 306, 14, 80, 23, "OK")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, ID_CANCEL, 306, 44, 80, 23, "Cancel");
    return RunModal(w);
}

static void SetUser(const char *Name);

/* the log-on box until someone's logged on (TRUE), or Cancel (FALSE: Apex97 closes, back to APEX-DOS) */
BOOL LogOn(BOOL AtStart)
{
    (void)AtStart;
    for (;;) {
        DWORD h;
        LName[0] = LPass[0] = 0;
        if (LogBox(FALSE) != ID_OK) return FALSE;
        if (!LName[0]) { MessageBox(NULL, "Welcome to Apex97", "Type a user name to log on (or Cancel to leave Apex97).", ICO_INFO, MB_OK); continue; }
        if (UserFind(LName, &h)) {
            if (h == PassHash(LName, LPass)) { SetUser(LName); return TRUE; }
            MessageBox(NULL, "Welcome to Apex97", "The password isn't right. Type it again\n(capital and small letters count).", ICO_WARN, MB_OK);
            continue;
        }
        {
            char m[160];
            int r;
            sprintf(m, "%s hasn't logged on at this computer before.\n\nDo you want Apex97 to remember you?", LName);
            r = MessageBox(NULL, "Welcome to Apex97", m, ICO_QUESTION, MB_YESNOCANCEL);
            if (r == ID_CANCEL) continue;
            if (r == ID_YES) {
                strcpy(LPass2, "");
                if (LPass[0]) {
                    char typed[32];
                    strcpy(typed, LPass);
                    if (LogBox(TRUE) != ID_OK) continue;
                    if (strcmp(typed, LPass2)) { MessageBox(NULL, "Set Apex97 Password", "The passwords you typed don't match.", ICO_WARN, MB_OK); continue; }
                    strcpy(LPass, typed);
                }
                UserSave(LName, PassHash(LName, LPass));
            }
            SetUser(LName);
            return TRUE;
        }
    }
}

/* the Start menu's "Log Off ..." follows the name */
extern char LogOffText[40];
static void SetUser(const char *Name)
{
    strcpy(UserName, Name);
    if (Name[0]) { strcpy(Set.LastUser, Name); SettingsSave(); }
    sprintf(LogOffText, Name[0] ? "&Log Off %.24s..." : "&Log Off...", Name);
}

/* back from Apex Office 97: still the same person */
void LogOnAs(const char *Name) { SetUser(Name); }
