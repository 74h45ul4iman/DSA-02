// ComplexityLabTest.cpp - the Complexity Lab measures real counters: the linear scan costs exactly
// n(n+1)/2 comparisons, the AVL never more than n * height, the hash at least one probe per hit, the
// rows are ordered, the run is deterministic and it never changes the simulation.
#include "doctest.h"
#include "core/humans/HumanSystem.h"
#include "core/humans/PopulationGen.h"
#include "core/humans/Templates.h"
#include "core/lab/ComplexityLab.h"
#include "core/sim/Simulation.h"
#include "core/world/Ecology.h"

using namespace tge;

TEST_CASE("Complexity Lab: counters obey their bounds, rows ordered, deterministic, sim untouched") {
    DynArray<Template> tpl;
    Template plain;
    plain.name = "plain";
    tpl.push_back(plain);
    Tuning tune;
    Simulation sim(55, 0);
    Ecology eco(tune.foodRegrowDays);
    HumanSystem sys(tune);
    sim.addSystem(&eco);
    sim.addSystem(&sys);
    REQUIRE(PopulationGen::populateFamilies(sim, 40, tpl, tune) > 0);
    for (int d = 0; d < 10; ++d) sim.step();
    const uint64_t before = sim.stateHash();

    const lab::Result r = lab::run(sim.humans(), sim.world(), 7);
    REQUIRE(r.lookups.size() >= 1);
    for (size_t i = 0; i < r.lookups.size(); ++i) {
        const lab::LookupRow& row = r.lookups[i];
        CHECK(row.n == 10 * (int)(i + 1));
        CHECK(row.scanCompares == (uint64_t)row.n * (uint64_t)(row.n + 1) / 2);   // O(n) per search
        CHECK(row.avlCompares >= (uint64_t)row.n);
        CHECK(row.avlCompares <= (uint64_t)row.n * (uint64_t)row.avlHeight);   // O(log n) per search
        CHECK(row.hashProbes >= (uint64_t)row.n);                              // every key is found
        CHECK(row.hashProbes < row.scanCompares);
    }
    REQUIRE(r.paths.size() > 0);
    CHECK(r.pathPairsTried == 50);
    for (size_t i = 1; i < r.paths.size(); ++i) CHECK(r.paths[i - 1].distance <= r.paths[i].distance);
    for (size_t i = 0; i < r.paths.size(); ++i) {
        CHECK(r.paths[i].bfs >= 1);
        CHECK(r.paths[i].astar >= 1);
        CHECK(r.paths[i].cost >= r.paths[i].distance);                       // every step costs >= 1
    }

    const lab::Result again = lab::run(sim.humans(), sim.world(), 7);
    REQUIRE(again.lookups.size() == r.lookups.size());
    REQUIRE(again.paths.size() == r.paths.size());
    for (size_t i = 0; i < r.lookups.size(); ++i) CHECK(again.lookups[i].hashProbes == r.lookups[i].hashProbes);
    for (size_t i = 0; i < r.paths.size(); ++i) CHECK(again.paths[i].astar == r.paths[i].astar);
    CHECK(sim.stateHash() == before);
}
