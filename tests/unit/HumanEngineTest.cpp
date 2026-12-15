// HumanEngineTest.cpp - HumanSystem v1: what humans actually DO (eat, forage, drink, rest), the
// two-phase tick (intents sorted by hash key), food conservation, determinism, save/load, explanations.
// Most tests build a tiny hand-made world (barren desert + a few placed tiles) so the expected
// numbers can be worked out on paper; the last ones use the random placeholder world + P3Ecology.
#include "doctest.h"
#include <set>
#include <string>
#include "P3TestHelpers.h"
#include "core/humans/HumanQueries.h"
#include "core/humans/HumanSystem.h"
#include "core/humans/PopulationGen.h"
#include "core/humans/Templates.h"
#include "core/persistence/SaveLoad.h"
#include "core/sim/Simulation.h"
#include "tools/P3Ecology.h"

using namespace tge;
using namespace p3test;

namespace {

DynArray<Template> oneTemplate() {
    DynArray<Template> t;
    Template tpl;
    tpl.name = "plain";
    t.push_back(tpl);
    return t;
}

// 80 humans in the random placeholder world, with the placeholder ecology.
struct Village {
    Simulation sim;
    P3Ecology eco;
    HumanSystem sys;
    explicit Village(uint64_t seed, int pop = 80) : sim(seed, 0), eco(), sys() {
        sim.addSystem(&eco);                  // food regrows BEFORE humans act
        sim.addSystem(&sys);
        REQUIRE(PopulationGen::populate(sim, pop, oneTemplate(), Tuning()) == pop);
    }
};

} // namespace

TEST_CASE("A hungry human who carries food eats it, one food per day, until hunger is low") {
    Simulation sim(1, 0);
    makeBarren(sim);
    HumanSystem sys;
    sim.addSystem(&sys);
    HumanId id = addHuman(sim, 10, 10);
    Human& h = sim.humans()[(size_t)id];
    h.hunger = 60;
    h.inv.food = 3;

    sim.run(1);                                   // hunger 63 -> Eat -> 43
    CHECK(h.action == ActionType::Eat);
    CHECK(h.inv.food == 2);
    CHECK(h.hunger == 43);
    sim.run(2);                                   // 46 -> 26 -> 29 -> 9 (Eat keeps going although Idle scores higher)
    CHECK(h.inv.food == 0);
    CHECK(h.hunger == 9);
    CHECK(sys.stats().foodEaten == 3);
    sim.run(1);                                   // finished (no food, hunger low) -> Idle
    CHECK(h.action == ActionType::Idle);
}

TEST_CASE("A hungry human with an empty pack walks to food, takes it, and food is conserved") {
    Simulation sim(1, 0);
    makeBarren(sim);
    setTile(sim, 13, 10, Terrain::Grass, 10);     // 3 tiles east of the human
    HumanSystem sys;
    sim.addSystem(&sys);
    HumanId id = addHuman(sim, 10, 10);
    Human& h = sim.humans()[(size_t)id];
    h.hunger = 50;
    h.foraging = 50;                              // yield 3 per pick-up
    const long long total = totalFood(sim);
    REQUIRE(total == 10);

    sim.run(1);
    CHECK(h.action == ActionType::Forage);
    CHECK(h.pos == TileCoord{11, 10});
    CHECK(h.target == TileCoord{13, 10});         // the committed target is visible (and saved)
    sim.run(2);
    CHECK(h.pos == TileCoord{13, 10});
    CHECK(h.inv.food == 0);                       // arrived, nothing picked up yet
    sim.run(1);                                   // pick-up
    CHECK(h.inv.food == 3);
    CHECK(sys.stats().foodForaged == 3);
    CHECK(sim.world().tile({13, 10}).stock[(int)Resource::Food] == 7);

    // from now on: tiles + packs + eaten food never changes (nothing regrows in this test)
    for (int i = 0; i < 30; ++i) {
        sim.run(1);
        CHECK(totalFood(sim) + sys.stats().foodEaten == total);
    }
    CHECK(h.alive);
}

TEST_CASE("A thirsty human walks to water and drinks until thirst is low") {
    Simulation sim(1, 0);
    makeBarren(sim);
    setTile(sim, 14, 10, Terrain::Lake, 0);       // 4 tiles east
    HumanSystem sys;
    sim.addSystem(&sys);
    HumanId id = addHuman(sim, 10, 10);
    Human& h = sim.humans()[(size_t)id];
    h.thirst = 60;

    sim.run(1);
    CHECK(h.action == ActionType::Drink);
    CHECK(h.pos != TileCoord{10, 10});            // already walking
    sim.run(4);                                   // 3 steps (ticks 1-3), then 2 drinks (ticks 4-5): 72 -> 36 -> 0
    CHECK(h.thirst <= 10);
    CHECK(sys.stats().drinks == 2);
    int dx = h.pos.x - 14, dy = h.pos.y - 10;
    CHECK(dx >= -1);  CHECK(dx <= 1);             // standing within one step of the lake
    CHECK(dy >= -1);  CHECK(dy <= 1);
}

TEST_CASE("With no needs a human idles, even standing on food (Idle beats every zero-need score)") {
    Simulation sim(1, 0);
    makeBarren(sim);
    setTile(sim, 10, 10, Terrain::Grass, 50);
    HumanSystem sys;
    sim.addSystem(&sys);
    HumanId id = addHuman(sim, 10, 10);
    Human& h = sim.humans()[(size_t)id];
    h.laziness = 0;                               // the most eager forager possible
    sim.run(1);
    CHECK(h.action == ActionType::Idle);
    CHECK(h.inv.food == 0);
    CHECK(h.lastWhy.chosenScore == Tuning().human.idleScore);
}

TEST_CASE("Tired humans rest until energy is back to restUntil") {
    Simulation sim(1, 0);
    makeBarren(sim);
    HumanSystem sys;
    sim.addSystem(&sys);
    HumanId id = addHuman(sim, 10, 10);
    Human& h = sim.humans()[(size_t)id];
    h.energy = 20;
    sim.run(1);
    CHECK(h.action == ActionType::Rest);
    CHECK(h.energy == 30);
    sim.run(6);
    CHECK(h.energy == 90);
    sim.run(1);
    CHECK(h.action == ActionType::Idle);
}

TEST_CASE("Contested food: five foragers, one small pile: nothing is created or lost, the late ones fail") {
    Simulation sim(1, 0);
    makeBarren(sim);
    setTile(sim, 10, 10, Terrain::Grass, 10);
    HumanSystem sys;
    sim.addSystem(&sys);
    for (int i = 0; i < 5; ++i) addHuman(sim, 10, 10);
    for (size_t i = 0; i < sim.humans().size(); ++i) { sim.humans()[i].hunger = 50; sim.humans()[i].foraging = 50; }
    const long long total = totalFood(sim);
    REQUIRE(total == 10);

    sim.run(1);        // five Take intents of 3 against a stock of 10: 3+3+3+1+0
    CHECK(sys.stats().failedTakes >= 1);
    CHECK(sim.world().tile({10, 10}).stock[(int)Resource::Food] == 0);
    int carried = 0;
    for (size_t i = 0; i < sim.humans().size(); ++i) carried += sim.humans()[i].inv.food;
    CHECK(carried == 10);
    for (int d = 0; d < 40; ++d) {
        sim.run(1);
        CHECK(totalFood(sim) + sys.stats().foodEaten == total);
    }
}

TEST_CASE("The dead never act: no movement, no food, no age after death") {
    Simulation sim(1, 0);
    makeBarren(sim);
    HumanSystem sys;
    sim.addSystem(&sys);
    for (int i = 0; i < 4; ++i) addHuman(sim, 10 + i, 10);
    for (size_t i = 0; i < sim.humans().size(); ++i) { sim.humans()[i].hunger = 90; sim.humans()[i].thirst = 90; sim.humans()[i].health = 10; }
    sim.run(10);
    REQUIRE(alivePopulation(sim) == 0);

    DynArray<Human> copy;
    for (size_t i = 0; i < sim.humans().size(); ++i) copy.push_back(sim.humans()[i]);
    sim.run(20);
    for (size_t i = 0; i < copy.size(); ++i) {
        const Human& a = copy[i];
        const Human& b = sim.humans()[i];
        CHECK(b.pos == a.pos);
        CHECK(b.ageDays == a.ageDays);
        CHECK(b.inv.food == a.inv.food);
        CHECK(b.hunger == a.hunger);
        CHECK(b.action == ActionType::Idle);
    }
    CHECK(sim.metrics().deaths == 4);
}

TEST_CASE("Intent keys: no id is always first (the lower id wins about half the time)") {
    int lowerFirst = 0;
    for (Tick t = 0; t < 1000; ++t)
        if (humansys::intentKey(t, 3) < humansys::intentKey(t, 4)) ++lowerFirst;
    CHECK(lowerFirst > 400);
    CHECK(lowerFirst < 600);
    // the same (tick, id) always gives the same key
    CHECK(humansys::intentKey(17, 5) == humansys::intentKey(17, 5));
    // equal keys break by id
    humansys::Intent a, b;
    a.key = b.key = 99; a.id = 1; b.id = 2;
    CHECK(humansys::intentLess(a, b));
    CHECK_FALSE(humansys::intentLess(b, a));
}

TEST_CASE("Explanation: every living human has a complete, readable 'why'") {
    Village v(42);
    v.sim.run(30);
    int checked = 0;
    for (size_t i = 0; i < v.sim.humans().size(); ++i) {
        const Human& h = v.sim.humans()[i];
        if (!h.alive) continue;
        const Explanation& e = h.lastWhy;
        CHECK(e.chosen == h.action);
        CHECK(e.chosenScore >= 0);
        CHECK(e.chosenScore <= 100);
        CHECK(e.lineCount >= 1);
        CHECK(e.lineCount <= 8);
        for (int k = 0; k < e.lineCount; ++k) {
            CHECK(e.lines[k].what != nullptr);
            CHECK(std::string(e.lines[k].what).size() > 0);
            CHECK(e.lines[k].value >= 0);
            CHECK(e.lines[k].value <= 100);
            CHECK(e.lines[k].weight != 0);
        }
        std::string text = explanationText(h);
        CHECK(text.find("Chosen: ") == 0);
        CHECK(text.find("Runner-up:") != std::string::npos);
        ++checked;
    }
    CHECK(checked > 0);
}

TEST_CASE("Explanation text for a forager names the considerations") {
    Simulation sim(1, 0);
    makeBarren(sim);
    setTile(sim, 13, 10, Terrain::Grass, 10);
    HumanSystem sys;
    sim.addSystem(&sys);
    HumanId id = addHuman(sim, 10, 10);
    Human& h = sim.humans()[(size_t)id];
    h.hunger = 50;
    CHECK(explanationText(h) == "No decision yet.");
    sim.run(1);
    std::string text = explanationText(h);
    CHECK(text.find("Chosen: Forage") == 0);
    CHECK(text.find("unmet hunger") != std::string::npos);
    CHECK(text.find("food nearby") != std::string::npos);
    CHECK(text.find("laziness") != std::string::npos);
    CHECK(text.find("weight -2") != std::string::npos);     // laziness counts AGAINST
}

TEST_CASE("Village run: survivors, determinism, conservation, nobody on an impassable tile") {
    Village a(42), b(42);
    const long long start = totalFood(a.sim);
    for (int day = 0; day < 100; ++day) {
        a.sim.run(1);
        b.sim.run(1);
        for (size_t i = 0; i < a.sim.humans().size(); ++i) {
            const Human& h = a.sim.humans()[i];
            if (h.alive) REQUIRE(a.sim.world().passable(h.pos));
        }
    }
    CHECK(a.sim.stateHash() == b.sim.stateHash());
    CHECK(alivePopulation(a.sim) > 0);
    CHECK(totalFood(a.sim) + a.sys.stats().foodEaten == start + a.eco.regrownTotal());
    CHECK(a.sys.stats().foodEaten > 0);
    CHECK(a.sys.stats().drinks > 0);

    // persistence: a running action is rarely overruled (less than 1 time per 10 human-days)
    CHECK(a.sys.stats().interrupts * 10 < 100LL * 80);

    // the sort that orders the intents is OUR mergeSort and it really ran
    CHECK(a.sys.sortStats().comparisons > 0);
}

TEST_CASE("Village run: save in the middle, load into a fresh sim, same future") {
    Village a(7, 60);
    a.sim.run(70);

    Village c(7, 60);
    c.sim.run(30);
    std::string json = SaveLoad::toJson(c.sim);

    Simulation d(7, 0);
    P3Ecology ecoD;
    HumanSystem sysD;
    d.addSystem(&ecoD);
    d.addSystem(&sysD);
    REQUIRE(SaveLoad::fromJson(d, json));
    CHECK(d.stateHash() == c.sim.stateHash());
    d.run(40);
    CHECK(d.stateHash() == a.sim.stateHash());
}

TEST_CASE("Different seeds give different villages") {
    Village a(1), b(2);
    a.sim.run(50);
    b.sim.run(50);
    CHECK(a.sim.stateHash() != b.sim.stateHash());
}
