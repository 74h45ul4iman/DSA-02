// ComplexityLab.h - "big-O measured, not claimed": runs our own structures and algorithms headless on
// real data and reads their counters (DsaStats, PathResult), never a clock.
//   Lookups: for n = 10, 20, ... 80 people (the first n distinct names of the live population, key =
//            FNV-1a hash of the name, as NameIndex uses), every key is searched once in
//              - our HashTable  (DsaStats::probes per get: chain entries inspected)
//              - our AvlTree    (DsaStats::comparisons per find)
//              - a linear scan of a DynArray (comparisons until found)
//   Paths:   50 seeded random pairs of passable tiles on the live world; BFS, Dijkstra and A* each
//            report PathResult::expanded. Rows are sorted by Manhattan distance (our mergeSort).
// Pure: reads the humans and the world, changes nothing, uses its own Rng(seed): never the sim's.
// Complexity: lookups O(sum n log n); paths O(50 * V log V). Well under a second for 80 people + 64x64.
// Who uses it: the Lens Complexity Lab view, tests.
#pragma once
#include <cstdint>
#include "core/dsa/DynArray.h"
#include "core/humans/Human.h"
#include "core/world/World.h"

namespace tge {
namespace lab {

struct LookupRow {
    int n = 0;                      // keys in each structure (= searches made)
    uint64_t hashProbes = 0;        // totals over the n searches
    uint64_t avlCompares = 0;
    uint64_t scanCompares = 0;
    int avlHeight = 0;
    int hashBuckets = 0;
};

struct PathRow {
    int distance = 0;               // Manhattan distance start -> goal
    int bfs = 0, dijkstra = 0, astar = 0;   // tiles expanded
    int cost = 0;                   // A* path cost (= Dijkstra's)
};

struct Result {
    DynArray<LookupRow> lookups;    // ascending n
    DynArray<PathRow> paths;        // ascending distance, then bfs, then astar
    int pathPairsTried = 0;         // pairs drawn (unreachable pairs are skipped)
};

// n runs 10, 20, ... up to maxN, capped by the number of distinct names available.
Result run(const DynArray<Human>& humans, const World& world, uint64_t seed, int maxN = 80, int pathCount = 50);

} // namespace lab
} // namespace tge
