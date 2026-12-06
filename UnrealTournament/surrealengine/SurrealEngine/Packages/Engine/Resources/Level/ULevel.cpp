
#include "Precomp.h"
#include "ULevel.h"
#include "Packages/Core/UClass.h"
#include "Packages/Engine/Actors/Info/ULevelInfo.h"
#include "Packages/Engine/Actors/Pawn/UPlayerPawn.h"
#include "Packages/Engine/Actors/NavigationPoint/UNavigationPoint.h"
#include "Packages/Engine/Resources/Level/UModel.h"
#include "Engine.h"
#include "VM/ScriptCall.h"

ULevel::ULevel(NameString name, UClass* base, ObjectFlags flags) : ULevelBase(name, base, flags)
{
}

void ULevel::SetOwner(ULevelInfo* owner)
{
	Collision.SetLevel(owner, this);
	Light.SetLevel(this);
}

void ULevel::Load(ObjectStream* stream)
{
	ULevelBase::Load(stream);

	Model = stream->ReadObject<UModel>();

	if (Model)
		Model->LoadNow();

	int count = stream->ReadIndex();
	for (int i = 0; i < count; i++)
	{
		LevelReachSpec spec;
		spec.distance = stream->ReadInt32();
		spec.startActor = stream->ReadObject<UNavigationPoint>();
		spec.endActor = stream->ReadObject<UNavigationPoint>();
		spec.collisionRadius = stream->ReadInt32();
		spec.collisionHeight = stream->ReadInt32();
		spec.reachFlags = stream->ReadInt32();
		spec.bPruned = stream->ReadInt8();
		ReachSpecs.push_back(spec);
	}
}

void ULevel::Save(PackageStreamWriter* stream)
{
	ULevelBase::Save(stream);
	stream->WriteObject(Model);
	stream->WriteIndex((int)ReachSpecs.size());
	for (const LevelReachSpec& spec : ReachSpecs)
	{
		stream->WriteInt32(spec.distance);
		stream->WriteObject(spec.startActor);
		stream->WriteObject(spec.endActor);
		stream->WriteInt32(spec.collisionRadius);
		stream->WriteInt32(spec.collisionHeight);
		stream->WriteInt32(spec.reachFlags);
		stream->WriteInt8(spec.bPruned);
	}
}

void ULevel::TickActor(float elapsed, UActor* actor)
{
	if (!actor)
		return;

	// If we have an owner, tick it first
	if (!actor->bDeleteMe() && actor->Owner())
	{
		TickActor(elapsed, actor->Owner());
	}

	// Do we have an actor? is it deleted? did it already tick?
	if (actor->bDeleteMe() || actor->bTicked() == ticked)
		return;

	// Mark actor as ticked
	actor->bTicked() = ticked;

	// Tick the actor for this turn
	actor->Tick(elapsed);

	// Destroy the actor if its time
	if (actor->Role() >= ROLE_SimulatedProxy && actor->LifeSpan() != 0.0f)
	{
		actor->LifeSpan() = std::max(actor->LifeSpan() - elapsed, 0.0f);
		if (actor->LifeSpan() == 0.0f)
		{
			CallEvent(actor, EventName::Expired);
			actor->Destroy();
			if (actor->bDeleteMe())
				ExpiredActors.push_back({ actor, ExpiredClock });   // freed a few seconds later (FreeExpiredActors)
		}
	}
}

// MiSTer (2026-12-05): the actors destroyed by their LifeSpan are freed 3 seconds later, checked every 2 seconds.
// Nothing else frees a destroyed actor (the GC does not run), and effects such as UT_SpriteSmokePuff are spawned by
// the thousand. SURREAL_KEEP_EXPIRED=1 turns it off.
std::vector<std::pair<UActor*, double>> ULevel::ExpiredActors;
double ULevel::ExpiredClock = 0.0, ULevel::LastExpiredFree = 0.0;

void ULevel::FreeExpiredActors(float elapsed)
{
	static int keep = -1;
	if (keep < 0) { const char* e = getenv("SURREAL_KEEP_EXPIRED"); keep = (e && atoi(e)) ? 1 : 0; }
	ExpiredClock += elapsed;
	if (keep || ExpiredClock - LastExpiredFree < 2.0)
		return;
	LastExpiredFree = ExpiredClock;
	std::vector<GCObject*> victims;
	size_t n = 0;
	while (n < ExpiredActors.size() && ExpiredClock - ExpiredActors[n].second >= 3.0)
	{
		UActor* actor = ExpiredActors[n].first;
		if (actor->bDeleteMe())
		{
			victims.push_back(actor);
			UActor::RecycledNames()[actor->Class->Name].push_back(actor->Name);   // its name for the next spawn
		}
		n++;
	}
	ExpiredActors.erase(ExpiredActors.begin(), ExpiredActors.begin() + n);
	GC::FreeObjects(victims);
}

void ULevel::Tick(float elapsed, bool gamePaused)
{
	if (gamePaused)
	{
		for (size_t i = 0; i < Actors.size(); i++)
		{
			if (auto playerPawn = UObject::TryCast<UPlayerPawn>(Actors[i]))
				playerPawn->PausedInput(elapsed);
			else if (Actors[i] && Actors[i]->bAlwaysTick()) // Should this happen?
				TickActor(elapsed, Actors[i]);
		}
	}
	else if (engine->LevelInfo->bPlayersOnly())
	{
		for (size_t i = 0; i < Actors.size(); i++)
		{
			if (UObject::TryCast<UPlayerPawn>(Actors[i]) || Actors[i]->bAlwaysTick())
				TickActor(elapsed, Actors[i]);
		}
	}
	else
	{
		for (size_t i = 0; i < Actors.size(); i++)
		{
			if (Actors[i])
				TickActor(elapsed, Actors[i]);
		}
	}

	Array<UActor*> newActorList;
	newActorList.reserve(Actors.size());
	for (UActor* actor : Actors)
	{
		if (actor)
		{
			actor->Index = (int)newActorList.size();
			newActorList.push_back(actor);
		}
	}
	Actors.swap(newActorList);

	ticked = !ticked;
}
