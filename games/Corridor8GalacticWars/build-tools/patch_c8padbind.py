"""patch_c8padbind.py <jfcorr8 tree>: QOL.txt C1 for Corridor 8: an in-game page for the pad's buttons.
Options > Controller Options > Joysticks > PAD BUTTONS lists R, B, A, L, Y, X and L2 with the action each has; A on a
row gives the button the next action: NOTHING, FIRE, USE, JUMP, CROUCH, STRAFE, RUN, NEXT WEAPON, PREVIOUS WEAPON,
CENTER VIEW. The house layout (patch_c8layout.py) is the default: R fire, B use, A jump, L crouch, Y next weapon,
X strafe, L2 previous weapon. Kept in corr8.ini under [MISTER] as PAD R .. PAD L2. Select (the map), Start, the
stick clicks and the sticks keep their jobs. The log says "c8: pad buttons R a B b ..." when the layout is not the
default or changes. Runs after patch_c8layout.py and patch_c8deadzone.py, before patch_c8rename.py; idempotent.
WindyCityJess, 2026-12-17, developed with the assistance of AI."""
import os, re, sys
root = sys.argv[1]


def load(rel):
    p = os.path.join(root, rel)
    return p, open(p, encoding='utf-8', errors='replace', newline='').read()


def rep(s, old, new, rel):
    if '\r\n' in s:
        old, new = old.replace('\n', '\r\n'), new.replace('\n', '\r\n')
    assert s.count(old) == 1, f'{rel}: {old[:60]!r} x{s.count(old)}'
    return s.replace(old, new)


# ---- readcfg.c: the setting ----
p, s = load('src/readcfg.c')
if 'c8_padbind' not in s:
    s = rep(s, '''int c8_deadzone = 25;''', '''int c8_padbind[7] = { 1, 2, 3, 4, 7, 5, 8 };   // the action of R, B, A, L, Y, X, L2 (Joystick Options: PAD BUTTONS; c8port.c)
static char *c8_padbindItem[7] = { "PAD R", "PAD B", "PAD A", "PAD L", "PAD Y", "PAD X", "PAD L2" };
int c8_deadzone = 25;''', 'readcfg.c')
    s = rep(s, '''     if (hmiINIGetItemString(sInstance,"DEAD ZONE",tempBuf,16)) {''', '''     {
          int  k;

          for (k=0 ; k < 7 ; k++) {
               if (hmiINIGetItemString(sInstance,c8_padbindItem[k],tempBuf,16)) {
                    if (strlen(tempBuf) > 0 && atoi(tempBuf) >= 0 && atoi(tempBuf) <= 9) {
                         c8_padbind[k]=atoi(tempBuf);
                    }
               }
          }
     }
     if (hmiINIGetItemString(sInstance,"DEAD ZONE",tempBuf,16)) {''', 'readcfg.c')
    s = rep(s, '''     if (!hmiINILocateItem(sInstance,"DEAD ZONE")) {''', '''     {
          int  k;

          for (k=0 ; k < 7 ; k++) {
               if (!hmiINILocateItem(sInstance,c8_padbindItem[k])) {
                    hmiINIAddItemDecimal(sInstance,c8_padbindItem[k],(WORD)c8_padbind[k],
                                         strlen(c8_padbindItem[k])+4,16);
               }
               else {
                    hmiINIWriteDecimal(sInstance,(WORD)c8_padbind[k]);
               }
          }
     }
     if (!hmiINILocateItem(sInstance,"DEAD ZONE")) {''', 'readcfg.c')
    open(p, 'w', encoding='utf-8', newline='').write(s); print('patched readcfg.c')

# ---- c8port.c: the buttons by the table ----
p, s = load('src/c8port.c')
if 'c8_padbind' not in s:
    nl = '\r\n' if '\r\n' in s else '\n'
    a = s.index('    for (k = 0; k < (int)(sizeof buttons / sizeof buttons[0]); k++) {')
    b = s.index('    // L3: run on / off (L3)')
    new = '''    {   // patch_c8padbind.py (2026-12-17): each button's action from c8_padbind[] (Joystick Options > PAD BUTTONS);
        // R B A L Y X L2 are joyb bits 2 3 4 5 6 7 10; Select (bit 8) stays the map
        static const int bits[7] = { 2, 3, 4, 5, 6, 7, 10 };
        static const int actkey[10] = { -1, KEYFIRE, KEYUSE, KEYJUMP, KEYCROUCH, KEYSTRAFE, KEYRUN, -1, -1, KEYCNTR };
        static int was[10], said[7] = { 1, 2, 3, 4, 7, 5, 8 };
        int act[10] = { 0 }, a2, p2;
        if (memcmp(said, c8_padbind, sizeof said)) {
            memcpy(said, c8_padbind, sizeof said);
            buildprintf("c8: pad buttons R %d B %d A %d L %d Y %d X %d L2 %d (Joystick Options, PAD BUTTONS)\\n", said[0], said[1], said[2], said[3], said[4], said[5], said[6]);
        }
        for (p2 = 0; p2 < 7; p2++) if (((b >> bits[p2]) & 1) && c8_padbind[p2] >= 1 && c8_padbind[p2] <= 9) act[c8_padbind[p2]] = 1;
        for (a2 = 1; a2 < 10; a2++) {
            if (act[a2] == was[a2]) continue;
            if (actkey[a2] >= 0) keystatus[(unsigned char)keys[actkey[a2]]] = act[a2];
            else if (act[a2]) {   // 7 the next weapon, 8 the previous
                int ps = PLR_getPlayerSprite(myconnectindex);
                int step = a2 == 7 ? 1 : MAXWEAPONS - 1;
                if (ps >= 0) {
                    WEP_changeWeapon((currentWeapon[ps] + step) % MAXWEAPONS);
                    buildprintf("c8: weapon %d (Y / L2)\\n", (currentWeapon[ps] + step) % MAXWEAPONS);
                }
            }
            was[a2] = act[a2];
        }
        if (changed & (1 << 8)) keystatus[(unsigned char)keys[KEYMAP]] = (b >> 8) & 1;
    }
'''.replace('\n', nl)
    s = s[:a] + new + s[b:]
    s = rep(s, '''extern int c8_deadzone;   // readcfg.c, [MISTER] DEAD ZONE
''', '''extern int c8_deadzone;   // readcfg.c, [MISTER] DEAD ZONE
extern int c8_padbind[7]; // readcfg.c, [MISTER] PAD R .. PAD L2
''', 'c8port.c')
    open(p, 'w', encoding='utf-8', newline='').write(s); print('patched c8port.c')

# ---- corr7men.c: the page ----
p, s = load('src/corr7men.c')
if 'MEN_padButtons' not in s:
    s = rep(s, '''     JMENU_DEADZONE,
     JMENU_EXIT,
''', '''     JMENU_DEADZONE,
     JMENU_PADBUTTONS,
     JMENU_EXIT,
''', 'corr7men.c')
    s = rep(s, '''     {1,MENUOPTION_LEFTJUST,joystickDeadZoneLabel,0,0,0,0,FONT_BIGFONT},
''', '''     {1,MENUOPTION_LEFTJUST,joystickDeadZoneLabel,0,0,0,0,FONT_BIGFONT},
     {1,MENUOPTION_LEFTJUST,"PAD BUTTONS",0,0,0,0,FONT_BIGFONT},
''', 'corr7men.c')
    s = rep(s, '''},*joystickNames[NUMJOYSTICKOPTIONS];
''', '''},*joystickNames[NUMJOYSTICKOPTIONS];

// MiSTer (patch_c8padbind.py, 2026-12-17): the PAD BUTTONS page: the action of each of the pad's buttons
// (the small font: eight rows of the big one ran into the status bar)
#define   NUMPADBUTTONOPTIONS 8
extern int c8_padbind[7];
int  curPadButton;
static char padButtonLabel[7][40];
static char *padButtonName[7]={"R","B","A","L","Y","X","L2"};
static char *padActionName[10]={"NOTHING","FIRE","USE","JUMP","CROUCH","STRAFE","RUN","NEXT WEAPON","PREV WEAPON","CENTER VIEW"};
struct menuOption padButtonNamesArr[NUMPADBUTTONOPTIONS]={
     {1,MENUOPTION_LEFTJUST,padButtonLabel[0],0,0,0,0,FONT_SMALLFONT},
     {1,MENUOPTION_LEFTJUST,padButtonLabel[1],0,0,0,0,FONT_SMALLFONT},
     {1,MENUOPTION_LEFTJUST,padButtonLabel[2],0,0,0,0,FONT_SMALLFONT},
     {1,MENUOPTION_LEFTJUST,padButtonLabel[3],0,0,0,0,FONT_SMALLFONT},
     {1,MENUOPTION_LEFTJUST,padButtonLabel[4],0,0,0,0,FONT_SMALLFONT},
     {1,MENUOPTION_LEFTJUST,padButtonLabel[5],0,0,0,0,FONT_SMALLFONT},
     {1,MENUOPTION_LEFTJUST,padButtonLabel[6],0,0,0,0,FONT_SMALLFONT},
     {1,MENUOPTION_LEFTJUST,"PREVIOUS MENU",0,0,0,0,FONT_SMALLFONT}
},*padButtonNames[NUMPADBUTTONOPTIONS];
''', 'corr7men.c')
    s = rep(s, '''          joystickNames[i]=&joystickNamesArr[i];
''', '''          joystickNames[i]=&joystickNamesArr[i];
     }
     for (i=0 ; i < NUMPADBUTTONOPTIONS ; i++) {
          padButtonNames[i]=&padButtonNamesArr[i];
''', 'corr7men.c')
    s = rep(s, '''int
MEN_joystickOptions(void)
{
''', '''int
MEN_padButtons(void)
{
     int  i,
          pic=0,
          r=1;

     while (r) {
          for (i=0 ; i < 7 ; i++) {
               sprintf(padButtonLabel[i],"%-2s  %s",padButtonName[i],
                       padActionName[c8_padbind[i] >= 0 && c8_padbind[i] <= 9 ? c8_padbind[i] : 0]);
          }
          pic=menuBackgroundPic;
          r=MEN_doMenu(&curPadButton,NUMPADBUTTONOPTIONS,pic,
                       "PAD BUTTONS",padButtonNames);
          if (r) {
               if (curPadButton < 7) {
                    c8_padbind[curPadButton]=(c8_padbind[curPadButton]+1)%10;
               }
               else {
                    r=0;
               }
          }
     }
     return(r);
}

int
MEN_joystickOptions(void)
{
''', 'corr7men.c')
    s = rep(s, '''               case JMENU_EXIT:
                    r=0;
                    break;
               }
          }
     }
     c8_invertlook=joystickNames[JMENU_INVERTLOOK]->misc1;''', '''               case JMENU_PADBUTTONS:
                    MEN_padButtons();
                    break;
               case JMENU_EXIT:
                    r=0;
                    break;
               }
          }
     }
     c8_invertlook=joystickNames[JMENU_INVERTLOOK]->misc1;''', 'corr7men.c')
    open(p, 'w', encoding='utf-8', newline='').write(s); print('patched corr7men.c')
print('c8 pad buttons OK')
