"""Crispy Hexen: Crispy Doom's Crispness features that Hexen lacked (WindyCityJess, 2026-12-16, developed with the
assistance of AI; Jess's goal "apply CrispyDoom's enhancements to all cores that support it").
  Crispness 3/4: the crosshair's COLOR INDICATES HEALTH and HIGHLIGHT ON TARGET; NAVIGATIONAL: SHOW LEVEL STATS
  (kills and secrets of this visit to the map: Hexen keeps no totals, so they are counted from the map as it is),
  LEVEL STATS FORMAT, SHOW LEVEL TIME, REPORT REVEALED SECRETS, EXTENDED AUTOMAP COLORS (secret sectors purple with
  the map cheat; Hexen already colors locked doors, teleporters and exits).
  Crispness 4/4: COLORIZE STATUS BAR (health; Hexen already draws it red below 25), RANDOMLY MIRRORED CORPSES,
  WEAPON RECOIL PITCH. Hexen has jumping, smooth automap lines and walking over monsters of its own.
Each change is applied once; the script can run on a tree it already patched. usage: patch_crispy_hexen.py <crispydoom>"""
import os, sys
R = sys.argv[1]


def sub(rel, old, new, count=1, done=None):
    p = os.path.join(R, 'src', rel)
    s = open(p, encoding='latin1', newline='').read()
    if new in s or (done and done in s):   # done: a mark of a change that a later one added to
        return
    if s.count(old) != count:
        sys.exit('patch_crispy_hexen: %s: %d x %r' % (rel, s.count(old), old[:80]))
    open(p, 'w', encoding='latin1', newline='').write(s.replace(old, new))


# ---- the settings, saved in crispy-hexen.cfg ----
sub('hexen/h2_main.c', '    M_BindIntVariable("crispy_playercoords",    &crispy->playercoords);\n',
    '    M_BindIntVariable("crispy_playercoords",    &crispy->playercoords);\n'
    '    // [crispy] as in Crispy Doom (MiSTer port 2026-12-16)\n'
    '    M_BindIntVariable("crispy_crosshairhealth", &crispy->crosshairhealth);\n'
    '    M_BindIntVariable("crispy_crosshairtarget", &crispy->crosshairtarget);\n'
    '    M_BindIntVariable("crispy_automapstats",    &crispy->automapstats);\n'
    '    M_BindIntVariable("crispy_statsformat",     &crispy->statsformat);\n'
    '    M_BindIntVariable("crispy_leveltime",       &crispy->leveltime);\n'
    '    M_BindIntVariable("crispy_secretmessage",   &crispy->secretmessage);\n'
    '    M_BindIntVariable("crispy_extautomap",      &crispy->extautomap);\n'
    '    M_BindIntVariable("crispy_coloredhud",      &crispy->coloredhud);\n'
    '    M_BindIntVariable("crispy_flipcorpses",     &crispy->flipcorpses);\n'
    '    M_BindIntVariable("crispy_pitch",           &crispy->pitch);\n')

# ---- crosshair: health color and target highlight ----
sub('hexen/sb_bar.c', '''static byte *R_CrosshairColor (void)
{
    if (crispy->crosshaircolor == CROSSHAIRCOLOR_HE_GOLD)''', '''static byte *R_CrosshairColor (void)
{
    player_t *const p = &players[consoleplayer];

    // [crispy] highlight on target and color by health, as Crispy Doom's R_LaserspotColor() (2026-12-16)
    if (crispy->crosshairtarget)
    {
        P_AimLineAttack(p->mo, p->mo->angle, 16 * 64 * FRACUNIT);
        if (linetarget)
        {
            return cr[CR_GRAY];
        }
    }
    if (crispy->crosshairhealth)
    {
        const int health = p->health;

        if (p->cheats & CF_GODMODE || p->powers[pw_invulnerability])
            return cr[CR_GRAY];
        else if (health < 25)
            return cr[CR_RED];
        else if (health < 50)
            return cr[CR_GOLD];
        else if (health <= 100)
            return cr[CR_GREEN];
        else
            return cr[CR_BLUE];
    }
    if (crispy->crosshaircolor == CROSSHAIRCOLOR_HE_GOLD)''')

# ---- level stats, level time (the left widget, as in Crispy Heretic) ----
sub('hexen/h2_main.c', 'static void CrispyDrawStats (void)\n{', '''// [crispy] one level stat in the chosen format, as Crispy Doom's crispy_statslines (2026-12-16)
static void CrispyStat (char *str, size_t size, const char *label, int count, int total)
{
    switch (crispy->statsformat)
    {
        case STATSFORMAT_REMAINING:
            M_snprintf(str, size, "%s%d", label, total - count);
            break;
        case STATSFORMAT_PERCENT:
            M_snprintf(str, size, "%s%d%%", label, total ? count * 100 / total : 100);
            break;
        case STATSFORMAT_BOOLEAN:
            M_snprintf(str, size, "%s%s", label, count >= total ? "YES" : "NO");
            break;
        default:
            M_snprintf(str, size, "%s%d/%d", label, count, total);
            break;
    }
}

// [crispy] Hexen counts no totals: kills from the map's monsters (dead or alive), secrets from the secret sectors
// left plus the ones found on this visit
static void CrispyCountStats (int *kills, int *totalkills, int *secrets, int *totalsecrets)
{
    thinker_t *th;
    int i;

    *kills = *totalkills = 0;
    for (th = thinkercap.next; th != &thinkercap; th = th->next)
    {
        if (th->function == P_MobjThinker)
        {
            const mobj_t *const mo = (mobj_t *) th;
            if (mo->flags & MF_COUNTKILL)
            {
                (*totalkills)++;
                if (mo->health <= 0)
                    (*kills)++;
            }
        }
    }
    *secrets = players[consoleplayer].secretcount;
    *totalsecrets = *secrets;
    for (i = 0; i < numsectors; i++)
    {
        if (sectors[i].special == 9)
            (*totalsecrets)++;
    }
}

int crispy_left_widget_w; // [crispy] (2026-12-16)

static void CrispyDrawStats (void)
{''', done='static void CrispyCountStats (int *kills')
sub('hexen/h2_main.c', '''    right_widget_w = 0;
    right_widget_h = 0;
    right_widget_x = coord_x + WIDESCREENDELTA;
''', '''    right_widget_w = 0;
    right_widget_h = 0;
    right_widget_x = coord_x + WIDESCREENDELTA;

    // [crispy] level stats and level time on the left, as in Crispy Heretic (2026-12-16)
    crispy_left_widget_w = 0;
    if (crispy->automapstats == WIDGETS_ALWAYS || (automapactive && crispy->automapstats != WIDGETS_OFF))
    {
        int k, tk, s, ts;

        CrispyCountStats(&k, &tk, &s, &ts);
        CrispyStat(str, sizeof(str), "K ", k, tk);
        MN_DrTextA(str, 0 - WIDESCREENDELTA, 1*height);
        crispy_left_widget_w = MN_TextAWidth(str);
        CrispyStat(str, sizeof(str), "S ", s, ts);
        MN_DrTextA(str, 0 - WIDESCREENDELTA, 2*height);
    }
    if (crispy->leveltime == WIDGETS_ALWAYS || (automapactive && crispy->leveltime == WIDGETS_AUTOMAP))
    {
        const int time = leveltime / TICRATE;

        M_snprintf(str, sizeof(str), "%02d:%02d", time/60, time%60);
        MN_DrTextA(str, 0 - WIDESCREENDELTA, 3*height);
    }
''')

# ---- report revealed secrets ----
sub('hexen/p_spec.c', '''        case 9:                // SecretArea
            player->secretcount++;
            sector->special = 0;
            break;
''', '''        case 9:                // SecretArea
            player->secretcount++;
            sector->special = 0;
            // [crispy] report the secret, as in Crispy Doom (2026-12-16)
            if (messageson && crispy->secretmessage && player == &players[consoleplayer])
            {
                static char str_count[32];
                int i, left = 0;

                for (i = 0; i < numsectors; i++)
                {
                    if (sectors[i].special == 9)
                        left++;
                }
                M_snprintf(str_count, sizeof(str_count), "SECRET %d OF %d REVEALED!",
                           player->secretcount, player->secretcount + left);
                P_SetYellowMessage(player, (crispy->secretmessage == SECRETMESSAGE_COUNT) ? str_count
                                   : "A SECRET IS REVEALED!", true);
                S_StartSound(NULL, SFX_CHAT);
            }
            break;
''', done='// [crispy] report the secret, as in Crispy Doom (2026-12-16)')

# ---- extended automap colors: secret sectors purple with the map cheat ----
sub('hexen/am_map.c', '''            if (!lines[i].backsector)
            {
                AM_drawMline(&l, WALLCOLORS + lightlev);
            }
            else
            {
                if (lines[i].flags & ML_SECRET) // secret door''', '''            if (!lines[i].backsector)
            {
                // [crispy] extended automap colors (2026-12-16): secret sectors purple with the map cheat
                if (crispy->extautomap && cheating && lines[i].frontsector->special == 9)
                    AM_drawMline(&l, 237);
                else
                AM_drawMline(&l, WALLCOLORS + lightlev);
            }
            else
            {
                if (crispy->extautomap && cheating &&
                    (lines[i].backsector->special == 9 || lines[i].frontsector->special == 9))
                {
                    AM_drawMline(&l, 237);
                }
                else if (lines[i].flags & ML_SECRET) // secret door''')

# ---- colorized health number ----
sub('hexen/sb_bar.c', '''            V_DrawPatch(41, 178, PatchARMCLEAR);
            if (temp >= 25)
            {
                DrINumber(temp, 40, 176);
            }''', '''            V_DrawPatch(41, 178, PatchARMCLEAR);
            if (temp >= 25)
            {
                // [crispy] colorized status bar, as in Crispy Doom (2026-12-16)
                if (crispy->coloredhud & COLOREDHUD_BAR)
                    dp_translation = (CPlayer->cheats & CF_GODMODE || CPlayer->powers[pw_invulnerability]) ?
                                     cr[CR_GRAY] : temp < 50 ? cr[CR_GOLD] : cr[CR_GREEN];
                DrINumber(temp, 40, 176);
                dp_translation = NULL;
            }''')
sub('hexen/sb_bar.c', '''        temp = CPlayer->mo->health;
        if (temp >= 25)
        {
            DrINumber(temp, 5 - sboffset, 182);
        }''', '''        temp = CPlayer->mo->health;
        if (temp >= 25)
        {
            if (crispy->coloredhud & COLOREDHUD_BAR)   // [crispy] (2026-12-16)
                dp_translation = (CPlayer->cheats & CF_GODMODE || CPlayer->powers[pw_invulnerability]) ?
                                 cr[CR_GRAY] : temp < 50 ? cr[CR_GOLD] : temp <= 100 ? cr[CR_GREEN] : cr[CR_BLUE];
            DrINumber(temp, 5 - sboffset, 182);
            dp_translation = NULL;
        }''')

# ---- weapon recoil pitch ----
sub('hexen/h2def.h', '} player_t;', '''    // [crispy] the weapon's recoil pitch, as in Crispy Doom (MiSTer port 2026-12-16; not in saved games)
    fixed_t recoilpitch, oldrecoilpitch;
} player_t;''')

sub('hexen/p_pspr.c', '''    P_SetPsprite(player, ps_weapon, attackState);
    P_NoiseAlert(player->mo, player->mo);''', '''    P_SetPsprite(player, ps_weapon, attackState);
    // [crispy] weapon recoil pitch, as in Crispy Doom (2026-12-16): the view only. Per class (fighter, cleric,
    // mage, pig) and weapon, light for the first, strong for the fourth
    if (crispy->pitch)
    {
        static const int recoil[4][NUMWEAPONS] = {{-2, 4, 8, 16}, {-2, 4, 8, 16}, {2, 4, 6, 16}, {0, 0, 0, 0}};
        if (player->class < 4 && player->readyweapon >= 0 && player->readyweapon < NUMWEAPONS)
            player->recoilpitch = recoil[player->class][player->readyweapon];
    }
    P_NoiseAlert(player->mo, player->mo);''', done='// [crispy] weapon recoil pitch, as in Crispy Doom (2026-12-16): the view only. Per class')
sub('hexen/p_user.c', '''    P_CalcHeight(player);
    if (player->mo->subsector->sector->special)
    {
        P_PlayerInSpecialSector(player);
    }''', '''    P_CalcHeight(player);
    // [crispy] the weapon's recoil pitch goes back, one step a tic (2026-12-16)
    player->oldrecoilpitch = player->recoilpitch;
    if (player->recoilpitch > 0)
        player->recoilpitch -= 1;
    else if (player->recoilpitch < 0)
        player->recoilpitch += 1;
    if (player->mo->subsector->sector->special)
    {
        P_PlayerInSpecialSector(player);
    }''')
sub('hexen/r_main.c', '        pitch = LerpInt(player->oldlookdir, player->lookdir);\n',
    '        pitch = LerpInt(player->oldlookdir, player->lookdir)\n'
    '                + LerpFixed(player->oldrecoilpitch, player->recoilpitch);   // [crispy] recoil (2026-12-16)\n')
sub('hexen/r_main.c', '        pitch = player->lookdir; // [crispy]\n',
    '        pitch = player->lookdir + player->recoilpitch; // [crispy]\n')

# ---- randomly mirrored corpses and death animations ----
sub('hexen/r_things.c', '''        lump = sprframe->lump[0];
        flip = (boolean) sprframe->flip[0];
    }

//
// calculate edges of the shape
//
    tx -= spriteoffset[lump];''', '''        lump = sprframe->lump[0];
        flip = (boolean) sprframe->flip[0];
    }

    // [crispy] randomly mirrored corpses and death animations, as in Crispy Doom (2026-12-16)
    if (crispy->flipcorpses &&
        (thing->flags & MF_CORPSE || (thing->flags & MF_COUNTKILL && !(thing->flags & MF_SHOOTABLE))) &&
        (thing->health & 1))
    {
        flip = !flip;
        tx -= spritewidth[lump] - spriteoffset[lump] - spriteoffset[lump];   // the mirrored offset
    }

//
// calculate edges of the shape
//
    tx -= spriteoffset[lump];''')

# ---- the menu: page 3 gets the crosshair and navigational lines, page 4 the rest ----
sub('hexen/mn_menu.c', '    MENU_CRISPNESS3,\n    MENU_NONE', '    MENU_CRISPNESS3,\n    MENU_CRISPNESS4,\n    MENU_NONE')
sub('hexen/mn_menu.c', 'static void DrawCrispness3(void);\n', '''static void DrawCrispness3(void);
static void DrawCrispness4(void);
static void CrispyCrosshairHealth(int option);
static void CrispyCrosshairTarget(int option);
static void CrispyAutomapStats(int option);
static void CrispyStatsFormat(int option);
static void CrispyLevelTime(int option);
static void CrispySecretMessage(int option);
static void CrispyExtAutomap(int option);
static void CrispyColoredHud(int option);
static void CrispyFlipCorpses(int option);
static void CrispyPitch(int option);
''')
sub('hexen/mn_menu.c', '#define NUM_CRISPNESS_MENUS 3', '#define NUM_CRISPNESS_MENUS 4')
sub('hexen/mn_menu.c', '''    {ITT_LRFUNC2, "CROSSHAIR COLOR:", CrispyCrosshairColor, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},''' + '   ' + '''
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_EFUNC, "FIRST PAGE", CrispyNextPage, 0, MENU_NONE},''', '''    {ITT_LRFUNC2, "CROSSHAIR COLOR:", CrispyCrosshairColor, 0, MENU_NONE},
    {ITT_LRFUNC2, "COLOR INDICATES HEALTH:", CrispyCrosshairHealth, 0, MENU_NONE},
    {ITT_LRFUNC2, "HIGHLIGHT ON TARGET:", CrispyCrosshairTarget, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_LRFUNC2, "SHOW LEVEL STATS:", CrispyAutomapStats, 0, MENU_NONE},
    {ITT_LRFUNC2, "LEVEL STATS FORMAT:", CrispyStatsFormat, 0, MENU_NONE},
    {ITT_LRFUNC2, "SHOW LEVEL TIME:", CrispyLevelTime, 0, MENU_NONE},
    {ITT_LRFUNC2, "REPORT REVEALED SECRETS:", CrispySecretMessage, 0, MENU_NONE},
    {ITT_LRFUNC2, "EXTENDED AUTOMAP COLORS:", CrispyExtAutomap, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_EFUNC, "NEXT PAGE", CrispyNextPage, 0, MENU_NONE},''')
sub('hexen/mn_menu.c', 'static void (*CrispnessMenuDrawers[])(void) = {', '''static MenuItem_t Crispness4Items[] = {   // [crispy] Crispy Doom's features Hexen lacked (2026-12-16)
    {ITT_LRFUNC2, "COLORIZE STATUS BAR:", CrispyColoredHud, 0, MENU_NONE},
    {ITT_LRFUNC2, "RANDOMLY MIRRORED CORPSES:", CrispyFlipCorpses, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_LRFUNC2, "WEAPON RECOIL PITCH:", CrispyPitch, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_EFUNC, "FIRST PAGE", CrispyNextPage, 0, MENU_NONE},
    {ITT_EFUNC, "PREV PAGE", CrispyPrevPage, 0, MENU_NONE},
};

static Menu_t Crispness4Menu = {
    68, 35,
    DrawCrispnessMenu,
    15, Crispness4Items,
    0,
    MENU_OPTIONS
};

static void (*CrispnessMenuDrawers[])(void) = {''', done='static MenuItem_t Crispness4Items[]')
sub('hexen/mn_menu.c', '    &DrawCrispness3,\n};', '    &DrawCrispness3,\n    &DrawCrispness4,\n};')
sub('hexen/mn_menu.c', '    MENU_CRISPNESS3,\n};', '    MENU_CRISPNESS3,\n    MENU_CRISPNESS4,\n};')
sub('hexen/mn_menu.c', '    &Crispness3Menu,\n};', '    &Crispness3Menu,\n    &Crispness4Menu,\n};')
sub('hexen/mn_menu.c', 'DrawCrispnessHeader("CRISPNESS 1/3");', 'DrawCrispnessHeader("CRISPNESS 1/4");')
sub('hexen/mn_menu.c', 'DrawCrispnessHeader("CRISPNESS 2/3");', 'DrawCrispnessHeader("CRISPNESS 2/4");')
sub('hexen/mn_menu.c', 'DrawCrispnessHeader("CRISPNESS 3/3");', 'DrawCrispnessHeader("CRISPNESS 3/4");')
sub('hexen/mn_menu.c', '''static void CrispyNextPage(int option)
{''', '''// [crispy] Crispy Doom's features Hexen lacked (2026-12-16)
static void CrispyCrosshairHealth(int option)
{
    if (crispy->crosshair)
        crispy->crosshairhealth = !crispy->crosshairhealth;
}

static void CrispyCrosshairTarget(int option)
{
    if (crispy->crosshair)
        crispy->crosshairtarget = !crispy->crosshairtarget;
}

static void CrispyAutomapStats(int option)
{
    // off, in automap, always (Hexen's status bar has no room for the "status bar" choice)
    ChangeSettingEnum(&crispy->automapstats, option, NUM_WIDGETS - 1);
}

static const multiitem_t multiitem_statsformat[NUM_STATSFORMATS] =
{
    {STATSFORMAT_RATIO, "RATIO"},
    {STATSFORMAT_REMAINING, "REMAINING"},
    {STATSFORMAT_PERCENT, "PERCENT"},
    {STATSFORMAT_BOOLEAN, "YES/NO"},
};

static void CrispyStatsFormat(int option)
{
    if (crispy->automapstats)
        ChangeSettingEnum(&crispy->statsformat, option, NUM_STATSFORMATS);
}

static void CrispyLevelTime(int option)
{
    ChangeSettingEnum(&crispy->leveltime, option, NUM_WIDGETS - 1);
}

static const multiitem_t multiitem_secretmessage[NUM_SECRETMESSAGE] =
{
    {SECRETMESSAGE_OFF, "OFF"},
    {SECRETMESSAGE_ON, "ON"},
    {SECRETMESSAGE_COUNT, "COUNT"},
};

static void CrispySecretMessage(int option)
{
    ChangeSettingEnum(&crispy->secretmessage, option, NUM_SECRETMESSAGE);
}

static void CrispyExtAutomap(int option)
{
    crispy->extautomap = !crispy->extautomap;
}

static void CrispyColoredHud(int option)
{
    crispy->coloredhud = (crispy->coloredhud & COLOREDHUD_BAR) ? COLOREDHUD_OFF : COLOREDHUD_BAR;
    SB_state = -1;
}

static void CrispyFlipCorpses(int option)
{
    crispy->flipcorpses = !crispy->flipcorpses;
}

static void CrispyPitch(int option)
{
    crispy->pitch = !crispy->pitch;
}

static void CrispyNextPage(int option)
{''', done="// [crispy] Crispy Doom's features Hexen lacked (2026-12-16)\nstatic void CrispyCrosshairHealth(int option)")
sub('hexen/mn_menu.c', '''    DrawCrispnessMultiItem(crispy->crosshaircolor+1, 185, 55, multiitem_he_crosshaircolor, !crispy->crosshair);
}''', '''    DrawCrispnessMultiItem(crispy->crosshaircolor+1, 185, 55, multiitem_he_crosshaircolor, !crispy->crosshair);

    // [crispy] Crispy Doom's features Hexen lacked (2026-12-16)
    DrawCrispnessItem(crispy->crosshairhealth, 68 + MN_TextAWidth("COLOR INDICATES HEALTH:") + 4, 65);
    DrawCrispnessItem(crispy->crosshairtarget, 68 + MN_TextAWidth("HIGHLIGHT ON TARGET:") + 4, 75);

    DrawCrispnessSubheader("NAVIGATIONAL", 95);
    DrawCrispnessMultiItem(crispy->automapstats, 68 + MN_TextAWidth("SHOW LEVEL STATS:") + 4, 105,
                           multiitem_widgets, false);
    DrawCrispnessMultiItem(crispy->statsformat, 68 + MN_TextAWidth("LEVEL STATS FORMAT:") + 4, 115,
                           multiitem_statsformat, !crispy->automapstats);
    DrawCrispnessMultiItem(crispy->leveltime, 68 + MN_TextAWidth("SHOW LEVEL TIME:") + 4, 125,
                           multiitem_widgets, false);
    DrawCrispnessMultiItem(crispy->secretmessage, 68 + MN_TextAWidth("REPORT REVEALED SECRETS:") + 4, 135,
                           multiitem_secretmessage, false);
    DrawCrispnessItem(crispy->extautomap, 68 + MN_TextAWidth("EXTENDED AUTOMAP COLORS:") + 4, 145);
}

static void DrawCrispness4(void)   // [crispy] Crispy Doom's features Hexen lacked (2026-12-16)
{
    DrawCrispnessHeader("CRISPNESS 4/4");

    DrawCrispnessSubheader("VISUAL", 25);
    DrawCrispnessItem(crispy->coloredhud & COLOREDHUD_BAR, 68 + MN_TextAWidth("COLORIZE STATUS BAR:") + 4, 35);
    DrawCrispnessItem(crispy->flipcorpses, 68 + MN_TextAWidth("RANDOMLY MIRRORED CORPSES:") + 4, 45);

    DrawCrispnessSubheader("TACTICAL", 65);
    DrawCrispnessItem(crispy->pitch, 68 + MN_TextAWidth("WEAPON RECOIL PITCH:") + 4, 75);
}''', done='static void DrawCrispness4(void)   // [crispy]')

# ---- NEGATIVE PLAYER HEALTH (Crispness 4/4, Jess 2026-12-16, recommendation 6): Hexen's small font draws -1 to -99 ----
sub('hexen/h2_main.c', '    M_BindIntVariable("crispy_pitch",           &crispy->pitch);\n',
    '    M_BindIntVariable("crispy_pitch",           &crispy->pitch);\n'
    '    M_BindIntVariable("crispy_neghealth",       &crispy->neghealth);\n')
sub('hexen/sb_bar.c', '''        temp = HealthMarker;
        if (temp < 0)
        {
            temp = 0;
        }''', '''        temp = HealthMarker;
        if (crispy->neghealth && CPlayer->mo->health < 0)   // [crispy] negative player health (2026-12-16)
        {
            temp = CPlayer->mo->health < -99 ? -99 : CPlayer->mo->health;
        }
        else if (temp < 0)
        {
            temp = 0;
        }''')
sub('hexen/sb_bar.c', '''            else
            {
                DrRedINumber(temp, 40, 176);
            }''', '''            else if (temp < 0)   // [crispy] negative player health (2026-12-16)
            {
                DrINumber(temp, 40, 176);
            }
            else
            {
                DrRedINumber(temp, 40, 176);
            }''')
sub('hexen/sb_bar.c', '''        else
        {
            DrRedINumber(temp, 5 - sboffset, 182);
        }''', '''        else if (crispy->neghealth && temp < 0)   // [crispy] negative player health (2026-12-16)
        {
            DrINumber(temp < -99 ? -99 : temp, 5 - sboffset, 182);
        }
        else
        {
            DrRedINumber(temp, 5 - sboffset, 182);
        }''')
sub('hexen/mn_menu.c', 'static void CrispyPitch(int option);\n', 'static void CrispyPitch(int option);\nstatic void CrispyNegHealth(int option);\n')
sub('hexen/mn_menu.c', '''    {ITT_LRFUNC2, "WEAPON RECOIL PITCH:", CrispyPitch, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},''', '''    {ITT_LRFUNC2, "WEAPON RECOIL PITCH:", CrispyPitch, 0, MENU_NONE},
    {ITT_LRFUNC2, "NEGATIVE PLAYER HEALTH:", CrispyNegHealth, 0, MENU_NONE},''')
sub('hexen/mn_menu.c', '''static void CrispyPitch(int option)
{
    crispy->pitch = !crispy->pitch;
}''', '''static void CrispyPitch(int option)
{
    crispy->pitch = !crispy->pitch;
}

static void CrispyNegHealth(int option)
{
    crispy->neghealth = !crispy->neghealth;
    SB_state = -1;
}''', done='static void CrispyNegHealth(int option)\n{')
sub('hexen/mn_menu.c', '''    DrawCrispnessItem(crispy->pitch, 68 + MN_TextAWidth("WEAPON RECOIL PITCH:") + 4, 75);
''', '''    DrawCrispnessItem(crispy->pitch, 68 + MN_TextAWidth("WEAPON RECOIL PITCH:") + 4, 75);
    DrawCrispnessItem(crispy->neghealth, 68 + MN_TextAWidth("NEGATIVE PLAYER HEALTH:") + 4, 85);
''')

# ---- per-map secret totals (Jess 2026-12-16, recommendation 5): the map's own count of secret sectors, read from
#      its SECTORS lump, so a hub map visited again still shows the secrets found on an earlier visit ----
sub('hexen/h2_main.c', '''static void CrispyCountStats (int *kills, int *totalkills, int *secrets, int *totalsecrets)
{''', '''// [crispy] the map's secret sectors as made (its SECTORS lump), for the totals across visits (2026-12-16)
int CrispySecretTotal (void)
{
    static int map = -1, total;
    char name[9];
    int lump;

    if (map != gamemap)
    {
        map = gamemap;
        total = 0;
        M_snprintf(name, sizeof(name), "MAP%02d", gamemap);
        if ((lump = W_CheckNumForName(name)) >= 0 && lump + ML_SECTORS < numlumps)
        {
            const mapsector_t *const ms = W_CacheLumpNum(lump + ML_SECTORS, PU_STATIC);
            const int n = W_LumpLength(lump + ML_SECTORS) / sizeof(mapsector_t);
            int i;

            for (i = 0; i < n; i++)
            {
                if (SHORT(ms[i].special) == 9)
                    total++;
            }
            W_ReleaseLumpNum(lump + ML_SECTORS);
        }
    }
    return total;
}

static void CrispyCountStats (int *kills, int *totalkills, int *secrets, int *totalsecrets)
{''')
sub('hexen/h2_main.c', '''    *secrets = players[consoleplayer].secretcount;
    *totalsecrets = *secrets;
    for (i = 0; i < numsectors; i++)
    {
        if (sectors[i].special == 9)
            (*totalsecrets)++;
    }
}''', '''    // found: the map's secrets less the ones not found yet (kept in the map's saved state across visits)
    *totalsecrets = CrispySecretTotal();
    *secrets = *totalsecrets;
    for (i = 0; i < numsectors; i++)
    {
        if (sectors[i].special == 9)
            (*secrets)--;
    }
    if (*secrets < 0)
        *secrets = 0;
}''')
sub('hexen/p_spec.c', '''                M_snprintf(str_count, sizeof(str_count), "SECRET %d OF %d REVEALED!",
                           player->secretcount, player->secretcount + left);''', '''                extern int CrispySecretTotal(void);   // h2_main.c: the map's secrets as made
                M_snprintf(str_count, sizeof(str_count), "SECRET %d OF %d REVEALED!",
                           CrispySecretTotal() - left, CrispySecretTotal());''', done='CrispySecretTotal() - left, CrispySecretTotal());')

# stronger recoil for the light weapons (Jess 2026-12-16, recommendation 1)
sub('hexen/p_pspr.c', 'static const int recoil[4][NUMWEAPONS] = {{-2, 4, 8, 16}, {-2, 4, 8, 16}, {2, 4, 6, 16}, {0, 0, 0, 0}};',
    'static const int recoil[4][NUMWEAPONS] = {{-3, 7, 9, 16}, {-3, 7, 9, 16}, {5, 7, 9, 16}, {0, 0, 0, 0}};')
# CrispySecretTotal() declared at the file's top (C90: no declaration after a statement)
sub('hexen/p_spec.c', "                extern int CrispySecretTotal(void);   // h2_main.c: the map's secrets as made\n",
    "                // [crispy] CrispySecretTotal(): declared at the file's top\n")
sub('hexen/p_spec.c', '#include "s_sound.h"\n',
    '#include "s_sound.h"\nint CrispySecretTotal(void);   // [crispy] h2_main.c: the map\'s secrets as made (2026-12-16)\n')
# ---- PLAY SOUNDS IN FULL LENGTH (Crispness 2/4, Jess 2026-12-16, recommendation 6): a monster keeps more than one
#      sound, and a removed thing's sound plays on where it was (Crispy Doom's S_UnlinkSound()) ----
sub('hexen/h2_main.c', '    M_BindIntVariable("crispy_neghealth",       &crispy->neghealth);\n',
    '    M_BindIntVariable("crispy_neghealth",       &crispy->neghealth);\n'
    '    M_BindIntVariable("crispy_soundfull",       &crispy->soundfull);\n')
sub('hexen/s_sound.c', '''        if (origin == Channel[i].mo)''', '''        if (origin == Channel[i].mo && !crispy->soundfull)   // [crispy] full length: several (2026-12-16)''')
sub('hexen/s_sound.c', 'static channel_t Channel[MAX_CHANNELS];\n', '''static channel_t Channel[MAX_CHANNELS];

// [crispy] play sounds in full length (2026-12-16): the removed thing's sounds go on from where it was
static mobj_t crispy_sobjs[MAX_CHANNELS];
void S_UnlinkSound(mobj_t *origin)
{
    int i;

    for (i = 0; origin && i < snd_Channels && i < MAX_CHANNELS; i++)
    {
        if (Channel[i].handle && Channel[i].mo == origin)
        {
            crispy_sobjs[i].x = origin->x;
            crispy_sobjs[i].y = origin->y;
            crispy_sobjs[i].z = origin->z;
            Channel[i].mo = &crispy_sobjs[i];
        }
    }
}
''')
sub('hexen/p_mobj.c', '''    // Stop any playing sound
    S_StopSound(mobj);''', '''    // Stop any playing sound ([crispy] or let it play on: full length, 2026-12-16)
    if (crispy->soundfull)
    {
        extern void S_UnlinkSound(mobj_t *origin);
        S_UnlinkSound(mobj);
    }
    else
    S_StopSound(mobj);''')
sub('hexen/mn_menu.c', 'static void CrispyNegHealth(int option);\n',
    'static void CrispyNegHealth(int option);\nstatic void CrispySoundFull(int option);\n')
sub('hexen/mn_menu.c', '    {ITT_LRFUNC2, "SOUND CHANNELS:", CrispySndChannels, 0, MENU_NONE},\n'
    '    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},\n    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},   \n',
    '    {ITT_LRFUNC2, "SOUND CHANNELS:", CrispySndChannels, 0, MENU_NONE},\n'
    '    {ITT_LRFUNC2, "PLAY SOUNDS IN FULL LENGTH:", CrispySoundFull, 0, MENU_NONE},\n    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},   \n')
sub('hexen/mn_menu.c', '''static void CrispyNegHealth(int option)
{''', '''static void CrispySoundFull(int option)   // [crispy] (2026-12-16)
{
    crispy->soundfull = !crispy->soundfull;
}

static void CrispyNegHealth(int option)
{''')
sub('hexen/mn_menu.c', '''    DrawCrispnessMultiItem(snd_Channels >> 4, 181, 45, multiitem_sndchannels, false);
''', '''    DrawCrispnessMultiItem(snd_Channels >> 4, 181, 45, multiitem_sndchannels, false);

    // Play sounds in full length (2026-12-16)
    DrawCrispnessItem(crispy->soundfull, 68 + MN_TextAWidth("PLAY SOUNDS IN FULL LENGTH:") + 4, 55);
''')
print('patch_crispy_hexen: done')
