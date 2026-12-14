
#include "Precomp.h"
#include "RenderSubsystem.h"
#include "RenderDevice/RenderDevice.h"
#include "GameWindow.h"
#include "Packages/Engine/USurrealClient.h"
#include "Packages/Engine/UConsole.h"
#include "Packages/Engine/UViewport.h"
#include "Packages/Engine/Actors/Pawn/UPlayerPawn.h"
#include "Packages/Engine/Resources/UPalette.h"
#include "Packages/Engine/Resources/Level/UModel.h"
#include "Packages/Engine/Resources/Level/UPolys.h"
#include "VM/ScriptCall.h"
#include "Engine.h"
#include "Utils/FrameProfile.h"
#include "Packages/Engine/Actors/Info/ULevelInfo.h"
#include "Packages/Engine/Actors/Pawn/UPawn.h"
#include "Packages/Engine/Resources/Mesh/UMesh.h"
#include "Packages/Core/UClass.h"
#include "Packages/Engine/Actors/Info/UGameInfo.h"
#include "Packages/Engine/Actors/Info/UPlayerReplicationInfo.h"
#include "Packages/Engine/Actors/Inventory/UInventory.h"
#include "Package/PackageManager.h"
#include <cstdio>
#include <cstdlib>
#ifdef SURREAL_CALLGRIND
#include <valgrind/callgrind.h>
#endif

RenderSubsystem::RenderSubsystem(RenderDevice* renderdevice) : Device(renderdevice)
{
}

// Test hooks for the PC (no keyboard on the MiSTer's fake core):
// SURREAL_EXEC="<frame>:<command>|<frame>:<command>..." runs each command as
// if it were bound to a key, at that frame; SURREAL_PAWNLOG=<n> lists the
// level's pawns every n frames on stderr
static void RunTestHooks()
{
	static int frame = 0;
	static const char* exec = getenv("SURREAL_EXEC");
	static int pawnlog = getenv("SURREAL_PAWNLOG") ? atoi(getenv("SURREAL_PAWNLOG")) : 0;
	frame++;
#ifdef SURREAL_CALLGRIND
	// profiling build only: SURREAL_CG="<start frame>:<stop frame>" for valgrind --instr-atstart=no
	static const char* cg = getenv("SURREAL_CG");
	if (cg && frame == atoi(cg)) CALLGRIND_START_INSTRUMENTATION;
	if (cg && strchr(cg, ':') && frame == atoi(strchr(cg, ':') + 1)) { CALLGRIND_STOP_INSTRUMENTATION; CALLGRIND_DUMP_STATS; }
#endif
	if (exec)
	{
		std::string list = exec;
		size_t pos = 0;
		while (pos < list.size())
		{
			size_t end = list.find('|', pos);
			if (end == std::string::npos)
				end = list.size();
			std::string item = list.substr(pos, end - pos);
			size_t colon = item.find(':');
			if (colon != std::string::npos && atoi(item.c_str()) == frame)
			{
				std::string command = item.substr(colon + 1);
				fprintf(stderr, "exec %d: %s\n", frame, command.c_str());
				if (command.rfind("!game ", 0) == 0 && engine->LevelInfo && engine->LevelInfo->Game())
				{
					// "!game <property> <value>": a property of the level's GameInfo
					std::string rest = command.substr(6);
					size_t space = rest.find(' ');
					if (space != std::string::npos)
						engine->LevelInfo->Game()->SetPropertyFromString(NameString(rest.substr(0, space)), rest.substr(space + 1));
				}
				else if (command.rfind("!ladder ", 0) == 0)
				{
					// "!ladder <ladder class> <url>" (2026-12-13): what UT's ladder window does on Fight - the
					// player's LadderInventory gets CurrentLadder, then a travel that keeps the items. Tests
					// that a class<> travel property arrives (ObjectTravelInfo) without the menus.
					std::string rest = command.substr(8);
					size_t space = rest.find(' ');
					UPlayerPawn* player = engine->viewport ? engine->viewport->Actor() : nullptr;
					UClass* ladder = space != std::string::npos ? engine->packages->FindClass(rest.substr(0, space)) : nullptr;
					UInventory* item = player ? player->Inventory() : nullptr;
					while (item && item->Class->Name != "LadderInventory")
						item = item->Inventory();
					static bool traveled = false;
					if (!item && player && !traveled)
					{
						// what NewGameInterimObject does after New Game: a LadderInventory in the player's chain
						if (UClass* cls = engine->packages->FindClass("Botpack.LadderInventory"))
						{
							item = UObject::TryCast<UInventory>(player->Spawn(cls, player, NameString(), {}, {}));
							if (item)
							{
								item->Inventory() = player->Inventory();
								player->Inventory() = item;
							}
						}
					}
					// list it at several frames: the first that finds the item travels
					fprintf(stderr, "ladder test: player %d ladder class %d LadderInventory %d%s\n", player != nullptr, ladder != nullptr, item != nullptr, traveled ? " (traveled before)" : "");
					if (item && ladder && !traveled)
					{
						traveled = true;
						*static_cast<UObject**>(item->GetProperty(NameString("CurrentLadder"))) = ladder;
						engine->ClientTravel(rest.substr(space + 1), ETravelType::TRAVEL_Absolute, true);
					}
				}
				else if (command.rfind("!con ", 0) == 0)
				{
					// "!con <command>": an engine console command ("!con exit")
					uint32_t foundBits = 0;
					BitfieldBool found = { &foundBits, 1 };
					engine->ConsoleCommand(nullptr, command.substr(5), found);
				}
				else
				{
					engine->InputCommand(command, IK_None, 0);
				}
			}
			pos = end + 1;
		}
	}
	if (pawnlog > 0 && frame % pawnlog == 0 && engine->LevelInfo)
	{
		vec3 cam = engine->CameraActor ? engine->CameraActor->Location() : vec3(0.0f);
		fprintf(stderr, "pawns at frame %d (camera %.0f %.0f %.0f):\n", frame, cam.x, cam.y, cam.z);
		for (UPawn* p = engine->LevelInfo->PawnList(); p; p = p->nextPawn())
		{
			vec3 l = p->Location();
			fprintf(stderr, "  %s %s state %s health %d at %.0f %.0f %.0f hidden %d drawtype %d mesh %s movetarget %s charging %d toward %d/%d\n",
				p->Class->Name.ToString().c_str(), p->Name.ToString().c_str(), p->GetStateName().ToString().c_str(), p->Health(),
				l.x, l.y, l.z, (int)(bool)p->bHidden(), (int)p->DrawType(), p->Mesh() ? p->Mesh()->Name.ToString().c_str() : "none",
				p->MoveTarget() ? p->MoveTarget()->Name.ToString().c_str() : "none", p->TestChargingTicks, p->TestTowardCalls, p->TestTowardNone);
		}
		// MiSTer (2026-12-08): a checksum of every actor's place, rotation, velocity and state,
		// so two runs (SURREAL_SEED, SURREAL_FIXEDSTEP) can be compared exactly
		uint64_t sum = 1469598103934665603ULL;
		int count = 0;
		auto mix = [&](const void* data, size_t size) { for (size_t i = 0; i < size; i++) { sum ^= ((const uint8_t*)data)[i]; sum *= 1099511628211ULL; } };
		for (UActor* a : engine->Level->Actors)
		{
			if (!a || a->bDeleteMe())
				continue;
			vec3 loc = a->Location(), vel = a->Velocity();
			Rotator rot = a->Rotation();
			int state = a->GetStateName().GetCompareIndex();
			mix(&loc, sizeof(loc)); mix(&vel, sizeof(vel)); mix(&rot, sizeof(rot)); mix(&state, sizeof(state));
			count++;
			static bool all = getenv("SURREAL_PAWNLOG_ALL") != nullptr;
			if (all)
				fprintf(stderr, "    %s %s %a %a %a v %a %a %a r %d %d %d\n", a->Name.ToString().c_str(), a->GetStateName().ToString().c_str(), loc.x, loc.y, loc.z, vel.x, vel.y, vel.z, rot.Pitch, rot.Yaw, rot.Roll);
		}
		fprintf(stderr, "  actors %d checksum %016llx\n", count, (unsigned long long)sum);
		// the score of each player and bot, and how many pickups are taken (waiting to come back)
		{
			static const NameString sleepingName("Sleeping");
			int taken = 0;
			for (UActor* a : engine->Level->Actors)
			{
				if (a && !a->bDeleteMe() && a->GetStateName() == sleepingName)
					taken++;
			}
			fprintf(stderr, "  score:");
			for (UPawn* p = engine->LevelInfo->PawnList(); p; p = p->nextPawn())
			{
				UObject* pri = p->PlayerReplicationInfo();
				std::string score, deaths;
				try { score = pri ? pri->GetPropertyAsString(NameString("Score")) : "?"; deaths = pri ? pri->GetPropertyAsString(NameString("Deaths")) : "?"; } catch (...) { score = deaths = "?"; }
				fprintf(stderr, " %s %s/%s", p->Name.ToString().c_str(), score.c_str(), deaths.c_str());
			}
			fprintf(stderr, " pickups taken %d traces %llu\n", taken, SpikeProfile::Traces);
		}
		// SURREAL_GAMEPROPS="<property>,<property>...": those of the level's GameInfo too
		static const char* props = getenv("SURREAL_GAMEPROPS");
		UObject* game = engine->LevelInfo->Game();
		if (props && game)
		{
			fprintf(stderr, "  %s state %s:", game->Class->Name.ToString().c_str(), game->GetStateName().ToString().c_str());
			std::string list = props;
			size_t pos = 0;
			while (pos < list.size())
			{
				size_t end = list.find(',', pos);
				if (end == std::string::npos)
					end = list.size();
				std::string name = list.substr(pos, end - pos);
				std::string value;
				try { value = game->GetPropertyAsString(NameString(name)); } catch (...) { value = "?"; }
				fprintf(stderr, " %s=%s", name.c_str(), value.c_str());
				pos = end + 1;
			}
			fprintf(stderr, "\n");
		}
	}
}

void RenderSubsystem::DrawGame(float levelTimeElapsed)
{
	RunTestHooks();
	LevelTimeElapsed = levelTimeElapsed;
	AutoUV += levelTimeElapsed * 64.0f;
	engine->Level->Light.Tick(levelTimeElapsed);

	Stats.Frames = 0;
	Stats.Surfaces = 0;
	Stats.Actors = 0;
	Stats.LightmapsUpdated = 0;

	vec3 flashScale = 0.5f;
	vec3 flashFog = vec3(0.0f, 0.0f, 0.0f);

	UPlayerPawn* player = UObject::TryCast<UPlayerPawn>(engine->CameraActor);
	if (player)
	{
		flashScale = player->FlashScale();
		flashFog = player->FlashFog();
	}

	Device->Brightness = engine->client->Brightness;
	Device->Lock(vec4(flashScale, 1.0f), vec4(flashFog, 1.0f), vec4(0.0f), nullptr, nullptr);

	ResetCanvas();
	PreRender();

	if (engine->LaunchInfo.ue1Version <= 219 || engine->console->bNoDrawWorld() == false)
	{
		DrawScene();
		{
			FrameProfileScope profile(FrameProfile::Overlays);
			RenderOverlays();
		}
		if (engine->LaunchInfo.IsDeusEx())
			PostRenderFlash();
		Device->EndFlash();
	}

	{
		FrameProfileScope profile(FrameProfile::PostRender);
		PostRender();
	}

	Device->Unlock(true);
}

void RenderSubsystem::DrawEditorViewport()
{
	Device->Brightness = engine->client->Brightness;
	DrawScene();
}

void RenderSubsystem::DrawVideoFrame(TextureInfo* frame, TextureInfo* background)
{
	vec3 flashScale = 0.5f;
	vec3 flashFog = vec3(0.0f, 0.0f, 0.0f);
	Device->Brightness = 0.4f;// engine->client->Brightness;
	Device->Lock(vec4(flashScale, 1.0f), vec4(flashFog, 1.0f), vec4(0.0f), nullptr, nullptr);
	ResetCanvas();
	Device->SetSceneNode(&Canvas.Frame);

	float sizeX = (float)(int)(engine->viewport->ViewportWidth() / (float)Canvas.uiscale);
	float sizeY = (float)(int)(engine->viewport->ViewportHeight() / (float)Canvas.uiscale);

	Rectf clipBox = Rectf::xywh(0.0f, 0.0f, sizeX, sizeY);
	Rectf dest = clipBox;

	if (frame)
	{
		Rectf src = Rectf::xywh(0.0f, 0.0f, (float)frame->USize, (float)frame->VSize);
		DrawTile(*frame, dest, src, clipBox, 1.0f, vec4(1.0f), vec4(0.0f), PF_TwoSided);
	}

	if (background)
	{
		Rectf src = Rectf::xywh(0.0f, 0.0f, (float)background->USize, (float)background->VSize);
		DrawTile(*background, dest, src, clipBox, 1.0f, vec4(1.0f), vec4(0.0f), PF_TwoSided | PF_Highlighted);
	}

	Device->EndFlash();
	Device->Unlock(true);
}

void RenderSubsystem::UpdateTexture(UTexture* tex)
{
	if (tex && tex->FrameCounter != TextureFrameCounter)
	{
		tex->Update(LevelTimeElapsed);
		tex->FrameCounter = TextureFrameCounter;
	}
}

void RenderSubsystem::UpdateTextureInfo(TextureInfo& info, BspSurface& surface, UTexture* texture, float ZoneUPanSpeed, float ZoneVPanSpeed)
{
	UpdateTextureInfo(info, texture);

	info.Pan.x = -(float)surface.PanU;
	info.Pan.y = -(float)surface.PanV;
	if (surface.PolyFlags & PF_AutoUPan) info.Pan.x -= AutoUV * ZoneUPanSpeed;
	if (surface.PolyFlags & PF_AutoVPan) info.Pan.y -= AutoUV * ZoneVPanSpeed;
}

void RenderSubsystem::UpdateTextureInfo(TextureInfo& info, const Poly& poly, UTexture* texture, float ZoneUPanSpeed, float ZoneVPanSpeed)
{
	UpdateTextureInfo(info, texture);

	info.Pan.x = -(float)poly.PanU;
	info.Pan.y = -(float)poly.PanV;
	if (poly.PolyFlags & PF_AutoUPan) info.Pan.x -= AutoUV * ZoneUPanSpeed;
	if (poly.PolyFlags & PF_AutoVPan) info.Pan.y -= AutoUV * ZoneVPanSpeed;
}

void RenderSubsystem::UpdateTextureInfo(TextureInfo& info, UTexture* texture)
{
	info.Texture = texture;
	info.CacheID = (uint64_t)(ptrdiff_t)texture;

	if (!info.Texture)
		return;

	info.UScale = texture->DrawScale();
	info.VScale = texture->DrawScale();
	info.Format = texture->UsedFormat;
	info.Mips = texture->UsedMipmaps.data();
	info.NumMips = (int)texture->UsedMipmaps.size();
	info.USize = texture->USize();
	info.VSize = texture->VSize();
	if (texture->Palette())
		info.Palette = (TextureColor*)texture->Palette()->Colors.data();

	info.bRealtimeChanged = texture->TextureModified;
	if (texture->TextureModified)
		texture->TextureModified = false;
}

void RenderSubsystem::OnMapLoaded()
{
	Device->Flush(true);
	engine->Level->Light.OnMapLoaded();
}
