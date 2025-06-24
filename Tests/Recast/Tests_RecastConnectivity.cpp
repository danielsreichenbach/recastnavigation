#include <stdio.h>
#include <string.h>

#include "catch2/catch_all.hpp"

#include "Recast.h"
#include "RecastAlloc.h"

TEST_CASE("rcGetDirOffsetX", "[recast, connectivity]")
{
	SECTION("Direction offsets match expected cardinal directions")
	{
		// Direction system: 0=West, 1=North, 2=East, 3=South
		REQUIRE(rcGetDirOffsetX(0) == -1);  // West: move left
		REQUIRE(rcGetDirOffsetX(1) == 0);   // North: no x movement
		REQUIRE(rcGetDirOffsetX(2) == 1);   // East: move right
		REQUIRE(rcGetDirOffsetX(3) == 0);   // South: no x movement
		
		// Test that the function handles invalid directions gracefully (uses & 0x03 mask)
		REQUIRE(rcGetDirOffsetX(4) == rcGetDirOffsetX(0));  // 4 & 0x03 = 0
		REQUIRE(rcGetDirOffsetX(5) == rcGetDirOffsetX(1));  // 5 & 0x03 = 1
		REQUIRE(rcGetDirOffsetX(6) == rcGetDirOffsetX(2));  // 6 & 0x03 = 2
		REQUIRE(rcGetDirOffsetX(7) == rcGetDirOffsetX(3));  // 7 & 0x03 = 3
	}
}

TEST_CASE("rcGetDirOffsetY", "[recast, connectivity]")
{
	SECTION("Direction offsets match expected cardinal directions")
	{
		// Direction system: 0=West, 1=North, 2=East, 3=South
		// Note: This is Z-axis offset despite the function name saying Y
		REQUIRE(rcGetDirOffsetY(0) == 0);   // West: no z movement
		REQUIRE(rcGetDirOffsetY(1) == 1);   // North: move forward
		REQUIRE(rcGetDirOffsetY(2) == 0);   // East: no z movement
		REQUIRE(rcGetDirOffsetY(3) == -1);  // South: move backward
		
		// Test that the function handles invalid directions gracefully
		REQUIRE(rcGetDirOffsetY(4) == rcGetDirOffsetY(0));
		REQUIRE(rcGetDirOffsetY(5) == rcGetDirOffsetY(1));
		REQUIRE(rcGetDirOffsetY(6) == rcGetDirOffsetY(2));
		REQUIRE(rcGetDirOffsetY(7) == rcGetDirOffsetY(3));
	}
}

TEST_CASE("rcGetDirForOffset", "[recast, connectivity]")
{
	SECTION("Offset to direction mapping works correctly")
	{
		// Test all valid cardinal directions
		REQUIRE(rcGetDirForOffset(-1, 0) == 0);  // West
		REQUIRE(rcGetDirForOffset(0, 1) == 1);   // North
		REQUIRE(rcGetDirForOffset(1, 0) == 2);   // East
		REQUIRE(rcGetDirForOffset(0, -1) == 3);  // South
		
		// Test no movement
		REQUIRE(rcGetDirForOffset(0, 0) == -1);  // No direction for no movement
		
		// Verify the mapping is consistent with offset functions
		for (int dir = 0; dir < 4; dir++)
		{
			int offsetX = rcGetDirOffsetX(dir);
			int offsetZ = rcGetDirOffsetY(dir);
			int recoveredDir = rcGetDirForOffset(offsetX, offsetZ);
			REQUIRE(recoveredDir == dir);
		}
	}
}

TEST_CASE("rcSetCon and rcGetCon", "[recast, connectivity]")
{
	SECTION("Set and get connection data for all directions")
	{
		rcCompactSpan span;
		span.con = 0;  // Start with no connections
		
		// Test setting and getting connections for each direction
		for (int dir = 0; dir < 4; dir++)
		{
			// Test various neighbor indices (0-63 since 6 bits per direction)
			int testIndices[] = {0, 1, 31, 32, 63};
			
			for (int idx : testIndices)
			{
				rcSetCon(span, dir, idx);
				int retrieved = rcGetCon(span, dir);
				REQUIRE(retrieved == idx);
			}
		}
	}
	
	SECTION("Multiple connections don't interfere with each other")
	{
		rcCompactSpan span;
		span.con = 0;
		
		// Set different connections for each direction
		rcSetCon(span, 0, 10);  // West: neighbor 10
		rcSetCon(span, 1, 20);  // North: neighbor 20
		rcSetCon(span, 2, 30);  // East: neighbor 30
		rcSetCon(span, 3, 40);  // South: neighbor 40
		
		// Verify all connections are preserved
		REQUIRE(rcGetCon(span, 0) == 10);
		REQUIRE(rcGetCon(span, 1) == 20);
		REQUIRE(rcGetCon(span, 2) == 30);
		REQUIRE(rcGetCon(span, 3) == 40);
		
		// Modify one connection and verify others are unchanged
		rcSetCon(span, 1, 25);  // Change North to neighbor 25
		REQUIRE(rcGetCon(span, 0) == 10);  // West unchanged
		REQUIRE(rcGetCon(span, 1) == 25);  // North changed
		REQUIRE(rcGetCon(span, 2) == 30);  // East unchanged
		REQUIRE(rcGetCon(span, 3) == 40);  // South unchanged
	}
	
	SECTION("Connection indices are properly masked to 6 bits")
	{
		rcCompactSpan span;
		span.con = 0;
		
		// Test that large values are masked to 6 bits (0-63)
		rcSetCon(span, 0, 127);  // Should become 63 (127 & 0x3f = 63)
		REQUIRE(rcGetCon(span, 0) == 63);
		
		rcSetCon(span, 1, 64);   // Should become 0 (64 & 0x3f = 0)
		REQUIRE(rcGetCon(span, 1) == 0);
		
		rcSetCon(span, 2, 255);  // Should become 63 (255 & 0x3f = 63)
		REQUIRE(rcGetCon(span, 2) == 63);
	}
	
	SECTION("RC_NOT_CONNECTED constant works correctly")
	{
		rcCompactSpan span;
		span.con = 0;
		
		// Initially, all connections should return 0 (no connection set)
		for (int dir = 0; dir < 4; dir++)
		{
			REQUIRE(rcGetCon(span, dir) == 0);
		}
		
		// Set connections to RC_NOT_CONNECTED value
		for (int dir = 0; dir < 4; dir++)
		{
			rcSetCon(span, dir, RC_NOT_CONNECTED);
			REQUIRE(rcGetCon(span, dir) == RC_NOT_CONNECTED);
		}
	}
	
	SECTION("Verify bit packing implementation")
	{
		rcCompactSpan span;
		span.con = 0;
		
		// Test that each direction uses exactly 6 bits at the right position
		// Direction 0: bits 0-5
		// Direction 1: bits 6-11  
		// Direction 2: bits 12-17
		// Direction 3: bits 18-23
		
		rcSetCon(span, 0, 0x3F);  // All 6 bits set for direction 0
		REQUIRE((span.con & 0x3F) == 0x3F);
		REQUIRE((span.con & ~0x3F) == 0);  // No other bits affected
		
		span.con = 0;
		rcSetCon(span, 1, 0x3F);  // All 6 bits set for direction 1
		REQUIRE((span.con & (0x3F << 6)) == (0x3F << 6));
		REQUIRE((span.con & ~(0x3F << 6)) == 0);  // No other bits affected
		
		span.con = 0;
		rcSetCon(span, 2, 0x3F);  // All 6 bits set for direction 2
		REQUIRE((span.con & (0x3F << 12)) == (0x3F << 12));
		REQUIRE((span.con & ~(0x3F << 12)) == 0);  // No other bits affected
		
		span.con = 0;
		rcSetCon(span, 3, 0x3F);  // All 6 bits set for direction 3
		REQUIRE((span.con & (0x3F << 18)) == (0x3F << 18));
		REQUIRE((span.con & ~(0x3F << 18)) == 0);  // No other bits affected
	}
}

TEST_CASE("Direction system integration", "[recast, connectivity]")
{
	SECTION("Complete direction system consistency")
	{
		// Verify that the direction system forms a consistent coordinate system
		
		// Starting at origin (0,0), test all directions
		int x = 0, z = 0;
		
		// Move in each direction and verify we can get back to origin
		for (int dir = 0; dir < 4; dir++)
		{
			int newX = x + rcGetDirOffsetX(dir);
			int newZ = z + rcGetDirOffsetY(dir);
			
			// Move back using opposite direction
			int oppositeDir = (dir + 2) % 4;  // Opposite directions are 2 apart
			int backX = newX + rcGetDirOffsetX(oppositeDir);
			int backZ = newZ + rcGetDirOffsetY(oppositeDir);
			
			// Should return to origin
			REQUIRE(backX == x);
			REQUIRE(backZ == z);
			
			// Verify we can recover the direction from the offset
			int recoveredDir = rcGetDirForOffset(rcGetDirOffsetX(dir), rcGetDirOffsetY(dir));
			REQUIRE(recoveredDir == dir);
		}
	}
	
	SECTION("Cardinal directions form proper cross pattern")
	{
		// Verify the directions form a proper + pattern centered at origin
		struct DirectionTest {
			int dir;
			int expectedX;
			int expectedZ;
			const char* name;
		};
		
		DirectionTest tests[] = {
			{0, -1, 0, "West"},
			{1, 0, 1, "North"},
			{2, 1, 0, "East"},
			{3, 0, -1, "South"}
		};
		
		for (const auto& test : tests)
		{
			REQUIRE(rcGetDirOffsetX(test.dir) == test.expectedX);
			REQUIRE(rcGetDirOffsetY(test.dir) == test.expectedZ);
			
			// Verify reverse mapping
			int recoveredDir = rcGetDirForOffset(test.expectedX, test.expectedZ);
			REQUIRE(recoveredDir == test.dir);
		}
	}
}