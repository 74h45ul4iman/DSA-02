// SpatialGridTest.cpp - the 8x8-cell SpatialGrid against a brute-force list of positions:
// random inserts, moves (same cell and across cells) and removals, then random square queries
// (edges and corners included). nearby() must return exactly the brute-force set, the trace must
// visit exactly the cells the square touches, and tracing must not change the result.
#include "doctest.h"
#include "core/world/World.h"
#include "core/common/Rng.h"
#include <algorithm>

using namespace tge;

namespace {

std::vector<HumanId> sorted(std::vector<HumanId> v) {
    std::sort(v.begin(), v.end());
    return v;
}

} // namespace

TEST_CASE("SpatialGrid: 8x8 cells, cellOf, off-map tiles") {
    SpatialGrid g(64, 64);
    CHECK(g.cellSize() == 8);
    CHECK(g.cellsX() == 8);
    CHECK(g.cellsY() == 8);
    CHECK(g.cellOf({0, 0}) == 0);
    CHECK(g.cellOf({7, 7}) == 0);
    CHECK(g.cellOf({8, 0}) == 1);
    CHECK(g.cellOf({0, 8}) == 8);
    CHECK(g.cellOf({63, 63}) == 63);
    CHECK(g.cellOf({-1, 0}) == -1);
    CHECK(g.cellOf({64, 3}) == -1);
    SpatialGrid odd(20, 10);                                     // partial cells at the edge
    CHECK(odd.cellsX() == 3);
    CHECK(odd.cellsY() == 2);
    CHECK(odd.cellOf({19, 9}) == 5);
}

TEST_CASE("SpatialGrid: 20k random moves, every query equals the brute-force set") {
    const int W = 64, H = 64, N = 200;
    SpatialGrid g(W, H);
    std::vector<TileCoord> pos((size_t)N, TileCoord{-1, -1});     // -1 = not in the grid
    Rng r(97531);
    for (int op = 0; op < 20000; ++op) {
        const HumanId id = r.range(0, N - 1);
        TileCoord to;
        const int kind = r.range(0, 9);
        if (kind == 0) to = TileCoord{-1, -1};                    // remove
        else if (kind <= 3 && pos[(size_t)id].x >= 0)              // small step: often the same cell
            to = TileCoord{(int16_t)std::clamp(pos[(size_t)id].x + r.range(-1, 1), 0, W - 1),
                           (int16_t)std::clamp(pos[(size_t)id].y + r.range(-1, 1), 0, H - 1)};
        else to = TileCoord{(int16_t)r.range(0, W - 1), (int16_t)r.range(0, H - 1)};
        g.move(id, pos[(size_t)id], to);
        pos[(size_t)id] = to;

        if (op % 20 == 0) {
            const TileCoord c{(int16_t)r.range(-3, W + 2), (int16_t)r.range(-3, H + 2)};
            const int rad = r.range(0, 12);
            std::vector<HumanId> want;
            size_t inGrid = 0;
            for (int i = 0; i < N; ++i) {
                const TileCoord p = pos[(size_t)i];
                if (p.x < 0) continue;
                ++inGrid;
                if (p.x >= c.x - rad && p.x <= c.x + rad && p.y >= c.y - rad && p.y <= c.y + rad) want.push_back(i);
            }
            std::vector<HumanId> got;
            g.nearby(c, rad, got);
            REQUIRE(sorted(got) == want);
            CHECK(g.count() == inGrid);
            TraceSink t;
            std::vector<HumanId> traced;
            g.nearby(c, rad, traced, &t);
            CHECK(traced == got);                                 // same set, same order
        }
    }
}

TEST_CASE("SpatialGrid trace: visits only the cells the square touches") {
    SpatialGrid g(64, 64);
    g.move(1, {-1, -1}, {10, 10});
    g.move(2, {-1, -1}, {12, 9});
    g.move(3, {-1, -1}, {40, 40});                                // far away: its cell is never visited
    TraceSink t;
    std::vector<HumanId> out;
    g.nearby({10, 10}, 3, out, &t);                               // square 7..13 x 7..13 -> cells (0,0) (1,0) (0,1) (1,1)
    int visits = 0, compares = 0;
    for (size_t k = 0; k < t.size(); ++k) {
        if (t[k].kind == TraceKind::Visit) {
            ++visits;
            CHECK((t[k].a == 0 || t[k].a == 1 || t[k].a == 8 || t[k].a == 9));
        }
        if (t[k].kind == TraceKind::Compare) ++compares;
    }
    CHECK(visits == 4);
    CHECK(compares == 2);                                         // only the two humans in those cells were looked at
    CHECK(sorted(out) == std::vector<HumanId>{1, 2});
}
