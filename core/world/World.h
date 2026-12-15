// World.h — world contract (P2 OWNS the real implementation).
// Purpose: tile grid + resource/passability API consumed by P1 sim, P3 humans, P4 gui.
// Generation: core/world/WorldGen (noise island). Regrowth: core/world/Ecology.
// Pathfinding: core/navigation (BFS, Dijkstra, A*). The public API is frozen (additions only).
// Complexity: tile/passable/moveCost/take/add O(1); findPath O(V log V) A*.
// Who uses it: everyone.
#pragma once
#include <vector>
#include "core/common/Types.h"
#include "core/common/Constants.h"
#include "core/common/Rng.h"
#include "core/common/Fnv.h"
#include "core/dsa/DynArray.h"
#include "core/viz/TraceSink.h"

namespace tge {

struct Tile {
    Terrain terrain = Terrain::Grass;
    uint8_t elevation = 0, temperature = 50, moisture = 50, fertility = 50, vegetation = 0;
    uint16_t stock[4] = {0, 0, 0, 0}; // per Resource (Food, Water, Wood, Stone)
    uint8_t fire = 0;                 // 0 = none, >0 = burning ticks left
    uint8_t flood = 0;                // 0..100 water depth
    int16_t owner = -1;               // settlement id or -1
};

// Food accounting (diagnostics only: NOT hashed, NOT saved, a loaded game starts at 0).
// Invariant (tested): tile food now == tile food at start + regrown + godMode - taken - burnt.
struct FoodLedger {
    long long taken = 0;     // removed from tiles by takeResource (foraging)
    long long regrown = 0;   // added by the Ecology system (regrowFood)
    long long godMode = 0;   // added by addResource (God Mode commands, tools)
    long long burnt = 0;     // destroyed by fire (World::burnOut, Wildfire)
};

class World {
    int w_ = WORLD_W, h_ = WORLD_H;
    DynArray<Tile> tiles_;
    FoodLedger ledger_;

    int idx(TileCoord c) const { return (int)c.y * w_ + (int)c.x; }
    bool inBounds(TileCoord c) const { return c.x >= 0 && c.y >= 0 && c.x < w_ && c.y < h_; }

public:
    World();
    World(int w, int h);                       // scenario-sized world (empire scenario: 96x96)
    void resize(int w, int h);                 // persistence restore only
    int width() const { return w_; }
    int height() const { return h_; }
    const Tile& tile(TileCoord c) const { return tiles_[idx(c)]; }
    Tile& tileMut(TileCoord c) { return tiles_[idx(c)]; } // for P2 systems / God Mode

    bool passable(TileCoord c) const;
    int  moveCost(TileCoord c) const;
    int  takeResource(TileCoord c, Resource r, int amount); // returns what was REALLY taken
    void addResource(TileCoord c, Resource r, int amount);  // God Mode / tools (ledger: godMode)
    int  regrowFood(TileCoord c, int amount);               // Ecology only (ledger: regrown); returns what was added
    // A burnt-out tile: vegetation, food and wood gone (ledger: burnt). Wildfire only. O(1).
    void burnOut(TileCoord c);
    bool contains(TileCoord c) const { return inBounds(c); }
    long long totalTileFood() const;                        // O(tiles)
    const FoodLedger& ledger() const { return ledger_; }

    // A* on our MinHeap (core/navigation/Navigation.h). Path excludes `from`, ends at `to`.
    // Empty when `to` is unreachable or equals `from`.
    std::vector<TileCoord> findPath(TileCoord from, TileCoord to) const;

    // One-time generation (floats allowed here ONLY). Deterministic via world RNG.
    void generate(Rng& world);

    void hashInto(Fnv& f) const; // canonical state for determinism
};

// SpatialGrid: a uniform grid of CELL x CELL tiles (8 x 8; the 64 x 64 map = 8 x 8 = 64 cells). Each cell
// keeps a bucket of (id, tile). nearby(c, r) visits only the cells that overlap the square
// [c.x-r, c.x+r] x [c.y-r, c.y+r] and returns the ids whose tile is inside it (Chebyshev distance <= r).
// The result is a SET: callers sort it (social::neighbours sorts by id), so bucket order never matters.
// Complexity: move O(bucket) (swap-remove), nearby O(cells touched + entries in them), cellOf O(1).
// Who uses it: HumanSystem (rebuilt every tick, derived, never saved), social::neighbours, Lens Grid view.
// Trace (optional, never changes the result): Visit line 2 per cell (a = cell, b = bucket size),
// Compare line 3 per entry (a = id, b = cell, c = 1 if inside); lines = data/pseudocode/grid.txt.
class SpatialGrid {
public:
    static constexpr int CELL = 8;
    struct Entry { HumanId id; TileCoord pos; };
    SpatialGrid(int w = 0, int h = 0);
    void move(HumanId id, TileCoord from, TileCoord to);   // from off the map = insert, to off the map = remove
    void nearby(TileCoord c, int radius, std::vector<HumanId>& out, TraceSink* trace = nullptr) const;
    int cellSize() const { return CELL; }
    int cellsX() const { return cw_; }
    int cellsY() const { return ch_; }
    int cellOf(TileCoord t) const;                        // -1 off the map
    const DynArray<Entry>& bucket(int cell) const { return cells_[(size_t)cell]; }
    size_t count() const;                                 // entries in all buckets
private:
    int w_ = 0, h_ = 0, cw_ = 0, ch_ = 0;
    DynArray<DynArray<Entry>> cells_;
};

} // namespace tge
