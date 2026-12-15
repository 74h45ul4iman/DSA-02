// SortView.cpp - Lens view "Sorting": a race between our merge sort and our heap sort (core/dsa/Sorting.h)
// on the same real input: every living person's wealth, in id order, read when the view opens.
// The comparator compares wealth ONLY, so the stability difference is real: merge sort keeps people with
// equal wealth in id order, heap sort may not (counted at the end). Both sorts run traced on copies;
// Play replays both traces one step per frame side by side, from positions only (merge: Visit snapshot +
// Write k <- from; heap: Swap a, b). Pseudocode: data/pseudocode/sortrace.txt (1-5 merge, 6-10 heap).
// Complexity: build O(n log n); draw O(step + n). Who uses it: LensPane.
#include "lens/LensView.h"
#include "Theme.h"
#include "core/dsa/Sorting.h"

using namespace Gdiplus;
using namespace tge;

namespace {
bool lessWealth(const SortView::Item& a, const SortView::Item& b) { return a.wealth < b.wealth; }

// Out-of-order pairs among equal wealth (adjacent pairs where the higher id comes first).
int unstablePairs(const std::vector<SortView::Item>& v) {
    int n = 0;
    for (size_t i = 1; i < v.size(); ++i)
        if (v[i - 1].wealth == v[i].wealth && v[i - 1].id > v[i].id) ++n;
    return n;
}
} // namespace

void SortView::build(const LensContext& c) {
    trace.clear();
    tHeap_.clear();
    init_.clear();
    if (!c.host || !c.host->ready()) return;
    const DynArray<Human>& hs = c.host->sim().humans();
    DynArray<Item> m, h;
    for (size_t i = 0; i < hs.size(); ++i)
        if (hs[i].alive) {
            const Item it{hs[i].wealth, hs[i].id};
            init_.push_back(it);
            m.push_back(it);
            h.push_back(it);
        }
    statsMerge_ = DsaStats();
    statsHeap_ = DsaStats();
    mergeSort<Item>(m, lessWealth, &statsMerge_, &trace);
    heapSort<Item>(h, lessWealth, &statsHeap_, &tHeap_);
    doneMerge_.assign(init_.size(), Item{});
    doneHeap_.assign(init_.size(), Item{});
    for (size_t i = 0; i < m.size(); ++i) { doneMerge_[i] = m[i]; doneHeap_[i] = h[i]; }
}

size_t SortView::stepCount() const { return trace.size() > tHeap_.size() ? trace.size() : tHeap_.size(); }

int SortView::lineAt(int step) const {
    if (step <= 0) return 0;
    if ((size_t)step <= trace.size()) return trace[(size_t)step - 1].line;              // merge sort still running
    const size_t k = (size_t)step < tHeap_.size() ? (size_t)step : tHeap_.size();
    return k ? tHeap_[k - 1].line + 5 : 0;                                              // then heap sort: lines 6-10
}

void SortView::draw(LensDraw& d, const RectF& area, const LensContext& c, int step) {
    if (init_.size() < 2) { d.emptyState(area, L"Fewer than two people are alive: nothing to sort."); return; }
    (void)c;
    const size_t n = init_.size();
    int maxW = 1;
    for (size_t i = 0; i < n; ++i) if (init_[i].wealth > maxW) maxW = init_[i].wealth;

    d.text(L"Same input for both: the wealth of all " + std::to_wstring(n) +
               L" living people, in id order. Compare = wealth only (equal wealth is a tie).",
           RectF(area.X, area.Y, area.Width, d.px(18)), d.note.get(), theme::lDim);
    const float gap = d.px(16), colW = (area.Width - gap) / 2;
    const float barsTop = area.Y + d.px(48), barsH = area.Height - d.px(48) - d.px(78);

    for (int side = 0; side < 2; ++side) {
        const bool merge = side == 0;
        const TraceSink& t = merge ? trace : tHeap_;
        const size_t upto = (size_t)step < t.size() ? (size_t)step : t.size();
        const bool finished = upto >= t.size();
        // replay positions on a copy of the input
        std::vector<Item> cur = init_;
        std::vector<Item> snap;
        int lo = 0, mid = 0, hi = 0, cmpA = -1, cmpB = -1, hotA = -1, hotB = -1, heapEnd = (int)n;
        long long compares = 0, moves = 0;
        for (size_t k = 0; k < upto; ++k) {
            const TraceStep& s = t[k];
            const bool last = k + 1 == upto;
            if (s.kind == TraceKind::Visit) {
                if (merge) { lo = s.a; mid = s.b; hi = s.c; snap.assign(cur.begin() + s.a, cur.begin() + s.c); }
                else heapEnd = s.a;
            } else if (s.kind == TraceKind::Compare) {
                ++compares;
                if (last) { cmpA = s.a; cmpB = s.b; }
            } else if (s.kind == TraceKind::Write) {
                cur[(size_t)s.a] = snap[(size_t)(s.b - lo)];
                ++moves;
                if (last) hotA = s.a;
            } else if (s.kind == TraceKind::Swap) {
                std::swap(cur[(size_t)s.a], cur[(size_t)s.b]);
                ++moves;
                if (last) { hotA = s.a; hotB = s.b; }
            }
        }
        if (finished) { cmpA = cmpB = hotA = hotB = -1; heapEnd = 0; }
        const float x0 = area.X + side * (colW + gap);
        d.text(merge ? L"Merge sort · stable · O(n) extra memory" : L"Heap sort · in place · not stable",
               RectF(x0, area.Y + d.px(22), colW, d.px(20)), d.bold.get(), theme::lText);

        const float bw = colW / (float)n;
        SolidBrush range{Color(theme::lRule)};
        if (!finished && merge && hi > lo) d.g.FillRectangle(&range, RectF(x0 + lo * bw, barsTop, (hi - lo) * bw, barsH));
        if (!finished && !merge) d.g.FillRectangle(&range, RectF(x0, barsTop, heapEnd * bw, barsH));
        SolidBrush normal{Color(0xFF94A3B8)}, placed{Color(0xFF475569)}, cmp{Color(theme::lPointer)}, hot{Color(theme::lCurrent)};
        for (size_t i = 0; i < n; ++i) {
            const float hgt = 2.0f + (barsH - 2.0f) * (float)cur[i].wealth / (float)maxW;
            Brush* b = &normal;
            if (!merge && (int)i >= heapEnd) b = &placed;                   // heap sort: final places at the end
            if (finished) b = &placed;
            if ((int)i == cmpA || (int)i == cmpB) b = &cmp;
            if ((int)i == hotA || (int)i == hotB) b = &hot;
            const float w = bw > 2.0f ? bw - 1.0f : bw;
            d.g.FillRectangle(b, RectF(x0 + i * bw, barsTop + barsH - hgt, w, hgt));
        }
        // numbers under the bars
        float y = barsTop + barsH + d.px(6);
        auto row = [&](const std::wstring& k, const std::wstring& v) {
            d.text(k, RectF(x0, y, colW * 0.55f, d.px(17)), d.note.get(), theme::lDim);
            d.text(v, RectF(x0 + colW * 0.55f, y, colW * 0.45f, d.px(17)), d.monoSmall.get(), theme::lText);
            y += d.px(17);
        };
        row(L"comparisons", std::to_wstring(compares) + (finished ? L"" : L" …"));
        row(merge ? L"moves (writes)" : L"swaps", std::to_wstring(moves) + (finished ? L"" : L" …"));
        std::wstring state;
        if (finished) {
            const int bad = unstablePairs(merge ? doneMerge_ : doneHeap_);
            state = L"done in " + std::to_wstring(t.size()) + L" steps · " +
                    (bad == 0 ? std::wstring(L"ties kept in id order") : std::to_wstring(bad) + L" tie pairs out of id order");
        } else if (merge) {
            state = L"merging [" + std::to_wstring(lo) + L", " + std::to_wstring(mid) + L") + [" + std::to_wstring(mid) + L", " +
                    std::to_wstring(hi) + L")";
        } else {
            state = upto == 0 || heapEnd == (int)n ? L"building the max-heap" : L"heap is a[0.." + std::to_wstring(heapEnd) + L"), the rest is placed";
        }
        d.text(state, RectF(x0, y, colW, d.px(17)), d.note.get(), finished ? theme::lText : theme::lDim);
    }
}

std::wstring SortView::facts(const LensContext&, int) const {
    if (init_.size() < 2) return L"";
    return L"mergeSort / heapSort on DynArray<Item> · n " + std::to_wstring(init_.size()) + L" · comparisons " +
           std::to_wstring(statsMerge_.comparisons) + L" vs " + std::to_wstring(statsHeap_.comparisons) + L" · both O(n log n)";
}
