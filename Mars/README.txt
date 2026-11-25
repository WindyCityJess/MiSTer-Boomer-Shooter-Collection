MARS (Engine Technology Co., Taiwan, 1996; European CD "MARS(E)") on the MiSTer

A DOS game (DOS/4GW, Miles Sound System, SVGA with VBE 2.0): no source, so not a hybrid core. It runs on
the ao486 core the way the SS1's other DOS games do (games/AO486/media/<game>/ + an entry in _DOS Games/):

  games/AO486/media/mars/mars.vhd    160 MiB FAT16 hard disk: MS-DOS 6.22 (Jess's own copy, taken from the
                                     Mad Dog McCree image: IO.SYS, MSDOS.SYS, COMMAND.COM, DOS\, DRIVERS\
                                     (VIDE-CDD.SYS, CTMOUSE), MISTER\ (misterfs, sbctl, sysctl), UTIL\),
                                     C:\MARS = the whole CD (142 files, 82 MB), CONFIG.SYS/AUTOEXEC.BAT
                                     that boot straight into MARS.EXE (SET BLASTER=A220 I5 D1 H5 P330 T6,
                                     MSCDEX /L:D)
  games/AO486/media/mars/MARS(E).iso the CD, 2048-byte sectors from MARS(E).bin/.cue (the game checks for a
                                     CD-ROM drive: "Found CD-ROM on D")
  _DOS Games/Mars.mgl                the menu entry (IDE 0-0 = the vhd, IDE 1-0 = the iso)

Built by build-tools/build_mars_vhd.py (fat16img.py: a small FAT16 image writer; the BIN->ISO step is in
claude.md). The DOS files make this image personal: not for distribution. A FreeDOS version needs its boot
sector assembled (nasm is not on this machine).
The game's own launch options: PLAY.BAT = MARS.EXE, PLAY2.BAT = MARS.EXE -video vesa. SETUP.EXE sets the
sound card (DIG.INI: SB16 at 220). The CD's SDD\ folder (SciTech Display Doctor / UniVBE 5.3) is not copied:
try the core's own VBE first.
