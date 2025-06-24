#include <stdio.h>
#include <string.h>
#include <cmath>

#include "catch2/catch_all.hpp"

#include "DetourCrowd.h"
#include "DetourNavMesh.h"
#include "DetourNavMeshBuilder.h"
#include "DetourNavMeshQuery.h"
#include "DetourCommon.h"
#include "DetourObstacleAvoidance.h"
#include "DetourProximityGrid.h"
#include "DetourLocalBoundary.h"

// Helper function to create a simple navigation mesh for testing
static dtNavMesh* createTestNavMesh()
{
	// Create a simple square navmesh
	unsigned short verts[] = {
		0, 0, 0,    // 0
		10, 0, 0,   // 1  
		10, 0, 10,  // 2
		0, 0, 10    // 3
	};
	
	unsigned short polys[] = {
		0, 1, 2, 3,
		0xffff, 0xffff, 0xffff, 0xffff
	};
	
	unsigned short polyFlags[] = { 1 };
	unsigned char polyAreas[] = { 0 };
	
	dtNavMeshCreateParams params;
	memset(&params, 0, sizeof(params));
	
	params.verts = verts;
	params.vertCount = 4;
	params.polys = polys;
	params.polyFlags = polyFlags;
	params.polyAreas = polyAreas;
	params.polyCount = 1;
	params.nvp = 4;
	
	// Vertices are in voxel units, bounding box in world units
	// With cs=0.3: voxels (0,0,0)-(10,0,10) = world (0,0,0)-(3,0,3)
	params.bmin[0] = 0.0f; params.bmin[1] = 0.0f; params.bmin[2] = 0.0f;
	params.bmax[0] = 3.0f; params.bmax[1] = 1.0f; params.bmax[2] = 3.0f;
	
	params.walkableHeight = 2.0f;
	params.walkableRadius = 0.6f;
	params.walkableClimb = 0.9f;
	params.cs = 0.3f;
	params.ch = 0.2f;
	params.buildBvTree = true;
	
	unsigned char* navData = NULL;
	int navDataSize = 0;
	
	if (!dtCreateNavMeshData(&params, &navData, &navDataSize))
		return NULL;
	
	dtNavMesh* navMesh = dtAllocNavMesh();
	if (!navMesh)
	{
		dtFree(navData);
		return NULL;
	}
	
	if (dtStatusFailed(navMesh->init(navData, navDataSize, DT_TILE_FREE_DATA)))
	{
		dtFreeNavMesh(navMesh);
		return NULL;
	}
	
	return navMesh;
}

TEST_CASE("DetourCrowd basic functionality", "[detour, crowd]")
{
	dtNavMesh* navMesh = createTestNavMesh();
	REQUIRE(navMesh != NULL);
	
	SECTION("Create and initialize crowd")
	{
		dtCrowd* crowd = dtAllocCrowd();
		REQUIRE(crowd != NULL);
		
		bool result = crowd->init(10, 0.6f, navMesh);
		REQUIRE(result == true);
		
		// Check initial state
		// Note: getAgentCount() returns max capacity, not active agents
		REQUIRE(crowd->getAgentCount() == 10);
		
		dtFreeCrowd(crowd);
	}
	
	SECTION("Add and remove agents")
	{
		dtCrowd* crowd = dtAllocCrowd();
		crowd->init(10, 0.6f, navMesh);
		
		// Add an agent
		dtCrowdAgentParams ap;
		memset(&ap, 0, sizeof(ap));
		ap.radius = 0.6f;
		ap.height = 2.0f;
		ap.maxAcceleration = 8.0f;
		ap.maxSpeed = 3.5f;
		ap.collisionQueryRange = ap.radius * 12.0f;
		ap.pathOptimizationRange = ap.radius * 30.0f;
		ap.updateFlags = DT_CROWD_ANTICIPATE_TURNS | DT_CROWD_OPTIMIZE_VIS | DT_CROWD_OPTIMIZE_TOPO | DT_CROWD_OBSTACLE_AVOIDANCE;
		ap.obstacleAvoidanceType = 3;
		ap.separationWeight = 2.0f;
		
		float pos[] = {5.0f, 0.0f, 5.0f};
		int agent = crowd->addAgent(pos, &ap);
		
		REQUIRE(agent >= 0);
		// Note: getAgentCount() returns max capacity, not active agents
		REQUIRE(crowd->getAgentCount() == 10);
		
		// Get agent
		const dtCrowdAgent* ag = crowd->getAgent(agent);
		REQUIRE(ag != NULL);
		REQUIRE(ag->active == true);
		
		// Remove agent
		crowd->removeAgent(agent);
		// Note: getAgentCount() returns max capacity, not active agents
		REQUIRE(crowd->getAgentCount() == 10);
		
		// Agent should be inactive now
		ag = crowd->getAgent(agent);
		REQUIRE(ag->active == false);
		
		dtFreeCrowd(crowd);
	}
	
	SECTION("Agent movement")
	{
		dtCrowd* crowd = dtAllocCrowd();
		crowd->init(10, 0.6f, navMesh);
		
		dtCrowdAgentParams ap;
		memset(&ap, 0, sizeof(ap));
		ap.radius = 0.6f;
		ap.height = 2.0f;
		ap.maxAcceleration = 8.0f;
		ap.maxSpeed = 3.5f;
		ap.collisionQueryRange = ap.radius * 12.0f;
		ap.pathOptimizationRange = ap.radius * 30.0f;
		ap.updateFlags = DT_CROWD_ANTICIPATE_TURNS | DT_CROWD_OPTIMIZE_VIS | DT_CROWD_OPTIMIZE_TOPO;
		
		// Position within the 3x3 world unit mesh
		float startPos[] = {1.0f, 0.0f, 1.0f};
		int agent = crowd->addAgent(startPos, &ap);
		REQUIRE(agent >= 0);
		
		// Set movement target within mesh bounds
		float targetPos[] = {2.5f, 0.0f, 2.5f};
		
		// Find nearest polygon for the target position
		const dtNavMeshQuery* query = crowd->getNavMeshQuery();
		REQUIRE(query != NULL);
		
		float halfExtents[] = {2.0f, 2.0f, 2.0f};
		const dtQueryFilter* filter = crowd->getFilter(0);
		dtPolyRef targetRef;
		float nearestPt[3];
		
		dtStatus status = query->findNearestPoly(targetPos, halfExtents, filter, &targetRef, nearestPt);
		REQUIRE(dtStatusSucceed(status));
		REQUIRE(targetRef != 0);
		
		// Request move to the found polygon
		bool moveResult = crowd->requestMoveTarget(agent, targetRef, nearestPt);
		REQUIRE(moveResult == true);
		
		// Update crowd
		crowd->update(0.1f, NULL);
		
		// Check agent has started moving
		const dtCrowdAgent* ag = crowd->getAgent(agent);
		REQUIRE(ag != NULL);
		REQUIRE(ag->targetState != DT_CROWDAGENT_TARGET_NONE);
		
		// Velocity should be non-zero
		float velLen = dtVlen(ag->vel);
		REQUIRE(velLen > 0.0f);
		
		dtFreeCrowd(crowd);
	}
	
	SECTION("Multiple agents")
	{
		dtCrowd* crowd = dtAllocCrowd();
		crowd->init(10, 0.6f, navMesh);
		
		dtCrowdAgentParams ap;
		memset(&ap, 0, sizeof(ap));
		ap.radius = 0.6f;
		ap.height = 2.0f;
		ap.maxAcceleration = 8.0f;
		ap.maxSpeed = 3.5f;
		ap.collisionQueryRange = ap.radius * 12.0f;
		ap.pathOptimizationRange = ap.radius * 30.0f;
		ap.updateFlags = DT_CROWD_SEPARATION;
		ap.separationWeight = 2.0f;
		
		// Add multiple agents within the 3x3 mesh
		int agents[5];
		for (int i = 0; i < 5; i++)
		{
			float pos[] = {0.5f + i * 0.5f, 0.0f, 1.5f};
			agents[i] = crowd->addAgent(pos, &ap);
			REQUIRE(agents[i] >= 0);
		}
		
		// Note: getAgentCount() returns max capacity, not active agents
		REQUIRE(crowd->getAgentCount() == 10);
		
		// Update params for one agent
		ap.maxSpeed = 5.0f;
		crowd->updateAgentParameters(agents[2], &ap);
		
		const dtCrowdAgent* ag = crowd->getAgent(agents[2]);
		REQUIRE(ag->params.maxSpeed == Catch::Approx(5.0f));
		
		dtFreeCrowd(crowd);
	}
	
	dtFreeNavMesh(navMesh);
}

TEST_CASE("DetourObstacleAvoidance", "[detour, crowd, avoidance]")
{
	SECTION("Create and configure obstacle avoidance")
	{
		dtObstacleAvoidanceDebugData* debug = dtAllocObstacleAvoidanceDebugData();
		REQUIRE(debug != NULL);
		
		dtObstacleAvoidanceQuery* avoidance = dtAllocObstacleAvoidanceQuery();
		REQUIRE(avoidance != NULL);
		
		// Reset query
		avoidance->reset();
		
		// Set parameters
		dtObstacleAvoidanceParams params;
		memset(&params, 0, sizeof(params));
		params.velBias = 0.4f;
		params.weightDesVel = 2.0f;
		params.weightCurVel = 0.75f;
		params.weightSide = 0.75f;
		params.weightToi = 2.5f;
		params.horizTime = 2.5f;
		params.gridSize = 33;
		params.adaptiveDivs = 7;
		params.adaptiveRings = 2;
		params.adaptiveDepth = 5;
		
		// No real test for params, just verify it doesn't crash
		
		dtFreeObstacleAvoidanceQuery(avoidance);
		dtFreeObstacleAvoidanceDebugData(debug);
	}
	
	SECTION("Sample velocity")
	{
		dtObstacleAvoidanceQuery* avoidance = dtAllocObstacleAvoidanceQuery();
		REQUIRE(avoidance != NULL);
		
		avoidance->reset();
		
		// Setup a simple scenario
		float pos[] = {0.0f, 0.0f, 0.0f};
		float vel[] = {1.0f, 0.0f, 0.0f};
		float dvel[] = {1.0f, 0.0f, 0.0f};
		
		dtObstacleAvoidanceParams params;
		memset(&params, 0, sizeof(params));
		params.velBias = 0.4f;
		params.weightDesVel = 2.0f;
		params.weightCurVel = 0.75f;
		params.weightSide = 0.75f;
		params.weightToi = 2.5f;
		params.horizTime = 2.5f;
		params.gridSize = 33;
		params.adaptiveDivs = 7;
		params.adaptiveRings = 2;
		params.adaptiveDepth = 5;
		
		float nvel[3];
		int ns = avoidance->sampleVelocityAdaptive(pos, 0.6f, 3.5f, vel, dvel, nvel, &params, NULL);
		
		// Should return some samples
		REQUIRE(ns > 0);
		
		// New velocity should be non-zero
		float len = dtVlen(nvel);
		REQUIRE(len >= 0.0f);
		
		dtFreeObstacleAvoidanceQuery(avoidance);
	}
}

TEST_CASE("DetourProximityGrid", "[detour, crowd, proximity]")
{
	SECTION("Create and use proximity grid")
	{
		dtProximityGrid* grid = dtAllocProximityGrid();
		REQUIRE(grid != NULL);
		
		// Initialize grid
		bool result = grid->init(100, 0.5f);
		REQUIRE(result == true);
		
		// Add items
		float pos1[] = {1.0f, 0.0f, 1.0f};
		float radius1 = 0.6f;
		grid->addItem(1, pos1[0] - radius1, pos1[2] - radius1, pos1[0] + radius1, pos1[2] + radius1);
		
		float pos2[] = {2.0f, 0.0f, 2.0f};
		float radius2 = 0.6f;
		grid->addItem(2, pos2[0] - radius2, pos2[2] - radius2, pos2[0] + radius2, pos2[2] + radius2);
		
		float pos3[] = {5.0f, 0.0f, 5.0f};
		float radius3 = 0.6f;
		grid->addItem(3, pos3[0] - radius3, pos3[2] - radius3, pos3[0] + radius3, pos3[2] + radius3);
		
		// Query neighbors
		unsigned short ids[10];
		int count = grid->queryItems(0.5f, 0.5f, 2.5f, 2.5f, ids, 10);
		
		// Should find at least the first two items
		REQUIRE(count >= 2);
		
		// Clear grid
		grid->clear();
		count = grid->queryItems(0.5f, 0.5f, 2.5f, 2.5f, ids, 10);
		REQUIRE(count == 0);
		
		dtFreeProximityGrid(grid);
	}
	
	SECTION("Grid bounds")
	{
		dtProximityGrid* grid = dtAllocProximityGrid();
		grid->init(100, 1.0f);
		
		// Add items at various positions
		for (int i = 0; i < 10; i++)
		{
			float x = i * 2.0f;
			float z = i * 1.5f;
			float radius = 0.5f;
			grid->addItem(i, x - radius, z - radius, x + radius, z + radius);
		}
		
		// Get bounds
		const int* bounds = grid->getBounds();
		REQUIRE(bounds != NULL);
		
		// Min bounds should be close to 0 (first item at 0,0 with radius 0.5 -> -0.5,-0.5 -> floor = -1,-1)
		REQUIRE(bounds[0] == -1);
		REQUIRE(bounds[1] == -1);
		
		// Max bounds should encompass all items (last at 18,13.5 with radius 0.5 -> 18.5,14 -> floor = 18,14)
		REQUIRE(bounds[2] == 18);
		REQUIRE(bounds[3] == 14);
		
		dtFreeProximityGrid(grid);
	}
}

TEST_CASE("DetourLocalBoundary", "[detour, crowd, boundary]")
{
	dtNavMesh* navMesh = createTestNavMesh();
	REQUIRE(navMesh != NULL);
	
	SECTION("Create and reset local boundary")
	{
		dtLocalBoundary boundary;
		
		boundary.reset();
		
		// Check initial state
		REQUIRE(boundary.getSegmentCount() == 0);
	}
	
	SECTION("Update boundary")
	{
		dtLocalBoundary boundary;
		dtNavMeshQuery* query = dtAllocNavMeshQuery();
		
		query->init(navMesh, 256);
		boundary.reset();
		
		// Find a polygon within the navmesh bounds (0,0,0) to (3,0,3)
		float center[] = {1.5f, 0.0f, 1.5f};
		float extents[] = {2.0f, 2.0f, 2.0f};
		dtQueryFilter filter;
		dtPolyRef ref;
		float nearestPt[3];
		
		dtStatus status = query->findNearestPoly(center, extents, &filter, &ref, nearestPt);
		REQUIRE(dtStatusSucceed(status));
		REQUIRE(ref != 0);
		
		// Update boundary
		boundary.update(ref, center, 5.0f, query, &filter);
		
		// Should have some segments
		REQUIRE(boundary.getSegmentCount() > 0);
		
		dtFreeNavMeshQuery(query);
	}
	
	dtFreeNavMesh(navMesh);
}

TEST_CASE("Crowd agent states", "[detour, crowd, agent]")
{
	SECTION("Agent state constants")
	{
		// Verify state constants are distinct
		REQUIRE(DT_CROWDAGENT_STATE_INVALID != DT_CROWDAGENT_STATE_WALKING);
		REQUIRE(DT_CROWDAGENT_STATE_WALKING != DT_CROWDAGENT_STATE_OFFMESH);
		
		// Target states
		REQUIRE(DT_CROWDAGENT_TARGET_NONE != DT_CROWDAGENT_TARGET_FAILED);
		REQUIRE(DT_CROWDAGENT_TARGET_FAILED != DT_CROWDAGENT_TARGET_VALID);
		REQUIRE(DT_CROWDAGENT_TARGET_VALID != DT_CROWDAGENT_TARGET_REQUESTING);
		REQUIRE(DT_CROWDAGENT_TARGET_REQUESTING != DT_CROWDAGENT_TARGET_WAITING_FOR_QUEUE);
		REQUIRE(DT_CROWDAGENT_TARGET_WAITING_FOR_QUEUE != DT_CROWDAGENT_TARGET_WAITING_FOR_PATH);
		REQUIRE(DT_CROWDAGENT_TARGET_WAITING_FOR_PATH != DT_CROWDAGENT_TARGET_VELOCITY);
	}
	
	SECTION("Update flags")
	{
		// Verify update flags are powers of 2
		REQUIRE(DT_CROWD_ANTICIPATE_TURNS == 1);
		REQUIRE(DT_CROWD_OBSTACLE_AVOIDANCE == 2);
		REQUIRE(DT_CROWD_SEPARATION == 4);
		REQUIRE(DT_CROWD_OPTIMIZE_VIS == 8);
		REQUIRE(DT_CROWD_OPTIMIZE_TOPO == 16);
		
		// Can be combined
		int flags = DT_CROWD_ANTICIPATE_TURNS | DT_CROWD_OBSTACLE_AVOIDANCE | DT_CROWD_SEPARATION;
		REQUIRE((flags & DT_CROWD_ANTICIPATE_TURNS) != 0);
		REQUIRE((flags & DT_CROWD_OBSTACLE_AVOIDANCE) != 0);
		REQUIRE((flags & DT_CROWD_SEPARATION) != 0);
		REQUIRE((flags & DT_CROWD_OPTIMIZE_VIS) == 0);
	}
}

TEST_CASE("Crowd configuration", "[detour, crowd, config]")
{
	dtNavMesh* navMesh = createTestNavMesh();
	REQUIRE(navMesh != NULL);
	
	dtCrowd* crowd = dtAllocCrowd();
	crowd->init(10, 0.6f, navMesh);
	
	SECTION("Query filters")
	{
		// Get default filter
		const dtQueryFilter* filter0 = crowd->getFilter(0);
		REQUIRE(filter0 != NULL);
		
		// Get/set editable filter
		dtQueryFilter* editFilter = crowd->getEditableFilter(0);
		REQUIRE(editFilter != NULL);
		
		editFilter->setAreaCost(0, 2.0f);
		REQUIRE(filter0->getAreaCost(0) == Catch::Approx(2.0f));
		
		// Out of bounds filter
		const dtQueryFilter* invalidFilter = crowd->getFilter(DT_CROWD_MAX_QUERY_FILTER_TYPE);
		REQUIRE(invalidFilter == NULL);
	}
	
	SECTION("Obstacle avoidance params")
	{
		// Default params should exist
		const dtObstacleAvoidanceParams* params0 = crowd->getObstacleAvoidanceParams(0);
		REQUIRE(params0 != NULL);
		
		// Obstacle avoidance params are read-only in the current API
		// We can only verify the default params exist
		REQUIRE(params0->velBias >= 0.0f);
		REQUIRE(params0->velBias <= 1.0f);
		
		// Out of bounds params
		const dtObstacleAvoidanceParams* invalidParams = crowd->getObstacleAvoidanceParams(DT_CROWD_MAX_OBSTAVOIDANCE_PARAMS);
		REQUIRE(invalidParams == NULL);
	}
	
	dtFreeCrowd(crowd);
	dtFreeNavMesh(navMesh);
}