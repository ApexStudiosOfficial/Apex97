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
- For sound: a Sound Blaster (16, Pro or 2.0) or a card that works like one.
  In VirtualBox, set the VM's Audio Controller to "SoundBlaster 16"
  (Settings, Audio); in VMware, add  sound.virtualDev = "sb16"  to the .vmx;
  in QEMU, add  -device sb16 ; in 86Box/PCem, pick a Sound Blaster.
  Without one, Apex97 plays its sounds on the PC speaker, which most virtual
  machines keep silent.

Installing
----------
1. Start the computer with APEX-DOS.
2. Put APEX97_1.IMG (Apex97 Disk 1) in drive A:.
3. At the C:\> prompt, type  A:SETUP  and press ENTER.
4. Follow the Setup Wizard. It asks for Disk 2 (APEX97_2.IMG) when it needs it.
5. Restart: Apex97 starts by itself (unless you told Setup not to).

To leave Apex97, click Start, then Shut Down. "Restart in APEX-DOS mode"
takes you to the C:\> prompt.

Apex97 is free software under the GNU General Public License, version 2 or
later. Source: https://github.com/ApexStudiosOfficial/Apex97
