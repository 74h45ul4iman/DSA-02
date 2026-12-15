// Utility.cpp - see Utility.h for the formula. Integers only.
#include "core/humans/Utility.h"
#include <cassert>

namespace tge {
namespace utility {

namespace {
int clamp100(int v) { return v < 0 ? 0 : (v > 100 ? 100 : v); }
int iabs(int v) { return v < 0 ? -v : v; }
}

int curveValue(Curve c, int input, int param) {
    const int x = clamp100(input);
    switch (c) {
        case Curve::Linear:    return x;
        case Curve::Quad:      return x * x / 100;       // 82 -> 67: small values count for little
        case Curve::Inverse:   return 100 - x;
        case Curve::Threshold: return x >= param ? 100 : 0;
    }
    return 0;
}

int scoreOf(const Consideration* list, int count) {
    assert(count <= MAX_CONSIDERATIONS);
    int raw = 0, wPos = 0, wNeg = 0;
    for (int i = 0; i < count; ++i) {
        const Consideration& c = list[i];
        raw += c.weight * curveValue(c.curve, c.input, c.param);
        if (c.weight > 0) wPos += c.weight; else wNeg += iabs(c.weight);
    }
    const int total = wPos + wNeg;
    if (total == 0) return 0;
    return (raw + 100 * wNeg) / total;     // numerator is never negative, so the division is safe
}

void fillExplanation(const Consideration* list, int count, Explanation& out) {
    assert(count <= MAX_CONSIDERATIONS);
    out.lineCount = 0;
    for (int i = 0; i < count && i < MAX_CONSIDERATIONS; ++i) {
        const Consideration& c = list[i];
        Explanation::Line& line = out.lines[out.lineCount++];
        line.what = c.what;
        line.value = clamp100(c.input);
        line.weight = c.weight;
        line.contribution = c.weight * curveValue(c.curve, c.input, c.param);
    }
}

ActionType choose(const int score[], const bool feasible[], ActionType current,
                  bool currentFinished, bool urgent, int margin) {
    int best = -1;
    for (int a = 0; a < ACTION_COUNT; ++a) {
        if (!feasible[a]) continue;
        if (best < 0 || score[a] > score[best]) best = a;   // strict ">" keeps the lower value on ties
    }
    if (best < 0) return ActionType::Idle;

    const int cur = (int)current;
    const bool keepable = cur != (int)ActionType::Idle && cur >= 0 && cur < ACTION_COUNT &&
                          feasible[cur] && !currentFinished;
    if (!keepable || urgent) return (ActionType)best;
    if (best != cur && best != (int)ActionType::Idle && score[best] >= score[cur] + margin)
        return (ActionType)best;
    return current;
}

void rankOthers(const int score[], const bool feasible[], ActionType chosen,
                ActionType outAction[2], int outScore[2]) {
    bool used[ACTION_COUNT];
    for (int a = 0; a < ACTION_COUNT; ++a) used[a] = !feasible[a] || a == (int)chosen;
    for (int k = 0; k < 2; ++k) {
        int best = -1;
        for (int a = 0; a < ACTION_COUNT; ++a) {
            if (used[a]) continue;
            if (best < 0 || score[a] > score[best]) best = a;
        }
        if (best < 0) { outAction[k] = ActionType::Idle; outScore[k] = -1; }
        else { outAction[k] = (ActionType)best; outScore[k] = score[best]; used[best] = true; }
    }
}

} // namespace utility
} // namespace tge
