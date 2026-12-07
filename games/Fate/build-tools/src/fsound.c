// Fate on the MiSTer: the sound. The demo's SOUNDS archive (load_sound_archive 0x34956: a
// 4 KB index at the end of the file, 164 entries of offset, length and a flag, the samples
// unsigned 8-bit mono at 11025 Hz) played through SDL2_mixer in sixteen channels with the
// demo's volume by distance (audio_volume: 32767 minus twice the squared root-distance) and
// pan by angle (audio_pan). The music: the CD tracks of the demo are the MP3s of Music/
// (play_cd_track). (WindyCityJess, written with AI assistance)

#include "fate.h"
#include "SDL.h"
#include "SDL_mixer.h"

#define NUMSOUNDS 164
#define NUMCHANNELS 16

typedef struct { int offset, length, flag; } soundindex_t;
static soundindex_t gIndex[NUMSOUNDS];
static Mix_Chunk *gChunks[NUMSOUNDS];
static int gSoundFile = -1;
static int gAudioUp;
static int gChannelSound[NUMCHANNELS], gChannelX[NUMCHANNELS], gChannelY[NUMCHANNELS], gChannelFlags[NUMCHANNELS];
static Mix_Music *gMusic;
static int gMusicTrack = -1;
// the Sound Options menu (run_audio_menu: get/set_audio_level_a and _flag_a): the effects'
// volume 0..15 and the effects on or off (fmenu.c; 2026-12-07). The demo's default level is 8 of
// its HMI scale; the port keeps the loudness it had, the top of the slider.
static int gFxLevel = 15, gFxOn = 1;
int sound_fx_level(void) { return gFxLevel; }
int sound_fx_on(void) { return gFxOn; }
void sound_set_fx(int on, int level)
{
    gFxOn = on ? 1 : 0;
    gFxLevel = level < 0 ? 0 : level > 15 ? 15 : level;
    if (gAudioUp && !gFxOn) Mix_HaltChannel(-1);
}
static int fx_scale(int vol) { return vol * gFxLevel / 15; }

void sound_init(void)
{
    unsigned char idx[4096];
    int i, size;
    gSoundFile = kopen4load("SOUNDS", 0);
    if (gSoundFile < 0) { buildprintf("fate: SOUNDS not found, no sound\n"); return; }
    size = kfilelength(gSoundFile);
    klseek(gSoundFile, size - 4096, SEEK_SET);
    if (kread(gSoundFile, idx, 4096) != 4096) { buildprintf("fate: SOUNDS index unreadable\n"); return; }
    for (i = 0; i < NUMSOUNDS; i++) {
        const unsigned char *e = idx + i * 12;
        gIndex[i].offset = (int)(e[0] | (e[1] << 8) | (e[2] << 16) | (e[3] << 24)) << 12;
        gIndex[i].length = e[4] | (e[5] << 8);
        gIndex[i].flag = e[8] | (e[9] << 8);
    }
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) < 0 || Mix_OpenAudio(22050, AUDIO_S16SYS, 2, 1024) < 0) {
        buildprintf("fate: no audio: %s\n", SDL_GetError());
        return;
    }
    Mix_AllocateChannels(NUMCHANNELS);
    for (i = 0; i < NUMCHANNELS; i++) gChannelSound[i] = -1;
    gAudioUp = 1;
    buildprintf("fate: sound up, %d samples\n", NUMSOUNDS);
}

void sound_shutdown(void)
{
    int i;
    if (!gAudioUp) return;
    Mix_HaltChannel(-1);
    if (gMusic) { Mix_FreeMusic(gMusic); gMusic = NULL; }
    for (i = 0; i < NUMSOUNDS; i++) if (gChunks[i]) { Mix_FreeChunk(gChunks[i]); gChunks[i] = NULL; }
    Mix_CloseAudio();
    gAudioUp = 0;
}

static Mix_Chunk *load_chunk(int num)
{
    unsigned char *raw;
    SDL_AudioCVT cvt;
    Mix_Chunk *c;
    int len = gIndex[num].length;
    if (gChunks[num]) return gChunks[num];
    if (len <= 0) return NULL;
    raw = (unsigned char *)malloc(len);
    klseek(gSoundFile, gIndex[num].offset, SEEK_SET);
    if (kread(gSoundFile, raw, len) != len) { free(raw); return NULL; }
    if (SDL_BuildAudioCVT(&cvt, AUDIO_U8, 1, 11025, AUDIO_S16SYS, 2, 22050) < 0) { free(raw); return NULL; }
    cvt.len = len;
    cvt.buf = (Uint8 *)malloc(len * cvt.len_mult);
    memcpy(cvt.buf, raw, len);
    free(raw);
    SDL_ConvertAudio(&cvt);
    c = Mix_QuickLoad_RAW(cvt.buf, cvt.len_cvt);
    gChunks[num] = c;
    return c;
}

// audio_volume: each axis distance square-rooted, the sum of squares doubled, off 32767
static int sound_volume(int x, int y)
{
    int dx = ksqrt(klabs(gPlayer[gListener].x - x)), dy = ksqrt(klabs(gPlayer[gListener].y - y));
    unsigned int d = (dx * dx + dy * dy) * 2;
    if (d > 32767) d = 32767;
    return 32767 - (int)d;
}
// audio_pan: the angle to the source against the listener's, 0..65535 left to right
static int sound_pan(int x, int y)
{
    int a = (getangle(x - gPlayer[gListener].x, y - gPlayer[gListener].y) - gPlayer[gListener].ang) & 2047;
    int v;
    if (a <= 1024) {
        if (a < 512) v = 32768 + a * 64;
        else v = 32768 + (1024 - a) * 64;
        v = 65535 - v;   // the right side
        v = 65535 - v;
        if (a >= 512) v = 32768 - (1024 - a) * 64 + 32768;
    } else if (a <= 1536) v = (a - 1024) * 64;
    else v = (2048 - a) * 64 + 32768;
    if (v > 65535) v = 65535;
    if (v < 0) v = 0;
    return v;
}
static void apply_channel(int ch)
{
    int vol, pan;
    if (gChannelFlags[ch] & 0x10) { Mix_Volume(ch, 0); return; }
    if (gChannelX[ch] == 0 && gChannelY[ch] == 0) { Mix_Volume(ch, fx_scale(MIX_MAX_VOLUME)); Mix_SetPanning(ch, 255, 255); return; }
    vol = (gChannelFlags[ch] & 4) ? 0x6fff : sound_volume(gChannelX[ch], gChannelY[ch]);
    pan = sound_pan(gChannelX[ch], gChannelY[ch]);
    Mix_Volume(ch, fx_scale(vol * MIX_MAX_VOLUME / 32767));
    Mix_SetPanning(ch, (Uint8)(255 - (pan >> 8) / 2), (Uint8)(127 + (pan >> 8) / 2));
}

// play_sound(num, x, y, flags): flags bit 2 = not again while playing, bit 0 = loop, bits 3/4
// = silent until positioned; x = y = 0 is at full volume on both sides
int play_sound(int num, int x, int y, int flags)
{
    int ch, i;
    Mix_Chunk *c;
    if (!gAudioUp || !gFxOn || num < 0 || num >= NUMSOUNDS) return -1;
    if (flags & 4)
        for (i = 0; i < NUMCHANNELS; i++)
            if (gChannelSound[i] == num && Mix_Playing(i)) return -1;
    c = load_chunk(num);
    if (!c) return -1;
    ch = Mix_PlayChannel(-1, c, (flags & 1) ? -1 : 0);
    if (ch < 0) return -1;
    gChannelSound[ch] = num; gChannelX[ch] = x; gChannelY[ch] = y; gChannelFlags[ch] = flags;
    apply_channel(ch);
    return ch;
}

// play_positioned_sound(num, pitch, volume, pos, flag): the positioned variant (0x34f76)
int play_positioned_sound(int num, int pitch, int vol, const int *pos, int flag)
{
    (void)pitch; (void)vol; (void)flag;
    // the sound numbers of this variant are the sample's index in the DOS "sound slots"
    // table of the game: the positioned calls pass small numbers through a table the port
    // does not have; they map onto the archive directly
    return play_sound(num & 0xff, pos ? pos[0] : 0, pos ? pos[1] : 0, 0);
}

// a new game, a loaded one: the sounds of the game before stop
void sound_stop_all(void)
{
    int i;
    if (!gAudioUp) return;
    Mix_HaltChannel(-1);
    for (i = 0; i < NUMCHANNELS; i++) gChannelSound[i] = -1;
}

void stop_sound(int ch)
{
    if (!gAudioUp || ch < 0 || ch >= NUMCHANNELS) return;
    Mix_HaltChannel(ch);
    gChannelSound[ch] = -1;
}

// loop_finish: the positioned channels follow the listener every ten ticks
void update_audio(void)
{
    static int last;
    int ch;
    if (totalclock < last) last = totalclock;   // a loaded game's clock is its own
    if (!gAudioUp || totalclock - last < 10) return;
    last = totalclock;
    for (ch = 0; ch < NUMCHANNELS; ch++) {
        if (gChannelSound[ch] < 0) continue;
        if (!Mix_Playing(ch)) { gChannelSound[ch] = -1; continue; }
        if (gChannelX[ch] || gChannelY[ch]) apply_channel(ch);
    }
}

// the music: Music/Fate - N - *.mp3 for the demo's CD track N (the title screen is 1)
void music_play_track(int track)
{
    char name[128];
    static const char *const kNames[7] = { NULL, "Fate - 1 - Title - Captain O'Kane.mp3", "Fate - 2 - Town 1 - The Clergy's Lamentation.mp3",
        "Fate - 3 - Dungeon 1.mp3", "Fate - 4 - Dungeon 2.mp3", "Fate - 5 - Dungeon 3.mp3",
        "Fate - 6 - Town 2 - Good Morning To Your Nightcap & Behind the Haystack.mp3" };
    if (!gAudioUp || track < 1 || track > 6 || track == gMusicTrack) return;
    music_stop();
    snprintf(name, sizeof name, "Music/%s", kNames[track]);
    gMusic = Mix_LoadMUS(name);
    if (!gMusic) { buildprintf("fate: music %s: %s\n", name, Mix_GetError()); return; }
    Mix_VolumeMusic(MIX_MAX_VOLUME * 3 / 4);
    Mix_PlayMusic(gMusic, -1);
    gMusicTrack = track;
}
void music_stop(void)
{
    if (gMusic) { Mix_HaltMusic(); Mix_FreeMusic(gMusic); gMusic = NULL; }
    gMusicTrack = -1;
}
