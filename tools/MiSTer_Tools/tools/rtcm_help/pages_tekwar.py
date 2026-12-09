"""TekWar's help pages: facts from the RTCM Knowledge Base, "TekWar" by Corvin and Hank
(https://rtcmsite.neocities.org/knowledge-base/build-games/tekwar), in our own words; pictures from that page."""
IMAGES = "tekwar"
CREDIT = "RTCM: rtcmsite.neocities.org"

SHOTS = (["screenshots__tekwar-shot.jpg"] + ["screenshots__tekwar-shot%d.jpg" % i for i in range(2, 10)]
         + ["screenshots__tekwar_%03d.png" % i for i in (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 12, 13, 14, 15, 16, 17, 18,
                                                          19, 20, 21, 22, 23, 25, 27, 28, 29, 30, 31)])


def sp(name):
    return "sprites__tekwar-%s.gif" % name


def pages(img):
    out = []

    def title(p):
        p.paste(img("tekwar-logo.gif"), (80, p.y, 160, 96))
        p.y += 99
        p.para("A field guide to TekWar: story, weapons, items, enemies, tips, cheats and screenshots.", gap=2)
        p.para("Facts and pictures: the RTCM Knowledge Base, TekWar page by Corvin and Hank, "
               "rtcmsite.neocities.org. Thank you, RTCM!", "name")
    out.append(("TEKWAR HELP", title))

    def story(p):
        p.para("Greater Los Angeles, 2045. Tek, a digital drug that rewires the mind, is sold on every corner, "
               "and seven TekLords have split the city between them.")
        p.para("You are an ex-cop, framed for dealing Tek and frozen for five years in an orbiting prison called "
               "the Freezer. Walter Bascom (William Shatner) of the Cosmos Detective Agency thaws you out on one "
               "condition: you work for him.")
        p.para("Two scientists have vanished, and the TekLords plan to push Tek through the Matrix, the network "
               "the whole city works on. Take them down one mission at a time.")
    out.append(("THE STORY", story))

    def weapons1(p):
        p.rows([
            (None, "1 Kralov CEG-15 Stunner", "Blue pistol: its bolt knocks a target out for a while. Never runs dry."),
            (img(sp("pistol")), "2 C&W Model 2040", "Semi-automatic, caseless rounds. TekGoons carry it: take their clips."),
            (img(sp("shrike")), "3 Shrike DBK", "Three tracking plasma balls that burst on impact. Uses charges."),
            (img(sp("orlow")), "4 Orlow 34s", "Red bolts that tear a target apart. Uses charges too."),
        ], img_w=56)
    out.append(("WEAPONS 1-4", weapons1))

    def weapons2(p):
        p.rows([
            (img(sp("emppistol")), "5 EMP Gun", "An electromagnetic pulse that stuns androids and people."),
            (img(sp("flamethrower")), "6 Flamer", "Sticky burning fuel that clings to its target. Uses fuel."),
            (img(sp("rocketlauncher")), "7 Bazooka", "Tracking rockets that wreck the target and all around it."),
            (img(sp("grenade2")), "Thrown things", "Pick up a grenade or object with Use, throw it with Enter."),
        ], img_w=60)
    out.append(("WEAPONS 5-7", weapons2))

    def items(p):
        p.grid([
            (img(sp("pistolammo")), "Pistol klip"), (img(sp("pistolclip2")), "Klip"),
            (img(sp("shrikecharges")), "Shrike"), (img(sp("ammo-orlow")), "Orlow"),
            (img(sp("fuel")), "Fuel"), (img(sp("bazookafuel")), "Bazooka"),
            (img(sp("donuts")), "Donuts"), (img(sp("healthpak")), "Medic kit"),
            (img(sp("accutrack")), "AccuTrak"), (img(sp("keycard-red")), "Red card"),
            (img(sp("keycard-blue")), "Blue card"), (img(sp("grenade")), "Grenade"),
        ], cols=6, cell_h=58)
        p.y += 2
        p.para("Donuts and medic kits heal. The Accu-Trak steadies the Shrike. Key cards open the doors of "
               "their color.")
    out.append(("ITEMS", items))

    def people(p):
        p.rows([
            (img(sp("civ-female")), "Civilians", "They go about their day, but run and duck when you draw a gun. "
                                                 "Shooting them is frowned upon: spare them."),
            (img(sp("cop")), "Police", "They see your gun out and tell you to drop it. They only watch you, "
                                       "never the TekGoons."),
            (img(sp("rat")), "Tek rats and androids", "Rats scurry underfoot. Kamikaze androids look like anyone, "
                                                      "home in and blow up "
                                                      "on touch, and shrug off most guns."),
        ], img_w=44, row_h=44)
    out.append(("THE CITY'S PEOPLE", people))

    def goons(p):
        p.grid([
            (img(sp("tekgoon-assasin")), "Assassin"), (img(sp("tekgoon-thug")), "Thug"),
            (img(sp("tekgoon-warbride")), "Warbride"), (img(sp("tekgoon-underc")), "Covert"),
            (img(sp("tekgoon-fthug")), "Thug (f)"), (img(sp("tekgoon-fguard")), "Guard"),
            (img(sp("tekgoon-soldier")), "Soldier"), (img(sp("tekgoon-grenader")), "Grenade"),
            (img(sp("tekgoon")), "Apron guy"), (img(sp("tekgoon-respor")), "Mask"),
            (img(sp("tekgoon-tazer")), "Tazer"), (img(sp("security")), "Security"),
        ], cols=6, cell_h=66)
        p.para("The TekLords' hired guns. They dodge, duck behind cover, guard, chase and stalk you: a door you "
               "closed may be open again.", gap=0)
    out.append(("TEKGOONS", goons))

    def lords(p):
        p.grid([
            (img(sp("conrad")), "Conrad Lowell"), (img(sp("dallas")), "D. DiMarco"),
            (img(sp("miles")), "Miles Connor"), (img(sp("marty")), "Marty Dollar"),
            (img(sp("janus")), "Janus"), (img(sp("rossi")), "Carlyle Rossi"),
            (img(sp("sonny")), "Sonny Hokuri"), (img(sp("finalboss")), "Final boss"),
        ], cols=4, cell_h=84)
    out.append(("THE TEKLORDS", lords))

    def tips(p):
        p.para("Ladders: hold Jump to climb, Crouch to go down, Run to climb faster.", gap=2)
        p.para("The city is one big place: buses and subways carry you between its areas, and new parts load "
               "as you go.", gap=2)
        p.para("Draw a gun near police and civilians and they react; put it away again (L3 on the MiSTer pad).",
               gap=2)
        p.para("Each mission can earn a Matrix symbol; with one you can enter the Matrix from the mission screen, "
               "where you float instead of walking.", gap=2)
        p.para("The water is shallow everywhere: there is no swimming.", gap=0)
    out.append(("TIPS", tips))

    def cheats(p):
        p.para("In the game (original DOS keys):", "name", gap=0)
        p.para("Left Alt + Shift + G  invincible\nLeft Alt + Shift + W  all weapons, ammo, key cards\n"
               "Left Alt + Shift + J  all Matrix symbols", gap=2)
        p.para("On the DOS command line:", "name", gap=0)
        p.para("noguard (no police), nochase (no enemies; the game cannot be finished), noenemies, nostroll "
               "(no bystanders), nostalk, nogore, practice (level select), nobriefs.", gap=2)
        p.para("MiSTer: the OSD's Cheats page has God, No Clipping, Give All and Next Level.", "name", gap=0)
    out.append(("CHEATS", cheats))

    def credits(p):
        p.para("Capstone Software, released 30 September 1995 by IntraCorp; re-released later by US Gold (v1.1).",
               gap=2)
        p.para("Design: Brandon Chamberlain. Story and script: Brandon Chamberlain, Tony Panaccio. Executive "
               "story consultant: William Shatner. Build engine and tools: Ken Silverman. Programming: Les Bird, "
               "Jeff Schulz. Sound: Joe Abbati. Producer: James Wheeler.", gap=2)
        p.para("The second Build game ever released, after Witchaven. It already had trains, a hub of linked "
               "maps, ladders, and objects to pick up and throw.", gap=0)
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
