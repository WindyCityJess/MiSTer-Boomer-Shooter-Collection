A.W.O.L. on the MiSTer (unofficial add-on to ItsDanik's EDuke32 hybrid port)

Mirrors /media/fat/games/dnk/EDuke32_AWOL/ on the SS1. Menu entry
_Other/dnk-AWOL.mgl (set name EDuke32_AWOL).

AWOL ships its own EDuke32 (r9597 with small changes, see ../../../src):
its game flag makes the engine behave as for Ion Fury, its scripts read six
options of their own (adsmode, subtitles, weather, particles, text_speed,
perf_mdl) and the crosshair has a third setting. Those were added to the
add-on's EDuke32 (build-tools/patch_awol.py); the rest of AWOL's changes
(branding, keyboard defaults, cheat words, Windows items) are not needed.

Files
  eduke32                 the Duke-engine build with the AWOL additions
  awol.grpinfo            the add-on's own: scriptname awol.con, defname
                          awol.def, flags 2177 (Duke + Fury behavior + AWOL)
  danik_hybrid_launch.sh  the launch script, eduke32_env.sh its environment
  logos/AWOL.mhl          the start logo (the game's tiles/logo.png)

Game data (not staged): awol.grp (244 MB zip), awol_customize.con,
awol_mods.con and usermaps/ from the game's folder. The video cutscenes
(.ivf, VP8) are skipped: the MiSTer build has no libvpx.

2026-11-17 (late): black boxes on walls and on the gun when firing, and a
stall after the first shot. awol.grp is a zip whose tiles.art entry is
DEFLATED (331 MB raw, 58 MB stored); the MiSTer build reads tiles on demand,
and seeking a deflated entry inflates it from the start (kplib), again after
every other file read from the zip. The engine now preloads a deflated ART
entry whatever MISTER_HYBRID_ARTPRELOAD says (build-tools/patch_artdeflate.py
in the Ion Fury folder; log line "mister: ... is a deflated zip entry:
preloaded into memory"). The startup logos are skipped
(MISTER_HYBRID_NOINTRO=1 in eduke32_env.sh).

OpenGL-only art (2026-11-18): AWOL draws ~130 sprite tiles as blank
`dummytile` boxes with an MD3/MD2 model or a hightile picture on top for the
OpenGL renderers (cars, props, muzzle flashes, pickups, the cutscene panels),
and 34 model tiles have no art at all. The MiSTer core has only the 8-bit
software renderer, where a dummy tile is a black box. build-tools/
render_models.py (PC, needs numpy + PIL) renders every such model from a
three-quarter view with its skin into the tile's box, converts the real
pictures, blanks the Mapster editor previews (cyan grid), and writes
mister/tiles/<tile>.png + mister/awol_mister.def (one tilefromtexture a tile;
transparent pixels become index 255). The launcher loads it with
"-mh mister/awol_mister.def" after the game's own DEF. Models are drawn as
one still view: a car seen from behind still shows its three-quarter sprite.

Text sizes (same day): awol_customize.con (the player-editable CON the game
includes first) defines TEXT_SUBTITLE_SCALE 16384 (the game: 7864) and
TEXT_GAMETEXT_SCALE 14746 (9830): the subtitles and in-game messages are
sized for 1080p and were unreadable at 200 lines; the game's own later
definitions are the "duplicate definition ignored" warnings in the log.
The intro comic is skipped by HOLDING fire, use, Enter or Space ("Hold to
Skip" fills); the startup logos are skipped by MISTER_HYBRID_NOINTRO.

r_hightile 0 (autoexec.cfg, 2026-11-18): the engine's classic-hightile path
(tileLoadHigh) draws any tile that has a `texture` picture from that picture,
quantized, over the 8-bit tile. In AWOL those pictures are Mapster editor
previews (a truck photographed side-on in a box: the "floating car" with a
sideways shadow) and the full-size comic panels squeezed to a smear. With it
off the rendered stand-ins (mister/) and the pre-shrunk panels (1/4 size,
CMX_ZOOM_DEFAULT x4 in awol_customize.con) are what draws. autoexec.cfg is
run at every start, so it survives the settings.cfg the game writes on exit.
Text zooms in awol_customize.con are at 2x for subtitles, messages, dialogue,
item and command text; the comic caption sizes stay the game's (1.5x made
them overlap). MISTER_HYBRID_CACHELOG=1 (eduke32_env.sh) logs a cache line
every 2 s: with 259 MB of the 294 MB cache free and 0-2 tile loads a second,
the flashing of walls/floors/sprites is not cache eviction.

MISTER_HYBRID_2DASPECT=0 (eduke32_env.sh, 2026-11-18 02:00): AWOL sets
draw_yxaspect 54613, which makes its 2D space 240 lines tall; the MiSTer
engine squeezes a 240-line space into the 200-line screen (made for Ion
Fury's 240-line layout), so AWOL's HUD, laid out for 200 lines, floated a
sixth of the way up and every 2D element was five sixths size. With the
switch (engine patch build-tools/../Ion Fury/.../patch_2daspect.py) the 2D
space is the plain 320x200. The dialogue box, its portrait and its text are
at 1.6x in awol_customize.con so the lines stay inside the box.

Cache (MISTER_HYBRID_CACHELOG=1, same day): a 70-minute run showed the tile
cache never evicting: 568 loads at the level start, then 0-22 a second, the
level's tiles 17 MB of the 294 MB cache. The flashing of walls, floors and
sprites is not cache thrash; the render thread (MISTER_HYBRID_RENDERTHREAD=0
in the env) is the open suspect, then AWOL's own weather / particles
effects (cvars weather, particles: try 0 in autoexec.cfg).

Launcher (2026-11-18 11:00): eduke32_env.sh is read inside the restart loop
now. It was read once at the top, and a Reset or a reload of the core from
the MiSTer menu starts the game again inside the same launcher process, so
an edit to the env file did not reach the game until another core had been
loaded in between. Quit Game from the game's menu ends the launcher; the next
start from the menu is a fresh one.

Cutscene captions (same time): the speech bubbles and boxes the cutscene
scripts draw ("set CMX_PANEL n") are 8-bit ART tiles up to 6700 pixels wide,
drawn with the same CMX_ZOOM_DEFAULT as the panels, so the x4 zoom made them
four times too big and they ran off the screen. render_models.py pre-shrinks
them to 1/4 like the panels (100 tiles). Its ART reader also had to learn
EDuke32's "BUILDART" header, which AWOL's tiles000.art carries.

Rotating vehicles (same time): the dark shape under a car is a soft black
decal tile the mappers stretched along the car's real heading; a sprite
drawn from one view always faces the player, so the two never agreed and the
three-quarter view read as floating. The vehicles (17 models: cars, trucks,
bus, semi, container) are now 8-view rotating sprites like Duke's enemies:
render_models.py draws each from eight angles (tiles 13000 and up, four
times the resolution of the 40x40 previews) and writes mister/awol_views.con,
included from awol_mods.con (the CON the game loads last): a "useractor" with
an 8-view action per vehicle; on its first tic the sprite's repeats are
quartered to match the larger tiles and mdflags 1 keeps the engine from
treating the tile as its 3D model (which would pin view 0).

Second round (2026-11-18 12:00, after WindyCityJess's fresh start): the HUD had gone
off the bottom. AWOL lays its HUD and cutscenes out for the 240-line space of
its draw_yxaspect and only the weapon hands for 200 lines, so flattening
everything to 200 (MISTER_HYBRID_2DASPECT=0) was wrong; the engine now honors
the game's aspect and draws the weapon event alone plain (patch_2daspect.py
v2, player.cpp around EVENT_DISPLAYWEAPON). The env line is gone. The eight
views ran backwards (the renderer mirrored every image), which made a car
seem to turn as you walked around it: fixed. A face sprite stands on the
center of its footprint, which with the mappers' stretched shadow decal read
as floating: mister/awol_views.con now moves the drawn sprite to the near
edge of the footprint (EVENT_ANIMATESPRITES, per-vehicle half extents). The
comic pages are laid out for the 16:9 window (426x240 units) and lost their
right quarter on 4:3: data/awol_cutscenes.con (build-tools/
patch_cutscene_letterbox.py, a loose copy of the GRP's CON that overrides it)
scales a page to 3/4 and centers it, letterboxed, with CMX_ZOOM_DEFAULT 24576.
At 3/4 the captions were unreadable again (12:30): v2 of that script keeps
the caption tiles (the white-background ones, 98, listed in a gamearray) at
full size and moves them onto the screen when they would run off; only the
artwork panels are scaled.
They were still small (15:40): the game zeroes every script array when a
new game starts, right before the intro comic, so the list filled at startup
was empty again. v3 fills it on the first panel drawn after any such reset.
v4 (16:15): at the game's own proportion the lettering is five lines tall on
a 200-line screen, so the captions are drawn at twice the letterboxed zoom
(1.5 times the original's size: 62% of the width at 200 lines, 75% at 240)
and kept on the screen.

Level vehicle views (15:50, WindyCityJess: "rear end of vehicles is still off the
ground"): a billboard stands on the floor at its near edge, so a view taken
from a little above (6 degrees) showed the far wheels higher in the picture
and the far end of every car floated. The eight views are now rendered
level (VIEW_PITCH 0 in build-tools/render_models.py).

Start time (16:00, WindyCityJess: "takes a long time to start"): of the 35 s, 15 s
went to inflating the GRP's deflated tiles000.art (347 MB) and 14 s to the
447 PNG tiles, each matched to the palette pixel by pixel. Now
build-tools/pack_art.py packs the PNGs into ART files (mister/art, one per
run of tile numbers, "artfile" lines in mister/awol_mister.def) that the
engine reads straight into its cache, and the launcher unpacks tiles000.art
from the GRP once into the game folder (a loose file comes before the GRP
entry and is read on demand); the unpacking shows a message and takes about
a minute the first time. Run pack_art.py after render_models.py.

Slowdown with enemies (same time, WindyCityJess: "large slowdown with 4 enemies in a
room"): the engine has a CON profiler, MISTER_HYBRID_CONPROFILE=1 in
eduke32_env.sh, logging every 2 s the actors and events that took the most
script time; being measured.

2026-11-19: comic captions v7. The CON (data/awol_cutscenes.con, build-tools/patch_cutscene_letterbox.py)
letterboxes the pages and draws the captions at twice the letterboxed size; the engine keeps them on the
screen (MISTER_HYBRID_2DCLAMP=12000-12199 in eduke32_env.sh, build-tools/patch_2dclamp.py of the Ion Fury
set: a draw of those tiles is moved left/up to fit, one wider than the screen is shrunk). A CON clamp could
not work: the engine's x scale (2.4 pixels a unit at 640 wide with the game's aspect) is not visible to
CON, and the swipe states recompute positions every frame. Two captions on one page can overlap.
The cover strip at the foot of the view (HUD_COVER_HORIZONTAL, drawn every frame by the game) is drawn only
while the player is in cover: data/awol_player.con from build-tools/patch_cover_strip.py (WindyCityJess).
eduke32_env.sh is part of the set now (MAXTICS=auto, NOINTRO=1, RENDERTHREAD=0, 2DCLAMP).
Pad (verified live with the engine's pad log, MISTER_HYBRID_PADLOG=1): R/R2 Fire, A Jump, B Open, Y Next
weapon, L Crouch, Select Map, Start Menu, d-pad walks and turns, sticks move and look; X, L2, L3, R3 reach
functions this game has no name for (Inventory, Quick Kick, AutoRun) and do nothing.

2026-11-19 (WindyCityJess): R2 aims down the sights and L3 applies a bandage. The engine has one pad table for
every game of the core; these two are A.W.O.L.-only entries (Ion Fury set build-tools/patch_awolpad.py:
the game's functions 12 Aim_Down_Sights and 35 Use_Bandages from awol_tokens.con), verified with the pad
log. Fire stays on R. The dialogue box (Jock-3's and the others): the portrait sits at the box's left
edge and the text after it at 1.4 times the size: data/awol_choreo.con from build-tools/patch_dialogue.py
(the box background is drawn centered and scaled, the pieces were placed by fixed offsets).
autoexec.cfg sets r_showfps 0 (a saved settings.cfg had the frame timing on).

## The view tiles as ART (2026-12-04)

The 1,053 view tiles of the props and the 167 model stand-ins were PNGs the engine decoded at every start, minutes
on the SS1 (Jess: "AWOL not loading"). `games/dnk/EDuke32_AWOL/build-tools/views_to_art.py <awol.grp> <set>` (after
`render_models.py`) packs them into `tiles001.art` (13000..14052) and `tiles002.art` (12001..12169, the game's own tiles
between them copied in), which the engine loads after the game's `tiles000.art` with no decoding; only the 144 low overrides
stay PNG lines in `mister/awol_mister.def`.

## The compass (2026-12-05)

The compass at the top of the screen drew its letters at 0.15 of the font, about three rows of pixels at 200 lines
(Jess: "The compass directions at the top of the screen in AWOL are unreadable"). `build-tools/patch_compass.py
<awol.grp> <set>` writes `data/awol_ui.con`, a copy of the GRP's with the compass's letters, dots, enemy markers and
end arrows at 2.5 times the size; the dots and the icons are moved to stay centered on the bigger letters. The
icons keep their size. Compiled clean on the PC build (0 errors).
