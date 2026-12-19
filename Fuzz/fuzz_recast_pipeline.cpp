// libFuzzer target: drive the Recast navmesh generation pipeline from a
// bounded triangle soup.
//
// The input bytes are interpreted as vertex positions (floats) followed by
// triangle indices (int32). Coordinates are clamped and triangle indices are
// wrapped into range so the harness feeds the pipeline valid geometry; any
// crash is therefore a Recast bug, not a harness artifact.
//
// The pipeline runs all the way through rcBuildPolyMeshDetail, which is the
// target of the stack-buffer-overflow bug tracked in
// BUGS_FOUND_DURING_TESTING.md (#1).
//
// Build with the linux-fuzz preset (Clang + libFuzzer + ASan). See README.md.
#include "Recast.h"
#include "RecastAlloc.h"

#include <math.h>
#include <string.h>

namespace
{
	const int MAX_VERTS = 64;
	const int MAX_TRIS = 128;
	const float COORD_LIMIT = 8.0f;

	// Read one float from the input buffer without assuming alignment.
	float readFloat(const unsigned char* p)
	{
		float f;
		memcpy(&f, p, sizeof(f));
		if (!isfinite(f))
			f = 0.0f;
		if (f > COORD_LIMIT)
			f = COORD_LIMIT;
		else if (f < -COORD_LIMIT)
			f = -COORD_LIMIT;
		return f;
	}

	// Read one int and wrap it into [0, n).
	int readIndex(const unsigned char* p, int n)
	{
		unsigned int v;
		memcpy(&v, p, sizeof(v));
		return (int)(v % (unsigned int)n);
	}
}

extern "C" int LLVMFuzzerTestOneInput(const unsigned char* data, size_t size)
{
	// Need at least 3 vertices and 1 triangle: (3 + 1) * 3 * 4 bytes.
	if (size < 48)
		return 0;

	int nverts = (int)(size / (3 * sizeof(float)));
	if (nverts > MAX_VERTS)
		nverts = MAX_VERTS;
	if (nverts < 3)
		return 0;

	static float verts[MAX_VERTS * 3];
	for (int i = 0; i < nverts * 3; ++i)
		verts[i] = readFloat(data + i * sizeof(float));

	const unsigned char* triData = data + (size_t)nverts * 3 * sizeof(float);
	size_t triBytes = size - (size_t)nverts * 3 * sizeof(float);

	int ntris = (int)(triBytes / (3 * sizeof(int)));
	if (ntris > MAX_TRIS)
		ntris = MAX_TRIS;
	if (ntris < 1)
		return 0;

	static int tris[MAX_TRIS * 3];
	for (int i = 0; i < ntris * 3; ++i)
		tris[i] = readIndex(triData + i * sizeof(int), nverts);

	// Fixed, small grid so each iteration stays fast.
	rcConfig cfg;
	memset(&cfg, 0, sizeof(cfg));
	cfg.cs = 1.0f;
	cfg.ch = 0.5f;
	cfg.bmin[0] = -COORD_LIMIT; cfg.bmin[1] = -COORD_LIMIT; cfg.bmin[2] = -COORD_LIMIT;
	cfg.bmax[0] = COORD_LIMIT; cfg.bmax[1] = COORD_LIMIT; cfg.bmax[2] = COORD_LIMIT;
	cfg.width = 16;
	cfg.height = 16;
	cfg.tileSize = 0;
	cfg.borderSize = 0;
	cfg.walkableSlopeAngle = 45.0f;
	cfg.walkableHeight = 2;
	cfg.walkableClimb = 2;
	cfg.walkableRadius = 1;
	cfg.maxEdgeLen = 12;
	cfg.maxSimplificationError = 1.3f;
	cfg.minRegionArea = 4;
	cfg.mergeRegionArea = 8;
	cfg.maxVertsPerPoly = 6;
	cfg.detailSampleDist = 6.0f;
	cfg.detailSampleMaxError = 1.0f;
	rcCalcBounds(verts, nverts, cfg.bmin, cfg.bmax);

	rcContext ctx;

	rcHeightfield* solid = rcAllocHeightfield();
	if (!solid)
		return 0;
	if (!rcCreateHeightfield(&ctx, *solid, cfg.width, cfg.height, cfg.bmin, cfg.bmax, cfg.cs, cfg.ch))
	{
		rcFreeHeightField(solid);
		return 0;
	}

	static unsigned char triareas[MAX_TRIS];
	memset(triareas, 0, sizeof(triareas));
	rcMarkWalkableTriangles(&ctx, cfg.walkableSlopeAngle, verts, nverts, tris, ntris, triareas);
	rcRasterizeTriangles(&ctx, verts, nverts, tris, triareas, ntris, *solid, cfg.walkableClimb);

	rcFilterLowHangingWalkableObstacles(&ctx, cfg.walkableClimb, *solid);
	rcFilterLedgeSpans(&ctx, cfg.walkableHeight, cfg.walkableClimb, *solid);
	rcFilterWalkableLowHeightSpans(&ctx, cfg.walkableHeight, *solid);

	rcCompactHeightfield* chf = rcAllocCompactHeightfield();
	if (!chf)
	{
		rcFreeHeightField(solid);
		return 0;
	}
	if (rcBuildCompactHeightfield(&ctx, cfg.walkableHeight, cfg.walkableClimb, *solid, *chf))
	{
		rcErodeWalkableArea(&ctx, cfg.walkableRadius, *chf);
		rcBuildDistanceField(&ctx, *chf);
		rcBuildRegions(&ctx, *chf, 0, cfg.minRegionArea, cfg.mergeRegionArea);

		rcContourSet* cset = rcAllocContourSet();
		if (cset && rcBuildContours(&ctx, *chf, cfg.maxSimplificationError, cfg.maxEdgeLen, *cset))
		{
			rcPolyMesh* pmesh = rcAllocPolyMesh();
			if (pmesh && rcBuildPolyMesh(&ctx, *cset, cfg.maxVertsPerPoly, *pmesh))
			{
				rcPolyMeshDetail* dmesh = rcAllocPolyMeshDetail();
				if (dmesh)
				{
					rcBuildPolyMeshDetail(&ctx, *pmesh, *chf, cfg.detailSampleDist, cfg.detailSampleMaxError, *dmesh);
					rcFreePolyMeshDetail(dmesh);
				}
				rcFreePolyMesh(pmesh);
			}
			rcFreeContourSet(cset);
		}
	}

	rcFreeCompactHeightfield(chf);
	rcFreeHeightField(solid);
	return 0;
}