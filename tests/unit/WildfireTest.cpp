// WildfireTest.cpp - the fire ISystem: the spread formula and the wind, "no fire = no change" (same
// stateHash with or without the system), and a real fire started by God Mode next to the village:
// it spreads and burns out, burnt tiles keep nothing, the food ledger still balances, people flee
// (multi-source BFS field), a fire death names its Fire event, and two runs are identical.
#include "doctest.h"
#include "core/humans/HumanSystem.h"
#include "core/humans/PopulationGen.h"
#include "core/humans/Templates.h"
#include "core/sim/Simulation.h"
#include "core/world/Ecology.h"
#include "core/world/Wildfire.h"

using namespace tge;

namespace {

DynArray<Template> plainTemplates() {
    DynArray<Template> tpl;
    Template plain;
    plain.name = "plain";
    tpl.push_back(plain);
    return tpl;
}

struct World3 {
    Tuning tune;
    Simulation sim;
    Ecology eco;
    Wildfire fire;
    HumanSystem hum;
    World3(uint64_t seed, bool withFire) : sim(seed, 0), eco(tune.foodRegrowDays), fire(tune), hum(tune) {
        sim.addSystem(&eco);
        if (withFire) sim.addSystem(&fire);
        sim.addSystem(&hum);
        REQUIRE(PopulationGen::populateFamilies(sim, 40, plainTemplates(), tune) > 0);
    }
};

// A vegetated, dry-ish tile within 4 of the first living human (deterministic scan).
TileCoord fireSpot(const Simulation& sim) {
    const Human* h = nullptr;
    for (size_t i = 0; i < sim.humans().size(); ++i) if (sim.humans()[i].alive) { h = &sim.humans()[i]; break; }
    REQUIRE(h != nullptr);
    for (int r = 1; r <= 4; ++r)
        for (int dy = -r; dy <= r; ++dy)
            for (int dx = -r; dx <= r; ++dx) {
                const TileCoord c{(int16_t)(h->pos.x + dx), (int16_t)(h->pos.y + dy)};
                if (!sim.world().contains(c)) continue;
                const Tile& t = sim.world().tile(c);
                if (t.vegetation >= 30 && t.moisture <= 80 && sim.world().passable(c)) return c;
            }
    return h->pos;
}

} // namespace

TEST_CASE("Wildfire spread chance: base x vegetation x dryness x wind (downwind 2, across 1, upwind 1/2)") {
    Tuning t;
    Wildfire w(t);
    Tile tile;
    tile.vegetation = 100;
    tile.moisture = 0;
    const int dir = w.windDir(0);                                 // day 0: wind (1,0), blowing east
    CHECK(dir == 0);
    CHECK(w.spreadChance(tile, 1, 0, 0) == 50);                   // downwind
    CHECK(w.spreadChance(tile, 0, 1, 0) == 25);                   // across
    CHECK(w.spreadChance(tile, -1, 0, 0) == 12);                  // upwind (25 * 1/2, rounded down)
    tile.vegetation = 60;
    tile.moisture = 50;
    CHECK(w.spreadChance(tile, 0, 1, 0) == 7);                    // 25 * 0.6 * 0.5 = 7.5 -> 7
    tile.fire = 2;
    CHECK(w.spreadChance(tile, 1, 0, 0) == 0);                    // already burning
    tile.fire = 0;
    tile.vegetation = 0;
    CHECK(w.spreadChance(tile, 1, 0, 0) == 0);                    // burnt / bare: nothing to burn
    CHECK(w.windDir(t.fireWindPeriod) == 1);                      // the wind turns every period
    CHECK(w.windDir(8 * t.fireWindPeriod) == 0);
}

TEST_CASE("Wildfire: with no fire the system changes nothing (same stateHash with or without it)") {
    World3 a(55, true), b(55, false);
    for (int d = 0; d < 60; ++d) { a.sim.step(); b.sim.step(); }
    CHECK(a.sim.stateHash() == b.sim.stateHash());
    CHECK(a.fire.stats().ignited == 0);
}

TEST_CASE("Wildfire: a God Mode fire next to the village spreads, burns out, makes people flee; deterministic") {
    World3 a(55, true), b(55, true);
    for (int d = 0; d < 5; ++d) { a.sim.step(); b.sim.step(); }
    const TileCoord spot = fireSpot(a.sim);
    const long long food0 = a.sim.world().totalTileFood();
    const FoodLedger l0 = a.sim.world().ledger();
    a.sim.pushCommand(Command{CmdType::StartFire, spot.x, spot.y, 5, 0, -1});
    b.sim.pushCommand(Command{CmdType::StartFire, spot.x, spot.y, 5, 0, -1});
    const size_t eventsBefore = a.sim.history().size();
    for (int d = 0; d < 60; ++d) { a.sim.step(); b.sim.step(); }

    const Wildfire::Stats& s = a.fire.stats();
    MESSAGE("fire at " << spot.x << "," << spot.y << ": ignited " << s.ignited << ", burnt out " << s.burntOut << ", deaths " << s.deaths
            << ", flee days " << a.hum.stats().actionDays[(int)ActionType::Flee]);
    CHECK(s.burntOut >= 1);                                       // at least the tile it started on
    CHECK(s.burningNow == 0);                                     // 60 days later it is out
    CHECK(a.hum.stats().actionDays[(int)ActionType::Flee] > 0);   // somebody ran from it
    // every burnt tile keeps nothing that burns
    const Tile& origin = a.sim.world().tile(spot);
    CHECK(origin.vegetation == 0);
    CHECK(origin.fire == 0);
    // the food ledger still balances: start + regrown + godMode - taken - burnt
    const FoodLedger& l = a.sim.world().ledger();
    CHECK(a.sim.world().totalTileFood() ==
          food0 + (l.regrown - l0.regrown) + (l.godMode - l0.godMode) - (l.taken - l0.taken) - (l.burnt - l0.burnt));
    // fire deaths name the Fire event that started it
    for (size_t k = eventsBefore; k < a.sim.history().size(); ++k) {
        const EventRecord& e = a.sim.history().get((EventId)k);
        if (e.type != EventType::Death || e.param != (int)DeathCause::Fire) continue;
        REQUIRE(e.causes.size() == 1);
        CHECK(a.sim.history().get(e.causes[0]).type == EventType::Fire);
    }
    CHECK(a.sim.stateHash() == b.sim.stateHash());                // same commands, same result
}

TEST_CASE("God Mode commands: EditAttribute changes a trait (clamped), AddResource adds food (ledger godMode)") {
    World3 a(55, true);
    a.sim.step();
    HumanId id = -1;
    for (size_t i = 0; i < a.sim.humans().size(); ++i) if (a.sim.humans()[i].alive) { id = (HumanId)i; break; }
    REQUIRE(id >= 0);
    const int greed0 = a.sim.humans()[(size_t)id].greed;
    a.sim.pushCommand(Command{CmdType::EditAttribute, 4, 0, 30, 0, id});        // greed + 30
    a.sim.pushCommand(Command{CmdType::EditAttribute, 6, 0, -500, 0, id});      // honesty - 500 -> 0
    a.sim.step();
    CHECK(a.sim.humans()[(size_t)id].greed == (greed0 + 30 > 100 ? 100 : greed0 + 30));
    CHECK(a.sim.humans()[(size_t)id].honesty == 0);
    const long long god0 = a.sim.world().ledger().godMode;
    const TileCoord p = a.sim.humans()[(size_t)id].pos;
    a.sim.pushCommand(Command{CmdType::AddResource, p.x, p.y, (int)Resource::Food, 10, -1});
    a.sim.step();
    CHECK(a.sim.world().ledger().godMode == god0 + 10);
}
