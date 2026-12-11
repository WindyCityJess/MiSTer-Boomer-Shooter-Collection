# SiN on the MiSTer

SiN (Ritual Entertainment, 1998) as a hybrid port on the jfSW core: the set `jfSW_SIN`, started from
`_Other/dnk-SiN.mgl`. The engine is [sin-engine](https://github.com/shavargo/sin-engine) (GPL-2, built on id
Software's Quake II source) with SiN's formats added to its software renderer, and the game logic is Nightdive
Studios' [SiN Gold game source](https://github.com/NightDive-Studio/sin-ex-game), built for Linux on ARM.

**Status: in development.** The first level runs at 60 frames a second on a DE10-Nano at 320 x 240.

## Game data

Bring your own SiN Gold (GOG or Steam): copy its `base` folder's `pak0.sin`, `pak1.sin`, `pak3.sin`,
`default.cfg`, `autoexec.cfg`, `global/` and `locale/` to `games/dnk/jfSW_SIN/base/`. Game data is never in this
repository.

## Controls

| Pad | In the game |
|---|---|
| R, R2 | fire |
| B | use / open |
| A | jump |
| L | crouch |
| Y / L2 | next / previous weapon |
| X | use item |
| Select | inventory |
| Start | menu |
| L3 | run |
| Left stick, d-pad | walk and strafe |
| Right stick | turn and look |

Menus: the MiSTer menu's OK and Back buttons. The bindings are in `base/mister.cfg`.

## Licences

The engine is GPL-2. Nightdive's game source allows non-commercial use with the game only, so the game library is
built from it but its source and changes are not in this repository. See `NOTES.md` for how the port is built.

This project was developed with the assistance of AI.
