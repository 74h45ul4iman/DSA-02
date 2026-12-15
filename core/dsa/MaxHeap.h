// MaxHeap.h — hand-written array-based binary MAX-heap: the largest key comes out first.
// Purpose: "hungriest first" in the DSA Lens Heaps view (key = hunger, seq = human id), the
//          mirror image of MinHeap so the proposal's min AND max priority queues are both real.
// Design: same layout as MinHeap (children 2i+1, 2i+2; parent (i-1)/2). Ordering: bigger key
//         first; on equal keys the SMALLER seq first (a deterministic tiebreaker).
// Trace (optional, never changes results; lines = data/pseudocode/heap.txt): exactly as MinHeap.
// Complexity: push O(log n); pop O(log n); peek/size/empty O(1).
// Who uses it: gui Heaps view; tests (100k random ops vs std::priority_queue, in the test only).
// No STL containers internally.
#pragma once
#include <cstdint>
#include <cassert>
#include <utility>
#include "DynArray.h"
#include "DsaStats.h"
#include "MinHeap.h"          // HeapItem
#include "core/viz/TraceSink.h"

namespace tge {

class MaxHeap {
    DynArray<HeapItem> a_;
    DsaStats* st_ = nullptr;

    static bool before(const HeapItem& x, const HeapItem& y) {   // x must be nearer the top
        return x.key > y.key || (x.key == y.key && x.seq < y.seq);
    }
    void siftUp(size_t i, TraceSink* t) {
        while (i > 0) {
            size_t p = (i - 1) / 2;
            if (st_) ++st_->comparisons;
            if (t) t->add(TraceKind::Compare, 3, (int32_t)i, (int32_t)p);
            if (!before(a_[i], a_[p])) break;
            std::swap(a_[i], a_[p]);
            if (st_) ++st_->swaps;
            if (t) t->add(TraceKind::SiftUp, 4, (int32_t)i, (int32_t)p);
            i = p;
        }
    }
    void siftDown(size_t i, TraceSink* t) {
        size_t n = a_.size();
        for (;;) {
            size_t l = 2 * i + 1, r = l + 1, m = i;
            if (l < n) { if (st_) ++st_->comparisons; if (before(a_[l], a_[m])) m = l; }
            if (r < n) { if (st_) ++st_->comparisons; if (before(a_[r], a_[m])) m = r; }
            if (t && l < n) t->add(TraceKind::Compare, 6, (int32_t)i, (int32_t)m);
            if (m == i) break;
            std::swap(a_[i], a_[m]);
            if (st_) ++st_->swaps;
            if (t) t->add(TraceKind::SiftDown, 7, (int32_t)i, (int32_t)m);
            i = m;
        }
    }

public:
    MaxHeap() = default;
    explicit MaxHeap(DsaStats* st) : st_(st) { a_.setStats(st); }

    size_t size() const { return a_.size(); }
    bool empty() const { return a_.empty(); }

    void push(HeapItem it, TraceSink* trace = nullptr) {
        a_.push_back(it);
        if (trace) trace->add(TraceKind::Push, 1, (int32_t)a_.size() - 1, (int32_t)it.key);
        siftUp(a_.size() - 1, trace);
        if (st_) ++st_->pushes;
    }
    HeapItem pop(TraceSink* trace = nullptr) {
        assert(!a_.empty());
        HeapItem top = a_[0];
        if (trace) trace->add(TraceKind::Pop, 5, 0, (int32_t)top.key);
        HeapItem last = a_.back();
        a_.pop_back();
        if (!a_.empty()) { a_[0] = last; siftDown(0, trace); }
        if (st_) ++st_->pops;
        return top;
    }
    const HeapItem& peek() const { assert(!a_.empty()); return a_[0]; }
    const HeapItem& at(size_t i) const { return a_[i]; }
    const DynArray<HeapItem>& items() const { return a_; }
    void clear() { a_.clear(); }
};

} // namespace tge
