#!/usr/bin/env python3
"""Alien Trilogy (Atlantean98's port): the Linux (MiSTer hybrid) edits to the host files. Each edit is wrapped in
#ifdef _WIN32 so the Windows build is unchanged. Idempotent. MiSTer port, WindyCityJess 2026-12-12.
  patch_linux.py <repo>"""
import sys, os, re
R = os.path.join(sys.argv[1] if len(sys.argv) > 1 else os.path.expanduser('~/alientrilogy/Alien-Trilogy-Remastered'), 'decompilation', 'cpp')
done = []

def edit(name, old, new, tag):
    p = os.path.join(R, name)
    s = open(p, encoding='latin1', newline='').read()
    if tag in s:
        return
    if old not in s and old.replace("\n", "\r\n") in s:   # a CRLF file
        old, new = old.replace("\n", "\r\n"), new.replace("\n", "\r\n")
    if old not in s:
        raise SystemExit('%s: text not found for %s' % (name, tag))
    s = s.replace(old, new, 1)
    open(p, 'w', encoding='latin1', newline='').write(s)
    done.append(name + ':' + tag)

# 1. HD texture packs (PNG through WIC): not on the MiSTer
#    The PNG reader (decode) is found by its own first line: v0.9.8-beta (2026-12-16) put a PNG writer (encode, for
#    texture dumps) with the same CoInitializeEx line above it, and the #ifdef then swallowed everything in between.
WIC_COM = '        static bool com=SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED))||true;(void)com;\n'
edit('ExplorerHdTextures.h',
     '    static bool decode(const std::filesystem::path& file,Image& out){\n' + WIC_COM,
     '    static bool decode(const std::filesystem::path& file,Image& out){\n#ifdef _WIN32 // MISTER-LINUX wic\n' + WIC_COM,
     'MISTER-LINUX wic')
if 'static bool encode(' in open(os.path.join(R, 'ExplorerHdTextures.h'), encoding='latin1').read():
    edit('ExplorerHdTextures.h',
         'unsigned w,unsigned h){\n' + WIC_COM,
         'unsigned w,unsigned h){\n#ifdef _WIN32 // MISTER-LINUX wic encode\n' + WIC_COM,
         'MISTER-LINUX wic encode')
    edit('ExplorerHdTextures.h',
         '&&SUCCEEDED(frame->Commit())&&SUCCEEDED(encoder->Commit());}\n',
         '&&SUCCEEDED(frame->Commit())&&SUCCEEDED(encoder->Commit());\n#else\n'
         '        (void)file;(void)pixels;(void)w;(void)h;return false;\n#endif\n    }   // MISTER-LINUX wic encode end\n',
         'MISTER-LINUX wic encode end')
edit('ExplorerHdTextures.h',
     'reinterpret_cast<BYTE*>(out.pixels.data())));}\n',
     'reinterpret_cast<BYTE*>(out.pixels.data())));\n#else\n        (void)file;(void)out;return false;\n#endif\n    }   // MISTER-LINUX wic end\n',
     'MISTER-LINUX wic end')

# 2. session logs and crash reports: a Linux version of their own
edit('ExplorerDiagnostics.h', '#ifndef NOMINMAX\n#define NOMINMAX\n#endif\n#include <windows.h>\n',
     '#ifndef _WIN32 // MISTER-LINUX diagnostics\n#include "ExplorerDiagnosticsLinux.h"\n#else\n#ifndef NOMINMAX\n#define NOMINMAX\n#endif\n#include <windows.h>\n',
     'MISTER-LINUX diagnostics')
p = os.path.join(R, 'ExplorerDiagnostics.h')
s = open(p, encoding='latin1', newline='').read()
if 'MISTER-LINUX diagnostics end' not in s:
    s = s.rstrip() + '\n#endif // MISTER-LINUX diagnostics end\n'
    open(p, 'w', encoding='latin1', newline='').write(s)
    done.append('ExplorerDiagnostics.h:end')

# 3. monitors: the MiSTer has one screen
edit('ExplorerMonitors.h', 'struct ExplorerMonitor {',
     '#ifndef _WIN32 // MISTER-LINUX monitors\n#include "ExplorerMonitorsLinux.h"\n#else\nstruct ExplorerMonitor {',
     'MISTER-LINUX monitors')
p = os.path.join(R, 'ExplorerMonitors.h')
s = open(p, encoding='latin1', newline='').read()
if 'MISTER-LINUX monitors end' not in s:
    s = s.rstrip() + '\n#endif // MISTER-LINUX monitors end\n'
    open(p, 'w', encoding='latin1', newline='').write(s)
    done.append('ExplorerMonitors.h:end')

print('patched:', ', '.join(done) if done else 'nothing (already)')

# 4. LevelExplorer.cpp: SDL only in the Windows build (its controller self-tests use virtual SDL pads)
edit('LevelExplorer.cpp', '#include <SDL3/SDL.h>', '#ifdef _WIN32 // MISTER-LINUX sdl\n#include <SDL3/SDL.h>\n#endif', 'MISTER-LINUX sdl')
p = os.path.join(R, 'LevelExplorer.cpp')
s = open(p, encoding='latin1', newline='').read()
if 'MISTER-LINUX sdltests' not in s:
    for a, b in (('void controllerRemapSelfTest(){', 'void controllerRemapSelfTest(){\n#ifdef _WIN32 // MISTER-LINUX sdltests'),
                 ('void controllerSettingsSelfTest(){', '#endif\n}\nvoid controllerSettingsSelfTest(){\n#ifdef _WIN32'),
                 ('void meetingTowerPanelSelfTest(){', '#endif\n}\nvoid meetingTowerPanelSelfTest(){')):
        assert s.count(a) == 1, a
        i = s.index(a)
        if not b.startswith('#endif'):
            s = s[:i] + b + s[i + len(a):]
        else:   # the closing brace of the function before goes after the #endif
            j = s.rindex('}', 0, i)
            s = s[:j] + b + s[i + len(a):]
    open(p, 'w', encoding='latin1', newline='').write(s)
    done.append('LevelExplorer.cpp:sdltests')
print('patched (2):', ', '.join(done))

# 5. ExplorerAudio.cpp: the mixer's output through the MiSTer core (misterAudioWrite, at_mister.cpp) on Linux
edit('ExplorerAudio.cpp', 'bool ExplorerAudio::start(){\n',
     '''#ifndef _WIN32 // MISTER-LINUX audio
void misterAudioWrite(const short* stereo,unsigned frames);   // at_mister.cpp: blocks while the core has enough queued
bool ExplorerAudio::start(){
    auto& p=*impl;if(p.deviceReady)return true;if(p.worker.joinable())return false;
    p.deviceFrames=BufferFrames;p.deviceReady=true;
    p.worker=std::thread([&p]{std::vector<short> buffer(BufferFrames*2);
        while(!p.stop){p.fill(buffer.data(),BufferFrames);misterAudioWrite(buffer.data(),BufferFrames);++p.submitted;}
        p.deviceReady=false;});
    return true;
}
#else
bool ExplorerAudio::start(){
''', 'MISTER-LINUX audio')
edit('ExplorerAudio.cpp', '    return result.get();\n}\nvoid ExplorerAudio::pause(',
     '    return result.get();\n}\n#endif // MISTER-LINUX audio end\nvoid ExplorerAudio::pause(', 'MISTER-LINUX audio end')
print('patched (3):', ', '.join(done))

# 6. ExplorerCoop.cpp: no online co-op on the MiSTer (its secure transport is a Windows helper over named pipes)
edit('ExplorerCoop.cpp', 'struct Connection::Impl {',
     '#ifndef _WIN32 // MISTER-LINUX coop\n'
     'struct Connection::Impl {std::string status="Offline",invite;};\n'
     'Connection::Connection():p(std::make_unique<Impl>()){}Connection::~Connection(){}\n'
     'void Connection::close(){p->status="Offline";}\n'
     'bool Connection::host(unsigned){p->status="Online co-op is not available on the MiSTer";return false;}\n'
     'bool Connection::join(const std::string&,unsigned,const std::string&){p->status="Online co-op is not available on the MiSTer";return false;}\n'
     'bool Connection::send(unsigned,std::span<const unsigned char>){return false;}\n'
     'void Connection::poll(){}\n'
     'std::string Connection::diagnostic()const{return {};}\n'
     'bool Connection::connected()const{return false;}bool Connection::active()const{return false;}bool Connection::hosting()const{return false;}\n'
     'unsigned Connection::port()const{return 0;}size_t Connection::queuedBytes()const{return 0;}\n'
     'const std::string& Connection::status()const{return p->status;}const std::string& Connection::invitation()const{return p->invite;}\n'
     'std::deque<Message> Connection::receive(){return {};}\n'
     '#else\n'
     'struct Connection::Impl {', 'MISTER-LINUX coop')
edit('ExplorerCoop.cpp', 'void delta(Writer& out,', '#endif // MISTER-LINUX coop end\nvoid delta(Writer& out,', 'MISTER-LINUX coop end')
print('patched (4):', ', '.join(done))

# 7. ExplorerController.h: the MiSTer pad's rumble strengths (at_mister.cpp)
edit('ExplorerController.h', 'private:SDL_Gamepad* device=nullptr;',
     '#ifndef _WIN32 // MISTER-LINUX pad\n int rumbleStrong=0,rumbleWeak=0;\n#endif\nprivate:SDL_Gamepad* device=nullptr;', 'MISTER-LINUX pad')
print('patched (5):', ', '.join(done))

# 8. LevelExplorer.cpp: the pad's Look button (R3 on the MiSTer) centers the view in free look too (the house layout)
edit('LevelExplorer.cpp', 'scene.yaw=(scene.yaw+x)&4095;if(scene.menu.freeLook)scene.pitch=std::clamp(scene.pitch-y,-910,910);',
     'scene.yaw=(scene.yaw+x)&4095;if(scene.menu.freeLook)scene.pitch=std::clamp(scene.pitch-y,-910,910);if(scene.menu.freeLook&&(pad.pressed&ExplorerController::Look)){if(getenv("AT_RUMBLELOG"))fprintf(stderr,"at: center view, pitch %d -> 0\\n",scene.pitch);scene.pitch=0;}/* MISTER-LINUX center */',
     'MISTER-LINUX center')
print('patched (6):', ', '.join(done))

# 9. LevelExplorer.cpp: the software renderer's triangle loop without per-pixel divides (raster_fast.inc)
p = os.path.join(R, 'LevelExplorer.cpp')
s = open(p, encoding='latin1', newline='').read()
if 'MISTER-LINUX raster' not in s:
    start = '        for(auto& polygon:polygons)if(!polygon.translucent)for(unsigned i=1;i+1<polygon.count;++i){'
    assert s.count(start) == 1
    i = s.index(start)
    j = s.index('// One software colour/depth pass', i)
    j = s.rindex('}', i, j) + 1          # the closing brace of the loop's block
    nl = '\r\n' if s[i - 2:i] == '\r\n' or '\r\n' in s[i:j] else '\n'
    inc = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'raster_fast.inc'), encoding='latin1').read()
    s = s[:i] + '#ifndef _WIN32' + nl + inc.replace('\n', nl) + '#else' + nl + s[i:j] + nl + '#endif' + nl + s[j:]
    open(p, 'w', encoding='latin1', newline='').write(s)
    done.append('LevelExplorer.cpp:raster')
print('patched (7):', ', '.join(done))

# 10. LevelExplorer.cpp: the renderer's stage times in the log every 300 frames (AT_STAGES=1), for the MiSTer tuning
edit('LevelExplorer.cpp', 'renderStages[4]=renderClock()-renderStarted;',
     'renderStages[4]=renderClock()-renderStarted;{static unsigned n=0;static std::array<double,5> sum{};static const bool on=getenv("AT_STAGES")!=nullptr;if(on){for(unsigned k=0;k<5;++k)sum[k]+=renderStages[k];if(++n==300){fprintf(stderr,"at: stages ms %.1f %.1f %.1f %.1f %.1f\\n",sum[0]/n,sum[1]/n,sum[2]/n,sum[3]/n,sum[4]/n);n=0;sum={};}}}/* MISTER-LINUX stages */',
     'MISTER-LINUX stages')

# 11. LevelExplorer.cpp: a face wholly past the end of the fog (every pixel of it black: the fog is by depth, and no
# point of a face is nearer than its nearest corner) is not drawn on Linux. Not with night vision, which has no fog.
edit('LevelExplorer.cpp', 'if(!inFront)continue;}',
     'if(!inFront)continue;}\n#ifndef _WIN32 // MISTER-LINUX fogcull\n'
     '            if(!nvActive){const double fogEnd=(255+170+1)*12.*explorerFogScale;bool far=true;for(unsigned i=0;i<4&&far;++i)if(face.vertices[i]>=0&&projected[face.vertices[i]].z<fogEnd)far=false;if(far)continue;}\n'
     '#endif\n',
     'MISTER-LINUX fogcull')
print('patched (9):', ', '.join(done))

# 12. LevelExplorer.cpp: CPU-time marks at the start and end of the level render (atMark, at_mister.cpp), so the log
# splits a frame into logic / render / HUD / present (AT_STAGES=1)
edit('LevelExplorer.cpp', '        double renderStarted=renderClock();\n',
     '        double renderStarted=renderClock();\n#ifndef _WIN32 // MISTER-LINUX marks\n        atMark(1);\n#endif\n', 'MISTER-LINUX marks')
edit('LevelExplorer.cpp', '/* MISTER-LINUX stages */', '/* MISTER-LINUX stages */\n#ifndef _WIN32 // MISTER-LINUX marks2\n        atMark(2);\n#endif\n', 'MISTER-LINUX marks2')
edit('LevelExplorer.cpp', '#include <SDL3/SDL.h>\n#endif', '#include <SDL3/SDL.h>\n#endif\n#ifndef _WIN32 // MISTER-LINUX markdecl\nvoid atMark(int);\n#endif', 'MISTER-LINUX markdecl')
print('patched (10):', ', '.join(done))

# 13. ExplorerPickups.cpp: the level grid for the pickups' floor heights as a view of the game memory, not a copy made
# byte by byte (with a range check each) every tick: the same cells, read only. About a third of a tick on the MiSTer.
edit('ExplorerPickups.cpp',
     '    std::vector<LevelCell> cells(m.w(0xa0c30)*unsigned(m.w(0xa0c32)));for(unsigned i=0;i<cells.size();++i)for(unsigned j=0;j<16;++j)cells[i].bytes[j]=m.b(m.d(0xa0c40)+i*16+j);LevelGrid grid{m.w(0xa0c30),m.w(0xa0c32),cells};\n',
     '#ifndef _WIN32 // MISTER-LINUX pickgrid\n'
     '    const unsigned cellCount=m.w(0xa0c30)*unsigned(m.w(0xa0c32)),cellBase=m.d(0xa0c40);if(cellCount&&size_t(cellBase)+size_t(cellCount)*16>m.bytes.size())throw std::out_of_range("Mapped game data address outside buffer");\n'
     '    LevelGrid grid{m.w(0xa0c30),m.w(0xa0c32),std::span<LevelCell>(reinterpret_cast<LevelCell*>(&m.bytes[0]+cellBase),cellCount)};\n'
     '#else\n'
     '    std::vector<LevelCell> cells(m.w(0xa0c30)*unsigned(m.w(0xa0c32)));for(unsigned i=0;i<cells.size();++i)for(unsigned j=0;j<16;++j)cells[i].bytes[j]=m.b(m.d(0xa0c40)+i*16+j);LevelGrid grid{m.w(0xa0c30),m.w(0xa0c32),cells};\n'
     '#endif\n',
     'MISTER-LINUX pickgrid')
print('patched (11):', ', '.join(done))

# 14. LevelExplorer.cpp: the depth sort of the screen polygons (about 600 bytes each) by index, then one gather in that
# order, instead of moving the polygons themselves through the sort: the same order (a stable sort of the indices with
# the same key gives an order std::sort may also give; ties are polygons at the same depth).
edit('LevelExplorer.cpp',
     '        std::sort(polygons.begin(),polygons.end(),[](const auto& a,const auto& b){return a.additive!=b.additive?!a.additive:a.depth<b.depth;});\n',
     '#ifndef _WIN32 // MISTER-LINUX polysort\n'
     '        {std::vector<unsigned> order(polygons.size());for(unsigned k=0;k<order.size();++k)order[k]=k;\n'
     '         std::stable_sort(order.begin(),order.end(),[&](unsigned x,unsigned y){const auto& a=polygons[x];const auto& b=polygons[y];return a.additive!=b.additive?!a.additive:a.depth<b.depth;});\n'
     '         std::remove_reference_t<decltype(polygons)> sorted;sorted.reserve(polygons.size());for(auto k:order)sorted.push_back(std::move(polygons[k]));polygons.swap(sorted);}\n'
     '#else\n'
     '        std::sort(polygons.begin(),polygons.end(),[](const auto& a,const auto& b){return a.additive!=b.additive?!a.additive:a.depth<b.depth;});\n'
     '#endif\n',
     'MISTER-LINUX polysort')
print('patched (12):', ', '.join(done))

# 15. ExplorerPresentation: the game's font legible at the MiSTer's 240 lines. The menus scale it by height/480 (and
# less: descriptions by height/900), which at 240 lines makes its 16-pixel letters 4 to 8 pixels tall, every other
# pixel of each dropped. On Linux the letters are never under 10 pixels tall, and a shrunk letter averages the source
# pixels under each screen pixel instead of taking one of them, so no stroke is lost.
edit('ExplorerPresentation.h',
     ' int lineHeight(double scale)const{return std::max(1,int((glyphHeight+2)*scale));}',
     '#ifndef _WIN32 // MISTER-LINUX legible\n'
     ' double legible(double scale)const{return std::max(scale,10./std::max(1u,glyphHeight));}\n'
     ' int lineHeight(double scale)const{scale=legible(scale);return std::max(1,int((glyphHeight+2)*scale));}\n'
     '#else\n'
     ' int lineHeight(double scale)const{return std::max(1,int((glyphHeight+2)*scale));}\n'
     '#endif',
     'MISTER-LINUX legible')
for head in ('int ExplorerFont::measure(const std::wstring& text,double scale)const{',
             'void ExplorerFont::render(HDC dc,const std::wstring& text,int x,int y,double scale,unsigned color)const{',
             'void ExplorerFont::paragraph(HDC dc,const std::wstring& original,int x,int y,double scale,unsigned color)const{',
             'int ExplorerFont::box(HDC dc,const std::wstring& original,RECT area,double scale,unsigned color,bool center,int skip)const{'):
    edit('ExplorerPresentation.cpp', head, head + '\n#ifndef _WIN32 // MISTER-LINUX legible ' + head.split('(')[0].split('::')[1] + '\nscale=legible(scale);\n#endif\n',
         'MISTER-LINUX legible ' + head.split('(')[0].split('::')[1])
edit('ExplorerPresentation.cpp',
     'for(int px=0;px<w&&offset+px<width;++px){auto pixel=atlas.pixel(r->page,r->x+std::min(r->width-1-(ps1Font?1:0),unsigned(px/scale)),r->y+std::min(r->height-1-(ps1Font?1:0),unsigned(py/scale)));unsigned alpha=std::max({pixel>>16&255,pixel>>8&255,pixel&255});',
     'for(int px=0;px<w&&offset+px<width;++px){\n'
     '#ifndef _WIN32 // MISTER-LINUX shrink\n'
     'unsigned alpha=0;const unsigned gw=r->width-(ps1Font?1:0),gh=r->height-(ps1Font?1:0),sx0=std::min(gw-1,unsigned(px/scale)),sx1=std::max(sx0+1,std::min(gw,unsigned((px+1)/scale))),sy0=std::min(gh-1,unsigned(py/scale)),sy1=std::max(sy0+1,std::min(gh,unsigned((py+1)/scale)));\n'
     'for(unsigned sy=sy0;sy<sy1;++sy)for(unsigned sx=sx0;sx<sx1;++sx){auto pixel=atlas.pixel(r->page,r->x+sx,r->y+sy);alpha+=std::max({pixel>>16&255,pixel>>8&255,pixel&255});}alpha/=(sx1-sx0)*(sy1-sy0);\n'
     '#else\n'
     'auto pixel=atlas.pixel(r->page,r->x+std::min(r->width-1-(ps1Font?1:0),unsigned(px/scale)),r->y+std::min(r->height-1-(ps1Font?1:0),unsigned(py/scale)));unsigned alpha=std::max({pixel>>16&255,pixel>>8&255,pixel&255});\n'
     '#endif\n',
     'MISTER-LINUX shrink')
print('patched (15):', ', '.join(done))

# 16. LevelExplorer.cpp: the screen at 640x480 while a menu is open or the title shows (no game yet, no movie or
# briefing) and 320x240 in play (atMenuScreen, at_mister.cpp),
# decided before each paint
edit('LevelExplorer.cpp', '#ifndef _WIN32 // MISTER-LINUX markdecl\nvoid atMark(int);\n#endif',
     '#ifndef _WIN32 // MISTER-LINUX markdecl\nvoid atMark(int);\n#endif\n#ifndef _WIN32 // MISTER-LINUX menuscreendecl\nvoid atMenuScreen(bool);\n#endif', 'MISTER-LINUX menuscreendecl')
edit('LevelExplorer.cpp', '        case WM_PAINT:{PAINTSTRUCT paint;auto dc=BeginPaint(window,&paint);',
     '        case WM_PAINT:{\n#ifndef _WIN32 // MISTER-LINUX menupaint2\n        atMenuScreen(scene.menu.open||(!scene.menu.hasGame&&!scene.hasMovies()&&!scene.mission.briefing));\n#endif\n        PAINTSTRUCT paint;auto dc=BeginPaint(window,&paint);', 'MISTER-LINUX menupaint2')
print('patched (16):', ', '.join(done))

# 17. ExplorerMenu.cpp: on the title and Play pages, with the controller prompts shown, no hint line for the selected
# entry (messages still show). At 480 lines the port's fixed gaps put that line over the last entries.
DESC = ' drawDescription(!message.empty()?message:!description.empty()?(page=="main"&&!usingController?description+L"   F1: Options":description):L"Arrow keys: select/change   Enter: confirm   Esc: back");'
edit('ExplorerMenu.cpp', DESC,
     '\n#ifndef _WIN32 // MISTER-LINUX titlehint\n if(message.empty()&&usingController&&(page=="main"||page=="play"));else\n#endif\n' + DESC,
     'MISTER-LINUX titlehint')
print('patched (17):', ', '.join(done))

# 18. EnemyMovement.cpp: the level grid read in place. Every enemy movement call (and both collision calls) copied
# the whole grid first: on the MiSTer about 800 MB of every GB the game copied, 31 % of the game thread in memcpy
# in level 1.1.1 (profiled on the Pinedra build, 2026-12-15). A LevelCell is 16 bytes without alignment, so the
# grid can be a view of the game's memory; the cells this code writes are written through that memory already.
edit('EnemyMovement.cpp',
     'GridCopy(Mem m):cells(m.w(0xa0c30)*unsigned(m.w(0xa0c32))),grid{m.w(0xa0c30),m.w(0xa0c32),cells}{',
     'GridCopy(Mem m):cells(0),grid{m.w(0xa0c30),m.w(0xa0c32),std::span<LevelCell>(reinterpret_cast<LevelCell*>(m.bytes.data()+m.d(0xa0c40)),m.w(0xa0c30)*unsigned(m.w(0xa0c32)))}{ // MISTER-LINUX gridview',
     'MISTER-LINUX gridview')
edit('EnemyMovement.cpp',
     'std::memcpy(cells.data(),m.bytes.data()+m.d(0xa0c40),cells.size()*sizeof(LevelCell));',
     'if(m.d(0xa0c40)>m.bytes.size()||grid.cells.size()*sizeof(LevelCell)>m.bytes.size()-m.d(0xa0c40))throw std::out_of_range("Level grid outside buffer"); // MISTER-LINUX gridcheck',
     'MISTER-LINUX gridcheck')
# 19. LevelExplorer.cpp: the frame's working copy of the level's vertices (24 bytes each, about 1.8 MB in level 1.1.1)
# is copied only when the level's vertices changed (a level load, a loaded state: verticesGeneration); a frame only
# appends its doors, models and effects behind them. It was 36 % of the bytes the game copied in play, and memcpy 16 %
# of the game thread (profiled on the Pinedra build, 2026-12-15).
edit('LevelExplorer.cpp', 'std::array<short,4096> sine{};std::vector<Point> vertices;std::vector<Face> faces;',
     'std::array<short,4096> sine{};std::vector<Point> vertices;unsigned verticesGeneration=1; /* MISTER-LINUX vertsgen */ std::vector<Face> faces;', 'MISTER-LINUX vertsgen')
edit('LevelExplorer.cpp', 'vertices.clear();faces.clear();spawns.clear();',
     '++verticesGeneration; /* MISTER-LINUX vertsload */ vertices.clear();faces.clear();spawns.clear();', 'MISTER-LINUX vertsload')
edit('LevelExplorer.cpp', 'std::copy(savedVertices.begin(),savedVertices.end(),vertices.begin());',
     'std::copy(savedVertices.begin(),savedVertices.end(),vertices.begin());++verticesGeneration; /* MISTER-LINUX vertsstate */', 'MISTER-LINUX vertsstate')
edit('LevelExplorer.cpp', 'drawVertices.assign(vertices.begin(),vertices.end());',
     '{static const Point* keptData=nullptr;static size_t keptSize=0;static unsigned keptGeneration=0; /* MISTER-LINUX vertskeep */ '
     'if(keptData==vertices.data()&&keptSize==vertices.size()&&keptGeneration==verticesGeneration&&drawVertices.size()>=keptSize)drawVertices.resize(keptSize);'
     'else{drawVertices.assign(vertices.begin(),vertices.end());keptData=vertices.data();keptSize=vertices.size();keptGeneration=verticesGeneration;}}',
     'MISTER-LINUX vertskeep')
# 20. LevelExplorer.cpp: the sorted polygons' buffer kept between frames (it was allocated and freed every frame)
edit('LevelExplorer.cpp', '         std::remove_reference_t<decltype(polygons)> sorted;sorted.reserve(polygons.size());',
     '         static std::remove_reference_t<decltype(polygons)> sorted; /* MISTER-LINUX sortkeep */ sorted.clear();sorted.reserve(polygons.size());', 'MISTER-LINUX sortkeep')
print('patched (20):', ', '.join(done))

# 21. LevelExplorer.cpp: the OSD's Cheats page (QOL.txt; the jfSW core's page, and the Pinedra collection's) drives the
# game's own cheats: God Mode (bit 33) = "Player indestructible", No Clipping (34), Unlimited Ammo (36) and the Give
# All trigger (56) = "Gimme weapons". A line is followed when it changes, so the game's own Cheats menu still works.
edit('LevelExplorer.cpp', '#ifndef _WIN32 // MISTER-LINUX markdecl\nvoid atMark(int);\n#endif',
     '#ifndef _WIN32 // MISTER-LINUX markdecl\nvoid atMark(int);\n#endif\n#ifndef _WIN32 // MISTER-LINUX osdcheatsdecl\nunsigned long long atOsdStatus();\nint atOsdTriggers();\n#endif', 'MISTER-LINUX osdcheatsdecl')
edit('LevelExplorer.cpp',
     '        auto m=mem();m.b(0x94b9c,(m.b(0x94b9c)&~36)|(!isolationStage&&!coopGame&&!g_survival.active&&menu.godMode?4:0)',
     '#ifndef _WIN32 // MISTER-LINUX cheatsfromosd\n'
     '        {static unsigned long long lastOsd=0;const unsigned long long osd=atOsdStatus()&((1ull<<33)|(1ull<<34)|(1ull<<36));\n'
     '         if(osd!=lastOsd){const unsigned long long changed=osd^lastOsd;lastOsd=osd;\n'
     '          if(changed&(1ull<<33))menu.godMode=(osd>>33)&1;if(changed&(1ull<<34))menu.noClip=(osd>>34)&1;if(changed&(1ull<<36))menu.infiniteAmmo=(osd>>36)&1;\n'
     '          std::fprintf(stderr,"at: OSD cheats: god %d, no clipping %d, unlimited ammo %d\\n",int(menu.godMode),int(menu.noClip),int(menu.infiniteAmmo));}\n'
     '         if(atOsdTriggers()&1){menu.giveWeapons=true;std::fprintf(stderr,"at: OSD cheats: give all\\n");}}\n'
     '#endif\n'
     '        auto m=mem();m.b(0x94b9c,(m.b(0x94b9c)&~36)|(!isolationStage&&!coopGame&&!g_survival.active&&menu.godMode?4:0)',
     'MISTER-LINUX cheatsfromosd')   # (a tag must not be the start of another: edit() looks for it as text)
# 22. QOL.txt "Auto-open doors" (2026-12-16): a door whose use-to-open step belongs to the cell the player steps into is
#     asked to open, once for each entry into the cell (what the Use key does there, without panels or switches).
#     AT_AUTO_DOORS=0 in the environment turns it off.
edit('ExplorerLogic.h',
     '    std::wstring use(trilogy::original::PlayerControlMemory,ExplorerDoors&,int x,int y,int z,int yaw);\n',
     '    std::wstring use(trilogy::original::PlayerControlMemory,ExplorerDoors&,int x,int y,int z,int yaw);\n'
     '    std::wstring autoDoor(trilogy::original::PlayerControlMemory,ExplorerDoors&,int x,int z);   // MISTER-LINUX autodoordecl\n',
     'MISTER-LINUX autodoordecl')
edit('ExplorerLogic.cpp',
     'std::wstring ExplorerLogic::tick(PlayerControlMemory m,ExplorerDoors& doors,int x,int y,int z,bool advance){\n',
     '// MISTER-LINUX walkupdoors: the door part of use(), for the cell just entered\n'
     'std::wstring ExplorerLogic::autoDoor(PlayerControlMemory m,ExplorerDoors& doors,int x,int z){\n'
     '    static int lastCell=-1,on=-1;if(on<0){const char* e=std::getenv("AT_AUTO_DOORS");on=!(e&&e[0]==\'0\');}\n'
     '    if(!on)return {};\n'
     '    const int cx=(x+m.w(0xa0c34))>>9,cz=(z+m.w(0xa0c36))>>9;if(cx<0||cz<0||cx>=int(m.w(0xa0c30))||cz>=int(m.w(0xa0c32)))return {};\n'
     '    const int cell=cz*int(m.w(0xa0c30))+cx;if(cell==lastCell)return {};lastCell=cell;\n'
     '    const unsigned id=m.b(m.d(0xa0c40)+cell*16+15);\n'
     '    if(id&&has(m,id,6,256)){message.clear();const bool opened=action(m,doors,id,true);message.clear();\n'
     '        if(opened){std::fprintf(stderr,"at: auto door, cell %d\\n",cell);return L"Door activated";}}\n'
     '    return {};\n'
     '}\n'
     'std::wstring ExplorerLogic::tick(PlayerControlMemory m,ExplorerDoors& doors,int x,int y,int z,bool advance){\n',
     'MISTER-LINUX walkupdoors')
edit('LevelExplorer.cpp',
     '        auto interaction=logic.tick(m,doors,player.position[0],player.position[1],player.position[2],coopWorld);if(!interaction.empty()){notice=interaction;noticeTicks=60;}\n',
     '        auto interaction=logic.tick(m,doors,player.position[0],player.position[1],player.position[2],coopWorld);if(!interaction.empty()){notice=interaction;noticeTicks=60;}\n'
     '        if(!isolationStage&&!g_survival.active)logic.autoDoor(m,doors,player.position[0],player.position[2]);   // MISTER-LINUX doorsonentry\n',
     'MISTER-LINUX doorsonentry')
edit('ExplorerLogic.cpp', '#include <stdexcept>' + chr(10), '#include <stdexcept>' + chr(10) + '#include <cstdio>   // MISTER-LINUX doorincludes' + chr(10) + '#include <cstdlib>' + chr(10), 'MISTER-LINUX doorincludes')
print('patched (25):', ', '.join(done))

# 26. ExplorerHud.cpp: the status panel (health, ammunition, armour, grenades) was drawn again every frame: 320x240
#     cleared, its artwork read pixel by pixel through a map, its filled pixels counted (about 14 % of a frame's work in
#     play on the PC profile of 2026-12-16). It is drawn again only when what it shows changes.
#     v0.9.8-beta (2026-12-16) clears its HD pieces between the fill and the health (hdPieces.clear()); both forms are
#     taken. A kept panel keeps its pieces as well (none on the MiSTer: no HD texture packs here).
STATUS_FILL = 'auto& pixels=statusImage.pixels;std::fill(pixels.begin(),pixels.end(),0);'
STATUS_OLD = STATUS_FILL + 'statusHealth=m.w(0xa0ab8);'
if STATUS_OLD not in open(os.path.join(R, 'ExplorerHud.cpp'), encoding='latin1').read():
    STATUS_OLD = STATUS_FILL + 'hdPieces.clear();statusHealth=m.w(0xa0ab8);'
edit('ExplorerHud.cpp',
     STATUS_OLD,
     '{   // MISTER-LINUX statuskeep: every value the panel is drawn from\n'
     '      static std::array<unsigned,40> kept{};static const ExplorerHud* keptFor=nullptr;static bool have=false;\n'
     '      std::array<unsigned,40> k{};unsigned n=0;\n'
     '      k[n++]=m.w(0xa0ab8);k[n++]=m.w(0xa0aba);k[n++]=unsigned(ammo);k[n++]=unsigned(reserve());k[n++]=unsigned(selectedWeapon);k[n++]=m.w(0xa0b30)!=0;\n'
     '      k[n++]=m.w(0xa0ac8);k[n++]=m.w(0xa0ad0);k[n++]=unsigned(statusIndices.size());k[n++]=unsigned(statusPalette.size());k[n++]=unsigned(statusImage.pixels.size());\n'
     '      for(unsigned i=0;i<10;++i)k[n++]=m.w(0x9cb60+i*2);\n'
     '      for(unsigned i=0;i<8&&i<statusPalette.size();++i)k[n++]=statusPalette[statusPalette.size()-1-i];\n'
     '      for(unsigned d:{173u,174u,39u}){auto r=statusArt.rect(d);if(r){k[n++]=unsigned(r->page);k[n++]=unsigned(r->x);k[n++]=unsigned(r->y)*65536u+unsigned(r->width);}else n+=3;}\n'
     '      if(have&&keptFor==this&&k==kept&&!statusImage.pixels.empty())return statusImage;\n'
     '      kept=k;keptFor=this;have=true;\n'
     '  }\n' + STATUS_OLD,
     'MISTER-LINUX statuskeep')
edit('ExplorerHud.cpp', '#include <stdexcept>' + chr(10), '#include <stdexcept>' + chr(10) + '#include <array>   // MISTER-LINUX statusincludes' + chr(10), 'MISTER-LINUX statusincludes')
print('patched (26):', ', '.join(done))

# 27. LevelExplorer.cpp: the level grid as a view of the game's memory in the scene too (edit 18 did it for the enemy
#     code). Every game tick copied the whole grid out of the game's memory, back into it, and out again: 12 % of a
#     frame's work in play on the PC profile of 2026-12-16 once the other copies were gone. A LevelCell is 16 bytes
#     with no alignment, so the scene's cells can be the memory itself; the copies stay as a guard for a grid that
#     has moved.
CELLS_IN = 'std::memcpy(cells.data(),m.bytes.data()+m.d(0xa0c40),cells.size()*sizeof(LevelCell));'
CELLS_GUARD = 'if(static_cast<const void*>(cells.data())!=static_cast<const void*>(m.bytes.data()+m.d(0xa0c40)))std::memmove(cells.data(),m.bytes.data()+m.d(0xa0c40),cells.size()*sizeof(LevelCell));'
edit('LevelExplorer.cpp', 'std::vector<LevelCell> cells;LevelGrid grid;',
     'std::span<LevelCell> cells; /* MISTER-LINUX cellsview */ LevelGrid grid;', 'MISTER-LINUX cellsview')
edit('LevelExplorer.cpp', 'cells.resize(width*height);' + CELLS_IN,
     'if(m.d(0xa0c40)>m.bytes.size()||size_t(width)*height*sizeof(LevelCell)>m.bytes.size()-m.d(0xa0c40))throw std::out_of_range("Level grid outside buffer");'
     'cells=std::span<LevelCell>(reinterpret_cast<LevelCell*>(m.bytes.data()+m.d(0xa0c40)),size_t(width)*height); /* MISTER-LINUX cellsload */',
     'MISTER-LINUX cellsload')
for tag in ('cellsin1', 'cellsin2', 'cellsin3'):
    edit('LevelExplorer.cpp', CELLS_IN, CELLS_GUARD + ' /* MISTER-LINUX ' + tag + ' */', 'MISTER-LINUX ' + tag)
edit('LevelExplorer.cpp', 'std::memcpy(m.bytes.data()+m.d(0xa0c40),cells.data(),cells.size()*sizeof(LevelCell));',
     'if(static_cast<const void*>(cells.data())!=static_cast<const void*>(m.bytes.data()+m.d(0xa0c40)))std::memmove(m.bytes.data()+m.d(0xa0c40),cells.data(),cells.size()*sizeof(LevelCell)); /* MISTER-LINUX cellsout */',
     'MISTER-LINUX cellsout')
edit('LevelExplorer.cpp', 'w.list(cells);w.list(vertices);', 'w.list(std::vector<LevelCell>(cells.begin(),cells.end())); /* MISTER-LINUX cellssave */ w.list(vertices);', 'MISTER-LINUX cellssave')
print('patched (27):', ', '.join(done))

# 28. The walk-up doors (edit 22) get an entry in the game's own Options page, "Auto-open doors: On / Off", kept in
#     settings.cfg (autoDoors). AT_AUTO_DOORS=0 still turns them off whatever the menu says.
edit('ExplorerMenu.h', 'bool freeLook=true;', 'bool freeLook=true;bool autoDoors=true; /* MISTER-LINUX doorsmember */', 'MISTER-LINUX doorsmember')
edit('ExplorerMenu.cpp',
     'sway?L"Camera Sway: Sway and bob":headBob?L"Camera Sway: Bob only":L"Camera Sway: Off",L"Modern Enhancements"}',
     'sway?L"Camera Sway: Sway and bob":headBob?L"Camera Sway: Bob only":L"Camera Sway: Off",autoDoors?L"Auto-open doors: On":L"Auto-open doors: Off" /* MISTER-LINUX doorsrow */,L"Modern Enhancements"}',
     'MISTER-LINUX doorsrow')
edit('ExplorerMenu.cpp', '{L"Free look: ",L"Look up and down',
     '{L"Auto-open doors: ",L"Doors open as you walk up to them. Off is the original: press Use."}, /* MISTER-LINUX doorshint */\n  {L"Free look: ",L"Look up and down',
     'MISTER-LINUX doorshint')
edit('ExplorerMenu.cpp', 'if(option.starts_with(L"Free look: ")){freeLook=!freeLook;persist();return Apply;}',
     'if(option.starts_with(L"Auto-open doors: ")){autoDoors=!autoDoors;persist();return Apply;} /* MISTER-LINUX doorstoggle */ if(option.starts_with(L"Free look: ")){freeLook=!freeLook;persist();return Apply;}',
     'MISTER-LINUX doorstoggle')
edit('ExplorerMenu.cpp', 'list[row].starts_with(L"Free look: ")||',
     'list[row].starts_with(L"Free look: ")||list[row].starts_with(L"Auto-open doors: ")|| /* MISTER-LINUX doorssides */ ',
     'MISTER-LINUX doorssides')
edit('ExplorerMenu.cpp', 'else if(key=="freeLook")freeLook=value!=0;',
     'else if(key=="freeLook")freeLook=value!=0;else if(key=="autoDoors")autoDoors=value!=0; /* MISTER-LINUX doorsload */ ',
     'MISTER-LINUX doorsload')
edit('ExplorerMenu.cpp', 'f<<"freeLook "<<freeLook<<"\\n";',
     'f<<"freeLook "<<freeLook<<"\\n";f<<"autoDoors "<<autoDoors<<"\\n"; /* MISTER-LINUX doorssave */ ',
     'MISTER-LINUX doorssave')
edit('LevelExplorer.cpp', 'if(!isolationStage&&!g_survival.active)logic.autoDoor(',
     'if(menu.autoDoors /* MISTER-LINUX doorsmenu */ &&!isolationStage&&!g_survival.active)logic.autoDoor(',
     'MISTER-LINUX doorsmenu')
print('patched (28):', ', '.join(done))

# 29. The fill loop (edit 9, raster_fast.inc): what does not change over a triangle is worked out once for it instead of
#     at every pixel: the three corners' light as floats (nine integer-to-float conversions a lit pixel), the fog and
#     additive flags, and the texture's first texel (the writes to the picture and the depth buffer could alias the
#     polygon, so the compiler read them again at every pixel). The arithmetic and its order are the same: the same
#     pixels (2026-12-16, about 19,500 shaded pixels a frame at 450 to 500 CPU cycles each on the SS1).
edit('LevelExplorer.cpp',
     'const unsigned flatR=GetRValue(polygon.color),flatG=GetGValue(polygon.color),flatB=GetBValue(polygon.color);\n            for(int y=y0;y<=y1;++y){',
     'const unsigned flatR=GetRValue(polygon.color),flatG=GetGValue(polygon.color),flatB=GetBValue(polygon.color);\n'
     '            const float c00=float(c0[0]),c01=float(c0[1]),c02=float(c0[2]),c10=float(c1[0]),c11=float(c1[1]),c12=float(c1[2]),c20=float(c2[0]),c21=float(c2[1]),c22=float(c2[2]); /* MISTER-LINUX rasterhoist */\n'
     '            const bool pfog=polygon.fog,padd=polygon.additive;const auto* texels=textured?polygon.texture->data():nullptr;\n'
     '            for(int y=y0;y<=y1;++y){',
     'MISTER-LINUX rasterhoist')
edit('LevelExplorer.cpp',
     'lr=byteOf(u*float(c0[0])+v*float(c1[0])+w*float(c2[0]));lg=byteOf(u*float(c0[1])+v*float(c1[1])+w*float(c2[1]));lb=byteOf(u*float(c0[2])+v*float(c1[2])+w*float(c2[2]));',
     'lr=byteOf(u*c00+v*c10+w*c20);lg=byteOf(u*c01+v*c11+w*c21);lb=byteOf(u*c02+v*c12+w*c22); /* MISTER-LINUX rasterlight */',
     'MISTER-LINUX rasterlight')
edit('LevelExplorer.cpp',
     'auto tex=(*polygon.texture)[std::clamp(int(ty),0,255)*256+std::clamp(int(tx),0,255)];if(!(tex>>24))continue;\n                        unsigned lr=flatR',
     'auto tex=texels[std::clamp(int(ty),0,255)*256+std::clamp(int(tx),0,255)]; /* MISTER-LINUX rastertexel */ if(!(tex>>24))continue;\n                        unsigned lr=flatR',
     'MISTER-LINUX rastertexel')
edit('LevelExplorer.cpp',
     'if(polygon.fog){const unsigned f=255-byteOf(',
     'if(pfog /* MISTER-LINUX rasterfog */){const unsigned f=255-byteOf(',
     'MISTER-LINUX rasterfog')
edit('LevelExplorer.cpp',
     '                    if(polygon.additive){auto previous=prow[x];',
     '                    if(padd /* MISTER-LINUX rasteradd */){auto previous=prow[x];',
     'MISTER-LINUX rasteradd')
print('patched (29):', ', '.join(done))

# 30. (dropped) Half-size texture copies for the half-resolution picture were built and measured on the SS1 on
#     2026-12-16: standing at the start of level 1.1.1 the fill loop took 15.6 ms with them and 15.5 ms without, so
#     the change (a slightly coarser close-up texture) is not in.

# 31. QOL.txt (WindyCityJess, 2026-12-16: company logos skipped, story intros kept): at the start the legal notice and the
#     Fox, Acclaim and Probe logo films are not queued; the game's intro film still plays (and a press still skips
#     it). AT_LOGOS=1 in the environment plays them all as before.
edit('LevelExplorer.cpp', 'for(auto name:{"LEGAL","FOX","ACCLAIM","PROBE","INTRO"})scene.queueMovie(name);',
     '{static const bool logos=getenv("AT_LOGOS")!=nullptr; /* MISTER-LINUX nologos */ for(auto name:{"LEGAL","FOX","ACCLAIM","PROBE","INTRO"})if(logos||std::string_view(name)=="INTRO")scene.queueMovie(name);}',
     'MISTER-LINUX nologos')
print('patched (31):', ', '.join(done))

# 32. v0.9.8-beta (2026-12-16): split-screen (ExplorerSplitScreen.inc) lists the controllers through SDL3, which the
#     MiSTer build has none of. Here it lists none: split-screen has no second player on the MiSTer (yet); the menu
#     pages still open and say "Connect a controller". Only for a tree that has the file.
if os.path.exists(os.path.join(R, 'ExplorerSplitScreen.inc')):
    edit('ExplorerSplitScreen.inc',
         '        SDL_InitSubSystem(SDL_INIT_GAMEPAD);\n'
         '        int count = 0;\n'
         '        SDL_JoystickID* ids = SDL_GetGamepads(&count);\n'
         '        std::vector<unsigned> list;\n'
         '        for (int i = 0; i < count; ++i) { list.push_back(unsigned(ids[i])); }\n'
         '        SDL_free(ids);\n'
         '        return list;\n',
         '#ifdef _WIN32 // MISTER-LINUX splitpads\n'
         '        SDL_InitSubSystem(SDL_INIT_GAMEPAD);\n'
         '        int count = 0;\n'
         '        SDL_JoystickID* ids = SDL_GetGamepads(&count);\n'
         '        std::vector<unsigned> list;\n'
         '        for (int i = 0; i < count; ++i) { list.push_back(unsigned(ids[i])); }\n'
         '        SDL_free(ids);\n'
         '        return list;\n'
         '#else\n'
         '        return {};\n'
         '#endif\n',
         'MISTER-LINUX splitpads')
    edit('ExplorerSplitScreen.inc',
         '        const char* name = SDL_GetGamepadNameForID(SDL_JoystickID(id));\n',
         '#ifdef _WIN32 // MISTER-LINUX splitname\n'
         '        const char* name = SDL_GetGamepadNameForID(SDL_JoystickID(id));\n'
         '#else\n'
         '        const char* name = nullptr; (void)id;\n'
         '#endif\n',
         'MISTER-LINUX splitname')
print('patched (32):', ', '.join(done))

# 33. The PC version's four extra CD tracks in the arena modes (WindyCityJess 2026-12-17: "Put the four tracks into the
#     port's own arena modes"). The 1996 PC disc has four pieces the PlayStation disc lacks: PC tracks 14-17, played
#     there only on the ten network levels L900-L909 (TRILOGY.EXE's level -> track table). Copied from your own PC disc
#     to GameData/PS1/Music/track27.wav .. track30.wav (after the PlayStation's 2-26; pc_arena_music.py), they play in
#     Survival (Colony Hive, Foundry Lair, Derelict Lair: 27-29; Queen's Revenge in any arena: 30) and Extermination
#     (decks 1-4: 27-30). Without the files, or with AT_ARENA_MUSIC=0, the music is the port's own as before.
edit('LevelExplorer.cpp', 'constexpr int ExterminationLevel2Track=20;',
     'constexpr int ExterminationLevel2Track=20;\n'
     '// MISTER-LINUX arenamusic: the PC disc\'s four extra tracks (27-30) in the arena modes, when they are there\n'
     'static int misterArenaTrack(const std::filesystem::path& root,unsigned extermination,bool survival,bool queens,unsigned arena,int fallback){\n'
     '    static const bool off=[]{const char* v=getenv("AT_ARENA_MUSIC");return v&&v[0]==\'0\';}();\n'
     '    int t=0;if(extermination)t=26+int(std::clamp(extermination,1u,4u));else if(survival)t=queens?30:27+int(arena%3);\n'
     '    if(!t||off)return fallback;char n[32];std::snprintf(n,sizeof n,"track%02d.wav",t);\n'
     '    const bool have=std::filesystem::exists(root/"GameData/PS1/Music"/n);\n'
     '    static int told=0;if(told!=(have?t:-t)){told=have?t:-t;std::fprintf(stderr,have?"mister: arena music %s\\n":"mister: arena music %s missing, the original track\\n",n);}\n'
     '    return have?t:fallback;}',
     'MISTER-LINUX arenamusic')
edit('LevelExplorer.cpp', 'front?2:isolationStage==2?ExterminationLevel2Track:explorerPs1Track(root,mission.sourceCode)',
     'front?2:misterArenaTrack(root,isolationStage,g_survival.active,g_survival.cfg.queensRevenge(),menu.survivalArena,isolationStage==2?ExterminationLevel2Track:explorerPs1Track(root,mission.sourceCode)) /* MISTER-LINUX arenamusic sync */',
     'MISTER-LINUX arenamusic sync')
edit('LevelExplorer.cpp', 'int ps1Track=isolationStage==2?ExterminationLevel2Track:explorerPs1Track(root,requestedCode);',
     'int ps1Track=misterArenaTrack(root,isolationStage,g_survival.active,g_survival.cfg.queensRevenge(),menu.survivalArena,isolationStage==2?ExterminationLevel2Track:explorerPs1Track(root,requestedCode)); /* MISTER-LINUX arenamusic load */',
     'MISTER-LINUX arenamusic load')
print('patched (33):', ', '.join(done))

# 34. ExplorerStr.h, the PlayStation movies' decoder (WindyCityJess 2026-12-22, after a perf profile of the intro film on
#     the MiSTer: the decoder took a whole processor, 17 % of it in the C library's lround, called for every colour
#     value of every pixel and every sample of every 8x8 block, and 10 % in reading the bitstream a bit at a time).
#     The same pictures, bit for bit (build-tools/str_test.sh compares every frame of the films with the unpatched
#     decoder's):
#       - rounding to 0..255 without lround (strRound255: the whole part, one more from .5 up, as lround gives for
#         what is not clamped away);
#       - the next 16 bits of the stream from two of its words, not sixteen single-bit reads.
edit('ExplorerStr.h', '    static unsigned u16(const unsigned char* p) { return unsigned(p[0]) | (unsigned(p[1]) << 8); }\n',
     '    static unsigned u16(const unsigned char* p) { return unsigned(p[0]) | (unsigned(p[1]) << 8); }\n'
     '    // MISTER-LINUX strround: std::clamp(std::lround(t), 0L, 255L) without the library call\n'
     '    static unsigned strRound255(double t) { if (!(t > 0)) return 0; if (t >= 255) return 255; const int r = int(t); return unsigned(t - r >= .5 ? r + 1 : r); }\n',
     'MISTER-LINUX strround')
edit('ExplorerStr.h', 'auto clamp = [](double c) { return unsigned(std::clamp(std::lround(c), 0L, 255L)); };',
     'auto clamp = [](double c) { return strRound255(c); };   /* MISTER-LINUX strround colour */',
     'MISTER-LINUX strround colour')
edit('ExplorerStr.h', 'out[y * 8 + x] = (unsigned char)std::clamp(std::lround(s + 128), 0L, 255L); }',
     'out[y * 8 + x] = (unsigned char)strRound255(s + 128); }   /* MISTER-LINUX strround idct */',
     'MISTER-LINUX strround idct')
edit('ExplorerStr.h', 'unsigned peek(unsigned n) const { unsigned v = 0; for (unsigned i = 0; i < n; ++i) v = (v << 1) | bit(pos + i); return v; }',
     '/* MISTER-LINUX strpeek: up to 16 bits from the word at pos and the one after (a word past the end reads as 0, as bit() has it) */\n'
     '        unsigned peek(unsigned n) const { const size_t w = pos / 16 * 2; const unsigned a = w + 1 < size ? u16(data + w) : 0, b = w + 3 < size ? u16(data + w + 2) : 0;\n'
     '            return n ? (((a << 16) | b) >> (32 - unsigned(pos % 16) - n)) & ((1u << n) - 1u) : 0; }',
     'MISTER-LINUX strpeek')
print('patched (34):', ', '.join(done))
