// WealthView.cpp - Lens view 6 "Wealth": an AvlTree keyed (wealth << 32 | id) -> HumanId, built when
// the view opens from every living person (the sim keeps no persistent wealth tree; the facts strip says
// so). Draws the real search path root -> the selected person (traced findTraced, avl_find.txt) with
// each path node's other child beside it, every node showing key, height and balance; the top 5 come
// from a reverse in-order walk. Complexity: build O(n log n); find O(log n). Who uses it: LensPane.
#include "lens/LensView.h"
#include "Theme.h"

using namespace Gdiplus;
using namespace tge;

namespace {
int64_t wealthKey(const Human& h) { return ((int64_t)h.wealth << 32) | (uint32_t)h.id; }
} // namespace

void WealthView::build(const LensContext& c) {
    trace.clear();
    top_.clear();
    stats_ = DsaStats{};
    tree_ = AvlTree<int64_t, HumanId>(&stats_);
    inserts_ = 0;
    if (!c.host || !c.host->ready()) return;
    const DynArray<Human>& hs = c.host->sim().humans();
    for (size_t i = 0; i < hs.size(); ++i)
        if (hs[i].alive) { tree_.insert(wealthKey(hs[i]), hs[i].id); ++inserts_; }
    DynArray<AvlTree<int64_t, HumanId>::KV> desc;
    tree_.reverseInOrder(desc);
    for (size_t i = 0; i < desc.size() && i < 5; ++i) top_.push_back(desc[i].value);
    if (c.personValid() && hs[(size_t)c.nav.person].alive) {
        HumanId out = -1;
        tree_.findTraced(wealthKey(hs[(size_t)c.nav.person]), out, &trace);
    }
}

void WealthView::draw(LensDraw& d, const RectF& area, const LensContext& c, int step) {
    if (!c.host || !c.host->ready() || tree_.empty()) { d.emptyState(area, L"Nobody is alive."); return; }
    const SimHost& host = *c.host;
    const bool resting = (size_t)step >= trace.size();
    const float treeW = area.Width * 0.68f;

    // ---- right: top 5 (reverse in-order) ----
    const float rx = area.X + treeW + d.px(16), rw = area.X + area.Width - rx;
    d.text(L"Top 5 richest (reverse in-order)", RectF(rx, area.Y, rw, d.px(20)), d.note.get(), theme::lDim);
    float ry = area.Y + d.px(24);
    for (size_t i = 0; i < top_.size(); ++i) {
        const Human& h = host.sim().humans()[(size_t)top_[i]];
        NavEntry to{View::Wealth, h.id, -1};
        d.node(RectF(rx, ry, rw, d.px(28)), std::to_wstring(i + 1) + L".  " + personLabel(host, h.id) + L"  ·  " +
                                                std::to_wstring(h.wealth),
               h.id == c.nav.person ? NodeStyle::Current : NodeStyle::Normal, d.note.get(), &to, L"Search the tree for them");
        ry += d.px(34);
    }

    // ---- left: the search path ----
    DynArray<int32_t> path;                    // handles visited by the traced find, in order
    for (size_t k = 0; k < trace.size(); ++k) if (trace[k].kind == TraceKind::Visit) path.push_back(trace[k].a);
    if (path.empty()) {                        // no search: show the root and its children only
        path.push_back(tree_.root());
        d.text(L"Click a living person to search the tree for them.", RectF(area.X, area.Y + area.Height - d.px(22),
               treeW, d.px(20)), d.note.get(), theme::lDim);
    }
    int reached = (int)path.size();            // how many path nodes the animation has visited
    int32_t current = -1;
    if (!resting) {
        reached = 0;
        for (int k = 0; k < step && (size_t)k < trace.size(); ++k) {
            if (trace[(size_t)k].kind == TraceKind::Visit) { ++reached; current = trace[(size_t)k].a; }
        }
    }
    const bool found = trace.size() > 0 && trace[trace.size() - 1].kind == TraceKind::Hit;
    const float nodeW = d.px(128), nodeH = d.px(30), rowGap = d.px(14);
    const float cx = area.X + treeW / 2 - nodeW / 2;
    auto label = [&](int32_t h) {
        const HumanId id = tree_.value(h);
        const int64_t k = tree_.key(h);
        const int bf = tree_.balanceOf(h);
        return L"w " + std::to_wstring((long long)(k >> 32)) + L" · " + personLabel(host, id) + L"\nh " +
               std::to_wstring(tree_.nodeHeight(h)) + L" · bf " + (bf > 0 ? L"+" : L"") + std::to_wstring(bf);
    };
    for (int r = 0; r < reached; ++r) {
        const int32_t h = path[(size_t)r];
        const float y = area.Y + d.px(26) + r * (nodeH + rowGap);
        const RectF nr(cx, y, nodeW, nodeH);
        NodeStyle s = NodeStyle::Normal;
        if (!resting) s = h == current ? NodeStyle::Current : NodeStyle::Visited;
        else if (found && r == reached - 1 && trace.size() > 0) s = NodeStyle::Current;
        NavEntry to{View::Person, tree_.value(h), -1};
        d.node(nr, label(h), s, d.note.get(), &to, L"Open " + personLabel(host, tree_.value(h)));
        if (r == 0) d.pointer(L"root", PointF(nr.X + nr.Width / 2, nr.Y), true);
        // The child the search took (next path node) goes straight down; the other child goes to the side.
        const bool hasNext = r + 1 < (int)path.size();
        const int32_t next = hasNext ? path[(size_t)r + 1] : -1;
        const int32_t L = tree_.left(h), R = tree_.right(h);
        const float cy = y + nodeH + rowGap;
        auto side = [&](int32_t child, bool isLeft) {
            const float sx = isLeft ? cx - d.px(112) : cx + nodeW + d.px(12);
            const RectF sr(sx, cy, d.px(100), nodeH);
            if (cy + nodeH > area.Y + area.Height) return;
            d.arrow(PointF(nr.X + (isLeft ? d.px(12) : nr.Width - d.px(12)), nr.Y + nr.Height),
                    PointF(sr.X + sr.Width / 2, sr.Y), false);
            if (child == -1) { d.nullBox(sr); return; }
            NavEntry cto{View::Person, tree_.value(child), -1};
            d.node(sr, L"w " + std::to_wstring((long long)(tree_.key(child) >> 32)) + L" · #" +
                           std::to_wstring(tree_.value(child)) + L"\nsubtree h " + std::to_wstring(tree_.nodeHeight(child)),
                   NodeStyle::Empty, d.note.get(), &cto, L"Open " + personLabel(host, tree_.value(child)));
        };
        if (r + 1 < reached || (resting && hasNext)) {
            d.arrow(PointF(nr.X + nr.Width / 2, nr.Y + nr.Height), PointF(nr.X + nr.Width / 2, cy), false);
            d.text(next == L ? L"L" : L"R", RectF(nr.X + nr.Width / 2 + d.px(4), nr.Y + nr.Height, d.px(16), rowGap),
                   d.note.get(), theme::lDim);
            side(next == L ? R : L, next != L);
        } else if (path.size() == 1 && trace.size() == 0) {
            side(L, true);
            side(R, false);
        }
    }
    if (resting && trace.size() > 0 && !found)
        d.text(L"not found", RectF(cx, area.Y + d.px(26) + reached * (nodeH + rowGap), nodeW, d.px(20)), d.note.get(), theme::lDim);
}

std::wstring WealthView::facts(const LensContext&, int step) const {
    int compares = 0;
    for (int k = 0; k < step && (size_t)k < trace.size(); ++k) if (trace[(size_t)k].kind == TraceKind::Compare) ++compares;
    return L"AvlTree<(wealth,id)> · built on open · " + std::to_wstring(inserts_) + L" inserts · " +
           std::to_wstring(stats_.rotations) + L" rotations · h " + std::to_wstring(tree_.treeHeight()) +
           L" · O(log n) · compares " + std::to_wstring(compares);
}
