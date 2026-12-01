#!/usr/bin/env python3
"""mkprogdisk.py - the floppy disks of a program that comes on disks of its own (Apex Cash, Apex Shelves...):
Setup (XSETUP.EXE as SETUP.EXE) and its SETUP.INF on Disk 1 with the backdrop, then the program's files on
as many disks as they need, each disk with its DISKn.TAG; and a zip of the images with the readme.

  mkprogdisk.py --name "Apex Cash" --label APEXCASH --icon 78 --folder C:\\APEXCASH --backdrop CASHBG.WAL
                --blurb "..." --menu "Apex Cash|APEXCASH.EXE" --run APEXCASH.EXE --readme CASH.TXT
                --zip OUT.ZIP STAGE DISKSDIR FILE...

STAGE holds SETUP.EXE, COPYING, the backdrop and the FILEs.
"""
import argparse, os, subprocess, sys, zipfile

CAP = 1457664 - 40 * 512          # a 1.44 MB disk, less the room the directory and rounding take

def clusters(n): return (n + 511) // 512 * 512

def main():
    a = argparse.ArgumentParser()
    for k in ('name', 'label', 'folder', 'backdrop', 'blurb', 'run', 'readme', 'zip'): a.add_argument('--' + k, required=True)
    a.add_argument('--icon', type=int, required=True)
    a.add_argument('--menu', action='append', default=[])
    a.add_argument('stage'); a.add_argument('disks'); a.add_argument('files', nargs='+')
    o = a.parse_args()
    S = o.stage
    here = os.path.dirname(os.path.abspath(__file__))
    with open(os.path.join(S, 'APEX97.APP'), 'w', newline='\r\n') as f: f.write('SETUP.EXE\n')
    with open(o.readme) as f: txt = f.read()
    with open(os.path.join(S, 'README.TXT'), 'w', newline='\r\n') as f: f.write(txt)
    first = ['DISK1.TAG', 'SETUP.EXE', 'SETUP.INF', 'APEX97.APP', o.backdrop, 'README.TXT', 'COPYING']
    # the program's files onto the disks, Disk 1's room after Setup's own
    used = [sum(clusters(os.path.getsize(os.path.join(S, f))) for f in first if f != 'SETUP.INF' and f != 'DISK1.TAG') + 4096]
    where = []
    for fn in o.files:
        n = clusters(os.path.getsize(os.path.join(S, fn)))
        if n > CAP: sys.exit('mkprogdisk: %s is too big for a floppy disk' % fn)
        if used[-1] + n > CAP: used.append(1024)
        used[-1] += n
        where.append((len(used), fn))
    ndisks = len(used)
    lines = ['; SETUP.INF - %s' % o.name, '[Setup]', 'Name=%s' % o.name, 'Icon=%d' % o.icon, 'Blurb=%s' % o.blurb,
             'Folder=%s' % o.folder, 'Backdrop=%s' % o.backdrop]
    lines += ['Menu=%s' % m for m in o.menu]
    lines += ['Run=%s' % o.run, '[files]']
    lines += ['%d,%s,%d' % (d, fn, os.path.getsize(os.path.join(S, fn))) for d, fn in where]
    with open(os.path.join(S, 'SETUP.INF'), 'w', newline='\r\n') as f: f.write('\n'.join(lines) + '\n')
    imgs = []
    for d in range(1, ndisks + 1):
        tag = 'DISK%d.TAG' % d
        with open(os.path.join(S, tag), 'w') as f: f.write('%s Disk %d\n' % (o.name, d))
        files = (first if d == 1 else [tag]) + [fn for dd, fn in where if dd == d]
        img = os.path.join(o.disks, '%s%d.IMG' % (o.label[:7], d))
        subprocess.run([sys.executable, os.path.join(here, 'mkfloppy.py'), img, '--label', '%s %d' % (o.label[:8], d)] +
                       [os.path.join(S, f) for f in files], check=True, stdout=subprocess.DEVNULL)
        imgs.append(img)
        print('%s: %d KB used' % (os.path.basename(img), sum(clusters(os.path.getsize(os.path.join(S, f))) for f in files) // 1024))
    rd = os.path.join(o.disks, os.path.basename(o.readme))
    with open(rd, 'w') as f: f.write(txt)
    if os.path.exists(o.zip): os.remove(o.zip)
    with zipfile.ZipFile(o.zip, 'w', zipfile.ZIP_DEFLATED) as z:
        for i in imgs: z.write(i, os.path.basename(i))
        z.write(rd, os.path.basename(rd))

if __name__ == '__main__':
    main()
