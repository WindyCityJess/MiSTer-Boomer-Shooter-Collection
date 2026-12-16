"""Crispy Heretic: Crispy Doom's Crispness features that Heretic lacked (WindyCityJess, 2026-12-16, developed with
the assistance of AI; Jess's goal "apply CrispyDoom's enhancements to all cores that support it").
  Crosshair page: COLOR INDICATES HEALTH (Doom's colors: red < 25, gold < 50, green <= 100, blue above, gray when
  invulnerable) and HIGHLIGHT ON TARGET (gray while the shot would hit a monster).
Each change is applied once; the script can run on a tree it already patched. usage: patch_crispy_heretic.py <crispydoom>"""
import os, sys
R = sys.argv[1]


def sub(rel, old, new, count=1, done=None):
    p = os.path.join(R, 'src', rel)
    s = open(p, encoding='latin1', newline='').read()
    if new in s or (done and done in s):   # done: a mark of a change that a later one added to
        return
    if s.count(old) != count:
        sys.exit('patch_crispy_heretic: %s: %d x %r' % (rel, s.count(old), old[:80]))
    open(p, 'w', encoding='latin1', newline='').write(s.replace(old, new))


# ---- the settings, saved in crispy-heretic.cfg (m_config.c knows them from Doom) ----
sub('heretic/d_main.c', '    M_BindIntVariable("crispy_crosshair",       &crispy->crosshair);\n',
    '    M_BindIntVariable("crispy_crosshair",       &crispy->crosshair);\n'
    '    M_BindIntVariable("crispy_crosshairhealth", &crispy->crosshairhealth);   // [crispy] as in Doom (MiSTer port 2026-12-16)\n'
    '    M_BindIntVariable("crispy_crosshairtarget", &crispy->crosshairtarget);\n')

# ---- crosshair: health color and target highlight ----
sub('heretic/sb_bar.c', '''static byte *R_CrosshairColor (void)
{
    if (crispy->crosshaircolor == CROSSHAIRCOLOR_HE_GOLD)''', '''static byte *R_CrosshairColor (void)
{
    // [crispy] highlight on target and color by health, as Crispy Doom's R_LaserspotColor() (2026-12-16)
    if (crispy->crosshairtarget)
    {
        P_AimLineAttack(CPlayer->mo, CPlayer->mo->angle, 16 * 64 * FRACUNIT);
        if (linetarget)
        {
            return cr[CR_GRAY];
        }
    }
    if (crispy->crosshairhealth)
    {
        const int health = CPlayer->health;

        if (CPlayer->cheats & CF_GODMODE || CPlayer->powers[pw_invulnerability])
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

# ---- the menu: Crispness 3/3 ----
sub('heretic/mn_menu.c', 'static boolean CrispyCrosshairColor(int option);\n',
    'static boolean CrispyCrosshairColor(int option);\n'
    'static boolean CrispyCrosshairHealth(int option);\n'
    'static boolean CrispyCrosshairTarget(int option);\n')
sub('heretic/mn_menu.c', '''    {ITT_LRFUNC2, "CROSSHAIR COLOR:", CrispyCrosshairColor, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},''', '''    {ITT_LRFUNC2, "CROSSHAIR COLOR:", CrispyCrosshairColor, 0, MENU_NONE},
    {ITT_LRFUNC2, "COLOR INDICATES HEALTH:", CrispyCrosshairHealth, 0, MENU_NONE},
    {ITT_LRFUNC2, "HIGHLIGHT ON TARGET:", CrispyCrosshairTarget, 0, MENU_NONE},''')
sub('heretic/mn_menu.c', '''    ChangeSettingEnum(&crispy->crosshaircolor, option, NUM_HE_CROSSHAIRCOLOR);
    return true;
}
''', '''    ChangeSettingEnum(&crispy->crosshaircolor, option, NUM_HE_CROSSHAIRCOLOR);
    return true;
}

static boolean CrispyCrosshairHealth(int option)   // [crispy] as in Doom (2026-12-16)
{
    if (!crispy->crosshair)
    {
	    return true;
    }

    crispy->crosshairhealth = !crispy->crosshairhealth;
    return true;
}

static boolean CrispyCrosshairTarget(int option)
{
    if (!crispy->crosshair)
    {
	    return true;
    }

    crispy->crosshairtarget = !crispy->crosshairtarget;
    return true;
}
''')
sub('heretic/mn_menu.c', '''    DrawCrispnessMultiItem(crispy->crosshaircolor+1, 185, 125, multiitem_he_crosshaircolor, !crispy->crosshair);
''', '''    DrawCrispnessMultiItem(crispy->crosshaircolor+1, 185, 125, multiitem_he_crosshaircolor, !crispy->crosshair);

    // Color indicates health, highlight on target (2026-12-16)
    DrawCrispnessItem(crispy->crosshairhealth, 68 + MN_TextAWidth("COLOR INDICATES HEALTH:") + 4, 135);
    DrawCrispnessItem(crispy->crosshairtarget, 68 + MN_TextAWidth("HIGHLIGHT ON TARGET:") + 4, 145);
''')
# ---- EXTENDED AUTOMAP COLORS (Crispness 2/3): teleporters cyan (green is Heretic's green key), exits white,
#      secret sectors purple while the map cheat is on; Heretic already colors its locked doors ----
sub('heretic/d_main.c', '    M_BindIntVariable("crispy_crosshairtarget", &crispy->crosshairtarget);\n',
    '    M_BindIntVariable("crispy_crosshairtarget", &crispy->crosshairtarget);\n'
    '    M_BindIntVariable("crispy_extautomap",      &crispy->extautomap);\n')
sub('heretic/am_map.c', '''            if (!lines[i].backsector)
            {
                AM_drawMline(&l, WALLCOLORS + lightlev);
            }
            else
            {
                if (lines[i].special == 39)
                {               // teleporters
                    AM_drawMline(&l, WALLCOLORS + WALLRANGE / 2);
                }''', '''            // [crispy] extended automap colors, as in Crispy Doom (2026-12-16): exits white
            if (crispy->extautomap && (lines[i].special == 11 || lines[i].special == 51 ||
                                       lines[i].special == 52 || lines[i].special == 105))
            {
                AM_drawMline(&l, 35);
                continue;
            }
            if (!lines[i].backsector)
            {
                // [crispy] the boundaries of secret sectors purple while the map cheat is on
                if (crispy->extautomap && cheating && lines[i].frontsector->special == 9)
                    AM_drawMline(&l, 175);
                else
                AM_drawMline(&l, WALLCOLORS + lightlev);
            }
            else
            {
                if (lines[i].special == 39 ||
                    (crispy->extautomap && !(lines[i].flags & ML_SECRET) && lines[i].special == 97))
                {               // teleporters ([crispy] cyan, also the repeatable ones)
                    AM_drawMline(&l, crispy->extautomap ? 204 : WALLCOLORS + WALLRANGE / 2);
                }
                else if (crispy->extautomap && cheating &&
                         (lines[i].backsector->special == 9 || lines[i].frontsector->special == 9))
                {
                    AM_drawMline(&l, 175);
                }''')
sub('heretic/mn_menu.c', 'static boolean CrispySecretMessage(int option);\n',
    'static boolean CrispySecretMessage(int option);\n'
    'static boolean CrispyExtAutomap(int option);\n')
sub('heretic/mn_menu.c', '''    {ITT_LRFUNC2, "REPORT REVEALED SECRETS:", CrispySecretMessage, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},''', '''    {ITT_LRFUNC2, "REPORT REVEALED SECRETS:", CrispySecretMessage, 0, MENU_NONE},
    {ITT_LRFUNC2, "EXTENDED AUTOMAP COLORS:", CrispyExtAutomap, 0, MENU_NONE},''')
sub('heretic/mn_menu.c', '''static boolean CrispySecretMessage(int option)
{
    ChangeSettingEnum(&crispy->secretmessage, option, NUM_SECRETMESSAGE);
    return true;
}
''', '''static boolean CrispySecretMessage(int option)
{
    ChangeSettingEnum(&crispy->secretmessage, option, NUM_SECRETMESSAGE);
    return true;
}

static boolean CrispyExtAutomap(int option)   // [crispy] as in Doom (2026-12-16)
{
    crispy->extautomap = !crispy->extautomap;
    return true;
}
''')
sub('heretic/mn_menu.c', '''    DrawCrispnessMultiItem(crispy->secretmessage, 250, 115, multiitem_secretmessage, false);
''', '''    DrawCrispnessMultiItem(crispy->secretmessage, 250, 115, multiitem_secretmessage, false);

    // Extended automap colors (2026-12-16)
    DrawCrispnessItem(crispy->extautomap, 68 + MN_TextAWidth("EXTENDED AUTOMAP COLORS:") + 4, 125);
''')

# ---- LEVEL STATS FORMAT (Crispness 2/3): ratio, remaining, percent or yes/no, as in Crispy Doom ----
sub('heretic/d_main.c', '    M_BindIntVariable("crispy_extautomap",      &crispy->extautomap);\n',
    '    M_BindIntVariable("crispy_extautomap",      &crispy->extautomap);\n'
    '    M_BindIntVariable("crispy_statsformat",     &crispy->statsformat);\n')
sub('heretic/d_main.c', 'static void CrispyDrawStats (void)\n{', '''// [crispy] one level stat in the chosen format, as Crispy Doom's crispy_statslines (2026-12-16)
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

static void CrispyDrawStats (void)
{''')
sub('heretic/d_main.c', '''        M_snprintf(str, sizeof(str), "K %d/%d", player->killcount, totalkills);
        MN_DrTextA(str, left_widget_x, 1*height);''', '''        CrispyStat(str, sizeof(str), "K ", player->killcount, totalkills);
        MN_DrTextA(str, left_widget_x, 1*height);''')
sub('heretic/d_main.c', '''        M_snprintf(str, sizeof(str), "I %d/%d", player->itemcount, totalitems);''',
    '''        CrispyStat(str, sizeof(str), "I ", player->itemcount, totalitems);''')
sub('heretic/d_main.c', '''        M_snprintf(str, sizeof(str), "S %d/%d", player->secretcount, totalsecret);''',
    '''        CrispyStat(str, sizeof(str), "S ", player->secretcount, totalsecret);''')
sub('heretic/d_main.c', '''        M_snprintf(str, sizeof(str), "K %d/%d I %d/%d S %d/%d",
                    player->killcount, totalkills,
                    player->itemcount, totalitems,
                    player->secretcount, totalsecret);''', '''        char k[16], it[16], s[16];

        CrispyStat(k, sizeof(k), "K ", player->killcount, totalkills);
        CrispyStat(it, sizeof(it), "I ", player->itemcount, totalitems);
        CrispyStat(s, sizeof(s), "S ", player->secretcount, totalsecret);
        M_snprintf(str, sizeof(str), "%s %s %s", k, it, s);''')
sub('heretic/mn_menu.c', 'static boolean CrispyExtAutomap(int option);\n',
    'static boolean CrispyExtAutomap(int option);\n'
    'static boolean CrispyStatsFormat(int option);\n')
sub('heretic/mn_menu.c', '''    {ITT_LRFUNC2, "EXTENDED AUTOMAP COLORS:", CrispyExtAutomap, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},''', '''    {ITT_LRFUNC2, "EXTENDED AUTOMAP COLORS:", CrispyExtAutomap, 0, MENU_NONE},
    {ITT_LRFUNC2, "LEVEL STATS FORMAT:", CrispyStatsFormat, 0, MENU_NONE},''')
sub('heretic/mn_menu.c', '''static boolean CrispyExtAutomap(int option)   // [crispy] as in Doom (2026-12-16)
{
    crispy->extautomap = !crispy->extautomap;
    return true;
}
''', '''static boolean CrispyExtAutomap(int option)   // [crispy] as in Doom (2026-12-16)
{
    crispy->extautomap = !crispy->extautomap;
    return true;
}

static const multiitem_t multiitem_statsformat[NUM_STATSFORMATS] =
{
    {STATSFORMAT_RATIO, "RATIO"},
    {STATSFORMAT_REMAINING, "REMAINING"},
    {STATSFORMAT_PERCENT, "PERCENT"},
    {STATSFORMAT_BOOLEAN, "YES/NO"},
};

static boolean CrispyStatsFormat(int option)
{
    if (!crispy->automapstats)
    {
        return true;
    }
    ChangeSettingEnum(&crispy->statsformat, option, NUM_STATSFORMATS);
    return true;
}
''')
sub('heretic/mn_menu.c', '''    DrawCrispnessItem(crispy->extautomap, 68 + MN_TextAWidth("EXTENDED AUTOMAP COLORS:") + 4, 125);
''', '''    DrawCrispnessItem(crispy->extautomap, 68 + MN_TextAWidth("EXTENDED AUTOMAP COLORS:") + 4, 125);

    // Level stats format (2026-12-16)
    DrawCrispnessMultiItem(crispy->statsformat, 68 + MN_TextAWidth("LEVEL STATS FORMAT:") + 4, 135,
                           multiitem_statsformat, !crispy->automapstats);
''')

# ==== Crispness 4/4: COLORIZE STATUS BAR, RANDOMLY MIRRORED CORPSES, WEAPON RECOIL PITCH, ALLOW JUMPING ====
sub('heretic/d_main.c', '    M_BindIntVariable("crispy_statsformat",     &crispy->statsformat);\n',
    '    M_BindIntVariable("crispy_statsformat",     &crispy->statsformat);\n'
    '    M_BindIntVariable("crispy_coloredhud",      &crispy->coloredhud);\n'
    '    M_BindIntVariable("crispy_flipcorpses",     &crispy->flipcorpses);\n'
    '    M_BindIntVariable("crispy_pitch",           &crispy->pitch);\n'
    '    M_BindIntVariable("crispy_jump",            &crispy->jump);\n')

# the player's new fields (not in saved games: they start at 0)
sub('heretic/doomdef.h', '''    // [crispy] variable player view bob
    fixed_t bob2;
} player_t;''', '''    // [crispy] variable player view bob
    fixed_t bob2;

    // [crispy] as in Crispy Doom (MiSTer port 2026-12-16): delay of the next jump, the weapon's recoil pitch
    unsigned int jumpTics;
    fixed_t recoilpitch, oldrecoilpitch;
} player_t;''')
sub('heretic/p_local.h', 'extern mobj_t *linetarget;      // who got hit (or NULL)\n',
    'extern mobj_t *linetarget;      // who got hit (or NULL)\n'
    '#define AFLAG_JUMP 0x80         // [crispy] jumping, in ticcmd_t.arti (artifacts are below it, 0xff skips)\n')

# jumping: the jump key, or the fly-down button (the pad's Run button) while not flying
sub('heretic/g_game.c', '''    else if (gamekeydown[key_arti_morph] && !cmd->arti)
    {
        gamekeydown[key_arti_morph] = false;
        cmd->arti = arti_egg;
    }
''', '''    else if (gamekeydown[key_arti_morph] && !cmd->arti)
    {
        gamekeydown[key_arti_morph] = false;
        cmd->arti = arti_egg;
    }

    // [crispy] jumping, as in Crispy Doom (2026-12-16): the jump key, or fly down while not flying
    if (critical->jump && cmd->arti != 0xff &&
        (gamekeydown[key_jump] || mousebuttons[mousebjump] || joybuttons[joybjump] ||
         ((gamekeydown[key_flydown] || joybuttons[joybflydown]) &&
          !players[consoleplayer].powers[pw_flight])))
    {
        cmd->arti |= AFLAG_JUMP;
    }
''')
sub('heretic/p_user.c', '''    if (cmd->arti)
    {                           // Use an artifact
        if (cmd->arti == 0xff)''', '''    // [crispy] jumping, as in Crispy Doom (2026-12-16)
    if (player->jumpTics)
    {
        player->jumpTics--;
    }
    if (cmd->arti != 0xff && (cmd->arti & AFLAG_JUMP))
    {
        if (onground && !(player->mo->flags2 & MF2_FLY) &&
            player->viewz < player->mo->ceilingz - 16 * FRACUNIT && !player->jumpTics)
        {
            player->mo->momz = (7 + critical->jump) * FRACUNIT;
            player->jumpTics = 18;
        }
        cmd->arti &= ~AFLAG_JUMP;
    }
    // [crispy] the weapon's recoil pitch goes back, one step a tic
    player->oldrecoilpitch = player->recoilpitch;
    if (player->recoilpitch > 0)
    {
        player->recoilpitch -= 1;
    }
    else if (player->recoilpitch < 0)
    {
        player->recoilpitch += 1;
    }
    if (cmd->arti)
    {                           // Use an artifact
        if (cmd->arti == 0xff)''')

# weapon recoil pitch: the view only, not where the shot goes
sub('heretic/p_pspr.c', '''    P_SetPsprite(player, ps_weapon, attackState);
    P_NoiseAlert(player->mo, player->mo);''', '''    P_SetPsprite(player, ps_weapon, attackState);
    // [crispy] weapon recoil pitch, as in Crispy Doom (2026-12-16): staff, wand, crossbow, claw, hellstaff,
    // phoenix rod, firemace, gauntlets, beak
    if (crispy->pitch)
    {
        static const int recoil[] = {0, 4, 8, 4, 4, 16, 8, -2, 0};
        if (player->readyweapon >= 0 && player->readyweapon < (int) (sizeof(recoil) / sizeof(*recoil)))
            player->recoilpitch = recoil[player->readyweapon];
    }
    P_NoiseAlert(player->mo, player->mo);''', done='// [crispy] weapon recoil pitch, as in Crispy Doom (2026-12-16): staff')
sub('heretic/r_main.c', '        pitch = LerpInt(player->oldlookdir, player->lookdir);\n',
    '        pitch = LerpInt(player->oldlookdir, player->lookdir)\n'
    '                + LerpFixed(player->oldrecoilpitch, player->recoilpitch);   // [crispy] recoil (2026-12-16)\n')
sub('heretic/r_main.c', '        pitch = player->lookdir; // [crispy]\n',
    '        pitch = player->lookdir + player->recoilpitch; // [crispy]\n')

# randomly mirrored corpses and death animations
sub('heretic/r_things.c', '''        lump = sprframe->lump[0];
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

# colorized status bar numbers (health, armor, ammo), Crispy Doom's colors
sub('heretic/sb_bar.c', 'static void DrINumber(signed int val, int x, int y)\n{\n    patch_t *patch;\n    int oldval;\n',
    '''// [crispy] the status bar's numbers colored by their value, as Crispy Doom's ST_WidgetColor() (2026-12-16)
enum { HUDCOLOR_HEALTH, HUDCOLOR_ARMOR, HUDCOLOR_AMMO };
static void SB_HudColor(int kind, int val)
{
    dp_translation = NULL;
    if (!(crispy->coloredhud & COLOREDHUD_BAR))
        return;
    if (kind == HUDCOLOR_AMMO)
    {
        const int max = CPlayer->maxammo[wpnlev1info[CPlayer->readyweapon].ammo];
        val = max ? val * 100 / max : 100;
    }
    else if (CPlayer->cheats & CF_GODMODE || CPlayer->powers[pw_invulnerability])
    {
        dp_translation = cr[CR_GRAY];
        return;
    }
    if (kind == HUDCOLOR_ARMOR)
        dp_translation = !CPlayer->armortype ? cr[CR_RED] : CPlayer->armortype == 1 ? cr[CR_GREEN] : cr[CR_BLUE];
    else if (val < 25)
        dp_translation = cr[CR_RED];
    else if (val < 50)
        dp_translation = cr[CR_GOLD];
    else if (val <= 100)
        dp_translation = cr[CR_GREEN];
    else
        dp_translation = cr[CR_BLUE];
}

static void DrINumber(signed int val, int x, int y)
{
    patch_t *patch;
    int oldval;
''', done='static void SB_HudColor(int kind, int val)')
sub('heretic/sb_bar.c', '''            V_DrawPatch(57, 171, PatchARMCLEAR);
            DrINumber(temp, 61, 170);
            UpdateState |= I_STATBAR;''', '''            V_DrawPatch(57, 171, PatchARMCLEAR);
            SB_HudColor(HUDCOLOR_HEALTH, temp);
            DrINumber(temp, 61, 170);
            dp_translation = NULL;
            UpdateState |= I_STATBAR;''', done='            SB_HudColor(HUDCOLOR_HEALTH, temp);\n            if (temp < 0)')
sub('heretic/sb_bar.c', '''            DrINumber(temp, 109, 162);
            V_DrawPatch(111, 172,''', '''            SB_HudColor(HUDCOLOR_AMMO, temp);
            DrINumber(temp, 109, 162);
            dp_translation = NULL;
            V_DrawPatch(111, 172,''')
sub('heretic/sb_bar.c', '''        V_DrawPatch(224, 171, PatchARMCLEAR);
        DrINumber(CPlayer->armorpoints, 228, 170);''', '''        V_DrawPatch(224, 171, PatchARMCLEAR);
        SB_HudColor(HUDCOLOR_ARMOR, CPlayer->armorpoints);
        DrINumber(CPlayer->armorpoints, 228, 170);
        dp_translation = NULL;''')
sub('heretic/sb_bar.c', '''        if (temp > 0)
        {
            DrINumber(temp, 5 - sboffset, 180);
        }''', '''        if (temp > 0)
        {
            SB_HudColor(HUDCOLOR_HEALTH, temp);
            DrINumber(temp, 5 - sboffset, 180);
            dp_translation = NULL;
        }''')
sub('heretic/sb_bar.c', '''        DrINumber(CPlayer->armorpoints, 286 + sboffset, 180);''', '''        SB_HudColor(HUDCOLOR_ARMOR, CPlayer->armorpoints);
        DrINumber(CPlayer->armorpoints, 286 + sboffset, 180);
        dp_translation = NULL;''')
sub('heretic/sb_bar.c', '''            DrINumber(temp, 53 - sboffset, 172);''', '''            SB_HudColor(HUDCOLOR_AMMO, temp);
            DrINumber(temp, 53 - sboffset, 172);
            dp_translation = NULL;''')

# the menu: a fourth Crispness page
sub('heretic/mn_menu.c', '    MENU_CRISPNESS3,\n    MENU_NONE\n} MenuType_t;',
    '    MENU_CRISPNESS3,\n    MENU_CRISPNESS4,\n    MENU_NONE\n} MenuType_t;')
sub('heretic/mn_menu.c', 'static void DrawCrispness3(void);\n',
    'static void DrawCrispness3(void);\nstatic void DrawCrispness4(void);\n'
    'static boolean CrispyColoredHud(int option);\nstatic boolean CrispyFlipCorpses(int option);\n'
    'static boolean CrispyPitch(int option);\nstatic boolean CrispyJump(int option);\n')
sub('heretic/mn_menu.c', '#define NUM_CRISPNESS_MENUS 3', '#define NUM_CRISPNESS_MENUS 4')
sub('heretic/mn_menu.c', '''    {ITT_LRFUNC2, "HIGHLIGHT ON TARGET:", CrispyCrosshairTarget, 0, MENU_NONE},
    {ITT_EFUNC, "FIRST PAGE", CrispyNextPage, 0, MENU_NONE},''', '''    {ITT_LRFUNC2, "HIGHLIGHT ON TARGET:", CrispyCrosshairTarget, 0, MENU_NONE},
    {ITT_EFUNC, "NEXT PAGE", CrispyNextPage, 0, MENU_NONE},''')
sub('heretic/mn_menu.c', '''static void (*CrispnessMenuDrawers[])(void) = {''', '''static MenuItem_t Crispness4Items[] = {   // [crispy] Crispy Doom's features Heretic lacked (2026-12-16)
    {ITT_LRFUNC2, "COLORIZE STATUS BAR:", CrispyColoredHud, 0, MENU_NONE},
    {ITT_LRFUNC2, "RANDOMLY MIRRORED CORPSES:", CrispyFlipCorpses, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_LRFUNC2, "WEAPON RECOIL PITCH:", CrispyPitch, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_LRFUNC2, "ALLOW JUMPING:", CrispyJump, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},
    {ITT_EFUNC, "FIRST PAGE", CrispyNextPage, 0, MENU_NONE},
    {ITT_EFUNC, "PREV PAGE", CrispyPrevPage, 0, MENU_NONE},
};

static Menu_t Crispness4Menu = {
    68, 35,
    DrawCrispness,
    14, Crispness4Items,
    0,
    MENU_OPTIONS
};

static void (*CrispnessMenuDrawers[])(void) = {''', done='static MenuItem_t Crispness4Items[]')
sub('heretic/mn_menu.c', '''    &DrawCrispness3,
};''', '''    &DrawCrispness3,
    &DrawCrispness4,
};''')
sub('heretic/mn_menu.c', '''    MENU_CRISPNESS3,
};''', '''    MENU_CRISPNESS3,
    MENU_CRISPNESS4,
};''')
sub('heretic/mn_menu.c', '''    &Crispness3Menu,
};''', '''    &Crispness3Menu,
    &Crispness4Menu,
};''')
sub('heretic/mn_menu.c', 'DrawCrispnessHeader("CRISPNESS 1/3");', 'DrawCrispnessHeader("CRISPNESS 1/4");')
sub('heretic/mn_menu.c', 'DrawCrispnessHeader("CRISPNESS 2/3");', 'DrawCrispnessHeader("CRISPNESS 2/4");')
sub('heretic/mn_menu.c', 'DrawCrispnessHeader("CRISPNESS 3/3");', 'DrawCrispnessHeader("CRISPNESS 3/4");')
sub('heretic/mn_menu.c', '''static boolean CrispyNextPage(int option)
{''', '''static boolean CrispyColoredHud(int option)   // [crispy] page 4, as in Doom (2026-12-16)
{
    crispy->coloredhud = (crispy->coloredhud & COLOREDHUD_BAR) ? COLOREDHUD_OFF : COLOREDHUD_BAR;
    SB_state = -1;   // the whole bar drawn again
    return true;
}

static boolean CrispyFlipCorpses(int option)
{
    crispy->flipcorpses = !crispy->flipcorpses;
    return true;
}

static boolean CrispyPitch(int option)
{
    crispy->pitch = !crispy->pitch;
    return true;
}

static const multiitem_t multiitem_jump[NUM_JUMPS] =
{
    {JUMP_OFF, "OFF"},
    {JUMP_LOW, "LOW"},
    {JUMP_HIGH, "HIGH"},
};

static boolean CrispyJump(int option)
{
    ChangeSettingEnum(&crispy->jump, option, NUM_JUMPS);
    return true;
}

static boolean CrispyNextPage(int option)
{''', done='static boolean CrispyColoredHud(int option)   // [crispy] page 4')
sub('heretic/mn_menu.c', '''static void DrawCrispness3(void)
{''', '''static void DrawCrispness4(void)   // [crispy] Crispy Doom's features Heretic lacked (2026-12-16)
{
    DrawCrispnessHeader("CRISPNESS 4/4");

    DrawCrispnessSubheader("VISUAL", 25);
    DrawCrispnessItem(crispy->coloredhud & COLOREDHUD_BAR, 68 + MN_TextAWidth("COLORIZE STATUS BAR:") + 4, 35);
    DrawCrispnessItem(crispy->flipcorpses, 68 + MN_TextAWidth("RANDOMLY MIRRORED CORPSES:") + 4, 45);

    DrawCrispnessSubheader("TACTICAL", 65);
    DrawCrispnessItem(crispy->pitch, 68 + MN_TextAWidth("WEAPON RECOIL PITCH:") + 4, 75);

    DrawCrispnessSubheader("PHYSICAL", 95);
    DrawCrispnessMultiItem(crispy->jump, 68 + MN_TextAWidth("ALLOW JUMPING:") + 4, 105, multiitem_jump,
                           !crispy->singleplayer);
}

static void DrawCrispness3(void)
{''', done='static void DrawCrispness4(void)   // [crispy]')

# stronger recoil for the light weapons (wand, claw, hellstaff): 4 view lines for a tenth of a second barely showed
# (Jess 2026-12-16, recommendation 1)
sub('heretic/p_pspr.c', 'static const int recoil[] = {0, 4, 8, 4, 4, 16, 8, -2, 0};',
    'static const int recoil[] = {0, 7, 9, 7, 7, 16, 9, -3, 0};')
# ---- NEGATIVE PLAYER HEALTH (Crispness 4/4, Jess 2026-12-16, recommendation 6): the dead player's health below 0,
#      down to -99, with Heretic's own minus sign (its small font's NEGNUM; Heretic drew "LAME" below -9) ----
sub('heretic/d_main.c', '    M_BindIntVariable("crispy_jump",            &crispy->jump);\n',
    '    M_BindIntVariable("crispy_jump",            &crispy->jump);\n'
    '    M_BindIntVariable("crispy_neghealth",       &crispy->neghealth);\n')
sub('heretic/sb_bar.c', 'static void DrINumber(signed int val, int x, int y)\n{\n    patch_t *patch;\n    int oldval;\n',
    '''// [crispy] negative player health: -1 to -99 with the minus sign (2026-12-16)
static void DrNegINumber(int val, int x, int y)
{
    val = val < -99 ? 99 : -val;
    if (val > 9)
    {
        V_DrawSBPatch(x + 9, y, PatchINumbers[val / 10]);
        V_DrawSBPatch(x, y, PatchNEGATIVE);
    }
    else
    {
        V_DrawSBPatch(x + 9, y, PatchNEGATIVE);
    }
    V_DrawSBPatch(x + 18, y, PatchINumbers[val % 10]);
}

static void DrINumber(signed int val, int x, int y)
{
    patch_t *patch;
    int oldval;
''', done='static void DrNegINumber(int val, int x, int y)')
sub('heretic/sb_bar.c', '''        temp = HealthMarker;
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
sub('heretic/sb_bar.c', '''            SB_HudColor(HUDCOLOR_HEALTH, temp);
            DrINumber(temp, 61, 170);
            dp_translation = NULL;''', '''            SB_HudColor(HUDCOLOR_HEALTH, temp);
            if (temp < 0)
                DrNegINumber(temp, 61, 170);
            else
            DrINumber(temp, 61, 170);
            dp_translation = NULL;''')
sub('heretic/sb_bar.c', '''        else
        {
            DrINumber(0, 5 - sboffset, 180);
        }''', '''        else if (crispy->neghealth && temp < 0)   // [crispy] negative player health (2026-12-16)
        {
            DrNegINumber(temp, 5 - sboffset, 180);
        }
        else
        {
            DrINumber(0, 5 - sboffset, 180);
        }''')
sub('heretic/sb_bar.c', '''    else
    {
        DrBNumber(0, 5 - sboffset, 180);
    }''', '''    else if (crispy->neghealth && CPlayer->mo->health < 0)   // [crispy] negative player health (2026-12-16)
    {
        const int neg = CPlayer->mo->health < -99 ? 99 : -CPlayer->mo->health;
        DrBNumber(neg, 5 - sboffset, 180);
        V_DrawSBPatch(5 - sboffset + (neg > 9 ? 2 : 14), 186, PatchNEGATIVE);
    }
    else
    {
        DrBNumber(0, 5 - sboffset, 180);
    }''')
sub('heretic/mn_menu.c', 'static boolean CrispyJump(int option);\n',
    'static boolean CrispyJump(int option);\nstatic boolean CrispyNegHealth(int option);\n')
sub('heretic/mn_menu.c', '''    {ITT_LRFUNC2, "WEAPON RECOIL PITCH:", CrispyPitch, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},''', '''    {ITT_LRFUNC2, "WEAPON RECOIL PITCH:", CrispyPitch, 0, MENU_NONE},
    {ITT_LRFUNC2, "NEGATIVE PLAYER HEALTH:", CrispyNegHealth, 0, MENU_NONE},''')
sub('heretic/mn_menu.c', '''static boolean CrispyJump(int option)
{''', '''static boolean CrispyNegHealth(int option)   // [crispy] (2026-12-16)
{
    crispy->neghealth = !crispy->neghealth;
    SB_state = -1;
    return true;
}

static boolean CrispyJump(int option)
{''')
sub('heretic/mn_menu.c', '''    DrawCrispnessItem(crispy->pitch, 68 + MN_TextAWidth("WEAPON RECOIL PITCH:") + 4, 75);
''', '''    DrawCrispnessItem(crispy->pitch, 68 + MN_TextAWidth("WEAPON RECOIL PITCH:") + 4, 75);
    DrawCrispnessItem(crispy->neghealth, 68 + MN_TextAWidth("NEGATIVE PLAYER HEALTH:") + 4, 85);
''')
# ---- PLAY SOUNDS IN FULL LENGTH (Crispness 2/4, Jess 2026-12-16, recommendation 6): a monster keeps more than one
#      sound, and a removed thing's sound plays on where it was (Crispy Doom's S_UnlinkSound()) ----
sub('heretic/d_main.c', '    M_BindIntVariable("crispy_neghealth",       &crispy->neghealth);\n',
    '    M_BindIntVariable("crispy_neghealth",       &crispy->neghealth);\n'
    '    M_BindIntVariable("crispy_soundfull",       &crispy->soundfull);\n')
sub('heretic/s_sound.c', '''        if (origin == channel[i].mo)
        {                       // only allow other mobjs one sound''', '''        if (origin == channel[i].mo && !crispy->soundfull)   // [crispy] full length: several (2026-12-16)
        {                       // only allow other mobjs one sound''')
sub('heretic/s_sound.c', 'void S_StartSound(void *_origin, int sound_id)\n{', '''// [crispy] play sounds in full length (2026-12-16): the removed thing's sounds go on from where it was
static mobj_t crispy_sobjs[MAX_CHANNELS];
void S_UnlinkSound(mobj_t *origin)
{
    int i;

    for (i = 0; origin && i < snd_Channels && i < MAX_CHANNELS; i++)
    {
        if (channel[i].handle && channel[i].mo == origin)
        {
            crispy_sobjs[i].x = origin->x;
            crispy_sobjs[i].y = origin->y;
            crispy_sobjs[i].z = origin->z;
            channel[i].mo = &crispy_sobjs[i];
        }
    }
}

void S_StartSound(void *_origin, int sound_id)
{''')
sub('heretic/p_mobj.c', '''// stop any playing sound
    S_StopSound(mobj);''', '''// stop any playing sound ([crispy] or let it play on: full length, 2026-12-16)
    if (crispy->soundfull)
    {
        extern void S_UnlinkSound(mobj_t *origin);
        S_UnlinkSound(mobj);
    }
    else
    S_StopSound(mobj);''')
sub('heretic/mn_menu.c', 'static boolean CrispyNegHealth(int option);\n',
    'static boolean CrispyNegHealth(int option);\nstatic boolean CrispySoundFull(int option);\n')
sub('heretic/mn_menu.c', '''    {ITT_LRFUNC2, "ALIGN WEAPON VOLUMES:", CrispyLvlWpnSnd, 0, MENU_NONE},
    {ITT_EMPTY, NULL, NULL, 0, MENU_NONE},''', '''    {ITT_LRFUNC2, "ALIGN WEAPON VOLUMES:", CrispyLvlWpnSnd, 0, MENU_NONE},
    {ITT_LRFUNC2, "PLAY SOUNDS IN FULL LENGTH:", CrispySoundFull, 0, MENU_NONE},''')
sub('heretic/mn_menu.c', '''static boolean CrispyNegHealth(int option)   // [crispy] (2026-12-16)
{''', '''static boolean CrispySoundFull(int option)   // [crispy] (2026-12-16)
{
    crispy->soundfull = !crispy->soundfull;
    return true;
}

static boolean CrispyNegHealth(int option)   // [crispy] (2026-12-16)
{''')
sub('heretic/mn_menu.c', '''    DrawCrispnessItem(crispy->lvlwpnsnd, 219, 55);
''', '''    DrawCrispnessItem(crispy->lvlwpnsnd, 219, 55);

    // Play sounds in full length (2026-12-16)
    DrawCrispnessItem(crispy->soundfull, 68 + MN_TextAWidth("PLAY SOUNDS IN FULL LENGTH:") + 4, 65);
''')
print('patch_crispy_heretic: done')
