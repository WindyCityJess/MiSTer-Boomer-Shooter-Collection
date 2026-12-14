// SPDX-License-Identifier: GPL-2.0-or-later
// Part of Hybrid_MiSTer (hps/LICENSE).
//
// A hybrid game that mixes its sound with SDL_mixer, on the Pinedra GPU core
// (pinedra/mister_pinedra_sdl.h renames its Mix_OpenAudio() to this): SDL_mixer
// is the one writer of /dev/MrAudio there, so the library's own sound (the FM
// chip's music, the MIDI synthesizer) is added after its mix. Linked only into
// a game that links SDL_mixer.
// WindyCityJess, 2026-12-14; written with the assistance of AI.

#define MISTER_PINEDRA_SDL_IMPLEMENTATION 1

#include <SDL.h>
#include <SDL_mixer.h>

void MH_PndSDL_MixLibrary(Uint8* stream, int len, int rate, int channels, SDL_AudioFormat format);
int MH_PndSDL_Mix_OpenAudio(int frequency, Uint16 format, int channels, int chunksize);

static int mix_rate, mix_channels;
static Uint16 mix_format;

static void SDLCALL post_mix(void* udata, Uint8* stream, int len) {
    (void)udata;
    MH_PndSDL_MixLibrary(stream, len, mix_rate, mix_channels, mix_format);
}

int MH_PndSDL_Mix_OpenAudio(int frequency, Uint16 format, int channels, int chunksize) {
    int r = Mix_OpenAudio(frequency, format, channels, chunksize);

    if (r == 0 && Mix_QuerySpec(&mix_rate, &mix_format, &mix_channels)) {
        Mix_SetPostMix(post_mix, NULL);
    }
    return r;
}
