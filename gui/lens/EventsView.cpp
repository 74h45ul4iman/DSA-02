// EventsView.cpp - Lens view 2 "Events": the selected person's REAL doubly linked list
// (History::eventsFor(id), a LinkedList<EventId> whose nodes live in a pool; a handle is a pool index).
// Each node shows its handle and event; next arrows on top, prev arrows below, head/tail pointer
// labels, dashed null ends; rows wrap. At most 12 nodes are drawn (a window around the focus node).
// Animation: walk head -> tail (data/pseudocode/events_walk.txt), O(k). Click a node -> Causes.
// Who uses it: LensPane.
#include "lens/LensView.h"
#include "Theme.h"

using namespace Gdiplus;
using namespace tge;

void EventsView::build(const LensContext& c) {
    trace.clear();
    handles_.clear(); events_.clear(); prev_.clear(); next_.clear();
    if (!c.personValid()) return;
    const LinkedList<EventId>& log = c.host->sim().history().eventsFor(c.nav.person);
    trace.add(TraceKind::Visit, 1, log.head());                 // node = list.head
    for (int32_t h = log.head(); h != LinkedList<EventId>::NONE; h = log.next(h)) {
        handles_.push_back(h);
        events_.push_back(log.value(h));
        prev_.push_back(log.prev(h));
        next_.push_back(log.next(h));
        trace.add(TraceKind::Compare, 2, h);                    // while node != null
        trace.add(TraceKind::Visit, 3, h, log.value(h));        // visit(node.value)
        trace.add(TraceKind::Dequeue, 4, log.next(h), h);       // node = node.next
    }
    trace.add(TraceKind::Miss, 5, -1);                          // done: node == null
}

void EventsView::draw(LensDraw& d, const RectF& area, const LensContext& c, int step) {
    if (!c.personValid()) { d.emptyState(area, L"Pause the world and click a person."); return; }
    const size_t n = handles_.size();
    if (n == 0) { d.emptyState(area, personLabel(*c.host, c.nav.person) + L" has no events yet."); return; }
    const bool resting = (size_t)step >= trace.size();

    // Which list index is "current", and how far the walk got.
    int curIdx = -1, visitedUpTo = -1;
    for (int k = 0; k < step && (size_t)k < trace.size(); ++k) {
        const TraceStep& t = trace[(size_t)k];
        for (size_t i = 0; i < n; ++i) {
            if (handles_[i] != t.a) continue;
            curIdx = (int)i;
            if (t.kind == TraceKind::Visit && t.line == 3) visitedUpTo = (int)i;
        }
    }
    if (resting) {
        curIdx = -1;
        for (size_t i = 0; i < n; ++i) if (events_[i] == c.nav.event) curIdx = (int)i;
    }
    // Window of at most 12 nodes around the focus (current step, else the chosen event, else the tail).
    const int maxNodes = 12;
    const int focus = curIdx >= 0 ? curIdx : (int)n - 1;
    int first = focus - maxNodes / 2;
    if (first + maxNodes > (int)n) first = (int)n - maxNodes;
    if (first < 0) first = 0;
    const int last = (int)n < first + maxNodes ? (int)n - 1 : first + maxNodes - 1;

    // Cells: [null] when the head is in view, the nodes, [null] when the tail is in view.
    struct Cell { int idx; bool isNull; };
    DynArray<Cell> cells;
    if (first == 0) cells.push_back(Cell{-1, true});
    for (int i = first; i <= last; ++i) cells.push_back(Cell{i, false});
    if (last == (int)n - 1) cells.push_back(Cell{-1, true});

    const float topText = d.px(20);
    d.text(L"History::eventsFor(" + personLabel(*c.host, c.nav.person) + L")  ·  " + std::to_wstring(n) +
               L" nodes" + (first > 0 ? L"  ·  … " + std::to_wstring(first) + L" earlier" : L"") +
               (last < (int)n - 1 ? L"  ·  … " + std::to_wstring(n - 1 - last) + L" more" : L""),
           RectF(area.X, area.Y, area.Width, topText), d.note.get(), theme::lDim);

    const float cellW = d.px(116), cellH = d.px(44), gapX = d.px(32), nullW = d.px(44);
    const int perRow = (int)((area.Width + gapX) / (cellW + gapX)) < 1 ? 1 : (int)((area.Width + gapX) / (cellW + gapX));
    const float rowH = cellH + d.px(48);
    float x = area.X, y = area.Y + topText + d.px(28);
    int col = 0;
    RectF prevR;
    bool havePrev = false;
    for (size_t k = 0; k < cells.size(); ++k) {
        const Cell& cell = cells[k];
        if (col == perRow) { col = 0; x = area.X; y += rowH; }
        const float w = cell.isNull ? nullW : cellW;
        const RectF r(x, y, w, cellH);
        if (cell.isNull) {
            d.nullBox(r);
        } else {
            const int i = cell.idx;
            NodeStyle s = NodeStyle::Normal;
            if (i == curIdx) s = NodeStyle::Current;
            else if (!resting && i <= visitedUpTo) s = NodeStyle::Visited;
            NavEntry to{View::Causes, c.nav.person, events_[(size_t)i]};
            d.node(r, L"h:" + std::to_wstring(handles_[(size_t)i]) + L"  #" + std::to_wstring(events_[(size_t)i]) +
                          L"\n" + eventShort(*c.host, events_[(size_t)i]),
                   s, d.note.get(), &to,
                   L"prev h:" + std::to_wstring(prev_[(size_t)i]) + L" · next h:" + std::to_wstring(next_[(size_t)i]) +
                       L" · click: causes");
            if (i == 0) d.pointer(L"head", PointF(r.X + r.Width / 2, r.Y), true);
            if (i == (int)n - 1) d.pointer(L"tail", PointF(r.X + r.Width / 2, r.Y), true);
        }
        if (havePrev) {
            if (col == 0) {        // wrapped: next pointer bends down to the new row
                d.elbow(PointF(prevR.X + prevR.Width / 2, prevR.Y + prevR.Height),
                        PointF(r.X + r.Width / 2, r.Y), prevR.Y + prevR.Height + d.px(20), true);
            } else {
                const float ya = r.Y + r.Height * 0.33f, yb = r.Y + r.Height * 0.67f;
                d.arrow(PointF(prevR.X + prevR.Width + d.px(2), ya), PointF(r.X - d.px(2), ya));   // next
                d.arrow(PointF(r.X - d.px(2), yb), PointF(prevR.X + prevR.Width + d.px(2), yb));   // prev
            }
        }
        prevR = r;
        havePrev = true;
        x += w + gapX;
        ++col;
    }
}

std::wstring EventsView::facts(const LensContext& c, int step) const {
    if (!c.personValid()) return L"";
    std::wstring s = L"LinkedList<EventId> · pool + handles · append O(1) · walk O(k) · k = " +
                     std::to_wstring(handles_.size());
    if ((size_t)step < trace.size() && step > 0) s += L" · node = h:" + std::to_wstring(trace[(size_t)step - 1].a);
    return s;
}
