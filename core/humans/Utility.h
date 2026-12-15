// Utility.h - the decision maths: response curves, normalised scoring, persistence rule.
// Purpose: turn "considerations" (inputs 0..100 with weights) into one score 0..100 per action,
//          and pick an action without changing its mind every tick.
// Formula: curve(x) maps 0..100 -> 0..100 (linear, quad = x*x/100, inverse = 100-x, threshold).
//          raw   = sum( weight_i * curve_i(input_i) )        (against-considerations have NEGATIVE weights)
//          score = (raw + 100*Wneg) / (Wpos + Wneg)          (Wpos/Wneg = sums of |weights|; integer division)
//          so every action lands on the same 0..100 scale and scores can be compared.
// Persistence: keep the current action until it finishes, becomes infeasible, a NON-Idle action beats it
//          by `margin`, or a need is urgent (then the top action wins with no margin).
// Determinism: integers only, no RNG; ties break by the LOWER ActionType value.
// Complexity: O(considerations) per action, O(actions) per decision.
// Who uses it: HumanSystem now; later the crime/social actions use the same functions.
#pragma once
#include "core/humans/Human.h"

namespace tge {
namespace utility {

enum class Curve : uint8_t { Linear = 0, Quad, Inverse, Threshold };

constexpr int MAX_CONSIDERATIONS = 8;   // Explanation::lines has 8 slots

struct Consideration {
    const char* what = "";        // MUST be a string literal: Explanation keeps the pointer
    Curve curve = Curve::Linear;
    int input = 0;                // 0..100 (values outside are clamped)
    int weight = 0;               // > 0 counts FOR the action, < 0 counts AGAINST it
    int param = 0;                // Threshold only: the cut-off
};

// Curve output for one input (input clamped to 0..100).
int curveValue(Curve c, int input, int param = 0);

// Normalised score 0..100. Returns 0 for an empty list or a list whose weights are all 0.
int scoreOf(const Consideration* list, int count);

// Copies the detail of every consideration into out.lines / out.lineCount (at most 8).
// contribution = weight * curve(input), exactly as scoreOf adds it up.
void fillExplanation(const Consideration* list, int count, Explanation& out);

// Picks the action to run. score[] and feasible[] are indexed by (int)ActionType.
//   current          : the action the human is doing now
//   currentFinished  : true if that action has reached its own finish rule
//   urgent           : true if a need is above urgentNeed
//   margin           : switchMargin
// Idle is never "kept" (it is the absence of an action) and never interrupts a running action.
ActionType choose(const int score[], const bool feasible[], ActionType current,
                  bool currentFinished, bool urgent, int margin);

// The two best feasible actions other than `chosen` (score descending, ties by lower ActionType).
// Missing runner-ups get score -1.
void rankOthers(const int score[], const bool feasible[], ActionType chosen,
                ActionType outAction[2], int outScore[2]);

} // namespace utility
} // namespace tge
