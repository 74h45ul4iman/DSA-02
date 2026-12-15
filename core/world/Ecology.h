// Ecology.h - the environment ISystem: food regrows slowly on fertile tiles, up to a cap.
// Purpose: the only rule that creates food during a run (God Mode aside). Scarcity is the point:
//          a tile holds at most worldgen::foodCap(tile) (2..9) and regains ONE food every
//          period(tile) days, so a village that eats faster than its land regrows goes hungry.
//          period = regrowDays * 100 / (50 + fertility): fertile tiles regrow faster.
//          Tiles are staggered by a fixed phase (7x + 13y) so they do not all regrow on one day.
// Accounting: every unit goes through World::regrowFood, so World::ledger().regrown counts it
//          (invariant tested: tile food == start + regrown + godMode - taken).
// Determinism: no RNG, no state of its own (nothing to save or hash). Fixed scan order (y, x).
// Complexity: O(tiles) per tick (4096 for 64x64).
// Who uses it: p3run, the GUI and tests register it BEFORE HumanSystem (food regrows, then people act).
// Idea from: v0id-core/civilization-sim (scarcity drives behaviour) - the idea only, our own rule.
#pragma once
#include "core/sim/ISystem.h"
#include "core/world/World.h"

namespace tge {

class Ecology : public ISystem {
    int regrowDays_;   // 0 = no regrowth at all (famine experiments)
public:
    explicit Ecology(int regrowDays) : regrowDays_(regrowDays) {}

    // Days between two regrowths on this tile (0 = never).
    int period(const Tile& t) const;

    void onTick(SimContext& ctx) override;
    void regrowAll(World& w, Tick tick);   // the rule itself, callable without a SimContext (tests)

    int regrowDays() const { return regrowDays_; }
};

} // namespace tge
