// Ecology.cpp - see Ecology.h.
#include "core/world/Ecology.h"
#include "core/world/WorldGen.h"
#include "core/sim/SimContext.h"

namespace tge {

int Ecology::period(const Tile& t) const {
    if (regrowDays_ <= 0 || worldgen::foodCap(t) == 0) return 0;
    int p = regrowDays_ * 100 / (50 + (int)t.fertility);
    return p < 1 ? 1 : p;
}

void Ecology::regrowAll(World& w, Tick tick) {
    if (regrowDays_ <= 0 || tick < 0) return;
    for (int y = 0; y < w.height(); ++y)
        for (int x = 0; x < w.width(); ++x) {
            const TileCoord c{(int16_t)x, (int16_t)y};
            const Tile& t = w.tile(c);
            const int p = period(t);
            if (p == 0) continue;
            if ((tick + x * 7 + y * 13) % p != 0) continue;          // staggered: not every tile on one day
            if ((int)t.stock[(int)Resource::Food] >= worldgen::foodCap(t)) continue;
            w.regrowFood(c, 1);
        }
}

void Ecology::onTick(SimContext& ctx) { regrowAll(*ctx.worldObj, ctx.tick); }

} // namespace tge
