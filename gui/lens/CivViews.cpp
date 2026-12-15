// CivViews.cpp - see CivViews.h.
#include "lens/CivViews.h"
#include "Theme.h"
#include <string>

using namespace tge;
using namespace Gdiplus;

namespace {
const wchar_t* TECH_NAMES[5] = {L"Agriculture", L"Masonry", L"Writing", L"Bronze", L"Law"};
const int TECH_BITS[5] = {Agriculture, Masonry, Writing, Bronze, Law};
std::wstring techList(int tech) {
    std::wstring s;
    for (int t = 0; t < 5; ++t)
        if (tech & TECH_BITS[t]) { if (!s.empty()) s += L", "; s += TECH_NAMES[t]; }
    return s.empty() ? L"none yet" : s;
}
const wchar_t* opName(uint8_t k) {
    switch (k) {
        case 0: return L"unite"; case 1: return L"find"; case 2: return L"coronation";
        case 3: return L"discovery"; case 4: return L"declare war"; case 5: return L"battle";
        case 6: return L"conquest"; default: return L"peace";
    }
}
} // namespace

bool EmpiresView::applies(const LensContext& c) const { return c.host && c.host->ready() && c.host->politicsEnabled(); }
bool WarsView::applies(const LensContext& c) const {
    return c.host && c.host->ready() && c.host->politicsEnabled() && c.host->sim().politics().wars.size() > 0;
}

void EmpiresView::build(const LensContext& c) {
    trace.clear();
    if (!applies(c)) return;
    const Politics& p = c.host->sim().politics();
    for (size_t i = 0; i < p.ops.size(); ++i) {
        const PolOp& o = p.ops.at(i);
        trace.add(o.kind == 0 ? TraceKind::Swap : (o.kind == 3 ? TraceKind::Hit : TraceKind::Visit),
                  o.kind == 0 ? 6 : (o.kind == 2 ? 3 : (o.kind == 3 ? 5 : 1)), o.a, o.b, o.c);
    }
}

void EmpiresView::draw(LensDraw& d, const RectF& area, const LensContext& c, int step) {
    if (!applies(c)) { d.emptyState(area, L"The civilization layer is off in this world (--legacy)."); return; }
    const Politics& p = c.host->sim().politics();
    const int F = (int)p.factions.size();
    const float cw = (area.Width - 3 * 12) / (F > 0 ? F : 1);
    for (int f = 0; f < F; ++f) {
        const Faction& fa = p.factions[(size_t)f];
        const RectF r(area.X + f * (cw + 12), area.Y, cw, 108);
        std::wstring txt = widen(fa.name) + L"\nking " + personLabel(*c.host, fa.king) +
                           L"\npop " + std::to_wstring(p.population(c.host->sim().humans(), f)) +
                           L" · land " + std::to_wstring(p.territory(f)) +
                           L"\ntreasury " + std::to_wstring(fa.treasury) +
                           L"\n" + techList(fa.tech);
        d.node(r, txt, fa.alive ? NodeStyle::Normal : NodeStyle::Empty, d.body.get());
        d.bar(RectF(r.X + 6, r.Y + r.Height - 12, r.Width - 12, 6),
              fa.research % 100);
    }
    // the REAL union-find arrays over the first 32 owned tiles (parent / rank), live
    const float y = area.Y + 124;
    d.text(L"UnionFind over owned tiles (parent / rank), live:", RectF(area.X, y, area.Width, 18), d.note.get(), theme::lText);
    int shown = 0;
    for (int i = 0; i < p.regions.size() && shown < 32; ++i) {
        if (!p.owner[(size_t)i]) continue;
        const RectF r(area.X + shown * 19, y + 22, 17, 30);
        d.node(r, std::to_wstring(p.regions.parent(i)) + L"\n" + std::to_wstring(p.regions.rank(i)),
               NodeStyle::Visited, d.monoSmall.get());
        ++shown;
    }
    // current op from the replay
    if (step > 0 && (size_t)step <= trace.size()) {
        const TraceStep& s = trace[(size_t)step - 1];
        const PolOp& o = p.ops.at((size_t)step - 1);
        d.text(std::wstring(L"step ") + std::to_wstring(step) + L": " + opName(o.kind) +
               L"  a=" + std::to_wstring(o.a) + L" b=" + std::to_wstring(o.b) +
               L"  (day " + std::to_wstring(o.tick) + L")",
               RectF(area.X, y + 60, area.Width, 18), d.mono.get(), theme::lCurrent);
    }
}

std::wstring EmpiresView::facts(const LensContext& c, int step) const {
    (void)step;
    if (!applies(c)) return L"civilization off";
    const Politics& p = c.host->sim().politics();
    return L"UnionFind · " + std::to_wstring(p.regions.sets()) + L" regions · " +
           std::to_wstring(p.regions.unions) + L" unions · " + std::to_wstring(p.regions.compressions) +
           L" compressions · O(alpha(n)) · kingdoms " + std::to_wstring(p.factions.size()) +
           L" · techs " + std::to_wstring(p.techs());
}

void WarsView::build(const LensContext& c) {
    trace.clear();
    if (!applies(c)) return;
    const Politics& p = c.host->sim().politics();
    for (size_t i = 0; i < p.ops.size(); ++i) {
        const PolOp& o = p.ops.at(i);
        if (o.kind >= 4) trace.add(o.kind == 5 ? TraceKind::Compare : TraceKind::Visit, o.kind == 5 ? 5 : (o.kind == 6 ? 6 : 7), o.a, o.b, o.c);
    }
}

void WarsView::draw(LensDraw& d, const RectF& area, const LensContext& c, int step) {
    if (!applies(c)) { d.emptyState(area, L"No wars yet in this world."); return; }
    const Politics& p = c.host->sim().politics();
    float y = area.Y;
    for (size_t i = 0; i < p.wars.size() && i < 4; ++i) {
        const War& w = p.wars[i];
        const RectF r(area.X, y, area.Width, 56);
        std::wstring txt = widen(p.factions[(size_t)w.a].name) + L" vs " + widen(p.factions[(size_t)w.b].name) +
                           (w.active ? L"  (active)" : L"  (ended)") +
                           L"\nfront (" + std::to_wstring(w.front.x) + L"," + std::to_wstring(w.front.y) +
                           L") · day " + std::to_wstring(w.start) +
                           L" · strength " + std::to_wstring(w.lastA) + L" : " + std::to_wstring(w.lastB);
        d.node(r, txt, w.active ? NodeStyle::Current : NodeStyle::Visited, d.body.get());
        y += 64;
    }
    if (step > 0 && (size_t)step <= trace.size()) {
        const PolOp& o = p.ops.at((size_t)step - 1);
        d.text(std::wstring(L"step ") + std::to_wstring(step) + L": " + opName(o.kind) +
               L"  " + std::to_wstring(o.a) + L" vs " + std::to_wstring(o.b) +
               L"  margin " + std::to_wstring(o.c),
               RectF(area.X, y + 4, area.Width, 18), d.mono.get(), theme::lCurrent);
    }
}

std::wstring WarsView::facts(const LensContext& c, int step) const {
    (void)step;
    if (!applies(c)) return L"no wars";
    const Politics& p = c.host->sim().politics();
    return L"wars " + std::to_wstring(p.wars.size()) + L" · active " + std::to_wstring(p.activeWars()) +
           L" · front = first contested tile · strength = pop*10 + Bronze + rng(0..30)";
}
