// GridView.cpp - Lens view "Grid": the live SpatialGrid (HumanSystem::grid(), 8 x 8-tile cells, one
// bucket of (id, tile) per cell) drawn over the whole map. The query is the one decide() makes for the
// selected person every day: nearby(pos, lookRadius). Play runs it (traced): only the cells the square
// touches are visited, and only the entries in those buckets are looked at; the humans found are listed
// on the right (click = open that person). The point on screen: O(cells touched + k) instead of all n.
// Complexity: build O(cells touched + k); draw O(map tiles + n). Who uses it: LensPane.
#include "lens/LensView.h"
#include "Theme.h"
#include <algorithm>
#include <cstdlib>

using namespace Gdiplus;
using namespace tge;

void GridView::build(const LensContext& c) {
    trace.clear();
    found_.clear();
    if (!c.personValid()) return;
    const Human& h = c.host->sim().humans()[(size_t)c.nav.person];
    if (!h.alive) return;                                         // the grid only holds the living
    c.host->humanSystem().grid().nearby(h.pos, c.host->humanSystem().lookRadius(), found_, &trace);
}

void GridView::draw(LensDraw& d, const RectF& area, const LensContext& c, int step) {
    if (!c.personValid()) { d.emptyState(area, L"Pause the world and click a person."); return; }
    const Human& h = c.host->sim().humans()[(size_t)c.nav.person];
    if (!h.alive) { d.emptyState(area, personLabel(*c.host, h.id) + L" is dead: the grid holds only the living."); return; }
    const World& w = c.host->sim().world();
    const SpatialGrid& g = c.host->humanSystem().grid();
    const DynArray<Human>& humans = c.host->sim().humans();
    const int rad = c.host->humanSystem().lookRadius();
    const int cs = g.cellSize();
    const int nCells = g.cellsX() * g.cellsY();

    // Replay state up to `step`.
    std::vector<int> cellOrder((size_t)nCells, -1);               // visit order of each touched cell
    std::vector<unsigned char> seen(humans.size(), 0);            // 1 = looked at, 2 = found
    int visited = 0, checked = 0, curCell = -1;
    for (int k = 0; k < step && (size_t)k < trace.size(); ++k) {
        const TraceStep& t = trace[(size_t)k];
        if (t.kind == TraceKind::Visit) { cellOrder[(size_t)t.a] = visited++; curCell = t.a; }
        if (t.kind == TraceKind::Compare && t.a >= 0 && (size_t)t.a < seen.size()) {
            seen[(size_t)t.a] = t.c ? 2 : 1;
            ++checked;
        }
    }
    const bool resting = (size_t)step >= trace.size();
    if (resting) curCell = -1;

    // ---- the map (left) ----
    const float side = area.Height - d.px(26) < area.Width * 0.58f ? area.Height - d.px(26) : area.Width * 0.58f;
    const float tile = side / (float)(w.width() > w.height() ? w.width() : w.height());
    const float mx = area.X, my = area.Y + d.px(22);
    d.text(L"nearby(" + personLabel(*c.host, h.id) + L" at " + std::to_wstring(h.pos.x) + L"," + std::to_wstring(h.pos.y) +
               L", r = " + std::to_wstring(rad) + L")  ·  cells of " + std::to_wstring(cs) + L"×" +
               std::to_wstring(cs) + L" tiles",
           RectF(area.X, area.Y, area.Width, d.px(18)), d.note.get(), theme::lDim);
    SolidBrush land{Color(0xFFFFFFFF)}, water{Color(theme::lRule)}, touched{Color(theme::lVisited)}, now{Color(theme::lNode)};
    for (int y = 0; y < w.height(); ++y)
        for (int x = 0; x < w.width(); ++x) {
            const TileCoord tc{(decltype(TileCoord::x))x, (decltype(TileCoord::y))y};
            const int k = g.cellOf(tc);
            Brush* b = w.passable(tc) ? &land : &water;
            if (k >= 0 && k == curCell) b = &now;
            else if (k >= 0 && cellOrder[(size_t)k] >= 0) b = &touched;
            d.g.FillRectangle(b, RectF(mx + x * tile, my + y * tile, tile + 0.5f, tile + 0.5f));
        }
    Pen cellPen(Color(0xFF94A3B8), 1.0f);
    for (int k = 0; k <= g.cellsX(); ++k)
        d.g.DrawLine(&cellPen, PointF(mx + k * cs * tile, my), PointF(mx + k * cs * tile, my + g.cellsY() * cs * tile));
    for (int k = 0; k <= g.cellsY(); ++k)
        d.g.DrawLine(&cellPen, PointF(mx, my + k * cs * tile), PointF(mx + g.cellsX() * cs * tile, my + k * cs * tile));
    // the visit number in each touched cell
    for (int k = 0; k < nCells; ++k)
        if (cellOrder[(size_t)k] >= 0) {
            const float cx = mx + (k % g.cellsX()) * cs * tile, cy = my + (k / g.cellsX()) * cs * tile;
            d.text(std::to_wstring(cellOrder[(size_t)k] + 1), RectF(cx + d.px(2), cy + d.px(1), cs * tile, d.px(14)),
                   d.monoSmall.get(), theme::lDim);
        }
    // the query square
    Pen sq(Color(theme::lPointer), 2.0f);
    d.g.DrawRectangle(&sq, RectF(mx + (h.pos.x - rad) * tile, my + (h.pos.y - rad) * tile, (2 * rad + 1) * tile, (2 * rad + 1) * tile));
    // every living human in the grid (read from the buckets), coloured by what the scan did with them
    SolidBrush dotIdle{Color(0xFF64748B)}, dotSeen{Color(0xFF94A3B8)}, dotFound{Color(theme::lCurrent)}, dotMe{Color(theme::lPointer)};
    for (int k = 0; k < nCells; ++k) {
        const DynArray<SpatialGrid::Entry>& b = g.bucket(k);
        for (size_t i = 0; i < b.size(); ++i) {
            const HumanId id = b[i].id;
            Brush* br = &dotIdle;
            float r = tile * 0.32f;
            if (id == h.id) continue;                             // drawn last, on top
            if (id >= 0 && (size_t)id < seen.size() && seen[(size_t)id] == 2) { br = &dotFound; r = tile * 0.45f; }
            else if (id >= 0 && (size_t)id < seen.size() && seen[(size_t)id] == 1) br = &dotSeen;
            const float px = mx + (b[i].pos.x + 0.5f) * tile, py = my + (b[i].pos.y + 0.5f) * tile;
            d.g.FillEllipse(br, RectF(px - r, py - r, 2 * r, 2 * r));
        }
    }
    {   // the person asking: an orange dot with a white ring
        const float px = mx + (h.pos.x + 0.5f) * tile, py = my + (h.pos.y + 0.5f) * tile, r = tile * 0.7f;
        SolidBrush ring{Color(0xFFFFFFFF)};
        d.g.FillEllipse(&ring, RectF(px - r - 1.5f, py - r - 1.5f, 2 * r + 3, 2 * r + 3));
        d.g.FillEllipse(&dotMe, RectF(px - r, py - r, 2 * r, 2 * r));
    }

    // ---- the numbers and the result (right) ----
    const float rx = mx + side + d.px(16), rw = area.X + area.Width - rx;
    float y = my;
    auto line = [&](const std::wstring& k, const std::wstring& v) {
        d.text(k, RectF(rx, y, rw * 0.6f, d.px(18)), d.note.get(), theme::lDim);
        d.text(v, RectF(rx + rw * 0.6f, y, rw * 0.4f, d.px(18)), d.monoSmall.get(), theme::lText);
        y += d.px(18);
    };
    line(L"cells visited", std::to_wstring(visited) + L" of " + std::to_wstring(nCells));
    line(L"entries looked at", std::to_wstring(checked) + L" of " + std::to_wstring(g.count()));
    line(L"a full scan looks at", std::to_wstring(g.count()));
    y += d.px(8);
    d.text(resting ? L"Found (inside the square):" : L"Found so far:", RectF(rx, y, rw, d.px(18)), d.bold.get(), theme::lText);
    y += d.px(22);
    std::vector<HumanId> list;
    for (size_t i = 0; i < found_.size(); ++i)
        if (found_[i] != h.id && (size_t)found_[i] < seen.size() && seen[(size_t)found_[i]] == 2) list.push_back(found_[i]);
    std::sort(list.begin(), list.end());                          // display order: by id, as social::neighbours does
    if (list.empty()) {
        d.text(resting ? L"nobody else within r" : L"(none yet)", RectF(rx, y, rw, d.px(18)), d.note.get(), theme::lDim);
    }
    const float nodeH = d.px(22), gapN = d.px(4), colN = (rw - gapN) / 2;
    const size_t perCol = (size_t)((my + side - y - d.px(18)) / (nodeH + gapN));
    const size_t maxShown = list.size() <= 2 * perCol ? list.size() : 2 * perCol;
    for (size_t i = 0; i < maxShown; ++i) {                    // two columns, top to bottom
        const Human& o = humans[(size_t)list[i]];
        const NavEntry to{View::Person, o.id, -1};
        const int dx = std::abs(o.pos.x - h.pos.x), dy = std::abs(o.pos.y - h.pos.y);
        const int dist = dx > dy ? dx : dy;                       // Chebyshev, as the query uses
        const float nx = rx + (float)(i / perCol) * (colN + gapN), ny = y + (float)(i % perCol) * (nodeH + gapN);
        d.node(RectF(nx, ny, colN, nodeH), personLabel(*c.host, o.id) + L" \u00B7 d " + std::to_wstring(dist),
               NodeStyle::Normal, d.note.get(), &to, L"Open this person (d = Chebyshev distance in tiles)");
    }
    if (list.size() > maxShown)
        d.text(L"\u22EF " + std::to_wstring(list.size() - maxShown) + L" more", RectF(rx, y + perCol * (nodeH + gapN), rw, d.px(18)),
               d.note.get(), theme::lDim);
}

std::wstring GridView::facts(const LensContext& c, int) const {
    if (!c.personValid() || !c.host->sim().humans()[(size_t)c.nav.person].alive) return L"";
    const SpatialGrid& g = c.host->humanSystem().grid();
    int cells = 0, looked = 0;
    for (size_t k = 0; k < trace.size(); ++k) {
        if (trace[k].kind == TraceKind::Visit) ++cells;
        if (trace[k].kind == TraceKind::Compare) ++looked;
    }
    return L"SpatialGrid · " + std::to_wstring(g.cellsX()) + L"×" + std::to_wstring(g.cellsY()) + L" cells · nearby: " +
           std::to_wstring(cells) + L" cells, " + std::to_wstring(looked) + L" of " + std::to_wstring(g.count()) + L" entries · derived, not saved";
}
