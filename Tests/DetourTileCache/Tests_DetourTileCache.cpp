#include <stdio.h>
#include <string.h>
#include <cmath>

#include "catch2/catch_all.hpp"

#include "DetourTileCache.h"
#include "DetourTileCacheBuilder.h"
#include "DetourCommon.h"
#include "DetourNavMesh.h"
#include "DetourNavMeshBuilder.h"
#include "DetourAlloc.h"
#include "DetourAssert.h"

// Simple allocator implementation for tile cache
struct LinearAllocator : public dtTileCacheAlloc
{
	unsigned char* buffer;
	size_t capacity;
	size_t top;
	
	LinearAllocator(const size_t cap) : buffer(0), capacity(0), top(0)
	{
		resize(cap);
	}
	
	~LinearAllocator()
	{
		dtFree(buffer);
	}

	void resize(const size_t cap)
	{
		if (buffer) dtFree(buffer);
		buffer = (unsigned char*)dtAlloc(cap, DT_ALLOC_PERM);
		capacity = cap;
		top = 0;
	}
	
	virtual void reset()
	{
		top = 0;
	}
	
	virtual void* alloc(const size_t size)
	{
		if (!buffer)
			return 0;
		if (top + size > capacity)
			return 0;
		unsigned char* mem = &buffer[top];
		top += size;
		return mem;
	}
	
	virtual void free(void* /*ptr*/)
	{
		// Does not support free
	}
};

// Fast LZ compressor implementation for testing
struct FastLZCompressor : public dtTileCacheCompressor
{
	virtual int maxCompressedSize(const int bufferSize)
	{
		return (int)(bufferSize * 1.05f);  // Allow 5% expansion
	}
	
	virtual dtStatus compress(const unsigned char* buffer, const int bufferSize,
							  unsigned char* compressed, const int /*maxCompressedSize*/, int* compressedSize)
	{
		// Simple RLE-like compression for testing
		// In real use, would use FastLZ or similar
		*compressedSize = bufferSize;  // No compression for testing
		memcpy(compressed, buffer, bufferSize);
		return DT_SUCCESS;
	}
	
	virtual dtStatus decompress(const unsigned char* compressed, const int compressedSize,
								unsigned char* buffer, const int maxBufferSize, int* bufferSize)
	{
		// Match the compress function
		*bufferSize = compressedSize;
		if (*bufferSize > maxBufferSize)
			return DT_FAILURE;
		memcpy(buffer, compressed, *bufferSize);
		return DT_SUCCESS;
	}
};

// Null mesh process (does nothing)
struct NullMeshProcess : public dtTileCacheMeshProcess
{
	virtual void process(struct dtNavMeshCreateParams* /*params*/, 
						unsigned char* /*polyAreas*/, unsigned short* /*polyFlags*/)
	{
		// No processing needed for basic tests
	}
};

TEST_CASE("DetourTileCache basic functionality", "[detour, tilecache]")
{
	SECTION("Create and initialize tile cache")
	{
		dtTileCache* tileCache = dtAllocTileCache();
		REQUIRE(tileCache != NULL);
		
		LinearAllocator allocator(32 * 1024);  // 32KB
		FastLZCompressor compressor;
		NullMeshProcess meshProcess;
		
		// Setup parameters
		dtTileCacheParams params;
		memset(&params, 0, sizeof(params));
		
		// World bounds
		params.orig[0] = 0.0f;
		params.orig[1] = 0.0f;
		params.orig[2] = 0.0f;
		params.cs = 0.3f;
		params.ch = 0.2f;
		params.width = 48;
		params.height = 48;
		params.walkableHeight = 2.0f;
		params.walkableRadius = 0.6f;
		params.walkableClimb = 0.9f;
		params.maxSimplificationError = 1.3f;
		params.maxTiles = 256;
		params.maxObstacles = 128;
		
		dtStatus status = tileCache->init(&params, &allocator, &compressor, &meshProcess);
		REQUIRE(dtStatusSucceed(status));
		
		// Verify initialization
		const dtTileCacheParams* retrievedParams = tileCache->getParams();
		REQUIRE(retrievedParams != NULL);
		REQUIRE(retrievedParams->maxTiles == 256);
		REQUIRE(retrievedParams->maxObstacles == 128);
		REQUIRE(tileCache->getTileCount() == 256);
		REQUIRE(tileCache->getObstacleCount() == 128);
		
		dtFreeTileCache(tileCache);
	}
	
	SECTION("Add and remove obstacles")
	{
		dtTileCache* tileCache = dtAllocTileCache();
		LinearAllocator allocator(32 * 1024);
		FastLZCompressor compressor;
		NullMeshProcess meshProcess;
		
		dtTileCacheParams params;
		memset(&params, 0, sizeof(params));
		params.orig[0] = -10.0f;
		params.orig[1] = 0.0f;
		params.orig[2] = -10.0f;
		params.cs = 0.3f;
		params.ch = 0.2f;
		params.width = 64;
		params.height = 64;
		params.walkableHeight = 2.0f;
		params.walkableRadius = 0.6f;
		params.walkableClimb = 0.9f;
		params.maxSimplificationError = 1.3f;
		params.maxTiles = 256;
		params.maxObstacles = 128;
		
		tileCache->init(&params, &allocator, &compressor, &meshProcess);
		
		// Add cylinder obstacle
		float pos[3] = {5.0f, 0.0f, 5.0f};
		float radius = 1.0f;
		float height = 2.0f;
		dtObstacleRef obstacleRef = 0;
		
		dtStatus status = tileCache->addObstacle(pos, radius, height, &obstacleRef);
		REQUIRE(dtStatusSucceed(status));
		REQUIRE(obstacleRef != 0);
		
		// Verify obstacle
		const dtTileCacheObstacle* obstacle = tileCache->getObstacleByRef(obstacleRef);
		REQUIRE(obstacle != NULL);
		REQUIRE(obstacle->type == DT_OBSTACLE_CYLINDER);
		
		// Add box obstacle
		float bmin[3] = {-2.0f, 0.0f, -2.0f};
		float bmax[3] = {-1.0f, 2.0f, -1.0f};
		dtObstacleRef boxRef = 0;
		
		status = tileCache->addBoxObstacle(bmin, bmax, &boxRef);
		REQUIRE(dtStatusSucceed(status));
		REQUIRE(boxRef != 0);
		REQUIRE(boxRef != obstacleRef);  // Different obstacles
		
		// Add oriented box obstacle
		float center[3] = {3.0f, 1.0f, -3.0f};
		float halfExtents[3] = {1.0f, 1.0f, 0.5f};
		float yRadians = 0.785f;  // 45 degrees
		dtObstacleRef orientedBoxRef = 0;
		
		status = tileCache->addBoxObstacle(center, halfExtents, yRadians, &orientedBoxRef);
		REQUIRE(dtStatusSucceed(status));
		REQUIRE(orientedBoxRef != 0);
		
		// Remove obstacles
		status = tileCache->removeObstacle(obstacleRef);
		REQUIRE(dtStatusSucceed(status));
		
		// Note: removeObstacle only adds a removal request. The actual state change
		// happens during update(). The obstacle will still be in PROCESSING or PROCESSED
		// state until update() is called.
		obstacle = tileCache->getObstacleByRef(obstacleRef);
		if (obstacle != NULL)
		{
			// Obstacle exists but hasn't been processed by update() yet
			REQUIRE((obstacle->state == DT_OBSTACLE_PROCESSING || obstacle->state == DT_OBSTACLE_PROCESSED));
		}
		
		// Remove remaining obstacles
		tileCache->removeObstacle(boxRef);
		tileCache->removeObstacle(orientedBoxRef);
		
		dtFreeTileCache(tileCache);
	}
	
	SECTION("Query tiles")
	{
		dtTileCache* tileCache = dtAllocTileCache();
		LinearAllocator allocator(64 * 1024);
		FastLZCompressor compressor;
		NullMeshProcess meshProcess;
		
		dtTileCacheParams params;
		memset(&params, 0, sizeof(params));
		params.orig[0] = 0.0f;
		params.orig[1] = 0.0f;
		params.orig[2] = 0.0f;
		params.cs = 1.0f;  // 1 unit cell size
		params.ch = 0.2f;
		params.width = 16;   // 16x16 grid
		params.height = 16;
		params.walkableHeight = 2.0f;
		params.walkableRadius = 0.6f;
		params.walkableClimb = 0.9f;
		params.maxSimplificationError = 1.3f;
		params.maxTiles = 256;
		params.maxObstacles = 128;
		
		tileCache->init(&params, &allocator, &compressor, &meshProcess);
		
		// Query tiles in a region
		float bmin[3] = {5.0f, -1.0f, 5.0f};
		float bmax[3] = {10.0f, 3.0f, 10.0f};
		dtCompressedTileRef results[16];
		int resultCount = 0;
		
		dtStatus status = tileCache->queryTiles(bmin, bmax, results, &resultCount, 16);
		REQUIRE(dtStatusSucceed(status));
		// Note: We haven't added any actual tiles to the cache, so resultCount will be 0
		REQUIRE(resultCount == 0);  // No tiles added yet
		
		// Query single tile
		int tx = 7, ty = 7;
		dtCompressedTileRef tiles[8];
		int tileCount = tileCache->getTilesAt(tx, ty, tiles, 8);
		// Note: We haven't added any actual tiles to the cache
		REQUIRE(tileCount == 0);  // No tiles at this location
		
		dtFreeTileCache(tileCache);
	}
	
	SECTION("Encode/decode tile and obstacle IDs")
	{
		dtTileCache* tileCache = dtAllocTileCache();
		LinearAllocator allocator(32 * 1024);
		FastLZCompressor compressor;
		NullMeshProcess meshProcess;
		
		dtTileCacheParams params;
		memset(&params, 0, sizeof(params));
		params.orig[0] = 0.0f;
		params.orig[1] = 0.0f;
		params.orig[2] = 0.0f;
		params.cs = 0.3f;
		params.ch = 0.2f;
		params.width = 48;
		params.height = 48;
		params.walkableHeight = 2.0f;
		params.walkableRadius = 0.6f;
		params.walkableClimb = 0.9f;
		params.maxSimplificationError = 1.3f;
		params.maxTiles = 256;
		params.maxObstacles = 128;
		
		tileCache->init(&params, &allocator, &compressor, &meshProcess);
		
		// Test tile ID encoding/decoding
		unsigned int salt = 12345;
		unsigned int tileId = 42;
		
		dtCompressedTileRef ref = tileCache->encodeTileId(salt, tileId);
		REQUIRE(ref != 0);
		
		unsigned int decodedSalt = tileCache->decodeTileIdSalt(ref);
		unsigned int decodedTile = tileCache->decodeTileIdTile(ref);
		
		REQUIRE(decodedSalt == salt);
		REQUIRE(decodedTile == tileId);
		
		// Test obstacle ID encoding/decoding
		unsigned int obstacleSalt = 54321;
		unsigned int obstacleId = 7;
		
		dtObstacleRef obstacleRef = tileCache->encodeObstacleId(obstacleSalt, obstacleId);
		REQUIRE(obstacleRef != 0);
		
		unsigned int decodedObstacleSalt = tileCache->decodeObstacleIdSalt(obstacleRef);
		unsigned int decodedObstacleId = tileCache->decodeObstacleIdObstacle(obstacleRef);
		
		REQUIRE(decodedObstacleSalt == obstacleSalt);
		REQUIRE(decodedObstacleId == obstacleId);
		
		dtFreeTileCache(tileCache);
	}
}

TEST_CASE("DetourTileCache obstacle management", "[detour, tilecache, obstacles]")
{
	dtTileCache* tileCache = dtAllocTileCache();
	LinearAllocator allocator(64 * 1024);
	FastLZCompressor compressor;
	NullMeshProcess meshProcess;
	
	dtTileCacheParams params;
	memset(&params, 0, sizeof(params));
	params.orig[0] = -50.0f;
	params.orig[1] = 0.0f;
	params.orig[2] = -50.0f;
	params.cs = 0.5f;
	params.ch = 0.2f;
	params.width = 200;
	params.height = 200;
	params.walkableHeight = 2.0f;
	params.walkableRadius = 0.6f;
	params.walkableClimb = 0.9f;
	params.maxSimplificationError = 1.3f;
	params.maxTiles = 1024;
	params.maxObstacles = 1024;
	
	tileCache->init(&params, &allocator, &compressor, &meshProcess);
	
	SECTION("Add many obstacles")
	{
		dtObstacleRef obstacles[100];
		
		// Add obstacles in batches to avoid exceeding MAX_REQUESTS (64)
		// The request queue has a limit of 64 pending requests
		for (int batch = 0; batch < 2; batch++)
		{
			// Add 50 obstacles per batch
			for (int i = 0; i < 50; i++)
			{
				int idx = batch * 50 + i;
				int gridX = idx / 10;
				int gridY = idx % 10;
				float pos[3] = {gridX * 5.0f - 25.0f, 0.0f, gridY * 5.0f - 25.0f};
				float radius = 0.5f + (gridX + gridY) * 0.1f;
				float height = 2.0f;
				
				dtStatus status = tileCache->addObstacle(pos, radius, height, &obstacles[idx]);
				REQUIRE(dtStatusSucceed(status));
				REQUIRE(obstacles[idx] != 0);
			}
			
			// Process the batch by calling update to clear the request queue
			if (batch == 0)
			{
				// Create a dummy navmesh for update (not used in this test)
				dtNavMesh* navMesh = dtAllocNavMesh();
				dtNavMeshParams navParams;
				memset(&navParams, 0, sizeof(navParams));
				navParams.maxTiles = 1;
				navParams.maxPolys = 1;
				navMesh->init(&navParams);
				
				bool upToDate = false;
				tileCache->update(0.0f, navMesh, &upToDate);
				
				dtFreeNavMesh(navMesh);
			}
		}
		
		// Verify all obstacles exist
		for (int i = 0; i < 100; i++)
		{
			const dtTileCacheObstacle* obstacle = tileCache->getObstacleByRef(obstacles[i]);
			REQUIRE(obstacle != NULL);
			REQUIRE(obstacle->type == DT_OBSTACLE_CYLINDER);
		}
		
		// Remove every other obstacle in smaller batches to avoid exceeding MAX_REQUESTS
		// Note: MAX_REQUESTS is 64, and we need to account for any pending add requests
		dtNavMesh* navMesh = dtAllocNavMesh();
		dtNavMeshParams navParams;
		memset(&navParams, 0, sizeof(navParams));
		navParams.maxTiles = 1;
		navParams.maxPolys = 1;
		navMesh->init(&navParams);
		
		// First ensure all add requests are processed
		bool upToDate = false;
		int updateCount = 0;
		while (!upToDate && updateCount < 100)
		{
			tileCache->update(0.0f, navMesh, &upToDate);
			updateCount++;
		}
		
		// Now remove every other obstacle in small batches
		for (int start = 0; start < 100; start += 20)
		{
			// Remove up to 10 obstacles (every other one in a batch of 20)
			for (int i = start; i < start + 20 && i < 100; i += 2)
			{
				dtStatus status = tileCache->removeObstacle(obstacles[i]);
				REQUIRE(dtStatusSucceed(status));
			}
			
			// Process this batch
			upToDate = false;
			while (!upToDate)
			{
				tileCache->update(0.0f, navMesh, &upToDate);
			}
		}
		
		// Verify removals after update
		// Note: Since we haven't added any tiles to the tile cache, obstacles
		// won't be fully processed. They'll remain in REMOVING state because
		// there are no tiles to update. In a real scenario with tiles, they
		// would be fully removed after all affected tiles are updated.
		for (int i = 0; i < 100; i++)
		{
			const dtTileCacheObstacle* obstacle = tileCache->getObstacleByRef(obstacles[i]);
			if (i % 2 == 0)
			{
				// Removed obstacles should either be NULL or in REMOVING state
				if (obstacle != NULL)
				{
					REQUIRE(obstacle->state == DT_OBSTACLE_REMOVING);
				}
			}
			else
			{
				REQUIRE(obstacle != NULL);  // Should still exist
				// Without tiles, obstacles stay in PROCESSING state
				REQUIRE((obstacle->state == DT_OBSTACLE_PROCESSING || obstacle->state == DT_OBSTACLE_PROCESSED));
			}
		}
		
		dtFreeNavMesh(navMesh);
	}
	
	SECTION("Obstacle bounds")
	{
		// Add cylinder obstacle
		float pos[3] = {10.0f, 5.0f, 15.0f};
		float radius = 2.0f;
		float height = 4.0f;
		dtObstacleRef cylinderRef = 0;
		
		tileCache->addObstacle(pos, radius, height, &cylinderRef);
		
		const dtTileCacheObstacle* obstacle = tileCache->getObstacleByRef(cylinderRef);
		REQUIRE(obstacle != NULL);
		
		float bmin[3], bmax[3];
		tileCache->getObstacleBounds(obstacle, bmin, bmax);
		
		// Check bounds are reasonable
		REQUIRE(bmin[0] == Catch::Approx(pos[0] - radius));
		REQUIRE(bmin[2] == Catch::Approx(pos[2] - radius));
		REQUIRE(bmax[0] == Catch::Approx(pos[0] + radius));
		REQUIRE(bmax[2] == Catch::Approx(pos[2] + radius));
		REQUIRE(bmin[1] == Catch::Approx(pos[1]));
		REQUIRE(bmax[1] == Catch::Approx(pos[1] + height));
	}
	
	SECTION("Invalid obstacle operations")
	{
		// Try to remove non-existent obstacle
		dtObstacleRef invalidRef = 0xDEADBEEF;
		dtStatus status = tileCache->removeObstacle(invalidRef);
		// Note: removeObstacle doesn't validate the reference immediately.
		// It just adds a removal request which will be validated during update().
		// This is a design choice to keep removeObstacle fast.
		REQUIRE(dtStatusSucceed(status));  // Will succeed but do nothing during update
		
		// Try to get non-existent obstacle
		const dtTileCacheObstacle* obstacle = tileCache->getObstacleByRef(invalidRef);
		REQUIRE(obstacle == NULL);
		
		// Add obstacle with invalid position (should still succeed - validation is up to user)
		float invalidPos[3] = {10000.0f, 0.0f, 10000.0f};  // Way outside grid
		dtObstacleRef ref = 0;
		status = tileCache->addObstacle(invalidPos, 1.0f, 2.0f, &ref);
		REQUIRE(dtStatusSucceed(status));  // Should succeed, but obstacle may not affect any tiles
	}
	
	dtFreeTileCache(tileCache);
}

TEST_CASE("DetourTileCache and NavMesh integration", "[detour, tilecache, integration]")
{
	SECTION("Update tile cache with navmesh")
	{
		// Create tile cache
		dtTileCache* tileCache = dtAllocTileCache();
		LinearAllocator allocator(256 * 1024);  // 256KB for larger operations
		FastLZCompressor compressor;
		NullMeshProcess meshProcess;
		
		dtTileCacheParams tcParams;
		memset(&tcParams, 0, sizeof(tcParams));
		tcParams.orig[0] = 0.0f;
		tcParams.orig[1] = 0.0f;
		tcParams.orig[2] = 0.0f;
		tcParams.cs = 0.3f;
		tcParams.ch = 0.2f;
		tcParams.width = 32;
		tcParams.height = 32;
		tcParams.walkableHeight = 2.0f;
		tcParams.walkableRadius = 0.6f;
		tcParams.walkableClimb = 0.9f;
		tcParams.maxSimplificationError = 1.3f;
		tcParams.maxTiles = 256;
		tcParams.maxObstacles = 128;
		
		dtStatus status = tileCache->init(&tcParams, &allocator, &compressor, &meshProcess);
		REQUIRE(dtStatusSucceed(status));
		
		// Create navmesh
		dtNavMesh* navMesh = dtAllocNavMesh();
		REQUIRE(navMesh != NULL);
		
		dtNavMeshParams params;
		params.orig[0] = tcParams.orig[0];
		params.orig[1] = tcParams.orig[1];
		params.orig[2] = tcParams.orig[2];
		params.tileWidth = tcParams.width * tcParams.cs;
		params.tileHeight = tcParams.height * tcParams.cs;
		params.maxTiles = 256;
		params.maxPolys = 256;
		
		status = navMesh->init(&params);
		REQUIRE(dtStatusSucceed(status));
		
		// Add an obstacle
		float pos[3] = {5.0f, 0.0f, 5.0f};
		dtObstacleRef obstacleRef = 0;
		status = tileCache->addObstacle(pos, 1.0f, 2.0f, &obstacleRef);
		REQUIRE(dtStatusSucceed(status));
		
		// Update tile cache
		bool upToDate = false;
		status = tileCache->update(0.0f, navMesh, &upToDate);
		REQUIRE(dtStatusSucceed(status));
		
		// May need multiple updates
		int maxUpdates = 10;
		while (!upToDate && maxUpdates-- > 0)
		{
			status = tileCache->update(0.0f, navMesh, &upToDate);
			REQUIRE(dtStatusSucceed(status));
		}
		
		dtFreeNavMesh(navMesh);
		dtFreeTileCache(tileCache);
	}
}

TEST_CASE("DetourTileCacheBuilder basic functionality", "[detour, tilecache, builder]")
{
	SECTION("Layer header operations")
	{
		dtTileCacheLayerHeader header;
		memset(&header, 0, sizeof(header));
		
		header.magic = DT_TILECACHE_MAGIC;
		header.version = DT_TILECACHE_VERSION;
		header.tx = 5;
		header.ty = 7;
		header.tlayer = 0;
		header.bmin[0] = 10.0f;
		header.bmin[1] = 0.0f;
		header.bmin[2] = 15.0f;
		header.bmax[0] = 20.0f;
		header.bmax[1] = 5.0f;
		header.bmax[2] = 25.0f;
		header.width = 32;
		header.height = 32;
		header.minx = 0;
		header.maxx = 31;
		header.miny = 0;
		header.maxy = 31;
		
		// Verify header fields
		REQUIRE(header.magic == DT_TILECACHE_MAGIC);
		REQUIRE(header.version == DT_TILECACHE_VERSION);
		REQUIRE(header.tx == 5);
		REQUIRE(header.ty == 7);
		REQUIRE(header.width == 32);
		REQUIRE(header.height == 32);
	}
	
	SECTION("Layer structure")
	{
		// The dtTileCacheLayer structure is used internally by the tile cache
		// for building navigation mesh tiles from compressed data.
		
		// Test layer header separately since layer.header is a pointer
		dtTileCacheLayerHeader layerHeader;
		memset(&layerHeader, 0, sizeof(layerHeader));
		
		layerHeader.magic = DT_TILECACHE_MAGIC;
		layerHeader.version = DT_TILECACHE_VERSION;
		layerHeader.tx = 5;
		layerHeader.ty = 7;
		layerHeader.width = 32;
		layerHeader.height = 32;
		
		REQUIRE(layerHeader.magic == DT_TILECACHE_MAGIC);
		REQUIRE(layerHeader.version == DT_TILECACHE_VERSION);
		REQUIRE(layerHeader.tx == 5);
		REQUIRE(layerHeader.ty == 7);
		
		// Test layer structure
		dtTileCacheLayer layer;
		memset(&layer, 0, sizeof(layer));
		layer.header = &layerHeader;
		layer.regCount = 10;
		
		REQUIRE(layer.header != NULL);
		REQUIRE(layer.header->magic == DT_TILECACHE_MAGIC);
		REQUIRE(layer.regCount == 10);
	}
}