#pragma once

// Textures of the GL1 render device.
//
// - Base textures (world, meshes, tiles, fonts): converted to 32-bit BGRA with
//   the software device's ConvertMip() (P8 with its palette, masked index 0
//   transparent, the light system's RGBA32_F, BGRA8, RGB8, R5G6B5, BC1-3), one
//   GL texture per CacheID and masked variant, UT's own mipmaps uploaded as GL
//   levels. Textures that carry S3TC mipmaps are drawn from their 8-bit ones,
//   as the software device does (the Pinedra GPU has no S3TC).
// - Lightmaps and fog maps (RGBA32_F, any size, rebuilt while the game runs):
//   packed into power-of-two atlas pages with a one-texel border, updated in
//   place with glTexSubImage2D. That keeps the driver from padding each one,
//   lets world surfaces that share a base texture but not a lightmap go into
//   one draw, and makes a lightmap's update a sub-image instead of a new texture.

#include "RenderDevice/RenderDevice.h"
#include "RenderDevice/Software/SoftwareRenderDevice.h"
#include "GL1Api.h"
#include <functional>
#include <unordered_map>
#include <vector>

struct GL1Texture
{
	GLuint Name = 0;
	int Width = 1, Height = 1; // level 0
};

// Where a lightmap's or fog map's texels are: GL coordinate = (Origin + texel) * Scale,
// texel in the map's own texels (texel centers at half-integers)
struct GL1AtlasRef
{
	GLuint Name = 0;
	float OriginU = 0.0f, OriginV = 0.0f;
	float ScaleU = 1.0f, ScaleV = 1.0f;
};

struct GL1TextureStats
{
	long Uploads = 0, UploadTexels = 0;
	long AtlasUploads = 0, AtlasTexels = 0;
	long AtlasResets = 0;
};

class GL1TextureCache
{
public:
	enum AtlasKind { Lightmaps, Fogmaps, AtlasCount };

	GL1TextureCache();
	~GL1TextureCache();

	// After the GL context is current
	void Init();
	// Everything deleted (level change, Flush())
	void Clear();

	const GL1Texture* White() const { return &WhiteTexture; }
	// A base texture, uploaded on first use or when bRealtimeChanged; nullptr for none
	const GL1Texture* Get(TextureInfo* info, bool masked, bool nosmooth);
	// A lightmap or fog map; false for none
	bool GetAtlas(AtlasKind kind, TextureInfo* info, GL1AtlasRef& ref);

	// Called before an atlas is emptied: pending draws use its pages
	std::function<void()> BeforeAtlasReset;

	GL1TextureStats Stats;
	// counts the cache's binds and deletes: the device's idea of what is bound is stale when it moved
	long Binds = 0;
	bool UseMipmaps = true;
	bool Nearest = false;
	bool UseAtlas = true;

private:
	struct TextureSource
	{
		const UnrealMipmap* mips;
		int count;
		TextureFormat format;
	};
	static TextureSource GetTextureSource(const TextureInfo& info);
	void Upload(GL1Texture& tex, TextureInfo& info, bool masked, bool nosmooth);

	struct AtlasEntry
	{
		int Page = -1; // -1: a texture of its own (Name)
		GLuint Name = 0;
		int X = 0, Y = 0; // first texel inside the border
		int Width = 0, Height = 0;
	};
	struct Shelf
	{
		int Y, Height, X;
	};
	struct AtlasPage
	{
		GLuint Name = 0;
		std::vector<Shelf> Shelves;
		int NextY = 0;
	};
	struct Atlas
	{
		int PageSize = 512;
		int MaxPages = 16;
		std::vector<AtlasPage> Pages;
		std::unordered_map<uint64_t, AtlasEntry> Entries;
	};
	bool Allocate(Atlas& atlas, int w, int h, AtlasEntry& entry);
	void ResetAtlas(Atlas& atlas);
	void UploadAtlasEntry(Atlas& atlas, AtlasEntry& entry, TextureInfo& info);

	std::unordered_map<uint64_t, GL1Texture> Textures[2]; // [masked]
	Atlas Atlases[AtlasCount];
	GL1Texture WhiteTexture;
	SoftwareRenderDevice::MipLevel Scratch;
	std::vector<uint32_t> Padded;
};
