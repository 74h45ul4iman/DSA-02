// Social.cpp - see Social.h. Integers only, no RNG.
#include "core/humans/Social.h"
#include <vector>
#include "core/dsa/Sorting.h"

namespace tge {
namespace social {

namespace {

int iabs(int v) { return v < 0 ? -v : v; }
int imin(int a, int b) { return a < b ? a : b; }

// Plain function for our mergeSort (no captures allowed).
bool idLess(const HumanId& a, const HumanId& b) { return a < b; }

// Memory builder: every field spelled out so a memory is easy to read in the debugger.
Memory makeMemory(EventId ev, Tick tick, HumanId other, int salience, int valence) {
    Memory m;
    m.event = ev;
    m.tick = tick;
    m.other = other;
    m.salience = salience;
    m.valence = valence;
    m.confidence = 100;               // seen with own eyes (hearsay gets less, from Day 5)
    return m;
}

// Does `w` already remember a Hoarding event about `hoarder` that is younger than `cooldown` days?
bool remembersRecentHoarding(const Human& w, HumanId hoarder, Tick now, int cooldown, const History& history) {
    for (int i = 0; i < w.memoryCount && i < MEMORY_SLOTS; ++i) {
        const Memory& m = w.memory[i];
        if (m.other != hoarder || m.event < 0 || (size_t)m.event >= history.size()) continue;
        if (now - m.tick >= cooldown) continue;
        if (history.get(m.event).type == EventType::Hoarding) return true;
    }
    return false;
}

// The newest Hoarding event about `hoarder` younger than `cooldown` days, or -1. One event per hoarder per
// cooldown window keeps the event feed readable: a second hungry neighbour joins the SAME event.
EventId recentHoardingEvent(const History& history, HumanId hoarder, Tick now, int cooldown) {
    EventId found = -1;
    for (EventId eid : history.eventsFor(hoarder)) {                 // chronological, so the last match is the newest
        const EventRecord& e = history.get(eid);
        if (e.type == EventType::Hoarding && now - e.tick < cooldown) found = eid;
    }
    return found;
}

} // namespace

int chebyshev(TileCoord a, TileCoord b) {
    const int dx = iabs(a.x - b.x), dy = iabs(a.y - b.y);
    return dx > dy ? dx : dy;
}

void neighbours(const SpatialGrid& grid, const DynArray<Human>& humans, TileCoord c, int radius,
                HumanId self, DynArray<HumanId>& out) {
    out.clear();
    std::vector<HumanId> raw;
    grid.nearby(c, radius, raw);
    for (size_t i = 0; i < raw.size(); ++i) {
        const HumanId id = raw[i];
        if (id == self || id < 0 || (size_t)id >= humans.size()) continue;
        const Human& o = humans[(size_t)id];
        if (!o.alive || chebyshev(o.pos, c) > radius) continue;   // the grid is only a speed-up, never the truth
        out.push_back(id);
    }
    mergeSort<HumanId>(out, idLess);                             // canonical order: never depends on bucket order
}

HumanId pickVictim(const DynArray<Human>& humans, const DynArray<HumanId>& near, const Human& thief,
                   const HumanTuning& T) {
    HumanId best = -1;
    int bestFood = 0, bestDist = 0;
    for (size_t i = 0; i < near.size(); ++i) {                   // ascending id: a strict ">" keeps the lower id on a tie
        const Human& v = humans[(size_t)near[i]];
        if (!v.alive || v.id == thief.id || v.inv.food < T.stealVictimMinFood) continue;
        const int dist = chebyshev(thief.pos, v.pos);
        if (dist > T.theftRadius) continue;
        if (best < 0 || v.inv.food > bestFood || (v.inv.food == bestFood && dist < bestDist)) {
            best = v.id;
            bestFood = v.inv.food;
            bestDist = dist;
        }
    }
    return best;
}

HumanId pickRecipient(const DynArray<Human>& humans, const DynArray<HumanId>& near, const Human& giver,
                      const HumanTuning& T) {
    HumanId best = -1;
    int bestHunger = 0, bestDist = 0;
    for (size_t i = 0; i < near.size(); ++i) {
        const Human& r = humans[(size_t)near[i]];
        if (!r.alive || r.id == giver.id || r.hunger < T.shareNeedMin || r.inv.food > 0) continue;
        const int dist = chebyshev(giver.pos, r.pos);
        if (dist > T.shareRadius) continue;
        if (best < 0 || r.hunger > bestHunger || (r.hunger == bestHunger && dist < bestDist)) {
            best = r.id;
            bestHunger = r.hunger;
            bestDist = dist;
        }
    }
    return best;
}

int countWatchers(const DynArray<Human>& humans, const DynArray<HumanId>& near, const Human& thief,
                  HumanId victim, const HumanTuning& T) {
    int n = 0;
    for (size_t i = 0; i < near.size(); ++i) {
        const Human& w = humans[(size_t)near[i]];
        if (!w.alive || w.id == victim || w.id == thief.id) continue;
        if (chebyshev(thief.pos, w.pos) <= T.witnessRadius) ++n;
    }
    return n;
}

TheftResult doTheft(SimContext& ctx, const SpatialGrid& grid, const memory::RecencyTable& rt,
                    const HumanTuning& T, HumanId thiefId, HumanId victimId, int wanted, EventId grudgeCause) {
    TheftResult r;
    DynArray<Human>& humans = *ctx.humans;
    if (thiefId < 0 || victimId < 0 || thiefId == victimId) return r;
    if ((size_t)thiefId >= humans.size() || (size_t)victimId >= humans.size()) return r;
    Human& thief = humans[(size_t)thiefId];
    Human& victim = humans[(size_t)victimId];
    if (!thief.alive || !victim.alive) return r;
    if (chebyshev(thief.pos, victim.pos) > T.theftRadius) return r;      // he walked away

    int amount = imin(wanted, victim.inv.food);
    amount = imin(amount, T.carryMax - thief.inv.food);                  // the pack has a limit
    if (amount <= 0) return r;                                           // somebody was faster, or the pack is full

    // the move: nothing is created, nothing is lost
    victim.inv.food -= amount;
    thief.inv.food += amount;

    // explicit causes only: the hunger episode he is in, and the event behind a grudge (if any)
    std::vector<EventId> causes;
    if (thief.hungerFlag && thief.lastHungerEvent >= 0) causes.push_back(thief.lastHungerEvent);
    if (grudgeCause >= 0 && (size_t)grudgeCause < ctx.history->size()) {
        bool dup = false;
        for (size_t i = 0; i < causes.size(); ++i) if (causes[i] == grudgeCause) dup = true;
        if (!dup) causes.push_back(grudgeCause);
    }
    r.event = ctx.history->record(EventType::Theft, ctx.tick, {thiefId, victimId}, thief.pos, amount,
                                  causes, EF_VERIFIED);
    ++ctx.metrics->thefts;
    r.done = true;
    r.amount = amount;

    // the victim remembers who did it
    memory::remember(victim, makeMemory(r.event, ctx.tick, thiefId, T.memRobbedSalience, T.memRobbedValence),
                     ctx.tick, rt, T);

    // everybody close to the thief saw it (except the victim, who has his own memory)
    DynArray<HumanId> near;
    neighbours(grid, humans, thief.pos, T.witnessRadius, thiefId, near);
    for (size_t i = 0; i < near.size(); ++i) {
        if (near[i] == victimId) continue;
        Human& w = humans[(size_t)near[i]];
        memory::remember(w, makeMemory(r.event, ctx.tick, thiefId, T.memSawTheftSalience, T.memSawTheftValence),
                         ctx.tick, rt, T);
        ++r.witnesses;
    }
    return r;
}

ShareResult doShare(SimContext& ctx, const memory::RecencyTable& rt, const HumanTuning& T,
                    HumanId giverId, HumanId receiverId, int wanted) {
    ShareResult r;
    DynArray<Human>& humans = *ctx.humans;
    if (giverId < 0 || receiverId < 0 || giverId == receiverId) return r;
    if ((size_t)giverId >= humans.size() || (size_t)receiverId >= humans.size()) return r;
    Human& giver = humans[(size_t)giverId];
    Human& receiver = humans[(size_t)receiverId];
    if (!giver.alive || !receiver.alive) return r;
    if (chebyshev(giver.pos, receiver.pos) > T.shareRadius) return r;
    if (receiver.hunger < T.shareNeedMin) return r;                      // he already ate: no pointless gift

    int amount = imin(wanted, giver.inv.food - T.shareKeep);             // the giver keeps shareKeep for himself
    amount = imin(amount, T.carryMax - receiver.inv.food);
    if (amount <= 0) return r;

    giver.inv.food -= amount;
    receiver.inv.food += amount;

    std::vector<EventId> causes;
    if (receiver.hungerFlag && receiver.lastHungerEvent >= 0) causes.push_back(receiver.lastHungerEvent);
    r.event = ctx.history->record(EV_SHARE, ctx.tick, {giverId, receiverId}, giver.pos, amount, causes, EF_VERIFIED);
    r.done = true;
    r.amount = amount;

    memory::remember(receiver, makeMemory(r.event, ctx.tick, giverId, T.memGiftSalience, T.memGiftValence),
                     ctx.tick, rt, T);
    return r;
}

int noticeHoards(SimContext& ctx, const SpatialGrid& grid, const memory::RecencyTable& rt, const HumanTuning& T) {
    DynArray<Human>& humans = *ctx.humans;
    int events = 0;
    DynArray<HumanId> near;
    for (size_t i = 0; i < humans.size(); ++i) {                         // ascending id
        const Human& hoarder = humans[i];
        if (!hoarder.alive || hoarder.inv.food <= T.hoardLimit) continue;
        neighbours(grid, humans, hoarder.pos, T.witnessRadius, hoarder.id, near);
        EventId ev = -1;
        for (size_t k = 0; k < near.size(); ++k) {
            Human& w = humans[(size_t)near[k]];
            if (w.hunger < T.hoardWitnessHunger) continue;               // only a hungry neighbour minds
            if (remembersRecentHoarding(w, hoarder.id, ctx.tick, T.hoardCooldown, *ctx.history)) continue;
            if (ev < 0) {
                ev = recentHoardingEvent(*ctx.history, hoarder.id, ctx.tick, T.hoardCooldown);   // join a recent one
                if (ev < 0) {
                    ev = ctx.history->record(EventType::Hoarding, ctx.tick, {hoarder.id}, hoarder.pos,
                                             hoarder.inv.food, {}, EF_VERIFIED);
                    ++events;
                }
            }
            memory::remember(w, makeMemory(ev, ctx.tick, hoarder.id, T.memSawHoardSalience, T.memSawHoardValence),
                             ctx.tick, rt, T);
        }
    }
    return events;
}

} // namespace social
} // namespace tge
