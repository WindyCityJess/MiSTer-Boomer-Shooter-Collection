"""patch_c8deadzone.py <jfcorr8 tree>: QOL.txt C6 for Corridor 8: a DEAD ZONE row on the Joystick Options page.
The game takes a stick as a key once it is pushed past a quarter of its travel (c8port.c, c8_padkeys); the row sets
that share: 10, 15, 20, 25 (as before), 30, 40 or 50 percent, one step up at each press (after 50 comes 10). Kept in
corr8.ini under [MISTER] as DEAD ZONE, next to INVERT LOOK. The log says "c8: stick dead zone N% (Joystick Options)"
at the start when it is not 25 and whenever it changes. Runs after patch_c8joy.py and patch_c8sticksens.py and
before patch_c8rename.py; idempotent.
WindyCityJess, 2026-12-17, developed with the assistance of AI."""
import os, sys
root = sys.argv[1]


def edit(rel, pairs):
    p = os.path.join(root, rel); s = open(p, encoding='utf-8', errors='replace', newline='').read(); crlf = '\r\n' in s
    for old, new in pairs:
        if crlf: old, new = old.replace('\n', '\r\n'), new.replace('\n', '\r\n')
        if new in s: continue
        assert s.count(old) == 1, f'{rel}: {old[:60]!r} x{s.count(old)}'
        s = s.replace(old, new)
    open(p, 'w', encoding='utf-8', newline='').write(s); print('patched', rel)


edit('src/readcfg.c', [
    ('''int c8_invertlook = 0;
''', '''int c8_invertlook = 0;
int c8_deadzone = 25;   // the sticks' dead zone, percent of the travel (Joystick Options: DEAD ZONE)
'''),
    ('''               c8_invertlook=atoi(tempBuf) != 0;
          }
     }
''', '''               c8_invertlook=atoi(tempBuf) != 0;
          }
     }
     if (hmiINIGetItemString(sInstance,"DEAD ZONE",tempBuf,16)) {
          if (strlen(tempBuf) > 0 && atoi(tempBuf) >= 5 && atoi(tempBuf) <= 60) {
               c8_deadzone=atoi(tempBuf);
          }
     }
'''),
    ('''          hmiINIWriteDecimal(sInstance,(WORD)c8_invertlook);
     }
''', '''          hmiINIWriteDecimal(sInstance,(WORD)c8_invertlook);
     }
     if (!hmiINILocateItem(sInstance,"DEAD ZONE")) {
          hmiINIAddItemDecimal(sInstance,"DEAD ZONE",(WORD)c8_deadzone,
                               strlen("DEAD ZONE")+4,16);
     }
     else {
          hmiINIWriteDecimal(sInstance,(WORD)c8_deadzone);
     }
'''),
])

edit('src/c8port.c', [
    ('''                if (raw > 26000 && v <= 8192) v = 8193;
''', '''                if (raw > 26000 && v <= c8_deadzone * 32767 / 100) v = c8_deadzone * 32767 / 100 + 1;
'''),
    ('''        int down = v > 8192;
''', '''        {   // Joystick Options: DEAD ZONE (patch_c8deadzone.py): said in the log when it is not 25 or changes
            static int last = 25;
            if (c8_deadzone != last) { buildprintf("c8: stick dead zone %d%% (Joystick Options)\\n", c8_deadzone); last = c8_deadzone; }
        }
        int down = v > c8_deadzone * 32767 / 100;
'''),
    ('''extern int c8_invertlook; // readcfg.c, [MISTER] INVERT LOOK
''', '''extern int c8_invertlook; // readcfg.c, [MISTER] INVERT LOOK
extern int c8_deadzone;   // readcfg.c, [MISTER] DEAD ZONE
'''),
])

edit('src/corr7men.c', [
    ('''     JMENU_INVERTLOOK,
     JMENU_EXIT,
''', '''     JMENU_INVERTLOOK,
     JMENU_DEADZONE,
     JMENU_EXIT,
'''),
    ('''extern int c8_invertlook;
''', '''extern int c8_invertlook;
extern int c8_deadzone;
static char joystickDeadZoneLabel[24]="DEAD ZONE  25";
'''),
    ('''     {1,MENUOPTION_BOOLEAN,"INVERT LOOK",0,0,0,0,FONT_BIGFONT},
     {1,MENUOPTION_LEFTJUST,"PREVIOUS MENU",0,0,0,0,FONT_BIGFONT}
},*joystickNames[NUMJOYSTICKOPTIONS];
''', '''     {1,MENUOPTION_BOOLEAN,"INVERT LOOK",0,0,0,0,FONT_BIGFONT},
     {1,MENUOPTION_LEFTJUST,joystickDeadZoneLabel,0,0,0,0,FONT_BIGFONT},
     {1,MENUOPTION_LEFTJUST,"PREVIOUS MENU",0,0,0,0,FONT_BIGFONT}
},*joystickNames[NUMJOYSTICKOPTIONS];
'''),
    ('''     joystickNames[JMENU_INVERTLOOK]->misc1=c8_invertlook;
     while (r) {
''', '''     joystickNames[JMENU_INVERTLOOK]->misc1=c8_invertlook;
     while (r) {
          sprintf(joystickDeadZoneLabel,"DEAD ZONE  %d",c8_deadzone);
'''),
    ('''               case JMENU_INVERTLOOK:
                    joystickNames[curJoystick]->misc1^=1;
                    break;
''', '''               case JMENU_INVERTLOOK:
                    joystickNames[curJoystick]->misc1^=1;
                    break;
               case JMENU_DEADZONE:   // 10, 15, 20, 25, 30, 40, 50, and round again
                    {
                         static const int steps[7]={10,15,20,25,30,40,50};
                         int k;
                         for (k=0 ; k < 7 && steps[k] <= c8_deadzone ; k++);
                         c8_deadzone=steps[k < 7 ? k : 0];
                    }
                    break;
'''),
])
print('c8 dead zone OK')
