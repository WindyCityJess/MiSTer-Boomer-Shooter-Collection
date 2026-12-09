"""Shadow Warrior's help pages (also shown for Wanton Destruction and Twin Dragon): facts from the RTCM Knowledge
Base, "Shadow Warrior" by Corvin (https://rtcmsite.neocities.org/knowledge-base/build-games/shadow-warrior), in our
own words; pictures from that page."""
IMAGES = "shadow-warrior"
CREDIT = "RTCM: rtcmsite.neocities.org"

SHOTS = ["screenshots__shadoww-shot%d.%s" % (n, "gif" if n in (11, 12, 13, 14, 15, 16, 17, 23) else "jpg")
         for n in range(1, 28)]

LEVELS = ["Seppuku Station", "Zilla Construction", "Master Leep's Temple", "Dark Woods of the Serpent",
          "Rising Son", "Killing Fields", "Hara-Kiri Harbor", "Zilla's Villa", "Monastery",
          "Raider of the Lost Wang", "Sumo Sky Palace", "Bath House", "Unfriendly Skies", "Crude Oil",
          "Coolie Mines", "Subpen 7", "The Great Escape", "Floating Fortress", "Water Torture", "Stone Rain",
          "Shanghai Shipwreck", "Auto Maul", "Heavy Metal", "Ripper Valley", "House of Wang",
          "Lo Wang Rally", "Ruins of the Ronin", "Killing Fields"]


def g(name):
    return "game-shadowwarrior__%s" % name


def sp(name):
    return "game-shadowwarrior__sprites__shadoww-%s.gif" % name


def pages(img):
    out = []

    def title(p):
        p.paste(img(g("shadowwlogo__shadoww-logo-type2.gif")), (40, p.y, 240, 88))
        p.y += 91
        p.para("A field guide to Shadow Warrior: story, weapons, items, enemies, cheats, add-ons, levels and "
               "screenshots.", gap=2)
        p.para("Facts and pictures: the RTCM Knowledge Base, Shadow Warrior page by Corvin, "
               "rtcmsite.neocities.org. Thank you, RTCM!", "name")
    out.append(("SHADOW WARRIOR HELP", title))

    def story(p):
        p.paste(img(sp("lowang-anim")), (252, p.y, 64, 150))
        p.para("Lo Wang: the best assassin around, and the worst nightmare of every yakuza thug, mutant and "
               "would-be ninja.", width=240)
        p.para("He heads for the Land of the Rising Sun to take down Master Zilla, who runs the evil Zilla "
               "Enterprises from inside an armored samurai cybersuit.", width=240)
        p.para("Swords, guns, nukes and the body parts of fallen foes: whatever is at hand, Lo Wang uses it, "
               "with a joke for every kill.", width=240, gap=0)
    out.append(("THE STORY", story))

    def features(p):
        p.para("Built alongside the Duke Nukem 3D Atomic code, but faster, with a full new color palette, "
               "real rooms above rooms (walk over, under or on a beam) and no CON scripts.", gap=2)
        p.para("28 levels, 6 of them for multiplayer. Swim, duck, climb ladders, and drive tanks, bulldozers, "
               "forklifts and boats through walls and over foes.", gap=2)
        p.para("Fog, colored light, see-through water, up to 800x600. Up to 8 players on a network (2 by "
               "modem): Deathmatch, Co-op, Team or Capture the Flag.", gap=0)
    out.append(("THE GAME", features))

    def weapons1(p):
        p.rows([
            (img(sp("katanasword")), "1 Katana / Fists", "The sword cuts ninjas in half and saves ammo. "
             "Fists: punch dummies in a dojo to heal."),
            (img(sp("shurikens")), "2 Shurikens", "Three stars a throw (need 3+); 9 a pickup, max 99. "
             "Pull them out of walls; they set off mines."),
            (img(sp("riotshotgun")), "3 Riot Shotgun", "One barrel knocks foes down; press 3 for all "
             "four. 8 shells with it, 24 a drum, max 52."),
        ], img_w=60, gap=3)
    out.append(("WEAPONS 1-3", weapons1))

    def weapons2(p):
        p.rows([
            (img(sp("uzi")), "4 Uzi", "Find a second one to fire two, at double the ammo. 50 a clip, "
             "max 200."),
            (img(sp("rocketlauncher")), "5 Rocket Launcher", "Press 5 to switch: rockets, 5 heat seekers "
             "(card), or the Nuke. 5 a pack, max 50."),
            (img(sp("grenadelauncher")), "6 Grenade Launcher", "Bounces 3 times, then blows, or bursts on "
             "a foe. 6 with it, 8 a box, max 50."),
        ], img_w=60, gap=3)
        p.para("Nuke: take cover close by and don't look at the flash.", "name", gap=0)
    out.append(("WEAPONS 4-6", weapons2))

    def weapons3(p):
        p.rows([
            (img(sp("stickymines")), "7 Sticky Mines", "Sticks anywhere; arms in 3 seconds, then "
             "waits for a foe. 5 a box, max 20."),
            (img(sp("railgun")), "8 Rail Gun", "Near light-speed slugs that pass through a "
             "row of foes. Slow to refire."),
            (img(sp("guardianhead")), "9 Guardian Head", "Off a dead Guardian: fireball, stream, ring "
             "(passes walls), napalm wall."),
            (img(sp("ripperheart")), "0 Ripper Heart", "Squeeze it: a ghost Lo Wang with a rail gun "
             "fights for you. Five uses."),
        ], img_w=50, gap=1)
    out.append(("WEAPONS 7-0", weapons3))

    def inventory(p):
        p.para("Kept until you use them; the letter is the key:", "name", gap=1)
        p.rows([
            (img(sp("portablemedkit")), "Portable Medkit (M)", "Stores up to 100 health to top you up."),
            (img(sp("nightvisiongoggles")), "Night Vision (N)", "Foes glow green; some are unseen without it."),
            (img(sp("repairkit")), "Repair Kit", "Fixes one broken vehicle or device: get in, press Open."),
            (img(sp("caltrops")), "Caltrops (C)", "Three spikes a throw that hurt whoever steps on them."),
        ], img_w=40, gap=2)
    out.append(("INVENTORY", inventory))

    def inventory2(p):
        p.rows([
            (img(sp("flashbomb")), "Flash Bomb (F)", "Blinds everyone close by for a few seconds. Carry 2."),
            (img(sp("smokebomb")), "Smoke Bomb (S)", "Makes you hard to see for a few seconds."),
            (img(sp("gasgrenade")), "Gas Grenade (G)", "A cloud of green gas; it hurts you too."),
        ], img_w=40, gap=4)
        p.para("The fists have a secret attack with one stealth item.", "name", gap=0)
    out.append(("MORE INVENTORY", inventory2))

    def powerups(p):
        p.grid([(img(sp("fortunecookie")), "Cookie"), (img(sp("smallmedkit")), "Medkit"),
                (img(sp("nuclearwarhead")), "Nuke"), (img(sp("heatseekercard")), "Seeker"),
                (img(sp("kevlararmorvest")), "Armor")], cols=5, cell_h=44)
        p.para("Used the moment you pick them up:", "name", gap=1)
        p.para("Fortune Cookie: +50 health, up to 200. Small Medkit: +20, up to 100. Nuclear Warhead: one at "
               "a time, the rocket launcher's third mode. Heat Seeker Card: the next 5 rockets home in. Gray "
               "Armor Vest: armor 50. Red Kevlar: armor 100.", gap=0)
    out.append(("POWER-UPS", powerups))

    def ninjas(p):
        p.rows([
            (img(sp("evilninja")), "Evil Ninjas", "They climb, crouch and hide like you do, and may take "
             "their own lives.\nBrown: Uzi or shurikens.\nRed: Uzi and small rockets.\nOrange: heat-seeking "
             "rockets; may drop a seeker card.\nGray: grenades; drops more for you.\nShadow: nearly "
             "invisible, throws napalm and flash bombs."),
        ], img_w=70, gap=0)
    out.append(("NINJAS", ninjas))

    def enemies(p):
        p.grid([(img(sp("coolie")), "Coolie"), (img(sp("cooliecrypt")), "Coolie Ghost"),
                (img(sp("ripper")), "Ripper"), (img(sp("ripperbaby")), "Baby Ripper"),
                (img(sp("accursedhead")), "Accursed"), (img(sp("hornet")), "Hornet"),
                (img(sp("koi")), "Koi"), (img(sp("bunny")), "Bunny")], cols=4, cell_h=46)
        p.para("Coolies charge with TNT crates; some leave a ghost that spits goo. Rippers leap and cling to "
               "walls; the brown Giant is worse. Heads blast, flash or scatter caltrops. Bunnies are harmless.", gap=0)
    out.append(("ENEMIES", enemies))

    def heavies(p):
        p.grid([(img(sp("guardian")), "Guardian"), (img(sp("femalewarrior")), "Warrior"),
                (img(sp("serpentgod")), "Serpent God"), (img(sp("sumo")), "Sumo")], cols=4, cell_h=70)
        p.para("Guardian: 10 feet tall, eye fireballs, a sword up close. Female Warrior: crossbow and sticky "
               "mines. Serpent God: eye bolts, and rings of Accursed Heads. Sumo: shock-wave stomps and a "
               "stunning hand clap.", gap=0)
    out.append(("HEAVY HITTERS", heavies))

    def zilla(p):
        p.rows([
            (img(sp("zilla")), "Master Zilla", "The final boss. Only a man, but sealed inside a titanium "
             "samurai cybersuit that is close to indestructible.\n\nHe fires heat-seeking missiles from his "
             "fingers, a rail gun from his helmet, and a built-in machine gun."),
        ], img_w=70, gap=4)
        p.para("Also lurking: green floor slime that crawls toward anything alive.", "dim", gap=0)
    out.append(("MASTER ZILLA", zilla))

    def cheats1(p):
        p.para("Press T, type the code, press Enter:", "name", gap=1)
        p.para("swchan  god mode; J flies, A up, Z down\nswgimme  all items and weapons\n"
               "swgreed  god, items, ammo, weapons\nswtrek##  warp (swtrek02 = E1, level 2)\n"
               "swghost  no clipping (off-map can crash)\nswmap  full map on Tab   swstart  restart level\n"
               "swloc  frame rate, again: position\nswres  resolution (also F5)\n"
               "swtrix  bunny rockets   winpachinko  win", gap=1)
        p.para("MiSTer: the OSD's Cheats page has God Mode, No Clipping, Give All, Next Level, Full Map.",
               "name", gap=0)
    out.append(("CHEATS", cheats1))

    def cheats2(p):
        p.para("swquit, quit  quit   swname  multiplayer name\nswsave  save a .map for Build (debug)\n"
               "dumpsounds, sound#  developer only\nconfig  load another .CFG   clear  saves\n"
               "help  the help menu", gap=2)
        p.para("CD music: cdon, cdoff, cd reset, cd play#, cd loop#, cd stop, cd resume, cd eject, "
               "cd remap, cd info.", gap=2)
        p.para("Command line: -commbat# and -coop# fake multiplayer or co-op alone (no bots); -win95, "
               "-win95awe32 MIDI fix on early versions.", gap=0)
    out.append(("MORE CODES", cheats2))

    def addons(p):
        p.rows([
            (None, "Wanton Destruction", "Sunstorm Interactive. Finished but never sold; later a free "
             "download."),
            (None, "Twin Dragon", "Wylde Productions. Also finished, unsold, then free."),
            (None, "Deadly Kiss", "SillySoft, never finished. Stars Tensi Yoka, Lo Wang's baby sister."),
        ], img_w=0, gap=4)
    out.append(("ADD-ONS", addons))

    def levels(p):
        for i, name in enumerate(LEVELS):
            x = 4 if i < 14 else 172
            p.put(x, p.y + (i % 14) * 12, "%d %s" % (i + 1, name), "name" if i < 22 else "text")
        p.y += 14 * 12
    out.append(("LEVELS (23-26 DM, 27-28 CTF)", levels))

    def credits(p):
        p.para("3D Realms, published by GT (v1.2).", "name", gap=2)
        p.para("Leader: George Broussard. Design: Frank Maddin, Jim Norwood. Code: Frank Maddin, Jim Norwood. "
               "Build engine: Ken Silverman. Maps: Stephen Cole, Keith Schuler; also George Broussard, Jim "
               "Norwood, Randy Pitchford, Eric Reuter. Art: Stephen Hornback, Brian Martel, Jim Norwood, "
               "Michael Wallin, Dirk Jones. Music, sound: Lee Jackson. Lo Wang: John Galt. Anime Girls: Lani "
               "Minella, Rose Schuler. Manual: George Broussard, Joe Siegler.", gap=0)
    out.append(("CREDITS", credits))

    for n in range(0, len(SHOTS), 4):
        group = SHOTS[n:n + 4]

        def shots(p, group=group):
            for i, f in enumerate(group):
                x, y = 6 + (i % 2) * 156, p.y + (i // 2) * 85
                p.paste(img(g(f)), (x, y, 152, 83))
            p.y += 170
        out.append(("SCREENSHOTS %d-%d" % (n + 1, n + len(group)), shots))
    return out
