"""Crispy Strife: Crispy Doom's Crispness features that Strife lacked (WindyCityJess, 2026-12-16, developed with the
assistance of AI; Jess's goal "apply CrispyDoom's enhancements to all cores that support it").
  A fourth Crispness page: SHOW LEVEL STATS (kills: Strife counts no items or secrets) and LEVEL STATS FORMAT,
  RANDOMLY MIRRORED CORPSES, WEAPON RECOIL PITCH, and the crosshair's HIGHLIGHT ON TARGET. Strife has jumping and
  passing over and under things of its own, and its Color Indicates Health already.
Each change is applied once; the script can run on a tree it already patched. usage: patch_crispy_strife.py <crispydoom>"""
import os, sys
R = sys.argv[1]


def sub(rel, old, new, count=1, done=None):
    p = os.path.join(R, 'src', rel)
    s = open(p, encoding='latin1', newline='').read()
    if new in s or (done and done in s):   # done: a mark of a change that a later one added to
        return
    if s.count(old) != count:
        sys.exit('patch_crispy_strife: %s: %d x %r' % (rel, s.count(old), old[:80]))
    open(p, 'w', encoding='latin1', newline='').write(s.replace(old, new))


# ---- the settings, saved in crispy-strife.cfg ----
sub('strife/d_main.c', '    M_BindIntVariable("crispy_crosshair",       &crispy->crosshair);\n',
    '    M_BindIntVariable("crispy_crosshair",       &crispy->crosshair);\n'
    '    // [crispy] as in Crispy Doom (MiSTer port 2026-12-16)\n'
    '    M_BindIntVariable("crispy_crosshairtarget", &crispy->crosshairtarget);\n'
    '    M_BindIntVariable("crispy_automapstats",    &crispy->automapstats);\n'
    '    M_BindIntVariable("crispy_statsformat",     &crispy->statsformat);\n'
    '    M_BindIntVariable("crispy_flipcorpses",     &crispy->flipcorpses);\n'
    '    M_BindIntVariable("crispy_pitch",           &crispy->pitch);\n')

# ---- crosshair: highlight on target ----
sub('strife/hu_stuff.c', '#include "st_stuff.h" // [crispy] ST_HEIGHT\n',
    '#include "st_stuff.h" // [crispy] ST_HEIGHT\n#include "p_local.h" // [crispy] P_AimLineAttack(), linetarget\n')
sub('strife/hu_stuff.c', '''static byte *R_CrosshairColor (void)
{
    if (TRANSLUCENT_HUD)''', '''static byte *R_CrosshairColor (void)
{
    // [crispy] highlight on target, as Crispy Doom's R_LaserspotColor() (2026-12-16)
    if (crispy->crosshairtarget && !TRANSLUCENT_HUD)
    {
        P_AimLineAttack(players[consoleplayer].mo, players[consoleplayer].mo->angle, 16 * 64 * FRACUNIT);
        if (linetarget)
        {
            return cr[CR_GRAY];
        }
    }
    if (TRANSLUCENT_HUD)''')

# ---- level stats: kills, below the level time ----
sub('strife/hu_stuff.c', 'static hu_textline_t    w_ltime; // [crispy] leveltime widget\n',
    'static hu_textline_t    w_ltime; // [crispy] leveltime widget\n'
    'static hu_textline_t    w_kills; // [crispy] level stats widget (2026-12-16)\n')
sub('strife/hu_stuff.c', '''    // [crispy] leveltime widget
    HUlib_initTextLine(&w_ltime,
                       HU_TITLEX, HU_MSGY + 1 * 8,
                       hu_font,
                       HU_FONTSTART);
''', '''    // [crispy] leveltime widget
    HUlib_initTextLine(&w_ltime,
                       HU_TITLEX, HU_MSGY + 1 * 8,
                       hu_font,
                       HU_FONTSTART);

    // [crispy] level stats widget (2026-12-16)
    HUlib_initTextLine(&w_kills,
                       HU_TITLEX, HU_MSGY + 2 * 8,
                       hu_font,
                       HU_FONTSTART);
''')
sub('strife/hu_stuff.c', '''        HUlib_drawTextLine(&w_ltime, false);
    }
''', '''        HUlib_drawTextLine(&w_ltime, false);
    }

    // [crispy] level stats widget (2026-12-16)
    if (crispy->automapstats == WIDGETS_ALWAYS || (automapactive && crispy->automapstats != WIDGETS_OFF))
    {
        HUlib_drawTextLine(&w_kills, false);
    }
''')
sub('strife/hu_stuff.c', '    HUlib_eraseTextLine(&w_ltime); // [crispy] leveltime widget\n',
    '    HUlib_eraseTextLine(&w_ltime); // [crispy] leveltime widget\n'
    '    HUlib_eraseTextLine(&w_kills); // [crispy] level stats widget\n')
sub('strife/hu_stuff.c', '''        HUlib_clearTextLine(&w_ltime);
        s = str;
        while (*s)
            HUlib_addCharToTextLine(&w_ltime, *(s++));
    }
''', '''        HUlib_clearTextLine(&w_ltime);
        s = str;
        while (*s)
            HUlib_addCharToTextLine(&w_ltime, *(s++));
    }

    // [crispy] level stats in the chosen format, as in Crispy Doom (2026-12-16): kills only
    if (crispy->automapstats)
    {
        const int k = plr->killcount, t = totalkills;

        switch (crispy->statsformat)
        {
            case STATSFORMAT_REMAINING:
                M_snprintf(str, sizeof(str), "K %d", t - k);
                break;
            case STATSFORMAT_PERCENT:
                M_snprintf(str, sizeof(str), "K %d%%", t ? k * 100 / t : 100);
                break;
            case STATSFORMAT_BOOLEAN:
                M_snprintf(str, sizeof(str), "K %s", k >= t ? "YES" : "NO");
                break;
            default:
                M_snprintf(str, sizeof(str), "K %d/%d", k, t);
                break;
        }
        HUlib_clearTextLine(&w_kills);
        s = str;
        while (*s)
            HUlib_addCharToTextLine(&w_kills, *(s++));
    }
''')

# ---- weapon recoil pitch ----
sub('strife/d_player.h', '''    // [crispy] variable player view bob
    fixed_t		bob2;

} player_t;''', '''    // [crispy] variable player view bob
    fixed_t		bob2;

    // [crispy] the weapon's recoil pitch, as in Crispy Doom (MiSTer port 2026-12-16; not in saved games)
    int			recoilpitch, oldrecoilpitch;

} player_t;''')
sub('strife/p_pspr.c', '''    newstate = weaponinfo[player->readyweapon].atkstate;
    P_SetPsprite (player, ps_weapon, newstate);
''', '''    newstate = weaponinfo[player->readyweapon].atkstate;
    P_SetPsprite (player, ps_weapon, newstate);

    // [crispy] weapon recoil pitch, as in Crispy Doom (2026-12-16): the view only. Fist, crossbow, rifle,
    // missiles, grenades, flamer, mauler, Sigil, poison bolts, phosphor grenades, torpedo
    if (crispy->pitch)
    {
        static const int recoil[] = {0, 2, 4, 12, 8, 2, 12, 8, 2, 8, 20};
        if (player->readyweapon >= 0 && player->readyweapon < (int) (sizeof(recoil) / sizeof(*recoil)))
            player->recoilpitch = recoil[player->readyweapon];
    }
''')
sub('strife/p_user.c', '''    player->oldpitch = player->pitch;
''', '''    player->oldpitch = player->pitch;
    // [crispy] the weapon's recoil pitch goes back, one step a tic (2026-12-16)
    player->oldrecoilpitch = player->recoilpitch;
    if (player->recoilpitch > 0)
        player->recoilpitch -= 1;
    else if (player->recoilpitch < 0)
        player->recoilpitch += 1;
''')
sub('strife/r_main.c', '        pitch = LerpInt(player->oldpitch, player->pitch);\n',
    '        pitch = LerpInt(player->oldpitch, player->pitch)\n'
    '                + LerpInt(player->oldrecoilpitch, player->recoilpitch);   // [crispy] recoil (2026-12-16)\n')
sub('strife/r_main.c', '        pitch = player->pitch;\n',
    '        pitch = player->pitch + player->recoilpitch;   // [crispy] recoil (2026-12-16)\n')
sub('strife/r_main.c', '    R_SetupPitch(pitch);  // villsa [STRIFE]',
    '    // [crispy] the recoil kept within the look range (2026-12-16)\n'
    '    if (pitch > LOOKDIRMAX)\n        pitch = LOOKDIRMAX;\n    else if (pitch < -LOOKDIRMIN)\n        pitch = -LOOKDIRMIN;\n'
    '    R_SetupPitch(pitch);  // villsa [STRIFE]')

# ---- randomly mirrored corpses and death animations ----
sub('strife/r_things.c', '\tlump = sprframe->lump[0];\n\tflip = (boolean)sprframe->flip[0];\n    }\n    \n'
    '    // calculate edges of the shape\n    tx -= spriteoffset[lump];\t', '''	lump = sprframe->lump[0];
	flip = (boolean)sprframe->flip[0];
    }

    // [crispy] randomly mirrored corpses and death animations, as in Crispy Doom (2026-12-16)
    if (crispy->flipcorpses &&
        (thing->flags & MF_CORPSE || (thing->flags & MF_COUNTKILL && !(thing->flags & MF_SHOOTABLE))) &&
        (thing->health & 1))
    {
        flip = !flip;
        tx -= spritewidth[lump] - spriteoffset[lump] - spriteoffset[lump];   // the mirrored offset
    }

    // calculate edges of the shape
    tx -= spriteoffset[lump];	''')

# ---- extended automap colors: teleporters green, secret sectors blue with the map cheat (Strife already marks
#      its exits; its palette has no purple) ----
sub('strife/d_main.c', '    M_BindIntVariable("crispy_pitch",           &crispy->pitch);\n',
    '    M_BindIntVariable("crispy_pitch",           &crispy->pitch);\n'
    '    M_BindIntVariable("crispy_extautomap",      &crispy->extautomap);\n')
sub('strife/am_map.c', '''            else if(!line->backsector)
            {
                AM_drawMline(&l, WALLCOLORS);
            }
            else
            {
                if(line->special == 39)
                { // teleporters
                    AM_drawMline(&l, WALLCOLORS+WALLRANGE/2);
                }''', '''            else if(!line->backsector)
            {
                // [crispy] extended automap colors (2026-12-16): secret sectors with the map cheat
                if (crispy->extautomap && cheating && line->frontsector->special == 9)
                    AM_drawMline(&l, 250);
                else
                AM_drawMline(&l, WALLCOLORS);
            }
            else
            {
                if(line->special == 39 ||
                   (crispy->extautomap && !(line->flags & ML_SECRET) && line->special == 97))
                { // teleporters ([crispy] green, also the repeatable ones)
                    AM_drawMline(&l, crispy->extautomap ? 101 : WALLCOLORS+WALLRANGE/2);
                }
                else if (crispy->extautomap && cheating &&
                         (line->backsector->special == 9 || line->frontsector->special == 9))
                {
                    AM_drawMline(&l, 250);
                }''')

# ---- the menu: a fourth Crispness page ----
sub('strife/m_menu.c', 'static void M_CrispnessPrev(int choice);\n', '''static void M_CrispnessPrev(int choice);
static void M_DrawCrispness4(void);   // [crispy] (2026-12-16)
static void M_CrispyToggleAutomapStats(int choice);
static void M_CrispyToggleStatsFormat(int choice);
static void M_CrispyToggleFlipCorpses(int choice);
static void M_CrispyTogglePitch(int choice);
static void M_CrispyToggleCrosshairTarget(int choice);
''')
sub('strife/m_menu.c', '''static menu_t *CrispnessMenus[] =
{
    &Crispness1Def,
    &Crispness2Def,
    &Crispness3Def,
};''', '''// [crispy] Crispy Doom's features Strife lacked (2026-12-16)
enum
{
    crispness_sep_visual4,
    crispness_flipcorpses,
    crispness_sep_visual4_,

    crispness_sep_navigational4,
    crispness_automapstats,
    crispness_statsformat,
    crispness_sep_navigational4_,

    crispness_sep_tactical4,
    crispness_pitch,
    crispness_crosshairtarget,
    crispness_sep_tactical4_,

    crispness4_next,
    crispness4_prev,
    crispness4_end
} crispness4_e;

static menuitem_t Crispness4Menu[] =
{
    {-1, "", 0, '\\0'},
    {2, "", M_CrispyToggleFlipCorpses, 'r'},
    {-1, "", 0, '\\0'},
    {-1, "", 0, '\\0'},
    {2, "", M_CrispyToggleAutomapStats, 's'},
    {2, "", M_CrispyToggleStatsFormat, 'l'},
    {-1, "", 0, '\\0'},
    {-1, "", 0, '\\0'},
    {2, "", M_CrispyTogglePitch, 'w'},
    {2, "", M_CrispyToggleCrosshairTarget, 'h'},
    {-1, "", 0, '\\0'},
    {1, "", M_CrispnessNext, 'n'},
    {1, "", M_CrispnessPrev, 'p'},
};

static menu_t Crispness4Def =
{
    crispness4_end,
    &OptionsDef,
    Crispness4Menu,
    M_DrawCrispness4,
    48, 30,
    1
};

static menu_t *CrispnessMenus[] =
{
    &Crispness1Def,
    &Crispness2Def,
    &Crispness3Def,
    &Crispness4Def,
};''', done='    &Crispness4Def,\n};')
sub('strife/m_menu.c', 'M_DrawCrispnessHeader("Crispness 1/3");', 'M_DrawCrispnessHeader("Crispness 1/4");')
sub('strife/m_menu.c', 'M_DrawCrispnessHeader("Crispness 2/3");', 'M_DrawCrispnessHeader("Crispness 2/4");')
sub('strife/m_menu.c', 'M_DrawCrispnessHeader("Crispness 3/3");', 'M_DrawCrispnessHeader("Crispness 3/4");')
sub('strife/m_menu.c', '    M_DrawCrispnessGoto(crispness3_next, "First Page >");',
    '    M_DrawCrispnessGoto(crispness3_next, "Next Page >");')
sub('strife/m_menu.c', '''void M_Options(int choice)
{''', '''// [crispy] Crispy Doom's features Strife lacked (2026-12-16)
static multiitem_t multiitem_statsformat4[NUM_STATSFORMATS] =
{
    {STATSFORMAT_RATIO, "ratio"},
    {STATSFORMAT_REMAINING, "remaining"},
    {STATSFORMAT_PERCENT, "percent"},
    {STATSFORMAT_BOOLEAN, "boolean"},
};

static void M_CrispyToggleAutomapStats(int choice)
{
    // off, in automap, always
    crispy->automapstats = (crispy->automapstats + (choice ? 1 : NUM_WIDGETS - 2)) % (NUM_WIDGETS - 1);
}

static void M_CrispyToggleStatsFormat(int choice)
{
    if (crispy->automapstats)
        crispy->statsformat = (crispy->statsformat + (choice ? 1 : NUM_STATSFORMATS - 1)) % NUM_STATSFORMATS;
}

static void M_CrispyToggleFlipCorpses(int choice)
{
    crispy->flipcorpses = !crispy->flipcorpses;
}

static void M_CrispyTogglePitch(int choice)
{
    crispy->pitch = !crispy->pitch;
}

static void M_CrispyToggleCrosshairTarget(int choice)
{
    if (crispy->crosshair)
        crispy->crosshairtarget = !crispy->crosshairtarget;
}

static void M_DrawCrispness4(void)
{
    M_DrawCrispnessBackground();

    M_DrawCrispnessHeader("Crispness 4/4");

    M_DrawCrispnessSeparator(crispness_sep_visual4, "Visual");
    M_DrawCrispnessItem(crispness_flipcorpses, "Randomly Mirrored Corpses", crispy->flipcorpses, true);

    M_DrawCrispnessSeparator(crispness_sep_navigational4, "Navigational");
    M_DrawCrispnessMultiItem(crispness_automapstats, "Show Level Stats", multiitem_widgets, crispy->automapstats, true);
    M_DrawCrispnessMultiItem(crispness_statsformat, "Level Stats Format", multiitem_statsformat4, crispy->statsformat, crispy->automapstats);

    M_DrawCrispnessSeparator(crispness_sep_tactical4, "Tactical");
    M_DrawCrispnessItem(crispness_pitch, "Weapon Recoil Pitch", crispy->pitch, true);
    M_DrawCrispnessItem(crispness_crosshairtarget, "Highlight on Target", crispy->crosshairtarget, crispy->crosshair && !TRANSLUCENT_HUD);

    M_DrawCrispnessGoto(crispness4_next, "First Page >");
    M_DrawCrispnessGoto(crispness4_prev, "< Prev Page");

    dp_translation = NULL;
}

void M_Options(int choice)
{''', done='static void M_CrispyToggleAutomapStats(int choice)\n{')
# ---- page 4: EXTENDED AUTOMAP COLORS (added to the page above) ----
sub('strife/m_menu.c', '    crispness_statsformat,\n    crispness_sep_navigational4_,',
    '    crispness_statsformat,\n    crispness_extautomap,\n    crispness_sep_navigational4_,')
sub('strife/m_menu.c', '''    {2, "", M_CrispyToggleStatsFormat, 'l'},\n''',
    '''    {2, "", M_CrispyToggleStatsFormat, 'l'},\n    {2, "", M_CrispyToggleExtAutomap, 'e'},\n''')
sub('strife/m_menu.c', 'static void M_CrispyToggleCrosshairTarget(int choice);\n',
    'static void M_CrispyToggleCrosshairTarget(int choice);\nstatic void M_CrispyToggleExtAutomap(int choice);\n')
sub('strife/m_menu.c', 'static void M_DrawCrispness4(void)\n{', '''static void M_CrispyToggleExtAutomap(int choice)
{
    crispy->extautomap = !crispy->extautomap;
}

static void M_DrawCrispness4(void)
{''')
sub('strife/m_menu.c', '''    M_DrawCrispnessMultiItem(crispness_statsformat, "Level Stats Format", multiitem_statsformat4, crispy->statsformat, crispy->automapstats);
''', '''    M_DrawCrispnessMultiItem(crispness_statsformat, "Level Stats Format", multiitem_statsformat4, crispy->statsformat, crispy->automapstats);
    M_DrawCrispnessItem(crispness_extautomap, "Extended Automap Colors", crispy->extautomap, true);
''')
# Strife's menu font is wide: the full Doom label ran over the line (seen on the SS1, 2026-12-16)
sub('strife/m_menu.c', '"Randomly Mirrored Corpses", crispy->flipcorpses', '"Mirrored Corpses", crispy->flipcorpses')
print('patch_crispy_strife: done')
