// Navigation.h - shortest paths on the tile grid: BFS, Dijkstra, A*, and a multi-source BFS field.
// Purpose: World::findPath (A*), human walking, the Lens "Path" race (BFS vs Dijkstra vs A* on the
//          same two tiles), and distance fields (later: flee from fire).
// Graph: implicit. Nodes = passable tiles (index = y*W + x); edges = the 4 neighbours in the fixed
//          order up, right, down, left; entering a tile costs World::moveCost(tile) (1..5).
// Algorithms (all hand-written on our DSA):
//   bfs      : our Queue. Fewest STEPS, ignores cost (optimal only for uniform cost).
//   dijkstra : our MinHeap, key = g, ties by tile index. Optimal for non-negative costs.
//   astar    : our MinHeap, key = (f, h), ties by tile index; h = Manhattan * min tile cost (1),
//              admissible and consistent, so A* returns the same cost as Dijkstra (tested on 1000 pairs)
//              while expanding fewer tiles.
//   Lazy deletion: a tile may sit in the heap several times; stale entries are skipped when popped.
// Trace (optional, see core/viz/TraceSink.h; never changes results):
//   Enqueue/Push a=tile b=g c=f(or 0) | Dequeue/Pop a=tile b=key | Expand a=tile b=g | PathNode a=tile.
//   Lines match data/pseudocode/{bfs,dijkstra,astar}.txt.
// Complexity: BFS O(V+E); Dijkstra and A* O((V+E) log V). V <= 4096 here.
// Who uses it: World::findPath, HumanSystem (walking), gui Path view, tests.
// Idea from: Red Blob Games, "Introduction to A*" and "Implementation of A*" (frontier / came_from /
//          cost_so_far, tie-breaking). Our own C++ on our MinHeap, no std::priority_queue.
#pragma once
#include <vector>
#include "core/common/Types.h"
#include "core/dsa/DynArray.h"
#include "core/world/World.h"
#include "core/viz/TraceSink.h"

namespace tge {
namespace nav {

struct PathResult {
    bool found = false;
    std::vector<TileCoord> path;   // excludes the start, ends at the goal; empty if not found or start == goal
    int cost = 0;                  // sum of moveCost over the path tiles
    int expanded = 0;              // tiles taken out of the frontier and expanded
    int pushes = 0;                // frontier insertions (queue pushes for BFS, heap pushes otherwise)
    int maxFrontier = 0;           // largest frontier size seen
};

PathResult bfs(const World& w, TileCoord from, TileCoord to, TraceSink* trace = nullptr);
PathResult dijkstra(const World& w, TileCoord from, TileCoord to, TraceSink* trace = nullptr);
PathResult astar(const World& w, TileCoord from, TileCoord to, TraceSink* trace = nullptr);

// Steps from the nearest source to every tile (-1 = unreachable). out has W*H entries, index y*W+x.
void multiSourceBfs(const World& w, const DynArray<TileCoord>& sources, DynArray<int>& out);

// Manhattan distance * minimum tile cost (1): the A* heuristic.
int heuristic(TileCoord a, TileCoord b);

inline int tileIndex(const World& w, TileCoord c) { return (int)c.y * w.width() + (int)c.x; }
inline TileCoord tileAt(const World& w, int index) {
    return TileCoord{(int16_t)(index % w.width()), (int16_t)(index / w.width())};
}

} // namespace nav
} // namespace tge
