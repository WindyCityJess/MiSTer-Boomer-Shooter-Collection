// MiSTer hybrid core: the controller's rumble (hybrid/README.md, "Rumble"),
// see misterTfe.h. Dark Forces has none of its own: the player's hits, shots,
// hard landings and explosions nearby each give a jolt of the two motors,
// fading out; the OSD's Rumble (status bits 46:45) On, Strong (twice as
// strong) or Off.
#include "misterTfe.h"
#include <TFE_System/system.h>
#include <mister_hybrid.h>

namespace TFE_DarkForces
{
	s32 mister_uiState();
}

namespace TFE_MiSTer
{
	struct Jolt
	{
		s32 level;
		f64 start, end;
	};
	static Jolt s_jolts[2];	// the heavy (strong) motor, the light (weak) one
	static bool s_rumbling = false;
	static f64 s_playSince = 0.0;	// the mission played since (rumbleUpdate())

	static s32 rumbleScale()
	{
		static const s32 c_scale[4] = { 1, 2, 0, 0 };
		return active() ? c_scale[(MH_OSDStatus() >> 45) & 3] : 0;
	}

	static s32 joltNow(const Jolt* jolt, f64 now)
	{
		if (now >= jolt->end) { return 0; }
		return s32(jolt->level * (jolt->end - now) / (jolt->end - jolt->start));
	}

	void rumble(s32 strong, s32 weak, s32 ms)
	{
		const s32 scale = rumbleScale();
		if (!scale || ms <= 0) { return; }
		const s32 levels[2] = { strong, weak };
		const f64 now = TFE_System::getTime();
		for (s32 m = 0; m < 2; m++)
		{
			const s32 level = levels[m] * scale > 255 ? 255 : levels[m] * scale;
			if (level > joltNow(&s_jolts[m], now))
			{
				s_jolts[m] = { level, now, now + ms * 0.001 };
			}
		}
	}

	void rumbleHit(s32 damage)
	{
		if (damage <= 0) { return; }
		if (damage > 100) { damage = 100; }
		rumble(30 + damage * 3, 60 + damage * 2, 120 + damage * 4);
	}

	void rumbleLand(s32 speed)
	{
		// A jump lands at 43.5 units a second, a fall hurts from 107. Not the
		// drop a mission (or a saved game) starts with.
		if (speed < 50 || TFE_System::getTime() - s_playSince < 1.5) { return; }
		const s32 level = speed >= 107 ? 220 : 60 + (speed - 50) * 2;
		rumble(level, level / 2, 100 + level);
	}

	void rumbleExplosion(s32 distance, s32 range)
	{
		// Felt out to three times its blast (a thermal detonator's 30 units,
		// a mine's 45), the most for the biggest.
		const s32 far = range * 3;
		if (distance >= far) { return; }
		const s32 top = range >= 40 ? 240 : 200;
		const s32 level = top * (far - distance) / far;
		rumble(level, level / 2, 150 + level);
	}

	void rumbleUpdate()
	{
		// Only while the mission is played: not in its menus, cutscenes or the
		// agent menu, where a jolt left over stops at once.
		const bool playing = rumbleScale() && TFE_DarkForces::mister_uiState() == 0;
		const f64 now = TFE_System::getTime();
		s32 strong = playing ? joltNow(&s_jolts[0], now) : 0;
		s32 weak   = playing ? joltNow(&s_jolts[1], now) : 0;
		if (!playing)
		{
			s_jolts[0].end = s_jolts[1].end = 0.0;
			s_playSince = now;
		}
		if (strong || weak || s_rumbling)
		{
			MH_Rumble(strong, weak);
			s_rumbling = strong || weak;
		}
	}
}
