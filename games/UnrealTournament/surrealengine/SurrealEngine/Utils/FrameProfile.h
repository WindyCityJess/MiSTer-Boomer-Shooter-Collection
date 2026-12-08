#pragma once

// MiSTer (2026-12-07): with SURREAL_PROF=<n> the software render device prints
// where the time of a frame went. These are the parts outside the device,
// timed where the engine does them; the device prints and resets them.
// Off (one test of a bool) unless SURREAL_PROF is set.

#include <chrono>

struct FrameProfile
{
	enum Part { Visibility, Lightmap, Fogmap, Meshes, Overlays, PostRender, Count };

	static inline bool On = false;
	static inline double Time[Count] = {};
	static inline long Calls[Count] = {};

	static double Now()
	{
		return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
	}
};

struct FrameProfileScope
{
	FrameProfile::Part part;
	double start;

	FrameProfileScope(FrameProfile::Part p) : part(p), start(FrameProfile::On ? FrameProfile::Now() : 0.0) {}
	~FrameProfileScope()
	{
		if (FrameProfile::On)
		{
			FrameProfile::Time[part] += FrameProfile::Now() - start;
			FrameProfile::Calls[part]++;
		}
	}
};
