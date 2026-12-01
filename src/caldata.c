/*
 * caldata.c - Apex Calendar's events on disk, and the arithmetic of dates (see caldata.h).
 */
#include "caldata.h"
#include <direct.h>
#include <ctype.h>

const char *CalMonths[12] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };

void CalPath(char *Out, const char *OfficeDir, const char *User)
{
    char u[9];
    int i, k = 0;
    for (i = 0; User[i] && k < 8; i++) if (isalnum((unsigned char)User[i])) u[k++] = (char)toupper((unsigned char)User[i]);
    u[k] = 0;
    if (!k) strcpy(u, "EVERYONE");
    sprintf(Out, "%s\\CAL", OfficeDir);
    mkdir(Out);
    sprintf(Out, "%s\\CAL\\%s.CAL", OfficeDir, u);
}

/* a line of the file as an event (FALSE: a comment, or not one) */
static BOOL CalParse(char *line, CALEV *e)
{
    char *a, *b;
    int done, fired;
    if (line[0] == ';') return FALSE;
    memset(e, 0, sizeof(*e));
    if (sscanf(line, "%d-%d-%d %d:%d %d %d %d", &e->Y, &e->M, &e->D, &e->H, &e->Mi, &e->Remind, &done, &fired) != 8) return FALSE;
    e->Done = (BYTE)done; e->Fired = (BYTE)fired;
    a = strchr(line, '|');
    if (!a) return FALSE;
    b = strchr(a + 1, '|');
    if (b) *b = 0;
    strncpy(e->Title, a + 1, 47);
    if (b) { b[strcspn(b + 1, "\r\n") + 1] = 0; strncpy(e->Doc, b + 1, 79); }
    return TRUE;
}
static void CalPut(FILE *f, const CALEV *e)
{
    fprintf(f, "%04d-%02d-%02d %02d:%02d %d %d %d|%s|%s\n", e->Y, e->M, e->D, e->H, e->Mi, e->Remind, e->Done, e->Fired, e->Title, e->Doc);
}
static const char CalHead[] = "; Apex Calendar: when, minutes before to remind (-1 none), done, reminded | what | a document\n";

int CalLoad(const char *Path, CALEV FAR *Ev, int Max)
{
    FILE *f = fopen(Path, "r");
    char line[200];
    int n = 0;
    if (!f) return 0;
    while (n < Max && fgets(line, sizeof(line), f)) {
        CALEV e;
        if (!CalParse(line, &e)) continue;
        _fmemcpy(&Ev[n++], &e, sizeof(e));
    }
    fclose(f);
    return n;
}

/* The reminder that's come due, if any, into Out, marked as given (Snooze > 0: instead, the event like
   Out given again in that many minutes). A line at a time, through a new copy of the file: nothing kept
   in memory - the reminders are looked for while the programs have it all. */
static BOOL CalPass(const char *Path, CALEV *Out, int Snooze)
{
    FILE *f = fopen(Path, "r"), *g;
    char line[200], tmp[100], *dot;
    BOOL found = FALSE;
    long now = CalNow();
    if (!f) return FALSE;
    strcpy(tmp, Path);
    dot = strrchr(tmp, '.');
    strcpy(dot ? dot : tmp + strlen(tmp), ".NEW");
    if ((g = fopen(tmp, "w")) == NULL) { fclose(f); return FALSE; }
    fputs(CalHead, g);
    while (fgets(line, sizeof(line), f)) {
        CALEV e;
        if (!CalParse(line, &e)) continue;
        if (!found && Snooze > 0) {
            if (!strcmp(e.Title, Out->Title) && CalMins(e.Y, e.M, e.D, e.H, e.Mi) == CalMins(Out->Y, Out->M, Out->D, Out->H, Out->Mi)) {
                long d = CalMins(e.Y, e.M, e.D, e.H, e.Mi) - (now + Snooze);
                /* (Remind: minutes before; after it - the event's time gone - it's negative, -1 being "none") */
                if (d < -30000L) d = -30000L;
                e.Fired = 0; e.Remind = (int)(d == -1 ? -2 : d);
                found = TRUE;
            }
        } else if (!found && Snooze <= 0 && e.Remind != -1 && !e.Done && !e.Fired && CalMins(e.Y, e.M, e.D, e.H, e.Mi) - e.Remind <= now) {
            e.Fired = 1; *Out = e; found = TRUE;
        }
        CalPut(g, &e);
    }
    fclose(f);
    if (fclose(g) || !found) { remove(tmp); return FALSE; }
    remove(Path);
    rename(tmp, Path);
    return TRUE;
}
BOOL CalTakeDue(const char *Path, CALEV *Out) { return CalPass(Path, Out, 0); }
void CalSnooze(const char *Path, const CALEV *e, int Mins) { CALEV c = *e; CalPass(Path, &c, Mins); }

BOOL CalSave(const char *Path, CALEV FAR *Ev, int N)
{
    FILE *f = fopen(Path, "w");
    int i;
    if (!f) return FALSE;
    fputs(CalHead, f);
    for (i = 0; i < N; i++) {
        CALEV e;
        _fmemcpy(&e, &Ev[i], sizeof(e));
        CalPut(f, &e);
    }
    fclose(f);
    return TRUE;
}

int CalDaysIn(int Y, int M)
{
    static const int d[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (M == 2 && ((Y % 4 == 0 && Y % 100) || Y % 400 == 0)) return 29;
    return d[(M + 11) % 12];
}

static long Days(int Y, int M, int D)       /* since 1 January 1980 */
{
    long n = 0;
    int y, m;
    for (y = 1980; y < Y; y++) n += ((y % 4 == 0 && y % 100) || y % 400 == 0) ? 366 : 365;
    for (m = 1; m < M; m++) n += CalDaysIn(Y, m);
    return n + D - 1;
}

long CalMins(int Y, int M, int D, int H, int Mi) { return Days(Y, M, D) * 1440L + H * 60L + Mi; }
int CalWeekday(int Y, int M, int D) { return (int)((Days(Y, M, D) + 2) % 7); }     /* (1 January 1980 was a Tuesday) */

long CalNow(void)
{
    struct dosdate_t d;
    struct dostime_t t;
    _dos_getdate(&d); _dos_gettime(&t);
    return CalMins(d.year, d.month, d.day, t.hour, t.minute);
}

int CalDue(CALEV FAR *Ev, int N)
{
    long now = CalNow();
    int i;
    for (i = 0; i < N; i++)
        if (Ev[i].Remind != -1 && !Ev[i].Done && !Ev[i].Fired && CalMins(Ev[i].Y, Ev[i].M, Ev[i].D, Ev[i].H, Ev[i].Mi) - Ev[i].Remind <= now) return i;
    return -1;
}
