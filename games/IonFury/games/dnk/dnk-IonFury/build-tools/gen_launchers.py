"""The launch scripts and menu entries of NAM, World War II GI and Platoon
Leader: Ion Fury's launch script (an add-on folder of its own, named after the
set) with the names changed. Platoon Leader runs in World War II GI's folder.
usage: gen_launchers.py <fury launch script> <out dir>"""
import sys, os
tpl = open(sys.argv[1], encoding='utf-8').read()
out = sys.argv[2]
games = [  # id, title, program-name stem, folder of the data, extra arguments
    ('NAM', 'NAM', 'nam', 'EDuke32_NAM'),
    ('WW2GI', 'WWII GI', 'ww2gi', 'EDuke32_WW2GI'),
    ('PLATOONL', 'WWII GI Platoon Leader', 'platoonl', 'EDuke32_WW2GI'),
    ('ZOMBIECRISIS', 'Zombie Crisis', 'zombiecrisis', 'EDuke32_ZOMBIECRISIS'),
    ('DUKEPLUS', 'DN3D DukePlus', 'dukeplus', 'EDuke32_DUKEPLUS', '-game_dir DukePlus -h dukeplus.def'),
    ('AWOL', 'AWOL', 'awol', 'EDuke32_AWOL'),
]
for gid, title, stem, folder, *extra in games:
    args = (' ' + extra[0]) if extra else ''
    s = tpl
    s = s.replace('# Ion Fury launcher (unofficial add-on to EDuke32_MiSTer). danik_hybrid_ports\n'
                  '# (Scripts/danik_hybrid_ports.sh) runs it when the EDuke32 core is loaded with\n'
                  '# the set name EDuke32_FURY (the menu entry _Other/dnk-Ion Fury.mgl), because\n'
                  '# this folder is named after that set, and stops it, with SIGTERM to the\n'
                  '# process group, when another core is loaded. It is EDuke32\'s own launch\n'
                  '# script with the names changed: the core is still EDuke32, the program is\n'
                  '# "fury" (EDuke32 built with FURY=1), in a folder of its own.\n',
                  f'# {title} launcher (unofficial add-on to EDuke32_MiSTer). danik_hybrid_ports\n'
                  f'# (Scripts/danik_hybrid_ports.sh) runs it when the EDuke32 core is loaded with\n'
                  f'# the set name EDuke32_{gid} (the menu entry _Other/dnk-{title}.mgl), because\n'
                  f'# this folder is named after that set, and stops it, with SIGTERM to the\n'
                  f'# process group, when another core is loaded. It is EDuke32\'s own launch\n'
                  f'# script with the names changed: the core is still EDuke32, the program is\n'
                  f'# "eduke32" (EDuke32 with the MiSTer changes of the Ion Fury add-on), and\n'
                  f'# the game runs in games/dnk/{folder}/.\n')
    assert s != tpl
    s = s.replace('SET="EDuke32_FURY"\nGAMEDIR="/media/fat/games/dnk/$SET"\nLOGDIR="/media/fat/logs/dnk/$SET"\nLOG="$LOGDIR/fury.log"',
                  f'SET="EDuke32_{gid}"\nGAMEDIR="/media/fat/games/dnk/{folder}"\nLOGDIR="/media/fat/logs/dnk/{folder}"\nLOG="$LOGDIR/{stem}.log"')
    s = s.replace('/media/usb[0-7]/games/dnk/"$SET"', f'/media/usb[0-7]/games/dnk/{folder}')
    s = s.replace('exec 9> /tmp/fury.lock', f'exec 9> /tmp/{stem}.lock')
    s = s.replace('/tmp/fury_nolaunch', f'/tmp/{stem}_nolaunch')
    s = s.replace('"$LOGDIR/fury.prev.log"', f'"$LOGDIR/{stem}.prev.log"')
    s = s.replace('RUNLOG=/tmp/fury.log', f'RUNLOG=/tmp/{stem}.log')
    s = s.replace('# the game to start, whatever was loaded: this folder has only Ion Fury',
                  f'# the game to start, whatever was loaded: {title}')
    s = s.replace('[ -f "$GAMEDIR/fury_env.sh" ] && . "$GAMEDIR/fury_env.sh"',
                  '[ -f "$GAMEDIR/eduke32_env.sh" ] && . "$GAMEDIR/eduke32_env.sh"')
    s = s.replace('# MiSTer (Ion Fury): the USB controller', '# MiSTer: the USB controller')
    s = s.replace('"$GAMEDIR/fury" -usecwd -nosetup', '"$GAMEDIR/eduke32" -usecwd -nosetup' + args)
    assert 'fury' not in s.lower().replace('ion fury add-on', ''), [l for l in s.splitlines() if 'fury' in l.lower()]
    d = os.path.join(out, f'EDuke32_{gid}')
    os.makedirs(d, exist_ok=True)
    open(os.path.join(d, 'danik_hybrid_launch.sh'), 'w', encoding='utf-8', newline='\n').write(s)
    open(os.path.join(out, f'dnk-{title}.mgl'), 'w', encoding='utf-8', newline='\n').write(
        f'<mistergamedescription><rbf>_Other/dnk/dnk-EDuke32</rbf><setname same_dir="1">EDuke32_{gid}</setname></mistergamedescription>\n')
open(os.path.join(out, 'eduke32_env.sh'), 'w', encoding='utf-8', newline='\n').write('export MISTER_HYBRID_MAXTICS=auto\n')
print('ok')
