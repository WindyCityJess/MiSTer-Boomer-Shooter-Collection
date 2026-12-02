"""Rock'n Shaolin on the MiSTer (2026-12-01): the engine loads a second ART file at a tile
offset. The game has two tile sets with overlapping numbers (L1ART000.DAT for the levels,
L0ART000.DAT for the hub map and the intro, 4096 tiles each at most), and the Java port
reloaded all tiles when it moved between them; here both are loaded once, the hub's at
HUBBASE (4608), and the hub map's tile numbers are shifted when it is loaded. loadtile()
reads the extra file's tiles from it: tilefilenum 200 marks them.
usage: patch_lspart.py <jfbuild>   (idempotent)"""
import os, sys

root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', errors='replace', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    n = 0
    for old, new in pairs:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        if new in s:
            continue
        assert s.count(old) == 1, f'{rel}: {old[:60]!r} x{s.count(old)}'
        s = s.replace(old, new); n += 1
    if n:
        open(p, 'w', encoding='utf-8', newline='').write(s)
    print(rel, 'patched' if n else 'already')

edit('src/engine.c', [
    ('''static char artfilename[20];
static int numtilefiles, artfil = -1, artfilnum, artfilplc;
''', '''static char artfilename[20];
static int numtilefiles, artfil = -1, artfilnum, artfilplc;
// MiSTer (Rock'n Shaolin, 2026-12-01): a second ART file at a tile offset, see loadpicsextra()
static char artfilename2[BMAX_PATH];
#define ARTFILNUM2 200
'''),
    ('''		artfilename[7] = (i%10)+48;
		artfilename[6] = ((i/10)%10)+48;
		artfilename[5] = ((i/100)%10)+48;
		artfil = kopen4load(artfilename,0);
		faketimerhandler();
	}

	if (cachedebug) buildprintf("Tile:%d\\n",tilenume);
''', '''		if (i == ARTFILNUM2) {
			artfil = kopen4load(artfilename2,0);
		} else {
			artfilename[7] = (i%10)+48;
			artfilename[6] = ((i/10)%10)+48;
			artfilename[5] = ((i/100)%10)+48;
			artfil = kopen4load(artfilename,0);
		}
		faketimerhandler();
	}

	if (cachedebug) buildprintf("Tile:%d\\n",tilenume);
'''),
    ('''	artfil = -1;
	artfilnum = -1;
	artfilplc = 0L;

	return(0);
}
''', '''	artfil = -1;
	artfilnum = -1;
	artfilplc = 0L;

	return(0);
}

// MiSTer (Rock'n Shaolin, 2026-12-01): the tiles of a second ART file, after loadpics(), at
// tile tilebase and up (the file's own numbering is ignored). They share the cache loadpics()
// made; a tile already defined at that number is replaced.
int loadpicsextra(char *filename, int tilebase)
{
	int fil, i, j, offscount, localtilestart, localtileend, dasiz, ver, num;

	Bstrncpy(artfilename2, filename, sizeof artfilename2 - 1);
	if ((fil = kopen4load(artfilename2,0)) == -1) return(-1);
	kread(fil,&ver,4); ver = B_LITTLE32(ver);
	if (ver != 1) { kclose(fil); return(-1); }
	kread(fil,&num,4);            num            = B_LITTLE32(num);
	kread(fil,&localtilestart,4); localtilestart = B_LITTLE32(localtilestart);
	kread(fil,&localtileend,4);   localtileend   = B_LITTLE32(localtileend);
	num = localtileend-localtilestart+1;
	if (num <= 0 || tilebase < 0 || tilebase+num > MAXTILES) { kclose(fil); return(-1); }
	kread(fil,&tilesizx[tilebase],num<<1);
	kread(fil,&tilesizy[tilebase],num<<1);
	kread(fil,&picanm[tilebase],num<<2);
	offscount = 4+4+4+4+(num<<3);
	for (i=tilebase; i<tilebase+num; i++) {
		tilesizx[i] = B_LITTLE16(tilesizx[i]);
		tilesizy[i] = B_LITTLE16(tilesizy[i]);
		picanm[i]   = B_LITTLE32(picanm[i]);
		tilefilenum[i] = ARTFILNUM2;
		tilefileoffs[i] = offscount;
		dasiz = (int)(tilesizx[i]*tilesizy[i]);
		offscount += dasiz;
		artsize += ((dasiz+15)&0xfffffff0);
		waloff[i] = 0;
		j = 15;
		while ((j > 1) && (pow2long[j] > tilesizx[i])) j--;
		picsiz[i] = ((unsigned char)j);
		j = 15;
		while ((j > 1) && (pow2long[j] > tilesizy[i])) j--;
		picsiz[i] += ((unsigned char)(j<<4));
	}
	kclose(fil);
	buildprintf("loadpicsextra(): %d tiles of %s at %d\\n", num, artfilename2, tilebase);
	return(0);
}
'''),
])
edit('include/build.h', [
    ('''int   loadpics(char *filename, int askedsize);
''', '''int   loadpics(char *filename, int askedsize);
int   loadpicsextra(char *filename, int tilebase);   // MiSTer: a second ART file at a tile offset
'''),
])
