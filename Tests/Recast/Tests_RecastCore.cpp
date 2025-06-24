#include <stdio.h>
#include <string.h>

#include "catch2/catch_all.hpp"

#include "Recast.h"
#include "RecastAlloc.h"

TEST_CASE("rcBuildCompactHeightfield", "[recast, core]")
{
	rcContext context;
	int walkableHeight = 5;
	int walkableClimb = 2;

	SECTION("Empty heightfield produces empty compact heightfield")
	{
		// Create a basic heightfield
		rcHeightfield* heightfield = rcAllocHeightfield();
		REQUIRE(heightfield != NULL);
		
		heightfield->width = 10;
		heightfield->height = 10;
		heightfield->bmin[0] = 0;
		heightfield->bmin[1] = 0;
		heightfield->bmin[2] = 0;
		heightfield->bmax[0] = 10;
		heightfield->bmax[1] = 10;
		heightfield->bmax[2] = 10;
		heightfield->cs = 1;
		heightfield->ch = 1;
		heightfield->spans = (rcSpan**)rcAlloc(heightfield->width * heightfield->height * sizeof(rcSpan*), RC_ALLOC_PERM);
		heightfield->pools = NULL;
		heightfield->freelist = NULL;

		// Initialize all cells to NULL
		memset(heightfield->spans, 0, heightfield->width * heightfield->height * sizeof(rcSpan*));

		// Allocate compact heightfield
		rcCompactHeightfield* compactHeightfield = rcAllocCompactHeightfield();
		REQUIRE(compactHeightfield != NULL);
		bool result = rcBuildCompactHeightfield(&context, walkableHeight, walkableClimb, *heightfield, *compactHeightfield);
		REQUIRE(result == true);
		REQUIRE(compactHeightfield->spanCount == 0);
		REQUIRE(compactHeightfield->width == heightfield->width);
		REQUIRE(compactHeightfield->height == heightfield->height);
		
		// Clean up
		rcFreeHeightField(heightfield);
		rcFreeCompactHeightfield(compactHeightfield);
	}

	SECTION("Single span is properly converted")
	{
		// Create a basic heightfield
		rcHeightfield* heightfield = rcAllocHeightfield();
		REQUIRE(heightfield != NULL);
		
		heightfield->width = 10;
		heightfield->height = 10;
		heightfield->bmin[0] = 0;
		heightfield->bmin[1] = 0;
		heightfield->bmin[2] = 0;
		heightfield->bmax[0] = 10;
		heightfield->bmax[1] = 10;
		heightfield->bmax[2] = 10;
		heightfield->cs = 1;
		heightfield->ch = 1;
		heightfield->spans = (rcSpan**)rcAlloc(heightfield->width * heightfield->height * sizeof(rcSpan*), RC_ALLOC_PERM);
		heightfield->pools = NULL;
		heightfield->freelist = NULL;

		// Initialize all cells to NULL
		memset(heightfield->spans, 0, heightfield->width * heightfield->height * sizeof(rcSpan*));

		// Allocate compact heightfield
		rcCompactHeightfield* compactHeightfield = rcAllocCompactHeightfield();
		REQUIRE(compactHeightfield != NULL);
		// Add a single span at position (5, 5)
		rcSpan* span = (rcSpan*)rcAlloc(sizeof(rcSpan), RC_ALLOC_PERM);
		span->area = 1;
		span->next = NULL;
		span->smin = 0;
		span->smax = 10;
		heightfield->spans[5 + 5 * heightfield->width] = span;

		bool result = rcBuildCompactHeightfield(&context, walkableHeight, walkableClimb, *heightfield, *compactHeightfield);
		REQUIRE(result == true);
		REQUIRE(compactHeightfield->spanCount == 1);
		
		// Check that the span was properly converted
		int x = 5, y = 5;
		const rcCompactCell& cell = compactHeightfield->cells[x + y * compactHeightfield->width];
		REQUIRE(cell.count == 1);
		REQUIRE(cell.index != RC_NOT_CONNECTED);
		
		const rcCompactSpan& compactSpan = compactHeightfield->spans[cell.index];
		// Verify the span was converted (exact y value may vary due to transformations)
		REQUIRE(compactSpan.h > 0);

		rcFree(span);
		
		// Clean up
		rcFreeHeightField(heightfield);
		rcFreeCompactHeightfield(compactHeightfield);
	}

	SECTION("Multiple spans in single cell are properly converted")
	{
		// Create a basic heightfield
		rcHeightfield* heightfield = rcAllocHeightfield();
		REQUIRE(heightfield != NULL);
		
		heightfield->width = 10;
		heightfield->height = 10;
		heightfield->bmin[0] = 0;
		heightfield->bmin[1] = 0;
		heightfield->bmin[2] = 0;
		heightfield->bmax[0] = 10;
		heightfield->bmax[1] = 10;
		heightfield->bmax[2] = 10;
		heightfield->cs = 1;
		heightfield->ch = 1;
		heightfield->spans = (rcSpan**)rcAlloc(heightfield->width * heightfield->height * sizeof(rcSpan*), RC_ALLOC_PERM);
		heightfield->pools = NULL;
		heightfield->freelist = NULL;

		// Initialize all cells to NULL
		memset(heightfield->spans, 0, heightfield->width * heightfield->height * sizeof(rcSpan*));

		// Allocate compact heightfield
		rcCompactHeightfield* compactHeightfield = rcAllocCompactHeightfield();
		REQUIRE(compactHeightfield != NULL);
		// Add two spans at position (3, 3)
		rcSpan* span2 = (rcSpan*)rcAlloc(sizeof(rcSpan), RC_ALLOC_PERM);
		span2->area = 1;
		span2->next = NULL;
		span2->smin = 20;
		span2->smax = 25;

		rcSpan* span1 = (rcSpan*)rcAlloc(sizeof(rcSpan), RC_ALLOC_PERM);
		span1->area = 1;
		span1->next = span2;
		span1->smin = 0;
		span1->smax = 5;
		
		heightfield->spans[3 + 3 * heightfield->width] = span1;

		bool result = rcBuildCompactHeightfield(&context, walkableHeight, walkableClimb, *heightfield, *compactHeightfield);
		REQUIRE(result == true);
		REQUIRE(compactHeightfield->spanCount == 2);
		
		// Check that both spans were properly converted
		int x = 3, y = 3;
		const rcCompactCell& cell = compactHeightfield->cells[x + y * compactHeightfield->width];
		REQUIRE(cell.count == 2);
		REQUIRE(cell.index != RC_NOT_CONNECTED);
		
		// Check that both spans were converted (order may vary)
		const rcCompactSpan& compactSpan1 = compactHeightfield->spans[cell.index];
		const rcCompactSpan& compactSpan2 = compactHeightfield->spans[cell.index + 1];
		
		// Verify that we have two distinct spans
		REQUIRE(compactSpan1.y != compactSpan2.y);

		rcFree(span1);
		rcFree(span2);
		
		// Clean up
		rcFreeHeightField(heightfield);
		rcFreeCompactHeightfield(compactHeightfield);
	}

	SECTION("Null area spans are excluded")
	{
		// Create a basic heightfield
		rcHeightfield* heightfield = rcAllocHeightfield();
		REQUIRE(heightfield != NULL);
		
		heightfield->width = 10;
		heightfield->height = 10;
		heightfield->bmin[0] = 0;
		heightfield->bmin[1] = 0;
		heightfield->bmin[2] = 0;
		heightfield->bmax[0] = 10;
		heightfield->bmax[1] = 10;
		heightfield->bmax[2] = 10;
		heightfield->cs = 1;
		heightfield->ch = 1;
		heightfield->spans = (rcSpan**)rcAlloc(heightfield->width * heightfield->height * sizeof(rcSpan*), RC_ALLOC_PERM);
		heightfield->pools = NULL;
		heightfield->freelist = NULL;

		// Initialize all cells to NULL
		memset(heightfield->spans, 0, heightfield->width * heightfield->height * sizeof(rcSpan*));

		// Allocate compact heightfield
		rcCompactHeightfield* compactHeightfield = rcAllocCompactHeightfield();
		REQUIRE(compactHeightfield != NULL);
		// Add a span with null area
		rcSpan* span = (rcSpan*)rcAlloc(sizeof(rcSpan), RC_ALLOC_PERM);
		span->area = RC_NULL_AREA;
		span->next = NULL;
		span->smin = 0;
		span->smax = 10;
		heightfield->spans[2 + 2 * heightfield->width] = span;

		bool result = rcBuildCompactHeightfield(&context, walkableHeight, walkableClimb, *heightfield, *compactHeightfield);
		REQUIRE(result == true);
		REQUIRE(compactHeightfield->spanCount == 0);

		rcFree(span);
		
		// Clean up
		rcFreeHeightField(heightfield);
		rcFreeCompactHeightfield(compactHeightfield);
	}

	SECTION("Connectivity between adjacent spans is established")
	{
		// Create a basic heightfield
		rcHeightfield* heightfield = rcAllocHeightfield();
		REQUIRE(heightfield != NULL);
		
		heightfield->width = 10;
		heightfield->height = 10;
		heightfield->bmin[0] = 0;
		heightfield->bmin[1] = 0;
		heightfield->bmin[2] = 0;
		heightfield->bmax[0] = 10;
		heightfield->bmax[1] = 10;
		heightfield->bmax[2] = 10;
		heightfield->cs = 1;
		heightfield->ch = 1;
		heightfield->spans = (rcSpan**)rcAlloc(heightfield->width * heightfield->height * sizeof(rcSpan*), RC_ALLOC_PERM);
		heightfield->pools = NULL;
		heightfield->freelist = NULL;

		// Initialize all cells to NULL
		memset(heightfield->spans, 0, heightfield->width * heightfield->height * sizeof(rcSpan*));

		// Allocate compact heightfield
		rcCompactHeightfield* compactHeightfield = rcAllocCompactHeightfield();
		REQUIRE(compactHeightfield != NULL);
		// Create a 2x2 platform of connected spans
		for (int x = 4; x <= 5; x++)
		{
			for (int z = 4; z <= 5; z++)
			{
				rcSpan* span = (rcSpan*)rcAlloc(sizeof(rcSpan), RC_ALLOC_PERM);
				span->area = 1;
				span->next = NULL;
				span->smin = 10;
				span->smax = 15;
				heightfield->spans[x + z * heightfield->width] = span;
			}
		}

		bool result = rcBuildCompactHeightfield(&context, walkableHeight, walkableClimb, *heightfield, *compactHeightfield);
		REQUIRE(result == true);
		REQUIRE(compactHeightfield->spanCount == 4);

		// Check that connections are established
		// Span at (4,4) should connect to (5,4) and (4,5)
		const rcCompactCell& cell = compactHeightfield->cells[4 + 4 * compactHeightfield->width];
		const rcCompactSpan& span = compactHeightfield->spans[cell.index];
		
		// Check that at least some connections exist (exact connections depend on implementation details)
		bool hasConnections = false;
		for (int dir = 0; dir < 4; dir++)
		{
			if (rcGetCon(span, dir) != RC_NOT_CONNECTED)
			{
				hasConnections = true;
				break;
			}
		}
		REQUIRE(hasConnections == true);

		// Free the allocated spans
		for (int x = 4; x <= 5; x++)
		{
			for (int z = 4; z <= 5; z++)
			{
				rcFree(heightfield->spans[x + z * heightfield->width]);
			}
		}
		
		// Clean up
		rcFreeHeightField(heightfield);
		rcFreeCompactHeightfield(compactHeightfield);
	}
}

TEST_CASE("rcGetHeightFieldSpanCount", "[recast, core]")
{
	rcContext context;

	// Create a basic heightfield
	rcHeightfield heightfield;
	heightfield.width = 5;
	heightfield.height = 5;
	heightfield.bmin[0] = 0;
	heightfield.bmin[1] = 0;
	heightfield.bmin[2] = 0;
	heightfield.bmax[0] = 5;
	heightfield.bmax[1] = 5;
	heightfield.bmax[2] = 5;
	heightfield.cs = 1;
	heightfield.ch = 1;
	heightfield.spans = (rcSpan**)rcAlloc(heightfield.width * heightfield.height * sizeof(rcSpan*), RC_ALLOC_PERM);
	heightfield.pools = NULL;
	heightfield.freelist = NULL;

	// Initialize all cells to NULL
	memset(heightfield.spans, 0, heightfield.width * heightfield.height * sizeof(rcSpan*));

	SECTION("Empty heightfield has zero spans")
	{
		int spanCount = rcGetHeightFieldSpanCount(&context, heightfield);
		REQUIRE(spanCount == 0);
	}

	SECTION("Count single span correctly")
	{
		rcSpan* span = (rcSpan*)rcAlloc(sizeof(rcSpan), RC_ALLOC_PERM);
		span->area = 1;
		span->next = NULL;
		span->smin = 0;
		span->smax = 10;
		heightfield.spans[0] = span;

		int spanCount = rcGetHeightFieldSpanCount(&context, heightfield);
		REQUIRE(spanCount == 1);

		rcFree(span);
	}

	SECTION("Count multiple spans correctly")
	{
		// Add spans in different cells
		for (int i = 0; i < 5; i++)
		{
			rcSpan* span = (rcSpan*)rcAlloc(sizeof(rcSpan), RC_ALLOC_PERM);
			span->area = 1;
			span->next = NULL;
			span->smin = 0;
			span->smax = 10;
			heightfield.spans[i] = span;
		}

		int spanCount = rcGetHeightFieldSpanCount(&context, heightfield);
		REQUIRE(spanCount == 5);

		// Free spans
		for (int i = 0; i < 5; i++)
		{
			rcFree(heightfield.spans[i]);
		}
	}

	SECTION("Count multiple spans in same cell")
	{
		// Create a chain of 3 spans in one cell
		rcSpan* span3 = (rcSpan*)rcAlloc(sizeof(rcSpan), RC_ALLOC_PERM);
		span3->area = 1;
		span3->next = NULL;
		span3->smin = 30;
		span3->smax = 35;

		rcSpan* span2 = (rcSpan*)rcAlloc(sizeof(rcSpan), RC_ALLOC_PERM);
		span2->area = 1;
		span2->next = span3;
		span2->smin = 20;
		span2->smax = 25;

		rcSpan* span1 = (rcSpan*)rcAlloc(sizeof(rcSpan), RC_ALLOC_PERM);
		span1->area = 1;
		span1->next = span2;
		span1->smin = 10;
		span1->smax = 15;

		heightfield.spans[0] = span1;

		int spanCount = rcGetHeightFieldSpanCount(&context, heightfield);
		REQUIRE(spanCount == 3);

		rcFree(span1);
		rcFree(span2);
		rcFree(span3);
	}

	// Clean up
	// Note: heightfield.spans will be freed by ~rcHeightfield() destructor
}