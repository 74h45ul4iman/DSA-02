// Memory.h - bounded personal memory: store, evict, and "what do I think of X?".
// Purpose: a human remembers only SIGNIFICANT events, at most MEMORY_SLOTS (24). Memories feed decisions:
//          opinionOf() turns the memories about one person into a number -100..100 (dislike .. like);
//          Steal/Share read it, and a strong bad memory is cited as the explicit CAUSE of a later theft.
// Storage: the memories live in Human::memory[] (plain data, saved and hashed already). This file only
//          holds the rules; nothing here keeps state of its own except the read-only RecencyTable.
// Formulas (integers only, no floats, no RNG):
//   recency(age)   = 100 * decay^age  (decay = memoryDecayPct/100, table built once: 100 now, ~74 at 10 days, ~40 at 30)
//   keepScore      = (recency * wRecency + salience * wSalience) / (wRecency + wSalience)       0..100
//                    -> used to pick the memory to EVICT when all 24 slots are full
//                    (the additive recency + importance shape of the generative-agents retrieval score;
//                     the "relevance" term is the person filter inside opinionOf, same-event-type relevance is NOT built)
//   contribution   = valence * salience * recency * confidence / 100^3     (valence -100..100, others 0..100)
//   opinionOf      = clamp(sum of contributions of the memories whose `other` is that person, -100, 100)
//                    (a product, not a sum of terms: an old memory must fade to nothing, a sum would not)
//   reputationOf   = (average opinion of everybody who has an opinion + 100) / 2    0..100, 50 = nobody has one.
//                    DERIVED every time, never stored.
// Complexity: remember O(24), worstSlot O(24), opinionOf O(24), reputationOf O(humans * 24).
// Who uses it: HumanSystem, Social.cpp, tests; the GUI reads opinions through HumanSystem::opinion()
//          and the eviction scan (worstSlot) in the Lens Memory view.
#pragma once
#include "core/common/Tuning.h"
#include "core/dsa/DynArray.h"
#include "core/humans/Human.h"
#include "core/viz/TraceSink.h"

namespace tge {
namespace memory {

constexpr int RECENCY_DAYS = 400;     // a memory older than this has recency 0

// 100 * decay^age as integers. Built once from memoryDecayPct; read-only afterwards.
struct RecencyTable {
    int value[RECENCY_DAYS + 1];
    RecencyTable() { build(97); }
    void build(int decayPct);
    int at(Tick age) const;           // age < 0 counts as 0; age > RECENCY_DAYS gives 0
};

// How worth keeping a memory is: 0..100. The LOWEST one is evicted when the slots are full.
int keepScore(const Memory& m, Tick now, const RecencyTable& rt, const HumanTuning& T);

// Stores m in h.memory[]. Returns false if it was not stored:
//   - salience below memoryMinSalience (not significant), or
//   - all slots are full and m is worth less than every memory already stored.
// When full and m is worth more than the worst stored memory, the worst one is replaced.
// The same (event, other) is never stored twice.
bool remember(Human& h, const Memory& m, Tick now, const RecencyTable& rt, const HumanTuning& T);

// The slot remember() would overwrite next: the lowest keepScore, ties -> the older memory, then the
// lower slot. -1 if no memory is stored. O(24). remember() uses it; the Lens Memory view calls it with
// a trace (Visit line 3 = slot 0, Compare line 4 per slot (a = slot, b = score, c = 1 if new lowest),
// Hit line 6 = the result); lines = data/pseudocode/memory_evict.txt. The trace never changes the result.
int worstSlot(const Human& h, Tick now, const RecencyTable& rt, const HumanTuning& T, TraceSink* trace = nullptr);

struct Opinion {
    int value = 0;                    // -100 (hates) .. 100 (likes), 0 = no memories about the person
    EventId worstEvent = -1;          // the event behind the most negative memory (-1 if none is negative)
    int memories = 0;                 // how many memories are about this person
};
Opinion opinionOf(const Human& h, HumanId other, Tick now, const RecencyTable& rt);

// Average opinion of everyone alive who has a memory of `who`, mapped to 0..100 (50 if nobody does).
int reputationOf(const DynArray<Human>& humans, HumanId who, Tick now, const RecencyTable& rt);

} // namespace memory
} // namespace tge
