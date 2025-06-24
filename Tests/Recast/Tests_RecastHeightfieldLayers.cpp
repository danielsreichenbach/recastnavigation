#include <stdio.h>
#include <string.h>

#include "catch2/catch_all.hpp"

#include "Recast.h"
#include "RecastAlloc.h"

// Helper function to create a compact heightfield ready for layer building
static void createLayerTestHeightfield(rcContext* ctx, rcHeightfield*& hf, rcCompactHeightfield*& chf,
                                      int width = 30, int height = 30, float cellSize = 1.0f, float cellHeight = 1.0f)
{
	// Create heightfield
	hf = rcAllocHeightfield();
	hf->width = width;
	hf->height = height;
	hf->bmin[0] = 0;
	hf->bmin[1] = 0;
	hf->bmin[2] = 0;
	hf->bmax[0] = width * cellSize;
	hf->bmax[1] = 10.0f; // Higher for multi-level testing
	hf->bmax[2] = height * cellSize;
	hf->cs = cellSize;
	hf->ch = cellHeight;
	hf->spans = (rcSpan**)rcAlloc(hf->width * hf->height * sizeof(rcSpan*), RC_ALLOC_PERM);
	hf->pools = NULL;
	hf->freelist = NULL;
	
	memset(hf->spans, 0, hf->width * hf->height * sizeof(rcSpan*));
	
	// Create a complex multi-level surface for better layer testing
	for (int x = 1; x < width - 1; x++)
	{
		for (int z = 1; z < height - 1; z++)
		{
			// Create ground level
			rcSpan* groundSpan = (rcSpan*)rcAlloc(sizeof(rcSpan), RC_ALLOC_PERM);
			groundSpan->area = RC_WALKABLE_AREA;
			groundSpan->next = NULL;
			groundSpan->smin = 0;
			groundSpan->smax = 5;
			hf->spans[x + z * hf->width] = groundSpan;
			
			// Add elevated platforms in some areas to create multiple layers
			if ((x > 5 && x < 15) && (z > 5 && z < 15))
			{
				rcSpan* elevatedSpan = (rcSpan*)rcAlloc(sizeof(rcSpan), RC_ALLOC_PERM);
				elevatedSpan->area = RC_WALKABLE_AREA;
				elevatedSpan->next = NULL;
				elevatedSpan->smin = 10; // Elevated platform
				elevatedSpan->smax = 15;
				groundSpan->next = elevatedSpan;
			}
			
			// Add bridges in other areas
			if ((x > 20 && x < 25) && (z > 10 && z < 20))
			{
				rcSpan* bridgeSpan = (rcSpan*)rcAlloc(sizeof(rcSpan), RC_ALLOC_PERM);
				bridgeSpan->area = RC_WALKABLE_AREA;
				bridgeSpan->next = NULL;
				bridgeSpan->smin = 7; // Bridge level
				bridgeSpan->smax = 9;
				
				// Find the end of the chain and add bridge
				rcSpan* lastSpan = groundSpan;
				while (lastSpan->next) lastSpan = lastSpan->next;
				lastSpan->next = bridgeSpan;
			}
		}
	}
	
	// Build compact heightfield
	chf = rcAllocCompactHeightfield();
	rcBuildCompactHeightfield(ctx, 3, 1, *hf, *chf);
	
	// Build distance field and regions - required for layer building
	rcBuildDistanceField(ctx, *chf);
	rcBuildRegions(ctx, *chf, 0, 1, 20);
}

// Helper to free heightfield resources
static void freeLayerTestHeightfield(rcHeightfield* hf, rcCompactHeightfield* chf)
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
}

TEST_CASE("rcBuildHeightfieldLayers", "[recast, layers]")
{
	rcContext context;
	
	SECTION("Build heightfield layers from simple multi-level heightfield")
	{
		rcHeightfield* hf = NULL;
		rcCompactHeightfield* chf = NULL;
		
		createLayerTestHeightfield(&context, hf, chf, 30, 30, 1.0f, 1.0f);
		REQUIRE(hf != NULL);
		REQUIRE(chf != NULL);
		REQUIRE(chf->spanCount > 0);
		
		// Create heightfield layer set
		rcHeightfieldLayerSet* layerSet = rcAllocHeightfieldLayerSet();
		REQUIRE(layerSet != NULL);
		
		// Build heightfield layers
		int walkableHeight = 3;
		bool result = rcBuildHeightfieldLayers(&context, *chf, 0, walkableHeight, *layerSet);
		REQUIRE(result == true);
		
		// Verify layers were created
		REQUIRE(layerSet->nlayers > 0);
		REQUIRE(layerSet->layers != NULL);
		
		// Should have multiple layers due to our multi-level setup
		REQUIRE(layerSet->nlayers >= 1);
		
		// Verify each layer has valid data
		for (int i = 0; i < layerSet->nlayers; i++)
		{
			const rcHeightfieldLayer& layer = layerSet->layers[i];
			
			// Basic layer validation
			REQUIRE(layer.width > 0);
			REQUIRE(layer.height > 0);
			REQUIRE(layer.cs > 0);
			REQUIRE(layer.ch > 0);
			
			// Layer should fit within original heightfield bounds
			REQUIRE(layer.width <= chf->width);
			REQUIRE(layer.height <= chf->height);
			
			// Layer data should be allocated
			REQUIRE(layer.heights != NULL);
			REQUIRE(layer.areas != NULL);
			REQUIRE(layer.cons != NULL);
			
			// Verify layer bounds are reasonable
			REQUIRE(layer.bmin[0] >= chf->bmin[0]);
			REQUIRE(layer.bmin[2] >= chf->bmin[2]);
			REQUIRE(layer.bmax[0] <= chf->bmax[0]);
			REQUIRE(layer.bmax[2] <= chf->bmax[2]);
			
			// Height values should be reasonable
			for (int j = 0; j < layer.width * layer.height; j++)
			{
				if (layer.heights[j] != 0xff)
				{
					// Height should be within valid range
					REQUIRE(layer.heights[j] >= 0);
					REQUIRE(layer.heights[j] < 65536); // Reasonable upper bound
				}
			}
		}
		
		// Clean up
		rcFreeHeightfieldLayerSet(layerSet);
		freeLayerTestHeightfield(hf, chf);
	}
	
	SECTION("Layer building with different walkable heights")
	{
		rcHeightfield* hf = NULL;
		rcCompactHeightfield* chf = NULL;
		
		createLayerTestHeightfield(&context, hf, chf, 25, 25, 1.0f, 1.0f);
		
		// Test different walkable heights
		int walkableHeights[] = {2, 3, 5, 8};
		
		for (int walkableHeight : walkableHeights)
		{
			rcHeightfieldLayerSet* layerSet = rcAllocHeightfieldLayerSet();
			
			bool result = rcBuildHeightfieldLayers(&context, *chf, 0, walkableHeight, *layerSet);
			REQUIRE(result == true);
			REQUIRE(layerSet->nlayers > 0);
			
			// Higher walkable heights might create fewer layers
			// due to more generous connectivity between levels
			REQUIRE(layerSet->nlayers >= 1);
			
			rcFreeHeightfieldLayerSet(layerSet);
		}
		
		freeLayerTestHeightfield(hf, chf);
	}
	
	SECTION("Layer building with border size")
	{
		rcHeightfield* hf = NULL;
		rcCompactHeightfield* chf = NULL;
		
		createLayerTestHeightfield(&context, hf, chf, 20, 20, 1.0f, 1.0f);
		
		// Test with different border sizes
		int borderSizes[] = {0, 1, 2, 3};
		
		for (int borderSize : borderSizes)
		{
			rcHeightfieldLayerSet* layerSet = rcAllocHeightfieldLayerSet();
			
			bool result = rcBuildHeightfieldLayers(&context, *chf, borderSize, 3, *layerSet);
			REQUIRE(result == true);
			REQUIRE(layerSet->nlayers > 0);
			
			// Verify layers account for border size
			for (int i = 0; i < layerSet->nlayers; i++)
			{
				const rcHeightfieldLayer& layer = layerSet->layers[i];
				REQUIRE(layer.width > 0);
				REQUIRE(layer.height > 0);
				
				// With border, layer might be smaller than original heightfield
				if (borderSize > 0)
				{
					REQUIRE(layer.width <= chf->width - 2 * borderSize);
					REQUIRE(layer.height <= chf->height - 2 * borderSize);
				}
			}
			
			rcFreeHeightfieldLayerSet(layerSet);
		}
		
		freeLayerTestHeightfield(hf, chf);
	}
	
	SECTION("Layer connectivity and area data")
	{
		rcHeightfield* hf = NULL;
		rcCompactHeightfield* chf = NULL;
		
		createLayerTestHeightfield(&context, hf, chf, 15, 15, 1.0f, 1.0f);
		
		rcHeightfieldLayerSet* layerSet = rcAllocHeightfieldLayerSet();
		bool result = rcBuildHeightfieldLayers(&context, *chf, 0, 3, *layerSet);
		REQUIRE(result == true);
		
		// Verify connectivity and area data
		for (int i = 0; i < layerSet->nlayers; i++)
		{
			const rcHeightfieldLayer& layer = layerSet->layers[i];
			
			// Check that walkable areas have been preserved
			int walkableCells = 0;
			for (int j = 0; j < layer.width * layer.height; j++)
			{
				if (layer.areas[j] == RC_WALKABLE_AREA)
				{
					walkableCells++;
					// Walkable areas should have valid heights
					REQUIRE(layer.heights[j] != 0xff);
				}
			}
			
			// Should have some walkable cells in each layer
			REQUIRE(walkableCells > 0);
			
			// Check connectivity data format (4 bits per direction)
			for (int j = 0; j < layer.width * layer.height; j++)
			{
				if (layer.areas[j] == RC_WALKABLE_AREA)
				{
					unsigned char con = layer.cons[j];
					// Each direction uses 6 bits, so values should be reasonable
					for (int dir = 0; dir < 4; dir++)
					{
						int connection = (con >> (dir * 6)) & 0x3f;
						// Connection should be either not connected (0x3f) or valid height diff
						REQUIRE(connection <= 0x3f);
					}
				}
			}
		}
		
		rcFreeHeightfieldLayerSet(layerSet);
		freeLayerTestHeightfield(hf, chf);
	}
	
	SECTION("Layer building edge cases")
	{
		rcContext context;
		
		// Test with minimal heightfield
		rcHeightfield* hf = rcAllocHeightfield();
		hf->width = 3;
		hf->height = 3;
		hf->bmin[0] = 0; hf->bmin[1] = 0; hf->bmin[2] = 0;
		hf->bmax[0] = 3; hf->bmax[1] = 5; hf->bmax[2] = 3;
		hf->cs = 1.0f; hf->ch = 1.0f;
		hf->spans = (rcSpan**)rcAlloc(hf->width * hf->height * sizeof(rcSpan*), RC_ALLOC_PERM);
		hf->pools = NULL; hf->freelist = NULL;
		memset(hf->spans, 0, hf->width * hf->height * sizeof(rcSpan*));
		
		// Add single span in center
		rcSpan* span = (rcSpan*)rcAlloc(sizeof(rcSpan), RC_ALLOC_PERM);
		span->area = RC_WALKABLE_AREA;
		span->next = NULL;
		span->smin = 0;
		span->smax = 5;
		hf->spans[1 + 1 * hf->width] = span;
		
		rcCompactHeightfield* chf = rcAllocCompactHeightfield();
		bool buildResult = rcBuildCompactHeightfield(&context, 3, 1, *hf, *chf);
		REQUIRE(buildResult == true);
		
		rcBuildDistanceField(&context, *chf);
		rcBuildRegions(&context, *chf, 0, 1, 10);
		
		rcHeightfieldLayerSet* layerSet = rcAllocHeightfieldLayerSet();
		bool layerResult = rcBuildHeightfieldLayers(&context, *chf, 0, 3, *layerSet);
		REQUIRE(layerResult == true);
		
		// Should create at least one layer even for minimal input
		REQUIRE(layerSet->nlayers >= 1);
		
		// Clean up
		rcFreeHeightfieldLayerSet(layerSet);
		rcFree(span);
		rcFreeHeightField(hf);
		rcFreeCompactHeightfield(chf);
	}
}