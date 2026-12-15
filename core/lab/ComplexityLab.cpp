// ComplexityLab.cpp - see ComplexityLab.h. Everything is counted by the structures themselves.
#include "core/lab/ComplexityLab.h"
#include "core/common/Rng.h"
#include "core/dsa/AvlTree.h"
#include "core/dsa/DsaStats.h"
#include "core/dsa/HashTable.h"
#include "core/dsa/Sorting.h"
#include "core/humans/NameIndex.h"
#include "core/navigation/Navigation.h"

namespace tge {
namespace lab {

namespace {
bool pathLess(const PathRow& a, const PathRow& b) {
    if (a.distance != b.distance) return a.distance < b.distance;
    if (a.bfs != b.bfs) return a.bfs < b.bfs;
    return a.astar < b.astar;
}
int absInt(int v) { return v < 0 ? -v : v; }
} // namespace

Result run(const DynArray<Human>& humans, const World& world, uint64_t seed, int maxN, int pathCount) {
    Result res;

    // Distinct name keys in id order (a duplicate name would be the same key: skipped).
    DynArray<int32_t> keys;
    {
        HashTable<int> seen;
        for (size_t i = 0; i < humans.size() && (int)keys.size() < maxN; ++i) {
            const int32_t k = NameIndex::keyOf(humans[i].name);
            if (seen.contains(k)) continue;
            seen.put(k, 1);
            keys.push_back(k);
        }
    }
    for (int n = 10; n <= (int)keys.size(); n += 10) {
        LookupRow row;
        row.n = n;
        DsaStats hs, as;
        HashTable<int> table;
        AvlTree<int32_t, int> tree;
        for (int i = 0; i < n; ++i) { table.put(keys[(size_t)i], i); tree.insert(keys[(size_t)i], i); }
        table.setStats(&hs);                                  // count the searches only, not the building
        tree.setStats(&as);
        int out = 0;
        for (int i = 0; i < n; ++i) {
            table.get(keys[(size_t)i], out);
            tree.find(keys[(size_t)i], out);
            for (int j = 0; j < n; ++j) {                         // linear scan: compare until found
                ++row.scanCompares;
                if (keys[(size_t)j] == keys[(size_t)i]) break;
            }
        }
        row.hashProbes = hs.probes;
        row.avlCompares = as.comparisons;
        row.avlHeight = tree.treeHeight();
        row.hashBuckets = (int)table.bucketCount();
        res.lookups.push_back(row);
    }

    // Paths: random passable pairs from our own Rng stream.
    Rng rng(seed);
    const int W = world.width(), H = world.height();
    auto randomPassable = [&](TileCoord& t) {
        for (int tries = 0; tries < 2000; ++tries) {
            t = TileCoord{(decltype(TileCoord::x))rng.range(0, W - 1), (decltype(TileCoord::y))rng.range(0, H - 1)};
            if (world.passable(t)) return true;
        }
        return false;
    };
    for (int p = 0; p < pathCount; ++p) {
        TileCoord a, b;
        if (!randomPassable(a) || !randomPassable(b)) break;
        ++res.pathPairsTried;
        const nav::PathResult rb = nav::bfs(world, a, b);
        if (!rb.found) continue;                                  // another island: no path for anyone
        const nav::PathResult rd = nav::dijkstra(world, a, b);
        const nav::PathResult ra = nav::astar(world, a, b);
        PathRow row;
        row.distance = absInt(a.x - b.x) + absInt(a.y - b.y);
        row.bfs = rb.expanded;
        row.dijkstra = rd.expanded;
        row.astar = ra.expanded;
        row.cost = ra.cost;
        res.paths.push_back(row);
    }
    mergeSort<PathRow>(res.paths, pathLess);
    return res;
}

} // namespace lab
} // namespace tge
