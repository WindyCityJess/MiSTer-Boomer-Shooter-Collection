"""A launch script and menu entry for a game on the jfSW core, from jfSW's own
launch script: <id> <title> <program> <log stem>.
usage: gen_jf_launcher.py <jfsw launch script> <out dir> <ID> <Title> <program> <stem>"""
import sys, os
tpl = open(sys.argv[1], encoding='utf-8').read().replace('\r\n', '\n')
out, gid, title, prog, stem = sys.argv[2:7]
s = tpl
s = s.replace("# jfSW (Shadow Warrior) launcher. danik_hybrid_ports (Scripts/danik_hybrid_ports.sh)\n# runs it when the jfSW core is loaded (also with a game's set name, from\n# its menu entry: MISTER_HYBRID_SET, which the game reads) and stops it, with\n# SIGTERM to the process group, when another core is loaded.\n",
              f"# {title} launcher (unofficial add-on to jfSW_MiSTer): danik_hybrid_ports\n# (Scripts/danik_hybrid_ports.sh) runs it when the jfSW core is loaded with the\n# set name jfSW_{gid} (the menu entry _Other/dnk-{title}.mgl), because this\n# folder is named after that set, and stops it, with SIGTERM to the process\n# group, when another core is loaded. It is jfSW's own launch script with the\n# names changed: the core is still jfSW, the program is {prog} (JonoF's port\n# of the game on the MiSTer branch of his Build engine), in a folder of its own.\n")
s = s.replace('CORE="jfSW"\nGAMEDIR="/media/fat/games/dnk/$CORE"\nLOGDIR="/media/fat/logs/dnk/$CORE"\nLOG="$LOGDIR/jfsw.log"',
              f'CORE="jfSW"\nSET="jfSW_{gid}"\nGAMEDIR="/media/fat/games/dnk/$SET"\nLOGDIR="/media/fat/logs/dnk/$SET"\nLOG="$LOGDIR/{stem}.log"')
s = s.replace('/media/usb[0-7]/games/dnk/"$CORE"', '/media/usb[0-7]/games/dnk/"$SET"')
s = s.replace('exec 9> /tmp/jfsw.lock', f'exec 9> /tmp/{stem}.lock').replace('/tmp/jfsw_nolaunch', f'/tmp/{stem}_nolaunch')
s = s.replace('"$LOGDIR/jfsw.prev.log"', f'"$LOGDIR/{stem}.prev.log"').replace('RUNLOG=/tmp/jfsw.log', f'RUNLOG=/tmp/{stem}.log')
s = s.replace('export MISTER_HYBRID_CORE="$CORE"\n', f'export MISTER_HYBRID_CORE="$CORE"\n# the game to start, whatever was loaded: this folder has only {title}\nexport MISTER_HYBRID_SET="$SET"\n# the env file eduke32_env.sh (MISTER_HYBRID_* switches) is read in the loop below, at every start\n')
# the env file is read inside the restart loop: a Reset or a reload from the menu starts the game
# again in the same launcher process and must pick up an edit (2026-11-18, patch_launcher_env.py)
s = s.replace('    export MISTER_HYBRID_RESET="$RESET"\n', '    export MISTER_HYBRID_RESET="$RESET"\n'
              "    # the set's switches, read at every start: a Reset or a reload from the\n"
              '    # menu starts the game again in here and picks up an edit (2026-11-18)\n'
              '    [ -f "$GAMEDIR/eduke32_env.sh" ] && . "$GAMEDIR/eduke32_env.sh"\n')
s = s.replace('"$GAMEDIR/jfSW" >> "$RUNLOG"', f'"$GAMEDIR/{prog}" >> "$RUNLOG"')
s = s.replace('grep -q "^$CORE" /tmp/CORENAME', 'grep -q "^$SET" /tmp/CORENAME')
for must in (f'SET="jfSW_{gid}"', f'"$GAMEDIR/{prog}"', 'MISTER_HYBRID_SET="$SET"', f'/tmp/{stem}.lock'):
    assert must in s, must
os.makedirs(out, exist_ok=True)
open(os.path.join(out, 'danik_hybrid_launch.sh'), 'w', encoding='utf-8', newline='\n').write(s)
open(os.path.join(out, f'dnk-{title}.mgl'), 'w', encoding='utf-8', newline='\n').write(f'<mistergamedescription><rbf>_Other/dnk/dnk-jfSW</rbf><setname same_dir="1">jfSW_{gid}</setname></mistergamedescription>\n')
print('ok')
