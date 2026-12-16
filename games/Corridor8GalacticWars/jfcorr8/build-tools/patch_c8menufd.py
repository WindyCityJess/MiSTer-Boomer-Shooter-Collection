"""Corridor 8: the menus drawn in Freedoom's manner (Jess, 2026-12-15: "follow Freedoom's look"; the art is
make_freedoom_menu.py's, from freedoom2.wad). The big font's letters are spaced by their own widths, as Doom's
menu font (they were fixed 13-pixel cells), lines are centered by that width, and the selected line gets one
blinking pointer on its left, as Doom's skull (it had a marker at each end of the title bar). The items and the
screens are unchanged. WindyCityJess, written with AI assistance, 2026-12-15.
Idempotent. usage: patch_c8menufd.py <jfcorr8 tree>"""
import os, sys
root = sys.argv[1]
TAG = 'patch_c8menufd.py'
p = os.path.join(root, 'src', 'corr7men.c')
s = open(p, encoding='latin1', newline='').read()
crlf = '\r\n' in s

def rep(old, new):
    global s
    if crlf: old, new = old.replace('\n', '\r\n'), new.replace('\n', '\r\n')
    assert s.count(old) == 1, '%r x%d' % (old[:70], s.count(old))
    s = s.replace(old, new)

if TAG in s:
    print('corr7men.c already'); sys.exit(0)

# the big font's advance: the letter's own width and a pixel; a space 7 pixels (Doom's menu font)
rep('''     len=strlen(stg);
     for (i=0 ; i < len ; i++) {
          pic=0;
          if (isalpha(stg[i])) {
               pic=graphicLetAPic+(stg[i]-'A');
          }
          else if (isdigit(stg[i])) {
               pic=graphicNum0Pic+(stg[i]-'0');
          }
          else {
               x+=fontXSize[font];
          }
          if (pic != 0) {
               rotatesprite(x<<16,y<<16,fontScale[font],0,pic,shade,0,2+16,
                            0L,0L,xdim-1L,ydim-1L);
               x+=fontXSize[font];
          }
     }
}
''', '''     len=strlen(stg);
     for (i=0 ; i < len ; i++) {
          pic=0;
          if (isalpha(stg[i])) {
               pic=(font == FONT_BIGFONT ? MEN_FDLETPIC : graphicLetAPic)+(toupper(stg[i])-'A');
          }
          else if (isdigit(stg[i])) {
               pic=(font == FONT_BIGFONT ? MEN_FDNUMPIC : graphicNum0Pic)+(stg[i]-'0');
          }
          else {
               x+=MEN_advance(0,font);
          }
          if (pic != 0) {
               rotatesprite(x<<16,y<<16,fontScale[font],0,pic,shade,0,2+16,
                            0L,0L,xdim-1L,ydim-1L);
               x+=MEN_advance(pic,font);
          }
     }
}

// the width of a text in a font: the big font's letters by their widths (''' + TAG + ''')
int
MEN_textWidth(char *stg,int font)
{
     int  w=0,pic;

     if (font != FONT_BIGFONT) {
          return(strlen(stg)*fontXSize[font]);
     }
     for ( ; *stg ; stg++) {
          pic=0;
          if (isalpha(*stg)) {
               pic=MEN_FDLETPIC+(toupper(*stg)-'A');
          }
          else if (isdigit(*stg)) {
               pic=MEN_FDNUMPIC+(*stg-'0');
          }
          w+=MEN_advance(pic,font);
     }
     return(w);
}
''')
# MEN_advance, before MEN_printext
rep('''void
MEN_printext(int x,int y,int shade,char *stg,int font)
{''', '''// Freedoom's menu font: tiles 132..157 (A-Z) and 158..167 (0-9), make_freedoom_menu.py ('''+TAG+''', 2026-12-16);
// the game's own letters (graphicLetAPic) stay for the status bar and the report
#define MEN_FDLETPIC 132
#define MEN_FDNUMPIC 158

// a letter's advance (''' + TAG + '''): Freedoom's big font spaces by each letter's width, a space 7
// pixels; the other fonts keep their cells
static int
MEN_advance(int pic,int font)
{
     if (font != FONT_BIGFONT) {
          return(fontXSize[font]);
     }
     if (pic == 0) {
          return((7*fontScale[font])>>16);
     }
     return(((tilesizx[pic]+1)*fontScale[font])>>16);
}

int MEN_textWidth(char *stg,int font);

void
MEN_printext(int x,int y,int shade,char *stg,int font)
{''')
# centered lines and the title by their real width
rep('''     MEN_printext((320L>>1)-((strlen(hdr)*fontXSize[FONT_BIGFONT])>>1),''',
    '''     MEN_printext((320L>>1)-(MEN_textWidth(hdr,FONT_BIGFONT)>>1),''')
rep('''                    len=strlen(ptr);
                    x=(320L>>1)-((len*fontXSize[men[i]->font])>>1);''',
    '''                    x=(320L>>1)-(MEN_textWidth(ptr,men[i]->font)>>1);''')
rep('''                    len=strlen(ptr);
                    x=320L-(len*fontXSize[men[i]->font]);''',
    '''                    x=320L-MEN_textWidth(ptr,men[i]->font);''')
rep('''                    x=(320L>>1)+len-(fontXSize[men[i]->font]*strlen(ptr))''',
    '''                    x=(320L>>1)+len-MEN_textWidth(ptr,men[i]->font)''')
# one pointer, left of the line (Doom's skull), instead of a marker at each end of the title bar
rep('''     default:
          x=(320L>>1)-(tilesizx[menuTitleBarPic]>>1);
          x2=(320L>>1)+(tilesizx[menuTitleBarPic]>>1);
          break;
     }''', '''     default:                      // left of the line, as Doom's skull (''' + TAG + ''')
          x=men[n]->column-(tilesizx[menuMarkerBegPic]>>1)-4;
          break;
     }''')
open(p, 'w', encoding='latin1', newline='').write(s)
print('corr7men.c patched')
