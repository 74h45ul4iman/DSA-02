// UtilityTest.cpp - the decision maths: curves, normalised score, persistence rule.
// The numbers in "worked example" are the ones in docs (hunger 82, greed 71, ...): if they change, the docs lie.
#include "doctest.h"
#include "core/humans/Utility.h"

using namespace tge;
using namespace tge::utility;

namespace {

// Score/feasibility arrays for choose(): everything infeasible except what the test switches on.
struct Board {
    int score[ACTION_COUNT];
    bool feasible[ACTION_COUNT];
    Board() { for (int a = 0; a < ACTION_COUNT; ++a) { score[a] = 0; feasible[a] = false; } }
    void set(ActionType a, int s) { score[(int)a] = s; feasible[(int)a] = true; }
};

} // namespace

TEST_CASE("Curves map 0..100 to 0..100") {
    CHECK(curveValue(Curve::Linear, 37) == 37);
    CHECK(curveValue(Curve::Quad, 82) == 67);          // 82*82/100
    CHECK(curveValue(Curve::Quad, 10) == 1);
    CHECK(curveValue(Curve::Quad, 100) == 100);
    CHECK(curveValue(Curve::Inverse, 40) == 60);
    CHECK(curveValue(Curve::Threshold, 49, 50) == 0);
    CHECK(curveValue(Curve::Threshold, 50, 50) == 100);
    // inputs outside 0..100 are clamped, never trusted
    CHECK(curveValue(Curve::Linear, -5) == 0);
    CHECK(curveValue(Curve::Linear, 250) == 100);
    CHECK(curveValue(Curve::Quad, 250) == 100);
    CHECK(curveValue(Curve::Inverse, 250) == 0);
}

TEST_CASE("Worked example: Steal scores 68, Forage 64") {
    Consideration steal[6] = {
        {"hunger",             Curve::Quad,    82,  4, 0},   // 67 * 4 = +268
        {"greed",              Curve::Linear,  71,  2, 0},   // +142
        {"honesty (inverse)",  Curve::Inverse, 40,  2, 0},   // 60 * 2 = +120
        {"opportunity",        Curve::Linear,  60,  3, 0},   // +180
        {"empathy",            Curve::Linear,  30, -3, 0},   // -90
        {"fear of punishment", Curve::Linear,  20, -3, 0},   // -60
    };
    // raw = 560, Wpos = 11, Wneg = 6  ->  (560 + 600) / 17 = 68
    CHECK(scoreOf(steal, 6) == 68);

    Consideration forage[3] = {
        {"hunger",      Curve::Quad,   82,  4, 0},           // +268
        {"food nearby", Curve::Linear, 70,  3, 0},           // +210
        {"laziness",    Curve::Linear, 50, -2, 0},           // -100
    };
    // raw = 378, Wpos = 7, Wneg = 2  ->  (378 + 200) / 9 = 64
    CHECK(scoreOf(forage, 3) == 64);

    Explanation ex;
    fillExplanation(steal, 6, ex);
    REQUIRE(ex.lineCount == 6);
    CHECK(ex.lines[0].contribution == 268);
    CHECK(ex.lines[4].contribution == -90);
    int sum = 0;
    for (int i = 0; i < ex.lineCount; ++i) sum += ex.lines[i].contribution;
    CHECK(sum == 560);
}

TEST_CASE("Scores always stay inside 0..100") {
    // all FOR at full input -> 100; all AGAINST at full input -> 0; mixed in between
    Consideration allFor[2]     = {{"a", Curve::Linear, 100, 5, 0}, {"b", Curve::Linear, 100, 1, 0}};
    Consideration allAgainst[2] = {{"a", Curve::Linear, 100, -5, 0}, {"b", Curve::Linear, 100, -1, 0}};
    CHECK(scoreOf(allFor, 2) == 100);
    CHECK(scoreOf(allAgainst, 2) == 0);

    const int inputs[] = {-50, 0, 1, 33, 50, 99, 100, 400};
    for (int x : inputs)
        for (int y : inputs) {
            Consideration mix[3] = {
                {"p", Curve::Quad, x, 7, 0}, {"q", Curve::Inverse, y, 3, 0}, {"r", Curve::Threshold, x, -4, 50}};
            int s = scoreOf(mix, 3);
            CHECK(s >= 0);
            CHECK(s <= 100);
        }
    CHECK(scoreOf(nullptr, 0) == 0);
}

TEST_CASE("Equal scores break by the LOWER ActionType value") {
    Board b;
    b.set(ActionType::Idle, 40);
    b.set(ActionType::Forage, 40);
    b.set(ActionType::Eat, 40);
    CHECK(choose(b.score, b.feasible, ActionType::Idle, true, false, 10) == ActionType::Idle);
    b.score[(int)ActionType::Idle] = 10;
    CHECK(choose(b.score, b.feasible, ActionType::Idle, true, false, 10) == ActionType::Eat);   // Eat < Forage
}

TEST_CASE("Infeasible actions are never chosen, however high they score") {
    Board b;
    b.set(ActionType::Idle, 30);
    b.score[(int)ActionType::Steal] = 99;                 // feasible stays false
    CHECK(choose(b.score, b.feasible, ActionType::Idle, true, false, 10) == ActionType::Idle);
}

TEST_CASE("Persistence: the switch margin") {
    Board b;
    b.set(ActionType::Idle, 30);
    b.set(ActionType::Forage, 64);
    b.set(ActionType::Steal, 68);
    // Forage is the current action and not finished: Steal 68 < 64 + 10, so Forage continues
    CHECK(choose(b.score, b.feasible, ActionType::Forage, false, false, 10) == ActionType::Forage);
    b.score[(int)ActionType::Steal] = 73;                 // 73 < 74: still not enough
    CHECK(choose(b.score, b.feasible, ActionType::Forage, false, false, 10) == ActionType::Forage);
    b.score[(int)ActionType::Steal] = 74;                 // exactly current + margin: switch
    CHECK(choose(b.score, b.feasible, ActionType::Forage, false, false, 10) == ActionType::Steal);
}

TEST_CASE("Persistence: finished, infeasible, urgent and Idle") {
    Board b;
    b.set(ActionType::Idle, 30);
    b.set(ActionType::Forage, 40);
    b.set(ActionType::Rest, 45);
    // Rest (45) does not beat Forage (40) + 10: Forage continues ...
    CHECK(choose(b.score, b.feasible, ActionType::Forage, false, false, 10) == ActionType::Forage);
    // ... unless Forage has finished,
    CHECK(choose(b.score, b.feasible, ActionType::Forage, true, false, 10) == ActionType::Rest);
    // ... or an urgent need interrupts (top action, no margin),
    CHECK(choose(b.score, b.feasible, ActionType::Forage, false, true, 10) == ActionType::Rest);
    // ... or it became infeasible.
    b.feasible[(int)ActionType::Forage] = false;
    CHECK(choose(b.score, b.feasible, ActionType::Forage, false, false, 10) == ActionType::Rest);

    // Idle never interrupts a running action, even with a much higher score ...
    Board c;
    c.set(ActionType::Idle, 90);
    c.set(ActionType::Eat, 20);
    CHECK(choose(c.score, c.feasible, ActionType::Eat, false, false, 10) == ActionType::Eat);
    // ... but once Eat is finished the human goes Idle.
    CHECK(choose(c.score, c.feasible, ActionType::Eat, true, false, 10) == ActionType::Idle);
}

TEST_CASE("rankOthers lists the two best other feasible actions") {
    Board b;
    b.set(ActionType::Idle, 30);
    b.set(ActionType::Eat, 54);
    b.set(ActionType::Forage, 54);
    b.set(ActionType::Rest, 12);
    ActionType a[2];
    int s[2];
    rankOthers(b.score, b.feasible, ActionType::Forage, a, s);
    CHECK(a[0] == ActionType::Eat);      CHECK(s[0] == 54);
    CHECK(a[1] == ActionType::Idle);     CHECK(s[1] == 30);

    Board lonely;
    lonely.set(ActionType::Idle, 30);
    rankOthers(lonely.score, lonely.feasible, ActionType::Idle, a, s);
    CHECK(s[0] == -1);
    CHECK(s[1] == -1);
}
