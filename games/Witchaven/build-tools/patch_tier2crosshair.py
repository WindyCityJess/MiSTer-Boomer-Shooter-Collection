"""TekWar, Witchaven, Witchaven II and Corridor 8 on the MiSTer, the jfbuild ports (WindyCityJess, written with AI
assistance, 2026-12-04; Jess: "Give all games a projected crosshair"): a small cross where the player's shot
would land. Right after the view is drawn, the shot is traced the way each game's weapons trace theirs (hitscan
from the camera of the frame at its angle, the pitch (100 - horiz) * 2000 like their guns; Witchaven II's shots
are level), the point it hits is projected to the screen with the renderer's arithmetic (the lateral and the
depth of the point in the camera's frame, halfxdimen and xdimenscale) and a cross is drawn there with
drawline256. Nothing is drawn when the trace finds nothing or the point is off the view. Idempotent.
usage: patch_tier2crosshair.py <tree> <wh|wh2|tekwar|c8>"""
import os, sys
root, game = sys.argv[1], sys.argv[2]

# the cross: camx, camy, camz (the eye), camang, camhoriz, the sector, the vertical vector, the sprite hidden
CROSS = '''%(ind)s{
%(ind)s    /* The projected crosshair (WindyCityJess, 2026-12-04): the cross where the shot would land, traced as the
%(ind)s       guns trace theirs from the camera of this frame, projected as the renderer projects a point */
%(ind)s    int mh_hitx, mh_hity, mh_hitz, mh_dx, mh_dy, mh_depth, mh_lat, mh_xdimen, mh_ydimen, mh_halfx, mh_xdsc;
%(ind)s    int mh_cos, mh_sin, mh_cvr, mh_svr, mh_horizpix, mh_sx, mh_sy, mh_s, mh_ang = (%(ang)s) & 2047;
%(ind)s    short mh_hitsect, mh_hitwall, mh_hitspr, mh_sect = %(sect)s;
%(ind)s    short mh_cstat = sprite[%(hide)s].cstat;
%(ind)s    sprite[%(hide)s].cstat |= 0x8000;
%(ind)s    if (mh_sect >= 0) updatesector(%(camx)s, %(camy)s, &mh_sect);
%(ind)s    if (mh_sect >= 0)
%(ind)s        hitscan(%(camx)s, %(camy)s, %(camz)s, mh_sect, sintable[(mh_ang + 512) & 2047], sintable[mh_ang],
%(ind)s                %(zvect)s, &mh_hitsect, &mh_hitwall, &mh_hitspr, &mh_hitx, &mh_hity, &mh_hitz, CLIPMASK1);
%(ind)s    else mh_hitsect = -1;
%(ind)s    sprite[%(hide)s].cstat = mh_cstat;
%(ind)s    if (mh_hitsect >= 0) {
%(ind)s        mh_xdimen = windowx2 - windowx1 + 1; mh_ydimen = windowy2 - windowy1 + 1; mh_halfx = mh_xdimen >> 1;
%(ind)s        mh_xdsc = scale(mh_xdimen, yxaspect, 320);
%(ind)s        mh_cos = sintable[(mh_ang + 512) & 2047]; mh_sin = sintable[mh_ang];
%(ind)s        mh_cvr = mulscale16(mh_cos, viewingrange); mh_svr = mulscale16(mh_sin, viewingrange);
%(ind)s        mh_dx = mh_hitx - (%(camx)s); mh_dy = mh_hity - (%(camy)s);
%(ind)s        mh_depth = dmulscale14(mh_dx, mh_cvr, mh_dy, mh_svr);
%(ind)s        if (mh_depth > 64) {
%(ind)s            mh_lat = dmulscale14(mh_dy, mh_cos, -mh_dx, mh_sin);
%(ind)s            mh_horizpix = scale((%(horiz)s) - 100, mh_xdsc, viewingrange) + (mh_ydimen >> 1);
%(ind)s            mh_sx = windowx1 + mh_halfx + scale(mh_lat, mh_halfx, mh_depth);
%(ind)s            mh_sy = windowy1 + mh_horizpix + (scale(mh_hitz - (%(camz)s), mh_xdsc, mh_depth) >> 13);
%(ind)s            mh_s = ydim / 200; if (mh_s < 1) mh_s = 1;
%(ind)s            if (mh_sx >= windowx1 + 16 && mh_sx <= windowx2 - 16 && mh_sy >= windowy1 + 16 && mh_sy <= windowy2 - 16) {
%(ind)s                drawline256((mh_sx - 12 * mh_s) << 12, mh_sy << 12, (mh_sx - 4 * mh_s) << 12, mh_sy << 12, %(col)s);
%(ind)s                drawline256((mh_sx + 4 * mh_s) << 12, mh_sy << 12, (mh_sx + 12 * mh_s) << 12, mh_sy << 12, %(col)s);
%(ind)s                drawline256(mh_sx << 12, (mh_sy - 12 * mh_s) << 12, mh_sx << 12, (mh_sy - 4 * mh_s) << 12, %(col)s);
%(ind)s                drawline256(mh_sx << 12, (mh_sy + 4 * mh_s) << 12, mh_sx << 12, (mh_sy + 12 * mh_s) << 12, %(col)s);
%(ind)s            }
%(ind)s        }
%(ind)s    }
%(ind)s}
'''

GAMES = {
    # Witchaven: whaven.c, after the weapons; the camera cposx.., the player's sprite hidden for the view as well
    'wh': ('src/whaven.c',
           '        drawmasks();\n        if( playerdie == 0)\n            drawweapons(plr);\n',
           dict(ind='        ', camx='cposx', camy='cposy', camz='cposz', ang='cang', horiz='choriz', sect='plr->sector',
                zvect='(100 - (choriz)) * 2000', hide='plr->spritenum', col='31')),
    # Witchaven II: the view at the player's position and horiz + jumphoriz; its shots are level (whani.c: daz2 = 0)
    'wh2': ('src/whaven.c',
            '          drawmasks();\n          if (playerdie == 0)\n               drawweapons(plr);\n',
            dict(ind='          ', camx='plr->x', camy='plr->y', camz='plr->z', ang='plr->ang', horiz='plr->horiz + jumphoriz',
                 sect='plr->sector', zvect='0', hide='plr->spritenum', col='31')),
    # TekWar: the single-player view (the split-screen one is left alone)
    'tekwar': ('src/tekgame.c',
               '               drawmasks();\n               tekdrawgun((syncbits[screenpeek]>>13)&15,screenpeek);\n',
               dict(ind='               ', camx='cposx', camy='cposy', camz='cposz', ang='cang', horiz='choriz',
                    sect='cursectnum[snum]', zvect='(100 - (choriz)) * 2000', hide='playersprite[snum]', col='31')),
    # Corridor 8: corr7eng.c, after the weapon
    'c8': ('src/corr7eng.c',
           '          drawmasks();\n          WEP_drawWeapon(snum,currentWeapon[snum],fireFrame[snum]);\n',
           dict(ind='          ', camx='renderX', camy='renderY', camz='renderZ', ang='renderAng', horiz='hor',
                sect='renderSect', zvect='(100 - (hor)) * 2000', hide=None, col='31')),
}
rel, anchor, args = GAMES[game]
p = os.path.join(root, rel)
s = open(p, encoding='latin1', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
anchor = anchor.replace('\n', nl)
block = CROSS % args
if args['hide'] is None:
    # Corridor 8's guns trace from inside the player's sprite without hiding it: so does the cross
    block = '\n'.join(l for l in block.split('\n') if 'mh_cstat' not in l and 'sprite[None]' not in l)
block = block.replace('\n', nl)
if '/* The projected crosshair (WindyCityJess, 2026-12-04)' in s:
    print(rel, 'already')
else:
    assert s.count(anchor) == 1, (rel, s.count(anchor))
    open(p, 'w', encoding='latin1', newline='').write(s.replace(anchor, anchor + block))
    print(rel, 'patched')
