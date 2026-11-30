Apex97 1.0
==========

Apex97 is a 16-bit desktop in the style of the late 1990s for APEX-DOS:
windows, a Start menu and taskbar, My Computer, Notepad, Paint, Calculator,
Minesweeper and the Control Panel.

What you need
-------------
- APEX-DOS 1.0, installed on drive C (its own two floppy disks).
- A 386 or 486 PC (Apex97 was made for an i486 with 8 MB of RAM).
- A Super VGA card with VESA 256-colour modes: VirtualBox, VMware, QEMU,
  86Box/PCem with an S3 or Cirrus card, and Apex Internal PC all have one.
- A mouse (APEX-DOS Setup loads the CTMOUSE driver).
- For sound: a Sound Blaster Pro, 16 or AWE32, a Sound Blaster PCI 128, or an
  AdLib Gold. In VirtualBox, set the VM's Audio Controller to
  "SoundBlaster 16" (Settings, Audio); in VMware, add
  sound.virtualDev = "sb16"  to the .vmx; in 86Box/PCem, pick one of those
  cards. Without one, Apex97 plays its sounds on the PC speaker, which most
  virtual machines keep silent.

Drivers (on Disk 3)
-------------------
Setup runs on the standard VGA driver (16 colours), finds your cards, and
installs the drivers for them from Disk 3:
  S3.DRV        S3 Trio32, Trio64, ViRGE/DX
  VOODOO3.DRV   3Dfx Voodoo3 2000 and 3000 (and the Voodoo Banshee)
  VBE.DRV       any other VESA Super VGA card
  SBLASTER.DRV  Sound Blaster Pro, Sound Blaster 16, Sound Blaster AWE32
  ES1371.DRV    Sound Blaster PCI 128
  ADLIBG.DRV    AdLib Gold (FM)
A 3Dfx Voodoo2 is a 3D-only card: Apex97 lists it, and the desktop runs on
the video card beside it. To pick a driver yourself, edit C:\APEX97\APEX97.INI
(Display= and Sound=; AUTO finds them again at each start, VGA is the
standard VGA driver, SPEAKER the PC speaker).

Installing
----------
1. Start the computer with APEX-DOS.
2. Put APEX97_1.IMG (Apex97 Disk 1) in drive A:.
3. At the C:\> prompt, type  A:SETUP  and press ENTER.
4. Setup checks drive C with ScanDisk first (SETUP /IS skips it), then the
   Setup Wizard starts. It asks for Disk 2 (APEX97_2.IMG) and Disk 3
   (APEX97_3.IMG, the drivers) when it needs them.
5. Restart: Apex97 starts by itself (unless you told Setup not to).

To leave Apex97, click Start, then Shut Down. "Restart in APEX-DOS mode"
takes you to the C:\> prompt.

Apex97 is free software under the GNU General Public License, version 2 or
later. Source: https://github.com/ApexStudiosOfficial/Apex97
