// StackTest.cpp - 100k random ops vs std::stack (LIFO on DynArray), plus Back/Forward navigation.
#include "doctest.h"
#include <stack>
#include <string>
#include "core/dsa/Stack.h"
#include "core/common/Rng.h"

TEST_CASE("Stack matches std::stack over 100000 random ops") {
    tge::Rng r(4242);
    tge::Stack<int> s;
    std::stack<int> ref;
    for (int i = 0; i < 100000; ++i) {
        const int op = r.range(0, 9);
        if (op < 6 || ref.empty()) {
            const int v = r.range(-1000000, 1000000);
            s.push(v);
            ref.push(v);
        } else if (op < 9) {
            CHECK(s.top() == ref.top());
            CHECK(s.pop() == ref.top());
            ref.pop();
        } else if (r.range(0, 99) == 0) {
            s.clear();
            while (!ref.empty()) ref.pop();
        }
        REQUIRE(s.size() == ref.size());
        if (!ref.empty()) {
            CHECK(s.top() == ref.top());
            CHECK(s.at(s.size() - 1) == ref.top());
        }
    }
    while (!ref.empty()) {
        CHECK(s.pop() == ref.top());
        ref.pop();
    }
    CHECK(s.empty());
}

TEST_CASE("Stack holds non-trivial values (strings) and at(0) is the bottom") {
    tge::Stack<std::string> s;
    s.push("home");
    s.push("Edda #23");
    s.push("events");
    CHECK(s.at(0) == "home");
    CHECK(s.top() == "events");
    CHECK(s.pop() == "events");
    CHECK(s.pop() == "Edda #23");
    CHECK(s.size() == 1);
}

TEST_CASE("Two stacks give browser-style Back/Forward") {
    tge::Stack<int> back, fwd;
    int cur = 0;
    auto visit = [&](int page) { back.push(cur); fwd.clear(); cur = page; };
    auto goBack = [&]() { if (!back.empty()) { fwd.push(cur); cur = back.pop(); } };
    auto goFwd = [&]() { if (!fwd.empty()) { back.push(cur); cur = fwd.pop(); } };
    visit(1); visit(2); visit(3);
    goBack(); CHECK(cur == 2);
    goBack(); CHECK(cur == 1);
    goFwd();  CHECK(cur == 2);
    visit(9);                       // a new visit clears Forward
    CHECK(fwd.empty());
    goFwd();  CHECK(cur == 9);
    goBack(); CHECK(cur == 2);
    CHECK(back.size() == 2);        // 0, 1
}
