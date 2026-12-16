# empty_media: empty but valid films for logo screens that cannot be skipped

Some games play their publisher's and developer's logo films at every start and take no button during them. The
collection's rule (QOL.txt, WindyCityJess, 2026-12-16) is that company logos are skipped and story intros are kept.
Where the game's code cannot be changed to leave a logo out, the film itself is replaced by an **empty but valid**
one: a well-formed file of a single frame that is over at once.

Not a zero-byte file, and not a missing one: a game that opens its films one after the other may stop at the
first that will not open, and then the story intro is lost with the logo.

## Smacker (.smk)

```
python3 make_empty_smk.py LOGO.SMK
```

writes a 150-byte SMK2 film: 16 x 16, one frame, 10 ms, no sound. Keep the original beside it
(`LOGO.SMK.orig`) so that the logo can come back.

The file is made to pass a strict decoder. Each of the four Huffman trees is present (the smallest there is: one
leaf) and the frame's type tree says "leave 128 blocks as they are", so nothing is read from the frame. Files
whose trees are marked "not present" are fine for the original Smacker player but are refused by libsmacker,
the open decoder Dethrace uses.

Check (libsmacker is in `games/Carmageddon/dethrace/dethrace/lib/libsmacker` of this repository):

```
L=games/Carmageddon/dethrace/dethrace/lib/libsmacker
gcc -I$L -o check_empty_smk tools/MiSTer_Tools/tools/empty_media/tests/check_empty_smk.c \
    $L/smacker.c $L/smk_bitstream.c $L/smk_hufftree.c
./check_empty_smk tools/MiSTer_Tools/tools/empty_media/tests/empty.smk
16 x 16, 1 frame(s), 10000 microseconds a frame, 1 read, last result 2
```

## Other formats

No generator here yet. Ready-made blank films in many formats (Bink `.bik`, `.avi`, `.mpg`, `.mp4`, `.wmv` and
more) are collected in [esc0rtd3w/blank-intro-videos](https://github.com/esc0rtd3w/blank-intro-videos). That
repository states no license, so its files are not copied into this one: fetch the one you need from there.
Its `blank.smk` is one of the files libsmacker refuses (a tree marked "not present"); use the generator above for
Smacker films.

## Films inside a disc image

A film on a PlayStation disc image cannot be swapped as a file. Alien Resurrection's port does the same thing in
place: its front end shows the game the two logo films as shortened valid films when the disc's directory is read
(`games/AlienResurrection/build-tools/patch_alienres_mister.py`, `mister_cd_sector`). The image is not changed.

This project was developed with the assistance of AI.
