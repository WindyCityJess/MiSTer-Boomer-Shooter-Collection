"""TekWar on the MiSTer: the game's CD music player, as the manual has it ("CD Music Controls": Alt-P play, Alt-S stop,
Alt-R reset, Alt-F advance track, Alt-B reverse track). The DOS game played the disc's Red Book tracks 2..5; jftekwar
left the Alt hot keys commented out and its CD routines empty. This brings them back with the tracks as Ogg Vorbis
files in the game's folder, music/track02.ogg .. music/track05.ogg (made from the disc image: Home/scripts/
cdda_extract.py, then ffmpeg; game data, never in the repository), played looped through jfaudiolib's Vorbis voice.
While a CD track plays the game's own MIDI songs stay quiet; Alt-S lets them come back at the next song change.
The CMakeLists.txt next to this file builds jfaudiolib's vorbis.c with HAVE_VORBIS and links libvorbisfile.
WindyCityJess, written with AI assistance, 2026-12-17. Idempotent. usage: patch_tekcdmusic.py <jftekwar tree>"""
import os, sys
TAG = 'patch_tekcdmusic.py'
SRC = os.path.join(sys.argv[1], 'src')

PLAYER = r'''// TekWar's CD music player on the MiSTer (patch_tekcdmusic.py, 2026-12-17): the manual's Alt-P/S/R/F/B keys,
// the disc's Red Book tracks 2..5 as music/trackNN.ogg in the game's folder, looped through jfaudiolib.
#include <stdio.h>
#include <stdlib.h>
#include "build.h"
#include "cache1d.h"
#include "fx_man.h"
#include "music.h"

#define CD_FIRST 2
#define CD_LAST  5

static char *cdbuf;
static int cdlen, cdvoice = -1, cdtrack = CD_FIRST;

int mister_cd_playing(void)
{
     return cdvoice >= 0 && FX_SoundActive(cdvoice);
}

static void cd_release(void)
{
     if (cdvoice >= 0) {
          FX_StopSound(cdvoice);
          cdvoice = -1;
     }
     free(cdbuf);
     cdbuf = NULL;
     cdlen = 0;
}

static int cd_load(int track)
{
     char path[32];
     int fh;
     snprintf(path, sizeof(path), "music/track%02d.ogg", track);
     if ((fh = kopen4load(path, 0)) < 0) {
          buildprintf("CD music: %s not found\n", path);
          return 0;
     }
     cdlen = kfilelength(fh);
     cdbuf = (char *)malloc(cdlen);
     if (!cdbuf || kread(fh, cdbuf, cdlen) != cdlen) {
          kclose(fh);
          free(cdbuf);
          cdbuf = NULL;
          cdlen = 0;
          return 0;
     }
     kclose(fh);
     return 1;
}

void cd_play(void)
{
     extern int songplaying;
     cd_release();
     if (!cd_load(cdtrack))
          return;
     MUSIC_StopSong();   // the CD instead of the MIDI song
     songplaying = -1;
     cdvoice = FX_PlayLoopedAuto(cdbuf, cdlen, 0, 0, 0, 255, 255, 255, 1, 0);
     if (cdvoice < 0) {
          buildprintf("CD music: track %d did not start (%s)\n", cdtrack, FX_ErrorString(FX_Error));
          cd_release();
     } else
          buildprintf("CD music: track %d\n", cdtrack);
}

// The CD music in place of the MIDI songs (Jess, 2026-12-17: "have the CD music replace the MIDI track queues",
// "the manual switching seems annoying"): the menus' song is track 2, a mission's track 3 + mission % 3; a track
// that already plays goes on. 1: the CD plays, the MIDI song is skipped; 0: no such file, the MIDI song as before.
int mister_cd_auto(int track)
{
     char path[32];
     int fh;
     if (track == cdtrack && mister_cd_playing())
          return 1;
     snprintf(path, sizeof(path), "music/track%02d.ogg", track);
     if ((fh = kopen4load(path, 0)) < 0)
          return 0;
     kclose(fh);
     cdtrack = track;
     cd_play();
     return mister_cd_playing();
}

void cd_stopplay(void)
{
     cd_release();
}

void cd_resetdisc(void)
{
     cd_release();
     cdtrack = CD_FIRST;
}

void cd_advancetrack(void)
{
     int was = mister_cd_playing();
     cdtrack = cdtrack >= CD_LAST ? CD_FIRST : cdtrack + 1;
     if (was)
          cd_play();
}

void cd_retardtrack(void)
{
     int was = mister_cd_playing();
     cdtrack = cdtrack <= CD_FIRST ? CD_LAST : cdtrack - 1;
     if (was)
          cd_play();
}
'''

p = os.path.join(SRC, 'mister_cdmusic.c')
if not os.path.exists(p) or open(p, encoding='utf-8').read() != PLAYER:
    open(p, 'w', encoding='utf-8', newline='\n').write(PLAYER)
    print('mister_cdmusic.c written')
else:
    print('mister_cdmusic.c already')

def patch(rel, edits):
    q = os.path.join(SRC, rel)
    s = open(q, encoding='latin1', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    n = 0
    for old, new, done in edits:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        if done in s:
            continue
        assert s.count(old) == 1, (rel, old[:50], s.count(old))
        s = s.replace(old, new)
        n += 1
    if n:
        open(q, 'w', encoding='latin1', newline='').write(s)
    print(rel, 'patched' if n else 'already')

# the manual's Alt hot keys, which jftekwar had commented out
patch('tekmsc.c', [
    ('     // alt hot keys - non mappable\n     /*\n     if( (keystatus[56] != 0) && (keystatus[25] != 0) ) {\n',
     '     // alt hot keys - non mappable; the CD music keys again, as the manual has them (' + TAG + ')\n'
     '     {\n          extern void cd_play(void), cd_resetdisc(void), cd_stopplay(void), cd_advancetrack(void), cd_retardtrack(void);\n'
     '     if( (keystatus[56] != 0) && (keystatus[25] != 0) ) {\n',
     'the CD music keys again, as the manual has them'),
    ('          cd_retardtrack();\n     }\n     */\n',
     '          cd_retardtrack();\n     }\n     }\n',
     '          cd_retardtrack();\n     }\n     }\n')])

# the CD tracks take the place of the MIDI songs by themselves (menus: track 2; mission n: track 3 + n % 3)
patch('teksnd.c', [
    ('menusong(int insubway)\n{\n     int i,index;\n\n',
     'menusong(int insubway)\n{\n     int i,index;\n\n'
     '     {    extern int mister_cd_auto(int track);\n'
     '          if( mister_cd_auto(2) ) {   // the CD\'s menu track in place of the MIDI song (' + TAG + ')\n               return;\n          }\n     }\n',
     'the CD\'s menu track in place of the MIDI song'),
    ('startmusic(int level)\n{\n     int       i,index;\n\n',
     'startmusic(int level)\n{\n     int       i,index;\n\n'
     '     {    extern int mister_cd_auto(int track);\n'
     '          if( level >= 0 && mister_cd_auto(3 + level % 3) ) {   // a CD track for the mission in place of the MIDI songs (' + TAG + ')\n               return;\n          }\n     }\n',
     'a CD track for the mission in place of the MIDI songs')])

# no MIDI song over a CD track
patch('teksnd.c', [
    ('     if( !musicstarted || (toggles[TOGGLE_MUSIC] == 0) ) {\n          return(0);\n     }\n',
     '     {    extern int mister_cd_playing(void);\n'
     '          if( mister_cd_playing() ) {   // a CD track plays instead (' + TAG + ')\n               return(0);\n          }\n     }\n'
     '     if( !musicstarted || (toggles[TOGGLE_MUSIC] == 0) ) {\n          return(0);\n     }\n',
     'a CD track plays instead')])
