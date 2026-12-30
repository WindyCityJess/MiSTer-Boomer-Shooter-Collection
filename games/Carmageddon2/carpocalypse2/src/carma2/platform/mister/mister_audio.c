/*
 * The MiSTer platform (mister.h): the back end of the game's S3 sound engine.
 *
 * A small mixer of its own at 44.1 kHz stereo: every S3 sample channel is a
 * voice (the sample's own rate and the channel's pitch by a fixed-point step,
 * linear interpolation, volume, pan, loops), and the CD music is an Ogg Vorbis
 * file decoded as it plays (stb_vorbis; platform/sdl3 decodes a whole track
 * into memory first, about 50 MB and seconds of a Cortex-A9).
 *
 * Where the mix goes: on the MiSTer to the hybrid library (MH_AudioWrite, on the
 * Pinedra bridge its thread writes /dev/MrAudio), from a thread that the core's
 * sample clock paces, as Dethrace's mister_audio.c; on a PC to SDL2's audio
 * device. WindyCityJess, 2026-12-29.
 */
#define _GNU_SOURCE
#include "mister.h"

#include "../sdl3/sdl3_ssdx.h"

#include <SDL.h>

#include <mister_hybrid.h>

#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STB_VORBIS_NO_PUSHDATA_API
#include "../sdl3/stb/stb_vorbis.c"

#include <s3/internal/audio.h>

extern const char* carpocalypse2_fix_path_case(const char* pPath);

#define OUT_RATE 44100
#define MAX_VOICES 64
#define LEAD_FRAMES 1024 /* about 23 ms ahead of the core */
#define CHUNK_FRAMES 256
#define MUSIC_CHUNK 1024

int PDS3StopSampleChannel(tS3_channel* pChannel);
int PDS3UpdateChannelVolume(tS3_channel* pChannel);
int PDS3UpdateChannelFrequency(tS3_channel* pChannel);
int PDS3IsCDAPlaying(void);
void PDS3UpdateCDAVolume(tS3_channel* pChannel, int pVolume);

typedef struct {
    unsigned char* data;
    unsigned size; /* bytes */
    int freq;
    int channels;
    int bits;
    unsigned frames;
} audio_sample;

typedef struct {
    audio_sample* sample; /* NULL: silent */
    uint64_t pos;         /* in frames, 32.32 */
    uint64_t step;
    int gain_l, gain_r;   /* 0..256 */
    int looping;
    volatile int active;
} audio_voice;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static audio_voice* voices[MAX_VOICES];
static int voice_count;

static struct {
    stb_vorbis* vorbis;
    int channels;
    int rate;
    int gain; /* 0..256 */
    volatile int playing;
    int paused;
    short buffer[MUSIC_CHUNK * 2];
    int buffered; /* frames in the buffer */
    int buffer_pos;
    uint32_t frac; /* 16.16, for a track that is not at 44.1 kHz */
} music;

static int output_started;
static int output_sdl;
static SDL_AudioDeviceID sdl_device;
static pthread_t audio_thread;
static volatile int audio_running;

static int sample_at(const audio_sample* s, unsigned frame, int channel) {
    if (s->bits >= 16) {
        return ((const short*)s->data)[frame * s->channels + channel];
    }
    return ((int)s->data[frame * s->channels + channel] - 128) << 8;
}

static void mix_voice(audio_voice* v, int* out, int frames) {
    const audio_sample* s = v->sample;
    int right = s->channels > 1 ? 1 : 0;
    int i;

    for (i = 0; i < frames; i++) {
        unsigned frame = (unsigned)(v->pos >> 32);
        unsigned next;
        int frac, l, r;

        if (frame >= s->frames) {
            if (!v->looping || s->frames == 0) {
                v->active = 0;
                v->sample = NULL;
                return;
            }
            v->pos -= (uint64_t)s->frames << 32;
            frame = (unsigned)(v->pos >> 32);
            if (frame >= s->frames) {
                v->pos = 0;
                frame = 0;
            }
        }
        next = frame + 1 < s->frames ? frame + 1 : (v->looping ? 0 : frame);
        frac = (int)((v->pos >> 17) & 0x7fff);
        l = sample_at(s, frame, 0);
        l += ((sample_at(s, next, 0) - l) * frac) >> 15;
        if (right) {
            r = sample_at(s, frame, 1);
            r += ((sample_at(s, next, 1) - r) * frac) >> 15;
        } else {
            r = l;
        }
        out[i * 2 + 0] += (l * v->gain_l) >> 8;
        out[i * 2 + 1] += (r * v->gain_r) >> 8;
        v->pos += v->step;
    }
}

static int music_refill(void) {
    int n = stb_vorbis_get_samples_short_interleaved(music.vorbis, 2, music.buffer, MUSIC_CHUNK * 2);

    music.buffered = n;
    music.buffer_pos = 0;
    return n > 0;
}

static void mix_music(int* out, int frames) {
    uint32_t step = (uint32_t)(((uint64_t)music.rate << 16) / OUT_RATE);
    int i;

    for (i = 0; i < frames; i++) {
        if (music.buffer_pos >= music.buffered && !music_refill()) {
            music.playing = 0;
            return;
        }
        out[i * 2 + 0] += (music.buffer[music.buffer_pos * 2 + 0] * music.gain) >> 8;
        out[i * 2 + 1] += (music.buffer[music.buffer_pos * 2 + 1] * music.gain) >> 8;
        music.frac += step;
        music.buffer_pos += music.frac >> 16;
        music.frac &= 0xffff;
    }
}

/* `frames` stereo frames of signed 16 bit */
static void render(short* dst, int frames) {
    int mix[CHUNK_FRAMES * 2];
    int i, done = 0;

    while (done < frames) {
        int n = frames - done > CHUNK_FRAMES ? CHUNK_FRAMES : frames - done;

        memset(mix, 0, sizeof(int) * 2 * n);
        pthread_mutex_lock(&lock);
        for (i = 0; i < voice_count; i++) {
            if (voices[i]->active && voices[i]->sample != NULL) {
                mix_voice(voices[i], mix, n);
            }
        }
        if (music.playing && !music.paused && music.vorbis != NULL) {
            mix_music(mix, n);
        }
        pthread_mutex_unlock(&lock);
        for (i = 0; i < n * 2; i++) {
            int s = mix[i];
            dst[done * 2 + i] = (short)(s > 32767 ? 32767 : (s < -32768 ? -32768 : s));
        }
        done += n;
    }
}

static void* audio_thread_main(void* arg) {
    short chunk[CHUNK_FRAMES * 2];
    uint32_t frames[CHUNK_FRAMES];
    int i;

    (void)arg;
    MH_PinThreadToCPU1();
    while (audio_running && MH_IsOpen()) {
        render(chunk, CHUNK_FRAMES);
        for (i = 0; i < CHUNK_FRAMES; i++) {
            frames[i] = ((uint32_t)(uint16_t)chunk[i * 2 + 1] << 16) | (uint16_t)chunk[i * 2 + 0];
        }
        /* waits until the core has less than LEAD_FRAMES left to play */
        MH_AudioWrite(frames, CHUNK_FRAMES, LEAD_FRAMES);
    }
    return NULL;
}

static void sdl_callback(void* userdata, Uint8* stream, int len) {
    (void)userdata;
    render((short*)stream, len / 4);
}

static int start_output(void) {
    if (output_started) {
        return 1;
    }
    if (getenv("C2_MISTER_NOSOUND") != NULL) {
        return 0;
    }
    if (MH_IsOpen()) {
        pthread_attr_t attr;
        struct sched_param param;

        audio_running = 1;
        /* real-time priority, so that mixing is not starved by the game (as Dethrace's mister_audio.c) */
        pthread_attr_init(&attr);
        pthread_attr_setinheritsched(&attr, PTHREAD_EXPLICIT_SCHED);
        pthread_attr_setschedpolicy(&attr, SCHED_FIFO);
        param.sched_priority = 50;
        pthread_attr_setschedparam(&attr, &param);
        if (pthread_create(&audio_thread, &attr, audio_thread_main, NULL) != 0
            && pthread_create(&audio_thread, NULL, audio_thread_main, NULL) != 0) {
            audio_running = 0;
            pthread_attr_destroy(&attr);
            return 0;
        }
        pthread_attr_destroy(&attr);
        MH_AudioEnable(1);
        printf("mister: sound at %d Hz through the hybrid library\n", OUT_RATE);
    } else {
        SDL_AudioSpec want, have;

        if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
            fprintf(stderr, "mister: SDL_INIT_AUDIO: %s\n", SDL_GetError());
            return 0;
        }
        memset(&want, 0, sizeof(want));
        want.freq = OUT_RATE;
        want.format = AUDIO_S16SYS;
        want.channels = 2;
        want.samples = 1024;
        want.callback = sdl_callback;
        sdl_device = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
        if (sdl_device == 0) {
            fprintf(stderr, "mister: SDL_OpenAudioDevice: %s\n", SDL_GetError());
            return 0;
        }
        SDL_PauseAudioDevice(sdl_device, 0);
        output_sdl = 1;
        printf("mister: sound at %d Hz through SDL (%s)\n", have.freq, SDL_GetCurrentAudioDriver());
    }
    output_started = 1;
    return 1;
}

void MiSTer_AudioShutdown(void) {
    if (!output_started) {
        return;
    }
    output_started = 0;
    if (output_sdl) {
        SDL_CloseAudioDevice(sdl_device);
        output_sdl = 0;
    } else {
        audio_running = 0;
        pthread_join(audio_thread, NULL);
        if (MH_IsOpen()) {
            MH_AudioEnable(0);
        }
    }
}

static audio_voice* voice_of(tS3_channel* pChannel, int create) {
    audio_voice* voice;

    if (pChannel == NULL) {
        return NULL;
    }
    voice = (audio_voice*)pChannel->type_struct_sample;
    if (voice == NULL && create) {
        if (voice_count >= MAX_VOICES) {
            return NULL;
        }
        voice = calloc(1, sizeof(*voice));
        if (voice == NULL) {
            return NULL;
        }
        pthread_mutex_lock(&lock);
        voices[voice_count++] = voice;
        pthread_mutex_unlock(&lock);
        pChannel->type_struct_sample = (char*)voice;
    }
    return voice;
}

static void close_music(void) {
    pthread_mutex_lock(&lock);
    music.playing = 0;
    music.paused = 0;
    if (music.vorbis != NULL) {
        stb_vorbis_close(music.vorbis);
        music.vorbis = NULL;
    }
    pthread_mutex_unlock(&lock);
}

static int file_there(const char* path) {
    FILE* f = fopen(carpocalypse2_fix_path_case(path), "rb");

    if (f == NULL) {
        return 0;
    }
    fclose(f);
    return 1;
}

int PDS3InitCDA(void) {
    if (!file_there("MUSIC/Track02.ogg")) {
        return 0;
    }
    S3EnableCDA();
    return 1;
}

int PDS3Init(void) {
    if (!start_output()) {
        printf("mister: no sound\n");
        return 0;
    }
    strcpy(gS3_path_separator, "/");
    strcpy(gS3_sound_folder_name, "SOUND");
    S3Enable();
    PDS3InitCDA();
    return 1;
}

void PDS3Stop(void) {
    close_music();
    MiSTer_AudioShutdown();
}

int PDS3Return0_B(void) {
    return 0;
}

int PDS3Return0_C(tS3_channel* pChannel) {
    (void)pChannel;
    return 0;
}

const char* PDS3GetWorkingDirectory(void) {
    return ".";
}

void* PDS3CreateSoundBuffer(tS3_wav_info* pWav_info, void* pWav_buffer) {
    audio_sample* sample;

    (void)pWav_buffer;
    if (pWav_info == NULL || pWav_info->samples == NULL || pWav_info->wav_info_header == NULL || pWav_info->sample_size <= 0) {
        return NULL;
    }
    sample = calloc(1, sizeof(*sample));
    if (sample == NULL) {
        return NULL;
    }
    sample->size = (unsigned)pWav_info->sample_size;
    sample->data = malloc(sample->size);
    if (sample->data == NULL) {
        free(sample);
        return NULL;
    }
    memcpy(sample->data, pWav_info->samples, sample->size);
    sample->freq = (int)pWav_info->wav_info_header->sample_rate;
    sample->channels = (int)pWav_info->wav_info_header->number_of_channels;
    sample->bits = (int)pWav_info->wav_info_header->bits_per_sample >= 16 ? 16 : 8;
    if (sample->channels < 1) {
        sample->channels = 1;
    }
    sample->frames = sample->size / (unsigned)(sample->channels * (sample->bits / 8));
    return sample;
}

void PDS3ReleaseSound(tS3_descriptor* pSound_descriptor) {
    audio_sample* sample;
    int i;

    if (pSound_descriptor == NULL || pSound_descriptor->pd_handle == NULL) {
        return;
    }
    sample = (audio_sample*)pSound_descriptor->pd_handle;
    pthread_mutex_lock(&lock);
    for (i = 0; i < voice_count; i++) {
        if (voices[i]->sample == sample) {
            voices[i]->sample = NULL;
            voices[i]->active = 0;
        }
    }
    pthread_mutex_unlock(&lock);
    free(sample->data);
    free(sample);
    pSound_descriptor->pd_handle = NULL;
}

int PDReverseAudio(tS3_channel* pChannel) {
    audio_sample* sample;
    unsigned bytes, i;

    if (pChannel == NULL || pChannel->descriptor == NULL) {
        return 1;
    }
    sample = (audio_sample*)pChannel->descriptor->pd_handle;
    if (sample == NULL || sample->data == NULL || sample->frames == 0) {
        return 1;
    }
    /* frame by frame (platform/sdl3 turns the bytes around, which swaps the halves of 16-bit samples) */
    bytes = (unsigned)(sample->channels * (sample->bits / 8));
    pthread_mutex_lock(&lock);
    for (i = 0; i < sample->frames / 2; i++) {
        unsigned char tmp[8];
        unsigned char* a = sample->data + i * bytes;
        unsigned char* b = sample->data + (sample->frames - 1 - i) * bytes;

        memcpy(tmp, a, bytes);
        memcpy(a, b, bytes);
        memcpy(b, tmp, bytes);
    }
    pthread_mutex_unlock(&lock);
    return 0;
}

int PDS3PlaySample(tS3_channel* pChannel) {
    audio_sample* sample;
    audio_voice* voice;

    if (pChannel == NULL || pChannel->descriptor == NULL || pChannel->descriptor->type != 0) {
        return 1;
    }
    sample = (audio_sample*)pChannel->descriptor->pd_handle;
    if (sample == NULL || sample->data == NULL || sample->frames == 0) {
        return 1;
    }
    voice = voice_of(pChannel, 1);
    if (voice == NULL) {
        return 1;
    }
    pthread_mutex_lock(&lock);
    voice->active = 0;
    voice->sample = sample;
    voice->pos = 0;
    voice->step = ((uint64_t)sample->freq << 32) / OUT_RATE;
    voice->gain_l = voice->gain_r = 256;
    voice->looping = pChannel->repetitions == 0;
    pthread_mutex_unlock(&lock);
    PDS3UpdateChannelVolume(pChannel);
    PDS3UpdateChannelFrequency(pChannel);
    voice->active = 1;
    return 1;
}

int PDS3IsSamplePlaying(tS3_channel* pChannel) {
    audio_voice* voice = voice_of(pChannel, 0);

    if (pChannel == NULL) {
        return 0;
    }
    if (voice != NULL && voice->active && output_started) {
        return 1;
    }
    PDS3StopSampleChannel(pChannel);
    return 0;
}

int PDS3StopSampleChannel(tS3_channel* pChannel) {
    audio_voice* voice;

    if (pChannel == NULL) {
        return 1;
    }
    if (pChannel->descriptor != NULL && pChannel->descriptor->type == pChannel->type && pChannel->descriptor->pd_handle != NULL) {
        voice = voice_of(pChannel, 0);
        if (voice != NULL) {
            pthread_mutex_lock(&lock);
            voice->active = 0;
            voice->sample = NULL;
            pthread_mutex_unlock(&lock);
        }
        if (gS3_callbacks.on_sample_channel_stop != NULL && pChannel->active) {
            gS3_callbacks.on_sample_channel_stop(pChannel);
        }
    }
    if (pChannel->active) {
        pChannel->needs_service = 1;
    }
    return 1;
}

int PDS3UpdateChannelVolume(tS3_channel* pChannel) {
    audio_voice* voice;
    int volume, gain, gl, gr;

    if (pChannel == NULL) {
        return 1;
    }
    if (pChannel->type == 2) {
        if (pChannel->owner_outlet != NULL) {
            PDS3UpdateCDAVolume(pChannel, pChannel->owner_outlet->volume);
        }
        return 1;
    }
    if (pChannel->type != 0 || pChannel->descriptor == NULL || pChannel->descriptor->type != pChannel->type
        || pChannel->owner_outlet == NULL) {
        return 1;
    }
    voice = voice_of(pChannel, 0);
    if (voice == NULL) {
        return 1;
    }
    volume = (int)(pChannel->owner_outlet->volume / 255.0f * pChannel->volume_multiplier);
    volume = volume < 0 ? 0 : (volume > 255 ? 255 : volume);
    gain = volume * 256 / 255;
    if (volume != 0 && gain < 13) {
        gain = 13; /* 0.05, the floor platform/sdl3 has */
    }
    gl = gr = gain;
    if (volume != 0 && pChannel->spatial_sound) {
        float pan = pChannel->field_0x28;

        pan = pan < -1.0f ? -1.0f : (pan > 1.0f ? 1.0f : pan);
        /* towards one side: the other down to a quarter */
        if (pan > 0.0f) {
            gl = (int)(gain * (1.0f - 0.75f * pan));
        } else {
            gr = (int)(gain * (1.0f + 0.75f * pan));
        }
        if (gS3_callbacks.on_sample_channel_set_pan != NULL) {
            gS3_callbacks.on_sample_channel_set_pan(pChannel, pChannel->field_0x28);
        }
    }
    voice->gain_l = gl;
    voice->gain_r = gr;
    return 1;
}

int PDS3UpdateChannelFrequency(tS3_channel* pChannel) {
    audio_voice* voice;

    if (pChannel == NULL || pChannel->type != 0 || pChannel->descriptor == NULL || pChannel->descriptor->type != pChannel->type) {
        return 1;
    }
    voice = voice_of(pChannel, 0);
    if (voice == NULL || pChannel->rate <= 0) {
        return 1;
    }
    voice->step = ((uint64_t)pChannel->rate << 32) / OUT_RATE;
    return 1;
}

/* no MIDI */
int PDS3StopMidiChannel(tS3_channel* pChannel) {
    (void)pChannel;
    return 0;
}

int PDS3MuteMidiChannel(tS3_channel* pChannel) {
    (void)pChannel;
    return 0;
}

int PDS3UnmuteMidiChannel(tS3_channel* pChannel) {
    (void)pChannel;
    return 0;
}

int PDS3PauseMidiChannel(tS3_channel* pChannel) {
    (void)pChannel;
    return 0;
}

int PDS3ResumeMidiChannel(tS3_channel* pChannel) {
    (void)pChannel;
    return 0;
}

int PDS3UpdateMidiChannelPitch(tS3_channel* pChannel, int pPitch) {
    (void)pChannel;
    (void)pPitch;
    return 1;
}

int PDS3StopMidiChannelWrapper(tS3_channel* pChannel, int pArg2, int pArg3, int pArg4, int pArg5, int pArg6) {
    (void)pChannel;
    (void)pArg2;
    (void)pArg3;
    (void)pArg4;
    (void)pArg5;
    (void)pArg6;
    return 0;
}

tS3_error_codes PDS3StartMidiChannel(tS3_channel* pChannel) {
    (void)pChannel;
    return eS3_error_memory;
}

int PDS3IsMIDIStopped(tS3_channel* pChannel) {
    (void)pChannel;
    return 1;
}

/* the CD music: MUSIC/TrackNN.ogg */
int PDS3PauseCDA(volatile undefined4 pUnused_arg) {
    (void)pUnused_arg;
    if (music.playing) {
        music.paused = 1;
    }
    return 0;
}

int PDS3ResumeCDA(tS3_channel* pChannel) {
    (void)pChannel;
    music.paused = 0;
    return 0;
}

int PDS3StopCDAChannel(tS3_channel* pChannel) {
    (void)pChannel;
    close_music();
    return 0;
}

tS3_error_codes PDS3PlayCDAChannel(tS3_channel* pChannel) {
    char path[256];
    char* endptr;
    stb_vorbis* vorbis;
    stb_vorbis_info info;
    int track, error = 0;

    if (pChannel == NULL || pChannel->descriptor == NULL || pChannel->descriptor->path == NULL || !output_started) {
        return eS3_error_start_cda;
    }
    track = (int)strtoul(pChannel->descriptor->path, &endptr, 10);
    if (endptr == pChannel->descriptor->path) {
        return eS3_error_start_cda;
    }
    snprintf(path, sizeof(path), "MUSIC/Track%02d.ogg", track);
    vorbis = stb_vorbis_open_filename(carpocalypse2_fix_path_case(path), &error, NULL);
    if (vorbis == NULL) {
        return eS3_error_start_cda;
    }
    info = stb_vorbis_get_info(vorbis);
    close_music();
    pthread_mutex_lock(&lock);
    music.vorbis = vorbis;
    music.channels = info.channels;
    music.rate = (int)info.sample_rate;
    music.buffered = 0;
    music.buffer_pos = 0;
    music.frac = 0;
    music.gain = 256;
    if (pChannel->owner_outlet != NULL) {
        int v = pChannel->owner_outlet->volume;
        music.gain = (v < 0 ? 0 : (v > 255 ? 255 : v)) * 256 / 255;
    }
    music.paused = 0;
    music.playing = 1;
    pthread_mutex_unlock(&lock);
    printf("mister: music %s (%d Hz, %d channels)\n", path, music.rate, music.channels);
    return eS3_error_none;
}

void PDS3ServiceCDA(int pDelta_time) {
    tS3_outlet* o;
    tS3_channel* c;

    (void)pDelta_time;
    for (o = gS3_state.outlets; o != NULL; o = o->next) {
        for (c = o->channel_list; c != NULL; c = c->next) {
            S3ServiceChannel(c);
        }
    }
}

void PDS3UpdateCDAVolume(tS3_channel* pChannel, int pVolume) {
    (void)pChannel;
    music.gain = (pVolume < 0 ? 0 : (pVolume > 255 ? 255 : pVolume)) * 256 / 255;
}

int PDS3IsCDAPlaying(void) {
    return music.playing && music.vorbis != NULL;
}
