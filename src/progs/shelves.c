/*
 * shelves.c - Apex Shelves: a reference shelf for the desk - a dictionary, a thesaurus, a book of
 * quotations and proverbs, an almanac of the world's countries and a chronology of history - read in
 * reader.c's window. Every entry was written for Apex Shelves.
 */
#include "progs/xapp.h"
#include "progs/refview.h"
#include "progs/reader.h"

static READER Shelf = { "Apex Shelves", ICO_SHELVES, "SHELVES.DAT", TRUE, "All Books", NULL, NULL, NULL, NULL, 0, { NULL }, { 0 }, NULL };

static void Open(const char *Arg) { (void)Arg; OpenReader(&Shelf); }
static void StartCmd(int Id) { (void)Id; OpenReader(&Shelf); }
static MENUITEM Start[] = { { "Apex &Shelves", 4100, ICO_SHELVES }, { NULL } };

XAPP App = { "Apex Shelves", ICO_SHELVES, NULL, Start, StartCmd, Open,
    "Apex Shelves has five books: the Dictionary, the Thesaurus, Quotations, the Almanac and the Chronology.\n\n"
    "Click a book's spine along the top to read in it (All Books: all of them at once). Type in Find and the list "
    "goes to the entries that start that way; Search looks for the word in the text of every entry in the book.\n\n"
    "Click an entry to read it; the links under See Also go to others. Go, Back (Alt+Backspace) goes back." };
