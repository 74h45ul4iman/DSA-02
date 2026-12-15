// PathView.cpp - Lens view 8 "Path": the same route found three ways on the real island:
//   BFS (our Queue, every step costs 1) · Dijkstra (our MinHeap, real move costs) · A* (MinHeap +
//   Manhattan heuristic). Each grid replays its own trace in sync (step k = the first k trace steps of
//   each); explored tiles, the frontier and finally the path. Below each grid: expanded · cost ·
//   heap pushes · max frontier, read from nav::PathResult. Route: two tiles picked with P + two map
//   clicks, else the selected person -> their current target (or the far side of the island).
// Complexity: BFS O(V+E); Dijkstra/A* O(E log V). Who uses it: LensPane.
#include "lens/LensView.h"
#include "Theme.h"

using namespace Gdiplus;
using namespace tge;

namespace {
TileCoord nearestPassable(const World& w, int x, int y) {
    TileCoord best{-1, -1};
    int bestD = 1 << 30;
    for (int ty = 0; ty < w.height(); ++ty)
        for (int tx = 0; tx < w.width(); ++tx) {
            const TileCoord t{(decltype(TileCoord::x))tx, (decltype(TileCoord::y))ty};
            if (!w.passable(t)) continue;
            const int dd = (tx > x ? tx - x : x - tx) + (ty > y ? ty - y : y - ty);
            if (dd < bestD) { bestD = dd; best = t; }        // row-major scan: ties -> first tile
        }
    return best;
}
} // namespace

size_t PathView::stepCount() const {
    size_t n = trace.size();
    if (tBfs_.size() > n) n = tBfs_.size();
    if (tDij_.size() > n) n = tDij_.size();
    return n;
}

int PathView::lineAt(int step) const {
    if (step <= 0 || trace.size() == 0) return 0;
    const size_t k = (size_t)step < trace.size() ? (size_t)step : trace.size();
    return trace[k - 1].line;
}

void PathView::build(const LensContext& c) {
    trace.clear(); tBfs_.clear(); tDij_.clear();
    rBfs_ = rDij_ = rAst_ = nav::PathResult{};
    from_ = to_ = TileCoord{-1, -1};
    if (!c.host || !c.host->ready()) return;
    const World& w = c.host->sim().world();
    if (pickFrom_.x >= 0 && pickTo_.x >= 0) {
        from_ = pickFrom_;
        to_ = pickTo_;
    } else if (c.personValid()) {
        const Human& h = c.host->sim().humans()[(size_t)c.nav.person];
        from_ = h.pos;
        const int hop = (h.target.x > h.pos.x ? h.target.x - h.pos.x : h.pos.x - h.target.x) +
                        (h.target.y > h.pos.y ? h.target.y - h.pos.y : h.pos.y - h.target.y);
        if (h.target.x >= 0 && w.passable(h.target) && hop >= 8) to_ = h.target;   // a short hop shows nothing
        else to_ = nearestPassable(w, w.width() - 1 - h.pos.x, w.height() - 1 - h.pos.y);
    }
    if (from_.x < 0 || to_.x < 0) return;
    rBfs_ = nav::bfs(w, from_, to_, &tBfs_);
    rDij_ = nav::dijkstra(w, from_, to_, &tDij_);
    rAst_ = nav::astar(w, from_, to_, &trace);
}

void PathView::draw(LensDraw& d, const RectF& area, const LensContext& c, int step) {
    if (from_.x < 0 || to_.x < 0) {
        d.emptyState(area, L"Click a person (their route), or press P and click two tiles on the map.");
        return;
    }
    const World& w = c.host->sim().world();
    // Crop: the box around start and goal, 3 tiles of margin, widened to the grid's shape.
    int x0 = (from_.x < to_.x ? from_.x : to_.x) - 3, x1 = (from_.x > to_.x ? from_.x : to_.x) + 3;
    int y0 = (from_.y < to_.y ? from_.y : to_.y) - 3, y1 = (from_.y > to_.y ? from_.y : to_.y) + 3;
    const float gap = d.px(16), gw = (area.Width - 2 * gap) / 3, gh = area.Height - d.px(98);
    while ((x1 - x0 + 1) * gh < (y1 - y0 + 1) * gw * 0.95f) { --x0; ++x1; }
    while ((y1 - y0 + 1) * gw < (x1 - x0 + 1) * gh * 0.95f) { --y0; ++y1; }
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= w.width()) x1 = w.width() - 1;
    if (y1 >= w.height()) y1 = w.height() - 1;
    const int cols = x1 - x0 + 1, rows = y1 - y0 + 1;
    float cell = gw / cols < gh / rows ? gw / cols : gh / rows;
    if (cell < 2) cell = 2;

    const TraceSink* traces[3] = {&tBfs_, &tDij_, &trace};
    const nav::PathResult* res[3] = {&rBfs_, &rDij_, &rAst_};
    const wchar_t* titles[3] = {L"BFS · Queue", L"Dijkstra · MinHeap", L"A* · MinHeap + Manhattan"};
    const int total = w.width() * w.height();
    std::vector<unsigned char> state((size_t)total);
    SolidBrush wall{Color(theme::lRule)}, open{Color(0xFFFFFFFF)}, frontier{Color(theme::lNode)},
        done{Color(theme::lVisited)}, path{Color(theme::lCurrent)};
    Pen grid(Color(0xFFF1F5F9), 1);
    for (int a = 0; a < 3; ++a) {
        const float gx = area.X + a * (gw + gap), gy = area.Y + d.px(22);
        d.text(titles[a], RectF(gx, area.Y, gw, d.px(20)), d.bold.get(), theme::lText);
        std::fill(state.begin(), state.end(), (unsigned char)0);   // 0 none, 1 frontier, 2 expanded, 3 path
        const TraceSink& t = *traces[a];
        const size_t upto = (size_t)step < t.size() ? (size_t)step : t.size();
        size_t expanded = 0;
        for (size_t k = 0; k < upto; ++k) {
            const TraceStep& s = t[k];
            if (s.a < 0 || s.a >= total) continue;
            if (s.kind == TraceKind::Push || s.kind == TraceKind::Enqueue) { if (state[(size_t)s.a] == 0) state[(size_t)s.a] = 1; }
            // Pop (heap) or Dequeue (queue) = one expansion, the same moment Navigation counts r.expanded
            // (the goal is popped and counted but gets no Expand step, so counting Expand would be one short).
            else if (s.kind == TraceKind::Pop || s.kind == TraceKind::Dequeue) { state[(size_t)s.a] = 2; ++expanded; }
            else if (s.kind == TraceKind::PathNode) state[(size_t)s.a] = 3;
        }
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                const RectF r(gx + (x - x0) * cell, gy + (y - y0) * cell, cell, cell);
                const TileCoord tc{(decltype(TileCoord::x))x, (decltype(TileCoord::y))y};
                const unsigned char st = state[(size_t)(y * w.width() + x)];
                Brush* b = &open;
                if (!w.passable(tc)) b = &wall;
                else if (st == 3) b = &path;
                else if (st == 2) b = &done;
                else if (st == 1) b = &frontier;
                d.g.FillRectangle(b, r);
                if (cell >= 6) d.g.DrawRectangle(&grid, r);
            }
        auto mark = [&](TileCoord tc, const wchar_t* s) {
            const RectF r(gx + (tc.x - x0) * cell, gy + (tc.y - y0) * cell, cell, cell);
            SolidBrush b{Color(theme::lCurrent)};
            d.g.FillRectangle(&b, r);
            d.text(s, RectF(r.X - d.px(6), r.Y - d.px(1), r.Width + d.px(12), r.Height + d.px(2)), d.monoSmall.get(),
                   0xFFFFFFFF, StringAlignmentCenter);
        };
        mark(from_, L"S");
        mark(to_, L"G");
        const nav::PathResult& r = *res[a];
        const bool finished = upto >= t.size();
        float ty = gy + rows * cell + d.px(8);
        auto row = [&](const wchar_t* k, const std::wstring& v) {
            d.text(k, RectF(gx, ty, gw * 0.55f, d.px(17)), d.note.get(), theme::lDim);
            d.text(v, RectF(gx + gw * 0.55f, ty, gw * 0.45f, d.px(17)), d.monoSmall.get(), theme::lText);
            ty += d.px(17);
        };
        row(L"expanded", std::to_wstring(expanded) + (finished ? L"" : L"…"));
        row(L"path cost", !finished ? L"…" : r.found ? std::to_wstring(r.cost) : L"no path");
        row(a == 0 ? L"queue pushes" : L"heap pushes", std::to_wstring(r.pushes));
        row(L"max frontier", std::to_wstring(r.maxFrontier));
    }
}

std::wstring PathView::facts(const LensContext&, int) const {
    if (from_.x < 0 || to_.x < 0) return L"";
    return L"(" + std::to_wstring(from_.x) + L"," + std::to_wstring(from_.y) + L") → (" + std::to_wstring(to_.x) + L"," +
           std::to_wstring(to_.y) + L") · expanded BFS " + std::to_wstring(rBfs_.expanded) + L" / Dijkstra " +
           std::to_wstring(rDij_.expanded) + L" / A* " + std::to_wstring(rAst_.expanded) + L" · A* O(E log V)";
}
