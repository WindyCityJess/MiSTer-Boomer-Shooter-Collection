#!/usr/bin/env python3
"""x360_sounds.py <unpacked Xbox 360 package> <out folder> [--ffmpeg <path>]

The recorded sounds of the Xbox Live Arcade Smash T.V. as plain 16-bit mono WAV files, for the port's sample sound.
That version does not emulate the arcade's sound board: it plays a recording for every sound command the game sends.

  <package>/sr_smash/*.wav  (from classic/smash.sr, sr_extract.py): effects and speech, already WAV; the first two
                            characters of a name are the sound command in hex (C4shot.wav = command 0xC4).
  <package>/media/Music.xwb: the tunes, an XACT wave bank (version 23, big-endian) of XMA streams; Music.xsb has the
                            cue names in the same order, again starting with the command (01TUNE2, 0DBUYMSC ...).

Out: sfx_<code>.wav and music_<code>.wav (ffmpeg decodes the XMA; each stream is wrapped in a RIFF header with the
XMA1 format block), and sounds.txt listing them. The player's own game data: nothing made here belongs in the
repository. WindyCityJess 2026-12-18. Developed with the assistance of AI.
"""
import shutil
import struct
import subprocess
import sys
from pathlib import Path


def cue_names(xsb):
    names, cur = [], b""
    for b in xsb + b"\0":
        if 32 <= b < 127:
            cur += bytes([b])
        else:
            if len(cur) >= 5 and all(c in b"0123456789ABCDEF" for c in cur[:2]):
                names.append(cur.decode())
            cur = b""
    return names


def riff_xma1(data, rate, channels):
    fmt = struct.pack("<HHHHHBB", 0x165, 16, 0, 0, 1, 0, 2)
    fmt += struct.pack("<IIIIBBH", 0, rate, 0, 0, 0, channels, 0x0002 if channels == 1 else 0x0003)
    body = b"WAVE" + b"fmt " + struct.pack("<I", len(fmt)) + fmt + b"data" + struct.pack("<I", len(data)) + data
    return b"RIFF" + struct.pack("<I", len(body)) + body


def main():
    root, out = Path(sys.argv[1]), Path(sys.argv[2])
    ffmpeg = sys.argv[sys.argv.index("--ffmpeg") + 1] if "--ffmpeg" in sys.argv else "ffmpeg"
    out.mkdir(parents=True, exist_ok=True)
    listing = []
    for wav in sorted((root / "sr_smash").glob("*.wav")):
        code = wav.name[:2].upper()
        target = out / f"sfx_{code}.wav"
        # the archive's ".wav" files are bare samples, 16-bit big-endian mono at 44.1 kHz (the directory line says
        # "1 44100 16"): byte-swapped and given a WAV header
        raw = wav.read_bytes()
        raw = raw[:len(raw) & ~1]
        swapped = bytearray(len(raw))
        swapped[0::2] = raw[1::2]
        swapped[1::2] = raw[0::2]
        header = b"RIFF" + struct.pack("<I", 36 + len(swapped)) + b"WAVEfmt " + struct.pack("<IHHIIHH", 16, 1, 1, 44100, 88200, 2, 16)
        target.write_bytes(header + b"data" + struct.pack("<I", len(swapped)) + bytes(swapped))
        listing.append(f"sfx {code} {target.name} {wav.name}")
    d = (root / "media/Music.xwb").read_bytes()
    segs = [struct.unpack(">II", d[8 + i * 8:16 + i * 8]) for i in range(5)]
    bank = segs[0][0]
    count = struct.unpack(">I", d[bank + 4:bank + 8])[0]
    meta = struct.unpack(">I", d[bank + 72:bank + 76])[0]
    names = cue_names((root / "media/Music.xsb").read_bytes())
    if len(names) != count:
        sys.exit(f"{count} wave bank entries but {len(names)} cue names: {names}")
    for i in range(count):
        e = d[segs[1][0] + i * meta:segs[1][0] + (i + 1) * meta]
        flags_duration, fmt, offset, length = struct.unpack(">IIII", e[:16])
        # the format word's bit fields in this old bank version, from the bottom: tag 1 (1 = XMA), channels 3, rate 18
        channels = (fmt >> 1) & 7 or 1
        rate = (fmt >> 4) & 0x3FFFF
        if "--verbose" in sys.argv:
            print(f"  format word {fmt:08x}: tag {fmt & 1} channels {channels} rate {rate}")
        code = names[i][:2].upper()
        raw = out / f"music_{code}.xma.wav"
        raw.write_bytes(riff_xma1(d[segs[4][0] + offset:segs[4][0] + offset + length], rate, channels))
        target = out / f"music_{names[i]}.wav".replace("~", "_")
        result = subprocess.run([ffmpeg, "-hide_banner", "-loglevel", "error", "-y", "-i", str(raw), "-ac", "1",
                                 "-c:a", "pcm_s16le", str(target)], capture_output=True, text=True)
        ok = result.returncode == 0 and target.exists()
        seconds = (target.stat().st_size - 44) / 2 / rate if ok else 0
        print(f"{names[i]:10s} rate {rate} channels {channels} samples {flags_duration >> 4} -> "
              f"{'%.1f s' % seconds if ok else 'FAILED ' + result.stderr.strip()[:200]}")
        raw.unlink()
        if ok:
            listing.append(f"music {code} {target.name} {names[i]}")
    (out / "sounds.txt").write_text("\n".join(listing) + "\n")
    print(len(listing), "sounds in", out)


main()
