// rt_audio.c: the Xbox 360's sound calls of the translated program.
//
// The program's own mixer (XAudio / XACT, linked into it) registers a "render driver client": a routine the
// system calls whenever it wants the next block of sound, which the routine then hands over with
// XAudioSubmitRenderDriverFrame: 256 sample frames of six channels (front left and right, centre, low
// frequency, back left and right), 32-bit floats, 48 kHz. Here a thread asks for a block every 5.33 ms, mixes the
// six channels down to stereo and gives them to the host's sound output (rt_audio_out: a WAV file on the PC).
// The console's XMA decoder (compressed music) is hardware; its calls are answered so that the program goes on,
// but nothing is decoded yet: the music is silent.
// MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
#include "rt.h"
#include <stdlib.h>
#include <time.h>

void rt_prepare_thread(GuestThread* t);

static uint32_t client_callback, client_argument;
static GuestThread audio_thread;
static FILE* wav;
static uint32_t wav_frames;
static unsigned blocks;
// the front end's sound output, when there is one: stereo frames of 16 bits at the given rate
void (*rt_audio_sink)(const int16_t* stereo, unsigned frames, unsigned rate);
static unsigned out_rate = 48000;
int rt_audio_sink_paces;                // the sink waits for the sound device itself: no sleep here
int rt_rec_init(void);
void rt_rec_mix(int16_t* out16, unsigned count);
extern int rt_rec_on;

// the host's output: 256 stereo frames of 16 bits at 48 kHz. On the PC: RT_AUDIO_WAV=<file>.
static void rt_audio_out(const int16_t* stereo, unsigned frames) {
    if (rt_audio_sink) rt_audio_sink(stereo, frames, out_rate);
    if (!wav) return;
    fwrite(stereo, 4, frames, wav);
    wav_frames += frames;
    if ((wav_frames & 0x3FFF) < frames) {          // the header kept right as the file grows
        long at = ftell(wav);
        uint32_t bytes = wav_frames * 4, riff = bytes + 36;
        fseek(wav, 4, SEEK_SET); fwrite(&riff, 4, 1, wav);
        fseek(wav, 40, SEEK_SET); fwrite(&bytes, 4, 1, wav);
        fseek(wav, at, SEEK_SET);
        fflush(wav);
    }
}

// the recordings in place of the program's mixer (rt_recsound.c): 441 frames every 10 ms, no guest code at all
static void* recorded_host_thread(void* arg) {
    (void)arg;
    uint64_t next = rt_now_ns();
    for (;;) {
        int16_t mono[441], stereo[882];
        next += 10000000;
        uint64_t now = rt_now_ns();
        if (rt_audio_sink && rt_audio_sink_paces) next = now;
        else if (next < now) next = now;
        else { struct timespec ts = {0, (long)(next - now)}; nanosleep(&ts, NULL); }
        rt_rec_mix(mono, 441);
        for (int i = 0; i < 441; i++) stereo[i * 2] = stereo[i * 2 + 1] = mono[i];
        rt_audio_out(stereo, 441);
    }
    return NULL;
}

static void* audio_host_thread(void* arg) {
    (void)arg;
    pthread_mutex_lock(&rt_gil);
    audio_thread.id = 1001;
    rt_prepare_thread(&audio_thread);
    pthread_mutex_unlock(&rt_gil);
    uint64_t next = rt_now_ns();
    for (;;) {
        next += 5333333;                            // 256 frames at 48 kHz
        uint64_t now = rt_now_ns();
        if (next < now) next = now;                 // fallen behind: no burst to catch up
        else { struct timespec ts = {0, (long)(next - now)}; nanosleep(&ts, NULL); }
        pthread_mutex_lock(&rt_gil);
        rt_thread = &audio_thread;
        if (client_callback) {
            PPC* s = &audio_thread.state;
            uint64_t r1 = s->r[1];
            s->r[3] = client_argument;
            ppc_call(s, client_callback);
            s->r[1] = r1;
        }
        pthread_mutex_unlock(&rt_gil);
    }
    return NULL;
}

static void XAudioRegisterRenderDriverClient(PPC* s) {     // (callback block*: routine, argument; driver*)
    client_callback = M32(A(0));
    client_argument = M32(A(0) + 4);
    W32(A(1), 0x41550000u);
    fprintf(stderr, "audio: render driver client: routine %08x, argument %08x\n", client_callback, client_argument);
    static int started;
    if (!started) {
        started = 1;
        const char* path = getenv("RT_AUDIO_WAV");
        if (path && (wav = fopen(path, "wb"))) {
            static const uint8_t header[44] = {'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 2, 0,
                                               0x80, 0xBB, 0, 0, 0x00, 0xEE, 0x02, 0, 4, 0, 16, 0, 'd', 'a', 't', 'a', 0, 0, 0, 0};
            fwrite(header, 1, 44, wav);
        }
        pthread_t host;
        if (rt_rec_init()) {
            // the recordings: the program's mixer is never asked for a block, so it mixes nothing
            out_rate = 44100;
            if (wav) { uint32_t rate = 44100, bytes = 44100 * 4; fseek(wav, 24, SEEK_SET); fwrite(&rate, 4, 1, wav); fwrite(&bytes, 4, 1, wav); fseek(wav, 44, SEEK_SET); }
            pthread_create(&host, NULL, recorded_host_thread, NULL);
        } else
            pthread_create(&host, NULL, audio_host_thread, NULL);
    }
    RET(0);
}
static void XAudioUnregisterRenderDriverClient(PPC* s) { client_callback = 0; RET(0); }
static void XAudioSubmitRenderDriverFrame(PPC* s) {        // (driver, samples*: six channels of 256 floats each)
    uint32_t p = A(1);
    int16_t out[512];
    float peak = 0;
    for (int i = 0; i < 256; i++) {
        float ch[6];
        for (int c = 0; c < 6; c++) { uint32_t u = M32(p + (uint32_t)(c * 256 + i) * 4); memcpy(&ch[c], &u, 4); }
        float l = ch[0] + 0.707f * ch[2] + 0.5f * ch[3] + 0.707f * ch[4];
        float r = ch[1] + 0.707f * ch[2] + 0.5f * ch[3] + 0.707f * ch[5];
        if (l > peak) peak = l;
        if (-l > peak) peak = -l;
        l *= 32767.0f; r *= 32767.0f;
        out[i * 2] = (int16_t)(l > 32767 ? 32767 : l < -32768 ? -32768 : l);
        out[i * 2 + 1] = (int16_t)(r > 32767 ? 32767 : r < -32768 ? -32768 : r);
    }
    rt_audio_out(out, 256);
    if (++blocks == 1 || blocks % 3750 == 0) fprintf(stderr, "audio: block %u (peak of this one %.3f)\n", blocks, (double)peak);
    RET(0);
}
static void XAudioGetVoiceCategoryVolumeChangeMask(PPC* s) { W32(A(1), 0); RET(0); }
static void XAudioGetVoiceCategoryVolume(PPC* s) { s->f[1].d = 1.0; RET(0); }

// the XMA decoder: a context block per stream; every buffer handed over is "used up" at once and nothing comes out
static void XMACreateContext(PPC* s) {
    uint32_t context = rt_alloc_physical(64, 64);
    W32(A(0), context);
    RET(0);
}
static void zero(PPC* s) { RET(0); }
static void XMAIsBufferValid(PPC* s) { RET(0); }          // input used up, no output waiting

const ImportEntry rt_audio_imports[] = {
    {"XAudioRegisterRenderDriverClient", XAudioRegisterRenderDriverClient},
    {"XAudioUnregisterRenderDriverClient", XAudioUnregisterRenderDriverClient},
    {"XAudioSubmitRenderDriverFrame", XAudioSubmitRenderDriverFrame},
    {"XAudioGetVoiceCategoryVolumeChangeMask", XAudioGetVoiceCategoryVolumeChangeMask},
    {"XAudioGetVoiceCategoryVolume", XAudioGetVoiceCategoryVolume},
    {"XMACreateContext", XMACreateContext}, {"XMAInitializeContext", zero}, {"XMAReleaseContext", zero},
    {"XMAEnableContext", zero}, {"XMADisableContext", zero}, {"XMABlockWhileInUse", zero}, {"XMASetLoopData", zero},
    {"XMAGetOutputBufferWriteOffset", zero}, {"XMASetOutputBufferReadOffset", zero}, {"XMAGetOutputBufferReadOffset", zero},
    {"XMASetOutputBufferValid", zero}, {"XMASetInputBuffer0Valid", zero}, {"XMASetInputBuffer1Valid", zero},
    {"XMASetInputBuffer0", zero}, {"XMASetInputBuffer1", zero}, {"XMASetInputBufferReadOffset", zero},
    {"XMAIsOutputBufferValid", XMAIsBufferValid}, {"XMAIsInputBuffer0Valid", XMAIsBufferValid}, {"XMAIsInputBuffer1Valid", XMAIsBufferValid},
    {NULL, NULL}};
