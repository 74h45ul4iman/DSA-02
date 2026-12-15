// Memory.cpp - see Memory.h for the formulas. Integers only.
#include "core/humans/Memory.h"

namespace tge {
namespace memory {

namespace {
int clampInt(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
}

void RecencyTable::build(int decayPct) {
    const int pct = clampInt(decayPct, 0, 100);
    long long acc = 1000000;                       // 100.0000 in fixed point (x 10000), keeps the rounding error tiny
    for (int d = 0; d <= RECENCY_DAYS; ++d) {
        value[d] = (int)(acc / 10000);
        acc = acc * pct / 100;
    }
}

int RecencyTable::at(Tick age) const {
    if (age < 0) age = 0;
    if (age > RECENCY_DAYS) return 0;
    return value[(int)age];
}

int keepScore(const Memory& m, Tick now, const RecencyTable& rt, const HumanTuning& T) {
    const int wr = T.memWeightRecency, ws = T.memWeightSalience;
    const int total = wr + ws;
    if (total <= 0) return 0;
    return (rt.at(now - m.tick) * wr + clampInt(m.salience, 0, 100) * ws) / total;
}

bool remember(Human& h, const Memory& m, Tick now, const RecencyTable& rt, const HumanTuning& T) {
    if (m.salience < T.memoryMinSalience) return false;            // not significant
    for (int i = 0; i < h.memoryCount; ++i)                        // never twice
        if (h.memory[i].event == m.event && h.memory[i].other == m.other && m.event >= 0) return false;

    if (h.memoryCount < MEMORY_SLOTS) {
        h.memory[h.memoryCount++] = m;
        return true;
    }
    // Full: find the least valuable stored memory. Ties: the OLDER one goes, then the lower slot.
    const int worst = worstSlot(h, now, rt, T);
    if (keepScore(m, now, rt, T) <= keepScore(h.memory[worst], now, rt, T)) return false;   // newcomer is least valuable
    h.memory[worst] = m;
    return true;
}

int worstSlot(const Human& h, Tick now, const RecencyTable& rt, const HumanTuning& T, TraceSink* trace) {
    if (h.memoryCount <= 0) return -1;
    int worst = 0;
    int worstScore = keepScore(h.memory[0], now, rt, T);
    if (trace) trace->add(TraceKind::Visit, 3, 0, worstScore);
    for (int i = 1; i < h.memoryCount; ++i) {
        const int s = keepScore(h.memory[i], now, rt, T);
        const bool lower = s < worstScore || (s == worstScore && h.memory[i].tick < h.memory[worst].tick);
        if (trace) trace->add(TraceKind::Compare, 4, i, s, lower ? 1 : 0);
        if (lower) {
            worst = i;
            worstScore = s;
        }
    }
    if (trace) trace->add(TraceKind::Hit, 6, worst, worstScore);
    return worst;
}

Opinion opinionOf(const Human& h, HumanId other, Tick now, const RecencyTable& rt) {
    Opinion op;
    long long sum = 0;
    long long worst = 0;
    for (int i = 0; i < h.memoryCount && i < MEMORY_SLOTS; ++i) {
        const Memory& m = h.memory[i];
        if (m.other != other) continue;
        ++op.memories;
        // 100 * 100 * 100 * 100 = 1e8 at most: fits an int, but 64 bits keeps the sum obviously safe
        const long long c = (long long)m.valence * clampInt(m.salience, 0, 100) *
                            rt.at(now - m.tick) * clampInt(m.confidence, 0, 100) / 1000000LL;
        sum += c;
        if (c < worst) { worst = c; op.worstEvent = m.event; }
    }
    op.value = (int)(sum < -100 ? -100 : (sum > 100 ? 100 : sum));
    return op;
}

int reputationOf(const DynArray<Human>& humans, HumanId who, Tick now, const RecencyTable& rt) {
    long long sum = 0;
    int voters = 0;
    for (size_t i = 0; i < humans.size(); ++i) {                   // ascending id
        const Human& o = humans[i];
        if (!o.alive || o.id == who) continue;
        const Opinion op = opinionOf(o, who, now, rt);
        if (op.memories == 0) continue;
        sum += op.value;
        ++voters;
    }
    if (voters == 0) return 50;
    // (average + 100) / 2, rounded toward the lower value; sum may be negative, so shift before dividing
    const long long shifted = sum + 100LL * voters;                // = voters * (average + 100), never negative
    return (int)(shifted / (2LL * voters));
}

} // namespace memory
} // namespace tge
