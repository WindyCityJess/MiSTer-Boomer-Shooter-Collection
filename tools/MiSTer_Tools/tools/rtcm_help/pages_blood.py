"""Blood's help pages (also shown for Cryptic Passage): facts from the RTCM Knowledge Base, "Blood" by Corvin
(https://rtcmsite.neocities.org/knowledge-base/build-games/blood), in our own words; pictures from that page."""
IMAGES = "blood"
CREDIT = "RTCM: rtcmsite.neocities.org"


def g(name):
    return "game-blood__%s" % name


def sp(name):
    return "game-blood__sprites__blood-%s" % name


def pages(img):
    out = []

    def title(p):
        p.paste(img(g("bloodlogo__blood-logo-type1.jpg")), (90, p.y, 140, 88))
        p.y += 91
        p.para("A field guide to Blood: story, weapons, items, enemies, bosses, cheats, Plasma Pak, Cryptic "
               "Passage and a screenshot.", gap=2)
        p.para("Facts and pictures: the RTCM Knowledge Base, Blood page by Corvin, rtcmsite.neocities.org. "
               "Thank you, RTCM!", "name")
    out.append(("BLOOD HELP", title))

    def story(p):
        p.para("Caleb gave everything to the Cabal, a secret cult that serves the dark god Tchernobog. His "
               "reward was empty promises, and a Beast inside him that grew with every life he took.")
        p.para("Now he wants blood for blood. Armed at first with nothing but an old pitchfork, he cuts a "
               "path through fortresses, castles, mines, mansions and estates to wipe out the Cabal and "
               "its god.")
        p.para("42 levels in all, and more in the Plasma Pak.", gap=0)
    out.append(("THE STORY", story))

    def weapons1(p):
        p.rows([
            (img(sp("pitchfork.gif")), "Pitchfork", "Saves ammo; good on Axe Zombies. Crouch to stab rats."),
            (img(sp("flaregun.gif")), "Flare Gun", "Flares stick in a foe, glow, then burst into flame; "
             "big ones need 3-4. Alt: a spray of flares. Out in water."),
            (img(sp("sawshotgun.gif")), "Sawed-Off", "Two shots per reload; knocks foes back. Alt: both "
             "barrels at once."),
            (img(sp("tommygun.gif")), "Tommy Gun", "Fast and accurate. Alt: a left-to-right sweep."),
        ], img_w=60, gap=3)
    out.append(("WEAPONS", weapons1))

    def weapons2(p):
        p.rows([
            (img(sp("dynamite.gif")), "Dynamite", "Hold Fire to throw farther, but not too long or it "
             "blows in your hand. Alt: a lit toss with a short fuse."),
            (img(sp("dynamiteprox.gif")), "Proximity", "Arms soon after it lands, then waits for a foe. "
             "Alt drops it at your feet: walk away fast."),
            (img(sp("dynamiteremote.gif")), "Remote", "Never goes off on impact. Alt drops bundles; stack "
             "a few, back off, detonate."),
        ], img_w=40, gap=3)
        p.para("One slot: press its key again to switch.", "name", gap=0)
    out.append(("DYNAMITE", weapons2))

    def weapons3(p):
        p.rows([
            (img(sp("aerosolcan.gif")), "Aerosol Can", "Can plus lighter: a short-range flamethrower, great "
             "on rats and spiders. Alt: a lit can that blows up."),
            (img(sp("napalmcannon.gif")), "Napalm", "A ball of burning napalm that explodes and sets foes "
             "alight. Alt: several balls at once."),
            (img(sp("teslagun.gif")), "Tesla Cannon", "Zaps foes with electric charges. Alt: charges up "
             "for one huge blast."),
        ], img_w=56, gap=3)
        p.para("Guns Akimbo doubles the flare gun, shotgun, Tommy gun, napalm and Tesla.", "name", gap=0)
    out.append(("MORE WEAPONS", weapons3))

    def weapons4(p):
        p.rows([
            (img(sp("vodoodoll.gif")), "Voodoo Doll", "Stab it to hurt a foe in sight nearby; miss and "
             "you take the hurt. Alt: 20 ammo for a big hit (Plasma Pak: all of it)."),
            (img(sp("lifeleech.gif")), "Life Leech", "Fires fireballs fed by trapped souls, then by your "
             "own health. Alt: set it down as a turret that guards you, or as a step to climb on."),
        ], img_w=40, gap=3)
    out.append(("MAGIC WEAPONS", weapons4))

    def inventory(p):
        p.para("Kept until you use them:", "name", gap=1)
        p.rows([
            (img(sp("doctorsbag.gif")), "Doctor's Bag (M)", "Heals up to 100; the rest stays in the bag."),
            (img(sp("scubagear.jpg")), "Diving Suit", "Turns on underwater; its air is short."),
            (img(sp("beastvision.gif")), "Beast Vision (B)", "Shows foes hiding in the dark."),
            (img(sp("jumpboots.gif")), "Jump Boots (J)", "Leap onto ledges and over pits."),
            (img(sp("crystalball.gif")), "Crystal Ball (C)", "Multiplayer: watch the others."),
        ], img_w=36, gap=1)
    out.append(("INVENTORY", inventory))

    def armor(p):
        p.grid([(img(sp("basicarmor.gif")), "Basic"), (img(sp("bodyarmor.gif")), "Body"),
                (img(sp("spiritarmor.gif")), "Spirit"), (img(sp("firearmor.gif")), "Fire"),
                (img(sp("superarmor.gif")), "Super")], cols=5, cell_h=56)
        p.para("Basic: 50 of each. Body: 100 against bullets and blows. Spirit: 100 against the Voodoo Doll "
               "and Life Leech. Fire: 100 against flames. Super: 200 of all three.", gap=3)
        p.para("Every armor works the moment you pick it up.", "name", gap=0)
    out.append(("ARMOR", armor))

    def powerups(p):
        p.grid([(img(sp("cloakinvis-anim.gif")), "Invisible"), (img(sp("reflectiveshots-anim.gif")), "Reflect"),
                (img(sp("invunrability.gif")), "Death Mask"), (img(sp("gunsakimbo.gif")), "Akimbo"),
                (img(sp("shroom.jpg")), "Shroom")], cols=5, cell_h=54)
        p.para("Cloak: unseen until you attack. Reflective Shots: bullets and thrown axes bounce back (not "
               "fire, blasts or Tesla). Death Mask: no harm at all for a while, with no warning when it "
               "ends. Guns Akimbo: a second gun, double ammo use. Shroom: makes you delirious.", gap=0)
    out.append(("POWER-UPS", powerups))

    def health(p):
        p.rows([
            (img(sp("lifeessance.gif")), "Life Essence", "A heart dropped by the dead: +20, up to 100."),
            (img(sp("medicinepouch.gif")), "Medicine Pouch", "+50, up to 100 (user maps)."),
            (img(sp("lifeseed-anim.gif")), "Life Seed", "+100, up to 200."),
        ], img_w=44, gap=3)
        p.para("The Shadow Cloak was never finished; it does nothing useful.", "dim", gap=0)
    out.append(("HEALTH", health))

    def creatures(p):
        p.grid([(img(sp("bat.gif")), "Bat"), (img(sp("rat.gif")), "Rat"), (img(sp("spider.gif")), "Spider"),
                (img(sp("eel.gif")), "Bone Eel"), (img(sp("hellhand.gif")), "Hell Hand"),
                (img(sp("hellhound.gif")), "Hell Hound"), (img(sp("gillbeast.gif")), "Gill Beast"),
                (img(sp("gargoyle.gif")), "Gargoyle")], cols=4, cell_h=50)
        p.para("Rats bite hard but can't climb a step. Spider bites poison your view. Clear the eels before "
               "you swim. A Hell Hand chokes you: tap Use to shake it off. Hell Hounds breathe fire; "
               "dynamite them round corners.", gap=0)
    out.append(("CREATURES", creatures))

    def cabal(p):
        p.grid([(img(sp("axezombie2.gif")), "Axe Zombie"), (img(sp("butcherzombie.gif")), "Butcher"),
                (img(sp("cultist.gif")), "Cultist"), (img(sp("fanatic.gif")), "Fanatic"),
                (img(sp("zealots.jpg")), "Zealot"), (img(sp("acolyte.jpg")), "Acolyte"),
                (img(sp("priest.jpg")), "Priest"), (img(sp("beast.jpg")), "Beast")], cols=4, cell_h=50)
        p.para("Cultists: shotguns, dynamite. Fanatics: Tommy guns. Zealots: Tesla, shock-proof robes. "
               "Acolytes throw dynamite. Butchers spit and throw cleavers, never up or down. A beaten Priest "
               "becomes the Beast: stay clear of its stomp.", gap=0)
    out.append(("THE CABAL", cabal))

    def others(p):
        p.grid([(img(sp("phantasm.gif")), "Phantasm"), (img(sp("stonegargoyle.gif")), "Stone Garg"),
                (img(sp("chrysalidpod.gif")), "Pod"), (img(sp("chrysalidpod-fire.gif")), "Fire Pod"),
                (img(sp("caleb-little.gif")), "Lil' Caleb"), (img(sp("civilian.gif")), "Civilian"),
                (img(sp("mime.jpg")), "Mime")], cols=4, cell_h=50)
        p.para("Phantasms can't be hurt while unseen. Stone gargoyles wake from statues. Pods spit acid or "
               "lava. Mirror shards become Lil' Calebs. Civilians and harmless mimes: your choice (a mime "
               "is a handy step).", gap=0)
    out.append(("MORE ENEMIES", others))

    def bosses(p):
        p.grid([(img(sp("gargoyle-big.gif")), "Cheogh"), (img(sp("spider2.gif")), "Shial"),
                (img(sp("cerberus.gif")), "Cerberus"), (img(sp("tchernobog3.gif")), "Tchernobog")],
               cols=4, cell_h=70)
        p.para("Cheogh: a giant gargoyle with eye beams and claws. Shial: queen spider, sends a dozen "
               "spiders at once. Cerberus: four times a Hell Hound, spews napalm yet burns from it. "
               "Tchernobog: use napalm or the Tesla Cannon.", gap=0)
    out.append(("BOSSES", bosses))

    def cheats1(p):
        p.para("Press T, type the code, press Enter (v1.21):", "name", gap=1)
        p.para("mpkfa  god mode        voorhees  god for a while\nnocapinmyass  god     capinmyass  god off\n"
               "lara croft, hongkong  weapons, endless ammo\nidaho  all weapons, full ammo\n"
               "bunz  weapons, ammo and Guns Akimbo\nmontana  weapons and items   tequila  akimbo\n"
               "griswold  all armor 200    keymaster  keys\nsatchel  all items    funky shoes  jump boots\n"
               "spork  200 health   cousteau  scuba, 200 health",
               gap=1)
        p.para("MiSTer: the OSD's Cheats page has God Mode, No Clipping, Show Full Map, No Monsters, Give "
               "Everything, Give Weapons, Give Keys and Next Level.", "name", gap=0)
    out.append(("CHEATS", cheats1))

    def cheats2(p):
        p.para("eva galli  no clipping     goonies  full map\nonering  invisible\ncalgon # #, mario # #  go to episode #, level #\n"
               "spielberg # #  warp and record a demo\nrate  frame rate and position\n"
               "kevorkian, edmark  suicide\nmcgee  set yourself on fire\nkrueger  on fire, 200 health\n"
               "jojo  delirious      sterno  blind for a while", gap=3)
        p.para("Put spaces between the warp numbers. Spork and cousteau also bring you back from death. "
               "God mode carries into the next level; endless ammo has to be typed again.", gap=0)
    out.append(("MORE CHEATS", cheats2))

    def secrets(p):
        p.para("Alt Fire is its own key: put it on the right mouse button.", gap=2)
        p.para("Many pickups, headstones and barrels are voxels; at the end of E1L4, Dark Carnival, look high "
               "above the exit switch for a voxel cross.", gap=2)
        p.para("Burning bodies can't set you alight.", gap=2)
        p.para("The Beast was first meant to be Caleb's own mutation; it was saved for the Plasma Pak.", gap=2)
        p.para("The Plasma Pak's Monolith office Bloodbath hides a delirium shroom in the men's room.", gap=0)
    out.append(("DID YOU KNOW?", secrets))

    def episodes(p):
        p.para("1  The Way of All Flesh\n2  Even Death May Die\n3  Farewell to Arms\n4  Dead Reckoning\n"
               "5  Post Mortem (Plasma Pak)", "name", gap=3)
        p.para("Begun by QStudios for 3D Realms, finished by Monolith and published by GT. One Unit Whole "
               "Blood (v1.21) bundles Blood, the Plasma Pak and Cryptic Passage.", gap=0)
    out.append(("EPISODES", episodes))

    def plasma(p):
        p.paste(img(g("bpp.png")), (90, p.y, 140, 52))
        p.y += 55
        p.para("Monolith's own add-on: 11 new single-player levels and 2 Bloodbath maps, castles, a ruined "
               "temple, aqueducts and the Chosen's training ground.", gap=2)
        p.para("New foes include Zealots, Lil' Calebs, Fire Pods and the Beast; new weapon modes include "
               "guardian Life Leeches and dual-voltage Tesla.", gap=0)
    out.append(("PLASMA PAK", plasma))

    def cryptic(p):
        p.paste(img(g("cp.png")), (90, p.y, 140, 52))
        p.y += 55
        p.para("Sunstorm's add-on (WizardWorks, 1997). Dark gods steal a scroll that could tip the balance "
               "of the Otherworld, and Caleb goes to Transylvania to take it back.", gap=2)
        p.para("9 levels plus the secret Boggy Creek: boat docks, opera house, library, monastery, "
               "steamboat, mountain pass, mine, graveyard and castle; 4 Bloodbath maps.", gap=0)
    out.append(("CRYPTIC PASSAGE", cryptic))

    def credits(p):
        p.para("Monolith Productions, published by GT Interactive.", "name", gap=2)
        p.para("Design and lead programming: Nick Newhard. Project manager: Matt Saettler. Programming: "
               "Daniel Leeks, Peter Freese, Matt Saettler. Lead artist: Kevin Kilstrom. Levels: James Wilson "
               "III, Craig Hubbard. Sound engine: Peter Freese, Jim Dose. Music: Daniel Bernstein, Guy "
               "Whitmore. Voices: Stephan Weyte (Caleb), Jason Hall (The Voice). Cutscenes written by Craig "
               "Hubbard and James Wilson III. Build engine: Ken Silverman.", gap=0)
    out.append(("CREDITS", credits))

    def shot(p):
        p.paste(img(g("screenshots__blood-shot.gif")), (6, p.y, 308, 170))
        p.y += 170
    out.append(("SCREENSHOT", shot))
    return out
