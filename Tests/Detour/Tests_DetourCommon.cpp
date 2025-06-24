#include <stdio.h>
#include <math.h>
#include <climits>
#include <cmath>

#include "catch2/catch_all.hpp"

#include "DetourCommon.h"
#include "DetourMath.h"

TEST_CASE("dtSwap", "[detour, common]")
{
	SECTION("Swap integers")
	{
		int a = 5, b = 10;
		dtSwap(a, b);
		REQUIRE(a == 10);
		REQUIRE(b == 5);
	}
	
	SECTION("Swap floats")
	{
		float a = 3.14f, b = 2.71f;
		dtSwap(a, b);
		REQUIRE(a == Catch::Approx(2.71f));
		REQUIRE(b == Catch::Approx(3.14f));
	}
	
	SECTION("Swap identical values")
	{
		int a = 42, b = 42;
		dtSwap(a, b);
		REQUIRE(a == 42);
		REQUIRE(b == 42);
	}
}

TEST_CASE("dtMin", "[detour, common]")
{
	SECTION("Integer minimum")
	{
		REQUIRE(dtMin(5, 10) == 5);
		REQUIRE(dtMin(10, 5) == 5);
		REQUIRE(dtMin(-5, 10) == -5);
		REQUIRE(dtMin(-10, -5) == -10);
		REQUIRE(dtMin(0, 0) == 0);
	}
	
	SECTION("Float minimum")
	{
		REQUIRE(dtMin(3.14f, 2.71f) == Catch::Approx(2.71f));
		REQUIRE(dtMin(2.71f, 3.14f) == Catch::Approx(2.71f));
		REQUIRE(dtMin(-1.5f, 1.5f) == Catch::Approx(-1.5f));
		REQUIRE(dtMin(0.0f, 0.0f) == Catch::Approx(0.0f));
	}
}

TEST_CASE("dtMax", "[detour, common]")
{
	SECTION("Integer maximum")
	{
		REQUIRE(dtMax(5, 10) == 10);
		REQUIRE(dtMax(10, 5) == 10);
		REQUIRE(dtMax(-5, 10) == 10);
		REQUIRE(dtMax(-10, -5) == -5);
		REQUIRE(dtMax(0, 0) == 0);
	}
	
	SECTION("Float maximum")
	{
		REQUIRE(dtMax(3.14f, 2.71f) == Catch::Approx(3.14f));
		REQUIRE(dtMax(2.71f, 3.14f) == Catch::Approx(3.14f));
		REQUIRE(dtMax(-1.5f, 1.5f) == Catch::Approx(1.5f));
		REQUIRE(dtMax(0.0f, 0.0f) == Catch::Approx(0.0f));
	}
}

TEST_CASE("dtAbs", "[detour, common]")
{
	SECTION("Integer absolute value")
	{
		REQUIRE(dtAbs(5) == 5);
		REQUIRE(dtAbs(-5) == 5);
		REQUIRE(dtAbs(0) == 0);
		REQUIRE(dtAbs(INT_MAX) == INT_MAX);
	}
	
	SECTION("Float absolute value")
	{
		REQUIRE(dtAbs(3.14f) == Catch::Approx(3.14f));
		REQUIRE(dtAbs(-3.14f) == Catch::Approx(3.14f));
		REQUIRE(dtAbs(0.0f) == Catch::Approx(0.0f));
		REQUIRE(dtAbs(-0.0f) == Catch::Approx(0.0f));
	}
}

TEST_CASE("dtSqr", "[detour, common]")
{
	SECTION("Integer square")
	{
		REQUIRE(dtSqr(0) == 0);
		REQUIRE(dtSqr(1) == 1);
		REQUIRE(dtSqr(5) == 25);
		REQUIRE(dtSqr(-5) == 25);
		REQUIRE(dtSqr(10) == 100);
	}
	
	SECTION("Float square")
	{
		REQUIRE(dtSqr(0.0f) == Catch::Approx(0.0f));
		REQUIRE(dtSqr(2.0f) == Catch::Approx(4.0f));
		REQUIRE(dtSqr(-2.0f) == Catch::Approx(4.0f));
		REQUIRE(dtSqr(3.14f) == Catch::Approx(9.8596f).epsilon(0.001f));
	}
}

TEST_CASE("dtClamp", "[detour, common]")
{
	SECTION("Integer clamping")
	{
		REQUIRE(dtClamp(5, 0, 10) == 5);  // Within range
		REQUIRE(dtClamp(-5, 0, 10) == 0);  // Below range
		REQUIRE(dtClamp(15, 0, 10) == 10); // Above range
		REQUIRE(dtClamp(0, 0, 10) == 0);   // At minimum
		REQUIRE(dtClamp(10, 0, 10) == 10); // At maximum
		REQUIRE(dtClamp(5, 5, 5) == 5);    // Single value range
	}
	
	SECTION("Float clamping")
	{
		REQUIRE(dtClamp(5.5f, 0.0f, 10.0f) == Catch::Approx(5.5f));
		REQUIRE(dtClamp(-1.5f, 0.0f, 10.0f) == Catch::Approx(0.0f));
		REQUIRE(dtClamp(12.5f, 0.0f, 10.0f) == Catch::Approx(10.0f));
		REQUIRE(dtClamp(3.14f, 3.14f, 3.14f) == Catch::Approx(3.14f));
	}
}

TEST_CASE("dtVcross", "[detour, vector]")
{
	SECTION("Cross product basic vectors")
	{
		float v1[] = {1.0f, 0.0f, 0.0f};  // X axis
		float v2[] = {0.0f, 1.0f, 0.0f};  // Y axis
		float result[3];
		
		dtVcross(result, v1, v2);
		
		// X × Y = Z
		REQUIRE(result[0] == Catch::Approx(0.0f));
		REQUIRE(result[1] == Catch::Approx(0.0f));
		REQUIRE(result[2] == Catch::Approx(1.0f));
	}
	
	SECTION("Cross product reverse order")
	{
		float v1[] = {0.0f, 1.0f, 0.0f};  // Y axis
		float v2[] = {1.0f, 0.0f, 0.0f};  // X axis
		float result[3];
		
		dtVcross(result, v1, v2);
		
		// Y × X = -Z
		REQUIRE(result[0] == Catch::Approx(0.0f));
		REQUIRE(result[1] == Catch::Approx(0.0f));
		REQUIRE(result[2] == Catch::Approx(-1.0f));
	}
	
	SECTION("Cross product of parallel vectors")
	{
		float v1[] = {1.0f, 2.0f, 3.0f};
		float v2[] = {2.0f, 4.0f, 6.0f};  // 2 * v1
		float result[3];
		
		dtVcross(result, v1, v2);
		
		// Parallel vectors should have zero cross product
		REQUIRE(result[0] == Catch::Approx(0.0f));
		REQUIRE(result[1] == Catch::Approx(0.0f));
		REQUIRE(result[2] == Catch::Approx(0.0f));
	}
	
	SECTION("Cross product arbitrary vectors")
	{
		float v1[] = {1.0f, 2.0f, 3.0f};
		float v2[] = {4.0f, 5.0f, 6.0f};
		float result[3];
		
		dtVcross(result, v1, v2);
		
		// Manually calculated: (2*6 - 3*5, 3*4 - 1*6, 1*5 - 2*4) = (-3, 6, -3)
		REQUIRE(result[0] == Catch::Approx(-3.0f));
		REQUIRE(result[1] == Catch::Approx(6.0f));
		REQUIRE(result[2] == Catch::Approx(-3.0f));
	}
}

TEST_CASE("dtVdot", "[detour, vector]")
{
	SECTION("Dot product orthogonal vectors")
	{
		float v1[] = {1.0f, 0.0f, 0.0f};  // X axis
		float v2[] = {0.0f, 1.0f, 0.0f};  // Y axis
		
		float result = dtVdot(v1, v2);
		REQUIRE(result == Catch::Approx(0.0f));
	}
	
	SECTION("Dot product parallel vectors")
	{
		float v1[] = {1.0f, 0.0f, 0.0f};
		float v2[] = {2.0f, 0.0f, 0.0f};
		
		float result = dtVdot(v1, v2);
		REQUIRE(result == Catch::Approx(2.0f));
	}
	
	SECTION("Dot product anti-parallel vectors")
	{
		float v1[] = {1.0f, 0.0f, 0.0f};
		float v2[] = {-1.0f, 0.0f, 0.0f};
		
		float result = dtVdot(v1, v2);
		REQUIRE(result == Catch::Approx(-1.0f));
	}
	
	SECTION("Dot product arbitrary vectors")
	{
		float v1[] = {1.0f, 2.0f, 3.0f};
		float v2[] = {4.0f, 5.0f, 6.0f};
		
		float result = dtVdot(v1, v2);
		// 1*4 + 2*5 + 3*6 = 4 + 10 + 18 = 32
		REQUIRE(result == Catch::Approx(32.0f));
	}
	
	SECTION("Dot product with zero vector")
	{
		float v1[] = {1.0f, 2.0f, 3.0f};
		float v2[] = {0.0f, 0.0f, 0.0f};
		
		float result = dtVdot(v1, v2);
		REQUIRE(result == Catch::Approx(0.0f));
	}
}

TEST_CASE("dtVmad", "[detour, vector]")
{
	SECTION("Scaled vector addition")
	{
		float v1[] = {1.0f, 2.0f, 3.0f};
		float v2[] = {4.0f, 5.0f, 6.0f};
		float s = 2.0f;
		float result[3];
		
		dtVmad(result, v1, v2, s);
		
		// v1 + (v2 * s) = (1,2,3) + (4,5,6)*2 = (1,2,3) + (8,10,12) = (9,12,15)
		REQUIRE(result[0] == Catch::Approx(9.0f));
		REQUIRE(result[1] == Catch::Approx(12.0f));
		REQUIRE(result[2] == Catch::Approx(15.0f));
	}
	
	SECTION("Scaled vector addition with zero scale")
	{
		float v1[] = {1.0f, 2.0f, 3.0f};
		float v2[] = {4.0f, 5.0f, 6.0f};
		float s = 0.0f;
		float result[3];
		
		dtVmad(result, v1, v2, s);
		
		// Should equal v1 when scale is 0
		REQUIRE(result[0] == Catch::Approx(1.0f));
		REQUIRE(result[1] == Catch::Approx(2.0f));
		REQUIRE(result[2] == Catch::Approx(3.0f));
	}
	
	SECTION("Scaled vector addition with negative scale")
	{
		float v1[] = {1.0f, 2.0f, 3.0f};
		float v2[] = {4.0f, 5.0f, 6.0f};
		float s = -1.0f;
		float result[3];
		
		dtVmad(result, v1, v2, s);
		
		// v1 + (v2 * -1) = (1,2,3) + (-4,-5,-6) = (-3,-3,-3)
		REQUIRE(result[0] == Catch::Approx(-3.0f));
		REQUIRE(result[1] == Catch::Approx(-3.0f));
		REQUIRE(result[2] == Catch::Approx(-3.0f));
	}
}

TEST_CASE("dtVadd", "[detour, vector]")
{
	SECTION("Simple vector addition")
	{
		float v1[] = {1.0f, 2.0f, 3.0f};
		float v2[] = {4.0f, 5.0f, 6.0f};
		float result[3];
		
		dtVadd(result, v1, v2);
		
		REQUIRE(result[0] == Catch::Approx(5.0f));
		REQUIRE(result[1] == Catch::Approx(7.0f));
		REQUIRE(result[2] == Catch::Approx(9.0f));
	}
	
	SECTION("Addition with zero vector")
	{
		float v1[] = {1.0f, 2.0f, 3.0f};
		float v2[] = {0.0f, 0.0f, 0.0f};
		float result[3];
		
		dtVadd(result, v1, v2);
		
		REQUIRE(result[0] == Catch::Approx(1.0f));
		REQUIRE(result[1] == Catch::Approx(2.0f));
		REQUIRE(result[2] == Catch::Approx(3.0f));
	}
	
	SECTION("Addition with negative values")
	{
		float v1[] = {1.0f, -2.0f, 3.0f};
		float v2[] = {-4.0f, 5.0f, -6.0f};
		float result[3];
		
		dtVadd(result, v1, v2);
		
		REQUIRE(result[0] == Catch::Approx(-3.0f));
		REQUIRE(result[1] == Catch::Approx(3.0f));
		REQUIRE(result[2] == Catch::Approx(-3.0f));
	}
}

TEST_CASE("dtVsub", "[detour, vector]")
{
	SECTION("Simple vector subtraction")
	{
		float v1[] = {5.0f, 7.0f, 9.0f};
		float v2[] = {1.0f, 2.0f, 3.0f};
		float result[3];
		
		dtVsub(result, v1, v2);
		
		REQUIRE(result[0] == Catch::Approx(4.0f));
		REQUIRE(result[1] == Catch::Approx(5.0f));
		REQUIRE(result[2] == Catch::Approx(6.0f));
	}
	
	SECTION("Subtraction resulting in zero vector")
	{
		float v1[] = {1.0f, 2.0f, 3.0f};
		float v2[] = {1.0f, 2.0f, 3.0f};
		float result[3];
		
		dtVsub(result, v1, v2);
		
		REQUIRE(result[0] == Catch::Approx(0.0f));
		REQUIRE(result[1] == Catch::Approx(0.0f));
		REQUIRE(result[2] == Catch::Approx(0.0f));
	}
	
	SECTION("Subtraction with negative values")
	{
		float v1[] = {1.0f, -2.0f, 3.0f};
		float v2[] = {-4.0f, 5.0f, -6.0f};
		float result[3];
		
		dtVsub(result, v1, v2);
		
		REQUIRE(result[0] == Catch::Approx(5.0f));
		REQUIRE(result[1] == Catch::Approx(-7.0f));
		REQUIRE(result[2] == Catch::Approx(9.0f));
	}
}

TEST_CASE("dtVlen and dtVlenSqr", "[detour, vector]")
{
	SECTION("Length of unit vectors")
	{
		float vx[] = {1.0f, 0.0f, 0.0f};
		float vy[] = {0.0f, 1.0f, 0.0f};
		float vz[] = {0.0f, 0.0f, 1.0f};
		
		REQUIRE(dtVlen(vx) == Catch::Approx(1.0f));
		REQUIRE(dtVlen(vy) == Catch::Approx(1.0f));
		REQUIRE(dtVlen(vz) == Catch::Approx(1.0f));
		
		REQUIRE(dtVlenSqr(vx) == Catch::Approx(1.0f));
		REQUIRE(dtVlenSqr(vy) == Catch::Approx(1.0f));
		REQUIRE(dtVlenSqr(vz) == Catch::Approx(1.0f));
	}
	
	SECTION("Length of zero vector")
	{
		float v[] = {0.0f, 0.0f, 0.0f};
		
		REQUIRE(dtVlen(v) == Catch::Approx(0.0f));
		REQUIRE(dtVlenSqr(v) == Catch::Approx(0.0f));
	}
	
	SECTION("Length of 3-4-5 triangle")
	{
		float v[] = {3.0f, 4.0f, 0.0f};
		
		REQUIRE(dtVlen(v) == Catch::Approx(5.0f));
		REQUIRE(dtVlenSqr(v) == Catch::Approx(25.0f));
	}
	
	SECTION("Length of arbitrary vector")
	{
		float v[] = {1.0f, 2.0f, 3.0f};
		float expectedLenSqr = 1.0f + 4.0f + 9.0f; // 14
		float expectedLen = sqrtf(14.0f);
		
		REQUIRE(dtVlenSqr(v) == Catch::Approx(expectedLenSqr));
		REQUIRE(dtVlen(v) == Catch::Approx(expectedLen));
	}
}

TEST_CASE("dtVdist and dtVdistSqr", "[detour, vector]")
{
	SECTION("Distance between same points")
	{
		float v1[] = {1.0f, 2.0f, 3.0f};
		float v2[] = {1.0f, 2.0f, 3.0f};
		
		REQUIRE(dtVdist(v1, v2) == Catch::Approx(0.0f));
		REQUIRE(dtVdistSqr(v1, v2) == Catch::Approx(0.0f));
	}
	
	SECTION("Distance between unit-spaced points")
	{
		float v1[] = {0.0f, 0.0f, 0.0f};
		float v2[] = {1.0f, 0.0f, 0.0f};
		
		REQUIRE(dtVdist(v1, v2) == Catch::Approx(1.0f));
		REQUIRE(dtVdistSqr(v1, v2) == Catch::Approx(1.0f));
	}
	
	SECTION("Distance using 3-4-5 triangle")
	{
		float v1[] = {0.0f, 0.0f, 0.0f};
		float v2[] = {3.0f, 4.0f, 0.0f};
		
		REQUIRE(dtVdist(v1, v2) == Catch::Approx(5.0f));
		REQUIRE(dtVdistSqr(v1, v2) == Catch::Approx(25.0f));
	}
	
	SECTION("Distance between arbitrary points")
	{
		float v1[] = {1.0f, 2.0f, 3.0f};
		float v2[] = {4.0f, 6.0f, 8.0f};
		
		// Distance vector: (3, 4, 5), length = sqrt(9+16+25) = sqrt(50)
		float expectedDistSqr = 9.0f + 16.0f + 25.0f; // 50
		float expectedDist = sqrtf(50.0f);
		
		REQUIRE(dtVdistSqr(v1, v2) == Catch::Approx(expectedDistSqr));
		REQUIRE(dtVdist(v1, v2) == Catch::Approx(expectedDist));
	}
}

TEST_CASE("dtVnormalize", "[detour, vector]")
{
	SECTION("Normalize unit vector")
	{
		float v[] = {1.0f, 0.0f, 0.0f};
		dtVnormalize(v);
		
		REQUIRE(v[0] == Catch::Approx(1.0f));
		REQUIRE(v[1] == Catch::Approx(0.0f));
		REQUIRE(v[2] == Catch::Approx(0.0f));
		REQUIRE(dtVlen(v) == Catch::Approx(1.0f));
	}
	
	SECTION("Normalize arbitrary vector")
	{
		float v[] = {3.0f, 4.0f, 0.0f};  // Length 5
		dtVnormalize(v);
		
		REQUIRE(v[0] == Catch::Approx(0.6f));  // 3/5
		REQUIRE(v[1] == Catch::Approx(0.8f));  // 4/5
		REQUIRE(v[2] == Catch::Approx(0.0f));
		REQUIRE(dtVlen(v) == Catch::Approx(1.0f));
	}
	
	SECTION("Normalize negative vector")
	{
		float v[] = {-6.0f, -8.0f, 0.0f};  // Length 10
		dtVnormalize(v);
		
		REQUIRE(v[0] == Catch::Approx(-0.6f));  // -6/10
		REQUIRE(v[1] == Catch::Approx(-0.8f));  // -8/10
		REQUIRE(v[2] == Catch::Approx(0.0f));
		REQUIRE(dtVlen(v) == Catch::Approx(1.0f));
	}
	
	SECTION("Normalize zero vector behavior")
	{
		float v[] = {0.0f, 0.0f, 0.0f};
		dtVnormalize(v);
		
		// BUG: dtVnormalize has division by zero when normalizing zero vector
		// Results in NaN values - documented in BUGS_FOUND_DURING_TESTING.md
		bool allNaN = (std::isnan(v[0]) && std::isnan(v[1]) && std::isnan(v[2]));
		REQUIRE(allNaN);
	}
}

TEST_CASE("dtRandomPointInConvexPoly", "[detour, geometry]")
{
	SECTION("Random point in triangle (existing test verification)")
	{
		// Verify the existing test case is mathematically correct
		const float pts[] = {
			0, 0, 0,
			0, 0, 1,
			1, 0, 0,
		};
		const int npts = 3;
		float areas[6];  // 2 * (npts - 2) for triangle fan
		float out[3];

		// Test specific parameter values
		dtRandomPointInConvexPoly(pts, npts, areas, 0.0f, 1.0f, out);
		REQUIRE(out[0] == Catch::Approx(0.0f));
		REQUIRE(out[1] == Catch::Approx(0.0f));
		REQUIRE(out[2] == Catch::Approx(1.0f));

		dtRandomPointInConvexPoly(pts, npts, areas, 0.5f, 1.0f, out);
		REQUIRE(out[0] == Catch::Approx(0.5f));
		REQUIRE(out[1] == Catch::Approx(0.0f));
		REQUIRE(out[2] == Catch::Approx(0.5f));

		dtRandomPointInConvexPoly(pts, npts, areas, 1.0f, 1.0f, out);
		REQUIRE(out[0] == Catch::Approx(1.0f));
		REQUIRE(out[1] == Catch::Approx(0.0f));
		REQUIRE(out[2] == Catch::Approx(0.0f));
	}
	
	SECTION("Random point in square")
	{
		const float pts[] = {
			0, 0, 0,  // Bottom-left
			1, 0, 0,  // Bottom-right
			1, 0, 1,  // Top-right
			0, 0, 1,  // Top-left
		};
		const int npts = 4;
		float areas[4];  // 2 * (npts - 2) = 2 * 2 = 4
		float out[3];

		// Test corner cases
		dtRandomPointInConvexPoly(pts, npts, areas, 0.0f, 0.0f, out);
		// Point should be within the square
		REQUIRE(out[0] >= 0.0f);
		REQUIRE(out[0] <= 1.0f);
		REQUIRE(out[2] >= 0.0f);
		REQUIRE(out[2] <= 1.0f);
		REQUIRE(out[1] == Catch::Approx(0.0f));  // Y should be 0 for all points

		dtRandomPointInConvexPoly(pts, npts, areas, 1.0f, 1.0f, out);
		// Point should be within the square
		REQUIRE(out[0] >= 0.0f);
		REQUIRE(out[0] <= 1.0f);
		REQUIRE(out[2] >= 0.0f);
		REQUIRE(out[2] <= 1.0f);
		REQUIRE(out[1] == Catch::Approx(0.0f));
	}
	
	SECTION("Random point generation consistency")
	{
		const float pts[] = {
			0, 0, 0,
			0, 0, 1,
			1, 0, 0,
		};
		const int npts = 3;
		float areas[6];
		float out1[3], out2[3];

		// Same inputs should produce same outputs
		dtRandomPointInConvexPoly(pts, npts, areas, 0.25f, 0.75f, out1);
		dtRandomPointInConvexPoly(pts, npts, areas, 0.25f, 0.75f, out2);
		
		REQUIRE(out1[0] == Catch::Approx(out2[0]));
		REQUIRE(out1[1] == Catch::Approx(out2[1]));
		REQUIRE(out1[2] == Catch::Approx(out2[2]));
	}
}