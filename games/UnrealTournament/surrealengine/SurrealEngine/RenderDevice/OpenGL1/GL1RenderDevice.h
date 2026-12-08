#pragma once

// OpenGL 1.x fixed-function render device, for the Pinedra GPU core on the
// MiSTer (MISTER_PINEDRA): two texture units with GL_COMBINE, no shaders.
// It draws what the software device draws, the same way (lightmap x2, fog map
// premultiplied, the same blend modes and precedence rules), and batches: the
// driver costs about 10 us a draw, so world surfaces and opaque mesh faces are
// gathered per texture and lightmap page and drawn in a few hundred draws a
// frame, everything else in order with consecutive draws of the same state
// merged. games/UnrealTournament/PINEDRA.md has the design and the numbers.

#include "RenderDevice/RenderDevice.h"
#include "GL1Api.h"
#include "GL1Textures.h"
#include <unordered_map>
#include <vector>

class GL1RenderDevice : public RenderDevice
{
public:
	GL1RenderDevice(Widget* viewport);
	~GL1RenderDevice();

	// Pinedra build: this device unless SURREAL_RENDER=software
	static bool Wanted();
	// GL attributes for the window, before it is made
	static void PrepareWindow();

	void Flush(bool AllowPrecache) override;
	bool Exec(std::string Cmd, OutputDevice& Ar) override;
	void Lock(vec4 FlashScale, vec4 FlashFog, vec4 ScreenClear, uint8_t* HitData, int* HitSize) override;
	void Unlock(bool Blit) override;
	void DrawComplexSurface(SurfaceInfo& Surface, SurfaceFacet& Facet) override;
	void DrawGouraudPolygon(TextureInfo& Info, const GouraudVertex* Pts, int NumPts, uint32_t PolyFlags) override;
	void DrawStencilPolygon(StencilPolygonType type, const vec3* Pts, int NumPts) override;
	void DrawTile(TextureInfo& Info, float X, float Y, float XL, float YL, float U, float V, float UL, float VL, float Z, vec4 Color, vec4 Fog, uint32_t PolyFlags) override;
	void Draw3DLine(vec4 Color, uint32_t LineFlags, vec3 P1, vec3 P2) override;
	void Draw2DLine(vec4 Color, uint32_t LineFlags, vec3 P1, vec3 P2) override;
	void Draw2DPoint(vec4 Color, uint32_t LineFlags, float X1, float Y1, float X2, float Y2, float Z) override;
	void SetStencilRef(int reference) override;
	void ClearZ() override;
	void PushHit(const uint8_t* Data, int Count) override;
	void PopHit(int Count, bool bForce) override;
	void ReadPixels(TextureColor* Pixels) override;
	void EndFlash() override;
	void SetSceneNode(SceneNode* Frame) override;
	void PrecacheTexture(TextureInfo& Info, uint32_t PolyFlags) override;
	bool SupportsTextureFormat(TextureFormat Format) override;
	void UpdateTextureRect(TextureInfo& Info, int U, int V, int UL, int VL) override;

private:
	// One vertex of every draw: 32 bytes, one interleaved array
	struct Vertex
	{
		float x, y, z;
		uint32_t color; // R, G, B, A bytes
		float s0, t0;
		float s1, t1;
	};

	// How texture units 0 and 1 combine
	enum Mode : uint32_t
	{
		ModeColor,      // vertex color alone
		ModeTex,        // texture x color
		ModeTexX2,      // texture x color x 2 (vertex light and tile colors up to 2.0)
		ModeTexLM,      // texture x color, then x lightmap x 2 (unit 1)
		ModeReplace     // texture alone (fog maps)
	};
	enum Blend : uint32_t
	{
		BlendOpaque,
		BlendTranslucent,  // ONE, ONE_MINUS_SRC_COLOR: src + dst - src * dst
		BlendModulated,    // DST_COLOR, SRC_COLOR: 2 * src * dst
		BlendHighlighted,  // ONE, ONE_MINUS_SRC_ALPHA (also premultiplied fog)
		BlendSubpixel      // CONSTANT_COLOR, ONE_MINUS_SRC_COLOR
	};
	enum Depth : uint32_t { DepthLequal, DepthEqual, DepthAlways };
	enum KeyFlags : uint32_t
	{
		KeyAlphaTest = 1,
		KeyDepthWrite = 2,
		KeyLines = 4,
		KeyScreen = 8 // window coordinates (tiles, 2D lines), not the scene's
	};

	struct DrawKey
	{
		uint32_t mode = ModeColor;
		uint32_t blend = BlendOpaque;
		uint32_t depth = DepthLequal;
		uint32_t flags = 0;
		uint32_t tex0 = 0, tex1 = 0;
		uint32_t blendColor = 0;
		bool operator==(const DrawKey& o) const
		{
			return mode == o.mode && blend == o.blend && depth == o.depth && flags == o.flags && tex0 == o.tex0 && tex1 == o.tex1 && blendColor == o.blendColor;
		}
	};
	struct DrawKeyHash
	{
		size_t operator()(const DrawKey& k) const
		{
			uint64_t h = (uint64_t)k.tex0 * 0x9E3779B97F4A7C15ull;
			h ^= ((uint64_t)k.tex1 << 32 | ((uint64_t)k.mode << 24 | (uint64_t)k.blend << 16 | (uint64_t)k.depth << 8 | k.flags)) * 0xC2B2AE3D27D4EB4Full;
			h ^= (uint64_t)k.blendColor * 0x165667B19E3779F9ull;
			return (size_t)(h ^ (h >> 29));
		}
	};

	struct Batch
	{
		DrawKey key;
		std::vector<Vertex> verts;
		std::vector<uint16_t> indices;
	};

	// Draws whose order doesn't matter (opaque, depth tested and written), one batch a state
	struct BucketSet
	{
		std::vector<Batch> batches;
		size_t used = 0;
		std::unordered_map<DrawKey, size_t, DrawKeyHash> lookup;
		size_t last = (size_t)-1;
		Batch& Get(const DrawKey& key);
		void Reset();
	};

	enum Target { TargetStream, TargetBase, TargetFog };

	bool EnsureContext();
	void ReleaseContext();
	Vertex* Reserve(const DrawKey& key, Target target, int numVerts, int numIndices, uint16_t*& indices, uint16_t& base);
	void AddFan(const DrawKey& key, Target target, const Vertex* verts, int count);
	void IssueStream();
	void FlushBuckets();
	void FlushAll();
	void Issue(Batch& batch);
	void ApplyKey(const DrawKey& key);
	void SetUnitMode(int unit, int mode);
	void LoadSceneMatrices();
	void LoadScreenMatrices();
	void ApplyDepthRange();
	void SetBlendState(DrawKey& key, uint32_t PolyFlags) const;
	float TileDepth(float Z) const;
	static uint32_t PackColor(float r, float g, float b, float a);
	void WriteShot();
	void PrintStats();

	// GL context (SDL's, on the window the game made)
	SDL_Window* Window = nullptr;
	SDL_GLContext Context = nullptr;
	bool ContextFailed = false;
	GL1Procs Procs;
	GL1TextureCache Textures;

	// Frame and scene
	int Width = 0, Height = 0;
	SceneNode* CurrentFrame = nullptr;
	struct SceneState
	{
		int clip[4] = { 0, 0, 0, 0 };   // x, y, width, height (window, top-down)
		float proj[16] = {};
		float modelview[16] = {};
		bool operator==(const SceneState& o) const;
	};
	SceneState Scene;
	bool SceneValid = false;
	int DepthSegment = 0; // ClearZ without a clear: each segment's depth range nearer than the last
	vec4 FlashScale = vec4(0.5f, 0.5f, 0.5f, 0.0f);
	vec4 FlashFog = vec4(0.0f);
	bool IsLocked = false;

	// Batches
	Batch Stream;
	BucketSet BaseBuckets, FogBuckets;
	std::vector<Vertex> FanScratch;

	// GL state as last set (-1: unknown)
	struct GLState
	{
		int space = -1; // 0 scene, 1 screen
		int unitMode[2] = { -1, -1 };
		uint32_t tex[2] = { 0xffffffff, 0xffffffff };
		int unitEnabled[2] = { -1, -1 };
		int blend = -1;
		uint32_t blendColor = 0;
		int depth = -1;
		int depthWrite = -1;
		int alphaTest = -1;
		int texArray1 = -1;
	} State;

	// Options (environment)
	bool UseBuckets = true;
	bool UseFog = true;
	bool UseDepthSegments = true;
	int Vsync = 1;

	// SURREAL_PROF=<n>: every n frames, per frame averages
	struct Stats
	{
		int every = 0;
		int frames = 0;
		long draws = 0, verts = 0, tris = 0, flushes = 0;
		long surfaces = 0, meshPolys = 0, tiles = 0, fogPasses = 0;
		double deviceTime = 0.0, frameStart = 0.0, swapTime = 0.0, lastUnlock = 0.0, outside = 0.0;
	} Prof;
};
