"""Corridor 8: the prototype's source still carries the names of Corridor 7, the game it grew out of
(CORR7.C, corr7gam.c, corr7.h, "for Corridor 7" in every file head, CORR7.INI). As the last step of
q_c8full.sh (after every patch, which all find the original names) the generated tree takes the
game's own name: the files corr7*.c / .h / .def become corr8*, the includes and CMakeLists.txt follow,
the texts say Corridor 8, and the settings file is CORR8.INI (DSN_iniFile in c8design.c: CORR7.INI of
the original data when there is no CORR8.INI).
usage: patch_c8rename.py <tree>   (on a fresh tree, after all the other patches)
WindyCityJess, 2026-12-15, developed with the assistance of AI."""
import os, re, sys
t = sys.argv[1]; src = os.path.join(t, 'src')

def fix(text):
    text = text.replace('#define   GAMEINIFILE         "CORR7.INI"',
                        'const char *DSN_iniFile(void);   // c8design.c: CORR8.INI, else the original data\'s CORR7.INI\n'
                        '#define   GAMEINIFILE         ((char *)DSN_iniFile())')
    text = text.replace('Corridor 7', 'Corridor 8').replace('CORRIDOR 7', 'CORRIDOR 8')
    text = text.replace('c7cntrl.h', 'c8cntrl.h').replace('C7CNTRL.H', 'C8CNTRL.H')
    text = re.sub(r'corr7', 'corr8', text)
    text = re.sub(r'CORR7', 'CORR8', text)
    return text

names = sorted(os.listdir(src))
for f in names:
    if not f.endswith(('.c', '.h', '.def')):
        continue
    p = os.path.join(src, f)
    s = open(p, encoding='latin1', newline='').read()
    n = fix(s)
    if f == 'mister_port.c':   # the original data the player copies is still named CORR7.INI
        n = n.replace('LOGO.SMK, CORR8.INI,', 'LOGO.SMK, CORR" "7.INI,')
    if n != s:
        open(p, 'w', encoding='latin1', newline='').write(n)
moved = 0
for f in names:
    if f.startswith('corr7') and f.endswith(('.c', '.h', '.def')):
        os.rename(os.path.join(src, f), os.path.join(src, 'corr8' + f[5:])); moved += 1
    elif f == 'c7cntrl.h':
        os.rename(os.path.join(src, f), os.path.join(src, 'c8cntrl.h')); moved += 1
p = os.path.join(t, 'CMakeLists.txt'); s = open(p).read()
s2 = s.replace('src/corr7', 'src/corr8')
if s2 != s:
    open(p, 'w').write(s2)
left = [f for f in os.listdir(src) if 'corr7' in f.lower() or f.lower().startswith('c7')]
if left or 'GAMEINIFILE         ((char *)DSN_iniFile())' not in open(os.path.join(src, 'corr8.h'), encoding='latin1').read():
    sys.exit('patch_c8rename: not complete: %s' % left)
print('patch_c8rename: %d files renamed' % moved)
