// RingBufferTest.cpp - RingBuffer (fixed capacity, overwrites the oldest) vs a std::deque model over
// 100k random ops; tracing changes nothing; and the per-human ActionLog written by HumanSystem.
#include "doctest.h"
#include <deque>
#include <string>
#include "core/common/Rng.h"
#include "core/dsa/RingBuffer.h"
#include "core/humans/HumanSystem.h"
#include "core/humans/PopulationGen.h"
#include "core/humans/Templates.h"
#include "core/sim/Simulation.h"
#include "core/world/Ecology.h"

using namespace tge;

namespace {
// The model: a deque that drops its front when a push would exceed the capacity.
void modelPush(std::deque<int>& m, size_t cap, int v) {
    if (m.size() == cap) m.pop_front();
    m.push_back(v);
}
} // namespace

TEST_CASE("RingBuffer matches a bounded std::deque over 100000 random ops") {
    for (size_t cap : {1u, 2u, 7u, 16u}) {
        Rng r(900 + cap);
        RingBuffer<int> rb(cap);
        std::deque<int> ref;
        for (int i = 0; i < 100000; ++i) {
            const int op = r.range(0, 9);
            if (op < 7 || ref.empty()) {
                const int v = r.range(-1000000, 1000000);
                const size_t expectSlot = rb.nextWrite();
                CHECK(rb.push(v) == expectSlot);
                modelPush(ref, cap, v);
            } else if (op < 9) {
                CHECK(rb.popOldest() == ref.front());
                ref.pop_front();
            } else if (r.range(0, 199) == 0) {
                rb.clear();
                ref.clear();
            }
            REQUIRE(rb.size() == ref.size());
            CHECK(rb.full() == (ref.size() == cap));
            if (!ref.empty()) {
                CHECK(rb.at(0) == ref.front());
                CHECK(rb.newest() == ref.back());
            }
            if (i % 997 == 0)
                for (size_t k = 0; k < ref.size(); ++k) CHECK(rb.at(k) == ref[k]);
        }
    }
}

TEST_CASE("RingBuffer overwrites the oldest slot in place; slotUsed and head follow") {
    RingBuffer<std::string> rb(4);
    for (int i = 0; i < 4; ++i) CHECK(rb.push("v" + std::to_string(i)) == (size_t)i);
    CHECK(rb.full());
    CHECK(rb.head() == 0);
    CHECK(rb.push("v4") == 0);                     // the 5th write lands on slot 0 = the oldest
    CHECK(rb.head() == 1);
    CHECK(rb.at(0) == "v1");
    CHECK(rb.newest() == "v4");
    CHECK(rb.slot(0) == "v4");
    CHECK(rb.writes() == 5);
    rb.popOldest();
    rb.popOldest();                                 // now slots 3 and 0 are in use, head = 3
    CHECK(rb.head() == 3);
    CHECK(rb.slotUsed(3));
    CHECK(rb.slotUsed(0));
    CHECK_FALSE(rb.slotUsed(1));
    CHECK_FALSE(rb.slotUsed(2));
}

TEST_CASE("RingBuffer: tracing changes nothing and records Write / Evict") {
    RingBuffer<int> a(3), b(3);
    TraceSink t;
    for (int i = 0; i < 10; ++i) {
        CHECK(a.push(i) == b.push(i, &t));
    }
    for (size_t k = 0; k < a.size(); ++k) CHECK(a.at(k) == b.at(k));
    int writes = 0, evicts = 0;
    for (size_t k = 0; k < t.size(); ++k) {
        if (t[k].kind == TraceKind::Write) ++writes;
        if (t[k].kind == TraceKind::Evict) ++evicts;
    }
    CHECK(writes == 10);
    CHECK(evicts == 7);                             // every push after the first 3 overwrote one
}

TEST_CASE("ActionLog: one entry per living human per day, newest = the action he took, hash unchanged") {
    DynArray<Template> tpl;
    Template plain;
    plain.name = "plain";
    tpl.push_back(plain);
    Tuning tune;
    Simulation sim(42, 0);
    Ecology eco(tune.foodRegrowDays);
    HumanSystem sys(tune);
    sim.addSystem(&eco);
    sim.addSystem(&sys);
    REQUIRE(PopulationGen::populateFamilies(sim, 30, tpl, tune) > 0);

    Simulation twin(42, 0);                          // the same world: its log is never read
    Ecology eco2(tune.foodRegrowDays);
    HumanSystem sys2(tune);
    twin.addSystem(&eco2);
    twin.addSystem(&sys2);
    REQUIRE(PopulationGen::populateFamilies(twin, 30, tpl, tune) > 0);

    for (int day = 0; day < 40; ++day) {
        sim.step();
        twin.step();
        for (size_t i = 0; i < sim.humans().size(); ++i) {
            const Human& h = sim.humans()[i];
            if (!h.alive) continue;
            const RingBuffer<ActionLogEntry>* log = sys.actionLog(h.id);
            REQUIRE(log != nullptr);
            CHECK(log->newest().action == h.action);
            CHECK(log->newest().day == sim.tick() - 1);    // written during the tick that just ran
            CHECK(log->size() <= ACTION_LOG_SIZE);
        }
    }
    const RingBuffer<ActionLogEntry>* log0 = sys.actionLog(0);
    REQUIRE(log0 != nullptr);
    CHECK(log0->full());                             // 40 days > 16 slots: the oldest were overwritten
    CHECK(log0->writes() == 40);
    for (size_t k = 1; k < log0->size(); ++k) CHECK(log0->at(k).day == log0->at(k - 1).day + 1);
    CHECK(sim.stateHash() == twin.stateHash());
}
