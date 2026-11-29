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
  Minesweeper, Find, and the Control Panel (Display: background, colour schemes, 640x480 or 800x600; Mouse; Date/Time; Sounds; System).
- **APEX-DOS Prompt**: Apex97 steps aside for DOS programs and comes back when they end.
- **Shut Down**: shut down (with APM power-off and "It's now safe to turn off your computer"), restart, or restart in APEX-DOS mode.
- **Setup**: a wizard in the style of 1995's, on two 1.44 MB floppy disks.

All of Apex97's pictures, icons and tunes are its own, drawn by `tools/mkassets.py`; the fonts are made from DejaVu Sans and Serif.

Sound: Apex97's own digital sounds (start-up, shut-down, ding, error, in `APEX97.SND`, made by
`tools/mksounds.py` from sine waves) play on a Sound Blaster 16, Pro or 2.0, found from `BLASTER` or the
card itself. In VirtualBox set the Audio Controller to SoundBlaster 16; in VMware use
`sound.virtualDev = "sb16"`; in QEMU `-device sb16`. Without one, short tunes play on the PC speaker.

## Installing

Install APEX-DOS first. Then put `APEX97_1.IMG` in drive A:, type `A:SETUP` at the `C:\>` prompt, and follow the wizard. It asks for
`APEX97_2.IMG` when it needs it.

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
| `tools/mkassets.py` | every picture, icon and font |

## Building

On Linux (x86-64) with Python 3 and Pillow: `./tools/get-toolchain.sh` once, then `./build.sh`. The disks are in `build/disks`.

## Licence

GNU General Public License, version 2 or later (`COPYING`). The fonts come from DejaVu (Bitstream Vera licence).
