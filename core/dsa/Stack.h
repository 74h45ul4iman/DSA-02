// Stack.h - hand-written LIFO stack on our DynArray.
// Purpose: the DSA Lens Back/Forward history (two stacks: visiting pushes onto Back and clears
//          Forward; Back pops Back and pushes the current page onto Forward; Forward the reverse).
// Design: the top is the LAST element of the array, so push/pop never move other elements.
//          at(i) gives read-only access bottom (0) .. top (size-1) so the Lens can draw the stack.
// Complexity: push O(1) amortised (DynArray doubling); pop/top/size O(1); clear O(n) destructors.
// Who uses it: gui/lens/LensPane (navigation), tests.
// No STL containers internally (std::stack appears only in the randomized test as the reference).
#pragma once
#include <cassert>
#include <utility>
#include "DynArray.h"
#include "DsaStats.h"

namespace tge {

template <typename T>
class Stack {
    DynArray<T> a_;
public:
    Stack() = default;
    explicit Stack(DsaStats* st) { a_.setStats(st); }

    size_t size() const { return a_.size(); }
    bool empty() const { return a_.empty(); }
    void push(const T& v) { a_.push_back(v); }
    void push(T&& v) { a_.push_back(std::move(v)); }
    T pop() {
        assert(!a_.empty());
        T v = std::move(a_.back());
        a_.pop_back();
        return v;
    }
    const T& top() const { assert(!a_.empty()); return a_.back(); }
    T& top() { assert(!a_.empty()); return a_.back(); }
    const T& at(size_t i) const { return a_[i]; }      // 0 = bottom, size()-1 = top
    void clear() { a_.clear(); }
};

} // namespace tge
