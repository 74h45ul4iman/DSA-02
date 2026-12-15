// MemoryTest.cpp - bounded memory: recency table, storing, eviction, opinions, reputation.
// All numbers can be checked on paper with the formulas in core/humans/Memory.h.
#include "doctest.h"
#include "core/humans/Memory.h"
#include "core/common/Rng.h"

using namespace tge;
using namespace tge::memory;

namespace {

Memory mem(EventId ev, Tick tick, HumanId other, int salience, int valence, int confidence = 100) {
    Memory m;
    m.event = ev; m.tick = tick; m.other = other;
    m.salience = salience; m.valence = valence; m.confidence = confidence;
    return m;
}

DynArray<Human> people(int n) {
    DynArray<Human> hs;
    for (int i = 0; i < n; ++i) {
        Human h;
        h.id = i;
        hs.push_back(h);
    }
    return hs;
}

} // namespace

TEST_CASE("Recency table: 100 now, about 74 after 10 days, 40 after 30, 5 after 100, 0 after the horizon") {
    RecencyTable rt;
    rt.build(97);
    CHECK(rt.at(0) == 100);
    CHECK(rt.at(10) >= 72);  CHECK(rt.at(10) <= 76);
    CHECK(rt.at(30) >= 38);  CHECK(rt.at(30) <= 42);
    CHECK(rt.at(100) >= 4);  CHECK(rt.at(100) <= 6);
    CHECK(rt.at(RECENCY_DAYS + 1) == 0);
    CHECK(rt.at(-5) == 100);                       // a memory "from the future" counts as fresh, not as garbage
    for (int d = 1; d <= RECENCY_DAYS; ++d) CHECK(rt.at(d) <= rt.at(d - 1));   // never grows
}

TEST_CASE("Recency table: decay 100% never forgets, decay 0% forgets after one day") {
    RecencyTable keep, gone;
    keep.build(100);
    gone.build(0);
    CHECK(keep.at(RECENCY_DAYS) == 100);
    CHECK(gone.at(0) == 100);
    CHECK(gone.at(1) == 0);
}

TEST_CASE("remember: only significant events are stored, and never the same (event, other) twice") {
    HumanTuning T;
    RecencyTable rt;
    Human h;
    CHECK_FALSE(remember(h, mem(1, 0, 5, T.memoryMinSalience - 1, -50), 0, rt, T));   // not significant
    CHECK(h.memoryCount == 0);
    CHECK(remember(h, mem(1, 0, 5, T.memoryMinSalience, -50), 0, rt, T));
    CHECK(h.memoryCount == 1);
    CHECK_FALSE(remember(h, mem(1, 3, 5, 90, -90), 3, rt, T));                         // same event, same person
    CHECK(h.memoryCount == 1);
    CHECK(remember(h, mem(1, 3, 6, 90, -90), 3, rt, T));                               // same event, another person
    CHECK(h.memoryCount == 2);
}

TEST_CASE("remember: 24 slots, the least valuable memory is evicted, a worthless newcomer is dropped") {
    HumanTuning T;
    RecencyTable rt;
    Human h;
    // 24 memories, salience 40 + i (so slot 0 is the least salient), all from day 0
    for (int i = 0; i < MEMORY_SLOTS; ++i) REQUIRE(remember(h, mem(100 + i, 0, 7, 40 + i, -50), 0, rt, T));
    CHECK(h.memoryCount == MEMORY_SLOTS);

    // a more salient newcomer takes the place of the worst one (event 100, salience 40)
    CHECK(remember(h, mem(500, 0, 8, 90, -60), 0, rt, T));
    CHECK(h.memoryCount == MEMORY_SLOTS);            // never more than 24
    bool has100 = false, has500 = false;
    for (int i = 0; i < h.memoryCount; ++i) { if (h.memory[i].event == 100) has100 = true; if (h.memory[i].event == 500) has500 = true; }
    CHECK_FALSE(has100);
    CHECK(has500);

    // a newcomer that is worth less than everything stored is not stored (salience 30 < the new worst, 41)
    CHECK_FALSE(remember(h, mem(501, 0, 9, 30, -60), 0, rt, T));
    CHECK(h.memoryCount == MEMORY_SLOTS);
    bool has501 = false;
    for (int i = 0; i < h.memoryCount; ++i) if (h.memory[i].event == 501) has501 = true;
    CHECK_FALSE(has501);
}

TEST_CASE("remember: old memories fade and make room for fresh ones of equal salience") {
    HumanTuning T;
    RecencyTable rt;
    Human h;
    for (int i = 0; i < MEMORY_SLOTS; ++i) REQUIRE(remember(h, mem(100 + i, (Tick)i, 7, 60, -50), 0, rt, T));
    // 100 days later: all stored memories are old (recency near 0..5); a fresh one with the same salience wins
    const Tick now = 100 + 23;
    CHECK(remember(h, mem(900, now, 8, 60, -50), now, rt, T));
    // the OLDEST one (tick 0, event 100) was the least valuable
    bool has100 = false;
    for (int i = 0; i < h.memoryCount; ++i) if (h.memory[i].event == 100) has100 = true;
    CHECK_FALSE(has100);
}

TEST_CASE("opinionOf: a theft victim thinks about -64 of the thief, and it fades with time") {
    HumanTuning T;
    RecencyTable rt;
    Human h;
    remember(h, mem(7, 0, 3, T.memRobbedSalience, T.memRobbedValence), 0, rt, T);
    Opinion fresh = opinionOf(h, 3, 0, rt);
    CHECK(fresh.value == -64);                        // -80 * 80 * 100 * 100 / 1,000,000
    CHECK(fresh.worstEvent == 7);
    CHECK(fresh.memories == 1);
    Opinion tenDays = opinionOf(h, 3, 10, rt);
    CHECK(tenDays.value >= -48);  CHECK(tenDays.value <= -46);
    Opinion longAgo = opinionOf(h, 3, RECENCY_DAYS + 5, rt);
    CHECK(longAgo.value == 0);                        // forgotten completely
    CHECK(opinionOf(h, 4, 0, rt).value == 0);         // memories about somebody else do not count
    CHECK(opinionOf(h, 4, 0, rt).memories == 0);
    CHECK(opinionOf(h, 4, 0, rt).worstEvent == -1);
}

TEST_CASE("opinionOf: good and bad memories add up, hearsay counts less, the result stays in -100..100") {
    HumanTuning T;
    RecencyTable rt;
    Human h;
    remember(h, mem(1, 0, 3, 80, -80), 0, rt, T);      // -64
    remember(h, mem(2, 0, 3, 55, 50), 0, rt, T);       // +27
    CHECK(opinionOf(h, 3, 0, rt).value == -37);
    CHECK(opinionOf(h, 3, 0, rt).worstEvent == 1);

    Human rumour;
    remember(rumour, mem(3, 0, 3, 80, -80, 50), 0, rt, T);   // only half sure
    CHECK(opinionOf(rumour, 3, 0, rt).value == -32);

    Human hater;
    for (int i = 0; i < 6; ++i) remember(hater, mem(10 + i, 0, 3, 100, -100), 0, rt, T);   // -100 each
    CHECK(opinionOf(hater, 3, 0, rt).value == -100);   // clamped
    Human fan;
    for (int i = 0; i < 6; ++i) remember(fan, mem(10 + i, 0, 3, 100, 100), 0, rt, T);
    CHECK(opinionOf(fan, 3, 0, rt).value == 100);
}

TEST_CASE("reputationOf: 50 when nobody has an opinion, (average + 100) / 2 otherwise, the dead and the subject do not vote") {
    HumanTuning T;
    RecencyTable rt;
    DynArray<Human> hs = people(5);
    CHECK(reputationOf(hs, 0, 0, rt) == 50);

    remember(hs[1], mem(1, 0, 0, 80, -80), 0, rt, T);  // -64
    CHECK(reputationOf(hs, 0, 0, rt) == 18);           // (-64 + 100) / 2

    remember(hs[2], mem(2, 0, 0, 55, 50), 0, rt, T);   // +27
    CHECK(reputationOf(hs, 0, 0, rt) == 40);           // opinions -64 and +27: sum -37, 2 voters: (-37 + 200) / 4 = 40
}

TEST_CASE("reputationOf: dead observers and the subject's own memories are ignored") {
    HumanTuning T;
    RecencyTable rt;
    DynArray<Human> hs = people(4);
    remember(hs[1], mem(1, 0, 0, 80, -80), 0, rt, T);  // -64, alive voter
    remember(hs[2], mem(2, 0, 0, 80, -80), 0, rt, T);  // -64, dead voter
    remember(hs[0], mem(3, 0, 0, 80, 80), 0, rt, T);   // the subject about himself
    hs[2].alive = false;
    CHECK(reputationOf(hs, 0, 0, rt) == 18);           // only human 1 votes
}

TEST_CASE("worstSlot: the lowest keep-score (older on ties), as a brute-force scan finds; tracing changes nothing") {
    HumanTuning T;
    RecencyTable rt;
    rt.build(T.memoryDecayPct);
    Rng r(2468);
    for (int round = 0; round < 2000; ++round) {
        Human h;
        h.memoryCount = r.range(1, MEMORY_SLOTS);
        const Tick now = 400;
        for (int i = 0; i < h.memoryCount; ++i)
            h.memory[i] = mem(i, r.range(0, 400), r.range(0, 30), r.range(0, 100), r.range(-100, 100));
        // brute force: lowest score, then older tick, then lower slot
        int best = 0;
        for (int i = 1; i < h.memoryCount; ++i) {
            const int si = keepScore(h.memory[i], now, rt, T), sb = keepScore(h.memory[best], now, rt, T);
            if (si < sb || (si == sb && h.memory[i].tick < h.memory[best].tick)) best = i;
        }
        CHECK(worstSlot(h, now, rt, T) == best);
        TraceSink t;
        CHECK(worstSlot(h, now, rt, T, &t) == best);
        REQUIRE(t.size() == (size_t)h.memoryCount + 1);            // slot 0, one compare per other slot, result
        CHECK(t[t.size() - 1].kind == TraceKind::Hit);
        CHECK(t[t.size() - 1].a == best);
    }
    Human empty;
    CHECK(worstSlot(empty, 0, rt, T) == -1);
}

TEST_CASE("remember overwrites exactly the slot worstSlot names") {
    HumanTuning T;
    RecencyTable rt;
    rt.build(T.memoryDecayPct);
    Human h;
    for (int i = 0; i < MEMORY_SLOTS; ++i) REQUIRE(remember(h, mem(i, i, 1, 40 + i, -10), 30, rt, T));
    const int victim = worstSlot(h, 30, rt, T);
    REQUIRE(victim >= 0);
    REQUIRE(remember(h, mem(999, 30, 2, 100, -90), 30, rt, T));
    CHECK(h.memory[victim].event == 999);
}
