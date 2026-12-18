#!/usr/bin/env python3
"""Convert PS2 .vag sound effects (Sony ADPCM, "VAGp" header) to 16-bit mono .wav.

Usage: vag2wav.py <outdir> <file-or-folder> [...]
Output is <outdir>/<container>/<name>.wav, where <container> is the folder the .vag was in.
"""
import array
import os
import struct
import sys
import wave

COEF = ((0, 0), (60, 0), (115, -52), (98, -55), (122, -60))


def decode(d):
    if d[:4] != b"VAGp":
        raise ValueError("not a VAGp file")
    size, rate = struct.unpack_from(">II", d, 12)
    name = d[32:48].split(b"\0")[0].decode("latin-1")
    out = array.array("h")
    s1 = s2 = 0
    end = min(len(d), 48 + size)
    o = 48
    while o + 16 <= end:
        shift, filt = d[o] & 15, d[o] >> 4
        flags = d[o + 1]
        if flags == 7:          # end marker block, no samples
            break
        f0, f1 = COEF[filt] if filt < 5 else (0, 0)
        for i in range(2, 16):
            for nib in (d[o + i] & 15, d[o + i] >> 4):
                if nib >= 8:
                    nib -= 16
                s = ((nib << 12) >> shift) + ((s1 * f0 + s2 * f1 + 32) >> 6)
                s = -32768 if s < -32768 else 32767 if s > 32767 else s
                out.append(s)
                s2, s1 = s1, s
        o += 16
        if flags & 1:           # last block
            break
    return rate, name, out


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 1
    outdir = sys.argv[1]
    files = []
    for a in sys.argv[2:]:
        if os.path.isdir(a):
            for root, _, names in os.walk(a):
                files += [os.path.join(root, n) for n in sorted(names) if n.lower().endswith(".vag")]
        else:
            files.append(a)
    total = 0.0
    for p in files:
        with open(p, "rb") as f:
            rate, name, pcm = decode(f.read())
        dest = os.path.join(outdir, os.path.basename(os.path.dirname(p)),
                            os.path.splitext(os.path.basename(p))[0] + ".wav")
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        with wave.open(dest, "wb") as w:
            w.setnchannels(1)
            w.setsampwidth(2)
            w.setframerate(rate)
            w.writeframes(pcm.tobytes())
        total += len(pcm) / rate
    print("converted %d file(s), %.1f s of audio, to %s" % (len(files), total, outdir))
    return 0


if __name__ == "__main__":
    sys.exit(main())
