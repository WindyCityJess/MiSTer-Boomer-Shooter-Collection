"""ECWolf (Wolfenstein 3D, Spear of Destiny, Corridor 7, Dune II's ECWolf set) on the MiSTer: Options > Display gets
"FOV" (70, 80, 90, 100, 110 degrees) and "View Bob" (QOL.txt "True widescreen & FOV slider" and "Motion-comfort
toggles", two of Jess's priority items, 2026-12-16). Both are ECWolf's own settings, kept in its config as before:
DesiredFOV (the players' field of view, 90 by default) and MoveBob (the walking bob, FRACUNIT = on, 0 = off); they
had no menu line. WindyCityJess, written with AI assistance, 2026-12-16. Idempotent. usage: patch_ecdisplay.py <tree>"""
import os, sys
TAG = 'patch_ecdisplay.py'
p = os.path.join(sys.argv[1], 'src', 'wl_menu.cpp')
s = open(p, encoding='utf-8', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
if TAG in s:
    print('wl_menu.cpp already'); sys.exit(0)

LISTENERS = '''// Options > Display: FOV and View Bob, ECWolf's DesiredFOV and MoveBob settings (''' + TAG + ''')
static const float misterFovs[] = { 70.0f, 80.0f, 90.0f, 100.0f, 110.0f };
static bool misterBob = true;
MENU_LISTENER(SetMisterFov)
{
	if (which < 0 || which >= 5)
		return true;
	localDesiredFOV = misterFovs[which];
	for (unsigned int i = 0; i < MAXPLAYERS; ++i)
		players[i].SetFOV(localDesiredFOV);
	return true;
}
MENU_LISTENER(SetMisterBob)
{
	movebob = misterBob ? FRACUNIT : 0;
	return true;
}

'''
old = 'MENU_LISTENER(SetAspectRatio)\n'
assert s.count(old.replace('\n', nl)) == 1
s = s.replace(old.replace('\n', nl), (LISTENERS + old).replace('\n', nl))

old = '\tdisplayMenu.addItem(new MultipleChoiceMenuItem(SetAspectRatio, aspectOptions, 8, vid_aspect));\n'
new = (old +
       '\t{\t// FOV and View Bob (' + TAG + ')\n'
       '\t\tstatic const char* fovOptions[] = { "FOV: 70", "FOV: 80", "FOV: 90", "FOV: 100", "FOV: 110" };\n'
       '\t\tint fov = 2;\n'
       '\t\tfor (int i = 0; i < 5; ++i)\n'
       '\t\t\tif (localDesiredFOV >= misterFovs[i] - 5.0f && localDesiredFOV < misterFovs[i] + 5.0f)\n'
       '\t\t\t\tfov = i;\n'
       '\t\tdisplayMenu.addItem(new MultipleChoiceMenuItem(SetMisterFov, fovOptions, 5, fov));\n'
       '\t\tmisterBob = movebob != 0;\n'
       '\t\tdisplayMenu.addItem(new BooleanMenuItem("View Bob", misterBob, SetMisterBob));\n'
       '\t}\n')
assert s.count(old.replace('\n', nl)) == 1
s = s.replace(old.replace('\n', nl), new.replace('\n', nl))
open(p, 'w', encoding='utf-8', newline='').write(s)
print('wl_menu.cpp patched')
