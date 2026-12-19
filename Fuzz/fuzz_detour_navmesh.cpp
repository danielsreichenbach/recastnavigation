// libFuzzer target: parse arbitrary bytes as a serialized Detour navmesh.
//
// This is the untrusted-input path a game hits when it loads a navmesh from
// disk or network. It exercises dtNavMesh::init -> addTile -> tile parsing
// (link freelist, connectIntLinks, BV tree, off-mesh connections), then runs
// a couple of queries over the parsed tile.
//
// Build with the linux-fuzz preset (Clang + libFuzzer + ASan). See README.md.
#include "DetourNavMesh.h"
#include "DetourNavMeshQuery.h"

#include <string.h>
#include <vector>

extern "C" int LLVMFuzzerTestOneInput(const unsigned char* data, size_t size)
{
	// init() casts the buffer to dtMeshHeader* and reads several fields.
	// Require a full header so those reads stay in bounds.
	if (size < sizeof(dtMeshHeader))
		return 0;

	// addTile writes into the tile buffer (it builds the links freelist in
	// place), so hand init() a private copy. libFuzzer forbids mutating its
	// own input buffer.
	std::vector<unsigned char> buf(size);
	memcpy(buf.data(), data, size);

	dtNavMesh mesh;
	if (dtStatusFailed(mesh.init(buf.data(), (int)size, 0)))
		return 0;

	// If the tile parsed, exercise the query path as well.
	dtNavMeshQuery query;
	if (dtStatusSucceed(query.init(&mesh, 1024)))
	{
		const float pos[3] = { 0, 0, 0 };
		const float extents[3] = { 1000.0f, 1000.0f, 1000.0f };

		dtPolyRef nearestRef = 0;
		query.findNearestPoly(pos, extents, nullptr, &nearestRef, nullptr);

		if (nearestRef)
		{
			const float end[3] = { 1, 0, 1 };
			dtPolyRef path[32];
			int pathCount = 0;
			query.findPath(nearestRef, nearestRef, pos, end, nullptr, path, &pathCount, 32);
		}
	}

	return 0;
}