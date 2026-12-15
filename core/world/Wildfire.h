// Wildfire.h - the fire ISystem (Phase 7). A fire starts only by God Mode (Command StartFire);
// this system makes it spread, burn out and hurt. Each day:
//   1) snapshot the tiles burning at the start of the day (ascending tile index),
//   2) each tries to ignite its 4 neighbours (in DX/DY order): a neighbour with vegetation that is not
//      burning catches with chance % = base * vegetation/100 * (100 - moisture)/100 * wind/100, where
//      wind = 200 downwind, 100 across, 50 upwind. One roll of the WORLD Rng stream per candidate with a
//      chance above 0; a newly lit tile burns fireBurnDays days and does not spread on its first day,
//   3) every snapshot tile loses a day; at 0 it burns out (World::burnOut: vegetation, food, wood gone,
//      counted in the food ledger as `burnt`), so it can never burn again,
//   4) a living human standing on a burning tile loses fireDamage health; at 0 he dies (DeathCause::Fire)
//      with an explicit cause edge to the Fire event that started that fire.
// Burning tiles block movement (World::passable). People flee: HumanSystem builds a multi-source BFS
// field from the burning tiles (nav::multiSourceBfs) only when something burns.
// Wind: direction = (tick / fireWindPeriod) % 8, derived from the tick: no state to save or hash.
// Fire origin: origin_[tile] = the Fire event behind each burning tile, copied on spread. Derived data
// (not saved, not hashed): a tile with no known origin looks up the Fire event recorded AT that tile.
// Determinism: with nothing burning the system draws no random number and changes nothing, so a run
// without fire has the same stateHash with or without this system (tested).
// Complexity: O(tiles) per day to find the burning ones, + O(burning) for spread.
// Who uses it: the GUI, p3run and tests register it after Ecology and BEFORE HumanSystem.
// Idea from: FINISH_PLAN.md Phase 7 rule (spread = 25 x vegetation x dryness x wind); our own code.
#pragma once
#include "core/common/Tuning.h"
#include "core/dsa/DynArray.h"
#include "core/sim/ISystem.h"
#include "core/world/World.h"

namespace tge {

class History;

class Wildfire : public ISystem {
public:
    struct Stats {                  // diagnostics: NOT saved, NOT hashed
        long long ignited = 0;      // tiles lit by spread
        long long burntOut = 0;     // tiles that burnt out
        long long deaths = 0;       // people killed by fire
        int burningNow = 0;         // tiles burning after the last day
    };

    explicit Wildfire(const Tuning& t = Tuning()) : tune_(t) {}
    void onTick(SimContext& ctx) override;

    // 0..7: (1,0) (1,1) (0,1) (-1,1) (-1,0) (-1,-1) (0,-1) (1,-1); x grows east, y grows south.
    int windDir(Tick tick) const;
    static int windDx(int dir);
    static int windDy(int dir);
    // Chance % that fire spreads from `from` into neighbour tile `to` (to must be adjacent).
    int spreadChance(const Tile& to, int dx, int dy, Tick tick) const;

    const Stats& stats() const { return stats_; }
    EventId originOf(const World& w, const History& h, TileCoord c) const;   // -1 if none

private:
    Tuning tune_;
    Stats stats_;
    DynArray<EventId> origin_;      // per tile, derived (see header comment)
};

} // namespace tge
