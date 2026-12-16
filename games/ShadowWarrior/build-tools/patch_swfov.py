"""Shadow Warrior (jfSW) on the MiSTer: Options > Screen "Field of View" slider, 70 / 80 / 90 / 100 / 110 / 120 degrees
(QOL.txt "True widescreen & FOV slider", one of Jess's priority items, 2026-12-16; SW had no FOV option, only R3's
zoom). jfbuild's setview gives the view a horizontal range of 65536 (90 degrees, times its widescreen factor); the
engine multiplies that by mister_fovscale, tan(FOV/2) in 16.16. draw.c sets the scale from the slider's index and
calls setview again when it changed, before drawrooms. The index is saved in sw.cfg (Screen Setup, MiSTerFOV), 90
degrees by default. WindyCityJess, written with AI assistance, 2026-12-16. Idempotent. usage: patch_swfov.py <jfsw>"""
import os, sys
TAG = 'patch_swfov.py'
ROOT = sys.argv[1]

def patch(rel, edits):
    p = os.path.join(ROOT, rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    n = 0
    for old, new, done in edits:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        if done in s:
            continue
        assert s.count(old) == 1, (rel, old[:60], s.count(old))
        s = s.replace(old, new)
        n += 1
    if n:
        open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched' if n else 'already')

patch(os.path.join('jfbuild', 'src', 'engine.c'), [
    ('void setview(int x1, int y1, int x2, int y2)\n{\n',
     'int mister_fovscale = 65536;   // the view\'s horizontal range times this, 16.16: the FOV slider (' + TAG + ')\n'
     'void setview(int x1, int y1, int x2, int y2)\n{\n',
     'int mister_fovscale = 65536;'),
    ('\tsetaspect(mulscale16(65536,xfov), pixelaspect);\n',
     '\tsetaspect(mulscale16(mulscale16(65536,xfov), mister_fovscale), pixelaspect);\n',
     'mister_fovscale), pixelaspect);')])

patch(os.path.join('src', 'draw.c'), [
    ('    drawrooms(x,y,z,ang,horiz,sectnum);\n',
     '    {   // Options > Screen > Field of View (' + TAG + '): the scale for setview, applied when it changed\n'
     '        extern int mister_fovscale, mister_fovindex;\n'
     '        static const int scales[6] = { 45889, 54991, 65536, 78103, 93591, 113512 };   // tan(FOV/2): 70..120\n'
     '        int const want = scales[mister_fovindex >= 0 && mister_fovindex < 6 ? mister_fovindex : 2];\n'
     '        if (want != mister_fovscale) {\n'
     '            mister_fovscale = want;\n'
     '            setview(windowx1, windowy1, windowx2, windowy2);\n'
     '        }\n'
     '    }\n'
     '    drawrooms(x,y,z,ang,horiz,sectnum);\n',
     'Options > Screen > Field of View')])

patch(os.path.join('src', 'menus.h'), [
    ('    sldr_panelscale,\n    sldr_max\n', '    sldr_panelscale,\n    sldr_fov,   // ' + TAG + '\n    sldr_max\n', 'sldr_fov,'),
    ('#define SLDR_BRIGHTNESSMAX              8\n',
     '#define SLDR_BRIGHTNESSMAX              8\n#define SLDR_FOVMAX                     6   // 70..120 degrees (' + TAG + ')\n',
     'SLDR_FOVMAX')])

M = os.path.join('src', 'menus.c')
patch(M, [
    ('    // MiSTer: no Border Tile and Panel Scale, they are for high resolutions\n'
     '    {DefSlider(sldr_brightness, KEYSC_B, "Brightness"), OPT_XS,  OPT_LINE(1), 1, m_defshade, 0, NULL, NULL, NULL},\n'
     '    {DefInert(0, NULL), OPT_XSIDE,                               OPT_LINE(1), 0, m_defshade, 0, NULL, NULL, NULL},\n',
     '    // MiSTer: no Border Tile and Panel Scale, they are for high resolutions\n'
     '    {DefSlider(sldr_brightness, KEYSC_B, "Brightness"), OPT_XS,  OPT_LINE(1), 1, m_defshade, 0, NULL, NULL, NULL},\n'
     '    {DefInert(0, NULL), OPT_XSIDE,                               OPT_LINE(1), 0, m_defshade, 0, NULL, NULL, NULL},\n'
     '    // MiSTer: the field of view, 70..120 degrees (' + TAG + ')\n'
     '    {DefSlider(sldr_fov, 0, "Field of View"), OPT_XS,           OPT_LINE(2), 1, m_defshade, 0, NULL, NULL, NULL},\n'
     '    {DefInert(0, NULL), OPT_XSIDE,                               OPT_LINE(2), 0, m_defshade, 0, NULL, NULL, NULL},\n',
     '"Field of View"'),
    ('    slidersettings[sldr_brightness] = gs.Brightness;\n',
     '    slidersettings[sldr_brightness] = gs.Brightness;\n'
     '    { extern int mister_fovindex; slidersettings[sldr_fov] = mister_fovindex; }   // ' + TAG + '\n',
     'slidersettings[sldr_fov] = mister_fovindex;'),
    ('    case sldr_bordertile:\n        barwidth = SLDR_BORDERTILEMAX;\n',
     '    case sldr_fov:   // ' + TAG + ': draw.c applies it before the next frame\n'
     '        {\n'
     '        extern int mister_fovindex;\n'
     '        barwidth = SLDR_FOVMAX;\n'
     '        offset = slidersettings[sldr_fov] += dir;\n'
     '        if (TEST(item->flags, mf_disabled))\n'
     '            break;\n'
     '        offset = max(offset, 0);\n'
     '        offset = min(offset, SLDR_FOVMAX - 1);\n'
     '        slidersettings[sldr_fov] = offset;\n'
     '        mister_fovindex = offset;\n'
     '        }\n'
     '        break;\n\n'
     '    case sldr_bordertile:\n        barwidth = SLDR_BORDERTILEMAX;\n',
     'case sldr_fov:')])

C = os.path.join('src', 'config.c')
patch(C, [
    ('      SCRIPT_GetNumber( scripthandle, "Screen Setup", "UseGammaBrightness", &usegammabrightness);\n',
     '      SCRIPT_GetNumber( scripthandle, "Screen Setup", "UseGammaBrightness", &usegammabrightness);\n'
     '      { extern int mister_fovindex; int32 f = 2; SCRIPT_GetNumber( scripthandle, "Screen Setup", "MiSTerFOV", &f);\n'
     '        mister_fovindex = f >= 0 && f < 6 ? f : 2; }   // ' + TAG + '\n',
     '"MiSTerFOV", &f'),
    ('   SCRIPT_PutNumber( scripthandle, "Screen Setup", "UseGammaBrightness",usegammabrightness,FALSE,FALSE);\n',
     '   SCRIPT_PutNumber( scripthandle, "Screen Setup", "UseGammaBrightness",usegammabrightness,FALSE,FALSE);\n'
     '   { extern int mister_fovindex; SCRIPT_PutNumber( scripthandle, "Screen Setup", "MiSTerFOV",mister_fovindex,FALSE,FALSE); }   // ' + TAG + '\n',
     '"MiSTerFOV",mister_fovindex'),
    ('#include "config.h"\n', '#include "config.h"\nint mister_fovindex = 2;   // Options > Screen > Field of View: 70..120, 90 (' + TAG + ')\n',
     'int mister_fovindex = 2;')])
