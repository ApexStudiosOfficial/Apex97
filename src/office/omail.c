/*
 * omail.c - Apex Mail: messages between the people who log on to this computer (each has a mailbox
 * under C:\APEXOFF\MAIL), and a calendar, contacts and tasks; the Outlook bar down the left, as the
 * desktop information managers of 1997 had.
 *
 * A message is a text file: From:, To:, Subject:, Date:, Stamp: (to sort by), Read:, a blank line, then
 * the message. Sending one puts a copy in each recipient's Inbox and one in your Sent Items.
 */
#include "office/office.h"
#include <direct.h>
#include <io.h>

#define BARW 92
#define BANNERH 30
#define MAXMSG 100
#define MAXAPPT 120
#define MAXCONT 80
#define MAXTASK 60

enum { F_INBOX, F_CALENDAR, F_CONTACTS, F_TASKS, F_SENT, F_DELETED, NFOLDERS };
static const char *FolderNames[NFOLDERS] = { "Inbox", "Calendar", "Contacts", "Tasks", "Sent Items", "Deleted Items" };
static const char *FolderDirs[NFOLDERS] = { "INBOX", "", "", "", "SENT", "DELETED" };
static const int FolderIcons[NFOLDERS] = { ICO_INBOX, ICO_CALENDAR, ICO_CONTACTS, ICO_TASKS, ICO_SENT, ICO_BIN };

enum { MM_NEW = 1, MM_OPEN, MM_PRINT, MM_EXIT, MM_DELETE, MM_SELALL, MM_REPLY, MM_REPLYALL, MM_FORWARD, MM_ADDRESS, MM_FIND,
       MM_INBOX, MM_CALENDAR, MM_CONTACTS, MM_TASKS, MM_SENT, MM_DELETED, MM_EMPTY, MM_NEWAPPT, MM_NEWCONTACT, MM_NEWTASK,
       MM_TODAY, MM_HELP, MM_ABOUT, MM_PREVIEW, MM_CHECK };

static MENUITEM MFile[] = { { "&New Message\tCtrl+N", MM_NEW, -1 }, { "&Open\tEnter", MM_OPEN, -1 }, { "-" }, { "&Print...\tCtrl+P", MM_PRINT, -1 },
    { "-" }, { "&Empty \"Deleted Items\" Folder", MM_EMPTY, -1 }, { "-" }, { "E&xit", MM_EXIT, -1 }, { NULL } };
static MENUITEM MEdit[] = { { "&Delete\tDel", MM_DELETE, -1 }, { "Select &All\tCtrl+A", MM_SELALL, -1 }, { NULL } };
static MENUITEM MView[] = { { "&Preview Pane", MM_PREVIEW, -1, NULL, MF_CHECK }, { NULL } };
static MENUITEM MGo[] = { { "&Inbox", MM_INBOX, -1 }, { "&Calendar", MM_CALENDAR, -1 }, { "C&ontacts", MM_CONTACTS, -1 }, { "&Tasks", MM_TASKS, -1 },
    { "&Sent Items", MM_SENT, -1 }, { "&Deleted Items", MM_DELETED, -1 }, { "-" }, { "To&day", MM_TODAY, -1 }, { NULL } };
static MENUITEM MTools[] = { { "&Check for New Mail\tF5", MM_CHECK, -1 }, { "&Address Book...\tCtrl+Shift+B", MM_ADDRESS, -1 }, { "&Find Items...", MM_FIND, -1 }, { NULL } };
static MENUITEM MCompose[] = { { "New &Message", MM_NEW, -1 }, { "New &Appointment", MM_NEWAPPT, -1 }, { "New &Contact", MM_NEWCONTACT, -1 },
    { "New &Task", MM_NEWTASK, -1 }, { "-" }, { "&Reply\tCtrl+R", MM_REPLY, -1 }, { "Reply to A&ll", MM_REPLYALL, -1 }, { "For&ward", MM_FORWARD, -1 }, { NULL } };
static MENUITEM MHelp[] = { { "Apex Mail &Help", MM_HELP, -1 }, { "-" }, { "&About Apex Mail", MM_ABOUT, -1 }, { NULL } };
static MENU MMenu[] = { { "&File", MFile }, { "&Edit", MEdit }, { "&View", MView }, { "&Go", MGo }, { "&Tools", MTools },
    { "&Compose", MCompose }, { "&Help", MHelp }, { NULL } };

static const TBITEM MBar[] = { { TB_NEWMAIL, MM_NEW }, { TBSEP }, { TB_PRINT, MM_PRINT }, { TB_DELETE, MM_DELETE }, { TBSEP },
    { TB_REPLY, MM_REPLY }, { TB_REPLYALL, MM_REPLYALL }, { TB_FORWARD, MM_FORWARD }, { TBSEP }, { TB_ADDRESS, MM_ADDRESS }, { TB_FIND, MM_FIND },
    { TBSEP }, { TB_CALENDAR, MM_NEWAPPT }, { TB_NEWCONTACT, MM_NEWCONTACT }, { TB_NEWTASK, MM_NEWTASK }, { TBSEP }, { TB_HELP, MM_HELP }, { TBEND } };

typedef struct { char File[13]; char From[24]; char To[60]; char Subject[64]; char Date[24]; char Stamp[14]; BYTE Read; } MSGHDR;
typedef struct { long Day; int Start, Mins; char Subject[48]; } APPT;           /* Day: yyyymmdd; Start: minutes after midnight */
typedef struct { char Name[40], Company[40], Phone[24], Email[32], Address[60]; } CONTACT;
typedef struct { BYTE Done; long Due; char Subject[60]; } TASK;

typedef struct {
    OFRAME F;
    int Folder;
    MSGHDR FAR *M; int NM, SelM, TopM;
    APPT FAR *A; int NA, SelA;
    CONTACT FAR *C; int NC, SelC;
    TASK FAR *T; int NT, SelT;
    long Day;                   /* the calendar's day */
    TEXTBOX Prev;               /* the preview of the selected message */
    BOOL Preview;
    char Dir[80];               /* this person's mailbox */
} MAIL;
#define ML(w) ((MAIL FAR *)(w)->Data)
static WIN *MailWin;

/* ------------------------------------------------------------------ dates */
static int DaysIn(int y, int m) { static const int d[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 }; return m == 2 && ((y % 4 == 0 && y % 100) || y % 400 == 0) ? 29 : d[m - 1]; }
static int Weekday(int y, int m, int d) { static const int t[] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 }; if (m < 3) y--; return (y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % 7; }
static long Today(void) { struct dosdate_t d; _dos_getdate(&d); return d.year * 10000L + d.month * 100 + d.day; }
static long AddDays(long Day, int n)
{
    int y = (int)(Day / 10000), m = (int)(Day / 100 % 100), d = (int)(Day % 100);
    while (n > 0) { if (++d > DaysIn(y, m)) { d = 1; if (++m > 12) { m = 1; y++; } } n--; }
    while (n < 0) { if (--d < 1) { if (--m < 1) { m = 12; y--; } d = DaysIn(y, m); } n++; }
    return y * 10000L + m * 100 + d;
}
static const char *MonthNames[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
static const char *DayNames[] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
static void DayText(long Day, char *Out)
{
    int y = (int)(Day / 10000), m = (int)(Day / 100 % 100), d = (int)(Day % 100);
    sprintf(Out, "%s, %s %d, %d", DayNames[Weekday(y, m, d)], MonthNames[m - 1], d, y);
}
static void TimeText(int Mins, char *Out) { int h = Mins / 60 % 12; sprintf(Out, "%d:%02d %s", h ? h : 12, Mins % 60, Mins < 720 ? "AM" : "PM"); }
static void Stamp(char *Out) { struct dosdate_t d; struct dostime_t t; _dos_getdate(&d); _dos_gettime(&t); sprintf(Out, "%04d%02d%02d%02d%02d%02d", d.year, d.month, d.day, t.hour, t.minute, t.second); }

/* ------------------------------------------------------------------ the mailboxes */
static void BoxName(const char *User, char *Out)        /* a person's name as a folder name: 8 letters and figures */
{
    int k = 0;
    for (; *User && k < 8; User++) if (isalnum((BYTE)*User)) Out[k++] = (char)toupper((BYTE)*User);
    if (!k) { strcpy(Out, "GUEST"); return; }
    Out[k] = 0;
}
static void BoxDir(const char *User, char *Out) { char b[10]; BoxName(User, b); sprintf(Out, "%s\\MAIL\\%s", OfficeDir, b); }

static void MakeBox(const char *Dir)
{
    char p[96];
    int i;
    sprintf(p, "%s\\MAIL", OfficeDir); mkdir(p);
    mkdir(Dir);
    for (i = 0; i < NFOLDERS; i++) if (FolderDirs[i][0]) { sprintf(p, "%s\\%s", Dir, FolderDirs[i]); mkdir(p); }
}

/* the people who log on here (USERS.INI), and anyone who already has a mailbox */
static int KnownUsers(char Names[][24], int Max)
{
    char p[96], line[80];
    FILE *f;
    int n = 0;
    struct find_t ff;
    sprintf(p, "%s\\USERS.INI", HomeDir);
    if ((f = fopen(p, "r")) != NULL) {
        while (n < Max && fgets(line, sizeof(line), f)) {
            char *eq = strchr(line, '=');
            if (!eq || line[0] == ';' || line[0] == '[') continue;
            *eq = 0;
            strncpy(Names[n], line, 23); Names[n][23] = 0; n++;
        }
        fclose(f);
    }
    sprintf(p, "%s\\MAIL\\*.*", OfficeDir);
    if (!_dos_findfirst(p, _A_SUBDIR, &ff)) do {
        int i;
        char b[10];
        if (!(ff.attrib & _A_SUBDIR) || ff.name[0] == '.') continue;
        for (i = 0; i < n; i++) { BoxName(Names[i], b); if (!stricmp(b, ff.name)) break; }
        if (i == n && n < Max) { strcpy(Names[n], ff.name); strlwr(Names[n] + 1); n++; }
    } while (!_dos_findnext(&ff));
    return n;
}

static BOOL WriteMsg(const char *Dir, const char *From, const char *To, const char *Subject, const char FAR *Body, unsigned Len, BOOL Read)
{
    char p[96], date[40], t[12], st[16];
    FILE *f;
    unsigned i;
    long n = Ticks();
    do { sprintf(p, "%s\\M%07ld.MSG", Dir, n++ % 10000000L); } while (access(p, 0) == 0);
    if (!(f = fopen(p, "w"))) return FALSE;
    FmtDate(date, FALSE); FmtTime(t); strcat(date, " "); strcat(date, t);
    Stamp(st);
    fprintf(f, "From: %s\nTo: %s\nSubject: %s\nDate: %s\nStamp: %s\nRead: %d\n\n", From, To, Subject, date, st, Read ? 1 : 0);
    for (i = 0; i < Len; i++) fputc(Body[i], f);
    fclose(f);
    return TRUE;
}

static void Welcome(const char *Dir)
{
    static const char body[] =
        "Welcome to Apex Mail, part of Apex Office 97.\n\n"
        "Apex Mail keeps your messages, your calendar, the people you know and the things you have to do, all in one place. "
        "Click the pictures down the left side (the Outlook bar) to move between them.\n\n"
        "To write to someone who uses this computer, click New Message and type their name in the To box (the name they log on to Apex97 with). "
        "The message arrives in their Inbox the next time they look.\n\n"
        "In the Calendar, double-click a time to make an appointment. In Contacts, click New Contact. In Tasks, click the top line to add one.\n\n"
        "Enjoy!\nThe Apex Office team";
    WriteMsg(Dir, "Apex Office", UserName[0] ? UserName : "You", "Welcome to Apex Mail!", body, sizeof(body) - 1, FALSE);
}

static void LoadFolder(MAIL FAR *m)
{
    char p[96], line[100];
    struct find_t ff;
    int i, j;
    m->NM = 0;
    if (!FolderDirs[m->Folder][0]) return;
    sprintf(p, "%s\\%s\\*.MSG", m->Dir, FolderDirs[m->Folder]);
    if (!_dos_findfirst(p, _A_NORMAL, &ff)) do {
        FILE *f;
        MSGHDR FAR *h = &m->M[m->NM];
        char q[96];
        if (m->NM >= MAXMSG) break;
        _fmemset(h, 0, sizeof(MSGHDR));
        _fstrcpy(h->File, ff.name);
        sprintf(q, "%s\\%s\\%s", m->Dir, FolderDirs[m->Folder], ff.name);
        if (!(f = fopen(q, "r"))) continue;
        while (fgets(line, sizeof(line), f) && line[0] != '\n') {
            line[strcspn(line, "\r\n")] = 0;
            if (!strncmp(line, "From: ", 6)) _fstrncpy(h->From, line + 6, 23);
            else if (!strncmp(line, "To: ", 4)) _fstrncpy(h->To, line + 4, 59);
            else if (!strncmp(line, "Subject: ", 9)) _fstrncpy(h->Subject, line + 9, 63);
            else if (!strncmp(line, "Date: ", 6)) _fstrncpy(h->Date, line + 6, 23);
            else if (!strncmp(line, "Stamp: ", 7)) _fstrncpy(h->Stamp, line + 7, 13);
            else if (!strncmp(line, "Read: ", 6)) h->Read = (BYTE)(line[6] == '1');
        }
        fclose(f);
        m->NM++;
    } while (!_dos_findnext(&ff));
    /* newest first */
    for (i = 0; i < m->NM; i++) for (j = i + 1; j < m->NM; j++)
        if (_fstrcmp(m->M[j].Stamp, m->M[i].Stamp) > 0) { MSGHDR t; _fmemcpy(&t, &m->M[i], sizeof(t)); _fmemcpy(&m->M[i], &m->M[j], sizeof(t)); _fmemcpy(&m->M[j], &t, sizeof(t)); }
    if (m->SelM >= m->NM) m->SelM = m->NM - 1;
    if (m->SelM < 0 && m->NM) m->SelM = 0;
}

static void MsgPath(MAIL FAR *m, int k, char *Out) { char f[13]; _fstrcpy(f, m->M[k].File); sprintf(Out, "%s\\%s\\%s", m->Dir, FolderDirs[m->Folder], f); }

/* the message's text (after its header) into Buf */
static unsigned ReadBody(const char *Path, char FAR *Buf, unsigned Max, BOOL MarkRead)
{
    FILE *f = fopen(Path, MarkRead ? "r+b" : "rb");
    char line[100];
    unsigned n = 0;
    int c;
    long readAt = -1;
    if (!f) return 0;
    for (;;) {
        long at = ftell(f);
        if (!fgets(line, sizeof(line), f) || line[0] == '\n' || line[0] == '\r') break;
        if (!strncmp(line, "Read: ", 6)) readAt = at + 6;
    }
    while (n < Max && (c = fgetc(f)) != EOF) if (c != '\r') Buf[n++] = (char)c;
    Buf[n] = 0;
    if (MarkRead && readAt >= 0) { fseek(f, readAt, SEEK_SET); fputc('1', f); }
    fclose(f);
    return n;
}

/* ------------------------------------------------------------------ the calendar, contacts and tasks: files */
static void DataPath(MAIL FAR *m, const char *Name, char *Out) { char d[80]; _fstrcpy(d, m->Dir); sprintf(Out, "%s\\%s", d, Name); }

static void LoadData(MAIL FAR *m)
{
    char p[96], line[200];
    FILE *f;
    m->NA = m->NC = m->NT = 0;
    DataPath(m, "CALENDAR.DAT", p);
    if ((f = fopen(p, "r")) != NULL) {
        while (m->NA < MAXAPPT && fgets(line, sizeof(line), f)) {
            APPT FAR *a = &m->A[m->NA];
            long day; int st, mi, n = 0;
            if (sscanf(line, "%ld %d %d %n", &day, &st, &mi, &n) >= 3 && n) {
                line[strcspn(line, "\r\n")] = 0;
                a->Day = day; a->Start = st; a->Mins = mi; _fstrncpy(a->Subject, line + n, 47); a->Subject[47] = 0;
                m->NA++;
            }
        }
        fclose(f);
    }
    DataPath(m, "CONTACTS.DAT", p);
    if ((f = fopen(p, "r")) != NULL) {
        while (m->NC < MAXCONT && fgets(line, sizeof(line), f)) {
            CONTACT FAR *c = &m->C[m->NC];
            char *fld[5], *s = line;
            int k;
            line[strcspn(line, "\r\n")] = 0;
            for (k = 0; k < 5; k++) { fld[k] = s; s = strchr(s, '|'); if (!s) { k++; break; } *s++ = 0; }
            for (; k < 5; k++) fld[k] = "";
            _fstrncpy(c->Name, fld[0], 39); _fstrncpy(c->Company, fld[1], 39); _fstrncpy(c->Phone, fld[2], 23);
            _fstrncpy(c->Email, fld[3], 31); _fstrncpy(c->Address, fld[4], 59);
            c->Name[39] = c->Company[39] = c->Phone[23] = c->Email[31] = c->Address[59] = 0;
            if (c->Name[0]) m->NC++;
        }
        fclose(f);
    }
    DataPath(m, "TASKS.DAT", p);
    if ((f = fopen(p, "r")) != NULL) {
        while (m->NT < MAXTASK && fgets(line, sizeof(line), f)) {
            TASK FAR *t = &m->T[m->NT];
            int done, n = 0; long due;
            if (sscanf(line, "%d %ld %n", &done, &due, &n) >= 2 && n) {
                line[strcspn(line, "\r\n")] = 0;
                t->Done = (BYTE)done; t->Due = due; _fstrncpy(t->Subject, line + n, 59); t->Subject[59] = 0;
                m->NT++;
            }
        }
        fclose(f);
    }
}

static void SaveData(MAIL FAR *m)
{
    char p[96], s[200];
    FILE *f;
    int i;
    DataPath(m, "CALENDAR.DAT", p);
    if ((f = fopen(p, "w")) != NULL) { for (i = 0; i < m->NA; i++) { _fstrcpy(s, m->A[i].Subject); fprintf(f, "%ld %d %d %s\n", m->A[i].Day, m->A[i].Start, m->A[i].Mins, s); } fclose(f); }
    DataPath(m, "CONTACTS.DAT", p);
    if ((f = fopen(p, "w")) != NULL) {
        for (i = 0; i < m->NC; i++) {
            CONTACT c;
            _fmemcpy(&c, &m->C[i], sizeof(c));
            fprintf(f, "%s|%s|%s|%s|%s\n", c.Name, c.Company, c.Phone, c.Email, c.Address);
        }
        fclose(f);
    }
    DataPath(m, "TASKS.DAT", p);
    if ((f = fopen(p, "w")) != NULL) { for (i = 0; i < m->NT; i++) { _fstrcpy(s, m->T[i].Subject); fprintf(f, "%d %ld %s\n", m->T[i].Done, m->T[i].Due, s); } fclose(f); }
}

/* ------------------------------------------------------------------ the message window (reading or writing) */
typedef struct {
    OFRAME F;
    TEXTBOX Body;
    BOOL Compose, Dirty;
    char From[24], Date[24];
} MSGWIN;
#define MW(w) ((MSGWIN FAR *)(w)->Data)
enum { MW_SEND = 200, MW_CLOSE, MW_PRINT, MW_REPLY, MW_REPLYALL, MW_FORWARD, MW_DELETE, MW_ADDRESS, MW_TO = 210, MW_CC, MW_SUBJ };
static const TBITEM CBar[] = { { TB_SEND, MW_SEND }, { TBSEP }, { TB_CUT, 0 }, { TB_COPY, 0 }, { TB_PASTE, 0 }, { TBSEP }, { TB_ADDRESS, MW_ADDRESS }, { TBSEP }, { TB_HELP, MM_HELP }, { TBEND } };
static const TBITEM RBar[] = { { TB_PRINT, MW_PRINT }, { TB_DELETE, MW_DELETE }, { TBSEP }, { TB_REPLY, MW_REPLY }, { TB_REPLYALL, MW_REPLYALL }, { TB_FORWARD, MW_FORWARD }, { TBSEP }, { TB_HELP, MM_HELP }, { TBEND } };
static MENUITEM CwFile[] = { { "&Send\tCtrl+Enter", MW_SEND, -1 }, { "-" }, { "&Close", MW_CLOSE, -1 }, { NULL } };
static MENU CwMenu[] = { { "&File", CwFile }, { NULL } };
static MENUITEM RwFile[] = { { "&Print...", MW_PRINT, -1 }, { "&Delete", MW_DELETE, -1 }, { "-" }, { "&Close", MW_CLOSE, -1 }, { NULL } };
static MENUITEM RwCompose[] = { { "&Reply", MW_REPLY, -1 }, { "Reply to &All", MW_REPLYALL, -1 }, { "For&ward", MW_FORWARD, -1 }, { NULL } };
static MENU RwMenu[] = { { "&File", RwFile }, { "&Compose", RwCompose }, { NULL } };

static RECT BodyRect(WIN *w) { RECT d = OfDoc(w); return MkRect(d.x + 8, d.y + 88, d.w - 16, d.h - 96); }

static void MwPaint(WIN *w, RECT d)
{
    MSGWIN FAR *mw = MW(w);
    RECT b = BodyRect(w);
    FillRect(d.x, d.y, d.w, d.h, Sc.Face);
    if (!mw->Compose) {
        char s[100];
        CTRL *c = FindCtrl(w, MW_TO);
        DrawText(&FontUi, d.x + 10, d.y + 8, "From:", Sc.Text);
        _fstrcpy(s, mw->From); DrawText(&FontBold, d.x + 70, d.y + 8, s, Sc.Text);
        _fstrcpy(s, mw->Date); DrawText(&FontUi, d.x + d.w - 12 - TextWidth(&FontUi, s), d.y + 8, s, Sc.Text);
        (void)c;
    }
    Bevel(b.x - 2, b.y - 2, b.w + 4, b.h + 4, TRUE);
    TbxPaint(&mw->Body, b, w == Active);
}

static void MwMouse(WIN *w, int Ev, int x, int y)
{
    MSGWIN FAR *mw = MW(w);
    RECT d = OfDoc(w), b = BodyRect(w);
    int sx = x + d.x, sy = y + d.y;
    if (Ev == M_MOVE) { CursorSet(RectHit(&b, sx, sy) ? CUR_IBEAM : CUR_ARROW); return; }
    if (RectHit(&b, sx, sy) || Ev == M_DRAG) {
        if (Ev == M_DOWN) w->Focus = -1;
        TbxMouse(&mw->Body, b, Ev, sx, sy);
        Invalidate(b);
    }
}

static void SendMail(WIN *w);
static void MwCommand(WIN *w, int Id);
static void Select(WIN *w, int k);
static BOOL MwKey(WIN *w, int k)
{
    MSGWIN FAR *mw = MW(w);
    if ((k & 0xFF) == 10 && (KeyShift() & SHIFT_CTRL) && mw->Compose) { SendMail(w); return TRUE; }     /* Ctrl+Enter */
    if (k == K_TAB && w->Focus >= 0 && w->Ctrl[w->Focus].Id == MW_SUBJ) { w->Focus = -1; InvalidateWin(w); return TRUE; }    /* on into the message */
    if (k == K_STAB && w->Focus < 0) { int i; for (i = 0; i < w->NCtrl; i++) if (w->Ctrl[i].Id == MW_SUBJ) w->Focus = i; InvalidateWin(w); return TRUE; }
    if (w->Focus >= 0 && w->Ctrl[w->Focus].Type == CT_EDIT) return FALSE;      /* (the To, Cc and Subject boxes) */
    if (k == K_TAB || k == K_STAB) return FALSE;
    if (TbxKey(&mw->Body, BodyRect(w), k)) {
        RECT b = BodyRect(w);
        mw->Dirty = mw->Compose;
        Invalidate(MkRect(b.x, b.y + mw->Body.DirtyY, b.w, b.h - mw->Body.DirtyY));       /* (from the changed line down) */
        return TRUE;
    }
    return FALSE;
}

static void MwTimer(WIN *w)
{
    BOOL on = ((Ticks() / 9) & 1) == 0;
    if (on != TbxCaretOn && w == Active && w->Focus < 0) { TbxCaretOn = on; Invalidate(BodyRect(w)); }
}

static BOOL MwClose(WIN *w)
{
    MSGWIN FAR *mw = MW(w);
    if (mw->Compose && (mw->Dirty || mw->Body.Len)) {
        int r = MessageBox(w, "Apex Mail", "This message hasn't been sent. Close it anyway?\n\n(It will be lost.)", ICO_QUESTION, MB_YESNO);
        if (r != ID_YES) return FALSE;
    }
    return TRUE;
}
static void MwDestroy(WIN *w) { MSGWIN FAR *mw = MW(w); TbxFree(&mw->Body); _ffree(mw); w->Data = NULL; }

static WIN *OpenMsgWin(BOOL Compose, const char *To, const char *Subject, const char FAR *Body, const char *From, const char *Date)
{
    MSGWIN FAR *mw = (MSGWIN FAR *)OAlloc(sizeof(MSGWIN));
    WIN *w;
    char t[90];
    if (!mw) return NULL;
    _fmemset(mw, 0, sizeof(MSGWIN));
    if (!TbxInit(&mw->Body, 6000, Body)) { _ffree(mw); MessageBox(NULL, "Apex Mail", "There isn't enough memory to open another message.", ICO_ERROR, MB_OK); return NULL; }
    mw->Body.Face = FACE_SANS; mw->Body.Pt = 1; mw->Body.ReadOnly = !Compose;
    mw->Compose = Compose;
    if (From) _fstrncpy(mw->From, From, 23);
    if (Date) _fstrncpy(mw->Date, Date, 23);
    sprintf(t, Compose ? "%s - Message" : "%s - Message", Subject && Subject[0] ? Subject : Compose ? "Untitled" : "(no subject)");
    w = WinCreate(t, ICO_MAIL, 60 + (int)(Ticks() % 5) * 16, 40 + (int)(Ticks() % 5) * 14, MIN(ScreenW - 80, 560), MIN(WorkArea.h - 60, 420), WS_NORMAL);
    if (!w) { TbxFree(&mw->Body); _ffree(mw); return NULL; }
    w->Menu = Compose ? CwMenu : RwMenu;
    WinLayout(w);
    mw->F.Bar[0] = Compose ? CBar : RBar; mw->F.NBars = 1;
    mw->F.DocPaint = MwPaint; mw->F.DocMouse = MwMouse; mw->F.AppTimer = MwTimer;
    OfInit(w, &mw->F);
    w->Command = MwCommand; w->Key = MwKey; w->Close = MwClose; w->Destroy = MwDestroy; w->Resized = InvalidateWin;
    w->MinW = 320; w->MinH = 240;
    {
        int top = OfTop(w);
        AddCtrl(w, CT_LABEL, 0, 10, top + (Compose ? 10 : 30), 56, 16, "To:");
        AddCtrl(w, CT_EDIT, MW_TO, 70, top + (Compose ? 6 : 26), 380, 22, To ? To : "");
        if (Compose) {
            AddCtrl(w, CT_BUTTON, MW_ADDRESS, 456, top + 6, 70, 22, "&Names...");
            AddCtrl(w, CT_LABEL, 0, 10, top + 36, 56, 16, "Cc:");
            AddCtrl(w, CT_EDIT, MW_CC, 70, top + 32, 380, 22, "");
        }
        AddCtrl(w, CT_LABEL, 0, 10, top + 62, 56, 16, "Subject:");
        AddCtrl(w, CT_EDIT, MW_SUBJ, 70, top + 58, 380, 22, Subject ? Subject : "");
        if (!Compose) { int i; for (i = 0; i < w->NCtrl; i++) if (w->Ctrl[i].Type == CT_EDIT) w->Ctrl[i].Flags |= CF_GREY; }
    }
    w->Focus = Compose ? (To && To[0] ? -1 : 1) : -1;
    if (Compose && To && To[0]) mw->Body.Caret = mw->Body.Anchor = 0;
    WinShow(w);
    return w;
}

static void Deliver(WIN *w, const char *ToList, const char *Cc, const char *Subject, const char FAR *Body, unsigned Len)
{
    static char names[20][24];
    char all[200], *p, me[10], dir[96], bad[160] = "";
    int n = KnownUsers(names, 20), sent = 0;
    sprintf(all, "%s;%s", ToList, Cc);
    BoxName(UserName[0] ? UserName : "GUEST", me);
    for (p = strtok(all, ";,"); p; p = strtok(NULL, ";,")) {
        char who[24], b[10];
        int i;
        while (*p == ' ') p++;
        strncpy(who, p, 23); who[23] = 0;
        while (strlen(who) && who[strlen(who) - 1] == ' ') who[strlen(who) - 1] = 0;
        if (!who[0]) continue;
        BoxName(who, b);
        for (i = 0; i < n; i++) { char c[10]; BoxName(names[i], c); if (!strcmp(c, b)) break; }
        if (i == n && stricmp(b, me)) {     /* no one by that name here */
            if (strlen(bad) + strlen(who) < 150) { if (bad[0]) strcat(bad, ", "); strcat(bad, who); }
            continue;
        }
        BoxDir(who, dir);
        MakeBox(dir);
        strcat(dir, "\\INBOX");
        if (WriteMsg(dir, UserName[0] ? UserName : "Guest", ToList, Subject, Body, Len, FALSE)) sent++;
    }
    BoxDir(UserName[0] ? UserName : "GUEST", dir);
    strcat(dir, "\\SENT");
    if (sent) WriteMsg(dir, UserName[0] ? UserName : "Guest", ToList, Subject, Body, Len, TRUE);
    if (bad[0]) {       /* the undeliverable report, as a mail system would send it */
        char msg[400];
        BoxDir(UserName[0] ? UserName : "GUEST", dir);
        strcat(dir, "\\INBOX");
        sprintf(msg, "Your message did not reach some or all of the people it was for.\n\n      Subject: %s\n\nApex Mail couldn't find anyone using this computer called:\n\n      %s\n\nCheck the spelling of the names (they're the names people log on to Apex97 with).", Subject, bad);
        {
            char us[80];
            sprintf(us, "Undeliverable: %.60s", Subject);
            WriteMsg(dir, "Apex Mail", UserName, us, msg, (unsigned)strlen(msg), FALSE);
        }
    }
    if (MailWin) { LoadFolder(ML(MailWin)); if (ML(MailWin)->NM) Select(MailWin, 0); InvalidateWin(MailWin); }
    (void)w;
}

static void SendMail(WIN *w)
{
    MSGWIN FAR *mw = MW(w);
    CTRL *to = FindCtrl(w, MW_TO), *cc = FindCtrl(w, MW_CC), *sj = FindCtrl(w, MW_SUBJ);
    if (!to || !to->Buf[0]) { MessageBox(w, "Apex Mail", "There must be at least one name in the To box.", ICO_WARN, MB_OK); w->Focus = 1; return; }
    Deliver(w, to->Buf, cc ? cc->Buf : "", sj ? sj->Buf : "", mw->Body.Buf, mw->Body.Len);
    SoundPlay(SND_DEFAULT);
    mw->Dirty = FALSE; mw->Body.Len = 0;
    WinDestroy(w);
}

/* the Address Book: pick people */
static char PickedNames[160];
static void AbCmd(WIN *w, int Id)
{
    CTRL *l = FindCtrl(w, 10);
    if ((Id == 11 || Id == 10 + 10000) && l && l->Value >= 0 && l->Items) {
        if (strlen(PickedNames) + strlen(l->Items[l->Value]) < 150) { if (PickedNames[0]) strcat(PickedNames, "; "); strcat(PickedNames, l->Items[l->Value]); }
        { CTRL *e = FindCtrl(w, 12); if (e) { strncpy(e->Buf, PickedNames, e->BufLen - 1); CtrlInvalidate(w, e); } }
    }
    if (Id == ID_OK || Id == ID_CANCEL) {
        CTRL *e = FindCtrl(w, 12);
        if (e) strncpy(PickedNames, e->Buf, 159);
        w->Result = Id; WinDestroy(w);
    }
}
static BOOL AddressBook(WIN *Owner, char *Out, int Max)
{
    static char names[20][24];
    static const char *items[20];
    int n = KnownUsers(names, 20), i;
    WIN *w = WinCreate("Address Book", -1, 0, 0, 2 * FRAME + 360, 2 * FRAME + CAPTION + 250, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
    CTRL *c;
    if (!w) return FALSE;
    for (i = 0; i < n; i++) items[i] = names[i];
    WinCenter(w);
    w->Owner = Owner; w->Command = AbCmd;
    strncpy(PickedNames, Out, 159);
    AddCtrl(w, CT_LABEL, 0, 12, 10, 300, 16, "People who use this computer:");
    c = AddCtrl(w, CT_LIST, 10, 12, 28, 220, 150, ""); c->Items = items; c->Count = n; c->Value = n ? 0 : -1;
    AddCtrl(w, CT_BUTTON, 11, 242, 28, 104, 23, "&To ->");
    AddCtrl(w, CT_LABEL, 0, 12, 188, 30, 16, "To:");
    AddCtrl(w, CT_EDIT, 12, 44, 184, 302, 22, PickedNames);
    AddCtrl(w, CT_BUTTON, ID_OK, 186, 216, 76, 23, "OK")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, ID_CANCEL, 270, 216, 76, 23, "Cancel");
    WinShow(w);
    if (RunModal(w) != ID_OK) return FALSE;
    strncpy(Out, PickedNames, Max - 1); Out[Max - 1] = 0;
    return TRUE;
}

static void Reply(WIN *From, int How, const char *Sender, const char *To, const char *Subject, const char FAR *Body, const char *Date)
{
    char FAR *quoted = (char FAR *)OAlloc(6100);
    char subj[80], to[100];
    unsigned n = 0;
    const char FAR *p = Body;
    if (!quoted) return;
    n += sprintf(quoted, "\n\n-----Original Message-----\nFrom: %s\nSent: %s\nTo: %s\nSubject: %s\n\n", Sender, Date, To, Subject);
    while (*p && n < 6000) quoted[n++] = *p++;
    quoted[n] = 0;
    if (How == 2) sprintf(subj, "FW: %s", Subject);
    else sprintf(subj, strnicmp(Subject, "RE:", 3) ? "RE: %s" : "%s", Subject);
    if (How == 2) to[0] = 0;
    else if (How == 1) sprintf(to, "%s; %s", Sender, To);
    else strcpy(to, Sender);
    OpenMsgWin(TRUE, to, subj, quoted, NULL, NULL);
    _ffree(quoted);
    (void)From;
}

static void MwCommand(WIN *w, int Id)
{
    MSGWIN FAR *mw = MW(w);
    CTRL *to = FindCtrl(w, MW_TO), *sj = FindCtrl(w, MW_SUBJ);
    char from[24], date[24], subj[64], tos[64];
    _fstrcpy(from, mw->From); _fstrcpy(date, mw->Date);
    strcpy(subj, sj ? sj->Buf : ""); strcpy(tos, to ? to->Buf : "");
    switch (Id) {
    case MW_SEND: SendMail(w); break;
    case MW_CLOSE: WinClose(w); break;
    case MW_PRINT: OfficePrint(w, subj[0] ? subj : "this message", mw->Body.Buf, mw->Body.Len); break;
    case MW_REPLY: case MW_REPLYALL: case MW_FORWARD:
        Reply(w, Id == MW_REPLY ? 0 : Id == MW_REPLYALL ? 1 : 2, from, tos, subj, mw->Body.Buf, date);
        break;
    case MW_DELETE: WinClose(w); if (MailWin) MailWin->Command(MailWin, MM_DELETE); break;
    case MW_ADDRESS: if (to && AddressBook(w, to->Buf, to->BufLen)) CtrlInvalidate(w, to); break;
    case MM_HELP: OfficeHelp(w, "Apex Mail"); break;
    }
}

/* ------------------------------------------------------------------ the main window: painting */
static RECT Content(WIN *w) { RECT d = OfDoc(w); return MkRect(d.x + BARW, d.y + BANNERH, d.w - BARW, d.h - BANNERH); }

static void PaintBar(WIN *w, RECT d)
{
    MAIL FAR *m = ML(w);
    int i;
    FillRect(d.x, d.y, BARW, d.h, Sc.Shadow);
    Bevel1(d.x, d.y, BARW, 20, FALSE);
    FillRect(d.x + 1, d.y + 1, BARW - 2, 18, Sc.Face);
    DrawText(&FontUi, d.x + (BARW - TextWidth(&FontUi, "Apex Mail")) / 2, d.y + 3, "Apex Mail", Sc.Text);
    for (i = 0; i < NFOLDERS; i++) {
        int y = d.y + 28 + i * 58;
        const char *n = FolderNames[i];
        if (y + 50 > d.y + d.h) break;
        if (i == m->Folder) { Bevel1(d.x + BARW / 2 - 20, y - 2, 40, 38, TRUE); }
        DrawPic(&Icon32[FolderIcons[i]], d.x + BARW / 2 - 16, y);
        DrawText(&FontUi, d.x + (BARW - TextWidth(&FontUi, n)) / 2, y + 38, n, C_WHITE);
    }
    VLine(d.x + BARW - 1, d.y, d.h, C_BLACK);
}

static void Banner(WIN *w, RECT d)
{
    MAIL FAR *m = ML(w);
    char s[60];
    RECT b = MkRect(d.x + BARW, d.y, d.w - BARW, BANNERH);
    FillRect(b.x, b.y, b.w, b.h, Sc.Shadow);
    ODrawText(FACE_SANS, 4, ST_BOLD, b.x + 8, b.y + 3, FolderNames[m->Folder], 30, C_WHITE);
    if (m->Folder == F_CALENDAR) { DayText(m->Day, s); DrawText(&FontBold, b.x + b.w - 8 - TextWidth(&FontBold, s), b.y + 8, s, C_WHITE); }
    else if (m->Folder == F_INBOX || m->Folder == F_SENT || m->Folder == F_DELETED) {
        int unread = 0, i;
        for (i = 0; i < m->NM; i++) if (!m->M[i].Read) unread++;
        sprintf(s, "%d Item%s, %d Unread", m->NM, m->NM == 1 ? "" : "s", unread);
        DrawText(&FontUi, b.x + b.w - 8 - TextWidth(&FontUi, s), b.y + 8, s, C_WHITE);
    }
    if (m->Folder != F_CALENDAR) DrawPic(&Icon16[FolderIcons[m->Folder]], b.x + b.w - 8 - 16 - 160, b.y + 7);
}

static int ListRows(WIN *w) { MAIL FAR *m = ML(w); RECT c = Content(w); int h = m->Preview ? c.h / 2 : c.h; return MAX(1, (h - 20) / 18); }

static void PaintMessages(WIN *w, RECT c)
{
    MAIL FAR *m = ML(w);
    int i, y, lh = m->Preview ? c.h / 2 : c.h;
    static const char *heads[] = { "!", "From", "Subject", "Received" };
    int cols[5];
    char s[80];
    cols[0] = c.x; cols[1] = c.x + 24; cols[2] = c.x + 24 + 130; cols[3] = c.x + c.w - 16 - 130; cols[4] = c.x + c.w - 16;
    FillRect(c.x, c.y, c.w, lh, C_WHITE);
    for (i = 0; i < 4; i++) { Bevel1(cols[i], c.y, cols[i + 1] - cols[i], 18, FALSE); FillRect(cols[i] + 1, c.y + 1, cols[i + 1] - cols[i] - 2, 16, Sc.Face); DrawText(&FontUi, cols[i] + 4, c.y + 2, m->Folder == F_SENT && i == 1 ? "To" : heads[i], Sc.Text); }
    for (i = m->TopM, y = c.y + 19; i < m->NM && y + 18 <= c.y + lh; i++, y += 18) {
        MSGHDR FAR *h = &m->M[i];
        BOOL sel = i == m->SelM;
        FONT *f = h->Read ? &FontUi : &FontBold;
        BYTE fg = sel ? Sc.HighlightText : Sc.Text;
        if (sel) FillRect(c.x, y, c.w - 16, 18, Sc.Highlight);
        DrawPic(&Icon16[ICO_MAIL], cols[0] + 4, y + 1);
        _fstrcpy(s, m->Folder == F_SENT ? h->To : h->From); DrawTextFit(f, cols[1] + 4, y + 2, s, fg, cols[2] - cols[1] - 8);
        _fstrcpy(s, h->Subject[0] ? h->Subject : (char FAR *)"(no subject)"); DrawTextFit(f, cols[2] + 4, y + 2, s, fg, cols[3] - cols[2] - 8);
        _fstrcpy(s, h->Date); DrawTextFit(f, cols[3] + 4, y + 2, s, fg, cols[4] - cols[3] - 8);
    }
    if (!m->NM) DrawText(&FontUi, c.x + (c.w - TextWidth(&FontUi, "There are no items to show in this view.")) / 2, c.y + 30, "There are no items to show in this view.", Sc.Shadow);
    DrawScrollbar(MkRect(c.x + c.w - 16, c.y + 18, 16, lh - 18), TRUE, m->TopM, MAX(m->NM, 1), ListRows(w));
    if (m->Preview) {       /* the preview pane: the selected message */
        RECT p = MkRect(c.x, c.y + lh, c.w, c.h - lh);
        FillRect(p.x, p.y, p.w, 4, Sc.Face);
        FillRect(p.x, p.y + 4, p.w, p.h - 4, C_WHITE);
        if (m->SelM >= 0 && m->SelM < m->NM) {
            MSGHDR FAR *h = &m->M[m->SelM];
            FillRect(p.x, p.y + 4, p.w, 38, Sc.Face);
            _fstrcpy(s, h->From); sprintf(s + 40, "From: %s", s); DrawText(&FontBold, p.x + 6, p.y + 7, s + 40, Sc.Text);
            _fstrcpy(s, h->Subject); sprintf(s + 40, "Subject: %.36s", s); DrawText(&FontUi, p.x + 6, p.y + 24, s + 40, Sc.Text);
            m->Prev.Back = C_WHITE;
            TbxPaint(&m->Prev, MkRect(p.x + 2, p.y + 44, p.w - 4, p.h - 46), FALSE);
        }
    }
}

static RECT MonthRect(RECT c) { return MkRect(c.x + c.w - 190, c.y + 6, 180, 150); }

static void PaintCalendar(WIN *w, RECT c)
{
    MAIL FAR *m = ML(w);
    int slot, y, i, day = (int)(m->Day % 100), mon = (int)(m->Day / 100 % 100), yr = (int)(m->Day / 10000);
    RECT dv = MkRect(c.x, c.y, c.w - 200, c.h), mr = MonthRect(c);
    char s[40];
    FillRect(c.x, c.y, c.w, c.h, Sc.Face);
    /* the day: half hours from 8:00 to 18:00, the working day pale yellow */
    for (slot = 0, y = dv.y; y < dv.y + dv.h && slot < 32; slot++, y += 20) {
        int mins = 7 * 60 + slot * 30;
        BOOL work = mins >= 8 * 60 && mins < 17 * 60;
        FillRect(dv.x + 50, y, dv.w - 50, 20, work ? CUBE(5, 5, 4) : CUBE(4, 4, 3));
        HLine(dv.x + 50, y + 19, dv.w - 50, mins % 60 ? CUBE(4, 4, 2) : Sc.Shadow);
        FillRect(dv.x, y, 50, 20, Sc.Face);
        if (mins % 60 == 0) {
            int h = mins / 60 % 12;
            sprintf(s, "%d", h ? h : 12);
            ODrawText(FACE_SANS, 3, 0, dv.x + 26 - OTextWidth(FACE_SANS, 3, 0, s, 4), y + 1, s, 4, Sc.Text);
            DrawText(&FontUi, dv.x + 30, y + 2, mins < 720 ? "am" : "pm", Sc.Text);
            HLine(dv.x + 4, y + 19, 44, Sc.Shadow);
        }
    }
    VLine(dv.x + 49, dv.y, dv.h, Sc.Shadow);
    /* the day's appointments */
    for (i = 0; i < m->NA; i++) {
        APPT FAR *a = &m->A[i];
        int ay, ah;
        if (a->Day != m->Day) continue;
        ay = dv.y + (a->Start - 7 * 60) * 20 / 30; ah = MAX(20, a->Mins * 20 / 30);
        if (ay + ah < dv.y || ay > dv.y + dv.h) continue;
        FillRect(dv.x + 54, ay + 1, dv.w - 60, ah - 2, C_WHITE);
        FrameRect(dv.x + 54, ay + 1, dv.w - 60, ah - 2, i == m->SelA ? C_BLACK : C_BLUE);
        FillRect(dv.x + 54, ay + 1, 5, ah - 2, C_BLUE);
        TimeText(a->Start, s);
        DrawText(&FontBold, dv.x + 62, ay + 3, s, Sc.Text);
        _fstrcpy(s, a->Subject);
        DrawTextFit(&FontUi, dv.x + 62 + TextWidth(&FontBold, "00:00 PM") + 8, ay + 3, s, Sc.Text, dv.w - 140);
    }
    /* the month */
    FillRect(mr.x, mr.y, mr.w, mr.h, C_WHITE);
    Bevel1(mr.x - 1, mr.y - 1, mr.w + 2, mr.h + 2, TRUE);
    FillRect(mr.x, mr.y, mr.w, 18, Sc.Face);
    sprintf(s, "%s %d", MonthNames[mon - 1], yr);
    DrawText(&FontBold, mr.x + (mr.w - TextWidth(&FontBold, s)) / 2, mr.y + 2, s, Sc.Text);
    DrawText(&FontBold, mr.x + 4, mr.y + 2, "<", Sc.Text); DrawText(&FontBold, mr.x + mr.w - 10, mr.y + 2, ">", Sc.Text);
    for (i = 0; i < 7; i++) { s[0] = "SMTWTFS"[i]; s[1] = 0; DrawText(&FontUi, mr.x + 6 + i * 25, mr.y + 20, s, Sc.Text); }
    HLine(mr.x + 4, mr.y + 35, mr.w - 8, Sc.Shadow);
    {
        int first = Weekday(yr, mon, 1), d, today = Today() / 100 == m->Day / 100 ? (int)(Today() % 100) : 0;
        for (d = 1; d <= DaysIn(yr, mon); d++) {
            int cell = first + d - 1, x = mr.x + 4 + (cell % 7) * 25, yy = mr.y + 38 + (cell / 7) * 18;
            BOOL has = FALSE;
            for (i = 0; i < m->NA; i++) if (m->A[i].Day == yr * 10000L + mon * 100 + d) has = TRUE;
            sprintf(s, "%d", d);
            if (d == day) FillRect(x - 1, yy, 23, 17, Sc.Highlight);
            if (d == today) FrameRect(x - 2, yy - 1, 25, 19, C_RED);
            DrawText(has ? &FontBold : &FontUi, x + 20 - TextWidth(&FontUi, s) - 2, yy + 2, s, d == day ? Sc.HighlightText : Sc.Text);
        }
    }
    /* the TaskPad */
    {
        RECT tp = MkRect(mr.x, mr.y + mr.h + 10, mr.w, c.y + c.h - (mr.y + mr.h + 16));
        FillRect(tp.x, tp.y, tp.w, tp.h, C_WHITE);
        Bevel1(tp.x - 1, tp.y - 1, tp.w + 2, tp.h + 2, TRUE);
        FillRect(tp.x, tp.y, tp.w, 18, Sc.Face);
        DrawText(&FontBold, tp.x + 4, tp.y + 2, "TaskPad", Sc.Text);
        for (i = 0, y = tp.y + 22; i < m->NT && y + 16 < tp.y + tp.h; i++) {
            if (m->T[i].Done) continue;
            _fstrcpy(s, m->T[i].Subject);
            FrameRect(tp.x + 4, y + 2, 10, 10, Sc.Shadow);
            DrawTextFit(&FontUi, tp.x + 18, y, s, Sc.Text, tp.w - 22);
            y += 17;
        }
    }
}

static void CardRect(WIN *w, int k, RECT *r)
{
    RECT c = Content(w);
    int cols = MAX(1, (c.w - 8) / 200);
    *r = MkRect(c.x + 8 + (k % cols) * 200, c.y + 8 + (k / cols) * 96, 190, 88);
}

static void PaintContacts(WIN *w, RECT c)
{
    MAIL FAR *m = ML(w);
    int i;
    char s[64];
    FillRect(c.x, c.y, c.w, c.h, C_WHITE);
    if (!m->NC) DrawText(&FontUi, c.x + 20, c.y + 20, "No contacts yet. Click New Contact on the toolbar to add one.", Sc.Shadow);
    for (i = 0; i < m->NC; i++) {
        RECT r;
        CONTACT FAR *k = &m->C[i];
        CardRect(w, i, &r);
        if (r.y > c.y + c.h) break;
        FillRect(r.x, r.y, r.w, 18, i == m->SelC ? Sc.Highlight : Sc.Face);
        FrameRect(r.x, r.y, r.w, r.h, Sc.Shadow);
        _fstrcpy(s, k->Name); DrawTextFit(&FontBold, r.x + 4, r.y + 2, s, i == m->SelC ? Sc.HighlightText : Sc.Text, r.w - 8);
        if (k->Company[0]) { _fstrcpy(s, k->Company); DrawTextFit(&FontUi, r.x + 4, r.y + 22, s, Sc.Text, r.w - 8); }
        if (k->Phone[0]) { char t[40]; _fstrcpy(t, k->Phone); sprintf(s, "Phone:  %s", t); DrawTextFit(&FontUi, r.x + 4, r.y + 38, s, Sc.Text, r.w - 8); }
        if (k->Email[0]) { char t[40]; _fstrcpy(t, k->Email); sprintf(s, "E-mail: %s", t); DrawTextFit(&FontUi, r.x + 4, r.y + 54, s, Sc.Text, r.w - 8); }
        if (k->Address[0]) { _fstrcpy(s, k->Address); DrawTextFit(&FontUi, r.x + 4, r.y + 70, s, Sc.Text, r.w - 8); }
    }
}

static void PaintTasks(WIN *w, RECT c)
{
    MAIL FAR *m = ML(w);
    int i, y;
    char s[64];
    FillRect(c.x, c.y, c.w, c.h, C_WHITE);
    Bevel1(c.x, c.y, 24, 18, FALSE); Bevel1(c.x + 24, c.y, c.w - 24 - 110, 18, FALSE); Bevel1(c.x + c.w - 110, c.y, 110, 18, FALSE);
    FillRect(c.x + 1, c.y + 1, c.w - 2, 16, Sc.Face);
    DrawText(&FontUi, c.x + 30, c.y + 2, "Subject", Sc.Text);
    DrawText(&FontUi, c.x + c.w - 104, c.y + 2, "Due Date", Sc.Text);
    y = c.y + 19;
    FillRect(c.x, y, c.w, 18, CUBE(5, 5, 4));
    DrawText(&FontUi, c.x + 30, y + 2, "Click here to add a new Task", Sc.Shadow);
    HLine(c.x, y + 18, c.w, C_SILVER);
    y += 19;
    for (i = 0; i < m->NT && y + 18 < c.y + c.h; i++, y += 19) {
        TASK FAR *t = &m->T[i];
        BOOL sel = i == m->SelT;
        BYTE fg = sel ? Sc.HighlightText : t->Done ? Sc.Shadow : Sc.Text;
        if (sel) FillRect(c.x + 24, y, c.w - 24, 18, Sc.Highlight);
        Bevel1(c.x + 6, y + 3, 12, 12, TRUE);
        FillRect(c.x + 7, y + 4, 10, 10, C_WHITE);
        if (t->Done) { Line(c.x + 8, y + 8, c.x + 10, y + 11, C_BLACK); Line(c.x + 10, y + 11, c.x + 15, y + 5, C_BLACK); }
        _fstrcpy(s, t->Subject);
        DrawTextFit(&FontUi, c.x + 30, y + 2, s, fg, c.w - 150);
        if (t->Done) HLine(c.x + 30, y + 9, MIN(TextWidth(&FontUi, s), c.w - 150), fg);
        if (t->Due) { sprintf(s, "%d/%d/%02d", (int)(t->Due / 100 % 100), (int)(t->Due % 100), (int)(t->Due / 10000 % 100)); DrawText(&FontUi, c.x + c.w - 104, y + 2, s, fg); }
        else DrawText(&FontUi, c.x + c.w - 104, y + 2, "None", fg);
        HLine(c.x, y + 18, c.w, C_SILVER);
    }
}

static void MainPaint(WIN *w, RECT d)
{
    MAIL FAR *m = ML(w);
    RECT c = Content(w);
    PaintBar(w, d);
    Banner(w, d);
    switch (m->Folder) {
    case F_CALENDAR: PaintCalendar(w, c); break;
    case F_CONTACTS: PaintContacts(w, c); break;
    case F_TASKS: PaintTasks(w, c); break;
    default: PaintMessages(w, c);
    }
}

/* ------------------------------------------------------------------ the dialogs: appointment, contact, task */
static char DlgF[5][64];
static int DlgV[2];
static void DlgCmd(WIN *w, int Id)
{
    int i;
    for (i = 0; i < 5; i++) { CTRL *c = FindCtrl(w, 10 + i); if (c && c->Type == CT_EDIT) strncpy(DlgF[i], c->Buf, 63); }
    for (i = 0; i < 2; i++) { CTRL *c = FindCtrl(w, 20 + i); if (c && c->Value >= 0) DlgV[i] = c->Value; }
    if (Id == ID_OK || Id == ID_CANCEL) { w->Result = Id; WinDestroy(w); }
}
static WIN *Dlg(WIN *Owner, const char *Title, int H)
{
    WIN *w = WinCreate(Title, -1, 0, 0, 2 * FRAME + 380, 2 * FRAME + CAPTION + H, WS_CAPTION | WS_CLOSEBOX | WS_DIALOG | WS_NOTASK);
    if (!w) return NULL;
    WinCenter(w);
    w->Owner = Owner; w->Command = DlgCmd;
    return w;
}
static void DlgField(WIN *w, int k, int y, const char *Label, const char *Value)
{
    AddCtrl(w, CT_LABEL, 0, 12, y + 4, 80, 16, Label);
    AddCtrl(w, CT_EDIT, 10 + k, 96, y, 270, 22, Value);
    strncpy(DlgF[k], Value, 63);
}

static void EditAppt(WIN *w, int Index, int StartMins)
{
    MAIL FAR *m = ML(w);
    static const char *times[24], *durs[] = { "30 minutes", "1 hour", "1.5 hours", "2 hours", "3 hours", "4 hours", "All day (8 hours)" };
    static const int dmins[] = { 30, 60, 90, 120, 180, 240, 480 };
    static char tt[24][12];
    char d[48];
    WIN *dw;
    CTRL *c;
    int i;
    for (i = 0; i < 24; i++) { TimeText(7 * 60 + i * 30, tt[i]); times[i] = tt[i]; }
    if (Index >= 0) StartMins = m->A[Index].Start;
    if (!(dw = Dlg(w, Index >= 0 ? "Appointment" : "New Appointment", 150))) return;
    if (Index >= 0) { char s[48]; _fstrcpy(s, m->A[Index].Subject); DlgField(dw, 0, 10, "S&ubject:", s); } else DlgField(dw, 0, 10, "S&ubject:", "");
    DayText(m->Day, d);
    AddCtrl(dw, CT_LABEL, 0, 12, 44, 80, 16, "Date:"); AddCtrl(dw, CT_LABEL, 0, 96, 44, 270, 16, d);
    AddCtrl(dw, CT_LABEL, 0, 12, 72, 80, 16, "&Start time:");
    c = AddCtrl(dw, CT_COMBO, 20, 96, 68, 110, 22, ""); c->Items = times; c->Count = 24; c->Value = DlgV[0] = MAX(0, MIN(23, (StartMins - 7 * 60) / 30));
    AddCtrl(dw, CT_LABEL, 0, 12, 100, 80, 16, "&Length:");
    c = AddCtrl(dw, CT_COMBO, 21, 96, 96, 140, 22, ""); c->Items = durs; c->Count = 7; c->Value = DlgV[1] = 1;
    if (Index >= 0) for (i = 0; i < 7; i++) if (dmins[i] == m->A[Index].Mins) c->Value = DlgV[1] = i;
    AddCtrl(dw, CT_BUTTON, ID_OK, 210, 124, 76, 23, "OK")->Flags |= CF_DEFAULT;
    AddCtrl(dw, CT_BUTTON, ID_CANCEL, 292, 124, 76, 23, "Cancel");
    dw->Focus = 1;
    WinShow(dw);
    if (RunModal(dw) != ID_OK || !DlgF[0][0]) return;
    if (Index < 0) { if (m->NA >= MAXAPPT) return; Index = m->NA++; }
    m->A[Index].Day = m->Day; m->A[Index].Start = 7 * 60 + DlgV[0] * 30; m->A[Index].Mins = dmins[DlgV[1]];
    _fstrncpy(m->A[Index].Subject, DlgF[0], 47); m->A[Index].Subject[47] = 0;
    SaveData(m);
    OfInvalidateDoc(w);
}

static void EditContact(WIN *w, int Index)
{
    MAIL FAR *m = ML(w);
    WIN *dw;
    CONTACT c;
    if (Index >= 0) _fmemcpy(&c, &m->C[Index], sizeof(c)); else memset(&c, 0, sizeof(c));
    if (!(dw = Dlg(w, Index >= 0 ? c.Name : "New Contact", 186))) return;
    DlgField(dw, 0, 10, "Full &name:", c.Name);
    DlgField(dw, 1, 40, "&Company:", c.Company);
    DlgField(dw, 2, 70, "&Phone:", c.Phone);
    DlgField(dw, 3, 100, "&E-mail:", c.Email);
    DlgField(dw, 4, 130, "&Address:", c.Address);
    AddCtrl(dw, CT_BUTTON, ID_OK, 210, 160, 76, 23, "OK")->Flags |= CF_DEFAULT;
    AddCtrl(dw, CT_BUTTON, ID_CANCEL, 292, 160, 76, 23, "Cancel");
    dw->Focus = 1;
    WinShow(dw);
    if (RunModal(dw) != ID_OK || !DlgF[0][0]) return;
    if (Index < 0) { if (m->NC >= MAXCONT) return; Index = m->NC++; }
    _fstrncpy(m->C[Index].Name, DlgF[0], 39); _fstrncpy(m->C[Index].Company, DlgF[1], 39); _fstrncpy(m->C[Index].Phone, DlgF[2], 23);
    _fstrncpy(m->C[Index].Email, DlgF[3], 31); _fstrncpy(m->C[Index].Address, DlgF[4], 59);
    SaveData(m);
    OfInvalidateDoc(w);
}

static void EditTask(WIN *w, int Index)
{
    MAIL FAR *m = ML(w);
    WIN *dw;
    char s[64] = "", due[16] = "";
    if (Index >= 0) {
        _fstrcpy(s, m->T[Index].Subject);
        if (m->T[Index].Due) sprintf(due, "%d/%d/%d", (int)(m->T[Index].Due / 100 % 100), (int)(m->T[Index].Due % 100), (int)(m->T[Index].Due / 10000));
    }
    if (!(dw = Dlg(w, Index >= 0 ? "Task" : "New Task", 100))) return;
    DlgField(dw, 0, 10, "S&ubject:", s);
    DlgField(dw, 1, 40, "&Due date:", due);
    AddCtrl(dw, CT_LABEL, 0, 96, 64, 200, 16, "(month/day/year, or leave it empty)");
    AddCtrl(dw, CT_BUTTON, ID_OK, 210, 74, 76, 23, "OK")->Flags |= CF_DEFAULT;
    AddCtrl(dw, CT_BUTTON, ID_CANCEL, 292, 74, 76, 23, "Cancel");
    dw->Focus = 1;
    WinShow(dw);
    if (RunModal(dw) != ID_OK || !DlgF[0][0]) return;
    if (Index < 0) { if (m->NT >= MAXTASK) return; Index = 0; _fmemmove(&m->T[1], &m->T[0], m->NT * sizeof(TASK)); m->NT++; m->T[0].Done = 0; }
    _fstrncpy(m->T[Index].Subject, DlgF[0], 59); m->T[Index].Subject[59] = 0;
    {
        int mo, dd, yy;
        m->T[Index].Due = 0;
        if (sscanf(DlgF[1], "%d/%d/%d", &mo, &dd, &yy) == 3 && mo >= 1 && mo <= 12 && dd >= 1 && dd <= 31) {
            if (yy < 100) yy += yy < 80 ? 2000 : 1900;
            m->T[Index].Due = yy * 10000L + mo * 100 + dd;
        }
    }
    SaveData(m);
    OfInvalidateDoc(w);
}

/* ------------------------------------------------------------------ the main window: commands */
static void Select(WIN *w, int k)
{
    MAIL FAR *m = ML(w);
    char p[96];
    if (k < 0 || k >= m->NM) return;
    m->SelM = k;
    if (m->SelM < m->TopM) m->TopM = m->SelM;
    if (m->SelM >= m->TopM + ListRows(w)) m->TopM = m->SelM - ListRows(w) + 1;
    MsgPath(m, k, p);
    m->Prev.Len = ReadBody(p, m->Prev.Buf, m->Prev.Cap, m->Preview);
    m->Prev.Top = 0;
    if (m->Preview) m->M[k].Read = 1;
    OfInvalidateDoc(w);
}

static void SetFolder(WIN *w, int f)
{
    MAIL FAR *m = ML(w);
    char t[48];
    sprintf(t, "%s - Apex Mail", FolderNames[f]);
    WinSetTitle(w, t);
    m->Folder = f; m->SelM = 0; m->TopM = 0;
    LoadFolder(m);
    if (m->NM) Select(w, 0); else m->Prev.Len = 0;
    OfInvalidateDoc(w);
    OfInvalidateBars(w);
}

static void OpenSelected(WIN *w)
{
    MAIL FAR *m = ML(w);
    char p[96], to[64], subj[64], from[24], date[24];
    char FAR *body;
    if (m->Folder == F_CALENDAR) { if (m->SelA >= 0) EditAppt(w, m->SelA, 0); return; }
    if (m->Folder == F_CONTACTS) { if (m->SelC >= 0) EditContact(w, m->SelC); return; }
    if (m->Folder == F_TASKS) { if (m->SelT >= 0) EditTask(w, m->SelT); return; }
    if (m->SelM < 0 || m->SelM >= m->NM) return;
    if (!(body = (char FAR *)OAlloc(6001))) return;
    MsgPath(m, m->SelM, p);
    ReadBody(p, body, 6000, TRUE);
    m->M[m->SelM].Read = 1;
    _fstrcpy(to, m->M[m->SelM].To); _fstrcpy(subj, m->M[m->SelM].Subject); _fstrcpy(from, m->M[m->SelM].From); _fstrcpy(date, m->M[m->SelM].Date);
    OpenMsgWin(FALSE, to, subj, body, from, date);
    _ffree(body);
    OfInvalidateDoc(w);
}

static void DeleteSelected(WIN *w)
{
    MAIL FAR *m = ML(w);
    if (m->Folder == F_CALENDAR) { if (m->SelA >= 0 && m->SelA < m->NA) { _fmemmove(&m->A[m->SelA], &m->A[m->SelA + 1], (m->NA - m->SelA - 1) * sizeof(APPT)); m->NA--; m->SelA = -1; SaveData(m); OfInvalidateDoc(w); } return; }
    if (m->Folder == F_CONTACTS) { if (m->SelC >= 0 && m->SelC < m->NC) { _fmemmove(&m->C[m->SelC], &m->C[m->SelC + 1], (m->NC - m->SelC - 1) * sizeof(CONTACT)); m->NC--; m->SelC = -1; SaveData(m); OfInvalidateDoc(w); } return; }
    if (m->Folder == F_TASKS) { if (m->SelT >= 0 && m->SelT < m->NT) { _fmemmove(&m->T[m->SelT], &m->T[m->SelT + 1], (m->NT - m->SelT - 1) * sizeof(TASK)); m->NT--; m->SelT = -1; SaveData(m); OfInvalidateDoc(w); } return; }
    if (m->SelM < 0 || m->SelM >= m->NM) return;
    {
        char p[96], q[96], f[13], d[80];
        MsgPath(m, m->SelM, p);
        if (m->Folder == F_DELETED) {
            if (MessageBox(w, "Apex Mail", "This will delete the message for good. Are you sure?", ICO_QUESTION, MB_YESNO) != ID_YES) return;
            remove(p);
        } else {    /* into Deleted Items */
            _fstrcpy(f, m->M[m->SelM].File); _fstrcpy(d, m->Dir);
            sprintf(q, "%s\\DELETED\\%s", d, f);
            if (rename(p, q)) remove(p);
        }
        SoundPlay(SND_EMPTYBIN);
        LoadFolder(m);
        if (m->SelM >= m->NM) m->SelM = m->NM - 1;
        if (m->SelM >= 0) Select(w, m->SelM); else m->Prev.Len = 0;
        OfInvalidateDoc(w);
    }
}

static void MCommand(WIN *w, int Id)
{
    MAIL FAR *m = ML(w);
    switch (Id) {
    case MM_NEW: OpenMsgWin(TRUE, "", "", "", NULL, NULL); break;
    case MM_OPEN: OpenSelected(w); break;
    case MM_PRINT:
        if (m->Folder == F_INBOX || m->Folder == F_SENT || m->Folder == F_DELETED) { if (m->SelM >= 0 && m->SelM < m->NM) { char s[64]; _fstrcpy(s, m->M[m->SelM].Subject); OfficePrint(w, s, m->Prev.Buf, m->Prev.Len); } }
        else MessageBox(w, "Apex Mail", "Open the message to print it.", ICO_INFO, MB_OK);
        break;
    case MM_EXIT: WinClose(w); break;
    case MM_DELETE: DeleteSelected(w); break;
    case MM_EMPTY: {
        char p[96], d[80];
        struct find_t ff;
        _fstrcpy(d, m->Dir);
        if (MessageBox(w, "Apex Mail", "Delete everything in the Deleted Items folder for good?", ICO_QUESTION, MB_YESNO) != ID_YES) break;
        sprintf(p, "%s\\DELETED\\*.MSG", d);
        if (!_dos_findfirst(p, _A_NORMAL, &ff)) do { char q[96]; sprintf(q, "%s\\DELETED\\%s", d, ff.name); remove(q); } while (!_dos_findnext(&ff));
        SoundPlay(SND_EMPTYBIN);
        if (m->Folder == F_DELETED) SetFolder(w, F_DELETED);
        break; }
    case MM_REPLY: case MM_REPLYALL: case MM_FORWARD:
        if ((m->Folder == F_INBOX || m->Folder == F_SENT || m->Folder == F_DELETED) && m->SelM >= 0 && m->SelM < m->NM) {
            char from[24], to[64], subj[64], date[24];
            _fstrcpy(from, m->M[m->SelM].From); _fstrcpy(to, m->M[m->SelM].To); _fstrcpy(subj, m->M[m->SelM].Subject); _fstrcpy(date, m->M[m->SelM].Date);
            Reply(w, Id == MM_REPLY ? 0 : Id == MM_REPLYALL ? 1 : 2, from, to, subj, m->Prev.Buf, date);
        }
        break;
    case MM_ADDRESS: { char s[160] = ""; if (AddressBook(w, s, sizeof(s)) && s[0]) OpenMsgWin(TRUE, s, "", "", NULL, NULL); break; }
    case MM_FIND: {
        static char f[40];
        int i;
        if (!InputBox(w, "Find Items", "Look for (in the senders and subjects):", f, sizeof(f)) || !f[0]) break;
        for (i = 1; i <= m->NM; i++) {
            int k = (m->SelM + i) % MAX(1, m->NM);
            char s[100], low[40];
            _fstrcpy(s, m->M[k].Subject); strcat(s, " "); { char t[24]; _fstrcpy(t, m->M[k].From); strcat(s, t); }
            strlwr(s); strcpy(low, f); strlwr(low);
            if (strstr(s, low)) { Select(w, k); return; }
        }
        MessageBox(w, "Apex Mail", "Apex Mail didn't find any matching items in this folder.", ICO_INFO, MB_OK);
        break; }
    case MM_INBOX: case MM_CALENDAR: case MM_CONTACTS: case MM_TASKS: case MM_SENT: case MM_DELETED: SetFolder(w, Id - MM_INBOX); break;
    case MM_TODAY: m->Day = Today(); SetFolder(w, F_CALENDAR); break;
    case MM_NEWAPPT: if (m->Folder != F_CALENDAR) SetFolder(w, F_CALENDAR); EditAppt(w, -1, 9 * 60); break;
    case MM_NEWCONTACT: if (m->Folder != F_CONTACTS) SetFolder(w, F_CONTACTS); EditContact(w, -1); break;
    case MM_NEWTASK: if (m->Folder != F_TASKS) SetFolder(w, F_TASKS); EditTask(w, -1); break;
    case MM_PREVIEW: m->Preview = !m->Preview; MView[0].Flags = m->Preview ? MF_CHECK : 0; OfInvalidateDoc(w); break;
    case MM_CHECK: SetFolder(w, m->Folder); break;
    case MM_HELP: OfficeHelp(w, "Apex Mail"); break;
    case MM_ABOUT: OfficeAbout(w, "Apex Mail", ICO_MAIL); break;
    }
}

static BOOL IsGrey(WIN *w, int Id)
{
    MAIL FAR *m = ML(w);
    BOOL msgs = m->Folder == F_INBOX || m->Folder == F_SENT || m->Folder == F_DELETED;
    switch (Id) {
    case MM_REPLY: case MM_REPLYALL: case MM_FORWARD: case MM_PRINT: return !msgs || m->SelM < 0 || m->SelM >= m->NM;
    }
    return FALSE;
}

static BOOL MKey(WIN *w, int k)
{
    MAIL FAR *m = ML(w);
    BYTE ch = (BYTE)(k & 0xFF);
    if (ch == 14) { MCommand(w, MM_NEW); return TRUE; }
    if (ch == 18) { MCommand(w, MM_REPLY); return TRUE; }
    if (ch == 16) { MCommand(w, MM_PRINT); return TRUE; }
    if (k == 0x3F00) { MCommand(w, MM_CHECK); return TRUE; }
    if (k == K_DEL) { MCommand(w, MM_DELETE); return TRUE; }
    if (k == K_ENTER) { OpenSelected(w); return TRUE; }
    if (m->Folder == F_CALENDAR) {
        long d = m->Day;
        if (k == K_LEFT) d = AddDays(d, -1); else if (k == K_RIGHT) d = AddDays(d, 1);
        else if (k == K_UP) d = AddDays(d, -7); else if (k == K_DOWN) d = AddDays(d, 7);
        else return FALSE;
        m->Day = d; OfInvalidateDoc(w); return TRUE;
    }
    if (m->Folder == F_TASKS) {
        if (k == K_UP && m->SelT > 0) m->SelT--; else if (k == K_DOWN && m->SelT < m->NT - 1) m->SelT++;
        else if (ch == ' ' && m->SelT >= 0) { m->T[m->SelT].Done ^= 1; SaveData(m); }
        else return FALSE;
        OfInvalidateDoc(w); return TRUE;
    }
    if (m->Folder == F_CONTACTS) {
        if (k == K_LEFT && m->SelC > 0) m->SelC--; else if (k == K_RIGHT && m->SelC < m->NC - 1) m->SelC++; else return FALSE;
        OfInvalidateDoc(w); return TRUE;
    }
    if (k == K_UP) { Select(w, m->SelM - 1); return TRUE; }
    if (k == K_DOWN) { Select(w, m->SelM + 1); return TRUE; }
    if (k == K_HOME) { Select(w, 0); return TRUE; }
    if (k == K_END) { Select(w, m->NM - 1); return TRUE; }
    return FALSE;
}

static void MMouse(WIN *w, int Ev, int x, int y)
{
    MAIL FAR *m = ML(w);
    RECT d = OfDoc(w), c = Content(w);
    int sx = x + d.x, sy = y + d.y;
    if (Ev != M_DOWN && Ev != M_DBL && Ev != M_RDOWN) return;
    if (x < BARW) {     /* the Outlook bar */
        int i = (y - 28) / 58;
        if (y >= 28 && i >= 0 && i < NFOLDERS) SetFolder(w, i);
        return;
    }
    if (!RectHit(&c, sx, sy)) return;
    switch (m->Folder) {
    case F_CALENDAR: {
        RECT mr = MonthRect(c);
        int yr = (int)(m->Day / 10000), mon = (int)(m->Day / 100 % 100), i;
        if (RectHit(&mr, sx, sy)) {
            if (sy < mr.y + 18) {       /* the month's arrows */
                if (sx < mr.x + 20) { mon--; if (!mon) { mon = 12; yr--; } }
                else if (sx > mr.x + mr.w - 20) { mon++; if (mon > 12) { mon = 1; yr++; } }
                else return;
                m->Day = yr * 10000L + mon * 100 + MIN((int)(m->Day % 100), DaysIn(yr, mon));
            } else if (sy >= mr.y + 38) {
                int cell = (sx - mr.x - 4) / 25 + ((sy - mr.y - 38) / 18) * 7, dd = cell - Weekday(yr, mon, 1) + 1;
                if (dd >= 1 && dd <= DaysIn(yr, mon)) m->Day = yr * 10000L + mon * 100 + dd;
            }
            m->SelA = -1;
            OfInvalidateDoc(w);
            return;
        }
        if (sx < c.x + c.w - 200) {
            int mins = 7 * 60 + ((sy - c.y) / 20) * 30;
            m->SelA = -1;
            for (i = 0; i < m->NA; i++) if (m->A[i].Day == m->Day && mins >= m->A[i].Start - 29 && mins < m->A[i].Start + MAX(30, m->A[i].Mins)) m->SelA = i;
            OfInvalidateDoc(w);
            if (Ev == M_DBL) { if (m->SelA >= 0) EditAppt(w, m->SelA, 0); else EditAppt(w, -1, mins); }
        }
        return; }
    case F_CONTACTS: {
        int i;
        m->SelC = -1;
        for (i = 0; i < m->NC; i++) { RECT r; CardRect(w, i, &r); if (RectHit(&r, sx, sy)) m->SelC = i; }
        OfInvalidateDoc(w);
        if (Ev == M_DBL && m->SelC >= 0) EditContact(w, m->SelC);
        return; }
    case F_TASKS: {
        int row = (sy - c.y - 19) / 19;
        if (sy < c.y + 19) return;
        if (row == 0) { EditTask(w, -1); return; }
        row--;
        if (row >= 0 && row < m->NT) {
            m->SelT = row;
            if (sx < c.x + 24) { m->T[row].Done ^= 1; SaveData(m); }
            else if (Ev == M_DBL) EditTask(w, row);
            OfInvalidateDoc(w);
        }
        return; }
    default: {
        int lh = m->Preview ? c.h / 2 : c.h, row;
        if (sx >= c.x + c.w - 16 && sy < c.y + lh) {
            int hit = ScrollbarHit(MkRect(c.x + c.w - 16, c.y + 18, 16, lh - 18), TRUE, sx, sy, m->TopM, MAX(m->NM, 1), ListRows(w));
            m->TopM = MAX(0, MIN(m->NM - ListRows(w), m->TopM + (hit < 0 ? -3 : 3)));
            if (m->TopM < 0) m->TopM = 0;
            OfInvalidateDoc(w);
            return;
        }
        if (sy < c.y + 19 || sy >= c.y + lh) return;
        row = m->TopM + (sy - c.y - 19) / 18;
        if (row < m->NM) { Select(w, row); if (Ev == M_DBL) OpenSelected(w); }
        if (Ev == M_RDOWN) {
            static MENUITEM pop[] = { { "&Open", MM_OPEN, -1 }, { "&Print", MM_PRINT, -1 }, { "-" }, { "&Reply", MM_REPLY, -1 }, { "Reply to &All", MM_REPLYALL, -1 },
                                      { "For&ward", MM_FORWARD, -1 }, { "-" }, { "&Delete", MM_DELETE, -1 }, { NULL } };
            PopupMenu(w, pop, MouseX, MouseY, 0);
        }
    } }
}

static void MTimer(WIN *w)
{
    /* new mail, every so often (someone else may have sent some: another person logged on earlier) */
    if (w->Tag++ % (18 * 30) == 0 && w->Tag > 1) { MAIL FAR *m = ML(w); if (m->Folder == F_INBOX) { int n = m->NM; LoadFolder(m); if (m->NM > n) { SoundPlay(SND_NOTIFY); OfInvalidateDoc(w); } } }
}

static void MDestroy(WIN *w)
{
    MAIL FAR *m = ML(w);
    SaveData(m);
    TbxFree(&m->Prev);
    _ffree(m->M); _ffree(m->A); _ffree(m->C); _ffree(m->T); _ffree(m);
    w->Data = NULL;
    MailWin = NULL;
}

void OpenMail(void)
{
    MAIL FAR *m;
    WIN *w;
    char dir[96], p[96];
    struct find_t ff;
    BOOL fresh;
    if (MailWin) { WinActivate(MailWin); return; }
    m = (MAIL FAR *)OAlloc(sizeof(MAIL));
    if (!m) goto nomem;
    _fmemset(m, 0, sizeof(MAIL));
    m->M = (MSGHDR FAR *)OAlloc(sizeof(MSGHDR) * MAXMSG); m->A = (APPT FAR *)OAlloc(sizeof(APPT) * MAXAPPT);
    m->C = (CONTACT FAR *)OAlloc(sizeof(CONTACT) * MAXCONT); m->T = (TASK FAR *)OAlloc(sizeof(TASK) * MAXTASK);
    if (!m->M || !m->A || !m->C || !m->T || !TbxInit(&m->Prev, 6000, "")) {
        if (m->M) _ffree(m->M); if (m->A) _ffree(m->A); if (m->C) _ffree(m->C); if (m->T) _ffree(m->T);
        _ffree(m);
        goto nomem;
    }
    m->Prev.Face = FACE_SANS; m->Prev.Pt = 1; m->Prev.ReadOnly = TRUE;
    BoxDir(UserName[0] ? UserName : "GUEST", dir);
    _fstrcpy(m->Dir, dir);
    MakeBox(dir);
    sprintf(p, "%s\\INBOX\\*.MSG", dir);
    fresh = _dos_findfirst(p, _A_NORMAL, &ff) != 0;
    { char q[96]; sprintf(q, "%s\\CALENDAR.DAT", dir); if (fresh && access(q, 0)) { sprintf(q, "%s\\INBOX", dir); Welcome(q); } }
    m->Day = Today(); m->SelA = m->SelC = m->SelT = -1; m->Preview = TRUE;
    LoadData(m);
    if (fresh) SaveData(m);         /* (so the welcome comes once) */
    w = WinCreate("Inbox - Apex Mail", ICO_MAIL, 20, 14, MIN(ScreenW - 40, 680), MIN(WorkArea.h - 28, 500), WS_NORMAL);
    if (!w) { TbxFree(&m->Prev); _ffree(m->M); _ffree(m->A); _ffree(m->C); _ffree(m->T); _ffree(m); return; }
    MailWin = w;
    w->Menu = MMenu;
    WinLayout(w);
    m->F.Bar[0] = MBar; m->F.NBars = 1; m->F.Status = TRUE;
    m->F.IsGrey = IsGrey; m->F.DocPaint = MainPaint; m->F.DocMouse = MMouse; m->F.AppTimer = MTimer;
    OfInit(w, &m->F);
    w->Command = MCommand; w->Key = MKey; w->Destroy = MDestroy; w->Resized = InvalidateWin;
    w->MinW = 420; w->MinH = 300;
    w->Focus = -1;
    MView[0].Flags = MF_CHECK;
    SetFolder(w, F_INBOX);
    {
        char s[80];
        sprintf(s, "Mailbox: %s", UserName[0] ? UserName : "Guest");
        OfSetStatus(w, s);
    }
    WinShow(w);
    return;
nomem:
    MessageBox(NULL, "Apex Mail", "There isn't enough memory to start Apex Mail.\n\nClose a document and try again.", ICO_ERROR, MB_OK);
}
