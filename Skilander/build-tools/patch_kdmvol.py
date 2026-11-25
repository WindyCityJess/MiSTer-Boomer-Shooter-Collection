"""Skilander on the MiSTer (2026-11-19): maxbuild's volume groups on Ken's KDM sound engine
(kdmsound.c from jfbuild's kenbuild). maxbuild added setvolume(group, 0..64): group 0 scales
the music's notes, group 1 the waves wsay() starts (the scripts fade the music with it,
mute it with silencemusic). Declared in kdmsound.h.
usage: patch_kdmvol.py <port src dir with kdmsound.c and kdmsound.h>  (idempotent)"""
import os, sys
d = sys.argv[1]

def edit(name, pairs):
    p = os.path.join(d, name); s = open(p, encoding='utf-8', errors='replace').read()
    for old, new in pairs:
        if new in s: continue
        assert s.count(old) == 1, (name, old[:60], s.count(old))
        s = s.replace(old, new)
    open(p, 'w', encoding='utf-8', newline='\n').write(s); print('patched', name)

edit('kdmsound.c', [
    ('''static char digistat = 0, musistat = 0;
''', '''static char digistat = 0, musistat = 0;

// maxbuild: volume groups, 0 music, 1 waves, 2 unused; 0..64
static int chgroupvol[3] = { 64, 64, 64 };
void setvolume(int chgroup, int vol)
{
    if ((unsigned)chgroup > 2) return;
    if (vol > 64) vol = 64;
    if (vol < 0) vol = 0;
    chgroupvol[chgroup] = vol;
}
'''),
    ('''            startwave(i,(dafreq*11025)/samplerate,volume1,volume2,0L,0L,0L);
''', '''            startwave(i,(dafreq*11025)/samplerate,(volume1*chgroupvol[1])>>6,(volume2*chgroupvol[1])>>6,0L,0L,0L);
'''),
    ('''                    startwave(j,k,ntvol1[notecnt],ntvol2[notecnt],ntfrqeff[notecnt],ntvoleff[notecnt],ntpaneff[notecnt]);
''', '''                    startwave(j,k,(ntvol1[notecnt]*chgroupvol[0])>>6,(ntvol2[notecnt]*chgroupvol[0])>>6,ntfrqeff[notecnt],ntvoleff[notecnt],ntpaneff[notecnt]);
'''),
])
edit('kdmsound.h', [
    ('''void musicoff(void);
''', '''void musicoff(void);
void setvolume(int chgroup, int vol);   // maxbuild: 0 music, 1 waves; 0..64
int kdmticbytes(void);                  // bytes of one 120 Hz tick of output (0 before initkdm)
'''),
])

# The mixer writes whole 120 Hz ticks: a callback buffer that is not a multiple of a
# tick overflowed SDL's buffer on the MiSTer (its audio driver picks its own buffer
# size; kenbuild asked for exactly one tick and the desktop drivers obliged). The
# backend now mixes tick by tick into its own buffer and hands SDL exactly what it asked for.
edit('kdmsound.c', [
    ('''void preparekdmsndbuf(unsigned char *sndoffsplc, int sndbufsiz)
{''', '''int kdmticbytes(void)
{
    return bytespertic * numspeakers * bytespersample;
}

void preparekdmsndbuf(unsigned char *sndoffsplc, int sndbufsiz)
{'''),
])
edit('kdmsound_sdl2.c', [
    ('''static void preparesndbuf(void *udata, Uint8 *sndoffsplc, int sndbufsiz)
{
    (void)udata;

    preparekdmsndbuf(sndoffsplc, sndbufsiz);
}''', '''static void preparesndbuf(void *udata, Uint8 *sndoffsplc, int sndbufsiz)
{
    // MiSTer: one tick at a time into our own buffer, then exactly sndbufsiz bytes out
    static Uint8 tick[65536];
    static int tickfill = 0, tickpos = 0;
    int ticbytes = kdmticbytes();

    (void)udata;
    if (ticbytes <= 0 || ticbytes > (int)sizeof tick) {
        SDL_memset(sndoffsplc, 0, sndbufsiz);
        return;
    }
    while (sndbufsiz > 0) {
        int n;
        if (tickpos >= tickfill) {
            preparekdmsndbuf(tick, ticbytes);
            tickfill = ticbytes;
            tickpos = 0;
        }
        n = tickfill - tickpos;
        if (n > sndbufsiz) n = sndbufsiz;
        SDL_memcpy(sndoffsplc, tick + tickpos, n);
        tickpos += n;
        sndoffsplc += n;
        sndbufsiz -= n;
    }
}'''),
])
print('kdm volume groups + tick-safe backend OK')
