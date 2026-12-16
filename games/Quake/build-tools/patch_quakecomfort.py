"""ChocolateQuake (Quake, Scourge of Armagon, Dissolution of Eternity) on the MiSTer: the Options menu gets "View Bob/Kick"
and "Screen Flashes" (QOL.txt "Motion-comfort toggles", one of Jess's priority items, 2026-12-16).
View Bob/Kick: the walking bob (cl_bob), the strafing roll (cl_rollangle) and the view's kick when hit (v_kicktime)
off or back to Quake's values; the three are now saved in config.cfg (they were not archived).
Screen Flashes: a new saved variable v_flashes; at 0 the full-screen red of a hit and the gold of a pickup are left
out of the palette (the water / lava tint and the power-up colors stay).
The two lines follow Video Options and Use Mouse (whose row is skipped full screen, as before).
WindyCityJess, written with AI assistance, 2026-12-16. Idempotent. usage: patch_quakecomfort.py <chocolatequake tree>"""
import os, sys
TAG = 'patch_quakecomfort.py'
SRC = os.path.join(sys.argv[1], 'src')

def patch(rel, edits):
    p = os.path.join(SRC, rel)
    s = open(p, encoding='utf-8', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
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

VIEW = os.path.join('camera', 'src', 'view.c')
patch(VIEW, [
    ('cvar_t cl_rollangle = {"cl_rollangle", "2.0"};\n',
     'cvar_t cl_rollangle = {"cl_rollangle", "2.0", true};   // saved: Options > View Bob/Kick (' + TAG + ')\n',
     '"cl_rollangle", "2.0", true}'),
    ('cvar_t cl_bob = {"cl_bob", "0.02", false};\n', 'cvar_t cl_bob = {"cl_bob", "0.02", true};\n', '"cl_bob", "0.02", true}'),
    ('cvar_t v_kicktime = {"v_kicktime", "0.5", false};\n',
     'cvar_t v_kicktime = {"v_kicktime", "0.5", true};\n'
     'cvar_t v_flashes = {"v_flashes", "1", true};   // Options > Screen Flashes: 0 = no hit / pickup tint (' + TAG + ')\n',
     'cvar_t v_flashes'),
    ('    Cvar_RegisterVariable(&v_kicktime);\n',
     '    Cvar_RegisterVariable(&v_kicktime);\n    Cvar_RegisterVariable(&v_flashes);\n',
     'Cvar_RegisterVariable(&v_flashes);'),
    ('    force = V_CheckGamma();\n    if (!new && !force)\n',
     '    force = V_CheckGamma();\n'
     '    {   // Screen Flashes switched: the palette made again (' + TAG + ')\n'
     '        static float lastFlashes = 1;\n'
     '        if (v_flashes.value != lastFlashes) { lastFlashes = v_flashes.value; force = true; }\n'
     '    }\n'
     '    if (!new && !force)\n',
     'static float lastFlashes'),
    ('        for (j = 0; j < NUM_CSHIFTS; j++) {\n            r +=\n',
     '        for (j = 0; j < NUM_CSHIFTS; j++) {\n'
     '            if (!v_flashes.value && (j == CSHIFT_DAMAGE || j == CSHIFT_BONUS))\n'
     '                continue;   // Screen Flashes off (' + TAG + ')\n'
     '            r +=\n',
     'Screen Flashes off (')])

MENU = os.path.join('menu', 'src', 'menu.c')
patch(MENU, [
    ('#define OPTIONS_ITEMS 14\n',
     '#define OPTIONS_ITEMS 16   // + View Bob/Kick, Screen Flashes (' + TAG + ')\n'
     'extern cvar_t cl_bob, cl_rollangle, v_kicktime, v_flashes;\n',
     'OPTIONS_ITEMS 16'),
    ('        case 13: // mouse grab\n            VID_ToggleMouseGrab();\n            break;\n',
     '        case 13: // mouse grab\n            VID_ToggleMouseGrab();\n            break;\n'
     '\n        case 14: // View Bob/Kick (' + TAG + ')\n'
     '            if (cl_bob.value != 0 || cl_rollangle.value != 0 || v_kicktime.value != 0) {\n'
     '                Cvar_SetValue("cl_bob", 0);\n                Cvar_SetValue("cl_rollangle", 0);\n                Cvar_SetValue("v_kicktime", 0);\n'
     '            } else {\n'
     '                Cvar_SetValue("cl_bob", 0.02f);\n                Cvar_SetValue("cl_rollangle", 2.0f);\n                Cvar_SetValue("v_kicktime", 0.5f);\n'
     '            }\n            break;\n'
     '\n        case 15: // Screen Flashes\n            Cvar_SetValue("v_flashes", !v_flashes.value);\n            break;\n',
     'case 14: // View Bob/Kick'),
    ('    // cursor\n    M_DrawCharacter(200, 32 + options_cursor * 8, 12 + ((i32) (realtime * 4) & 1));\n',
     '    M_Print(16, 144, "         View Bob/Kick");   // ' + TAG + '\n'
     '    M_DrawCheckbox(220, 144, cl_bob.value != 0 || cl_rollangle.value != 0 || v_kicktime.value != 0);\n'
     '    M_Print(16, 152, "        Screen Flashes");\n'
     '    M_DrawCheckbox(220, 152, v_flashes.value != 0);\n\n'
     '    // cursor\n    M_DrawCharacter(200, 32 + options_cursor * 8, 12 + ((i32) (realtime * 4) & 1));\n',
     'View Bob/Kick");'),
    ('    if (options_cursor == 13 && VID_IsFullscreenMode()) {\n        if (k == K_UPARROW) {\n            options_cursor = 12;\n        } else {\n            options_cursor = 0;\n        }\n',
     '    if (options_cursor == 13 && VID_IsFullscreenMode()) {\n        if (k == K_UPARROW) {\n            options_cursor = 12;\n        } else {\n            options_cursor = 14;   // the comfort lines below Use Mouse (' + TAG + ')\n        }\n',
     'options_cursor = 14;   // the comfort lines')])
