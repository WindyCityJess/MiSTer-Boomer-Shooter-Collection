# Wolfenstein 3D on the Pinedra GPU core

Wolfenstein 3D, Spear of Destiny and its two mission packs as programs on Pinedra Collection's core: ECWolf (the
ECWolf_MiSTer fork's tree, built without `MISTER_HYBRID`) with its own SDL2 picture, which Pinedra's SDL2 shows
through the GPU. Started 2026-12-13.

- `build.sh`: a copy of `~/ionfury/ECWolf_MiSTer/ecwolf` into `~/ecwolf-pinedra`, against the Pinedra runtime's
  SDL2; SDL2_net and SDL2_mixer are the hybrid builds' static libraries (the runtime has no SDL2_net).
- `run.sh <wl6|sod|sd2|sd3>`, `sets.txt`, `install_on_ss1.sh`: as the other Pinedra ports. Program in
  `games/dnk/ECWolf_PND/`, data from `games/dnk/ECWolf`, settings and saves in its `pinedra/` folder. The game
  draws 320x200 (`ECWOLF_PND_RES`), SDL scales it.

## State (2026-12-14, the SS1)

Wolfenstein 3D starts and runs its title sequence (the high scores screen seen). Not yet seen in a level; the other
three entries not yet run. Open: the pad (SDL only), the checklist of `QOL.txt`, Corridor 7.

This build was developed with the assistance of AI.
