#include <stdio.h>
#include <string.h>

#include "catch2/catch_all.hpp"

#include "Recast.h"
#include "RecastAlloc.h"

// Helper function to create a simple heightfield with a platform that has regions
static void createHeightfieldWithRegions(rcContext* ctx, rcHeightfield*& hf, rcCompactHeightfield*& chf, 
                                         int width, int height, float cs, float ch)
{
	int walkableHeight = 5;
	int walkableClimb = 2;
	int walkableRadius = 2;
	
	// Create heightfield
	hf = rcAllocHeightfield();
	hf->width = width;
	hf->height = height;
	hf->bmin[0] = 0;
	hf->bmin[1] = 0;
	hf->bmin[2] = 0;
	hf->bmax[0] = width * cs;
	hf->bmax[1] = 10 * ch;
	hf->bmax[2] = height * cs;
	hf->cs = cs;
	hf->ch = ch;
	hf->spans = (rcSpan**)rcAlloc(hf->width * hf->height * sizeof(rcSpan*), RC_ALLOC_PERM);
	hf->pools = NULL;
	hf->freelist = NULL;
	
	// Initialize all cells to NULL
	memset(hf->spans, 0, hf->width * hf->height * sizeof(rcSpan*));
	
	// Create a platform avoiding borders
	for (int x = 2; x < width - 2; x++)
	{
		for (int z = 2; z < height - 2; z++)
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
	rcBuildCompactHeightfield(ctx, walkableHeight, walkableClimb, *hf, *chf);
	
	// Erode walkable area to ensure proper distance field
	rcErodeWalkableArea(ctx, walkableRadius, *chf);
	
	// Build distance field
	rcBuildDistanceField(ctx, *chf);
	
	// Build regions
	rcBuildRegions(ctx, *chf, 0, 1, 20);
}

// Helper function to free heightfield spans
static void freeHeightfieldSpans(rcHeightfield* hf)
{
	if (!hf || !hf->spans) return;
	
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

TEST_CASE("rcBuildContours", "[recast, contour]")
{
	rcContext context;
	
	SECTION("Build contours from simple region")
	{
		rcHeightfield* hf = NULL;
		rcCompactHeightfield* chf = NULL;
		
		// Create a heightfield with regions
		createHeightfieldWithRegions(&context, hf, chf, 20, 20, 1.0f, 1.0f);
		REQUIRE(hf != NULL);
		REQUIRE(chf != NULL);
		
		// Allocate contour set
		rcContourSet* cset = rcAllocContourSet();
		REQUIRE(cset != NULL);
		
		// Build contours
		float maxError = 0.1f;
		int maxEdgeLen = 12;
		bool result = rcBuildContours(&context, *chf, maxError, maxEdgeLen, *cset, RC_CONTOUR_TESS_WALL_EDGES);
		
		REQUIRE(result == true);
		REQUIRE(cset->nconts > 0);
		
		// Verify contour properties
		for (int i = 0; i < cset->nconts; i++)
		{
			const rcContour& cont = cset->conts[i];
			REQUIRE(cont.nverts > 0);
			REQUIRE(cont.verts != NULL);
			REQUIRE(cont.reg > 0); // Should have a valid region
		}
		
		// Clean up
		freeHeightfieldSpans(hf);
		rcFreeHeightField(hf);
		rcFreeCompactHeightfield(chf);
		rcFreeContourSet(cset);
	}
	
	SECTION("Build contours with area edges tessellation")
	{
		rcHeightfield* hf = NULL;
		rcCompactHeightfield* chf = NULL;
		
		// Create a heightfield with regions
		createHeightfieldWithRegions(&context, hf, chf, 20, 20, 1.0f, 1.0f);
		REQUIRE(hf != NULL);
		REQUIRE(chf != NULL);
		
		// Mark some spans with different area to create area boundaries
		int marked = 0;
		for (int i = 0; i < chf->spanCount && marked < chf->spanCount / 3; i++)
		{
			if (chf->areas[i] != RC_NULL_AREA)
			{
				chf->areas[i] = 2; // Different area
				marked++;
			}
		}
		
		// Allocate contour set
		rcContourSet* cset = rcAllocContourSet();
		REQUIRE(cset != NULL);
		
		// Build contours with area edge tessellation
		float maxError = 0.1f;
		int maxEdgeLen = 12;
		bool result = rcBuildContours(&context, *chf, maxError, maxEdgeLen, *cset, 
		                              RC_CONTOUR_TESS_WALL_EDGES | RC_CONTOUR_TESS_AREA_EDGES);
		
		REQUIRE(result == true);
		REQUIRE(cset->nconts > 0);
		
		// Clean up
		freeHeightfieldSpans(hf);
		rcFreeHeightField(hf);
		rcFreeCompactHeightfield(chf);
		rcFreeContourSet(cset);
	}
	
	SECTION("Empty heightfield produces empty contour set")
	{
		// Create an empty heightfield
		rcHeightfield* hf = rcAllocHeightfield();
		hf->width = 10;
		hf->height = 10;
		hf->bmin[0] = 0;
		hf->bmin[1] = 0;
		hf->bmin[2] = 0;
		hf->bmax[0] = 10;
		hf->bmax[1] = 10;
		hf->bmax[2] = 10;
		hf->cs = 1;
		hf->ch = 1;
		hf->spans = (rcSpan**)rcAlloc(hf->width * hf->height * sizeof(rcSpan*), RC_ALLOC_PERM);
		hf->pools = NULL;
		hf->freelist = NULL;
		
		// Initialize all cells to NULL (empty)
		memset(hf->spans, 0, hf->width * hf->height * sizeof(rcSpan*));
		
		// Build compact heightfield
		rcCompactHeightfield* chf = rcAllocCompactHeightfield();
		REQUIRE(chf != NULL);
		
		bool result = rcBuildCompactHeightfield(&context, 5, 2, *hf, *chf);
		REQUIRE(result == true);
		
		// Allocate contour set
		rcContourSet* cset = rcAllocContourSet();
		REQUIRE(cset != NULL);
		
		// Build contours
		float maxError = 0.1f;
		int maxEdgeLen = 12;
		result = rcBuildContours(&context, *chf, maxError, maxEdgeLen, *cset);
		
		REQUIRE(result == true);
		REQUIRE(cset->nconts == 0);
		
		// Clean up
		rcFreeHeightField(hf);
		rcFreeCompactHeightfield(chf);
		rcFreeContourSet(cset);
	}
	
	SECTION("Contour simplification with max error")
	{
		rcHeightfield* hf1 = NULL;
		rcHeightfield* hf2 = NULL;
		rcCompactHeightfield* chf1 = NULL;
		rcCompactHeightfield* chf2 = NULL;
		
		// Create two identical heightfields with regions
		createHeightfieldWithRegions(&context, hf1, chf1, 30, 30, 1.0f, 1.0f);
		createHeightfieldWithRegions(&context, hf2, chf2, 30, 30, 1.0f, 1.0f);
		REQUIRE(hf1 != NULL);
		REQUIRE(hf2 != NULL);
		REQUIRE(chf1 != NULL);
		REQUIRE(chf2 != NULL);
		
		// Allocate contour sets
		rcContourSet* csetLowError = rcAllocContourSet();
		rcContourSet* csetHighError = rcAllocContourSet();
		REQUIRE(csetLowError != NULL);
		REQUIRE(csetHighError != NULL);
		
		// Build contours with low max error (more detailed)
		float lowMaxError = 0.01f;
		int maxEdgeLen = 50;
		bool result1 = rcBuildContours(&context, *chf1, lowMaxError, maxEdgeLen, *csetLowError);
		REQUIRE(result1 == true);
		
		// Build contours with high max error (more simplified)
		float highMaxError = 1.0f;
		bool result2 = rcBuildContours(&context, *chf2, highMaxError, maxEdgeLen, *csetHighError);
		REQUIRE(result2 == true);
		
		// Both should have contours
		REQUIRE(csetLowError->nconts > 0);
		REQUIRE(csetHighError->nconts > 0);
		
		// The low error contours should generally have more vertices (more detailed)
		// This is a general expectation, not a strict requirement
		int totalVertsLow = 0;
		int totalVertsHigh = 0;
		for (int i = 0; i < csetLowError->nconts; i++)
		{
			totalVertsLow += csetLowError->conts[i].nverts;
		}
		for (int i = 0; i < csetHighError->nconts; i++)
		{
			totalVertsHigh += csetHighError->conts[i].nverts;
		}
		
		// With higher error tolerance, we generally expect fewer vertices (more simplified)
		// This is a trend, not a guarantee for all cases
		REQUIRE(totalVertsHigh <= totalVertsLow * 1.1); // Allow some tolerance
		
		// Clean up
		freeHeightfieldSpans(hf1);
		freeHeightfieldSpans(hf2);
		rcFreeHeightField(hf1);
		rcFreeHeightField(hf2);
		rcFreeCompactHeightfield(chf1);
		rcFreeCompactHeightfield(chf2);
		rcFreeContourSet(csetLowError);
		rcFreeContourSet(csetHighError);
	}
}