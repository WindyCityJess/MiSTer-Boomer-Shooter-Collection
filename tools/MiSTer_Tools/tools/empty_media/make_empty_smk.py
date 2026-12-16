#!/usr/bin/env python3
"""make_empty_smk.py [out.smk]: write an "empty" Smacker film: a valid SMK2 file of one 16 x 16 frame that plays
for a hundredth of a second, with no sound.

For games whose company logo films cannot be skipped: put this file in place of the logo film (keep the original
beside it) and the game finds a well-formed film that is over at once. A zero-byte or missing file is not the same
thing: a game that opens its films in a row may stop at the first one that will not open, intro included.

The idea and the header are WindyCityJess's (2026-12-16). Two things were changed from that first recipe after
trying it on a decoder:
  - the header has five 32-bit fields between the signature and the audio sizes (width, height, frames, frame
    rate, flags), 104 bytes in all;
  - the four Huffman trees are present. A file whose trees are marked "not present" (that recipe, and also the
    640 x 480 blank.smk that circulates on the net) is refused by libsmacker, the open decoder that Dethrace,
    and so Carmageddon here, uses. Each tree here is the smallest there is: one leaf.

The one frame has no palette record and four bytes of picture data that are never read: its type tree's single leaf is the code "skip
128 blocks", so a decoder that asks for the frame's first block type gets "nothing changes" for more blocks than
the 16 the picture has, without reading a bit.

Checked with libsmacker: tests/check_empty_smk.c opens the file, reads its frame and closes it (README.md).

This project was developed with the assistance of AI.
"""
import struct
import sys


class Bits:
    """Smacker's bit order: the first bit is bit 0 of the first byte."""
    def __init__(self):
        self.bits = []

    def put(self, value, count=1):
        for i in range(count):
            self.bits.append((value >> i) & 1)

    def bytes(self):
        out = bytearray((len(self.bits) + 7) // 8)
        for i, b in enumerate(self.bits):
            out[i // 8] |= b << (i % 8)
        return bytes(out)


def tree(bits, leaf16):
    """A 16-bit Huffman tree of one leaf whose value is leaf16."""
    bits.put(1)                      # this tree is present
    for byte in (leaf16 & 0xff, leaf16 >> 8):
        bits.put(1)                  # the 8-bit tree (low byte, then high byte) is present
        bits.put(0)                  # ... and is a leaf
        bits.put(byte, 8)            # ... with this value
        bits.put(0)                  # end of the 8-bit tree
    for _ in range(3):
        bits.put(0, 16)              # the three "last value" escape codes
    bits.put(0)                      # the 16-bit tree: a leaf (its value comes through the two 8-bit trees, no bits)
    bits.put(0)                      # end of the 16-bit tree


def empty_smk():
    bits = Bits()
    tree(bits, 0)                    # MMap (two-colour block maps): never used here
    tree(bits, 0)                    # MClr (two-colour block colours)
    tree(bits, 0)                    # Full (full blocks)
    tree(bits, (59 << 2) | 2)        # Type: block type 2 (void: leave the block as it is), run length entry 59 (128 blocks)
    trees = bits.bytes()
    header = struct.pack(
        '<4sIIIII7IIIIII7II',
        b'SMK2',              # signature
        16, 16,               # width, height
        1,                    # frames
        10,                   # frame rate: 10 ms a frame
        0,                    # flags
        0, 0, 0, 0, 0, 0, 0,  # audio sizes
        len(trees),           # the trees' size in the file
        12, 12, 12, 12,       # MMap, MClr, Full and Type: room for each unpacked tree
        0, 0, 0, 0, 0, 0, 0,  # audio rates: no track
        0)                    # dummy
    assert len(header) == 104
    frame = b'\x00\x00\x00\x00'          # frame 0: four bytes that no decoder needs to read (a size of 0 is refused)
    frame_sizes = struct.pack('<I', len(frame))   # (the two low bits of a size are flags, so sizes go in fours)
    frame_types = b'\x00'                # frame 0: no palette record, no audio
    return header + frame_sizes + frame_types + trees + frame


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else 'empty.smk'
    data = empty_smk()
    with open(out, 'wb') as f:
        f.write(data)
    print('%s: %d bytes' % (out, len(data)))


if __name__ == '__main__':
    main()
