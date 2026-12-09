"""PowerSlave's (Exhumed's) help pages: facts from the RTCM Knowledge Base, "Powerslave" by Corvin, Hank and
-=CHE@TER=- (https://rtcmsite.neocities.org/knowledge-base/build-games/powerslave), in our own words; pictures
from that page."""
IMAGES = "powerslave"
CREDIT = "RTCM: rtcmsite.neocities.org"

SHOTS = ["game-powerslave__screenshots__powerslave-shot%d.%s" % (n, e)
         for n, e in ((1, "gif"), (2, "gif"), (3, "gif"), (4, "jpg"))] + \
        ["game-powerslave__screenshots__exhumed-shot1.jpg"] + \
        ["game-powerslave__screenshots__ps_%03d.png" % i for i in (1, 3, 5, 6, 7, 8, 9)]


def sp(name):
    return "game-powerslave__sprites__%s" % name


def pages(img):
    out = []

    def title(p):
        p.paste(img("game-powerslave__screenshots__powerslave-open.gif"), (90, p.y, 140, 88))
        p.y += 91
        p.para("A field guide to PowerSlave (Exhumed in Europe): story, weapons, items, magic, enemies, "
               "cheats, tips and screenshots.", gap=2)
        p.para("Facts and pictures: the RTCM Knowledge Base, Powerslave page by Corvin, Hank and "
               "-=CHE@TER=-, rtcmsite.neocities.org. Thank you, RTCM!", "name")
    out.append(("POWERSLAVE HELP", title))

    def story(p):
        p.para("Something alien and ancient has sealed off Karnak, the old Egyptian city, and no army has "
               "broken through. Its weapons are like nothing on Earth.")
        p.para("You are a special-forces operative, dropped in to learn who the enemy is and destroy it. The "
               "spirit of King Ramses guides you; the rest is up to you.")
        p.para("21 single-player levels through the city and Ramses' tomb, plus 12 deathmatch maps.", gap=0)
    out.append(("THE STORY", story))

    def weapons1(p):
        p.rows([
            (img(sp("Knife01.png")), "1 Machete", "Your starting blade."),
            (img(sp("Pistol01.png")), "2 .357 Magnum", "Hits hard, fires slowly."),
            (img(sp("MGun01.png")), "3 M-60", "Heavy damage; fire in bursts to save ammo."),
            (img(sp("Grenades01.png")), "4 Grenade", "Fire pulls the pin; hold longer to throw "
             "farther. Bounces off walls and ceilings."),
        ], img_w=64, gap=3)
    out.append(("WEAPONS 1-4", weapons1))

    def weapons2(p):
        p.rows([
            (img(sp("FlameGun01.png")), "5 Flame Thrower", "Short range, thirsty; aim side to side yourself. "
             "Don't burn yourself."),
            (img(sp("Staff02.png")), "6 Cobra Staff", "Long range, kills most in one hit. Needs a clear "
             "line: it blows up on walls and steps, and may turn on you."),
            (img(sp("RaGauntlet01.png")), "7 Eye of Ra", "Calls a storm cloud that strikes the target "
             "with lightning while you hold Fire and keep it locked on."),
        ], img_w=64, gap=2)
        p.para("Turned into a mummy? You get the Mummy Staff.", "name", gap=0)
    out.append(("WEAPONS 5-7", weapons2))

    def ammo(p):
        p.grid([(img(sp("SpeedLoader01.png")), ".357"), (img(sp("M_GunAmmo01.png")), "M-60 belt"),
                (img(sp("GrenadePickUp01.png")), "Grenade"), (img(sp("Fuel01.png")), "Fuel"),
                (img(sp("Cobra01.png")), "Cobra"), (img(sp("Ra01.png")), "Energy"),
                (img(sp("MagicSphere01.png")), "Sphere")], cols=4, cell_h=56)
        p.para("Speed loaders feed the Magnum, belts the M-60, canisters the flame thrower, golden cobras the "
               "staff. Raw energy and the spheres that float over the dead feed the Eye of Ra and magic.",
               gap=0)
    out.append(("AMMO", ammo))

    def items(p):
        p.grid([(img(sp("BerryTwig01.png")), "Berries"), (img(sp("BloodBowl01.png")), "Blood"),
                (img(sp("MagicPotion01.png")), "Magic"), (img(sp("CobraBowl01.png")), "Venom"),
                (img(sp("BubbleNest01.png")), "Air"), (img(sp("Map01.png")), "Map")], cols=6, cell_h=56)
        p.para("Berry twig: +5% health. Blood bowl: +20%. Purple chalice: magic. Green chalice of cobra venom: "
               "-20% health! Bubble nest: air when you're drowning. Map: shows the whole level.", gap=0)
    out.append(("PICKUPS", items))

    def keys(p):
        p.grid([(img(sp("PowerKey01.gif")), "Power"), (img(sp("TimeKey01.gif")), "Time"),
                (img(sp("WarKey01.gif")), "War"), (img(sp("EarthKey01.gif")), "Earth")], cols=4, cell_h=54)
        p.para("Golden keys open the doors marked with the same sign.", gap=3)
        p.rows([
            (img(sp("CheckPoint01.png")), "Scarab", "Checkpoint while the game runs; costs an extra life."),
            (img(sp("ExtraLife01.png")), "Extra Life", "You start with 3. Space to rise again."),
        ], img_w=30, gap=0)
    out.append(("KEYS AND LIVES", keys))

    def levelend(p):
        p.rows([
            (img(sp("LevelEnd01.png")), "Golden Sarcophagus", "Ends the level and saves it as done."),
        ], img_w=40, row_h=48, gap=4)
        p.para("Saving: a saved game keeps finished levels only. Load one and you start the level you were "
               "on from its beginning.", gap=2)
        p.para("Lose every life and the level starts over.", gap=2)
        p.para("There is no difficulty setting: each level is simply harder than the last.", gap=0)
    out.append(("LEVELS AND SAVES", levelend))

    def magic(p):
        p.grid([(img(sp("FullLife01.png")), "Heart"), (img(sp("UnseenEye01.png")), "Eye"),
                (img(sp("invincibiliy01.png")), "Amulet"), (img(sp("SoberMask01.png")), "Mask"),
                (img(sp("ExtraHand01.png")), "Hand"), (img(sp("Torch01.png")), "Torch")],
               cols=6, cell_h=48)
        p.para("[ ] picks one, Enter uses it; with enough magic, use several at once.", "name", gap=2)
        p.para("Still-beating heart: full health once (you can hear it). Unseen Eye: invisible. Scarab "
               "Amulet: no harm, even from lava. Sobek Mask: breathe underwater. Severed slave hand: double "
               "damage, weapons glow red. Torch: light.", gap=0)
    out.append(("MAGIC ITEMS", magic))

    def foes1(p):
        p.grid([(img(sp("Rat01.png")), "Rat"), (img(sp("Terrainian01.png")), "Terrainian"),
                (img(sp("GiantPirhana01.png")), "Piranha"), (img(sp("Anubis01.png")), "Anubis"),
                (img(sp("Ammit01.png")), "Am-mit"), (img(sp("OmenWaspA01.png")), "Omen Wasp"),
                (img(sp("Mummy01.png")), "Mummy"), (img(sp("Bastet01.png")), "Bastet")], cols=4, cell_h=50)
        p.para("Rats steal your auto-aim. Terrainian spiders walk on ceilings; step on them. Anubis zombies "
               "throw spheres. Hit Am-mit from below. A red skull from a mummy turns you into one. Bastet "
               "is fast and teleports.", gap=0)
    out.append(("ENEMIES", foes1))

    def foes2(p):
        p.grid([(img(sp("Magnantis01.png")), "Magmantis"), (img(sp("kilmat01.png")), "Sentry"),
                (img(sp("Set01.png")), "Set"), (img(sp("Selkis01.png")), "Selkis"),
                (img(sp("Kilmaatikahn01.png")), "Queen")], cols=5, cell_h=74)
        p.para("Magmantis rises from lava with fireballs. Kilmaat Sentries hunt with laser pistols. Set, the "
               "ape god, smashes and shoots skeletons from his eye. Selkis leaves spiders when she dies. "
               "Kilmaatikahn, the Kilmaat Queen, is the last boss.", gap=0)
    out.append(("BOSSES AND ALIENS", foes2))

    def cheats1(p):
        p.para("Cheat codes:", "name", gap=1)
        p.para("lobodeity  god mode     lobocop  weapons, ammo\nloboswag  all items     lobopick  all keys\n"
               "lobokey  unlock all keys\nlobosphere  whole map\nloboslip  no clipping (but no jumping)\n"
               "lobosnake  ride a cobra-staff missile\nloboxy  position and frame rate\n"
               "kimberly  a love note", gap=1)
        p.para("LAlt+C: third-person view. LAlt+V: version.", gap=2)
        p.para("MiSTer: the OSD's Cheats page has God Mode, Slip Mode, Give Items, Give Weapons, Give Keys "
               "and Show Full Map.", "name", gap=0)
    out.append(("CHEATS", cheats1))

    def cheats2(p):
        p.para("holly opens a command line (blank line closes it):", "name", gap=1)
        p.para("goto x,y  teleport      level #  go to level\nexit  finish the level\n"
               "doors  open every door, trip every trap\ncreature #  summon at your feet:", gap=1)
        p.para("0 Anubis  1 Terrainian  2 Mummy  3 Piranha\n4 Bastet  5 Magmantis  6 Am-mit  7 Set\n"
               "8 Kilmaatikhan  9, 10 Kilmaat Sentry\n11 Omen Wasp  12 Selkis  13 Rat", "dim", gap=0)
    out.append(("MORE CHEATS", cheats2))

    def tips(p):
        p.para("Tab: map (- and = zoom). F11: brightness 1-5. F7/F8: mouse speed.", gap=2)
        p.para("Auto-aim, no crosshair. Hold a key to look with the mouse.", gap=2)
        p.para("Enemies predict where you'll be, and fight each other if hit by mistake.", gap=2)
        p.para("Push blocks to reach high places; watch for traps and tricky jumps.", gap=2)
        p.para("Stacked sectors put rooms above rooms within one level.", gap=0)
    out.append(("TIPS", tips))

    def history(p):
        p.para("Begun under 3D Realms as Ruins: Return of the Gods, finished for Playmates Interactive "
               "(PIE). Lobotomy named it PowerSlave in the US and Exhumed in Europe.", gap=2)
        p.para("The PC game came first; the console versions use a different engine.", gap=2)
        p.para("RTCM recommends Exhumed's data: it is months newer (Mar 19 1997 against Dec 04 1996).", gap=0)
    out.append(("HISTORY", history))

    def credits(p):
        p.para("Lobotomy Software, published by Playmates Interactive.", "name", gap=2)
        p.para("Executive producers: Brian McNeely, Paul Lange. Concept: Paul Lange. Design: Brian McNeely. "
               "Programming: Kurt Pfeifer, John Yuill. Levels: Paul Knutzen. Monsters and weapons: John Van "
               "Deusen. Music and sound: Scott Branston. Build engine: Ken Silverman.", gap=0)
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
