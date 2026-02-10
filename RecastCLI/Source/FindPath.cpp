#include "DetourNavMesh.h"
#include "DetourNavMeshQuery.h"
#include <stdio.h>

static const int MAX_POLYS = 256;
static const int MAX_STRAIGHT = 256;

int findPath(dtNavMesh* navMesh, const float* startPos, const float* endPos,
             float* straightPath, int maxPath)
{
	dtNavMeshQuery* navQuery = dtAllocNavMeshQuery();
	if (!navQuery)
	{
		fprintf(stderr, "ERROR: Could not allocate navmesh query.\n");
		return -1;
	}

	dtStatus status = navQuery->init(navMesh, 2048);
	if (dtStatusFailed(status))
	{
		fprintf(stderr, "ERROR: Could not init navmesh query.\n");
		dtFreeNavMeshQuery(navQuery);
		return -1;
	}

	dtQueryFilter filter;
	filter.setIncludeFlags(0xffff);
	filter.setExcludeFlags(0);

	float polyPickExt[3] = {2.0f, 4.0f, 2.0f};

	dtPolyRef startRef = 0, endRef = 0;
	float nearestStart[3], nearestEnd[3];

	navQuery->findNearestPoly(startPos, polyPickExt, &filter, &startRef, nearestStart);
	if (!startRef)
	{
		fprintf(stderr, "ERROR: Could not find nearest poly for start position.\n");
		dtFreeNavMeshQuery(navQuery);
		return -1;
	}

	navQuery->findNearestPoly(endPos, polyPickExt, &filter, &endRef, nearestEnd);
	if (!endRef)
	{
		fprintf(stderr, "ERROR: Could not find nearest poly for end position.\n");
		dtFreeNavMeshQuery(navQuery);
		return -1;
	}

	dtPolyRef polys[MAX_POLYS];
	int npolys = 0;

	status = navQuery->findPath(startRef, endRef, nearestStart, nearestEnd,
	                            &filter, polys, &npolys, MAX_POLYS);
	if (dtStatusFailed(status) || npolys == 0)
	{
		fprintf(stderr, "ERROR: Could not find path.\n");
		dtFreeNavMeshQuery(navQuery);
		return -1;
	}

	unsigned char straightPathFlags[MAX_STRAIGHT];
	dtPolyRef straightPathPolys[MAX_STRAIGHT];
	int nstraightPath = 0;

	int limit = maxPath < MAX_STRAIGHT ? maxPath : MAX_STRAIGHT;

	status = navQuery->findStraightPath(nearestStart, nearestEnd,
	                                    polys, npolys,
	                                    straightPath, straightPathFlags,
	                                    straightPathPolys, &nstraightPath, limit);
	if (dtStatusFailed(status))
	{
		fprintf(stderr, "ERROR: Could not find straight path.\n");
		dtFreeNavMeshQuery(navQuery);
		return -1;
	}

	dtFreeNavMeshQuery(navQuery);
	return nstraightPath;
}
