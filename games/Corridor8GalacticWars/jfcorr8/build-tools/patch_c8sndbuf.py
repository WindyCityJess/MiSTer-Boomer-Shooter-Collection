"""Corridor 8: each sound effect is read into one of 16 cache buffers of 32 KB (SNDBUFSIZE), and
SND_loadSampleFile read the whole WAV with no size check. The prototype's sounds fit; the Freedoom
sounds of the port (replace_doom.py) do not all: the doors are 36 KB, a few others 40-110 KB. A
bigger file wrote past its buffer into the next one, whose first bytes are another sound's
_SOS_SAMPLE, so when that sound ended the mixer called its pfnSampleDone = garbage (crashes on les2,
SS1 2026-12-14, found with the debug build of patch_c8mvtrap.py). The buffers are now 128 KB
and a file never fills more than its buffer (the sound's length is cut to what was read).
usage: patch_c8sndbuf.py <tree>   (in q_c8full.sh; on a fresh tree)
WindyCityJess, 2026-12-14, developed with the assistance of AI."""
import os, sys
p = os.path.join(sys.argv[1], 'src', 'corr7snd.c')
s = open(p, encoding='latin1', newline='').read()

def sub(old, new, count=1):
    global s
    n = s.count(old)
    if n != count:
        sys.exit('patch_c8sndbuf: %d matches (want %d) for %r' % (n, count, old[:60]))
    s = s.replace(old, new)

sub('#define   SNDBUFSIZE               32768L', '#define   SNDBUFSIZE               131072L   // 128 KB: the Freedoom sounds are up to 110 KB (2026-12-14)')
clamp = '\n{0}if (wSize > SNDBUFSIZE-sizeof(_SOS_SAMPLE)) {{   // never past the buffer (2026-12-14)\n{0}     wSize=SNDBUFSIZE-sizeof(_SOS_SAMPLE);\n{0}}}'
sub('               wSize=lseek(hFile,0,SEEK_END);\n               lseek(hFile,0,SEEK_SET);',
    '               wSize=lseek(hFile,0,SEEK_END);\n               lseek(hFile,0,SEEK_SET);' + clamp.format(' ' * 15))
sub('          wSize=klseek(hFile,0,SEEK_END);\n          klseek(hFile,0,SEEK_SET);',
    '          wSize=klseek(hFile,0,SEEK_END);\n          klseek(hFile,0,SEEK_SET);' + clamp.format(' ' * 10))
sub('          pSample->wLength=pWaveHeader->dwDataLength-sizeof(_WAVHEADER);',
    '          pSample->wLength=pWaveHeader->dwDataLength-sizeof(_WAVHEADER);\n'
    '          if (pSample->wLength > wSize-sizeof(_WAVHEADER)) {   // no more than was read (2026-12-14)\n'
    '               pSample->wLength=wSize-sizeof(_WAVHEADER);\n'
    '          }')
open(p, 'w', encoding='latin1', newline='').write(s)
print('patch_c8sndbuf: done')
