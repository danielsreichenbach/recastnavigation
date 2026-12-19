// Benchmarks for the Recast generation pipeline and Detour queries.
//
// B2 measures the end-to-end navmesh build on a synthetic terrain.
// B3 measures query throughput (findNearestPoly, findPath) on a built mesh.
//
// The build helper below mirrors the RecastCLI pipeline but strips the
// diagnostics, so the harness stays self-contained.
//
// Run with: ./Benchmarks "[benchmark]"
#include "Recast.h"
#include "RecastAlloc.h"
#include "DetourNavMesh.h"
#include "DetourNavMeshBuilder.h"
#include "DetourNavMeshQuery.h"
#include "catch2/catch_all.hpp"

#include <math.h>
#include <string.h>
#include <vector>

namespace
{
	// Generates a synthetic heightfield terrain as a triangle soup.
	// The grid is (gridSize+1)^2 vertices; each cell becomes two triangles.
	// Heights come from a smooth function so the navmesh has real variety.
	void generateTerrain(std::vector<float>& verts, std::vector<int>& tris,
                         int gridSize, float cellSize, float heightScale)
	{
		verts.clear();
		tris.clear();

		const int n = gridSize + 1;
		verts.reserve((size_t)n * n * 3);
		for (int z = 0; z < n; ++z)
		{
			for (int x = 0; x < n; ++x)
			{
				const float px = x * cellSize;
				const float pz = z * cellSize;
				const float py = heightScale * sinf(px * 0.05f) * cosf(pz * 0.05f);
				verts.push_back(px);
				verts.push_back(py);
				verts.push_back(pz);
			}
		}

		tris.reserve((size_t)gridSize * gridSize * 6);
		for (int z = 0; z < gridSize; ++z)
		{
			for (int x = 0; x < gridSize; ++x)
			{
				const int i0 = z * n + x;
				const int i1 = i0 + 1;
				const int i2 = i0 + n;
				const int i3 = i2 + 1;
				// Two counter-clockwise triangles per cell.
				tris.push_back(i0); tris.push_back(i2); tris.push_back(i1);
				tris.push_back(i1); tris.push_back(i2); tris.push_back(i3);
			}
		}
	}

	// Runs the Recast pipeline over a triangle soup and returns a Detour
	// navmesh, or 0 on failure. Caller owns the result (dtFreeNavMesh).
	dtNavMesh* buildNavMesh(const std::vector<float>& verts, const std::vector<int>& tris)
	{
		const int nverts = (int)(verts.size() / 3);
		const int ntris = (int)(tris.size() / 3);
		if (nverts < 3 || ntris < 1)
			return 0;

		rcConfig cfg;
		memset(&cfg, 0, sizeof(cfg));
		cfg.cs = 0.5f;
		cfg.ch = 0.25f;
		cfg.walkableSlopeAngle = 50.0f;
		cfg.walkableHeight = 2;
		cfg.walkableClimb = 3;
		cfg.walkableRadius = 1;
		cfg.maxEdgeLen = 12;
		cfg.maxSimplificationError = 1.3f;
		cfg.minRegionArea = 8;
		cfg.mergeRegionArea = 20;
		cfg.maxVertsPerPoly = 6;
		cfg.detailSampleDist = 6.0f;
		cfg.detailSampleMaxError = 1.0f;

		rcCalcBounds(verts.data(), nverts, cfg.bmin, cfg.bmax);
		cfg.bmin[1] -= cfg.ch * 2;
		cfg.bmax[1] += cfg.ch * 2;
		rcCalcGridSize(cfg.bmin, cfg.bmax, cfg.cs, &cfg.width, &cfg.height);

		// Keep the grid bounded so a benchmark iteration stays fast.
		if (cfg.width < 1 || cfg.height < 1 || cfg.width > 512 || cfg.height > 512)
			return 0;

		rcContext ctx;

		rcHeightfield* solid = rcAllocHeightfield();
		if (!solid)
			return 0;
		if (!rcCreateHeightfield(&ctx, *solid, cfg.width, cfg.height, cfg.bmin, cfg.bmax, cfg.cs, cfg.ch))
		{
			rcFreeHeightField(solid);
			return 0;
		}

		std::vector<unsigned char> triareas((size_t)ntris, 0);
		rcMarkWalkableTriangles(&ctx, cfg.walkableSlopeAngle, verts.data(), nverts, tris.data(), ntris, triareas.data());
		rcRasterizeTriangles(&ctx, verts.data(), nverts, tris.data(), triareas.data(), ntris, *solid, cfg.walkableClimb);

		rcFilterLowHangingWalkableObstacles(&ctx, cfg.walkableClimb, *solid);
		rcFilterLedgeSpans(&ctx, cfg.walkableHeight, cfg.walkableClimb, *solid);
		rcFilterWalkableLowHeightSpans(&ctx, cfg.walkableHeight, *solid);

		rcCompactHeightfield* chf = rcAllocCompactHeightfield();
		if (!chf)
		{
			rcFreeHeightField(solid);
			return 0;
		}
		if (!rcBuildCompactHeightfield(&ctx, cfg.walkableHeight, cfg.walkableClimb, *solid, *chf))
		{
			rcFreeHeightField(solid);
			rcFreeCompactHeightfield(chf);
			return 0;
		}
		rcFreeHeightField(solid);

		rcErodeWalkableArea(&ctx, cfg.walkableRadius, *chf);
		rcBuildDistanceField(&ctx, *chf);
		rcBuildRegions(&ctx, *chf, 0, cfg.minRegionArea, cfg.mergeRegionArea);

		rcContourSet* cset = rcAllocContourSet();
		if (!cset)
		{
			rcFreeCompactHeightfield(chf);
			return 0;
		}
		if (!rcBuildContours(&ctx, *chf, cfg.maxSimplificationError, cfg.maxEdgeLen, *cset))
		{
			rcFreeCompactHeightfield(chf);
			rcFreeContourSet(cset);
			return 0;
		}

		rcPolyMesh* pmesh = rcAllocPolyMesh();
		if (!pmesh)
		{
			rcFreeCompactHeightfield(chf);
			rcFreeContourSet(cset);
			return 0;
		}
		if (!rcBuildPolyMesh(&ctx, *cset, cfg.maxVertsPerPoly, *pmesh))
		{
			rcFreeCompactHeightfield(chf);
			rcFreeContourSet(cset);
			rcFreePolyMesh(pmesh);
			return 0;
		}

		rcPolyMeshDetail* dmesh = rcAllocPolyMeshDetail();
		if (!dmesh)
		{
			rcFreeCompactHeightfield(chf);
			rcFreeContourSet(cset);
			rcFreePolyMesh(pmesh);
			return 0;
		}
		rcBuildPolyMeshDetail(&ctx, *pmesh, *chf, cfg.detailSampleDist, cfg.detailSampleMaxError, *dmesh);

		rcFreeCompactHeightfield(chf);
		rcFreeContourSet(cset);

		// Map Recast areas to Detour areas/flags, then build the tile.
		std::vector<unsigned char> polyAreas((size_t)pmesh->npolys, 0);
		std::vector<unsigned short> polyFlags((size_t)pmesh->npolys, 0x01);
		for (int i = 0; i < pmesh->npolys; ++i)
		{
			if (pmesh->areas[i] != RC_WALKABLE_AREA)
				polyFlags[i] = 0x00;
			polyAreas[i] = (pmesh->areas[i] == RC_WALKABLE_AREA) ? 1 : 0;
		}

		dtNavMeshCreateParams params;
		memset(&params, 0, sizeof(params));
		params.verts = pmesh->verts;
		params.vertCount = pmesh->nverts;
		params.polys = pmesh->polys;
		params.polyAreas = polyAreas.data();
		params.polyFlags = polyFlags.data();
		params.polyCount = pmesh->npolys;
		params.nvp = pmesh->nvp;
		params.detailMeshes = dmesh->meshes;
		params.detailVerts = dmesh->verts;
		params.detailVertsCount = dmesh->nverts;
		params.detailTris = dmesh->tris;
		params.detailTriCount = dmesh->ntris;
		params.walkableHeight = (float)(cfg.walkableHeight * cfg.ch);
		params.walkableRadius = (float)(cfg.walkableRadius * cfg.cs);
		params.walkableClimb = (float)(cfg.walkableClimb * cfg.ch);
		rcVcopy(params.bmin, pmesh->bmin);
		rcVcopy(params.bmax, pmesh->bmax);
		params.cs = cfg.cs;
		params.ch = cfg.ch;
		params.buildBvTree = true;

		unsigned char* navData = 0;
		int navDataSize = 0;
		dtNavMesh* navMesh = 0;

		if (dtCreateNavMeshData(&params, &navData, &navDataSize))
		{
			navMesh = dtAllocNavMesh();
			if (navMesh && dtStatusFailed(navMesh->init(navData, navDataSize, DT_TILE_FREE_DATA)))
			{
				dtFreeNavMesh(navMesh);
				navMesh = 0;
			}
		}

		rcFreePolyMesh(pmesh);
		rcFreePolyMeshDetail(dmesh);
		return navMesh;
	}
}

TEST_CASE("navmesh build pipeline", "[benchmark][pipeline]")
{
	std::vector<float> verts;
	std::vector<int> tris;
	generateTerrain(verts, tris, 64, 1.0f, 2.0f);

	BENCHMARK("buildNavMesh 64x64")
	{
		dtNavMesh* m = buildNavMesh(verts, tris);
		const int tiles = m ? m->getMaxTiles() : 0;
		if (m)
			dtFreeNavMesh(m);
		return tiles;
	};
}

TEST_CASE("navmesh queries", "[benchmark][query]")
{
	std::vector<float> verts;
	std::vector<int> tris;
	generateTerrain(verts, tris, 64, 1.0f, 2.0f);

	dtNavMesh* mesh = buildNavMesh(verts, tris);
	REQUIRE(mesh != NULL);

	dtNavMeshQuery query;
	REQUIRE(dtStatusSucceed(query.init(mesh, 4096)));

	// Resolve start/end polygons near opposite corners so findPath spans the
	// mesh instead of collapsing to a degenerate start==end path.
	const float startPos[3] = { 8.0f, 4.0f, 8.0f };
	const float endPos[3] = { 56.0f, 4.0f, 56.0f };
	const float extents[3] = { 8.0f, 8.0f, 8.0f };
	dtQueryFilter filter;

	dtPolyRef startRef = 0;
	dtPolyRef endRef = 0;
	{
		float pt[3];
		query.findNearestPoly(startPos, extents, &filter, &startRef, pt);
		query.findNearestPoly(endPos, extents, &filter, &endRef, pt);
	}
	REQUIRE(startRef != 0);
	REQUIRE(endRef != 0);

	BENCHMARK("findNearestPoly")
	{
		float pt[3];
		dtPolyRef ref = 0;
		query.findNearestPoly(startPos, extents, &filter, &ref, pt);
		return (int)ref;
	};

	BENCHMARK("findPath")
	{
		dtPolyRef path[256];
		int pathCount = 0;
		query.findPath(startRef, endRef, startPos, endPos, &filter, path, &pathCount, 256);
		return pathCount;
	};

	// query is stack-allocated; its destructor releases the node pool.
	dtFreeNavMesh(mesh);
}