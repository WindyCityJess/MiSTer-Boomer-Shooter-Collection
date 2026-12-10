#pragma once

// MiSTer (2026-12-07): with SURREAL_PROF=<n> the software render device prints
// where the time of a frame went. These are the parts outside the device,
// timed where the engine does them; the device prints and resets them.
// Off (one test of a bool) unless SURREAL_PROF is set.

#include <chrono>

struct FrameProfile
{
	// MiSTer (2026-12-08): Tick (the level's actors: scripts, physics, AI) and Expired (freeing expired
	// actors, ULevel::FreeExpiredActors) are parts of "outside"
	enum Part { Visibility, Lightmap, Fogmap, Meshes, Overlays, PostRender, Tick, Expired, Count };
	static inline const char* Names[Count] = { "visibility", "lightmaps", "fogmaps", "meshes", "overlays", "postrender", "tick", "expired" };

	static inline bool On = false;
	static inline double Time[Count] = {};
	static inline long Calls[Count] = {};
	static inline double Max[Count] = {}; // the longest single call (expired actors are freed every 2 s)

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
			double t = FrameProfile::Now() - start;
			FrameProfile::Time[part] += t;
			FrameProfile::Calls[part]++;
			if (t > FrameProfile::Max[part])
				FrameProfile::Max[part] = t;
		}
	}
};

// MiSTer (2026-12-08): with SURREAL_TICKSPIKE=<ms>, where an actor's tick that took longer went
// (ULevel::Tick prints it). Calls nest (a path search makes traces), so the parts overlap.
struct SpikeProfile
{
	enum Part { Inventory, PathToward, RandomDest, EndPoint, MarkEnds, Reachable, LineOfSight, Trace, Physics, Count };
	static inline const char* Names[Count] = { "FindBestInventoryPath", "FindPathToward", "FindRandomDest", "FindPathToEndPoint", "MarkReachableNavEndPoints", "ActorReachable", "LineOfSightTo", "traces", "TickPhysics" };
	static inline bool On = false;
	static inline double Time[Count] = {};
	static inline int Calls[Count] = {};
	// MiSTer (2026-12-09): every box sweep and trace, counted always (the bots' work budget, SURREAL_BOTSLICE)
	static inline unsigned long long Traces = 0;
	static void Reset() { for (int i = 0; i < Count; i++) { Time[i] = 0.0; Calls[i] = 0; } }
};

struct SpikeScope
{
	SpikeProfile::Part part;
	double start;
	SpikeScope(SpikeProfile::Part p) : part(p), start(SpikeProfile::On ? FrameProfile::Now() : 0.0) {}
	~SpikeScope()
	{
		if (SpikeProfile::On)
		{
			SpikeProfile::Time[part] += FrameProfile::Now() - start;
			SpikeProfile::Calls[part]++;
		}
	}
};
