
#include "Precomp.h"
#include "GL1Textures.h"
#include "Packages/Engine/Resources/Level/UModel.h"
#include "Packages/Engine/Resources/Textures/UTexture.h"
#include <algorithm>
#include <cstring>

GL1TextureCache::GL1TextureCache()
{
	Atlases[Lightmaps].PageSize = 512;
	Atlases[Lightmaps].MaxPages = 24;
	Atlases[Fogmaps].PageSize = 512;
	Atlases[Fogmaps].MaxPages = 8;
}

GL1TextureCache::~GL1TextureCache()
{
	// the device deletes the GL objects (Clear) while its context is current
}

void GL1TextureCache::Init()
{
	glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
	glGenTextures(1, &WhiteTexture.Name);
	Binds++;
	glBindTexture(GL_TEXTURE_2D, WhiteTexture.Name);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	uint32_t white = 0xffffffff;
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_BGRA, GL_UNSIGNED_BYTE, &white);
	WhiteTexture.Width = 1;
	WhiteTexture.Height = 1;
}

void GL1TextureCache::Clear()
{
	for (auto& textures : Textures)
	{
		for (auto& it : textures)
		{
			if (it.second.Name)
				Binds++, glDeleteTextures(1, &it.second.Name);
		}
		textures.clear();
	}
	for (Atlas& atlas : Atlases)
		ResetAtlas(atlas);
}

/////////////////////////////////////////////////////////////////////////////
// Base textures

// As the software device: a texture with S3TC mipmaps (the GOTY / 469 texture
// packs, bHasComp) is drawn from the 8-bit mipmaps kept next to them
GL1TextureCache::TextureSource GL1TextureCache::GetTextureSource(const TextureInfo& info)
{
	TextureSource src = { info.Mips, info.NumMips, info.Format };
	UTexture* t = info.Texture;
	if (t && info.Mips == t->UsedMipmaps.data() && !SoftwareRenderDevice::IsSoftwareFormat(info.Format) && !t->UncompressedMipmaps.empty())
	{
		TextureFormat format = (TextureFormat)t->Format();
		if (SoftwareRenderDevice::IsSoftwareFormat(format))
		{
			src.mips = t->UncompressedMipmaps.data();
			src.count = (int)t->UncompressedMipmaps.size();
			src.format = format;
		}
	}
	return src;
}

const GL1Texture* GL1TextureCache::Get(TextureInfo* info, bool masked, bool nosmooth)
{
	if (!info || info->NumMips < 1 || !info->Mips)
		return nullptr;

	// the software device's rules: the texture's own masked flag counts too, and
	// only P8 textures have a transparent index
	if (info->Texture && (info->Texture->PolyFlags() & PF_Masked))
		masked = true;
	if (GetTextureSource(*info).format != TextureFormat::P8)
		masked = false;

	GL1Texture& tex = Textures[masked ? 1 : 0][info->CacheID];
	if (!tex.Name || info->bRealtimeChanged)
		Upload(tex, *info, masked, nosmooth);
	return &tex;
}

void GL1TextureCache::Upload(GL1Texture& tex, TextureInfo& info, bool masked, bool nosmooth)
{
	TextureSource src = GetTextureSource(info);

	// the levels GL can take: each half the one before
	int count = 0;
	for (int i = 0; i < src.count; i++)
	{
		const UnrealMipmap& mip = src.mips[i];
		if (mip.Width <= 0 || mip.Height <= 0 || mip.Data.empty())
			break;
		if (i > 0 && (mip.Width != std::max(src.mips[0].Width >> i, 1) || mip.Height != std::max(src.mips[0].Height >> i, 1)))
			break;
		count++;
		if (!UseMipmaps)
			break;
	}

	if (!tex.Name)
		glGenTextures(1, &tex.Name);
	Binds++;
	glBindTexture(GL_TEXTURE_2D, tex.Name);

	// filters before the image: Pinedra's one-pass upload needs a min filter
	// without mipmaps set first (09-emulators.md)
	bool nearest = Nearest || nosmooth;
	GLint minFilter = count > 1 ? (nearest ? GL_NEAREST_MIPMAP_NEAREST : GL_LINEAR_MIPMAP_NEAREST) : (nearest ? GL_NEAREST : GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, minFilter);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, nearest ? GL_NEAREST : GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, std::max(count - 1, 0));

	if (count == 0)
	{
		uint32_t white = 0xffffffff;
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_BGRA, GL_UNSIGNED_BYTE, &white);
		tex.Width = 1;
		tex.Height = 1;
	}
	else
	{
		for (int i = 0; i < count; i++)
		{
			SoftwareRenderDevice::ConvertMip(Scratch, src.mips[i], src.format, info.Palette, masked);
			glTexImage2D(GL_TEXTURE_2D, i, GL_RGBA, Scratch.width, Scratch.height, 0, GL_BGRA, GL_UNSIGNED_BYTE, Scratch.pixels.data());
			Stats.UploadTexels += (long)Scratch.width * Scratch.height;
		}
		tex.Width = src.mips[0].Width;
		tex.Height = src.mips[0].Height;
	}
	Stats.Uploads++;
	info.bRealtimeChanged = false;

	// one buffer for every conversion, not grown without end by a large texture
	if (Scratch.pixels.capacity() > 1024 * 1024)
		std::vector<uint32_t>().swap(Scratch.pixels);
}

/////////////////////////////////////////////////////////////////////////////
// Lightmap and fog map atlases

void GL1TextureCache::ResetAtlas(Atlas& atlas)
{
	for (AtlasPage& page : atlas.Pages)
	{
		if (page.Name)
			Binds++, glDeleteTextures(1, &page.Name);
	}
	for (auto& it : atlas.Entries)
	{
		if (it.second.Page < 0 && it.second.Name)
			Binds++, glDeleteTextures(1, &it.second.Name);
	}
	atlas.Pages.clear();
	atlas.Entries.clear();
}

bool GL1TextureCache::Allocate(Atlas& atlas, int w, int h, AtlasEntry& entry)
{
	entry.Width = w;
	entry.Height = h;

	int bw = w + 2, bh = h + 2; // a texel of border around it
	if (!UseAtlas || bw > atlas.PageSize || bh > atlas.PageSize)
	{
		// a texture of its own (the driver pads it to a power of two)
		entry.Page = -1;
		glGenTextures(1, &entry.Name);
		Binds++;
		glBindTexture(GL_TEXTURE_2D, entry.Name);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		entry.X = 0;
		entry.Y = 0;
		return true;
	}

	// shelves of rows of about the same height
	int shelfHeight = (bh + 3) & ~3;
	for (int pass = 0; pass < 2; pass++)
	{
		for (int p = 0; p < (int)atlas.Pages.size(); p++)
		{
			AtlasPage& page = atlas.Pages[p];
			for (Shelf& shelf : page.Shelves)
			{
				if (shelf.Height >= bh && shelf.Height <= shelfHeight + shelfHeight / 2 && shelf.X + bw <= atlas.PageSize)
				{
					entry.Page = p;
					entry.X = shelf.X + 1;
					entry.Y = shelf.Y + 1;
					shelf.X += bw;
					return true;
				}
			}
			if (page.NextY + shelfHeight <= atlas.PageSize)
			{
				page.Shelves.push_back({ page.NextY, shelfHeight, bw });
				entry.Page = p;
				entry.X = 1;
				entry.Y = page.NextY + 1;
				page.NextY += shelfHeight;
				return true;
			}
		}
		if (pass == 1 || (int)atlas.Pages.size() >= atlas.MaxPages)
			return false;

		// a new page
		AtlasPage page;
		glGenTextures(1, &page.Name);
		Binds++;
		glBindTexture(GL_TEXTURE_2D, page.Name);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
		Padded.assign((size_t)atlas.PageSize * atlas.PageSize, 0xff000000);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, atlas.PageSize, atlas.PageSize, 0, GL_BGRA, GL_UNSIGNED_BYTE, Padded.data());
		std::vector<uint32_t>().swap(Padded);
		atlas.Pages.push_back(std::move(page));
	}
	return false;
}

void GL1TextureCache::UploadAtlasEntry(Atlas& atlas, AtlasEntry& entry, TextureInfo& info)
{
	SoftwareRenderDevice::ConvertMip(Scratch, info.Mips[0], info.Format, info.Palette, false);
	int w = Scratch.width, h = Scratch.height;
	Stats.AtlasUploads++;
	Stats.AtlasTexels += (long)w * h;
	if (entry.Page < 0)
	{
		Binds++;
		glBindTexture(GL_TEXTURE_2D, entry.Name);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_BGRA, GL_UNSIGNED_BYTE, Scratch.pixels.data());
	}
	else
	{
		// the edges repeated into the border: a bilinear tap at the map's edge reads
		// the edge, as the software device's clamped sample
		int bw = w + 2, bh = h + 2;
		Padded.resize((size_t)bw * bh);
		const uint32_t* src = Scratch.pixels.data();
		for (int y = 0; y < bh; y++)
		{
			int sy = std::min(std::max(y - 1, 0), h - 1);
			const uint32_t* line = src + (size_t)sy * w;
			uint32_t* dst = Padded.data() + (size_t)y * bw;
			dst[0] = line[0];
			memcpy(dst + 1, line, (size_t)w * 4);
			dst[bw - 1] = line[w - 1];
		}
		Binds++;
		glBindTexture(GL_TEXTURE_2D, atlas.Pages[entry.Page].Name);
		glTexSubImage2D(GL_TEXTURE_2D, 0, entry.X - 1, entry.Y - 1, bw, bh, GL_BGRA, GL_UNSIGNED_BYTE, Padded.data());
	}
	info.bRealtimeChanged = false;
}

bool GL1TextureCache::GetAtlas(AtlasKind kind, TextureInfo* info, GL1AtlasRef& ref)
{
	if (!info || info->NumMips < 1 || !info->Mips)
		return false;
	const UnrealMipmap& mip = info->Mips[0];
	if (mip.Width <= 0 || mip.Height <= 0 || mip.Data.empty())
		return false;

	Atlas& atlas = Atlases[kind];
	auto it = atlas.Entries.find(info->CacheID);
	bool upload = info->bRealtimeChanged;
	if (it == atlas.Entries.end() || it->second.Width != mip.Width || it->second.Height != mip.Height)
	{
		if (it != atlas.Entries.end())
		{
			// another size: a new place (the old one stays used until the atlas is emptied)
			if (it->second.Page < 0 && it->second.Name)
				Binds++, glDeleteTextures(1, &it->second.Name);
			atlas.Entries.erase(it);
		}
		AtlasEntry entry;
		if (!Allocate(atlas, mip.Width, mip.Height, entry))
		{
			// full: the draws waiting for these pages go out, then every map starts again
			if (BeforeAtlasReset)
				BeforeAtlasReset();
			ResetAtlas(atlas);
			Stats.AtlasResets++;
			if (!Allocate(atlas, mip.Width, mip.Height, entry))
				return false;
		}
		it = atlas.Entries.emplace(info->CacheID, entry).first;
		upload = true;
	}

	AtlasEntry& entry = it->second;
	if (upload)
		UploadAtlasEntry(atlas, entry, *info);

	if (entry.Page < 0)
	{
		ref.Name = entry.Name;
		ref.OriginU = 0.0f;
		ref.OriginV = 0.0f;
		ref.ScaleU = 1.0f / (float)entry.Width;
		ref.ScaleV = 1.0f / (float)entry.Height;
	}
	else
	{
		ref.Name = atlas.Pages[entry.Page].Name;
		ref.OriginU = (float)entry.X;
		ref.OriginV = (float)entry.Y;
		ref.ScaleU = 1.0f / (float)atlas.PageSize;
		ref.ScaleV = ref.ScaleU;
	}
	return true;
}
