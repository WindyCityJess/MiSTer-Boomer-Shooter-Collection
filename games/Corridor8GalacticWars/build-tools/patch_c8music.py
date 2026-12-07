"""Corridor 8 on the MiSTer (2026-11-24): music. The prototype had none (its HMI MIDI calls never got
written: the Sound Options' Music Volume was #if 0 in the port). Standard MIDI files in the set's
music/ folder (Freedoom's Phase 2 tracks, build-tools/c8_audio.py) play through the engine's music
driver (jfaudiolib, the FM synth on the MiSTer): title.mid in the menus, levelNN.mid in mission NN.
The Music Volume slider (0..16) works again. usage: patch_c8music.py <jfcorr8 tree>   (idempotent)"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', errors='replace', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    n = 0
    for old, new in pairs:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        if new in s: continue
        assert s.count(old) == 1, f'{rel}: {old[:60]!r} x{s.count(old)}'
        s = s.replace(old, new); n += 1
    if n: open(p, 'w', encoding='utf-8', newline='').write(s)
    print(rel, 'patched' if n else 'already')

MUSIC = '''
// MiSTer (2026-11-24): music. The prototype had none; standard MIDI files in music/ (Freedoom's
// Phase 2 tracks, build-tools/c8_audio.py) through the engine's music driver: title.mid in the
// menus, levelNN.mid in mission NN. The game's Music Volume slider is 0..16.
static int c8_music_up, c8_music_vol = 12;
static char *c8_music_data;
static char c8_music_now[32];
static void c8_music_apply(void) { MUSIC_SetVolume(c8_music_vol <= 0 ? 0 : (c8_music_vol << 4) - 1); }
int c8_music_getvolume(void) { return c8_music_vol; }
void c8_music_setvolume(int v) { c8_music_vol = v < 0 ? 0 : v > 16 ? 16 : v; if (c8_music_up > 0) c8_music_apply(); }
void c8_music_stop(void) { if (c8_music_up > 0) { MUSIC_StopSong(); c8_music_now[0] = 0; } }
void c8_music_play(const char *name) {
    char path[64];
    int fh, len;
    if (!c8_music_up) {
        if (MUSIC_Init(ASS_AutoDetect, "") != MUSIC_Ok) {
            buildprintf("c8 music: MUSIC_Init: %s\\n", MUSIC_ErrorString(MUSIC_ErrorCode));
            c8_music_up = -1;
        } else {
            c8_music_up = 1;
            c8_music_apply();
        }
    }
    if (c8_music_up < 0 || strcmp(name, c8_music_now) == 0) return;
    c8_music_stop();
    if (c8_music_data) { free(c8_music_data); c8_music_data = NULL; }
    snprintf(path, sizeof path, "music/%s.mid", name);
    fh = kopen4load(path, 0);
    if (fh < 0) { buildprintf("c8 music: %s not found\\n", path); return; }
    len = kfilelength(fh);
    c8_music_data = (char *)malloc(len);
    kread(fh, c8_music_data, len);
    kclose(fh);
    if (MUSIC_PlaySong(c8_music_data, len, 1) != MUSIC_Ok) {
        buildprintf("c8 music: %s: %s\\n", path, MUSIC_ErrorString(MUSIC_ErrorCode));
        return;
    }
    strncpy(c8_music_now, name, sizeof c8_music_now - 1);
    buildprintf("c8 music: %s\\n", path);
}
void c8_music_level(int mapNumber) {
    char nm[16];
    snprintf(nm, sizeof nm, "level%02d", mapNumber);
    c8_music_play(nm);
}

int c8_setgamemode(void) {'''

edit('src/c8port.c', [
    ('#include "mister_port.h"\n', '#include "mister_port.h"\n#include "music.h"\n#include "cache1d.h"\n#include "baselayer.h"\n#include <stdlib.h>\n#include <string.h>\n'),
    ('\nint c8_setgamemode(void) {', MUSIC),
])
edit('src/c8port.h', [
    ('void c8_nextpage(void);     // every frame flip pumps the engine\'s events (the DOS game had interrupts)\n',
     'void c8_nextpage(void);     // every frame flip pumps the engine\'s events (the DOS game had interrupts)\n'
     'void c8_music_play(const char *name);   // music/<name>.mid, looped (MiSTer: the prototype had no music)\n'
     'void c8_music_level(int mapNumber);     // music/levelNN.mid\n'
     'void c8_music_stop(void);\n'
     'int c8_music_getvolume(void);           // the Sound Options slider, 0..16\n'
     'void c8_music_setvolume(int v);\n'),
])
# the game modules see c8port.h through icorp.h (port_c8.py); make sure
icorp = open(os.path.join(root, 'src/icorp.h'), encoding='utf-8', errors='replace').read()
assert 'c8port.h' in icorp, 'icorp.h does not include c8port.h'
edit('src/corr7gam.c', [
    ('     gameInitializedFlag=1;\n     inGameFlag=1;\n     ENG_setupVideo();\n',
     '     gameInitializedFlag=1;\n     inGameFlag=1;\n     ENG_setupVideo();\n     c8_music_play("title");   // MiSTer: menu music\n'),
    ('               GAM_gameLoop();\n               inGameState=INGAME_MAINMENU;\n',
     '               GAM_gameLoop();\n               c8_music_play("title");   // MiSTer: back to the menus\n               inGameState=INGAME_MAINMENU;\n'),
    ('     EFF_resetDamageClock();\n     GAM_loadTextures();\n',
     '     EFF_resetDamageClock();\n     c8_music_level(mapNumber);   // MiSTer: the mission\'s music\n     GAM_loadTextures();\n'),
])
edit('src/corr7men.c', [
    ('#if 0\n          soundNames[SMENU_MUSICVOL]->misc1=SND_getMusicVolume();\n#endif\n',
     '          soundNames[SMENU_MUSICVOL]->misc1=c8_music_getvolume();   // MiSTer: the port\'s music\n'),
    ('#if 0\n                    SND_setMusicVolume(soundNames[curSound]->misc1);\n#endif\n',
     '                    c8_music_setvolume(soundNames[curSound]->misc1);   // MiSTer: the port\'s music\n'),
])
