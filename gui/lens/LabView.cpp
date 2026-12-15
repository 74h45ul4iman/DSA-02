// LabView.cpp - Lens view "Complexity Lab": big-O measured, not claimed. When the tab opens (and again
// after the world moves on) tge::lab::run measures our own structures headless on the live population
// and map, reading only their counters. Two line charts (GDI+):
//   left : cost per search vs n people: HashTable probes, AvlTree comparisons, linear scan comparisons
//   right: tiles expanded vs path distance (50 seeded random paths, averaged in buckets of 10 tiles):
//          BFS, Dijkstra, A*
// Hover: a crosshair on the nearest x with every series' value in a tooltip. Legend + direct end labels,
// so identity never depends on colour alone. Colours: the categorical slots 1-3 of the dataviz reference
// palette (#257de0, #f47230, #00b894), in fixed order.
// Complexity: build = lab::run (well under a second); draw O(points). Who uses it: LensPane.
#include "lens/LensView.h"
#include "Theme.h"
#include <cmath>
#include <cstdio>
#include <algorithm>

using namespace Gdiplus;
using namespace tge;

namespace {

const unsigned kSeries[3] = {0xFF257DE0, 0xFFF47230, 0xFF00B894};

struct Series {
    std::wstring name;
    unsigned argb;
    std::vector<float> y;
};

std::wstring fmt1(float v) {
    wchar_t b[32];
    swprintf(b, 32, v >= 100 ? L"%.0f" : L"%.1f", v);
    return b;
}

float niceStep(float raw) {                         // 1, 2 or 5 times a power of ten
    if (raw <= 0) return 1;
    const float p = std::pow(10.0f, std::floor(std::log10(raw)));
    const float f = raw / p;
    return (f <= 1 ? 1 : f <= 2 ? 2 : f <= 5 ? 5 : 10) * p;
}

// One line chart. xs ascending; tips[i] = the tooltip header for point i.
void lineChart(LensDraw& d, const RectF& box, const std::wstring& title, const std::wstring& yCaption,
               const std::wstring& xCaption, const std::vector<float>& xs, const std::vector<Series>& series,
               const std::vector<std::wstring>& tips) {
    d.text(title, RectF(box.X, box.Y, box.Width, d.px(18)), d.bold.get(), theme::lText);
    // legend row
    float lx = box.X;
    const float ly = box.Y + d.px(20);
    for (const Series& s : series) {
        SolidBrush sw{Color(s.argb)};
        d.g.FillRectangle(&sw, RectF(lx, ly + d.px(4), d.px(10), d.px(10)));
        const float w = d.measure(s.name, d.note.get()).Width;
        d.text(s.name, RectF(lx + d.px(14), ly, w * 1.2f + d.px(10), d.px(18)), d.note.get(), theme::lText);
        lx += d.px(14) + w * 1.2f + d.px(16);
    }
    d.text(yCaption, RectF(box.X, ly + d.px(18), box.Width, d.px(16)), d.monoSmall.get(), theme::lDim);

    const RectF plot(box.X + d.px(42), ly + d.px(38), box.Width - d.px(42) - d.px(66), box.Height - (ly - box.Y) - d.px(38) - d.px(36));
    if (xs.empty() || plot.Width < 40 || plot.Height < 40) return;
    float maxY = 0;
    for (const Series& s : series) for (float v : s.y) if (v > maxY) maxY = v;
    const float step = niceStep(maxY / 5.0f);
    const float topY = std::ceil(maxY / step) * step > 0 ? std::ceil(maxY / step) * step : 1;
    const float x0 = xs.front(), x1 = xs.back() > xs.front() ? xs.back() : xs.front() + 1;
    auto X = [&](float x) { return plot.X + (x - x0) / (x1 - x0) * plot.Width; };
    auto Y = [&](float y) { return plot.Y + plot.Height - y / topY * plot.Height; };

    // grid + y ticks (recessive)
    Pen grid(Color(theme::lRule), 1.0f), base(Color(0xFFB8C7D6), 1.0f);
    for (float v = 0; v <= topY + step * 0.01f; v += step) {
        const float y = Y(v);
        d.g.DrawLine(v == 0 ? &base : &grid, PointF(plot.X, y), PointF(plot.X + plot.Width, y));
        d.text(step >= 1 ? std::to_wstring((long long)(v + 0.5f)) : fmt1(v), RectF(box.X - d.px(6), y - d.px(8), d.px(44), d.px(16)),
               d.monoSmall.get(), theme::lDim, StringAlignmentFar);
    }
    // x ticks at every data x (few points)
    for (size_t i = 0; i < xs.size(); ++i) {
        const float x = X(xs[i]);
        wchar_t b[16];
        swprintf(b, 16, L"%.0f", xs[i]);
        d.text(b, RectF(x - d.px(16), plot.Y + plot.Height + d.px(2), d.px(32), d.px(14)), d.monoSmall.get(), theme::lDim,
               StringAlignmentCenter);
    }
    d.text(xCaption, RectF(box.X, plot.Y + plot.Height + d.px(16), box.Width, d.px(16)), d.note.get(), theme::lDim,
           StringAlignmentCenter);

    // hover: nearest x inside the plot
    int hov = -1;
    if (d.mouse.X >= plot.X - d.px(8) && d.mouse.X <= plot.X + plot.Width + d.px(8) && d.mouse.Y >= plot.Y &&
        d.mouse.Y <= plot.Y + plot.Height) {
        float best = 1e9f;
        for (size_t i = 0; i < xs.size(); ++i) {
            const float dx = std::fabs(X(xs[i]) - d.mouse.X);
            if (dx < best) { best = dx; hov = (int)i; }
        }
    }
    if (hov >= 0) {
        Pen cross(Color(0xFF94A3B8), 1.0f);
        d.g.DrawLine(&cross, PointF(X(xs[(size_t)hov]), plot.Y), PointF(X(xs[(size_t)hov]), plot.Y + plot.Height));
    }

    // lines (2 px) + markers (8 px, 2 px surface ring)
    SolidBrush ring{Color(0xFFFFFFFF)};
    for (const Series& s : series) {
        Pen pen(Color(s.argb), d.px(2));
        pen.SetLineJoin(LineJoinRound);
        for (size_t i = 1; i < s.y.size(); ++i)
            d.g.DrawLine(&pen, PointF(X(xs[i - 1]), Y(s.y[i - 1])), PointF(X(xs[i]), Y(s.y[i])));
        SolidBrush dot{Color(s.argb)};
        for (size_t i = 0; i < s.y.size(); ++i) {
            const float r = (int)i == hov ? d.px(5.5f) : d.px(4);
            const PointF p(X(xs[i]), Y(s.y[i]));
            d.g.FillEllipse(&ring, RectF(p.X - r - d.px(2), p.Y - r - d.px(2), 2 * r + d.px(4), 2 * r + d.px(4)));
            d.g.FillEllipse(&dot, RectF(p.X - r, p.Y - r, 2 * r, 2 * r));
        }
    }
    // direct labels at the line ends, pushed apart so they never overlap
    std::vector<std::pair<float, size_t>> ends;
    for (size_t k = 0; k < series.size(); ++k) ends.push_back({Y(series[k].y.back()), k});
    std::sort(ends.begin(), ends.end());
    const float gapL = d.px(14);
    for (size_t k = 1; k < ends.size(); ++k)
        if (ends[k].first - ends[k - 1].first < gapL) ends[k].first = ends[k - 1].first + gapL;
    for (const auto& e : ends)
        d.text(series[e.second].name, RectF(plot.X + plot.Width + d.px(8), e.first - d.px(8), d.px(64), d.px(16)),
               d.note.get(), theme::lText);

    // tooltip
    if (hov >= 0) {
        const float tw = d.px(172), th = d.px(20) + d.px(16) * (float)series.size();
        float tx = X(xs[(size_t)hov]) + d.px(10);
        if (tx + tw > box.X + box.Width) tx = X(xs[(size_t)hov]) - d.px(10) - tw;
        const float ty = plot.Y + d.px(4);
        SolidBrush bg{Color(0xF5FFFFFF)};
        Pen border(Color(0xFFB8C7D6), 1.0f);
        d.g.FillRectangle(&bg, RectF(tx, ty, tw, th));
        d.g.DrawRectangle(&border, RectF(tx, ty, tw, th));
        d.text(tips[(size_t)hov], RectF(tx + d.px(6), ty + d.px(2), tw - d.px(12), d.px(16)), d.note.get(), theme::lDim);
        for (size_t k = 0; k < series.size(); ++k) {
            const float ry = ty + d.px(18) + d.px(16) * (float)k;
            SolidBrush sw{Color(series[k].argb)};
            d.g.FillRectangle(&sw, RectF(tx + d.px(6), ry + d.px(4), d.px(8), d.px(8)));
            d.text(series[k].name, RectF(tx + d.px(18), ry, tw * 0.55f, d.px(16)), d.note.get(), theme::lText);
            d.text(fmt1(series[k].y[(size_t)hov]), RectF(tx + tw * 0.6f, ry, tw * 0.4f - d.px(6), d.px(16)), d.monoSmall.get(),
                   theme::lText, StringAlignmentFar);
        }
    }
}

} // namespace

void LabView::build(const LensContext& c) {
    trace.clear();
    built_ = false;
    if (!c.host || !c.host->ready()) return;
    res_ = lab::run(c.host->sim().humans(), c.host->sim().world(), c.host->sim().seed());
    built_ = true;
}

void LabView::draw(LensDraw& d, const RectF& area, const LensContext&, int) {
    if (!built_ || res_.lookups.empty()) {
        d.emptyState(area, L"Fewer than 10 people have names yet: nothing to measure.");
        return;
    }
    const float gap = d.px(20), colW = (area.Width - gap) / 2, h = area.Height - d.px(22);

    // left: cost per search vs n
    std::vector<float> xs;
    std::vector<std::wstring> tips;
    std::vector<Series> s(3);
    s[0] = {L"Hash table", kSeries[0], {}};
    s[1] = {L"AVL tree", kSeries[1], {}};
    s[2] = {L"Linear scan", kSeries[2], {}};
    for (size_t i = 0; i < res_.lookups.size(); ++i) {
        const lab::LookupRow& r = res_.lookups[i];
        const float n = (float)r.n;
        xs.push_back(n);
        s[0].y.push_back((float)r.hashProbes / n);
        s[1].y.push_back((float)r.avlCompares / n);
        s[2].y.push_back((float)r.scanCompares / n);
        tips.push_back(L"n = " + std::to_wstring(r.n) + L" · AVL height " + std::to_wstring(r.avlHeight));
    }
    lineChart(d, RectF(area.X, area.Y, colW, h), L"Cost per search vs n", L"steps per search (avg of n searches)",
              L"n people (name-hash keys)", xs, s, tips);

    // right: tiles expanded vs distance, averaged in buckets of 10 tiles
    std::vector<float> px;
    std::vector<std::wstring> ptips;
    std::vector<Series> p(3);
    p[0] = {L"BFS", kSeries[0], {}};
    p[1] = {L"Dijkstra", kSeries[1], {}};
    p[2] = {L"A*", kSeries[2], {}};
    size_t i = 0;
    while (i < res_.paths.size()) {
        const int bucket = res_.paths[i].distance / 10;
        long long sb = 0, sd = 0, sa = 0;
        int k = 0;
        for (; i < res_.paths.size() && res_.paths[i].distance / 10 == bucket; ++i, ++k) {
            sb += res_.paths[i].bfs;
            sd += res_.paths[i].dijkstra;
            sa += res_.paths[i].astar;
        }
        px.push_back((float)(bucket * 10 + 5));
        p[0].y.push_back((float)sb / k);
        p[1].y.push_back((float)sd / k);
        p[2].y.push_back((float)sa / k);
        ptips.push_back(L"distance " + std::to_wstring(bucket * 10) + L"–" + std::to_wstring(bucket * 10 + 9) + L" · " +
                        std::to_wstring(k) + (k == 1 ? L" path" : L" paths"));
    }
    lineChart(d, RectF(area.X + colW + gap, area.Y, colW, h), L"Tiles expanded vs distance", L"tiles expanded (avg per path)",
              L"Manhattan distance, buckets of 10", px, p, ptips);

    const lab::LookupRow& last = res_.lookups[res_.lookups.size() - 1];
    const float n = (float)last.n;
    d.text(L"Measured when this tab opened, from our own counters. At n = " + std::to_wstring(last.n) + L": hash " +
               fmt1((float)last.hashProbes / n) + L" · AVL " + fmt1((float)last.avlCompares / n) + L" · scan " +
               fmt1((float)last.scanCompares / n) + L" steps per search.",
           RectF(area.X, area.Y + area.Height - d.px(18), area.Width, d.px(18)), d.note.get(), theme::lDim);
}

std::wstring LabView::facts(const LensContext&, int) const {
    if (!built_) return L"";
    return L"lab::run on open · n 10.." + std::to_wstring(res_.lookups.empty() ? 0 : res_.lookups[res_.lookups.size() - 1].n) +
           L" · " + std::to_wstring(res_.paths.size()) + L" of " + std::to_wstring(res_.pathPairsTried) +
           L" random paths · counters: DsaStats, PathResult";
}
