#include "CliContext.h"
#include "MeshLoaderObj.h"
#include "NavMeshFormat.h"
#include "Recast.h"
#include "RecastDump.h"
#include "DetourNavMesh.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <algorithm>
#include <vector>
#include <numeric>

// Forward declarations from BuildNavMesh.cpp and FindPath.cpp.
dtNavMesh* buildNavMesh(rcContext* ctx, const float* verts, int nverts,
                        const int* tris, int ntris, const rcConfig& cfg);
int findPath(dtNavMesh* navMesh, const float* startPos, const float* endPos,
             float* straightPath, int maxPath);

static void printUsage()
{
	fprintf(stderr,
		"Usage:\n"
		"  RecastCLI build --input <FILE> --output <FILE> [OPTIONS]\n"
		"  RecastCLI bench --input <FILE> [--iterations N] [OPTIONS]\n"
		"  RecastCLI find-path --mesh <FILE> --start X,Y,Z --end X,Y,Z [--output <FILE>]\n"
		"\n"
		"Build/bench options:\n"
		"  --cs FLOAT                       Cell size (default: 0.3)\n"
		"  --ch FLOAT                       Cell height (default: 0.2)\n"
		"  --walkable-slope-angle FLOAT     Max walkable slope in degrees (default: 45.0)\n"
		"  --walkable-height INT            Walkable height in cells (default: 2)\n"
		"  --walkable-climb INT             Walkable climb in cells (default: 1)\n"
		"  --walkable-radius INT            Walkable radius in cells (default: 1)\n"
		"  --max-edge-len INT               Max edge length in cells (default: 12)\n"
		"  --max-simplification-error FLOAT Max simplification error (default: 1.3)\n"
		"  --min-region-area INT            Min region area in cells (default: 8)\n"
		"  --merge-region-area INT          Merge region area in cells (default: 20)\n"
		"  --max-vertices-per-polygon INT   Max verts per polygon (default: 6)\n"
		"  --detail-sample-dist FLOAT       Detail sample distance (default: 6.0)\n"
		"  --detail-sample-max-error FLOAT  Detail sample max error (default: 1.0)\n"
		"\n"
		"Bench options:\n"
		"  --iterations INT                 Number of iterations (default: 10)\n"
	);
}

static bool parseVec3(const char* str, float* out)
{
	return sscanf(str, "%f,%f,%f", &out[0], &out[1], &out[2]) == 3;
}

static bool matchArg(const char* arg, const char* name)
{
	return strcmp(arg, name) == 0;
}

static int cmdBuild(int argc, char** argv)
{
	const char* inputPath = 0;
	const char* outputPath = 0;
	float cs = 0.3f;
	float ch = 0.2f;
	float walkableSlopeAngle = 45.0f;
	int walkableHeight = 2;
	int walkableClimb = 1;
	int walkableRadius = 1;
	int maxEdgeLen = 12;
	float maxSimplificationError = 1.3f;
	int minRegionArea = 8;
	int mergeRegionArea = 20;
	int maxVertsPerPoly = 6;
	float detailSampleDist = 6.0f;
	float detailSampleMaxError = 1.0f;

	for (int i = 0; i < argc; ++i)
	{
		if (matchArg(argv[i], "--input") && i + 1 < argc) { inputPath = argv[++i]; }
		else if (matchArg(argv[i], "--output") && i + 1 < argc) { outputPath = argv[++i]; }
		else if (matchArg(argv[i], "--cs") && i + 1 < argc) { cs = (float)atof(argv[++i]); }
		else if (matchArg(argv[i], "--ch") && i + 1 < argc) { ch = (float)atof(argv[++i]); }
		else if (matchArg(argv[i], "--walkable-slope-angle") && i + 1 < argc) { walkableSlopeAngle = (float)atof(argv[++i]); }
		else if (matchArg(argv[i], "--walkable-height") && i + 1 < argc) { walkableHeight = atoi(argv[++i]); }
		else if (matchArg(argv[i], "--walkable-climb") && i + 1 < argc) { walkableClimb = atoi(argv[++i]); }
		else if (matchArg(argv[i], "--walkable-radius") && i + 1 < argc) { walkableRadius = atoi(argv[++i]); }
		else if (matchArg(argv[i], "--max-edge-len") && i + 1 < argc) { maxEdgeLen = atoi(argv[++i]); }
		else if (matchArg(argv[i], "--max-simplification-error") && i + 1 < argc) { maxSimplificationError = (float)atof(argv[++i]); }
		else if (matchArg(argv[i], "--min-region-area") && i + 1 < argc) { minRegionArea = atoi(argv[++i]); }
		else if (matchArg(argv[i], "--merge-region-area") && i + 1 < argc) { mergeRegionArea = atoi(argv[++i]); }
		else if (matchArg(argv[i], "--max-vertices-per-polygon") && i + 1 < argc) { maxVertsPerPoly = atoi(argv[++i]); }
		else if (matchArg(argv[i], "--detail-sample-dist") && i + 1 < argc) { detailSampleDist = (float)atof(argv[++i]); }
		else if (matchArg(argv[i], "--detail-sample-max-error") && i + 1 < argc) { detailSampleMaxError = (float)atof(argv[++i]); }
		else
		{
			fprintf(stderr, "Unknown option: %s\n", argv[i]);
			return 1;
		}
	}

	if (!inputPath || !outputPath)
	{
		fprintf(stderr, "Both --input and --output are required.\n");
		printUsage();
		return 1;
	}

	// Load input mesh.
	rcMeshLoaderObj mesh;
	if (!mesh.load(inputPath))
	{
		fprintf(stderr, "ERROR: Could not load input mesh: %s\n", inputPath);
		return 2;
	}

	fprintf(stderr, "Loaded mesh: %d vertices, %d triangles\n",
	        mesh.getVertCount(), mesh.getTriCount());

	// Calculate mesh bounds.
	const float* verts = mesh.getVerts();
	const int nverts = mesh.getVertCount();
	const int* tris = mesh.getTris();
	const int ntris = mesh.getTriCount();

	float bmin[3], bmax[3];
	rcCalcBounds(verts, nverts, bmin, bmax);

	fprintf(stderr, "Mesh bounds: min=(%.2f, %.2f, %.2f) max=(%.2f, %.2f, %.2f)\n",
	        bmin[0], bmin[1], bmin[2], bmax[0], bmax[1], bmax[2]);

	// Configure build.
	rcConfig cfg;
	memset(&cfg, 0, sizeof(cfg));
	cfg.cs = cs;
	cfg.ch = ch;
	cfg.walkableSlopeAngle = walkableSlopeAngle;
	cfg.walkableHeight = walkableHeight;
	cfg.walkableClimb = walkableClimb;
	cfg.walkableRadius = walkableRadius;
	cfg.maxEdgeLen = maxEdgeLen;
	cfg.maxSimplificationError = maxSimplificationError;
	cfg.minRegionArea = minRegionArea;
	cfg.mergeRegionArea = mergeRegionArea;
	cfg.maxVertsPerPoly = maxVertsPerPoly;
	cfg.detailSampleDist = detailSampleDist < 0.9f ? 0 : cs * detailSampleDist;
	cfg.detailSampleMaxError = ch * detailSampleMaxError;
	rcVcopy(cfg.bmin, bmin);
	rcVcopy(cfg.bmax, bmax);
	rcCalcGridSize(cfg.bmin, cfg.bmax, cfg.cs, &cfg.width, &cfg.height);

	fprintf(stderr, "Grid size: %d x %d\n", cfg.width, cfg.height);

	// Build navmesh.
	CliContext ctx;
	dtNavMesh* navMesh = buildNavMesh(&ctx, verts, nverts, tris, ntris, cfg);
	if (!navMesh)
	{
		fprintf(stderr, "ERROR: Navigation mesh build failed.\n");
		return 2;
	}

	// Save.
	if (!saveNavMesh(outputPath, navMesh))
	{
		fprintf(stderr, "ERROR: Could not save navmesh to: %s\n", outputPath);
		dtFreeNavMesh(navMesh);
		return 2;
	}

	float totalTimeMs = ctx.getAccumulatedTime(RC_TIMER_TOTAL) / 1000.0f;
	fprintf(stderr, "Saved navmesh to: %s (%.1f ms)\n", outputPath, totalTimeMs);

	dtFreeNavMesh(navMesh);
	return 0;
}

static int cmdFindPath(int argc, char** argv)
{
	const char* meshPath = 0;
	const char* outputPath = 0;
	float startPos[3] = {0, 0, 0};
	float endPos[3] = {0, 0, 0};
	bool hasStart = false;
	bool hasEnd = false;

	for (int i = 0; i < argc; ++i)
	{
		if (matchArg(argv[i], "--mesh") && i + 1 < argc) { meshPath = argv[++i]; }
		else if (matchArg(argv[i], "--output") && i + 1 < argc) { outputPath = argv[++i]; }
		else if (matchArg(argv[i], "--start") && i + 1 < argc)
		{
			if (!parseVec3(argv[++i], startPos))
			{
				fprintf(stderr, "Invalid start position format. Use X,Y,Z\n");
				return 1;
			}
			hasStart = true;
		}
		else if (matchArg(argv[i], "--end") && i + 1 < argc)
		{
			if (!parseVec3(argv[++i], endPos))
			{
				fprintf(stderr, "Invalid end position format. Use X,Y,Z\n");
				return 1;
			}
			hasEnd = true;
		}
		else
		{
			fprintf(stderr, "Unknown option: %s\n", argv[i]);
			return 1;
		}
	}

	if (!meshPath || !hasStart || !hasEnd)
	{
		fprintf(stderr, "--mesh, --start, and --end are required.\n");
		printUsage();
		return 1;
	}

	// Load navmesh.
	dtNavMesh* navMesh = loadNavMesh(meshPath);
	if (!navMesh)
	{
		fprintf(stderr, "ERROR: Could not load navmesh: %s\n", meshPath);
		return 2;
	}

	fprintf(stderr, "Loaded navmesh from: %s\n", meshPath);
	fprintf(stderr, "Finding path from (%.2f,%.2f,%.2f) to (%.2f,%.2f,%.2f)\n",
	        startPos[0], startPos[1], startPos[2],
	        endPos[0], endPos[1], endPos[2]);

	// Find path.
	static const int MAX_PATH_PTS = 256;
	float straightPath[MAX_PATH_PTS * 3];

	int npts = findPath(navMesh, startPos, endPos, straightPath, MAX_PATH_PTS);
	if (npts < 0)
	{
		fprintf(stderr, "ERROR: Pathfinding failed.\n");
		dtFreeNavMesh(navMesh);
		return 2;
	}

	fprintf(stderr, "Found path with %d waypoints\n", npts);

	// Output waypoints.
	FILE* out = stdout;
	if (outputPath)
	{
		out = fopen(outputPath, "w");
		if (!out)
		{
			fprintf(stderr, "ERROR: Could not open output file: %s\n", outputPath);
			dtFreeNavMesh(navMesh);
			return 2;
		}
	}

	for (int i = 0; i < npts; ++i)
	{
		fprintf(out, "%f,%f,%f\n", straightPath[i*3], straightPath[i*3+1], straightPath[i*3+2]);
	}

	if (outputPath)
		fclose(out);

	dtFreeNavMesh(navMesh);
	return 0;
}

static int cmdBench(int argc, char** argv)
{
	const char* inputPath = 0;
	int iterations = 10;
	float cs = 0.3f;
	float ch = 0.2f;
	float walkableSlopeAngle = 45.0f;
	int walkableHeight = 2;
	int walkableClimb = 1;
	int walkableRadius = 1;
	int maxEdgeLen = 12;
	float maxSimplificationError = 1.3f;
	int minRegionArea = 8;
	int mergeRegionArea = 20;
	int maxVertsPerPoly = 6;
	float detailSampleDist = 6.0f;
	float detailSampleMaxError = 1.0f;

	for (int i = 0; i < argc; ++i)
	{
		if (matchArg(argv[i], "--input") && i + 1 < argc) { inputPath = argv[++i]; }
		else if (matchArg(argv[i], "--iterations") && i + 1 < argc) { iterations = atoi(argv[++i]); }
		else if (matchArg(argv[i], "--cs") && i + 1 < argc) { cs = (float)atof(argv[++i]); }
		else if (matchArg(argv[i], "--ch") && i + 1 < argc) { ch = (float)atof(argv[++i]); }
		else if (matchArg(argv[i], "--walkable-slope-angle") && i + 1 < argc) { walkableSlopeAngle = (float)atof(argv[++i]); }
		else if (matchArg(argv[i], "--walkable-height") && i + 1 < argc) { walkableHeight = atoi(argv[++i]); }
		else if (matchArg(argv[i], "--walkable-climb") && i + 1 < argc) { walkableClimb = atoi(argv[++i]); }
		else if (matchArg(argv[i], "--walkable-radius") && i + 1 < argc) { walkableRadius = atoi(argv[++i]); }
		else if (matchArg(argv[i], "--max-edge-len") && i + 1 < argc) { maxEdgeLen = atoi(argv[++i]); }
		else if (matchArg(argv[i], "--max-simplification-error") && i + 1 < argc) { maxSimplificationError = (float)atof(argv[++i]); }
		else if (matchArg(argv[i], "--min-region-area") && i + 1 < argc) { minRegionArea = atoi(argv[++i]); }
		else if (matchArg(argv[i], "--merge-region-area") && i + 1 < argc) { mergeRegionArea = atoi(argv[++i]); }
		else if (matchArg(argv[i], "--max-vertices-per-polygon") && i + 1 < argc) { maxVertsPerPoly = atoi(argv[++i]); }
		else if (matchArg(argv[i], "--detail-sample-dist") && i + 1 < argc) { detailSampleDist = (float)atof(argv[++i]); }
		else if (matchArg(argv[i], "--detail-sample-max-error") && i + 1 < argc) { detailSampleMaxError = (float)atof(argv[++i]); }
		else
		{
			fprintf(stderr, "Unknown option: %s\n", argv[i]);
			return 1;
		}
	}

	if (!inputPath)
	{
		fprintf(stderr, "--input is required.\n");
		printUsage();
		return 1;
	}

	if (iterations < 1) iterations = 1;

	// Load input mesh.
	rcMeshLoaderObj mesh;
	if (!mesh.load(inputPath))
	{
		fprintf(stderr, "ERROR: Could not load input mesh: %s\n", inputPath);
		return 2;
	}

	fprintf(stderr, "Loaded mesh: %d vertices, %d triangles\n",
	        mesh.getVertCount(), mesh.getTriCount());

	const float* verts = mesh.getVerts();
	const int nverts = mesh.getVertCount();
	const int* tris = mesh.getTris();
	const int ntris = mesh.getTriCount();

	float bmin[3], bmax[3];
	rcCalcBounds(verts, nverts, bmin, bmax);

	rcConfig cfg;
	memset(&cfg, 0, sizeof(cfg));
	cfg.cs = cs;
	cfg.ch = ch;
	cfg.walkableSlopeAngle = walkableSlopeAngle;
	cfg.walkableHeight = walkableHeight;
	cfg.walkableClimb = walkableClimb;
	cfg.walkableRadius = walkableRadius;
	cfg.maxEdgeLen = maxEdgeLen;
	cfg.maxSimplificationError = maxSimplificationError;
	cfg.minRegionArea = minRegionArea;
	cfg.mergeRegionArea = mergeRegionArea;
	cfg.maxVertsPerPoly = maxVertsPerPoly;
	cfg.detailSampleDist = detailSampleDist < 0.9f ? 0 : cs * detailSampleDist;
	cfg.detailSampleMaxError = ch * detailSampleMaxError;
	rcVcopy(cfg.bmin, bmin);
	rcVcopy(cfg.bmax, bmax);
	rcCalcGridSize(cfg.bmin, cfg.bmax, cfg.cs, &cfg.width, &cfg.height);

	fprintf(stderr, "Grid size: %d x %d\n", cfg.width, cfg.height);
	fprintf(stderr, "Running %d iterations...\n\n", iterations);

	std::vector<double> durations;
	durations.reserve(iterations);

	int lastTotalUsec = 0;
	CliContext ctx;

	for (int iter = 0; iter < iterations; ++iter)
	{
		dtNavMesh* navMesh = buildNavMesh(&ctx, verts, nverts, tris, ntris, cfg);
		if (!navMesh)
		{
			fprintf(stderr, "ERROR: Navigation mesh build failed on iteration %d.\n", iter + 1);
			return 2;
		}

		lastTotalUsec = ctx.getAccumulatedTime(RC_TIMER_TOTAL);
		double totalMs = lastTotalUsec / 1000.0;
		durations.push_back(totalMs);
		fprintf(stderr, "  [%3d/%d] %.2fms\r", iter + 1, iterations, totalMs);

		dtFreeNavMesh(navMesh);
	}
	fprintf(stderr, "\n");

	// Compute statistics.
	std::sort(durations.begin(), durations.end());
	double sum = std::accumulate(durations.begin(), durations.end(), 0.0);
	double mean = sum / (double)durations.size();
	double minMs = durations.front();
	double maxMs = durations.back();
	double median;
	if (durations.size() % 2 == 0)
		median = (durations[durations.size()/2 - 1] + durations[durations.size()/2]) / 2.0;
	else
		median = durations[durations.size()/2];

	double variance = 0.0;
	for (size_t i = 0; i < durations.size(); ++i)
	{
		double diff = durations[i] - mean;
		variance += diff * diff;
	}
	variance /= (double)durations.size();
	double stddev = sqrt(variance);

	fprintf(stderr, "\nResults (%d iterations):\n", iterations);
	fprintf(stderr, "  Min:    %8.2fms\n", minMs);
	fprintf(stderr, "  Max:    %8.2fms\n", maxMs);
	fprintf(stderr, "  Mean:   %8.2fms\n", mean);
	fprintf(stderr, "  Median: %8.2fms\n", median);
	fprintf(stderr, "  StdDev: %8.2fms\n", stddev);
	fprintf(stderr, "\n");

	fprintf(stderr, "Per-stage breakdown (last iteration):\n");
	duLogBuildTimes(ctx, lastTotalUsec);

	return 0;
}

int main(int argc, char** argv)
{
	if (argc < 2)
	{
		printUsage();
		return 1;
	}

	if (matchArg(argv[1], "build"))
		return cmdBuild(argc - 2, argv + 2);

	if (matchArg(argv[1], "bench"))
		return cmdBench(argc - 2, argv + 2);

	if (matchArg(argv[1], "find-path"))
		return cmdFindPath(argc - 2, argv + 2);

	fprintf(stderr, "Unknown command: %s\n", argv[1]);
	printUsage();
	return 1;
}
