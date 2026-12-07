"""ECWolf on the MiSTer (2026-11-19): a Game Controller Setup menu like EDuke32's (Jess), under
Options > Controls:
  Use Controller, Horizontal Sensitivity (the turn axis), Vertical Sensitivity (the right
  stick's Y, for a look function assigned to it), Inverted Aiming, Button Assignment (the game's
  Customize Controls page), Advanced > Weighted Aiming, View Centering, Aim Assist, Edit Analog
  Inputs (the per-axis sensitivity/deadzone page, the axes named after the sticks).
Weighted aiming holds the right stick's minor axis back, view centering levels the view while
moving, aim assist slows turning while a shootable actor is near the crosshair. Settings in
ecwolf.cfg (MiSTerInvertAim, MiSTerAimWeight, MiSTerViewCenter, MiSTerAimAssist).
usage: patch_ecpadmenu.py <ecwolf tree>  (idempotent)"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel); s = open(p, encoding='utf-8', errors='replace').read()
    for old, new in pairs:
        if new in s: continue
        assert s.count(old) == 1, (rel, old[:70], s.count(old))
        s = s.replace(old, new)
    open(p, 'w', encoding='utf-8', newline='\n').write(s); print('patched', rel)

edit('src/c_cvars.h', [
    ('''extern  bool		mouseenabled, mouseyaxisdisabled, joystickenabled;
''', '''extern  bool		mouseenabled, mouseyaxisdisabled, joystickenabled;
// MiSTer: the Game Controller Setup menu's settings (patch_ecpadmenu.py)
extern  bool		mister_invertaim, mister_aimassist;
extern  int			mister_aimweight, mister_viewcenter;
'''),
])
edit('src/c_cvars.cpp', [
    ('''	config.CreateSetting("JoystickEnabled", true);
''', '''	config.CreateSetting("JoystickEnabled", true);
	config.CreateSetting("MiSTerInvertAim", false);
	config.CreateSetting("MiSTerAimWeight", 8);
	config.CreateSetting("MiSTerViewCenter", 8);
	config.CreateSetting("MiSTerAimAssist", true);
'''),
    ('''	joystickenabled = config.GetSetting("JoystickEnabled")->GetInteger() != 0;
''', '''	joystickenabled = config.GetSetting("JoystickEnabled")->GetInteger() != 0;
	mister_invertaim = config.GetSetting("MiSTerInvertAim")->GetInteger() != 0;
	mister_aimweight = clamp(config.GetSetting("MiSTerAimWeight")->GetInteger(), 0, 8);
	mister_viewcenter = clamp(config.GetSetting("MiSTerViewCenter")->GetInteger(), 0, 8);
	mister_aimassist = config.GetSetting("MiSTerAimAssist")->GetInteger() != 0;
'''),
    ('''	config.GetSetting("JoystickEnabled")->SetValue(joystickenabled);
''', '''	config.GetSetting("JoystickEnabled")->SetValue(joystickenabled);
	config.GetSetting("MiSTerInvertAim")->SetValue(mister_invertaim);
	config.GetSetting("MiSTerAimWeight")->SetValue(mister_aimweight);
	config.GetSetting("MiSTerViewCenter")->SetValue(mister_viewcenter);
	config.GetSetting("MiSTerAimAssist")->SetValue(mister_aimassist);
'''),
])
# the variables live with the input code
edit('src/wl_play.cpp', [
    ('''#include "c_cvars.h"
''', '''#include "c_cvars.h"
#include <math.h>
'''),
    ('''#define JoyAx(x) (32+(x<<1))
''', '''#define JoyAx(x) (32+(x<<1))
// MiSTer: the Game Controller Setup menu's settings (patch_ecpadmenu.py)
bool mister_invertaim = false, mister_aimassist = true;
int mister_aimweight = 8, mister_viewcenter = 8;
'''),
    # the axes as the settings shape them: inverted aiming, weighted aiming
    ('''void PollJoystickMove (void)
{
	const bool useam = automap == AMA_Normal && Paused;
''', '''// MiSTer: a stick axis after Inverted Aiming (the right stick's Y) and Weighted Aiming
// (the right stick's minor axis held back towards the major one)
static int MiSTer_JoyAxis(int axisnum)
{
	int v = IN_GetJoyAxis(axisnum);
	if(axisnum == 3 && mister_invertaim) v = -v;
	if(mister_aimweight && (axisnum == 2 || axisnum == 3))
	{
		int other = IN_GetJoyAxis(axisnum == 2 ? 3 : 2), av = abs(v), ao = abs(other);
		if(ao > av && ao)
			v = (int)(v * (1.0f - (mister_aimweight / 8.0f) * (1.0f - (float)av / ao)));
	}
	return v;
}

// MiSTer: Aim Assist: something shootable within reach, near the crosshair
static bool MiSTer_EnemyAhead(void)
{
	AActor *mo = players[ConsolePlayer].mo;
	if(!mo) return false;
	for(AActor::Iterator check = AActor::GetIterator();check.Next();)
	{
		if(check == mo || !(check->flags & FL_SHOOTABLE) || check->health <= 0) continue;
		double dx = FIXED2FLOAT(check->x - mo->x), dy = FIXED2FLOAT(check->y - mo->y);
		if(dx*dx + dy*dy > 10.0*10.0 || dx*dx + dy*dy < 0.25) continue;
		angle_t to = (angle_t)(atan2(-dy, dx) * (ANGLE_180 / 3.14159265358979));
		int diff = (int)(to - mo->angle);
		if(abs(diff) < (int)(5*ANGLE_1)) return true;
	}
	return false;
}

void PollJoystickMove (void)
{
	const bool useam = automap == AMA_Normal && Paused;
'''),
    ('''			const int rawaxis = clamp(IN_GetJoyAxis(axisnum), -0x7FFF, 0x7FFF);
''', '''			const int rawaxis = clamp(MiSTer_JoyAxis(axisnum), -0x7FFF, 0x7FFF);
'''),
    ('''			if(!useam && scheme->axis == (int)offsetof(TicCmd_t, controlx))
				axis = axis * MiSTer_StickSensitivity() / 100;
''', '''			if(!useam && scheme->axis == (int)offsetof(TicCmd_t, controlx))
			{
				axis = axis * MiSTer_StickSensitivity() / 100;
				if(mister_aimassist && MiSTer_EnemyAhead())
					axis = axis * 11 / 20;
			}
'''),
    ('''	while((++scheme)->axis != CS_AxisDigital);
}
''', '''	while((++scheme)->axis != CS_AxisDigital);
#ifdef MISTER_HYBRID
	// View Centering: moving without looking brings the view back to level
	if(!useam && mister_viewcenter && players[ConsolePlayer].mo && players[ConsolePlayer].mo->pitch
	   && control[ConsolePlayer].controly != 0 && abs(IN_GetJoyAxis(3)) < 4096)
	{
		int p = (int)players[ConsolePlayer].mo->pitch;
		p -= p * mister_viewcenter / 32;
		players[ConsolePlayer].mo->pitch = (angle_t)p;
	}
#endif
}
'''),
])
edit('src/wl_menu.cpp', [
    ('''Menu joySensitivity(20, 30, 300, 24);
''', '''Menu joySensitivity(20, 30, 300, 24);
// MiSTer: Game Controller Setup (patch_ecpadmenu.py)
Menu gcMenu(CTL_X, CTL_Y, CTL_W, 56);
Menu gcAdvMenu(CTL_X, CTL_Y, CTL_W, 56);
'''),
    ('''	controlBase.addItem(new BooleanMenuItem(language["STR_JOYEN"], joystickenabled, EnterControlBase));
''', '''	controlBase.addItem(new MenuSwitcherMenuItem("Game Controller Setup", gcMenu));
	controlBase.addItem(new BooleanMenuItem(language["STR_JOYEN"], joystickenabled, EnterControlBase));
'''),
    ('''		if(i < 4)
		{
			static const char AxisNames[4] = { 'X', 'Y', 'Z', 'R' };
			label.Format("%c Axis", AxisNames[i]);
		}
''', '''		if(i < 4)
		{
			static const char *const MiSTerAxisNames[4] = { "Left Stick X", "Left Stick Y", "Right Stick X", "Right Stick Y" };
			label = MiSTerAxisNames[i];
		}
'''),
    ('''		joySensitivity.addItem(new SliderMenuItem(JoySensitivity[i].deadzone, 150, 20, language["STR_SMALL"], language["STR_LARGE"]));
	}
''', '''		joySensitivity.addItem(new SliderMenuItem(JoySensitivity[i].deadzone, 150, 20, language["STR_SMALL"], language["STR_LARGE"]));
	}

	// MiSTer: Game Controller Setup, after EDuke32's
	gcMenu.setHeadText("GAME CONTROLLER SETUP");
	gcMenu.addItem(new BooleanMenuItem("Use Controller", joystickenabled, EnterControlBase));
	if(JoySensitivity && JoyNumAxes >= 4)
	{
		gcMenu.addItem(new LabelMenuItem("Horizontal Sensitivity"));
		gcMenu.addItem(new SliderMenuItem(JoySensitivity[2].sensitivity, 110, 30, language["STR_SLOW"], language["STR_FAST"]));
		gcMenu.addItem(new LabelMenuItem("Vertical Sensitivity"));
		gcMenu.addItem(new SliderMenuItem(JoySensitivity[3].sensitivity, 110, 30, language["STR_SLOW"], language["STR_FAST"]));
	}
	gcMenu.addItem(new BooleanMenuItem("Inverted Aiming", mister_invertaim));
	gcMenu.addItem(new MenuSwitcherMenuItem("Button Assignment", controls));
	gcMenu.addItem(new MenuSwitcherMenuItem("Advanced", gcAdvMenu));
	gcAdvMenu.setHeadText("ADVANCED");
	gcAdvMenu.addItem(new LabelMenuItem("Weighted Aiming"));
	gcAdvMenu.addItem(new SliderMenuItem(mister_aimweight, 100, 8, "Off", "Maximum"));
	gcAdvMenu.addItem(new LabelMenuItem("View Centering"));
	gcAdvMenu.addItem(new SliderMenuItem(mister_viewcenter, 100, 8, "Off", "Maximum"));
	gcAdvMenu.addItem(new BooleanMenuItem("Aim Assist", mister_aimassist));
	gcAdvMenu.addItem(new MenuSwitcherMenuItem("Edit Analog Inputs", joySensitivity));
'''),
])
print('ECWolf Game Controller Setup OK')
