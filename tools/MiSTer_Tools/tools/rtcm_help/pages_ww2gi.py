"""WWII GI's help pages (shown for its add-on Platoon Leader too): facts from the RTCM Knowledge Base, "WWII GI"
by Corvin (https://rtcmsite.neocities.org/knowledge-base/build-games/wwii-gi), in our own words; pictures from
that page."""
IMAGES = "wwii-gi"
CREDIT = "RTCM: rtcmsite.neocities.org"

SHOTS = ["game-ww2gi__screenshots__ww2gi-shot%d.jpg" % i for i in (8, 13, 9, 11, 12, 10, 2, 3, 4, 5, 6, 7)]
PLEADER = ["game-ww2gi__screenshots__ww2gi-pleader-shot%d.jpg" % i for i in (3, 2, 1)]


def sp(name):
    return "game-ww2gi__sprites__ww2gi-%s" % name


def pages(img):
    out = []

    def title(p):
        p.paste(img("game-ww2gi__ww2gilogo__ww2gi-logo3.gif"), (90, p.y, 140, 88))
        p.y += 91
        p.para("A field guide to WWII GI and its add-on Platoon Leader: story, weapons, items, enemies, allies, "
               "cheats and screenshots.", gap=2)
        p.para("Facts and pictures: the RTCM Knowledge Base, WWII GI page by Corvin, rtcmsite.neocities.org. "
               "Thank you, RTCM!", "name")
    out.append(("WWII GI HELP", title))

    def story(p):
        p.paste(img("game-ww2gi__screenshots__ww2gi-shot1.jpg"), (100, p.y, 120, 72))
        p.y += 75
        p.para("D-Day in Normandy. As a paratrooper of the 101st Airborne you are in the first wave of the "
               "Allied invasion, landing among wreckage, bodies and German machine-gun bunkers.")
        p.para("Fight across beaches, sniper-filled hedgerows, open fields, woods and wrecked villages, in two "
               "campaigns of seven missions each.", gap=0)
    out.append(("THE STORY", story))

    def history(p):
        p.para("The TNT Team, who made NAM, built WWII GI for GT Interactive from fall 1998 to spring 1999; it "
               "came out in March 1999 and was their last Build game. Tuomo Korva (Tuco) and Lado Crnologar "
               "led it while Heikki Korva served in the Finnish army.")
        p.para("Matt Saettler stretched the CON language with finer weapon control and, at last, custom "
               "variables. The art is more original and larger than NAM's.", gap=0)
    out.append(("ABOUT THE GAME", history))

    def features(p):
        p.para("It runs on NAM's version of the Duke Nukem 3D Atomic engine:")
        p.para("- Each gun has its own rate of fire.\n"
               "- A morale bar that steadies or spoils your aim.\n"
               "- Booze, smokes lift morale; dead allies sink it.\n"
               "- First aid: stand still to bandage yourself.\n"
               "- Helper soldiers, flyovers and air support.")
        p.para("30 levels: 14 co-op, 8 GI Match, 4 capture the flag and 4 Fire Team, for up to 8 players.", gap=0)
    out.append(("FEATURES", features))

    def weapons1(p):
        p.rows([
            (img(sp("thompson.jpg")), "M1 Thompson SMG", "Hits hard up close; wild far off."),
            (img(sp("mp40.jpg")), "MP-40 Schmeisser", "Longer reach, less punch; ammo common."),
            (img(sp("bar.jpg")), "Browning Auto Rifle", "Accurate and strong; use it at range."),
            (img(sp("bazooka.jpg")), "M2 Bazooka", "Save it for tanks; blasts hurt you up "
                                                     "close."),
            (img(sp("grenade.jpg")), "Frag Grenade", "Hold Fire longer to throw farther. Clears "
                                                     "wire, wrecks guns."),
        ], img_w=60, gap=0)
    out.append(("WEAPONS", weapons1))

    def weapons2(p):
        p.rows([
            (img(sp("mauser.jpg")), "Mauser 98K Sniper", "Kills snipers and gunners. Scarce ammo."),
            (None, "Grenade Garand", "One rifle grenade; fires after a pause."),
            (img(sp("colt.jpg")), "Twin Colt 1911", "Two .45s: good in rooms, poor at range."),
            (img(sp("tnt.jpg")), "TNT", "Stick it on a tank, wall or door; short fuse."),
            (img(sp("flamethrower.jpg")), "Flamethrower", "Burns foes and wire; keep your distance."),
            (img(sp("mortar.gif")), "Mortar Tube", "Use fires it; crouch + Use sets range."),
        ], img_w=60, gap=0)
    out.append(("MORE WEAPONS", weapons2))

    def items(p):
        p.rows([
            (None, "Explosives", "Set on the ground; wreck guns and walls."),
            (None, "Medkit", "Heals some; stand still. Carry two."),
            (img(sp("atrocket.gif")), "Mortar Shells", "The box lets you fire the mortar."),
            (None, "Mines (5)", "Multiplayer; lay with Enter. A click means you stepped on one: "
                                "try to disarm it. A grenade clears them."),
            (None, "Mine Detector", "Beeps when a mine is near."),
        ], img_w=60, gap=1)
    out.append(("ITEMS", items))

    def enemies1(p):
        p.rows([
            (None, "Wehrmacht Soldier", "The most common foe: an MP-40, and he will hunt you."),
            (None, "Wehrmacht Officer", "Just a pistol. Killing him lifts morale."),
            (None, "SS Grenadier", "Smarter and tougher; hunts in groups."),
            (None, "SS Officer", "Pistol, tougher, more morale for the kill."),
            (None, "Sniper", "In windows, ruins, hedgerows. One shot can kill."),
        ], img_w=0, gap=1)
    out.append(("ENEMIES", enemies1))

    def enemies2(p):
        p.rows([
            (None, "Machine Gunner", "Dug into bunkers; fast and accurate, never moves."),
            (None, "Tank", "Can't drive, but the turret turns. Only a bazooka or TNT kills it."),
            (None, "Artillery", "Guns, SP guns and rocket launchers: harmless, crewed by infantry."),
            (None, "Barrages, aircraft", "Scripted. If you hear a diving plane, get behind cover."),
        ], img_w=0, gap=1)
    out.append(("MORE ENEMIES", enemies2))

    def allies(p):
        p.paste(img(sp("usgi.jpg")), (4, p.y, 52, 100))
        x, w = 62, 320 - 68
        p.para("Friendly GIs fight beside you, and get hit a lot. Stay out of their line of fire.", x=x, width=w)
        p.para("The commander briefs most missions; Use replays the orders.", x=x, width=w)
        p.para("In D-Day, Use makes the medic and demo man follow you; crouch + Use has the demo man set a "
               "charge, and the medic heals you.", x=x, width=w)
        p.para("Private McCurkee just follows you to safety.", x=x, width=w, gap=0)
    out.append(("ALLIES", allies))

    def support(p):
        p.para("Air and artillery support: in Defend, Use the radio in your trench to call one strike. The "
               "planes in D-Day and Atlantic Wall can hit you too; in Under Fire and Urban Rush, wait out "
               "the barrage before you attack.")
        p.para("Air drops: a DC-3 brings ammo crates in Defend and Mop Up.")
        p.para("Wounded soldiers sometimes tell you something useful.", gap=0)
    out.append(("SUPPORT", support))

    def cheats(p):
        p.para("Type them while playing (pause first if you like):", "name", gap=1)
        p.para("WW2GOD, WW2RYAN  god mode\nWW2BLOOD  all items, weapons and ammo\nWW2SHOWMAP  whole map\n"
               "WW2CLIP  through walls (leaving the map crashes)\nWW2LEVELexx  episode e, level xx (WW2LEVEL104)\n"
               "WW2MATT  mad cow mode\nWW2RATE  frame rate   WW2DEBUG  debug mode", gap=1)
        p.para("MiSTer: the OSD's Cheats page has God Mode, No Clipping, Show Full Map, No Monsters, Give "
               "Everything, Give Weapons, Give Keys, Next Level.", "name", gap=0)
    out.append(("CHEATS", cheats))

    def pleader(p):
        p.paste(img("game-ww2gi__ww2gilogo__platoonleader-logo.jpg"), (100, p.y, 120, 75))
        p.y += 78
        p.para("The TNT Team's free official add-on, made by Heikki Korva: three single-player levels, one in "
               "the WWII Pacific and two in Vietnam, 11 weapons (BAR, Colt, Bazooka, M16, M60, white "
               "phosphorus grenade...) and new effects.", gap=0)
    out.append(("PLATOON LEADER ADD-ON", pleader))

    def credits(p):
        p.para("TNT Team for GT Interactive, 1999.", gap=2)
        p.para("Design, levels and CON code: Tuomo Korva (Tuco), Lado Crnologar (IceBreaker). C code: Matt "
               "Saettler. Graphics and animation: Hypnotix Inc. Extra art and design: Zak Golub, Heikki Korva. "
               "Music and sound: Atom Ellis. Subject expert: Dan Snyder. Project manager: David Nottingham. "
               "Senior producer: Dante Anderson. Producer: Mike Taramykin. Art director: Jason Shenkman.",
               gap=0)
    out.append(("CREDITS", credits))

    def gallery(name, files):
        for n in range(0, len(files), 4):
            group = files[n:n + 4]

            def shots(p, group=group):
                for i, f in enumerate(group):
                    x, y = 6 + (i % 2) * 156, p.y + (i // 2) * 85
                    p.paste(img(f), (x, y, 152, 83))
                p.y += 170
            out.append(("%s %d-%d" % (name, n + 1, n + len(group)), shots))
    gallery("SCREENSHOTS", SHOTS)
    gallery("PLATOON LEADER", PLEADER)
    return out
