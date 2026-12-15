// CausesView.cpp - Lens view 4 "Causes": the cause graph around one event, found by the real reverse
// BFS History::traceRoots (traced). Layered left -> right by longest path from a root (roots left,
// the event right). Below: the queue row and the visited set at the current step.
// Complexity: O(V + E) of the visited part; layering O(V log V + E). At most 12 nodes are drawn.
// Click an event -> its first actor's Person view. Who uses it: LensPane.
#include "lens/LensView.h"
#include "Theme.h"
#include "core/history/EventType.h"

using namespace Gdiplus;
using namespace tge;

void CausesView::build(const LensContext& c) {
    trace.clear();
    roots_.clear(); nodes_.clear(); dist_.clear();
    maxQueue_ = 0;
    if (!c.eventValid()) return;
    roots_ = c.host->sim().history().traceRoots(c.nav.event, &trace);
    int q = 0;
    for (size_t i = 0; i < trace.size(); ++i) {
        const TraceStep& t = trace[i];
        if (t.kind == TraceKind::Enqueue) {
            int dd = 0;
            for (size_t k = 0; k < nodes_.size(); ++k) if (nodes_[k] == t.b) dd = dist_[k] + 1;
            nodes_.push_back(t.a);
            dist_.push_back(dd);
            if (++q > maxQueue_) maxQueue_ = q;
        }
        if (t.kind == TraceKind::Dequeue) --q;
    }
}

void CausesView::draw(LensDraw& d, const RectF& area, const LensContext& c, int step) {
    if (!c.eventValid()) { d.emptyState(area, L"Click an event (Events tab or the feed) to trace its causes."); return; }
    const SimHost& host = *c.host;
    const History& h = host.sim().history();
    const bool resting = (size_t)step >= trace.size();

    // The drawn subset: the first 12 nodes in BFS order (closest causes first).
    const size_t shown = nodes_.size() < 12 ? nodes_.size() : 12;
    auto shownIndex = [&](EventId id) {
        for (size_t i = 0; i < shown; ++i) if (nodes_[i] == id) return (int)i;
        return -1;
    };
    // Longest-path layers: a cause is always recorded before its effect, so ascending id order works.
    DynArray<int> layer;
    layer.resize(shown);
    DynArray<size_t> order;
    for (size_t i = 0; i < shown; ++i) order.push_back(i);
    for (size_t i = 1; i < order.size(); ++i)                    // insertion sort by event id (<= 12)
        for (size_t j = i; j > 0 && nodes_[order[j]] < nodes_[order[j - 1]]; --j) {
            const size_t tmp = order[j]; order[j] = order[j - 1]; order[j - 1] = tmp;
        }
    int layers = 1;
    for (size_t k = 0; k < order.size(); ++k) {
        const size_t i = order[k];
        int l = 0;
        for (const Graph::Edge& e : h.causeGraph().inEdges(nodes_[i])) {
            const int j = shownIndex(e.other);
            if (j >= 0 && layer[(size_t)j] + 1 > l) l = layer[(size_t)j] + 1;
        }
        layer[i] = l;
        if (l + 1 > layers) layers = l + 1;
    }

    // Replay: visited set and queue at this step.
    DynArray<EventId> queue;
    size_t qHead = 0;
    EventId current = -1;
    for (int k = 0; k < step && (size_t)k < trace.size(); ++k) {
        const TraceStep& t = trace[(size_t)k];
        if (t.kind == TraceKind::Enqueue) queue.push_back(t.a);
        if (t.kind == TraceKind::Dequeue) { ++qHead; current = t.a; }
        if (t.kind == TraceKind::Hit) current = t.a;
    }
    auto enqueued = [&](EventId id) {
        for (size_t i = 0; i < queue.size(); ++i) if (queue[i] == id) return true;
        return false;
    };

    // Positions: column = layer, rows stacked and centred.
    const float graphH = area.Height - d.px(84);
    const float colW = area.Width / layers;
    const float nodeW = colW - d.px(40) < d.px(150) ? colW - d.px(40) : d.px(150), nodeH = d.px(42);
    DynArray<RectF> rects;
    rects.resize(shown);
    for (int l = 0; l < layers; ++l) {
        int count = 0;
        for (size_t i = 0; i < shown; ++i) if (layer[i] == l) ++count;
        const float gap = d.px(36);                       // room for a "root" label between stacked nodes
        const float total = count * nodeH + (count - 1) * gap;
        float y = area.Y + d.px(16) + (graphH - total) / 2;
        for (size_t k = 0; k < order.size(); ++k) {
            const size_t i = order[k];
            if (layer[i] != l) continue;
            rects[i] = RectF(area.X + l * colW + (colW - nodeW) / 2, y, nodeW, nodeH);
            y += nodeH + gap;
        }
    }
    for (size_t i = 0; i < shown; ++i)                           // edges: cause -> effect
        for (const Graph::Edge& e : h.causeGraph().inEdges(nodes_[i])) {
            const int j = shownIndex(e.other);
            if (j < 0) continue;
            const RectF& a = rects[(size_t)j];
            const RectF& b = rects[i];
            if (layer[i] - layer[(size_t)j] > 1) {      // skips a layer: route under the graph, never through a node
                float botY = rects[0].Y + rects[0].Height;
                for (size_t k = 1; k < shown; ++k) if (rects[k].Y + rects[k].Height > botY) botY = rects[k].Y + rects[k].Height;
                const float side = a.X + a.Width + (colW - nodeW) / 4;   // down the empty gap right of `a`
                const PointF route[5] = {PointF(a.X + a.Width, a.Y + a.Height / 2), PointF(side, a.Y + a.Height / 2),
                                         PointF(side, botY + d.px(14)), PointF(b.X + b.Width / 2, botY + d.px(14)),
                                         PointF(b.X + b.Width / 2, b.Y + b.Height + d.px(2))};
                d.polyline(route, 5, true);
            } else {
                d.arrow(PointF(a.X + a.Width + d.px(2), a.Y + a.Height / 2), PointF(b.X - d.px(2), b.Y + b.Height / 2));
            }
        }
    for (size_t i = 0; i < shown; ++i) {
        const EventRecord& e = h.get(nodes_[i]);
        NodeStyle s = NodeStyle::Normal;
        if (!resting) {
            if (nodes_[i] == current) s = NodeStyle::Current;
            else if (enqueued(nodes_[i])) s = NodeStyle::Visited;
        } else if (nodes_[i] == c.nav.event) {
            s = NodeStyle::Current;
        }
        const HumanId actor = e.actors.size() > 0 ? e.actors[0] : -1;
        NavEntry to{View::Person, actor, nodes_[i]};
        std::wstring who = actor >= 0 ? widen(host.sim().humans()[(size_t)actor].name) : L"world";
        d.node(rects[i], L"#" + std::to_wstring(nodes_[i]) + L" " + widen(eventTypeName(e.type)) + L"\n" +
                             dayText(e.tick) + L" · " + who,
               s, d.note.get(), actor >= 0 ? &to : nullptr, L"Open " + who);
        bool isRoot = false;
        for (size_t r = 0; r < roots_.size(); ++r) if (roots_[r] == nodes_[i]) isRoot = true;
        if (resting && isRoot && layer[i] == 0) d.pointer(L"root", PointF(rects[i].X + rects[i].Width / 2, rects[i].Y), true);
    }
    if (nodes_.size() > shown)
        d.text(L"… " + std::to_wstring(nodes_.size() - shown) + L" more causes not drawn",
               RectF(area.X, area.Y, area.Width, d.px(16)), d.note.get(), theme::lDim, StringAlignmentFar);

    // Queue row + visited set.
    float y = area.Y + area.Height - d.px(62);
    d.rule(area.X, y - d.px(6), area.Width);
    d.text(L"queue", RectF(area.X, y, d.px(56), d.px(24)), d.note.get(), theme::lDim);
    float x = area.X + d.px(60);
    if (qHead >= queue.size()) d.text(L"empty", RectF(x, y, d.px(80), d.px(24)), d.note.get(), theme::lDim);
    for (size_t i = qHead; i < queue.size() && x + d.px(64) < area.X + area.Width; ++i) {
        d.node(RectF(x, y, d.px(58), d.px(24)), L"#" + std::to_wstring(queue[i]), NodeStyle::Normal, d.monoSmall.get());
        x += d.px(64);
    }
    y += d.px(30);
    std::wstring vis;
    for (size_t i = 0; i < queue.size(); ++i) vis += (i ? L", #" : L"#") + std::to_wstring(queue[i]);
    d.text(L"visited", RectF(area.X, y, d.px(56), d.px(24)), d.note.get(), theme::lDim);
    d.text(L"{ " + vis + L" }", RectF(area.X + d.px(60), y, area.Width - d.px(60), d.px(24)), d.monoSmall.get(), theme::lText);
}

std::wstring CausesView::facts(const LensContext& c, int step) const {
    if (!c.eventValid()) return L"";
    std::wstring s = L"History::traceRoots · O(V+E) · visited " + std::to_wstring(nodes_.size()) +
                     L" · queue max " + std::to_wstring(maxQueue_);
    if ((size_t)step >= trace.size() && roots_.size() > 0) {
        const EventRecord& r = c.host->sim().history().get(roots_[0]);
        s += L" · Root: " + widen(eventTypeName(r.type)) + L", " + dayText(r.tick);
        if (roots_.size() > 1) s += L" (+" + std::to_wstring(roots_.size() - 1) + L")";
    }
    return s;
}
