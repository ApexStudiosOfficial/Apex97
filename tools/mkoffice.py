#!/usr/bin/env python3
"""mkoffice.py - Apex Office 97's own pictures and fonts, all drawn here:

  OFFICE.RES   the toolbar buttons (16 x 16, drawn a pixel at a time in the flat 16-colour style of the
               mid-1990s toolbars), the Setup backdrop pieces
  OFONTS.RES   the document fonts: Liberation Sans, Serif and Mono (free fonts, drawn without smoothing)
               at 8 to 28 points, regular, bold, italic and bold italic; each one LZSS-packed on its own
               so a program loads just the ones it shows
  OSETUPBG.SYS Setup's full-screen backdrop

  mkoffice.py OUTDIR [--preview PNG]
"""
import os, struct, sys
from PIL import Image, ImageDraw, ImageFont
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mkassets
from mkassets import PAL, quant, pic_chunk, font, lzss, screen_file

LIB = '/usr/share/fonts/truetype/liberation/'
DJ = '/usr/share/fonts/truetype/dejavu/'

# ------------------------------------------------------------------ toolbar buttons
COL = {'.': None, 'k': (0, 0, 0), 'w': (255, 255, 255), 'g': (128, 128, 128), 's': (192, 192, 192), 'd': (64, 64, 64),
       'b': (0, 0, 128), 'B': (0, 0, 255), 'y': (255, 255, 0), 'Y': (128, 128, 0), 'r': (255, 0, 0), 'm': (128, 0, 0),
       'G': (0, 128, 0), 'l': (0, 255, 0), 'c': (0, 255, 255), 't': (0, 128, 128), 'p': (128, 0, 128), 'o': (255, 153, 0),
       'e': (255, 255, 204), 'n': (153, 102, 51)}

def art(rows):
    im = Image.new('RGBA', (16, 16), (0, 0, 0, 0))
    for y, row in enumerate(rows):
        for x, ch in enumerate(row.ljust(16, '.')[:16]):
            if COL[ch]: im.putpixel((x, y), COL[ch] + (255,))
    return im

def glyph_text(s, size, col=(0, 0, 0), path=LIB + 'LiberationSerif-Bold.ttf', dx=0, dy=0, under=False):
    im = Image.new('RGBA', (16, 16), (0, 0, 0, 0))
    d = ImageDraw.Draw(im); d.fontmode = '1'
    f = ImageFont.truetype(path, size)
    bb = d.textbbox((0, 0), s, font=f)
    x = (16 - (bb[2] - bb[0])) // 2 - bb[0] + dx; y = (16 - (bb[3] - bb[1])) // 2 - bb[1] + dy
    d.text((x, y), s, font=f, fill=col + (255,))
    if under: d.line([(x + bb[0], 14), (x + bb[2] - 1, 14)], fill=col + (255,))
    return im

def lines(kind):
    rows = ['................'] * 16
    rows = [list(r) for r in rows]
    for k in range(5):
        y = 3 + k * 2 + (k > 0) * 0
        y = 2 + k * 3 if False else 3 + k * 2
        n = 12 if k % 2 == 0 else 8
        if kind == 'J': n = 12 if k < 4 else 8
        x0 = {'L': 2, 'C': 2 + (12 - n) // 2, 'R': 14 - n, 'J': 2}[kind]
        for x in range(x0, x0 + n): rows[y][x] = 'k'
    return art([''.join(r) for r in rows])

G = {}
G['NEW'] = art(['................', '..kkkkkkkk......', '..kwwwwwwkk.....', '..kwwwwwwkwk....', '..kwwwwwwkkkk...', '..kwwwwwwwwwk...',
                '..kwwwwwwwwwk...', '..kwwwwwwwwwk...', '..kwwwwwwwwwk...', '..kwwwwwwwwwk...', '..kwwwwwwwwwk...', '..kwwwwwwwwwk...',
                '..kwwwwwwwwwk...', '..kwwwwwwwwwk...', '..kkkkkkkkkkk...', '................'])
G['OPEN'] = art(['................', '.........kkk....', '........k...k.k.', '.............kk.', '.kkk........kkk.', 'kyeyekkkkkkk....',
                 'keyeyeyeyeyk....', 'kyeyeyeyeyek....', 'keyeykkkkkkkkkkk', 'kyeykYYYYYYYYYYk', 'keykYYYYYYYYYYk.', 'kyekYYYYYYYYYk..',
                 'kekYYYYYYYYYYk..', 'kkYYYYYYYYYYk...', 'kkkkkkkkkkkk....', '................'])
G['SAVE'] = art(['................', '.kkkkkkkkkkkkkk.', '.kgkwwwwwwwwkgk.', '.kgkwwwwwwwwkgk.', '.kgkwwwwwwwwkgk.', '.kgkwwwwwwwwkgk.',
                 '.kggkkkkkkkkggk.', '.kggggggggggggk.', '.kgggkkkkkkkggk.', '.kggkkkkkkssgk..', '.kggkkkkkkssgk..', '.kggkkkkkkssgk..',
                 '.kggkkkkkkssgk..', '..kkkkkkkkkkkk..', '................', '................'])
G['PRINT'] = art(['................', '.....kkkkkkkk...', '....kwwwwwwk....', '....kwkkkkwk....', '...kwwwwwwk.....', '...kwkkkkwkkkk..',
                  '..kkkkkkkkkksks.', '.kssssssssssksk.', 'kkkkkkkkkkkkkssk', 'kssssssssssskssk', 'ksssssssyysskkk.', 'kgggggggggggkk..',
                  '.kkkkkkkkkkkk...', '................', '................', '................'])
G['PREVIEW'] = art(['................', '.kkkkkkkkk......', '.kwwwwwwwkk.....', '.kwkkkkwwkwk....', '.kwwwwwkkkkkk...', '.kwkkkkkwwwkwk..',
                    '.kwwwwkwwwwwkk..', '.kwkkkkwwkwwkk..', '.kwwwwkwkwwwkk..', '.kwkkkkkwwwkk...', '.kwwwwwkkkkkkk..', '.kwwwwwwwwwwkkk.',
                    '.kkkkkkkkkkkkkkk', '..............kk', '................', '................'])
G['CUT'] = art(['................', '....k.....k.....', '....k.....k.....', '....kk...kk.....', '.....k...k......', '.....kk.kk......',
                '......kkk.......', '.......k........', '......bkb.......', '.....b.b.bbb....', '..bbb..b.b..b...', '.b...b.b..b..b..',
                '.b...b...b...b..', '.b...b....b..b..', '..bbb......bb...', '................'])
G['COPY'] = art(['................', 'kkkkkk..........', 'kwwwwkk.........', 'kwkkwkwk........', 'kwwwwkkkk.......', 'kwkkkwwwkbbbbbb.',
                 'kwwwwwwwkbwwwwbb', 'kwkkkkkwkbwkkwbwb', 'kwwwwwwwkbwwwwbbbb', 'kkkkkkkkkbwkkkwwwb', '.........bwwwwwwwb', '.........bwkkkkkwb',
                 '.........bwwwwwwwb', '.........bbbbbbbbb', '................', '................'])
G['PASTE'] = art(['................', '.....kkkk.......', '.kkkkyyyykkkk...', 'kYYkykkkkykYYk..', 'kYkkkkkkkkkkYk..', 'kYYYYYYYYYYYYk..',
                  'kYYYYYYbbbbbbb..', 'kYYYYYYbwwwwbbb.', 'kYYYYYYbwkkwbwb.', 'kYYYYYYbwwwwbbbb', 'kYYYYYYbwkkkwwwb', 'kYYYYYYbwwwwwwwb',
                  'kkkkkkkbwkkkkkwb', '.......bwwwwwwwb', '.......bbbbbbbbb', '................'])
G['UNDO'] = art(['................', '................', '...b............', '..bb............', '.bbbbbbbbb......', 'bbbbbbbbbbb.....',
                 '.bbbbbbbbbbb....', '..bb......bbb...', '...b.......bb...', '...........bb...', '...........bb...', '..........bb....',
                 '.........bb.....', '................', '................', '................'])
G['REDO'] = Image.Image.transpose(G['UNDO'], Image.FLIP_LEFT_RIGHT)
G['BOLD'] = glyph_text('B', 13)
G['ITALIC'] = glyph_text('I', 13, path=LIB + 'LiberationSerif-BoldItalic.ttf')
G['UNDERLINE'] = glyph_text('U', 12, dy=-1, under=True)
G['ALEFT'], G['ACENTER'], G['ARIGHT'], G['AJUST'] = lines('L'), lines('C'), lines('R'), lines('J')
G['NUMBERS'] = art(['................', '................', '..k...kkkkkkkk..', '.kk.............', '..k.............', '..k...kkkkkkkk..',
                    '................', '.kkk..kkkkkkkk..', '...k............', '..k.............', '.kkk..kkkkkkkk..', '................',
                    '.kkk..kkkkkkkk..', '..kk............', '.kkk..kkkkkkkk..', '................'])
G['BULLETS'] = art(['................', '................', '.kk...kkkkkkkk..', '.kk.............', '................', '......kkkkkkkk..',
                    '.kk.............', '.kk...kkkkkkkk..', '................', '......kkkkkkkk..', '.kk.............', '.kk...kkkkkkkk..',
                    '................', '......kkkkkkkk..', '................', '................'])
G['OUTDENT'] = art(['................', '................', '...kkkkkkkkkkkk.', '................', '...b..kkkkkkkkk.', '..bb............',
                    '.bbbbbkkkkkkkkk.', '..bb............', '...b..kkkkkkkkk.', '................', '...kkkkkkkkkkkk.', '................',
                    '................', '................', '................', '................'])
G['INDENT'] = art(['................', '................', '...kkkkkkkkkkkk.', '................', '.b....kkkkkkkkk.', '.bb.............',
                   '.bbbb.kkkkkkkkk.', '.bb.............', '.b....kkkkkkkkk.', '................', '...kkkkkkkkkkkk.', '................',
                   '................', '................', '................', '................'])
G['HELP'] = art(['................', 'k...............', 'kk.....kkkk.....', 'kwk...kk..kk....', 'kwwk..kk..kk....', 'kwwwk.....kk....',
                 'kwwwwk...kk.....', 'kwwwwwk.kk......', 'kwwkkkk.kk......', 'kwk.............', 'kk......kk......', 'k.......kk......',
                 '................', '................', '................', '................'])
G['TABLE'] = art(['................', '.kkkkkkkkkkkkkk.', '.kbbbbbbbbbbbbk.', '.kkkkkkkkkkkkkk.', '.kwwwkwwwkwwwwk.', '.kwwwkwwwkwwwwk.',
                  '.kkkkkkkkkkkkkk.', '.kwwwkwwwkwwwwk.', '.kwwwkwwwkwwwwk.', '.kkkkkkkkkkkkkk.', '.kwwwkwwwkwwwwk.', '.kwwwkwwwkwwwwk.',
                  '.kkkkkkkkkkkkkk.', '................', '................', '................'])
G['SUM'] = glyph_text('Σ', 14, path=DJ + 'DejaVuSans-Bold.ttf')
G['FX'] = glyph_text('fx', 11, path=LIB + 'LiberationSerif-BoldItalic.ttf')
G['SORTUP'] = art(['................', '..k......b......', '.k.k.....b......', '.kkk.....b......', '.k.k.....b......', '.........b......',
                   '.........b......', '.kkk.....b......', '...k.....b......', '..k....bbbbb....', '.k......bbb.....', '.kkk.....b......',
                   '................', '................', '................', '................'])
G['SORTDOWN'] = art(['................', '.kkk.....b......', '...k.....b......', '..k......b......', '.k.......b......', '.kkk.....b......',
                     '.........b......', '..k......b......', '.k.k.....b......', '.kkk...bbbbb....', '.k.k....bbb.....', '.k.k.....b......',
                     '................', '................', '................', '................'])
G['CHART'] = art(['................', '.k..............', '.k.......kk.....', '.k.......yk.....', '.k.......yk.....', '.k...kk..yk.....',
                  '.k...rk..yk.....', '.k...rk..yk.kk..', '.k...rk..yk.Bk..', '.k.kkrk..yk.Bk..', '.k.Gkrk..yk.Bk..', '.k.Gkrk..yk.Bk..',
                  '.kkkkkkkkkkkkkk.', '................', '................', '................'])
G['CURRENCY'] = glyph_text('$', 13, path=LIB + 'LiberationSans-Bold.ttf', col=(0, 128, 0))
G['PERCENT'] = glyph_text('%', 12, path=LIB + 'LiberationSans-Bold.ttf')
G['COMMA'] = glyph_text(',', 16, path=LIB + 'LiberationSans-Bold.ttf', dy=-2)
G['DECINC'] = art(['................', '................', '.........kk.kk..', '..k.....k..k..k.', '..k.....k..k..k.', '..k.....k..k..k.',
                   '..k...k.k..k..k.', '..k...k..kk.kk..', '................', '..kkkkkkkk......', '.kk.............', 'kkkkkkkkkk......',
                   '.kk.............', '..kkkkkkkk......', '................', '................'])
G['DECDEC'] = art(['................', '................', '.kk.kk.......kk.', 'k..k..k.....k..k', 'k..k..k.....k..k', 'k..k..k.....k..k',
                   'k..k..k...k.k..k', '.kk.kk..k...kk..', '................', '......kkkkkkkk..', '.............kk.', '......kkkkkkkkkk',
                   '.............kk.', '......kkkkkkkk..', '................', '................'])
G['MERGE'] = art(['................', 'kkkkkkkkkkkkkkkk', 'k..............k', 'k......k.......k', 'k.....k.k......k', 'k..b..kkk...b..k',
                  'k.bb.k...k..bb.k', 'kbbbbbbbbbbbbbbk', 'k.bb........bb.k', 'k..b........b..k', 'k..............k', 'kkkkkkkkkkkkkkkk',
                  '................', '................', '................', '................'])
G['NEWSLIDE'] = art(['..........y.....', '.......y..y..y..', '........yyyyy...', '........yyyyy...', '......yyyyyyyyy.', 'kkkkkkkkyyyyyk..',
                     'kwwwwwwyyyyywk..', 'kwbbbbbbyy.ybk..', 'kwwwwwwy..y..k..', 'kwbbbbbbbbbbwk..', 'kwwwwwwwwwwwwk..', 'kwbbbbbbbbwwwk..',
                     'kwwwwwwwwwwwwk..', 'kkkkkkkkkkkkkk..', '................', '................'])
G['SLIDESHOW'] = art(['................', 'kkkkkkkkkkkkkkkk', '.kwwwwwwwwwwwwk.', '.kwbbbbbbbbbbwk.', '.kwwwwwwwwwwwwk.', '.kwwrrrwwBBBwwk.',
                      '.kwwrrrwwBBBwwk.', '.kwwwwwwwwwwwwk.', '.kkkkkkkkkkkkkk.', '.......kk.......', '......k..k......', '.....k....k.....',
                      '....k......k....', '................', '................', '................'])
ENV = ['................', '................', '................', 'kkkkkkkkkkkkk...', 'kkwwwwwwwwwkk...', 'kwkwwwwwwwkwk...',
       'kwwkwwwwwkwwk...', 'kwwwkwwwkwwwk...', 'kwwwwkkkwwwwk...', 'kwwwwwwwwwwwk...', 'kwwwwwwwwwwwk...', 'kkkkkkkkkkkkk...',
       '................', '................', '................', '................']
def env_with(extra):
    im = art(ENV)
    im.alpha_composite(art(extra))
    return im
G['NEWMAIL'] = env_with(['.........y....y.', '...........y.y..', '..........yyyyy.', '...........yyy..', '..........y.y.y.'])
G['REPLY'] = env_with(['', '', '', '', '', '', '', '', '', '', '....b...........', '...bb...........', '..bbbbbbbb......', '...bb.....b.....', '....b......b....'])
G['REPLYALL'] = env_with(['', '', '', '', '', '', '', '', '', '', '...b.b..........', '..bb.bb.........', '.bbbbbbbbb......', '..bb.bb....b....', '...b.b......b...'])
G['FORWARD'] = env_with(['', '', '', '', '', '', '', '', '', '', '...........b....', '...........bb...', '.....bbbbbbbbb..', '....b......bb...', '...b.......b....'])
G['DELETE'] = art(['................', '................', '..kk.......kk...', '..kkk.....kkk...', '...kkk...kkk....', '....kkk.kkk.....',
                   '.....kkkkk......', '......kkk.......', '.....kkkkk......', '....kkk.kkk.....', '...kkk...kkk....', '..kkk.....kkk...',
                   '..kk.......kk...', '................', '................', '................'])
G['SEND'] = env_with(['', '', '', '', '', '', '', '............G...', '............GG..', '........GGGGGGG.', '............GG..', '............G...'])
G['ADDRESS'] = art(['................', '..kkkkkkkkkkk...', '.kmmmmmmmmmmmk..', '.kmwwwwwwwwwmk..', '.kmwwkkkkwwwmk..', '.kmwwwwwwwwwmk..',
                    '.kmwwkkkkkwwmk..', '.kmwwwwwwwwwmk..', '.kmwwkkkwwwwmk..', '.kmwwwwwwwwwmk..', '.kmmmmmmmmmmmk..', '.kmmmmmmmmmmmk..',
                    '..kkkkkkkkkkk...', '................', '................', '................'])
G['FIND'] = art(['................', '....kkkk........', '...kwwwwk.......', '..kwwccwwk......', '..kwcwwwwk......', '..kwwwwwwk......',
                 '..kwwwwwwk......', '...kwwwwk.......', '....kkkkkk......', '.........kk.....', '..........kk....', '...........kk...',
                 '............kk..', '................', '................', '................'])
G['NEWRECORD'] = art(['................', '................', '..k........y....', '..kk.....y.y.y..', '..kkk.....yyy...', '..kkkk...yyyyy..',
                      '..kkkkk...yyy...', '..kkkkkk.y.y.y..', '..kkkkk....y....', '..kkkk..........', '..kkk...........', '..kk............',
                      '..k.............', '................', '................', '................'])
G['DELRECORD'] = art(['................', '.kkkkkkkkkkkk...', '.kwwwwwwwwwwk...', '.kkkkkkkkkkkk...', '.kbbbbbbbbbbk...', '.kbbbbbbbbbbk...',
                      '.kkkkkkkkkkkk...', '.kwwwwwwwwwr...r', '.kkkkkkkkkkkr.r.', '.kwwwwwwwwwwkr..', '.kkkkkkkkkkkr.r.', '............r..r',
                      '................', '................', '................', '................'])
G['FILTER'] = art(['................', '.kkkkkkkkkkkkk..', '.kwwwwwwwwwwwk..', '..kwwwwwwwwwk...', '...kwwwwwwwk....', '....kwwwwwk.....',
                   '.....kwwwk......', '.....kwwwk......', '.....kwwwk......', '.....kwwwk......', '.....kwwwk......', '......kwwk......',
                   '.......kkk......', '................', '................', '................'])
G['DESIGN'] = art(['................', 'k...........y...', 'kk.........yry..', 'kwk.......yyyr..', 'kwwk.....yyyy...', 'kwwwk...yyyy....',
                   'kwkwwk.yyyy.....', 'kwkkwwyyyy......', 'kwk.kwyyy.......', 'kwk..kyy........', 'kwkkkkwk........', 'kwwwwwwwk.......',
                   'kkkkkkkkkk......', '................', '................', '................'])
G['DATASHEET'] = art(['................', '.kkkkkkkkkkkkkk.', '.ksssssssssssssk', '.kkkkkkkkkkkkkk.', '.kswwkwwwkwwwwk.', '.kkkkkkkkkkkkkk.',
                      '.kswwkwwwkwwwwk.', '.kkkkkkkkkkkkkk.', '.kswwkwwwkwwwwk.', '.kkkkkkkkkkkkkk.', '.kswwkwwwkwwwwk.', '.kkkkkkkkkkkkkk.',
                      '................', '................', '................', '................'])
G['FONTCOLOR'] = glyph_text('A', 11, path=LIB + 'LiberationSans-Bold.ttf', dy=-2)
ImageDraw.Draw(G['FONTCOLOR']).rectangle([1, 12, 14, 15], fill=(255, 0, 0, 255))
G['FILLCOLOR'] = art(['................', '.....k..........', '....kwk.........', '...kwwwk........', '..kwwkwwk.......', '.kwwwkwwwk......',
                      'kwwwwkwwwwk.....', '.kwwwwwwwkkk....', '..kwwwwwkkkk....', '...kwwwkkkkk....', '....kwk.kkk.....', '.....k...k......',
                      'yyyyyyyyyyyyyy..', 'yyyyyyyyyyyyyy..', 'yyyyyyyyyyyyyy..', '................'])
G['BORDERS'] = art(['................', '.k.k.k.k.k.k.k..', '................', '.k.....k.....k..', '................', '.k.....k.....k..',
                    '................', '.k.k.k.k.k.k.k..', '................', '.k.....k.....k..', '................', '.k.....k.....k..',
                    '................', '.kkkkkkkkkkkkk..', '................', '................'])
G['SPELL'] = glyph_text('ABC', 8, path=LIB + 'LiberationSans-Bold.ttf', dy=-4, col=(0, 0, 128))
ImageDraw.Draw(G['SPELL']).line([(4, 11), (7, 14), (13, 7)], fill=(0, 128, 0, 255), width=2)
G['PRINTMAIL'] = G['PRINT']
G['CALENDAR'] = art(['................', '.kkkkkkkkkkkkk..', '.krrrrrrrrrrrk..', '.kkkkkkkkkkkkk..', '.kwwwwwwwwwwwk..', '.kwkwkwkwkwkwk..',
                     '.kwwwwwwwwwwwk..', '.kwkwkwkwkwkwk..', '.kwwwwwwwwwwwk..', '.kwkwkwkwkwbbk..', '.kwwwwwwwwwbbk..', '.kwkwkwkwkwkwk..',
                     '.kkkkkkkkkkkkk..', '................', '................', '................'])
G['NEWTASK'] = art(['................', '..kkkkkkkkkk....', '..kwwwwwwwwk....', '..kwGwkkkkwk....', '..kGGwwwwwwk....', '..kwwwwwwwwk....',
                    '..kwGwkkkkwk....', '..kGGwwwwwwk..y.', '..kwwwwwwwwky.y.', '..kwwwkkkkwkyyy.', '..kwwwwwwwwyyyyy', '..kkkkkkkkkkyyy.',
                    '...........y.y.y', '.............y..', '................', '................'])
G['NEWCONTACT'] = art(['................', '..kkkkkkkkkkkk..', '..keeeeeeeeeek..', '..keknkeeeeeek..', '..keknkekkkeek..', '..kenneeeeeeek..',
                       '..keBBBekkkeek..', '..kBBBBBeeeeek..', '..kkkkkkkkkkkk..', '.....k....k.....', '................', '................',
                       '................', '................', '................', '................'])
G['ARROW'] = art(['................', '....k...........', '....kk..........', '....kwk.........', '....kwwk........', '....kwwwk.......',
                   '....kwwwwk......', '....kwwwwwk.....', '....kwwwkkkk....', '....kwkwk.......', '....kk.kwk......', '....k..kwk......',
                   '........kwk.....', '........kk......', '................', '................'])
G['RECT'] = art(['................', '................', '................', '.kkkkkkkkkkkkkk.', '.kccccccccccccck', '.kccccccccccccck',
                 '.kccccccccccccck', '.kccccccccccccck', '.kccccccccccccck', '.kccccccccccccck', '.kkkkkkkkkkkkkk.', '................'])
G['OVAL'] = art(['................', '................', '.....kkkkkk.....', '...kkyyyyyykk...', '..kyyyyyyyyyyk..', '.kyyyyyyyyyyyyk.',
                 '.kyyyyyyyyyyyyk.', '.kyyyyyyyyyyyyk.', '..kyyyyyyyyyyk..', '...kkyyyyyykk...', '.....kkkkkk.....', '................'])
G['LINE'] = art(['................', '..............k.', '.............k..', '............k...', '...........k....', '..........k.....',
                 '.........k......', '........k.......', '.......k........', '......k.........', '.....k..........', '....k...........',
                 '...k............', '..k.............', '................', '................'])
G['TEXTBOX'] = art(['................', '.kkkkkkkkkkkkkk.', '.kwwwwwwwwwwwwk.', '.kwkkkkkkkwwwwk.', '.kwwwwkwwwwwwwk.', '.kwwwwkwwkkkkwk.',
                    '.kwwwwkwwwwwwwk.', '.kwwwwkwwkkkkwk.', '.kwwwwkwwwwwwwk.', '.kwwwwkwwkkkkwk.', '.kwwwwwwwwwwwwk.', '.kkkkkkkkkkkkkk.',
                    '................', '................', '................', '................'])
TB = ['NEW', 'OPEN', 'SAVE', 'PRINT', 'PREVIEW', 'SPELL', 'CUT', 'COPY', 'PASTE', 'UNDO', 'REDO', 'BOLD', 'ITALIC', 'UNDERLINE',
      'ALEFT', 'ACENTER', 'ARIGHT', 'AJUST', 'NUMBERS', 'BULLETS', 'OUTDENT', 'INDENT', 'HELP', 'TABLE', 'SUM', 'FX', 'SORTUP',
      'SORTDOWN', 'CHART', 'CURRENCY', 'PERCENT', 'COMMA', 'DECINC', 'DECDEC', 'MERGE', 'NEWSLIDE', 'SLIDESHOW', 'NEWMAIL', 'REPLY',
      'REPLYALL', 'FORWARD', 'DELETE', 'SEND', 'ADDRESS', 'FIND', 'NEWRECORD', 'DELRECORD', 'FILTER', 'DESIGN', 'DATASHEET',
      'FONTCOLOR', 'FILLCOLOR', 'BORDERS', 'CALENDAR', 'NEWTASK', 'NEWCONTACT', 'ARROW', 'RECT', 'OVAL', 'LINE', 'TEXTBOX']

# ------------------------------------------------------------------ the document fonts
FACES = [('LiberationSans', ['Regular', 'Bold', 'Italic', 'BoldItalic']), ('LiberationSerif', ['Regular', 'Bold', 'Italic', 'BoldItalic']),
         ('LiberationMono', ['Regular', 'Bold', 'Italic', 'BoldItalic'])]
POINTS = [8, 10, 12, 14, 18, 24, 28]

def font_body(spec):
    height, asc, widths, data = spec
    offsets, blob = [], b''
    for ch in range(256):
        offsets.append(len(blob)); blob += data[ch]
    assert len(blob) < 65536
    return struct.pack('<HH', height, asc) + bytes(widths) + struct.pack('<256H', *offsets) + blob

def fonts_file(path):
    """OFONTS.RES: "AOFONT01", the count, then an index (face, points, style, offset, packed and full
       length) and the fonts, each LZSS-packed"""
    entries, blobs = [], []
    for fi, (name, styles) in enumerate(FACES):
        for si, st in enumerate(styles):
            for pt in POINTS:
                px = round(pt * 4 / 3)
                body = font_body(font(LIB + '%s-%s.ttf' % (name, st), px, fixed=(fi == 2)))
                packed = lzss(body)
                entries.append((fi, pt, si, len(packed), len(body))); blobs.append(packed)
    head = b'AOFONT01' + struct.pack('<H', len(entries))
    off = len(head) + len(entries) * 14
    idx = b''
    for (fi, pt, si, plen, flen), b in zip(entries, blobs):
        idx += struct.pack('<BBBBIIH', fi, pt, si, 0, off, plen, flen if flen < 65536 else 65535)
        off += plen
    open(path, 'wb').write(head + idx + b''.join(blobs))
    return off

# ------------------------------------------------------------------ Setup's backdrop
def setup_backdrop():
    W, H = 320, 240
    im = Image.new('RGB', (W, H))
    d = ImageDraw.Draw(im)
    for y in range(H):        # a deep blue going to teal, top to bottom (dithered later into the palette)
        t = y / (H - 1)
        d.line([(0, y), (W, y)], fill=(int(0 + 0 * t), int(20 + 90 * t), int(110 + 40 * t)))
    # the suite's four tiles, faint and large, in the bottom right
    for k, c in enumerate(((50, 100, 220), (40, 160, 70), (250, 140, 30), (170, 40, 110))):
        x, y = 214 + (k % 2) * 50, 134 + (k // 2) * 50
        ov = Image.new('RGB', (46, 46), c)
        im.paste(Image.blend(im.crop((x, y, x + 46, y + 46)), ov, 0.28), (x, y))
    return mkassets.dither(im)

def main():
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    res = bytearray(b'A97RES01')
    for i, name in enumerate(TB):
        res += pic_chunk(5, i, 16, 16, quant(G[name]))
    open(os.path.join(out, 'OFFICE.RES'), 'wb').write(res)
    n = fonts_file(os.path.join(out, 'OFONTS.RES'))
    screen_file(os.path.join(out, 'OSETUPBG.SYS'), setup_backdrop().resize((640, 480), Image.NEAREST), syspal=True)
    if '--preview' in sys.argv:
        p = Image.new('RGB', (len(TB) * 20 + 4, 22), (192, 192, 192))
        for i, name in enumerate(TB): p.paste(G[name], (4 + i * 20, 3), G[name])
        p.resize((p.width * 3, p.height * 3), Image.NEAREST).save(sys.argv[sys.argv.index('--preview') + 1])
    print('OFFICE.RES: %d bytes, OFONTS.RES: %d bytes' % (len(res), n))
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src', 'office', 'tbglyph.h'), 'w') as h:
        h.write('/* tbglyph.h - the toolbar buttons in OFFICE.RES (made by tools/mkoffice.py) */\nenum {\n')
        h.write(''.join('    TB_%s,\n' % n for n in TB) + '    TB_COUNT\n};\n')

if __name__ == '__main__':
    main()
