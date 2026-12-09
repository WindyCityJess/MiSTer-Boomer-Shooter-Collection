"""Duke Nukem 3D's help pages: facts from the RTCM Knowledge Base, "Duke Nukem 3D" by Corvin
(https://rtcmsite.neocities.org/knowledge-base/build-games/duke-nukem3d), in our own words; pictures from that page."""
IMAGES = "duke-nukem3d"
CREDIT = "RTCM: rtcmsite.neocities.org"

SHOTS = ["screenshots__shot%d.jpg" % i for i in range(1, 11)] + \
        ["screenshots__Duke00%s.jpg" % n for n in ("04", "08", "11", "12")]
LAME = ["screenshots__lameduke-shot%s.jpg" % n for n in ("1", "2a", "3", "4", "5", "6", "7", "8", "9")]


def sp(name):
    return "sprites__duke3d-%s.gif" % name


def pages(img):
    out = []

    def title(p):
        p.paste(img("duke3dlogo__duke3d-logo-type5.gif"), (90, p.y, 140, 88))
        p.y += 91
        p.para("A field guide to Duke Nukem 3D: story, weapons, items, enemies, bosses, cheats, add-ons and "
               "screenshots.", gap=2)
        p.para("Facts and pictures: the RTCM Knowledge Base, Duke Nukem 3D page by Corvin, "
               "rtcmsite.neocities.org. Thank you, RTCM!", "name")
    out.append(("DUKE NUKEM 3D HELP", title))

    def story(p):
        p.para("Aliens have landed in a future Los Angeles, and the people of Earth are suddenly the endangered "
               "species. Duke Nukem takes that personally.")
        p.para("Three episodes take him through the city's seedy streets, out to an orbiting space station and "
               "onto the Moon. The Atomic Edition's fourth, The Birth, brings him home to Duke Burger, Babe "
               "World and Area 51 to face the alien Queen.")
        p.para("The Build engine gave the levels slopes, moving sectors, earthquakes and buildings that "
               "collapse, and nearly everything can be used, broken or climbed into.")
    out.append(("THE STORY", story))

    def weapons1(p):
        p.rows([
            (img(sp("foot")), "1 Mighty Foot", "Free and quiet. Quick Kick: other leg."),
            (img(sp("pistol")), "2 Pistol", "Automatic. Up to 200 rounds."),
            (img(sp("shotgun")), "3 Shotgun", "A spread of shot. Up to 50 shells."),
            (img(sp("ripper")), "4 Ripper", "Rapid-fire chaingun. Up to 400 rounds."),
            (img(sp("rpg")), "5 RPG", "Rockets; the blast can hurt you. Max 50"),
        ], img_w=60, gap=1)
    out.append(("WEAPONS 1-5", weapons1))

    def weapons2(p):
        p.rows([
            (img(sp("pipebombs")), "6 Pipe Bombs", "Hold Fire to throw far, Fire to blow."),
            (img(sp("shrinker")), "7 Shrinker", "Shrinks foes for a while: stomp them."),
            (img(sp("expander")), "7 Expander", "Atomic: swells a foe until it pops."),
            (img(sp("devastator")), "8 Devastator", "Twin mini-rocket launchers. Up to 99."),
            (img(sp("lasertripbomb")), "9 Tripbomb", "On a wall; its laser beam sets it off."),
            (img(sp("freezethrower")), "0 Freezer", "Freeze a foe, then shatter it."),
        ], img_w=60, gap=0)
    out.append(("WEAPONS 6-0", weapons2))

    def health(p):
        p.grid([
            (img(sp("medikit10")), "+10"), (img(sp("medikit30")), "+30"),
            (img(sp("atomichealth-anim")), "Atomic"), (img(sp("armor")), "Armor"),
            (img(sp("pistolammo")), "Clip"), (img(sp("shotgunammo")), "Shells"),
            (img(sp("ripperammo")), "Ripper"), (img(sp("rpgammo")), "Rockets"),
            (img(sp("pipebombsammo")), "Pipe"), (img(sp("shrinkerammo")), "Crystal"),
            (img(sp("devastatorammo")), "Devast."), (img(sp("freezethrowerammo-anim")), "Freezer"),
        ], cols=6, cell_h=46)
        p.y += 2
        p.para("Medkits heal 10 and 30, up to 100. Atomic Health adds 50 and can take you to 200. Armor soaks up "
               "damage until it wears out. Ammo boxes refill their weapon.", gap=0)
    out.append(("HEALTH, ARMOR, AMMO", health))

    def inventory(p):
        p.rows([
            (img(sp("portablemedikit")), "Portable Medkit (M)", "Holds 100 health to use when you need it."),
            (img(sp("jetpack")), "Jetpack (J)", "Jump rises, Crouch sinks."),
            (img(sp("nightvisiongoggles")), "Night Vision (N)", "Enemies glow; limited battery."),
            (img(sp("steriods")), "Steroids (R)", "Speed, harder kicks; un-shrinks you."),
            (img(sp("holoduke")), "HoloDuke (H)", "A hologram of Duke that fools enemies."),
            (img(sp("boots")), "Boots, Scuba gear", "Slime and lava; air under water. Auto."),
        ], img_w=36, gap=0)
        p.para("Pad: hold Use Item, pick with d-pad left/right, let go to use.", "name", gap=0)
    out.append(("INVENTORY", inventory))

    def enemies1(p):
        p.rows([
            (img(sp("assualttrooper-anim")), "Assault Trooper  30", "Laser pistol; can fly with a jetpack."),
            (img(sp("assaultcaptain").replace(".gif", ".png")), "Assault Captain  50",
             "A trooper with a wrist teleporter."),
            (img(sp("pigcop-anim")), "Pig Cop  100", "Shotgun; may drop it or armor."),
            (img(sp("enforcer")), "Enforcer  100", "Chaingun, huge leaps, spits up close."),
            (img(sp("octabrains")), "Octabrain  175", "Floats; mind blasts, then bites."),
        ], img_w=44, row_h=30, gap=1)
    out.append(("ENEMIES (HEALTH)", enemies1))

    def enemies2(p):
        p.rows([
            (img(sp("alienprotectordrone")), "Protector Drone  300", "Shrink ray and claws."),
            (img(sp("sentrydrone")), "Sentry Drone  150", "Flies at you and explodes."),
            (img(sp("assaultcommander")), "Assault Commander  350", "Rockets from afar, shocks up close."),
            (img(sp("pigcop-reconpatrolvehicale")), "Recon Patrol Vehicle  50", "Lasers; a Pig Cop bails out."),
            (img(sp("copriottank")), "Pig Cop Tank", "Press the nuke button on its back, run."),
            (img(sp("protozoidslimer")), "Protozoid Slimer", "Hatches from eggs, goes for your face."),
        ], img_w=44, row_h=26, gap=0)
    out.append(("MORE ENEMIES (HEALTH)", enemies2))

    def bosses(p):
        p.grid([
            (img(sp("boss1-2")), "Battlelord"), (img(sp("boss2")), "Overlord"),
            (img(sp("boss3-3")), "Emperor"), (img(sp("boss4")), "Queen"),
        ], cols=4, cell_h=82)
        p.para("Battlelord (4500): chaingun and mortars; a 1000-health mini version appears earlier. "
               "Overlord (4500): rapid rockets. Cycloid Emperor (4500): rockets and brain blasts. "
               "The Queen (6000, Atomic): lightning, and she spawns Protector Drones.", gap=0)
    out.append(("BOSSES (HEALTH)", bosses))

    def cheats1(p):
        p.para("Type them during a game (single player, not on Damn I'm Good):", "name", gap=1)
        p.para("DNKROZ  god mode, endless jetpack\nDNCORNHOLIO  god mode\nDNSTUFF  weapons, keys, items\n"
               "DNWEAPONS  weapons and ammo\nDNITEMS  items and keys\nDNKEYS  keys   DNINVENTORY  items\n"
               "DNHYPER  steroids   DNMONSTERS  no monsters\nDNSKILLx  skill x, restarts the level", gap=1)
        p.para("MiSTer: the OSD's Cheats page has God, No Clipping, Full Map, No Monsters, Everything, Weapons, "
               "Keys, Next Level.", "name", gap=0)
    out.append(("CHEATS", cheats1))

    def cheats2(p):
        p.para("DNSCOTTYexx  go to episode e, level xx. Secret levels: DNSCOTTY106 Launch Facility, 210 Spin "
               "Cycle, 211 Lunatic Fringe, 310 Tier Drops, 311 Freeway.", gap=2)
        p.para("DNSHOWMAP  whole map\nDNUNLOCK  open every door\nDNCLIP  walk through walls (can crash or "
               "trap you)\nDNVIEW  chase view\nDNRATE  frame rate\nDNCOORDS  position\n"
               "DNCASHMAN  Space throws money\nDNBETA, DNALLEN, DNTODD  jokes", gap=2)
    out.append(("MORE CHEATS", cheats2))

    def addons(p):
        p.rows([
            (img("duke3d-atomic.gif"), "Plutonium PAK / Atomic Edition",
             "1996: The Birth, 11 levels, Expander, Queen, DukeMatch bots."),
            (None, "Duke It Out in D.C.", "Sunstorm 1997: rescue the President."),
            (None, "Life's a Beach", "Sunstorm 1997: aliens on Duke's holiday."),
            (None, "Nuclear Winter", "1997: aliens take the North Pole."),
            (None, "Duke!ZONE II", "Arctic Assault, Alien Abby, Monkey Shines"),
        ], img_w=50, gap=1)
    out.append(("ADD-ONS", addons))

    def credits(p):
        p.para("3D Realms; v1.3D published by FormGen in January 1996, the Atomic Edition (v1.5) by GT in "
               "December 1996.", gap=2)
        p.para("Concept: Todd Replogle, Allen H. Blum III. Build engine: Ken Silverman. Levels: Allen H. Blum "
               "III, Richard \"Levelord\" Gray; Atomic: Keith Schuler, Allen H. Blum III, George Broussard, "
               "Randy Pitchford. Music: Bobby Prince, Lee Jackson. Duke's voice: Jon St. John. Art director: "
               "Robert Atkins. Director: George Broussard.", gap=0)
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
    gallery("LAMEDUKE (1994 BETA)", LAME)
    return out
