// P3TestHelpers.h - small helpers shared by the P3 test files (header only, tests only).
// Purpose: build tiny controlled worlds (barren desert + a few hand-placed tiles) so a test can say
//          exactly where the food and water are, and count food / events.
#pragma once
#include <cstdint>
#include "core/sim/Simulation.h"

namespace p3test {

// Turns the whole map into empty desert: no food, no water, no fire, no flood.
inline void makeBarren(tge::Simulation& sim) {
    tge::World& w = sim.world();
    for (int y = 0; y < w.height(); ++y)
        for (int x = 0; x < w.width(); ++x) {
            tge::Tile t;
            t.terrain = tge::Terrain::Desert;
            w.tileMut({(int16_t)x, (int16_t)y}) = t;
        }
}

inline void setTile(tge::Simulation& sim, int x, int y, tge::Terrain terrain, int food) {
    tge::Tile& t = sim.world().tileMut({(int16_t)x, (int16_t)y});
    t.terrain = terrain;
    t.stock[(int)tge::Resource::Food] = (uint16_t)food;
}

// Creates one human through the single id authority. Call all addHuman()s FIRST and take
// references afterwards: a reference into the human array dies when another human is added.
inline tge::HumanId addHuman(tge::Simulation& sim, int x, int y) {
    return sim.birthHuman({(int16_t)x, (int16_t)y});
}

// Food on every tile plus food in every inventory (dead humans keep theirs).
inline long long totalFood(const tge::Simulation& sim) {
    long long sum = 0;
    const tge::World& w = sim.world();
    for (int y = 0; y < w.height(); ++y)
        for (int x = 0; x < w.width(); ++x)
            sum += w.tile({(int16_t)x, (int16_t)y}).stock[(int)tge::Resource::Food];
    for (size_t i = 0; i < sim.humans().size(); ++i) sum += sim.humans()[i].inv.food;
    return sum;
}

inline int countEvents(const tge::Simulation& sim, tge::EventType type) {
    int n = 0;
    const auto& evs = sim.history().events();
    for (size_t i = 0; i < evs.size(); ++i) if (evs[i].type == type) ++n;
    return n;
}

inline int alivePopulation(const tge::Simulation& sim) {
    int n = 0;
    for (size_t i = 0; i < sim.humans().size(); ++i) if (sim.humans()[i].alive) ++n;
    return n;
}

} // namespace p3test
