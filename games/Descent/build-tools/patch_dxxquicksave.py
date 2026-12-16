"""Descent / Descent II (DXX-Rebirth) on the MiSTer: L4 = quick save, R4 = quick load (QOL.txt "Quick save / load
(L4 / R4)", one of Jess's priority items, 2026-12-16; the collection's paddles, MH_ReadPaddles, as in every other
port). They are the game's own blind save and load (Alt+Shift+F2 / F3: the last slot, no dialog), from
MiSTer_GameFrame once a frame, on the press only; single player, not in a demo, not while dead or in the
end-of-level sequence (the save), as the keys. WindyCityJess, written with AI assistance, 2026-12-16.
Idempotent. usage: patch_dxxquicksave.py <dxxrebirth tree>"""
import os, sys
p = os.path.join(sys.argv[1], 'similar', 'main', 'gamecntl.cpp')
TAG = 'patch_dxxquicksave.py'
s = open(p, encoding='utf-8', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
if TAG in s:
    print('gamecntl.cpp already'); sys.exit(0)
old = ('window_event_result MiSTer_GameFrame(const d_level_shared_robot_info_state &LevelSharedRobotInfoState)\n'
       '{\n\tmister_rumble();\n')
new = ('extern "C" int MH_ReadPaddles(int *left, int *right);   // ' + TAG + '\n\n'
       'window_event_result MiSTer_GameFrame(const d_level_shared_robot_info_state &LevelSharedRobotInfoState)\n'
       '{\n\tmister_rumble();\n'
       '\t{\t/* L4 = quick save, R4 = quick load: the game\'s blind save / load, on the press (' + TAG + ') */\n'
       '\t\tstatic int lastl4, lastr4;\n'
       '\t\tint l4 = 0, r4 = 0;\n'
       '\t\tMH_ReadPaddles(&l4, &r4);\n'
       '\t\tconst bool single{!(Game_mode & GM_MULTI) && Newdemo_state != ND_STATE_PLAYBACK};\n'
       '\t\tif (l4 && !lastl4 && single && Player_dead_state == player_dead_state::no && Endlevel_sequence == endlevel_sequence::off)\n'
       '\t\t\tstate_save_all(secret_save::none, blind_save::yes);\n'
       '\t\tif (r4 && !lastr4 && single)\n'
       '\t\t\tstate_restore_all(1, secret_restore::none, nullptr, blind_save::yes);\n'
       '\t\tlastl4 = l4;\n'
       '\t\tlastr4 = r4;\n'
       '\t}\n')
old, new = old.replace('\n', nl), new.replace('\n', nl)
assert s.count(old) == 1, s.count(old)
open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new))
print('gamecntl.cpp patched')
