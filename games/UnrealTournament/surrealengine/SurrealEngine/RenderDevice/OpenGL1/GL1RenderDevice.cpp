
#include "Precomp.h"
#include "GL1RenderDevice.h"
#include "Utils/FrameProfile.h"
#include "Packages/Engine/Resources/Level/ULevel.h"
#include "Packages/Engine/Resources/Level/UModel.h"
#include "Packages/Engine/Resources/Textures/UTexture.h"
#include <surrealwidgets/core/widget.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>

namespace
{
	const float NearZ = 1.0f; // as the software device and the GPU devices

	double Now()
	{
		return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
	}

	int EnvInt(const char* name, int def)
	{
		const char* v = getenv(name);
		return v && *v ? atoi(v) : def;
	}

	inline uint8_t ToByte(float v)
	{
		return (uint8_t)((v > 0.0f ? (v < 1.0f ? v : 1.0f) : 0.0f) * 255.0f + 0.5f);
	}

	// texture unit 0's and 1's combiner settings
	enum UnitEnv { EnvModulate, EnvModulateX2, EnvReplace, EnvLightmap };
}

// Time spent in the device's calls (SURREAL_PROF)
struct GL1ProfScope
{
	double* total;
	double start;
	GL1ProfScope(bool on, double* t) : total(on ? t : nullptr), start(on ? Now() : 0.0) {}
	~GL1ProfScope() { if (total) *total += Now() - start; }
};
#define GL1_PROF GL1ProfScope profScope(Prof.every > 0, &Prof.deviceTime)

bool GL1RenderDevice::Wanted()
{
	const char* r = getenv("SURREAL_RENDER");
	return !(r && strcmp(r, "software") == 0);
}

void GL1RenderDevice::PrepareWindow()
{
	SDL_GL_ResetAttributes();
	SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
	SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
	SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
}

GL1RenderDevice::GL1RenderDevice(Widget* viewport)
{
	Viewport = viewport;
	UseBuckets = EnvInt("SURREAL_GL1_BATCH", 1) != 0;
	UseFog = EnvInt("SURREAL_GL1_FOG", 1) != 0;
	UseDepthSegments = EnvInt("SURREAL_GL1_ZCLEAR", 0) == 0;
	Vsync = EnvInt("SURREAL_GL1_VSYNC", 1);
	Textures.UseMipmaps = EnvInt("SURREAL_GL1_MIPMAPS", 1) != 0;
	Textures.UseAtlas = EnvInt("SURREAL_GL1_ATLAS", 1) != 0;
	const char* filter = getenv("SURREAL_GL1_FILTER");
	Textures.Nearest = filter && strcmp(filter, "nearest") == 0;
	Textures.BeforeAtlasReset = [this]() { FlushAll(); };
	Prof.every = EnvInt("SURREAL_PROF", 0);
	if (Prof.every > 0)
		FrameProfile::On = true;
	// The GL context is made at the first draw: by then the window has its size
}

GL1RenderDevice::~GL1RenderDevice()
{
	ReleaseContext();
}

bool GL1RenderDevice::EnsureContext()
{
	if (Context)
		return true;
	if (ContextFailed)
		return false;
	ContextFailed = true;

	// the game's window (SurrealWidgets made it with SDL_WINDOW_OPENGL)
	for (Uint32 id = 1; id < 256 && !Window; id++)
	{
		SDL_Window* w = SDL_GetWindowFromID(id);
		if (w && (SDL_GetWindowFlags(w) & SDL_WINDOW_OPENGL))
			Window = w;
	}
	if (!Window)
		throw std::runtime_error("GL1 render device: no OpenGL window");

	Context = SDL_GL_CreateContext(Window);
	if (!Context)
		throw std::runtime_error(std::string("GL1 render device: no OpenGL context: ") + SDL_GetError());
	SDL_GL_MakeCurrent(Window, Context);
	if (!Procs.Load())
		throw std::runtime_error("GL1 render device: the OpenGL driver has no multitexture");
	SDL_GL_SetSwapInterval(Vsync);

	fprintf(stderr, "GL1 render device: %s, %s (%s)\n", (const char*)glGetString(GL_VERSION), (const char*)glGetString(GL_RENDERER), (const char*)glGetString(GL_VENDOR));

	Textures.Init();

	glDisable(GL_LIGHTING);
	glDisable(GL_CULL_FACE);
	glDisable(GL_DITHER);
	glShadeModel(GL_SMOOTH);
	glEnable(GL_DEPTH_TEST);
	glEnable(GL_SCISSOR_TEST);
	glAlphaFunc(GL_GEQUAL, 0.5f); // the software device's alpha >= 128
	glPixelStorei(GL_PACK_ALIGNMENT, 4);
	glEnableClientState(GL_VERTEX_ARRAY);
	glEnableClientState(GL_COLOR_ARRAY);
	Procs.ClientActiveTexture(GL_TEXTURE0);
	glEnableClientState(GL_TEXTURE_COORD_ARRAY);
	State = GLState();

	ContextFailed = false;
	return true;
}

void GL1RenderDevice::ReleaseContext()
{
	if (!Context)
		return;
	SDL_GL_MakeCurrent(Window, Context);
	Textures.Clear();
	SDL_GL_DeleteContext(Context);
	Context = nullptr;
}

/////////////////////////////////////////////////////////////////////////////
// Batches

GL1RenderDevice::Batch& GL1RenderDevice::BucketSet::Get(const DrawKey& key)
{
	if (last < used && batches[last].key == key)
		return batches[last];
	auto it = lookup.find(key);
	if (it != lookup.end())
	{
		last = it->second;
		return batches[last];
	}
	if (used == batches.size())
		batches.emplace_back();
	Batch& b = batches[used];
	b.key = key;
	b.verts.clear();
	b.indices.clear();
	lookup.emplace(key, used);
	last = used;
	used++;
	return b;
}

void GL1RenderDevice::BucketSet::Reset()
{
	for (size_t i = 0; i < used; i++)
	{
		batches[i].verts.clear();
		batches[i].indices.clear();
	}
	used = 0;
	lookup.clear();
	last = (size_t)-1;
}

GL1RenderDevice::Vertex* GL1RenderDevice::Reserve(const DrawKey& key, Target target, int numVerts, int numIndices, uint16_t*& indices, uint16_t& base)
{
	if (!UseBuckets)
		target = TargetStream;

	Batch* batch;
	if (target == TargetStream)
	{
		// the order of the draws is kept: what waits in the buckets goes first
		if (BaseBuckets.used || FogBuckets.used)
			FlushBuckets();
		if (!Stream.indices.empty() && (!(Stream.key == key) || Stream.verts.size() + numVerts > 65535))
			IssueStream();
		Stream.key = key;
		batch = &Stream;
	}
	else
	{
		if (!Stream.indices.empty())
			IssueStream();
		BucketSet& set = target == TargetBase ? BaseBuckets : FogBuckets;
		batch = &set.Get(key);
		if (batch->verts.size() + numVerts > 65535)
		{
			FlushBuckets();
			batch = &set.Get(key);
		}
	}

	size_t v0 = batch->verts.size();
	size_t i0 = batch->indices.size();
	batch->verts.resize(v0 + numVerts);
	batch->indices.resize(i0 + numIndices);
	base = (uint16_t)v0;
	indices = batch->indices.data() + i0;
	return batch->verts.data() + v0;
}

void GL1RenderDevice::AddFan(const DrawKey& key, Target target, const Vertex* verts, int count)
{
	uint16_t* indices;
	uint16_t base;
	Vertex* dst = Reserve(key, target, count, (count - 2) * 3, indices, base);
	memcpy(dst, verts, sizeof(Vertex) * count);
	for (int i = 2; i < count; i++)
	{
		*(indices++) = base;
		*(indices++) = (uint16_t)(base + i - 1);
		*(indices++) = (uint16_t)(base + i);
	}
}

void GL1RenderDevice::IssueStream()
{
	if (!Stream.indices.empty())
		Issue(Stream);
	Stream.verts.clear();
	Stream.indices.clear();
}

void GL1RenderDevice::FlushBuckets()
{
	if (!BaseBuckets.used && !FogBuckets.used)
		return;
	// the surfaces first, then the fog passes over them (depth equal)
	for (size_t i = 0; i < BaseBuckets.used; i++)
		Issue(BaseBuckets.batches[i]);
	for (size_t i = 0; i < FogBuckets.used; i++)
		Issue(FogBuckets.batches[i]);
	BaseBuckets.Reset();
	FogBuckets.Reset();
	Prof.flushes++;
}

void GL1RenderDevice::FlushAll()
{
	IssueStream();
	FlushBuckets();
}

void GL1RenderDevice::Issue(Batch& batch)
{
	if (batch.indices.empty() || !Context)
		return;
	const DrawKey& key = batch.key;
	ApplyKey(key);

	const Vertex* v = batch.verts.data();
	glVertexPointer(3, GL_FLOAT, sizeof(Vertex), &v->x);
	glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Vertex), &v->color);
	glTexCoordPointer(2, GL_FLOAT, sizeof(Vertex), &v->s0);
	if (key.mode == ModeTexLM)
	{
		Procs.ClientActiveTexture(GL_TEXTURE1);
		if (State.texArray1 != 1)
		{
			glEnableClientState(GL_TEXTURE_COORD_ARRAY);
			State.texArray1 = 1;
		}
		glTexCoordPointer(2, GL_FLOAT, sizeof(Vertex), &v->s1);
		Procs.ClientActiveTexture(GL_TEXTURE0);
	}
	else if (State.texArray1 != 0)
	{
		Procs.ClientActiveTexture(GL_TEXTURE1);
		glDisableClientState(GL_TEXTURE_COORD_ARRAY);
		Procs.ClientActiveTexture(GL_TEXTURE0);
		State.texArray1 = 0;
	}

	bool lines = (key.flags & KeyLines) != 0;
	glDrawElements(lines ? GL_LINES : GL_TRIANGLES, (GLsizei)batch.indices.size(), GL_UNSIGNED_SHORT, batch.indices.data());

	Prof.draws++;
	Prof.verts += (long)batch.verts.size();
	if (!lines)
		Prof.tris += (long)batch.indices.size() / 3;
}

void GL1RenderDevice::SetUnitMode(int unit, int env)
{
	switch (env)
	{
	default:
	case EnvModulate:
		glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
		break;
	case EnvReplace:
		glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
		break;
	case EnvModulateX2:
		// texture x vertex color x 2 (the vertex color carries half the light)
		glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
		glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_RGB, GL_MODULATE);
		glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE0_RGB, GL_TEXTURE);
		glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_RGB, GL_SRC_COLOR);
		glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE1_RGB, GL_PRIMARY_COLOR);
		glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND1_RGB, GL_SRC_COLOR);
		glTexEnvi(GL_TEXTURE_ENV, GL_RGB_SCALE, 2);
		glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_ALPHA, GL_MODULATE);
		glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE0_ALPHA, GL_TEXTURE);
		glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_ALPHA, GL_SRC_ALPHA);
		glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE1_ALPHA, GL_PRIMARY_COLOR);
		glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND1_ALPHA, GL_SRC_ALPHA);
		glTexEnvi(GL_TEXTURE_ENV, GL_ALPHA_SCALE, 1);
		break;
	case EnvLightmap:
		// unit 1: what unit 0 made x the lightmap x 2, its alpha kept
		glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
		glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_RGB, GL_MODULATE);
		glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE0_RGB, GL_PREVIOUS);
		glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_RGB, GL_SRC_COLOR);
		glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE1_RGB, GL_TEXTURE);
		glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND1_RGB, GL_SRC_COLOR);
		glTexEnvi(GL_TEXTURE_ENV, GL_RGB_SCALE, 2);
		glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_ALPHA, GL_REPLACE);
		glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE0_ALPHA, GL_PREVIOUS);
		glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_ALPHA, GL_SRC_ALPHA);
		glTexEnvi(GL_TEXTURE_ENV, GL_ALPHA_SCALE, 1);
		break;
	}
}

void GL1RenderDevice::ApplyKey(const DrawKey& key)
{
	// the texture cache binds while it uploads: what is bound on unit 0 is unknown then
	static long lastBinds = -1;
	if (Textures.Binds != lastBinds)
	{
		State.tex[0] = 0xffffffff;
		State.tex[1] = 0xffffffff;
		lastBinds = Textures.Binds;
	}

	int space = (key.flags & KeyScreen) ? 1 : 0;
	if (State.space != space)
	{
		if (space)
			LoadScreenMatrices();
		else
			LoadSceneMatrices();
		State.space = space;
	}

	// texture units: unit 1 first, so that unit 0 is the active one afterwards
	{
		bool enable = key.mode == ModeTexLM;
		if (State.unitEnabled[1] != (int)enable || (enable && State.tex[1] != key.tex1) || (enable && State.unitMode[1] != EnvLightmap))
		{
			Procs.ActiveTexture(GL_TEXTURE1);
			if (State.unitEnabled[1] != (int)enable)
			{
				if (enable)
					glEnable(GL_TEXTURE_2D);
				else
					glDisable(GL_TEXTURE_2D);
				State.unitEnabled[1] = enable;
			}
			if (enable && State.tex[1] != key.tex1)
			{
				glBindTexture(GL_TEXTURE_2D, key.tex1);
				State.tex[1] = key.tex1;
			}
			if (enable && State.unitMode[1] != EnvLightmap)
			{
				SetUnitMode(1, EnvLightmap);
				State.unitMode[1] = EnvLightmap;
			}
			Procs.ActiveTexture(GL_TEXTURE0);
		}
	}
	{
		bool enable = key.mode != ModeColor;
		int env = key.mode == ModeTexX2 ? EnvModulateX2 : (key.mode == ModeReplace ? EnvReplace : EnvModulate);
		if (State.unitEnabled[0] != (int)enable)
		{
			if (enable)
				glEnable(GL_TEXTURE_2D);
			else
				glDisable(GL_TEXTURE_2D);
			State.unitEnabled[0] = enable;
		}
		if (enable && State.tex[0] != key.tex0)
		{
			glBindTexture(GL_TEXTURE_2D, key.tex0);
			State.tex[0] = key.tex0;
		}
		if (enable && State.unitMode[0] != env)
		{
			SetUnitMode(0, env);
			State.unitMode[0] = env;
		}
	}

	if (State.blend != (int)key.blend || (key.blend == BlendSubpixel && State.blendColor != key.blendColor))
	{
		switch (key.blend)
		{
		default:
		case BlendOpaque:
			glDisable(GL_BLEND);
			break;
		case BlendTranslucent:
			glEnable(GL_BLEND);
			glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_COLOR);
			break;
		case BlendModulated:
			glEnable(GL_BLEND);
			glBlendFunc(GL_DST_COLOR, GL_SRC_COLOR);
			break;
		case BlendHighlighted:
			glEnable(GL_BLEND);
			glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
			break;
		case BlendSubpixel:
			// each channel of the glyph is that subpixel's coverage: text color x coverage + dst x (1 - coverage)
			glEnable(GL_BLEND);
			if (Procs.BlendColor)
			{
				uint32_t c = key.blendColor;
				Procs.BlendColor((c & 255) / 255.0f, ((c >> 8) & 255) / 255.0f, ((c >> 16) & 255) / 255.0f, 1.0f);
				glBlendFunc(GL_CONSTANT_COLOR, GL_ONE_MINUS_SRC_COLOR);
			}
			else
			{
				glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_COLOR);
			}
			State.blendColor = key.blendColor;
			break;
		}
		State.blend = key.blend;
	}

	int alphaTest = (key.flags & KeyAlphaTest) ? 1 : 0;
	if (State.alphaTest != alphaTest)
	{
		if (alphaTest)
			glEnable(GL_ALPHA_TEST);
		else
			glDisable(GL_ALPHA_TEST);
		State.alphaTest = alphaTest;
	}
	if (State.depth != (int)key.depth)
	{
		glDepthFunc(key.depth == DepthEqual ? GL_EQUAL : (key.depth == DepthAlways ? GL_ALWAYS : GL_LEQUAL));
		State.depth = key.depth;
	}
	int depthWrite = (key.flags & KeyDepthWrite) ? 1 : 0;
	if (State.depthWrite != depthWrite)
	{
		glDepthMask(depthWrite ? GL_TRUE : GL_FALSE);
		State.depthWrite = depthWrite;
	}
}

/////////////////////////////////////////////////////////////////////////////
// Frame and scene

bool GL1RenderDevice::SceneState::operator==(const SceneState& o) const
{
	return memcmp(clip, o.clip, sizeof(clip)) == 0 && memcmp(proj, o.proj, sizeof(proj)) == 0 && memcmp(modelview, o.modelview, sizeof(modelview)) == 0;
}

void GL1RenderDevice::LoadSceneMatrices()
{
	glMatrixMode(GL_PROJECTION);
	glLoadMatrixf(Scene.proj);
	glMatrixMode(GL_MODELVIEW);
	glLoadMatrixf(Scene.modelview);
}

void GL1RenderDevice::LoadScreenMatrices()
{
	// window pixels, y down; z is already the depth in -1..1
	float m[16] = {};
	m[0] = 2.0f / (float)std::max(Width, 1);
	m[5] = -2.0f / (float)std::max(Height, 1);
	m[10] = 1.0f;
	m[12] = -1.0f;
	m[13] = 1.0f;
	m[15] = 1.0f;
	glMatrixMode(GL_PROJECTION);
	glLoadMatrixf(m);
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();
}

void GL1RenderDevice::ApplyDepthRange()
{
	// ClearZ() without clearing: each segment of the frame gets a depth range
	// nearer than all before it (0.5..1, then 0.25..0.5, ...), so what it draws
	// passes the depth test against everything drawn before, as after a clear.
	// A clear after drawing costs the Pinedra GPU about 2 ms (02-the-gpu.md)
	if (UseDepthSegments)
		glDepthRange(std::ldexp(1.0, -(DepthSegment + 1)), std::ldexp(1.0, -DepthSegment));
	else
		glDepthRange(0.0, 1.0);
}

float GL1RenderDevice::TileDepth(float Z) const
{
	// the scene projection's depth at view z (1 - 2 near / z), so that tiles
	// in the world (Z > 1) are depth tested as the software device does
	float z = Z > 0.0f ? Z : 1.0f;
	if (z < NearZ)
		z = NearZ;
	return std::max(1.0f - 2.0f * NearZ / z, -1.0f);
}

uint32_t GL1RenderDevice::PackColor(float r, float g, float b, float a)
{
	return (uint32_t)ToByte(r) | ((uint32_t)ToByte(g) << 8) | ((uint32_t)ToByte(b) << 16) | ((uint32_t)ToByte(a) << 24);
}

void GL1RenderDevice::Flush(bool AllowPrecache)
{
	if (!Context)
		return;
	FlushAll();
	Textures.Clear();
}

bool GL1RenderDevice::Exec(std::string Cmd, OutputDevice& Ar)
{
	return false;
}

void GL1RenderDevice::Lock(vec4 InFlashScale, vec4 InFlashFog, vec4 ScreenClear, uint8_t* HitData, int* HitSize)
{
	double now = Prof.every > 0 ? Now() : 0.0;
	if (Prof.every > 0)
	{
		if (Prof.lastUnlock > 0.0)
			Prof.outside += now - Prof.lastUnlock;
		Prof.frameStart = now;
	}
	GL1_PROF;

	FlashScale = InFlashScale;
	FlashFog = InFlashFog;
	if (HitSize)
		*HitSize = 0;
	if (!EnsureContext())
		return;

	if (Viewport)
	{
		Width = std::max(Viewport->GetNativePixelWidth(), 1);
		Height = std::max(Viewport->GetNativePixelHeight(), 1);
	}
	glViewport(0, 0, Width, Height);

	// the frame's first clear is free on the Pinedra GPU (its tiles start cleared)
	glDisable(GL_SCISSOR_TEST);
	glClearColor(ScreenClear.x, ScreenClear.y, ScreenClear.z, 1.0f);
	glDepthMask(GL_TRUE);
	State.depthWrite = 1;
	glClearDepth(1.0);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	glEnable(GL_SCISSOR_TEST);
	if (SceneValid)
		glScissor(Scene.clip[0], Height - Scene.clip[1] - Scene.clip[3], Scene.clip[2], Scene.clip[3]);
	else
		glScissor(0, 0, Width, Height);
	DepthSegment = 0;
	ApplyDepthRange();
	State.space = -1;
	IsLocked = true;
}

void GL1RenderDevice::Unlock(bool Blit)
{
	{
		GL1_PROF;
		if (Context)
		{
			FlushAll();
			if (Blit)
			{
				WriteShot();
				double t0 = Prof.every > 0 ? Now() : 0.0;
				SDL_GL_SwapWindow(Window);
				if (Prof.every > 0)
					Prof.swapTime += Now() - t0;
			}
		}
		IsLocked = false;
	}
	if (Prof.every > 0 && Blit)
	{
		Prof.lastUnlock = Now();
		if (++Prof.frames >= Prof.every)
			PrintStats();
	}
}

void GL1RenderDevice::PrintStats()
{
	double k = 1.0 / Prof.frames;
	double total = (Prof.lastUnlock - Prof.frameStart);
	(void)total;
	fprintf(stderr, "gl1: outside %.2f ms, device %.2f ms (swap %.2f) | draws %ld verts %ld tris %ld bucket flushes %ld | surfaces %ld mesh polys %ld tiles %ld fog passes %ld | uploads %ld (%ld texels) maps %ld (%ld texels) atlas resets %ld\n",
		Prof.outside * k * 1000.0, Prof.deviceTime * k * 1000.0, Prof.swapTime * k * 1000.0,
		(long)(Prof.draws * k), (long)(Prof.verts * k), (long)(Prof.tris * k), (long)(Prof.flushes * k),
		(long)(Prof.surfaces * k), (long)(Prof.meshPolys * k), (long)(Prof.tiles * k), (long)(Prof.fogPasses * k),
		Textures.Stats.Uploads, Textures.Stats.UploadTexels, Textures.Stats.AtlasUploads, Textures.Stats.AtlasTexels, Textures.Stats.AtlasResets);
	const char* const* names = FrameProfile::Names; // tick and expired since 2026-12-08
	fprintf(stderr, "gl1:   engine parts (meshes and overlays include their draw calls):");
	for (int i = 0; i < FrameProfile::Count; i++)
	{
		fprintf(stderr, " %s %.2f (%ld) [%.1f]", names[i], FrameProfile::Time[i] * k * 1000.0, (long)(FrameProfile::Calls[i] * k), FrameProfile::Max[i] * 1000.0);
		FrameProfile::Max[i] = 0.0;
		FrameProfile::Time[i] = 0.0;
		FrameProfile::Calls[i] = 0;
	}
	fprintf(stderr, "\n");
	int every = Prof.every;
	Prof = Stats();
	Prof.every = every;
	Prof.lastUnlock = Now();
	Textures.Stats = GL1TextureStats();
}

// SURREAL_SHOT=<prefix>: every SURREAL_SHOT_EVERY'th frame (300) as <prefix><n>.ppm, as the software device
void GL1RenderDevice::WriteShot()
{
	static const char* prefix = getenv("SURREAL_SHOT");
	static int every = getenv("SURREAL_SHOT_EVERY") ? std::max(atoi(getenv("SURREAL_SHOT_EVERY")), 1) : 300;
	static int frame = 0, shot = 0;
	if (!prefix || ++frame % every != 0)
		return;
	std::vector<uint8_t> pixels((size_t)Width * Height * 4);
	glReadPixels(0, 0, Width, Height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
	std::string name = std::string(prefix) + std::to_string(++shot) + ".ppm";
	FILE* f = fopen(name.c_str(), "wb");
	if (!f)
		return;
	fprintf(f, "P6\n%d %d\n255\n", Width, Height);
	std::vector<uint8_t> row((size_t)Width * 3);
	for (int y = Height - 1; y >= 0; y--)
	{
		const uint8_t* src = pixels.data() + (size_t)y * Width * 4;
		for (int x = 0; x < Width; x++)
		{
			row[x * 3] = src[x * 4];
			row[x * 3 + 1] = src[x * 4 + 1];
			row[x * 3 + 2] = src[x * 4 + 2];
		}
		fwrite(row.data(), 1, row.size(), f);
	}
	fclose(f);
}

void GL1RenderDevice::SetSceneNode(SceneNode* Frame)
{
	GL1_PROF;
	CurrentFrame = Frame;
	if (!Frame)
		return;

	int w = Width, h = Height;
	if (Viewport)
	{
		w = std::max(Viewport->GetNativePixelWidth(), 1);
		h = std::max(Viewport->GetNativePixelHeight(), 1);
	}

	SceneState s;
	s.clip[0] = std::max(Frame->XB, 0);
	s.clip[1] = std::max(Frame->YB, 0);
	s.clip[2] = std::max(std::min(Frame->XB + Frame->X, w) - s.clip[0], 0);
	s.clip[3] = std::max(std::min(Frame->YB + Frame->Y, h) - s.clip[1], 0);

	// view space (x right, y down, z forward) to clip space, the software
	// device's projection: x = CenterX + x / z * Scale. Infinite far plane, the
	// near plane at z = 1 (clip z = z - 2)
	float RProjZ = (float)std::tan(radians(Frame->FovAngle) * 0.5);
	float scale = Frame->FX / (2.0f * RProjZ);
	float centerX = (float)Frame->XB + Frame->FX2;
	float centerY = (float)Frame->YB + Frame->FY2;
	s.proj[0] = 2.0f * scale / (float)w;
	s.proj[8] = 2.0f * centerX / (float)w - 1.0f;
	s.proj[5] = -2.0f * scale / (float)h;
#ifdef MISTER_HYBRID
	{
		// "16:9 Wide" (ut_wide.py): the frame's frustum is 3/4 as tall for its width (VisibleFrame), so y fills the picture
		extern bool g_MisterWide;
		if (g_MisterWide) s.proj[5] *= 4.0f / 3.0f;
	}
#endif
	s.proj[9] = 1.0f - 2.0f * centerY / (float)h;
	s.proj[10] = 1.0f;
	s.proj[14] = -2.0f * NearZ;
	s.proj[11] = 1.0f;
	mat4 objectToView = Frame->WorldToView * Frame->ObjectToWorld;
	memcpy(s.modelview, objectToView.matrix, sizeof(s.modelview));

	if (SceneValid && s == Scene)
		return;

	FlushAll();
	Scene = s;
	SceneValid = true;
	if (Context && IsLocked)
	{
		glScissor(Scene.clip[0], Height - Scene.clip[1] - Scene.clip[3], Scene.clip[2], Scene.clip[3]);
		State.space = -1;
	}
}

void GL1RenderDevice::ClearZ()
{
	GL1_PROF;
	if (!Context)
		return;
	FlushAll();
	if (UseDepthSegments && DepthSegment < 6)
	{
		DepthSegment++;
	}
	else
	{
		glDisable(GL_SCISSOR_TEST);
		glDepthMask(GL_TRUE);
		State.depthWrite = 1;
		glClear(GL_DEPTH_BUFFER_BIT);
		glEnable(GL_SCISSOR_TEST);
		DepthSegment = 0;
	}
	ApplyDepthRange();
}

/////////////////////////////////////////////////////////////////////////////
// Draw calls

void GL1RenderDevice::SetBlendState(DrawKey& key, uint32_t PolyFlags) const
{
	if (PolyFlags & PF_Translucent)
		key.blend = BlendTranslucent;
	else if (PolyFlags & PF_Modulated)
		key.blend = BlendModulated;
	else if (PolyFlags & PF_Highlighted)
		key.blend = BlendHighlighted;
	else
		key.blend = BlendOpaque;
	key.depth = DepthLequal;
	key.flags = 0;
	if (PolyFlags & PF_Occlude)
		key.flags |= KeyDepthWrite;
	if (PolyFlags & PF_Masked)
		key.flags |= KeyAlphaTest;
}

void GL1RenderDevice::DrawComplexSurface(SurfaceInfo& Surface, SurfaceFacet& Facet)
{
	GL1_PROF;
	uint32_t PolyFlags = ApplyPrecedenceRules(Surface.PolyFlags);
	if ((PolyFlags & PF_Invisible) || !CurrentFrame || !Facet.Vertices || Facet.VertexCount < 3 || !EnsureContext())
		return;
	Prof.surfaces++;

	DrawKey key;
	SetBlendState(key, PolyFlags);
	bool opaque = key.blend == BlendOpaque;

	const GL1Texture* tex = Textures.Get(Surface.Texture, !!(PolyFlags & PF_Masked), !!(PolyFlags & PF_NoSmooth));
	if (!tex)
		tex = Textures.White();
	GL1AtlasRef lm, fog;
	bool hasLM = Surface.LightMap && Textures.GetAtlas(GL1TextureCache::Lightmaps, Surface.LightMap, lm);
	// fog maps over opaque surfaces (a second pass, depth equal); the software
	// device also fogs translucent ones, before their blend
	bool hasFog = UseFog && opaque && Surface.FogMap && Textures.GetAtlas(GL1TextureCache::Fogmaps, Surface.FogMap, fog);

	key.mode = hasLM ? ModeTexLM : ModeTex;
	key.tex0 = tex->Name;
	key.tex1 = hasLM ? lm.Name : 0;

	const Coords& map = Facet.MapCoords;
	float UDot = dot(map.XAxis, map.Origin);
	float VDot = dot(map.YAxis, map.Origin);

	float UPan = UDot, VPan = VDot;
	float UMult = 1.0f / (float)tex->Width, VMult = 1.0f / (float)tex->Height;
	if (Surface.Texture)
	{
		UPan += Surface.Texture->Pan.x;
		VPan += Surface.Texture->Pan.y;
		UMult /= Surface.Texture->UScale;
		VMult /= Surface.Texture->VScale;
	}
	float LMUPan = 0.0f, LMVPan = 0.0f, LMUScale = 0.0f, LMVScale = 0.0f;
	if (hasLM)
	{
		LMUPan = UDot + Surface.LightMap->Pan.x - 0.5f * Surface.LightMap->UScale;
		LMVPan = VDot + Surface.LightMap->Pan.y - 0.5f * Surface.LightMap->VScale;
		LMUScale = 1.0f / Surface.LightMap->UScale;
		LMVScale = 1.0f / Surface.LightMap->VScale;
	}

	int count = (int)Facet.VertexCount;
	FanScratch.resize(count);
	for (int i = 0; i < count; i++)
	{
		const vec3& point = Facet.Vertices[i];
		float u = dot(map.XAxis, point);
		float v = dot(map.YAxis, point);
		Vertex& o = FanScratch[i];
		o.x = point.x;
		o.y = point.y;
		o.z = point.z;
		o.color = 0xffffffff;
		o.s0 = (u - UPan) * UMult;
		o.t0 = (v - VPan) * VMult;
		// the map's texels, centers at half-integers, into the atlas page
		o.s1 = (lm.OriginU + (u - LMUPan) * LMUScale) * lm.ScaleU;
		o.t1 = (lm.OriginV + (v - LMVPan) * LMVScale) * lm.ScaleV;
	}
	AddFan(key, opaque ? TargetBase : TargetStream, FanScratch.data(), count);

	if (hasFog)
	{
		// fog = fog.rgb + color x (1 - fog.a): the fog map is premultiplied
		float FogUPan = UDot + Surface.FogMap->Pan.x - 0.5f * Surface.FogMap->UScale;
		float FogVPan = VDot + Surface.FogMap->Pan.y - 0.5f * Surface.FogMap->VScale;
		float FogUScale = 1.0f / Surface.FogMap->UScale;
		float FogVScale = 1.0f / Surface.FogMap->VScale;
		for (int i = 0; i < count; i++)
		{
			const vec3& point = Facet.Vertices[i];
			float u = dot(map.XAxis, point);
			float v = dot(map.YAxis, point);
			Vertex& o = FanScratch[i];
			o.s0 = (fog.OriginU + (u - FogUPan) * FogUScale) * fog.ScaleU;
			o.t0 = (fog.OriginV + (v - FogVPan) * FogVScale) * fog.ScaleV;
		}
		DrawKey fogKey;
		fogKey.mode = ModeReplace;
		fogKey.blend = BlendHighlighted;
		fogKey.depth = DepthEqual;
		fogKey.flags = 0;
		fogKey.tex0 = fog.Name;
		AddFan(fogKey, TargetFog, FanScratch.data(), count);
		Prof.fogPasses++;
	}
}

void GL1RenderDevice::DrawGouraudPolygon(TextureInfo& Info, const GouraudVertex* Pts, int NumPts, uint32_t PolyFlags)
{
	GL1_PROF;
	if (NumPts < 3 || !CurrentFrame || !EnsureContext())
		return;
	PolyFlags = ApplyPrecedenceRules(PolyFlags);
	if (PolyFlags & PF_Invisible)
		return;
	Prof.meshPolys++;

	DrawKey key;
	SetBlendState(key, PolyFlags);
	bool opaque = key.blend == BlendOpaque;
	const GL1Texture* tex = Textures.Get(&Info, !!(PolyFlags & PF_Masked), !!(PolyFlags & PF_NoSmooth));
	if (!tex)
		tex = Textures.White();
	key.mode = ModeTexX2;
	key.tex0 = tex->Name;

	bool modulated = !!(PolyFlags & PF_Modulated);
	bool vertexFog = UseFog && (PolyFlags & (PF_RenderFog | PF_Translucent | PF_Modulated)) == PF_RenderFog;
	float UMult = 1.0f / (Info.UScale * (float)tex->Width);
	float VMult = 1.0f / (Info.VScale * (float)tex->Height);

	FanScratch.resize(NumPts);
	for (int i = 0; i < NumPts; i++)
	{
		const GouraudVertex& P = Pts[i];
		Vertex& o = FanScratch[i];
		o.x = P.Point.x;
		o.y = P.Point.y;
		o.z = P.Point.z;
		// half the light (0..4 in the software device; up to 2 here, as UE1's GL renderer)
		o.color = modulated ? PackColor(0.5f, 0.5f, 0.5f, 1.0f) : PackColor(P.Light.x * 0.5f, P.Light.y * 0.5f, P.Light.z * 0.5f, 1.0f);
		o.s0 = P.UV.x * UMult;
		o.t0 = P.UV.y * VMult;
		o.s1 = 0.0f;
		o.t1 = 0.0f;
	}
	AddFan(key, opaque ? TargetBase : TargetStream, FanScratch.data(), NumPts);

	if (vertexFog)
	{
		// the light system gives most meshes PF_RenderFog with no fog at all:
		// a pass that would add nothing is left out (half the mesh vertices)
		uint32_t any = 0;
		for (int i = 0; i < NumPts; i++)
		{
			const vec4& f = Pts[i].Fog;
			FanScratch[i].color = PackColor(f.x, f.y, f.z, f.w);
			any |= FanScratch[i].color;
		}
		if (!any)
			return;
		DrawKey fogKey;
		fogKey.mode = ModeColor;
		fogKey.blend = BlendHighlighted;
		fogKey.depth = DepthEqual;
		fogKey.flags = 0;
		AddFan(fogKey, TargetFog, FanScratch.data(), NumPts);
		Prof.fogPasses++;
	}
}

void GL1RenderDevice::DrawTile(TextureInfo& Info, float X, float Y, float XL, float YL, float U, float V, float UL, float VL, float Z, vec4 InColor, vec4 Fog, uint32_t PolyFlags)
{
	GL1_PROF;
	if (!CurrentFrame || !EnsureContext())
		return;

	if ((PolyFlags & PF_Modulated) && Info.Format == TextureFormat::P8)
		PolyFlags = PF_Modulated;

	// PF_SubpixelFont is every bit set: a value of its own, not a flag
	bool subpixel = PolyFlags == PF_SubpixelFont;
	PolyFlags = subpixel ? 0 : ApplyPrecedenceRules(PolyFlags);
	if (PolyFlags & PF_Invisible)
		return;
	Prof.tiles++;

	DrawKey key;
	SetBlendState(key, PolyFlags);
	const GL1Texture* tex = Textures.Get(&Info, !!(PolyFlags & PF_Masked), !!(PolyFlags & PF_NoSmooth));
	bool hasTex = tex != nullptr;
	if (!tex)
		tex = Textures.White();
	key.tex0 = tex->Name;
	key.flags |= KeyScreen;

	uint32_t color = 0xffffffff;
	if (subpixel)
	{
		key.mode = ModeTex;
		key.blend = BlendSubpixel;
		key.flags &= ~(KeyAlphaTest | KeyDepthWrite);
		key.blendColor = PackColor(InColor.x, InColor.y, InColor.z, 1.0f);
	}
	else if (PolyFlags & PF_Modulated)
	{
		key.mode = ModeTex;
	}
	else
	{
		key.mode = ModeTexX2;
		color = PackColor(InColor.x * 0.5f, InColor.y * 0.5f, InColor.z * 0.5f, 1.0f);
	}

	float UMult = hasTex ? 1.0f / (Info.UScale * (float)tex->Width) : 0.0f;
	float VMult = hasTex ? 1.0f / (Info.VScale * (float)tex->Height) : 0.0f;
	float s0 = U * UMult, t0 = V * VMult;
	float s1 = (U + UL) * UMult, t1 = (V + VL) * VMult;
	float x0 = (float)CurrentFrame->XB + X, y0 = (float)CurrentFrame->YB + Y;
	float x1 = x0 + XL, y1 = y0 + YL;
	float z = TileDepth(Z);

	Vertex quad[4] =
	{
		{ x0, y0, z, color, s0, t0, 0.0f, 0.0f },
		{ x1, y0, z, color, s1, t0, 0.0f, 0.0f },
		{ x1, y1, z, color, s1, t1, 0.0f, 0.0f },
		{ x0, y1, z, color, s0, t1, 0.0f, 0.0f },
	};
	AddFan(key, TargetStream, quad, 4);
}

void GL1RenderDevice::DrawStencilPolygon(StencilPolygonType type, const vec3* Pts, int NumPts)
{
	// as the software device (and the GL4 one): portals and mirrors are drawn without their stencil mask
}

void GL1RenderDevice::SetStencilRef(int reference)
{
}

void GL1RenderDevice::Draw3DLine(vec4 InColor, uint32_t LineFlags, vec3 P1, vec3 P2)
{
	GL1_PROF;
	if (!CurrentFrame || !EnsureContext())
		return;
	DrawKey key;
	key.mode = ModeColor;
	key.blend = BlendOpaque;
	key.depth = DepthLequal;
	key.flags = KeyLines;
	uint32_t color = PackColor(InColor.x, InColor.y, InColor.z, 1.0f);
	uint16_t* indices;
	uint16_t base;
	Vertex* v = Reserve(key, TargetStream, 2, 2, indices, base);
	v[0] = { P1.x, P1.y, P1.z, color, 0.0f, 0.0f, 0.0f, 0.0f };
	v[1] = { P2.x, P2.y, P2.z, color, 0.0f, 0.0f, 0.0f, 0.0f };
	indices[0] = base;
	indices[1] = (uint16_t)(base + 1);
}

void GL1RenderDevice::Draw2DLine(vec4 InColor, uint32_t LineFlags, vec3 P1, vec3 P2)
{
	GL1_PROF;
	if (!CurrentFrame || !EnsureContext())
		return;
	DrawKey key;
	key.mode = ModeColor;
	key.blend = BlendOpaque;
	key.depth = DepthAlways;
	key.flags = KeyLines | KeyScreen;
	uint32_t color = PackColor(InColor.x, InColor.y, InColor.z, 1.0f);
	float xb = (float)CurrentFrame->XB + 0.5f, yb = (float)CurrentFrame->YB + 0.5f;
	uint16_t* indices;
	uint16_t base;
	Vertex* v = Reserve(key, TargetStream, 2, 2, indices, base);
	v[0] = { xb + P1.x, yb + P1.y, 0.0f, color, 0.0f, 0.0f, 0.0f, 0.0f };
	v[1] = { xb + P2.x, yb + P2.y, 0.0f, color, 0.0f, 0.0f, 0.0f, 0.0f };
	indices[0] = base;
	indices[1] = (uint16_t)(base + 1);
}

void GL1RenderDevice::Draw2DPoint(vec4 InColor, uint32_t LineFlags, float X1, float Y1, float X2, float Y2, float Z)
{
	GL1_PROF;
	if (!CurrentFrame || !EnsureContext())
		return;
	DrawKey key;
	key.mode = ModeColor;
	key.blend = BlendOpaque;
	key.depth = DepthAlways;
	key.flags = KeyScreen;
	uint32_t color = PackColor(InColor.x, InColor.y, InColor.z, 1.0f);
	float x0 = std::floor((float)CurrentFrame->XB + X1), y0 = std::floor((float)CurrentFrame->YB + Y1);
	float x1 = std::ceil((float)CurrentFrame->XB + X2), y1 = std::ceil((float)CurrentFrame->YB + Y2);
	Vertex quad[4] =
	{
		{ x0, y0, 0.0f, color, 0.0f, 0.0f, 0.0f, 0.0f },
		{ x1, y0, 0.0f, color, 0.0f, 0.0f, 0.0f, 0.0f },
		{ x1, y1, 0.0f, color, 0.0f, 0.0f, 0.0f, 0.0f },
		{ x0, y1, 0.0f, color, 0.0f, 0.0f, 0.0f, 0.0f },
	};
	AddFan(key, TargetStream, quad, 4);
}

void GL1RenderDevice::PushHit(const uint8_t* Data, int Count)
{
}

void GL1RenderDevice::PopHit(int Count, bool bForce)
{
}

void GL1RenderDevice::ReadPixels(TextureColor* Pixels)
{
	GL1_PROF;
	if (!Context)
		return;
	FlushAll();
	// as the GPU devices return it: blue, green, red, alpha, top row first
	std::vector<uint32_t> pixels((size_t)Width * Height);
	glReadPixels(0, 0, Width, Height, GL_BGRA, GL_UNSIGNED_BYTE, pixels.data());
	for (int y = 0; y < Height; y++)
		memcpy(Pixels + (size_t)y * Width, pixels.data() + (size_t)(Height - 1 - y) * Width, (size_t)Width * 4);
}

void GL1RenderDevice::EndFlash()
{
	GL1_PROF;
	if (!Context)
		return;
	if (FlashScale == vec4(0.5f, 0.5f, 0.5f, 0.0f) && FlashFog == vec4(0.0f, 0.0f, 0.0f, 0.0f))
		return;

	// the frame x min(2 FlashScale, 1) + FlashFog, over the whole window
	FlushAll();
	glDisable(GL_SCISSOR_TEST);
	DrawKey key;
	key.mode = ModeColor;
	key.blend = BlendHighlighted;
	key.depth = DepthAlways;
	key.flags = KeyScreen;
	uint32_t color = PackColor(FlashFog.x, FlashFog.y, FlashFog.z, 1.0f - std::min(FlashScale.x * 2.0f, 1.0f));
	float w = (float)Width, h = (float)Height;
	Vertex quad[4] =
	{
		{ 0.0f, 0.0f, 0.0f, color, 0.0f, 0.0f, 0.0f, 0.0f },
		{ w, 0.0f, 0.0f, color, 0.0f, 0.0f, 0.0f, 0.0f },
		{ w, h, 0.0f, color, 0.0f, 0.0f, 0.0f, 0.0f },
		{ 0.0f, h, 0.0f, color, 0.0f, 0.0f, 0.0f, 0.0f },
	};
	AddFan(key, TargetStream, quad, 4);
	IssueStream();
	glEnable(GL_SCISSOR_TEST);
}

void GL1RenderDevice::PrecacheTexture(TextureInfo& Info, uint32_t PolyFlags)
{
	GL1_PROF;
	if (EnsureContext())
		Textures.Get(&Info, !!(PolyFlags & PF_Masked), !!(PolyFlags & PF_NoSmooth));
}

bool GL1RenderDevice::SupportsTextureFormat(TextureFormat Format)
{
	return SoftwareRenderDevice::IsSoftwareFormat(Format) || Format == TextureFormat::BC1 || Format == TextureFormat::BC2 || Format == TextureFormat::BC3;
}

void GL1RenderDevice::UpdateTextureRect(TextureInfo& Info, int U, int V, int UL, int VL)
{
	// the whole texture is converted again when it is next drawn
	Info.bRealtimeChanged = true;
}
