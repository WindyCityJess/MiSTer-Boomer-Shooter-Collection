"""Extreme Paintbrawl on EDuke32 (MiSTer, 2026-11-20): the season on top of the round that
make_pbgame.py builds (runs after it; idempotent by the marker below).

What the DOS game (engine/game.exe, read with Ghidra and the LX loader) did, now in CON:
  the match     reach the enemy flag marker (tile 3744 for the blue team, within 150 units for the
                human, 350 for a bot) = CAPTURED THE FLAG, $1000 and 600 points; a red bot within
                350 of its marker (tile 3747) = FLAG WAS CAPTURED; all eight of a team tagged ends
                it too (TAGGED ALL ENEMIES / EVERYONE ON YOUR TEAM WAS TAGGED); every match pays
                $250 on top (the exe added it before writing RETURN.DAT)
  tagging       a red tagged by any blue paint: $75 and 100 points; a blue tagged: 100 points
                to red; the human tagged: switches to a teammate still in (takes its place on
                the field); none left = the match is lost
  the store     the Paint Keep before each match: paint $1 a ball in lots of ten (the exe's
                amount steps of 10 at $10), the four Sheridan markers the exe sold: PGP pump
                $100, EXC-68 $400, P68-AT $500, VM-68 $600 (its gun ids 2, 0, 1, 3); funds
                start at $1500 (the shell's figure); up/down (or Jump/Crouch) picks, Fire buys, Use (Open) plays
  the markers   the exe's per-gun hoppers were 12/40/75/75 balls between refills from the team's
                paint; here the gun's rate of fire changes (TOTALTIME 24/14/9/6) and the team's
                paint is the ammo count (capped at 999; the HUD flashes it under 100)
  the season    five matches, one an arena, in the order of USER.CON; funds, paint, marker,
                match number and points persist in eduke32.cfg (savegamevar/readgamevar)
Not ported: air (the exe loaded the count but never spent it), the ten-team schedule and
standings, free agents and salaries, the roster screen.
usage: make_pbseason.py <set folder>"""
import os, re, sys

SET = sys.argv[1]
P = os.path.join(SET, 'PAINT.CON')
MARK = '// ---- MiSTer season (make_pbseason.py)'
s = open(P, encoding='latin1').read().replace('\r\n', '\n')
assert '// ---- MiSTer game (make_pbgame.py)' in s, 'run make_pbgame.py first'
if MARK in s:
    print('already'); sys.exit(0)

OPP = ['OPPOSINGTEAM'] + ['OPPOSINGTEAM%d' % i for i in range(2, 8)]
FRI = ['FRIENDLYGUY'] + ['FRIENDLYTEAM%d' % i for i in range(2, 8)]
BLUEFLAG, REDFLAG = 3744, 3747          # the exe's base markers (tiles 0xea0 and 0xea3)
SK_FIRE, SK_OPEN = 1 << 2, 1 << 29

def chain(names, test, body, indent='      '):
    return '\n'.join((indent if i == 0 else indent + 'else ') + '%s %s %s' % (test, nm, body) for i, nm in enumerate(names)) + '\n'

HEAD = MARK + ''': the Paint Keep, the flags, the tags, five matches
gamevar PB_FUNDS 1500 0
gamevar PB_PAINT 100 0
gamevar PB_GUN 1 0
gamevar PB_MATCH 0 0
gamevar PB_POINTS 0 0
gamevar PB_OPPTS 0 0
gamevar PB_SHOP 0 0
gamevar PB_CUR 0 0
gamevar PB_LASTBITS 0 0
gamevar PB_LASTFV 0 0
gamevar PB_MSG 0 0
gamevar PB_MSGT 0 0
gamevar PB_OVER 0 0
gamevar PB_GRACE 0 0   // red hits the human shrugs off before a tag counts (WindyCityJess, 2026-12-04: 2 or 3)
gamevar PB_BFX 0 0
gamevar PB_BFY 0 0
gamevar PB_RFX 0 0
gamevar PB_RFY 0 0
gamevar PB_SX 0 0
gamevar PB_SY 0 0
gamevar PB_SZ 0 0
gamevar PB_SS 0 0
gamevar PB_TAKEN 0 2
gamevar PB_SAVED 0 0
gamevar PB_D1 0 0
gamevar PB_D2 0 0
gamevar PB_D3 0 0
gamevar PB_D4 0 0
definequote 200 PAINT KEEP
definequote 201 FUNDS $
definequote 202 PAINT
definequote 203 BUY 10 PAINTBALLS   $10
definequote 204 SHERIDAN PGP PUMP   $100
definequote 205 SHERIDAN EXC-68   $400
definequote 206 SHERIDAN P68-AT   $500
definequote 207 SHERIDAN VM-68   $600
definequote 208 PLAY THE MATCH
definequote 209 UP DOWN OR JUMP CROUCH PICK - FIRE BUYS - USE PLAYS
definequote 210 YOU DO NOT HAVE ENOUGH MONEY
definequote 211 YOU ALREADY OWN THAT MARKER
definequote 212 THANK YOU
definequote 213 MATCH
definequote 214 OF 5
definequote 215 YOU HAVE BEEN TAGGED - SWITCHING TO A TEAMMATE
definequote 216 REASON: EVERYONE ON YOUR TEAM WAS TAGGED
definequote 217 REASON: FLAG WAS CAPTURED
definequote 218 REASON: TAGGED ALL ENEMIES
definequote 219 REASON: CAPTURED THE FLAG
definequote 220 YOU WON - MONEY EARNED $
definequote 221 YOU LOST - MONEY EARNED $
definequote 228 DOWN - PRESS FIRE OR USE TO RESTART THE MATCH
definequote 229 CLOSE ONE - KEEP MOVING
definequote 222 SEASON OVER - A NEW ONE STARTS
definequote 223 MARKER
definequote 224 PTS
definequote 225 >
definequote 226 RED
definequote 227 BLUE
definequote 230 MATCH %d OF 5     FUNDS $%d
definequote 231 MARKER %d     PAINT %d
definequote 232 RED %d     FUNDS $%d     BLUE %d
definequote 240 -
definequote 241 -
definequote 242 -

state pb_gunstats // the marker's rate of fire (the exe's hoppers: 12/40/75/75 balls)
  setvar WEAPON1_TOTALTIME 14   // WindyCityJess, 2026-12-04: the paint guns fire faster (were 24, 14, 9, 6)
  setvar WEAPON1_FIREDELAY 3
  ifvare PB_GUN 2 setvar WEAPON1_TOTALTIME 9
  else ifvare PB_GUN 3 setvar WEAPON1_TOTALTIME 6
  else ifvare PB_GUN 4 { setvar WEAPON1_TOTALTIME 4 setvar WEAPON1_FIREDELAY 2 }
ends

state pb_save
  setvar PB_SAVED 1
  savegamevar PB_SAVED
  savegamevar PB_FUNDS
  savegamevar PB_PAINT
  savegamevar PB_GUN
  savegamevar PB_MATCH
  savegamevar PB_POINTS
ends

state pb_say // PB_T1: the quote, four seconds
  setvarvar PB_MSG PB_T1
  setvar PB_MSGT 120
ends

state pb_buygun // PB_T1: the marker 1..4, PB_T2: its price
  ifvarvare PB_GUN PB_T1 { setvar PB_T1 211 state pb_say }
  else ifvarvarl PB_FUNDS PB_T2 { setvar PB_T1 210 state pb_say }
  else
  {
    subvarvar PB_FUNDS PB_T2
    setvarvar PB_GUN PB_T1
    setvar PB_T1 212
    state pb_say
  }
ends

state pb_play // out of the Paint Keep: the paint is the ammo, the marker its rate
  setvar PB_SHOP 0
  randvar PB_GRACE 1 addvar PB_GRACE 2   // the reds need 3 or 4 hits on the human: the first 2 or 3 only splat
  setvar PB_MSGT 0
  state pb_gunstats
  setplayer[THISACTOR].max_ammo_amount 1 999   // the HUD flashes the count under a tenth of this
  setplayer[THISACTOR].ammo_amount 1 PB_PAINT
  state pb_save
ends

state pb_buy // the cursor's line
  ifvare PB_CUR 0
  {
    ifvarl PB_FUNDS 10 { setvar PB_T1 210 state pb_say }
    else { subvar PB_FUNDS 10 addvar PB_PAINT 10 setvar PB_T1 212 state pb_say }
  }
  else ifvare PB_CUR 1 { setvar PB_T1 1 setvar PB_T2 100 state pb_buygun }
  else ifvare PB_CUR 2 { setvar PB_T1 2 setvar PB_T2 400 state pb_buygun }
  else ifvare PB_CUR 3 { setvar PB_T1 3 setvar PB_T2 500 state pb_buygun }
  else ifvare PB_CUR 4 { setvar PB_T1 4 setvar PB_T2 600 state pb_buygun }
  else state pb_play
ends

state pb_redout // a red is out: the team's money and points (the exe: $75, 100 points a tag)
  addvar PB_FUNDS 75
  addvar PB_POINTS 100
  addlogvar PB_POINTS   // the log: a red tagged (by you or a blue)
ends

state pb_blueout // a blue is out: red's points
  addvar PB_OPPTS 100
  addlogvar PB_OPPTS   // the log: a blue tagged (evidence of the bots' fights)
ends

state pb_matchend // PB_T1: the reason quote, PB_T2: 1 won / 0 lost; $250 a match (the exe)
  ifvare PB_OVER 0
  {
    setvar PB_OVER 1
    addvar PB_FUNDS 250
    getplayer[THISACTOR].ammo_amount 1 PB_PAINT
    setvarvar PB_MSG PB_T1
    setvar PB_MSGT 150
    ifvare PB_T2 1 quote 220
    else quote 221
    addvar PB_MATCH 1
    ifvarg PB_MATCH 4 { setvar PB_MATCH 0 setvar PB_POINTS 0 }
    state pb_save
    endofgame 150
    ifvarn PB_MATCH 0 setuserdef[THISACTOR].eog 0   // endofgame alone ends the game (the menu); eog 0 = the next arena
  }
ends

state pb_near // PB_FOUND: PB_TX/PB_TY within PB_T5 of PB_T2/PB_T3 (a box, as the exe)
  setvar PB_FOUND 0
  setvarvar PB_T4 PB_T2
  subvarvar PB_T4 PB_TX
  ifvarl PB_T4 0 mulvar PB_T4 -1
  ifvarvarle PB_T4 PB_T5
  {
    setvarvar PB_T4 PB_T3
    subvarvar PB_T4 PB_TY
    ifvarl PB_T4 0 mulvar PB_T4 -1
    ifvarvarle PB_T4 PB_T5 setvar PB_FOUND 1
  }
ends

state pb_tagged // the human tagged: red scores; a teammate still in takes over, or the match is lost
  addvar PB_OPPTS 100
  setvar PB_FOUND 0
  for PB_T1 spritesofstatus 1
  {
    ifvare PB_FOUND 0
    {
      getactorvar[PB_T1].PB_OUT PB_T2
      ifvare PB_T2 0
      {
        getactor[PB_T1].picnum PB_T3
''' + chain(FRI, 'ifvare PB_T3', 'setvar PB_FOUND 1', '        ') + '''        ifvare PB_FOUND 1
        {
          setactorvar[PB_T1].PB_TAKEN 1
          setactorvar[PB_T1].PB_OUT 1
          getactor[PB_T1].x PB_TX
          getactor[PB_T1].y PB_TY
          getactor[PB_T1].z PB_T4
          getactor[PB_T1].sectnum PB_T6
          subvar PB_T4 8192
          setplayer[THISACTOR].posx PB_TX
          setplayer[THISACTOR].posy PB_TY
          setplayer[THISACTOR].posz PB_T4
          setplayer[THISACTOR].oposx PB_TX
          setplayer[THISACTOR].oposy PB_TY
          setplayer[THISACTOR].oposz PB_T4
          setplayer[THISACTOR].bobposx PB_TX
          setplayer[THISACTOR].bobposy PB_TY
          setplayer[THISACTOR].cursectnum PB_T6
          getplayer[THISACTOR].i PB_T5
          setactor[PB_T5].x PB_TX
          setactor[PB_T5].y PB_TY
          setactor[PB_T5].z PB_T4
          changespritesect PB_T5 PB_T6
          setactor[PB_T5].extra 100   // the teammate is fresh: paint never knocks the human down
          setplayer[THISACTOR].last_extra 100
          randvar PB_GRACE 1 addvar PB_GRACE 2   // the teammate gets the same grace
          setvar PB_T1 215
          state pb_say
        }
      }
    }
  }
  ifvare PB_FOUND 0 { getplayer[THISACTOR].i PB_T5 setactor[PB_T5].extra 100 setvar PB_T1 216 setvar PB_T2 0 state pb_matchend }
ends

'''

BOTTOP = '    ifvare PB_SHOP 1 { move 0 break }   // MiSTer season: the Paint Keep is open\n    ifvare PB_TAKEN 1 killit   // the human took this one\'s place\n'

APLAYER = '''actor APLAYER 100 PCRUZING // MiSTer game + season: the teams' count, the flags, the tags, the match's end
  ifdead   // Duke's APLAYER restarts the level from CON (resetplayer); without this a dead player only lies there
  {
    quote 228
    getinput[THISACTOR].bits PB_T1
    ifvarand PB_T1 4 resetplayerflags 9   // Fire; 1 = no menu, 8 = no quick-load prompt
    else ifhitspace resetplayerflags 9    // Use
    break
  }
  state pb_wakebots   // every bot runs every tic (make_pbgame.py): before the count below, before their own code
  state pb_human      // where the human is, for the teams (make_pbgame.py)
  ifvare PB_SHOP 1 break
  ifvarg PB_MSGT 0 subvar PB_MSGT 1
  state pb_zoomtick   // the close-up on the red that tagged him (make_pbgame.py)
  addvar PB_WAVE 1
  ifvarg PB_WAVE 3599 { setvar PB_WAVE 0 state pb_spawnwave }   // paint pickups every two minutes (make_pbgame.py)
  state pb_hitfix   // before ifhitweapon, which takes the hit
  ifhitweapon { ifwasweapon REDSHOT { ifvarg PB_GRACE 0 { subvar PB_GRACE 1 getplayer[THISACTOR].i PB_T5 setactor[PB_T5].extra 100 setvar PB_T1 229 state pb_say }   // a near miss: no tag yet
    else ifvare PB_OVER 0 { state pb_zoomstart state pb_tagged }   // the close-up first: it reads the shooter and his place
    else { getplayer[THISACTOR].i PB_T5 setactor[PB_T5].extra 100 } }   // after the match: no dying while it ends
    else ifwasweapon BLUESHOT { getplayer[THISACTOR].i PB_T5 setactor[PB_T5].extra 100 } }   // a teammate's ball in passing: no harm
  addvar PB_TIC 1
  ifvarg PB_TIC 14
  {
    setvar PB_TIC 0
    state pb_humanspot   // his place on the tour (make_pbgame.py)
    setvar PB_REDLEFT 0
    setvar PB_BLUELEFT 0
    for PB_T1 spritesofstatus 1
    {
      getactorvar[PB_T1].PB_OUT PB_T2
      ifvare PB_T2 0
      {
        getactor[PB_T1].picnum PB_T3
        setvar PB_FOUND 0
''' + chain(OPP, 'ifvare PB_T3', '{ addvar PB_REDLEFT 1 setvar PB_FOUND 2 }', '        ') + chain(FRI, 'ifvare PB_T3', '{ addvar PB_BLUELEFT 1 setvar PB_FOUND 1 }', '        ').replace('        ifvare', '        else ifvare', 1) + '''        // a bot within 350 of its team's flag marker (the exe's box)
        ifvare PB_FOUND 1
        {
          getactor[PB_T1].x PB_TX
          getactor[PB_T1].y PB_TY
          setvarvar PB_T2 PB_BFX
          setvarvar PB_T3 PB_BFY
          setvar PB_T5 350
          state pb_near
          ifvare PB_FOUND 1 { setvar PB_T1 219 setvar PB_T2 1 addvar PB_FUNDS 1000 addvar PB_POINTS 600 state pb_matchend }
        }
        else ifvare PB_FOUND 2
        {
          getactor[PB_T1].x PB_TX
          getactor[PB_T1].y PB_TY
          setvarvar PB_T2 PB_RFX
          setvarvar PB_T3 PB_RFY
          setvar PB_T5 350
          state pb_near
          ifvare PB_FOUND 1 { setvar PB_T1 217 setvar PB_T2 0 addvar PB_OPPTS 600 state pb_matchend }
        }
      }
    }
    // the human at the red flag (tile 3744). The exe's box was 150, but in Urban and Desert the flag is a
    // blocking sprite (clipdist 32 -> radius 128) and the player's clip radius is 164: 150 is unreachable
    getplayer[THISACTOR].posx PB_TX
    getplayer[THISACTOR].posy PB_TY
    setvarvar PB_T2 PB_BFX
    setvarvar PB_T3 PB_BFY
    setvar PB_T5 350   // the human's box, the bots' value
    state pb_near
    ifvare PB_FOUND 1 { setvar PB_T1 219 setvar PB_T2 1 addvar PB_FUNDS 1000 addvar PB_POINTS 600 state pb_matchend }
    ifvare PB_REDLEFT 0 { setvar PB_T1 218 setvar PB_T2 1 state pb_matchend }
    getplayer[THISACTOR].ammo_amount 1 PB_PAINT
  }
enda'''

TAIL = '''
onevent EVENT_DISPLAYROOMS   // the close-up on the red that tagged the human (pb_zoomstart, make_pbgame.py)
  ifvarg PB_ZOOM 0
  {
    setvarvar camerax PB_ZX
    setvarvar cameray PB_ZY
    setvarvar cameraz PB_ZZ
    setvarvar cameraang PB_ZA
    setvar camerahoriz 100
    setvarvar camerasect PB_ZS
  }
endevent
onevent EVENT_DISPLAYWEAPON
  ifvarg PB_ZOOM 0 setvar RETURN 1
endevent
onevent EVENT_DISPLAYCROSSHAIR
  ifvarg PB_ZOOM 0 setvar RETURN 1
endevent

// ---- MiSTer season (make_pbseason.py): the match's start, the Paint Keep's input and screen
onevent EVENT_NEWGAME
  readgamevar PB_SAVED
  ifvare PB_SAVED 1
  {
    readgamevar PB_FUNDS
    readgamevar PB_PAINT
    readgamevar PB_GUN
    readgamevar PB_MATCH
    readgamevar PB_POINTS
  }
  else { setvar PB_FUNDS 1500 setvar PB_PAINT 100 setvar PB_GUN 1 setvar PB_MATCH 0 setvar PB_POINTS 0 }
  ifvarl PB_GUN 1 setvar PB_GUN 1
  ifvarg PB_GUN 4 setvar PB_GUN 4
  ifvarl PB_MATCH 0 setvar PB_MATCH 0
  ifvarg PB_MATCH 4 setvar PB_MATCH 0
endevent
onevent EVENT_ENTERLEVEL
  setvar PB_OVER 0
  setvar PB_OPPTS 0
  setvar PB_SHOP 1
  setvar PB_CUR 0
  setvar PB_MSG 0
  setvar PB_MSGT 0
  setvar PB_LASTBITS -1
  setvar PB_LASTFV 1
  getuserdef[THISACTOR].level_number PB_MATCH
  setvar PB_BFX 0
  setvar PB_RFX 0
  for PB_T1 allsprites
  {
    getactor[PB_T1].picnum PB_T3
    ifvare PB_T3 %d { getactor[PB_T1].x PB_BFX getactor[PB_T1].y PB_BFY }
    ifvare PB_T3 %d { getactor[PB_T1].x PB_RFX getactor[PB_T1].y PB_RFY }
  }
  setplayer[THISACTOR].max_ammo_amount 1 999   // the HUD flashes the count under a tenth of this
  setplayer[THISACTOR].ammo_amount 1 PB_PAINT
  state pb_gunstats
endevent
onevent EVENT_PROCESSINPUT
  ifvare PB_SHOP 1
  {
    getinput[THISACTOR].bits PB_T1
    getinput[THISACTOR].fvel PB_T2
    setvarvar PB_T3 PB_T1
    xorvarvar PB_T3 PB_LASTBITS
    andvarvar PB_T3 PB_T1
    setvarvar PB_LASTBITS PB_T1
    ifvarg PB_T2 0 { ifvare PB_LASTFV 0 { subvar PB_CUR 1 ifvarl PB_CUR 0 setvar PB_CUR 5 } setvar PB_LASTFV 1 }
    else ifvarl PB_T2 0 { ifvare PB_LASTFV 0 { addvar PB_CUR 1 ifvarg PB_CUR 5 setvar PB_CUR 0 } setvar PB_LASTFV 1 }
    else setvar PB_LASTFV 0
    ifvarand PB_T3 1 { addvar PB_CUR 1 ifvarg PB_CUR 5 setvar PB_CUR 0 }   // jump: down the list
    ifvarand PB_T3 2 { subvar PB_CUR 1 ifvarl PB_CUR 0 setvar PB_CUR 5 }   // crouch: up
    ifvarand PB_T3 %d state pb_buy
    ifvarand PB_T3 %d state pb_play
    setinput[THISACTOR].fvel 0
    setinput[THISACTOR].svel 0
    setinput[THISACTOR].avel 0
    setinput[THISACTOR].bits 0
  }
endevent
onevent EVENT_DISPLAYREST   // numbers go through qsprintf: digitalnumber and gametext don't share a scale here
  ifvare PB_SHOP 1
  {
    gametext STARTALPHANUM 112 30 200 0 0 0 0 0 319 199
    setvarvar PB_D1 PB_MATCH
    addvar PB_D1 1
    qsprintf 240 230 PB_D1 PB_FUNDS
    gametext STARTALPHANUM 16 50 240 0 0 0 0 0 319 199
    qsprintf 241 231 PB_GUN PB_PAINT
    gametext STARTALPHANUM 16 62 241 0 0 0 0 0 319 199
    setvar PB_D2 0
    whilevarn PB_D2 6
    {
      setvar PB_D1 203
      addvarvar PB_D1 PB_D2
      setvarvar PB_D3 PB_D2
      mulvar PB_D3 12
      addvar PB_D3 84
      setvar PB_D4 12
      ifvarvare PB_D2 PB_CUR { setvar PB_D4 0 gametext STARTALPHANUM 24 PB_D3 225 0 0 0 0 0 319 199 }
      gametext STARTALPHANUM 40 PB_D3 PB_D1 PB_D4 0 0 0 0 319 199
      addvar PB_D2 1
    }
    gametext STARTALPHANUM 16 172 209 0 0 0 0 0 319 199
  }
  else
  {
    qsprintf 242 232 PB_REDLEFT PB_FUNDS PB_BLUELEFT
    gametext STARTALPHANUM 8 24 242 0 0 0 0 0 319 199
  }
  ifvarg PB_MSGT 0 gametext STARTALPHANUM 16 158 PB_MSG 0 0 0 0 0 319 199
endevent
''' % (BLUEFLAG, REDFLAG, SK_FIRE, SK_OPEN)

# 1. the season's globals, quotes and states before the first actor
i = s.index('\nactor FRIENDLYGUY') + 1; s = s[:i] + HEAD + s[i:]
# 2. every bot: frozen while the Paint Keep is open; gone when the human took its place
s, n = re.subn(r'^(actor (?:OPPOSINGTEAM\d?|FRIENDLYGUY|FRIENDLYTEAM\d) 2000[^\n]*\n)', lambda m: m.group(1) + BOTTOP, s, flags=re.M)
assert n == 12, n
# 3. a bot going out scores for the other team (before PB_OUT is set)
s, n = re.subn(r'\{ action PB_OTHERRETREAT setvar PB_OUT 1 \}', '{ ifvare PB_OUT 0 state pb_redout action PB_OTHERRETREAT setvar PB_OUT 1 }', s)
assert n == 14, n
s, n = re.subn(r'\{ action PB_PLAYERRETREAT setvar PB_OUT 1 \}', '{ ifvare PB_OUT 0 state pb_blueout action PB_PLAYERRETREAT setvar PB_OUT 1 }', s)
assert n == 10, n
# 4. the round's APLAYER (make_pbgame.py) -> the season's
i = s.index('actor APLAYER 100 PCRUZING'); j = s.index('\nenda', i) + 5
s = s[:i] + APLAYER + s[j:]
# 5. the round's HUD count event -> the season's screens (replaced whole)
i = s.index('onevent EVENT_DISPLAYREST'); j = s.index('endevent', i) + 8
s = s[:i] + s[j:]
s = s.rstrip('\n') + TAIL
open(P, 'w', newline='\r\n', encoding='latin1').write(s)
print('PAINT.CON: season added (%d lines)' % s.count('\n'))
