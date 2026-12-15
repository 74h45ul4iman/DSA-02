// TraceSink.h - an optional recorder that algorithms write their steps into, for the DSA Lens.
// Purpose: the Lens animates REAL runs. An algorithm that receives a TraceSink* appends one TraceStep
//          per interesting moment (visit, enqueue, compare, push, swap ...) with the pseudocode line to
//          highlight. The GUI replays the steps; it never re-implements the algorithm.
// Rule (tested): tracing never changes a result. Passing nullptr skips every write, and the code
//          path with and without a sink is otherwise identical, so stateHash is the same either way.
// Fields a, b, c are kind-specific integers (a node index, a key, a counter); each algorithm
//          documents its own meaning next to its trace calls.
// Complexity: add O(1) amortised (DynArray push_back). Memory O(steps).
// Who uses it: core/navigation, History::traceRoots, Family::ancestorsBfs, HashTable/AvlTree/heap
//          traced variants; gui/lens replays it.
// Idea from: VisuAlgo / USFCA visualizations (one change per step, pseudocode line highlight).
#pragma once
#include "core/dsa/DynArray.h"

namespace tge {

enum class TraceKind : int {
    Visit = 0, Enqueue, Dequeue, Compare, Probe, Hit, Miss, Push, Pop, Swap,
    SiftUp, SiftDown, Expand, PathNode, Rotate, Write, Evict
};

struct TraceStep {
    TraceKind kind = TraceKind::Visit;
    int line = 0;              // 1-based pseudocode line to highlight (0 = none)
    int a = 0, b = 0, c = 0;   // kind-specific payload
};

class TraceSink {
    DynArray<TraceStep> steps_;
public:
    void add(TraceKind kind, int line, int a = 0, int b = 0, int c = 0) {
        TraceStep s;
        s.kind = kind; s.line = line; s.a = a; s.b = b; s.c = c;
        steps_.push_back(s);
    }
    size_t size() const { return steps_.size(); }
    bool empty() const { return steps_.empty(); }
    const TraceStep& operator[](size_t i) const { return steps_[i]; }
    const DynArray<TraceStep>& steps() const { return steps_; }
    void clear() { steps_.clear(); }
};

inline const char* traceKindName(TraceKind k) {
    switch (k) {
        case TraceKind::Visit: return "visit";
        case TraceKind::Enqueue: return "enqueue";
        case TraceKind::Dequeue: return "dequeue";
        case TraceKind::Compare: return "compare";
        case TraceKind::Probe: return "probe";
        case TraceKind::Hit: return "hit";
        case TraceKind::Miss: return "miss";
        case TraceKind::Push: return "push";
        case TraceKind::Pop: return "pop";
        case TraceKind::Swap: return "swap";
        case TraceKind::SiftUp: return "sift up";
        case TraceKind::SiftDown: return "sift down";
        case TraceKind::Expand: return "expand";
        case TraceKind::PathNode: return "path";
        case TraceKind::Rotate: return "rotate";
        case TraceKind::Write: return "write";
        case TraceKind::Evict: return "evict";
    }
    return "?";
}

} // namespace tge
