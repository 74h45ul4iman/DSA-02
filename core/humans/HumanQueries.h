// HumanQueries.h - read-only text helpers for the GUI (P4) and tools. Header only.
// Purpose: P4 must NOT reach into P3 internals; it calls these plain functions instead.
// Naming note: it is actionName(), not toString(): doctest finds a tge::toString(enum) by ADL and breaks.
//          Later versions add relationships, rumors, memories and the ledger here.
// Determinism: pure functions of a const Human; no state, no RNG.
// Complexity: O(1) (explanationText is O(lines)).
// Who uses it: P4 Human Inspector ("Why did he do it?"), tools/P3Run.
#pragma once
#include <string>
#include "core/dsa/DynArray.h"
#include "core/humans/Human.h"

namespace tge {

inline const char* actionName(ActionType a) {
    switch (a) {
        case ActionType::Idle: return "Idle";
        case ActionType::Move: return "Move";
        case ActionType::Eat: return "Eat";
        case ActionType::Drink: return "Drink";
        case ActionType::Rest: return "Rest";
        case ActionType::Forage: return "Forage";
        case ActionType::Work: return "Work";
        case ActionType::Socialize: return "Socialize";
        case ActionType::Gossip: return "Gossip";
        case ActionType::Share: return "Share";
        case ActionType::Steal: return "Steal";
        case ActionType::Hoard: return "Hoard";
        case ActionType::Court: return "Court";
        case ActionType::Flee: return "Flee";
        case ActionType::Rescue: return "Rescue";
        case ActionType::Revenge: return "Revenge";
        case ActionType::Embezzle: return "Embezzle";
        default: return "?";
    }
}

// The "Why did he do it?" text. Example:
//   Chosen: Forage (score 39)
//     unmet hunger: input 53, curve 28, weight +8 = +224
//     food nearby: input 76, curve 76, weight +2 = +152
//     laziness: input 50, curve 50, weight -2 = -100
//   Runner-up: Idle (30), Rest (0)
// Empty explanation (never decided yet) gives "No decision yet."
// Pass the humans array (explanationText(h, &humans)) and the header line also names the target of Steal /
// Share: "Chosen: Steal from Haris (score 68)". Without it the line has no name.
inline std::string explanationText(const Human& h, const DynArray<Human>* humans = nullptr) {
    const Explanation& e = h.lastWhy;
    if (e.lineCount == 0) return "No decision yet.";
    std::string s = std::string("Chosen: ") + actionName(e.chosen);
    if (humans && e.otherId >= 0 && (size_t)e.otherId < humans->size()) {
        const char* prep = e.chosen == ActionType::Steal ? " from " : " with ";
        s += prep + (*humans)[(size_t)e.otherId].name;
    }
    s += " (score " + std::to_string(e.chosenScore) + ")\n";
    for (int i = 0; i < e.lineCount; ++i) {
        const Explanation::Line& l = e.lines[i];
        int curve = l.weight != 0 ? l.contribution / l.weight : 0;
        s += std::string("  ") + l.what + ": input " + std::to_string(l.value) + ", curve " + std::to_string(curve) +
             ", weight " + (l.weight > 0 ? "+" : "") + std::to_string(l.weight) +
             " = " + (l.contribution > 0 ? "+" : "") + std::to_string(l.contribution) + "\n";
    }
    s += "Runner-up:";
    bool any = false;
    for (int k = 0; k < 2; ++k) {
        if (e.runnerUpScore[k] < 0) continue;
        s += std::string(any ? "," : "") + " " + actionName(e.runnerUp[k]) + " (" + std::to_string(e.runnerUpScore[k]) + ")";
        any = true;
    }
    if (!any) s += " none";
    s += "\n";
    return s;
}

} // namespace tge
