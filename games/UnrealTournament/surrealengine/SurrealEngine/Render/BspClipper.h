#pragma once

#include "Math/vec.h"
#include "Math/FrustumPlanes.h"

class BBox;

class ClipSpan
{
public:
	int16_t x0;
	int16_t x1;
};

class PortalSpan
{
public:
	int64_t y;
	int16_t x0;
	int16_t x1;
};

class BspClipper
{
public:
	BspClipper();
	~BspClipper();

	void Setup(const mat4& world_to_projection, const Array<PortalSpan>& portalSpans, const vec4& portalPlane);

	bool CheckSurface(const vec3* vertices, uint32_t count, bool solid);
	bool IsAABBVisible(const BBox& bbox);

	Array<PortalSpan> CheckPortal(const vec3* vertices, uint32_t count);

	int numDrawSpans;
	int numSurfs;
	int numTris;

	// tests (SURREAL_CLIPPIC, Render/RenderScene.cpp): without the covered cells, as before
	static inline bool NoCells = false;

private:
	bool IsVisible(int16_t y, int16_t x0, int16_t x1);
	bool AreCellsCovered(int x0, int y0, int x1, int y1);
	bool IsSurfaceCovered(const vec3* vertices, uint32_t count);

	struct ShadedVertex
	{
		vec4 position;
		float clipDistance;
	};

	bool DrawTriangle(const ShadedVertex* const* vert, bool solid, bool ccw);
	int ClipEdge(const ShadedVertex* const* verts);

	bool DrawClippedTriangle(const vec4* const* vertices, bool solid);
	bool DrawSpan(int16_t y, int16_t x0, int16_t x1, bool solid);

	static bool IsDegenerate(const vec4* const* vert);
	static bool IsFrontfacing(const vec4* const* vert);
	static void SortVertices(const vec4* const* vertices, const vec4** sortedVertices);

	Array<Array<ClipSpan>> Viewport;
	FrustumPlanes FrustumClip;
	mat4 WorldToProjection;
	vec4 PortalPlane = vec4(0.0f);

	Array<PortalSpan> VisibleSpans;
	bool CollectSpans = false;

	enum { max_additional_vertices = 16 };
	float weightsbuffer[max_additional_vertices * 3 * 2];
	float* weights = nullptr;

	// the span buffer's size: 2048x1080 upstream; SURREAL_CLIPRES=<w>x<h> sets it (MiSTer, 2026-12-13: the
	// Pinedra build draws 640x480, and a buffer of the screen's size culls as finely as the screen can show,
	// with less than half the rows to walk per triangle)
	int ViewportWidth = 2048;
	int ViewportHeight = 1080;

	// MiSTer (2026-12-08): cells of 64x8 of the span buffer: known to be covered from end to end, or
	// known to be open as long as nothing was drawn into them since (Changes)
	enum { CellWidth = 64, CellHeight = 8 };
	struct Cell
	{
		bool Covered = false;
		int Changes = 0;
		int OpenAt = -1;
	};
	int CellsX = 0, CellsY = 0;
	Array<Cell> Cells;
	bool UseCells = true;
	Array<int16_t> RowX0, RowX1; // a triangle's spans, row by row
};
