#include "Recast.h"
#include "DetourNavMesh.h"
#include "DetourNavMeshBuilder.h"
#include "RecastDump.h"
#include <math.h>
#include <string.h>
#include <stdio.h>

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

	// Print config for reference.
	fprintf(stderr, "\n=== PIPELINE CONFIG ===\n");
	fprintf(stderr, "  cs=%.3f ch=%.3f\n", cfg.cs, cfg.ch);
	fprintf(stderr, "  walkableSlopeAngle=%.1f walkableHeight=%d walkableClimb=%d walkableRadius=%d\n",
	        cfg.walkableSlopeAngle, cfg.walkableHeight, cfg.walkableClimb, cfg.walkableRadius);
	fprintf(stderr, "  maxEdgeLen=%d maxSimplificationError=%.3f\n", cfg.maxEdgeLen, cfg.maxSimplificationError);
	fprintf(stderr, "  minRegionArea=%d mergeRegionArea=%d\n", cfg.minRegionArea, cfg.mergeRegionArea);
	fprintf(stderr, "  maxVertsPerPoly=%d\n", cfg.maxVertsPerPoly);
	fprintf(stderr, "  detailSampleDist=%.3f detailSampleMaxError=%.3f\n", cfg.detailSampleDist, cfg.detailSampleMaxError);
	fprintf(stderr, "  bmin=(%.4f, %.4f, %.4f) bmax=(%.4f, %.4f, %.4f)\n",
	        cfg.bmin[0], cfg.bmin[1], cfg.bmin[2], cfg.bmax[0], cfg.bmax[1], cfg.bmax[2]);
	fprintf(stderr, "  grid: %d x %d\n", cfg.width, cfg.height);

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

	// Count walkable triangles.
	{
		int walkableCount = 0;
		for (int i = 0; i < ntris; ++i)
			if (triareas[i] != 0) walkableCount++;
		fprintf(stderr, "\n=== STAGE: MarkWalkableTriangles ===\n");
		fprintf(stderr, "  walkable_triangles=%d / %d\n", walkableCount, ntris);
	}

	if (!rcRasterizeTriangles(ctx, verts, nverts, tris, triareas, ntris, *solid, cfg.walkableClimb))
	{
		ctx->log(RC_LOG_ERROR, "buildNavigation: Could not rasterize triangles.");
		delete [] triareas;
		rcFreeHeightField(solid);
		return 0;
	}

	delete [] triareas;

	// Count heightfield spans after rasterization.
	{
		int spanCount = 0;
		for (int i = 0; i < solid->width * solid->height; ++i)
		{
			for (rcSpan* s = solid->spans[i]; s; s = s->next)
				spanCount++;
		}
		fprintf(stderr, "\n=== STAGE: RasterizeTriangles ===\n");
		fprintf(stderr, "  heightfield: width=%d height=%d\n", solid->width, solid->height);
		fprintf(stderr, "  span_count=%d\n", spanCount);
	}

	// Step 3. Filter walkable surfaces.

	rcFilterLowHangingWalkableObstacles(ctx, cfg.walkableClimb, *solid);
	rcFilterLedgeSpans(ctx, cfg.walkableHeight, cfg.walkableClimb, *solid);
	rcFilterWalkableLowHeightSpans(ctx, cfg.walkableHeight, *solid);

	// Count walkable spans after filtering.
	{
		int walkableSpans = 0;
		int totalSpans = 0;
		for (int i = 0; i < solid->width * solid->height; ++i)
		{
			for (rcSpan* s = solid->spans[i]; s; s = s->next)
			{
				totalSpans++;
				if (s->area != RC_NULL_AREA)
					walkableSpans++;
			}
		}
		fprintf(stderr, "\n=== STAGE: FilterWalkableSurfaces ===\n");
		fprintf(stderr, "  total_spans=%d walkable_spans=%d\n", totalSpans, walkableSpans);
	}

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

	fprintf(stderr, "\n=== STAGE: BuildCompactHeightfield ===\n");
	fprintf(stderr, "  chf: width=%d height=%d spanCount=%d\n", chf->width, chf->height, chf->spanCount);
	fprintf(stderr, "  walkableHeight=%d walkableClimb=%d\n", chf->walkableHeight, chf->walkableClimb);
	fprintf(stderr, "  maxDistance=%d maxRegions=%d\n", chf->maxDistance, chf->maxRegions);
	fprintf(stderr, "  bmin=(%.4f, %.4f, %.4f) bmax=(%.4f, %.4f, %.4f)\n",
	        chf->bmin[0], chf->bmin[1], chf->bmin[2], chf->bmax[0], chf->bmax[1], chf->bmax[2]);
	fprintf(stderr, "  cs=%.4f ch=%.4f\n", chf->cs, chf->ch);

	if (!rcErodeWalkableArea(ctx, cfg.walkableRadius, *chf))
	{
		ctx->log(RC_LOG_ERROR, "buildNavigation: Could not erode.");
		rcFreeCompactHeightfield(chf);
		return 0;
	}

	// Count spans after erosion.
	{
		int walkableAfterErosion = 0;
		for (int i = 0; i < chf->spanCount; ++i)
		{
			if (chf->areas[i] != RC_NULL_AREA)
				walkableAfterErosion++;
		}
		fprintf(stderr, "\n=== STAGE: ErodeWalkableArea ===\n");
		fprintf(stderr, "  walkable_spans_after_erosion=%d / %d\n", walkableAfterErosion, chf->spanCount);
	}

	// Watershed partitioning.
	if (!rcBuildDistanceField(ctx, *chf))
	{
		ctx->log(RC_LOG_ERROR, "buildNavigation: Could not build distance field.");
		rcFreeCompactHeightfield(chf);
		return 0;
	}

	fprintf(stderr, "\n=== STAGE: BuildDistanceField ===\n");
	fprintf(stderr, "  maxDistance=%d\n", chf->maxDistance);

	// Print distance field histogram.
	{
		int distHist[32] = {};
		for (int i = 0; i < chf->spanCount; ++i)
		{
			if (chf->areas[i] != RC_NULL_AREA)
			{
				int bucket = chf->dist[i] / 2;
				if (bucket > 31) bucket = 31;
				distHist[bucket]++;
			}
		}
		fprintf(stderr, "  distance_histogram (bucket=dist/2):");
		for (int i = 0; i < 32; ++i)
		{
			if (distHist[i] > 0)
				fprintf(stderr, " [%d]=%d", i, distHist[i]);
		}
		fprintf(stderr, "\n");
	}

	if (!rcBuildRegions(ctx, *chf, 0, cfg.minRegionArea, cfg.mergeRegionArea))
	{
		ctx->log(RC_LOG_ERROR, "buildNavigation: Could not build watershed regions.");
		rcFreeCompactHeightfield(chf);
		return 0;
	}

	fprintf(stderr, "\n=== STAGE: BuildRegions ===\n");
	fprintf(stderr, "  maxRegions=%d\n", chf->maxRegions);

	// Count spans per region.
	{
		int regionCounts[1024] = {};
		int maxReg = chf->maxRegions < 1024 ? chf->maxRegions : 1024;
		for (int i = 0; i < chf->spanCount; ++i)
		{
			unsigned short reg = chf->spans[i].reg;
			if (reg > 0 && reg < (unsigned short)maxReg)
				regionCounts[reg]++;
		}
		fprintf(stderr, "  region_span_counts:");
		for (int i = 1; i < maxReg; ++i)
		{
			if (regionCounts[i] > 0)
				fprintf(stderr, " [%d]=%d", i, regionCounts[i]);
		}
		fprintf(stderr, "\n");

		// Count null-region spans.
		int nullRegSpans = 0;
		for (int i = 0; i < chf->spanCount; ++i)
		{
			if (chf->spans[i].reg == 0)
				nullRegSpans++;
		}
		fprintf(stderr, "  null_region_spans=%d\n", nullRegSpans);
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

	fprintf(stderr, "\n=== STAGE: BuildContours ===\n");
	fprintf(stderr, "  nconts=%d\n", cset->nconts);
	fprintf(stderr, "  bmin=(%.4f, %.4f, %.4f) bmax=(%.4f, %.4f, %.4f)\n",
	        cset->bmin[0], cset->bmin[1], cset->bmin[2], cset->bmax[0], cset->bmax[1], cset->bmax[2]);
	fprintf(stderr, "  cs=%.4f ch=%.4f\n", cset->cs, cset->ch);
	{
		int totalVerts = 0;
		int totalRawVerts = 0;
		int maxContourVerts = 0;
		int maxContourRawVerts = 0;
		for (int i = 0; i < cset->nconts; ++i)
		{
			totalVerts += cset->conts[i].nverts;
			totalRawVerts += cset->conts[i].nrverts;
			if (cset->conts[i].nverts > maxContourVerts)
				maxContourVerts = cset->conts[i].nverts;
			if (cset->conts[i].nrverts > maxContourRawVerts)
				maxContourRawVerts = cset->conts[i].nrverts;
		}
		fprintf(stderr, "  total_simplified_verts=%d total_raw_verts=%d\n", totalVerts, totalRawVerts);
		fprintf(stderr, "  max_contour_simplified_verts=%d max_contour_raw_verts=%d\n",
		        maxContourVerts, maxContourRawVerts);

		// Print per-contour details.
		fprintf(stderr, "  contour_details:\n");
		for (int i = 0; i < cset->nconts; ++i)
		{
			fprintf(stderr, "    [%d] reg=%d area=%d nverts=%d nrverts=%d\n",
			        i, cset->conts[i].reg, cset->conts[i].area,
			        cset->conts[i].nverts, cset->conts[i].nrverts);
		}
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

	fprintf(stderr, "\n=== STAGE: BuildPolyMesh ===\n");
	fprintf(stderr, "  nverts=%d npolys=%d nvp=%d\n", pmesh->nverts, pmesh->npolys, pmesh->nvp);
	fprintf(stderr, "  bmin=(%.4f, %.4f, %.4f) bmax=(%.4f, %.4f, %.4f)\n",
	        pmesh->bmin[0], pmesh->bmin[1], pmesh->bmin[2], pmesh->bmax[0], pmesh->bmax[1], pmesh->bmax[2]);
	fprintf(stderr, "  cs=%.4f ch=%.4f borderSize=%d maxEdgeError=%.4f\n",
	        pmesh->cs, pmesh->ch, pmesh->borderSize, pmesh->maxEdgeError);

	// Count polygons by vertex count.
	{
		int polyByVertCount[7] = {};
		for (int i = 0; i < pmesh->npolys; ++i)
		{
			const unsigned short* p = &pmesh->polys[i * 2 * pmesh->nvp];
			int vertCount = 0;
			for (int j = 0; j < pmesh->nvp; ++j)
			{
				if (p[j] == RC_MESH_NULL_IDX) break;
				vertCount++;
			}
			if (vertCount >= 3 && vertCount <= 6)
				polyByVertCount[vertCount]++;
		}
		fprintf(stderr, "  polys_by_vert_count:");
		for (int i = 3; i <= 6; ++i)
		{
			if (polyByVertCount[i] > 0)
				fprintf(stderr, " [%d-gon]=%d", i, polyByVertCount[i]);
		}
		fprintf(stderr, "\n");
	}

	// Count unique regions in polymesh.
	{
		int regionSet[1024] = {};
		for (int i = 0; i < pmesh->npolys; ++i)
		{
			unsigned short reg = pmesh->regs[i];
			if (reg < 1024)
				regionSet[reg]++;
		}
		fprintf(stderr, "  poly_region_counts:");
		int numRegions = 0;
		for (int i = 0; i < 1024; ++i)
		{
			if (regionSet[i] > 0)
			{
				fprintf(stderr, " [%d]=%d", i, regionSet[i]);
				numRegions++;
			}
		}
		fprintf(stderr, "\n  unique_regions=%d\n", numRegions);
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

	fprintf(stderr, "\n=== STAGE: BuildPolyMeshDetail ===\n");
	fprintf(stderr, "  nmeshes=%d nverts=%d ntris=%d\n", dmesh->nmeshes, dmesh->nverts, dmesh->ntris);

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

		fprintf(stderr, "\n=== STAGE: CreateNavMeshData ===\n");
		fprintf(stderr, "  navDataSize=%d bytes\n", navDataSize);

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

	fprintf(stderr, "\n");
	duLogBuildTimes(*ctx, ctx->getAccumulatedTime(RC_TIMER_TOTAL));
	ctx->log(RC_LOG_PROGRESS, ">> Polymesh: %d vertices  %d polygons", pmesh->nverts, pmesh->npolys);

	rcFreePolyMesh(pmesh);
	rcFreePolyMeshDetail(dmesh);

	return navMesh;
}
