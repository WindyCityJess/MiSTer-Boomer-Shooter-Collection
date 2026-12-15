"""Corridor 8: makes the big sound effects of the set smaller. The game reads each sound into a
fixed cache buffer (patch_c8sndbuf.py: 128 KB since 2026-12-14; 32 KB before, which some of the
Freedoom sounds overran). Every 8-bit mono WAV over LIMIT bytes is brought down to 11025 Hz (an
average of each 2 or 4 samples: a simple low-pass) and every WAV loses its leading and trailing
silence. The originals go to <folder>.orig/ once (not overwritten later).
usage: shrink_sounds.py <set folder> [limit bytes, default 30000]   (works on <set>/*.wav and <set>/wavs/*.wav)
WindyCityJess, 2026-12-15, developed with the assistance of AI."""
import os, sys, glob, wave, shutil

SILENCE = 3          # |sample - 128| <= this counts as silence
KEEP = 64            # samples of silence kept at each end (no click)

def trim(data):
    a, b = 0, len(data)
    while a < b and abs(data[a] - 128) <= SILENCE: a += 1
    while b > a and abs(data[b - 1] - 128) <= SILENCE: b -= 1
    return data[max(0, a - KEEP):min(len(data), b + KEEP)]

def down(data, k):
    return bytes(sum(data[i:i + k]) // len(data[i:i + k]) for i in range(0, len(data), k))

def shrink(path, limit, backup_dir):
    with wave.open(path) as w:
        ch, width, rate, n = w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes()
        data = w.readframes(n)
    if ch != 1 or width != 1:
        return None                      # only 8-bit mono (all of the set's sounds are)
    new, newrate = trim(data), rate
    if os.path.getsize(path) > limit and rate > 11025 and rate % 11025 == 0:
        k = rate // 11025
        new, newrate = down(new, k), 11025
    if new == data and newrate == rate:
        return None
    os.makedirs(backup_dir, exist_ok=True)
    keep = os.path.join(backup_dir, os.path.basename(path))
    if not os.path.exists(keep):
        shutil.copy2(path, keep)
    before = os.path.getsize(path)
    with wave.open(path, 'wb') as w:
        w.setnchannels(1); w.setsampwidth(1); w.setframerate(newrate); w.writeframes(new)
    return before, os.path.getsize(path), rate, newrate

def main():
    folder = sys.argv[1]; limit = int(sys.argv[2]) if len(sys.argv) > 2 else 30000
    for d in (folder, os.path.join(folder, 'wavs')):
        for f in sorted(glob.glob(os.path.join(d, '*.wav'))):
            r = shrink(f, limit, d.rstrip('/\\') + '.orig' if d != folder else os.path.join(folder, 'wavs.orig.root'))
            if r and r[0] != r[1]:
                print('%-40s %6d -> %6d  %d Hz -> %d Hz' % (os.path.relpath(f, folder), r[0], r[1], r[2], r[3]))

if __name__ == '__main__':
    main()
