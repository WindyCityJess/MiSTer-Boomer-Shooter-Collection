# Smash T.V.: cheats

The cheats are on the **Cheats** page of the MiSTer menu (the jfSW core's page). They are the known cheats of the
arcade game, revision 8.00, taken from MAME's cheat collection and worked into the port; nothing is typed in.

| Menu line | What it does | How |
|---|---|---|
| God Mode | Enemies and shots pass through the players. A boss can still run a player over. | The players' "delay detection" counter (`DELYDET`) is held at 0x27, as MAME's old "Invincibility" cheat does for player 1; here for both players. |
| Unlimited Ammo | A special weapon never runs out. | The six places where the game counts a special weapon's shots down are skipped: the instructions MAME's "Infinite Ammo" replaces with NOPs. |
| Infinite Lives | Lives stay at 10 for every player in the game. | The lives byte is held at 0x0A (MAME's "Infinite Lives"). |
| Give All | Each press gives every player in the game the next special weapon: spray, pods, grenades, missiles. | The torso's weapon type (`WPN_TYP`) and shot counter (`SHOTCNT`) are set, as a pickup does. |
| Next Level | The room's remaining waves are called off: beat what is in the room and it ends. | The count of each of the room's eight wave slots is set to zero. |
| Game Speed | 50, 75, 100, 150 or 200 percent. Faster only as far as the MiSTer's CPU goes (about 125% in the 4:3 playfield). | Each frame's sound is made that much longer or shorter, and the sound paces the game. |

With the jfSW core of 2026-12-18 the page shows these lines and no other game's: the game sets the core's menu
bits 1 and 2 together, and the lines of Turok and Rise of the Triad are hidden while the other's bit is set. With
an older core, `export STV_MENUMASK=2` in `smashtv_env.sh` shows Turok's lines as before (Unlimited Ammo and Infinite
Lives are among them). No Clipping and Difficulty, which the core shows for every game, do nothing here.

## Sources

- MAME cheat collection (Pugsy's), `smashtv.xml`, and the older `cheat.dat` (as mirrored in
  <https://github.com/libretro/mame2003-plus-libretro/blob/master/metadata/cheat.dat>): Infinite Lives
  (`maincpu.pb@1086360=0A`, `1086520=0A`), Infinite Ammo (six program words at ROM offsets 0C673C, 0C678C, 0C67EA,
  0C6838, 0C686A, 0C6894 set to 0300), Invincibility PL1 (`00210E86` = 0x27, bit address 0x01087430), Invincibility
  "die to activate" and Select Permanent Weapon (program patches; not used, the two lines above do their job).
- The structure of a player's process, from the published Williams source (<https://github.com/historicalsource/smashtv>,
  `ROBO.EQU`): `DELYDET` +0x160, `WPN_TYP` +0x198, `DEAD` +0x208, `SHOTCNT` +0x220 from the process the table
  `PLYRPRCS` (0x010DE2B0) points at; the weapon numbers from `SHOTS.ASM` (1 spray, 2 pods, 3 grenades, 4 non-stop).
- Wave slots (0x010DDEF0, eight of six words: type, count, ...): the notes of <https://github.com/atomic14/smashtv>.

The sources have no cheats for credits, keys, speed shoes or choosing a level. The arcade game's own secret, the
warp when the machine is reset in the first arena, needs a machine reset and is not offered.

## Built-in to the game

- Rev 8.00 added the Pleasure Dome: collect 10 keys.
- The operator menu (keyboard F2) has the game's adjustments: lives, difficulty, free play.

---

Part of the [MiSTer Boomer Shooter Collection](../../../README.md).

This project was developed with the assistance of AI.
