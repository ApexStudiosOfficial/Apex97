#!/usr/bin/env python3
"""mkplusdisks.py - the Apex Plus! 97 floppy disks: Setup and its own files on Disk 1, then the themes'
files, a theme at a time, on as many disks as they fill. Writes SETUP.INF ("disk,NAME,size,folder,theme").

  mkplusdisks.py STAGE DISKSDIR
"""
import os, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mkplus import THEMES, EVENTS

stage, disks = sys.argv[1], sys.argv[2]
CAP = 1440 * 1024 - 40 * 1024             # a 1.44 MB disk, less the FAT, the root and some slack
SETUPFILES = ['SETUP.EXE', 'SETUP.INF', 'APEX97.APP', 'PLUSBG.WAL', 'README.TXT', 'COPYING']
def size(f): return (os.path.getsize(os.path.join(stage, f)) + 511) // 512 * 512
entries = []                              # (theme, name, folder)
for k, t in enumerate(THEMES):
    c = t['code']
    for ext in ('THM', 'WAL', 'APC', 'AIC'): entries.append((k, c + '.' + ext, 'THEMES'))
    for e in EVENTS: entries.append((k, c + e + '.WAV', 'MEDIA'))
disk, used = 1, sum(size(f) for f in SETUPFILES if f != 'SETUP.INF') + 8192
on = {1: []}
plan = []
for k, name, folder in entries:
    s = size(name)
    if used + s > CAP: disk += 1; used = 0; on[disk] = []
    used += s
    on[disk].append(name)
    plan.append((disk, name, os.path.getsize(os.path.join(stage, name)), folder, k))
with open(os.path.join(stage, 'SETUP.INF'), 'w', newline='\r\n') as f:
    f.write('; SETUP.INF - the Apex Plus! 97 files: disk,name,size,folder,theme\n[files]\n')
    for d, n, s, fo, k in plan: f.write('%d,%s,%d,%s,%d\n' % (d, n, s, fo, k))
for d in sorted(on):
    tag = os.path.join(stage, 'DISK%d.TAG' % d)
    open(tag, 'w').write('Apex Plus! 97 Disk %d\r\n' % d)
    files = [tag] + ([os.path.join(stage, f) for f in SETUPFILES] if d == 1 else []) + [os.path.join(stage, n) for n in on[d]]
    subprocess.check_call([sys.executable, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'mkfloppy.py'),
                           os.path.join(disks, 'APEXPLS%d.IMG' % d), '--label', 'APEXPLUS %d' % d] + files)
print('%d disks' % len(on))
