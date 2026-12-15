// WorldNavFamilyTest.cpp - Phase 1: generated island, Ecology accounting, BFS/Dijkstra/A*,
// TraceSink neutrality, three-generation families (validity, determinism, save/load).
#include "doctest.h"
#include <cstdint>
#include <string>
#include "core/common/Constants.h"
#include "core/common/Tuning.h"
#include "core/history/Narrator.h"
#include "core/humans/Family.h"
#include "core/humans/HumanSystem.h"
#include "core/humans/PopulationGen.h"
#include "core/humans/Templates.h"
#include "core/navigation/Navigation.h"
#include "core/persistence/SaveLoad.h"
#include "core/sim/Simulation.h"
#include "core/viz/TraceSink.h"
#include "core/world/Ecology.h"
#include "core/world/WorldGen.h"

using namespace tge;

namespace {

uint64_t worldHash(const World& w) {
    Fnv f;
    w.hashInto(f);
    return f.h;
}

DynArray<Template> templates3() {
    DynArray<Template> t;
    std::string err;
    parseTemplates(R"({"schemaVersion":1,"templates":[{"name":"a","greed":20},{"name":"b","greed":80},{"name":"c"}]})", t, err);
    return t;
}

// A random passable tile, drawn from a test-only RNG (never a simulation stream).
TileCoord randomPassable(const World& w, Rng& r) {
    for (;;) {
        TileCoord c{(int16_t)r.range(0, w.width() - 1), (int16_t)r.range(0, w.height() - 1)};
        if (w.passable(c)) return c;
    }
}

bool adjacent(TileCoord a, TileCoord b) {
    int dx = a.x - b.x, dy = a.y - b.y;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    return dx + dy == 1;
}

// Birth tick relative to the start of the run (tick 0): living -ageDays; dead deathTick - ageDays.
long long birthTick(const Simulation& sim, HumanId id) {
    const Human& h = sim.humans()[(size_t)id];
    if (h.alive) return -(long long)h.ageDays;
    const auto& evs = sim.history().events();
    for (size_t i = 0; i < evs.size(); ++i)
        if (evs[i].type == EventType::Death && evs[i].actors.size() > 0 && evs[i].actors[0] == id)
            return (long long)evs[i].tick - h.ageDays;
    return 0;
}

} // namespace

TEST_CASE("World generation: same seed -> same tiles, different seed -> different island") {
    Simulation a(17, 0), b(17, 0), c(18, 0);
    CHECK(worldHash(a.world()) == worldHash(b.world()));
    CHECK(worldHash(a.world()) != worldHash(c.world()));
}

TEST_CASE("World generation: an island with a deep-sea rim, land, water and scarce food") {
    for (uint64_t seed : {1ull, 7ull, 17ull, 42ull}) {
        Simulation sim(seed, 0);
        const World& w = sim.world();
        int land = 0, water = 0, deepRim = 0, rim = 0;
        for (int y = 0; y < w.height(); ++y)
            for (int x = 0; x < w.width(); ++x) {
                const Tile& t = w.tile({(int16_t)x, (int16_t)y});
                if (x == 0 || y == 0 || x == w.width() - 1 || y == w.height() - 1) {
                    ++rim;
                    if (t.terrain == Terrain::DeepOcean) ++deepRim;
                }
                if (PopulationGen::isSpawnable(t.terrain)) ++land;
                if (t.terrain == Terrain::Lake || t.terrain == Terrain::Ocean) ++water;
                CHECK((int)t.stock[(int)Resource::Food] <= worldgen::foodCap(t));   // scarce: never above the cap
                CHECK(t.elevation <= 100);
                CHECK(t.moisture <= 100);
            }
        CHECK(deepRim == rim);           // nobody walks off the map
        CHECK(land > 600);               // room for a village
        CHECK(water > 100);              // something to drink
        CHECK(w.totalTileFood() < 6000); // the old placeholder held ~160,000
    }
}

TEST_CASE("Dijkstra and A* agree on cost for 1000 random pairs; A* never expands more") {
    Simulation sim(42, 0);
    const World& w = sim.world();
    Rng r(12345);
    int found = 0;
    for (int i = 0; i < 1000; ++i) {
        const TileCoord s = randomPassable(w, r), g = randomPassable(w, r);
        const nav::PathResult d = nav::dijkstra(w, s, g);
        const nav::PathResult a = nav::astar(w, s, g);
        REQUIRE(d.found == a.found);
        if (!d.found) continue;
        ++found;
        CHECK(d.cost == a.cost);
        CHECK(a.expanded <= d.expanded);
        CHECK(w.findPath(s, g).size() == a.path.size());
    }
    CHECK(found > 900);   // the island is (almost all) one connected piece
}

TEST_CASE("BFS == Dijkstra when every tile costs the same; paths are valid 4-neighbour walks") {
    Simulation sim(1, 0);
    World& w = sim.world();
    for (int y = 0; y < w.height(); ++y)
        for (int x = 0; x < w.width(); ++x) {
            Tile t;
            t.terrain = Terrain::Grass;                                     // cost 1 everywhere ...
            if (x == 20 && y > 5 && y < 60) t.terrain = Terrain::DeepOcean; // ... with two walls
            if (x == 40 && y > 2 && y < 55) t.terrain = Terrain::DeepOcean;
            w.tileMut({(int16_t)x, (int16_t)y}) = t;
        }
    Rng r(99);
    for (int i = 0; i < 300; ++i) {
        const TileCoord s = randomPassable(w, r), g = randomPassable(w, r);
        const nav::PathResult b = nav::bfs(w, s, g);
        const nav::PathResult d = nav::dijkstra(w, s, g);
        REQUIRE(b.found == d.found);
        CHECK(b.cost == d.cost);
        CHECK((int)b.path.size() == d.cost);
        TileCoord prev = s;
        for (const TileCoord& c : d.path) {
            CHECK(w.passable(c));
            CHECK(adjacent(prev, c));
            prev = c;
        }
        if (d.found && s != g) CHECK(prev == g);
    }
}

TEST_CASE("No path into or across impassable tiles") {
    Simulation sim(1, 0);
    World& w = sim.world();
    for (int y = 0; y < w.height(); ++y)
        for (int x = 0; x < w.width(); ++x) {
            Tile t;
            t.terrain = x < 32 ? Terrain::Grass : (x == 32 ? Terrain::DeepOcean : Terrain::Grass);
            w.tileMut({(int16_t)x, (int16_t)y}) = t;
        }
    CHECK_FALSE(nav::astar(w, {5, 5}, {50, 5}).found);       // the sea splits the map
    CHECK_FALSE(nav::bfs(w, {5, 5}, {50, 5}).found);
    CHECK_FALSE(nav::dijkstra(w, {5, 5}, {32, 5}).found);    // goal itself impassable
    CHECK(w.findPath({5, 5}, {50, 5}).empty());
    const nav::PathResult same = nav::astar(w, {5, 5}, {5, 5});
    CHECK(same.found);
    CHECK(same.path.empty());
}

TEST_CASE("multiSourceBfs gives step distances from the nearest source") {
    Simulation sim(1, 0);
    World& w = sim.world();
    for (int y = 0; y < w.height(); ++y)
        for (int x = 0; x < w.width(); ++x) w.tileMut({(int16_t)x, (int16_t)y}) = Tile();   // all grass
    DynArray<TileCoord> src;
    src.push_back({10, 10});
    src.push_back({50, 50});
    DynArray<int> dist;
    nav::multiSourceBfs(w, src, dist);
    CHECK(dist[(size_t)nav::tileIndex(w, {10, 10})] == 0);
    CHECK(dist[(size_t)nav::tileIndex(w, {12, 13})] == 5);
    CHECK(dist[(size_t)nav::tileIndex(w, {50, 47})] == 3);
}

TEST_CASE("Tracing never changes a result (A*, BFS, Dijkstra, family BFS)") {
    Simulation sim(42, 0);
    const World& w = sim.world();
    Rng r(7);
    for (int i = 0; i < 100; ++i) {
        const TileCoord s = randomPassable(w, r), g = randomPassable(w, r);
        TraceSink t1, t2, t3;
        const nav::PathResult a0 = nav::astar(w, s, g), a1 = nav::astar(w, s, g, &t1);
        const nav::PathResult b0 = nav::bfs(w, s, g), b1 = nav::bfs(w, s, g, &t2);
        const nav::PathResult d0 = nav::dijkstra(w, s, g), d1 = nav::dijkstra(w, s, g, &t3);
        CHECK(a0.cost == a1.cost);   CHECK(a0.expanded == a1.expanded);   CHECK(a0.path.size() == a1.path.size());
        CHECK(b0.cost == b1.cost);   CHECK(b0.expanded == b1.expanded);
        CHECK(d0.cost == d1.cost);   CHECK(d0.pushes == d1.pushes);
        if (a1.found && s != g) {
            CHECK(t1.size() > 0);
            CHECK(t1[t1.size() - 1].kind == TraceKind::PathNode);   // the trace ends on the goal
        }
    }
    // the trace of A* has exactly one Pop per expanded tile and one Push per push
    TraceSink t;
    const nav::PathResult a = nav::astar(w, randomPassable(w, r), randomPassable(w, r), &t);
    int pops = 0, pushes = 0;
    for (size_t i = 0; i < t.size(); ++i) {
        if (t[i].kind == TraceKind::Pop) ++pops;
        if (t[i].kind == TraceKind::Push) ++pushes;
    }
    CHECK(pops == a.expanded);
    CHECK(pushes == a.pushes);

    // a whole run with families gives the same stateHash whether or not we trace family BFS on the side
    Simulation x(5, 0), y(5, 0);
    Ecology ex(10), ey(10);
    HumanSystem hx, hy;
    x.addSystem(&ex); x.addSystem(&hx);
    y.addSystem(&ey); y.addSystem(&hy);
    REQUIRE(PopulationGen::populateFamilies(x, 60, templates3(), Tuning()) == 60);
    REQUIRE(PopulationGen::populateFamilies(y, 60, templates3(), Tuning()) == 60);
    Family fam;
    for (int d = 0; d < 40; ++d) {
        x.step();
        y.step();
        fam.build(y.humans());
        DynArray<Relative> out;
        TraceSink ft;
        fam.ancestorsBfs(y.humans(), d % 60, 3, out, &ft);
    }
    CHECK(x.stateHash() == y.stateHash());
}

TEST_CASE("Ecology: food is accounted exactly and never exceeds a tile's cap") {
    Simulation sim(42, 0);
    Ecology eco(Tuning().foodRegrowDays);
    HumanSystem hs;
    sim.addSystem(&eco);
    sim.addSystem(&hs);
    REQUIRE(PopulationGen::populateFamilies(sim, 80, templates3(), Tuning()) == 80);
    const long long start = sim.world().totalTileFood();
    const FoodLedger before = sim.world().ledger();
    sim.run(120);
    const FoodLedger& l = sim.world().ledger();
    CHECK(sim.world().totalTileFood() ==
          start + (l.regrown - before.regrown) + (l.godMode - before.godMode) - (l.taken - before.taken));
    CHECK(l.regrown > before.regrown);
    CHECK(l.taken > before.taken);
    const World& w = sim.world();
    for (int y = 0; y < w.height(); ++y)
        for (int x = 0; x < w.width(); ++x) {
            const Tile& t = w.tile({(int16_t)x, (int16_t)y});
            CHECK((int)t.stock[(int)Resource::Food] <= worldgen::foodCap(t));
        }
    // God Mode food is counted separately
    sim.pushCommand(Command{CmdType::AddResource, 30, 30, (int)Resource::Food, 5, -1});
    const long long godBefore = sim.world().ledger().godMode;
    sim.step();
    CHECK(sim.world().ledger().godMode >= godBefore);
}

TEST_CASE("Ecology with regrowDays 0 never creates food") {
    Simulation sim(3, 0);
    Ecology eco(0);
    sim.addSystem(&eco);
    const long long start = sim.world().totalTileFood();
    sim.run(50);
    CHECK(sim.world().totalTileFood() == start);
    CHECK(sim.world().ledger().regrown == 0);
}

TEST_CASE("Humans walk only on passable tiles (A* paths) during a 150-day run") {
    Simulation sim(17, 0);
    Ecology eco(10);
    HumanSystem hs;
    sim.addSystem(&eco);
    sim.addSystem(&hs);
    REQUIRE(PopulationGen::populateFamilies(sim, 80, templates3(), Tuning()) == 80);
    int moved = 0;
    for (int d = 0; d < 150; ++d) {
        sim.step();
        for (size_t i = 0; i < sim.humans().size(); ++i) {
            const Human& h = sim.humans()[i];
            if (!h.alive) continue;
            CHECK(sim.world().passable(h.pos));
        }
    }
    moved = (int)hs.stats().steps;
    CHECK(moved > 100);
}

TEST_CASE("Families: valid three-generation trees") {
    Simulation sim(42, 0);
    REQUIRE(PopulationGen::populateFamilies(sim, 80, templates3(), Tuning()) == 80);
    const DynArray<Human>& hs = sim.humans();
    REQUIRE(hs.size() > 80);                 // dead ancestors were added after the living
    CHECK(sim.metrics().births == 0);        // neither the living nor the ancestors count as run events
    CHECK(sim.metrics().deaths == 0);

    int living = 0;
    for (size_t i = 0; i < hs.size(); ++i) {
        const Human& h = hs[i];
        CHECK((size_t)h.id == i);
        if (i < 80) { CHECK(h.alive); ++living; } else CHECK_FALSE(h.alive);
        for (int p = 0; p < 2; ++p) {
            const HumanId q = h.parent[p];
            if (q < 0) continue;
            REQUIRE((size_t)q < hs.size());
            CHECK(q != h.id);
            // a parent is at least 18 years older than the child
            CHECK(birthTick(sim, q) <= birthTick(sim, h.id) - 18LL * TICKS_PER_YEAR);
        }
        if (h.parent[0] >= 0) CHECK(h.parent[0] != h.parent[1]);
        if (h.partner >= 0) {                                    // partners point at each other
            CHECK(hs[(size_t)h.partner].partner == h.id);
        }
    }
    CHECK(living == 80);

    // no cycles: nobody is his own ancestor (BFS from everyone)
    Family fam;
    fam.build(hs);
    int threeLevels = 0, youngCount = 0;
    for (size_t i = 0; i < hs.size(); ++i) {
        DynArray<Relative> anc;
        fam.ancestorsBfs(hs, (HumanId)i, 10, anc);
        for (size_t k = 0; k < anc.size(); ++k) CHECK(anc[k].id != (HumanId)i);
        if (i < 80 && hs[i].ageDays < 36 * TICKS_PER_YEAR) {
            ++youngCount;
            for (size_t k = 0; k < anc.size(); ++k) if (anc[k].depth == 2) { ++threeLevels; break; }
        }
    }
    CHECK(youngCount > 0);
    CHECK(threeLevels * 2 >= youngCount);   // most young people have grandparents in the record

    // every ancestor's death happened before the experiment
    const auto& evs = sim.history().events();
    int prehistory = 0;
    for (size_t i = 0; i < evs.size(); ++i)
        if (evs[i].flags & EF_PREHISTORY) {
            ++prehistory;
            CHECK(evs[i].type == EventType::Death);
            CHECK(evs[i].tick < 0);
        }
    CHECK(prehistory == (int)hs.size() - 80);

    // children index agrees with the parent links
    for (size_t i = 0; i < hs.size(); ++i) {
        const DynArray<HumanId>& kids = fam.childrenOf((HumanId)i);
        for (size_t k = 0; k < kids.size(); ++k) {
            const Human& c = hs[(size_t)kids[k]];
            CHECK((c.parent[0] == (HumanId)i || c.parent[1] == (HumanId)i));
            CHECK(kids.size() <= 8);   // at most 4 per couple, a person can be in at most 2 couples
        }
    }
}

TEST_CASE("Families are deterministic and survive save/load") {
    Simulation a(9, 0), b(9, 0);
    REQUIRE(PopulationGen::populateFamilies(a, 70, templates3(), Tuning()) == 70);
    REQUIRE(PopulationGen::populateFamilies(b, 70, templates3(), Tuning()) == 70);
    CHECK(a.stateHash() == b.stateHash());

    Ecology ea(10);
    HumanSystem ha;
    a.addSystem(&ea);
    a.addSystem(&ha);
    a.run(40);
    const std::string json = SaveLoad::toJson(a);
    Simulation back(9, 0);
    Ecology eb(10);
    HumanSystem hb;
    back.addSystem(&eb);
    back.addSystem(&hb);
    REQUIRE(SaveLoad::fromJson(back, json));
    CHECK(back.stateHash() == a.stateHash());
    a.run(30);
    back.run(30);
    CHECK(back.stateHash() == a.stateHash());
}

TEST_CASE("Obituary of an ancestor says he died before the experiment and counts his children") {
    Simulation sim(42, 0);
    REQUIRE(PopulationGen::populateFamilies(sim, 80, templates3(), Tuning()) == 80);
    Family fam;
    fam.build(sim.humans());
    HumanId withKids = -1;
    for (size_t i = 80; i < sim.humans().size() && withKids < 0; ++i)
        if (fam.childrenOf((HumanId)i).size() > 0) withKids = (HumanId)i;
    REQUIRE(withKids >= 0);
    Narrator nar;
    Rng narr(1);
    const std::string ob = nar.obituary(withKids, sim.history(), sim.humans(), narr);
    CHECK(ob.find("before the experiment") != std::string::npos);
    CHECK(ob.find("Survived by " + std::to_string(fam.childrenOf(withKids).size()) + " children") != std::string::npos);
}

TEST_CASE("History::traceRoots gives the same roots with and without a trace; the trace is a real BFS") {
    Simulation sim(55, 0);
    Ecology eco(10);
    HumanSystem hs;
    sim.addSystem(&eco);
    sim.addSystem(&hs);
    REQUIRE(PopulationGen::populateFamilies(sim, 80, templates3(), Tuning()) == 80);
    sim.run(180);
    const History& h = sim.history();
    int traced = 0;
    for (size_t i = 0; i < h.size(); ++i) {
        if (h.get((EventId)i).causes.size() == 0) continue;
        TraceSink t;
        const DynArray<EventId> a = h.traceRoots((EventId)i);
        const DynArray<EventId> b = h.traceRoots((EventId)i, &t);
        REQUIRE(a.size() == b.size());
        for (size_t k = 0; k < a.size(); ++k) CHECK(a[k] == b[k]);
        int hits = 0, deq = 0, enq = 0;
        for (size_t k = 0; k < t.size(); ++k) {
            if (t[k].kind == TraceKind::Hit) ++hits;
            if (t[k].kind == TraceKind::Dequeue) ++deq;
            if (t[k].kind == TraceKind::Enqueue) ++enq;
        }
        CHECK(hits == (int)a.size());       // one Hit per root
        CHECK(deq == enq);                  // everything enqueued is dequeued
        CHECK(t[0].kind == TraceKind::Enqueue);
        CHECK(t[0].a == (int)i);
        ++traced;
    }
    CHECK(traced > 10);   // thefts and starvation deaths cite their causes
}
