// HumanSystemTest.cpp - needs, Hunger events, starvation/thirst deaths, determinism, save/load.
// These run in a BARREN world (no food, no water) so only the survival mechanism is under test.
#include "doctest.h"
#include <string>
#include "P3TestHelpers.h"
#include "core/humans/HumanSystem.h"
#include "core/humans/PopulationGen.h"
#include "core/humans/Templates.h"
#include "core/persistence/SaveLoad.h"
#include "core/sim/Simulation.h"

namespace {

tge::DynArray<tge::Template> oneTemplate() {
    tge::DynArray<tge::Template> t;
    tge::Template tpl;
    tpl.name = "plain";
    t.push_back(tpl);
    return t;
}

} // namespace

TEST_CASE("HumanSystem records one Hunger event per hunger episode (hysteresis)") {
    tge::Simulation sim(1, 0);
    p3test::makeBarren(sim);
    tge::HumanSystem sys;
    sim.addSystem(&sys);
    tge::HumanId id = p3test::addHuman(sim, 10, 10);
    tge::Human& h = sim.humans()[(size_t)id];
    h.hunger = 65;

    sim.run(1);                                   // 68: below 70, no event
    CHECK(p3test::countEvents(sim, tge::EventType::Hunger) == 0);
    sim.run(3);                                   // 71 (event), 74, 77
    CHECK(p3test::countEvents(sim, tge::EventType::Hunger) == 1);
    CHECK(h.hungerFlag);

    h.hunger = 30; h.thirst = 0;
    sim.run(1);                                   // 33 <= 40: re-armed, no new event
    CHECK_FALSE(h.hungerFlag);
    CHECK(p3test::countEvents(sim, tge::EventType::Hunger) == 1);

    h.hunger = 68; h.thirst = 0;
    sim.run(1);                                   // 71: second episode
    CHECK(p3test::countEvents(sim, tge::EventType::Hunger) == 2);
}

TEST_CASE("Starvation kills; the Death event cites the Hunger event; the dead stay dead") {
    tge::Simulation sim(1, 0);
    p3test::makeBarren(sim);
    tge::HumanSystem sys;
    sim.addSystem(&sys);
    tge::HumanId id = p3test::addHuman(sim, 10, 10);
    tge::Human& h = sim.humans()[(size_t)id];
    h.hunger = 95;
    h.health = 10;

    sim.run(3);   // hunger 98 (event), 100 (health 5), 100 (health 0 -> dead)
    CHECK_FALSE(h.alive);
    CHECK(sim.metrics().deaths == 1);

    tge::EventId deathId = (tge::EventId)sim.history().size() - 1;
    CHECK(sim.history().get(deathId).type == tge::EventType::Death);
    CHECK(sim.history().get(deathId).param == (int)tge::DeathCause::Starvation);
    auto roots = sim.history().traceRoots(deathId);
    REQUIRE(roots.size() == 1);
    CHECK(roots[0] == h.lastHungerEvent);

    int ageBefore = h.ageDays;
    sim.run(5);
    CHECK(h.ageDays == ageBefore);
    CHECK(sim.metrics().deaths == 1);
    CHECK(p3test::countEvents(sim, tge::EventType::Death) == 1);
}

TEST_CASE("Thirst kills and is recorded as DeathCause::Thirst") {
    tge::Simulation sim(1, 0);
    p3test::makeBarren(sim);
    tge::HumanSystem sys;
    sim.addSystem(&sys);
    tge::HumanId id = p3test::addHuman(sim, 10, 10);
    tge::Human& h = sim.humans()[(size_t)id];
    h.thirst = 95;
    h.health = 8;

    sim.run(3);   // thirst 99, 100 (health 3), 100 (health 0 -> dead)
    CHECK_FALSE(h.alive);
    tge::EventId deathId = (tge::EventId)sim.history().size() - 1;
    CHECK(sim.history().get(deathId).type == tge::EventType::Death);
    CHECK(sim.history().get(deathId).param == (int)tge::DeathCause::Thirst);
    CHECK(sim.history().get(deathId).param == 7);
}

TEST_CASE("The death check is at the END of the tick: eating on the last day saves you") {
    tge::Simulation sim(1, 0);
    p3test::makeBarren(sim);
    tge::HumanSystem sys;
    sim.addSystem(&sys);
    tge::HumanId id = p3test::addHuman(sim, 10, 10);
    tge::Human& h = sim.humans()[(size_t)id];
    h.hunger = 98;      // becomes 100 during the needs phase
    h.health = 5;       // one starvation hit would kill
    h.inv.food = 3;

    sim.run(1);
    CHECK(h.alive);
    CHECK(h.health == 5);          // no damage: the Eat action fixed hunger before the check
    CHECK(h.hunger == 80);
    CHECK(h.inv.food == 2);
}

TEST_CASE("In a barren world (no food, no water) the whole starting population dies within 60 days") {
    tge::DynArray<tge::Template> t = oneTemplate();
    tge::Simulation sim(42, 0);
    p3test::makeBarren(sim);
    tge::HumanSystem sys;
    sim.addSystem(&sys);
    REQUIRE(tge::PopulationGen::populate(sim, 80, t, tge::Tuning()) == 80);
    for (size_t i = 0; i < sim.humans().size(); ++i) sim.humans()[i].inv.food = 0;   // nothing to eat

    sim.run(60);
    CHECK(sim.metrics().deaths == 80);
    CHECK(sim.snapshot().population() == 0);
    CHECK(p3test::countEvents(sim, tge::EventType::Death) == 80);
    CHECK(p3test::countEvents(sim, tge::EventType::Hunger) == 80);

    int unexpectedCause = 0;
    const auto& evs = sim.history().events();
    for (size_t i = 0; i < evs.size(); ++i)
        if (evs[i].type == tge::EventType::Death &&
            evs[i].param != (int)tge::DeathCause::Starvation &&
            evs[i].param != (int)tge::DeathCause::Thirst)
            ++unexpectedCause;
    CHECK(unexpectedCause == 0);
}

TEST_CASE("HumanSystem runs are deterministic and survive save/load") {
    tge::DynArray<tge::Template> t = oneTemplate();
    tge::Tuning tune;

    tge::Simulation a(5, 0), b(5, 0);
    tge::HumanSystem sa, sb;
    a.addSystem(&sa);
    b.addSystem(&sb);
    REQUIRE(tge::PopulationGen::populate(a, 50, t, tune) == 50);
    REQUIRE(tge::PopulationGen::populate(b, 50, t, tune) == 50);
    a.run(80);
    b.run(80);
    CHECK(a.stateHash() == b.stateHash());

    // 30 days, save, load into a fresh sim, 50 more days == 80 continuous days
    tge::Simulation c(5, 0);
    tge::HumanSystem sc;
    c.addSystem(&sc);
    REQUIRE(tge::PopulationGen::populate(c, 50, t, tune) == 50);
    c.run(30);
    std::string json = tge::SaveLoad::toJson(c);

    tge::Simulation d(5, 0);
    tge::HumanSystem sd;
    d.addSystem(&sd);
    REQUIRE(tge::SaveLoad::fromJson(d, json));
    d.run(50);
    CHECK(d.stateHash() == a.stateHash());
}
