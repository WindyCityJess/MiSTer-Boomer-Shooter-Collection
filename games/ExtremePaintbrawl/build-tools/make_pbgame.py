"""Extreme Paintbrawl on EDuke32 (MiSTer, 2026-11-20): the game the DOS exe ran in its own code,
rebuilt as CON on top of the set's PAINT.CON (make_pbmister.py writes that; this runs after it).

The GRP's PAINT.CON drives the bots with two verbs the exe redefined (its header says so): "fall"
made an actor follow the map's locators in order and "pstomp" sent it to the nearest ambush
locator. EDuke32 reads them as Duke's gravity and stomp, so the bots just milled around the player.
The maps carry the data: tile 6 (LOCATORS) sprites, lotag 1..N = one tour of the arena in order
(a lotag used twice is a branch: either point will do), lotag 0 = an ambush spot (about 45 a map).
The blue team walks the tour forward, the red team backward. Also: the player's paintball is its own projectile tile, so the bots'
"ifwasweapon BLUESHOT" never saw the player's hits (an opponent shot by the player only jiggled);
the "move -PB_PLAYERFASTVELS" lines were compile warnings; nothing counted the teams or ended a
round.

What this adds (idempotent: the marker below):
  states pb_steer/pb_nearest/pb_advance  a bot picks the nearest tour point, walks the tour point
                                         to point (its team's way) and turns back at the ends; a
                                         bot that cannot move for 24 tics skips to the next point
  pb_steerfall / pb_otherfall             "fall" in the friendlies' FLAGFOLLOW blocks and at the
                                         top of the opposing actors: gravity plus the path
  pb_ambush                              "pstomp": go to the nearest lotag-0 locator, then hit
                                         the deck (the game's own PB_PLAYERHITDECK action)
  the teams (WindyCityJess, 2026-11-24)           red hunts the human: the tour toward his place on it (pb_human/
                                         pb_humanspot: the lotag nearest him), the attack on sight (no 48-tic
                                         wait), a shot every 20 tics at 5 in 16, speed 84; back to the tour
                                         after 90 tics without a sight or 40 stuck (pb_redchase, PB_COOL)
                                         blue is a squad: within 6144 of the human and in sight it takes its
                                         slot behind him (seven slots over 100 degrees, 1024/1536 back, from
                                         the red base's side; PB_SLOT, PB_HOLD) and faces his way; otherwise
                                         it walks the tour toward the red base, no more than two points
                                         ahead of him (pb_advance); its random ambush on seeing him is gone
  pb_hitfix                              the player's paintball counts as BLUESHOT; "TAGGED ONE"
  PB_OUT                                 set when a bot goes to its retreat action (it is out)
  APLAYER                                every 15 tics counts the bots still in; red team at 0:
                                         "RED TEAM ELIMINATED - BLUE WINS", the level ends
  EVENT_DISPLAYREST                      RED n / BLUE n at the top of the screen
  REDSHOT                                34 damage: three hits and the player is out
usage: make_pbgame.py <set folder>"""
import os, re, sys

SET = sys.argv[1]
P = os.path.join(SET, 'PAINT.CON')
MARK = '// ---- MiSTer game (make_pbgame.py)'
s = open(P, encoding='latin1').read().replace('\r\n', '\n')
if MARK in s:
    print('already'); sys.exit(0)

m = re.search(r'gamevar WEAPON1_SHOOTS (\d+)', s)
PLAYERSHOT = int(m.group(1))
OPP = ['OPPOSINGTEAM'] + ['OPPOSINGTEAM%d' % i for i in range(2, 8)]
FRI = ['FRIENDLYGUY'] + ['FRIENDLYTEAM%d' % i for i in range(2, 8)]

def sub1(pat, rep, text, count_expected=None, flags=re.M):
    text, n = re.subn(pat, rep, text, flags=flags)
    if count_expected is not None:
        assert n == count_expected, (pat, n)
    print('%-44s %d' % (pat[:44], n))
    return text

# 1. the friendlies' FLAGFOLLOW "fall" (one is "ifrnd 32 fall": every tic now) -> gravity + path
s = sub1(r'(ifaction PB_FLAGFOLLOW\s*\{\s*)(?:ifrnd 32 )?fall\b', r'\1state pb_steerfall', s, 5)
# 1b. the rest of those blocks: "ifcansee { ifrnd 6 action PB_PLAYERAMBUSHING }" (or ATACK; two are commented out)
#     went: a squad does not drop to the ground on seeing its own leader. The move obeys PB_HOLD (pb_steerfall):
#     1 = in its slot, 2 = the slot is behind a wall, straight to the leader
s = sub1(r'(ifaction PB_FLAGFOLLOW\s*\{\s*state pb_steerfall[ \t]*\n)(?:(?!\bmove\b).)*?move (PB_\w+) seekplayer',
         r'\1        ifvare PB_HOLD 1 move 0\n        else ifvare PB_HOLD 2 move \2 seekplayer geth\n        else move \2 geth', s, 5, flags=re.M | re.S)
# 1c. a red attacks on sight, not after 48 tics of cruising; PB_COOL keeps it on the tour a while after it gave up
s = sub1(r'ifcansee ifcount 48 \{ action PB_OTHERATACK', 'ifcansee ifvare PB_COOL 0 { action PB_OTHERATACK', s, 7)
s = sub1(r'move PB_OTHERFASTVELS 52', 'move PB_OTHERFASTVELS 84', s, 1)   # the attack run (the human runs ~140)
# 1d. a red that stands still 32 tics walks toward the human: not a guard at its flag (pb_guard holds it there)
s = sub1(r'ifcount 32 ifnotmoving(\s*\{\s*ifrnd 128 move PB_OTHERVELS)', r'ifvare PB_ROLE 0 ifcount 32 ifnotmoving\1', s, 7)
# 2. the opposing actors' leading "fall" -> gravity + path while cruising
s = sub1(r'(actor OPPOSINGTEAM\d? 2000 [^\n]*\n)\s*fall\b', r'\1    state pb_otherfall', s, 7)
# 3. "pstomp" -> the nearest ambush spot, then hit the deck
s = sub1(r'^(\s*)pstomp[ \t]*$', r'\1state pb_ambush', s, 5)
# 4. "move X seekplayer" alone (the path blocks): the bot keeps the angle the path gave it (the
#    engine skips a move with no flags and takes the speed from geth)
s = sub1(r'move (PB_\w+) seekplayer[ \t]*$', r'move \1 geth', s)   # geth: VM_Move ignores a flagless move
# 5. "move -PB_PLAYERFASTVELS": a compile warning (invalid character '-'), the move was 0
s = sub1(r'move -PB_', 'move PB_', s, 5)
# 6. the hit's team before each ifhitweapon test (not as a second ifhitweapon: that one takes the hit,
#    htextra -1, and the game's own test came up empty every time)
s = sub1(r'^([ \t]*)ifhitweapon[ \t]*$', r'\1state pb_hitfix\n\1ifhitweapon', s, 12)
# 6b. the red team's armband: LOOKUP.DAT pal 2 (both teams are one camo sprite; the maps give every bot pal 0)
s = sub1(r'(actor OPPOSINGTEAM\d? 2000 [^\n]*\n)', r'\1    spritepal 2\n    state pb_redmark\n', s, 7)
# 6c. the maps place the bots with cstat 1 or 0: no hitscan bit (256), so a paintball passed through them;
#     the engine gives its own enemies 257, the exe did the same for these
s = sub1(r'(actor (?:OPPOSINGTEAM\d?|FRIENDLY\w+) 2000 [^\n]*\n)', r'\1    cstat 257\n    state pb_botfire\n', s, 12)   # 7 red, 5 blue actors
# 6d. the blue bots' own "shoot BLUESHOT" can only aim at the human (the engine): gone; they tag reds through
#     pb_botfire instead
s = sub1(r'shoot BLUESHOT', 'nullop', s, 10)
# 6e. a red in its attack action shot at the human with a 1-in-32 chance every 26 tics (a shot every half
#     minute): 5 in 16 every 20 tics, a shot every two seconds or so (the engine's aim wobbles, not every one
#     lands); pb_redchase after it: the attack ends only when the human is lost or the red is stuck
s = sub1(r'ifcount 26\s*\{\s*ifrnd 8 shoot REDSHOT\s*resetcount\s*\}',
         'ifcount 20 { ifrnd 80 shoot REDSHOT resetcount }\n        state pb_redchase', s, 7)
# 6f. a tagged bot vanished within a second (blues: ifrnd 32 killit a tic, reds ifrnd 1): six seconds of the
#     hands-up walk-off (the retreat action's frames) first, so a tag can be seen
s = sub1(r'ifrnd 32\s+killit', 'ifcount 180 ifrnd 32 killit', s, 5)
s = sub1(r'ifrnd 1\s+killit', 'ifcount 180 ifrnd 32 killit', s, 6)
s = sub1(r'ifcount 1\s+killit', 'ifcount 180 ifrnd 32 killit', s, 1)   # OPPOSINGTEAM6 went at once
# 7. a bot going to its retreat action is out
s = sub1(r'(?<=[\s{])action (PB_OTHERRETREAT|PB_PLAYERRETREAT)(?=\s*[}\n])', r'{ action \1 setvar PB_OUT 1 }', s, 24)

def team_test(names, var, val):
    out = ''
    for i, nm in enumerate(names):
        out += ('  ' if i == 0 else '  else ') + 'ifactor %s setvar %s %d\n' % (nm, var, val)
    return out

A = MARK + ''': the DOS exe's path following, ambush spots, tagging and rounds
gamevar PB_T1 0 0
gamevar PB_T2 0 0
gamevar PB_T3 0 0
gamevar PB_T4 0 0
gamevar PB_T5 0 0
gamevar PB_T6 0 0
gamevar PB_BEST 0 0
gamevar PB_FOUND 0 0
gamevar PB_REDLEFT 0 0
gamevar PB_BLUELEFT 0 0
gamevar PB_ROUND 0 0
gamevar PB_TIC 0 0
gamevar PB_NEXT 0 2
gamevar PB_DIR 1 2
gamevar PB_TX 0 2
gamevar PB_TY 0 2
gamevar PB_STUCK 0 2
gamevar PB_AMB 0 2
gamevar PB_OUT 0 2
gamevar PB_TEAM 0 2
gamevar PB_FT 0 2
gamevar PB_TGT 0 0
gamevar PB_FD 0 0
gamevar PB_FI 0 0
gamevar PB_FX 0 0
gamevar PB_FY 0 0
gamevar PB_FZ 0 0
gamevar PB_FS 0 0
gamevar PB_GX 0 0
gamevar PB_GY 0 0
gamevar PB_GZ 0 0
gamevar PB_GS 0 0
gamevar PB_SEEN 0 2
gamevar PB_SLOT 0 2
gamevar PB_HOLD 0 2
gamevar PB_COOL 0 2
gamevar PB_MARK 0 2
gamevar PB_HX 0 0
gamevar PB_HY 0 0
gamevar PB_HL 0 0
gamevar PB_RBX 0 0
gamevar PB_RBY 0 0
gamevar PB_BBX 0 0
gamevar PB_BBY 0 0
gamevar PB_ROLE 0 2
gamevar PB_GT 0 2
gamevar PB_ZOOM 0 0
gamevar PB_ZB 0 0
gamevar PB_ZX 0 0
gamevar PB_ZY 0 0
gamevar PB_ZZ 0 0
gamevar PB_ZS 0 0
gamevar PB_ZA 0 0
gamevar PB_WAVE 0 0
move PB_PATHVEL 110
definequote 190 TAGGED ONE
definequote 191 RED TEAM ELIMINATED - BLUE WINS
definequote 192 RED
definequote 193 BLUE
definequote 194 PAINTBALLS

state pb_team // PB_TEAM: 1 blue (friendly), -1 red (opposing)
  setvar PB_TEAM 1
''' + team_test(OPP, 'PB_TEAM', -1) + '''ends

state pb_dist // PB_T2/PB_T3: the way to PB_TX/PB_TY; PB_T4: its size
  getactor[THISACTOR].x PB_T1
  setvarvar PB_T2 PB_TX
  subvarvar PB_T2 PB_T1
  getactor[THISACTOR].y PB_T1
  setvarvar PB_T3 PB_TY
  subvarvar PB_T3 PB_T1
  setvarvar PB_T4 PB_T2
  ifvarl PB_T4 0 mulvar PB_T4 -1
  setvarvar PB_T5 PB_T3
  ifvarl PB_T5 0 mulvar PB_T5 -1
  addvarvar PB_T4 PB_T5
ends

state pb_face // turn to PB_TX/PB_TY; count the tics stuck against something
  getangle PB_T6 PB_T2 PB_T3
  setactor[THISACTOR].ang PB_T6
  ifnotmoving addvar PB_STUCK 1
  else setvar PB_STUCK 0
ends

state pb_find // PB_FOUND, PB_TX/PB_TY: the nearest locator whose lotag is PB_NEXT
  setvar PB_FOUND 0
  setvar PB_BEST 2000000000
  ifvarn PB_NEXT 0
  {
    for PB_T1 spritesofstatus 7
    {
      getactor[PB_T1].lotag PB_T2
      ifvarvare PB_T2 PB_NEXT
      {
        ldist PB_T4 THISACTOR PB_T1
        ifvarvarl PB_T4 PB_BEST
        {
          setvarvar PB_BEST PB_T4
          setvar PB_FOUND 1
          getactor[PB_T1].x PB_TX
          getactor[PB_T1].y PB_TY
        }
      }
    }
  }
ends

state pb_human // the human's place, for the teams (APLAYER, every tic)
  getplayer[THISACTOR].posx PB_HX
  getplayer[THISACTOR].posy PB_HY
ends

state pb_humanspot // PB_HL: the tour point nearest the human, as a place on the tour (its lotag mod 100: every
                   // series of locators runs from the red base, 1/100/200/300, to the blue base)
  setvar PB_BEST 2000000000
  for PB_T1 spritesofstatus 7
  {
    getactor[PB_T1].lotag PB_T2
    ifvarn PB_T2 0
    {
      getactor[PB_T1].x PB_T3
      subvarvar PB_T3 PB_HX
      ifvarl PB_T3 0 mulvar PB_T3 -1
      getactor[PB_T1].y PB_T4
      subvarvar PB_T4 PB_HY
      ifvarl PB_T4 0 mulvar PB_T4 -1
      addvarvar PB_T3 PB_T4
      ifvarvarl PB_T3 PB_BEST { setvarvar PB_BEST PB_T3 setvarvar PB_HL PB_T2 }
    }
  }
  modvar PB_HL 100
ends

state pb_nearest // the nearest tour point becomes the target; blue walks toward the red base (down), red
                 // toward the blue base (up), pb_advance then steers by the human's place
  state pb_team
  setvar PB_BEST 2000000000
  setvar PB_NEXT 0
  for PB_T1 spritesofstatus 7
  {
    getactor[PB_T1].lotag PB_T2
    ifvarn PB_T2 0
    {
      ldist PB_T4 THISACTOR PB_T1
      ifvarvarl PB_T4 PB_BEST
      {
        setvarvar PB_BEST PB_T4
        setvarvar PB_NEXT PB_T2
        getactor[PB_T1].x PB_TX
        getactor[PB_T1].y PB_TY
      }
    }
  }
  setvarvar PB_DIR PB_TEAM
  mulvar PB_DIR -1
  setvar PB_STUCK 0
ends

state pb_advance // the next point on the path; back the other way at an end. The way: a red walks toward the
                 // human's place on the tour (PB_HL); a blue toward the red base, but back toward the human
                 // once more than two points ahead of him (he leads)
  state pb_team
  setvarvar PB_T1 PB_NEXT
  modvar PB_T1 100
  subvarvar PB_T1 PB_HL           // > 0: this point is past the human, toward the blue base
  ifvare PB_TEAM -1
  {
    ifvarg PB_T1 0 setvar PB_DIR -1
    else ifvarl PB_T1 0 setvar PB_DIR 1
  }
  else
  {
    setvar PB_DIR -1
    ifvarl PB_T1 -2 setvar PB_DIR 1
  }
  addvarvar PB_NEXT PB_DIR
  state pb_find
  ifvare PB_FOUND 0
  {
    mulvar PB_DIR -1
    addvarvar PB_NEXT PB_DIR
    addvarvar PB_NEXT PB_DIR
    state pb_find
    ifvare PB_FOUND 0 setvar PB_NEXT 0
  }
  setvar PB_STUCK 0
ends

state pb_steer // walk the path: face the target point, advance when there or when stuck
  ifvare PB_NEXT 0 state pb_nearest
  ifvarn PB_NEXT 0
  {
    state pb_dist
    ifvarl PB_T4 1024 state pb_advance
    else
    {
      state pb_face
      ifvarg PB_STUCK 24 state pb_advance
    }
  }
ends

state pb_guard // PB_ROLE 1 (WindyCityJess, 2026-11-24): the two of each team nearest their own flag at the start stay at it
               // (within 1536), looking around now and then; PB_HOLD 1 once there. A red guard still attacks the
               // human on sight (the actor's own test) and comes back when the chase ends; a blue one still tags
               // what it sees (pb_botfire)
  state pb_team
  ifvare PB_TEAM -1 { setvarvar PB_TX PB_RBX setvarvar PB_TY PB_RBY }
  else { setvarvar PB_TX PB_BBX setvarvar PB_TY PB_BBY }
  state pb_dist
  ifvarl PB_T4 1536
  {
    setvar PB_HOLD 1
    setvar PB_STUCK 0
    setvar PB_GT 0
    ifrnd 4 { randvar PB_T6 2047 setactor[THISACTOR].ang PB_T6 }
  }
  else
  {
    setvar PB_HOLD 0
    ifvarg PB_GT 0 { subvar PB_GT 1 ifnotmoving setvar PB_GT 0 }   // a sidestep around whatever is in the way
    else
    {
      state pb_face
      ifvarg PB_STUCK 24 { randvar PB_T6 2047 setactor[THISACTOR].ang PB_T6 setvar PB_STUCK 0 setvar PB_GT 30 }
    }
  }
ends

state pb_steerfall // the friendlies' "fall" in FLAGFOLLOW: gravity, then the squad. The human within 6144 and
                   // in sight: this one's slot behind him (seen from the red base: seven slots over about 100
                   // degrees, 1024 back, every other one 1536), facing his way once there (PB_HOLD 1); the slot
                   // behind a wall: straight to him (PB_HOLD 2). No leader near: the tour toward the red base
  fall
  setvar PB_HOLD 0
  setvar PB_FOUND 0
  ifvare PB_ROLE 1 state pb_guard
  else
  {
  ifpdistl 6144 ifcansee setvar PB_FOUND 1
  ifvare PB_FOUND 1
  {
    setvar PB_NEXT 0                      // the tour starts over from the nearest point once he is lost
    setvarvar PB_T2 PB_HX
    subvarvar PB_T2 PB_RBX
    setvarvar PB_T3 PB_HY
    subvarvar PB_T3 PB_RBY
    getangle PB_T6 PB_T2 PB_T3            // from the red base through the human: behind him
    setvarvar PB_T1 PB_SLOT
    subvar PB_T1 3
    mulvar PB_T1 170
    addvarvar PB_T6 PB_T1
    andvar PB_T6 2047
    setvar PB_T5 1024
    ifvarand PB_SLOT 1 addvar PB_T5 512
    cos PB_T2 PB_T6
    mulvarvar PB_T2 PB_T5
    shiftvarr PB_T2 14
    addvarvar PB_T2 PB_HX
    setvarvar PB_TX PB_T2
    sin PB_T3 PB_T6
    mulvarvar PB_T3 PB_T5
    shiftvarr PB_T3 14
    addvarvar PB_T3 PB_HY
    setvarvar PB_TY PB_T3
    state pb_dist
    ifvarl PB_T4 448
    {
      setvar PB_HOLD 1
      getplayer[THISACTOR].ang PB_T6
      setactor[THISACTOR].ang PB_T6
      setvar PB_STUCK 0
    }
    else
    {
      state pb_face
      ifvarg PB_STUCK 24 setvar PB_HOLD 2
    }
  }
  else state pb_steer
  }
ends

state pb_ambush // "pstomp": to the nearest ambush spot (lotag 0 locator), then hit the deck
  ifvare PB_AMB 0
  {
    setvar PB_BEST 2000000000
    for PB_T1 spritesofstatus 7
    {
      getactor[PB_T1].lotag PB_T2
      ifvare PB_T2 0
      {
        ldist PB_T4 THISACTOR PB_T1
        ifvarvarl PB_T4 PB_BEST
        {
          setvarvar PB_BEST PB_T4
          setvar PB_AMB 1
          getactor[PB_T1].x PB_TX
          getactor[PB_T1].y PB_TY
        }
      }
    }
    ifvare PB_AMB 0 setvar PB_AMB 2
    setvar PB_STUCK 0
  }
  ifvare PB_AMB 1
  {
    state pb_dist
    ifvarl PB_T4 768 setvar PB_AMB 2
    else
    {
      state pb_face
      ifvarg PB_STUCK 48 setvar PB_AMB 2
    }
  }
  ifvare PB_AMB 2
  {
    setvar PB_AMB 0
    setvar PB_NEXT 0
    action PB_PLAYERHITDECK
  }
ends

state pb_isbot // PB_FOUND: tile PB_T3 is one of the teams
  setvar PB_FOUND 0
''' + '\n'.join('  ifvare PB_T3 %s setvar PB_FOUND 1' % nm for nm in OPP + FRI) + '''
ends

state pb_wakebots // the engine puts a map actor to sleep (status 2: no code, not a target, not counted) 1536 tics
                  // after its ifcansee saw the player, and wakes it only once the player is near and in sight again.
                  // The whole match is the teams moving: every tic (APLAYER, before anything counts them) they all
                  // run. A woken bot with its sleep timer spent goes back to sleep at the end of its tic and is woken
                  // again the next: it runs every tic all the same.
  for PB_T1 spritesofstatus 2
  {
    getactor[PB_T1].picnum PB_T3
    state pb_isbot
    ifvare PB_FOUND 1 changespritestat PB_T1 1
  }
ends

state pb_botfire // bots tag bots: an actor's own "shoot" aims at the human only, so a red could never tag a
                 // blue nor a blue a red. Every 30 tics the nearest enemy still in, within 24576 and in sight, is
                 // shot at with a 3-in-8 chance (1 in 6 past 8192): a PB_BOTBALL projectile re-aimed at the target
                 // (speed 1200, a little spread; the hit shows as BLUESHOT/REDSHOT by the shooter, pb_hitfix)
  ifvarg PB_FT 0 subvar PB_FT 1
  else
  {
    setvar PB_FT 30
    ifvare PB_OUT 0
    {
      state pb_team
      setvar PB_TGT -1
      setvar PB_BEST 24576   // the sighting range (4096 was a room's width: the teams rarely met that close)
      getactor[THISACTOR].x PB_FX
      getactor[THISACTOR].y PB_FY
      getactor[THISACTOR].z PB_FZ
      subvar PB_FZ 8192
      getactor[THISACTOR].sectnum PB_FS
      for PB_FI spritesofstatus 1
      {
        getactor[PB_FI].picnum PB_T3
        setvar PB_FOUND 0
        ifvare PB_TEAM -1
        {
''' + '\n'.join('          ifvare PB_T3 %s setvar PB_FOUND 1' % nm for nm in FRI) + '''
        }
        else
        {
''' + '\n'.join('          ifvare PB_T3 %s setvar PB_FOUND 1' % nm for nm in OPP) + '''
        }
        ifvare PB_FOUND 1
        {
          getactorvar[PB_FI].PB_OUT PB_T2
          ifvare PB_T2 0
          {
            ldist PB_FD THISACTOR PB_FI
            ifvarvarl PB_FD PB_BEST
            {
              getactor[PB_FI].x PB_GX
              getactor[PB_FI].y PB_GY
              getactor[PB_FI].z PB_GZ
              subvar PB_GZ 8192
              getactor[PB_FI].sectnum PB_GS
              cansee PB_FX PB_FY PB_FZ PB_FS PB_GX PB_GY PB_GZ PB_GS PB_T4
              ifvare PB_T4 1 { setvarvar PB_BEST PB_FD setvarvar PB_TGT PB_FI }
            }
          }
        }
      }
      ifvarn PB_TGT -1
      {
        getactor[PB_TGT].x PB_GX
        getactor[PB_TGT].y PB_GY
        subvarvar PB_GX PB_FX
        subvarvar PB_GY PB_FY
        getangle PB_T4 PB_GX PB_GY
        setactor[THISACTOR].ang PB_T4
        setvar PB_T2 96                       // 3 in 8 up close, 1 in 6 past 8192
        ifvarg PB_BEST 8192 setvar PB_T2 40
        randvar PB_T1 255
        ifvarvarl PB_T1 PB_T2
        {
          sound 396
          eshoot PB_BOTBALL               // the engine aims it at the human: re-aimed at the target below
          ifvarg RETURN -1
          {
            setvarvar PB_T1 RETURN
            randvar PB_T2 48                // a little spread, +-24 of 2048
            subvar PB_T2 24
            addvarvar PB_T4 PB_T2
            setactor[PB_T1].ang PB_T4
            getactor[PB_T1].z PB_T2         // the climb: (target's mid-body - the ball) * speed / distance
            getactor[PB_TGT].z PB_T3
            subvar PB_T3 8192
            subvarvar PB_T3 PB_T2
            mulvar PB_T3 1200
            addvar PB_BEST 1
            divvarvar PB_T3 PB_BEST
            setactor[PB_T1].zvel PB_T3
          }
        }
      }
    }
  }
ends

state pb_hitfix // the engine records every hitscan hit as SHOTSPARK1 (its impact sprite), never as
                // BLUESHOT/REDSHOT: take the team from the shooter (htowner); say so for a red the player hit
  getactor[THISACTOR].htextra PB_T2
  ifvarg PB_T2 -1   // a hit is pending (the ifhitweapon that takes it sets htextra -1)
  {
  getactor[THISACTOR].htpicnum PB_T1
  setvar PB_FOUND 0
  ifvare PB_T1 SHOTSPARK1 setvar PB_FOUND 1     // a hitscan's impact
  ifvare PB_T1 PB_BOTBALL setvar PB_FOUND 1     // a bot's flying paintball
  ifvare PB_FOUND 1
  {
    setvar PB_T3 -1
    setvar PB_T4 0
    getactor[THISACTOR].htowner PB_T2
    ifvarg PB_T2 -1
    {
      getactor[PB_T2].picnum PB_T3
      ifvare PB_T3 APLAYER setvar PB_T4 1
''' + '\n'.join('      else ifvare PB_T3 %s setvar PB_T4 1' % nm for nm in FRI) + '\n' + '\n'.join('      else ifvare PB_T3 %s setvar PB_T4 -1' % nm for nm in OPP) + '''
    }
    ifvare PB_T4 1 setactor[THISACTOR].htpicnum BLUESHOT
    else ifvare PB_T4 -1 setactor[THISACTOR].htpicnum REDSHOT
    ifvare PB_T3 APLAYER ifvare PB_OUT 0
    {
      state pb_team
      ifvare PB_TEAM -1 quote 190
    }
  }
  }
ends

state pb_zoomstart // the human tagged (APLAYER, WindyCityJess 2026-11-24): a second and a half on the red that did it. The
                   // camera stands 1024 in front of the bot on the human's side, mid-body height, facing it; where
                   // that spot is outside the map or walled off, it looks from the human's own eye instead
                   // (EVENT_DISPLAYROOMS in make_pbseason.py takes PB_ZX/ZY/ZZ/ZS/ZA while PB_ZOOM runs)
  getactor[THISACTOR].htowner PB_ZB
  ifvarg PB_ZB -1
  {
    getactor[PB_ZB].picnum PB_T3
    setvar PB_FOUND 0
    ifvare PB_T3 OPPOSINGTEAM setvar PB_FOUND 1
    ifvare PB_T3 OPPOSINGTEAM2 setvar PB_FOUND 1
    ifvare PB_T3 OPPOSINGTEAM3 setvar PB_FOUND 1
    ifvare PB_T3 OPPOSINGTEAM4 setvar PB_FOUND 1
    ifvare PB_T3 OPPOSINGTEAM5 setvar PB_FOUND 1
    ifvare PB_T3 OPPOSINGTEAM6 setvar PB_FOUND 1
    ifvare PB_T3 OPPOSINGTEAM7 setvar PB_FOUND 1
    ifvare PB_FOUND 1
    {
      setvar PB_ZOOM 45
      getactor[PB_ZB].x PB_T1
      getactor[PB_ZB].y PB_T2
      getactor[PB_ZB].z PB_ZZ
      subvar PB_ZZ 7168
      getactor[PB_ZB].sectnum PB_T5
      getplayer[THISACTOR].posx PB_ZX
      getplayer[THISACTOR].posy PB_ZY
      subvarvar PB_ZX PB_T1               // from the bot toward the human
      subvarvar PB_ZY PB_T2
      getangle PB_ZA PB_ZX PB_ZY
      cos PB_ZX PB_ZA
      mulvar PB_ZX 1024
      shiftvarr PB_ZX 14
      addvarvar PB_ZX PB_T1
      sin PB_ZY PB_ZA
      mulvar PB_ZY 1024
      shiftvarr PB_ZY 14
      addvarvar PB_ZY PB_T2
      addvar PB_ZA 1024                   // facing the bot
      andvar PB_ZA 2047
      setvar PB_ZS -1
      updatesector PB_ZX PB_ZY PB_ZS
      setvar PB_FOUND 0
      ifvarg PB_ZS -1 cansee PB_ZX PB_ZY PB_ZZ PB_ZS PB_T1 PB_T2 PB_ZZ PB_T5 PB_FOUND
      ifvare PB_FOUND 0
      {
        getplayer[THISACTOR].posx PB_ZX
        getplayer[THISACTOR].posy PB_ZY
        getplayer[THISACTOR].posz PB_ZZ
        getplayer[THISACTOR].cursectnum PB_ZS
        subvarvar PB_T1 PB_ZX
        subvarvar PB_T2 PB_ZY
        getangle PB_ZA PB_T1 PB_T2
      }
    }
  }
ends

state pb_zoomtick // APLAYER, every tic: the close-up counts down and keeps facing the bot
  ifvarg PB_ZOOM 0
  {
    subvar PB_ZOOM 1
    getactor[PB_ZB].statnum PB_T3
    ifvarl PB_T3 1024
    {
      getactor[PB_ZB].x PB_T1
      getactor[PB_ZB].y PB_T2
      subvarvar PB_T1 PB_ZX
      subvarvar PB_T2 PB_ZY
      getangle PB_ZA PB_T1 PB_T2
    }
  }
ends

state pb_redmark // the red team's marker (WindyCityJess, 2026-11-25): a PB_REDMARK sprite spawned once per red, that
                 // follows its head (the marker's own code, below the actors)
  ifvare PB_MARK 0
  {
    setvar PB_MARK 1
    espawn PB_REDMARK
    ifvarg RETURN -1
    {
      setactor[RETURN].owner THISACTOR
      setactor[RETURN].cstat 0
      setactor[RETURN].xrepeat 24
      setactor[RETURN].yrepeat 24
    }
  }
ends

state pb_spawnwave // APLAYER, every two minutes (WindyCityJess, 2026-11-24): four paint pickups (PB_PAINTBOX) on random
                   // tour points, while fewer than eight lie about
  setvar PB_T6 0
  for PB_T1 spritesofstatus 1 { getactor[PB_T1].picnum PB_T3 ifvare PB_T3 PB_PAINTBOX addvar PB_T6 1 }
  ifvarl PB_T6 8
  {
    setvar PB_BEST 0
    for PB_T1 spritesofstatus 7 addvar PB_BEST 1
    ifvarg PB_BEST 0
    {
      setvar PB_T6 0
      whilevarn PB_T6 4
      {
        setvarvar PB_T5 PB_BEST
        subvar PB_T5 1
        randvarvar PB_T4 PB_T5       // 0..count-1: the k-th locator (randvar takes a constant)
        setvar PB_TGT -1
        for PB_T1 spritesofstatus 7
        {
          ifvare PB_T4 0 ifvare PB_TGT -1 setvarvar PB_TGT PB_T1
          subvar PB_T4 1
        }
        ifvarn PB_TGT -1
        {
          espawn PB_PAINTBOX
          ifvarg RETURN -1
          {
            getactor[PB_TGT].x PB_T1
            getactor[PB_TGT].y PB_T2
            getactor[PB_TGT].z PB_T3
            getactor[PB_TGT].sectnum PB_T5
            setactor[RETURN].x PB_T1
            setactor[RETURN].y PB_T2
            setactor[RETURN].z PB_T3
            changespritesect RETURN PB_T5
            setactor[RETURN].xrepeat 24
            setactor[RETURN].yrepeat 24
            setactor[RETURN].cstat 0
          }
        }
        addvar PB_T6 1
      }
    }
  }
ends

'''

B = '''// MiSTer game (make_pbgame.py): the opposing actors' leading "fall": gravity, the path while cruising
state pb_redchase // (after the OPPOSINGTEAM actions: it names PB_OTHERCRUZING)
                  // a red in its attack: it keeps the attack while the human stays in sight and it can move;
                  // 90 tics without a sight, or 40 tics stuck, and it is back on the tour toward him (PB_COOL
                  // keeps it there four seconds before the next sight starts the attack again)
  ifcansee setvar PB_SEEN 0
  else addvar PB_SEEN 1
  ifnotmoving addvar PB_STUCK 1
  else setvar PB_STUCK 0
  setvar PB_FOUND 0
  ifvarg PB_SEEN 90 setvar PB_FOUND 1
  ifvarg PB_STUCK 40 setvar PB_FOUND 1
  ifvare PB_FOUND 1
  {
    setvar PB_SEEN 0
    setvar PB_STUCK 0
    setvar PB_COOL 120
    setvar PB_NEXT 0
    action PB_OTHERCRUZING
    move PB_PATHVEL geth
  }
ends

state pb_otherfall
  fall
  ifvarg PB_COOL 0 subvar PB_COOL 1
  ifaction PB_OTHERCRUZING
  {
    ifvare PB_ROLE 1
    {
      state pb_guard
      ifvare PB_HOLD 1 move 0
      else move PB_PATHVEL geth
    }
    else
    {
      state pb_steer
      move PB_PATHVEL geth
    }
  }
ends

'''

def count_test(names, var):
    out = ''
    for i, nm in enumerate(names):
        out += ('        ' if i == 0 else '        else ') + 'ifvare PB_T3 %s addvar %s 1\n' % (nm, var)
    return out

APLAYER = '''actor APLAYER 100 PCRUZING // MiSTer game (make_pbgame.py): the teams' count and the round's end
  state pb_human
  addvar PB_TIC 1
  ifvarg PB_TIC 14
  {
    setvar PB_TIC 0
    state pb_humanspot
    setvar PB_REDLEFT 0
    setvar PB_BLUELEFT 0
    for PB_T1 spritesofstatus 1
    {
      getactorvar[PB_T1].PB_OUT PB_T2
      ifvare PB_T2 0
      {
        getactor[PB_T1].picnum PB_T3
''' + count_test(OPP, 'PB_REDLEFT') + count_test(FRI, 'PB_BLUELEFT').replace('        ifvare', '        else ifvare', 1) + '''      }
    }
    ifvare PB_ROUND 0 ifvare PB_REDLEFT 0
    {
      setvar PB_ROUND 1
      quote 191
      endofgame 150
    }
  }
enda'''

TAIL = '''

// ---- MiSTer game (make_pbgame.py): the HUD's team count, the round's start
// the engine's bullet-hit and landing sounds (it asks for them; the GRP has the paint sounds)
definesound 2 SPLAT.VOC -32 0 4 0 100
definesound 42 STEPS.VOC -32 0 4 0 100
onevent EVENT_ENTERLEVEL
  setvar PB_ROUND 0
  setvar PB_TIC 0
  setuserdef[THISACTOR].display_bonus_screen 0
  // the map's bots start as sleeping actors (status 2, woken on sight); the exe's teams moved
  // from the whistle: wake them all
  for PB_T1 spritesofstatus 2
  {
    getactor[PB_T1].picnum PB_T3
    state pb_isbot
    ifvare PB_FOUND 1 changespritestat PB_T1 1
  }
  // both teams share one camo sprite with a blue armband and the maps give every bot pal 0; the exe
  // drew the red team with LOOKUP.DAT's pal 2, the lookup that turns only the blue band red
  for PB_T1 spritesofstatus 1
  {
    getactor[PB_T1].picnum PB_T3
    setvar PB_FOUND 0
    ifvare PB_T3 OPPOSINGTEAM setvar PB_FOUND 1
    ifvare PB_T3 OPPOSINGTEAM2 setvar PB_FOUND 1
    ifvare PB_T3 OPPOSINGTEAM3 setvar PB_FOUND 1
    ifvare PB_T3 OPPOSINGTEAM4 setvar PB_FOUND 1
    ifvare PB_T3 OPPOSINGTEAM5 setvar PB_FOUND 1
    ifvare PB_T3 OPPOSINGTEAM6 setvar PB_FOUND 1
    ifvare PB_T3 OPPOSINGTEAM7 setvar PB_FOUND 1
    ifvare PB_FOUND 1 setactor[PB_T1].pal 2
  }
  // the squad's slots behind the human (pb_steerfall), the red base (tile 3744, the blue team's target) they are
  // measured from, and the human's place on the tour for the first tics
  setvar PB_T2 0
  for PB_T1 spritesofstatus 1
  {
    getactor[PB_T1].picnum PB_T3
    setvar PB_FOUND 0
''' + '\n'.join('    ifvare PB_T3 %s setvar PB_FOUND 1' % nm for nm in FRI) + '''
    ifvare PB_FOUND 1 { setactorvar[PB_T1].PB_SLOT PB_T2 addvar PB_T2 1 ifvarg PB_T2 6 setvar PB_T2 0 }
  }
  setvar PB_RBX 0
  setvar PB_RBY 0
  setvar PB_BBX 0
  setvar PB_BBY 0
  for PB_T1 allsprites
  {
    getactor[PB_T1].picnum PB_T3
    ifvare PB_T3 3744 { getactor[PB_T1].x PB_RBX getactor[PB_T1].y PB_RBY }
    ifvare PB_T3 3747 { getactor[PB_T1].x PB_BBX getactor[PB_T1].y PB_BBY }
  }
  // the guards (pb_guard, WindyCityJess 2026-11-24): the two of each team nearest their own flag; the rest play the field
  for PB_T1 spritesofstatus 1 setactorvar[PB_T1].PB_ROLE 0
  setvar PB_T6 0
  whilevarn PB_T6 4
  {
    setvar PB_BEST 2000000000
    setvar PB_TGT -1
    for PB_T1 spritesofstatus 1
    {
      getactor[PB_T1].picnum PB_T3
      setvar PB_FOUND 0
      ifvarl PB_T6 2
      {
        ifvare PB_T3 OPPOSINGTEAM setvar PB_FOUND 1
        ifvare PB_T3 OPPOSINGTEAM2 setvar PB_FOUND 1
        ifvare PB_T3 OPPOSINGTEAM3 setvar PB_FOUND 1
        ifvare PB_T3 OPPOSINGTEAM4 setvar PB_FOUND 1
        ifvare PB_T3 OPPOSINGTEAM5 setvar PB_FOUND 1
        ifvare PB_T3 OPPOSINGTEAM6 setvar PB_FOUND 1
        ifvare PB_T3 OPPOSINGTEAM7 setvar PB_FOUND 1
      }
      else
      {
        ifvare PB_T3 FRIENDLYGUY setvar PB_FOUND 1
        ifvare PB_T3 FRIENDLYTEAM2 setvar PB_FOUND 1
        ifvare PB_T3 FRIENDLYTEAM3 setvar PB_FOUND 1
        ifvare PB_T3 FRIENDLYTEAM4 setvar PB_FOUND 1
        ifvare PB_T3 FRIENDLYTEAM5 setvar PB_FOUND 1
        ifvare PB_T3 FRIENDLYTEAM6 setvar PB_FOUND 1
        ifvare PB_T3 FRIENDLYTEAM7 setvar PB_FOUND 1
      }
      ifvare PB_FOUND 1
      {
        getactorvar[PB_T1].PB_ROLE PB_T2
        ifvare PB_T2 0
        {
          getactor[PB_T1].x PB_T4
          getactor[PB_T1].y PB_T5
          ifvarl PB_T6 2 { subvarvar PB_T4 PB_RBX subvarvar PB_T5 PB_RBY }
          else { subvarvar PB_T4 PB_BBX subvarvar PB_T5 PB_BBY }
          ifvarl PB_T4 0 mulvar PB_T4 -1
          ifvarl PB_T5 0 mulvar PB_T5 -1
          addvarvar PB_T4 PB_T5
          ifvarvarl PB_T4 PB_BEST { setvarvar PB_BEST PB_T4 setvarvar PB_TGT PB_T1 }
        }
      }
    }
    ifvarn PB_TGT -1 setactorvar[PB_TGT].PB_ROLE 1
    addvar PB_T6 1
  }
  setvar PB_WAVE 0
  setvar PB_ZOOM 0
  state pb_human
  state pb_humanspot
endevent
onevent EVENT_DISPLAYREST
  gametext STARTALPHANUM 8 24 192 0 0 0 0 0 319 199
  digitalnumber DIGITALNUM 40 24 PB_REDLEFT 0 0 0 0 0 319 199
  gametext STARTALPHANUM 264 24 193 0 0 0 0 0 319 199
  digitalnumber DIGITALNUM 300 24 PB_BLUELEFT 0 0 0 0 0 319 199
endevent

// a paint pickup (pb_spawnwave, WindyCityJess 2026-11-24): 25 paintballs to the human who walks over it
actor PB_PAINTBOX 0
  fall
  ifvare PB_SHOP 1 break
  ifpdistl 844 ifp pfacing ifcount 6 ifp palive
  {
    getplayer[THISACTOR].ammo_amount 1 PB_T1
    addvar PB_T1 25
    ifvarg PB_T1 999 setvar PB_T1 999
    setplayer[THISACTOR].ammo_amount 1 PB_T1
    quote 194
    sound 399
    killit
  }
enda

actor PB_REDMARK 0 // the red team's marker: over the owner's head every tic; gone with the owner (out, asleep for
                   // good, deleted, or its slot reused by something that is not a red)
  getactor[THISACTOR].owner PB_T1
  setvar PB_FOUND 0
  ifvarg PB_T1 -1
  {
  getactor[PB_T1].picnum PB_T3
  ifvare PB_T3 OPPOSINGTEAM setvar PB_FOUND 1
  else ifvare PB_T3 OPPOSINGTEAM2 setvar PB_FOUND 1
  else ifvare PB_T3 OPPOSINGTEAM3 setvar PB_FOUND 1
  else ifvare PB_T3 OPPOSINGTEAM4 setvar PB_FOUND 1
  else ifvare PB_T3 OPPOSINGTEAM5 setvar PB_FOUND 1
  else ifvare PB_T3 OPPOSINGTEAM6 setvar PB_FOUND 1
  else ifvare PB_T3 OPPOSINGTEAM7 setvar PB_FOUND 1
  getactor[PB_T1].statnum PB_T2
  ifvarg PB_T2 2 setvar PB_FOUND 0          // deleted (MAXSTATUS), or not an actor
  getactorvar[PB_T1].PB_OUT PB_T2
  ifvare PB_T2 1 setvar PB_FOUND 0          // tagged out
  }
  ifvare PB_FOUND 0 killit
  else
  {
  getactor[PB_T1].x PB_T2
  getactor[PB_T1].y PB_T3
  getactor[PB_T1].z PB_T4
  getactor[PB_T1].yrepeat PB_T5
  getactor[PB_T1].picnum PB_T3
  gettiledata[PB_T3].ysize PB_T6
  mulvarvar PB_T5 PB_T6
  shiftvarl PB_T5 2           // the bot's height: the tile's rows * yrepeat * 4 (WindyCityJess, 2026-12-04: the guessed
                              // 60 rows put the marker at the waist; the team tiles are about twice that)
  subvarvar PB_T4 PB_T5
  subvar PB_T4 1024           // a gap over the head (a sprite's z is its bottom)
  getactor[PB_T1].sectnum PB_T5
  setactor[THISACTOR].x PB_T2
  setactor[THISACTOR].y PB_T3
  setactor[THISACTOR].z PB_T4
  changespritesect THISACTOR PB_T5
  cstat 0
  }
enda
'''

# the states before the first actor that calls them; pb_otherfall after the PB_OTHER actions
i = s.index('\nactor FRIENDLYGUY') + 1; s = s[:i] + A + s[i:]
i = s.index('\nactor OPPOSINGTEAM ') + 1; s = s[:i] + B + s[i:]
# the empty APLAYER make_pbmister.py left -> the round logic
s = sub1(r'actor APLAYER 100 PCRUZING\nenda[^\n]*', lambda m: APLAYER, s, 1)
# three hits and the player is out; a friendly's stray paintball registers (1) without hurting
s = sub1(r'defineprojectile 639 PROJ_EXTRA 5', 'defineprojectile 639 PROJ_EXTRA 34', s, 1)
s = sub1(r'defineprojectile 638 PROJ_EXTRA 0', 'defineprojectile 638 PROJ_EXTRA 1', s, 1)
s = s.rstrip('\n') + TAIL
open(P, 'w', newline='\r\n', encoding='latin1').write(s)
print('PAINT.CON: game added (%d lines)' % s.count('\n'))
