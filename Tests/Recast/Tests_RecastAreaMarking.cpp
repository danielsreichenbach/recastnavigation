#include <stdio.h>
#include <string.h>
// MSVC only exposes M_PI from <math.h> when _USE_MATH_DEFINES is set first.
#if defined(_MSC_VER)
#define _USE_MATH_DEFINES
#endif
#include <math.h>
#include <algorithm>

#include "catch2/catch_all.hpp"

#include "Recast.h"
#include "RecastAlloc.h"

// Helper function to create a simple flat heightfield for testing area marking
static void createFlatHeightfield(rcContext* ctx, rcHeightfield*& hf, rcCompactHeightfield*& chf,
                                  int width = 20, int height = 20, float cellSize = 1.0f, float cellHeight = 1.0f)
{
	// Create heightfield
	hf = rcAllocHeightfield();
	hf->width = width;
	hf->height = height;
	hf->bmin[0] = 0;
	hf->bmin[1] = 0;
	hf->bmin[2] = 0;
	hf->bmax[0] = width * cellSize;
	hf->bmax[1] = 5.0f;
	hf->bmax[2] = height * cellSize;
	hf->cs = cellSize;
	hf->ch = cellHeight;
	hf->spans = (rcSpan**)rcAlloc(hf->width * hf->height * sizeof(rcSpan*), RC_ALLOC_PERM);
	hf->pools = NULL;
	hf->freelist = NULL;
	
	memset(hf->spans, 0, hf->width * hf->height * sizeof(rcSpan*));
	
	// Create a flat surface across the entire heightfield
	for (int x = 0; x < width; x++)
	{
		for (int z = 0; z < height; z++)
		{
			rcSpan* span = (rcSpan*)rcAlloc(sizeof(rcSpan), RC_ALLOC_PERM);
			span->area = RC_WALKABLE_AREA;
			span->next = NULL;
			span->smin = 0;
			span->smax = 5; // 1 meter high at cellHeight=1.0
			hf->spans[x + z * hf->width] = span;
		}
	}
	
	// Build compact heightfield
	chf = rcAllocCompactHeightfield();
	rcBuildCompactHeightfield(ctx, 3, 1, *hf, *chf);
}

// Helper to free heightfield resources
static void freeHeightfield(rcHeightfield* hf, rcCompactHeightfield* chf)
{
	if (hf && hf->spans)
	{
		for (int i = 0; i < hf->width * hf->height; i++)
		{
			rcFree(hf->spans[i]);
		}
		rcFreeHeightField(hf);
	}
	if (chf)
		rcFreeCompactHeightfield(chf);
}

TEST_CASE("rcOffsetPoly", "[recast, area]")
{
	SECTION("Offset simple square polygon")
	{
		// Create a 2x2 square centered at origin
		float verts[] = {
			-1.0f, 0.0f, -1.0f,  // Bottom-left
			 1.0f, 0.0f, -1.0f,  // Bottom-right
			 1.0f, 0.0f,  1.0f,  // Top-right
			-1.0f, 0.0f,  1.0f   // Top-left
		};
		int numVerts = 4;
		
		float outVerts[24]; // Allow for up to 8 vertices (2 * input)
		int maxOutVerts = 8;
		
		// Test positive offset (expand)
		float offset = 0.5f;
		int resultVerts = rcOffsetPoly(verts, numVerts, offset, outVerts, maxOutVerts);
		
		// Should successfully create offset polygon
		REQUIRE(resultVerts > 0);
		REQUIRE(resultVerts <= maxOutVerts);
		
		// For a square with positive offset, all output vertices should be further from center
		for (int i = 0; i < resultVerts; i++)
		{
			float x = outVerts[i * 3 + 0];
			float z = outVerts[i * 3 + 2];
			float distFromCenter = sqrtf(x*x + z*z);
			
			// Should be further than the original square's corner distance (sqrt(2) ≈ 1.414)
			REQUIRE(distFromCenter > 1.4f);
		}
		
	}
	
	SECTION("Offset simple triangle")
	{
		// Create a triangle
		float verts[] = {
			0.0f, 0.0f, -1.0f,   // Bottom
			1.0f, 0.0f,  1.0f,   // Top-right
			-1.0f, 0.0f, 1.0f    // Top-left
		};
		int numVerts = 3;
		
		float outVerts[18]; // Allow for up to 6 vertices
		int maxOutVerts = 6;
		
		float offset = 0.3f;
		int resultVerts = rcOffsetPoly(verts, numVerts, offset, outVerts, maxOutVerts);
		
		REQUIRE(resultVerts > 0);
		REQUIRE(resultVerts >= numVerts); // Should have at least as many vertices
	}
	
	SECTION("Negative offset (shrink)")
	{
		// Create a large square that can be shrunk
		float verts[] = {
			-3.0f, 0.0f, -3.0f,
			 3.0f, 0.0f, -3.0f,
			 3.0f, 0.0f,  3.0f,
			-3.0f, 0.0f,  3.0f
		};
		int numVerts = 4;
		
		float outVerts[24];
		int maxOutVerts = 8;
		
		// Shrink by 1 unit
		float offset = -1.0f;
		int resultVerts = rcOffsetPoly(verts, numVerts, offset, outVerts, maxOutVerts);
		
		REQUIRE(resultVerts > 0);
		
		// All vertices should be closer to center than original
		for (int i = 0; i < resultVerts; i++)
		{
			float x = outVerts[i * 3 + 0];
			float z = outVerts[i * 3 + 2];
			float distFromCenter = sqrtf(x*x + z*z);
			
			// Should be closer than original corner distance (sqrt(18) ≈ 4.24)
			REQUIRE(distFromCenter < 4.0f);
		}
		
	}
	
	SECTION("Insufficient output buffer")
	{
		float verts[] = {
			-1.0f, 0.0f, -1.0f,
			 1.0f, 0.0f, -1.0f,
			 1.0f, 0.0f,  1.0f,
			-1.0f, 0.0f,  1.0f
		};
		int numVerts = 4;
		
		float outVerts[9]; // Only room for 3 vertices
		int maxOutVerts = 3;
		
		float offset = 0.5f;
		int resultVerts = rcOffsetPoly(verts, numVerts, offset, outVerts, maxOutVerts);
		
		// Should return 0 when insufficient space
		REQUIRE(resultVerts == 0);
	}
}

TEST_CASE("rcMarkCylinderArea", "[recast, area]")
{
	rcContext context;
	
	SECTION("Mark cylinder area on flat surface")
	{
		rcHeightfield* hf = NULL;
		rcCompactHeightfield* chf = NULL;
		
		createFlatHeightfield(&context, hf, chf, 20, 20, 1.0f, 1.0f);
		REQUIRE(hf != NULL);
		REQUIRE(chf != NULL);
		
		// Count initial walkable areas
		int initialWalkableCount = 0;
		for (int i = 0; i < chf->spanCount; i++)
		{
			if (chf->areas[i] == RC_WALKABLE_AREA)
				initialWalkableCount++;
		}
		
		
		// Mark a cylinder at center of heightfield - position Y needs to intersect the spans
		float position[3] = {10.0f, 5.0f, 10.0f}; // Center at (10,10) at span level
		float radius = 3.0f;
		float height = 200.0f; // Large enough to cover the span height
		unsigned char areaId = 5;
		
		rcMarkCylinderArea(&context, position, radius, height, areaId, *chf);
		
		// Count marked areas and verify they form a circular pattern
		int markedCount = 0;
		int stillWalkableCount = 0;
		
		for (int z = 0; z < chf->height; z++)
		{
			for (int x = 0; x < chf->width; x++)
			{
				const rcCompactCell& cell = chf->cells[x + z * chf->width];
				if (cell.index != RC_NOT_CONNECTED)
				{
					for (unsigned int i = 0; i < cell.count; i++)
					{
						unsigned char area = chf->areas[cell.index + i];
						if (area == areaId)
						{
							markedCount++;
							
							// Verify this cell is within the cylinder
							float cellCenterX = (x + 0.5f) * chf->cs + chf->bmin[0];
							float cellCenterZ = (z + 0.5f) * chf->cs + chf->bmin[2];
							float distanceFromCenter = sqrtf(powf(cellCenterX - position[0], 2) + 
															 powf(cellCenterZ - position[2], 2));
							
							// Should be within radius (allowing some tolerance for cell boundaries)
							REQUIRE(distanceFromCenter <= radius + chf->cs * 0.7f);
						}
						else if (area == RC_WALKABLE_AREA)
						{
							stillWalkableCount++;
						}
					}
				}
			}
		}
		
		// Should have marked some cells
		REQUIRE(markedCount > 0);
		
		// Rough check: cylinder area should be approximately π * r² / cellSize²
		float expectedArea = M_PI * radius * radius;
		float cellArea = chf->cs * chf->cs;
		int expectedCells = (int)(expectedArea / cellArea);
		
		// Allow significant tolerance due to discretization
		REQUIRE(markedCount >= expectedCells * 0.5f);
		REQUIRE(markedCount <= expectedCells * 1.5f);
		
		// Clean up
		freeHeightfield(hf, chf);
	}
	
	SECTION("Cylinder with height constraints")
	{
		rcHeightfield* hf = NULL;
		rcCompactHeightfield* chf = NULL;
		
		createFlatHeightfield(&context, hf, chf, 10, 10, 1.0f, 0.5f);
		
		// Mark cylinder that's above the surface (should mark nothing)
		float position[3] = {5.0f, 300.0f, 5.0f}; // High above surface (spans end ~260)
		float radius = 2.0f;
		float height = 1.0f;
		unsigned char areaId = 7;
		
		rcMarkCylinderArea(&context, position, radius, height, areaId, *chf);
		
		// Should mark no cells since cylinder is above the surface
		int markedCount = 0;
		for (int i = 0; i < chf->spanCount; i++)
		{
			if (chf->areas[i] == areaId)
				markedCount++;
		}
		
		REQUIRE(markedCount == 0);
		
		freeHeightfield(hf, chf);
	}
}

TEST_CASE("rcMarkConvexPolyArea", "[recast, area]")
{
	rcContext context;
	
	SECTION("Mark triangular area")
	{
		rcHeightfield* hf = NULL;
		rcCompactHeightfield* chf = NULL;
		
		createFlatHeightfield(&context, hf, chf, 15, 15, 1.0f, 1.0f);
		REQUIRE(hf != NULL);
		REQUIRE(chf != NULL);
		
		// Create a triangle in world coordinates
		float verts[] = {
			5.0f, 0.0f, 5.0f,   // Bottom vertex
			10.0f, 0.0f, 12.0f, // Top-right vertex
			2.0f, 0.0f, 12.0f   // Top-left vertex
		};
		int numVerts = 3;
		float minY = 0.0f;    // Below surface spans
		float maxY = 300.0f;  // Above surface spans
		unsigned char areaId = 8;
		
		rcMarkConvexPolyArea(&context, verts, numVerts, minY, maxY, areaId, *chf);
		
		// Count marked cells and verify they're within the triangle
		int markedCount = 0;
		for (int z = 0; z < chf->height; z++)
		{
			for (int x = 0; x < chf->width; x++)
			{
				const rcCompactCell& cell = chf->cells[x + z * chf->width];
				if (cell.index != RC_NOT_CONNECTED)
				{
					if (chf->areas[cell.index] == areaId)
					{
						markedCount++;
						
						// Verify cell is within triangle bounds
						float cellX = (x + 0.5f) * chf->cs + chf->bmin[0];
						float cellZ = (z + 0.5f) * chf->cs + chf->bmin[2];
						
						// Should be within the bounding box of the triangle at minimum
						REQUIRE(cellX >= 2.0f);
						REQUIRE(cellX <= 10.0f);
						REQUIRE(cellZ >= 5.0f);
						REQUIRE(cellZ <= 12.0f);
						
					}
				}
			}
		}
		
		REQUIRE(markedCount > 0);
		
		freeHeightfield(hf, chf);
	}
	
	SECTION("Mark rectangular area")
	{
		rcHeightfield* hf = NULL;
		rcCompactHeightfield* chf = NULL;
		
		createFlatHeightfield(&context, hf, chf, 20, 20, 1.0f, 1.0f);
		
		// Create a 4x6 rectangle
		float verts[] = {
			6.0f, 0.0f, 7.0f,   // Bottom-left
			10.0f, 0.0f, 7.0f,  // Bottom-right
			10.0f, 0.0f, 13.0f, // Top-right
			6.0f, 0.0f, 13.0f   // Top-left
		};
		int numVerts = 4;
		float minY = 0.0f;
		float maxY = 300.0f;
		unsigned char areaId = 9;
		
		rcMarkConvexPolyArea(&context, verts, numVerts, minY, maxY, areaId, *chf);
		
		int markedCount = 0;
		for (int i = 0; i < chf->spanCount; i++)
		{
			if (chf->areas[i] == areaId)
				markedCount++;
		}
		
		REQUIRE(markedCount > 0);
		
		// Rectangle is 4x6 = 24 world units, each cell is 1x1, so expect ~24 cells
		REQUIRE(markedCount >= 20);  // Allow some tolerance
		REQUIRE(markedCount <= 30);
		
		
		freeHeightfield(hf, chf);
	}
	
	SECTION("Height filtering")
	{
		rcHeightfield* hf = NULL;
		rcCompactHeightfield* chf = NULL;
		
		createFlatHeightfield(&context, hf, chf, 10, 10, 1.0f, 1.0f);
		
		// Rectangle with height range that doesn't include the surface
		float verts[] = {
			3.0f, 0.0f, 3.0f,
			7.0f, 0.0f, 3.0f,
			7.0f, 0.0f, 7.0f,
			3.0f, 0.0f, 7.0f
		};
		int numVerts = 4;
		float minY = 300.0f;  // Above the surface spans (spans end ~260)
		float maxY = 400.0f;
		unsigned char areaId = 10;
		
		rcMarkConvexPolyArea(&context, verts, numVerts, minY, maxY, areaId, *chf);
		
		// Should mark no cells since height range is above surface
		int markedCount = 0;
		for (int i = 0; i < chf->spanCount; i++)
		{
			if (chf->areas[i] == areaId)
				markedCount++;
		}
		
		REQUIRE(markedCount == 0);
		
		freeHeightfield(hf, chf);
	}
}