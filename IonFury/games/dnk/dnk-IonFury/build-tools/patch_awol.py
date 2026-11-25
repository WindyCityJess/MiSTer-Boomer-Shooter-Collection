"""MiSTer: A.W.O.L. (Shotspark Studios, 2024) as a game of the EDuke32 core.

AWOL ships its own EDuke32 (r9597 with small changes, Desktop/EDUKE32/AWOL/src):
its game flag has the engine behave as for Ion Fury (their binary defines FURY
as the Duke flag), its scripts read six options of their own from the userdefs
(adsmode, subtitles, weather, particles, text_speed, perf_mdl) and show them
in the menus, and the crosshair option has a third setting. The rest of their
changes are branding, keyboard defaults, cheat words and the removal of
Windows-only items: not needed on the MiSTer.

Here: GAMEFLAG_AWOL (from the awol.grpinfo of the add-on, flags 2177 =
DUKE|FURY|AWOL, scriptname awol.con, defname awol.def), the six userdefs
with AWOL's defaults, their cvars, the crosshair's third setting, AWOL's
options in the Game Setup menu while AWOL runs, and the game in the port's
table (checksum 0xDA99945F).
usage: patch_awol.py <eduke32/source>
"""
import os, sys

root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8').read()
    for old, new, *count in pairs:
        if new in s:
            continue
        n = count[0] if count else 1
        assert s.count(old) == n, f'{rel}: {old[:60]!r} x{s.count(old)}, expected {n}'
        s = s.replace(old, new)
    open(p, 'w', encoding='utf-8', newline='\n').write(s)

edit('duke3d/src/common_game.h', [
    ('''#define GAMEFLAG_NOPOLYMER  0x00000400
#define GAMEFLAGMASK        0x000007FF // flags allowed from grpinfo
''', '''#define GAMEFLAG_NOPOLYMER  0x00000400
#define GAMEFLAG_AWOL       0x00000800 // MiSTer: A.W.O.L. (its awol.grpinfo: DUKE|FURY|AWOL)
#define GAMEFLAGMASK        0x00000FFF // flags allowed from grpinfo
'''),
    ('''#define FURY                (g_gameType & GAMEFLAG_FURY)
''', '''#define FURY                (g_gameType & GAMEFLAG_FURY)
#define AWOL                (g_gameType & GAMEFLAG_AWOL)
'''),
])

edit('duke3d/src/game.h', [
    ('''    int32_t coords,showfps,levelstats,m_coop,coop,screen_size,lockout,crosshair;
''', '''    int32_t coords,showfps,levelstats,m_coop,coop,screen_size,lockout,crosshair;
    // MiSTer: A.W.O.L.'s options, read by its scripts (userdef[].adsmode ...)
    int32_t adsmode, subtitles, weather, particles, text_speed, perf_mdl;
'''),
])

edit('duke3d/src/config.cpp', [
    ('''    ud.weaponswitch           = 3;  // new+empty
''', '''    ud.weaponswitch           = 3;  // new+empty
    // MiSTer: A.W.O.L.'s options at its defaults (ADS toggles, subtitles on,
    // weather normal, particles on, text speed normal, 3D models on)
    ud.adsmode                = 0;
    ud.subtitles              = 1;
    ud.weather                = 2;
    ud.particles              = 1;
    ud.text_speed             = 2;
    ud.perf_mdl               = 1;
'''),
])

edit('duke3d/src/gamedef.h', [
    ('''    USERDEFS_M_NEWGAMECUSTOMSUB,
''', '''    USERDEFS_M_NEWGAMECUSTOMSUB,
    // MiSTer: A.W.O.L.'s options
    USERDEFS_ADSMODE,
    USERDEFS_SUBTITLES,
    USERDEFS_WEATHER,
    USERDEFS_PARTICLES,
    USERDEFS_TEXTSPEED,
    USERDEFS_PERF_MDL,
'''),
])

edit('duke3d/src/gamestructures.cpp', [
    ('''    { "m_newgamecustomsub",     USERDEFS_M_NEWGAMECUSTOMSUB,     0, 0, -1 },
''', '''    { "m_newgamecustomsub",     USERDEFS_M_NEWGAMECUSTOMSUB,     0, 0, -1 },
    // MiSTer: A.W.O.L.'s options
    { "adsmode",                USERDEFS_ADSMODE,                0, 0, -1 },
    { "subtitles",              USERDEFS_SUBTITLES,              0, 0, -1 },
    { "weather",                USERDEFS_WEATHER,                0, 0, -1 },
    { "particles",              USERDEFS_PARTICLES,              0, 0, -1 },
    { "text_speed",             USERDEFS_TEXTSPEED,              0, 0, -1 },
    { "perf_mdl",               USERDEFS_PERF_MDL,               0, 0, -1 },
'''),
    ('''        case USERDEFS_M_NEWGAMECUSTOMSUB:     labelNum = ud.m_newgamecustomsub;           break;
''', '''        case USERDEFS_M_NEWGAMECUSTOMSUB:     labelNum = ud.m_newgamecustomsub;           break;
        case USERDEFS_ADSMODE:                labelNum = ud.adsmode;                      break;
        case USERDEFS_SUBTITLES:              labelNum = ud.subtitles;                    break;
        case USERDEFS_WEATHER:                labelNum = ud.weather;                      break;
        case USERDEFS_PARTICLES:              labelNum = ud.particles;                    break;
        case USERDEFS_TEXTSPEED:              labelNum = ud.text_speed;                   break;
        case USERDEFS_PERF_MDL:               labelNum = ud.perf_mdl;                     break;
'''),
])
edit('duke3d/src/gamestructures.cpp', [
    ("""        case USERDEFS_CROSSHAIR:                    ud.crosshair                     = iSet; break;
""", """        case USERDEFS_CROSSHAIR:                    ud.crosshair                     = iSet; break;
        case USERDEFS_ADSMODE:                      ud.adsmode                       = iSet; break;
        case USERDEFS_SUBTITLES:                    ud.subtitles                     = iSet; break;
        case USERDEFS_WEATHER:                      ud.weather                       = iSet; break;
        case USERDEFS_PARTICLES:                    ud.particles                     = iSet; break;
        case USERDEFS_TEXTSPEED:                    ud.text_speed                    = iSet; break;
        case USERDEFS_PERF_MDL:                     ud.perf_mdl                      = iSet; break;
"""),
])

edit('duke3d/src/osdcmds.cpp', [
    ('''        { "crosshair", "display crosshair" CVAR_BOOL_OPTSTR, (void *)&ud.crosshair, CVAR_BOOL, 0, 1 },
''', '''        { "crosshair", "display crosshair:\\n 0: off\\n 1: on\\n 2: crosshair only (A.W.O.L.)", (void *)&ud.crosshair, CVAR_INT, 0, 2 },
        // MiSTer: A.W.O.L.'s options
        { "adsmode", "A.W.O.L. aiming down sights:\\n 0: toggle\\n 1: hold", (void *)&ud.adsmode, CVAR_BOOL, 0, 1 },
        { "subtitles", "A.W.O.L. subtitles" CVAR_BOOL_OPTSTR, (void *)&ud.subtitles, CVAR_BOOL, 0, 1 },
        { "weather", "A.W.O.L. weather:\\n 0: off\\n 1: low\\n 2: normal", (void *)&ud.weather, CVAR_INT, 0, 2 },
        { "particles", "A.W.O.L. particle effects" CVAR_BOOL_OPTSTR, (void *)&ud.particles, CVAR_BOOL, 0, 1 },
        { "text_speed", "A.W.O.L. text speed:\\n 0: off\\n 1: slow\\n 2: normal\\n 3: fast", (void *)&ud.text_speed, CVAR_INT, 0, 3 },
        { "perf_mdl", "A.W.O.L. 3D models" CVAR_BOOL_OPTSTR, (void *)&ud.perf_mdl, CVAR_BOOL, 0, 1 },
'''),
])

edit('duke3d/src/menus.cpp', [
    # the option sets and entries
    ('''static MenuOption_t MEO_GAMESETUP_ALWAYS_RUN = MAKE_MENUOPTION( &MF_Redfont, &MEOS_NoYes, &ud.auto_run);
static MenuEntry_t ME_GAMESETUP_ALWAYS_RUN = MAKE_MENUENTRY( "Always run:", &MF_Redfont, &MEF_BigOptionsRt, &MEO_GAMESETUP_ALWAYS_RUN, Option );
''', '''static MenuOption_t MEO_GAMESETUP_ALWAYS_RUN = MAKE_MENUOPTION( &MF_Redfont, &MEOS_NoYes, &ud.auto_run);
static MenuEntry_t ME_GAMESETUP_ALWAYS_RUN = MAKE_MENUENTRY( "Always run:", &MF_Redfont, &MEF_BigOptionsRt, &MEO_GAMESETUP_ALWAYS_RUN, Option );

// MiSTer: A.W.O.L.'s options (its own EDuke32 has them in Game Setup)
static char const *MEOSN_AWOL_ADSMODE[] = { "Toggle", "Hold", };
static MenuOptionSet_t MEOS_AWOL_ADSMODE = MAKE_MENUOPTIONSET( MEOSN_AWOL_ADSMODE, NULL, 0x3 );
static MenuOption_t MEO_AWOL_ADSMODE = MAKE_MENUOPTION( &MF_Redfont, &MEOS_AWOL_ADSMODE, &ud.adsmode );
static MenuEntry_t ME_AWOL_ADSMODE = MAKE_MENUENTRY( "ADS mode:", &MF_Redfont, &MEF_BigOptionsRt, &MEO_AWOL_ADSMODE, Option );
static char const *MEOSN_AWOL_WEATHER[] = { "Off", "Low", "Normal", };
static MenuOptionSet_t MEOS_AWOL_WEATHER = MAKE_MENUOPTIONSET( MEOSN_AWOL_WEATHER, NULL, 0x2 );
static MenuOption_t MEO_AWOL_WEATHER = MAKE_MENUOPTION( &MF_Redfont, &MEOS_AWOL_WEATHER, &ud.weather );
static MenuEntry_t ME_AWOL_WEATHER = MAKE_MENUENTRY( "Weather:", &MF_Redfont, &MEF_BigOptionsRt, &MEO_AWOL_WEATHER, Option );
static MenuOption_t MEO_AWOL_PARTICLES = MAKE_MENUOPTION( &MF_Redfont, &MEOS_OffOn, &ud.particles );
static MenuEntry_t ME_AWOL_PARTICLES = MAKE_MENUENTRY( "Particle effects:", &MF_Redfont, &MEF_BigOptionsRt, &MEO_AWOL_PARTICLES, Option );
static char const *MEOSN_AWOL_TEXTSPEED[] = { "Off", "Slow", "Normal", "Fast", };
static MenuOptionSet_t MEOS_AWOL_TEXTSPEED = MAKE_MENUOPTIONSET( MEOSN_AWOL_TEXTSPEED, NULL, 0x3 );
static MenuOption_t MEO_AWOL_TEXTSPEED = MAKE_MENUOPTION( &MF_Redfont, &MEOS_AWOL_TEXTSPEED, &ud.text_speed );
static MenuEntry_t ME_AWOL_TEXTSPEED = MAKE_MENUENTRY( "Text speed:", &MF_Redfont, &MEF_BigOptionsRt, &MEO_AWOL_TEXTSPEED, Option );
static MenuOption_t MEO_AWOL_SUBTITLES = MAKE_MENUOPTION( &MF_Redfont, &MEOS_OffOn, &ud.subtitles );
static MenuEntry_t ME_AWOL_SUBTITLES = MAKE_MENUENTRY( "Subtitles:", &MF_Redfont, &MEF_BigOptionsRt, &MEO_AWOL_SUBTITLES, Option );
static MenuOption_t MEO_AWOL_PERFMDL = MAKE_MENUOPTION( &MF_Redfont, &MEOS_OffOn, &ud.perf_mdl );
static MenuEntry_t ME_AWOL_PERFMDL = MAKE_MENUENTRY( "3D models:", &MF_Redfont, &MEF_BigOptionsRt, &MEO_AWOL_PERFMDL, Option );
'''),
    # the crosshair's third setting
    ('''static MenuOption_t MEO_SCREENSETUP_CROSSHAIR = MAKE_MENUOPTION(&MF_Redfont, &MEOS_OffOn, &ud.crosshair);
''', '''static char const *MEOSN_AWOL_CROSSHAIR[] = { "Off", "On", "Crosshair only", }; // MiSTer: A.W.O.L.'s third setting
static MenuOptionSet_t MEOS_AWOL_CROSSHAIR = MAKE_MENUOPTIONSET( MEOSN_AWOL_CROSSHAIR, NULL, 0x2 );
static MenuOption_t MEO_SCREENSETUP_CROSSHAIR = MAKE_MENUOPTION(&MF_Redfont, &MEOS_OffOn, &ud.crosshair);
'''),
    # the Game Setup list while AWOL runs: its options after the ones shared with Duke
    ('''static MenuEntry_t *MEL_GAMESETUP[] = {
    &ME_ADULTMODE,
''', '''static MenuEntry_t *MEL_GAMESETUP_AWOL[] = { // MiSTer: A.W.O.L.'s Game Setup
    &ME_AWOL_ADSMODE,
    &ME_AWOL_WEATHER,
    &ME_AWOL_PARTICLES,
    &ME_AWOL_TEXTSPEED,
    &ME_AWOL_SUBTITLES,
    &ME_AWOL_PERFMDL,
    &ME_GAMESETUP_CHEATS,
};
static MenuEntry_t *MEL_GAMESETUP[] = {
    &ME_ADULTMODE,
'''),
    # at Menu_Init: swap the list in and widen the crosshair option
    ('''    if (FURY)
    {
        MMF_Top_Skill.pos.x = (320<<15);
        ME_SKILL_TEMPLATE.format = &MEF_LeftMenu;
    }
''', '''    if (FURY)
    {
        MMF_Top_Skill.pos.x = (320<<15);
        ME_SKILL_TEMPLATE.format = &MEF_LeftMenu;
    }
    if (AWOL) // MiSTer: A.W.O.L.'s own options in Game Setup, its crosshair setting
    {
#ifndef EDUKE32_RETAIL_MENU
        M_GAMESETUP.entrylist = MEL_GAMESETUP_AWOL;
        M_GAMESETUP.numEntries = ARRAY_SIZE(MEL_GAMESETUP_AWOL);
#endif
        MEO_SCREENSETUP_CROSSHAIR.options = &MEOS_AWOL_CROSSHAIR;
    }
'''),
])

# The script interpreter leaves Duke's glass and debris commands out under the
# Fury game flag (Ion Fury never uses them) but then does not step over all of
# their operands, so a Fury-flagged game whose scripts do use them (AWOL:
# "debris SCRAP3 10" in its grenade explosion, the glass commands) runs the
# operands as instructions and crashes (the TUTORIAL level, 2026-11-16).
edit('duke3d/src/gameexec.cpp', [
    ('''                if (!FURY)
                    A_SpawnGlass(vm.spriteNum, *insptr++);
#else''', '''                if (!FURY)
                    A_SpawnGlass(vm.spriteNum, *insptr++);
                else
                    insptr++;
#else'''),
    ('''                        A_SpawnWallGlass(vm.spriteNum, wallNum, numShards);
                    }
#else''', '''                        A_SpawnWallGlass(vm.spriteNum, wallNum, numShards);
                    }
                    else
                        insptr += 2;
#else'''),
    ('''                        A_SpawnRandomGlass(vm.spriteNum, wallNum, numShards);
                    }
#else''', '''                        A_SpawnRandomGlass(vm.spriteNum, wallNum, numShards);
                    }
                    else
                        insptr += 2;
#else'''),
    ('''                        A_SpawnCeilingGlass(vm.spriteNum, sectNum, numShards);
                    }
#else''', '''                        A_SpawnCeilingGlass(vm.spriteNum, sectNum, numShards);
                    }
                    else
                        insptr += 2;
#else'''),
    ('''                                sprite[spriteNum].pal  = vm.pSprite->pal;
                            }
                    }
#else''', '''                                sprite[spriteNum].pal  = vm.pSprite->pal;
                            }
                    }
                    else
                        insptr++;
#else'''),
])

edit('duke3d/src/mister_port.cpp', [
    ('''      { (int32_t)0x5CA58B1F } },
''', '''      { (int32_t)0x5CA58B1F } },
    // A.W.O.L. (Shotspark Studios, 2024): its awol.grp (a zip) with the
    // add-on's awol.grpinfo next to it (scriptname, defname, the game flags)
    { "AWOL", "A.W.O.L.", NULL,
      "A.W.O.L. was not found. Copy awol.grp from the game's folder to %s/, with the "
      "awol.grpinfo of the add-on.",
      { (int32_t)0xDA99945F } },
'''),
])
print('patched')
