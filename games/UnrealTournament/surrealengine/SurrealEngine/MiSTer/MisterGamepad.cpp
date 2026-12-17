#include "Precomp.h"
#include "MisterGamepad.h"
#include "Engine.h"
#include "GameWindow.h"
#include "Packages/Core/UObject.h"
#include "Packages/Core/Properties/UFloatProperty.h"
#include "Packages/Core/Properties/UIntProperty.h"
#include "Packages/Core/Properties/UByteProperty.h"
#include "Packages/Engine/UConsole.h"
#include "Packages/Engine/UViewport.h"
#include "Packages/Engine/Actors/Pawn/UPlayerPawn.h"
#include "Packages/Engine/Actors/Inventory/UWeapon.h"
#include "Packages/Engine/Actors/Info/ULevelInfo.h"
#include "Packages/Engine/Actors/Info/UGameInfo.h"
#include "Packages/Engine/Actors/Info/UPlayerReplicationInfo.h"
#include "VM/ScriptCall.h"
#include <SDL2/SDL.h>
#if defined(MISTER_PINEDRA) || defined(MISTER_HYBRID)
#include <mister_hybrid.h>

bool g_MisterWide = false;   // the OSD's "16:9 Wide" (ut_wide.py); read by Engine, VisibleFrame and the GL1 device
#endif
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <string>
#include <vector>

namespace
{
	// the core's buttons (its "J1" list, by default R, L, B, A, X, Y, Select,
	// Start: the "jn" list in core/SurrealEngine.sv)
	enum { NumButtons = 8, ButtonFire = 0, ButtonDuck = 1, ButtonAltFire = 2, ButtonJump = 3, ButtonMenu = 7 };
	enum { ButtonMenuOK = 28, ButtonMenuBack = 29, ButtonL3 = 30, ButtonR3 = 31 };
	enum { AxisLeftX, AxisLeftY, AxisRightX, AxisRightY, AxisL2, AxisR2 };

	// a stick's travel as the engine gets it; with the speeds below a stick
	// held over is what the keyboard's keys give (16 * 125 * 3.0 = 6000,
	// MoveForward's 300.0 * 20)
	const int StickRange = 125;
	const int DeadZone = 6500; // of 32767: about a fifth
	const int TriggerDown = 8000; // of 32767

	SDL_Joystick* joystick = nullptr;

	bool buttonDown[NumButtons];
	bool r3Down;
	bool hatDown[4]; // up, down, left, right
	bool axisActive[4];
	// L3 switches between running (the game's default) and walking: while
	// walking, IK_Joy9 (bRun, the game's Walking) is held down
	bool walkMode, l3Was, walkDown;

	// Joy1..Joy8 are the core's buttons in its order, Start opens the menu as
	// Escape does; what each does is in SetBindings()
	const EInputKey buttonKeys[NumButtons] = { IK_Joy1, IK_Joy2, IK_Joy3, IK_Joy4, IK_Joy5, IK_Joy6, IK_Joy7, IK_Escape };
	const EInputKey walkKey = IK_Joy9, r3Key = IK_Joy10;
	// L4 and R4, the back buttons of an 8BitDo pad (read from Linux by the hybrid library: MH_ReadPaddles): UT has no
	// saved games, so they take the weapons, previous and next (WindyCityJess, 2026-12-13)
	const EInputKey l4Key = IK_Joy15, r4Key = IK_Joy16;
	bool l4Down, r4Down;
	// the d-pad walks and strafes, on keys of its own (the keyboard's cursor
	// keys keep what User.ini gives them)
	const EInputKey hatKeys[4] = { IK_Joy11, IK_Joy12, IK_Joy13, IK_Joy14 };
	const EInputKey axisKeys[4] = { IK_JoyX, IK_JoyY, IK_JoyU, IK_JoyV };

	// The slots above are named buttons (R, L, B, A, X, Y, Select, Start); the
	// joystick's buttons 0..7 come in the order of the core that runs the game,
	// its "jn" list, which the launcher passes as MISTER_HYBRID_JN: this core's
	// own (R,L,B,A,...) or the jfSW core's (R,B,A,L,Y,X,Select,Start: set
	// jfSW_UT). Found by name, so the layout is the same on either (2026-12-07).
	int CoreButtonIndex(int slot)
	{
		static int index[NumButtons];
		static bool done = false;
		if (!done)
		{
			static const char* const names[NumButtons] = { "R", "L", "B", "A", "X", "Y", "Select", "Start" };
			std::vector<std::string> jn;
			const char* env = std::getenv("MISTER_HYBRID_JN");
			std::string s = env ? env : "";
			size_t start = 0;
			while (start <= s.size() && !s.empty())
			{
				size_t comma = s.find(',', start);
				if (comma == std::string::npos) comma = s.size();
				jn.push_back(s.substr(start, comma - start));
				start = comma + 1;
			}
			for (int i = 0; i < NumButtons; i++)
			{
				index[i] = i;
				for (size_t k = 0; k < jn.size(); k++)
					if (jn[k] == names[i]) { index[i] = (int)k; break; }
			}
			done = true;
		}
		return index[slot];
	}

	void SetKey(Engine* engine, bool& state, bool down, EInputKey key)
	{
		if (state == down)
			return;
		state = down;
		if (down)
			engine->OnWindowKeyDown(key);
		else
			engine->OnWindowKeyUp(key);
	}

	// -StickRange..StickRange, 0 inside the dead zone and rising from its edge
	int StickValue(int raw)
	{
		int magnitude = std::abs(raw);
		if (magnitude <= DeadZone)
			return 0;
		int value = (magnitude - DeadZone) * StickRange / (32767 - DeadZone);
		if (value > StickRange) value = StickRange;
		return raw < 0 ? -value : value;
	}

	// ---------------------------------------------------------------------
	// The pad's state in one frame, from the joystick or from the test script
	// ---------------------------------------------------------------------

	struct PadState
	{
		bool button[NumButtons] = {};
		bool menuOK = false, menuBack = false;
		bool l3 = false, r3 = false;
		bool l4 = false, r4 = false;
		bool hat[4] = {}; // up, down, left, right
		int axis[6] = {};
	};

	// SURREAL_PADTEST="<frames>:<button>[*<hold>] ...": presses one virtual
	// button for <hold> frames (3; 20 for a stick) after waiting the given
	// number of frames. Buttons by the default pad's names: a b x y l r
	// select start l2 r2 l3 r3, the d-pad up down left right, the MiSTer
	// menu's ok back; fire and menu are R and Start; lx+ lx- ly+ ly- rx+
	// rx- ry+ ry- push a stick. It drives the game and the menus on a PC
	// without a pad; SURREAL_PADLOG=1 (set by it too) prints what the pad
	// does in the menus. SURREAL_PADTRACE=<n> prints the player's state
	// every n frames while playing (where it is, its fire buttons, weapon).
	struct TestStep { int wait; std::string what; int hold; };
	std::vector<TestStep> testSteps;
	size_t testIndex = 0;
	int testCountdown = -1;
	int testHold = 0;
	bool testParsed = false;
	bool padLog = false;
	int padTrace = 0;

	void ParseTest()
	{
		testParsed = true;
		padLog = std::getenv("SURREAL_PADLOG") != nullptr;
		if (const char* trace = std::getenv("SURREAL_PADTRACE"))
			padTrace = std::max(std::atoi(trace), 1);
		const char* script = std::getenv("SURREAL_PADTEST");
		if (!script)
			return;
		padLog = true;
		std::string s = script;
		size_t pos = 0;
		while (pos < s.size())
		{
			size_t end = s.find(' ', pos);
			if (end == std::string::npos) end = s.size();
			std::string token = s.substr(pos, end - pos);
			size_t colon = token.find(':');
			if (colon != std::string::npos)
			{
				std::string what = token.substr(colon + 1);
				int hold = what.size() == 3 && (what[2] == '+' || what[2] == '-') ? 20 : 3;
				size_t star = what.find('*');
				if (star != std::string::npos)
				{
					hold = std::max(std::atoi(what.c_str() + star + 1), 1);
					what = what.substr(0, star);
				}
				testSteps.push_back({ std::atoi(token.substr(0, colon).c_str()), what, hold });
			}
			pos = end + 1;
		}
		if (!testSteps.empty())
			testCountdown = testSteps[0].wait;
	}

	void TestState(PadState& pad)
	{
		if (testIndex >= testSteps.size())
			return;
		if (testHold > 0)
		{
			const std::string& w = testSteps[testIndex].what;
			// the core's buttons by the default pad's names ("jn")
			static const char* const names[NumButtons] = { "r", "l", "b", "a", "x", "y", "select", "start" };
			for (int i = 0; i < NumButtons; i++)
			{
				if (w == names[i])
					pad.button[i] = true;
			}
			if (w == "up") pad.hat[0] = true;
			else if (w == "down") pad.hat[1] = true;
			else if (w == "left") pad.hat[2] = true;
			else if (w == "right") pad.hat[3] = true;
			else if (w == "ok") pad.menuOK = true;
			else if (w == "back") pad.menuBack = true;
			else if (w == "fire") pad.button[ButtonFire] = true;
			else if (w == "menu") pad.button[ButtonMenu] = true;
			else if (w == "l2") pad.axis[AxisL2] = 32767;
			else if (w == "r2") pad.axis[AxisR2] = 32767;
			else if (w == "l3") pad.l3 = true;
			else if (w == "r3") pad.r3 = true;
			else if (w == "lx+") pad.axis[AxisLeftX] = 32767;
			else if (w == "lx-") pad.axis[AxisLeftX] = -32767;
			else if (w == "ly+") pad.axis[AxisLeftY] = 32767;
			else if (w == "ly-") pad.axis[AxisLeftY] = -32767;
			else if (w == "rx+") pad.axis[AxisRightX] = 32767;
			else if (w == "rx-") pad.axis[AxisRightX] = -32767;
			else if (w == "ry+") pad.axis[AxisRightY] = 32767;
			else if (w == "ry-") pad.axis[AxisRightY] = -32767;
			if (--testHold == 0)
			{
				testIndex++;
				if (testIndex < testSteps.size())
					testCountdown = testSteps[testIndex].wait;
				else
					std::fprintf(stderr, "padtest: done\n");
			}
			return;
		}
		if (testCountdown > 0)
		{
			testCountdown--;
			return;
		}
		std::fprintf(stderr, "padtest: %s\n", testSteps[testIndex].what.c_str());
		testHold = testSteps[testIndex].hold;
	}

	// ---------------------------------------------------------------------
	// The game's menus (UWindow): the d-pad goes from control to control,
	// OK / Fire click, Back closes the window in front, the left stick moves
	// the pointer freely
	// ---------------------------------------------------------------------

	bool Has(UObject* o, const char* name) { return o && o->HasProperty(name); }

	UObject* Obj(UObject* o, const char* name) { return Has(o, name) ? o->GetUObject(name) : nullptr; }

	bool Flag(UObject* o, const char* name) { return Has(o, name) && o->GetBool(name); }

	// float, int and byte properties alike (UWindow mixes them: ItemHeight
	// is an int in the menus and a float in the list boxes)
	float Num(UObject* o, const char* name)
	{
		if (!Has(o, name))
			return 0.0f;
		UProperty* prop = o->GetMemberProperty(name);
		const void* data = o->GetProperty(prop);
		if (dynamic_cast<UFloatProperty*>(prop)) return *static_cast<const float*>(data);
		if (dynamic_cast<UIntProperty*>(prop)) return (float)*static_cast<const int32_t*>(data);
		if (dynamic_cast<UByteProperty*>(prop)) return (float)*static_cast<const uint8_t*>(data);
		return 0.0f;
	}

	std::string Str(UObject* o, const char* name) { return Has(o, name) ? o->GetString(name) : std::string(); }

	// what the pointer can be put on, in the root window's units
	struct Target
	{
		float x, y, w, h;
		UObject* owner; // the window that gets the click
		UObject* list;  // a list box or combo list: the row's list
		int row;        // the row's index in the list, -1 if not a row
		std::string label;
		// a control in a scrolling page: the page and the part of it shown
		UObject* scroller = nullptr;
		float viewTop = 0.0f, viewBottom = 0.0f;
		bool hidden = false; // scrolled out of sight
		// where the pointer goes on it (an editable combo opens its list
		// with its arrow button), relative to x, y; < 0: the middle
		float clickX = -1.0f, clickY = -1.0f;

		float PointX() const { return x + (clickX >= 0.0f ? clickX : w * 0.5f); }
		float PointY() const { return y + (clickY >= 0.0f ? clickY : h * 0.5f); }
	};

	int CountItems(UObject* list)
	{
		int n = 0;
		for (UObject* i = Obj(Obj(list, "Items"), "Next"); i && n < 10000; i = Obj(i, "Next"))
			n++;
		return n;
	}

	struct MenuNav
	{
		UObject* root = nullptr;
		std::vector<Target> targets;
		UObject* scroller = nullptr;
		float viewTop = 0.0f, viewBottom = 0.0f;
		// a click made a frame after moving the pointer (the window under
		// the pointer is found while the menus are drawn), then back
		int pendingClick = 0;
		float returnX = 0.0f, returnY = 0.0f;

		void Add(Target t)
		{
			t.scroller = scroller;
			t.viewTop = viewTop;
			t.viewBottom = viewBottom;
			targets.push_back(t);
		}

		void AddRows(UObject* list, float ax, float ay, float top, float left, float width, float rowHeight, int visibleRows)
		{
			if (rowHeight <= 0.0f)
				return;
			UObject* sb = Obj(list, "VertSB");
			int pos = sb ? (int)Num(sb, "Pos") : 0;
			int count = CountItems(list);
			for (int r = 0; r < visibleRows && pos + r < count; r++)
				Add({ ax + left, ay + top + r * rowHeight, width, rowHeight, list, list, pos + r, "row " + std::to_string(pos + r) });
		}

		void Collect(UObject* w, float ax, float ay, int depth)
		{
			if (!w || depth > 40 || !Flag(w, "bWindowVisible"))
				return;
			float width = Num(w, "WinWidth"), height = Num(w, "WinHeight");
			if (width <= 0.0f || height <= 0.0f)
				return;

			if (w->IsA("UWindowLabelControl") || w->IsA("UWindowVScrollBar") || w->IsA("UWindowHScrollBar") ||
				w->IsA("UWindowDynamicTextArea") || w->IsA("UWindowTextAreaControl") ||
				w->IsA("UWindowTabControlLeftButton") || w->IsA("UWindowTabControlRightButton"))
				return;

			if (w->IsA("UWindowPulldownMenu"))
			{
				float itemHeight = Num(w, "ItemHeight"), vborder = Num(w, "VBorder"), hborder = Num(w, "HBorder");
				int index = 0;
				for (UObject* i = Obj(Obj(w, "Items"), "Next"); i && index < 200; i = Obj(i, "Next"), index++)
				{
					std::string caption = Str(i, "Caption");
					if (caption == "-" || Flag(i, "bDisabled"))
						continue;
					Add({ ax + hborder, ay + vborder + index * itemHeight, width - 2 * hborder, itemHeight, w, nullptr, -1, caption });
				}
				return;
			}

			if (w->IsA("UWindowMenuBar"))
			{
				for (UObject* i = Obj(Obj(w, "Items"), "Next"); i; i = Obj(i, "Next"))
				{
					float left = Num(i, "ItemLeft"), iw = Num(i, "ItemWidth");
					if (iw > 0.0f)
						Add({ ax + left, ay, iw, height, w, nullptr, -1, Str(i, "Caption") });
				}
				return;
			}

			if (w->IsA("UWindowComboList"))
			{
				int maxVisible = (int)Num(w, "MaxVisible");
				if (maxVisible <= 0) maxVisible = 100;
				float hborder = Num(w, "HBorder");
				AddRows(w, ax, ay, Num(w, "VBorder"), hborder, width - 2 * hborder - 12, Num(w, "ItemHeight"), maxVisible);
				return;
			}

			if (w->IsA("UWindowListBox"))
			{
				float itemHeight = Num(w, "ItemHeight");
				int rows = itemHeight > 0.0f ? (int)(height / itemHeight) : 0;
				AddRows(w, ax, ay, 0.0f, 0.0f, width - 12, itemHeight, rows);
				return;
			}

			if (w->IsA("UWindowTabControl"))
			{
				// the tabs, then the controls of the page below them
				UObject* area = Obj(w, "TabArea");
				if (area && Flag(area, "bWindowVisible"))
				{
					float tx = ax + Num(area, "WinLeft"), ty = ay + Num(area, "WinTop");
					for (UObject* i = Obj(Obj(w, "Items"), "Next"); i; i = Obj(i, "Next"))
					{
						float left = Num(i, "TabLeft"), iw = Num(i, "TabWidth");
						if (left >= 0.0f && iw > 0.0f)
							Add({ tx + left, ty + Num(i, "TabTop"), iw, Num(i, "TabHeight"), area, nullptr, -1, Str(i, "Caption") });
					}
				}
			}
			else if (w->IsA("UWindowDialogControl"))
			{
				if (!Flag(w, "bDisabled"))
				{
					Target t{ ax, ay, width, height, w, nullptr, -1, Str(w, "Text") };
					UObject* button = Obj(w, "Button");
					if (w->IsA("UWindowComboControl") && Flag(w, "bCanEdit") && button && Flag(button, "bWindowVisible"))
					{
						t.clickX = Num(button, "WinLeft") + Num(button, "WinWidth") * 0.5f;
						t.clickY = Num(button, "WinTop") + Num(button, "WinHeight") * 0.5f;
					}
					Add(t);
				}
				return;
			}

			// a scrolling page: its controls are kept when scrolled out of sight
			UObject* oldScroller = scroller;
			float oldTop = viewTop, oldBottom = viewBottom;
			if (w->IsA("UWindowScrollingDialogClient") && Obj(w, "VertSB") && Flag(Obj(w, "VertSB"), "bWindowVisible"))
			{
				UObject* fixed = Obj(w, "FixedArea");
				scroller = w;
				viewTop = ay;
				viewBottom = ay + height - (fixed ? Num(fixed, "WinHeight") : 0.0f);
			}
			for (UObject* c = Obj(w, "FirstChildWindow"); c; c = Obj(c, "NextSiblingWindow"))
				Collect(c, ax + Num(c, "WinLeft"), ay + Num(c, "WinTop"), depth + 1);
			scroller = oldScroller;
			viewTop = oldTop;
			viewBottom = oldBottom;
		}

		// the deepest visible window under a point, as the pointer finds it
		// (the last child is the one on top)
		UObject* WindowAt(UObject* w, float x, float y)
		{
			for (int depth = 0; depth < 40; depth++)
			{
				UObject* hit = nullptr;
				for (UObject* c = Obj(w, "LastChildWindow"); c; c = Obj(c, "PrevSiblingWindow"))
				{
					if (!Flag(c, "bWindowVisible"))
						continue;
					float l = Num(c, "WinLeft"), t = Num(c, "WinTop");
					if (x >= l && y >= t && x < l + Num(c, "WinWidth") && y < t + Num(c, "WinHeight"))
					{
						hit = c;
						x -= l;
						y -= t;
						break;
					}
				}
				if (!hit)
					return w;
				w = hit;
			}
			return w;
		}

		void Build(UObject* rootWindow)
		{
			root = rootWindow;
			targets.clear();
			Collect(root, 0.0f, 0.0f, 0);

			// only what no other window covers
			std::vector<Target> shown;
			bool comboOpen = false, pulldownOpen = false;
			for (Target& t : targets)
			{
				// scrolled out of sight: what counts is that the page is seen
				float cy = t.y + t.h * 0.5f;
				UObject* expect = t.owner;
				float hx = t.x + t.w * 0.5f, hy = cy;
				if (t.scroller && (cy < t.viewTop || cy > t.viewBottom))
				{
					t.hidden = true;
					expect = t.scroller;
					hy = (t.viewTop + t.viewBottom) * 0.5f;
				}
				UObject* hit = WindowAt(root, hx, hy);
				bool ok = false;
				for (UObject* p = hit; p; p = Obj(p, "ParentWindow"))
				{
					if (p == expect) { ok = true; break; }
				}
				if (!ok)
					continue;
				shown.push_back(t);
				if (t.list && t.list->IsA("UWindowComboList")) comboOpen = true;
				if (t.owner->IsA("UWindowPulldownMenu")) pulldownOpen = true;
			}

			// an open drop-down list or pull-down menu has the pad to itself
			// (with the menu bar, to go on to the next menu)
			targets.clear();
			for (const Target& t : shown)
			{
				if (comboOpen && !(t.list && t.list->IsA("UWindowComboList")))
					continue;
				if (pulldownOpen && !t.owner->IsA("UWindowPulldownMenu") && !t.owner->IsA("UWindowMenuBar"))
					continue;
				targets.push_back(t);
			}
		}

		int TargetAt(float x, float y) const
		{
			for (size_t i = targets.size(); i-- > 0;)
			{
				const Target& t = targets[i];
				if (x >= t.x && x < t.x + t.w && y >= t.y && y < t.y + t.h)
					return (int)i;
			}
			return -1;
		}
	};

	bool menuMode = false;
	bool menuHat[4], menuClick, menuBack;
	Uint32 hatRepeatAt = 0;
	int hatHeld = -1;
	MenuNav nav;

	UObject* MenuRoot(Engine* engine)
	{
		UObject* console = engine->console;
		if (!Flag(console, "bUWindowActive"))
			return nullptr;
		return Obj(console, "Root");
	}

	void SetPointer(Engine* engine, UObject* root, float x, float y)
	{
		float maxX = Num(root, "WinWidth"), maxY = Num(root, "WinHeight");
		if (x < 0.0f) x = 0.0f;
		if (y < 0.0f) y = 0.0f;
		if (maxX > 0.0f && x > maxX) x = maxX;
		if (maxY > 0.0f && y > maxY) y = maxY;
		engine->console->SetFloat("MouseX", x);
		engine->console->SetFloat("MouseY", y);
		// RenderUWindow takes the pointer from the viewport instead when it
		// says a system mouse is there
		float scale = Num(root, "GUIScale");
		if (scale <= 0.0f) scale = 1.0f;
		if (engine->viewport)
		{
			engine->viewport->WindowsMouseX() = x * scale;
			engine->viewport->WindowsMouseY() = y * scale;
		}
	}

	void Log(const char* what, const Target* t)
	{
		if (!padLog)
			return;
		if (t)
			std::fprintf(stderr, "padmenu: %s -> %s '%s' at %.0f,%.0f %.0fx%.0f\n", what, UObject::GetUClassName(t->owner).ToString().c_str(), t->label.c_str(), t->x, t->y, t->w, t->h);
		else
			std::fprintf(stderr, "padmenu: %s -> nothing\n", what);
	}

	// dir: up 0, down 1, left 2, right 3
	void Move(Engine* engine, UObject* root, int dir)
	{
		nav.Build(root);
		if (padLog)
		{
			std::fprintf(stderr, "padmenu: %d places to go\n", (int)nav.targets.size());
			if (std::getenv("SURREAL_PADDUMP"))
			{
				for (const Target& t : nav.targets)
					std::fprintf(stderr, "padmenu:   %s '%s' %.0f,%.0f %.0fx%.0f%s view %.0f-%.0f\n", UObject::GetUClassName(t.owner).ToString().c_str(), t.label.c_str(), t.x, t.y, t.w, t.h, t.hidden ? " HIDDEN" : "", t.viewTop, t.viewBottom);
			}
		}
		if (nav.targets.empty())
			return;
		float cx = engine->console->GetFloat("MouseX"), cy = engine->console->GetFloat("MouseY");
		int cur = nav.TargetAt(cx, cy);
		float dx = dir == 2 ? -1.0f : dir == 3 ? 1.0f : 0.0f;
		float dy = dir == 0 ? -1.0f : dir == 1 ? 1.0f : 0.0f;

		if (cur >= 0)
		{
			const Target& c = nav.targets[cur];
			// down on the menu bar opens the menu, if none is open
			if (dir == 1 && c.owner->IsA("UWindowMenuBar"))
			{
				bool open = false;
				for (const Target& t : nav.targets)
				{
					if (t.owner->IsA("UWindowPulldownMenu"))
						open = true;
				}
				if (!open)
				{
					Log("open", &c);
					engine->InputEvent(IK_LeftMouse, IST_Press);
					engine->InputEvent(IK_LeftMouse, IST_Release);
					return;
				}
			}
			// on a combo with arrows, left and right press them
			if (dx != 0.0f && c.owner->IsA("UWindowComboControl") && Flag(c.owner, "bButtons"))
			{
				UObject* arrow = Obj(c.owner, dx < 0.0f ? "LeftButton" : "RightButton");
				if (arrow && Flag(arrow, "bWindowVisible"))
				{
					SetPointer(engine, root, c.x + Num(arrow, "WinLeft") + Num(arrow, "WinWidth") * 0.5f, c.y + Num(arrow, "WinTop") + Num(arrow, "WinHeight") * 0.5f);
					nav.pendingClick = 2;
					nav.returnX = cx;
					nav.returnY = cy;
					if (padLog) std::fprintf(stderr, "padmenu: combo arrow %s\n", dx < 0.0f ? "left" : "right");
					return;
				}
			}
			// on a slider, left and right change its value
			if (dx != 0.0f && c.owner->IsA("UWindowHSliderControl"))
			{
				float minV = Num(c.owner, "MinValue"), maxV = Num(c.owner, "MaxValue"), step = Num(c.owner, "Step");
				if (step <= 0.0f) step = (maxV - minV) / 20.0f;
				float v = Num(c.owner, "Value") + dx * step;
				if (v < minV) v = minV;
				if (v > maxV) v = maxV;
				CallEvent(c.owner, "SetValue", { ExpressionValue::FloatValue(v), ExpressionValue::BoolValue(false) });
				if (padLog) std::fprintf(stderr, "padmenu: slider -> %.2f\n", v);
				return;
			}
			// on a list's first or last row shown, the list scrolls
			if (c.list && dy != 0.0f)
			{
				bool edge = true;
				for (const Target& t : nav.targets)
				{
					if (t.list == c.list && t.row == c.row + (int)dy)
						edge = false;
				}
				UObject* sb = Obj(c.list, "VertSB");
				if (edge && sb)
				{
					float pos = Num(sb, "Pos");
					if ((dy < 0.0f && pos > Num(sb, "MinPos")) || (dy > 0.0f && pos < Num(sb, "MaxPos")))
					{
						CallEvent(sb, "Scroll", { ExpressionValue::FloatValue(dy) });
						if (padLog) std::fprintf(stderr, "padmenu: scroll %+.0f\n", dy);
						return;
					}
				}
			}
		}

		// with nothing under the pointer (a window just opened, or the pointer
		// moved by the stick), the window in front is where the pad goes first
		std::vector<bool> allowed(nav.targets.size(), true);
		if (cur < 0)
		{
			UObject* front = Obj(root, "ActiveWindow");
			bool any = false;
			for (size_t i = 0; i < nav.targets.size(); i++)
			{
				UObject* top = nav.targets[i].owner;
				while (top && Obj(top, "ParentWindow") && Obj(top, "ParentWindow") != root)
					top = Obj(top, "ParentWindow");
				allowed[i] = front && top == front;
				any = any || allowed[i];
			}
			if (!any)
				allowed.assign(nav.targets.size(), true);
		}

		// the nearest in that direction, straight ahead counting more than to
		// the side; with nothing under the pointer and nothing that way, the
		// nearest of all
		if (padLog)
			std::fprintf(stderr, "padmenu: pointer %.0f,%.0f on %d\n", cx, cy, cur);
		Target cr = cur >= 0 ? nav.targets[cur] : Target{ cx, cy, 0.0f, 0.0f, nullptr, nullptr, -1, "" };
		// directions are taken from the middle of the control the pointer is on
		float ox = cr.x + cr.w * 0.5f, oy = cr.y + cr.h * 0.5f;
		int best = -1;
		float bestScore = 0.0f;
		for (int pass = 0; pass < 2 && best < 0; pass++)
		{
			for (size_t i = 0; i < nav.targets.size(); i++)
			{
				if ((int)i == cur || !allowed[i])
					continue;
				const Target& t = nav.targets[i];
				float tx = t.x + t.w * 0.5f, ty = t.y + t.h * 0.5f;
				float score;
				if (pass == 0)
				{
					float along = (tx - ox) * dx + (ty - oy) * dy;
					if (along < 2.0f)
						continue;
					// the gaps between the edges: a control right above
					// counts more than one far away whose center lines up
					float gapAlong, gapAcross;
					if (dy != 0.0f)
					{
						gapAlong = dy > 0.0f ? t.y - (cr.y + cr.h) : cr.y - (t.y + t.h);
						gapAcross = std::max(t.x - (cr.x + cr.w), cr.x - (t.x + t.w));
					}
					else
					{
						gapAlong = dx > 0.0f ? t.x - (cr.x + cr.w) : cr.x - (t.x + t.w);
						gapAcross = std::max(t.y - (cr.y + cr.h), cr.y - (t.y + t.h));
					}
					float centerAcross = std::fabs((tx - ox) * dy - (ty - oy) * dx);
					score = std::max(gapAlong, 0.0f) + std::max(gapAcross, 0.0f) * 2.0f + centerAcross * 0.1f;
				}
				else
				{
					if (cur >= 0)
						break;
					score = std::hypot(tx - cx, ty - cy);
				}
				if (best < 0 || score < bestScore)
				{
					best = (int)i;
					bestScore = score;
				}
			}
		}
		if (best < 0)
		{
			Log("move", nullptr);
			return;
		}
		const Target t = nav.targets[best]; // a copy: the script calls below may change the menus
		float px = t.PointX(), py = t.PointY();
		if (t.hidden)
		{
			// scroll the page until the control is in sight
			UObject* sb = Obj(t.scroller, "VertSB");
			float delta = t.y + t.h > t.viewBottom ? t.y + t.h - t.viewBottom + 4.0f : t.y - t.viewTop - 4.0f;
			float before = Num(sb, "Pos");
			CallEvent(sb, "Scroll", { ExpressionValue::FloatValue(delta) });
			py -= Num(sb, "Pos") - before;
			if (padLog) std::fprintf(stderr, "padmenu: page scrolled %+.0f\n", Num(sb, "Pos") - before);
		}
		SetPointer(engine, root, px, py);
		Log("move", &t);
	}

	bool clickSwallowed = false;

	void Click(Engine* engine, UObject* root, bool down)
	{
		if (!down)
		{
			if (!clickSwallowed)
				engine->InputEvent(IK_LeftMouse, IST_Release);
			clickSwallowed = false;
			return;
		}

		nav.Build(root);
		int cur = nav.TargetAt(engine->console->GetFloat("MouseX"), engine->console->GetFloat("MouseY"));
		UObject* owner = cur >= 0 ? nav.targets[cur].owner : nullptr;
		// a slider is changed with left and right, a click would make it
		// jump to the pointer
		if (owner && owner->IsA("UWindowHSliderControl"))
		{
			clickSwallowed = true;
			return;
		}
		// a closed combo opens its list the way its own click does (a click
		// made by the pad closes it again when the button is let go)
		if (owner && owner->IsA("UWindowComboControl") && !Flag(owner, "bListVisible"))
		{
			Log("drop down", &nav.targets[cur]);
			CallEvent(owner, "DropDown");
			clickSwallowed = true;
			return;
		}
		Log("click", cur >= 0 ? &nav.targets[cur] : nullptr);
		engine->InputEvent(IK_LeftMouse, IST_Press);
	}

	void ReleaseGameInput(Engine* engine)
	{
		for (int i = 0; i < NumButtons; i++)
		{
			if (i != ButtonMenu)
				SetKey(engine, buttonDown[i], false, buttonKeys[i]);
		}
		SetKey(engine, r3Down, false, r3Key);
		SetKey(engine, walkDown, false, walkKey); // held again once back in the game
		for (int i = 0; i < 4; i++)
			SetKey(engine, hatDown[i], false, hatKeys[i]);
		for (int i = 0; i < 4; i++)
		{
			if (axisActive[i])
			{
				engine->InputEvent(axisKeys[i], IST_Release);
				axisActive[i] = false;
			}
		}
	}

	void MenuPoll(Engine* engine, UObject* root, const PadState& pad)
	{
		// a combo's arrow: pressed the frame after the pointer went onto it,
		// then the pointer goes back
		if (nav.pendingClick == 2)
		{
			nav.pendingClick = 1;
		}
		else if (nav.pendingClick == 1)
		{
			nav.pendingClick = 0;
			engine->InputEvent(IK_LeftMouse, IST_Press);
			engine->InputEvent(IK_LeftMouse, IST_Release);
			SetPointer(engine, root, nav.returnX, nav.returnY);
		}

		// the d-pad: from control to control; held down, it repeats
		int pressed = -1;
		for (int i = 0; i < 4; i++)
		{
			if (pad.hat[i] && !menuHat[i])
				pressed = i;
			menuHat[i] = pad.hat[i];
		}
		Uint32 now = SDL_GetTicks();
		if (pressed >= 0)
		{
			hatHeld = pressed;
			hatRepeatAt = now + 400;
			Move(engine, root, pressed);
		}
		else if (hatHeld >= 0 && pad.hat[hatHeld] && testSteps.empty()) // (a test's slow frames would repeat its presses)
		{
			if ((Sint32)(now - hatRepeatAt) >= 0)
			{
				hatRepeatAt = now + 120;
				Move(engine, root, hatHeld);
			}
		}
		else
		{
			hatHeld = -1;
		}

		// OK and Fire (R, R2) click
		bool click = pad.menuOK || pad.button[ButtonFire] || pad.axis[AxisR2] > TriggerDown;
		if (click != menuClick)
		{
			menuClick = click;
			Click(engine, root, click);
		}

		// Start and Back close the window in front, as Escape does
		SetKey(engine, buttonDown[ButtonMenu], pad.button[ButtonMenu], IK_Escape);
		bool back = pad.menuBack && !pad.button[ButtonMenu];
		if (back != menuBack)
		{
			menuBack = back;
			// an open combo list closes by itself, not the window under it
			static bool backSwallowed = false;
			if (back)
			{
				nav.Build(root);
				UObject* combo = nullptr;
				for (const Target& t : nav.targets)
				{
					if (t.list && t.list->IsA("UWindowComboList"))
						combo = Obj(t.list, "Owner");
				}
				backSwallowed = combo != nullptr;
				if (combo)
				{
					if (padLog) std::fprintf(stderr, "padmenu: combo list closed\n");
					CallEvent(combo, "CloseUp");
				}
				else
				{
					engine->InputEvent(IK_Escape, IST_Press);
				}
			}
			else
			{
				if (!backSwallowed)
					engine->InputEvent(IK_Escape, IST_Release);
				backSwallowed = false;
			}
		}

		// the left stick moves the pointer: for what the d-pad does not
		// reach (the server browser's grid)
		int sx = StickValue(pad.axis[AxisLeftX]), sy = StickValue(pad.axis[AxisLeftY]);
		if (sx != 0 || sy != 0)
		{
			const float speed = 6.0f; // root window units a frame at full travel
			SetPointer(engine, root, engine->console->GetFloat("MouseX") + speed * sx / StickRange, engine->console->GetFloat("MouseY") + speed * sy / StickRange);
		}
	}

#if defined(MISTER_PINEDRA) || defined(MISTER_HYBRID)   // the hybrid core too since 2026-12-14
	// Rumble (the Pinedra build, through the hybrid library's MH_Rumble on its bridge; the OSD's Rumble line scales
	// it): UT's scripts have no rumble of their own, so the player's state is watched every frame. A shot (the
	// weapon's ammo went down) a short pulse, stronger for a bigger step; damage (health went down) a heavy one,
	// longer and stronger with the damage. The motors are told again while a pulse lasts and stopped after it
	// (MH_Rumble wants a call every second or two).
	int rumbleStrong, rumbleWeak;
	uint32_t rumbleUntil;
	bool rumbleOn;
	float lastHealth = -1.0f, lastAmmo = -1.0f;
	UObject* lastWeapon = nullptr;
	bool rumbleLog = std::getenv("MISTER_HYBRID_RUMBLELOG") != nullptr;

	void RumblePulse(int strong, int weak, uint32_t ms)
	{
		uint32_t now = SDL_GetTicks();
		if (rumbleOn && (int32_t)(rumbleUntil - now) > 0)
		{
			strong = std::max(strong, rumbleStrong);
			weak = std::max(weak, rumbleWeak);
			ms = std::max(ms, rumbleUntil - now);
		}
		rumbleStrong = strong;
		rumbleWeak = weak;
		rumbleUntil = now + ms;
		rumbleOn = true;
		int any = MH_Rumble(strong, weak);
		if (rumbleLog)
			std::fprintf(stderr, "mister: rumble %d/%d for %u ms: %s\n", strong, weak, ms, any ? "a pad with rumble" : "no pad with rumble");
	}

	void RumbleTick(Engine* engine)
	{
		UPlayerPawn* player = engine->viewport ? engine->viewport->Actor() : nullptr;
		if (player)
		{
			float health = Num(player, "Health");
			UObject* weapon = player->Weapon();
			float ammo = Num(Obj(weapon, "AmmoType"), "AmmoAmount");
			if (lastHealth > 0.0f && health < lastHealth)
			{
				float damage = lastHealth - health;
				int strength = std::min(255, 120 + (int)(damage * 3.0f));
				RumblePulse(strength, strength, std::min(600u, 150u + (uint32_t)(damage * 6.0f)));
			}
			if (weapon && weapon == lastWeapon && lastAmmo >= 0.0f && ammo < lastAmmo)
			{
				bool big = lastAmmo - ammo >= 2.0f;
				RumblePulse(big ? 200 : 110, big ? 140 : 70, big ? 140 : 70);
			}
			lastHealth = health;
			lastAmmo = ammo;
			lastWeapon = weapon;
		}
		if (rumbleOn)
		{
			if ((int32_t)(rumbleUntil - SDL_GetTicks()) > 0)
				MH_Rumble(rumbleStrong, rumbleWeak);
			else
			{
				MH_Rumble(0, 0);
				rumbleOn = false;
			}
		}
	}
#endif

#if defined(MISTER_PINEDRA) || defined(MISTER_HYBRID)   // the hybrid core too since 2026-12-16 (the jfSW core's Cheats page)
	// Pinedra Collection's Cheats page (the OSD; 2026-12-13), through the hybrid library's status word as the run
	// script's MISTER_HYBRID_BITMAP maps it: bit 33 God mode and 34 No clipping (each press flips them), the
	// triggers 56 Give all, 57 Full health, 58 Infinite ammo. UT's own cheats, which want bCheatsEnabled: God,
	// Ghost / Walk, Loaded, AllAmmo; full health sets 199. SURREAL_CHEATTEST="<frame>:<god|ghost|give|health|ammo> ..."
	// presses one without the OSD.
	bool cheatGod = false, cheatGhost = false, cheatTestParsed = false;
	int cheatFrame = 0, cheatReport = 0;
	std::vector<std::pair<int, std::string>> cheatTest;

	void CheatCommand(Engine* engine, UPlayerPawn* player, const char* command)
	{
		if (Has(player, "bCheatsEnabled"))
			player->bCheatsEnabled() = true;
		engine->InputCommand(command, IK_None, 0);
		std::fprintf(stderr, "mister: cheat %s\n", command);
		cheatReport = 10;
	}

	void CheatsTick(Engine* engine)
	{
		UPlayerPawn* player = engine->viewport ? engine->viewport->Actor() : nullptr;
		if (!player || !MH_IsOpen())
			return;
		if (!cheatTestParsed)
		{
			cheatTestParsed = true;
			if (const char* test = std::getenv("SURREAL_CHEATTEST"))
			{
				std::string list = test;
				size_t pos = 0;
				while (pos < list.size())
				{
					size_t end = list.find(' ', pos);
					if (end == std::string::npos)
						end = list.size();
					std::string item = list.substr(pos, end - pos);
					size_t colon = item.find(':');
					if (colon != std::string::npos)
						cheatTest.push_back({ std::atoi(item.c_str()), item.substr(colon + 1) });
					pos = end + 1;
				}
			}
		}
		uint64_t status = MH_OSDStatus();
		int triggers = MH_OSDTriggers();
#ifndef MISTER_PINEDRA
		triggers &= 1;   // the jfSW core's page: Give All is trigger 56; its 57 is Next Level, which UT has not
#endif
		bool god = ((status >> 33) & 1) != 0, ghost = ((status >> 34) & 1) != 0;
		{
			// priority item D4 (fov_line.py, 2026-12-16): the Field of View line, status bits 115:113
			// (Game's, 80, 90, 100, 110, 120, 70, 16:9 Wide): the same place in the jfSW core and, by the run script's bit map, in Pinedra
			static int fovLine = -1, fovLast = -1;
			static UObject* fovPlayer = nullptr;
			static const float fovs[8] = { 0, 80, 90, 100, 110, 120, 70, 0 };
			int fi = (int)((MH_OSDStatusHigh() >> (113 - 64)) & 7);
			fovLine = 1;   // (the line is in every core now: bits 115:113 are no other line's)
			{
				// "16:9 Wide" (ut_wide.py): index 7; the game's own field of view, drawn a third wider
				bool wide = fovLine > 0 && fi == 7;
				if (wide != g_MisterWide) { g_MisterWide = wide; std::fprintf(stderr, "mister: widescreen %s (OSD)\n", wide ? "on" : "off"); }
			}
			if (fovLine && !fovPlayer)
				std::fprintf(stderr, "mister: field of view at the start %d\n", (int)player->DefaultFOV());
			if (fovLine && (fi != fovLast || fovPlayer != player))
			{
				if (fovs[fi] > 0 || fovLast > 0)
				{
					float v = fovs[fi] > 0 ? fovs[fi] : 90.0f;
					player->DefaultFOV() = v;
					player->DesiredFOV() = v;
					std::fprintf(stderr, "mister: field of view %d (OSD)\n", (int)v);
					player->SaveConfig();   // kept in User.ini (written by the periodic save), as the game's own menu does
				}
				fovLast = fi;
				fovPlayer = player;
			}
		}
		{
			// QOL.txt motion comfort (ut_viewbob.py, 2026-12-17): the View Bob line, status bit 61 (1 = Off): the
			// player's Bob 0; On puts back what it was (UT's 0.016 when the kept settings hold 0)
			static int bobLast = -1;
			static UObject* bobPlayer = nullptr;
			static float bobKept = 0.016f;
			int bobOff = (int)((status >> 61) & 1);
			if (bobOff != bobLast || bobPlayer != player)
			{
				if (bobOff) { if (player->Bob() > 0.0f) bobKept = player->Bob(); player->Bob() = 0.0f; }
				else if (player->Bob() <= 0.0f) player->Bob() = bobKept;
				if (bobOff != bobLast && (bobOff || bobLast >= 0))
					std::fprintf(stderr, "mister: view bob %s (OSD)\n", bobOff ? "off" : "on");
				bobLast = bobOff;
				bobPlayer = player;
			}
		}
		// the test's presses flip what the OSD's bits say; a press while the player is dead takes effect at the
		// respawn (the wanted state against the one last set)
		static bool testGod = false, testGhost = false;
		cheatFrame++;
		for (auto& step : cheatTest)
		{
			if (step.first != cheatFrame)
				continue;
			if (step.second == "god") testGod = !testGod;
			else if (step.second == "ghost") testGhost = !testGhost;
			else if (step.second == "give") triggers |= 1;
			else if (step.second == "health") triggers |= 2;
			else if (step.second == "ammo") triggers |= 4;
		}
		if (player->Health() <= 0)
			return;
		if ((god != testGod) != cheatGod)
		{
			cheatGod = !cheatGod;
			CheatCommand(engine, player, "God"); // UT's God turns itself off when called again
		}
		if ((ghost != testGhost) != cheatGhost)
		{
			cheatGhost = !cheatGhost;
			CheatCommand(engine, player, cheatGhost ? "Ghost" : "Walk");
		}
		if (triggers & 1)
			CheatCommand(engine, player, "Loaded");
		if (triggers & 2)
		{
			player->Health() = std::max(player->Health(), 199);
			std::fprintf(stderr, "mister: cheat full health\n");
			cheatReport = 10;
		}
		if (triggers & 4)
			CheatCommand(engine, player, "AllAmmo");
		if (cheatReport > 0 && --cheatReport == 0)
		{
			int items = 0;
			for (UObject* i = Obj(player, "Inventory"); i && items < 200; i = Obj(i, "Inventory"))
				items++;
			UObject* weapon = player->Weapon();
			std::fprintf(stderr, "mister: cheats now: health %d, ReducedDamageType %s, state %s, %d inventory items, ammo %d\n", player->Health(),
				Has(player, "ReducedDamageType") ? player->GetPropertyAsString("ReducedDamageType").c_str() : "-",
				player->GetStateName().ToString().c_str(), items, (int)Num(Obj(weapon, "AmmoType"), "AmmoAmount"));
		}
	}

#endif
#if defined(MISTER_PINEDRA) || defined(MISTER_HYBRID)   // the hybrid core too since 2026-12-14
	// Aim assist for the pad (2026-12-13; SURREAL_PAD_AUTOAIM=<degrees>, 0 off; the run script's default 6): UT's own
	// auto aim does nothing with mouse look on, which a pad always has. An enemy within that many degrees of the
	// crosshair (yaw and pitch each), alive, shown, not on the player's team, within 4000 units and in sight pulls
	// the view toward itself, gently: most of the rest of the way in a third of a second, and a stick moved further
	// than the pull wins. SURREAL_AIMLOG=1 names the target when it changes.
	float aimCone = -1.0f;
	uint32_t aimLast = 0;
	UPawn* aimTarget = nullptr;

	void AimAssistTick(Engine* engine)
	{
		if (aimCone < 0.0f)
		{
			const char* env = std::getenv("SURREAL_PAD_AUTOAIM");
#if defined(MISTER_HYBRID) && !defined(MISTER_PINEDRA)
			aimCone = env ? (float)std::atof(env) : 6.0f;   // the hybrid core: Pinedra's run script default, 6 degrees
#else
			aimCone = env ? (float)std::atof(env) : 0.0f;
#endif
		}
		uint32_t now = SDL_GetTicks();
		float dt = std::min((now - aimLast) * 0.001f, 0.25f);
		aimLast = now;
		UPlayerPawn* player = engine->viewport ? engine->viewport->Actor() : nullptr;
		if (aimCone <= 0.0f || !player || !engine->LevelInfo || player->Health() <= 0)
			return;
		static bool aimLog = std::getenv("SURREAL_AIMLOG") != nullptr;
		UPlayerReplicationInfo* mine = player->PlayerReplicationInfo();
		bool teams = engine->GameInfo && engine->GameInfo->bTeamGame();
		vec3 eye = player->Location() + vec3(0.0f, 0.0f, player->EyeHeight());
		Rotator view = player->ViewRotation();
		int cone = (int)(aimCone * 65536.0f / 360.0f);
		UPawn* best = nullptr;
		int bestOff = cone, bestYaw = 0, bestPitch = 0;
		for (UPawn* p = engine->LevelInfo->PawnList(); p; p = p->nextPawn())
		{
			if (p == player || p->Health() <= 0 || p->bHidden())
				continue;
			UPlayerReplicationInfo* theirs = p->PlayerReplicationInfo();
			if (theirs && theirs->bIsSpectator())
				continue;
			if (teams && mine && theirs && mine->Team() == theirs->Team())
				continue;
			vec3 to = p->Location() - eye;
			float dist2 = to.x * to.x + to.y * to.y + to.z * to.z;
			if (dist2 > 4000.0f * 4000.0f || dist2 < 16.0f)
				continue;
			Rotator want = Rotator::FromVector(to);
			int dyaw = (int16_t)(want.Yaw - view.Yaw), dpitch = (int16_t)(want.Pitch - view.Pitch);
			int off = std::max(std::abs(dyaw), std::abs(dpitch));
			if (off >= bestOff || !player->FastTrace(p->Location(), eye))
				continue;
			best = p;
			bestOff = off;
			bestYaw = dyaw;
			bestPitch = dpitch;
		}
		if (aimLog && best != aimTarget)
			std::fprintf(stderr, "mister: aim assist: %s\n", best ? best->Name.ToString().c_str() : "no target");
		aimTarget = best;
		if (!best)
			return;
		float part = 1.0f - std::exp(-dt * 9.0f);
		view.Yaw = (view.Yaw + (int)std::lround(bestYaw * part)) & 0xffff;
		view.Pitch = (view.Pitch + (int)std::lround(bestPitch * part)) & 0xffff;
		player->ViewRotation() = view;
	}
#endif

	void GamePoll(Engine* engine, const PadState& pad)
	{
#if defined(MISTER_PINEDRA) || defined(MISTER_HYBRID)
		RumbleTick(engine);
		AimAssistTick(engine);
#endif
#if defined(MISTER_PINEDRA) || defined(MISTER_HYBRID)
		CheatsTick(engine);   // the Cheats page: Pinedra Collection's, and the jfSW core's on the hybrid core (2026-12-16)
#endif
		// the triggers: R2 fires as R does, L2 alt-fires as B does
		bool down[NumButtons];
		for (int i = 0; i < NumButtons; i++)
			down[i] = pad.button[i];
		down[ButtonFire] = down[ButtonFire] || pad.axis[AxisR2] > TriggerDown;
		down[ButtonAltFire] = down[ButtonAltFire] || pad.axis[AxisL2] > TriggerDown;
		for (int i = 0; i < NumButtons; i++)
			SetKey(engine, buttonDown[i], down[i], buttonKeys[i]);
		SetKey(engine, r3Down, pad.r3, r3Key);
		SetKey(engine, l4Down, pad.l4, l4Key);
		SetKey(engine, r4Down, pad.r4, r4Key);

		// L3: running (the default) or walking, until it is clicked again
		if (pad.l3 && !l3Was)
		{
			walkMode = !walkMode;
			if (padLog) std::fprintf(stderr, "padgame: %s\n", walkMode ? "walk" : "run");
		}
		l3Was = pad.l3;
		SetKey(engine, walkDown, walkMode, walkKey);

		// The MiSTer menu's OK / Back (28 / 29) do nothing in play: they are
		// also game buttons (B, A by default), and Back as Escape opened the
		// menu at every jump (2026-12-07). Start opens the menu.

		// the d-pad walks and strafes
		for (int i = 0; i < 4; i++)
			SetKey(engine, hatDown[i], pad.hat[i], hatKeys[i]);

		// Sticks: pushed up is forward and looking up, where SDL's value is negative
		int values[4] = { StickValue(pad.axis[AxisLeftX]), -StickValue(pad.axis[AxisLeftY]), StickValue(pad.axis[AxisRightX]), -StickValue(pad.axis[AxisRightY]) };
		for (int i = 0; i < 4; i++)
		{
			if (values[i] != 0)
			{
				engine->InputEvent(axisKeys[i], IST_Axis, values[i]);
				axisActive[i] = true;
			}
			else if (axisActive[i])
			{
				// back in the middle: the axis is taken out again
				engine->InputEvent(axisKeys[i], IST_Release);
				axisActive[i] = false;
			}
		}
	}

	// SURREAL_PADTRACE: the player as the pad moves it
	void Trace(Engine* engine)
	{
		static int frame = 0;
		if (!padTrace || ++frame % padTrace != 0 || !engine->viewport)
			return;
		UPlayerPawn* player = engine->viewport->Actor();
		if (!player)
			return;
		UObject* weapon = player->Weapon();
		UObject* ammo = Obj(weapon, "AmmoType");
		std::fprintf(stderr, "padtrace: %d z=%.1f vz=%.1f v=%.0f,%.0f phys=%d fire=%d alt=%d duck=%d run=%d walking=%d menu=%d weapon=%s/%s ammo=%d\n",
			frame, player->Location().z, player->Velocity().z, player->Velocity().x, player->Velocity().y, (int)player->Physics(),
			(int)player->bFire(), (int)player->bAltFire(), (int)player->bDuck(), (int)player->bRun(), (int)player->bIsWalking(), (int)menuMode,
			weapon ? UObject::GetUClassName(weapon).ToString().c_str() : "-", weapon ? weapon->GetStateName().ToString().c_str() : "-",
			(int)Num(ammo, "AmmoAmount"));
	}
}

void MisterGamepad::SetBindings(std::map<std::string, std::string>& keybindings)
{
	// What the game's own aliases of these names do (User.ini), spelled out so
	// that they do not depend on it. The core's buttons in its order (R, L, B,
	// A, X, Y, Select by default; Start is Escape), then L3 and R3, the d-pad.
	// UT has no use / open button, so B (Open in the Build games) alt-fires.
	keybindings["Joy1"] = "Button bFire|Fire";                 // R (and R2)
	keybindings["Joy2"] = "Button bDuck|Axis aUp Speed=-300.0"; // L
	keybindings["Joy3"] = "Button bAltFire|AltFire";           // B (and L2)
	keybindings["Joy4"] = "Jump|Axis aUp Speed=+300.0";        // A
	keybindings["Joy5"] = "InventoryActivate";                 // X
	keybindings["Joy6"] = "NextWeapon";                        // Y
	keybindings["Joy7"] = "ShowScores";                        // Select
	keybindings["Joy8"] = "";
	keybindings["Joy9"] = "Button bRun";                       // held while L3 has it walk
	keybindings["Joy10"] = "CenterView";                       // R3: the view level (the house layout, 2026-12-13; was PrevWeapon)
	keybindings["Joy11"] = "Axis aBaseY Speed=+300.0";         // d-pad: forward, back,
	keybindings["Joy12"] = "Axis aBaseY Speed=-300.0";         // strafe left, right
	keybindings["Joy13"] = "Axis aStrafe Speed=-300.0";
	keybindings["Joy14"] = "Axis aStrafe Speed=+300.0";
	keybindings["Joy15"] = "PrevWeapon";                       // L4 (UT has no saved games for a quick save / load)
	keybindings["Joy16"] = "NextWeapon";                       // R4
#ifdef MISTER_PINEDRA
	// On the Pinedra core Main_MiSTer also sends keyboard keys for two of the pad's buttons, read by the runtime's SDL
	// from the core: R as Tab, Start as Enter (seen with SURREAL_KEYLOG, 2026-12-13). UT's Tab opens the console's
	// typing line, which then takes every press (Fire, the weapons) and lets only the sticks through; Enter is
	// InventoryActivate. The pad is read here, so the two keys do nothing on this core.
	keybindings["Tab"] = "";
	keybindings["Enter"] = "";
#endif
	// left stick: walk and strafe; right stick: turn and look
	keybindings["JoyX"] = "Axis aStrafe Speed=3.0";
	keybindings["JoyY"] = "Axis aBaseY Speed=3.0";
	keybindings["JoyU"] = "Axis aBaseX Speed=2.0";
	keybindings["JoyV"] = "Axis aLookUp Speed=1.0";
}

void MisterGamepad::Poll(Engine* engine)
{
	if (!testParsed)
		ParseTest();

	PadState pad;
	if (!testSteps.empty())
	{
		TestState(pad);
	}
	else
	{
#ifdef MISTER_PINEDRA
		// The Pinedra GPU core: the pad from the hybrid library's input words (its Pinedra bridge), in Pinedra
		// Collection's J order: A, B, X, Y, L, R, Select, Start, L2, R2, L3, R3; either player's pad (Main_MiSTer
		// makes a pad player 2 or later when another came first; MISTER_HYBRID_PND_ANYPAD folds in 3 to 6). The
		// triggers, the stick clicks, L4/R4 and a right stick Main does not pass on are read from Linux.
		static int mhOpen = -1;
		if (mhOpen < 0)
			mhOpen = MH_Open();
		if (mhOpen)
		{
			mh_input in;
			MH_ReadInput(&in);
			uint32_t joy = in.joystick[0] | in.joystick[1];
			auto b = [joy](int n) { return (joy & MH_JOY_BUTTON(n)) != 0; };
			// the slots by name: R, L, B, A, X, Y, Select, Start
			static const int pndIndex[NumButtons] = { 5, 4, 1, 0, 2, 3, 6, 7 };
			for (int i = 0; i < NumButtons; i++)
				pad.button[i] = b(pndIndex[i]);
			pad.menuOK = b(0);
			pad.menuBack = b(1);
			int l3 = 0, r3 = 0, l4 = 0, r4 = 0, lt = 0, rt = 0;
			MH_ReadStickButtons(&l3, &r3);
			pad.l3 = b(10) || l3;
			pad.r3 = b(11) || r3;
			MH_ReadPaddles(&l4, &r4);
			pad.l4 = l4 != 0;
			pad.r4 = r4 != 0;
			pad.hat[0] = (joy & MH_JOY_UP) != 0;
			pad.hat[1] = (joy & MH_JOY_DOWN) != 0;
			pad.hat[2] = (joy & MH_JOY_LEFT) != 0;
			pad.hat[3] = (joy & MH_JOY_RIGHT) != 0;
			auto further = [](int a, int c) { return std::abs(c) > std::abs(a) ? c : a; };
			int lx = further(in.analog_lx[0], in.analog_lx[1]), ly = further(in.analog_ly[0], in.analog_ly[1]);
			int rx = further(in.analog_rx[0], in.analog_rx[1]), ry = further(in.analog_ry[0], in.analog_ry[1]);
			if (!rx && !ry)
			{
				int x, y;
				if (MH_ReadRightStick(&x, &y))
					rx = x, ry = y;
			}
			{	// OSD stick sensitivity: the left stick reaches full speed sooner or later, the right stick's rate scales
				static const int pct[8] = { 100, 125, 150, 200, 300, 25, 50, 75 };
				const int l = pct[(in.osd_status >> 26) & 7], r = pct[(in.osd_status >> 29) & 7];
				static int lastL = 100, lastR = 100;
				if (l != lastL || r != lastR) { lastL = l; lastR = r; std::fprintf(stderr, "mister: stick sensitivity left %d%% right %d%% (OSD)\n", l, r); }
				auto scale = [](int v, int p) { v = v * p / 100; return v > 127 ? 127 : v < -127 ? -127 : v; };
				lx = scale(lx, l); ly = scale(ly, l); rx = scale(rx, r); ry = scale(ry, r);
			}
			auto axis = [](int v) { return v >= 127 ? 32767 : v * 256; };
			pad.axis[AxisLeftX] = axis(lx);
			pad.axis[AxisLeftY] = axis(ly);
			pad.axis[AxisRightX] = axis(rx);
			pad.axis[AxisRightY] = axis(ry);
			if (!MH_ReadTriggers(&lt, &rt))
				lt = rt = 0;
			if (b(8)) lt = 255;
			if (b(9)) rt = 255;
			pad.axis[AxisL2] = lt * 32767 / 255;
			pad.axis[AxisR2] = rt * 32767 / 255;
			if (padLog)
			{
				static uint32_t joyWas;
				static int extraWas;
				int extra = (int)pad.l3 | (int)pad.r3 << 1 | (int)pad.l4 << 2 | (int)pad.r4 << 3 | (lt > 128) << 4 | (rt > 128) << 5;
				if (joy != joyWas || extra != extraWas)
					std::fprintf(stderr, "padraw: pinedra 0x%08x L3 %d R3 %d L4 %d R4 %d L2 %d R2 %d\n", joy, (int)pad.l3, (int)pad.r3, (int)pad.l4, (int)pad.r4, lt, rt);
				joyWas = joy;
				extraWas = extra;
			}
		}
		else
#endif
		{
		if (!joystick)
		{
			if (SDL_NumJoysticks() < 1)
				return;
			joystick = SDL_JoystickOpen(0);
			if (!joystick)
				return;
		}
		int numButtons = SDL_JoystickNumButtons(joystick);
		int numAxes = SDL_JoystickNumAxes(joystick);
		auto button = [&](int index) { return index < numButtons && SDL_JoystickGetButton(joystick, index) != 0; };
		for (int i = 0; i < NumButtons; i++)
			pad.button[i] = button(CoreButtonIndex(i));
		pad.menuOK = button(ButtonMenuOK);
		pad.menuBack = button(ButtonMenuBack);
		pad.l3 = button(ButtonL3);
		pad.r3 = button(ButtonR3);
#ifdef MISTER_HYBRID
		{   // L4 / R4 (the 8BitDo's back buttons) on the hybrid core too: read from Linux by the library (2026-12-14)
			int l4 = 0, r4 = 0;
			MH_ReadPaddles(&l4, &r4);
			pad.l4 = l4 != 0;
			pad.r4 = r4 != 0;
		}
#endif
		Uint8 hat = SDL_JoystickNumHats(joystick) > 0 ? SDL_JoystickGetHat(joystick, 0) : 0;
		pad.hat[0] = (hat & SDL_HAT_UP) != 0;
		pad.hat[1] = (hat & SDL_HAT_DOWN) != 0;
		pad.hat[2] = (hat & SDL_HAT_LEFT) != 0;
		pad.hat[3] = (hat & SDL_HAT_RIGHT) != 0;
		for (int i = 0; i < 6; i++)
			pad.axis[i] = i < numAxes ? (int)SDL_JoystickGetAxis(joystick, i) : 0;
		} // the Pinedra reader's block closed
	}

	UObject* root = MenuRoot(engine);
	if (root)
	{
		if (!menuMode)
		{
			// into the menus: what the game held is let go; buttons already
			// down count once they are let go and pressed again
			menuMode = true;
			ReleaseGameInput(engine);
			for (int i = 0; i < 4; i++) menuHat[i] = pad.hat[i];
			menuClick = pad.menuOK || pad.button[ButtonFire] || pad.axis[AxisR2] > TriggerDown;
			menuBack = pad.menuBack;
			hatHeld = -1;
			if (padLog) std::fprintf(stderr, "padmenu: menus open\n");
		}
		MenuPoll(engine, root, pad);
	}
	else
	{
		if (menuMode)
		{
			menuMode = false;
			if (menuClick) engine->InputEvent(IK_LeftMouse, IST_Release);
			menuClick = false;
			// buttons still down from the menus wait until they are let go
			for (int i = 0; i < NumButtons; i++) buttonDown[i] = pad.button[i];
			r3Down = pad.r3;
			l4Down = pad.l4;
			r4Down = pad.r4;
			l3Was = pad.l3;
			for (int i = 0; i < 4; i++) hatDown[i] = pad.hat[i];
			if (padLog) std::fprintf(stderr, "padmenu: menus closed\n");
		}
		GamePoll(engine, pad);
		Trace(engine);
	}
}
