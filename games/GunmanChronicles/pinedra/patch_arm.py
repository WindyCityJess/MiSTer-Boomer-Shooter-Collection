"""Gunman Chronicles SDK (hammermaps/halflife-updated-gunman, branch gunman) built for the MiSTer's ARM: the CMake
files' x86-only parts replaced. Applied by build_gamelibs.sh to its copy of the tree.

- the x87 flags (-march=pentium-m -mfpmath=387) go;
- the client links FreeVGUI (FWGS's open VGUI1, the engine tree's 3rdparty/freevgui) statically, whole, instead of
  Valve's x86 vgui.so: the engine finds InitVGUISupportAPI in the client library;
- SDL2 is the Pinedra runtime's (PINEDRA_SDL2) instead of the tree's x86 copy.

WindyCityJess, 2026-12-18. Written with the assistance of AI.
usage: patch_arm.py <tree>"""
import pathlib, re, sys

root = pathlib.Path(sys.argv[1])


def rep(rel, old, new, regex=False):
    p = root / rel
    t = p.read_text(encoding="utf-8")
    found = re.search(old, t, flags=re.S) if regex else old in t
    if not found and new in t:
        print("already", rel); return
    if regex:
        t2, n = re.subn(old, lambda m: new, t, flags=re.S)
    else:
        n = t.count(old); t2 = t.replace(old, new)
    assert n == 1, (rel, n, old[:60])
    p.write_text(t2, encoding="utf-8", newline="\n")
    print("ok", rel)


rep("CMakeLists.txt", " -march=pentium-m -mfpmath=387>", ">")

rep("cl_dll/CMakeLists.txt",
    r"add_library\(vgui SHARED IMPORTED\).*?(?=# End special case stuff)",
    """# MiSTer Pinedra (ARM): FreeVGUI linked into the client (the engine probes InitVGUISupportAPI there) and the
# Pinedra runtime's SDL2, instead of the x86 vgui.so and libSDL2 of the tree
file(GLOB FREEVGUI_SOURCES
	${FREEVGUI_DIR}/*.cpp
	${FREEVGUI_DIR}/controls/*.cpp
	${FREEVGUI_DIR}/platform/common/*.cpp
	${FREEVGUI_DIR}/platform/posix/*.cpp
	${FREEVGUI_DIR}/platform/xash3d-fwgs/*.cpp)
add_library(vgui STATIC ${FREEVGUI_SOURCES})
set_target_properties(vgui PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_features(vgui PRIVATE cxx_std_11)
target_include_directories(vgui PRIVATE ${FREEVGUI_DIR} ${XASH_ENGINE_DIR} ${XASH_ENGINE_DIR}/../public ${XASH_ENGINE_DIR}/../common)
target_compile_definitions(vgui PRIVATE INTERNAL_VGUI_SUPPORT)
target_include_directories(vgui INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/../utils/vgui/include)

add_library(SDL2 SHARED IMPORTED)
target_include_directories(SDL2 INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/../external)
set_target_properties(SDL2 PROPERTIES IMPORTED_LOCATION "${PINEDRA_SDL2}")

""", regex=True)

# upstream 33c56c3 (2026-12-18) gave MonsterInitDead a bool but left the client's stub as it was: no client builds
if "void CBaseMonster::MonsterInitDead() {}" in (root / "cl_dll/hl/hl_baseentity.cpp").read_text(encoding="utf-8"):
    rep("cl_dll/hl/hl_baseentity.cpp", "void CBaseMonster::MonsterInitDead() {}",
        "void CBaseMonster::MonsterInitDead(bool bSkipActivityReset) {}")

# filesystem_stdio.so is next to the engine (Xash3D_PND), not in the working directory (Xash3D_PND/data) the SDK looks
# in: by name as well (LD_LIBRARY_PATH, and the engine has it loaded already). Without: "Error initializing server"
rep("public/interface.cpp",
    "\t\thDLL = dlopen(szAbsoluteModuleName, RTLD_NOW);\n\t}\n\telse",
    "\t\thDLL = dlopen(szAbsoluteModuleName, RTLD_NOW);\n"
    "\t\tif (!hDLL) // MiSTer Pinedra: next to the program, not in the working directory\n"
    "\t\t\thDLL = dlopen(pModuleName, RTLD_NOW);\n\t}\n\telse")

# the save data is packed: a field's bytes need not be aligned, and on the Cortex-A9 a float (vldr) or 64-bit (ldrd)
# load from an unaligned address is a SIGBUS (seen 2026-12-18: city1a -> city1b -> back to city1a). CRestore's typed
# reads from the save buffer go through memcpy, as FWGS's hlsdk-portable does.
p = root / "dlls/util.cpp"
t = p.read_text(encoding="utf-8")
if "RdU<" not in t:
    head = "int CRestore::ReadField(void* pBaseData, TYPEDESCRIPTION* pFields, int fieldCount, int startField, int size, char* pName, void* pData)\n{"
    a = t.index(head); b = t.index("\nint ", a + len(head))
    body = t[a:b]
    body = re.sub(r"\(\(float\*\)pInputData\)\[(\d)\]", r"RdU<float>(pInputData, \1)", body)
    for ty in ("float", "int", "short", "std::uint64_t"):
        body = body.replace("*(%s*)pInputData" % ty, "RdU<%s>(pInputData, 0)" % ty)
    left = re.findall(r"\((\w[\w:]*)\*\)pInputData", body)
    assert set(left) <= {"char", "byte"}, ("a typed read left", left)  # one-byte reads need no alignment
    helper = ("// MiSTer Pinedra (ARM): the save data is packed; a typed load from it may be unaligned (SIGBUS for float/64-bit)\n"
              "template <typename T>\nstatic inline T RdU(const void* p, int i)\n{\n\tT v;\n"
              "\tmemcpy(&v, (const char*)p + i * sizeof(T), sizeof(T));\n\treturn v;\n}\n\n")
    p.write_text(t[:a] + helper + body + t[b:], encoding="utf-8", newline="\n")
    print("ok dlls/util.cpp (unaligned restore reads)")
else:
    print("already dlls/util.cpp")

# Gunman has no flashlight sprites in hud.txt: GetSpriteIndex gives -1 and the HUD read the sprite and rectangle
# arrays at -1, drawing every frame with a garbage handle and rectangle (2026-12-18: x -11342370, width 7562007).
# Without its sprites the element is switched off.
rep("cl_dll/flashlight.cpp",
    "\tint HUD_flash_beam = gHUD.GetSpriteIndex(\"flash_beam\");\n",
    "\tint HUD_flash_beam = gHUD.GetSpriteIndex(\"flash_beam\");\n"
    "\tif (HUD_flash_empty < 0 || HUD_flash_full < 0 || HUD_flash_beam < 0) // MiSTer Pinedra: Gunman has none\n"
    "\t{\n\t\tm_iFlags &= ~HUD_ACTIVE;\n\t\treturn true;\n\t}\n")

# A weapon whose sprite list is empty (weapon_aicore.txt: 0 entries) left LoadWeaponSprites before its crosshair
# handles were set: they kept a stale handle and rectangle, and the engine drew that as the crosshair (2026-12-18:
# the gauss pistol's PULSE / CHARGE / RAPID strip, whole and opaque, in the middle of the screen). Cleared first.
rep("cl_dll/ammo.cpp",
    "\tpWeapon->hAmmo2 = 0;\n\n\tsprintf(sz, \"sprites/%s.txt\", pWeapon->szName);\n",
    "\tpWeapon->hAmmo2 = 0;\n"
    "\t// MiSTer Pinedra: the crosshairs too, before a missing sprite list returns (they were left stale)\n"
    "\tpWeapon->hCrosshair = pWeapon->hAutoaim = pWeapon->hZoomedCrosshair = pWeapon->hZoomedAutoaim = 0;\n"
    "\tmemset(&pWeapon->rcCrosshair, 0, sizeof(Rect));\n\tmemset(&pWeapon->rcAutoaim, 0, sizeof(Rect));\n"
    "\tmemset(&pWeapon->rcZoomedCrosshair, 0, sizeof(Rect));\n\tmemset(&pWeapon->rcZoomedAutoaim, 0, sizeof(Rect));\n"
    "\n\tsprintf(sz, \"sprites/%s.txt\", pWeapon->szName);\n")

# the SDK's developer cvar gm_info is registered on the first HUD frame with "1" (after userconfig.cfg ran, so a
# "gm_info 0" there was overwritten): a debug line every second in the log. Its default is 0 here.
rep("cl_dll/ammo.cpp",
    'gEngfuncs.pfnRegisterVariable("gm_info", "1", FCVAR_ARCHIVE);',
    'gEngfuncs.pfnRegisterVariable("gm_info", "0", FCVAR_ARCHIVE); // MiSTer Pinedra: off (was "1")')

# the metal frame behind health and armour: its VGUI image (gfx/vgui/640_metalhud*.tga) never showed through
# FreeVGUI on the MiSTer; the client's sprite fallback is drawn instead, always (the sprites come from the same TGAs:
# build-tools/make_metalhud_spr.py, in the data folder)
rep("cl_dll/health.cpp",
    "\tconst bool hasVGuiHud = VGui_UpdateGunmanHud(true, bLargeHud);\n",
    "\tVGui_UpdateGunmanHud(false, false); // MiSTer Pinedra: the sprite casing below instead (FreeVGUI showed no image)\n"
    "\tconst bool hasVGuiHud = false;\n")

# the casing's windows are see-through in the TGAs, and the casing is drawn over the numbers and the pulse graph:
# their black backing (make_metalhud_spr.py: metalhud_back.spr, metalhud_small_back.spr) is drawn first (Jess,
# 2026-12-19: a see-through HUD background is not right)
rep("cl_dll/health.cpp",
    "\tm_hMetalHudSmall = SPR_Load(\"sprites/metalhud_small.spr\");\n",
    "\tm_hMetalHudSmall = SPR_Load(\"sprites/metalhud_small.spr\");\n"
    "\textern HSPRITE g_hMetalHudBack[2]; // MiSTer Pinedra: the windows' backing, drawn under the numbers\n"
    "\tg_hMetalHudBack[0] = SPR_Load(\"sprites/metalhud_back.spr\");\n"
    "\tg_hMetalHudBack[1] = SPR_Load(\"sprites/metalhud_small_back.spr\");\n")
rep("cl_dll/health.cpp",
    "bool CHudHealth::Draw(float flTime)\n{\n",
    "HSPRITE g_hMetalHudBack[2]; // MiSTer Pinedra: large, small\n\n"
    "bool CHudHealth::Draw(float flTime)\n{\n")
rep("cl_dll/health.cpp",
    "\tconst bool hasVGuiHud = false;\n",
    "\tconst bool hasVGuiHud = false;\n"
    "\tif (g_hMetalHudBack[bLargeHud ? 0 : 1]) // MiSTer Pinedra: the windows dark, before the numbers and the graph\n"
    "\t{\n"
    "\t\tSPR_Set(g_hMetalHudBack[bLargeHud ? 0 : 1], 255, 255, 255);\n"
    "\t\tSPR_DrawHoles(0, bLargeHud ? 0 : 1, ScreenHeight - 128, nullptr);\n"
    "\t}\n")

# The original game at 640x480 (Jess, 2026-12-22, from 640x480 shots of the retail game: old-games.com 7-10, the
# manual) shows the small casing (the number panel alone, 640_metalhud_small.tga) with "100" inside its windows; the
# large casing comes from 641 wide on (bLargeHud = ScreenWidth >= 641, as the SDK has it; the 2026-12-19 change to
# 640 is taken back). In the small casing the SDK drew three 19 px digit cells from x 35, so the third digit of "100"
# lay under the pipe. As in the originals: "100" with the number_10 sprite (42 px), 0-99 as the HUD digits, both right
# aligned at x 74 (the originals' "100" glyphs at x 34-73), health at y ScreenHeight-99, armour at ScreenHeight-64.
SMALL_RIGHT = 74
rep("cl_dll/health.cpp",
    "\tconst int iRightEdge = 161 + 40; // nur fuer grosses HUD genutzt\n",
    "\tconst int iRightEdge = bLargeHud ? 161 + 40 : %d; // MiSTer Pinedra: the small casing's edge too (originals)\n"
    % SMALL_RIGHT)
rep("cl_dll/health.cpp",
    "\tif (m_iHealth > 99 && index >= 0 && bLargeHud)\n",
    "\tif (m_iHealth > 99 && index >= 0) // MiSTer Pinedra: \"100\" as one sprite in the small casing too\n")
rep("cl_dll/health.cpp",
    "\telse\n\t\tgHUD.DrawHudNumber(x, y, DHN_3DIGITS, m_iHealth, r, g, b);\n\n\tif (bLargeHud)\n\t\tDrawPulseGraph();\n",
    "\telse // MiSTer Pinedra: the small casing's digits right aligned at its edge (3 cells, the last digit ends there)\n"
    "\t\tgHUD.DrawHudNumber(iRightEdge - gHUD.GetHudNumberWidth(0, 3, DHN_3DIGITS), y, DHN_3DIGITS, m_iHealth, r, g, b);\n"
    "\t(void)x;\n\n\tif (bLargeHud)\n\t\tDrawPulseGraph();\n")
# the large casing (960x540 and up) drew 0-99 from x 164 in three cells, so the last digit ended at 220, past the
# window's edge (201) and under the casing: health 7 did not show at 960x540 (2026-12-22). Right aligned at the edge,
# as the originals at 800x600 and 1024x768 show every value.
rep("cl_dll/health.cpp",
    "\t\telse\n\t\t\tgHUD.DrawHudNumber(x, y, DHN_3DIGITS, m_iHealth, r, g, b);\n",
    "\t\telse // MiSTer Pinedra: right aligned at the window's edge (was from x 164: the last digit under the casing)\n"
    "\t\t\tgHUD.DrawHudNumber(iRightEdge - gHUD.GetHudNumberWidth(0, 3, DHN_3DIGITS), y, DHN_3DIGITS, m_iHealth, r, g, b);\n")
# the armour bar belongs to the large casing (its top left); the small one has none (the originals)
rep("cl_dll/health.cpp",
    "\tgHUD.m_Battery.DrawArmorBar(bLargeHud);\n",
    "\tif (bLargeHud) // MiSTer Pinedra: the small casing has no bar (originals at 640x480)\n"
    "\t\tgHUD.m_Battery.DrawArmorBar(bLargeHud);\n")
rep("cl_dll/battery.cpp",
    "\tconst int iRightEdge = (bLargeHud ? (161 + 40) : (35 + 3 * iDigitWidth)) + 1;",
    "\tconst int iRightEdge = bLargeHud ? (161 + 40) + 1 : %d; // MiSTer Pinedra: small casing as the health (was 35 + 3 digits + 1)\n\t(void)iDigitWidth;"
    % SMALL_RIGHT)
rep("cl_dll/battery.cpp",
    "\tif (iArmor > 99 && iNum10 >= 0 && bLargeHud)\n",
    "\tif (iArmor > 99 && iNum10 >= 0) // MiSTer Pinedra: \"100\" as one sprite in the small casing too\n")
# ... and 0-99 at the height of "100" in the small casing (the originals' "80"), not 10 px lower (ScreenHeight-54)
rep("cl_dll/battery.cpp",
    "\t\t\tgHUD.DrawHudNumber(x, y, DHN_3DIGITS | DHN_DRAWZERO, iArmor, r, g, b);\n",
    "\t\t\tgHUD.DrawHudNumber(x, bLargeHud ? y : iBigY, DHN_3DIGITS | DHN_DRAWZERO, iArmor, r, g, b); // MiSTer Pinedra\n")
# The armour digits glowing green with a dim green shadow, as the originals (Jess, 2026-12-22): the SDK drew them in
# its faded green (0,255,0 scaled to MIN_ALPHA, brighter only for a moment after a change). Now a steady bright green
# (the originals' digits: about 88-118, 238, 72-80 in old-games.com 7 and 10), no fade, over a dim green copy 1 px
# right and 1 px down (the originals' glow reaches further to the right of and below the strokes). Both casings;
# the health number is left as it is.
ARMOR_MAIN, ARMOR_SHADOW, ARMOR_SHADOW_PX = (100, 240, 76), (28, 100, 22), 1
rep("cl_dll/battery.cpp",
    "\tScaleColors(r, g, b, a);\n\n\tbool bLargeHud = ScreenWidth >= 641",
    "\t(void)a; // MiSTer Pinedra: no fade: two passes below, the shadow, then the digits\n"
    "\tfor (int iPass = 0; iPass < 2; ++iPass)\n\t{\n"
    "\tconst int sh = iPass == 0 ? %d : 0; // MiSTer Pinedra: the shadow right and down\n"
    "\tif (iPass == 0) { r = %d; g = %d; b = %d; } else { r = %d; g = %d; b = %d; }\n\n"
    "\tbool bLargeHud = ScreenWidth >= 641" % ((ARMOR_SHADOW_PX,) + ARMOR_SHADOW + ARMOR_MAIN))
rep("cl_dll/battery.cpp",
    "\tconst int iRightEdge = bLargeHud ? (161 + 40) + 1 : %d;" % SMALL_RIGHT,
    "\tconst int iRightEdge = (bLargeHud ? (161 + 40) + 1 : %d) + sh;" % SMALL_RIGHT)
rep("cl_dll/battery.cpp", "\tconst int y = ScreenHeight - 54;", "\tconst int y = ScreenHeight - 54 + sh;")
rep("cl_dll/battery.cpp", "ScreenHeight - 64, &rc10);", "ScreenHeight - 64 + sh, &rc10);")
rep("cl_dll/battery.cpp", "\t\tconst int iBigY = ScreenHeight - 64;", "\t\tconst int iBigY = ScreenHeight - 64 + sh;")
rep("cl_dll/battery.cpp",
    "DHN_3DIGITS | DHN_DRAWZERO, iArmor, r, g, b); // MiSTer Pinedra\n\t}\n",
    "DHN_3DIGITS | DHN_DRAWZERO, iArmor, r, g, b); // MiSTer Pinedra\n\t}\n\t} // MiSTer Pinedra: the two passes\n")

rep("cl_dll/CMakeLists.txt",
    "target_link_libraries(client PRIVATE\n\tvgui\n",
    "target_link_libraries(client PRIVATE\n\t$<LINK_LIBRARY:WHOLE_ARCHIVE,vgui>\n")

# the cover search spread over the monster's thinks (Jess, 2026-12-20; measured on the SS1: rust6a's rustbits,
# fighting the beaks, searched for cover 32 times in 22 s and found none; each search built routes to 12-16 nodes,
# BuildRoute -> FTriangulate -> CheckLocalMove -> WALK_MOVE, ~10 ms a node, 70-190 ms of the game's thread at once:
# a hitch each time). A search started by a task (StartTask) tries at most GUNMAN_COVERCAP nodes (default
# PND_COVER_CAP) per think; then the task stays running and the search goes on with the next node at the next
# think, in the node order an uninterrupted search has (the graph's m_iLastCoverSearch is kept and put back),
# lateral cover not tried again. It starts over when the monster moved 16 units, the threat 64, the distances or
# the task changed, or a second passed. Cover found among the first nodes: the same result as before, at once.
# Other callers of FindCover search whole, as before. GUNMAN_COVERCAP=0: no limit; GUNMAN_COVERCAP_AB=S: the
# limit on and off every S seconds of game time; GUNMAN_COVERSTATS=1: the searches' cost every 10 s (stderr).
rep("dlls/basemonster.h",
    "\tvirtual bool FindCover(Vector vecThreat, Vector vecViewOffset, float flMinDist, float flMaxDist);\n",
    "\tvirtual bool FindCover(Vector vecThreat, Vector vecViewOffset, float flMinDist, float flMaxDist);\n"
    "\tbool FindCoverSearch(Vector vecThreat, Vector vecViewOffset, float flMinDist, float flMaxDist); // MiSTer Pinedra\n")
rep("dlls/monsters.cpp",
    "bool CBaseMonster::FindCover(Vector vecThreat, Vector vecViewOffset, float flMinDist, float flMaxDist)\n{\n",
    r"""// MiSTer Pinedra: the cover search spread over thinks (patch_arm.py)
#include <time.h>
#define PND_COVER_CAP 2 // measured 2026-12-20: 2 nodes ~20-25 ms a think, 3 ~30 ms, 16 ~150 ms
struct PndCoverResume
{
	int active, task, nextI, savedLast;
	float saveTime, minDist, maxDist;
	Vector origin, threat;
};
static PndCoverResume g_pndCoverState[2048];
bool g_pndCoverCapAllowed, g_pndCoverPending, g_pndCoverResuming;
int g_pndCoverTask;
static int g_pndCoverCapEnv = -2, g_pndCoverAB, g_pndCoverStats;
static struct
{
	int calls, pending, found;
	double ms, maxMs;
} g_pndCoverStat[2];
static double g_pndCoverStatNext;
static double PndCoverNowMs()
{
	timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}
static int PndCoverCap()
{
	if (g_pndCoverCapEnv == -2)
	{
		const char* e = getenv("GUNMAN_COVERCAP");
		g_pndCoverCapEnv = e ? atoi(e) : PND_COVER_CAP;
		e = getenv("GUNMAN_COVERCAP_AB");
		g_pndCoverAB = e ? atoi(e) : 0;
		g_pndCoverStats = getenv("GUNMAN_COVERSTATS") != nullptr;
	}
	if (g_pndCoverAB > 0 && (static_cast<int>(gpGlobals->time) / g_pndCoverAB) % 2 != 0)
		return 0;
	return g_pndCoverCapEnv;
}
static PndCoverResume* PndCoverStateOf(CBaseMonster* m)
{
	const int idx = ENTINDEX(m->edict());
	return (idx > 0 && idx < 2048) ? &g_pndCoverState[idx] : nullptr;
}
// MaintainSchedule: a search left at the cap on an earlier think goes on (through StartTask) instead of RunTask
bool PndCoverResumeDue(CBaseMonster* m, Task_t* pTask)
{
	PndCoverResume* s = PndCoverStateOf(m);
	return s && s->active && pTask && s->task == pTask->iTask && gpGlobals->time > s->saveTime &&
		   gpGlobals->time < s->saveTime + 1.0f;
}

bool CBaseMonster::FindCover(Vector vecThreat, Vector vecViewOffset, float flMinDist, float flMaxDist)
{
	const int cap = PndCoverCap(); // the A/B phase (and the switches, read once)
	const double t0 = g_pndCoverStats ? PndCoverNowMs() : 0;
	g_pndCoverPending = false;
	const bool found = FindCoverSearch(vecThreat, vecViewOffset, flMinDist, flMaxDist);
	if (g_pndCoverStats)
	{
		const double now = PndCoverNowMs(), ms = now - t0;
		auto& st = g_pndCoverStat[cap > 0 ? 1 : 0];
		st.calls++;
		st.pending += g_pndCoverPending ? 1 : 0;
		st.found += found ? 1 : 0;
		st.ms += ms;
		if (ms > st.maxMs)
			st.maxMs = ms;
		if (now >= g_pndCoverStatNext)
		{
			for (int m = 0; m < 2; m++)
				fprintf(stderr, "gunman cover %s: %d calls (%d continued later, %d found cover) %.1f ms, max %.1f ms\n",
					m ? "cap on" : "cap off", g_pndCoverStat[m].calls, g_pndCoverStat[m].pending,
					g_pndCoverStat[m].found, g_pndCoverStat[m].ms, g_pndCoverStat[m].maxMs);
			memset(g_pndCoverStat, 0, sizeof(g_pndCoverStat));
			g_pndCoverStatNext = now + 10000;
		}
	}
	return found;
}

bool CBaseMonster::FindCoverSearch(Vector vecThreat, Vector vecViewOffset, float flMinDist, float flMaxDist)
{
""")
rep("dlls/monsters.cpp",
    "\tint iDbgInRange = 0, iDbgBlocked = 0, iDbgPathOk = 0;\n\n"
    "\tfor (i = 0; i < WorldGraph.m_cNodes; i++)\n\t{\n"
    "\t\tint nodeNumber = (i + WorldGraph.m_iLastCoverSearch) % WorldGraph.m_cNodes;\n",
    "\tint iDbgInRange = 0, iDbgBlocked = 0, iDbgPathOk = 0;\n\n"
    "\t// MiSTer Pinedra: go on where the last think's part of this search stopped (patch_arm.py)\n"
    "\tPndCoverResume* pnd = PndCoverStateOf(this);\n"
    "\tconst int iPndCap = g_pndCoverCapAllowed ? PndCoverCap() : 0;\n"
    "\tint iPndStart = 0, iPndTried = 0;\n"
    "\tif (pnd && g_pndCoverResuming && pnd->active && pnd->task == g_pndCoverTask &&\n"
    "\t\tgpGlobals->time >= pnd->saveTime && gpGlobals->time < pnd->saveTime + 1.0f &&\n"
    "\t\t(pev->origin - pnd->origin).Length() < 16 && (vecThreat - pnd->threat).Length() < 64 &&\n"
    "\t\tflMinDist == pnd->minDist && flMaxDist == pnd->maxDist)\n"
    "\t{\n"
    "\t\tiPndStart = pnd->nextI;\n"
    "\t\tWorldGraph.m_iLastCoverSearch = pnd->savedLast;\n"
    "\t}\n"
    "\tif (pnd)\n"
    "\t\tpnd->active = 0;\n\n"
    "\tfor (i = iPndStart; i < WorldGraph.m_cNodes; i++)\n\t{\n"
    "\t\tconst int iPndLastBefore = WorldGraph.m_iLastCoverSearch;\n"
    "\t\tint nodeNumber = (i + WorldGraph.m_iLastCoverSearch) % WorldGraph.m_cNodes;\n")
rep("dlls/monsters.cpp",
    "\t\t\t\t\tif (FValidateCover(node.m_vecOrigin) && MoveToLocation(ACT_RUN, 0, node.m_vecOrigin))\n",
    "\t\t\t\t\tif (iPndCap > 0 && iPndTried >= iPndCap && pnd) // MiSTer Pinedra: the rest at the next think\n"
    "\t\t\t\t\t{\n"
    "\t\t\t\t\t\tpnd->active = 1;\n"
    "\t\t\t\t\t\tpnd->task = g_pndCoverTask;\n"
    "\t\t\t\t\t\tpnd->nextI = i;\n"
    "\t\t\t\t\t\tpnd->savedLast = iPndLastBefore;\n"
    "\t\t\t\t\t\tpnd->saveTime = gpGlobals->time;\n"
    "\t\t\t\t\t\tpnd->minDist = flMinDist;\n"
    "\t\t\t\t\t\tpnd->maxDist = flMaxDist;\n"
    "\t\t\t\t\t\tpnd->origin = pev->origin;\n"
    "\t\t\t\t\t\tpnd->threat = vecThreat;\n"
    "\t\t\t\t\t\tg_pndCoverPending = true;\n"
    "\t\t\t\t\t\tRouteClear(); // no half-built route to walk meanwhile\n"
    "\t\t\t\t\t\treturn false;\n"
    "\t\t\t\t\t}\n"
    "\t\t\t\t\t++iPndTried;\n"
    "\t\t\t\t\tif (FValidateCover(node.m_vecOrigin) && MoveToLocation(ACT_RUN, 0, node.m_vecOrigin))\n")
rep("dlls/schedule.cpp",
    "\tif (TaskIsRunning())\n\t{\n\t\tTask_t* pTask = GetTask();\n\t\tASSERT(pTask != NULL);\n\t\tRunTask(pTask);\n\t}\n",
    "\tif (TaskIsRunning())\n\t{\n\t\tTask_t* pTask = GetTask();\n\t\tASSERT(pTask != NULL);\n"
    "\t\textern bool g_pndCoverResuming; // MiSTer Pinedra (monsters.cpp)\n"
    "\t\textern bool PndCoverResumeDue(CBaseMonster * m, Task_t * pTask);\n"
    "\t\tif (PndCoverResumeDue(this, pTask)) // MiSTer Pinedra: the cover search's next part (patch_arm.py)\n"
    "\t\t{\n"
    "\t\t\tg_pndCoverResuming = true;\n"
    "\t\t\tStartTask(pTask);\n"
    "\t\t\tg_pndCoverResuming = false;\n"
    "\t\t}\n"
    "\t\telse\n"
    "\t\t\tRunTask(pTask);\n\t}\n")
rep("dlls/schedule.cpp",
    "void CBaseMonster::StartTask(Task_t* pTask)\n{\n",
    "// MiSTer Pinedra: the cover search spread over thinks (patch_arm.py, monsters.cpp)\n"
    "extern bool g_pndCoverCapAllowed, g_pndCoverPending, g_pndCoverResuming;\n"
    "extern int g_pndCoverTask;\n"
    "bool PndCoverResumeDue(CBaseMonster* m, Task_t* pTask);\n"
    "namespace\n{\n"
    "struct PndCoverTaskScope\n{\n"
    "\tCBaseMonster* m;\n"
    "\tbool outer;\n"
    "\tPndCoverTaskScope(CBaseMonster* mon, Task_t* t) : m(mon), outer(!g_pndCoverCapAllowed)\n\t{\n"
    "\t\tif (outer)\n\t\t{\n"
    "\t\t\tg_pndCoverCapAllowed = true;\n"
    "\t\t\tg_pndCoverPending = false;\n"
    "\t\t\tg_pndCoverTask = t ? t->iTask : -1;\n"
    "\t\t}\n\t}\n"
    "\t~PndCoverTaskScope()\n\t{\n"
    "\t\tif (!outer)\n\t\t\treturn;\n"
    "\t\tif (g_pndCoverPending) // not a failure: the task goes on at the next think\n"
    "\t\t\tm->ClearConditions(bits_COND_TASK_FAILED);\n"
    "\t\tg_pndCoverCapAllowed = false;\n"
    "\t\tg_pndCoverPending = false;\n"
    "\t}\n};\n}\n\n"
    "void CBaseMonster::StartTask(Task_t* pTask)\n{\n"
    "\tPndCoverTaskScope pndCoverScope(this, pTask);\n")
rep("dlls/schedule.cpp",
    "\t\tif (FindLateralCover(pevCover->origin, pevCover->view_ofs))\n",
    "\t\tif (!g_pndCoverResuming && FindLateralCover(pevCover->origin, pevCover->view_ofs)) // MiSTer Pinedra: once\n")

# The node graph's route walk read outside its tables (Jess, 2026-12-22): rust6a's play test crashed (signal 11) in 2 of
# 5 runs, always in CGraph::FindShortestPath -> NextNodeInRoute, reached from a beak's cover search (FindCover ->
# BuildRoute -> FGetNodeRoute), at a load from m_pRouteInfo + m_pNodes[node].m_pNextBestNode[hull][cap] with a garbage
# offset. The SDK checks the start node with `> m_cNodes` (one too far) and the destination not at all, and walks the
# compressed route without bounds. Guards: a node outside 0..m_cNodes-1 or a route offset outside the table answers
# "no route" (as for a node that cannot be reached), and the route walk stops at the table's end. Valid data takes the
# same path as before. The first 8 cases are logged ("gunman route guard: ...", stderr) to find the cause.
rep("dlls/nodes.cpp",
    "\tif (iStart < 0 || iStart > m_cNodes)\n",
    "\tif (iStart < 0 || iStart >= m_cNodes || iDest < 0 || iDest >= m_cNodes) // MiSTer Pinedra: was iStart > m_cNodes, iDest unchecked\n")
rep("dlls/nodes.cpp",
    "\tint iNext = iCurrentNode;\n\tint nCount = iDest + 1;\n"
    "\tchar* pRoute = m_pRouteInfo + m_pNodes[iCurrentNode].m_pNextBestNode[iHull][iCap];\n",
    "\tint iNext = iCurrentNode;\n\tint nCount = iDest + 1;\n"
    "\t// MiSTer Pinedra: the nodes, hull, capability and route offset checked (a crash read outside the table)\n"
    "\tstatic int s_iPndRouteGuardLog;\n"
    "\tif (iCurrentNode < 0 || iCurrentNode >= m_cNodes || iDest < 0 || iDest >= m_cNodes || iHull < 0 ||\n"
    "\t\tiHull >= MAX_NODE_HULLS || iCap < 0 || iCap >= 2 || !m_pRouteInfo)\n\t{\n"
    "\t\tif (s_iPndRouteGuardLog++ < 8)\n"
    "\t\t\tfprintf(stderr, \"gunman route guard: node %d dest %d hull %d cap %d of %d nodes\\n\", iCurrentNode, iDest, iHull, iCap, m_cNodes);\n"
    "\t\treturn iCurrentNode;\n\t}\n"
    "\tconst int iPndOffset = m_pNodes[iCurrentNode].m_pNextBestNode[iHull][iCap];\n"
    "\tif (iPndOffset < 0 || iPndOffset >= m_nRouteInfo)\n\t{\n"
    "\t\tif (s_iPndRouteGuardLog++ < 8)\n"
    "\t\t\tfprintf(stderr, \"gunman route guard: node %d dest %d hull %d cap %d offset %d of %d bytes\\n\", iCurrentNode, iDest, iHull, iCap, iPndOffset, m_nRouteInfo);\n"
    "\t\treturn iCurrentNode;\n\t}\n"
    "\tchar* pRoute = m_pRouteInfo + iPndOffset;\n"
    "\tchar* const pPndRouteEnd = m_pRouteInfo + m_nRouteInfo;\n")
rep("dlls/nodes.cpp",
    "\twhile (nCount > 0)\n\t{\n\t\tchar ch = *pRoute++;\n",
    "\twhile (nCount > 0)\n\t{\n"
    "\t\tif (pRoute >= pPndRouteEnd) // MiSTer Pinedra: never past the table\n\t\t\treturn iCurrentNode;\n"
    "\t\tchar ch = *pRoute++;\n")
rep("dlls/nodes.cpp",
    "\t\t\tif (nCount <= ch + 1)\n",
    "\t\t\tif (pRoute >= pPndRouteEnd) // MiSTer Pinedra: the phrase's second byte inside the table too\n\t\t\t\treturn iCurrentNode;\n"
    "\t\t\tif (nCount <= ch + 1)\n")

# ... the cause, found with those logs (5 more runs: no crash, the guard hit in 3, always "node 173 ... of 90 nodes"):
# FindNearestNode answered node 173 on rust6a's 90-node graph. Its candidates come from the graph's sort tables
# (m_di[].m_SortedBy), which held node numbers past the end of the loaded graph; CheckNode took them as they were (and
# read m_pNodes / m_di past their ends), and FindCover's route test then walked the route table from that node. Now
# CheckNode leaves out a node outside the graph, and a cached answer outside it counts as "no nearest node" (-1), which
# every caller already handles (NO_NODE).
rep("dlls/nodes.cpp",
    "void CGraph::CheckNode(Vector vecOrigin, int iNode)\n{\n",
    "void CGraph::CheckNode(Vector vecOrigin, int iNode)\n{\n"
    "\tif (iNode < 0 || iNode >= m_cNodes) // MiSTer Pinedra: a sort-table entry past the graph's end (rust6a: 173 of 90)\n\t{\n"
    "\t\tstatic int s_iPndCheckNodeLog;\n"
    "\t\tif (s_iPndCheckNodeLog++ < 4)\n"
    "\t\t\tfprintf(stderr, \"gunman node guard: candidate node %d of %d nodes left out\\n\", iNode, m_cNodes);\n"
    "\t\treturn;\n\t}\n")
rep("dlls/nodes.cpp",
    "\tif (m_Cache[iHash].v == vecOrigin)\n\t{\n\t\t//ALERT(at_aiconsole, \"Cache Hit.\\n\");\n\t\treturn m_Cache[iHash].n;\n",
    "\tif (m_Cache[iHash].v == vecOrigin)\n\t{\n\t\t//ALERT(at_aiconsole, \"Cache Hit.\\n\");\n"
    "\t\treturn (m_Cache[iHash].n >= 0 && m_Cache[iHash].n < m_cNodes) ? m_Cache[iHash].n : -1; // MiSTer Pinedra: never a node past the end\n")

# The weapon-select list never showed (Jess, 2026-12-23): CHudAmmo::Draw returned early whenever a choice was open
# (gpActiveSel), to show only the customization panel and hint (meant for the customize menu, bucket 9), so a weapon
# choice (invnext / invprev / the slot keys) never reached DrawWList. With hud_autoswitch 1 (the default, from the
# retail client) the weapon still changed at once, which hid the bug. Now only a choice in bucket 9 returns early.
rep("cl_dll/ammo.cpp",
    "\tif (gpActiveSel && gpActiveSel != (WEAPON*)1)\n\t{\n\t\tDrawCustomizationPanel();\n",
    "\tif (gpActiveSel && gpActiveSel != (WEAPON*)1 && gpActiveSel->iSlot == 9) // MiSTer Pinedra: the customize choice only; a weapon choice shows the list below\n\t{\n\t\tDrawCustomizationPanel();\n")
