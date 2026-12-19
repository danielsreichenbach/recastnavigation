#!/usr/bin/env python3
"""Compare Catch2 benchmark XML runs against a committed baseline.

Usage:
    compare_benchmarks.py BASELINE.xml RESULTS.xml [--threshold-percent N]

Only the BenchmarkResults name/estimatedDuration pairs are compared; the
rest of the XML (timestamps, RNG seeds, source lines) varies run to run.
Shared CI runners are noisy, so the default threshold is generous (30%);
real regressions in this code base are multiples, not percentages.

Exit codes:
    0  no benchmark regressed beyond the threshold
    1  at least one benchmark regressed, or a baselined benchmark vanished
    2  baseline or results file could not be read
"""

import argparse
import sys
import xml.etree.ElementTree as ET


def collect(path):
    """Map benchmark name -> estimatedDuration from a Catch2 XML report."""
    results = {}
    for bench in ET.parse(path).iter("BenchmarkResults"):
        name = bench.get("name")
        duration = bench.get("estimatedDuration")
        if name is not None and duration is not None:
            results[name] = float(duration)
    return results


def main():
    parser = argparse.ArgumentParser(description="Compare benchmark runs against a baseline.")
    parser.add_argument("baseline", help="committed baseline XML")
    parser.add_argument("results", help="current run XML")
    parser.add_argument("--threshold-percent", type=float, default=30.0,
                        help="maximum allowed regression per benchmark (default: 30)")
    args = parser.parse_args()

    try:
        base = collect(args.baseline)
        cur = collect(args.results)
    except (OSError, ET.ParseError) as exc:
        print(f"::error::cannot read benchmark XML: {exc}", file=sys.stderr)
        return 2

    if not base:
        print("::error::baseline contains no BenchmarkResults entries", file=sys.stderr)
        return 2

    regressions = []
    for name in sorted(base):
        if name not in cur:
            print(f"::error::baselined benchmark disappeared: {name}")
            regressions.append(name)
            continue
        old, new = base[name], cur[name]
        if old <= 0:
            continue
        change = (new - old) / old * 100.0
        if change > args.threshold_percent:
            print(f"::error::REGRESSION {name}: {old:.4g} -> {new:.4g} (+{change:.1f}%)")
            regressions.append(name)
        elif change < -args.threshold_percent:
            print(f"improvement: {name}: {old:.4g} -> {new:.4g} ({change:.1f}%)")

    for name in sorted(cur):
        if name not in base:
            print(f"new benchmark (not in baseline): {name}")

    if regressions:
        print(f"::error::{len(regressions)} benchmark(s) regressed beyond "
              f"{args.threshold_percent:.0f}% or disappeared", file=sys.stderr)
        return 1

    print(f"OK: no regression beyond {args.threshold_percent:.0f}%")
    return 0


if __name__ == "__main__":
    sys.exit(main())