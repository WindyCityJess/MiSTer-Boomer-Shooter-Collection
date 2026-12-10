
#include "Precomp.h"
#include "Utils/FrameProfile.h"
#include "ULevel.h"
#include "Packages/Core/UClass.h"
#include "Packages/Engine/Actors/Info/ULevelInfo.h"
#include "Packages/Engine/Actors/Pawn/UPlayerPawn.h"
#include "Packages/Engine/Actors/NavigationPoint/UNavigationPoint.h"
#include "Packages/Engine/Resources/Level/UModel.h"
#include "Packages/Engine/Actors/Pawn/UPawn.h"
#include "Packages/Engine/UConsole.h"
#include "Packages/Core/Properties/UObjectProperty.h"
#include "Packages/Core/Properties/UStructProperty.h"
#include "Packages/Core/Properties/UArrayProperty.h"
#include "GC/GC.h"
#include "Engine.h"
#include "VM/ScriptCall.h"
#include <unordered_set>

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

// MiSTer (2026-12-07): before freed objects go, every reference to them in the objects that stay is set to None, as
// the original engine does when it purges destroyed actors. Without it an actor freed 3 s after its LifeSpan (or an
// object of an unloaded map) was still read through another actor's property: "Property offset out of bounds" in
// TickWalking (the player's zone), a segfault in LightSystem::InitVertexLight. Object properties, structs (a
// PointRegion's Zone) and dynamic arrays are walked; classes, functions and other fields are not scanned.
static UObject* clearLogOwner = nullptr; // SURREAL_FREELOG: the object being scanned, for the log

// MiSTer (2026-12-08): which properties can hold a reference, worked out once per class and struct. ClearObject
// asked dynamic_cast up to three times for every property of every actor (~600 actors, ~150 properties each) every
// time expired actors were freed: ~0.4 million casts every 2 s, and on the ARM a cast compares type names with
// strcmp. The same references are cleared; only the properties that cannot hold one are no longer looked at.
// The tables are made again after a map's objects are freed (classes of the map can go with it).
enum class RefKind : uint8_t { None, Object, Struct, Array };
static std::unordered_map<UProperty*, RefKind> RefKinds;
static std::unordered_map<UStruct*, std::vector<UProperty*>> RefProperties;

static const std::vector<UProperty*>& GetRefProperties(UStruct* s);

static RefKind GetRefKind(UProperty* prop)
{
	auto it = RefKinds.find(prop);
	if (it != RefKinds.end())
		return it->second;
	RefKind kind = RefKind::None;
	if (dynamic_cast<UObjectProperty*>(prop))
		kind = RefKind::Object;
	else if (auto sp = dynamic_cast<UStructProperty*>(prop))
		kind = (sp->Struct && !GetRefProperties(sp->Struct).empty()) ? RefKind::Struct : RefKind::None;
	else if (auto ap = dynamic_cast<UArrayProperty*>(prop))
		kind = (ap->Inner && GetRefKind(ap->Inner) != RefKind::None) ? RefKind::Array : RefKind::None;
	RefKinds[prop] = kind;
	return kind;
}

static const std::vector<UProperty*>& GetRefProperties(UStruct* s)
{
	auto it = RefProperties.find(s);
	if (it != RefProperties.end())
		return it->second;
	std::vector<UProperty*> list;
	for (UProperty* prop : s->Properties)
	{
		if (GetRefKind(prop) != RefKind::None)
			list.push_back(prop);
	}
	return RefProperties[s] = std::move(list);
}

static void ClearElement(UProperty* prop, void* data, const std::unordered_set<UObject*>& victims, size_t& cleared)
{
	if (!data)
		return;
	switch (GetRefKind(prop))
	{
	case RefKind::None:
		break;
	case RefKind::Object:
	{
		UObject*& ref = *static_cast<UObject**>(data);
		if (ref && victims.count(ref))
		{
			if (clearLogOwner)
				fprintf(stderr, "free:   %s.%s -> %s (%s) cleared\n", clearLogOwner->Name.ToString().c_str(), prop->Name.ToString().c_str(), ref->Name.ToString().c_str(), UObject::GetUClassName(ref).ToString().c_str());
			ref = nullptr;
			cleared++;
		}
		break;
	}
	case RefKind::Struct:
	{
		auto sp = static_cast<UStructProperty*>(prop);
		for (UProperty* member : GetRefProperties(sp->Struct))
		{
			void* m = static_cast<uint8_t*>(data) + member->DataOffset.DataOffset;
			for (int i = 0; i < member->ArrayDimension; i++)
				ClearElement(member, member->GetElement(m, i), victims, cleared);
		}
		break;
	}
	case RefKind::Array:
	{
		auto ap = static_cast<UArrayProperty*>(prop);
		ScriptArray* array = static_cast<ScriptArray*>(data);
		size_t count = array->GetSize();
		for (size_t i = 0; i < count; i++)
			ClearElement(ap->Inner, array->GetItem(i), victims, cleared);
		break;
	}
	}
}

static void ClearObject(UObject* obj, const std::unordered_set<UObject*>& victims, size_t& cleared)
{
	if (!obj || !obj->Class || victims.count(obj) || dynamic_cast<UField*>(obj))
		return;
	static int log = -1;
	if (log < 0) log = getenv("SURREAL_FREELOG") ? 1 : 0;
	clearLogOwner = log ? obj : nullptr;
	for (UProperty* prop : GetRefProperties(obj->Class))
	{
		if (prop->DataOffset.DataOffset + prop->ArraySize() > obj->PropertyData.Size)
			continue;
		void* data = obj->PropertyData.Ptr(prop);
		for (int i = 0; i < prop->ArrayDimension; i++)
			ClearElement(prop, prop->GetElement(data, i), victims, cleared);
	}
}

// an actor whose zone was cleared gets its level's zone (as at its spawn) until it moves
static void RestoreZone(UActor* actor)
{
	if (!actor || actor->bDeleteMe() || !actor->Level())
		return;
	if (!actor->Region().Zone)
		actor->Region().Zone = actor->Level();
	if (auto pawn = UObject::TryCast<UPawn>(actor))
	{
		if (!pawn->FootRegion().Zone) pawn->FootRegion().Zone = actor->Level();
		if (!pawn->HeadRegion().Zone) pawn->HeadRegion().Zone = actor->Level();
	}
}

size_t ULevel::ClearReferencesTo(const std::vector<GCObject*>& victims, bool allObjects)
{
	std::unordered_set<UObject*> set;
	for (GCObject* v : victims)
	{
		if (UObject* o = dynamic_cast<UObject*>(v))
			set.insert(o);
	}
	if (set.empty())
		return 0;

	size_t cleared = 0;
	ULevel* levels[2] = { engine->Level, engine->EntryLevel };
	if (allObjects)
	{
		RefKinds.clear();
		RefProperties.clear();
		for (GCAllocation* a = GC::AllAllocations(); a; a = a->allocklistNext)
			ClearObject(dynamic_cast<UObject*>(a->object()), set, cleared);
		RefKinds.clear();   // the map's classes and properties are freed next
		RefProperties.clear();
	}
	else
	{
		for (ULevel* level : levels)
		{
			if (level && !set.count(level))
			{
				for (UActor* actor : level->Actors)
					ClearObject(actor, set, cleared);
			}
		}
		ClearObject(engine->console, set, cleared);
	}
	for (ULevel* level : levels)
	{
		if (level && !set.count(level))
		{
			for (UActor* actor : level->Actors)
			{
				if (actor && !set.count(actor))
					RestoreZone(actor);
			}
		}
	}
	static int log = -1;
	if (log < 0) log = getenv("SURREAL_FREELOG") ? 1 : 0;
	if (log)
		fprintf(stderr, "free: %d objects, %d references to them cleared (%s)\n", (int)set.size(), (int)cleared, allObjects ? "map" : "expired actors");
	return cleared;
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
	ClearReferencesTo(victims, false);   // no actor may keep pointing at them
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
		// SURREAL_TICKSPIKE=<ms> (tests): the actors whose tick took longer, on stderr
		static double spike = getenv("SURREAL_TICKSPIKE") ? atof(getenv("SURREAL_TICKSPIKE")) / 1000.0 : 0.0;
		// SURREAL_TICKSPIKE_SWEEPS=<n> (tests, 2026-12-09): also the actors whose tick made <n> or more box
		// sweeps and traces (counted, so SURREAL_FIXEDSTEP runs print the same lines)
		static long long spikeSweeps = getenv("SURREAL_TICKSPIKE_SWEEPS") ? atoll(getenv("SURREAL_TICKSPIKE_SWEEPS")) : 0;
		for (size_t i = 0; i < Actors.size(); i++)
		{
			if (Actors[i])
			{
				SpikeProfile::On = spike > 0.0 || spikeSweeps > 0;
				if (SpikeProfile::On)
					SpikeProfile::Reset();
				double start = SpikeProfile::On ? FrameProfile::Now() : 0.0;
				unsigned long long traces = SpikeProfile::Traces;
				UActor* actor = Actors[i];
				TickActor(elapsed, actor);
				if ((spike > 0.0 && FrameProfile::Now() - start > spike) || (spikeSweeps > 0 && (long long)(SpikeProfile::Traces - traces) >= spikeSweeps))
				{
					fprintf(stderr, "tickspike: %.1f ms %s (%s) state %s:", (FrameProfile::Now() - start) * 1000.0, actor->Name.ToString().c_str(), actor->Class->Name.ToString().c_str(), actor->GetStateName().ToString().c_str());
					for (int k = 0; k < SpikeProfile::Count; k++)
					{
						if (SpikeProfile::Calls[k])
							fprintf(stderr, " %s %.1f (%d)", SpikeProfile::Names[k], SpikeProfile::Time[k] * 1000.0, SpikeProfile::Calls[k]);
					}
					fprintf(stderr, "\n");
				}
			}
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
