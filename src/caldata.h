/*
 * caldata.h - Apex Calendar's events (Apex Office 97 Extensions): kept in the Office folder, CAL\<user>.CAL,
 * a line each; Apex Office and Apex97 itself both watch them for reminders that are due.
 */
#ifndef CALDATA_H
#define CALDATA_H
#include "a97.h"

#define MAXEV 120
typedef struct {
    int Y, M, D, H, Mi;         /* when */
    int Remind;                 /* minutes before it to remind (-1: no reminder) */
    BYTE Done, Fired;           /* finished; reminded already */
    char Title[48];
    char Doc[80];               /* a document to open with it ("" none) */
} CALEV;

void CalPath(char *Out, const char *OfficeDir, const char *User);
int CalLoad(const char *Path, CALEV FAR *Ev, int Max);          /* how many */
BOOL CalSave(const char *Path, CALEV FAR *Ev, int N);
long CalMins(int Y, int M, int D, int H, int Mi);               /* minutes since 1 January 1980 */
long CalNow(void);
int CalDue(CALEV FAR *Ev, int N);                               /* the first that's due a reminder, or -1 */
BOOL CalTakeDue(const char *Path, CALEV *Out);                  /* the reminder due now (marked given), from the file */
void CalSnooze(const char *Path, const CALEV *e, int Mins);     /* that one again in Mins minutes */
int CalDaysIn(int Y, int M);
int CalWeekday(int Y, int M, int D);                            /* 0 Sunday */
extern const char *CalMonths[12];
#endif
