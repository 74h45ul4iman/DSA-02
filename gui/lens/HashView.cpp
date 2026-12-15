// HashView.cpp - Lens view 5 "Hash": find a person by name in NameIndex (our HashTable<HumanId>,
// separate chaining). Shows the formula hash(name) & (m-1) = bucket, a window of real buckets with
// their real chains (entry slot, name, id), and replays the traced lookup (data/pseudocode/hash_get.txt):
// hash -> bucket -> walk the chain comparing keys -> hit or miss. Entries are clickable -> Person.
// Complexity: O(1) average lookup; drawing O(window * chain). Who uses it: LensPane.
#include "lens/LensView.h"
#include "Theme.h"

using namespace Gdiplus;
using namespace tge;

void HashView::build(const LensContext& c) {
    trace.clear();
    found_ = -1;
    key_ = query_;
    if (key_.empty() && c.personValid()) key_ = widen(c.host->sim().humans()[(size_t)c.nav.person].name);
    if (key_.empty() || !c.host || !c.host->ready()) return;
    found_ = c.host->names().find(c.host->sim().humans(), narrow(key_), &trace);
}

void HashView::draw(LensDraw& d, const RectF& area, const LensContext& c, int step) {
    if (key_.empty()) {
        d.emptyState(area, L"Type a name in the Find box (press F), or click a person.");
        return;
    }
    const SimHost& host = *c.host;
    const HashTable<HumanId>& t = host.names().table();
    const DynArray<Human>& hs = host.sim().humans();
    const int32_t key = NameIndex::keyOf(narrow(key_));
    const size_t m = t.bucketCount();
    const size_t target = t.bucketIndex(key);
    const bool resting = (size_t)step >= trace.size();

    // Replay: which bucket is lit, which entry is current, which entries were compared.
    bool bucketLit = resting;
    int32_t current = -1;
    DynArray<int32_t> compared;
    for (int k = 0; k < step && (size_t)k < trace.size(); ++k) {
        const TraceStep& s = trace[(size_t)k];
        if (s.kind == TraceKind::Probe && s.line == 2) bucketLit = true;
        if (s.kind == TraceKind::Compare) { current = s.a; compared.push_back(s.a); }
        if (s.kind == TraceKind::Hit) current = s.a;
    }
    if (resting) current = -1;

    wchar_t hx[16];
    swprintf_s(hx, L"0x%08X", (unsigned)HashTable<HumanId>::hashOf(key));
    d.text(L"hash(\"" + key_ + L"\") = " + hx + L"   &   (m − 1 = " + std::to_wstring(m - 1) + L")   =   bucket " +
               std::to_wstring(target),
           RectF(area.X, area.Y, area.Width, d.px(24)), d.mono.get(), theme::lText);
    d.text(L"key = FNV-1a 32-bit of the name; then the table mixes it again (hashOf)",
           RectF(area.X, area.Y + d.px(22), area.Width, d.px(18)), d.note.get(), theme::lDim);

    // A window of 7 real buckets around the target.
    const float rowH = d.px(28), gap = d.px(6);
    int window = (int)((area.Height - d.px(52) - d.px(24)) / (rowH + gap));
    if (window > 7) window = 7;
    if (window % 2 == 0) --window;
    if (window < 1) window = 1;
    long first = (long)target - window / 2;
    if (first < 0) first = 0;
    if (first + window > (long)m) first = (long)m - window;
    if (first < 0) first = 0;
    const float cellW = d.px(56), entryW = d.px(140), arrowW = d.px(22);
    float y = area.Y + d.px(52);
    for (long b = first; b < first + window && b < (long)m; ++b) {
        const bool isTarget = (size_t)b == target;
        const RectF bc(area.X, y, cellW, rowH);
        d.node(bc, L"[" + std::to_wstring(b) + L"]", isTarget && bucketLit ? NodeStyle::Current : NodeStyle::Normal,
               d.monoSmall.get());
        float x = bc.X + cellW + arrowW;
        if (t.bucketHead((size_t)b) == -1) {
            d.arrow(PointF(bc.X + cellW + d.px(2), y + rowH / 2), PointF(x - d.px(2), y + rowH / 2));
            d.nullBox(RectF(x, y + d.px(3), d.px(44), rowH - d.px(6)));
        }
        // The real chain, in next order. If the entry in focus (being compared, or the hit) would fall off
        // the right edge, the middle of the chain is folded into one "⋯ k" marker so the focus stays visible.
        std::vector<int32_t> chain;
        for (int32_t j = t.bucketHead((size_t)b); j != -1; j = t.entryAt((size_t)j).next) chain.push_back(j);
        const int cap = (int)((area.X + area.Width - x + arrowW) / (entryW + arrowW));
        int focus = -1;
        for (size_t k = 0; k < chain.size(); ++k)
            if (chain[k] == current || (resting && isTarget && t.entryAt((size_t)chain[k]).value == found_)) focus = (int)k;
        int foldFrom = -1, foldTo = -1;                  // chain[foldFrom .. foldTo) is folded
        if (isTarget && focus >= cap && cap >= 3) { foldFrom = cap - 2; foldTo = focus; }
        for (size_t k = 0; k < chain.size(); ++k) {
            const int32_t i = chain[k];
            if ((int)k == foldFrom) {
                d.arrow(PointF(x - arrowW + d.px(2), y + rowH / 2), PointF(x - d.px(2), y + rowH / 2));
                d.text(L"⋯ " + std::to_wstring(foldTo - foldFrom) + L" skipped", RectF(x, y, entryW, rowH),
                       d.note.get(), theme::lDim, StringAlignmentCenter);
                x += entryW + arrowW;
                k = (size_t)foldTo - 1;
                continue;
            }
            if (x + entryW > area.X + area.Width) {
                d.text(L"… " + std::to_wstring(chain.size() - k) + L" more", RectF(x - arrowW + d.px(4), y, d.px(80), rowH),
                       d.note.get(), theme::lDim);
                break;
            }
            const auto& e = t.entryAt((size_t)i);
            d.arrow(PointF(x - arrowW + d.px(2), y + rowH / 2), PointF(x - d.px(2), y + rowH / 2));
            NodeStyle s = NodeStyle::Normal;
            bool wasCompared = false;
            for (size_t q = 0; q < compared.size(); ++q) if (compared[q] == i) wasCompared = true;
            if (i == current) s = NodeStyle::Current;
            else if (!resting && wasCompared) s = NodeStyle::Visited;
            else if (resting && e.value == found_ && isTarget) s = NodeStyle::Current;
            const HumanId id = e.value;
            const std::wstring who = (id >= 0 && (size_t)id < hs.size()) ? personLabel(host, id) : L"?";
            NavEntry to{View::Person, id, -1};
            // The entry slot equals the person id when names were added in id order; show it only if it differs.
            const std::wstring label = i == id ? who : who + L" · slot " + std::to_wstring(i);
            d.node(RectF(x, y, entryW, rowH), label, s, d.note.get(), &to,
                   L"entry slot " + std::to_wstring(i) + L" · next " + std::to_wstring(e.next) + L" · click: Person");
            x += entryW + arrowW;
            if (e.next == -1) {
                d.arrow(PointF(x - arrowW + d.px(2), y + rowH / 2), PointF(x - d.px(2), y + rowH / 2));
                if (x + d.px(44) <= area.X + area.Width) d.nullBox(RectF(x, y + d.px(3), d.px(44), rowH - d.px(6)));
            }
        }
        y += rowH + gap;
    }
    const std::wstring verdict = !resting ? L"" :
        found_ >= 0 ? L"hit: " + personLabel(host, found_) : L"miss: no one is called \"" + key_ + L"\"";
    d.text(verdict, RectF(area.X, y, area.Width, d.px(22)), d.bold.get(), theme::lText);
}

std::wstring HashView::facts(const LensContext& c, int) const {
    if (!c.host || !c.host->ready()) return L"";
    const HashTable<HumanId>& t = c.host->names().table();
    wchar_t load[16];
    swprintf_s(load, L"%.2f", (double)t.size() / (double)t.bucketCount());
    return L"HashTable<HumanId> · chaining · m " + std::to_wstring(t.bucketCount()) + L" · n " +
           std::to_wstring(t.size()) + L" · load " + load + L" · resizes " + std::to_wstring(t.resizeCount()) +
           L" · get O(1) avg";
}
