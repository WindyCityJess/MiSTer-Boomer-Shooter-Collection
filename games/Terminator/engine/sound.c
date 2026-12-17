/* xnengine sound: the effects (MDMDSFXS.BSA, .RAW unsigned 8-bit mono at 11025 Hz, by DOS sound id through the
 * table of skynet-sdl SoundIds with its volume and pitch) mixed at 44.1 kHz with distance and pan, and the music
 * (the HMI songs, docs/formats/hmi.md: 120 Hz ticks, note-ons carrying their duration) sequenced as MIDI messages
 * to the platform (the hybrid core's synthesizer or an MT32-pi). sound_fill() runs on the audio thread. */
#include "xn.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>

static const char *NAMES[126] = {
    "pipehit1.raw", "shots5.raw", "shots2.raw", "shots3.raw", "shtgun.raw", "sgcock1.raw", "sgcock2.raw", "grnlaun2.raw", "rocket2.raw", "uzicock3.raw",
    "click.raw", "laser1.raw", "laser2.raw", "laser8.raw", "laser6.raw", "laser3.raw", "fizzle1.raw", "ppcload.raw", "grunt1.raw", "geiger1.raw",
    "geiger2.raw", "heart1.raw", "heart2.raw", "jmpcon.raw", "jmpmet.raw", "jmpwod.raw", "rocket1.raw", "collide1.raw", "hit2.raw", "skid2.raw",
    "carcoll2.raw", "richo5.raw", "richo8.raw", "explo1.raw", "explo2.raw", "explo3.raw", "explo4.raw", "explo5.raw", "gauss1.raw", "ppc100.raw",
    "doora.raw", "doorb.raw", "doorc.raw", "doord.raw", "doorw.raw", "button1.raw", "button2.raw", "lever1.raw", "hk2.raw", "hk2.raw",
    "hk2.raw", "hk2.raw", "hk2.raw", "hk2.raw", "hk2.raw", "tank1.raw", "tank1.raw", "tank1.raw", "hvyft5.raw", "hydra2.raw",
    "hydra5.raw", "hvyft4.raw", "press1.raw", "fire.raw", "amtech1.raw", "amtech2.raw", "amtech3.raw", "amtech4.raw", "hk2.raw", "careng1.raw",
    "lfwgrv.raw", "rfwgrv.raw", "lfwwod.raw", "rfwwod.raw", "lfwmet.raw", "rfwmet.raw", "explo6.raw", "elevat1.raw", "fastgun2.raw", "fastgun2.raw",
    "hydra3.raw", "comm1.raw", "swish1.raw", "fire.raw", "lfwsew.raw", "rfwsew.raw", "jmpsew.raw", "wind.raw", "windmet.raw", "windwod.raw",
    "bubbles.raw", "drips.raw", "water.raw", "metdoor.raw", "miltkill.raw", "miltdies.raw", "motfind1.raw", "motloop2.raw", "head1.raw", "head2.raw",
    "hitbycar.raw", "grunt2.raw", "grunt3.raw", "grunt4.raw", "grunt5.raw", "grunt6.raw", "grunt7.raw", "grunt8.raw", "grunt9.raw", "movedoor.wav",
    "ibeam.wav", "power1.wav", "watmove.wav", "subdoor.wav", "rap.wav", "splash.wav", "drown.wav", "getair.wav", "bubbles2.wav", "pings.wav",
    "subalarm.wav", "carstart.wav", "getair2.wav", "leftwatr.wav", "rightwtr.wav", "torpedo.wav" };
static const uint8_t VOL[126] = {
    100, 100, 100, 128, 128, 100, 100, 128, 100, 100, 100, 105, 100, 100, 100, 100, 100, 100, 80, 80, 80, 60, 60, 100, 100, 100, 100, 100, 100, 100,
    100, 100, 100, 128, 128, 128, 128, 128, 128, 60, 100, 100, 100, 100, 100, 100, 100, 100, 128, 128, 80, 60, 60, 40, 50, 128, 100, 70, 100, 50,
    50, 100, 100, 60, 50, 50, 100, 100, 30, 90, 40, 40, 40, 40, 40, 40, 128, 100, 128, 128, 40, 100, 100, 40, 100, 100, 128, 100, 100, 100,
    100, 100, 100, 100, 100, 100, 70, 70, 128, 100, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128,
    128, 128, 128, 128, 128, 128 };
static const uint8_t PITCH[126] = {
    128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128,
    128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 77, 134, 115, 173, 154, 102, 102, 128, 154, 128, 128,
    128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 80, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128,
    128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128,
    128, 128, 128, 128, 128, 128 };

typedef struct { int16_t *s; int n, rate; } clip_t;
static clip_t s_clip[126];
static int s_clip_tried[126];

#define VOICES 24
typedef struct { const clip_t *c; uint32_t pos, step; int vl, vr, id; } voice_t;   /* pos, step: 16.16 */
static voice_t s_v[VOICES];
static pthread_mutex_t s_mx = PTHREAD_MUTEX_INITIALIZER;
float g_sfx_volume = 1.f, g_music_volume = 1.f;
static int s_cc7[16] = { 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100 };   /* each channel's last volume */
static int s_music_dirty;   /* the Options page changed the music's volume: the mixer sends the channels' volumes again */
/* the Options page's MUSIC VOLUME row (QOL.txt U1, xn_volume.py, 2026-12-17): at once, not at the song's next
 * volume event */
void sound_set_music_volume(float v) { g_music_volume = v < 0 ? 0 : v > 1 ? 1 : v; s_music_dirty = 1; }
void (*g_midi_out)(int ahead, int status, int d1, int d2);
void (*g_midi_reset)(int ahead);

static unsigned u16(const uint8_t *b) { return b[0] | (b[1] << 8); }
static unsigned u32(const uint8_t *b) { return b[0] | (b[1] << 8) | (b[2] << 16) | ((unsigned)b[3] << 24); }

static const clip_t *clip(int id) {
    char nm[16]; size_t k; uint32_t n; uint8_t *d;
    if (id < 0 || id >= 126) return NULL;
    if (s_clip_tried[id]) return s_clip[id].s ? &s_clip[id] : NULL;
    s_clip_tried[id] = 1;
    for (k = 0; NAMES[id][k] && k < 15; k++) nm[k] = (char)(NAMES[id][k] >= 'a' && NAMES[id][k] <= 'z' ? NAMES[id][k] - 32 : NAMES[id][k]);
    nm[k] = 0;
    d = archive_read("MDMDSFXS.BSA", nm, &n);
    if (!d) return NULL;
    if (n > 44 && !memcmp(d, "RIFF", 4)) {   /* a WAVE: its PCM data chunk */
        uint32_t off = 12, rate = 11025; int bits = 8, ch = 1;
        while (off + 8 <= n) {
            uint32_t len = u32(d + off + 4);
            if (!memcmp(d + off, "fmt ", 4) && off + 24 <= n) { ch = (int)u16(d + off + 10); rate = u32(d + off + 12); bits = (int)u16(d + off + 22); }
            if (!memcmp(d + off, "data", 4)) {
                int frames, i;
                const uint8_t *p = d + off + 8;
                if (ch < 1) ch = 1;
                if (bits != 16) bits = 8;
                frames = (int)(len / (uint32_t)(ch * bits / 8));
                if (off + 8 + len > n) frames = (int)((n - off - 8) / (uint32_t)(ch * bits / 8));
                s_clip[id].s = malloc(sizeof(int16_t) * (frames + 1)); s_clip[id].n = frames; s_clip[id].rate = (int)rate;
                for (i = 0; i < frames; i++)
                    s_clip[id].s[i] = bits == 16 ? (int16_t)u16(p + i * ch * 2) : (int16_t)((p[i * ch] - 128) << 8);
                break;
            }
            off += 8 + len + (len & 1);
        }
    } else {
        uint32_t i;
        s_clip[id].s = malloc(sizeof(int16_t) * (n + 1)); s_clip[id].n = (int)n; s_clip[id].rate = 11025;
        for (i = 0; i < n; i++) s_clip[id].s[i] = (int16_t)((d[i] - 128) << 8);
    }
    free(d);
    return s_clip[id].s ? &s_clip[id] : NULL;
}

/* an effect: at pos (world) it falls off with the distance and pans by its bearing from the view; NULL plays it at
 * full volume in the middle */
void sound_play(int id, const float *pos) {
    const clip_t *c = clip(id);
    float g, pan = 0, vl, vr;
    int i, best = 0;
    if (!c || g_sfx_volume <= 0) return;
    g = VOL[id] / 128.f * g_sfx_volume;
    if (pos) {
        float dx = pos[0] - g_cam.x, dy = pos[1] - g_cam.y, dz = pos[2] - g_cam.z, d = sqrtf(dx * dx + dy * dy + dz * dz);
        float rx = cosf(g_cam.yaw), rz = -sinf(g_cam.yaw);
        if (d > 3000.f) return;
        g *= 1.f / (1.f + d / 600.f);
        if (d > 1.f) pan = (dx * rx + dz * rz) / d;
    }
    g *= 0.6f;   /* headroom: a shot and an explosion together clipped at full scale (2026-12-06) */
    vl = g * (pan > 0 ? 1.f - pan * 0.7f : 1.f); vr = g * (pan < 0 ? 1.f + pan * 0.7f : 1.f);
    pthread_mutex_lock(&s_mx);
    for (i = 0; i < VOICES; i++) {
        if (!s_v[i].c) { best = i; break; }
        if (s_v[i].pos > s_v[best].pos) best = i;   /* all busy: the voice furthest along */
    }
    s_v[best].c = c; s_v[best].pos = 0; s_v[best].id = id;
    s_v[best].step = (uint32_t)((double)c->rate / 44100.0 * (PITCH[id] / 128.0) * 65536.0);
    s_v[best].vl = (int)(vl * 256.f); s_v[best].vr = (int)(vr * 256.f);
    pthread_mutex_unlock(&s_mx);
}

/* ------------------------------------------------------------------ the music */
typedef struct { uint32_t tick; uint8_t st, d1, d2; } mev_t;
static mev_t *s_ev; static int s_nev, s_iev;
static double s_tick;
static char s_song[16];
static int s_song_new, s_song_stop;

static uint32_t varlen(const uint8_t **p, const uint8_t *end) {
    uint32_t v = 0; int k;
    for (k = 0; k < 4 && *p < end; k++) { uint8_t b = *(*p)++; v = (v << 7) | (b & 0x7F); if (!(b & 0x80)) break; }
    return v;
}

static int ev_cmp(const void *a, const void *b) {
    const mev_t *x = a, *y = b;
    if (x->tick != y->tick) return x->tick < y->tick ? -1 : 1;
    /* note-offs (velocity 0) before note-ons at the same tick */
    return (int)((x->st & 0xF0) == 0x90 && x->d2) - (int)((y->st & 0xF0) == 0x90 && y->d2);
}

static int hmi_parse(const uint8_t *b, uint32_t n) {
    int ntr, t, cap = 4096;
    uint32_t tab, *starts;
    if (n < 0x100 || memcmp(b, "HMI-MIDISONG", 12)) return 0;
    ntr = (int)u16(b + 0xE4); tab = u32(b + 0xE8);
    if (ntr <= 0 || ntr > 64 || tab + ntr * 4 > n) return 0;
    starts = malloc(sizeof(uint32_t) * ntr);
    for (t = 0; t < ntr; t++) starts[t] = u32(b + tab + t * 4);
    free(s_ev); s_ev = malloc(sizeof *s_ev * cap); s_nev = 0;
    for (t = 0; t < ntr; t++) {
        uint32_t ts = starts[t], te = n, k;
        const uint8_t *p, *end;
        uint32_t tick = 0; uint8_t run = 0;
        for (k = 0; k < (uint32_t)ntr; k++) if (starts[k] > ts && starts[k] < te) te = starts[k];
        if (ts + 0x5B > n) continue;
        p = b + ts + u32(b + ts + 0x57); end = b + te;
        if (p < b || p >= end) continue;
        while (p < end) {
            uint8_t st;
            tick += varlen(&p, end);
            if (p >= end) break;
            st = *p;
            if (st & 0x80) p++; else st = run;
            /* skynet-sdl HmiFile: FE, FF and F0 end the running status; FE's length by its sub-type (FE 10: three
             * bytes, then that byte's value + 5 more) */
            if (st == 0xFE) {
                uint8_t sub = p < end ? *p : 0;
                if (sub == 0x10) { const uint8_t *q = p + 3; p = q < end ? q + *q + 5 : end; }
                else p += 1 + (sub == 0x12 || sub == 0x14 ? 2 : sub == 0x13 ? 10 : sub == 0x15 ? 6 : 0);
                run = 0;
                continue;
            }
            if (st == 0xFF) {
                uint8_t ty = p < end ? *p++ : 0; uint32_t len = varlen(&p, end);
                if (ty == 0x2F) break;
                p += len; run = 0;
                continue;
            }
            if (st == 0xF0 || st == 0xF7) { uint32_t len = varlen(&p, end); p += len; run = 0; continue; }
            if (!(st & 0x80)) break;   /* lost sync */
            run = st;
            if (s_nev + 2 >= cap) { cap *= 2; s_ev = realloc(s_ev, sizeof *s_ev * cap); }
            {
                uint8_t hi = st & 0xF0, d1 = 0, d2 = 0;
                if (p + 2 > end) break;
                d1 = p[0];
                if (hi == 0xC0 || hi == 0xD0) p += 1; else { d2 = p[1]; p += 2; }
                if (hi == 0x90) {
                    uint32_t dur = varlen(&p, end);   /* every note-on carries a duration, velocity 0 too */
                    if (d2) {
                        s_ev[s_nev].tick = tick; s_ev[s_nev].st = st; s_ev[s_nev].d1 = d1; s_ev[s_nev].d2 = d2; s_nev++;
                        s_ev[s_nev].tick = tick + (dur ? dur : 1); s_ev[s_nev].st = (uint8_t)(0x90 | (st & 15)); s_ev[s_nev].d1 = d1; s_ev[s_nev].d2 = 0; s_nev++;
                    } else { s_ev[s_nev].tick = tick; s_ev[s_nev].st = (uint8_t)(0x90 | (st & 15)); s_ev[s_nev].d1 = d1; s_ev[s_nev].d2 = 0; s_nev++; }
                } else if (hi == 0x80) {
                    s_ev[s_nev].tick = tick; s_ev[s_nev].st = (uint8_t)(0x90 | (st & 15)); s_ev[s_nev].d1 = d1; s_ev[s_nev].d2 = 0; s_nev++;
                } else if (hi == 0xA0 || hi == 0xD0) {
                    /* aftertouch: not sent */
                } else if (!(hi == 0xB0 && d1 == 0x69)) {
                    s_ev[s_nev].tick = tick; s_ev[s_nev].st = st; s_ev[s_nev].d1 = d1; s_ev[s_nev].d2 = d2; s_nev++;
                }
            }
        }
    }
    free(starts);
    qsort(s_ev, s_nev, sizeof *s_ev, ev_cmp);
    s_iev = 0; s_tick = 0;
    return s_nev > 0;
}

int music_events(void) { return s_nev; }

/* the game thread asks; the audio thread starts it */
void music_play(const char *name) {
    pthread_mutex_lock(&s_mx);
    if (strcmp(name, s_song) || s_song_stop) { snprintf(s_song, sizeof s_song, "%s", name); s_song_new = 1; s_song_stop = 0; }
    pthread_mutex_unlock(&s_mx);
}
void music_stop(void) { pthread_mutex_lock(&s_mx); s_song_stop = 1; pthread_mutex_unlock(&s_mx); }

/* the song of a map: the first marker of type 6 indexes the track table (skynet-sdl MusicTracks) */
void music_for_map(const map_t *m) {
    static const char *T[12] = { "T200.HMI", "T205.HMI", "T204.HMI", "T206.HMI", "T201.HMI", "T202.HMI", "T205.HMI", "T300NEW.HMI", "T301.HMI", "T303.HMI", "T302.HMI", "T305.HMI" };
    int i, t = 0;
    for (i = 0; i < m->nent; i++) if (m->ent[i].variant == 3 && m->ent[i].marker == 6) { t = m->ent[i].p2; break; }
    music_play(T[t >= 0 && t < 12 ? t : 0]);
}

/* ------------------------------------------------------------------ the audio thread */
void sound_fill(uint32_t *out, int frames) {
    static int32_t acc[2048 * 2];
    int i, k;
    if (frames > 2048) frames = 2048;
    memset(acc, 0, sizeof(int32_t) * frames * 2);
    pthread_mutex_lock(&s_mx);
    /* a new song: loaded here, out of the game's way */
    if (s_song_new || s_song_stop) {
        if (g_midi_reset) g_midi_reset(0);
        if (s_song_stop) { free(s_ev); s_ev = NULL; s_nev = 0; s_song_stop = 0; s_song[0] = 0; }
        else {
            uint32_t n; uint8_t *b = file_read(s_song, &n);
            if (!b || !hmi_parse(b, n)) { free(s_ev); s_ev = NULL; s_nev = 0; }
            free(b);
        }
        s_song_new = 0;
    }
    for (k = 0; k < VOICES; k++) {
        voice_t *v = &s_v[k];
        if (!v->c) continue;
        for (i = 0; i < frames; i++) {
            uint32_t p = v->pos >> 16;
            int s;
            if ((int)p >= v->c->n) { v->c = NULL; break; }
            s = v->c->s[p];
            acc[i * 2] += (s * v->vl) >> 8; acc[i * 2 + 1] += (s * v->vr) >> 8;
            v->pos += v->step;
        }
    }
    /* the music: this block's events at their frames */
    if (s_music_dirty && g_midi_out) {
        int ch;
        for (ch = 0; ch < 16; ch++) g_midi_out(0, 0xB0 | ch, 7, (int)(s_cc7[ch] * g_music_volume));
        s_music_dirty = 0;
    }
    if (s_ev && g_midi_out) {
        double per = 120.0 / 44100.0, t0 = s_tick, t1 = s_tick + frames * per;
        while (s_iev < s_nev && s_ev[s_iev].tick < t1) {
            const mev_t *e = &s_ev[s_iev++];
            int ahead = e->tick <= t0 ? 0 : (int)((e->tick - t0) / per);
            int d2 = e->d2;
            if ((e->st & 0xF0) == 0xB0 && e->d1 == 7) { s_cc7[e->st & 15] = d2; d2 = (int)(d2 * g_music_volume); }
            g_midi_out(ahead < frames ? ahead : frames - 1, e->st, e->d1, d2);
        }
        s_tick = t1;
        if (s_iev >= s_nev) { s_iev = 0; s_tick = 0; }   /* the songs loop */
    }
    pthread_mutex_unlock(&s_mx);
    for (i = 0; i < frames; i++) {
        int l = acc[i * 2], r = acc[i * 2 + 1];
        if (l > 32767) l = 32767;
        if (l < -32768) l = -32768;
        if (r > 32767) r = 32767;
        if (r < -32768) r = -32768;
        out[i] = ((uint32_t)(uint16_t)r << 16) | (uint16_t)l;
    }
}
