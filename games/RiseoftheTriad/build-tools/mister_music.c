/* Rise of the Triad (rottexpr) on the MiSTer: the music through jfaudiolib's MiSTer driver.
 *
 * rottexpr plays its MIDI lumps with SDL_mixer (dukemusc.c), which on the MiSTer has no synthesizer.
 * The hybrid core has one (and an FM chip, and an MT32-pi): jfaudiolib's driver_misterfm.c, the one
 * Shadow Warrior, TekWar and Corridor 8 use on the jfSW core, plays a standard MIDI file on them. This
 * file is rottexpr's music.h API over jfaudiolib's music.c, whose MUSIC_* symbols are renamed JFA_* at
 * link time (objcopy --redefine-syms) because the two APIs share names with different signatures.
 * The driver's clock is the audio callback: audiolib/dsl.c calls MisterFMDrv_Advance() there. */
#include <stddef.h>
#include "SDL2/SDL.h"
#ifndef cdecl
#define cdecl
#endif
#include "music.h"

enum { JFA_ASS_MisterFM = 8 };   /* sndcards.h of jfaudiolib: ASS_NoSound 0 .. ASS_MisterFM (checked at build) */
extern int   JFA_MUSIC_ErrorCode;
extern const char *JFA_MUSIC_ErrorString(int ErrorNumber);
extern int   JFA_MUSIC_Init(int SoundCard, const char *params);
extern int   JFA_MUSIC_Shutdown(void);
extern void  JFA_MUSIC_SetMaxFMMidiChannel(int channel);
extern void  JFA_MUSIC_SetVolume(int volume);
extern void  JFA_MUSIC_SetMidiChannelVolume(int channel, int volume);
extern void  JFA_MUSIC_ResetMidiChannelVolumes(void);
extern int   JFA_MUSIC_GetVolume(void);
extern void  JFA_MUSIC_SetLoopFlag(int loopflag);
extern int   JFA_MUSIC_SongPlaying(void);
extern void  JFA_MUSIC_Continue(void);
extern void  JFA_MUSIC_Pause(void);
extern int   JFA_MUSIC_StopSong(void);
extern int   JFA_MUSIC_PlaySong(void *song, unsigned int length, int loopflag);
extern void  JFA_MUSIC_SetContext(int context);
extern int   JFA_MUSIC_GetContext(void);
extern void  JFA_MUSIC_SetSongTick(unsigned int PositionInTicks);
extern void  JFA_MUSIC_SetSongTime(unsigned int milliseconds);
extern void  JFA_MUSIC_SetSongPosition(int measure, int beat, int tick);
extern void  JFA_MUSIC_GetSongPosition(void *pos);
extern void  JFA_MUSIC_GetSongLength(void *pos);
extern int   JFA_MUSIC_FadeVolume(int tovolume, int milliseconds);
extern int   JFA_MUSIC_FadeActive(void);
extern void  JFA_MUSIC_StopFade(void);
extern void  JFA_MUSIC_RerouteMidiChannel(int channel, int (*function)(int event, int c1, int c2));
extern void  JFA_MUSIC_RegisterTimbreBank(unsigned char *timbres);

static int started = 0;

char *MUSIC_ErrorString(int ErrorNumber) { return (char *)JFA_MUSIC_ErrorString(ErrorNumber); }
int MUSIC_Init(int SoundCard, int Address)
{
    int r;
    (void)SoundCard; (void)Address;
    SDL_InitSubSystem(SDL_INIT_AUDIO);   /* the hybrid library attaches to the core with SDL's audio: before the driver looks for the chip */
    r = JFA_MUSIC_Init(JFA_ASS_MisterFM, "");
    started = (r == MUSIC_Ok);
    return r;
}
int MUSIC_Shutdown(void) { if (!started) return MUSIC_Ok; started = 0; return JFA_MUSIC_Shutdown(); }
void MUSIC_SetMaxFMMidiChannel(int channel) { JFA_MUSIC_SetMaxFMMidiChannel(channel); }
void MUSIC_SetVolume(int volume) { if (started) JFA_MUSIC_SetVolume(volume); }
void MUSIC_SetMidiChannelVolume(int channel, int volume) { if (started) JFA_MUSIC_SetMidiChannelVolume(channel, volume); }
void MUSIC_ResetMidiChannelVolumes(void) { if (started) JFA_MUSIC_ResetMidiChannelVolumes(); }
int MUSIC_GetVolume(void) { return started ? JFA_MUSIC_GetVolume() : 0; }
void MUSIC_SetLoopFlag(int loopflag) { JFA_MUSIC_SetLoopFlag(loopflag); }
int MUSIC_SongPlaying(void) { return started ? JFA_MUSIC_SongPlaying() : 0; }
void MUSIC_Continue(void) { if (started) JFA_MUSIC_Continue(); }
void MUSIC_Pause(void) { if (started) JFA_MUSIC_Pause(); }
int MUSIC_StopSong(void) { return started ? JFA_MUSIC_StopSong() : MUSIC_Ok; }
int MUSIC_PlaySong(char *song, int loopflag) { (void)song; (void)loopflag; return MUSIC_Error; }   /* rottexpr plays lumps */
int MUSIC_PlaySongROTT(char *song, int size, int loopflag)
{
    if (!started || song == NULL || size <= 0) return MUSIC_Error;
    return JFA_MUSIC_PlaySong(song, (unsigned int)size, loopflag ? 1 : 0);
}
void MUSIC_SetContext(int context) { JFA_MUSIC_SetContext(context); }
int MUSIC_GetContext(void) { return JFA_MUSIC_GetContext(); }
void MUSIC_SetSongTick(unsigned long PositionInTicks) { if (started) JFA_MUSIC_SetSongTick((unsigned int)PositionInTicks); }
void MUSIC_SetSongTime(unsigned long milliseconds) { if (started) JFA_MUSIC_SetSongTime((unsigned int)milliseconds); }
void MUSIC_SetSongPosition(int measure, int beat, int tick) { if (started) JFA_MUSIC_SetSongPosition(measure, beat, tick); }
void MUSIC_GetSongPosition(songposition *pos) { if (started) JFA_MUSIC_GetSongPosition(pos); else { pos->tickposition = pos->milliseconds = 0; pos->measure = pos->beat = pos->tick = 0; } }
void MUSIC_GetSongLength(songposition *pos) { if (started) JFA_MUSIC_GetSongLength(pos); else { pos->tickposition = pos->milliseconds = 0; pos->measure = pos->beat = pos->tick = 0; } }
int MUSIC_FadeVolume(int tovolume, int milliseconds) { return started ? JFA_MUSIC_FadeVolume(tovolume, milliseconds) : MUSIC_Ok; }
int MUSIC_FadeActive(void) { return started ? JFA_MUSIC_FadeActive() : 0; }
void MUSIC_StopFade(void) { if (started) JFA_MUSIC_StopFade(); }
void MUSIC_RerouteMidiChannel(int channel, int (*function)(int event, int c1, int c2)) { JFA_MUSIC_RerouteMidiChannel(channel, function); }
void MUSIC_RegisterTimbreBank(unsigned char *timbres) { JFA_MUSIC_RegisterTimbreBank(timbres); }
