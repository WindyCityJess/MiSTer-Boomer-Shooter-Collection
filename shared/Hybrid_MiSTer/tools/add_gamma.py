#!/usr/bin/env python3
# Give an existing core the OSD's Gamma line (hybrid/README.md "Gamma"), as
# the template has it: the CONF_STR line after "Scandoubler Fx" and
# rtl/hybrid_gamma.sv between hybrid_host and video_mixer. Idempotent: a core
# that has it already is left alone. Keeps the file's line endings.
#
# usage: add_gamma.py <core/Name.sv> [--local]
#
# --local: for a core whose hybrid/ is an older Hybrid_MiSTer without
# hybrid_gamma.sv (a clone of one of Danik's released cores): copies
# hybrid_gamma.sv and hybrid_gamma.hex into the core's own rtl/ folder, adds
# the .sv to its files.qip and points the module at rtl/hybrid_gamma.hex.
# Without it the core takes both from ../hybrid/rtl (hybrid.qip lists the
# module).
#
# This project was developed with the assistance of AI.
import os
import re
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RTL = os.path.join(HERE, '..', 'rtl')

CONF_COMMENT = [
    '\t// A curve on the picture before MiSTer\'s own gamma (hybrid/README.md',
    '\t// "Gamma", rtl/hybrid_gamma.sv): Off, then gamma 1.2 to 2.0, brighter',
    '\t// in the dark, and 0.8, darker. The same bits in every core (2026-12-08)',
]
CONF_LINE = '\t"O[112:110],Gamma,Off,1.2,1.4,1.6,1.8,2.0,0.8;",'

INST = '''// The OSD's Gamma line (status bits 112:110, hybrid/README.md "Gamma"): a
// curve on everything the core shows, before video_mixer, whose gamma_bus
// (MiSTer's own gamma) still comes on top. Off passes the picture through;
// every curve is two clk_vid cycles late, the syncs and blanks with it.
wire [7:0] gamma_r, gamma_g, gamma_b;
wire       gamma_hs, gamma_vs, gamma_hb, gamma_vb;

hybrid_gamma #(.LUT(@LUT@)) gamma
(
	.clk(clk_vid),
	.curve(status[112:110]),
	.r_in(r),
	.g_in(g),
	.b_in(b),
	.hs_in(hsync),
	.vs_in(vsync),
	.hb_in(hblank),
	.vb_in(vblank),
	.r_out(gamma_r),
	.g_out(gamma_g),
	.b_out(gamma_b),
	.hs_out(gamma_hs),
	.vs_out(gamma_vs),
	.hb_out(gamma_hb),
	.vb_out(gamma_vb)
);

'''

PORTS = [('R', 'r', 'gamma_r'), ('G', 'g', 'gamma_g'), ('B', 'b', 'gamma_b'),
         ('HSync', 'hsync', 'gamma_hs'), ('VSync', 'vsync', 'gamma_vs'),
         ('HBlank', 'hblank', 'gamma_hb'), ('VBlank', 'vblank', 'gamma_vb')]


def patch(path, local):
    raw = open(path, 'rb').read().decode('utf-8')
    nl = '\r\n' if '\r\n' in raw else '\n'
    t = raw.replace('\r\n', '\n')
    if 'hybrid_gamma' in t:
        print('%s: has it already' % path)
        return
    for name in ('gamma_r', 'gamma_hs'):
        assert name not in t, name
    # the OSD line, after Scandoubler Fx
    m = re.search(r'^[ \t]*"[^"\n]*O\[4:2\],Scandoubler Fx[^\n]*\n', t, re.M)
    assert m, 'no Scandoubler Fx line'
    t = t[:m.end()] + '\n'.join(CONF_COMMENT + [CONF_LINE]) + '\n' + t[m.end():]
    # the module, right before video_mixer
    m = re.search(r'^video_mixer\b', t, re.M)
    assert m, 'no video_mixer'
    lut = '"rtl/hybrid_gamma.hex"' if local else '"../hybrid/rtl/hybrid_gamma.hex"'
    t = t[:m.start()] + INST.replace('@LUT@', lut) + t[m.start():]
    # video_mixer takes the curve's output
    vm = re.search(r'^video_mixer\b.*?^\);', t, re.M | re.S)
    body = vm.group(0)
    for port, old, new in PORTS:
        body, n = re.subn(r'\.%s\(\s*%s\s*\)' % (port, old), '.%s(%s)' % (port, new), body)
        assert n == 1, (port, n)
    t = t[:vm.start()] + body + t[vm.end():]
    open(path, 'wb').write(t.replace('\n', nl).encode('utf-8'))
    print('%s: Gamma line and module added' % path)
    if local:
        core = os.path.dirname(os.path.abspath(path))
        os.makedirs(os.path.join(core, 'rtl'), exist_ok=True)
        for f in ('hybrid_gamma.sv', 'hybrid_gamma.hex'):
            shutil.copyfile(os.path.join(RTL, f), os.path.join(core, 'rtl', f))
        qip = os.path.join(core, 'files.qip')
        q = open(qip, 'rb').read().decode('utf-8')
        qnl = '\r\n' if '\r\n' in q else '\n'
        line = 'set_global_assignment -name SYSTEMVERILOG_FILE rtl/hybrid_gamma.sv'
        if line not in q:
            if not q.endswith(qnl):
                q += qnl
            q += line + qnl
            open(qip, 'wb').write(q.encode('utf-8'))
        print('%s: rtl/hybrid_gamma.sv and .hex copied, files.qip' % core)


def main():
    args = sys.argv[1:]
    local = '--local' in args
    args = [a for a in args if a != '--local']
    if not args:
        print(__doc__ or 'usage: add_gamma.py <core/Name.sv> [--local]')
        return 2
    for p in args:
        patch(p, local)
    return 0


if __name__ == '__main__':
    sys.exit(main())
