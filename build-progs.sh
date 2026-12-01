#!/bin/bash
# build-progs.sh - the programs that come on floppy disks of their own (build.sh runs it at the end):
# each an .EXE of its own on Apex97's windows and drawing (src/progs/xshell.c starts and ends them),
# its pictures and data (tools/mkprogs.py), and its disks with the Extensions' Setup (tools/mkprogdisk.py).
#   ./build-progs.sh [program...]      (cash games arcade shelves encyc; none: all of them)
set -e
cd "$(dirname "$0")"
TOOLS=$PWD/toolchain
export WATCOM="$TOOLS/ow" PATH="$TOOLS/ow/binl64:$TOOLS/upx:$PATH" INCLUDE="$TOOLS/ow/h"
OUT=build/files; OBJ=build/obj; DISKS=build/disks; P=$OBJ/progs
mkdir -p $P $DISKS
CFLAGS="-q -bt=dos -ml -3 -os -s -zp1 -wx -fpi -zt=128 -i=src"
COMMON="gfx wm res sound drv crash desk"
icon() { python3 -c "import re;s=open('src/a97.h').read();b=s[s.index('enum {',s.index('ICO_COMPUTER')-40):];n=[x.strip() for x in re.sub(r'/\*.*?\*/','',b[b.index('{')+1:b.index('}')],flags=re.S).split(',') if x.strip()];print(n.index('$1'))"; }
wcc $CFLAGS -fo=$P/xshell.obj src/progs/xshell.c
# prog CODE EXE "SOURCES" "NAME" ICO_ FOLDER LABEL ZIP README "BLURB" BACKDROP "DATA FILES"
prog() {
    local code=$1 exe=$2 srcs=$3 name=$4 ico=$5 folder=$6 label=$7 zip=$8 readme=$9 blurb=${10} back=${11} data=${12}
    local S=$OBJ/s_$code objs=""
    rm -rf $S && mkdir -p $S
    for f in $srcs; do wcc $CFLAGS -fo=$P/$f.obj src/progs/$f.c; objs="$objs $P/$f.obj"; done
    wlink system dos option quiet option nofarcalls option stack=16k name $OUT/$exe file { $(for f in $COMMON; do printf "$OBJ/%s.obj " $f; done) $P/xshell.obj $objs }
    upx -qq --8086 --best $OUT/$exe >/dev/null
    python3 -W ignore tools/mkprogs.py $code $S
    [ -f $S/PICS.LST ] && data="${data/@PICS/$(cat $S/PICS.LST)}"
    cp $OUT/$exe $S/ && cp $OUT/XSETUP.EXE $S/SETUP.EXE && cp COPYING $S/
    python3 tools/mkprogdisk.py --name "$name" --label $label --icon $(icon $ico) --folder "$folder" --backdrop $back \
        --blurb "$blurb" --menu "$name|$exe" --run $exe --readme disks/$readme --zip build/$zip $S $DISKS $exe $data
}
want() { [ -z "$WANT" ] || [[ " $WANT " == *" $1 "* ]]; }
WANT="$*"
if want cash; then
prog cash APEXCASH.EXE "cash" "Apex Cash" ICO_CASH 'C:\APEXCASH' APEXCSH Apex-Cash-Floppies.zip CASH.TXT \
    "Your money, account by account: checking, savings, credit cards and cash, each with its register and balance. Categories, transfers, bills that come round again with a word when they're due, a monthly budget, and reports drawn as charts." \
    CASHBG.WAL ""
fi
if want games; then
prog games APEXGAME.EXE "games" "Apex Entertainment Pack" ICO_GAMEPACK 'C:\APEXGAME' APEXGAM Apex-Entertainment-Pack-Floppies.zip GAMES.TXT \
    "Five games for a quiet moment: Patience, the card game for one; Tile Garden, pairs of tiles off a heap; Flip Side, black and white discs against the computer; Waterworks, pipes to turn until the water runs; and Switchboard, lamps to put out." \
    GAMESBG.WAL ""
fi
if want arcade; then
prog arcade APEXARC.EXE "arcade" "Apex Arcade" ICO_ARCADE 'C:\APEXARC' APEXARC Apex-Arcade-Floppies.zip ARCADE.TXT \
    "Five fast arcade games: Star Rocks, Brick Blaster, Maze Muncher, Sky Raiders and Road Hopper. The arrow keys steer and Space fires; each game keeps your best score." \
    ARCBG.WAL ""
fi
if want shelves; then
prog shelves APEXSHLF.EXE "shelves reader refview" "Apex Shelves" ICO_SHELVES 'C:\APEXSHLF' APEXSHL Apex-Shelves-Floppies.zip SHELVES.TXT \
    "A reference shelf for your desk: a dictionary, a thesaurus, a book of quotations and proverbs, an almanac of the world's countries and a chronology of history, with Find and Search across them all." \
    SHELFBG.WAL "SHELVES.DAT"
fi
if want encyc; then
prog encyc APEXENC.EXE "encyc reader refview" "Apex Encyclopedia" ICO_ENCYC 'C:\APEXENC' APEXENC Apex-Encyclopedia-Floppies.zip ENCYC.TXT \
    "Articles on space, the Earth, living things, the human body, science, how things work, history, the world and the arts, with pictures; a timeline of history, and Brain Teaser, a quiz on what's inside." \
    ENCYCBG.WAL "ENCYC.DAT @PICS"
fi
