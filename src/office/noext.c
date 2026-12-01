/*
 * noext.c - Apex Office 97 without its Extensions: what the programs ask of them, answered with nothing.
 * (OFFICE97.EXE on the Extensions disk has ocal.c, oxcalc.c, otimer.c and omgr.c instead.)
 */
#include "office/office.h"

BOOL ExtPresent = FALSE;
void OpenCalendar(void) {}
void OpenXCalc(void) {}
void OpenTimer(void) {}
void OpenManager(void) {}
void CalTick(void) {}
void CalRemindDoc(WIN *Owner, const char *Path) { (void)Owner; (void)Path; }
