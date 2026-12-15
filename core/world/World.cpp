// World.cpp - tiles, passability, resources, hashing. Generation lives in WorldGen.cpp.
#include "core/world/World.h"
#include "core/common/Constants.h"
#include "core/world/WorldGen.h"
#include "core/navigation/Navigation.h"

namespace tge {

World::World() { tiles_.resize((size_t)w_ * h_); }
World::World(int w, int h) : w_(w), h_(h) { tiles_.resize((size_t)w_ * h_); }
void World::resize(int w, int h) { w_ = w; h_ = h; tiles_.clear(); tiles_.resize((size_t)w_ * h_); }

bool World::passable(TileCoord c) const {
    if (!inBounds(c)) return false;
    const Tile& t = tile(c);
    if (t.terrain == Terrain::DeepOcean) return false;
    if (t.fire > 0) return false;
    if (t.flood >= 50) return false;
    return true;
}

int World::moveCost(TileCoord c) const {
    if (!inBounds(c)) return 1000;
    switch (tile(c).terrain) {
        case Terrain::Grass: case Terrain::Beach: return 1;
        case Terrain::Forest: case Terrain::Desert: return 2;
        case Terrain::Hills: case Terrain::Ocean: case Terrain::Lake: return 3;
        case Terrain::Snow: return 4;
        case Terrain::Mountain: return 5;
        default: return 1000; // DeepOcean
    }
}

int World::takeResource(TileCoord c, Resource r, int amount) {
    if (!inBounds(c) || amount <= 0) return 0;
    Tile& t = tileMut(c);
    int ri = (int)r;
    int taken = amount < (int)t.stock[ri] ? amount : (int)t.stock[ri];
    t.stock[ri] = (uint16_t)(t.stock[ri] - taken);
    if (r == Resource::Food) ledger_.taken += taken;
    return taken; // never creates resources
}

void World::addResource(TileCoord c, Resource r, int amount) {
    if (!inBounds(c) || amount <= 0) return;
    Tile& t = tileMut(c);
    int ri = (int)r;
    int sum = (int)t.stock[ri] + amount;
    const int now = sum > 9999 ? 9999 : sum;
    if (r == Resource::Food) ledger_.godMode += now - (int)t.stock[ri];
    t.stock[ri] = (uint16_t)now;
}

int World::regrowFood(TileCoord c, int amount) {
    if (!inBounds(c) || amount <= 0) return 0;
    Tile& t = tileMut(c);
    const int fi = (int)Resource::Food;
    int sum = (int)t.stock[fi] + amount;
    if (sum > 9999) sum = 9999;
    const int added = sum - (int)t.stock[fi];
    t.stock[fi] = (uint16_t)sum;
    ledger_.regrown += added;
    return added;
}

void World::burnOut(TileCoord c) {
    if (!inBounds(c)) return;
    Tile& t = tileMut(c);
    ledger_.burnt += t.stock[(int)Resource::Food];
    t.stock[(int)Resource::Food] = 0;
    t.stock[(int)Resource::Wood] = 0;
    t.vegetation = 0;
    t.fire = 0;
}

long long World::totalTileFood() const {
    long long s = 0;
    for (size_t i = 0; i < tiles_.size(); ++i) s += tiles_[i].stock[(int)Resource::Food];
    return s;
}

std::vector<TileCoord> World::findPath(TileCoord from, TileCoord to) const {
    return nav::astar(*this, from, to).path;   // A* on our MinHeap (core/navigation)
}

void World::generate(Rng& world) {
    // Two draws from the world stream seed the elevation and moisture noise (see WorldGen.h).
    const int32_t elevationSeed = (int32_t)(world.next() >> 33);
    const int32_t moistureSeed = (int32_t)(world.next() >> 33);
    worldgen::generate(*this, elevationSeed, moistureSeed);
}

void World::hashInto(Fnv& f) const {
    f.add32((uint32_t)w_);
    f.add32((uint32_t)h_);
    for (size_t i = 0; i < tiles_.size(); ++i) {
        const Tile& t = tiles_[i];
        f.add8((uint8_t)t.terrain);
        f.add8(t.elevation); f.add8(t.temperature); f.add8(t.moisture);
        f.add8(t.fertility); f.add8(t.vegetation);
        for (int r = 0; r < 4; ++r) f.add16(t.stock[r]);
        f.add8(t.fire); f.add8(t.flood);
        f.add16((uint16_t)t.owner);
    }
}

SpatialGrid::SpatialGrid(int w, int h) : w_(w), h_(h) {
    cw_ = (w + CELL - 1) / CELL;
    ch_ = (h + CELL - 1) / CELL;
    cells_.resize((size_t)cw_ * (size_t)ch_);
}

int SpatialGrid::cellOf(TileCoord t) const {
    if (t.x < 0 || t.y < 0 || t.x >= w_ || t.y >= h_) return -1;
    return (t.y / CELL) * cw_ + (t.x / CELL);
}

size_t SpatialGrid::count() const {
    size_t n = 0;
    for (size_t i = 0; i < cells_.size(); ++i) n += cells_[i].size();
    return n;
}

void SpatialGrid::move(HumanId id, TileCoord from, TileCoord to) {
    const int a = cellOf(from), b = cellOf(to);
    if (a >= 0) {
        DynArray<Entry>& cell = cells_[(size_t)a];
        for (size_t i = 0; i < cell.size(); ++i)
            if (cell[i].id == id) {
                if (a == b) { cell[i].pos = to; return; }         // same cell: only the tile changes
                cell.swapRemoveAt(i);
                break;
            }
    }
    if (b >= 0) cells_[(size_t)b].push_back(Entry{id, to});
}

void SpatialGrid::nearby(TileCoord c, int radius, std::vector<HumanId>& out, TraceSink* trace) const {
    if (w_ <= 0 || h_ <= 0 || radius < 0) return;
    int x0 = c.x - radius, y0 = c.y - radius, x1 = c.x + radius, y1 = c.y + radius;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= w_) x1 = w_ - 1;
    if (y1 >= h_) y1 = h_ - 1;
    if (x0 > x1 || y0 > y1) return;
    for (int cy = y0 / CELL; cy <= y1 / CELL; ++cy)
        for (int cx = x0 / CELL; cx <= x1 / CELL; ++cx) {
            const int k = cy * cw_ + cx;
            const DynArray<Entry>& cell = cells_[(size_t)k];
            if (trace) trace->add(TraceKind::Visit, 2, k, (int)cell.size());
            for (size_t i = 0; i < cell.size(); ++i) {
                const TileCoord p = cell[i].pos;
                const bool inside = p.x >= c.x - radius && p.x <= c.x + radius && p.y >= c.y - radius && p.y <= c.y + radius;
                if (trace) trace->add(TraceKind::Compare, 3, cell[i].id, k, inside ? 1 : 0);
                if (inside) out.push_back(cell[i].id);
            }
        }
}

} // namespace tge
