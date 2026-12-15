// HumanSystem.cpp - see HumanSystem.h. Read it top to bottom: helpers, then the phases in tick order.
#include "core/humans/HumanSystem.h"
#include "core/humans/Memory.h"
#include "core/humans/Social.h"
#include "core/humans/Utility.h"
#include "core/sim/SimContext.h"
#include "core/dsa/Sorting.h"
#include "core/navigation/Navigation.h"
#include <vector>

namespace tge {

namespace humansys {

uint64_t intentKey(Tick tick, HumanId id) {
    uint64_t z = (uint64_t)tick * 0x9e3779b97f4a7c15ULL + (uint64_t)(uint32_t)id;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

bool intentLess(const Intent& a, const Intent& b) {
    return a.key != b.key ? a.key < b.key : a.id < b.id;
}

} // namespace humansys

namespace {

using humansys::Intent;
using humansys::IntentKind;
using utility::Consideration;
using utility::Curve;

// ---------------------------------------------------------------- small helpers

int imax(int a, int b) { return a > b ? a : b; }
int imin(int a, int b) { return a < b ? a : b; }
int clamp100(int v) { return v < 0 ? 0 : (v > 100 ? 100 : v); }

int chebyshev(TileCoord a, TileCoord b) { return social::chebyshev(a, b); }

bool inBounds(const World& w, int x, int y) {
    return x >= 0 && y >= 0 && x < w.width() && y < w.height();
}

bool isWaterTerrain(Terrain t) {
    return t == Terrain::Lake || t == Terrain::Ocean || t == Terrain::DeepOcean;
}

// Water on this tile or on one of its 8 neighbours: a human standing here can drink.
bool waterNextTo(const World& w, TileCoord c) {
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
            int x = c.x + dx, y = c.y + dy;
            if (inBounds(w, x, y) && isWaterTerrain(w.tile({(int16_t)x, (int16_t)y}).terrain)) return true;
        }
    return false;
}

// A "spot" is a tile a human can stand on (World::passable) and use:
//   Food  : the tile still holds food
//   Water : water is within one step
enum class Spot { Food, Water };

bool spotOk(const World& w, TileCoord c, Spot kind) {
    if (!inBounds(w, c.x, c.y) || !w.passable(c)) return false;
    if (kind == Spot::Food) return w.tile(c).stock[(int)Resource::Food] > 0;
    return waterNextTo(w, c);
}

// Nearest spot in WALKING steps: humans move to the 4 neighbours, so distance is Manhattan.
// Scans diamonds outward (distance 0, 1, 2, ...), each diamond row by row (top first), left end
// before right end. The first match wins, so the answer is deterministic. Only tiles within
// `radius` on both axes are looked at (the same square as before). dist = steps (diamond number).
bool findSpot(const World& w, TileCoord from, int radius, Spot kind, TileCoord& out, int& dist) {
    for (int r = 0; r <= 2 * radius; ++r) {
        for (int dy = -r; dy <= r; ++dy) {
            if (dy < -radius || dy > radius) continue;
            const int ax = r - (dy < 0 ? -dy : dy);
            if (ax > radius) continue;
            for (int side = 0; side < (ax == 0 ? 1 : 2); ++side) {
                const int dx = side == 0 ? -ax : ax;
                TileCoord c{(int16_t)(from.x + dx), (int16_t)(from.y + dy)};
                if (spotOk(w, c, kind)) { out = c; dist = r; return true; }
            }
        }
    }
    return false;
}

// Fallback only: one 4-neighbour step toward `to`, the axis with the bigger gap first.
// Returns false when both are blocked.
bool greedyStep(const World& w, TileCoord from, TileCoord to, TileCoord& next) {
    int dx = to.x - from.x, dy = to.y - from.y;
    int sx = dx > 0 ? 1 : (dx < 0 ? -1 : 0);
    int sy = dy > 0 ? 1 : (dy < 0 ? -1 : 0);
    int adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
    TileCoord viaX{(int16_t)(from.x + sx), from.y};
    TileCoord viaY{from.x, (int16_t)(from.y + sy)};
    const bool xFirst = adx >= ady;
    for (int pass = 0; pass < 2; ++pass) {
        const bool tryX = (pass == 0) == xFirst;
        if (tryX) { if (sx != 0 && w.passable(viaX)) { next = viaX; return true; } }
        else      { if (sy != 0 && w.passable(viaY)) { next = viaY; return true; } }
    }
    return false;
}

// The next tile on the A* path to `to` (World::findPath, core/navigation). The path is recomputed
// every tick from the stored target tile (decision D6: only the target is stored), so it always
// reflects today's world. No path (e.g. the target is on another island) -> the greedy step.
bool stepToward(const World& w, TileCoord from, TileCoord to, TileCoord& next) {
    std::vector<TileCoord> path = w.findPath(from, to);
    if (!path.empty()) { next = path[0]; return true; }
    return greedyStep(w, from, to, next);
}

// Has the current action reached its own finish rule? (Idle, Steal, Share and unused actions: always
// finished, so they are decided afresh every tick.)
bool actionFinished(const Human& h, const HumanTuning& T) {
    switch (h.action) {
        case ActionType::Eat:    return h.hunger <= T.eatUntil || h.inv.food <= 0;
        case ActionType::Drink:  return h.thirst <= T.drinkUntil;
        case ActionType::Rest:   return h.energy >= T.restUntil;
        case ActionType::Forage: return h.inv.food >= T.forageGoal;
        case ActionType::Hoard:  return h.inv.food >= T.carryMax;
        default:                 return true;
    }
}

// How much one Forage action picks up: skill-scaled, between 1 and forageMax.
int forageYield(const Human& h, const HumanTuning& T) {
    int y = T.forageMax * (h.foraging + 25) / 75;
    return y < 1 ? 1 : (y > T.forageMax ? T.forageMax : y);
}

// One action's worth of considerations, built fresh every decision.
struct Option {
    bool feasible = false;
    int count = 0;
    Consideration c[utility::MAX_CONSIDERATIONS];
};

void addLine(Option& o, const char* what, Curve curve, int input, int weight, int param = 0) {
    if (o.count >= utility::MAX_CONSIDERATIONS) return;
    Consideration& c = o.c[o.count++];
    c.what = what;                    // string literals only
    c.curve = curve;
    c.input = input;
    c.weight = weight;
    c.param = param;
}

} // namespace

// ---------------------------------------------------------------- the tick

void HumanSystem::onTick(SimContext& ctx) {
    updateNeeds(ctx);
    rebuildGrid(ctx);
    decide(ctx);
    resolve(ctx);
    stats_.hoardingEvents += social::noticeHoards(ctx, grid_, recency_, tune_.human);
    endOfTick(ctx);
}

int HumanSystem::opinion(const DynArray<Human>& humans, HumanId who, HumanId about, Tick now) const {
    if (who < 0 || (size_t)who >= humans.size()) return 0;
    return memory::opinionOf(humans[(size_t)who], about, now, recency_).value;
}

int HumanSystem::reputation(const DynArray<Human>& humans, HumanId who, Tick now) const {
    return memory::reputationOf(humans, who, now, recency_);
}

// Phase 1: time passes for everybody.
void HumanSystem::updateNeeds(SimContext& ctx) {
    const HumanTuning& T = tune_.human;
    DynArray<Human>& humans = *ctx.humans;
    History& history = *ctx.history;

    for (size_t i = 0; i < humans.size(); ++i) {      // ascending id (id == index)
        Human& h = humans[i];
        if (!h.alive) continue;                       // dead humans never act

        h.ageDays++;
        h.setAttr(Attr::Hunger, h.hunger + T.hungerPerTick);
        h.setAttr(Attr::Thirst, h.thirst + T.thirstPerTick);

        // One Hunger event per hunger episode: fires when hunger reaches hungerEventOn,
        // re-arms when it falls to hungerEventOff. Theft later cites lastHungerEvent as its cause.
        if (!h.hungerFlag && h.hunger >= T.hungerEventOn) {
            h.lastHungerEvent = history.record(EventType::Hunger, ctx.tick, {h.id}, h.pos,
                                               h.hunger, {}, EF_VERIFIED);
            h.hungerFlag = true;
        } else if (h.hungerFlag && h.hunger <= T.hungerEventOff) {
            h.hungerFlag = false;
        }
    }
}

// Phase 2: the grid is DERIVED data. A fresh one every tick, filled from the positions, so it can never
// disagree with the humans (and a loaded game needs nothing saved for it).
void HumanSystem::rebuildGrid(SimContext& ctx) {
    const World& world = *ctx.worldObj;
    DynArray<Human>& humans = *ctx.humans;
    grid_ = SpatialGrid(world.width(), world.height());
    for (size_t i = 0; i < humans.size(); ++i) {
        const Human& h = humans[i];
        if (h.alive) grid_.move(h.id, TileCoord{-1, -1}, h.pos);      // "from" outside the map = just insert
    }
}

// Phase 3: every human chooses ONE action and queues ONE intent. Reads shared state, changes none.
void HumanSystem::decide(SimContext& ctx) {
    const HumanTuning& T = tune_.human;
    const World& world = *ctx.worldObj;
    DynArray<Human>& humans = *ctx.humans;
    intents_.clear();

    const int look = lookRadius();                                // max(theft, witness, share) radius

    // Fire: only when something burns, a multi-source BFS field "steps to the nearest fire" (Flee).
    // No fire = no field, no Flee: a run without fire decides exactly as before.
    bool fireNow = false;
    {
        DynArray<TileCoord> fires;
        for (int y = 0; y < world.height(); ++y)
            for (int x = 0; x < world.width(); ++x)
                if (world.tile(TileCoord{(int16_t)x, (int16_t)y}).fire > 0) fires.push_back(TileCoord{(int16_t)x, (int16_t)y});
        fireNow = !fires.empty();
        if (fireNow) nav::multiSourceBfs(world, fires, fireDist_);
    }
    auto fireDistAt = [&](TileCoord c) {
        if (!fireNow || !world.contains(c)) return -1;
        return fireDist_[(size_t)c.y * (size_t)world.width() + (size_t)c.x];
    };
    DynArray<HumanId> near;                           // living neighbours, sorted by id

    for (size_t i = 0; i < humans.size(); ++i) {
        Human& h = humans[i];
        if (!h.alive) continue;

        // ---- 1) look around: where is food, where is water, who is close?
        // Standing on a good spot beats everything; a walker keeps its committed target while it
        // is still good (no dithering between two equally near tiles); otherwise search.
        TileCoord foodSpot{-1, -1}, waterSpot{-1, -1};
        int foodDist = 0, waterDist = 0;
        bool haveFood = false, haveWater = false;
        const bool walkingForFood = h.action == ActionType::Forage || h.action == ActionType::Hoard;

        if (h.inv.food < T.carryMax) {                // a full pack looks for nothing: skip the search
            if (spotOk(world, h.pos, Spot::Food)) { foodSpot = h.pos; foodDist = 0; haveFood = true; }
            else if (walkingForFood && spotOk(world, h.target, Spot::Food) &&
                     chebyshev(h.pos, h.target) <= T.searchRadius) {
                foodSpot = h.target; foodDist = chebyshev(h.pos, foodSpot); haveFood = true;
            } else haveFood = findSpot(world, h.pos, T.searchRadius, Spot::Food, foodSpot, foodDist);
        }
        if (spotOk(world, h.pos, Spot::Water)) { waterSpot = h.pos; waterDist = 0; haveWater = true; }
        else if (h.action == ActionType::Drink && spotOk(world, h.target, Spot::Water) &&
                 chebyshev(h.pos, h.target) <= T.searchRadius) {
            waterSpot = h.target; waterDist = chebyshev(h.pos, waterSpot); haveWater = true;
        } else haveWater = findSpot(world, h.pos, T.searchRadius, Spot::Water, waterSpot, waterDist);

        social::neighbours(grid_, humans, h.pos, look, h.id, near);

        // Hunger that the food in the pack does NOT already cover (what Forage and Steal care about).
        const int unmet = clamp100(h.hunger - h.inv.food * T.eatRelief);

        // Who could he rob? Only when truly hungry (the NEED), and only if his pack has room.
        HumanId victimId = -1;
        memory::Opinion victimOp;
        if (unmet >= T.stealHungerMin && h.inv.food < T.carryMax) {
            victimId = social::pickVictim(humans, near, h, T);
            if (victimId >= 0) victimOp = memory::opinionOf(h, victimId, ctx.tick, recency_);
        }
        // Who could he feed? Only if he has food to spare and is not hungry himself.
        HumanId receiverId = -1;
        memory::Opinion receiverOp;
        if (h.inv.food > T.shareKeep && h.hunger < T.shareGiverHungerMax) {
            receiverId = social::pickRecipient(humans, near, h, T);
            if (receiverId >= 0) receiverOp = memory::opinionOf(h, receiverId, ctx.tick, recency_);
        }

        // ---- 2) one block per action: is it possible, and why would this human want it?
        Option opt[ACTION_COUNT];

        Option& idle = opt[(int)ActionType::Idle];
        idle.feasible = true;
        addLine(idle, "baseline", Curve::Linear, T.idleScore, 1);

        Option& rest = opt[(int)ActionType::Rest];
        rest.feasible = true;
        addLine(rest, "tiredness", Curve::Quad, 100 - h.energy, T.wRestTired);

        Option& eat = opt[(int)ActionType::Eat];
        eat.feasible = h.inv.food > 0;
        addLine(eat, "hunger", Curve::Quad, h.hunger, T.wEatHunger);

        // Forage cares about hunger that the food in the pack does NOT already cover.
        Option& forage = opt[(int)ActionType::Forage];
        forage.feasible = haveFood && h.inv.food < T.forageGoal;
        addLine(forage, "unmet hunger", Curve::Quad, unmet, T.wForageHunger);
        addLine(forage, "food nearby", Curve::Linear, 100 - T.nearFalloff * foodDist, T.wForageNear);
        addLine(forage, "laziness", Curve::Linear, h.laziness, -T.wForageLazy);   // AGAINST

        Option& drink = opt[(int)ActionType::Drink];
        drink.feasible = haveWater;
        addLine(drink, "thirst", Curve::Quad, h.thirst, T.wDrinkThirst);
        addLine(drink, "water nearby", Curve::Linear, 100 - T.nearFalloff * waterDist, T.wDrinkNear);

        // Hoard = Forage that ignores "enough": greed (quadratic), a small pile to grab, minus empathy.
        Option& hoard = opt[(int)ActionType::Hoard];
        // Hoarding is for the fed: a hungry human forages first (and steals if he must).
        hoard.feasible = haveFood && unmet < T.hoardUnmetMax;     // haveFood already means "pack below carryMax"
        if (hoard.feasible) {
            const int pile = (int)world.tile(foodSpot).stock[(int)Resource::Food];
            addLine(hoard, "greed", Curve::Quad, h.greed, T.wHoardGreed);
            addLine(hoard, "small pile", Curve::Linear, 100 - imin(100, pile * 100 / T.pileFull), T.wHoardScarce);
            addLine(hoard, "empathy", Curve::Linear, h.empathy, -T.wHoardEmpathy);   // AGAINST
        }

        // Steal: need + traits + opportunity. No single trait decides: the score is a weighted sum, so an
        // honest person who is starving can still steal, and a greedy one who is not hungry cannot.
        Option& steal = opt[(int)ActionType::Steal];
        steal.feasible = victimId >= 0;
        if (steal.feasible) {
            const int watchers = social::countWatchers(humans, near, h, victimId, T);
            addLine(steal, "unmet hunger", Curve::Quad, unmet, T.wStealHunger);
            addLine(steal, "starving", Curve::Threshold, unmet, T.wStealDesperate, T.stealDesperate);
            addLine(steal, "greed", Curve::Linear, h.greed, T.wStealGreed);
            addLine(steal, "dishonesty", Curve::Linear, 100 - h.honesty, T.wStealDishonest);
            addLine(steal, "grudge against victim", Curve::Linear, imax(0, -victimOp.value), T.wStealGrudge);
            addLine(steal, "empathy", Curve::Linear, h.empathy, -T.wStealEmpathy);               // AGAINST
            addLine(steal, "people watching", Curve::Linear, imin(100, watchers * T.watcherFear), -T.wStealWatchers);
            addLine(steal, "likes the victim", Curve::Linear, imax(0, victimOp.value), -T.wStealFond);
        }

        // Share: the giver's empathy and opinion of the receiver, against greed. The receiver's need is a gate
        // (pickRecipient), not the main reason.
        Option& share = opt[(int)ActionType::Share];
        share.feasible = receiverId >= 0;
        if (share.feasible) {
            const Human& r = humans[(size_t)receiverId];
            addLine(share, "their hunger", Curve::Quad, r.hunger, T.wShareNeed);
            addLine(share, "empathy", Curve::Linear, h.empathy, T.wShareEmpathy);
            addLine(share, "likes them", Curve::Linear, imax(0, receiverOp.value), T.wShareLikes);
            addLine(share, "dislikes them", Curve::Linear, imax(0, -receiverOp.value), -T.wShareDislikes);   // AGAINST
            addLine(share, "greed", Curve::Linear, h.greed, -T.wShareGreed);                                   // AGAINST
        }

        // Flee: fire within fleeRadius steps (multi-source BFS field). Closer = more urgent.
        const int fd = fireDistAt(h.pos);
        const bool danger = fd >= 0 && fd <= T.fleeRadius;
        Option& flee = opt[(int)ActionType::Flee];
        flee.feasible = danger;
        if (danger) addLine(flee, "fire nearby", Curve::Linear, 100 - fd * 100 / (T.fleeRadius + 1), 100);

        int score[ACTION_COUNT];
        bool feasible[ACTION_COUNT];
        for (int a = 0; a < ACTION_COUNT; ++a) {
            feasible[a] = opt[a].feasible;
            score[a] = feasible[a] ? utility::scoreOf(opt[a].c, opt[a].count) : 0;
        }

        // ---- 3) choose (with persistence) and store the explanation
        const bool urgent = h.hunger > T.urgentNeed || h.thirst > T.urgentNeed ||
                            (100 - h.energy) > T.urgentNeed;
        const bool finished = actionFinished(h, T);
        ActionType chosen = utility::choose(score, feasible, h.action, finished, urgent, T.switchMargin);
        if (danger) chosen = ActionType::Flee;            // fire beats every need: nobody stays to finish a meal
        const bool wasRunning = h.action != ActionType::Idle && feasible[(int)h.action] && !finished;
        h.lastWhy.chosen = chosen;
        h.lastWhy.chosenScore = score[(int)chosen];
        utility::fillExplanation(opt[(int)chosen].c, opt[(int)chosen].count, h.lastWhy);
        utility::rankOthers(score, feasible, chosen, h.lastWhy.runnerUp, h.lastWhy.runnerUpScore);
        h.lastWhy.otherId = chosen == ActionType::Steal ? victimId
                          : (chosen == ActionType::Share ? receiverId : -1);

        if (chosen != h.action) {
            ++stats_.actionSwitches;
            if (wasRunning) ++stats_.interrupts;          // persistence was overruled (margin or urgent need)
        }
        // ActionLog (diagnostics, not saved, not hashed): one entry per living human per day
        while (actionLog_.size() < humans.size()) actionLog_.push_back(RingBuffer<ActionLogEntry>(ACTION_LOG_SIZE));
        actionLog_[i].push(ActionLogEntry{ctx.tick, chosen, score[(int)chosen], chosen != h.action});
        h.action = chosen;
        ++stats_.actionDays[(int)chosen];
        h.target = {-1, -1};
        if (chosen == ActionType::Forage || chosen == ActionType::Hoard) h.target = foodSpot;
        if (chosen == ActionType::Drink) h.target = waterSpot;
        if (chosen == ActionType::Steal) h.target = humans[(size_t)victimId].pos;     // the GUI can draw the line
        if (chosen == ActionType::Share) h.target = humans[(size_t)receiverId].pos;

        // ---- 4) queue the intent
        Intent in;
        in.id = h.id;
        in.key = humansys::intentKey(ctx.tick, h.id);
        bool queue = false;
        TileCoord next{0, 0};
        switch (chosen) {
            case ActionType::Eat:   in.kind = IntentKind::Eat;  queue = true; break;
            case ActionType::Rest:  in.kind = IntentKind::Rest; queue = true; break;
            case ActionType::Drink:
                if (h.pos == waterSpot) { in.kind = IntentKind::Drink; queue = true; }
                else if (stepToward(world, h.pos, waterSpot, next)) { in.kind = IntentKind::Step; in.tile = next; queue = true; }
                break;
            case ActionType::Forage:
            case ActionType::Hoard:
                if (h.pos == foodSpot) {
                    in.kind = IntentKind::Take; in.tile = h.pos; queue = true;
                    in.amount = chosen == ActionType::Hoard ? T.carryMax : T.forageGoal;
                }
                else if (stepToward(world, h.pos, foodSpot, next)) { in.kind = IntentKind::Step; in.tile = next; queue = true; }
                break;
            case ActionType::Steal:
                in.kind = IntentKind::Steal; in.other = victimId; in.amount = T.stealMax; queue = true;
                // a grudge is cited as a cause only if it is strong enough to count as one
                in.cause = victimOp.value <= T.grudgeOpinion ? victimOp.worstEvent : -1;
                break;
            case ActionType::Share:
                in.kind = IntentKind::Share; in.other = receiverId; in.amount = T.shareMax; queue = true;
                break;
            case ActionType::Flee: {
                // the 4-neighbour farthest from the fire (unreachable from fire = safest); ties: fixed order
                static const int FX[4] = {1, -1, 0, 0}, FY[4] = {0, 0, 1, -1};
                int best = fd;
                for (int d = 0; d < 4; ++d) {
                    const TileCoord n{(int16_t)(h.pos.x + FX[d]), (int16_t)(h.pos.y + FY[d])};
                    if (!world.passable(n)) continue;
                    int nd = fireDistAt(n);
                    if (nd < 0) nd = 1 << 20;
                    if (nd > best) { best = nd; next = n; }
                }
                if (best > fd) { in.kind = IntentKind::Step; in.tile = next; queue = true; h.target = next; }
                break;
            }
            default: break;                                  // Idle (and actions not built yet): nothing to do
        }
        if (queue) intents_.push_back(in);
    }
}

// Phase 4: apply the intents in hash-key order. Each one is rechecked: the world may have changed
// since the decision (another human emptied the tile, took the food, or walked away).
void HumanSystem::resolve(SimContext& ctx) {
    const HumanTuning& T = tune_.human;
    World& world = *ctx.worldObj;
    DynArray<Human>& humans = *ctx.humans;

    mergeSort<humansys::Intent>(intents_, humansys::intentLess, &sortStats_);

    for (size_t k = 0; k < intents_.size(); ++k) {
        const Intent& in = intents_[k];
        Human& h = humans[(size_t)in.id];
        if (!h.alive) continue;

        switch (in.kind) {
            case IntentKind::Step:
                if (world.passable(in.tile)) {
                    grid_.move(h.id, h.pos, in.tile);        // keep the grid in step with the human
                    h.pos = in.tile;
                    ++stats_.steps;
                    h.setAttr(Attr::Energy, h.energy - T.exertionCost);
                }
                break;
            case IntentKind::Take: {
                // The goal can have moved since the decision (a gift or a theft earlier in this tick).
                int want = imin(in.amount, T.carryMax) - h.inv.food;
                if (want < 1) break;
                int amount = forageYield(h, T);
                if (amount > want) amount = want;
                int got = world.takeResource(in.tile, Resource::Food, amount);   // really taken, never created
                if (got > 0) { h.inv.food += got; stats_.foodForaged += got; }
                else ++stats_.failedTakes;
                h.setAttr(Attr::Energy, h.energy - T.exertionCost);
                break;
            }
            case IntentKind::Eat:
                if (h.inv.food > 0) {
                    --h.inv.food;
                    ++stats_.foodEaten;
                    h.setAttr(Attr::Hunger, h.hunger - T.eatRelief);
                }
                break;
            case IntentKind::Drink:
                if (waterNextTo(world, h.pos)) {
                    h.setAttr(Attr::Thirst, h.thirst - T.drinkRelief);
                    ++stats_.drinks;
                }
                break;
            case IntentKind::Rest:
                h.setAttr(Attr::Energy, h.energy + T.restGain);
                break;
            case IntentKind::Steal: {
                social::TheftResult r = social::doTheft(ctx, grid_, recency_, T, in.id, in.other, in.amount, in.cause);
                if (r.done) { ++stats_.thefts; stats_.foodStolen += r.amount; }
                else ++stats_.failedThefts;
                break;
            }
            case IntentKind::Share: {
                social::ShareResult r = social::doShare(ctx, recency_, T, in.id, in.other, in.amount);
                if (r.done) { ++stats_.shares; stats_.foodShared += r.amount; }
                else ++stats_.failedShares;
                break;
            }
        }
    }
}

// Phase 6: derived numbers, damage, regeneration, death. Done LAST so a human who eats this tick
// is not killed by the hunger he just fixed.
void HumanSystem::endOfTick(SimContext& ctx) {
    const HumanTuning& T = tune_.human;
    DynArray<Human>& humans = *ctx.humans;
    History& history = *ctx.history;
    Metrics& metrics = *ctx.metrics;

    for (size_t i = 0; i < humans.size(); ++i) {
        Human& h = humans[i];
        if (!h.alive) continue;

        // wealth is not a mechanism: it is derived so P1's wealth index / Gini has something to read
        h.setAttr(Attr::Wealth, h.inv.food + 2 * h.inv.wood + 3 * h.inv.stone);

        if (h.hunger >= 100 || h.thirst >= 100)
            h.setAttr(Attr::Health, h.health - T.starveDamage);
        else if (h.hunger < T.regenBelow && h.thirst < T.regenBelow)
            h.setAttr(Attr::Health, h.health + T.healthRegenPerTick);

        if (h.health <= 0) {
            // ASSUMPTION: when both are at 100, thirst is blamed (it kills faster).
            DeathCause cause = (h.thirst >= 100) ? DeathCause::Thirst : DeathCause::Starvation;
            std::vector<EventId> causes;
            if (cause == DeathCause::Starvation && h.lastHungerEvent >= 0)
                causes.push_back(h.lastHungerEvent);  // explicit cause edge, never inferred
            history.record(EventType::Death, ctx.tick, {h.id}, h.pos, (int)cause, causes, EF_VERIFIED);
            h.alive = false;
            h.action = ActionType::Idle;
            h.target = {-1, -1};
            ++metrics.deaths;
        }
    }
}

} // namespace tge
