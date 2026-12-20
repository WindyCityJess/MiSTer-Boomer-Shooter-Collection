// rt_recsound.c: the game's sound from the package's recordings, past the Xbox program's own mixer.
//
// The Xbox 360 release does not emulate the arcade sound board: it plays a recording for every sound command
// the game writes to the board's port (0x01E00000), through XACT / XAudio and, for the tunes, the console's XMA
// decoder. On the MiSTer that mixer is the most expensive thing beside the game itself, and the tunes cannot be
// decoded at all. With RT_REC=<folder> (the recordings as build-tools/x360_sounds.py writes them: sfx_XX*.wav,
// music_XX*.wav, 16 bits mono 44.1 kHz) the commands go to this small player instead, the same way the
// arcade-based core plays them, and the program's mixer is no longer asked for sound (rt_audio.c).
//
// The hook is in the translated code (natives.py): the emulator's port write routine calls rt_rec_port().
// MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
#include "rt.h"
#include <dirent.h>
#include <stdlib.h>

#define VOICES 12
#define RING 88200                      // two seconds of a tune ahead of the mixer

typedef struct { int16_t* data; uint32_t count; } Sample;
typedef struct { int active; uint8_t code; uint32_t position; } Voice;
// a tune or looping effect, read from its file a little ahead by a thread of its own (the tunes are two minutes
// each: too much to keep in memory)
typedef struct {
    pthread_mutex_t lock;
    pthread_cond_t wake;
    int16_t ring[RING];
    uint32_t read, count;
    char next[512];
    int change, active;
} Stream;

int rt_rec_on;                          // the recordings are loaded and in use
int rt_rec_music = 80, rt_rec_effects = 100, rt_rec_voices = 100;      // percent: the front end's sliders
static Sample sample[256];
static char* stream_file[256];
static Voice voices[VOICES];
static Stream music = {PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER}, loop = {PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER};
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static uint8_t loop_code, tune_code;
int rt_rec_paused;                      // the front end's pause: silence, and nothing moves on
static float tune_level = 1.0f;
static int strobe_high = 1;
static unsigned commands;
unsigned rt_rec_explosions;             // how many explosion sounds the game has asked for

// a 16-bit mono WAV file's samples: where they begin and how many bytes
static FILE* open_wav(const char* path, uint32_t* bytes) {
    FILE* f = fopen(path, "rb");
    uint8_t head[12], chunk[8], fmt[16];
    unsigned channels = 1, bits = 16;
    if (!f) return NULL;
    if (fread(head, 1, 12, f) != 12 || memcmp(head, "RIFF", 4) || memcmp(head + 8, "WAVE", 4)) { fclose(f); return NULL; }
    while (fread(chunk, 1, 8, f) == 8) {
        uint32_t size = (uint32_t)chunk[4] | (uint32_t)chunk[5] << 8 | (uint32_t)chunk[6] << 16 | (uint32_t)chunk[7] << 24;
        if (!memcmp(chunk, "fmt ", 4)) {
            memset(fmt, 0, sizeof fmt);
            if (fread(fmt, 1, size < 16 ? size : 16, f) == 0) break;
            channels = fmt[2]; bits = fmt[14];
            if (size > 16) fseek(f, (long)(size - 16), SEEK_CUR);
        } else if (!memcmp(chunk, "data", 4)) {
            if (channels != 1 || bits != 16) break;
            *bytes = size;
            return f;
        } else {
            fseek(f, (long)(size + (size & 1)), SEEK_CUR);
        }
    }
    fclose(f);
    return NULL;
}

static void* stream_thread(void* arg) {
    Stream* st = arg;
    FILE* f = NULL;
    uint32_t bytes = 0, position = 0;
    long start = 0;
    static __thread int16_t block[8192];
    pthread_mutex_lock(&st->lock);
    for (;;) {
        while (!st->change && !(st->active && f && st->count < RING / 2)) pthread_cond_wait(&st->wake, &st->lock);
        if (st->change) {
            char path[512];
            st->change = 0;
            memcpy(path, st->next, sizeof path);
            pthread_mutex_unlock(&st->lock);
            if (f) fclose(f);
            f = open_wav(path, &bytes);
            if (f) start = ftell(f);
            position = 0;
            pthread_mutex_lock(&st->lock);
            if (!f) st->active = 0;
            continue;
        }
        uint32_t want = RING - st->count;
        if (want > 8192) want = 8192;
        pthread_mutex_unlock(&st->lock);
        uint32_t left = (bytes - position) / 2;
        if (left == 0) { fseek(f, start, SEEK_SET); position = 0; left = bytes / 2; }         // the tune loops
        if (want > left) want = left;
        uint32_t got = (uint32_t)fread(block, 2, want, f);
        position += got * 2;
        if (got == 0) { fseek(f, start, SEEK_SET); position = 0; }
        pthread_mutex_lock(&st->lock);
        if (st->change || !st->active) continue;        // asked for something else meanwhile: dropped
        uint32_t write = (st->read + st->count) % RING;
        for (uint32_t i = 0; i < got; i++) { st->ring[write] = block[i]; write = (write + 1) % RING; }
        st->count += got;
    }
    return NULL;
}
static void stream_play(Stream* st, const char* path) {
    pthread_mutex_lock(&st->lock);
    snprintf(st->next, sizeof st->next, "%s", path);
    st->change = 1; st->active = 1; st->count = 0; st->read = 0;
    pthread_mutex_unlock(&st->lock);
    pthread_cond_signal(&st->wake);
}
static void stream_stop(Stream* st) {
    pthread_mutex_lock(&st->lock);
    st->active = 0; st->change = 0; st->count = 0;
    pthread_mutex_unlock(&st->lock);
}
static void stream_mix(Stream* st, float* out, unsigned count, float gain) {
    if (!st->active) return;
    if (pthread_mutex_trylock(&st->lock)) return;       // the reader has the ring this instant: a block of silence
    uint32_t n = count < st->count ? count : st->count;
    for (uint32_t i = 0; i < n; i++) {
        out[i] += (float)st->ring[st->read] * gain;
        st->read = (st->read + 1) % RING;
    }
    st->count -= n;
    int low = st->count < RING / 2;
    pthread_mutex_unlock(&st->lock);
    if (low) pthread_cond_signal(&st->wake);
}

static void all_off(void) {
    for (int i = 0; i < VOICES; i++) voices[i].active = 0;
    stream_stop(&music);
    stream_stop(&loop);
    loop_code = 0;
}

// one command of the game to the sound board (the codes are the arcade game's own)
static void command(uint8_t code) {
    static int log = -1;
    if (log < 0) log = getenv("RT_REC_LOG") != NULL;
    if (log) fprintf(stderr, "sound: command %02x at swap %u%s\n", code, rt_frames,
                     code < 0x20 ? (stream_file[code] ? " (tune)" : " (tune, no file)") : sample[code].count || stream_file[code] ? "" : " (no file)");
    commands++;
    if (code == 0x00) { all_off(); return; }
    if (code == 0x40) { stream_stop(&music); tune_code = 0; return; }
    if (code == 0x7f) {                                         // the 80-BF effects off
        for (int i = 0; i < VOICES; i++) if (voices[i].code >= 0x80 && voices[i].code < 0xc0) voices[i].active = 0;
        stream_stop(&loop); loop_code = 0;
        return;
    }
    if (code >= 0x60 && code <= 0x6f) { tune_level = (float)(0x6f - code) / 15.0f; return; }
    if (code >= 0x20 && code <= 0x2f) return;                   // the volume command's first half
    if (code < 0x20) {                                          // a tune
        if (stream_file[code]) { stream_play(&music, stream_file[code]); tune_level = 1.0f; tune_code = code; }
        return;
    }
    if (stream_file[code] && code != 0x8b) {                    // a looping effect kept as a stream (the bonus count)
        stream_play(&loop, stream_file[code]); loop_code = code;
        return;
    }
    if (loop_code && code == 0xb3) { stream_stop(&loop); loop_code = 0; }       // the bonus count's end
    // the explosions, by the recordings' own names (8A hexp, 9C hexp2, 9D glsexp, C0 exp3, C2 exp1, A0 mbang): a front end's rumble
    if (code == 0x8a || code == 0x9c || code == 0x9d || code == 0x9e || code == 0xc0 || code == 0xc2 || code == 0xa0) rt_rec_explosions++;
    if (!sample[code].count) return;
    Voice* pick = NULL;
    for (int i = 0; i < VOICES && !pick; i++) if (voices[i].active && voices[i].code == code) pick = &voices[i];   // the same sound again
    for (int i = 0; i < VOICES && !pick; i++) if (!voices[i].active) pick = &voices[i];
    if (!pick) { pick = &voices[0]; for (int i = 1; i < VOICES; i++) if (voices[i].position > pick->position) pick = &voices[i]; }
    pick->active = 1; pick->code = code; pick->position = 0;
}

// What the game writes to the sound board's port: bit 8 clear holds the board in reset; a command is the low
// byte at the write that pulls the strobe (bit 9) low.
void rt_rec_port(uint32_t value) {
    if (!rt_rec_on) return;
    pthread_mutex_lock(&lock);
    if (!(value & 0x0100)) { all_off(); strobe_high = 1; }
    else {
        int high = (value & 0x0200) != 0;
        if (strobe_high && !high) command((uint8_t)value);
        strobe_high = high;
    }
    pthread_mutex_unlock(&lock);
}

// everything quiet (a loaded game, a restart)
void rt_rec_silence(void) {
    pthread_mutex_lock(&lock);
    all_off();
    pthread_mutex_unlock(&lock);
}

// the next `count` samples (at most 1024), mono 44.1 kHz, 16 bits
void rt_rec_mix(int16_t* out16, unsigned count) {
    float out[1024];
    if (count > 1024) count = 1024;
    if (rt_rec_paused) { memset(out16, 0, count * 2); return; }
    memset(out, 0, count * sizeof(float));
    const float effects = (float)rt_rec_effects / 100.0f * 0.5f, voice = (float)rt_rec_voices / 100.0f * 0.6f;
    pthread_mutex_lock(&lock);
    for (int k = 0; k < VOICES; k++) {
        Voice* v = &voices[k];
        if (!v->active) continue;
        const Sample* sm = &sample[v->code];
        uint32_t n = sm->count - v->position;
        if (n > count) n = count;
        const float gain = (v->code >= 0x30 && v->code < 0x60) ? voice : effects;
        const int16_t* src = sm->data + v->position;
        for (uint32_t i = 0; i < n; i++) out[i] += (float)src[i] * gain;
        v->position += n;
        if (v->position >= sm->count) v->active = 0;
    }
    const float level = tune_level;
    pthread_mutex_unlock(&lock);
    stream_mix(&music, out, count, (float)rt_rec_music / 100.0f * 0.45f * level);
    stream_mix(&loop, out, count, effects);
    for (unsigned i = 0; i < count; i++) out16[i] = (int16_t)(out[i] > 32767.0f ? 32767.0f : out[i] < -32768.0f ? -32768.0f : out[i]);
}

unsigned rt_rec_commands(void) { return commands; }

// RT_REC=<folder>: loads the effects and voices, notes the tunes' files. Returns whether the recordings are there.
int rt_rec_init(void) {
    const char* folder = getenv("RT_REC");
    if (!folder || !*folder) return 0;
    DIR* dir = opendir(folder);
    if (!dir) { fprintf(stderr, "sound: RT_REC: no folder %s\n", folder); return 0; }
    int effects = 0, tunes = 0;
    struct dirent* e;
    while ((e = readdir(dir))) {
        const char* name = e->d_name;
        size_t len = strlen(name);
        int sfx = !strncmp(name, "sfx_", 4), tune = !strncmp(name, "music_", 6);
        if ((!sfx && !tune) || len < (sfx ? 10u : 12u) || strcmp(name + len - 4, ".wav")) continue;
        char hex[3] = {name[sfx ? 4 : 6], name[sfx ? 5 : 7], 0};
        long code = strtol(hex, NULL, 16);
        if (code <= 0 || code > 255) continue;
        char path[512];
        snprintf(path, sizeof path, "%s/%s", folder, name);
        if (sfx) {
            uint32_t bytes = 0;
            FILE* f = open_wav(path, &bytes);
            if (!f) continue;
            free(sample[code].data);
            sample[code].data = malloc(bytes ? bytes : 2);
            sample[code].count = (uint32_t)fread(sample[code].data, 2, bytes / 2, f);
            fclose(f);
            effects++;
        } else if (!stream_file[code] || !strstr(name, "ENDT")) {      // 02 has two cues: the boss tune is the one kept
            free(stream_file[code]);
            stream_file[code] = strdup(path);
            tunes++;
        }
    }
    closedir(dir);
    if (sample[0x9c].count && !sample[0x9e].count) sample[0x9e] = sample[0x9c];         // the third explosion has no file of its own
    fprintf(stderr, "sound: recordings: %d effects and voices, %d tunes from %s\n", effects, tunes, folder);
    if (effects < 32 || tunes < 8) { fprintf(stderr, "sound: too few recordings: the program's own mixer stays in use\n"); return 0; }
    pthread_t t;
    pthread_create(&t, NULL, stream_thread, &music);
    pthread_create(&t, NULL, stream_thread, &loop);
    rt_rec_on = 1;
    return 1;
}

// for saved games (rt_state.c): which tune plays and how loud; a load starts that tune again from its beginning
size_t rt_rec_state(uint8_t* buf, int load) {
    struct { uint8_t tune, strobe; float level; } st;
    if (!load) {
        st.tune = tune_code; st.strobe = (uint8_t)strobe_high; st.level = tune_level;
        memcpy(buf, &st, sizeof st);
    } else if (rt_rec_on) {
        memcpy(&st, buf, sizeof st);
        pthread_mutex_lock(&lock);
        all_off();
        tune_code = st.tune; strobe_high = st.strobe;
        if (tune_code && stream_file[tune_code]) stream_play(&music, stream_file[tune_code]);
        tune_level = st.level;
        pthread_mutex_unlock(&lock);
    }
    return sizeof st;
}
