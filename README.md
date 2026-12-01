# Apex97

A 16-bit desktop in the style of the late 1990s, for [APEX-DOS](https://github.com/ApexStudiosOfficial/APEX-DOS) and a companion to
[ApexOS](https://github.com/ApexStudiosOfficial/ApexOS). Made for the PCs of 1997 (an i486 with 8 MB of RAM and a Super VGA card), it runs in
VirtualBox, VMware, QEMU, 86Box/PCem (with an S3 or Cirrus card) and ApexOS's Apex Internal PC.

Apex97 starts from APEX-DOS the way Windows 95 started from DOS: a dithered start-up screen, then the desktop.

## What's in it

- **The desktop**: My Computer, My Documents, the Garbage Bin, APEX-DOS Prompt and Apex Explorer; patterns and colours.
- **The taskbar and Start menu**: cascading Programs, Documents (recent files), Settings and Find menus; Help, Run and Shut Down; a clock.
- **Windows** that move, resize, minimize and maximize (an outline while dragging, as in 1995), with menus, dialogs and the usual controls.
- **Programs**: Apex Explorer (folders, icons or details, rename, new folder, Garbage Bin), Notepad, Paint (BMP files), Calculator,
  Minesweeper, Media Player (.WAV files, streamed from the disk), Find, and the Control Panel (Display: background, colour schemes,
  640x480, 800x600, 1024x768 or 1280x720, with a 15-second "keep this setting?"; Mouse; Date/Time; Sounds; System).
- **Log-on**: "Welcome to Apex97" asks for a user name and password over a bare desktop (kept in `USERS.INI` as check values,
  not the passwords); Cancel closes Apex97 and goes back to APEX-DOS;
  Log Off in the Start menu and the Shut Down box.
- **Sounds**: Start, Exit, Critical Stop, Exclamation, Default Beep, Error, Notify, Asterisk, Question and Empty Garbage Bin, all
  Apex97's own; each can be changed to a .WAV in `C:\APEX97\MEDIA`, or none.
- **Screens**: 256 colours through VESA (or S3.DRV's own mode setting); a size a card only has in high colour (1280x720, usually)
  in 15/16-bit colour; and the standard VGA driver (640x480, 16 colours, dithered) on any card, which Setup always uses.
- **A blue screen** for a fatal exception (divide error, invalid instruction) or a hang (nothing for 20 seconds): any key, or 15
  seconds, restarts the computer. (Run `CRASHTEST` or `HANGTEST` to see it.)
- **APEX-DOS Prompt**: Apex97 steps aside for DOS programs and comes back when they end.
- **Shut Down**: shut down (with APM power-off and "It's now safe to turn off your computer"), restart, restart in APEX-DOS mode,
  or close all programs and log on as someone else.
- **Setup**: a wizard in the style of 1995's, on three 1.44 MB floppy disks, on the standard VGA driver. Like Windows 95 Setup it
  first runs a routine check of drive C with Apex ScanDisk (`SETUP /IS` skips it), then finds the video and sound cards and
  installs just their drivers from Disk 3.
- **Drivers** (`.DRV`, on Disk 3), loaded at start-up for the cards found then (or the ones `APEX97.INI` names):

  | Driver | Hardware | What it does |
  | --- | --- | --- |
  | `S3.DRV` | S3 Trio32, Trio64 (and V+), ViRGE/DX | banks switched in the chip's own registers (CR35, CR51) |
  | `VOODOO3.DRV` | 3Dfx Voodoo3 2000 and 3000, Voodoo Banshee | banks switched in vgaInit1 |
  | `VBE.DRV` | any VESA card | banks switched by a direct call to the VESA BIOS's window function |
  | `SBLASTER.DRV` | Sound Blaster Pro, 16, AWE32 (and 2.0) | digital sound by auto-init DMA |
  | `ES1371.DRV` | Sound Blaster PCI 128 (ES1370, ES1371, ES1373, CT5880) | digital sound by PCI bus-master DMA, AC'97 or AK4531 mixer |
  | `ADLIBG.DRV` | AdLib Gold (and any AdLib/OPL2/OPL3 FM chip) | Apex97's tunes on FM |

  A display driver is used only after a test shows its banks are the BIOS's; otherwise Apex97 falls back to `VBE.DRV`, then the BIOS.
  A 3Dfx Voodoo2 (a 3D-only card, with no 2D part) is found and listed in System Properties; the desktop runs on the 2D card beside it.

- **Apex Office 97 Extensions** (their own floppy, `APEXEXT1.IMG`, installed from Add/Remove Programs or `A:\SETUP` inside
  Apex97; Apex Office 97 first): **Office Manager** (where Office starts: a big button for each program, and My Documents with a
  preview of the one picked), **Apex Calendar** (a month at a time; events with reminders, and a document to finish - the reminder
  opens it, in Apex Office or straight from the Apex97 desktop), **Apex Calc** (a calculator with a tape that reads the numbers
  picked in Apex Books and puts the sum, average, smallest, largest, count or product below them, as a formula or a number;
  Ctrl+Shift+C in Books), and **Apex Timer** (a countdown with its own bell). Write, Books and Show get "Remind Me to Finish...".
  Removing them puts Office's own `OFFICE97.EXE` back.

- **Programs on disks of their own** (each installed with Add/Remove Programs, Install, inside Apex97; each one
  hands back to Apex97 when it closes): **Apex Cash** (accounts, registers, categories, transfers, bills with reminders,
  a monthly budget, charts, export to Apex Books), **Apex Entertainment Pack** (Patience, Tile Garden, Flip Side,
  Waterworks, Switchboard), **Apex Arcade** (Star Rocks, Brick Blaster, Maze Muncher, Sky Raiders, Road Hopper),
  **Apex Shelves** (a dictionary, thesaurus, quotations, almanac and chronology) and **Apex Encyclopedia** (articles
  with pictures, a timeline and a quiz). `build-progs.sh` makes them; `src/progs/` is their code.

All of Apex97's pictures, icons and tunes are its own, drawn by `tools/mkassets.py`; the fonts are made from DejaVu Sans and Serif.

Sound: Apex97's own digital sounds (start-up, shut-down, ding, error, in `APEX97.SND`, made by
`tools/mksounds.py` from sine waves) play through the sound driver. In VirtualBox set the Audio Controller to
SoundBlaster 16; in VMware use `sound.virtualDev = "sb16"`; in QEMU `-device sb16` (or `-device ES1370`, the
Sound Blaster PCI 128's chip, or `-device adlib`). Without a sound card, short tunes play on the PC speaker.

The icons are drawn by `tools/icons95.py` in the style of the mid-1990s: seen a little from above, lit from the top left, shaded and
outlined, dithered into the palette.

## Installing

Install APEX-DOS first. Then put `APEX97_1.IMG` in drive A:, type `A:SETUP` at the `C:\>` prompt, and follow the wizard. It asks for
`APEX97_2.IMG` and `APEX97_3.IMG` (the drivers) when it needs them.

## How it works

Apex97 is one real-mode program (OpenWatcom C, large model). It draws straight to the screen through the VESA BIOS's banked
256-colour modes, keeps a software mouse cursor over the INT 33h driver, and paints each window only where nothing covers it, top
window first, so nothing flickers without a back buffer.

| File | |
| --- | --- |
| `src/gfx.c` | the screen: VESA modes and banking, the palette, clipped drawing, text, the mouse cursor, the keyboard |
| `src/wm.c`, `wm.h` | windows, painting, the mouse and keyboard, menus, controls, message boxes, the Open/Save dialog |
| `src/res.c` | APEX97.RES (fonts, icons), the start/shut-down screens (LZSS-packed), APEX97.INI |
| `src/shell.c` | the desktop, taskbar, Start menu, Run, Help, Welcome, Shut Down, leaving for DOS |
| `src/explorer.c` | My Computer, folders, the Garbage Bin, Find, opening files by kind |
| `src/notepad.c`, `paint.c`, `calc.c` (and Minesweeper), `cpanel.c`, `run.c` | the programs |
| `src/setup97.c` | the Setup Wizard |
| `src/mplayer.c`, `src/logon.c`, `src/crash.c` | Media Player; the log-on box; the blue screen |
| `src/drv.c`, `src/sound.c` | finding the cards (PCI BIOS, ports), loading and calling drivers; the sounds |
| `drivers/` | the drivers: `drv.h` (the interface), `drvhead.asm` (their header and entry points), one `.c` each |
| `src/dos/scandisk.c` | Apex ScanDisk (the same program as APEX-DOS's) |
| `tools/mkassets.py`, `icons95.py`, `mksounds.py` | every picture, icon, font and sound |

## Building

On Linux (x86-64) with Python 3 and Pillow: `./tools/get-toolchain.sh` once, then `./build.sh`. The disks are in `build/disks`.

## Licence

GNU General Public License, version 2 or later (`COPYING`). The fonts come from DejaVu (Bitstream Vera licence).
