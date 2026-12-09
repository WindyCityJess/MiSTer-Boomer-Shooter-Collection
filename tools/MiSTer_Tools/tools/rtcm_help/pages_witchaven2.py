"""Witchaven II's help pages: facts from the RTCM Knowledge Base, "Witchaven II" by Corvin, Hank and ETTiNGRiNDER
(https://rtcmsite.neocities.org/knowledge-base/build-games/witchaven2), in our own words; pictures from that page."""
IMAGES = "witchaven2"
CREDIT = "RTCM: rtcmsite.neocities.org"

SHOTS = ["screenshots__wh2_%03d.png" % i for i in range(9)] + \
        ["screenshots__witchaven2-shot%sa.jpg" % n for n in ("1", "3", "4", "5", "6")]


def a(name):          # the sprites shared with the first game
    return "sprites__wh2-%s" % name


def b(name):          # Witchaven II's own
    return "sprites__WH2%s.png" % name


def pages(img):
    out = []

    def title(p):
        p.paste(img("witchaven2-banner.gif"), (90, p.y, 140, 88))
        p.y += 90
        p.para("A field guide to Witchaven II: Blood Vengeance: story, weapons, enchantments, spells, items, "
               "enemies, cheats and screenshots.", gap=2)
        p.para("Facts and pictures: the RTCM Knowledge Base, Witchaven II page by Corvin, Hank and "
               "ETTiNGRiNDER, rtcmsite.neocities.org. Thank you, RTCM!", "name")
    out.append(("WITCHAVEN II HELP", title))

    def story(p):
        p.para("Illwhyrin is dead and Char is buried in lava. Grondoval comes home to Stazhia, to a feast in his "
               "honor and the favor of Princess Elizabeth, and wakes the next morning to an empty town.")
        p.para("The golden dragon Ikethsti tells him why: Cirae-Argoth, Illwhyrin's sister and one of the "
               "mightiest witches of the Nether Reaches, has taken his people to avenge her. The dragon burns "
               "the village and flies off.")
        p.para("Fifteen maze-like levels later waits the witch, and the Horned Skull that holds her power.", gap=0)
    out.append(("THE STORY", story))

    def weapons1(p):
        p.grid([(img(a("fist.gif")), "1 Fists"), (img(a("dagger.gif")), "2 Dagger"),
                (img(a("ShortSword.gif")), "3 Short"), (img(a("MStar.gif")), "4 M.Star"),
                (img(a("BroadSword.gif")), "5 Broad")], cols=5, cell_h=76)
        p.para("Fists 1-5. Dagger: slash or stab. Short Sword: more than the dagger, breaks easily. Morning "
               "Star: wide swing. Broad Sword: left swing hits harder than right.", gap=0)
    out.append(("WEAPONS 1-5", weapons1))

    def weapons2(p):
        p.grid([(img(a("BattleAxe.gif")), "6 Axe"), (img(a("bow.png")), "7 Bow"),
                (img(a("PikeAxe.gif")), "8 Pike"), (img("sprites__wh2HandSword04.png"), "9 2-Hand"),
                (img(a("Halberd.gif")), "0 Halberd")], cols=5, cell_h=76)
        p.para("Battle Axe: tough and slow. Bow: long range, never wears out. Pike Axe: throw spares and pick "
               "them up. Two-Handed Sword 20-30. Halberd: longest reach, 5-35.", gap=0)
    out.append(("WEAPONS 6-0", weapons2))

    def enchanted(p):
        p.grid([(img(b("Wells04")), "Well"), (img(b("ShortSwordEnch03")), "Short"),
                (img(b("MStarEnch02")), "M.Star"), (img(b("BAxeEnch03")), "Axe"),
                (img(b("BowEnch03")), "Fire arrow"), (img(b("PAxeEnch02")), "Pike"),
                (img(b("THSwordEnch03")), "Ice Razor")], cols=7, cell_h=58)
        p.para("Enchanted Wells charge your weapons for a while. Enchanted: dagger, short sword, axe, halberd "
               "and fire arrows do double damage; the morning star sends a seeking firewall; a thrown pike "
               "splits into three seekers; the two-handed sword freezes foes (more often with the Helmet).",
               gap=0)
    out.append(("ENCHANTED WEAPONS", enchanted))

    def combat(p):
        p.para("Weapons dull and break with use; the two-handed sword lasts longest.", gap=2)
        p.para("Damage: +1 per experience level, double with a strength potion or the Helmet's Hero Time.",
               gap=2)
        p.para("Two weapons at once: with enough experience, hold the Broad Sword with the Dagger or Morning "
               "Star in your pack and the shield put away (S). The second weapon strikes by itself when it can.",
               gap=2)
        p.para("Gold and silver coins add experience.", gap=0)
    out.append(("COMBAT", combat))

    def spells(p):
        p.grid([(img(a("Scare.png")), "F1 Scare"), (img(a("NightVision.png")), "F2 Night"),
                (img(a("Freeze.png")), "F3 Freeze"), (img(a("MagicArrow.png")), "F4 Arrow"),
                (img(a("Fly.png")), "F5 Fly"), (img(a("OpenDoors.png")), "F6 Doors"),
                (img(a("FireBall.png")), "F7 Fire"), (img(a("Nuke.png")), "F8 Nuke!")], cols=4, cell_h=50)
        p.para("A scroll puts 5 charges in the spell book. Pick a spell (F1-F8), cast with `. Open Doors works "
               "on pentagram doors: face them up close. Magic Arrow now seeks.", gap=0)
    out.append(("SPELLS", spells))

    def items(p):
        p.grid([(img(a("PotionBlue.png")), "Health"), (img(a("PotionGreen.png")), "Strength"),
                (img(a("PotionOrange.png")), "Cure"), (img(a("PotionRed.png")), "Fire"),
                (img(a("PotionBrown.png")), "Invisible"), (img(a("Ankh.png")), "Ankh"),
                (img(a("CrystalStaff.png")), "Staff"), (img(a("Helmet.png")), "Helmet"),
                (img(a("Horn.png")), "Horn"), (img(a("GlassSkull04.png")), "Skull"),
                (img(b("HornedSkull03")), "Horned"), (img(b("GoldCoins03")), "Coins")], cols=6, cell_h=48)
        p.para("Ankh +250 health; Crystal Staff +250 health, 300 armor. Horn: damage dealt heals you. Glass "
               "Skull: a level. The Horned Skull is the witch's: bring it home to win.", gap=0)
    out.append(("POTIONS AND ARTIFACTS", items))

    def armor(p):
        p.rows([
            (img(a("ArmorLeather.png")), "Leather 50 / Chain 100", "Half / a quarter of damage gets through."),
            (img(a("ArmorPlate.png")), "Plate 150", "A quarter gets through; wears slowest."),
            (img(a("Shield.png")), "Midian Shield 50", "Plate-like; needs a one-hand weapon."),
            (img(b("CiraenShield02")), "Ciraen Shield", "Lasts longer than the Midian one."),
            (img(b("BrassKey02")), "Keys", "Black, Brass, Glass and Ivory."),
            (img(a("Pentagram.png")), "Pentagram", "Needed before the exit lets you leave."),
        ], img_w=34, gap=0)
    out.append(("ARMOR, SHIELDS, KEYS", armor))

    def foes1(p):
        p.grid([(img(b("Rat03")), "Rat"), (img(b("Imp03")), "Imp"), (img(a("Skeleton.gif")), "Skeleton"),
                (img(a("OgreBrown.png")), "Ogre"), (img(a("LavaFiend.gif")), "Lava Fiend"),
                (img(a("MinoDrake.gif")), "Mino Drake"), (img(b("Guardian02")), "Guardian"),
                (img(b("GKnightWH03")), "Giryon")], cols=4, cell_h=60)
        p.para("Imps hunt in packs and poison. Giryon Knights carry hammers, swords and shields or great "
               "swords.", gap=0)
    out.append(("ENEMIES", foes1))

    def foes2(p):
        p.grid([(img(b("ArgothFist02")), "Clansman"), (img(b("ArgothSword02")), "Swordsman"),
                (img(b("ArgothAxe03")), "Axe man"), (img(b("CiraenHands03")), "Sentinel"),
                (img(b("CiraenStar03")), "Stars"), (img(b("CiraenBow03")), "Archer"),
                (img(b("CiraenMagic03")), "Mage"), (img(b("Sister02")), "Cirae-Arg.")], cols=4, cell_h=60)
        p.para("Argothonian swords pierce any armor. Ciraen Sentinels summon help; their mages cast before "
               "they close in.", gap=0)
    out.append(("THE WITCH'S ARMY", foes2))

    def foes3(p):
        p.grid([(img(b("MidianBrown02")), "Brown"), (img(b("MidianBlue02")), "Blue"),
                (img(b("MidianPurple02")), "Purple"), (img(b("MidianSword03")), "Sword"),
                (img(b("MidianHalberd03")), "Halberd"), (img(b("MidianMagic02")), "Mage")],
               cols=6, cell_h=80)
        p.para("Midian Warriors: brown is the weakest. Halberdiers throw three halberds first, mages three "
               "fireballs, then both charge.", gap=0)
    out.append(("MIDIAN WARRIORS", foes3))

    def cheats1(p):
        p.para("Press Backspace, type the word, press Enter:", "name", gap=1)
        p.para("marketing  god mode       weapons  all weapons\nenchant  enchant weapons  spells  all spells\n"
               "potions  all potions      keys  all keys\narmor  more armor        invis  invisible\n"
               "nobreak  weapons never break\nshowmap  full map   showobjects  everything on it\n"
               "experience  +10,000 xp    herotime  Hero Time\nlevel #  go to level 1-15\n"
               "killall  kill every monster on the level", gap=1)
        p.para("MiSTer: the OSD's Cheats page has God, No Clipping, Give All and Next Level.", "name", gap=0)
    out.append(("CHEATS", cheats1))

    def cheats2(p):
        p.para("Spells on demand: scare, nightvision, freeze, magicarrow, opendoors, fly, fireball, nuke.",
               gap=2)
        p.para("Potions on demand: strength, health, curepoison, resistfire.", gap=2)
        p.para("Gifts: pentagram, shield (Midian), shield2 (Ciraen).", gap=2)
        p.para("Jokes: ruben (a skull monster), scareme, spikeme (the death pit), killme, intracorp, list "
               "(Esc to go on).", gap=0)
    out.append(("MORE CHEATS", cheats2))

    def credits(p):
        p.para("Capstone Software, published 1996 by IntraCorp (v2.0c); the Build engine's first slopes for "
               "Capstone, mirrored rippling water and breakable glass.", gap=2)
        p.para("Programming: Les Bird, Joe Abbati. Story and design: Scott Nixon, James Wheeler. Levels: "
               "Richard Henning, Ruben Cabrera, Scott Nixon, James Wheeler, John Potter. Sound and music: Joe "
               "Abbati, Steve Newton. Art: Jeff Schulz, Lance Peck, Rafael Paiz. Original concept: Michael "
               "Pitts. Build engine: Ken Silverman.", gap=0)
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
