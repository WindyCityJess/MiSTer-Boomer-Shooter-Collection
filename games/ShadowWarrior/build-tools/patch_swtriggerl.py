"""Shadow Warrior on the MiSTer (Danik's jfSW_MiSTer; WindyCityJess, written with AI assistance, 2026-12-04; Jess's
goal: every game function on the pad): L2 is Previous Weapon, the pair of Y's Next Weapon. The engine presses the
game's key for the left trigger (misterjoytriggerlkey, Witchaven/build-tools/patch_padtriggerl.py); config.c sets it
to the key bound to Previous_Weapon once the keys are loaded. Idempotent. usage: patch_swtriggerl.py <jfsw tree>"""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'src', 'config.c')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
old = '''      KeyboardKeys[f][0] = k1;
      KeyboardKeys[f][1] = k2;
   }
}
'''.replace('\n', nl)
new = '''      KeyboardKeys[f][0] = k1;
      KeyboardKeys[f][1] = k2;
   }
#ifdef MISTER_HYBRID
   // MiSTer: L2 presses the Previous Weapon key (misterjoytriggerlkey, the engine; patch_swtriggerl.py, 2026-12-04)
   { extern int misterjoytriggerlkey; misterjoytriggerlkey = KeyboardKeys[gamefunc_Previous_Weapon][0]; }
#endif
}
'''.replace('\n', nl)
if 'patch_swtriggerl.py' in s:
    print('config.c already')
else:
    assert s.count(old) == 1, ('config.c', s.count(old))
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s.replace(old, new))
    print('config.c patched')
