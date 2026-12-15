// P3Ecology.h - PLACEHOLDER environment so HumanSystem has food to forage. TOOLS ONLY, never core.
// Purpose: regrow Food on Grass and Forest tiles up to a cap, one tick at a time. P2's real
//          environment replaces this; HumanSystem only ever sees World::takeResource.
// Register it BEFORE HumanSystem. Never register it together with tools/DemoSystem (that has its own).
// Determinism: no RNG. Fixed scan order (y, then x).
// Accounting: regrownTotal() counts food actually added (for the food-conservation test).
// Complexity: O(tiles) per tick (4096).
// Who uses it: tools/P3Run and the P3 tests.
#pragma once
#include "core/sim/ISystem.h"
#include "core/sim/SimContext.h"
#include "core/world/World.h"

namespace tge {

class P3Ecology : public ISystem {
    int regrowPerTick_;
    int foodCap_;
    long long regrown_ = 0;
public:
    explicit P3Ecology(int regrowPerTick = 2, int foodCap = 120)
        : regrowPerTick_(regrowPerTick), foodCap_(foodCap) {}

    void onTick(SimContext& ctx) override {
        World& w = *ctx.worldObj;
        for (int y = 0; y < w.height(); ++y)
            for (int x = 0; x < w.width(); ++x) {
                TileCoord c{(int16_t)x, (int16_t)y};
                Terrain t = w.tile(c).terrain;
                if (t != Terrain::Grass && t != Terrain::Forest) continue;
                int have = (int)w.tile(c).stock[(int)Resource::Food];
                int room = foodCap_ - have;
                int add = room < regrowPerTick_ ? room : regrowPerTick_;
                if (add <= 0) continue;
                w.addResource(c, Resource::Food, add);
                regrown_ += add;
            }
    }

    long long regrownTotal() const { return regrown_; }
};

} // namespace tge
