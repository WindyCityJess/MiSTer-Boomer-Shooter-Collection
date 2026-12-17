#!/usr/bin/env python3
"""Alien Trilogy: the 1996 PC disc's four extra CD tracks for the port's arena modes (patch_linux.py 33).

The PC disc has 16 audio tracks. PC tracks 2-13 are the PlayStation's music (the same recordings); PC tracks 14-17
are not on the PlayStation disc: TRILOGY.EXE plays them only on the ten network levels L900-L909. This copies them from
your own PC disc image (CloneCD .ccd/.img) to GameData/PS1/Music/track27.wav .. track30.wav, 44.1 kHz 16-bit stereo
like the port's other music, where the MiSTer program plays them in Survival and Extermination.
No game data is in this repository; you need your own disc. WindyCityJess, written with AI assistance, 2026-12-17.

usage: pc_arena_music.py DISC.ccd GAMEDATA_DIR     (the .img beside the .ccd)"""
import os, re, sys, wave

ccd, gamedata = sys.argv[1], sys.argv[2]
img = os.path.splitext(ccd)[0] + '.img'
text = open(ccd, encoding='latin1').read()
starts = {}
for m in re.finditer(r'Point=0x([0-9a-fA-F]+)\s+(?:.*\n)*?PLBA=(-?\d+)', text):
    starts[int(m.group(1), 16)] = int(m.group(2))
tracks = sorted(k for k in starts if k < 0xa0)
leadout = starts[0xa2]
if tracks[-1] < 17:
    raise SystemExit('%s: %d tracks, not the PC disc (17)' % (ccd, tracks[-1]))
out = os.path.join(gamedata, 'PS1', 'Music')
os.makedirs(out, exist_ok=True)
with open(img, 'rb') as f:
    for pc, port in zip((14, 15, 16, 17), (27, 28, 29, 30)):
        first = starts[pc]
        last = starts[pc + 1] - 150 if pc + 1 in starts else leadout   # the next track's 2-second pregap left out
        f.seek(first * 2352)
        pcm = f.read((last - first) * 2352)
        name = os.path.join(out, 'track%02d.wav' % port)
        with wave.open(name, 'wb') as w:
            w.setnchannels(2); w.setsampwidth(2); w.setframerate(44100); w.writeframes(pcm)
        print('PC track %d -> %s (%.1f s)' % (pc, name, len(pcm) / 4 / 44100))
