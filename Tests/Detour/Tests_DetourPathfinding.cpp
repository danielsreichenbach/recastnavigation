#include <stdio.h>
#include <string.h>

#include "catch2/catch_all.hpp"

#include "DetourNavMesh.h"
#include "DetourNavMeshQuery.h"
#include "DetourNavMeshBuilder.h"
#include "DetourCommon.h"
#include "DetourStatus.h"

// Helper function to create a minimal working navigation mesh
static bool createMinimalNavMesh(dtNavMesh** outNavMesh)
{
	// Create a simple 2x2 square mesh at ground level
	// Vertices define a square from (0,0,0) to (2,0,2)
	unsigned short verts[] = {
		0, 0, 0,    // Vertex 0: (0, 0, 0)
		2, 0, 0,    // Vertex 1: (2, 0, 0)
		2, 0, 2,    // Vertex 2: (2, 0, 2)
		0, 0, 2     // Vertex 3: (0, 0, 2)
	};
	
	// Define a single quad polygon (vertices 0,1,2,3)
	unsigned short polys[] = {
		0, 1, 2, 3, // Polygon with 4 vertices
		0xffff, 0xffff, 0xffff, 0xffff  // No more vertices (padding)
	};
	
	unsigned short polyFlags[] = { 1 };  // Single polygon with flag 1
	unsigned char polyAreas[] = { 0 };   // Single polygon in area 0
	
	// Set up creation parameters
	dtNavMeshCreateParams params;
	memset(&params, 0, sizeof(params));
	
	params.verts = verts;
	params.vertCount = 4;
	params.polys = polys;
	params.polyFlags = polyFlags;
	params.polyAreas = polyAreas;
	params.polyCount = 1;
	params.nvp = 4;  // Max vertices per polygon
	
	// Set tile info to 0 for single-tile mesh
	params.tileX = 0;
	params.tileY = 0;
	params.tileLayer = 0;
	
	// Set bounding box - should match actual vertex bounds in world units
	// Vertices are in voxel units, need to convert to world units: voxel * cs
	params.bmin[0] = 0.0f; params.bmin[1] = 0.0f; params.bmin[2] = 0.0f;
	params.bmax[0] = 2.0f * 0.3f; params.bmax[1] = 1.0f; params.bmax[2] = 2.0f * 0.3f;  // 0.6 x 0.6
	
	// Set agent parameters
	params.walkableHeight = 2.0f;
	params.walkableRadius = 0.6f;
	params.walkableClimb = 0.9f;
	params.cs = 0.3f;
	params.ch = 0.2f;
	params.buildBvTree = true;
	
	// Create navmesh data
	unsigned char* navData = NULL;
	int navDataSize = 0;
	
	if (!dtCreateNavMeshData(&params, &navData, &navDataSize))
	{
		return false;
	}
	
	// Create and initialize navmesh
	dtNavMesh* navMesh = dtAllocNavMesh();
	if (!navMesh)
	{
		dtFree(navData);
		return false;
	}
	
	dtStatus status = navMesh->init(navData, navDataSize, DT_TILE_FREE_DATA);
	if (dtStatusFailed(status))
	{
		dtFreeNavMesh(navMesh);
		dtFree(navData);
		return false;
	}
	
	// Debug: Print mesh info
	INFO("NavMesh created:");
	INFO("  Tile count: " << navMesh->getMaxTiles());
	const dtNavMeshParams* meshParams = navMesh->getParams();
	if (meshParams)
	{
		INFO("  Origin: (" << meshParams->orig[0] << ", " << meshParams->orig[1] << ", " << meshParams->orig[2] << ")");
		INFO("  Tile size: " << meshParams->tileWidth << " x " << meshParams->tileHeight);
	}
	
	*outNavMesh = navMesh;
	return true;
}

TEST_CASE("Core pathfinding with minimal navmesh", "[detour, pathfinding]")
{
	dtNavMesh* navMesh = NULL;
	bool created = createMinimalNavMesh(&navMesh);
	REQUIRE(created == true);
	REQUIRE(navMesh != NULL);
	
	dtNavMeshQuery* query = dtAllocNavMeshQuery();
	REQUIRE(query != NULL);
	
	dtStatus status = query->init(navMesh, 1024);
	REQUIRE(dtStatusSucceed(status));
	
	dtQueryFilter filter; // Use default filter
	
	SECTION("Find nearest polygon in valid mesh")
	{
		// Query point at center of the square mesh
		// Note: With cs=0.3, verts (0,0,0) to (2,0,2) = world coords (0,0,0) to (0.6,0,0.6)
		float queryPos[3] = {0.3f, 0.0f, 0.3f}; // Center of 0.6x0.6 mesh
		float extents[3] = {0.5f, 0.5f, 0.5f};
		
		dtPolyRef nearestRef;
		float nearestPt[3];
		
		status = query->findNearestPoly(queryPos, extents, &filter, &nearestRef, nearestPt);
		
		REQUIRE(dtStatusSucceed(status));
		REQUIRE(nearestRef != 0); // Should find the polygon
		
		// Nearest point should be close to query position
		REQUIRE(nearestPt[0] == Catch::Approx(0.3f).margin(0.1f));
		REQUIRE(nearestPt[1] == Catch::Approx(0.0f).margin(0.1f));
		REQUIRE(nearestPt[2] == Catch::Approx(0.3f).margin(0.1f));
	}
	
	SECTION("Find nearest polygon outside mesh bounds")
	{
		// Query point far outside the mesh
		float queryPos[3] = {10.0f, 0.0f, 10.0f};
		float extents[3] = {1.0f, 1.0f, 1.0f};
		
		dtPolyRef nearestRef;
		float nearestPt[3];
		
		status = query->findNearestPoly(queryPos, extents, &filter, &nearestRef, nearestPt);
		
		REQUIRE(dtStatusSucceed(status));
		REQUIRE(nearestRef == 0); // Should find no polygon
	}
	
	SECTION("Find nearest polygon with large search extents")
	{
		// Query point outside mesh but with large search extents
		float queryPos[3] = {5.0f, 0.0f, 5.0f};
		float extents[3] = {10.0f, 10.0f, 10.0f};
		
		dtPolyRef nearestRef;
		float nearestPt[3];
		
		status = query->findNearestPoly(queryPos, extents, &filter, &nearestRef, nearestPt);
		
		REQUIRE(dtStatusSucceed(status));
		REQUIRE(nearestRef != 0); // Should find the polygon due to large extents
	}
	
	SECTION("Find path within single polygon")
	{
		// Find start and end polygons first
		float startPos[3] = {0.5f, 0.0f, 0.5f};
		float endPos[3] = {1.5f, 0.0f, 1.5f};
		float extents[3] = {1.0f, 1.0f, 1.0f};
		
		dtPolyRef startRef, endRef;
		float startPt[3], endPt[3];
		
		status = query->findNearestPoly(startPos, extents, &filter, &startRef, startPt);
		REQUIRE(dtStatusSucceed(status));
		REQUIRE(startRef != 0);
		
		status = query->findNearestPoly(endPos, extents, &filter, &endRef, endPt);
		REQUIRE(dtStatusSucceed(status));
		REQUIRE(endRef != 0);
		
		// Both should be the same polygon in our simple mesh
		REQUIRE(startRef == endRef);
		
		// Find path
		dtPolyRef path[64];
		int pathCount;
		
		status = query->findPath(startRef, endRef, startPt, endPt, &filter, path, &pathCount, 64);
		
		REQUIRE(dtStatusSucceed(status));
		REQUIRE(pathCount > 0);
		REQUIRE(pathCount <= 64);
		REQUIRE(path[0] == startRef);
		REQUIRE(path[pathCount-1] == endRef);
	}
	
	SECTION("Query polygons in mesh area")
	{
		// Query within our 0.6x0.6 mesh
		float queryPos[3] = {0.3f, 0.0f, 0.3f};
		float extents[3] = {0.2f, 0.2f, 0.2f};
		
		dtPolyRef polys[10];
		int polyCount;
		
		status = query->queryPolygons(queryPos, extents, &filter, polys, &polyCount, 10);
		
		REQUIRE(dtStatusSucceed(status));
		// Debug: Check actual polyCount
		INFO("polyCount = " << polyCount);
		INFO("queryPos = (" << queryPos[0] << ", " << queryPos[1] << ", " << queryPos[2] << ")");
		INFO("extents = (" << extents[0] << ", " << extents[1] << ", " << extents[2] << ")");
		
		// The quad might be triangulated into 2 triangles during navmesh build
		REQUIRE(polyCount >= 1); // Should find at least one polygon
		REQUIRE(polyCount <= 2); // But no more than 2 (triangulated quad)
		for (int i = 0; i < polyCount; i++)
		{
			REQUIRE(polys[i] != 0);
		}
	}
	
	SECTION("Get polygon area and flags")
	{
		// Find a polygon first
		// Query within our 0.6x0.6 mesh
		float queryPos[3] = {0.3f, 0.0f, 0.3f};
		float extents[3] = {0.2f, 0.2f, 0.2f};
		
		dtPolyRef polyRef;
		float nearestPt[3];
		
		status = query->findNearestPoly(queryPos, extents, &filter, &polyRef, nearestPt);
		REQUIRE(dtStatusSucceed(status));
		REQUIRE(polyRef != 0);
		
		// Check area and flags
		const dtMeshTile* tile;
		const dtPoly* poly;
		status = navMesh->getTileAndPolyByRef(polyRef, &tile, &poly);
		REQUIRE(dtStatusSucceed(status));
		REQUIRE(tile != NULL);
		REQUIRE(poly != NULL);
		
		REQUIRE(poly->getArea() == 0); // Area 0 as set in creation
		REQUIRE(poly->flags == 1);     // Flag 1 as set in creation
	}
	
	dtFreeNavMeshQuery(query);
	dtFreeNavMesh(navMesh);
}

TEST_CASE("Advanced pathfinding queries", "[detour, pathfinding, advanced]")
{
	dtNavMesh* navMesh = NULL;
	bool created = createMinimalNavMesh(&navMesh);
	REQUIRE(created == true);
	REQUIRE(navMesh != NULL);
	
	dtNavMeshQuery* query = dtAllocNavMeshQuery();
	REQUIRE(query != NULL);
	
	dtStatus status = query->init(navMesh, 1024);
	REQUIRE(dtStatusSucceed(status));
	
	dtQueryFilter filter;
	
	// Find a valid polygon reference for testing
	float queryPos[3] = {1.0f, 0.0f, 1.0f};
	float extents[3] = {2.0f, 2.0f, 2.0f};
	dtPolyRef polyRef;
	float nearestPt[3];
	
	status = query->findNearestPoly(queryPos, extents, &filter, &polyRef, nearestPt);
	REQUIRE(dtStatusSucceed(status));
	REQUIRE(polyRef != 0);
	
	SECTION("Find local neighbourhood")
	{
		float centerPos[3] = {1.0f, 0.0f, 1.0f};
		float radius = 2.0f;
		
		dtPolyRef resultRef[10];
		dtPolyRef resultParent[10];
		int resultCount;
		
		status = query->findLocalNeighbourhood(polyRef, centerPos, radius, &filter,
											  resultRef, resultParent, &resultCount, 10);
		
		REQUIRE(dtStatusSucceed(status));
		REQUIRE(resultCount > 0);
		REQUIRE(resultRef[0] == polyRef); // First result should be the center polygon
	}
	
	SECTION("Find polygons around circle")
	{
		float centerPos[3] = {1.0f, 0.0f, 1.0f};
		float radius = 1.5f;
		
		dtPolyRef resultRef[10];
		dtPolyRef resultParent[10];
		float resultCost[10];
		int resultCount;
		
		status = query->findPolysAroundCircle(polyRef, centerPos, radius, &filter,
											 resultRef, resultParent, resultCost,
											 &resultCount, 10);
		
		REQUIRE(dtStatusSucceed(status));
		REQUIRE(resultCount > 0);
		REQUIRE(resultRef[0] == polyRef); // First result should be the center polygon
		
		// Cost for center polygon should be 0
		REQUIRE(resultCost[0] == Catch::Approx(0.0f));
	}
	
	SECTION("Find polygons around shape")
	{
		float centerPos[3] = {1.0f, 0.0f, 1.0f};
		
		// Define a small square around the center
		float verts[] = {
			0.8f, 0.0f, 0.8f,
			1.2f, 0.0f, 0.8f,
			1.2f, 0.0f, 1.2f,
			0.8f, 0.0f, 1.2f
		};
		int nverts = 4;
		
		dtPolyRef resultRef[10];
		dtPolyRef resultParent[10];
		float resultCost[10];
		int resultCount;
		
		status = query->findPolysAroundShape(polyRef, verts, nverts, &filter,
											resultRef, resultParent, resultCost,
											&resultCount, 10);
		
		REQUIRE(dtStatusSucceed(status));
		REQUIRE(resultCount > 0);
		REQUIRE(resultRef[0] == polyRef); // Should find the polygon containing the shape
	}
	
	SECTION("Get polygon vertex coordinates")
	{
		const dtMeshTile* tile;
		const dtPoly* poly;
		status = navMesh->getTileAndPolyByRef(polyRef, &tile, &poly);
		REQUIRE(dtStatusSucceed(status));
		REQUIRE(tile != NULL);
		REQUIRE(poly != NULL);
		
		// Check that polygon has expected vertex count
		REQUIRE(poly->vertCount > 0);
		REQUIRE(poly->vertCount <= DT_VERTS_PER_POLYGON);
		
		// Verify vertices are accessible
		for (int i = 0; i < poly->vertCount; ++i)
		{
			const float* v = &tile->verts[poly->verts[i]*3];
			// Vertices should be within our mesh bounds
			REQUIRE(v[0] >= 0.0f);
			REQUIRE(v[0] <= 2.0f);
			REQUIRE(v[2] >= 0.0f);
			REQUIRE(v[2] <= 2.0f);
		}
	}
	
	dtFreeNavMeshQuery(query);
	dtFreeNavMesh(navMesh);
}

TEST_CASE("Sliced pathfinding operations", "[detour, pathfinding, sliced]")
{
	dtNavMesh* navMesh = NULL;
	bool created = createMinimalNavMesh(&navMesh);
	REQUIRE(created == true);
	REQUIRE(navMesh != NULL);
	
	dtNavMeshQuery* query = dtAllocNavMeshQuery();
	REQUIRE(query != NULL);
	
	dtStatus status = query->init(navMesh, 1024);
	REQUIRE(dtStatusSucceed(status));
	
	dtQueryFilter filter;
	
	// Find start and end polygon references
	float startPos[3] = {0.5f, 0.0f, 0.5f};
	float endPos[3] = {1.5f, 0.0f, 1.5f};
	float extents[3] = {1.0f, 1.0f, 1.0f};
	
	dtPolyRef startRef, endRef;
	float startPt[3], endPt[3];
	
	status = query->findNearestPoly(startPos, extents, &filter, &startRef, startPt);
	REQUIRE(dtStatusSucceed(status));
	REQUIRE(startRef != 0);
	
	status = query->findNearestPoly(endPos, extents, &filter, &endRef, endPt);
	REQUIRE(dtStatusSucceed(status));
	REQUIRE(endRef != 0);
	
	SECTION("Initialize sliced pathfinding")
	{
		status = query->initSlicedFindPath(startRef, endRef, startPt, endPt, &filter, 0);
		REQUIRE(dtStatusSucceed(status));
	}
	
	SECTION("Complete sliced pathfinding process")
	{
		// Initialize sliced pathfinding
		status = query->initSlicedFindPath(startRef, endRef, startPt, endPt, &filter, 0);
		REQUIRE(dtStatusSucceed(status));
		
		// Update until complete
		int maxIters = 100;
		int iterCount = 0;
		do {
			status = query->updateSlicedFindPath(10, &iterCount);
			REQUIRE(!dtStatusFailed(status));
			maxIters--;
		} while (dtStatusInProgress(status) && maxIters > 0);
		
		REQUIRE(maxIters > 0); // Should complete within reasonable iterations
		REQUIRE(dtStatusSucceed(status));
		
		// Finalize path
		dtPolyRef path[64];
		int pathCount;
		
		status = query->finalizeSlicedFindPath(path, &pathCount, 64);
		REQUIRE(dtStatusSucceed(status));
		REQUIRE(pathCount > 0);
		REQUIRE(path[0] == startRef);
		REQUIRE(path[pathCount-1] == endRef);
	}
	
	dtFreeNavMeshQuery(query);
	dtFreeNavMesh(navMesh);
}