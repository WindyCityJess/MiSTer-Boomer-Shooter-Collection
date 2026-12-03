"""Danik's NBlood (github.com/ItsDanik/NBlood, branch mister: the nblood submodule of NBlood_MiSTer) for the
NBloodD core built here (WindyCityJess, written with AI assistance, 2026-12-02). Idempotent.

  source/build/include/mister.h        Blood's own Cheats lines of core/NBlood.sv (nblood_core_cheats.patch):
                                       status bits 39..46
  source/blood/src/mister_port.cpp     the cheats: Infinite Ammo, Invisibility, Jump Boots, Invulnerability,
                                       Guns Akimbo + Weapons kept on while their option is on (a power-up given
                                       again when it runs out); Give (Medkit, 200% Health, Health + Suit,
                                       200% Armor, All Armor) given once when picked
  source/blood/src/menu.cpp            no END GAME and QUIT in the menu of a running game (Jess, 2026-12-02:
  source/rr/src/menus.cpp              "Remove End Game and Quit Game from every in game menu"); the title
  source/exhumed/src/menu.cpp          screen's Quit stays. All under MISTER_HYBRID: the PC build is unchanged.
usage: patch_nblood_mister.py <nblood tree>"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
    nl = '\r\n' if '\r\n' in s else '\n'
    for old, new in pairs:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        if new in s:
            continue
        assert s.count(old) == 1, (rel, old[:70], s.count(old))
        s = s.replace(old, new); n += 1
    if n:
        open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched' if n else 'already')

def replace_span(rel, start, end, new):
    """replace from the line starting with `start` up to (not including) the line starting with `end`"""
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    new = new.replace('\n', nl)
    if new in s:
        print(rel, 'already'); return
    a, b = s.index(start.replace('\n', nl)), s.index(end.replace('\n', nl))
    assert 0 < a < b, (rel, a, b)
    s = s[:a] + new + s[b:]
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched')

edit('source/build/include/mister.h', [
    ('    MISTER_OPT_CHEAT4     = 38, // No Monsters (Redneck Rampage)\n',
     '''    MISTER_OPT_CHEAT4     = 38, // No Monsters (Redneck Rampage)
    // Blood's own lines (WindyCityJess, 2026-12-02; "h1" in core/NBlood.sv): options the game keeps on
    MISTER_OPT_BLOOD_INFAMMO = 39, // Infinite Ammo (HONGKONG: and every weapon)
    MISTER_OPT_BLOOD_INVIS   = 40, // Invisibility (ONERING)
    MISTER_OPT_BLOOD_BOOTS   = 41, // Jump Boots (FUNKY SHOES)
    MISTER_OPT_BLOOD_INVULN  = 42, // Invulnerability (VOORHEES)
    MISTER_OPT_BLOOD_AKIMBO  = 43, // Guns Akimbo + Weapons (BUNZ; TEQUILA takes the akimbo away)
    MISTER_OPT_BLOOD_GIVE    = 44, // 3 bits, given once when picked: Nothing, Medkit (FRANKENSTEIN), 200% Health
                                   // (SPORK), Health + Suit (COUSTEAU), 200% Armor (GRISWOLD), All Armor (CLARICE)
'''),
])

replace_span('source/blood/src/mister_port.cpp', '// An option of the Cheats page', '// The sticks\' sensitivity', '''// An option of the Cheats page: on, it keeps the cheat on (the game turns
// them off with every level); turned off, it turns it off. A cheat typed in
// stays while the option is off. Blood's own lines (WindyCityJess,
// 2026-12-02; "h1" in core/NBlood.sv) work the same: a power-up is given
// again when it runs out, Infinite Ammo is HONGKONG on (every weapon too)
// and limited ammo off, Guns Akimbo + Weapons BUNZ on and TEQUILA off.
struct CheatOption
{
    int bit;
    CCheatMgr::CHEATCODE on;  // turns it on (a toggle toggles)
    CCheatMgr::CHEATCODE off; // turns it off (kCheatNone: limited ammo)
};
static CheatOption CheatOptions[] = {
    { MISTER_OPT_CHEAT1, CCheatMgr::kCheatMpkfa, CCheatMgr::kCheatMpkfa },                   // God Mode, MPKFA
    { MISTER_OPT_CHEAT2, CCheatMgr::kCheatEvaGalli, CCheatMgr::kCheatEvaGalli },             // No Clipping, EVA GALLI
    { MISTER_OPT_CHEAT3, CCheatMgr::kCheatGoonies, CCheatMgr::kCheatGoonies },               // Show Full Map, GOONIES
    { MISTER_OPT_BLOOD_INFAMMO, CCheatMgr::kCheatHongKong, CCheatMgr::kCheatNone },          // Infinite Ammo
    { MISTER_OPT_BLOOD_INVIS, CCheatMgr::kCheatOneRing, CCheatMgr::kCheatOneRing },          // Invisibility
    { MISTER_OPT_BLOOD_BOOTS, CCheatMgr::kCheatFunkyShoes, CCheatMgr::kCheatFunkyShoes },    // Jump Boots
    { MISTER_OPT_BLOOD_INVULN, CCheatMgr::kCheatVoorhees, CCheatMgr::kCheatVoorhees },       // Invulnerability
    { MISTER_OPT_BLOOD_AKIMBO, CCheatMgr::kCheatBunz, CCheatMgr::kCheatTequila },            // Guns Akimbo + Weapons
};

static int CheatOn(int bit)
{
    switch (bit)
    {
        case MISTER_OPT_CHEAT1: return gMe->godMode;
        case MISTER_OPT_CHEAT2: return gNoClip;
        case MISTER_OPT_CHEAT3: return gFullMap;
        case MISTER_OPT_BLOOD_INFAMMO: return gInfiniteAmmo;
        case MISTER_OPT_BLOOD_INVIS: return powerupCheck(gMe, kPwUpShadowCloak) != 0;
        case MISTER_OPT_BLOOD_BOOTS: return powerupCheck(gMe, kPwUpJumpBoots) != 0;
        case MISTER_OPT_BLOOD_INVULN: return powerupCheck(gMe, kPwUpDeathMask) != 0;
        default: return powerupCheck(gMe, kPwUpTwoGuns) != 0;
    }
}

// The Give line: its entry is given once when it is picked, or once the game
// runs when it was picked before (Nothing in between gives the same again)
static const CCheatMgr::CHEATCODE GiveCheats[8] = {
    CCheatMgr::kCheatNone, CCheatMgr::kCheatFrankenstein, CCheatMgr::kCheatSpork, CCheatMgr::kCheatCousteau,
    CCheatMgr::kCheatGriswold, CCheatMgr::kCheatClarice, CCheatMgr::kCheatNone, CCheatMgr::kCheatNone,
};
void SetInfiniteAmmo(bool stat); // messages.cpp

static void UpdateCheats(void)
{
    static int giveLast = -1, givePending = 0;
    int const triggers = MH_OSDTriggers();
    int const playing = gGameStarted && !gDemo.at1 && gGameOptions.nGameType == kGameTypeSinglePlayer
                        && gInputMode != INPUT_MODE_3 && gMe && gMe->pXSprite && gMe->pXSprite->health > 0;
    int const give = misterOption(MISTER_OPT_BLOOD_GIVE, 3);

    if (!playing)
    {
        // turned on in the title, it applies once the game runs
        if (giveLast < 0)
            giveLast = give;
        else if (give != giveLast)
        {
            giveLast = give;
            givePending = 1;
        }
        return;
    }
    for (auto &option : CheatOptions)
    {
        int const on = misterOption(option.bit, 1);

        if (on == CheatOn(option.bit))
            continue;
        if (!on && option.off == CCheatMgr::kCheatNone)
            SetInfiniteAmmo(false);
        else
            gCheatMgr.Process(on ? option.on : option.off, nullptr);
    }
    if (giveLast < 0)
        giveLast = give; // the first look at a running game: what is set stays set
    if (give != giveLast || givePending)
    {
        giveLast = give;
        givePending = 0;
        if (GiveCheats[give] != CCheatMgr::kCheatNone)
            gCheatMgr.Process(GiveCheats[give], nullptr);
    }

    if (triggers & MISTER_TRIG_56)
        gCheatMgr.Process(CCheatMgr::kCheatMontana, nullptr); // weapons, ammo and items
    else if (triggers & MISTER_TRIG_57)
        gCheatMgr.Process(CCheatMgr::kCheatIdaho, nullptr);
    else if (triggers & MISTER_TRIG_58)
        gCheatMgr.Process(CCheatMgr::kCheatKeyMaster, nullptr);
    if (triggers & MISTER_TRIG_59)
        levelEndLevel(kLevelExitNormal); // CALGON, also in the original's mode
}

''')

edit('source/blood/src/menu.cpp', [
    ('''    menuMainWithSave.Add(&itemMainSave6, false);
    menuMainWithSave.Add(&itemMainSave7, false);
    menuMainWithSave.Add(&itemMainSave8, false);
''', '''    menuMainWithSave.Add(&itemMainSave6, false);
#ifndef MISTER_HYBRID // MiSTer: no END GAME and QUIT in the menu of a running game (WindyCityJess, 2026-12-02)
    menuMainWithSave.Add(&itemMainSave7, false);
    menuMainWithSave.Add(&itemMainSave8, false);
#endif
'''),
])

edit('source/rr/src/menus.cpp', [
    ('''    &ME_MAIN_HELP,
    &ME_MAIN_QUITTOTITLE,
#ifndef EDUKE32_SIMPLE_MENU
    &ME_MAIN_QUITGAME,
#endif
};
''', '''    &ME_MAIN_HELP,
#ifndef MISTER_HYBRID // MiSTer: no End Game and Quit Game in the menu of a running game (WindyCityJess, 2026-12-02)
    &ME_MAIN_QUITTOTITLE,
#ifndef EDUKE32_SIMPLE_MENU
    &ME_MAIN_QUITGAME,
#endif
#endif
};
'''),
    ('''        MEL_MAIN_INGAME[3] = &ME_MAIN_HELP;
        MEL_MAIN_INGAME[4] = &ME_MAIN_QUITTOTITLE;
        MEL_MAIN_INGAME[5] = &ME_MAIN_QUITGAME;
        M_MAIN_INGAME.numEntries = 6;
''', '''        MEL_MAIN_INGAME[3] = &ME_MAIN_HELP;
#ifdef MISTER_HYBRID
        M_MAIN_INGAME.numEntries = 4;
#else
        MEL_MAIN_INGAME[4] = &ME_MAIN_QUITTOTITLE;
        MEL_MAIN_INGAME[5] = &ME_MAIN_QUITGAME;
        M_MAIN_INGAME.numEntries = 6;
#endif
'''),
    ('''        MEL_MAIN_INGAME[3] = &ME_MAIN_OPTIONS;
        MEL_MAIN_INGAME[4] = &ME_MAIN_QUITTOTITLE;
        MEL_MAIN_INGAME[5] = &ME_MAIN_QUITGAME;
        M_MAIN_INGAME.numEntries = 6;
''', '''        MEL_MAIN_INGAME[3] = &ME_MAIN_OPTIONS;
#ifdef MISTER_HYBRID
        M_MAIN_INGAME.numEntries = 4;
#else
        MEL_MAIN_INGAME[4] = &ME_MAIN_QUITTOTITLE;
        MEL_MAIN_INGAME[5] = &ME_MAIN_QUITGAME;
        M_MAIN_INGAME.numEntries = 6;
#endif
'''),
])

edit('source/exhumed/src/menu.cpp', [
    ('''    // denote which menu item we've currently got selected
    int nMenu = 0;
''', '''    // denote which menu item we've currently got selected
    int nMenu = 0;
#ifdef MISTER_HYBRID
    // MiSTer: no QUIT GAME in the menu of a running game (WindyCityJess, 2026-12-02)
    int const nItems = bInLevelMenus ? kMenuQuitGame : kMenuMaxItems;
#else
    int const nItems = kMenuMaxItems;
#endif
'''),
    ('''            nMenu++;
            if (nMenu == 5) {
                nMenu = 0;
            }
''', '''            nMenu++;
            if (nMenu == nItems) {
                nMenu = 0;
            }
'''),
    ('''        for (int j = 0; j < 5; j++)
        {
            int8_t shade;
''', '''        for (int j = 0; j < nItems; j++)
        {
            int8_t shade;
'''),
    ('''            if (nMenu <= 0) {
                nMenu = 4;
            }
''', '''            if (nMenu <= 0) {
                nMenu = nItems - 1;
            }
'''),
    ('''            if (nMenu >= 4) {
                nMenu = 0;
            }
''', '''            if (nMenu >= nItems - 1) {
                nMenu = 0;
            }
'''),
    ('''            if (KB_KeyDown[nKey])
            {
                goto LABEL_21; // TEMP
            }
''', '''            if (KB_KeyDown[nKey] && l < nItems)
            {
                goto LABEL_21; // TEMP
            }
'''),
])
