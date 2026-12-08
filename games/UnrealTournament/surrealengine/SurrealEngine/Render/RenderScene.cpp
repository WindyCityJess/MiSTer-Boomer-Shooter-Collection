
#include "Precomp.h"
#include "RenderSubsystem.h"
#include "RenderDevice/RenderDevice.h"
#include "GameWindow.h"
#include "VM/ScriptCall.h"
#include "Engine.h"
#include "VisibleFrame.h"
#include "Packages/Engine/Actors/Pawn/UPawn.h"
#include "Packages/Extension/Windows/UViewportWindow.h"
#include "Packages/Extension/Windows/TabGroup/URootWindow.h"
#ifdef MISTER_HYBRID
#include "RenderDevice/Software/SoftwareRenderDevice.h"
#include "Packages/Engine/UViewport.h"
#endif

void RenderSubsystem::DrawScene()
{
	if (!engine->Level)
		return;

	engine->Level->Light.BeginFrame();
	TextureFrameCounter++;

	// Make sure all actors are at the right location in the BSP
	for (UActor* actor : engine->Level->Actors)
	{
		if (actor)
			actor->UpdateBspInfo();
	}

	mat4 worldToView = Coords::ViewToRenderDev().ToMatrix() * Coords::Rotation(engine->CameraRotation).Inverse().ToMatrix() * Coords::Location(engine->CameraLocation).ToMatrix();

#ifdef MISTER_HYBRID
	// MiSTer (2026-12-08), tests: SURREAL_CLIPPIC=1 draws every frame's scene twice, with the visible set
	// without the covered cells of the BSP clipper (as before) and with them (BspClipper::AreCellsCovered),
	// and counts the pixels that differ; the second picture is shown
	static bool clipPic = getenv("SURREAL_CLIPPIC") != nullptr;
	SoftwareRenderDevice* sw = clipPic ? dynamic_cast<SoftwareRenderDevice*>(Device) : nullptr;
	if (sw)
	{
		static long frames = 0, framesDiffering = 0, pixels = 0, maxPixels = 0;
		std::vector<uint32_t> color = sw->TestColor();
		std::vector<float> depth = sw->TestDepth();
		BspClipper::NoCells = true;
		MainFrame.Process(engine->CameraLocation, worldToView, Coords::Rotation(engine->CameraRotation));
		MainFrame.Draw();
		std::vector<uint32_t> before = sw->TestColor();
		sw->TestColor() = color;
		sw->TestDepth() = depth;
		BspClipper::NoCells = false;
		MainFrame.Process(engine->CameraLocation, worldToView, Coords::Rotation(engine->CameraRotation));
		MainFrame.Draw();
		long n = 0;
		const std::vector<uint32_t>& after = sw->TestColor();
		for (size_t i = 0; i < after.size() && i < before.size(); i++)
			n += before[i] != after[i];
		frames++;
		pixels += n;
		maxPixels = std::max(maxPixels, n);
		if (n)
		{
			framesDiffering++;
			fprintf(stderr, "clippic: frame %ld: %ld pixels differ\n", frames, n);
			// SURREAL_CLIPPIC_DUMP=<prefix>: both pictures of the first 40 frames that differ, and a map
			static const char* dump = getenv("SURREAL_CLIPPIC_DUMP");
			if (dump && framesDiffering <= 40)
			{
				int w = engine->viewport->ViewportWidth(), h = (int)(after.size() / std::max(w, 1));
				for (int k = 0; k < 3; k++)
				{
					std::string name = std::string(dump) + std::to_string(frames) + (k == 0 ? "_old.ppm" : k == 1 ? "_new.ppm" : "_map.ppm");
					FILE* f = fopen(name.c_str(), "wb");
					if (!f) continue;
					fprintf(f, "P6\n%d %d\n255\n", w, h);
					for (int i = 0; i < w * h; i++)
					{
						uint32_t c = k == 0 ? before[i] : k == 1 ? after[i] : (before[i] != after[i] ? 0xffff0000 : (after[i] >> 2) & 0x3f3f3f);
						uint8_t rgb[3] = { (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c };
						fwrite(rgb, 1, 3, f);
					}
					fclose(f);
				}
			}
		}
		if (frames % 120 == 0)
			fprintf(stderr, "clippic: %ld frames, %ld differ, %ld pixels, at most %ld in a frame\n", frames, framesDiffering, pixels, maxPixels);
		MainFrame.DrawCoronas();
		return;
	}
#endif

	MainFrame.Process(engine->CameraLocation, worldToView, Coords::Rotation(engine->CameraRotation));
	MainFrame.Draw();
	MainFrame.DrawCoronas();
}

void RenderSubsystem::DrawViewport(UViewportWindow* viewport)
{
	if (!engine->Level)
		return;

	float x = 0.0f, y = 0.0f;
	engine->dxRootWindow->ConvertCoordinates(viewport, 0.0f, 0.0f, engine->dxRootWindow, x, y);
	engine->dxRootWindow->SetRenderViewport(x, y, viewport->Width(), viewport->Height());

	if (viewport->bClearZ())
		Device->ClearZ();

	bool originActorWasHidden = false;
	vec3 location;
	Rotator rotation(0,0,0);
	if (UActor* originActor = viewport->originActor())
	{
		originActorWasHidden = originActor->bHidden();
		originActor->bHidden() = true;
		location = originActor->Location() + viewport->relLocation();
		if (viewport->bUseEyeHeight())
		{
			if (auto pawn = UObject::TryCast<UPawn>(originActor))
				location.z += pawn->BaseEyeHeight();
		}
		rotation = originActor->Rotation();
	}
	else
	{
		location = viewport->Location() + viewport->relLocation();
		rotation = viewport->Rotation();
	}

	if (viewport->bUseViewRotation())
	{
		rotation = engine->CameraRotation;
	}
	else if (UActor* watchActor = viewport->watchActor())
	{
		vec3 lookAt = watchActor->Location();
		if (viewport->bWatchEyeHeight())
		{
			if (auto pawn = UObject::TryCast<UPawn>(watchActor))
				lookAt.z += pawn->BaseEyeHeight();
		}
		rotation = Rotator::FromVector(lookAt - location);
	}

	rotation += viewport->relRotation();

	mat4 worldToView = Coords::ViewToRenderDev().ToMatrix() * Coords::Rotation(rotation).Inverse().ToMatrix() * Coords::Location(location).ToMatrix();
	MainFrame.Process(location, worldToView, Coords::Rotation(rotation));
	MainFrame.Draw();
	MainFrame.DrawCoronas();

	Device->SetSceneNode(&Canvas.Frame);

	engine->dxRootWindow->ResetRenderViewport();

	if (UActor* originActor = viewport->originActor())
		originActor->bHidden() = originActorWasHidden;
}
