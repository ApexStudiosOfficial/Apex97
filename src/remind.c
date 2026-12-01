/*
 * remind.c - Apex Calendar's reminders (Apex Office 97 Extensions), while Apex97 has the screen: once a
 * minute the shell looks at the calendar of whoever's logged on, and a reminder that's come due gets a
 * box - Open Document (in its Office program), Snooze (five minutes), Dismiss. Apex Office does the same
 * while it's running.
 */
#include "apps.h"
#include "caldata.h"
#include <io.h>

void RemPaint97(WIN *w) { FillRect(w->Client.x, w->Client.y, w->Client.w, w->Client.h, Sc.Face); }
void RemCmd97(WIN *w, int Id) { w->Result = Id; WinDestroy(w); }

void RemindCheck(void)
{
    static BOOL busy;
    char dir[96], path[96], text[200], when[24];
    CALEV e;
    int r;
    WIN *w;
    if (busy || !OfficeExtensions(dir)) return;
    CalPath(path, dir, UserName);
    if (access(path, 0)) return;
    busy = TRUE;
    if (!CalTakeDue(path, &e)) { busy = FALSE; return; }       /* (a line at a time: no memory wanted) */
    sprintf(when, "%d:%02d %s", e.H % 12 ? e.H % 12 : 12, e.Mi, e.H < 12 ? "AM" : "PM");
    sprintf(text, "%s\n\n%s %s, %d/%d/%d.%s%s", e.Title, e.Remind > 0 ? "Coming up at" : "Now:", when, e.M, e.D, e.Y,
            e.Doc[0] ? "\n\nTo finish: " : "", e.Doc[0] ? (strrchr(e.Doc, '\\') ? strrchr(e.Doc, '\\') + 1 : e.Doc) : "");
    SoundPlay(SND_NOTIFY);
    w = WinCreate("Apex Calendar Reminder", ICO_XCAL, 0, 0, 2 * FRAME + 340, 2 * FRAME + CAPTION + 150, WS_CAPTION | WS_DIALOG | WS_NOTASK);
    if (!w) { busy = FALSE; return; }
    WinCenter(w);
    w->Paint = RemPaint97; w->Command = RemCmd97;
    AddCtrl(w, CT_ICON, 0, 14, 14, 32, 32, "")->Value = Icon32[ICO_XCAL].Bits ? ICO_XCAL : ICO_CLOCK;
    AddCtrl(w, CT_LABEL, 0, 60, 14, 266, 90, text);
    if (e.Doc[0]) AddCtrl(w, CT_BUTTON, 50, 14, 116, 110, 24, "&Open Document")->Flags |= CF_DEFAULT;
    AddCtrl(w, CT_BUTTON, 51, 134, 116, 90, 24, "&Snooze");
    AddCtrl(w, CT_BUTTON, 52, 234, 116, 90, 24, "&Dismiss")->Flags |= e.Doc[0] ? 0 : CF_DEFAULT;
    r = RunModal(w);
    if (r == 51) CalSnooze(path, &e, 5);        /* again in five minutes */
    busy = FALSE;
    if (r == 50) OpenOffice(e.Doc);
}
