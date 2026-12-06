/* The music as the game plays it: sound_fill() runs for `secs` seconds as the audio thread does, every MIDI message
 * it sends is recorded at its audio frame and written as a standard MIDI file (1 tick = 1 ms), for a synthesizer on
 * the PC (FluidSynth with the SS1's SoundFont) to render. It also checks the notes: every note-on ends.
 * usage: music_render <GAMEDATA> <song.HMI> <secs> <out.mid> [fs] */
#include "xn.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static long s_block;
static struct { long frame; int st, d1, d2; } *s_ev;
static int s_n, s_cap, s_on[16][128], s_ons, s_offs;

static void rec(int ahead, int st, int d1, int d2) {
    if (s_n == s_cap) { s_cap = s_cap ? s_cap * 2 : 4096; s_ev = realloc(s_ev, sizeof *s_ev * s_cap); }
    s_ev[s_n].frame = s_block + ahead; s_ev[s_n].st = st; s_ev[s_n].d1 = d1; s_ev[s_n].d2 = d2; s_n++;
    if ((st & 0xF0) == 0x90 && d2) { s_on[st & 15][d1 & 127]++; s_ons++; }
    else if ((st & 0xF0) == 0x80 || ((st & 0xF0) == 0x90 && !d2)) { if (s_on[st & 15][d1 & 127] > 0) s_on[st & 15][d1 & 127]--; s_offs++; }
}

static void varlen(FILE *f, unsigned long v) {
    unsigned char b[5]; int n = 0;
    b[n++] = v & 0x7F;
    while (v >>= 7) b[n++] = 0x80 | (v & 0x7F);
    while (n--) fputc(b[n], f);
}

int main(int argc, char **argv) {
    static uint32_t buf[512];
    int secs, i, hanging = 0, c, k;
    long last = 0, len_pos, end;
    FILE *f;
    if (argc < 5) return 2;
    snprintf(g_datadir, sizeof g_datadir, "%s", argv[1]); g_game = argc > 5 ? GAME_FSHOCK : GAME_SKYNET;
    secs = atoi(argv[3]);
    g_midi_out = rec;
    music_play(argv[2]);
    for (s_block = 0; s_block < 44100L * secs; s_block += 512) sound_fill(buf, 512);
    f = fopen(argv[4], "wb");
    fwrite("MThd\0\0\0\6\0\0\0\1\x01\xF4", 1, 14, f);   /* format 0, one track, 500 ticks a beat: at 120 bpm 1 tick = 1 ms */
    fwrite("MTrk\0\0\0\0", 1, 8, f);
    len_pos = ftell(f);
    for (i = 0; i < s_n; i++) {
        long ms = s_ev[i].frame * 1000L / 44100L;
        int hi = s_ev[i].st & 0xF0;
        varlen(f, (unsigned long)(ms - last)); last = ms;
        fputc(s_ev[i].st, f); fputc(s_ev[i].d1, f);
        if (hi != 0xC0 && hi != 0xD0) fputc(s_ev[i].d2, f);
    }
    fputc(0, f); fputc(0xFF, f); fputc(0x2F, f); fputc(0, f);
    end = ftell(f);
    fseek(f, len_pos - 4, SEEK_SET);
    { unsigned long l = (unsigned long)(end - len_pos); fputc((int)(l >> 24), f); fputc((int)(l >> 16) & 255, f); fputc((int)(l >> 8) & 255, f); fputc((int)l & 255, f); }
    fclose(f);
    for (c = 0; c < 16; c++) for (k = 0; k < 128; k++) hanging += s_on[c][k];
    printf("%s: %d MIDI messages in %d s, %d note-ons, %d note-offs, %d notes still sounding at the end -> %s\n", argv[2], s_n, secs, s_ons, s_offs, hanging, argv[4]);
    return 0;
}
