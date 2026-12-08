#pragma once

#include "ULevelBase.h"
#include "Math/bbox.h"
#include "Collision/TopLevel/CollisionSystem.h"
#include "Collision/TopLevel/CollisionHit.h"
#include "Light/LightSystem.h"

class UNavigationPoint;
class UModel;

enum EReachSpecFlags
{
	R_WALK = 1,
	R_FLY = 2,
	R_SWIM = 4,
	R_JUMP = 8,
	R_DOOR = 16,
	R_SPECIAL = 32,
	R_PLAYERONLY = 64
};

class LevelReachSpec
{
public:
	int32_t distance = 0;
	UNavigationPoint* startActor = nullptr;
	UNavigationPoint* endActor = nullptr;
	int32_t collisionRadius = 0;
	int32_t collisionHeight = 0;
	int32_t reachFlags = 0;
	int8_t bPruned = 0;
};

class ULevel : public ULevelBase
{
public:
	ULevel(NameString name, UClass* base, ObjectFlags flags);

	void SetOwner(ULevelInfo* owner);

	void Load(ObjectStream* stream) override;
	void Save(PackageStreamWriter* stream) override;

	void Tick(float elapsed, bool gamePaused);
	// MiSTer (2026-12-05): the actors their LifeSpan destroyed, with the time, freed a few seconds later
	static void FreeExpiredActors(float elapsed);   // once a frame, from Engine::Run
	// MiSTer (2026-12-07): sets every object reference to the victims to None before they are freed, as the original
	// engine does for destroyed actors; scans the levels' actors and the console, or every object (allObjects)
	static size_t ClearReferencesTo(const std::vector<GCObject*>& victims, bool allObjects);
	// shared by every level: a map reload must not leave a queue behind
	static std::vector<std::pair<UActor*, double>> ExpiredActors;
	static double ExpiredClock, LastExpiredFree;

	Array<LevelReachSpec> ReachSpecs;
	UModel* Model = nullptr;

	CollisionSystem Collision;
	LightSystem Light;
	std::map<std::string, std::string> TravelInfo;

private:
	void TickActor(float elapsed, UActor* actor);


	bool ticked = false;
};
