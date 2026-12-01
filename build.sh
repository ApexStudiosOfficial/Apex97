#!/bin/bash
# build.sh - builds Apex97: APEX97.EXE (the desktop and its programs), SETUP.EXE (the Setup Wizard),
# the pictures and fonts, then the floppy disks and a zip of them.
#
#   ./tools/get-toolchain.sh     once (OpenWatcom and UPX into ./toolchain)
#   ./build.sh                   everything, into build/
set -e
ROOT="$(cd "$(dirname "$0")" && pwd)"
cd "$ROOT"
VERSION=1.0
[ "$1" = clean ] && { rm -rf build; exit 0; }
TOOLS="${TOOLS:-$ROOT/toolchain}"
export WATCOM="$TOOLS/ow" PATH="$TOOLS/ow/binl64:$TOOLS/upx:$PATH" INCLUDE="$TOOLS/ow/h"
for t in wcc wlink wasm upx python3; do command -v $t >/dev/null || { echo "build.sh: $t is missing (run tools/get-toolchain.sh)"; exit 1; }; done
OBJ=build/obj; OUT=build/files; DISKS=build/disks
rm -rf build && mkdir -p $OBJ $OUT $DISKS
echo "Apex97 $VERSION"
echo "  pictures and fonts"
python3 -W ignore tools/mkassets.py $OUT >/dev/null
python3 tools/mksounds.py $OUT >/dev/null
python3 -W ignore tools/mkoffice.py $OUT >/dev/null
CFLAGS="-q -bt=dos -ml -2 -ox -s -zp1 -wx -fpi -zt=128 -i=src"      # -zt: big arrays in far segments of their own; -fpi: the maths chip if there is one, else emulated (a 386SX has none)
COMMON="gfx wm res sound drv crash"
DESK="desk"                         # the desktop as it looks: Apex97 and the programs it hands over to
ROOT="shell"                        # (Apex97 itself: always in memory)
PROGRAM="bench explorer notepad paint calc cpanel run mplayer logon themes display taskbar cpl2 remind caldata"   # (overlays: in memory when they're used)
echo "  compiling"
# (the drawing and the window manager made fast; the programs made small - memory's the scarcer; -of
# everywhere: the overlay manager walks the stack to move overlays that are part-way through a call)
for f in $COMMON $DESK; do wcc $CFLAGS -of -fo=$OBJ/$f.obj src/$f.c; done
for f in $ROOT setup97; do wcc ${CFLAGS/-ox/-os} -of -fo=$OBJ/$f.obj src/$f.c; done
for f in $PROGRAM; do wcc ${CFLAGS/-ox/-os} -of -fo=$OBJ/$f.obj src/$f.c; done
# Apex97's programs are overlays, as Apex Office's are: each one's code comes in from APEX97.EXE when it's
# used, into an area big enough for several at once; the memory goes to DOS programs and to documents
{
  echo "system dos"
  echo "option quiet, nofarcalls, dynamic, area=32768, stack=12k"
  echo "name $OUT/APEX97.EXE"
  for f in $COMMON $DESK $ROOT; do echo "file $OBJ/$f.obj"; done
  echo "begin"
  for f in $PROGRAM; do echo "  autosection"; echo "  file $OBJ/$f.obj"; done
  echo "end"
} > $OBJ/apex97.lnk
wlink @$OBJ/apex97.lnk
wlink system dos option quiet option nofarcalls option stack=12k name $OUT/SETUP.EXE file { $(for f in $COMMON setup97; do printf "$OBJ/%s.obj " $f; done) }
# Apex Office 97: its own program, on Apex97's windows and drawing. Its programs are overlays: each one's
# code comes into memory from OFFICE97.EXE when it's used (Watcom's dynamic overlay manager), so the
# memory goes to documents rather than to code that isn't running. (Hence -of, and no UPX for it.)
OFFROOT="oshell ocommon"
OFFAPPS="owrite obooks oshow omail obase"
# Apex Office 97 Extensions (their own disk): Calendar, Calc, Timer, Office Manager - in an OFFICE97.EXE of
# their own, which their Setup puts in place of Office's; Office's own has noext.c, answering for them
OFFEXT="ocal oxcalc otimer omgr"
EXTOUT=build/ext
mkdir -p $OBJ/office $EXTOUT
for f in $OFFROOT $OFFAPPS $OFFEXT noext; do wcc ${CFLAGS/-ox/-os} -of -fo=$OBJ/office/$f.obj src/office/$f.c; done
# (Apex97's own parts, made small for Office: its overlay manager wants the code that stays in memory
# to fit in 64 KB beside it)
for f in $COMMON $DESK caldata; do wcc ${CFLAGS/-ox/-os} -of -fo=$OBJ/office/c_$f.obj src/$f.c; done
office_lnk() {      # office_lnk NAME EXTRA-ROOT EXTRA-OVERLAYS
  echo "system dos"
  echo "option quiet, nofarcalls, dynamic, area=49152, stack=20k"
  echo "name $1"
  for f in $COMMON $DESK; do echo "file $OBJ/office/c_$f.obj"; done
  for f in $OFFROOT $2; do echo "file $OBJ/office/$f.obj"; done
  echo "begin"
  for f in $OFFAPPS $3; do echo "  autosection"; echo "  file $OBJ/office/$f.obj"; done
  echo "end"
}
office_lnk $OUT/OFFICE97.EXE noext "" > $OBJ/office/office97.lnk
wlink @$OBJ/office/office97.lnk
office_lnk $EXTOUT/OFFICE97.EXE "" "$OFFEXT c_caldata" > $OBJ/office/officex.lnk
wlink @$OBJ/office/officex.lnk
# Apex Plus! 97 Setup (SETUP.EXE on the Plus disks; PSETUP.EXE here)
wcc $CFLAGS -fo=$OBJ/office/psetup.obj src/office/psetup.c
wlink system dos option quiet option nofarcalls option stack=12k name $OUT/PSETUP.EXE file { $(for f in $COMMON $DESK; do printf "$OBJ/%s.obj " $f; done) $OBJ/office/psetup.obj }
# the Setup on the disks of the programs that come on their own (Apex Office 97 Extensions, ...): XSETUP.EXE
wcc $CFLAGS -fo=$OBJ/office/xsetup.obj src/office/xsetup.c
wlink system dos option quiet option nofarcalls option stack=12k name $OUT/XSETUP.EXE file { $(for f in $COMMON $DESK; do printf "$OBJ/%s.obj " $f; done) $OBJ/office/xsetup.obj }
# Apex Office 97 Setup (SETUP.EXE on the Office disks; OSETUP.EXE here, beside Apex97's own Setup)
wcc $CFLAGS -fo=$OBJ/office/osetup.obj src/office/osetup.c
wlink system dos option quiet option nofarcalls option stack=12k name $OUT/OSETUP.EXE file { $(for f in $COMMON $DESK; do printf "$OBJ/%s.obj " $f; done) $OBJ/office/osetup.obj }

# Apex ScanDisk (the same program as APEX-DOS's: Setup runs it first, as Windows 95 Setup did)
wcl -q -bt=dos -ml -os -s -wx -fo=$OBJ/scandisk.obj -fe=$OUT/SCANDISK.EXE src/dos/scandisk.c
upx -qq --8086 --best $OUT/SETUP.EXE $OUT/OSETUP.EXE $OUT/PSETUP.EXE $OUT/XSETUP.EXE $OUT/SCANDISK.EXE >/dev/null
echo "  drivers"
# the drivers: each one segment, like a .COM file, the header in drivers/drvhead.asm first
wasm -q -fo=$OBJ/drvhead.obj drivers/drvhead.asm
for d in VBE S3 VOODOO3 SBLASTER ES1371 ADLIBG; do
    l=$(echo $d | tr A-Z a-z)
    wcc -q -bt=dos -ms -s -zu -zl -3 -os -oi -zp1 -wx -i=drivers -fo=$OBJ/$l.obj drivers/$l.c
    wlink format dos com option quiet name $OUT/$d.DRV file $OBJ/drvhead.obj,$OBJ/$l.obj library $WATCOM/lib286/dos/clibs.lib
done
cp disks/README.TXT $OUT/ && sed -i 's/\r*$/\r/' $OUT/README.TXT
cp COPYING $OUT/COPYING
echo "  floppy disks"
S=$OBJ/stage && mkdir -p $S && cp $OUT/* $S/
echo "Apex97 $VERSION Disk 1" > $S/DISK1.TAG
echo "Apex97 $VERSION Disk 2" > $S/DISK2.TAG
echo "Apex97 $VERSION Disk 3 (Drivers)" > $S/DISK3.TAG
# what Setup installs, disk by disk (Disk 1 also has Setup itself)
DISK1="APEX97.RES SCANDISK.EXE README.TXT"
DISK2="APEX97.EXE APEX97.SND LOGO.SYS LOGOS.SYS LOGOW.SYS LOGO8.SYS LOGOS8.SYS LOGOW8.SYS LOGO9.SYS LOGOS9.SYS LOGOW9.SYS"
DISK3="VBE.DRV S3.DRV VOODOO3.DRV SBLASTER.DRV ES1371.DRV ADLIBG.DRV"
# C:\APEX97\MEDIA: the event sounds as .WAV files, and three longer pieces, for Media Player
MEDIA="START.WAV EXIT.WAV CRITICAL.WAV EXCLAIM.WAV DEFAULT.WAV ERROR.WAV NOTIFY.WAV ASTERISK.WAV QUESTION.WAV EMPTYBIN.WAV THEME.WAV CHIMES.WAV DAYBREAK.WAV"
{
    echo "; SETUP.INF - the Apex97 $VERSION files: disk,name,size[,folder]"
    echo "[files]"
    for f in $DISK1; do echo "1,$f,$(stat -c %s $S/$f)"; done
    for f in $DISK2; do echo "2,$f,$(stat -c %s $S/$f)"; done
    for f in $MEDIA; do echo "2,$f,$(stat -c %s $S/$f),MEDIA"; done
    for f in $DISK3; do echo "3,$f,$(stat -c %s $S/$f)"; done
} | sed 's/$/\r/' > $S/SETUP.INF
python3 tools/mkfloppy.py $DISKS/APEX97_1.IMG --label "APEX97 1" $S/DISK1.TAG $S/SETUP.EXE $S/SETUP.INF $S/SETUPBG.SYS $S/COPYING $(for f in $DISK1; do echo $S/$f; done)
python3 tools/mkfloppy.py $DISKS/APEX97_2.IMG --label "APEX97 2" $S/DISK2.TAG $(for f in $DISK2 $MEDIA; do echo $S/$f; done)
python3 tools/mkfloppy.py $DISKS/APEX97_3.IMG --label "APEX97 3" $S/DISK3.TAG $(for f in $DISK3; do echo $S/$f; done)
cp $OUT/README.TXT $DISKS/README.TXT && sed -i 's/\r$//' $DISKS/README.TXT
( cd $DISKS && rm -f ../Apex97-$VERSION-Floppies.zip && python3 -c "import zipfile,sys; z=zipfile.ZipFile(sys.argv[1],'w',zipfile.ZIP_DEFLATED); [z.write(f) for f in sys.argv[2:]]" ../Apex97-$VERSION-Floppies.zip APEX97_1.IMG APEX97_2.IMG APEX97_3.IMG README.TXT )
# the Apex Office 97 disks: Setup, its backdrop and the resources on Disk 1, the program on Disk 2
O=$OBJ/ostage && mkdir -p $O
cp $OUT/OSETUP.EXE $O/SETUP.EXE
cp $OUT/OSETUPBG.WAL $OUT/OFFICE.RES $OUT/OFONTS.RES $OUT/OFFICE97.EXE COPYING $O/
cp disks/OFFICE.TXT $O/README.TXT && sed -i 's/\r*$/\r/' $O/README.TXT
printf 'SETUP.EXE\r\n' > $O/APEX97.APP                 # (Apex97 hands the computer over to it)
echo "Apex Office 97 Disk 1" > $O/DISK1.TAG
echo "Apex Office 97 Disk 2" > $O/DISK2.TAG
OD1="OFFICE.RES OFONTS.RES"
OD2="OFFICE97.EXE"
{
    echo "; SETUP.INF - the Apex Office 97 files: disk,name,size"
    echo "[files]"
    for f in $OD1; do echo "1,$f,$(stat -c %s $O/$f)"; done
    for f in $OD2; do echo "2,$f,$(stat -c %s $O/$f)"; done
} | sed 's/$/\r/' > $O/SETUP.INF
python3 tools/mkfloppy.py $DISKS/APEXOFF1.IMG --label "APEXOFF 1" $O/DISK1.TAG $O/SETUP.EXE $O/SETUP.INF $O/APEX97.APP $O/OSETUPBG.WAL $O/README.TXT $O/COPYING $(for f in $OD1; do echo $O/$f; done)
python3 tools/mkfloppy.py $DISKS/APEXOFF2.IMG --label "APEXOFF 2" $O/DISK2.TAG $(for f in $OD2; do echo $O/$f; done)
cp $O/README.TXT $DISKS/OFFICE.TXT && sed -i 's/\r$//' $DISKS/OFFICE.TXT
( cd $DISKS && rm -f ../Apex-Office-97-Floppies.zip && python3 -c "import zipfile,sys; z=zipfile.ZipFile(sys.argv[1],'w',zipfile.ZIP_DEFLATED); [z.write(f) for f in sys.argv[2:]]" ../Apex-Office-97-Floppies.zip APEXOFF1.IMG APEXOFF2.IMG OFFICE.TXT )
# the Apex Plus! 97 disks: the themes (tools/mkplus.py draws and plays them all), Setup on Disk 1
P=$OBJ/pstage && mkdir -p $P
python3 -W ignore tools/mkplus.py $P >/dev/null
mv $P/MEDIA/* $P/ && rmdir $P/MEDIA
cp $OUT/PSETUP.EXE $P/SETUP.EXE
cp COPYING $P/
cp disks/PLUS.TXT $P/README.TXT && sed -i 's/\r*$/\r/' $P/README.TXT
printf 'SETUP.EXE\r\n' > $P/APEX97.APP
python3 tools/mkplusdisks.py $P $DISKS
cp $P/README.TXT $DISKS/PLUS.TXT && sed -i 's/\r$//' $DISKS/PLUS.TXT
( cd $DISKS && rm -f ../Apex-Plus-97-Floppies.zip && python3 -c "import zipfile,sys,glob; z=zipfile.ZipFile(sys.argv[1],'w',zipfile.ZIP_DEFLATED); [z.write(f) for f in sorted(glob.glob('APEXPLS*.IMG'))+['PLUS.TXT']]" ../Apex-Plus-97-Floppies.zip )
# the Apex Office 97 Extensions disk: Setup (XSETUP.EXE) and its SETUP.INF, the Office program with them inside, the bell
X=$OBJ/xstage && mkdir -p $X
python3 -W ignore tools/mkext.py $X >/dev/null
cp $OUT/XSETUP.EXE $X/SETUP.EXE
cp $EXTOUT/OFFICE97.EXE COPYING $X/
cp disks/EXTEND.TXT $X/README.TXT && sed -i 's/\r*$/\r/' $X/README.TXT
printf 'SETUP.EXE\r\n' > $X/APEX97.APP
echo "Apex Office 97 Extensions Disk 1" > $X/DISK1.TAG
XD1="OFFICE97.EXE BELL.WAV"
{
    echo "; SETUP.INF - Apex Office 97 Extensions"
    echo "[Setup]"
    echo "Name=Apex Office 97 Extensions"
    echo "Icon=$(python3 -c "import re;s=open('src/a97.h').read();b=s[s.index('enum {',s.index('ICO_COMPUTER')-40):];n=[x.strip() for x in re.sub(r'/\*.*?\*/','',b[b.index('{')+1:b.index('}')],flags=re.S).split(',') if x.strip()];print(n.index('ICO_XMGR'))")"
    echo "Blurb=Four programs that work with Apex Office 97: Office Manager, to start the programs and look at your documents; Apex Calendar, with reminders to finish documents; Apex Calc, a calculator that works with Apex Books; and Apex Timer, with its bell."
    echo "Folder=*OFFICE"
    echo "Backdrop=EXTBG.WAL"
    echo "Keep=OFFICE97.EXE"
    echo "Marker=EXTEND.INI"
    echo "Run=OFFICE97.EXE"
    echo "[files]"
    for f in $XD1; do echo "1,$f,$(stat -c %s $X/$f)"; done
} | sed 's/$/\r/' > $X/SETUP.INF
python3 tools/mkfloppy.py $DISKS/APEXEXT1.IMG --label "APEXEXT 1" $X/DISK1.TAG $X/SETUP.EXE $X/SETUP.INF $X/APEX97.APP $X/EXTBG.WAL $X/README.TXT $X/COPYING $(for f in $XD1; do echo $X/$f; done)
cp $X/README.TXT $DISKS/EXTEND.TXT && sed -i 's/\r$//' $DISKS/EXTEND.TXT
( cd $DISKS && rm -f ../Apex-Office-97-Extensions-Floppies.zip && python3 -c "import zipfile,sys; z=zipfile.ZipFile(sys.argv[1],'w',zipfile.ZIP_DEFLATED); [z.write(f) for f in sys.argv[2:]]" ../Apex-Office-97-Extensions-Floppies.zip APEXEXT1.IMG EXTEND.TXT )
./build-progs.sh
echo "Done: build/Apex97-$VERSION-Floppies.zip, build/Apex-Office-97-Floppies.zip, build/Apex-Plus-97-Floppies.zip and build/Apex-Office-97-Extensions-Floppies.zip"
