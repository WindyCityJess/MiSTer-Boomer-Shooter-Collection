# The Cheats page in the released Pinedra core, without a new compile

The Pinedra core's OSD text is the content of one M10K block (`fpga/own/conf_rom.sv`, 1024 x 8). Adding our Cheats
page changes that text and nothing else, but a core compiled here never met timing (nine seeds with Quartus 17.0.2
on Windows, the author's own Docker flow with his seed too). So the text is replaced in the core file the author
released, which did meet timing, with [Mistral](https://github.com/Ravenslofty/mistral), the open Cyclone V
bitstream library:

1. `mistral-cv decomp 5CSEBA6U23I7 "Pinedra Collection.rbf" stock.bt` and `findstr2.py stock.bt Pinedra` find the
   block (M10K.041.067 in core 1.6.3's 100 MHz file) and its layout: four bytes a row, each row's 40 bits stored
   inverted and permuted as nextpnr's `mistral/bitstream.cc` has it.
2. `patchstr.py stock.bt patched.bt M10K.041.067` writes the new text (the released one plus the six Cheats lines
   after "Quit to Pinedra Collection": 1018 of 1024 bytes) and `mkvals.py patched.bt M10K.041.067 > values.txt`
   the block's 256 stored rows.
3. `rampatch 5CSEBA6U23I7 stock.rbf cheats.rbf 41 67 values.txt` (rampatch.cc, linked with libmistral) sets those
   rows in the loaded bitstream and saves it: every other configuration bit is kept. Do not use `mistral-cv comp`
   on the edited text: bits Mistral has no name for (about 54 here) are lost that way.
4. Checks: `mistral-cv cycle` of the stock file loads and runs on the MiSTer (the library's writer encodes the file
   4 bytes longer than Quartus); `mistral-cv diff` between that and cheats.rbf shows bits of tile 041.067 alone.

On the SS1 (2026-12-14): the file configures, reports core 1.6.3, and with a keyboard in the OSD (F12, Cheats, Give
all) NAM on Pinedra got all weapons; God mode flips bit 62 of the trigger word. Installed as
`/media/fat/pinedra/config/Pinedra Collection.rbf` (stock kept as `.rbf.stock`). The 125 MHz core Pinedra
Collection's own games load is not patched. A Pinedra update replaces the file: run the steps again on the new one.

## The 125 MHz core (2026-12-15)

The released `config/cores/Pinedra Collection 125 MHz.rbf` (core 1.6.3) holds the same OSD text in another block:
`findstr2.py` finds it in M10K.038.069. The same stored rows go in (`bsc_values.txt`, made by `setstr.py` from
`bsc_string.txt`): `rampatch 5CSEBA6U23I7 stock125.rbf bsc125.rbf 38 69 bsc_values.txt`. A decomposition of the
result differs from the stock file in that block alone. On the SS1 it is `pinedra/config/bsc/Pinedra Collection
125.rbf`, which all the collection's shortcuts in `_Other` load (the 100 MHz ones are kept in
`config/bsc/mgl_backup_100`): the clock word 0x3100005C reads 0x007D0001, every entry ran, and Pinedra
Collection's own 30-second trial of 125 MHz on this board passed.

This project was developed with the assistance of AI.
