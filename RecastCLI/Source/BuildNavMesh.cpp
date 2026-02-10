#include "Recast.h"
#include "DetourNavMesh.h"
#include "DetourNavMeshBuilder.h"
#include "RecastDump.h"
#include <math.h>
#include <string.h>

// Poly area/flag definitions matching RecastDemo samples.
enum SamplePolyAreas
{
	SAMPLE_POLYAREA_GROUND,
	SAMPLE_POLYAREA_WATER,
	SAMPLE_POLYAREA_ROAD,
	SAMPLE_POLYAREA_DOOR,
	SAMPLE_POLYAREA_GRASS,
	SAMPLE_POLYAREA_JUMP
};
enum SamplePolyFlags
{
	SAMPLE_POLYFLAGS_WALK = 0x01,
	SAMPLE_POLYFLAGS_SWIM = 0x02,
	SAMPLE_POLYFLAGS_DOOR = 0x04,
	SAMPLE_POLYFLAGS_JUMP = 0x08,
	SAMPLE_POLYFLAGS_DISABLED = 0x10,
	SAMPLE_POLYFLAGS_ALL = 0xffff
};

dtNavMesh* buildNavMesh(rcContext* ctx, const float* verts, int nverts,
                        const int* tris, int ntris, const rcConfig& cfg)
{
	// Step 1. Calculate bounds and grid size are already set in cfg.

	ctx->resetTimers();
	ctx->startTimer(RC_TIMER_TOTAL);

	ctx->log(RC_LOG_PROGRESS, "Building navigation:");
	ctx->log(RC_LOG_PROGRESS, " - %d x %d cells", cfg.width, cfg.height);
	ctx->log(RC_LOG_PROGRESS, " - %.1fK verts, %.1fK tris", nverts/1000.0f, ntris/1000.0f);

	// Step 2. Rasterize input polygon soup.

	rcHeightfield* solid = rcAllocHeightfield();
	if (!solid)
	{
		ctx->log(RC_LOG_ERROR, "buildNavigation: Out of memory 'solid'.");
		return 0;
	}
	if (!rcCreateHeightfield(ctx, *solid, cfg.width, cfg.height, cfg.bmin, cfg.bmax, cfg.cs, cfg.ch))
	{
		ctx->log(RC_LOG_ERROR, "buildNavigation: Could not create solid heightfield.");
		rcFreeHeightField(solid);
		return 0;
	}

	unsigned char* triareas = new unsigned char[ntris];
	if (!triareas)
	{
		ctx->log(RC_LOG_ERROR, "buildNavigation: Out of memory 'triareas' (%d).", ntris);
		rcFreeHeightField(solid);
		return 0;
	}

	memset(triareas, 0, ntris*sizeof(unsigned char));
	rcMarkWalkableTriangles(ctx, cfg.walkableSlopeAngle, verts, nverts, tris, ntris, triareas);
	if (!rcRasterizeTriangles(ctx, verts, nverts, tris, triareas, ntris, *solid, cfg.walkableClimb))
	{
		ctx->log(RC_LOG_ERROR, "buildNavigation: Could not rasterize triangles.");
		delete [] triareas;
		rcFreeHeightField(solid);
		return 0;
	}

	delete [] triareas;

	// Step 3. Filter walkable surfaces.

	rcFilterLowHangingWalkableObstacles(ctx, cfg.walkableClimb, *solid);
	rcFilterLedgeSpans(ctx, cfg.walkableHeight, cfg.walkableClimb, *solid);
	rcFilterWalkableLowHeightSpans(ctx, cfg.walkableHeight, *solid);

	// Step 4. Partition walkable surface to simple regions.

	rcCompactHeightfield* chf = rcAllocCompactHeightfield();
	if (!chf)
	{
		ctx->log(RC_LOG_ERROR, "buildNavigation: Out of memory 'chf'.");
		rcFreeHeightField(solid);
		return 0;
	}
	if (!rcBuildCompactHeightfield(ctx, cfg.walkableHeight, cfg.walkableClimb, *solid, *chf))
	{
		ctx->log(RC_LOG_ERROR, "buildNavigation: Could not build compact data.");
		rcFreeHeightField(solid);
		rcFreeCompactHeightfield(chf);
		return 0;
	}

	rcFreeHeightField(solid);
	solid = 0;

	if (!rcErodeWalkableArea(ctx, cfg.walkableRadius, *chf))
	{
		ctx->log(RC_LOG_ERROR, "buildNavigation: Could not erode.");
		rcFreeCompactHeightfield(chf);
		return 0;
	}

	// Watershed partitioning.
	if (!rcBuildDistanceField(ctx, *chf))
	{
		ctx->log(RC_LOG_ERROR, "buildNavigation: Could not build distance field.");
		rcFreeCompactHeightfield(chf);
		return 0;
	}

	if (!rcBuildRegions(ctx, *chf, 0, cfg.minRegionArea, cfg.mergeRegionArea))
	{
		ctx->log(RC_LOG_ERROR, "buildNavigation: Could not build watershed regions.");
		rcFreeCompactHeightfield(chf);
		return 0;
	}

	// Step 5. Trace and simplify region contours.

	rcContourSet* cset = rcAllocContourSet();
	if (!cset)
	{
		ctx->log(RC_LOG_ERROR, "buildNavigation: Out of memory 'cset'.");
		rcFreeCompactHeightfield(chf);
		return 0;
	}
	if (!rcBuildContours(ctx, *chf, cfg.maxSimplificationError, cfg.maxEdgeLen, *cset))
	{
		ctx->log(RC_LOG_ERROR, "buildNavigation: Could not create contours.");
		rcFreeCompactHeightfield(chf);
		rcFreeContourSet(cset);
		return 0;
	}

	// Step 6. Build polygon mesh from contours.

	rcPolyMesh* pmesh = rcAllocPolyMesh();
	if (!pmesh)
	{
		ctx->log(RC_LOG_ERROR, "buildNavigation: Out of memory 'pmesh'.");
		rcFreeCompactHeightfield(chf);
		rcFreeContourSet(cset);
		return 0;
	}
	if (!rcBuildPolyMesh(ctx, *cset, cfg.maxVertsPerPoly, *pmesh))
	{
		ctx->log(RC_LOG_ERROR, "buildNavigation: Could not triangulate contours.");
		rcFreeCompactHeightfield(chf);
		rcFreeContourSet(cset);
		rcFreePolyMesh(pmesh);
		return 0;
	}

	// Step 7. Create detail mesh.

	rcPolyMeshDetail* dmesh = rcAllocPolyMeshDetail();
	if (!dmesh)
	{
		ctx->log(RC_LOG_ERROR, "buildNavigation: Out of memory 'pmdtl'.");
		rcFreeCompactHeightfield(chf);
		rcFreeContourSet(cset);
		rcFreePolyMesh(pmesh);
		return 0;
	}

	if (!rcBuildPolyMeshDetail(ctx, *pmesh, *chf, cfg.detailSampleDist, cfg.detailSampleMaxError, *dmesh))
	{
		ctx->log(RC_LOG_ERROR, "buildNavigation: Could not build detail mesh.");
		rcFreeCompactHeightfield(chf);
		rcFreeContourSet(cset);
		rcFreePolyMesh(pmesh);
		rcFreePolyMeshDetail(dmesh);
		return 0;
	}

	rcFreeCompactHeightfield(chf);
	rcFreeContourSet(cset);

	// Step 8. Create Detour data from Recast poly mesh.

	dtNavMesh* navMesh = 0;

	if (cfg.maxVertsPerPoly <= DT_VERTS_PER_POLYGON)
	{
		unsigned char* navData = 0;
		int navDataSize = 0;

		// Update poly flags from areas.
		for (int i = 0; i < pmesh->npolys; ++i)
		{
			if (pmesh->areas[i] == RC_WALKABLE_AREA)
				pmesh->areas[i] = SAMPLE_POLYAREA_GROUND;

			if (pmesh->areas[i] == SAMPLE_POLYAREA_GROUND ||
				pmesh->areas[i] == SAMPLE_POLYAREA_GRASS ||
				pmesh->areas[i] == SAMPLE_POLYAREA_ROAD)
			{
				pmesh->flags[i] = SAMPLE_POLYFLAGS_WALK;
			}
			else if (pmesh->areas[i] == SAMPLE_POLYAREA_WATER)
			{
				pmesh->flags[i] = SAMPLE_POLYFLAGS_SWIM;
			}
			else if (pmesh->areas[i] == SAMPLE_POLYAREA_DOOR)
			{
				pmesh->flags[i] = SAMPLE_POLYFLAGS_WALK | SAMPLE_POLYFLAGS_DOOR;
			}
		}

		dtNavMeshCreateParams params;
		memset(&params, 0, sizeof(params));
		params.verts = pmesh->verts;
		params.vertCount = pmesh->nverts;
		params.polys = pmesh->polys;
		params.polyAreas = pmesh->areas;
		params.polyFlags = pmesh->flags;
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

		if (!dtCreateNavMeshData(&params, &navData, &navDataSize))
		{
			ctx->log(RC_LOG_ERROR, "Could not build Detour navmesh.");
			rcFreePolyMesh(pmesh);
			rcFreePolyMeshDetail(dmesh);
			return 0;
		}

		navMesh = dtAllocNavMesh();
		if (!navMesh)
		{
			dtFree(navData);
			ctx->log(RC_LOG_ERROR, "Could not create Detour navmesh.");
			rcFreePolyMesh(pmesh);
			rcFreePolyMeshDetail(dmesh);
			return 0;
		}

		dtStatus status = navMesh->init(navData, navDataSize, DT_TILE_FREE_DATA);
		if (dtStatusFailed(status))
		{
			dtFree(navData);
			dtFreeNavMesh(navMesh);
			ctx->log(RC_LOG_ERROR, "Could not init Detour navmesh.");
			rcFreePolyMesh(pmesh);
			rcFreePolyMeshDetail(dmesh);
			return 0;
		}
	}
	else
	{
		ctx->log(RC_LOG_ERROR, "maxVertsPerPoly (%d) exceeds DT_VERTS_PER_POLYGON (%d).",
		         cfg.maxVertsPerPoly, DT_VERTS_PER_POLYGON);
	}

	ctx->stopTimer(RC_TIMER_TOTAL);

	duLogBuildTimes(*ctx, ctx->getAccumulatedTime(RC_TIMER_TOTAL));
	ctx->log(RC_LOG_PROGRESS, ">> Polymesh: %d vertices  %d polygons", pmesh->nverts, pmesh->npolys);

	rcFreePolyMesh(pmesh);
	rcFreePolyMeshDetail(dmesh);

	return navMesh;
}
