"""Fate's help pages: facts from the RTCM Knowledge Base, "Fate" by Corvin, Hank
(https://rtcmsite.neocities.org/knowledge-base/build-games/fate), in our own words; pictures from that page."""
IMAGES = "fate"
CREDIT = "RTCM: rtcmsite.neocities.org"

SHOTS = ["game-fate__screenshots__fate_%03d.png" % i
         for i in (1, 2, 3, 4, 9, 11, 12, 13, 14, 15, 16, 17, 18, 19, 21, 22, 24, 25)] + \
        ["game-fate__screenshots__fate-1.jpg", "game-fate__screenshots__fate-2.jpg"] + \
        ["game-fate__screenshots__%s.png" % n for n in ("start_2", "bas_4", "power2_2", "power2_5")]


def s(name):
    return "game-fate__sprites__fate-%s02.png" % name


def pages(img):
    out = []

    def title(p):
        p.paste(img("game-fate__fatelogos__fatelogo.gif"), (35, p.y, 250, 92))
        p.y += 96
        p.para("A field guide to the Fate demo: story, features, weapons, items, enemies, cheats, credits "
               "and screenshots.", gap=2)
        p.para("Facts and pictures: the RTCM Knowledge Base, Fate page by Corvin and Hank, "
               "rtcmsite.neocities.org. Thank you, RTCM!", "name")
    out.append(("FATE HELP", title))

    def story(p):
        p.paste(img("game-fate__comply4.gif"), (210, p.y, 104, 94))
        p.para("Fate is a Build-engine shooter by DogBone Software. Only a free playable preview ever came "
               "out: Intracorp went bankrupt about a week after the demo was released.",
               width=196, gap=3)
        p.para("You start on Pymandros, a prisoner of the Lesyrgian Troops, who came to your world to take "
               "back the All-Father. They hold you in a guarded part of the temple to question you.",
               width=196, gap=3)
        p.para("A poster from the demo: Compliance is Strength.", "name", gap=0)
    out.append(("THE STORY", story))

    def features(p):
        p.para("Items you find can be useful alone or combine with others; in the demo you can build two: "
               "a key and the Auto-RocketGun. Combine them in the 2D inventory screen with the mouse.", gap=2)
        p.para("Enemies hear you, flank you and patrol halls on their own, so you can sneak up on them.",
               gap=2)
        p.para("Push barrels, break sprite doors and glass; some things wobble or half-break when shot. "
               "Touch plates are visible. Level warps link the maps both ways.", gap=2)
        p.para("Overhead map, textured or plain. Sound effects only, no music (HMI SOS, mono).", gap=0)
    out.append(("FEATURES", features))

    def weapons(p):
        p.grid([(img(s("fist")), "1 Fists"), (img(s("PlasmaClub")), "2 Club"),
                (img(s("RocketGun")), "3 Rocket"), (img(s("AutoRockets")), "4 Auto")],
               cols=4, cell_h=96)
        p.para("1 Fists, 2 Plasma Club, 3 Rocket Gun, 4 Auto-RocketGun (a heavy machine gun; alt-fire "
               "shoots rockets). It works only once built from three pieces, plus ammo.", gap=0)
    out.append(("WEAPONS", weapons))

    def satchel(p):
        p.rows([
            (img(s("grenSingle")), "Grenades (G key)", "Hold G longer to throw farther."),
            (img(s("ChargerSattle")), "Satchel Charge (inventory)",
             "Press Enter for the inventory and hold the left mouse button on a charge. Press Enter "
             "again, then move it where you want it: forward, back, up, down. Let go of the button to "
             "set it."),
            (img(s("locator")), "Locator Device", "Turns on the map (Tab)."),
        ], img_w=60, gap=6)
    out.append(("GRENADES, SATCHEL, MAP", satchel))

    def items(p):
        p.grid([(img(s("grenades")), "Grenades"), (img(s("HealthRootB")), "Root"),
                (img(s("HealthBrothA")), "Broth"), (img(s("HealthJiuce")), "Juice"),
                (img(s("ArmourRev")), "Armor"), (img(s("locator")), "Locator"),
                (img(s("rocketAmmoA")), "Rocket"), (img(s("rocketAmmoB")), "Rocket"),
                (img(s("autoAmmoC")), "Auto"), (img(s("autoAmmoD")), "Auto"),
                (img(s("plasmaAmmoE")), "Plasma")], cols=6, cell_h=50)
        p.para("Health root, healthy broth and juice heal. Ammo: Rocket Gun, Auto-RocketGun and Plasma "
               "Club. The locator shows the map.", gap=0)
    out.append(("HEALTH, ARMOR, AMMO", items))

    def keys(p):
        p.grid([(img(s("KeyRed")), "Red"), (img(s("KeyBlue")), "Blue"), (img(s("KeyYellow")), "Yellow"),
                (img(s("KeyRedEne")), "Red"), (img(s("KeyBlueEne")), "Blue"),
                (img(s("KeyYellowEne")), "Yellow")], cols=6, cell_h=58)
        p.para("Left: the keys found on the level. Right: the same colors, dropped by enemies.", gap=0)
        p.y += 4
        p.grid([(img(s("barrelStuff")), "Barrel"), (img(s("explosiveCanA")), "Canister"),
                (img(s("explosiveCanB")), "Canister")], cols=3, cell_h=46)
        p.para("Barrels may hold goodies; push one to stand on it. Blow up canisters to find secrets.",
               gap=0)
    out.append(("KEYS, BARRELS, CANISTERS", keys))

    def parts(p):
        p.grid([(img(s("RocketPartB")), "Piece 1"), (img(s("RocketPartA")), "Piece 2"),
                (img(s("RocketPartC")), "Piece 3")], cols=3, cell_h=58)
        p.para("The Auto-RocketGun: put the three weapon pieces together.", gap=4)
        p.grid([(img(s("PartKeyA")), "Piece 1"), (img(s("PartKeyB")), "Piece 2"),
                (img(s("PartKeyC")), "Piece 3"), (img(s("TriKey")), "Key")], cols=4, cell_h=46)
        p.para("The triptych key: three pieces make one key.", gap=0)
    out.append(("PARTS TO ASSEMBLE", parts))

    def foes(p):
        p.grid([(img(s("cop01")), "Trooper Cop"), (img(s("goblin")), "Goblin"),
                (img(s("crab")), "Alien Crab"), (img(s("hmgsol")), "Soldier")], cols=4, cell_h=100)
        p.para("Trooper Cops: rocket gun and fists. Alien Goblins swing a plasma club; Alien Crabs hit "
               "much the same. Soldiers fire auto rockets.", gap=0)
    out.append(("ENEMIES", foes))

    def traps(p):
        p.grid([(img(s("shooterA")), "Fire"), (img(s("shooterC")), "Fire"),
                (img(s("shooterB")), "Turret"), (img(s("shooterD")), "Turret")], cols=4, cell_h=110)
        p.para("Wall fire shooters (left two) and the heavy machine gun turret (right two) guard the "
               "halls too.", gap=0)
    out.append(("TRAPS AND TURRETS", traps))

    def cheats(p):
        p.para("F8 turns god mode on and off; the demo has no typed codes.", "name", gap=2)
        p.para("Tip: in god mode, walk past items and keys instead of picking them up. They stay put, "
               "ready for when you turn it off.", gap=4)
        p.para("MiSTer: the OSD's Cheats page has", "name", gap=1)
        p.para("God Mode: health and armor held at 1000.\nNo Clipping: walk through walls.\n"
               "Give All: the three guns, 250 rounds each, the keys, full health.\n"
               "Next Level: the demo maps in order (START, POWER, POWER2, BASMENT).", gap=0)
    out.append(("CHEATS", cheats))

    def credits(p):
        p.para("DogBone Software, for Intracorp Entertainment; distributed by Capstone. A playable "
               "preview, never finished.", gap=3)
        p.para("Programming: Lance \"What The Heck\" Peck\nSounds: Steve \"Keppler\" Newton\n"
               "Art: John \"Scuba\" Potter\n3D engine: Ken Silverman\n"
               "Joe Abbati's wardrobe: K-Mart", gap=3)
        p.para("Fate is DogBone Software's; some code is (c) 1996-1997 3D Realms.", "dim", gap=0)
    out.append(("CREDITS", credits))

    for n in range(0, len(SHOTS), 4):
        group = SHOTS[n:n + 4]

        def shots(p, group=group):
            for i, f in enumerate(group):
                x, y = 6 + (i % 2) * 156, p.y + (i // 2) * 85
                p.paste(img(f), (x, y, 152, 83))
            p.y += 170
        out.append(("SCREENSHOTS %d-%d" % (n + 1, n + len(group)), shots))
    return out

