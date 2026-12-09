"""Extreme Paintbrawl's help pages: facts from the RTCM Knowledge Base, "Extreme Paintbrawl" by Corvin and Hank
(https://rtcmsite.neocities.org/knowledge-base/build-games/paintbrawl), in our own words; pictures from that
page."""
IMAGES = "paintbrawl"
CREDIT = "RTCM: rtcmsite.neocities.org"

SHOTS = ["game-paintbrawl__screenshots__paintbrawl-shot%02d.jpg" % i for i in range(1, 7)] + \
        ["game-paintbrawl__screenshots__paintbrawl%s_thumb.jpg" % n for n in ("001", "004")]


def sp(name):
    return "game-paintbrawl__sprites__%s" % name


def pages(img):
    out = []

    def title(p):
        p.paste(img("game-paintbrawl__paintb-banner2.png"), (70, p.y, 180, 86))
        p.y += 89
        p.para("A field guide to Extreme Paintbrawl: the game, its modes, the screen, markers, players, known "
               "bugs, cheats and screenshots.", gap=2)
        p.para("Facts and pictures: the RTCM Knowledge Base, Extreme Paintbrawl page by Corvin and Hank, "
               "rtcmsite.neocities.org. Thank you, RTCM!", "name")
    out.append(("EXTREME PAINTBRAWL HELP", title))

    def about(p):
        p.paste(img("game-paintbrawl__cclogo.png"), (40, p.y, 110, 66))
        p.paste(img("game-paintbrawl__hg.png"), (170, p.y, 110, 66))
        p.y += 69
        p.para("Paintball on the Build engine, sold as the first non-violent 3D shooter. Pick from Sheridan "
               "markers, buy supplies, put on your camouflage and play on five fields: desert, woods, space, "
               "medieval and urban.")
        p.para("Made by Creative Carnage of Mesa, Arizona; published by HeadGames, and by Activision in "
               "Europe.", gap=0)
    out.append(("THE GAME", about))

    def history(p):
        p.para("HeadGames gave the team just two weeks. When time ran out they were still replacing Duke Nukem "
               "3D's bot AI, so the game shipped unfinished; three patches followed, the last one v1.91.")
        p.para("Carlos Cuello reworked the Duke v1.5 engine from July to October 1998: paint gun and paintball "
               "physics true to Sheridan's guns, human movement, path-node bots and capture the flag.")
        p.para("A Windows front end (paintball.exe) sets up each match in GAME.DAT and reads the result back "
               "from RETURN.DAT.", gap=0)
    out.append(("HOW IT WAS MADE", history))

    def modes(p):
        p.rows([
            (None, "Practice", "All the guns, no enemies: learn a field."),
            (None, "Capture the Flag", "Two flags; one capture wins."),
            (None, "Elimination", "Your team of up to 8 against 20 bots."),
            (None, "Pick-up Match", "Join a random team; your tournament team is untouched."),
            (None, "Season", "Hire a team, buy supplies, pay fees. Number keys take over a teammate "
                             "(not while he is shooting)."),
        ], img_w=0, gap=1)
    out.append(("GAME MODES", modes))

    def hud(p):
        p.para("- The heart is your stamina: it beats faster as you\n"
               "  tire, and then you slow down.\n"
               "- Ammo readout (the row of 9999s never changes).\n"
               "- Team icons: a splat means out of the game, gray\n"
               "  means hit or stuck.\n"
               "- The map has no zoom; there is no crosshair and\n"
               "  no outside view.\n"
               "- One gun each; reloading is automatic and takes\n"
               "  time. N turns on night vision, but the palette\n"
               "  was never set up for it.", gap=0)
    out.append(("THE SCREEN", hud))

    def markers(p):
        p.grid([(img(sp("Weapon0101.png")), "Marker 1"), (img(sp("Weapon0201.png")), "Marker 2"),
                (img(sp("Weapon0301.png")), "Marker 3"), (img(sp("Weapon0401.png")), "Marker 4"),
                (img(sp("Weapon0501.png")), "Marker 5")], cols=3, cell_h=46)
        p.para("Every marker copies a real Sheridan/Crosman gun. You buy guns, blue or red paint and air before "
               "the match; there are no pickups. v1.91 added three more guns with this art.", gap=0)
    out.append(("MARKERS", markers))

    def players(p):
        p.grid([(img(sp("Actor0%d01.png" % n if n != 3 else "Actor0301Maybe.png")), "")
                for n in range(1, 8)], cols=7, cell_h=112, img_h=110)
        p.para("The blue team; the other team wears the same models in red.", gap=0)
    out.append(("PLAYERS", players))

    def bots(p):
        p.para("Bots guard you, hunt for enemies, follow waypoints and can grab the flag; v1.91 made them much "
               "better. They still shoot at walls and unbreakable glass.", gap=4)
        p.para("Known bugs:", "name", gap=0)
        p.para("- Season play stops at the first match (\"every\n"
               "  member needs a gun\"). Play a pick-up match.\n"
               "- A reloaded season hides its schedule.\n"
               "- Taking over a bot stuck in a wall kills the team.\n"
               "- Jump can't be put on a mouse button.\n"
               "- The shooting sound sometimes drops out.", gap=0)
    out.append(("BOTS AND BUGS", bots))

    def cheats(p):
        p.para("RTCM lists no codes of its own. Pause, then type a Duke Nukem 3D v1.5 code: they should work, "
               "some oddly, and the Duke items they hand out do nothing you can see or hear.", gap=4)
        p.para("MiSTer: the OSD's Cheats page has God Mode, No Clipping, Show Full Map, No Monsters, Give "
               "Everything, Give Weapons, Give Keys, Next Level.", "name", gap=0)
    out.append(("CHEATS", cheats))

    def credits(p):
        p.para("Creative Carnage, 1998, for HeadGames; licensed by Sheridan Air Guns.", gap=2)
        p.para("Coding: Carlos Cuello. CON scripts and maps: Andre Lowe, Joe Wilcox. Levels: Crista Forest, "
               "Matt Harris, Cho Yan Wang, Michael Clark, Eric Boltjes. Menu screens: Matt Menning. Female "
               "models: Ken Post. CD music: Todd Duane.", gap=0)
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
