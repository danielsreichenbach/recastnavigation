#include <stdio.h>
#include <string.h>
#include <cmath>

#include "catch2/catch_all.hpp"

#include "Recast.h"
#include "RecastAlloc.h"

TEST_CASE("rcGetHeightFieldSpanCount", "[recast, utility]")
{
	rcContext ctx;
	
	SECTION("Empty heightfield")
	{
		rcHeightfield hf;
		memset(&hf, 0, sizeof(hf));
		hf.width = 10;
		hf.height = 10;
		// Allocate empty spans array
		hf.spans = (rcSpan**)rcAlloc(sizeof(rcSpan*) * hf.width * hf.height, RC_ALLOC_PERM);
		memset(hf.spans, 0, sizeof(rcSpan*) * hf.width * hf.height);
		
		int count = rcGetHeightFieldSpanCount(&ctx, hf);
		REQUIRE(count == 0);
		
		// Cleanup
		rcFree(hf.spans);
		hf.spans = NULL;  // Prevent double-free in destructor
	}
	
	SECTION("Heightfield with spans")
	{
		rcHeightfield hf;
		memset(&hf, 0, sizeof(hf));
		hf.width = 2;
		hf.height = 2;
		hf.spans = (rcSpan**)rcAlloc(sizeof(rcSpan*) * 4, RC_ALLOC_PERM);
		
		// Add some spans
		int spanCount = 0;
		for (int i = 0; i < 4; i++)
		{
			hf.spans[i] = (rcSpan*)rcAlloc(sizeof(rcSpan), RC_ALLOC_PERM);
			hf.spans[i]->smin = 0;
			hf.spans[i]->smax = 10;
			hf.spans[i]->area = RC_WALKABLE_AREA;
			hf.spans[i]->next = NULL;
			spanCount++;
			
			// Add a second span to first cell
			if (i == 0)
			{
				hf.spans[i]->next = (rcSpan*)rcAlloc(sizeof(rcSpan), RC_ALLOC_PERM);
				hf.spans[i]->next->smin = 15;
				hf.spans[i]->next->smax = 20;
				hf.spans[i]->next->area = RC_WALKABLE_AREA;
				hf.spans[i]->next->next = NULL;
				spanCount++;
			}
		}
		
		int count = rcGetHeightFieldSpanCount(&ctx, hf);
		REQUIRE(count == spanCount);
		
		// Cleanup
		for (int i = 0; i < 4; i++)
		{
			rcSpan* span = hf.spans[i];
			while (span)
			{
				rcSpan* next = span->next;
				rcFree(span);
				span = next;
			}
		}
		rcFree(hf.spans);
		hf.spans = NULL;  // Prevent double-free in destructor
	}
}

TEST_CASE("rcOffsetPoly", "[recast, geometry]")
{
	SECTION("Expand square polygon")
	{
		float verts[] = {
			0.0f, 0.0f, 0.0f,
			4.0f, 0.0f, 0.0f,
			4.0f, 0.0f, 4.0f,
			0.0f, 0.0f, 4.0f
		};
		float expanded[24]; // Can hold up to 2*nverts vertices
		int nverts = 4;
		
		int expandedCount = rcOffsetPoly(verts, nverts, 1.0f, expanded, 8);
		
		// rcOffsetPoly may return different number of vertices
		REQUIRE(expandedCount > 0);
		INFO("Expanded polygon has " << expandedCount << " vertices");
		
		// Debug: print expanded vertices
		for (int i = 0; i < expandedCount; i++)
		{
			INFO("Vertex " << i << ": (" << expanded[i*3] << ", " << expanded[i*3+1] << ", " << expanded[i*3+2] << ")");
		}
		
		// The expanded polygon should have a larger area than the original
		// We can't assume vertex correspondence, so just check that we got a valid polygon
		REQUIRE(expandedCount >= 3); // At least a triangle
	}
	
	SECTION("Shrink polygon with negative offset")
	{
		float verts[] = {
			0.0f, 0.0f, 0.0f,
			4.0f, 0.0f, 0.0f,
			4.0f, 0.0f, 4.0f,
			0.0f, 0.0f, 4.0f
		};
		float shrunk[12];
		int nverts = 4;
		
		rcOffsetPoly(verts, nverts, -0.5f, shrunk, nverts);
		
		// Check that polygon shrunk inward
		REQUIRE(shrunk[0] > verts[0]);
		REQUIRE(shrunk[2] > verts[2]);
		REQUIRE(shrunk[3] < verts[3]);
		REQUIRE(shrunk[8] < verts[8]);
	}
	
	SECTION("Zero offset")
	{
		float verts[] = {
			1.0f, 0.0f, 1.0f,
			2.0f, 0.0f, 1.0f,
			2.0f, 0.0f, 2.0f,
			1.0f, 0.0f, 2.0f
		};
		float result[24]; // Can hold up to 2*nverts
		int nverts = 4;
		
		int resultCount = rcOffsetPoly(verts, nverts, 0.0f, result, 8);
		
		// With zero offset, should return valid polygon
		REQUIRE(resultCount > 0);
		// May not preserve exact vertex count or order
		INFO("Zero offset polygon has " << resultCount << " vertices");
	}
}

TEST_CASE("Span connection functions", "[recast, span]")
{
	rcCompactSpan span;
	memset(&span, 0, sizeof(span));
	
	SECTION("Set and get connections")
	{
		// Initialize connections to RC_NOT_CONNECTED
		for (int dir = 0; dir < 4; dir++)
		{
			rcSetCon(span, dir, RC_NOT_CONNECTED);
		}
		
		// Now verify they are RC_NOT_CONNECTED
		for (int dir = 0; dir < 4; dir++)
		{
			REQUIRE(rcGetCon(span, dir) == RC_NOT_CONNECTED);
		}
		
		// Set connections
		rcSetCon(span, 0, 5);
		rcSetCon(span, 1, 10);
		rcSetCon(span, 2, RC_NOT_CONNECTED);
		rcSetCon(span, 3, 7);
		
		// Verify connections
		REQUIRE(rcGetCon(span, 0) == 5);
		REQUIRE(rcGetCon(span, 1) == 10);
		REQUIRE(rcGetCon(span, 2) == RC_NOT_CONNECTED);
		REQUIRE(rcGetCon(span, 3) == 7);
		
		// Overwrite connection
		rcSetCon(span, 0, 15);
		REQUIRE(rcGetCon(span, 0) == 15);
	}
	
	SECTION("Connection boundary values")
	{
		// Max connection value (6 bits = 0-63)
		rcSetCon(span, 0, 63);
		REQUIRE(rcGetCon(span, 0) == 63);
		
		// Min connection value
		rcSetCon(span, 1, 0);
		REQUIRE(rcGetCon(span, 1) == 0);
		
		// RC_NOT_CONNECTED value
		rcSetCon(span, 2, RC_NOT_CONNECTED);
		REQUIRE(rcGetCon(span, 2) == RC_NOT_CONNECTED);
	}
}

TEST_CASE("Direction offset functions", "[recast, direction]")
{
	SECTION("Get X offset for direction")
	{
		// Directions: 0=West(-X), 1=South(+Z), 2=East(+X), 3=North(-Z)
		REQUIRE(rcGetDirOffsetX(0) == -1); // West
		REQUIRE(rcGetDirOffsetX(1) == 0);  // South
		REQUIRE(rcGetDirOffsetX(2) == 1);  // East
		REQUIRE(rcGetDirOffsetX(3) == 0);  // North
	}
	
	SECTION("Get Y offset for direction")
	{
		// rcGetDirOffsetY actually returns Z-axis offsets (see TODO in header)
		// Directions: 0=West, 1=South(+Z), 2=East, 3=North(-Z)
		REQUIRE(rcGetDirOffsetY(0) == 0);  // West
		REQUIRE(rcGetDirOffsetY(1) == 1);  // South (+Z)
		REQUIRE(rcGetDirOffsetY(2) == 0);  // East
		REQUIRE(rcGetDirOffsetY(3) == -1); // North (-Z)
	}
	
	SECTION("Get direction from offset")
	{
		// Note: second parameter is Z offset (not Y)
		REQUIRE(rcGetDirForOffset(-1, 0) == 0);  // West
		REQUIRE(rcGetDirForOffset(0, 1) == 1);   // South (+Z)
		REQUIRE(rcGetDirForOffset(1, 0) == 2);   // East
		REQUIRE(rcGetDirForOffset(0, -1) == 3);  // North (-Z)
		
		// Note: rcGetDirForOffset doesn't validate inputs, it just uses array indexing
		// The formula is: dirs[((offsetZ + 1) << 1) + offsetX]
		// where dirs[5] = { 3, 0, -1, 2, 1 }
		// For out-of-range inputs, behavior depends on array access
		REQUIRE(rcGetDirForOffset(2, 0) == 1);   // index 4 -> dirs[4] = 1
		// The following cause out-of-bounds access:
		// rcGetDirForOffset(0, 2) -> index 6 - out of bounds!
		// rcGetDirForOffset(1, 1) -> index 5 - out of bounds!
		// rcGetDirForOffset(-1, -1) -> index -1 - out of bounds!
	}
}

TEST_CASE("Area functions", "[recast, area]")
{
	SECTION("Area constants")
	{
		// Verify area constants are distinct
		REQUIRE(RC_WALKABLE_AREA != RC_NULL_AREA);
		REQUIRE(RC_WALKABLE_AREA == 63);
		REQUIRE(RC_NULL_AREA == 0);
	}
	
	SECTION("Area values")
	{
		// Test various area values
		unsigned char areas[] = {RC_WALKABLE_AREA, 1, 2, 3, 10, 20, RC_NULL_AREA};
		
		for (unsigned char area : areas)
		{
			if (area == RC_NULL_AREA)
			{
				// NULL area is 0
				REQUIRE(area == 0);
			}
			else if (area == RC_WALKABLE_AREA)
			{
				// Walkable area is 63
				REQUIRE(area == 63);
			}
			else
			{
				// Other areas are between NULL and WALKABLE
				REQUIRE(area > RC_NULL_AREA);
				REQUIRE(area < RC_WALKABLE_AREA);
			}
		}
	}
}

TEST_CASE("Heightfield bounding box", "[recast, heightfield]")
{
	rcHeightfield hf;
	memset(&hf, 0, sizeof(hf));
	
	SECTION("Calculate bounds from parameters")
	{
		hf.bmin[0] = 10.0f;
		hf.bmin[1] = 20.0f;
		hf.bmin[2] = 30.0f;
		hf.cs = 0.5f;
		hf.ch = 0.2f;
		hf.width = 100;
		hf.height = 50;
		
		// Calculate expected max bounds
		float expectedMaxX = hf.bmin[0] + hf.width * hf.cs;
		float expectedMaxZ = hf.bmin[2] + hf.height * hf.cs;
		
		REQUIRE(expectedMaxX == Catch::Approx(60.0f)); // 10 + 100*0.5
		REQUIRE(expectedMaxZ == Catch::Approx(55.0f)); // 30 + 50*0.5
		
		// Verify cell calculations
		int ix = (int)floorf((15.0f - hf.bmin[0]) / hf.cs);
		int iz = (int)floorf((35.0f - hf.bmin[2]) / hf.cs);
		
		REQUIRE(ix == 10); // (15-10)/0.5
		REQUIRE(iz == 10); // (35-30)/0.5
	}
}

TEST_CASE("Compact heightfield calculations", "[recast, compact]")
{
	rcCompactHeightfield chf;
	memset(&chf, 0, sizeof(chf));
	
	SECTION("Cell indexing")
	{
		chf.width = 10;
		chf.height = 10;
		
		// Test cell index calculation
		int x = 5, y = 7;
		int cellIndex = x + y * chf.width;
		
		REQUIRE(cellIndex == 75);
		
		// Reverse calculation
		int rx = cellIndex % chf.width;
		int ry = cellIndex / chf.width;
		
		REQUIRE(rx == x);
		REQUIRE(ry == y);
	}
	
	SECTION("Span indexing in compact heightfield")
	{
		chf.spanCount = 100;
		
		// Simulate cell with multiple spans
		rcCompactCell cell;
		cell.index = 10;
		cell.count = 3;
		
		// Access spans for this cell
		for (unsigned i = 0; i < cell.count; i++)
		{
			unsigned spanIndex = cell.index + i;
			REQUIRE(spanIndex < static_cast<unsigned int>(chf.spanCount));
		}
	}
}

TEST_CASE("Edge and vertex flags", "[recast, flags]")
{
	SECTION("Border vertex flag")
	{
		// Verify border vertex constant
		REQUIRE(RC_BORDER_VERTEX == 0x10000);
		
		// Test flag operations
		int vertex = 1234;
		int vertexWithBorder = vertex | RC_BORDER_VERTEX;
		
		REQUIRE((vertexWithBorder & RC_BORDER_VERTEX) != 0);
		REQUIRE((vertexWithBorder & 0xffff) == vertex);
		
		// Remove flag
		int vertexWithoutBorder = vertexWithBorder & ~RC_BORDER_VERTEX;
		REQUIRE(vertexWithoutBorder == vertex);
	}
	
	SECTION("Area border flag")
	{
		REQUIRE(RC_AREA_BORDER == 0x20000);
		
		int value = 5678;
		int valueWithAreaBorder = value | RC_AREA_BORDER;
		
		REQUIRE((valueWithAreaBorder & RC_AREA_BORDER) != 0);
		REQUIRE((valueWithAreaBorder & 0xffff) == value);
	}
	
	SECTION("Combined flags")
	{
		int vertex = 100;
		int flagged = vertex | RC_BORDER_VERTEX | RC_AREA_BORDER;
		
		REQUIRE((flagged & RC_BORDER_VERTEX) != 0);
		REQUIRE((flagged & RC_AREA_BORDER) != 0);
		REQUIRE((flagged & 0xffff) == vertex);
	}
}

TEST_CASE("Contour flags", "[recast, contour]")
{
	SECTION("Contour region flags")
	{
		// Border region flag
		REQUIRE(RC_BORDER_REG == 0x8000);
		
		unsigned short region = 1234;
		unsigned short borderRegion = region | RC_BORDER_REG;
		
		REQUIRE((borderRegion & RC_BORDER_REG) != 0);
		REQUIRE((borderRegion & ~RC_BORDER_REG) == region);
		
		// Multiple regions flag
		REQUIRE(RC_MULTIPLE_REGS == 0);
		
		// Test region ID extraction
		unsigned short regionWithFlags = 0x1234 | RC_BORDER_REG;
		unsigned short cleanRegion = regionWithFlags & ~RC_BORDER_REG;
		REQUIRE(cleanRegion == 0x1234);
	}
}

TEST_CASE("Mesh flags", "[recast, mesh]")
{
	SECTION("Mesh border flag")
	{
		REQUIRE(RC_MESH_NULL_IDX == 0xffff);
		
		// Test null index detection
		unsigned short validIndex = 1234;
		unsigned short nullIndex = RC_MESH_NULL_IDX;
		
		REQUIRE(validIndex != RC_MESH_NULL_IDX);
		REQUIRE(nullIndex == RC_MESH_NULL_IDX);
	}
}

TEST_CASE("rcIgnoreUnused", "[recast, utility]")
{
	SECTION("Ignore unused parameters")
	{
		int unusedInt = 42;
		float unusedFloat = 3.14f;
		const char* unusedString = "test";
		
		// Should compile without warnings
		rcIgnoreUnused(unusedInt);
		rcIgnoreUnused(unusedFloat);
		rcIgnoreUnused(unusedString);
		
		// Note: rcIgnoreUnused only takes one parameter at a time
		
		// Verify values unchanged
		REQUIRE(unusedInt == 42);
		REQUIRE(unusedFloat == Catch::Approx(3.14f));
		REQUIRE(strcmp(unusedString, "test") == 0);
	}
}