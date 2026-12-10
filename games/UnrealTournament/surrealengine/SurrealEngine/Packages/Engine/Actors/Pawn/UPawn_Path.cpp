
#include "Precomp.h"
#include <algorithm>
#include "Utils/FrameProfile.h"
#include "UPawn.h"
#include "Packages/Engine/Actors/Info/ULevelInfo.h"
#include "Packages/Engine/Actors/NavigationPoint/UNavigationPoint.h"
#include "Packages/Engine/Actors/NavigationPoint/UInventorySpot.h"
#include "Packages/Engine/Actors/Inventory/UInventory.h"
#include "Packages/Engine/Resources/Level/ULevel.h"
#include "Packages/Engine/Resources/Level/UModel.h"
#include "VM/ScriptCall.h"
#include "Utils/Logger.h"
#include "Engine.h"

static int BotSpreadBudget();

UNavigationPoint* UPawn::SetRouteCache(const Array<UNavigationPoint*>& points)
{
	if (engine->LaunchInfo.ue1Version > 219)
	{
		auto cache = RouteCache();
		for (size_t i = 0; i < cache.size(); i++)
			cache[i] = (i < points.size()) ? points[i] : nullptr;
	}
	return !points.empty() ? points.front() : nullptr;
}

UActor* UPawn::PathSpecialHandling(const Array<UNavigationPoint*>& bestPath)
{
#if 0
	return SetRouteCache(bestPath);
#else
	IsInPathSpecialHandling = true;
	UActor* oldBestPoint = SetRouteCache(bestPath);
	if (!oldBestPoint)
	{
		IsInPathSpecialHandling = false;
		return nullptr;
	}

	UActor* bestPoint = oldBestPoint;

	if (oldBestPoint->IsEventEnabled(EventName::SpecialHandling))
	{
		bestPoint = UObject::Cast<UActor>(CallEvent(oldBestPoint, EventName::SpecialHandling, { ExpressionValue::ObjectValue(this) }).ToObject());
		if (!bCanDoSpecial())
			bestPoint = nullptr;
		SpecialGoal() = bestPoint;

		if (bestPoint && bestPoint != oldBestPoint)
		{
			if (!ActorReachable(bestPoint))
			{
				bestPoint = UObject::Cast<UActor>(FindPathToward(bestPoint, false));
			}
		}
	}
	else
	{
		if (SpecialGoal() == oldBestPoint)
			SpecialGoal() = nullptr;
	}

	IsInPathSpecialHandling = false;
	return bestPoint;
#endif
}

std::pair<Array<UNavigationPoint*>, int32_t> UPawn::FindPathToEndPoint(UNavigationPoint* start, int maxNodes)
{
	SpikeScope spike(SpikeProfile::EndPoint);
	if ((start->bPlayerOnly() && !bIsPlayer()))
		return { {}, 0 };

	// If we can already reach the end point, just go there directly
	if (start->bEndPoint())
		return { { start }, 0 };

	struct Step
	{
		UNavigationPoint* navpoint;
		int prev;
		int32_t distance;
	};

	// the shortest distance found so far to each point (0: none yet) is kept in the point
	// (PathSearchStamp, PathSearchDistance); a new stamp for every search
	static int searchStamp = 0;
	if (++searchStamp == 0)
		searchStamp = 1;
	Array<Step> steps;
	Array<size_t> stepEnds;
	const Array<LevelReachSpec>& reachSpecs = XLevel()->ReachSpecs;

	int radius = (int)CollisionRadius();
	int height = (int)CollisionHeight();

	// Search through the nav node links until we find an end point

	int prevStep = -1;
	UNavigationPoint* current = start;
	while (steps.size() < (size_t)maxNodes)
	{
		if (!current->bEndPoint())
		{
			for (int specIndex : current->upstreamPaths())
			{
				if (specIndex < 0 || (size_t)specIndex >= reachSpecs.size())
					break;
				const LevelReachSpec& reachSpec = reachSpecs[specIndex];

				// Note: startActor instead of endActor because upstreamPaths is the reverse travel direction
				UNavigationPoint* endActor = reachSpec.startActor;

				if (reachSpec.collisionRadius < radius || reachSpec.collisionHeight < height || reachSpec.bPruned)
					continue; // Skip nav node links that we can't pass through

				if (endActor->bPlayerOnly() && !bIsPlayer())
					continue; // Skip nav nodes only for the player if we aren't one

				// To do: check reachFlags

				// How far have we travelled so far?
				int32_t distance = reachSpec.distance;
				if (prevStep >= 0)
					distance += steps[prevStep].distance;

				// Is this distance shorter than last time we reached this point?
				if (endActor->PathSearchStamp != searchStamp)
				{
					endActor->PathSearchStamp = searchStamp;
					endActor->PathSearchDistance = 0;
				}
				int32_t& pointDistance = endActor->PathSearchDistance;
				if (pointDistance == 0 || distance < pointDistance)
				{
					// Yes. Track this path and reject any future paths going through here that are longer.
					pointDistance = distance;
					if (endActor->bEndPoint())
						stepEnds.push_back(steps.size());
					steps.push_back({ .navpoint = endActor, .prev = prevStep, .distance = distance });
				}
			}
		}

		prevStep++;
		if (prevStep == steps.size())
			break;

		current = steps[prevStep].navpoint;
	}

	if (stepEnds.empty())
		return { {}, 0 };

	std::sort(stepEnds.begin(), stepEnds.end(), [&](size_t a, size_t b) { return steps[a].distance < steps[b].distance; });

	// Extract the final path:
	Array<UNavigationPoint*> path;
	int currentStep = (int)stepEnds.front();
	while (currentStep >= 0)
	{
		const Step& step = steps[currentStep];

		// Skip path parts we already are touching
		float minDist = (float)radius;
		vec3 d = step.navpoint->Location() - Location();
		float heightDiff = step.navpoint->Location().z - Location().z;
		if (dot(d, d) < minDist * minDist && std::abs(heightDiff) < (float)height)
		{
			path.clear();
		}
		else
		{
			path.push_back(step.navpoint);
		}

		currentStep = step.prev;
	}
	path.push_back(start);

	return { path, steps[stepEnds.front()].distance };
}

void UPawn::ClearPaths()
{
	for (UNavigationPoint* cur = Level()->NavigationPointList(); cur; cur = cur->nextNavigationPoint())
	{
		cur->bEndPoint() = false;
		if (!engine->LaunchInfo.IsKlingonHonorGuard())
		{
			if (cur->bSpecialCost())
				cur->cost() = CallEvent(cur, "SpecialCost", { ExpressionValue::ObjectValue(this) }).ToInt();
			else
				cur->cost() = cur->ExtraCost();
		}
	}
}

UObject* UPawn::FindRandomDest()
{
	SpikeScope spike(SpikeProfile::RandomDest);
	// Find initial navpoints reachable from our location
	int maxActorReachableCalls = 8; // upper bound for how expensive this can get
	vec3 eyePos = Location();
	eyePos.z += BaseEyeHeight();
	std::vector<UNavigationPoint*> reachablePoints;
	for (UNavigationPoint* navPoint = Level()->NavigationPointList(); navPoint && reachablePoints.size() < maxActorReachableCalls; navPoint = navPoint->nextNavigationPoint())
	{
		if (navPoint->bPlayerOnly() && !bIsPlayer())
			continue; // Skip nav nodes only for the player if we aren't one

		float maxDist = 1000.0;
		vec3 d = navPoint->Location() - Location();
		if (dot(d, d) > maxDist * maxDist)
			continue; // Ignore things too far away

		if (!ActorReachable(navPoint))
			continue;

		navPoint->bEndPoint() = true;
		reachablePoints.push_back(navPoint);
	}

	if (reachablePoints.empty())
		return nullptr;

	// Add all navpoints reachable via reachspecs from what we can already reached
	const Array<LevelReachSpec>& reachSpecs = XLevel()->ReachSpecs;
	int radius = (int)CollisionRadius();
	int height = (int)CollisionHeight();
	for (size_t i = 0; i < reachablePoints.size(); i++)
	{
		UNavigationPoint* navPoint = reachablePoints[i];

		for (int specIndex : navPoint->Paths())
		{
			if (specIndex < 0 || (size_t)specIndex >= reachSpecs.size())
				break;
			const LevelReachSpec& reachSpec = reachSpecs[specIndex];

			if (reachSpec.endActor->bEndPoint())
				continue; // Already processed

			if (reachSpec.collisionRadius < radius || reachSpec.collisionHeight < height || reachSpec.bPruned)
				continue; // Skip nav node links that we can't pass through

			if (reachSpec.endActor->bPlayerOnly() && !bIsPlayer())
				continue; // Skip nav nodes only for the player if we aren't one

			// To do: check reachFlags

			reachSpec.endActor->bEndPoint() = true;
			reachablePoints.push_back(reachSpec.endActor);
		}
	}

	// Pick a random point from our candidates
	float randomValue = rand() / (float)RAND_MAX;
	int index = (int)std::round(randomValue * (float)(reachablePoints.size() - 1));
	return reachablePoints[index];
}

UObject* UPawn::FindPathTo(const vec3& aPoint, bool bSinglePath)
{
	return FindPathToward(FindClosestNavPoint(aPoint), bSinglePath);
}

// SURREAL_BOTREACHCACHE: a bot's last full marking (MarkReachableNavEndPoints: the navigation points within
// 1000 units it can walk to, each test a simulated walk of up to 32 steps; most tests fail) is used again while
// it is young (0.25 s) and the bot is in the same state:
// - from the very spot it was made at, its points are used as they are (a fresh marking finds the same);
// - within 8 units of it, the points it found the bot could not walk to are not tested again, the others are.
// Using its points as they are within 8 units (as first tried) kept a Charging bot going back and forth for
// two minutes: with the points one place found, the path from the next one turned it back. The age and the
// place count from the full marking, so the window does not move with the bot. Only game time and places
// decide, so SURREAL_FIXEDSTEP runs repeat. 0 = off, 1 = on, more than 1 = the age in ms;
// SURREAL_BOTREACHCACHE_DIST = the distance; SURREAL_BOTREACHCACHELOG=1 logs each use.
static float BotReachCacheAge()
{
	static float age = -1.0f;
	if (age < 0.0f)
	{
		const char* env = getenv("SURREAL_BOTREACHCACHE");
#ifdef MISTER_HYBRID
		int v = env ? std::max(atoi(env), 0) : 1;
#else
		int v = env ? std::max(atoi(env), 0) : 0;
#endif
		age = v == 0 ? 0.0f : v == 1 ? 0.25f : v / 1000.0f;
	}
	return age;
}

static float BotReachCacheDist()
{
	static float dist = -1.0f;
	if (dist < 0.0f)
	{
		const char* env = getenv("SURREAL_BOTREACHCACHE_DIST");
		dist = env ? std::max((float)atof(env), 0.0f) : 8.0f;
	}
	return dist;
}

bool UPawn::BotReachCacheHit(bool sameSpot)
{
	float age = BotReachCacheAge();
	auto& c = BotSpread;
	if (age <= 0.0f || !c.LastMarksValid || Level()->TimeSeconds() - c.LastMarksTime > age || GetStateName() != c.LastMarksState)
		return false;
	vec3 d = Location() - c.LastMarksLocation;
	float dist = sameSpot ? 0.0f : BotReachCacheDist();
	if (dot(d, d) > dist * dist)
		return false;
	static bool log = getenv("SURREAL_BOTREACHCACHELOG") != nullptr;
	if (log)
		fprintf(stderr, "reachcache: %s %s %.4f\n", Name.ToString().c_str(), sameSpot ? "spot" : "near", Level()->TimeSeconds());
	return true;
}

bool UPawn::MarkReachableNavEndPoints()
{
	SpikeScope spike(SpikeProfile::MarkEnds);
	auto& c = BotSpread;
	// the very spot of the last marking: its points
	if (BotReachCacheHit(true))
	{
		ApplyNavEndPoints(c.LastMarks);
		return !c.LastMarks.empty();
	}
	// near it: the points it could not walk to are not tested again (the others are)
	const Array<UNavigationPoint*>* knownFails = BotReachCacheHit(false) ? &c.LastFails : nullptr;
	if (!knownFails)
	{
		c.LastMarks.clear();
		c.LastFails.clear();
	}

	int maxActorReachableCalls = 8; // upper bound for how expensive this can get
	int endPointsFound = 0;
	for (UNavigationPoint* navPoint = Level()->NavigationPointList(); navPoint; navPoint = navPoint->nextNavigationPoint())
	{
		navPoint->bEndPoint() = false;

		if (endPointsFound < maxActorReachableCalls)
		{
			if (navPoint->bPlayerOnly() && !bIsPlayer())
				continue; // Skip nav nodes only for the player if we aren't one

			float maxDist = 1000.0;
			vec3 d = navPoint->Location() - Location();
			if (dot(d, d) > maxDist * maxDist)
				continue; // Ignore things too far away

			if (knownFails && std::find(knownFails->begin(), knownFails->end(), navPoint) != knownFails->end())
				continue;

			if (!ActorReachable(navPoint))
			{
				if (!knownFails)
					c.LastFails.push_back(navPoint);
				continue;
			}

			navPoint->bEndPoint() = true;
			endPointsFound++;
			if (!knownFails)
				c.LastMarks.push_back(navPoint);
		}
	}

	// only a full marking is kept (the age and the place count from it)
	if (!knownFails)
	{
		c.LastMarksValid = true;
		c.LastMarksLocation = Location();
		c.LastMarksTime = Level()->TimeSeconds();
		c.LastMarksState = GetStateName();
	}
	return endPointsFound > 0;
}

UObject* UPawn::FindPathToward(UObject* anActor, bool singlePath)
{
	SpikeScope spike(SpikeProfile::PathToward);
	if (auto aNavPoint = UObject::TryCast<UNavigationPoint>(anActor))
	{
		// SURREAL_BOTSPREAD: a Roaming bot that has not moved since its last marking (the one of
		// FindBestInventoryPath, or another FindPathToward of the same decision) uses it again
		static const NameString roamingName("Roaming");
		auto& spread = BotSpread;
		if (BotSpreadBudget() > 0 && spread.LastMarksValid && Location() == spread.LastMarksLocation &&
			Level()->TimeSeconds() - spread.LastMarksTime <= 0.25f && GetStateName() == roamingName)
		{
			ApplyNavEndPoints(spread.LastMarks);
			if (spread.LastMarks.empty())
				return SetRouteCache({});
		}
		else if (!MarkReachableNavEndPoints())
			return SetRouteCache({});
		if (!IsInPathSpecialHandling)
			return PathSpecialHandling(FindPathToEndPoint(aNavPoint, 1000).first);
		return SetRouteCache({});
	}
	else if (auto actor = UObject::TryCast<UActor>(anActor))
	{
		return FindPathToward(FindClosestNavPoint(actor->Location()), singlePath);
	}
	else
	{
		return SetRouteCache({});
	}
}

UNavigationPoint* UPawn::FindClosestNavPoint(vec3 location)
{
	// Order nav points by distance
	std::vector<std::pair<UNavigationPoint*, float>> navPoints;
	for (UNavigationPoint* navPoint = Level()->NavigationPointList(); navPoint; navPoint = navPoint->nextNavigationPoint())
	{
		if (navPoint->bPlayerOnly() && !bIsPlayer())
			continue; // Skip nav nodes only for the player if we aren't one

		float maxDist = 500;
		vec3 d = navPoint->Location() - location;
		float distsqr = dot(d, d);
		if (distsqr > maxDist * maxDist)
			continue; // Ignore things too far away

		navPoints.push_back({ navPoint, distsqr });
	}

	std::sort(navPoints.begin(), navPoints.end(), [](const auto& a, const auto& b) { return a.second < b.second; });

	size_t maxTraces = 4; // upper bound for how expensive this can get
	navPoints.resize(std::min(navPoints.size(), maxTraces));

	// Find the first reachable nav point
	for (auto& p : navPoints)
	{
		vec3 eyePos = p.first->Location();
		eyePos.z += BaseEyeHeight();
		if (FastTrace(location, eyePos))
			return p.first;
	}
	return nullptr;
}

// MiSTer (2026-12-08): SURREAL_BOTSPREAD=<n> (on in MiSTer builds, 96; 0 = as before): a Roaming bot's
// FindBestInventoryPath, which marks the navigation points it can walk to (up to ~60 walking tests of ~150
// box sweeps) and then makes one path search per item it wants (~60), is done over several frames: <n> units a
// frame for each bot (in the call and then in the bot's tick), a walking test 4 units, a path search 1 (a
// decision is 120-300 units: 2-3 frames). Until it is done the call returns the bot's current MoveTarget (or,
// without one, the nearest navigation point), so the bot keeps going where it was going and its scripts do not
// take the "nothing found" branch; see BotSpreadTick for how the result reaches it. The same scoring and the same
// steps as before, in the same order; only the world may have moved on in between. Counted in work, not time,
// so SURREAL_FIXEDSTEP runs repeat.
static int BotSpreadBudget()
{
	static int budget = -1;
	if (budget < 0)
	{
		const char* env = getenv("SURREAL_BOTSPREAD");
#ifdef MISTER_HYBRID
		budget = env ? std::max(atoi(env), 0) : 96;
#else
		budget = env ? std::max(atoi(env), 0) : 0;
#endif
		if (budget > 0 && budget < 4)
			budget = 4; // at least one walking test a frame
	}
	return budget;
}

void UPawn::ApplyNavEndPoints(const Array<UNavigationPoint*>& endPoints)
{
	for (UNavigationPoint* navPoint = Level()->NavigationPointList(); navPoint; navPoint = navPoint->nextNavigationPoint())
		navPoint->bEndPoint() = false;
	for (UNavigationPoint* navPoint : endPoints)
		navPoint->bEndPoint() = true;
}

UObject* UPawn::FindBestInventoryPath(bool predictRespawns, float& outBestWeight)
{
	SpikeScope spike(SpikeProfile::Inventory);
	static const NameString roamingName("Roaming");
	static bool log = getenv("SURREAL_BOTSPREADLOG") != nullptr;
	int budget = BotSpreadBudget();
	auto& s = BotSpread;
	float now = Level()->TimeSeconds();

	if (budget <= 0 || GetStateName() != roamingName)
	{
		s.Active = s.Done = false;
		return FindBestInventoryPathNow(predictRespawns, outBestWeight);
	}

	// a decision finished in the bot's tick (BotSpreadTick) that the scripts have not had yet
	if (s.Done)
	{
		s.Done = false;
		if (s.PredictRespawns == predictRespawns && now - s.DoneTime <= 0.5f)
		{
			if (log)
				fprintf(stderr, "botspread: %s gets %s (%.2f s)\n", Name.ToString().c_str(), s.Result ? s.Result->Name.ToString().c_str() : "nothing", now - s.StartTime);
			outBestWeight = s.ResultWeight;
			return s.Result;
		}
	}

	// what the bot goes on with until the decision is done (the "hold" point): its MoveTarget, or else the
	// nearest navigation point it can walk to; the bot's tick goes on with the decision meanwhile. Only a
	// plain PathNode: Roaming's state code does more with items, InventorySpots and TrapSpringers than walk to
	// them (it waits at a spot whose item is taken), and lift points have their own handling (a bot held at a
	// LiftExit waited for the lift for good). And only one near the bot (four radii), so that it is reached
	// within a few frames and the state code asks again; without one the decision is made at once, as before
	static const NameString pathNodeName("PathNode");
	auto plainTarget = [&](UActor* a) { return a && a->IsA(pathNodeName); };
	float nearDist2 = CollisionRadius() * CollisionRadius() * 16.0f;
	auto isNear = [&](UActor* a) { vec3 d = a->Location() - Location(); return dot(d, d) < nearDist2; };
	UActor* hold = (plainTarget(MoveTarget()) && isNear(MoveTarget())) ? MoveTarget() : nullptr;
	if (!hold)
	{
		UNavigationPoint* nearest = nullptr;
		float best = nearDist2;
		for (UNavigationPoint* navPoint = Level()->NavigationPointList(); navPoint; navPoint = navPoint->nextNavigationPoint())
		{
			vec3 d = navPoint->Location() - Location();
			float dist2 = dot(d, d);
			if (dist2 < best && plainTarget(navPoint))
			{
				best = dist2;
				nearest = navPoint;
			}
		}
		if (nearest && (best < CollisionRadius() * CollisionRadius() * 4.0f || ActorReachable(nearest)))
			hold = nearest;
	}
	if (!hold)
	{
		s.Active = false;
		return FindBestInventoryPathNow(predictRespawns, outBestWeight);
	}

	// a decision left half done (another state in between, or another call) starts again
	if (s.Active && (s.PredictRespawns != predictRespawns || now - s.LastStepTime > 0.25f))
		s.Active = false;
	if (!s.Active)
	{
		s.Active = true;
		s.Marking = true;
		s.PredictRespawns = predictRespawns;
		s.Cursor = Level()->NavigationPointList();
		s.EndPointsFound = 0;
		s.EndPoints.clear();
		s.MarkFails.clear();
		s.BestWeight = 0.0f;
		s.BestSpot = nullptr;
		s.BestPath.clear();
		s.StartTime = now;
		if (log)
			fprintf(stderr, "botspread: %s starts at %.2f\n", Name.ToString().c_str(), now);
	}
	s.Hold = hold;

	if (BotSpreadStep(budget))
	{
		s.Done = false; // made in this call: given at once
		if (log)
			fprintf(stderr, "botspread: %s done in the call (%.2f s): %s\n", Name.ToString().c_str(), now - s.StartTime, s.Result ? s.Result->Name.ToString().c_str() : "nothing");
		outBestWeight = s.ResultWeight;
		return s.Result;
	}
	return hold;
}

// The bot's tick goes on with a decision that is not done (SURREAL_BOTSPREAD). The result is kept for the
// scripts' next call (within 0.5 s, when the bot has reached its hold point), which gets it instead of starting
// a new decision, so the scripts act on it as they would have at once. (Ending the bot's walk to the hold point
// early, by taking its MoveTarget or ending its MoveToward, left bots standing still for good in some matches.)
void UPawn::BotSpreadTick()
{
	auto& s = BotSpread;
	static const NameString roamingName("Roaming");
	if (!s.Active)
		return;
	if (GetStateName() != roamingName)
	{
		s.Active = false;
		return;
	}
	if (!BotSpreadStep(BotSpreadBudget()))
		return;
	s.Done = true;
	s.DoneTime = Level()->TimeSeconds();

	static bool log = getenv("SURREAL_BOTSPREADLOG") != nullptr;
	if (log)
		fprintf(stderr, "botspread: %s done in its tick (%.2f s): %s (%d end points)\n", Name.ToString().c_str(), s.DoneTime - s.StartTime, s.Result ? s.Result->Name.ToString().c_str() : "nothing", s.EndPointsFound);
}

// One frame's share of the decision: true when it is done (s.Result, s.ResultWeight)
bool UPawn::BotSpreadStep(int budget)
{
	auto& s = BotSpread;
	float now = Level()->TimeSeconds();
	s.LastStepTime = now;
	if (s.BudgetTime != now)
	{
		s.BudgetTime = now;
		s.Budget = budget;
	}

	// MarkReachableNavEndPoints, a few walking tests at a time
	if (s.Marking)
	{
		bool fromCache = false;
		if (s.Cursor == Level()->NavigationPointList() && s.EndPointsFound == 0 && BotReachCacheHit(true))
		{
			s.EndPoints = s.LastMarks;
			s.EndPointsFound = (int)s.EndPoints.size();
			s.Cursor = nullptr;
			fromCache = true;
		}
		const int maxActorReachableCalls = 8;
		while (s.Cursor)
		{
			UNavigationPoint* navPoint = s.Cursor;
			if (s.EndPointsFound < maxActorReachableCalls && !(navPoint->bPlayerOnly() && !bIsPlayer()))
			{
				float maxDist = 1000.0;
				vec3 d = navPoint->Location() - Location();
				if (dot(d, d) <= maxDist * maxDist)
				{
					if (s.Budget < 4)
						return false; // the rest in the next frame
					s.Budget -= 4;
					if (ActorReachable(navPoint))
					{
						s.EndPoints.push_back(navPoint);
						s.EndPointsFound++;
					}
					else
						s.MarkFails.push_back(navPoint);
				}
			}
			s.Cursor = navPoint->nextNavigationPoint();
		}
		s.Marking = false;
		s.Cursor = Level()->NavigationPointList();
		if (!fromCache)
		{
			s.LastMarks = s.EndPoints;
			s.LastMarksValid = true;
			s.LastMarksLocation = Location();
			s.LastMarksTime = now;
			s.LastMarksState = GetStateName();
			s.LastFails = s.MarkFails;
		}
		if (s.EndPointsFound == 0)
		{
			ApplyNavEndPoints(s.EndPoints);
			s.Active = false;
			s.ResultWeight = 0.0f;
			s.Result = SetRouteCache({});
			return true;
		}
	}

	// the path search to every item the bot wants, a few at a time (other bots may have marked
	// other points in between: this bot's are set again)
	ApplyNavEndPoints(s.EndPoints);
	static const NameString pickUpName("PickUp"), botDesireabilityName("BotDesireability");
	while (s.Cursor)
	{
		UNavigationPoint* navPoint = s.Cursor;
		auto invSpot = UObject::TryCast<UInventorySpot>(navPoint);
		auto inv = invSpot ? invSpot->markedItem() : nullptr;
		if (inv && inv->GetStateName() == pickUpName)
		{
			if (s.Budget < 1)
				return false;
			s.Budget -= 1;
			float desire = CallEvent(inv, botDesireabilityName, { ExpressionValue::ObjectValue(this) }).ToFloat();
			if (desire > 0.0f)
			{
				auto [path, pathDist] = FindPathToEndPoint(invSpot, 1000);
				float distance = std::max((float)pathDist, 1.0f);
				float weight = desire / distance;
				if (!s.BestSpot || weight > s.BestWeight)
				{
					s.BestSpot = invSpot;
					s.BestWeight = weight;
					s.BestPath = std::move(path);
				}
			}
		}
		s.Cursor = navPoint->nextNavigationPoint();
	}

	s.Active = false;
	if (s.BestSpot)
	{
		s.ResultWeight = s.BestWeight;
		s.Result = PathSpecialHandling(s.BestPath);
	}
	else
	{
		s.ResultWeight = 0.0f;
		s.Result = SetRouteCache({});
	}
	return true;
}

UObject* UPawn::FindBestInventoryPathNow(bool predictRespawns, float& outBestWeight)
{
	if (!MarkReachableNavEndPoints())
	{
		outBestWeight = 0.0f;
		return SetRouteCache({});
	}

	float bestWeight = 0.0f;
	UInventorySpot* bestSpot = nullptr;
	Array<UNavigationPoint*> bestPath;

	for (UNavigationPoint* navPoint = Level()->NavigationPointList(); navPoint; navPoint = navPoint->nextNavigationPoint())
	{
		auto invSpot = UObject::TryCast<UInventorySpot>(navPoint);
		if (!invSpot)
			continue;
		auto inv = invSpot->markedItem();
		if (!inv)
			continue;

		static const NameString pickUpName("PickUp"), botDesireabilityName("BotDesireability");
		if (inv->GetStateName() != pickUpName)
			continue;

		float desire = CallEvent(inv, botDesireabilityName, { ExpressionValue::ObjectValue(this) }).ToFloat();
		if (desire > 0.0f)
		{
			auto [path, pathDist] = FindPathToEndPoint(invSpot, 1000);

			// To do: how to take path costs into account?
			//int cost = 0;
			//for (auto nav : path)
			//	cost += nav->cost();

			float distance = std::max((float)pathDist, 1.0f);
			float weight = desire / distance;

			if (!bestSpot || weight > bestWeight)
			{
				bestSpot = invSpot;
				bestWeight = weight;
				bestPath = std::move(path);
			}
		}
	}

	if (bestSpot)
	{
		outBestWeight = bestWeight;
		return PathSpecialHandling(bestPath);
	}
	else
	{
		outBestWeight = 0.0f;
		return SetRouteCache({});
	}
}
