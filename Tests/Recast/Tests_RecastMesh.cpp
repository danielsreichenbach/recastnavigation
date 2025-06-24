#include <stdio.h>
#include <string.h>

#include "catch2/catch_all.hpp"

#include "Recast.h"
#include "RecastAlloc.h"

// Helper function to create a complete setup for polygon mesh testing
static void createCompleteSetup(rcContext* ctx, rcHeightfield*& hf, rcCompactHeightfield*& chf, 
                               rcContourSet*& cset, int width = 20, int height = 20, 
                               float cellSize = 1.0f, float cellHeight = 1.0f)
{
	// Create heightfield
	hf = rcAllocHeightfield();
	hf->width = width;
	hf->height = height;
	hf->bmin[0] = 0;
	hf->bmin[1] = 0;
	hf->bmin[2] = 0;
	hf->bmax[0] = width * cellSize;
	hf->bmax[1] = 10 * cellHeight;
	hf->bmax[2] = height * cellSize;
	hf->cs = cellSize;
	hf->ch = cellHeight;
	hf->spans = (rcSpan**)rcAlloc(hf->width * hf->height * sizeof(rcSpan*), RC_ALLOC_PERM);
	hf->pools = NULL;
	hf->freelist = NULL;
	
	memset(hf->spans, 0, hf->width * hf->height * sizeof(rcSpan*));
	
	// Create a solid platform avoiding borders for better region formation
	for (int x = 3; x < width - 3; x++)
	{
		for (int z = 3; z < height - 3; z++)
		{
			rcSpan* span = (rcSpan*)rcAlloc(sizeof(rcSpan), RC_ALLOC_PERM);
			span->area = RC_WALKABLE_AREA;
			span->next = NULL;
			span->smin = 0;
			span->smax = 10;
			hf->spans[x + z * hf->width] = span;
		}
	}
	
	// Build compact heightfield
	chf = rcAllocCompactHeightfield();
	rcBuildCompactHeightfield(ctx, 5, 2, *hf, *chf);
	
	// Erode walkable area
	rcErodeWalkableArea(ctx, 2, *chf);
	
	// Build distance field - required for regions
	rcBuildDistanceField(ctx, *chf);
	
	// Build regions - required for contours
	rcBuildRegions(ctx, *chf, 0, 1, 20);
	
	// Build contours - required for polygon mesh
	cset = rcAllocContourSet();
	rcBuildContours(ctx, *chf, 0.1f, 12, *cset);
}

// Helper function to free the complete setup
static void freeCompleteSetup(rcHeightfield* hf, rcCompactHeightfield* chf, rcContourSet* cset)
{
	if (hf)
	{
		if (hf->spans)
		{
			for (int i = 0; i < hf->width * hf->height; i++)
			{
				rcSpan* span = hf->spans[i];
				while (span)
				{
					rcSpan* next = span->next;
					rcFree(span);
					span = next;
				}
			}
		}
		rcFreeHeightField(hf);
	}
	
	if (chf)
		rcFreeCompactHeightfield(chf);
		
	if (cset)
		rcFreeContourSet(cset);
}

TEST_CASE("rcBuildDistanceField", "[recast, mesh]")
{
	rcContext context;
	
	SECTION("Build distance field on simple platform")
	{
		// Create a simple heightfield with a platform
		rcHeightfield* hf = rcAllocHeightfield();
		REQUIRE(hf != NULL);
		
		const int gridSize = 10;
		const float cellSize = 1.0f;
		const float cellHeight = 1.0f;
		
		hf->width = gridSize;
		hf->height = gridSize;
		hf->bmin[0] = 0;
		hf->bmin[1] = 0;
		hf->bmin[2] = 0;
		hf->bmax[0] = gridSize * cellSize;
		hf->bmax[1] = 5.0f;
		hf->bmax[2] = gridSize * cellSize;
		hf->cs = cellSize;
		hf->ch = cellHeight;
		hf->spans = (rcSpan**)rcAlloc(hf->width * hf->height * sizeof(rcSpan*), RC_ALLOC_PERM);
		hf->pools = NULL;
		hf->freelist = NULL;
		
		memset(hf->spans, 0, hf->width * hf->height * sizeof(rcSpan*));
		
		// Create a 6x6 platform in the center
		for (int x = 2; x < 8; x++)
		{
			for (int z = 2; z < 8; z++)
			{
				rcSpan* span = (rcSpan*)rcAlloc(sizeof(rcSpan), RC_ALLOC_PERM);
				span->area = RC_WALKABLE_AREA;
				span->next = NULL;
				span->smin = 0;
				span->smax = 5;
				hf->spans[x + z * hf->width] = span;
			}
		}
		
		// Build compact heightfield
		rcCompactHeightfield* chf = rcAllocCompactHeightfield();
		REQUIRE(chf != NULL);
		
		bool result = rcBuildCompactHeightfield(&context, 3, 1, *hf, *chf);
		REQUIRE(result == true);
		
		// Build distance field
		result = rcBuildDistanceField(&context, *chf);
		REQUIRE(result == true);
		
		// After building distance field, some spans should have non-zero distances
		bool hasDistances = false;
		if (chf->dist != NULL)
		{
			for (int i = 0; i < chf->spanCount; i++)
			{
				if (chf->dist[i] > 0)
				{
					hasDistances = true;
					break;
				}
			}
		}
		REQUIRE(hasDistances == true);
		
		// Clean up
		for (int i = 0; i < hf->width * hf->height; i++)
		{
			rcFree(hf->spans[i]);
		}
		rcFreeHeightField(hf);
		rcFreeCompactHeightfield(chf);
	}
}

TEST_CASE("rcBuildRegions", "[recast, mesh]")
{
	rcContext context;
	
	SECTION("Build regions on platform")
	{
		// Create a simple heightfield with a platform
		rcHeightfield* hf = rcAllocHeightfield();
		REQUIRE(hf != NULL);
		
		const int gridSize = 15;
		const float cellSize = 1.0f;
		const float cellHeight = 1.0f;
		
		hf->width = gridSize;
		hf->height = gridSize;
		hf->bmin[0] = 0;
		hf->bmin[1] = 0;
		hf->bmin[2] = 0;
		hf->bmax[0] = gridSize * cellSize;
		hf->bmax[1] = 5.0f;
		hf->bmax[2] = gridSize * cellSize;
		hf->cs = cellSize;
		hf->ch = cellHeight;
		hf->spans = (rcSpan**)rcAlloc(hf->width * hf->height * sizeof(rcSpan*), RC_ALLOC_PERM);
		hf->pools = NULL;
		hf->freelist = NULL;
		
		memset(hf->spans, 0, hf->width * hf->height * sizeof(rcSpan*));
		
		// Create a large platform
		for (int x = 1; x < gridSize - 1; x++)
		{
			for (int z = 1; z < gridSize - 1; z++)
			{
				rcSpan* span = (rcSpan*)rcAlloc(sizeof(rcSpan), RC_ALLOC_PERM);
				span->area = RC_WALKABLE_AREA;
				span->next = NULL;
				span->smin = 0;
				span->smax = 5;
				hf->spans[x + z * hf->width] = span;
			}
		}
		
		// Build compact heightfield
		rcCompactHeightfield* chf = rcAllocCompactHeightfield();
		REQUIRE(chf != NULL);
		
		bool result = rcBuildCompactHeightfield(&context, 3, 1, *hf, *chf);
		REQUIRE(result == true);
		
		// Build distance field first (required for region building)
		result = rcBuildDistanceField(&context, *chf);
		REQUIRE(result == true);
		
		// Before building regions, regions should be 0
		bool hasRegions = false;
		for (int i = 0; i < chf->spanCount; i++)
		{
			if (chf->spans[i].reg > 0)
			{
				hasRegions = true;
				break;
			}
		}
		REQUIRE(hasRegions == false);
		
		// Build regions
		int borderSize = 0;
		int minRegionArea = 1;  // Minimum 1 cell per region
		int mergeRegionArea = 20; // Merge small regions
		result = rcBuildRegions(&context, *chf, borderSize, minRegionArea, mergeRegionArea);
		REQUIRE(result == true);
		
		// After building regions, some spans should have non-zero region IDs
		hasRegions = false;
		int maxRegion = 0;
		for (int i = 0; i < chf->spanCount; i++)
		{
			if (chf->spans[i].reg > 0)
			{
				hasRegions = true;
				if (chf->spans[i].reg > maxRegion)
					maxRegion = chf->spans[i].reg;
			}
		}
		REQUIRE(hasRegions == true);
		REQUIRE(maxRegion > 0);
		
		// Clean up
		for (int i = 0; i < hf->width * hf->height; i++)
		{
			rcFree(hf->spans[i]);
		}
		rcFreeHeightField(hf);
		rcFreeCompactHeightfield(chf);
	}
}

TEST_CASE("rcBuildPolyMesh", "[recast, mesh]")
{
	rcContext context;
	
	SECTION("Build polygon mesh from contours")
	{
		rcHeightfield* hf = NULL;
		rcCompactHeightfield* chf = NULL;
		rcContourSet* cset = NULL;
		
		// Create complete setup including contours
		createCompleteSetup(&context, hf, chf, cset);
		REQUIRE(hf != NULL);
		REQUIRE(chf != NULL);
		REQUIRE(cset != NULL);
		
		// Verify we have contours to work with
		REQUIRE(cset->nconts > 0);
		
		// Allocate polygon mesh
		rcPolyMesh* mesh = rcAllocPolyMesh();
		REQUIRE(mesh != NULL);
		
		// Build polygon mesh
		int maxVerticesPerPoly = 6; // Common value for navigation meshes
		bool result = rcBuildPolyMesh(&context, *cset, maxVerticesPerPoly, *mesh);
		REQUIRE(result == true);
		
		// Verify the mesh has reasonable properties
		REQUIRE(mesh->nverts > 0);
		REQUIRE(mesh->npolys > 0);
		REQUIRE(mesh->nvp == maxVerticesPerPoly);
		REQUIRE(mesh->verts != NULL);
		REQUIRE(mesh->polys != NULL);
		REQUIRE(mesh->regs != NULL);
		REQUIRE(mesh->areas != NULL);
		
		// Verify mesh bounds are reasonable
		REQUIRE(mesh->bmin[0] >= hf->bmin[0]);
		REQUIRE(mesh->bmin[2] >= hf->bmin[2]);
		REQUIRE(mesh->bmax[0] <= hf->bmax[0]);
		REQUIRE(mesh->bmax[2] <= hf->bmax[2]);
		
		// Verify cell size matches
		REQUIRE(mesh->cs == hf->cs);
		REQUIRE(mesh->ch == hf->ch);
		
		// Clean up
		rcFreePolyMesh(mesh);
		freeCompleteSetup(hf, chf, cset);
	}
	
	SECTION("Build polygon mesh with different vertex limits")
	{
		rcHeightfield* hf = NULL;
		rcCompactHeightfield* chf = NULL;
		rcContourSet* cset = NULL;
		
		// Create complete setup
		createCompleteSetup(&context, hf, chf, cset);
		REQUIRE(hf != NULL);
		REQUIRE(chf != NULL);
		REQUIRE(cset != NULL);
		REQUIRE(cset->nconts > 0);
		
		// Test different vertex limits
		for (int nvp = 3; nvp <= 8; nvp++)
		{
			rcPolyMesh* mesh = rcAllocPolyMesh();
			REQUIRE(mesh != NULL);
			
			bool result = rcBuildPolyMesh(&context, *cset, nvp, *mesh);
			REQUIRE(result == true);
			REQUIRE(mesh->nvp == nvp);
			
			// Verify no polygon exceeds the vertex limit
			for (int i = 0; i < mesh->npolys; i++)
			{
				const unsigned short* poly = &mesh->polys[i * 2 * nvp];
				int vertCount = 0;
				for (int j = 0; j < nvp; j++)
				{
					if (poly[j] != RC_MESH_NULL_IDX)
						vertCount++;
					else
						break;
				}
				REQUIRE(vertCount >= 3); // At least a triangle
				REQUIRE(vertCount <= nvp); // No more than max vertices
			}
			
			rcFreePolyMesh(mesh);
		}
		
		// Clean up
		freeCompleteSetup(hf, chf, cset);
	}
	
	SECTION("Empty contour set produces empty mesh")
	{
		// Create an empty contour set
		rcContourSet* emptyCset = rcAllocContourSet();
		REQUIRE(emptyCset != NULL);
		
		// Allocate polygon mesh
		rcPolyMesh* mesh = rcAllocPolyMesh();
		REQUIRE(mesh != NULL);
		
		// Build polygon mesh from empty contour set
		bool result = rcBuildPolyMesh(&context, *emptyCset, 6, *mesh);
		REQUIRE(result == true);
		
		// Mesh should be empty
		REQUIRE(mesh->nverts == 0);
		REQUIRE(mesh->npolys == 0);
		
		// Clean up
		rcFreePolyMesh(mesh);
		rcFreeContourSet(emptyCset);
	}
}