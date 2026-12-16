"""Descent / Descent II (DXX-Rebirth) on the MiSTer: L4 = quick save, R4 = quick load (QOL.txt "Quick save / load
(L4 / R4)", one of Jess's priority items, 2026-12-16; the collection's paddles, MH_ReadPaddles, as in every other
port). From MiSTer_GameFrame once a frame, on the press only; single player, not in a demo, not while dead or in the
end-of-level sequence (the save), as the keys. They are the game's blind save and load with one fixed slot, the
tenth ("QUICK SAVE"): the game's own blind save (Alt+Shift+F2 / F3) opens the slot chooser until a slot was picked
in this session and holds a save, so the first L4 showed a dialog and saved nothing (SS1 test, 2026-12-16). The
keys keep the game's behavior. WindyCityJess, written with AI assistance, 2026-12-16.
Idempotent. usage: patch_dxxquicksave.py <dxxrebirth tree>"""
import os, sys
TAG = 'patch_dxxquicksave.py'
QUICK = '9'   # the tenth slot (save_slot::_9)

def load(rel):
    p = os.path.join(sys.argv[1], rel)
    s = open(p, encoding='utf-8', newline='').read()
    return p, s, ('\r\n' if '\r\n' in s else '\n')

def patch(rel, edits):
    p, s, nl = load(rel)
    n = 0
    for old, new, done in edits:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        if done in s:
            continue
        assert s.count(old) == 1, (rel, old[:60], s.count(old))
        s = s.replace(old, new)
        n += 1
    if n:
        open(p, 'w', encoding='utf-8', newline='').write(s)
    print(rel, 'patched' if n else 'already')

GAMECNTL = os.path.join('similar', 'main', 'gamecntl.cpp')
STATE = os.path.join('similar', 'main', 'state.cpp')

# the first version of this patch (the game's blind save as it is): taken out, the new one goes in its place
p, s, nl = load(GAMECNTL)
FIRST = '\t\t\tstate_save_all(secret_save::none, blind_save::yes);\n'.replace('\n', nl)
if FIRST in s and 'mister_quick_slot' not in s:
    i = s.index('extern "C" int MH_ReadPaddles')
    end = '\t\tlastr4 = r4;\n\t}\n'.replace('\n', nl)
    j = s.index(end, i) + len(end)
    head = s[i:j]
    k = head.index('window_event_result MiSTer_GameFrame')
    rumble = '\tmister_rumble();' + nl
    m = head.index(rumble) + len(rumble)
    s = s[:i] + head[k:m] + s[j:]
    open(p, 'w', encoding='utf-8', newline='').write(s)
    print('gamecntl.cpp: the first version taken out')

HOOK_OLD = ('window_event_result MiSTer_GameFrame(const d_level_shared_robot_info_state &LevelSharedRobotInfoState)\n'
            '{\n\tmister_rumble();\n')
HOOK = ('extern "C" int MH_ReadPaddles(int *left, int *right);   // ' + TAG + '\n'
        'extern "C" bool mister_quick_slot;   // the paddles\' fixed slot (state.cpp)\n\n' + HOOK_OLD +
        '\t{\t/* L4 = quick save, R4 = quick load: a blind save / load in the quick slot, on the press (' + TAG + ') */\n'
        '\t\tstatic int lastl4, lastr4;\n'
        '\t\tint l4 = 0, r4 = 0;\n'
        '\t\tMH_ReadPaddles(&l4, &r4);\n'
        '\t\tconst bool single{!(Game_mode & GM_MULTI) && Newdemo_state != ND_STATE_PLAYBACK};\n'
        '\t\tif (l4 && !lastl4 && single && Player_dead_state == player_dead_state::no && Endlevel_sequence == endlevel_sequence::off)\n'
        '\t\t{\n\t\t\tmister_quick_slot = true;\n'
        '#if DXX_BUILD_DESCENT == 1\n\t\t\tstate_save_all(blind_save::yes);\n'
        '#else\n\t\t\tstate_save_all(secret_save::none, blind_save::yes);\n#endif\n'
        '\t\t\tmister_quick_slot = false;\n\t\t}\n'
        '\t\tif (r4 && !lastr4 && single)\n'
        '\t\t{\n\t\t\tmister_quick_slot = true;\n'
        '#if DXX_BUILD_DESCENT == 1\n\t\t\tstate_restore_all(1, nullptr, blind_save::yes);\n'
        '#else\n\t\t\tstate_restore_all(1, secret_restore::none, nullptr, blind_save::yes);\n#endif\n'
        '\t\t\tmister_quick_slot = false;\n\t\t}\n'
        '\t\tlastl4 = l4;\n'
        '\t\tlastr4 = r4;\n'
        '\t}\n')
patch(GAMECNTL, [(HOOK_OLD, HOOK, 'mister_quick_slot = true')])

DECL_OLD = 'namespace {\n\n/* Present a menu for selection of a savegame filename.\n'
DECL_NEW = ('extern "C" { bool mister_quick_slot; }   // set by MiSTer_GameFrame around the paddles\' save / load (' + TAG + ')\n\n'
            + DECL_OLD)
STATE_OLD = ('{\n\tconst auto quicksave_selection = GameUniqueState.quicksave_selection;\n'
             '\tif (entry_blind != blind_save::no &&\n')
STATE_NEW = ('{\n'
             '\tif (mister_quick_slot)\t/* the paddles: the quick slot, never a dialog (' + TAG + ') */\n'
             '\t{\n'
             '\t\tif (dsc)\n'
             '\t\t{\n'
             '\t\t\tstate_format_savegame_filename(fname, ' + QUICK + ');\n'
             '\t\t\tsnprintf(dsc->data(), dsc->size(), "QUICK SAVE");\n'
             '\t\t\treturn d_game_unique_state::save_slot::_' + QUICK + ';\n'
             '\t\t}\n'
             '\t\tif (read_savegame_properties(' + QUICK + ', fname, nullptr, nullptr))\n'
             '\t\t\treturn d_game_unique_state::save_slot::_' + QUICK + ';\n'
             '\t\tHUD_init_message_literal(HM_DEFAULT, "No quick save yet (L4 saves)");\n'
             '\t\treturn d_game_unique_state::save_slot::None;\n'
             '\t}\n'
             '\tconst auto quicksave_selection = GameUniqueState.quicksave_selection;\n'
             '\tif (entry_blind != blind_save::no &&\n')
patch(STATE, [(DECL_OLD, DECL_NEW, 'bool mister_quick_slot;'), (STATE_OLD, STATE_NEW, 'if (mister_quick_slot)')])
