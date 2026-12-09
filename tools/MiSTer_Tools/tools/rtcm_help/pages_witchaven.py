"""Witchaven's help pages: facts from the RTCM Knowledge Base, "Witchaven" by Corvin, Hank and ETTiNGRiNDER
(https://rtcmsite.neocities.org/knowledge-base/build-games/witchaven), in our own words; pictures from that page."""
IMAGES = "witchaven"
CREDIT = "RTCM: rtcmsite.neocities.org"

SHOTS = ["screenshots__wh_%03d.png" % i for i in (0, 1, 2, 3, 4, 5, 9, 10, 11, 12, 13, 14, 16, 17, 18, 19, 24, 28,
                                                  31, 32)] + \
        ["screenshots__witchaven-shot%s.jpg" % n for n in ("1", "8", "14")]


def sp(name):
    return "sprites__wh-%s" % name


def pages(img):
    out = []

    def title(p):
        p.paste(img("witchavenlogo__witch3.gif"), (30, p.y, 260, 88))
        p.y += 90
        p.para("A field guide to Witchaven: story, weapons, spells, potions, items, enemies, tips, cheats and "
               "screenshots.", gap=2)
        p.para("Facts and pictures: the RTCM Knowledge Base, Witchaven page by Corvin, Hank and ETTiNGRiNDER, "
               "rtcmsite.neocities.org. Thank you, RTCM!", "name")
    out.append(("WITCHAVEN HELP", title))

    def story(p):
        p.para("High Priest Midias led his priests beyond the Veil that keeps the Nether Reaches of Chaos out of "
               "the world. The witch Illwhyrin killed him, crossed over, woke the volcano on the isle of Char and "
               "dug the Witchaven into it, a stronghold to bring her minions through.")
        p.para("Grondoval, a warrior of Stazhia, is chosen by the shade of Lord VerKapheron to go where his "
               "brother went and never came back: down into Char, through the Witchaven, to destroy Illwhyrin "
               "and lift the curse.")
    out.append(("THE STORY", story))

    def weapons1(p):
        p.grid([(img(sp("fist.gif")), "1 Fists"), (img(sp("dagger.gif")), "2 Dagger"),
                (img(sp("ShortSword.gif")), "3 Short"), (img(sp("MStar.gif")), "4 M.Star"),
                (img(sp("BroadSword.gif")), "5 Broad")], cols=5, cell_h=76)
        p.para("Fists 1-5 damage. Dagger: slash 5-8, stab 10-15. Short Sword 5-10, breaks easily. Morning Star: "
               "wide swing, 10-20. Broad Sword: left swing 15-20, right 20-25.", gap=0)
    out.append(("WEAPONS 1-5", weapons1))

    def weapons2(p):
        p.grid([(img(sp("BattleAxe.gif")), "6 Axe"), (img(sp("bow.png")), "7 Bow"),
                (img(sp("PikeAxe.gif")), "8 Pike"), (img(sp("TwoHandSword.gif")), "9 2-Hand"),
                (img(sp("Halberd.gif")), "0 Halberd")], cols=5, cell_h=76)
        p.para("Battle Axe: tough, 15-25. Bow: long range, 15-30, needs arrows. Pike Axe 5-15; with more than "
               "one you can throw them. Two-Handed Sword: the hardest hitter, 20-30. Halberd: the longest reach, "
               "5-35.", gap=0)
    out.append(("WEAPONS 6-0", weapons2))

    def combat(p):
        p.para("Weapons wear out: after enough hits each dulls and breaks. The short sword is the flimsiest, the "
               "two-handed sword the toughest.", gap=2)
        p.para("Damage grows by 1 per experience level, and doubles with a strength potion or the Helmet. At "
               "higher levels you can fight with two weapons at once.", gap=2)
        p.para("Experience comes from kills and from some items you find.", gap=2)
        p.para("Arrows and thrown pike axes stick in walls at the angle they hit. You can climb on stuck arrows; "
               "pike axes can be pulled out again.", gap=0)
    out.append(("COMBAT", combat))

    def spells(p):
        p.grid([(img(sp("Scare.png")), "F1 Scare"), (img(sp("NightVision.png")), "F2 Night"),
                (img(sp("Freeze.png")), "F3 Freeze"), (img(sp("MagicArrow.png")), "F4 Arrow"),
                (img(sp("Fly.png")), "F5 Fly"), (img(sp("OpenDoors.png")), "F6 Doors"),
                (img(sp("FireBall.png")), "F7 Fire"), (img(sp("Nuke.png")), "F8 Nuke!")], cols=4, cell_h=50)
        p.para("Scrolls charge the spell book. Pick a spell (F1-F8), cast it with the ` key. Freeze makes foes "
               "brittle (not fire creatures); Magic Arrow fires 10 bolts; Nuke! needs level 5.", gap=0)
    out.append(("SPELLS", spells))

    def potions(p):
        p.grid([(img(sp("PotionBlue.png")), "Blue"), (img(sp("PotionGreen.png")), "Green"),
                (img(sp("PotionOrange.png")), "Orange"), (img(sp("PotionRed.png")), "Red"),
                (img(sp("PotionBrown.png")), "Brown")], cols=5, cell_h=50)
        p.para("Blue +25 health. Green: double damage for 30 s. Orange cures poison. Red: fire immunity 30 s. "
               "Brown: invisible 30 s (half the time seen when you attack).", gap=2)
        p.grid([(img(sp("RingAdamantine.png")), "Adamant."), (img(sp("RingOnyx.png")), "Onyx"),
                (img(sp("RingSapphire.png")), "Sapphire"), (img(sp("ScepterBlue.png")), "Blue"),
                (img(sp("SceptorYellow.png")), "Yellow")], cols=5, cell_h=40)
        p.para("Rings: plate-like, missile, fire protection. Scepters: walk on water / lava (that level).", gap=0)
    out.append(("POTIONS, RINGS, SCEPTERS", potions))

    def artifacts(p):
        p.rows([
            (img(sp("Ankh.png")), "Ankh / Crystal Staff", "+250 health / +250 health and 300 armor."),
            (img(sp("AmuletMist.png")), "Amulets", "Mist: invisible 1 min. Shadow: scare for 1 min."),
            (img(sp("Helmet.png")), "Helmet", "Faster double-damage blows for 30 s; 10 armor."),
            (img(sp("Horn.png")), "Horn", "For 1 min your damage dealt heals you."),
            (img(sp("skullhead.png")), "Glass Skull", "One more experience level."),
            (img(sp("Pentagram.png")), "Pentagram", "Needed before the exit lets you leave."),
        ], img_w=34, gap=0)
    out.append(("ARTIFACTS", artifacts))

    def armor(p):
        p.rows([
            (img(sp("ArmorLeather.png")), "Leather 50", "Half damage gets through; wears 4 a hit."),
            (img(sp("ArmorMetalChain.png")), "Chain Mail 100", "A quarter gets through; wears 2 a hit."),
            (img(sp("ArmorPlate.png")), "Plate 150", "A quarter; wears 1 a hit; deflects most."),
            (img(sp("Shield.png")), "Shield 50", "With a one-hand weapon; can bash (5-8)."),
            (img(sp("KeyGold.png")), "Keys", "Brass, Black, Ivory and Glass: each its door."),
            (img(sp("Chest.png")), "Chests, barrels", "Usually help; a chest may explode."),
        ], img_w=34, gap=0)
    out.append(("ARMOR, KEYS, CHESTS", armor))

    def enemies1(p):
        p.grid([(img(sp("rat.png")), "Rat"), (img(sp("spider.gif")), "Spider"),
                (img(sp("Skeleton.gif")), "Skeleton"), (img(sp("OgreBrown.png")), "Brn Ogre"),
                (img(sp("OgreRed.png")), "Red Ogre"), (img(sp("GoblinForest.png")), "Forest"),
                (img(sp("GoblinMountain.png")), "Mountain"), (img(sp("GoblinDesert.png")), "Desert")],
               cols=4, cell_h=58)
        p.para("Spiders poison. Brown ogres are the weakest, red the strongest. Goblin tribes (forest, mountain, "
               "desert, weakest to strongest) fight each other on sight.", gap=0)
    out.append(("ENEMIES", enemies1))

    def enemies2(p):
        p.grid([(img(sp("LavaFiend.gif")), "Lava Fiend"), (img(sp("MinoDrake.gif")), "Mino Drake"),
                (img(sp("GreyWitch.gif")), "Grey Witch"), (img(sp("SkeletalWitch.png")), "Skel. Witch"),
                (img(sp("Guardian.gif")), "Guardian"), (img(sp("Dragon.gif")), "Dragon"),
                (img(sp("BlueSpell.png")), "Wisp"), (img(sp("BlueUgly.png")), "Scary"),
                (img(sp("Midian.gif")), "Midian"), (img(sp("Illwhyrin.gif")), "Illwhyrin")],
               cols=5, cell_h=62)
        p.para("Wisps drain levels on touch. Midians guard Illwhyrin, who raises the dead and calls minions.",
               gap=0)
    out.append(("MORE ENEMIES", enemies2))

    def tips(p):
        p.para("Fly: cast the spell, Insert rises, Delete sinks, End cancels.", gap=2)
        p.para("Map: F follows you around it; with the map off, F moves you faster than running.", gap=2)
        p.para("Water and lava slow you down; there is no swimming under water.", gap=2)
        p.para("Four difficulties; on the hardest, monsters come back.", gap=2)
        p.para("Chains on walls open secret passages. Some floor spots are switches.", gap=2)
        p.para("MiSTer: the OSD's Cheats page has God, No Clipping, Give All and Next Level.", "name", gap=0)
    out.append(("TIPS", tips))

    def cheats(p):
        p.para("Press Backspace, type the word, press Enter:", "name", gap=1)
        p.para("WANGO  full health and armor, all keys, level 7\nSCOOTER  all weapons and spells\n"
               "MOMMY  9 of each potion\nRSVP, IDKFA, RAMBO  instant death!", gap=2)
        p.para("With IntraCorp's cheat patch:", "name", gap=1)
        p.para("DARKNESS  god mode\nGOTHMOG  teleport key\nSPINACH  200 health", gap=2)
        p.para("The demo: RSVP gives health, ammo, magic and potions.", "dim", gap=0)
    out.append(("CHEATS", cheats))

    def credits(p):
        p.para("Capstone Software, published 1995 by IntraCorp: the first Build game ever released, before "
               "TekWar.", gap=2)
        p.para("Lead programmer: Rafael Paiz. Additional programming: Les Bird, Joe Abbati. Music and sound: "
               "Joe Abbati. Original story and maps: Mike Pitts. Producer: James Wheeler. Creatures and art: "
               "Ernie Roque, Scott Nixon, Anibal Suarez, Gonzalo Montes de Oca and others. Cover: Ken Kelly.",
               gap=0)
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
