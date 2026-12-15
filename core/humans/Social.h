// Social.h - the "who" and the "what happens" of Steal, Share and Hoarding witnesses.
// Purpose: everything that involves ANOTHER human lives here, so HumanSystem stays readable:
//   - neighbours()      : living humans near a tile (uses the SpatialGrid), sorted by id
//   - pickVictim() / pickRecipient() : the best target among the neighbours, with explicit tie-breaks
//   - doTheft()         : moves food victim -> thief, records the Theft event WITH its causes, makes memories
//                         for the victim and for every witness
//   - doShare()         : moves food giver -> receiver, records the gift, makes the receiver remember it
//   - noticeHoards()    : a big pack seen by a hungry neighbour becomes a Hoarding event + a bad memory
// Real consequences only: items MOVE, nothing is created or destroyed (conservation is tested).
// Explicit causes only: a theft cites the thief's Hunger event (if he is in a hunger episode) and, for a
//   revenge theft, the event behind his grudge. Never inferred from timing.
// Determinism: integers, no RNG. Candidate lists are sorted by id; every choice has a full tie-break
//   (most food, then nearer, then lower id), so the result never depends on grid bucket order.
// Complexity: neighbours O(cells in radius + k log k); doTheft O(witnesses * 24); noticeHoards O(humans * k).
// Who uses it: HumanSystem (decide + resolve phases), tests.
#pragma once
#include "core/common/Tuning.h"
#include "core/dsa/DynArray.h"
#include "core/history/EventType.h"
#include "core/humans/Human.h"
#include "core/humans/Memory.h"
#include "core/sim/SimContext.h"
#include "core/world/World.h"

namespace tge {
namespace social {

// A gift is recorded as EventType::Trade for now: P1 has not added EventType::Share yet (asked on Day 3).
// When it exists, change THIS ONE LINE to EventType::Share (and add the narrator lines).
constexpr EventType EV_SHARE = EventType::Trade;

int chebyshev(TileCoord a, TileCoord b);

// All LIVING humans within `radius` tiles (Chebyshev) of `c`, except `self`, sorted by ascending id.
void neighbours(const SpatialGrid& grid, const DynArray<Human>& humans, TileCoord c, int radius,
                HumanId self, DynArray<HumanId>& out);

// Best victim for `thief` among `near`: alive, within theftRadius, carrying at least stealVictimMinFood.
// Most food first, then nearer, then lower id. Returns -1 if there is none.
HumanId pickVictim(const DynArray<Human>& humans, const DynArray<HumanId>& near, const Human& thief,
                   const HumanTuning& T);

// Best receiver for `giver` among `near`: alive, within shareRadius, hunger >= shareNeedMin, carrying NO food.
// Hungriest first, then nearer, then lower id. Returns -1 if there is none.
HumanId pickRecipient(const DynArray<Human>& humans, const DynArray<HumanId>& near, const Human& giver,
                      const HumanTuning& T);

// How many of `near` are within witnessRadius of `thief` (the victim does not count).
int countWatchers(const DynArray<Human>& humans, const DynArray<HumanId>& near, const Human& thief,
                  HumanId victim, const HumanTuning& T);

struct TheftResult {
    bool done = false;
    int amount = 0;
    EventId event = -1;
    int witnesses = 0;
};
// Re-checks everything (both alive, still within theftRadius, victim still has food, thief has room) and then
// takes up to `wanted` food. grudgeCause = the event behind the thief's grudge against the victim (-1 = none).
TheftResult doTheft(SimContext& ctx, const SpatialGrid& grid, const memory::RecencyTable& rt,
                    const HumanTuning& T, HumanId thiefId, HumanId victimId, int wanted, EventId grudgeCause);

struct ShareResult {
    bool done = false;
    int amount = 0;
    EventId event = -1;
};
ShareResult doShare(SimContext& ctx, const memory::RecencyTable& rt, const HumanTuning& T,
                    HumanId giverId, HumanId receiverId, int wanted);

// For every human carrying more than hoardLimit food: each hungry neighbour (hunger >= hoardWitnessHunger,
// within witnessRadius) who does not already remember a recent Hoarding event about him forms a bad memory.
// One Hoarding event per hoarder per hoardCooldown window: later witnesses join the same event.
// Returns how many Hoarding events were recorded.
int noticeHoards(SimContext& ctx, const SpatialGrid& grid, const memory::RecencyTable& rt, const HumanTuning& T);

} // namespace social
} // namespace tge
