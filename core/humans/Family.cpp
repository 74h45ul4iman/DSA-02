// Family.cpp - see Family.h. Trace lines match data/pseudocode/family_bfs.txt.
#include "core/humans/Family.h"
#include "core/dsa/Queue.h"

namespace tge {

void Family::build(const DynArray<Human>& humans) {
    children_.clear();
    children_.resize(humans.size());
    for (size_t i = 0; i < humans.size(); ++i) {          // ascending id => sorted child lists
        const Human& h = humans[i];
        for (int p = 0; p < 2; ++p) {
            const HumanId parent = h.parent[p];
            if (parent >= 0 && (size_t)parent < humans.size()) children_[(size_t)parent].push_back(h.id);
        }
    }
}

const DynArray<HumanId>& Family::childrenOf(HumanId id) const {
    if (id < 0 || (size_t)id >= children_.size()) return empty_;
    return children_[(size_t)id];
}

void Family::ancestorsBfs(const DynArray<Human>& humans, HumanId id, int maxDepth,
                          DynArray<Relative>& out, TraceSink* trace) const {
    out.clear();
    if (id < 0 || (size_t)id >= humans.size()) return;

    DynArray<char> seen;
    seen.resize(humans.size());
    for (size_t i = 0; i < seen.size(); ++i) seen[i] = 0;

    struct Item { HumanId id; int depth; };
    Queue<Item> q;
    q.push(Item{id, 0});
    seen[(size_t)id] = 1;
    if (trace) trace->add(TraceKind::Enqueue, 1, id, 0);

    while (!q.empty()) {
        const Item cur = q.pop();
        if (trace) trace->add(TraceKind::Dequeue, 3, cur.id, cur.depth);
        if (cur.depth >= maxDepth) continue;
        const Human& h = humans[(size_t)cur.id];
        for (int p = 0; p < 2; ++p) {
            const HumanId parent = h.parent[p];
            if (parent < 0 || (size_t)parent >= humans.size()) {
                if (trace) trace->add(TraceKind::Miss, 6, cur.id);
                continue;
            }
            if (seen[(size_t)parent]) continue;
            seen[(size_t)parent] = 1;
            out.push_back(Relative{parent, cur.depth + 1, cur.id});
            q.push(Item{parent, cur.depth + 1});
            if (trace) {
                trace->add(TraceKind::Visit, 7, parent, cur.depth + 1, cur.id);
                trace->add(TraceKind::Enqueue, 7, parent, cur.depth + 1);
            }
        }
    }
}

} // namespace tge
