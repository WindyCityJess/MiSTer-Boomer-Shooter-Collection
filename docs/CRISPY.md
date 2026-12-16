# Crispy Doom's enhancements


[Crispy Doom](https://github.com/fabiangreffrath/crispy-doom) adds optional enhancements to Doom, all in its
*Crispness* menu (Options > Crispness): crosshairs, level stats, extended automap colors, translucency,
brightmaps, colored status bar numbers, free look, weapon recoil, jumping and more (the full list is in
[crispness.md](../games/Doom/crispydoom/docs/crispness.md)). They work in the games that run on the CrispyDoom core,
because that core is built from Crispy Doom's source. Upstream, Heretic, Hexen and Strife got only part of the
menu. This collection is adding the rest wherever the game's engine allows it, with patch scripts in
[games/Doom/build-tools](../games/Doom/build-tools) (`patch_crispy_*.py`, run by `build_crispy.sh`).

| Game | Crispness enhancements |
|---|---|
| Doom, The Ultimate Doom, Doom II, Final Doom (TNT, Plutonia), SIGIL, SIGIL II, No Rest for the Living, the Master Levels, Freedoom: Phase 1 and 2 | all of them, as in Crispy Doom |
| Heretic | Crispy Heretic's own, and since 2026-12-16 also Play Sounds in Full Length, the crosshair's Color Indicates Health and Highlight on Target, Extended Automap Colors, Level Stats Format, Colorize Status Bar, Randomly Mirrored Corpses, Weapon Recoil Pitch, Negative Player Health and Allow Jumping (a fourth Crispness page) |
| Hexen, Deathkings of the Dark Citadel | Crispy Hexen's own, and since 2026-12-16 also Play Sounds in Full Length, the crosshair's Color Indicates Health and Highlight on Target, Show Level Stats, Level Stats Format, Show Level Time, Report Revealed Secrets, Extended Automap Colors, Colorize Status Bar, Randomly Mirrored Corpses, Weapon Recoil Pitch and Negative Player Health |
| Strife | Crispy Strife's own, and since 2026-12-16 also brightmaps for walls and flats, Show Level Stats, Level Stats Format, Extended Automap Colors, Randomly Mirrored Corpses, Weapon Recoil Pitch, Negative Player Health and the crosshair's Highlight on Target |

Some of Doom's enhancements are already built into the other games: Heretic and Hexen draw smooth automap
lines, Hexen and Strife have jumping of their own, and in Heretic, Hexen and Strife the player passes over and
under monsters. Not added: Doom-only ones (its sound fixes, its colored blood), brightmaps for Strife's sprites and
weapons, a colorized status bar and crosshair shapes for Strife (its numbers have colored fonts of their own, and
its crosshair is a single picture) and the demo timers (no demo recording on the MiSTer). The full list per game is in
[games/Doom/README.md](../games/Doom/README.md). The settings apply on the MiSTer as on the PC, except that
High Resolution, Widescreen and VSync are fixed by the core's resolution on the OSD.

Which cores can take them, core by core (checked 2026-12-16). Crispy Doom's enhancements are code inside its
id Tech 1 engine, so they go wherever a game runs on Crispy Doom's programs, and nowhere else:

| Core | Engine | Crispy Doom's enhancements |
|---|---|---|
| CrispyDoom (hybrid) | Crispy Doom, Heretic, Hexen, Strife | yes: the games above |
| Pinedra: Strife, Doom II Master Levels | Crispy Strife, Crispy Doom (the same source, `games/Doom/pinedra/build_strife.sh`) | yes, with the hybrid builds' new pages (2026-12-16) |
| Pinedra: Freedoom Phase 1 and 2, Doom SIGIL, SIGIL II, Doom II No Rest | moved from Pinedra's PrBoom+ to Crispy Doom on 2026-12-16 (`games/Doom/pinedra/run.sh`) | yes. These entries now start with the hybrid set's settings and saved games; PrBoom+'s saves stay where they were (`games/pinedra/doom/home`), and a line `engine=prboom` in the entry's own `pinedra/settings/<entry>.cfg` (or `PND_PRBOOM` in `games/dnk/Doom_PND/env.sh`) puts it back on PrBoom+ |
| Pinedra Collection's own Doom, Doom II, TNT, Plutonia | PrBoom+ (Pinedra Collection's port, not ours) | no: another engine with its own options; the same games have them on the CrispyDoom core |
| EDuke32, NBloodD, jfSW (Build engine games, Rise of the Triad, the Terminator's xnengine), ECWolf, TheForceEngine, ChocolateQuake, YQuake2, Xash3D, DXX-Rebirth, Dethrace, ReNFS, OpenMotoRacer, OpenScreamer, Turok, Surreal Engine | not id Tech 1 | no: Crispy Doom's code does not fit these engines. Comparable features (a crosshair, level stats, view bob off) are tracked per game under [Quality of life enhancements](#quality-of-life-enhancements) |

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). This project was developed with the assistance of AI.
