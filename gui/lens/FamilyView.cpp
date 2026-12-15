// FamilyView.cpp - Lens view 3 "Family": the family tree of the selected person, read from the real
// parent[2] links (ancestors upward: 2 parents, 4 grandparents) and the children index (downward).
// Dead people are dashed with their day of death. Animation: the real Family::ancestorsBfs trace
// (data/pseudocode/family_bfs.txt) with the queue row shown below the tree.
// Complexity: BFS O(V + E) over <= 2^depth ancestors. Click anyone -> their Family; self -> Person.
// Who uses it: LensPane.
#include "lens/LensView.h"
#include "Theme.h"

using namespace Gdiplus;
using namespace tge;

namespace {
// The death tick of `id`, read from their event list (Death events), or false if alive / unknown.
bool deathTick(const SimHost& host, HumanId id, Tick& out) {
    const LinkedList<EventId>& log = host.sim().history().eventsFor(id);
    for (int32_t h = log.tail(); h != LinkedList<EventId>::NONE; h = log.prev(h)) {
        const EventRecord& e = host.sim().history().get(log.value(h));
        if (e.type == EventType::Death) { out = e.tick; return true; }
    }
    return false;
}
} // namespace

void FamilyView::build(const LensContext& c) {
    trace.clear();
    anc_.clear();
    maxQueue_ = 0;
    if (!c.personValid()) return;
    c.host->family().ancestorsBfs(c.host->sim().humans(), c.nav.person, MAX_DEPTH, anc_, &trace);
    int q = 0;
    for (size_t i = 0; i < trace.size(); ++i) {
        if (trace[i].kind == TraceKind::Enqueue) ++q;
        if (trace[i].kind == TraceKind::Dequeue) --q;
        if (q > maxQueue_) maxQueue_ = q;
    }
}

void FamilyView::draw(LensDraw& d, const RectF& area, const LensContext& c, int step) {
    if (!c.personValid()) { d.emptyState(area, L"Pause the world and click a person."); return; }
    const SimHost& host = *c.host;
    const DynArray<Human>& hs = host.sim().humans();
    const bool resting = (size_t)step >= trace.size();

    // Replay the trace up to `step`: the queue contents, who is seen, who is current.
    DynArray<HumanId> queue;
    size_t qHead = 0;
    DynArray<HumanId> seen;
    HumanId current = -1;
    for (int k = 0; k < step && (size_t)k < trace.size(); ++k) {
        const TraceStep& t = trace[(size_t)k];
        if (t.kind == TraceKind::Enqueue) { queue.push_back(t.a); seen.push_back(t.a); }
        if (t.kind == TraceKind::Dequeue) { ++qHead; current = t.a; }
        if (t.kind == TraceKind::Visit) current = t.a;
    }
    auto isSeen = [&](HumanId id) {
        for (size_t i = 0; i < seen.size(); ++i) if (seen[i] == id) return true;
        return false;
    };

    // Rows of the tree by slot: row 0 = the person, row d = the parents of row d-1 (2^d slots).
    HumanId rows[MAX_DEPTH + 1][1 << MAX_DEPTH];
    for (auto& r : rows) for (HumanId& v : r) v = -2;          // -2 = no slot (child unknown)
    rows[0][0] = c.nav.person;
    for (int dep = 1; dep <= MAX_DEPTH; ++dep)
        for (int s = 0; s < (1 << dep); ++s) {
            const HumanId child = rows[dep - 1][s / 2];
            rows[dep][s] = child >= 0 ? hs[(size_t)child].parent[s % 2] : -2;
        }

    const float nodeH = d.px(40), rowGap = d.px(26);
    const float nodeW = (area.Width / 4) - d.px(16);
    const float treeTop = area.Y + d.px(4);
    auto slotRect = [&](int dep, int s, int count) {
        const float colW = area.Width / count;
        const int rowIndex = MAX_DEPTH - dep;               // grandparents on top
        return RectF(area.X + s * colW + (colW - nodeW) / 2, treeTop + rowIndex * (nodeH + rowGap), nodeW, nodeH);
    };
    auto label = [&](HumanId id) {
        std::wstring s = personLabel(host, id) + L"\n";
        Tick t;
        if (!hs[(size_t)id].alive && deathTick(host, id, t)) s += L"† " + dayText(t);
        else s += L"age " + std::to_wstring(hs[(size_t)id].ageDays / 365);
        return s;
    };
    auto styleOf = [&](HumanId id, bool self) {
        if (!resting) {
            if (id == current) return NodeStyle::Current;
            if (isSeen(id)) return NodeStyle::Visited;
            return hs[(size_t)id].alive ? NodeStyle::Normal : NodeStyle::Empty;
        }
        if (self) return NodeStyle::Current;
        return hs[(size_t)id].alive ? NodeStyle::Normal : NodeStyle::Empty;
    };

    // Edges first (under the nodes): each parent's bottom -> elbow -> the child's top.
    for (int dep = 1; dep <= MAX_DEPTH; ++dep)
        for (int s = 0; s < (1 << dep); ++s) {
            if (rows[dep][s] == -2) continue;
            const RectF p = slotRect(dep, s, 1 << dep), ch = slotRect(dep - 1, s / 2, 1 << (dep - 1));
            d.elbow(PointF(p.X + p.Width / 2, p.Y + p.Height), PointF(ch.X + ch.Width / 2, ch.Y),
                    p.Y + p.Height + rowGap / 2, false);
        }
    for (int dep = 0; dep <= MAX_DEPTH; ++dep)
        for (int s = 0; s < (1 << dep); ++s) {
            const HumanId id = rows[dep][s];
            if (id == -2) continue;
            const RectF r = slotRect(dep, s, 1 << dep);
            if (id < 0) { d.node(r, L"unknown", NodeStyle::Empty, d.note.get()); continue; }
            NavEntry to{dep == 0 ? View::Person : View::Family, id, -1};
            d.node(r, label(id), styleOf(id, dep == 0), d.note.get(), &to,
                   dep == 0 ? L"Open Person" : L"Open " + personLabel(host, id) + L"'s family");
        }

    // Children (downward), at most 4 + a marker.
    const RectF self = slotRect(0, 0, 1);
    const DynArray<HumanId>& kids = host.family().childrenOf(c.nav.person);
    const float kidsY = self.Y + nodeH + rowGap;
    const size_t showKids = kids.size() > 4 ? 3 : kids.size();
    const size_t cells = kids.size() > 4 ? 4 : kids.size();
    for (size_t i = 0; i < cells; ++i) {
        const float colW = area.Width / 4;
        const float x0 = area.X + (area.Width - cells * colW) / 2;
        const RectF r(x0 + i * colW + (colW - nodeW) / 2, kidsY, nodeW, nodeH);
        if (i < showKids) {
            d.elbow(PointF(self.X + self.Width / 2, self.Y + self.Height), PointF(r.X + r.Width / 2, r.Y),
                    kidsY - rowGap / 2, false);
            NavEntry to{View::Family, kids[i], -1};
            d.node(r, label(kids[i]), hs[(size_t)kids[i]].alive ? NodeStyle::Normal : NodeStyle::Empty,
                   d.note.get(), &to, L"Open " + personLabel(host, kids[i]) + L"'s family");
        } else {
            d.node(r, L"… " + std::to_wstring(kids.size() - showKids) + L" more", NodeStyle::Empty, d.note.get());
        }
    }
    if (kids.empty())
        d.text(L"no children", RectF(self.X, kidsY, self.Width, nodeH), d.note.get(), theme::lDim,
               StringAlignmentCenter);

    // The queue row.
    const float qy = kidsY + nodeH + d.px(16);
    d.text(L"queue  (front \u2192)", RectF(area.X, qy, d.px(110), d.px(26)), d.note.get(), theme::lDim);
    float qx = area.X + d.px(116);
    if (qHead >= queue.size()) {
        d.text(resting ? L"empty: BFS finished" : L"empty", RectF(qx, qy, d.px(200), d.px(26)), d.note.get(), theme::lDim);
    }
    for (size_t i = qHead; i < queue.size() && qx + d.px(96) < area.X + area.Width; ++i) {
        d.node(RectF(qx, qy, d.px(92), d.px(26)), personLabel(host, queue[i]), NodeStyle::Normal, d.note.get());
        qx += d.px(100);
    }
}

std::wstring FamilyView::facts(const LensContext& c, int) const {
    if (!c.personValid()) return L"";
    return L"Family::ancestorsBfs · O(V+E) · depth ≤ " + std::to_wstring(MAX_DEPTH) + L" · found " +
           std::to_wstring(anc_.size()) + L" ancestors · queue max " + std::to_wstring(maxQueue_);
}
