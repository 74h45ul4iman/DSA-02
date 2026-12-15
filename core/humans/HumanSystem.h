// HumanSystem.h - P3 system v2: needs, utility decisions, intents, resolution, society, deaths.
// Purpose: the P3 ISystem. One onTick runs these phases:
//          1) needs   : age, hunger, thirst, Hunger events                      (all humans, ascending id)
//          2) grid    : rebuild the SpatialGrid from the positions (derived data, never saved)
//          3) decide  : look around, score actions, pick one, fill the Explanation, QUEUE one intent
//                       (reads the world, the grid, other humans and the human's own memories; writes only
//                        the human's own action/target/lastWhy)
//          4) resolve : sort the intents by a hash key (NOT by id, so nobody always wins a contested
//                       item), then apply them one by one, rechecking that they are still possible
//          5) notice  : a big food pack seen by a hungry neighbour becomes a Hoarding event + a memory
//          6) end     : derived wealth, starvation damage / regeneration, deaths
// Actions: Idle, Eat, Drink, Rest, Forage (Day 3); Steal, Share, Hoard (Day 4). Walking is part of
//          Forage/Drink/Hoard (ActionType::Move is reserved for later travel such as Work, Flee, Rescue).
//          Steal and Share act on a human within a few tiles (no walking); they are one-shot actions.
// Memory: Steal/Share/witnessing create memories (core/humans/Memory.h); opinions derived from them feed
//          the next decisions (a thief is not shared with; a victim may steal back).
// Determinism: NO random numbers. Ties break by ActionType value, candidate lists by id. Everything a
//          decision reads is saved and hashed (Human fields incl. memories + World), so save/load mid-run
//          gives the same hash. The members below (intents_, stats_, sortStats_, grid_, recency_, actionLog_) are
//          scratch/derived/diagnostics: not saved, not hashed.
// Do NOT register together with tools/DemoSystem: both would age humans and change hunger.
// Register tools/P3Ecology (or P2's environment) BEFORE this system so food regrows first.
// Complexity: O(humans * (search area + neighbours)) per tick; sorting the intents is O(n log n) with
//          our mergeSort.
// Who uses it: P3 tests and tools/P3Run now; the real simulation later.
#pragma once
#include "core/sim/ISystem.h"
#include "core/common/Constants.h"
#include "core/common/Tuning.h"
#include "core/dsa/DynArray.h"
#include "core/dsa/RingBuffer.h"
#include "core/dsa/DsaStats.h"
#include "core/humans/Human.h"
#include "core/humans/Memory.h"
#include "core/world/World.h"

namespace tge {

// One line of a human's ActionLog: the decision of one day (written in the decide phase).
constexpr size_t ACTION_LOG_SIZE = 16;
struct ActionLogEntry {
    Tick day = 0;
    ActionType action = ActionType::Idle;
    int score = 0;            // the chosen action's utility score 0..100
    bool changed = false;     // true if it differs from the action of the day before
};

namespace humansys {

// What one human wants to do this tick. Queued by the decide phase, applied by the resolve phase.
enum class IntentKind : uint8_t { Step, Take, Eat, Drink, Rest, Steal, Share };

struct Intent {
    uint64_t key = 0;                 // sort key: mix(tick, id), see intentKey
    HumanId id = -1;
    IntentKind kind = IntentKind::Eat;
    TileCoord tile{0, 0};             // Step: the tile to walk to. Take: the tile to pick food from.
    HumanId other = -1;               // Steal: the victim. Share: the receiver.
    int amount = 0;                   // Take: the pack size he is aiming for. Steal/Share: food wanted.
    EventId cause = -1;               // Steal: the event behind his grudge against the victim (-1 = none)
};

// splitmix64-style mix of (tick, id). No RNG draw. Different every tick, so the order in which
// contested intents are resolved changes every tick and no id is always first.
uint64_t intentKey(Tick tick, HumanId id);

// Resolve order: smaller key first, ties by smaller id. Plain function (our sorts take no captures).
bool intentLess(const Intent& a, const Intent& b);

} // namespace humansys

class HumanSystem : public ISystem {
public:
    // Counters for tests and tools. NOT saved, NOT hashed (a loaded game starts them at 0).
    struct Stats {
        long long foodEaten = 0;        // food units eaten (conservation check)
        long long foodForaged = 0;      // food units taken from tiles
        long long drinks = 0;
        long long steps = 0;
        long long failedTakes = 0;      // arrived, but another human had already emptied the tile
        long long actionSwitches = 0;   // times a human's chosen action differed from yesterday's
        long long interrupts = 0;       // times a still-running action (feasible, unfinished) was replaced
        long long thefts = 0;           // thefts that moved food (also Metrics::thefts, which IS saved)
        long long failedThefts = 0;     // the victim was gone, or somebody else got the food first
        long long foodStolen = 0;
        long long shares = 0;           // gifts that moved food
        long long failedShares = 0;
        long long foodShared = 0;
        long long hoardingEvents = 0;
        long long actionDays[ACTION_COUNT] = {};   // human-days spent per chosen action
    };

private:
    Tuning tune_;
    Stats stats_;
    DsaStats sortStats_;                  // comparisons/swaps of our mergeSort (diagnostics)
    DynArray<humansys::Intent> intents_;  // cleared at the start of every decide phase
    SpatialGrid grid_;                    // who stands where; rebuilt every tick (derived, never saved)
    DynArray<int> fireDist_;              // steps to the nearest burning tile, built only while something burns (derived)
    memory::RecencyTable recency_;        // 100 * decay^age, built once from tune_.human.memoryDecayPct
    DynArray<RingBuffer<ActionLogEntry>> actionLog_;   // last ACTION_LOG_SIZE decisions per human (diagnostics)

    void updateNeeds(SimContext& ctx);
    void rebuildGrid(SimContext& ctx);
    void decide(SimContext& ctx);
    void resolve(SimContext& ctx);
    void endOfTick(SimContext& ctx);

public:
    explicit HumanSystem(const Tuning& t = Tuning()) : tune_(t), grid_(WORLD_W, WORLD_H) {
        recency_.build(tune_.human.memoryDecayPct);
    }
    void onTick(SimContext& ctx) override;

    const Stats& stats() const { return stats_; }
    const DsaStats& sortStats() const { return sortStats_; }
    // The ActionLog of one human (the Lens Actions view), or nullptr. Diagnostics only: NOT saved and
    // NOT hashed, so after a load it starts empty and fills again; it never feeds a decision.
    const RingBuffer<ActionLogEntry>* actionLog(HumanId id) const {
        return id >= 0 && (size_t)id < actionLog_.size() ? &actionLog_[(size_t)id] : nullptr;
    }
    const Tuning& tuning() const { return tune_; }
    const memory::RecencyTable& recency() const { return recency_; }   // read-only, for the Lens Memory view
    const SpatialGrid& grid() const { return grid_; }                  // read-only, for the Lens Grid view
    int lookRadius() const {                                            // the nearby() radius decide() uses
        const HumanTuning& T = tune_.human;
        int r = T.theftRadius > T.witnessRadius ? T.theftRadius : T.witnessRadius;
        return r > T.shareRadius ? r : T.shareRadius;
    }

    // Read-only questions for P4 and the tools (derived from memories, nothing is stored):
    // what does `who` think of `about`? -100 (hates) .. 100 (likes)
    int opinion(const DynArray<Human>& humans, HumanId who, HumanId about, Tick now) const;
    // what does the village think of `who`? 0..100, 50 = nobody has an opinion
    int reputation(const DynArray<Human>& humans, HumanId who, Tick now) const;
};

} // namespace tge
