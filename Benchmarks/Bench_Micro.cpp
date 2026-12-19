// Microbenchmarks for Recast's temporary vector, using Catch2's built-in
// benchmarking (resampling, confidence intervals, outlier removal).
//
// This replaces the hand-rolled Bench_rcVector.cpp, which was POSIX-only,
// printed raw nanosecond counts, and ran inside the normal test suite.
//
// Run with: ./Benchmarks "[micro]"
#include "Recast.h"
#include "RecastAlloc.h"
#include "catch2/catch_all.hpp"

#include <vector>

// Volatile sink defeats dead-code elimination without returning a stack address.
static volatile int g_sink = 0;

static const int kNumInserts = 100000;

TEST_CASE("rcTempVector vs std::vector", "[benchmark][micro]")
{
	BENCHMARK("rcTempVector<int>::push_back")
	{
		rcTempVector<int> v;
		for (int j = 0; j < kNumInserts; ++j)
			v.push_back(j);
		g_sink = v.data()[kNumInserts - 1];
	};

	BENCHMARK("rcTempVector<int>::push_back (reserved)")
	{
		rcTempVector<int> v;
		v.reserve(kNumInserts);
		for (int j = 0; j < kNumInserts; ++j)
			v.push_back(j);
		g_sink = v.data()[kNumInserts - 1];
	};

	BENCHMARK("rcTempVector<int>::resize")
	{
		rcTempVector<int> v;
		v.resize(kNumInserts, 2);
		g_sink = v.data()[kNumInserts - 1];
	};

	BENCHMARK("std::vector<int>::push_back")
	{
		std::vector<int> v;
		for (int j = 0; j < kNumInserts; ++j)
			v.push_back(j);
		g_sink = v.data()[kNumInserts - 1];
	};

	BENCHMARK("std::vector<int>::push_back (reserved)")
	{
		std::vector<int> v;
		v.reserve(kNumInserts);
		for (int j = 0; j < kNumInserts; ++j)
			v.push_back(j);
		g_sink = v.data()[kNumInserts - 1];
	};

	BENCHMARK("std::vector<int>::resize")
	{
		std::vector<int> v;
		v.resize(kNumInserts, 2);
		g_sink = v.data()[kNumInserts - 1];
	};
}