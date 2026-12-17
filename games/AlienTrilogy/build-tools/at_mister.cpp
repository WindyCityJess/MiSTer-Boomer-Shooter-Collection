// at_mister.cpp: Alien Trilogy (Atlantean98's port) on the MiSTer hybrid core: the program's start, the screen
// (RGB565, MH_MODE_320x240 or 640x480), the sound (the core's 44.1 kHz stream), the keyboard and the pad.
//
// The pad, as in the other first-person games on the jfSW core (its J1 list "Fire, Open, Jump, Crouch, Next Weapon,
// Use Item, Map, Menu" on R B A L Y X Select Start): R and R2 fire, B and A use / open (Alien Trilogy has no jump),
// L reloads (no crouch), Y the next weapon, L2 the weapon before, X throws a grenade, Select the map, Start the pause
// menu; L3 runs, R3 centers the view (and, held, is the original's look up / down), L4 quick save, R4 quick load
// (F5 / F8: the port's save states, "Save anywhere" on). Left stick and d-pad walk and strafe, right stick turns and
// looks. In menus A / the MiSTer menu's OK confirm, B / Back go back, the d-pad and the stick move.
// Rumble: the port's own (ExplorerController::rumble), through MH_Rumble.
//
// Off the MiSTer (a PC, for tests) it runs without a screen: AT_SHOTS="frame,frame..." writes those frames to
// shot_<frame>.bmp, AT_KEYS="frame:vk:down,..." presses keys, AT_PAD="frame:buttons,..." holds pad buttons
// (ExplorerController bits), AT_FRAMES=n leaves after n frames.
// MiSTer port, WindyCityJess 2026-12-12. MIT, as the game it builds.
#include <cstring>
#include <windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <filesystem>
#include <map>
#include <sstream>
#include <string>
#include <thread>
#include <vector>
#include <execinfo.h>
#include <unistd.h>
#include "ExplorerController.h"
#include "ExplorerGpu.h"
#include "ExplorerCompression.h"
extern "C" {
#include "mister_hybrid.h"
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int);
void compatSetArgs(int argc, char** argv, const std::string& exe);
void compatSetScreen(int w, int h);
void compatKeyEvent(int vk, bool down);

static bool hybrid = false;
static unsigned frameCount = 0;
static int screenW = 320, screenH = 240;

// ---------------------------------------------------------------- tests off the MiSTer
static std::vector<unsigned> shotFrames;
static std::multimap<unsigned, std::array<int, 2>> keyScript;
static std::map<unsigned, unsigned> padScript;
static unsigned lastFrame = 0, scriptedPad = 0;
static std::map<unsigned, float> lookScript; static float scriptedLookY = 0;   // AT_LOOK=frame:y (the right stick's y, -1..1; tests)
static std::vector<std::string> split(const std::string& s, char c) { std::vector<std::string> out; std::stringstream in(s); std::string w; while (std::getline(in, w, c)) if (!w.empty()) out.push_back(w); return out; }
static void readScripts() {
    if (auto* v = getenv("AT_SHOTS")) for (auto& w : split(v, ',')) shotFrames.push_back(unsigned(std::stoul(w)));
    if (auto* v = getenv("AT_KEYS")) for (auto& w : split(v, ',')) { auto p = split(w, ':'); if (p.size() >= 2) keyScript.insert({unsigned(std::stoul(p[0])), {std::stoi(p[1]), p.size() > 2 ? std::stoi(p[2]) : -1}}); }
    if (auto* v = getenv("AT_PAD")) for (auto& w : split(v, ',')) { auto p = split(w, ':'); if (p.size() == 2) padScript[unsigned(std::stoul(p[0]))] = unsigned(std::stoul(p[1], nullptr, 0)); }
    if (auto* v = getenv("AT_LOOK")) for (auto& w : split(v, ',')) { auto p = split(w, ':'); if (p.size() == 2) lookScript[unsigned(std::stoul(p[0]))] = std::stof(p[1]); }
    if (auto* v = getenv("AT_FRAMES")) lastFrame = unsigned(std::stoul(v));
}
static void writeBmp(const char* path, const uint32_t* px, int w, int h) {
    FILE* f = std::fopen(path, "wb"); if (!f) return;
    BITMAPFILEHEADER fh{}; BITMAPINFOHEADER ih{};
    fh.bfType = 0x4d42; fh.bfOffBits = sizeof fh + sizeof ih; fh.bfSize = fh.bfOffBits + DWORD(w * h * 4);
    ih.biSize = sizeof ih; ih.biWidth = w; ih.biHeight = -h; ih.biPlanes = 1; ih.biBitCount = 32;
    std::fwrite(&fh, sizeof fh, 1, f); std::fwrite(&ih, sizeof ih, 1, f); std::fwrite(px, 4, size_t(w) * h, f); std::fclose(f);
}

// ---------------------------------------------------------------- screen
static std::vector<uint16_t> frame565;
static double threadCpuMs() { timespec t; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
// CPU-time marks through a frame (AT_STAGES=1): 1 = level render starts, 2 = it ends, 3 = present starts, 0 = present
// ends. Each segment's average goes in the log every 300 frames: logic (0->1), render (1->2), HUD (2->3), present (3->0).
static double markSum[4], markLast; static int markPrev = 0; static unsigned markFrames = 0;
void atMark(int k) {
    static const bool on = getenv("AT_STAGES") != nullptr; if (!on) return;
    double now = threadCpuMs(); markSum[k] += now - markLast; markLast = now; markPrev = k;
    if (k == 0 && ++markFrames == 300) {
        std::fprintf(stderr, "at: split ms logic %.1f render %.1f hud %.1f present %.1f\n", markSum[1] / 300, markSum[2] / 300, markSum[3] / 300, markSum[0] / 300);
        markFrames = 0; for (auto& s : markSum) s = 0;
    }
}
// The menus at 640x480, play at 320x240 (each frame, before the game paints: patch_linux.py "menuscreen"). The
// game's menus are laid out for 480 lines or more: at 240 their rows run together and their letters are 4 to 8
// pixels tall. Play stays at 320x240 for speed. AT_640 keeps 640x480 throughout.
void atMenuScreen(bool large) {
    static int current = -1; static const bool always = getenv("AT_640") != nullptr; if (always) return;
    if (int(large) == current) return; current = int(large);
    if (hybrid) {
        int mode = large && MH_ModeAvailable(MH_MODE_640x480) ? MH_MODE_640x480 : MH_MODE_320x240;
        if (MH_Width() != MH_ModeWidth(mode) || MH_Height() != MH_ModeHeight(mode)) MH_SetMode(mode);
        screenW = MH_Width(); screenH = MH_Height();
    } else { screenW = large ? 640 : 320; screenH = large ? 480 : 240; }
    compatSetScreen(screenW, screenH);
}

void misterPresent(const uint32_t* px, int w, int h) {
    atMark(3);
    struct EndMark { ~EndMark() { atMark(0); } } endMark;
    ++frameCount;
    {   // the game's CPU time a frame (its main thread), in the log every 300 frames
        static double start = threadCpuMs(); static auto wall = std::chrono::steady_clock::now();
        if (frameCount % 300 == 0) {
            double now = threadCpuMs(); auto wnow = std::chrono::steady_clock::now();
            double secs = std::chrono::duration<double>(wnow - wall).count();
            std::fprintf(stderr, "at: frames %u: %.1f ms CPU a frame, %.1f fps\n", frameCount, (now - start) / 300, 300 / secs);
            start = now; wall = wnow;
        }
    }
    if (std::find(shotFrames.begin(), shotFrames.end(), frameCount) != shotFrames.end()) {
        char name[64]; std::snprintf(name, sizeof name, "shot_%u.bmp", frameCount); writeBmp(name, px, w, h);
        std::fprintf(stderr, "at: wrote %s\n", name);
    }
    if (lastFrame && frameCount >= lastFrame) { std::fprintf(stderr, "at: %u frames\n", frameCount); std::fflush(stderr); if (getenv("AT_EXIT")) exit(0); _exit(0); }
    if (!hybrid) { if (!getenv("AT_FAST")) std::this_thread::sleep_for(std::chrono::milliseconds(16)); return; }
    if (!MH_CheckAlive()) { int code = MH_CoreReloaded() ? 43 : 0; MH_Close(); _exit(code); }
    int mw = MH_Width(), mh = MH_Height();
    {   // a still menu screen (640x480): the same picture a third time is not converted and presented again
        static std::vector<uint32_t> last; static int same = 0;
        const size_t n = size_t(w) * size_t(h);
        if (n > size_t(320) * 240 && !getenv("AT_PRESENT_ALL")) {
            if (last.size() == n && !std::memcmp(last.data(), px, n * 4)) ++same;
            else { last.assign(px, px + n); same = 0; }
            if (same >= 3) { uint32_t field = MH_FieldCounter(); MH_WaitFrame(field); return; }
        } else if (!last.empty()) { last.clear(); same = 0; }
    }
    auto* out = static_cast<uint16_t*>(MH_FrameBuffer());
    bool own = !out; if (own) { frame565.resize(size_t(mw) * mh); out = frame565.data(); }
    for (int y = 0; y < mh; ++y) {
        uint16_t* o = out + size_t(y) * mw;
        if (y >= h) { std::fill(o, o + mw, 0); continue; }
        const uint32_t* s = px + size_t(y) * w; int n = std::min(w, mw);
        for (int x = 0; x < n; ++x) { uint32_t c = s[x]; o[x] = uint16_t(((c >> 8) & 0xf800) | ((c >> 5) & 0x07e0) | ((c >> 3) & 0x001f)); }
        if (n < mw) std::fill(o + n, o + mw, 0);
    }
    uint32_t field = MH_FieldCounter();
    if (own) MH_Present(out, mw * 2); else MH_PresentBuffer();
    MH_WaitFrame(field);
}

// ---------------------------------------------------------------- sound
void misterAudioWrite(const short* stereo, unsigned frames) {
    if (!hybrid) { std::this_thread::sleep_for(std::chrono::microseconds(uint64_t(frames) * 1000000 / 44100)); return; }
    static std::vector<uint32_t> buf; buf.resize(frames);
    for (unsigned i = 0; i < frames; ++i) buf[i] = uint32_t(uint16_t(stereo[i * 2])) | (uint32_t(uint16_t(stereo[i * 2 + 1])) << 16);
    MH_AudioWrite(buf.data(), int(frames), 2048);
}

// ---------------------------------------------------------------- keyboard and the pad's keys
static mh_input input{};
static uint32_t keysBefore[16];
static int vkOfHID(int hid) {
    if (hid >= 4 && hid <= 29) return 'A' + (hid - 4);
    if (hid >= 30 && hid <= 38) return '1' + (hid - 30);
    if (hid >= 58 && hid <= 69) return VK_F1 + (hid - 58);
    switch (hid) {
    case 39: return '0'; case 40: return VK_RETURN; case 41: return VK_ESCAPE; case 42: return VK_BACK; case 43: return VK_TAB;
    case 44: return VK_SPACE; case 45: return VK_OEM_MINUS; case 46: return VK_OEM_PLUS; case 47: return VK_OEM_4; case 48: return VK_OEM_6;
    case 51: return VK_OEM_1; case 52: return VK_OEM_7; case 53: return VK_OEM_3; case 54: return VK_OEM_COMMA; case 55: return VK_OEM_PERIOD; case 56: return VK_OEM_2;
    case 73: return VK_INSERT; case 74: return VK_HOME; case 75: return VK_PRIOR; case 76: return VK_DELETE; case 77: return VK_END; case 78: return VK_NEXT;
    case 79: return VK_RIGHT; case 80: return VK_LEFT; case 81: return VK_DOWN; case 82: return VK_UP;
    case 224: case 228: return VK_CONTROL; case 225: case 229: return VK_SHIFT; case 226: case 230: return VK_MENU;
    }
    return 0;
}
static int paddleL = 0, paddleR = 0;
void compatPollInput() {
    for (auto it = keyScript.begin(); it != keyScript.end() && it->first <= frameCount;) {
        int vk = it->second[0], down = it->second[1];
        if (down < 0) { compatKeyEvent(vk, true); keyScript.insert({frameCount + 3, {vk, 0}}); } else compatKeyEvent(vk, down != 0);
        it = keyScript.erase(it);
    }
    if (!lookScript.empty() && lookScript.begin()->first <= frameCount) { scriptedLookY = lookScript.begin()->second; lookScript.erase(lookScript.begin()); }
    if (!padScript.empty() && padScript.begin()->first <= frameCount) { scriptedPad = padScript.begin()->second; padScript.erase(padScript.begin()); }
    if (!hybrid) return;
    MH_ReadInput(&input);
    for (int i = 0; i < 16; ++i) {
        uint32_t diff = input.keys[i] ^ keysBefore[i];
        for (int b = 0; diff && b < 32; ++b) if (diff & (1u << b)) { diff &= ~(1u << b); compatKeyEvent(vkOfHID(MH_KeyToHID(i * 32 + b)), (input.keys[i] >> b) & 1); }
        keysBefore[i] = input.keys[i];
    }
    int l4 = 0, r4 = 0; MH_ReadPaddles(&l4, &r4);   // L4 quick save, R4 quick load: the port's save state keys
    if (l4 != paddleL) compatKeyEvent(VK_F5, l4); if (r4 != paddleR) compatKeyEvent(VK_F8, r4);
    paddleL = l4; paddleR = r4;
}

// ---------------------------------------------------------------- ExplorerController: the MiSTer pad
static uint64_t rumbleUntil = 0;
bool ExplorerController::initialize() { initialized = true; return true; }
ExplorerController::~ExplorerController() { stopRumble(); }
std::array<float, 2> ExplorerController::stick(short x, short y, float deadzone) {
    float fx = x / 32767.f, fy = y / 32767.f, m = std::hypot(fx, fy);
    if (m <= deadzone) return {0, 0};
    float scale = std::min(1.f, (m - deadzone) / (1 - deadzone)) / m; return {std::clamp(fx * scale, -1.f, 1.f), std::clamp(fy * scale, -1.f, 1.f)};
}
ExplorerController::State ExplorerController::poll(float dz, bool focused) {
    State s; if (!initialized) return s;
    s.connected = true; s.playstation = hybrid && MH_PadFamily() == MH_PAD_PLAYSTATION;
    if (rumbling && GetTickCount64() >= rumbleUntil) stopRumble();
    else if (rumbling && hybrid) MH_Rumble(rumbleStrong, rumbleWeak);   // repeated: the motors stop on their own after two seconds
    if (!focused) {
        static const bool log = getenv("AT_PADLOG") != nullptr; static unsigned n = 0;
        if (log && n++ % 300 == 0) std::fprintf(stderr, "at: pad poll while the window is not focused\n");
        previous = 0xffffffffu; return s;
    }
    unsigned b = 0; float lx = 0, ly = 0, rx = 0, ry = 0;
    if (hybrid) {
        uint32_t j = input.joystick[0];
        auto stickValue = [](int8_t v) { return short(std::clamp(int(v) * 258, -32767, 32767)); };
        auto left = stick(stickValue(input.analog_lx[0]), stickValue(input.analog_ly[0]), dz);
        int rxi = input.analog_rx[0], ryi = input.analog_ry[0];
        if (!rxi && !ryi) MH_ReadRightStick(&rxi, &ryi);
        auto right = stick(stickValue(int8_t(rxi)), stickValue(int8_t(ryi)), dz);
        lx = left[0]; ly = left[1]; rx = right[0]; ry = right[1];
        {   // QOL.txt: the OSD's L. / R. Stick Sensitivity lines (the jfSW core's bits 28:26 and 31:29: 100, 125, 150,
            // 200, 300, 25, 50, 75 %), which this port never read (2026-12-16): the left stick reaches full walk
            // sooner or later, the right stick's turn and look scale
            static const float pct[8] = { 1.f, 1.25f, 1.5f, 2.f, 3.f, .25f, .5f, .75f };
            const float l = pct[(input.osd_status >> 26) & 7], r = pct[(input.osd_status >> 29) & 7];
            lx = std::clamp(lx * l, -1.f, 1.f); ly = std::clamp(ly * l, -1.f, 1.f); rx *= r; ry *= r;
        }
        // a first-person game drops the d-pad directions Main_MiSTer adds for a stick pushed far (hybrid/CLAUDE.md)
        uint32_t dpad = j & 15, fromStick = MH_StickDpad(input.analog_lx[0], input.analog_ly[0]);
        if (fromStick) dpad &= ~fromStick;
        int l2 = 0, r2 = 0, l3 = 0, r3 = 0; MH_ReadTriggerButtons(&l2, &r2); MH_ReadStickButtons(&l3, &r3);
        if (j & MH_JOY_BUTTON(0) || r2) b |= Fire;                    // R, R2
        if (j & (MH_JOY_BUTTON(1) | MH_JOY_BUTTON(2))) b |= Use;      // B, A: open / use
        if (j & MH_JOY_BUTTON(3)) b |= Reload;                        // L
        if (j & MH_JOY_BUTTON(4)) b |= Next;                          // Y
        if (j & MH_JOY_BUTTON(5)) b |= Grenade;                       // X
        if (j & MH_JOY_BUTTON(6)) b |= Map;                           // Select
        if (j & MH_JOY_BUTTON(7)) b |= Pause;                         // Start
        if (l2) b |= Previous;                                        // L2
        {   // L3: sprint, a toggle (QOL.txt "toggle vs. hold", 2026-12-16: it was held); AT_SPRINT_HOLD=1 keeps the hold
            static const bool hold = getenv("AT_SPRINT_HOLD") != nullptr; static bool sprintOn = false, l3Was = false;
            if (l3 && !l3Was) sprintOn = !sprintOn;
            l3Was = l3 != 0;
            if (hold ? l3 != 0 : sprintOn) b |= Sprint;
        }
        if (r3) b |= Look;                                            // R3: center the view
        // menus: A / OK confirm, B / Back go back; d-pad and stick move
        int ok = 0, back = 0; MH_MenuButtonsPressed(input.osd_status, j, &ok, &back);
        if (ok || (j & MH_JOY_BUTTON(2))) b |= Confirm;
        if (back || (j & MH_JOY_BUTTON(1))) b |= Cancel;
        if (dpad & MH_JOY_UP) { b |= Up; ly = std::max(-1.f, ly - 1); }
        if (dpad & MH_JOY_DOWN) { b |= Down; ly = std::min(1.f, ly + 1); }
        if (dpad & MH_JOY_LEFT) { b |= Left; lx = std::max(-1.f, lx - 1); }
        if (dpad & MH_JOY_RIGHT) { b |= Right; lx = std::min(1.f, lx + 1); }
        {   // AT_PADLOG=1: what the pad sends, when it changes (tests)
            static const bool log = getenv("AT_PADLOG") != nullptr; static uint32_t lastJ = ~0u; static unsigned lastB = ~0u;
            if (log && (j != lastJ || b != lastB)) { std::fprintf(stderr, "at: pad joystick %08x osd %02x l3 %d r3 %d -> buttons %05x focused\n", j, unsigned(input.osd_status), l3, r3, b); lastJ = j; lastB = b; }
        }
        b |= scriptedPad;   // AT_PAD (tests) on the MiSTer too, with the real pad
        if (scriptedLookY) ry = scriptedLookY;
        if (scriptedPad & Up) ly = -1; if (scriptedPad & Down) ly = 1; if (scriptedPad & Left) lx = -1; if (scriptedPad & Right) lx = 1;
    } else {
        b = scriptedPad; ry = scriptedLookY;
        if (b & Up) ly = -1; if (b & Down) ly = 1; if (b & Left) lx = -1; if (b & Right) lx = 1;
    }
    if (ly < -.5f) b |= Up; if (ly > .5f) b |= Down; if (lx < -.5f) b |= Left; if (lx > .5f) b |= Right;
    s.moveX = lx; s.moveY = -ly; s.lookX = rx; s.lookY = ry; s.buttons = b;
    s.raw = b; s.rawPressed = s.raw & ~previousRaw; previousRaw = s.raw;
    s.pressed = b & ~previous; previous = b;
    return s;
}
// QOL.txt, the OSD cheat menu (2026-12-16): the core's option word and its Cheats page triggers for the game
// (LevelExplorer.cpp, patch_linux.py edit 21); 0 without the core
unsigned long long atOsdStatus() { return hybrid ? (unsigned long long)MH_OSDStatus() : 0ull; }
int atOsdTriggers() { return hybrid ? MH_OSDTriggers() : 0; }
std::string ExplorerController::name() const { return hybrid ? "MiSTer controller" : "No controller connected"; }
bool ExplorerController::rumble(float low, float high, unsigned duration) {
    rumbleStrong = int(std::clamp(low, 0.f, 1.f) * 255); rumbleWeak = int(std::clamp(high, 0.f, 1.f) * 255);
    rumbleUntil = GetTickCount64() + std::max(1u, duration); rumbling = rumbleStrong > 0 || rumbleWeak > 0;
    if (hybrid) MH_Rumble(rumbleStrong, rumbleWeak);
    if (getenv("AT_RUMBLELOG") && rumbling) std::fprintf(stderr, "at: rumble %d %d %u ms\n", rumbleStrong, rumbleWeak, duration);
    return true;
}
void ExplorerController::stopRumble() { if (rumbling && hybrid) MH_Rumble(0, 0); rumbling = false; }

// ---------------------------------------------------------------- the GPU renderers: none (the software one draws)
struct ExplorerGpu::Impl {};
ExplorerGpu::ExplorerGpu() {} ExplorerGpu::~ExplorerGpu() {}
bool ExplorerGpu::initialize(HWND, const std::filesystem::path&, unsigned, bool) { return false; }
std::vector<unsigned> ExplorerGpu::supportedAntialiasing() const { return {0}; }
unsigned ExplorerGpu::setAntialiasing(unsigned) { return 0; } unsigned ExplorerGpu::antialiasing() const { return 0; }
void ExplorerGpu::setTextureFiltering(unsigned) {} unsigned ExplorerGpu::textureFiltering() const { return 0; }
void ExplorerGpu::setVsync(bool) {} void ExplorerGpu::invalidate() {}
HDC ExplorerGpu::begin(unsigned, unsigned, unsigned, unsigned) { return nullptr; }
void ExplorerGpu::opaqueFan(const std::vector<unsigned>*, const ExplorerGpuVertex*, unsigned, bool) {}
void ExplorerGpu::triangle(const std::vector<unsigned>*, const std::array<ExplorerGpuVertex, 3>&, bool, bool, bool) {}
void ExplorerGpu::sprite(const std::vector<unsigned>&, unsigned, unsigned, float, float, float, float, bool, float, float, float) {}
void ExplorerGpu::damageFlash(float) {} void ExplorerGpu::setCrt(bool) {} void ExplorerGpu::setBrightness(float) {} void ExplorerGpu::setFogScale(float) {}
void ExplorerGpu::setGrade(const unsigned char*, bool) {}
void ExplorerGpu::hudSprite(const std::vector<unsigned>&, unsigned, unsigned, float, float, float) {}
void ExplorerGpu::hudLayer(const unsigned*, unsigned, unsigned, unsigned) {}
void ExplorerGpu::setDepthOfField(float) {} void ExplorerGpu::finish(bool, unsigned) {} void ExplorerGpu::setPhotoFilter(unsigned) {}
void ExplorerGpu::screenshot(const std::filesystem::path&) {} const char* ExplorerGpu::name() const { return "none"; }
unsigned ExplorerGpu::drawCalls() const { return 0; } unsigned ExplorerGpu::triangles() const { return 0; }
#if __has_include("ExplorerSplitScreen.inc")
// v0.9.8-beta (2026-12-16): split-screen's hooks. No GPU renderer here and one pad (split-screen lists none on the
// MiSTer: patch_linux.py 32), so these are never asked to do anything.
void ExplorerGpu::splitView(int) {}
void ExplorerGpu::spriteQuad(const std::vector<unsigned>&, unsigned, unsigned, const std::array<float, 8>&, float, float, float, bool) {}
void ExplorerController::avoid(unsigned instance) { avoided = instance; }
#endif

// ---------------------------------------------------------------- Windows' Compression API: replays stored as they are
// (the packed ATFMV002 movies of older imports are not read; the importer now keeps the disc's STR movies)
extern "C" {
BOOL CreateCompressor(DWORD algorithm, void*, COMPRESSOR_HANDLE* h) { if (algorithm == CompressLzms) return FALSE; *h = (void*)1; return TRUE; }
BOOL CloseCompressor(COMPRESSOR_HANDLE) { return TRUE; }
BOOL CreateDecompressor(DWORD algorithm, void*, DECOMPRESSOR_HANDLE* h) { if (algorithm == CompressLzms) return FALSE; *h = (void*)1; return TRUE; }
BOOL CloseDecompressor(DECOMPRESSOR_HANDLE) { return TRUE; }
BOOL Compress(COMPRESSOR_HANDLE, const void* in, SIZE_T n, void* out, SIZE_T size, SIZE_T* done) {
    if (done) *done = n; if (!out || size < n) { SetLastError(122); return FALSE; } std::memcpy(out, in, n); return TRUE;
}
BOOL Decompress(DECOMPRESSOR_HANDLE, const void* in, SIZE_T n, void* out, SIZE_T size, SIZE_T* done) {
    if (done) *done = n; if (!out || size < n) { SetLastError(122); return FALSE; } std::memcpy(out, in, n); return TRUE;
}
}

// ---------------------------------------------------------------- start
static void crashed(int sig) {
    void* frames[48]; int n = backtrace(frames, 48);
    std::fprintf(stderr, "at: signal %d\n", sig); backtrace_symbols_fd(frames, n, 2);
    if (hybrid) MH_Close(); _exit(128 + sig);
}
int main(int argc, char** argv) {
    std::signal(SIGSEGV, crashed); std::signal(SIGBUS, crashed); std::signal(SIGFPE, crashed); std::signal(SIGILL, crashed); std::signal(SIGABRT, crashed);
    readScripts();
    // the game's folder: GameData/ and decompilation/ are there; the port finds it four folders above its program
    std::string root = getenv("AT_ROOT") ? getenv("AT_ROOT") : std::filesystem::current_path().string();
    hybrid = !getenv("AT_HEADLESS") && MH_Open();
    if (hybrid) {
        int mode = getenv("AT_640") ? MH_MODE_640x480 : MH_MODE_320x240;
        if (!MH_ModeAvailable(mode)) mode = MH_MODE_320x240;
        MH_SetFormat(MH_FORMAT_RGB565); MH_SetMode(mode); MH_AudioEnable(1);
        // the game's logo over the core's picture until the first frame: logos/ALIENTRI.mhl next to the program
        // (build-tools/make_atlogo.py; the game's own lettering, so it is not in the repo)
        MH_GameLogoLoading("ALIENTRI", "Alien Trilogy");
        screenW = MH_Width(); screenH = MH_Height();
    } else if (getenv("AT_640")) { screenW = 640; screenH = 480; }
    compatSetScreen(screenW, screenH);
    std::fprintf(stderr, "at: %s, %dx%d, root %s\n", hybrid ? "MiSTer core" : "headless", screenW, screenH, root.c_str());
    compatSetArgs(argc, argv, root + "/decompilation/cpp/build/alientrilogy");
    int code = WinMain(nullptr, nullptr, const_cast<char*>(""), SW_SHOW);
    if (hybrid) { MH_Rumble(0, 0); MH_Close(); }
    return code;
}
