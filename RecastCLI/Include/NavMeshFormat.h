#ifndef NAVMESH_FORMAT_H
#define NAVMESH_FORMAT_H

class dtNavMesh;

/// Load a navmesh from MSET binary format.
/// @param[in] path File path to read from.
/// @return The loaded navmesh, or NULL on failure. Caller owns the result.
dtNavMesh* loadNavMesh(const char* path);

/// Save a navmesh in MSET binary format.
/// @param[in] path File path to write to.
/// @param[in] mesh The navmesh to save.
/// @return True if the file was written.
bool saveNavMesh(const char* path, const dtNavMesh* mesh);

#endif // NAVMESH_FORMAT_H
