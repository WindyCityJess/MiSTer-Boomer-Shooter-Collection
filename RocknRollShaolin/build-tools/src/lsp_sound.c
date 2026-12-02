// Rock'n Shaolin on the MiSTer: sound (Sounds.java) through jfaudiolib: the 100 VOC effects of
// LVART000.DAT (files 3..102), the 17 MIDI songs (files 103..119) through the engine's music
// driver, the FM chip of the core on the MiSTer. (WindyCityJess, written with AI assistance)
#include "lsp.h"
#include "sndcards.h"
#include "fx_man.h"
#include "music.h"
#include <stdlib.h>
#include <string.h>

#define NUMSOUNDS 100
#define NUMSONGS 17
#define MAXVOICES 16

int currSong = -1;
static int fxup, musicup;
static struct { int handle, spr; } active[MAXVOICES];
static void *songdata[NUMSONGS];
static int songlen[NUMSONGS];
int cfg_soundvolume = 255, cfg_musicvolume = 192;

static void callback(unsigned int num)
{
    if (num < MAXVOICES) { active[num].handle = -1; active[num].spr = -1; }
}

int lsp_sound_init(void)
{
    int channels = 2, bits = 16, rate = 44100, err, i;

    for (i = 0; i < MAXVOICES; i++) { active[i].handle = -1; active[i].spr = -1; }
    err = FX_Init(ASS_AutoDetect, MAXVOICES, &channels, &bits, &rate, NULL);
    if (err != FX_Ok) {
        buildprintf("lsp: FX_Init: %s\n", FX_ErrorString(err));
    } else {
        fxup = 1;
        FX_SetVolume(cfg_soundvolume);
        FX_SetCallBack(callback);
        buildprintf("lsp: sound %d Hz, %d channels, %d bits (%s)\n", rate, channels, bits, FX_GetCurrentDriverName());
    }
    err = MUSIC_Init(ASS_AutoDetect, "");
    if (err != MUSIC_Ok) {
        buildprintf("lsp: MUSIC_Init: %s\n", MUSIC_ErrorString(err));
    } else {
        musicup = 1;
        MUSIC_SetVolume(cfg_musicvolume);
        buildprintf("lsp: music through %s\n", MUSIC_GetCurrentDriverName());
    }
    return fxup ? 0 : -1;
}

void lsp_sound_shutdown(void)
{
    if (musicup) { MUSIC_StopSong(); MUSIC_Shutdown(); musicup = 0; }
    if (fxup) { FX_StopAllSounds(); FX_Shutdown(); fxup = 0; }
}

static int calcvolume(int spr)
{
    int dist = lsp_klabs(gPlayer[screenpeek].x - sprite[spr].x) + lsp_klabs(gPlayer[screenpeek].y - sprite[spr].y);
    int vol = 65536 - (dist << 2);
    if (vol < 0) vol = 0;
    if (dist < 1500) vol = 65536;
    return lsp_clamp((int)((vol / 65536.0f) * 255), 0, 255);
}

static int calcangle(int spr)
{
    int a = getangle(sprite[spr].x - gPlayer[screenpeek].x, sprite[spr].y - gPlayer[screenpeek].y);
    return ((a - (int)gPlayer[screenpeek].ang + 2048) >> 6) & 31;
}

static int slot(void)
{
    int i;
    for (i = 0; i < MAXVOICES; i++) if (active[i].handle < 0) return i;
    return -1;
}

void playsound(int num)
{
    unsigned char *data;
    int len, s, h;

    if (!fxup || num < 0 || num >= NUMSOUNDS) return;
    data = lsp_resfile(num + 3, &len);
    if (!data) return;
    if ((s = slot()) < 0) return;
    h = FX_PlayVOC((char *)data, len, 0, 255, 255, 255, 256, s);
    if (h > 0) { active[s].handle = h; active[s].spr = -1; }
}

void playsoundat(int num, int spr)
{
    unsigned char *data;
    int len, s, h, vol;

    if (!fxup || num < 0 || num >= NUMSOUNDS || spr < 0 || spr >= MAXSPRITES) return;
    vol = calcvolume(spr);
    if (vol == 0) return;
    data = lsp_resfile(num + 3, &len);
    if (!data) return;
    if ((s = slot()) < 0) return;
    h = FX_PlayVOC3D((char *)data, len, 0, calcangle(spr), 255 - vol, vol, s);
    if (h > 0) { active[s].handle = h; active[s].spr = spr; }
}

void stopallsounds(void)
{
    int i;
    if (!fxup) return;
    FX_StopAllSounds();
    for (i = 0; i < MAXVOICES; i++) { active[i].handle = -1; active[i].spr = -1; }
}

void updatesounds(void)
{
    int i;
    if (!fxup) return;
    for (i = 0; i < MAXVOICES; i++) {
        if (active[i].handle < 0) continue;
        if (!FX_SoundActive(active[i].handle)) { active[i].handle = -1; active[i].spr = -1; continue; }
        if (active[i].spr >= 0) {
            int vol = calcvolume(active[i].spr);
            FX_Pan3D(active[i].handle, calcangle(active[i].spr), 255 - vol);
        }
    }
}

void stopmusic(void)
{
    if (musicup) MUSIC_StopSong();
    currSong = -1;
}

void startmusic(int num)
{
    unsigned char *data;
    int len;

    if (!musicup || num < 0 || num >= NUMSONGS) return;
    if (currSong == num && MUSIC_SongPlaying()) return;
    if (!songdata[num]) {
        data = lsp_resfile(num + 103, &len);
        if (!data) return;
        songdata[num] = malloc(len);
        if (!songdata[num]) return;
        memcpy(songdata[num], data, len);
        songlen[num] = len;
    }
    stopmusic();
    if (MUSIC_PlaySong(songdata[num], songlen[num], MUSIC_LoopSong) == MUSIC_Ok) {
        currSong = num;
        buildprintf("lsp: song %d\n", num);
    }
}

void lsp_music_pause(int pause)
{
    if (!musicup) return;
    if (pause) { MUSIC_Pause(); if (fxup) FX_StopAllSounds(); }
    else MUSIC_Continue();
}
