// MinHeap.h — hand-written array-based binary MIN-heap (non-template, readable).
// Purpose: the event scheduler and P2's Dijkstra priority queue.
// Design: key is (priority, seq). Ties break by seq so equal-priority events pop
//         in insertion order — a missing tiebreaker is the classic determinism bug.
//         Children of index i are 2i+1 and 2i+2; the parent is (i-1)/2.
// Trace (optional, never changes results; lines = data/pseudocode/heap.txt):
//   push: Push a=index b=key (1) | Compare a=i b=parent (3) | SiftUp a=i b=parent (4)
//   pop:  Pop a=0 b=key (5) | Compare a=i b=child (6) | SiftDown a=i b=child (7)
// Complexity: push O(log n); pop O(log n); peek/size/empty O(1).
// Who uses it: P1 scheduler; P2 Dijkstra/A*; the Lens Heaps view.
// Backed by our DynArray; counts comparisons and swaps in DsaStats.
#pragma once
#include <cstdint>
#include <cassert>
#include <utility>
#include "DynArray.h"
#include "DsaStats.h"
#include "core/viz/TraceSink.h"

namespace tge {

struct HeapItem {
    int64_t key = 0;      // priority (e.g. due tick)
    int32_t seq = 0;      // tiebreaker: insertion sequence
    int32_t payload = 0;  // user data (event id, node id, ...)
};

class MinHeap {
    DynArray<HeapItem> a_;
    DsaStats* st_ = nullptr;

    static bool less(const HeapItem& x, const HeapItem& y) {
        return x.key < y.key || (x.key == y.key && x.seq < y.seq);
    }
    void siftUp(size_t i, TraceSink* t = nullptr) {
        while (i > 0) {
            size_t p = (i - 1) / 2;
            if (st_) ++st_->comparisons;
            if (t) t->add(TraceKind::Compare, 3, (int32_t)i, (int32_t)p);
            if (!less(a_[i], a_[p])) break;
            std::swap(a_[i], a_[p]);
            if (st_) ++st_->swaps;
            if (t) t->add(TraceKind::SiftUp, 4, (int32_t)i, (int32_t)p);
            i = p;
        }
    }
    void siftDown(size_t i, TraceSink* t = nullptr) {
        size_t n = a_.size();
        for (;;) {
            size_t l = 2 * i + 1, r = l + 1, m = i;
            if (l < n) { if (st_) ++st_->comparisons; if (less(a_[l], a_[m])) m = l; }
            if (r < n) { if (st_) ++st_->comparisons; if (less(a_[r], a_[m])) m = r; }
            if (t && l < n) t->add(TraceKind::Compare, 6, (int32_t)i, (int32_t)m);
            if (m == i) break;
            std::swap(a_[i], a_[m]);
            if (st_) ++st_->swaps;
            if (t) t->add(TraceKind::SiftDown, 7, (int32_t)i, (int32_t)m);
            i = m;
        }
    }

public:
    MinHeap() = default;
    explicit MinHeap(DsaStats* st) : st_(st) { a_.setStats(st); }
    void setStats(DsaStats* st) { st_ = st; a_.setStats(st); }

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

    // Read-only access for save/load and the Lens (canonical order = array order).
    const DynArray<HeapItem>& items() const { return a_; }
    const HeapItem& at(size_t i) const { return a_[i]; }
    void clear() { a_.clear(); }
    // Restore from a saved array (already heap-ordered).
    void restore(const DynArray<HeapItem>& src) {
        a_.clear();
        for (size_t i = 0; i < src.size(); ++i) a_.push_back(src[i]);
    }
};

} // namespace tge
