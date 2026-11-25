"""Hybrid launchers (2026-11-18): the set's env file (eduke32_env.sh /
fury_env.sh, the MISTER_HYBRID_* switches) is read inside the restart loop.
It was read once at the top, and a Reset (exit 44) or a reload of the core
from the MiSTer menu (exit 43) loops inside the same launcher process, so an
edit to the env file never reached the game until another core was loaded
in between (Jess started AWOL "from the menu" and the game still ran
without MISTER_HYBRID_2DASPECT=0).
usage: patch_launcher_env.py <danik_hybrid_launch.sh or gen_jf_launcher.py>...
(idempotent; the generator holds the launcher text as a string, same edit)"""
import re, sys

for p in sys.argv[1:]:
    s = open(p, encoding='utf-8', newline='').read()
    m = re.search(r'^\[ -f "\$GAMEDIR/(\w+_env\.sh)" \] && \. "\$GAMEDIR/\1"\n', s, re.M)
    if not m:
        print('no env line:', p); continue
    env = m.group(1)
    loop = '    export MISTER_HYBRID_RESET="$RESET"\n'
    if s.count(loop) != 1:
        print('no loop line:', p); continue
    s = s.replace(m.group(0), "# the set's %s (MISTER_HYBRID_* switches) is read in the loop below, at every start\n" % env)
    s = s.replace(loop, loop + "    # the set's switches, read at every start: a Reset or a reload from the\n"
                              "    # menu starts the game again in here and picks up an edit (2026-11-18)\n"
                              '    [ -f "$GAMEDIR/%s" ] && . "$GAMEDIR/%s"\n' % (env, env))
    open(p, 'w', encoding='utf-8', newline='').write(s); print('patched', p)
