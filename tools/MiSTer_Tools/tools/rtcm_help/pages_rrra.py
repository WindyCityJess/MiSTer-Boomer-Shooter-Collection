"""Redneck Rampage Rides Again's help pages: facts from the RTCM Knowledge Base, "Redneck Rampage Rides Again"
by Corvin and Hank (https://rtcmsite.neocities.org/knowledge-base/build-games/redneck-rampage-ra), in our own
words; pictures from that page."""
IMAGES = "redneck-rampage-ra"
CREDIT = "RTCM: rtcmsite.neocities.org"

SHOTS = ["game-redneckrampagera__screenshots__%s" % f for f in (
    "redneck-shot4-rideagain.jpg", "E1L1A-0.jpg", "E1L1B-0.jpg", "ra_001.png", "E1L2A-0.jpg", "E1L2B-0.jpg",
    "E1L2C-0.jpg", "ra_003.png", "E1L2D-0.jpg", "ra_002.png", "E1L3B-0.jpg", "E2L1B-0.jpg", "RDNK0001.jpg",
    "RDNK0002.jpg", "RDNK0003.jpg", "RDNK0004.jpg", "RDNK0007.jpg", "RDNK0013.jpg", "RDNK0015.jpg",
    "RDNK0019.jpg")]


def a(name):          # sprites shared with the first game
    return "game-redneckrampage__sprites__%s" % name


def b(name):          # Rides Again's own
    return "game-redneckrampagera__sprites__%s" % name


def pages(img):
    out = []

    def title(p):
        p.paste(img("game-redneckrampagera__logos__redneck-rideagain-logo2.jpg"), (80, p.y, 160, 94))
        p.y += 96
        p.para("A field guide to Redneck Rampage Rides Again: story, tips, weapons, rides, items, critters, "
               "aliens, kinfolk, cheats and screenshots.", gap=2)
        p.para("Facts and pictures: the RTCM Knowledge Base, Redneck Rampage Rides Again page by Corvin and "
               "Hank, rtcmsite.neocities.org. Thank you, RTCM!", "name")
    out.append(("REDNECK RAMPAGE RIDES AGAIN HELP", title))

    def story(p):
        p.paste(img(a("Leo01.png")), (W - 50, p.y, 44, 92))
        p.paste(img(a("Bubba01.png")), (W - 98, p.y, 48, 92))
        w = 216
        p.para("Leonard and Bubba crash-landed that alien saucer and woke up in the middle of the desert, a long "
               "way from Hickston, with a gang of aliens on their tail.", width=w)
        p.para("The road home runs through jackalope farms, DisGraceland, a riverboat, a brothel and hell "
               "itself, so they had better find a hog or a swamp buggy.", width=w)
        p.para("A standalone sequel by Xatrix (Interplay, 1998): 14 new levels, 7 more made for the Pissing "
               "Contest, up to six players on a LAN, and music by Mojo Nixon.", gap=0)
    out.append(("THE STORY", story))

    def tips(p):
        p.para("Drink to heal, eat to sober up. Keep both the alcohol and gut meters in the green: a little "
               "buzzed and a little fed, you hit harder and take less damage. Too drunk and you can't walk "
               "straight; too full and the aliens hear you coming.", gap=2)
        p.para("End a level by finding Bubba (he hollers and waves) and tapping him with the crowbar. Kill him "
               "and you start over. Not every level needs him.", gap=2)
        p.para("Some shelves push aside to hidden rooms. Dynamite the silo's bullseye to get in. Walk into "
               "ladders and press up or down. Orange cactus makes you trip; tornadoes toss you; mud slows you.",
               gap=0)
    out.append(("HOW TO SURVIVE", tips))

    def weapons1(p):
        p.grid([(img(a("redneck-crowsm.gif")), "1 Crowbar"), (img(a("redneck-pistolsm.gif")), "2 Pistol"),
                (img(a("Shotgun01.png")), "3 Scatter"), (img(a("redneck-ak47.gif")), "4 Rifle"),
                (img(a("DynamiteStick01.png")), "5 Dynamite")], cols=5, cell_h=50)
        p.para("Crowbar: never runs out.", gap=2)
        p.para(".454 Casull pistol (198): hits hard, accurate at range.", gap=2)
        p.para("Scatter Gun (50 shells): tap for one barrel, hold for both.", gap=2)
        p.para("Ranch Rifle (200): souped up to full auto. Fire in bursts or the muzzle climbs.", gap=2)
        p.para("Dynamite (30): light, throw, run. A box of it explodes if shot.", gap=0)
    out.append(("WEAPONS 1-5", weapons1))

    def weapons2(p):
        p.grid([(img(a("redneck-crosssm.gif")), "Crossbow"), (img(a("Ripsaw01.png")), "Rip Saw"),
                (img(a("AlienArmGun01.png")), "Arm Gun"), (img(a("PowderKeg01.png")), "Power Keg"),
                (img(a("BowlingBall00.png")), "Bowling"), (img(a("AlienBraGun01.png")), "Bra Gun"),
                (img(a("DynamiteTrigger01.png")), "Detonator"), (img(b("cutter-0.png")), "Sling Blade")],
               cols=4, cell_h=46)
        p.para("Crossbow: long range, uses dynamite (30). Rip Saw: chainsaw, or 30 thrown blades that bounce. "
               "Arm Gun: 99 bolts. Power Keg (1): shoot it from afar. Bowling Ball: harmless, try it on "
               "chickens. Bra Gun: 200 rounds, for crowds.", gap=0)
    out.append(("MORE WEAPONS", weapons2))

    def rides(p):
        p.grid([(img(b("swbuggy.gif")), "Swamp Buggy"), (img(b("Bike-0.png")), "Motorcycle"),
                (img(b("Mortar-0.png")), "Mortar ammo"), (img(b("BikeAmmo01.png")), "Bike ammo")],
               cols=4, cell_h=62)
        p.para("New in Rides Again: ride a swamp buggy that lobs mortar shells or a hog with mounted machine "
               "guns, and run folks over while you're at it.", gap=2)
        p.para("The Sling Blade is lying at the start of a level. The chicken crossbow fires "
               "dynamite-stuffed chickens.", gap=0)
    out.append(("RIDES (RIDES AGAIN ONLY)", rides))

    def ammo(p):
        p.grid([(img(a("AmmoPistol01.png")), "Pistol"), (img(a("AmmoRifle01.png")), "Shells"),
                (img(a("AmmoMG01.png")), "Rifle"), (img(a("AmmoSaw01.png")), "Saw blades"),
                (img(a("TietAmmo-0.png")), "Bra Gun"), (img(a("AlienBlasterAmmo-0.png")), "Arm Gun"),
                (img(b("chickcrosbowammo.png")), "Chickens"), (img(a("KeyB01.png")), "Key")],
               cols=4, cell_h=48)
        p.para("Careful: shooting a chicken-arrow pickup blows it up. The three skeleton keys look alike but "
               "each opens something different.", gap=0)
    out.append(("AMMO AND KEYS", ammo))

    def items(p):
        p.grid([(img(a("Cowpie01.png")), "Cow Pie"), (img(a("Porkrinds01.png")), "Pork Rinds"),
                (img(a("GooGooCluster-0.png")), "Goo Goo"), (img(a("Whisky01.png")), "Whiskey"),
                (img(a("Sixpack01.png")), "Beer"), (img(a("Moonshine01.png")), "Moonshine"),
                (img(a("Hipwaders01.png")), "Hip Waders"), (img(a("Weldingmask01.png")), "Snorkel")],
               cols=4, cell_h=52)
        p.para("Cow pie, whiskey, beer and moonshine go in your pack (whiskey: W). Goo Goo Cluster heals the "
               "most. Moonshine: faster, harder punches. Waders guard against bad floors and mud; the hose "
               "snorkel is your air. Both work by themselves.", gap=0)
    out.append(("FOOD, DRINK AND GEAR", items))

    def animals(p):
        p.grid([(img(a("redneck-mosquito.gif")), "Mosquito"), (img(a("redneck-chicken.gif")), "Chicken"),
                (img(a("redneck-cow.gif")), "Cow"), (img(a("redneck-dog.gif")), "Dog"),
                (img(a("redneck-pig.gif")), "Pig"), (img(b("jackrite.gif")), "Jackalope")], cols=3, cell_h=56)
        p.para("Skeeters big enough to drain a steer. Chickens get underfoot. Cows soak up lead and make good "
               "cover. Farm dogs bite hard. Pigs bite too. Jackalopes are new to Rides Again.", gap=0)
    out.append(("CRITTERS", animals))

    def aliens(p):
        p.grid([(img(a("redneck-turd.gif")), "Turd Minion"), (img(a("redneck-guard.gif")), "Hulk Guard"),
                (img(a("Assface01.png")), "Ass Face"), (img(a("redneck-vixen.gif")), "Vixen"),
                (img(b("TurdGreen-0.png")), "Swamp Minion"), (img(b("TurdRed-0.png")), "Lava Minion"),
                (img(b("FlySaucerTurd-0.png")), "Saucer")], cols=4, cell_h=50)
        p.para("Turd minions throw turds, then rush you and blow up. Hulk guards fire blasts and spikes; "
               "blow them to bits or they recharge. Vixens: twin machine guns. New: swamp minions throw "
               "frogs, lava minions burning turds.", gap=0)
    out.append(("ALIENS", aliens))

    def folk(p):
        p.grid([(img(a("redneck-oldcoot.gif")), "Old Coot"), (img(a("redneck-billyray.gif")), "Billy R."),
                (img(a("redneck-sheriff.gif")), "Sheriff"), (img(b("OldCootGreen-0.png")), "Groovy"),
                (img(b("Daisy-0.png")), "Daisy"), (img(b("FrankDoyle-0.png")), "Frank")],
               cols=6, cell_h=80)
        p.para("Alien clones of your kin. The Skinny Old Coot keeps coming back. Billy Ray Jeter is huge and "
               "thick-skulled. Sheriff Hobbes is mean. New: the Groovy Old Coot (pistol), cheerleader Daisy "
               "Mae (kicks, fiery baton), biker Frank Doyle (two pistols).", gap=0)
    out.append(("COUNTRY FOLK", folk))

    def cheats(p):
        p.para("Type these while playing (pause if you like):", "name", gap=1)
        p.para("\n".join("%-25s%s" % r for r in (
            ("rdjoseph  motorcycle", "rdarijit  boat"), ("rdmikael  all items", "rddonut  boat"),
            ("rdmrbill  more damage", "rdwholeslagle  sober"), ("rdtony  shrink enemies", "rdvan  grow enemies"),
            ("rdgary  become a chicken", "rdkfc  chicken mode"), ("rdaaron  mushroom mode", "rdgreg  boat rocking"),
            ("rdrhett  kills you", "rdnocheat  cheats off"), ("rdnoah  lower weapon", "(alt. debug info)"))),
               gap=2)
        p.para("MiSTer: the OSD's Cheats page has God Mode, No Clipping, Show Full Map, Give Everything, Give "
               "Weapons, Give Keys and Next Level.", "name", gap=0)
    out.append(("CHEATS", cheats))

    def credits1(p):
        p.para("Xatrix Entertainment, published by Interplay in 1998; on the Build engine (3D Realms license) "
               "by Ken Silverman.", gap=2)
        p.para("Concept, design and direction: Drew Markham. Art direction: Corky Lehmkuhl. Producer: Greg "
               "Goodrich. Programming: Joseph Aurili; original game: Rafael Paiz. Levels: Rhett Baldwin, Aaron "
               "Barber. CG and animation: Barry Dempsey, Jason Hoover, Amit Doron. Sound: Gary Bradfield. "
               "Interplay producer: Bill Dugan.", gap=0)
    out.append(("CREDITS", credits1))

    def credits2(p):
        p.para("Voices: Burton Gilliam (Leonard), Tara Charendoff (Daisy Mae), Mojo Nixon (Sheriff Hobbes), "
               "Peggy Jo Jacobs (Alien Vixen), Drew Markham (Bubba, Billy Ray, the Coot, the Turd Minion, "
               "Frank Doyle).", gap=2)
        p.para("Music: Mojo Nixon wrote and sang \"Redneck Rampage\" and \"Cybersex\"; John Schlocker and "
               "Howard Yearwood pick the traditional banjo and guitar tunes; \"Disgraceland\" is by Tiny D & "
               "The Sofa Kings.", gap=0)
    out.append(("VOICES AND MUSIC", credits2))

    for n in range(0, len(SHOTS), 4):
        group = SHOTS[n:n + 4]

        def shots(p, group=group):
            for i, f in enumerate(group):
                x, y = 6 + (i % 2) * 156, p.y + (i // 2) * 85
                p.paste(img(f), (x, y, 152, 83))
            p.y += 170
        out.append(("SCREENSHOTS %d-%d" % (n + 1, n + len(group)), shots))
    return out


W = 320
