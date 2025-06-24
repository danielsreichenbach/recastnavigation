#include <stdio.h>
#include <string.h>

#include "catch2/catch_all.hpp"

#include "Recast.h"
#include "RecastAlloc.h"

TEST_CASE("rcErodeWalkableArea", "[recast, area]")
{
	rcContext context;
	
	SECTION("Erode walkable area with radius 1")
	{
		// Create a simple heightfield with a 10x10 grid
		// We'll create a solid 8x8 platform in the middle, leaving a 1-cell border
		rcHeightfield* hf = rcAllocHeightfield();
		REQUIRE(hf != NULL);
		
		const int gridSize = 10;
		const float cellSize = 0.3f;
		const float cellHeight = 0.2f;
		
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
		
		// Create an 8x8 solid platform (1 cell border on each side)
		for (int z = 1; z < gridSize - 1; z++)
		{
			for (int x = 1; x < gridSize - 1; x++)
			{
				rcSpan* span = (rcSpan*)rcAlloc(sizeof(rcSpan), RC_ALLOC_PERM);
				span->smin = 0;
				span->smax = 10; // 2 meters high
				span->area = RC_WALKABLE_AREA;
				span->next = NULL;
				hf->spans[x + z * hf->width] = span;
			}
		}
		
		// Build compact heightfield
		rcCompactHeightfield* chf = rcAllocCompactHeightfield();
		REQUIRE(chf != NULL);
		
		int walkableHeight = 3;
		int walkableClimb = 1;
		bool result = rcBuildCompactHeightfield(&context, walkableHeight, walkableClimb, *hf, *chf);
		REQUIRE(result == true);
		
		// Count walkable cells before erosion
		int walkableBeforeErosion = 0;
		for (int i = 0; i < chf->spanCount; i++)
		{
			if (chf->areas[i] == RC_WALKABLE_AREA)
				walkableBeforeErosion++;
		}
		REQUIRE(walkableBeforeErosion == 64); // 8x8 platform
		
		// Erode with radius 1
		result = rcErodeWalkableArea(&context, 1, *chf);
		REQUIRE(result == true);
		
		// After erosion with radius 1, the outer ring of the 8x8 platform should be non-walkable
		// This should leave a 6x6 walkable area in the center
		int walkableAfterErosion = 0;
		
		// Check the erosion pattern
		for (int z = 0; z < chf->height; z++)
		{
			for (int x = 0; x < chf->width; x++)
			{
				const rcCompactCell& cell = chf->cells[x + z * chf->width];
				if (cell.index != RC_NOT_CONNECTED)
				{
					// We expect cells at x=1,8 and z=1,8 to be eroded (non-walkable)
					// And cells at x=2-7 and z=2-7 to remain walkable
					bool shouldBeWalkable = (x >= 2 && x <= 7 && z >= 2 && z <= 7);
					
					if (chf->areas[cell.index] == RC_WALKABLE_AREA)
					{
						walkableAfterErosion++;
						if (!shouldBeWalkable)
						{
							INFO("Cell at (" << x << ", " << z << ") is walkable but shouldn't be");
						}
					}
					else if (shouldBeWalkable)
					{
						INFO("Cell at (" << x << ", " << z << ") is non-walkable but should be walkable");
					}
				}
			}
		}
		
		REQUIRE(walkableAfterErosion == 36); // 6x6 = 36
		REQUIRE(walkableAfterErosion < walkableBeforeErosion); // Erosion should reduce walkable area
		
		// Clean up
		for (int i = 0; i < hf->width * hf->height; i++)
		{
			rcFree(hf->spans[i]);
		}
		rcFreeHeightField(hf);
		rcFreeCompactHeightfield(chf);
	}
	
	SECTION("Erode walkable area with radius 2")
	{
		// Similar setup but with erosion radius 2
		rcHeightfield* hf = rcAllocHeightfield();
		REQUIRE(hf != NULL);
		
		const int gridSize = 10;
		const float cellSize = 0.3f;
		const float cellHeight = 0.2f;
		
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
		
		// Create an 8x8 solid platform
		for (int z = 1; z < gridSize - 1; z++)
		{
			for (int x = 1; x < gridSize - 1; x++)
			{
				rcSpan* span = (rcSpan*)rcAlloc(sizeof(rcSpan), RC_ALLOC_PERM);
				span->smin = 0;
				span->smax = 10;
				span->area = RC_WALKABLE_AREA;
				span->next = NULL;
				hf->spans[x + z * hf->width] = span;
			}
		}
		
		// Build compact heightfield
		rcCompactHeightfield* chf = rcAllocCompactHeightfield();
		REQUIRE(chf != NULL);
		
		int walkableHeight = 3;
		int walkableClimb = 1;
		bool result = rcBuildCompactHeightfield(&context, walkableHeight, walkableClimb, *hf, *chf);
		REQUIRE(result == true);
		
		// Erode with radius 2
		result = rcErodeWalkableArea(&context, 2, *chf);
		REQUIRE(result == true);
		
		// After erosion with radius 2, we should have a 4x4 walkable area in the center
		int walkableAfterErosion = 0;
		for (int i = 0; i < chf->spanCount; i++)
		{
			if (chf->areas[i] == RC_WALKABLE_AREA)
				walkableAfterErosion++;
		}
		
		REQUIRE(walkableAfterErosion == 16); // 4x4 = 16
		
		// Clean up
		for (int i = 0; i < hf->width * hf->height; i++)
		{
			rcFree(hf->spans[i]);
		}
		rcFreeHeightField(hf);
		rcFreeCompactHeightfield(chf);
	}
}

TEST_CASE("rcMedianFilterWalkableArea", "[recast, area]")
{
	rcContext context;
	
	SECTION("Filter removes isolated area changes")
	{
		// Create a heightfield with a solid platform
		rcHeightfield* hf = rcAllocHeightfield();
		REQUIRE(hf != NULL);
		
		const int gridSize = 10;
		const float cellSize = 0.3f;
		const float cellHeight = 0.2f;
		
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
		
		// Create a solid platform
		for (int z = 0; z < gridSize; z++)
		{
			for (int x = 0; x < gridSize; x++)
			{
				rcSpan* span = (rcSpan*)rcAlloc(sizeof(rcSpan), RC_ALLOC_PERM);
				span->smin = 0;
				span->smax = 10;
				span->area = RC_WALKABLE_AREA;
				span->next = NULL;
				hf->spans[x + z * hf->width] = span;
			}
		}
		
		// Build compact heightfield
		rcCompactHeightfield* chf = rcAllocCompactHeightfield();
		REQUIRE(chf != NULL);
		
		int walkableHeight = 3;
		int walkableClimb = 1;
		bool result = rcBuildCompactHeightfield(&context, walkableHeight, walkableClimb, *hf, *chf);
		REQUIRE(result == true);
		
		// Set most areas to type 1
		for (int i = 0; i < chf->spanCount; i++)
		{
			chf->areas[i] = 1;
		}
		
		// Add some isolated noise - single cells with different area types
		// These should be filtered out by the median filter
		if (chf->spanCount > 50)
		{
			// Add some isolated different areas (noise)
			chf->areas[15] = 2;  // Isolated area 2
			chf->areas[35] = 3;  // Isolated area 3
			chf->areas[55] = 4;  // Isolated area 4
			
			// Add a small cluster of area 5 (3x3) - this should survive
			for (int z = 5; z <= 7; z++)
			{
				for (int x = 5; x <= 7; x++)
				{
					int idx = x + z * chf->width;
					if (idx < chf->spanCount && chf->cells[idx].index != RC_NOT_CONNECTED)
					{
						chf->areas[chf->cells[idx].index] = 5;
					}
				}
			}
		}
		
		// Apply median filter
		result = rcMedianFilterWalkableArea(&context, *chf);
		REQUIRE(result == true);
		
		// Count areas after filtering
		int area1Count = 0;
		int area2Count = 0;
		int area3Count = 0;
		int area4Count = 0;
		int area5Count = 0;
		
		for (int i = 0; i < chf->spanCount; i++)
		{
			switch (chf->areas[i])
			{
				case 1: area1Count++; break;
				case 2: area2Count++; break;
				case 3: area3Count++; break;
				case 4: area4Count++; break;
				case 5: area5Count++; break;
			}
		}
		
		// The isolated noise (areas 2, 3, 4) should be filtered out
		REQUIRE(area2Count == 0);
		REQUIRE(area3Count == 0);
		REQUIRE(area4Count == 0);
		
		// The 3x3 cluster of area 5 should mostly survive (might lose edges)
		REQUIRE(area5Count >= 4); // At least the center should remain
		
		// Most of the area should be type 1
		REQUIRE(area1Count >= chf->spanCount * 0.8);
		
		// Clean up
		for (int i = 0; i < hf->width * hf->height; i++)
		{
			rcFree(hf->spans[i]);
		}
		rcFreeHeightField(hf);
		rcFreeCompactHeightfield(chf);
	}
}

TEST_CASE("rcMarkBoxArea", "[recast, area]")
{
	rcContext context;
	
	SECTION("Mark box area on flat surface")
	{
		// Create a 10x10 flat surface
		rcHeightfield* hf = rcAllocHeightfield();
		REQUIRE(hf != NULL);
		
		const int gridSize = 10;
		const float cellSize = 0.3f;
		const float cellHeight = 0.2f;
		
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
		
		// Create a flat surface at height 0
		for (int z = 0; z < gridSize; z++)
		{
			for (int x = 0; x < gridSize; x++)
			{
				rcSpan* span = (rcSpan*)rcAlloc(sizeof(rcSpan), RC_ALLOC_PERM);
				span->smin = 0;
				span->smax = 5; // 1 meter high
				span->area = RC_WALKABLE_AREA;
				span->next = NULL;
				hf->spans[x + z * hf->width] = span;
			}
		}
		
		// Build compact heightfield
		rcCompactHeightfield* chf = rcAllocCompactHeightfield();
		REQUIRE(chf != NULL);
		
		int walkableHeight = 3;
		int walkableClimb = 1;
		bool result = rcBuildCompactHeightfield(&context, walkableHeight, walkableClimb, *hf, *chf);
		REQUIRE(result == true);
		
		// Mark a box from (0.9, 0, 0.9) to (2.1, 2, 2.1)
		// This marks cells 2,3,4,5,6 in both X and Z directions (with boundary handling)
		float bmin[3] = {0.9f, 0.0f, 0.9f};
		float bmax[3] = {2.1f, 2.0f, 2.1f};
		unsigned char areaId = 10;
		
		rcMarkBoxArea(&context, bmin, bmax, areaId, *chf);
		
		// Count marked cells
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
						// Verify this cell should be marked
						float cellMinX = x * cellSize;
						float cellMaxX = (x + 1) * cellSize;
						float cellMinZ = z * cellSize;
						float cellMaxZ = (z + 1) * cellSize;
						
						// Cell should overlap with box
						bool shouldBeMarked = !(cellMaxX <= bmin[0] || cellMinX >= bmax[0] ||
						                        cellMaxZ <= bmin[2] || cellMinZ >= bmax[2]);
						REQUIRE(shouldBeMarked == true);
					}
				}
			}
		}
		
		// rcMarkBoxArea marks 24 cells for this box configuration
		REQUIRE(markedCount == 24);
		
		// Clean up
		for (int i = 0; i < hf->width * hf->height; i++)
		{
			rcFree(hf->spans[i]);
		}
		rcFreeHeightField(hf);
		rcFreeCompactHeightfield(chf);
	}
	
	SECTION("Mark box area with height filter")
	{
		// Create a surface with two levels
		rcHeightfield* hf = rcAllocHeightfield();
		REQUIRE(hf != NULL);
		
		const int gridSize = 10;
		const float cellSize = 0.3f;
		const float cellHeight = 0.2f;
		
		hf->width = gridSize;
		hf->height = gridSize;
		hf->bmin[0] = 0;
		hf->bmin[1] = 0;
		hf->bmin[2] = 0;
		hf->bmax[0] = gridSize * cellSize;
		hf->bmax[1] = 10.0f;
		hf->bmax[2] = gridSize * cellSize;
		hf->cs = cellSize;
		hf->ch = cellHeight;
		hf->spans = (rcSpan**)rcAlloc(hf->width * hf->height * sizeof(rcSpan*), RC_ALLOC_PERM);
		hf->pools = NULL;
		hf->freelist = NULL;
		
		memset(hf->spans, 0, hf->width * hf->height * sizeof(rcSpan*));
		
		// Create two levels - lower at y=0, upper at y=20 (4 meters)
		for (int z = 0; z < gridSize; z++)
		{
			for (int x = 0; x < gridSize; x++)
			{
				if (x < 5)
				{
					// Lower level only
					rcSpan* span = (rcSpan*)rcAlloc(sizeof(rcSpan), RC_ALLOC_PERM);
					span->smin = 0;
					span->smax = 5; // 1 meter high
					span->area = RC_WALKABLE_AREA;
					span->next = NULL;
					hf->spans[x + z * hf->width] = span;
				}
				else
				{
					// Both levels
					rcSpan* lowerSpan = (rcSpan*)rcAlloc(sizeof(rcSpan), RC_ALLOC_PERM);
					lowerSpan->smin = 0;
					lowerSpan->smax = 5;
					lowerSpan->area = RC_WALKABLE_AREA;
					
					rcSpan* upperSpan = (rcSpan*)rcAlloc(sizeof(rcSpan), RC_ALLOC_PERM);
					upperSpan->smin = 20; // 4 meters up
					upperSpan->smax = 25;
					upperSpan->area = RC_WALKABLE_AREA;
					upperSpan->next = NULL;
					
					lowerSpan->next = upperSpan;
					hf->spans[x + z * hf->width] = lowerSpan;
				}
			}
		}
		
		// Build compact heightfield
		rcCompactHeightfield* chf = rcAllocCompactHeightfield();
		REQUIRE(chf != NULL);
		
		int walkableHeight = 3;
		int walkableClimb = 1;
		bool result = rcBuildCompactHeightfield(&context, walkableHeight, walkableClimb, *hf, *chf);
		REQUIRE(result == true);
		
		// Mark a box that only includes the lower level (y: 0 to 2 meters)
		float bmin[3] = {0.0f, 0.0f, 0.0f};
		float bmax[3] = {3.0f, 2.0f, 3.0f}; // Max height 2 meters
		unsigned char areaId = 20;
		
		rcMarkBoxArea(&context, bmin, bmax, areaId, *chf);
		
		// Count marked cells by level
		int lowerLevelMarked = 0;
		int upperLevelMarked = 0;
		
		for (int z = 0; z < chf->height; z++)
		{
			for (int x = 0; x < chf->width; x++)
			{
				const rcCompactCell& cell = chf->cells[x + z * chf->width];
				if (cell.index != RC_NOT_CONNECTED)
				{
					for (unsigned int i = 0; i < cell.count; i++)
					{
						const rcCompactSpan& span = chf->spans[cell.index + i];
						float spanY = chf->bmin[1] + span.y * chf->ch;
						
						if (chf->areas[cell.index + i] == areaId)
						{
							if (spanY < 2.0f)
								lowerLevelMarked++;
							else
								upperLevelMarked++;
						}
					}
				}
			}
		}
		
		// Only lower level spans should be marked
		REQUIRE(lowerLevelMarked > 0);
		REQUIRE(upperLevelMarked == 0);
		
		// Clean up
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
		rcFreeHeightField(hf);
		rcFreeCompactHeightfield(chf);
	}
}