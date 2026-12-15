// Family.h - family-tree queries over Human::parent[2]: ancestors (BFS) and children (index).
// Purpose: the Lens "Family" view and the obituaries. Every human has at most 2 parents, so ancestry
//          is a DAG (two cousins' children share great-grandparents); we traverse it with BFS and a
//          seen[] array so a shared ancestor is listed once, at its smallest depth.
// Data: children index = DynArray (indexed by HumanId) of DynArray<HumanId>, built once in O(n) from
//          the parent links (ids ascending, so each list is sorted). Rebuild after births.
// Trace (optional, never changes results; lines = data/pseudocode/family_bfs.txt):
//   Enqueue a=id b=depth (line 1 start, line 7 parent) | Dequeue a=id b=depth (line 3) |
//   Visit a=parent b=depth c=child (line 7) | Miss a=child (line 6: unknown parent).
// Complexity: build O(n); childrenOf O(1); ancestorsBfs O(V + E) of the visited part (<= 2^depth).
// Who uses it: gui Family/Person views, Narrator obituaries (children count), tests.
// Idea from: none beyond textbook BFS.
#pragma once
#include "core/common/Types.h"
#include "core/dsa/DynArray.h"
#include "core/humans/Human.h"
#include "core/viz/TraceSink.h"

namespace tge {

struct Relative {
    HumanId id = -1;
    int depth = 0;       // 1 = parent, 2 = grandparent, ...
    HumanId via = -1;    // the child through whom we reached this ancestor
};

class Family {
    DynArray<DynArray<HumanId>> children_;
    DynArray<HumanId> empty_;
public:
    void build(const DynArray<Human>& humans);
    size_t size() const { return children_.size(); }
    const DynArray<HumanId>& childrenOf(HumanId id) const;

    // Ancestors of `id` up to `maxDepth` generations, in BFS order (by depth, then parent[0] first).
    void ancestorsBfs(const DynArray<Human>& humans, HumanId id, int maxDepth,
                      DynArray<Relative>& out, TraceSink* trace = nullptr) const;
};

} // namespace tge
