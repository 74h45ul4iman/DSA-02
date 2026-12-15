// UnionFind.h - disjoint-set forest over tile indices: path compression + union by rank.
// Purpose: kingdom territory = one set per contiguous owned region; conquest merges sets.
//          The Lens Empires view replays the REAL parent/rank arrays and the union/find ops.
// Complexity: find/unite O(alpha(n)) amortised; reset O(n).
// Who uses it: core/politics (territory), gui/lens EmpiresView, tests/unit/UnionFindTest.
// Idea from: FINISH_PLAN.md section 8 (hand-written DSA; union-find is the new graded structure).
#pragma once
#include "core/dsa/DynArray.h"
#include "core/viz/TraceSink.h"

namespace tge {

class UnionFind {
    DynArray<int> parent_, rank_;
    int sets_ = 0;
public:
    long long finds = 0, unions = 0, compressions = 0;   // real counters for the Lens facts line

    void reset(int n) {
        parent_.clear(); rank_.clear();
        for (int i = 0; i < n; ++i) { parent_.push_back(i); rank_.push_back(0); }
        sets_ = n; finds = unions = compressions = 0;
    }
    int size() const { return (int)parent_.size(); }
    int sets() const { return sets_; }
    int parent(int i) const { return parent_[(size_t)i]; }
    int rank(int i) const { return rank_[(size_t)i]; }

    // Iterative find with path compression (two passes: locate root, then flatten).
    int find(int x, TraceSink* trace = nullptr) {
        ++finds;
        int root = x;
        while (parent_[(size_t)root] != root) root = parent_[(size_t)root];
        while (parent_[(size_t)x] != root) {
            const int next = parent_[(size_t)x];
            parent_[(size_t)x] = root;
            ++compressions;
            if (trace) trace->add(TraceKind::Compare, 2, x, root, 0);
            x = next;
        }
        if (trace) trace->add(TraceKind::Hit, 1, x, root, 0);
        return root;
    }
    // Union by rank; returns the new root, or -1 if already together.
    int unite(int a, int b, TraceSink* trace = nullptr) {
        a = find(a, trace); b = find(b, trace);
        if (a == b) return -1;
        if (rank_[(size_t)a] < rank_[(size_t)b]) { int t = a; a = b; b = t; }
        parent_[(size_t)b] = a;
        if (rank_[(size_t)a] == rank_[(size_t)b]) ++rank_[(size_t)a];
        --sets_; ++unions;
        if (trace) trace->add(TraceKind::Swap, 4, a, b, rank_[(size_t)a]);
        return a;
    }
    bool connected(int a, int b) { return find(a) == find(b); }
};

} // namespace tge
