"""NAM's help pages: facts from the RTCM Knowledge Base, "NAM" by Corvin
(https://rtcmsite.neocities.org/knowledge-base/build-games/nam), in our own words; pictures from that page."""
IMAGES = "nam"
CREDIT = "RTCM: rtcmsite.neocities.org"

SHOTS = ["game-nam__screenshots__nam-shot%d.jpg" % i for i in (4, 1, 2, 5, 3)] + \
        ["game-nam__screenshots__nam-shot6.gif"]


def sp(name):
    return "game-nam__sprites__nam-%s.jpg" % name


def pages(img):
    out = []

    def title(p):
        p.paste(img("game-nam__namlogos__nam-logo.gif"), (90, p.y, 140, 86))
        p.y += 89
        p.para("A field guide to NAM: story, weapons, gear, enemies, multiplayer roles, levels, cheats and "
               "screenshots.", gap=2)
        p.para("Facts and pictures: the RTCM Knowledge Base, NAM page by Corvin, rtcmsite.neocities.org. "
               "Thank you, RTCM!", "name")
    out.append(("NAM HELP", title))

    def story(p):
        p.paste(img("game-nam__namlogos__nam-ad.gif"), (100, p.y, 120, 70))
        p.y += 73
        p.para("You are Sergeant Alan \"the Bear\" Westmoreland, U.S. Marine Corps. A Viet Cong raid starts "
               "it; from then on the jungle is the front line, and staying alive is the mission.")
        p.para("Expect ambushes, booby traps, snipers, mines and air strikes in tunnels, rice paddies, swamps, "
               "villages and airfields, over two Tours of Duty.", gap=0)
    out.append(("THE STORY", story))

    def history(p):
        p.paste(img("game-nam__namlogos__platoon-logo.gif"), (40, p.y, 240, 40))
        p.y += 43
        p.para("The TNT Team (Heikki and Tuomo Korva, Lado Crnologar) made Platoon, a free Vietnam total "
               "conversion for Duke Nukem 3D, in 1997. GT Interactive signed up its sequel, Platoon 2, with "
               "better art, and it shipped as NAM on July 31, 1998.")
        p.para("Matt Saettler, who later started EDuke, wrote the code changes; Marine Sergeant Dan Snyder "
               "advised on tactics.", gap=0)
    out.append(("PLATOON BECOMES NAM", history))

    def engine(p):
        p.para("NAM runs on the Duke Nukem 3D Atomic engine and plays much like it. What changed:")
        p.para("- Guns reload, and each has its own rate of fire.\n"
               "- Grenades go off on a timer; no remote detonator.\n"
               "- A morale bar: low morale spoils your aim.\n"
               "- First aid: stand still to bandage yourself.\n"
               "- Helper soldiers (demo man, medic, radio man).\n"
               "- Flyovers, air strikes, and mines you can try to disarm.")
        p.para("34 levels: 14 single player, plus Fire Team, GruntMatch and CTF maps.", gap=0)
    out.append(("WHAT IS NEW", engine))

    def weapons1(p):
        p.rows([
            (None, "1 Combat Knife", "The Ka-Bar, for close work."),
            (img(sp("m16-rifle")), "2 M16A1 Rifle", "Reload every 20. Packs 20, max 180."),
            (img(sp("shotgun")), "3 Remington 870", "Deadly up close. Packs 10, max 40."),
            (img(sp("m60-rifle")), "4 M60 Machine Gun", "Strong, ammo-hungry. 150, max 450."),
            (img(sp("m72-launcher")), "5 M72 LAW", "One rocket for tanks and bunkers."),
        ], img_w=60, gap=1)
    out.append(("WEAPONS 1-5", weapons1))

    def weapons2(p):
        p.rows([
            (img(sp("grenades")), "6 M26A1 Grenade", "Goes off 3-5 s after the throw. Max 6."),
            (img(sp("m79-launcher")), "7 M79 Launcher", "40 mm grenades, best far off. Max 6."),
            (img(sp("sniper-rifle")), "7 M14 Sniper Rifle", "Scope; most men drop in one shot. 20."),
            (None, "8 Rocket Launcher", "Only in a Huey or a tank; unlimited."),
            (img(sp("claymoremine")), "9 Claymore Mine", "On a wall; a tripwire sets it off."),
            (img(sp("flamethrower")), "0 Flamethrower", "Close range; it can burn you too."),
        ], img_w=60, gap=0)
    out.append(("WEAPONS 6-0", weapons2))

    def inventory(p):
        p.rows([
            (img(sp("medikit")), "MediKit (M)", "Serum that brings you back to 100."),
            (img(sp("nightgoggles")), "Night Vision (N)", "Lights up the dark; enemies glow green."),
            (img(sp("mine-detector")), "Mine Detector", "Beeps near any mine but a Claymore."),
            (img(sp("m2-ammo")), "12.7 mm Ammo", "Needed to fire an M2 heavy gun."),
            (img(sp("60mm-shells")), "60 mm Shells", "Needed to fire a 60 mm mortar."),
        ], img_w=50, gap=1)
    out.append(("INVENTORY", inventory))

    def special(p):
        p.para("You carry one special item at a time; a new one replaces the old. Place these by crawling "
               "and pressing Use (tap Use while crawling).", gap=2)
        p.rows([
            (img(sp("tripflare")), "Trip Flare  (5)", "Fires a flare when someone steps on it."),
            (img(sp("apers-mine")), "APERS Mine  (5)", "A click means you stepped on one: Use to "
                                                        "try to disarm it, 50/50."),
            (img(sp("c4explosive")), "C-4  (max 3)", "Only from the demo man's charges."),
        ], img_w=50, gap=1)
    out.append(("SPECIAL ITEMS", special))

    def vehicles(p):
        p.rows([
            (img(sp("huey")), "UH-1 Huey", "Fly a helicopter: Jump climbs, Crouch "
                                           "descends, Use drops flares. Endless rockets on weapon 8."),
            (img(sp("tank-inventory")), "Tank", "GruntMatch only. Run players over; endless rockets on "
                                                "weapon 8."),
        ], img_w=50, gap=4)
        p.para("Both are inventory items, used only in multiplayer.", "name", gap=0)
    out.append(("VEHICLES (MULTIPLAYER)", vehicles))

    def enemies1(p):
        p.rows([
            (img(sp("soldier-ak47")), "AK-47 Soldier", "Black uniform; comes in big groups."),
            (img(sp("soldier-rpd")), "RPD Gunner", "Green shirt; a fast-firing machine gun."),
            (img(sp("soldier-satchel")), "Satchel Bomber", "Runs at you to blow himself up."),
            (img(sp("soldier-b10")), "B-10 Recoilless Rifle", "Stays put; slow rockets."),
        ], img_w=50, row_h=34, gap=1)
    out.append(("ENEMIES", enemies1))

    def enemies2(p):
        p.rows([
            (img(sp("soldier-sniper")), "VC Sniper", "Hides, even in trees; at night you may "
                                                     "see his laser."),
            (img(sp("soldier-dshk")), "DShK Heavy MG", "Dug in and fast: perhaps the deadliest."),
            (img(sp("aircraft-mig")), "MiG-21", "Rare: swoops in and drops bombs."),
            (img(sp("vehicle-tank")), "T-34 Tank", "Shells you, and crushes you up close."),
        ], img_w=60, row_h=34, gap=1)
    out.append(("MORE ENEMIES", enemies2))

    def fireteam(p):
        p.para("Fire Team is co-op with one life each: pick Co-operative, a skill (never Monsters: None in "
               "episodes 3-4) and a role at the base. K shows your team.", gap=2)
        p.para("ROLE        GUN    ARMOR SKILL (crawl + Use)\n"
               "A-Gunner    M16    100   drop 450 M60 rounds\n"
               "Grenadier   M79    50    C-4; mine detector\n"
               "MG Gunner   M60    100   drop 100 M60 rounds\n"
               "Medic       M16    100   heal; has a MediKit\n"
               "Point Man   870    100   -\n"
               "Rifleman    M16    100   flare\n"
               "Sniper      M14    25    +20 rounds, twice\n"
               "Squad Ldr   M16    75    one fire mission", gap=0)
    out.append(("FIRE TEAM ROLES", fireteam))

    def multi(p):
        p.grid([(img("game-nam__sprites__ctf-blueban.jpg"), "Blue"),
                (img("game-nam__sprites__ctf-redban.jpg"), "Red")], cols=2, cell_h=58)
        p.para("CTF (6 maps): choose GruntMatch, pick a team in the start room, and bring the enemy flag to "
               "your banner. Death sends you back to choose again.", gap=2)
        p.para("GruntMatch (8 maps): most kills wins. Hit a rival with grenades, M79, flamer or mines to take "
               "a kill off him.", gap=0)
    out.append(("CTF AND GRUNTMATCH", multi))

    def levels(p):
        p.para("TOUR OF DUTY I", "name", gap=0)
        p.para("1 Base Camp            4 Contact Lost\n"
               "2 Assault              5 Huey Down\n"
               "3 Hill 104             6 Search & Destroy", gap=2)
        p.para("TOUR OF DUTY II", "name", gap=0)
        p.para("1 Good Morning         5 Casual Ties\n"
               "2 Village Sweep        6 Bloody River\n"
               "3 Night Hunters        7 Platoonium\n"
               "4 Payback Time         8 Showdown in Saigon", gap=2)
        p.para("Episode 3: six CTF maps and five Fire Team missions. Episode 4: eight GruntMatch maps.", gap=0)
    out.append(("LEVELS", levels))

    def cheats(p):
        p.para("Type them while playing (pause first if you like):", "name", gap=1)
        p.para("NVAGOD, NVACALEB  god mode\nNVABLOOD  all weapons, ammo and items\nNVASHOWMAP  whole map\n"
               "NVAUNLOCK  open doors\nNVACLIP  walk through walls\nNVAMATT  the radio man follows you\n"
               "NVALEVELxyy  go to episode x, level yy\nNVARATE  frame rate   NVADEBUG  debug mode", gap=1)
        p.para("MiSTer: the OSD's Cheats page has God Mode, No Clipping, Show Full Map, No Monsters, Give "
               "Everything, Give Weapons, Give Keys, Next Level.", "name", gap=0)
    out.append(("CHEATS", cheats))

    def credits(p):
        p.para("TNT Team, published by GT Interactive, 1998.", gap=2)
        p.para("Concept, design, levels, art and CON code: Lado Crnologar (IceBreaker), Heikki Korva "
               "(BadKarma), Tuomo Korva (Tuco). C code: Matt Saettler. Music and sound: Atom Ellis. Subject "
               "expert: Dan Snyder. Senior producer: Dante Anderson. Associate producer: Nicholas Lavroff. "
               "Executive producer: Greg Williams. Extra art: Graeme Moralee, Zak Golub. Voices: Jamal "
               "Jennings, Richard Davis, Atom Ellis, Scott Meadow.", gap=0)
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
    return out
