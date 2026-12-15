// PopulationFileTest.cpp - per-person overrides: valid input applies, invalid input changes nothing.
#include "doctest.h"
#include <cstdint>
#include <fstream>
#include <string>
#include "core/humans/PopulationFile.h"
#include "core/sim/Simulation.h"

namespace {
void addHumans(tge::Simulation& sim, int n) {
    for (int i = 0; i < n; ++i) sim.birthHuman({10, 10});
}
}

TEST_CASE("applyOverrides changes exactly the listed fields") {
    tge::Simulation sim(1, 0);
    addHumans(sim, 3);
    const std::string json = R"JSON({"schemaVersion":1,"overrides":[
      {"id":2,"name":"Haris","age":34,"greed":90,"honesty":10,"wealth":500,"inv":{"food":8,"wood":2}}]})JSON";
    std::string err;
    REQUIRE(tge::PopulationFile::applyOverrides(sim, json, err));
    const tge::Human& h = sim.humans()[2];
    CHECK(h.name == "Haris");
    CHECK(h.ageDays == 34 * 365);
    CHECK(h.greed == 90);
    CHECK(h.honesty == 10);
    CHECK(h.wealth == 500);
    CHECK(h.inv.food == 8);
    CHECK(h.inv.wood == 2);
    CHECK(h.inv.water == 0);
    CHECK(sim.humans()[1].greed == 50);   // untouched
}

TEST_CASE("applyOverrides rejects bad input and changes nothing") {
    tge::Simulation sim(1, 0);
    addHumans(sim, 3);
    const std::uint64_t before = sim.stateHash();
    const char* bad[] = {
        "not json",
        "{}",
        R"({"overrides": {}})",
        R"({"overrides": [5]})",
        R"({"overrides": [{"greed": 5}]})",
        R"({"overrides": [{"id": 9, "greed": 5}]})",
        R"({"overrides": [{"id": -1}]})",
        R"({"overrides": [{"id": 0, "greed": 101}]})",
        R"({"overrides": [{"id": 0, "greed": "high"}]})",
        R"({"overrides": [{"id": 0, "grede": 5}]})",
        R"({"overrides": [{"id": 0, "age": 5}]})",
        R"({"overrides": [{"id": 0, "name": ""}]})",
        R"({"overrides": [{"id": 0, "inv": {"food": -1}}]})",
        R"({"overrides": [{"id": 0, "inv": {"gold": 1}}]})",
        R"({"overrides": [{"id": 1}, {"id": 1}]})",
        R"({"overrides": [{"id": 0, "greed": 80}, {"id": 1, "greed": 500}]})"
    };
    for (const char* b : bad) {
        std::string err;
        INFO(b);
        CHECK_FALSE(tge::PopulationFile::applyOverrides(sim, b, err));
        CHECK(!err.empty());
        CHECK(sim.stateHash() == before);   // atomic: even the valid first entry was not applied
    }
}

TEST_CASE("data/populations/demo_overrides.json is valid") {
    const char* candidates[] = {
        "data/populations/demo_overrides.json",
        "../data/populations/demo_overrides.json",
        "../../data/populations/demo_overrides.json",
        "../../../data/populations/demo_overrides.json"
    };
    for (const char* p : candidates) {
        std::ifstream probe(p);
        if (!probe) continue;
        tge::Simulation sim(1, 0);
        addHumans(sim, 5);
        std::string err;
        INFO(err);
        REQUIRE(tge::PopulationFile::applyOverridesFile(sim, p, err));
        CHECK(sim.humans()[0].greed == 92);
        return;
    }
    WARN_MESSAGE(false, "demo_overrides.json not found from this working directory; run the tests from the repo root");
}