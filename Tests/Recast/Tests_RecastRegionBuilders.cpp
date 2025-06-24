#include <stdio.h>
#include <string.h>
#include <map>

#include "catch2/catch_all.hpp"

#include "Recast.h"
#include "RecastAlloc.h"

// Helper function to create a compact heightfield ready for region building
static void createRegionTestHeightfield(rcContext* ctx, rcHeightfield*& hf, rcCompactHeightfield*& chf,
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
	
	// Create a large walkable platform, avoiding borders for better region formation
	for (int x = 2; x < width - 2; x++)
	{
		for (int z = 2; z < height - 2; z++)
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
	chf = rcAllocCompactHeightfield();
	rcBuildCompactHeightfield(ctx, 3, 1, *hf, *chf);
	
	// Build distance field - required for region building
	rcBuildDistanceField(ctx, *chf);
}

// Helper to free heightfield resources
static void freeRegionTestHeightfield(rcHeightfield* hf, rcCompactHeightfield* chf)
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

TEST_CASE("rcBuildLayerRegions", "[recast, regions]")
{
	rcContext context;
	
	SECTION("Build layer regions on simple platform")
	{
		rcHeightfield* hf = NULL;
		rcCompactHeightfield* chf = NULL;
		
		createRegionTestHeightfield(&context, hf, chf, 15, 15, 1.0f, 1.0f);
		REQUIRE(hf != NULL);
		REQUIRE(chf != NULL);
		
		// Verify we have walkable spans before region building
		int walkableSpans = 0;
		for (int i = 0; i < chf->spanCount; i++)
		{
			if (chf->areas[i] == RC_WALKABLE_AREA)
				walkableSpans++;
		}
		REQUIRE(walkableSpans > 0);
		
		// Before region building, spans should have no regions assigned
		bool hasRegionsBefore = false;
		for (int i = 0; i < chf->spanCount; i++)
		{
			if (chf->spans[i].reg > 0)
			{
				hasRegionsBefore = true;
				break;
			}
		}
		REQUIRE(hasRegionsBefore == false);
		
		// Build layer regions
		int borderSize = 0;
		int minRegionArea = 1; // Allow single-cell regions
		bool result = rcBuildLayerRegions(&context, *chf, borderSize, minRegionArea);
		REQUIRE(result == true);
		
		// After region building, some spans should have regions assigned
		bool hasRegionsAfter = false;
		int maxRegionId = 0;
		int regionsAssigned = 0;
		
		for (int i = 0; i < chf->spanCount; i++)
		{
			if (chf->spans[i].reg > 0)
			{
				hasRegionsAfter = true;
				regionsAssigned++;
				if (chf->spans[i].reg > maxRegionId)
					maxRegionId = chf->spans[i].reg;
			}
		}
		
		REQUIRE(hasRegionsAfter == true);
		REQUIRE(maxRegionId > 0);
		REQUIRE(regionsAssigned > 0);
		
		// Layer regions should create at least one region
		REQUIRE(maxRegionId >= 1);
		
		freeRegionTestHeightfield(hf, chf);
	}
	
	SECTION("Layer regions with different minimum area")
	{
		rcHeightfield* hf = NULL;
		rcCompactHeightfield* chf = NULL;
		
		createRegionTestHeightfield(&context, hf, chf, 20, 20, 1.0f, 1.0f);
		
		// Test with larger minimum region area
		int borderSize = 0;
		int minRegionArea = 10; // Require at least 10 cells per region
		bool result = rcBuildLayerRegions(&context, *chf, borderSize, minRegionArea);
		REQUIRE(result == true);
		
		// Count regions and verify they meet minimum size requirement
		std::map<int, int> regionSizes;
		for (int i = 0; i < chf->spanCount; i++)
		{
			int regionId = chf->spans[i].reg;
			if (regionId > 0)
			{
				regionSizes[regionId]++;
			}
		}
		
		// All regions should meet the minimum size requirement
		for (const auto& region : regionSizes)
		{
			REQUIRE(region.second >= minRegionArea);
		}
		
		// Should have at least one region
		REQUIRE(regionSizes.size() > 0);
		
		freeRegionTestHeightfield(hf, chf);
	}
	
	SECTION("Compare layer regions vs standard watershed")
	{
		rcHeightfield* hf1 = NULL;
		rcHeightfield* hf2 = NULL;
		rcCompactHeightfield* chf1 = NULL;
		rcCompactHeightfield* chf2 = NULL;
		
		// Create two identical heightfields
		createRegionTestHeightfield(&context, hf1, chf1, 15, 15, 1.0f, 1.0f);
		createRegionTestHeightfield(&context, hf2, chf2, 15, 15, 1.0f, 1.0f);
		
		REQUIRE(hf1 != NULL);
		REQUIRE(hf2 != NULL);
		REQUIRE(chf1 != NULL);
		REQUIRE(chf2 != NULL);
		
		int borderSize = 0;
		int minRegionArea = 5;
		int mergeRegionArea = 20;
		
		// Build layer regions on first heightfield
		bool result1 = rcBuildLayerRegions(&context, *chf1, borderSize, minRegionArea);
		REQUIRE(result1 == true);
		
		// Build standard watershed regions on second heightfield
		bool result2 = rcBuildRegions(&context, *chf2, borderSize, minRegionArea, mergeRegionArea);
		REQUIRE(result2 == true);
		
		// Both should produce valid regions
		int layerRegions = 0;
		int watershedRegions = 0;
		
		for (int i = 0; i < chf1->spanCount; i++)
		{
			if (chf1->spans[i].reg > 0) layerRegions++;
		}
		
		for (int i = 0; i < chf2->spanCount; i++)
		{
			if (chf2->spans[i].reg > 0) watershedRegions++;
		}
		
		REQUIRE(layerRegions > 0);
		REQUIRE(watershedRegions > 0);
		
		// Both approaches should assign regions to most walkable cells
		REQUIRE(layerRegions >= chf1->spanCount * 0.7f);
		REQUIRE(watershedRegions >= chf2->spanCount * 0.7f);
		
		freeRegionTestHeightfield(hf1, chf1);
		freeRegionTestHeightfield(hf2, chf2);
	}
}

TEST_CASE("rcBuildRegionsMonotone", "[recast, regions]")
{
	rcContext context;
	
	SECTION("Build monotone regions on simple platform")
	{
		rcHeightfield* hf = NULL;
		rcCompactHeightfield* chf = NULL;
		
		createRegionTestHeightfield(&context, hf, chf, 18, 18, 1.0f, 1.0f);
		REQUIRE(hf != NULL);
		REQUIRE(chf != NULL);
		
		// Build monotone regions
		int borderSize = 0;
		int minRegionArea = 2;
		int mergeRegionArea = 20;
		bool result = rcBuildRegionsMonotone(&context, *chf, borderSize, minRegionArea, mergeRegionArea);
		REQUIRE(result == true);
		
		// Verify regions were created
		bool hasRegions = false;
		int maxRegionId = 0;
		int regionsAssigned = 0;
		
		for (int i = 0; i < chf->spanCount; i++)
		{
			if (chf->spans[i].reg > 0)
			{
				hasRegions = true;
				regionsAssigned++;
				if (chf->spans[i].reg > maxRegionId)
					maxRegionId = chf->spans[i].reg;
			}
		}
		
		REQUIRE(hasRegions == true);
		REQUIRE(maxRegionId > 0);
		REQUIRE(regionsAssigned > 0);
		
		freeRegionTestHeightfield(hf, chf);
	}
	
	SECTION("Monotone regions with region merging")
	{
		rcHeightfield* hf = NULL;
		rcCompactHeightfield* chf = NULL;
		
		createRegionTestHeightfield(&context, hf, chf, 12, 12, 1.0f, 1.0f);
		
		// Use small minimum area but large merge area to test merging
		int borderSize = 0;
		int minRegionArea = 1;  // Allow tiny regions initially
		int mergeRegionArea = 5; // But merge regions smaller than 5 cells
		
		bool result = rcBuildRegionsMonotone(&context, *chf, borderSize, minRegionArea, mergeRegionArea);
		REQUIRE(result == true);
		
		// Count regions and their sizes
		std::map<int, int> regionSizes;
		for (int i = 0; i < chf->spanCount; i++)
		{
			int regionId = chf->spans[i].reg;
			if (regionId > 0)
			{
				regionSizes[regionId]++;
			}
		}
		
		// Most regions should be >= mergeRegionArea due to merging
		int largeRegions = 0;
		for (const auto& region : regionSizes)
		{
			if (region.second >= mergeRegionArea)
				largeRegions++;
		}
		
		// Should have at least one region
		REQUIRE(regionSizes.size() > 0);
		
		// At least some regions should be large due to merging
		// (Can't require all since border regions might not merge)
		REQUIRE(largeRegions > 0);
		
		freeRegionTestHeightfield(hf, chf);
	}
	
	SECTION("Compare monotone vs watershed vs layer algorithms")
	{
		rcHeightfield* hf1 = NULL;
		rcHeightfield* hf2 = NULL;
		rcHeightfield* hf3 = NULL;
		rcCompactHeightfield* chf1 = NULL;
		rcCompactHeightfield* chf2 = NULL;
		rcCompactHeightfield* chf3 = NULL;
		
		// Create three identical heightfields
		createRegionTestHeightfield(&context, hf1, chf1, 16, 16, 1.0f, 1.0f);
		createRegionTestHeightfield(&context, hf2, chf2, 16, 16, 1.0f, 1.0f);
		createRegionTestHeightfield(&context, hf3, chf3, 16, 16, 1.0f, 1.0f);
		
		int borderSize = 0;
		int minRegionArea = 3;
		int mergeRegionArea = 15;
		
		// Build with different algorithms
		bool resultMonotone = rcBuildRegionsMonotone(&context, *chf1, borderSize, minRegionArea, mergeRegionArea);
		bool resultWatershed = rcBuildRegions(&context, *chf2, borderSize, minRegionArea, mergeRegionArea);
		bool resultLayer = rcBuildLayerRegions(&context, *chf3, borderSize, minRegionArea);
		
		REQUIRE(resultMonotone == true);
		REQUIRE(resultWatershed == true);
		REQUIRE(resultLayer == true);
		
		// Count regions created by each algorithm
		int monotoneRegions = 0;
		int watershedRegions = 0;
		int layerRegions = 0;
		
		for (int i = 0; i < chf1->spanCount; i++)
		{
			if (chf1->spans[i].reg > 0) monotoneRegions++;
		}
		
		for (int i = 0; i < chf2->spanCount; i++)
		{
			if (chf2->spans[i].reg > 0) watershedRegions++;
		}
		
		for (int i = 0; i < chf3->spanCount; i++)
		{
			if (chf3->spans[i].reg > 0) layerRegions++;
		}
		
		// All algorithms should produce regions
		REQUIRE(monotoneRegions > 0);
		REQUIRE(watershedRegions > 0);
		REQUIRE(layerRegions > 0);
		
		// All should assign regions to most of the walkable area
		int totalSpans = chf1->spanCount;
		REQUIRE(monotoneRegions >= totalSpans * 0.6f);
		REQUIRE(watershedRegions >= totalSpans * 0.6f);
		REQUIRE(layerRegions >= totalSpans * 0.6f);
		
		// Each algorithm may produce different numbers of regions,
		// but they should all be reasonable for the same input
		REQUIRE(monotoneRegions <= totalSpans);
		REQUIRE(watershedRegions <= totalSpans);
		REQUIRE(layerRegions <= totalSpans);
		
		freeRegionTestHeightfield(hf1, chf1);
		freeRegionTestHeightfield(hf2, chf2);
		freeRegionTestHeightfield(hf3, chf3);
	}
}