// SocialTest.cpp - Steal, Share, Hoard, witnesses and memories: what happens between humans.
// Most tests build a tiny hand-made world (barren desert + a few placed humans) so every number can be
// worked out on paper. The last ones run a food-starved village and check the invariants:
// determinism, food conservation, bounded memory, save/load.
// Tuning helpers switch a mechanism off (noShare / noSteal) so that a test sees only the one it is about.
#include "doctest.h"
#include <fstream>
#include <string>
#include "P3TestHelpers.h"
#include "core/humans/HumanQueries.h"
#include "core/humans/HumanSystem.h"
#include "core/humans/PopulationGen.h"
#include "core/humans/Social.h"
#include "core/humans/Templates.h"
#include "core/persistence/SaveLoad.h"
#include "core/sim/Simulation.h"
#include "tools/P3Ecology.h"

using namespace tge;
using namespace p3test;

namespace {

struct Scene {
    Simulation sim;
    HumanSystem sys;
    explicit Scene(const Tuning& t = Tuning()) : sim(1, 0), sys(t) {
        makeBarren(sim);
        sim.addSystem(&sys);
    }
    Human& h(HumanId id) { return sim.humans()[(size_t)id]; }
};

Tuning noShare() { Tuning t; t.human.shareKeep = 1000; return t; }      // nobody ever has food to spare
Tuning noSteal() { Tuning t; t.human.stealHungerMin = 1000; return t; } // nobody is ever hungry enough

void setTraits(Human& h, int greed, int honesty, int empathy) {
    h.greed = greed; h.honesty = honesty; h.empathy = empathy;
}

// The three archetypes used below (greed, honesty, empathy)
void compassionate(Human& h) { setTraits(h, 15, 75, 90); }
void thief(Human& h)         { setTraits(h, 65, 20, 20); }
void miser(Human& h)         { setTraits(h, 95, 20, 20); }

bool hasMemoryOf(const Human& h, HumanId other) {
    for (int i = 0; i < h.memoryCount; ++i) if (h.memory[i].other == other) return true;
    return false;
}

const EventRecord* findEvent(const Simulation& sim, EventType type, int nth = 0) {
    const auto& evs = sim.history().events();
    for (size_t i = 0; i < evs.size(); ++i)
        if (evs[i].type == type && nth-- == 0) return &evs[i];
    return nullptr;
}

// The real archetypes. ctest runs from another folder than `make test`, so try the usual relative paths.
DynArray<Template> realTemplates() {
    const char* candidates[] = {"data/populations/templates.json", "../data/populations/templates.json",
                                "../../data/populations/templates.json", "../../../data/populations/templates.json"};
    for (const char* path : candidates) {
        std::ifstream probe(path);
        if (!probe) continue;
        DynArray<Template> t;
        std::string err;
        if (loadTemplatesFile(path, t, err)) return t;
    }
    return DynArray<Template>();
}

// A food-starved village: random placeholder world, every tile capped at `cap` food, no regrowth.
struct Famine {
    Simulation sim;
    P3Ecology eco;
    HumanSystem sys;
    long long start = 0;
    Famine(uint64_t seed, int cap, int pop = 80) : sim(seed, 0), eco(0, cap), sys() {
        sim.addSystem(&eco);
        sim.addSystem(&sys);
        DynArray<Template> real = realTemplates();
        REQUIRE(real.size() > 0);
        REQUIRE(PopulationGen::populate(sim, pop, real, Tuning()) == pop);
        World& w = sim.world();
        for (int y = 0; y < w.height(); ++y)
            for (int x = 0; x < w.width(); ++x) {
                Tile& tile = w.tileMut({(int16_t)x, (int16_t)y});
                if ((int)tile.stock[(int)Resource::Food] > cap) tile.stock[(int)Resource::Food] = (uint16_t)cap;
            }
        start = totalFood(sim);
    }
};

} // namespace

// ------------------------------------------------------------------ neighbours and targets

TEST_CASE("neighbours: living humans within the radius, sorted by id, never the asker") {
    DynArray<Human> hs;
    const int xs[5] = {10, 12, 14, 10, 11};
    const int ys[5] = {10, 10, 10, 13, 9};
    for (int i = 0; i < 5; ++i) {
        Human h;
        h.id = i;
        h.pos = {(int16_t)xs[i], (int16_t)ys[i]};
        hs.push_back(h);
    }
    hs[3].alive = false;                              // dead: stands at (10,13), distance 3
    SpatialGrid grid(WORLD_W, WORLD_H);
    const int order[5] = {4, 3, 2, 1, 0};             // inserted backwards: the sort has to fix the order
    for (int k = 0; k < 5; ++k) grid.move(order[k], TileCoord{-1, -1}, hs[(size_t)order[k]].pos);

    DynArray<HumanId> out;
    social::neighbours(grid, hs, {10, 10}, 3, 0, out);
    REQUIRE(out.size() == 2);
    CHECK(out[0] == 1);                               // distance 2
    CHECK(out[1] == 4);                               // distance 1
    social::neighbours(grid, hs, {10, 10}, 4, 0, out);
    REQUIRE(out.size() == 3);
    CHECK(out[0] == 1);  CHECK(out[1] == 2);  CHECK(out[2] == 4);
}

TEST_CASE("pickVictim: most food first, then nearer, then lower id; small packs and far humans are ignored") {
    HumanTuning T;
    DynArray<Human> hs;
    struct Spec { int x, food; };
    const Spec specs[6] = {{10, 0}, {11, 5}, {12, 5}, {13, 9}, {14, 99}, {9, 5}};   // human 0 is the thief
    for (int i = 0; i < 6; ++i) {
        Human h;
        h.id = i;
        h.pos = {(int16_t)specs[i].x, 10};
        h.inv.food = specs[i].food;
        hs.push_back(h);
    }
    DynArray<HumanId> near;
    for (int i = 1; i < 6; ++i) near.push_back(i);
    // 1: food 5 at distance 1; 2: food 5 at distance 2; 3: food 9 at distance 3; 4: food 99 at distance 4 (too far);
    // 5: food 5 at distance 1
    CHECK(social::pickVictim(hs, near, hs[0], T) == 3);                 // most food within 3 tiles
    hs[3].inv.food = 5;
    CHECK(social::pickVictim(hs, near, hs[0], T) == 1);                 // equal food: nearer (1 and 5), then lower id
    hs[1].alive = false;
    CHECK(social::pickVictim(hs, near, hs[0], T) == 5);
    hs[5].inv.food = T.stealVictimMinFood - 1;                          // a pack this small is not worth robbing
    CHECK(social::pickVictim(hs, near, hs[0], T) == 2);
}

TEST_CASE("pickRecipient: the hungriest first; people who carry food or are not hungry enough are ignored") {
    HumanTuning T;
    DynArray<Human> hs;
    const int hunger[5] = {0, 70, 90, 95, 80};
    for (int i = 0; i < 5; ++i) {
        Human h;
        h.id = i;
        h.pos = {(int16_t)(10 + (i < 3 ? i : 3)), (int16_t)(i == 4 ? 11 : 10)};   // all within 3 tiles of human 0
        h.hunger = hunger[i];
        hs.push_back(h);
    }
    DynArray<HumanId> near;
    for (int i = 1; i < 5; ++i) near.push_back(i);
    hs[3].inv.food = 1;                               // 95, but he already carries food
    CHECK(social::pickRecipient(hs, near, hs[0], T) == 2);
    hs[2].hunger = T.shareNeedMin - 1;                // no longer needy
    CHECK(social::pickRecipient(hs, near, hs[0], T) == 4);
    hs[4].pos = {(int16_t)(10 + T.shareRadius + 1), 10};   // too far away
    CHECK(social::pickRecipient(hs, near, hs[0], T) == 1);
}

// ------------------------------------------------------------------ Steal

TEST_CASE("Steal: a starving thief takes food; items move, the event cites the Hunger episode, witnesses remember") {
    Scene s(noShare());
    HumanId thiefId = addHuman(s.sim, 10, 10);
    HumanId victimId = addHuman(s.sim, 12, 10);
    HumanId witnessId = addHuman(s.sim, 10, 12);
    HumanId farId = addHuman(s.sim, 30, 30);
    thief(s.h(thiefId));
    s.h(thiefId).hunger = 90;                         // 93 after the needs phase: starving
    s.h(victimId).inv.food = 6;
    const long long total = totalFood(s.sim);
    REQUIRE(total == 6);

    s.sim.run(1);

    Human& th = s.h(thiefId);
    Human& vi = s.h(victimId);
    CHECK(th.action == ActionType::Steal);
    CHECK(th.lastWhy.chosen == ActionType::Steal);
    CHECK(th.lastWhy.otherId == victimId);
    CHECK(th.inv.food == 2);                          // stealMax
    CHECK(vi.inv.food == 4);
    CHECK(totalFood(s.sim) == total);                 // nothing created, nothing lost
    CHECK(s.sim.metrics().thefts == 1);
    CHECK(s.sys.stats().thefts == 1);
    CHECK(s.sys.stats().foodStolen == 2);

    const EventRecord* e = findEvent(s.sim, EventType::Theft);
    REQUIRE(e != nullptr);
    REQUIRE(e->actors.size() == 2);
    CHECK(e->actors[0] == thiefId);
    CHECK(e->actors[1] == victimId);
    CHECK(e->param == 2);
    CHECK((e->flags & EF_VERIFIED) != 0);
    REQUIRE(e->causes.size() == 1);                   // explicit cause: the thief's Hunger event
    CHECK(e->causes[0] == th.lastHungerEvent);
    CHECK(s.sim.history().get(e->causes[0]).type == EventType::Hunger);

    // who remembers what
    CHECK(hasMemoryOf(vi, thiefId));
    CHECK(hasMemoryOf(s.h(witnessId), thiefId));
    CHECK_FALSE(hasMemoryOf(s.h(farId), thiefId));    // too far away to see it
    CHECK(th.memoryCount == 0);                       // the thief does not "remember" his own crime (yet)
    CHECK(s.sys.opinion(s.sim.humans(), victimId, thiefId, s.sim.tick()) == -62);   // -80*80/100 = -64 fresh, read one day later: 97%
    CHECK(s.sys.opinion(s.sim.humans(), witnessId, thiefId, s.sim.tick()) == -26);   // -50*55*97%
    CHECK(s.sys.opinion(s.sim.humans(), farId, thiefId, s.sim.tick()) == 0);
    CHECK(s.sys.reputation(s.sim.humans(), thiefId, s.sim.tick()) < 50);   // (-62 + -26 + 200) / 4 = 28

    // the "why" names the victim
    std::string text = explanationText(th, &s.sim.humans());
    CHECK(text.find("Chosen: Steal from " + vi.name + " (score ") == 0);
    CHECK(text.find("starving") != std::string::npos);
    CHECK(text.find("people watching") != std::string::npos);
}

TEST_CASE("Steal: need comes first, then traits: only the hungry thief-type steals, an honest person only when starving") {
    Scene s(noShare());
    // pair 1: compassionate, hungry (73 after needs), a rich neighbour two tiles away
    HumanId a = addHuman(s.sim, 10, 10);
    HumanId aVictim = addHuman(s.sim, 12, 10);
    // pair 2: thief-type, same situation, far away from pair 1
    HumanId d = addHuman(s.sim, 40, 40);
    HumanId dVictim = addHuman(s.sim, 42, 40);
    // pair 3: thief-type, NOT hungry: the traits scream "steal" but there is no need
    HumanId e = addHuman(s.sim, 10, 40);
    HumanId eVictim = addHuman(s.sim, 12, 40);
    // pair 4: compassionate and starving (93 after needs)
    HumanId f = addHuman(s.sim, 40, 10);
    HumanId fVictim = addHuman(s.sim, 42, 10);
    compassionate(s.h(a));  s.h(a).hunger = 70;
    thief(s.h(d));          s.h(d).hunger = 70;
    thief(s.h(e));          s.h(e).hunger = 10;
    compassionate(s.h(f));  s.h(f).hunger = 90;
    for (HumanId v : {aVictim, dVictim, eVictim, fVictim}) s.h(v).inv.food = 6;

    s.sim.run(1);

    CHECK(s.h(a).action == ActionType::Idle);          // hungry but decent: score 21 against Idle's 35
    CHECK(s.h(d).action == ActionType::Steal);         // hungry and dishonest: 39
    CHECK(s.h(e).action == ActionType::Idle);          // no need, no theft
    CHECK(s.h(f).action == ActionType::Steal);         // an honest person who is starving steals too
    CHECK(s.h(a).inv.food == 0);
    CHECK(s.h(d).inv.food == 2);
    CHECK(s.h(e).inv.food == 0);
    CHECK(s.h(f).inv.food == 2);
    CHECK(s.sim.metrics().thefts == 2);
}

TEST_CASE("Steal: more eyes, fewer thefts - three watchers talk a borderline thief out of it") {
    // control: alone, the same hungry thief-type robs the neighbour
    {
        Scene s(noShare());
        HumanId d = addHuman(s.sim, 10, 10);
        HumanId victim = addHuman(s.sim, 12, 10);
        thief(s.h(d));
        s.h(d).hunger = 70;
        s.h(victim).inv.food = 6;
        s.sim.run(1);
        CHECK(s.h(d).action == ActionType::Steal);
        CHECK(s.sim.metrics().thefts == 1);
    }
    // same situation with three bystanders within sight: he stays honest
    Scene s(noShare());
    HumanId d = addHuman(s.sim, 10, 10);
    HumanId victim = addHuman(s.sim, 12, 10);
    thief(s.h(d));
    s.h(d).hunger = 70;
    s.h(victim).inv.food = 6;
    addHuman(s.sim, 8, 10);
    addHuman(s.sim, 10, 8);
    addHuman(s.sim, 10, 12);
    s.sim.run(1);
    CHECK(s.h(d).action == ActionType::Idle);
    CHECK(s.h(d).lastWhy.chosenScore == Tuning().human.idleScore);
    CHECK(s.sim.metrics().thefts == 0);
    CHECK(s.h(victim).inv.food == 6);
}

TEST_CASE("Steal: two thieves, one victim with food for one: one wins, one fails, food is conserved, nobody always wins") {
    Scene s(noShare());
    HumanId t1 = addHuman(s.sim, 10, 10);
    HumanId t2 = addHuman(s.sim, 10, 12);
    HumanId v = addHuman(s.sim, 12, 11);
    thief(s.h(t1));
    thief(s.h(t2));
    int wins1 = 0, wins2 = 0;
    const int rounds = 80;
    for (int r = 0; r < rounds; ++r) {
        // same starting position every round (a tick is a different tick, so the resolve order differs)
        s.h(t1).hunger = 90;  s.h(t1).thirst = 0;  s.h(t1).health = 100;  s.h(t1).inv.food = 0;
        s.h(t2).hunger = 90;  s.h(t2).thirst = 0;  s.h(t2).health = 100;  s.h(t2).inv.food = 0;
        s.h(v).inv.food = 2;  s.h(v).hunger = 0;   s.h(v).thirst = 0;
        s.sim.run(1);
        CHECK(totalFood(s.sim) == 2);                   // exactly the 2 food that existed
        if (s.h(t1).inv.food == 2) ++wins1;
        else if (s.h(t2).inv.food == 2) ++wins2;
        else FAIL("nobody got the food");
    }
    CHECK(wins1 + wins2 == rounds);
    CHECK(wins1 > 15);                                  // about half each: the key (tick, id) changes every tick
    CHECK(wins2 > 15);
    CHECK(s.sys.stats().thefts == rounds);
    CHECK(s.sys.stats().failedThefts == rounds);        // the loser found an empty pack every time
    CHECK(s.sim.metrics().thefts == rounds);
}

TEST_CASE("Steal: a grudge is cited as an explicit cause (revenge by theft) and the victim stays angry") {
    Scene s(noShare());
    HumanId a = addHuman(s.sim, 10, 10);
    HumanId b = addHuman(s.sim, 12, 10);
    thief(s.h(a));
    s.h(a).hunger = 70;
    s.h(b).inv.food = 6;
    // history: b once robbed a (event 0). a remembers.
    EventId old = s.sim.history().record(EventType::Theft, 0, {b, a}, {10, 10}, 2, {}, EF_VERIFIED);
    Memory m;
    m.event = old; m.tick = 0; m.other = b;
    m.salience = 80; m.valence = -80; m.confidence = 100;
    memory::RecencyTable rt;
    REQUIRE(memory::remember(s.h(a), m, 0, rt, HumanTuning()));

    s.sim.run(1);

    CHECK(s.h(a).action == ActionType::Steal);
    const EventRecord* e = nullptr;
    const auto& evs = s.sim.history().events();
    for (size_t i = 0; i < evs.size(); ++i)
        if (evs[i].type == EventType::Theft && evs[i].actors[0] == a) e = &evs[i];
    REQUIRE(e != nullptr);
    bool citesGrudge = false, citesHunger = false;
    for (size_t i = 0; i < e->causes.size(); ++i) {
        if (e->causes[i] == old) citesGrudge = true;
        if (s.sim.history().get(e->causes[i]).type == EventType::Hunger) citesHunger = true;
    }
    CHECK(citesGrudge);
    CHECK(citesHunger);
    // the cause graph can trace it: the old theft is a root cause of the new one
    DynArray<EventId> roots = s.sim.history().traceRoots(e->id);
    bool rootIsOld = false;
    for (size_t i = 0; i < roots.size(); ++i) if (roots[i] == old) rootIsOld = true;
    CHECK(rootIsOld);
}

// ------------------------------------------------------------------ Share

TEST_CASE("Share: a kind giver feeds a hungry neighbour; food moves, the gift is remembered and cites the hunger") {
    Scene s(noSteal());
    HumanId giver = addHuman(s.sim, 10, 10);
    HumanId receiver = addHuman(s.sim, 12, 10);
    compassionate(s.h(giver));
    s.h(giver).inv.food = 8;
    s.h(receiver).hunger = 80;                        // 83 after needs, empty pack
    const long long total = totalFood(s.sim);
    REQUIRE(total == 8);

    s.sim.run(1);

    CHECK(s.h(giver).action == ActionType::Share);
    CHECK(s.h(giver).lastWhy.otherId == receiver);
    CHECK(s.h(giver).inv.food == 5);                  // shareMax = 3
    CHECK(s.h(receiver).inv.food == 3);
    CHECK(totalFood(s.sim) == total);
    CHECK(s.sys.stats().shares == 1);
    CHECK(s.sys.stats().foodShared == 3);

    const EventRecord* e = findEvent(s.sim, social::EV_SHARE);
    REQUIRE(e != nullptr);
    CHECK(e->actors[0] == giver);
    CHECK(e->actors[1] == receiver);
    CHECK(e->param == 3);
    REQUIRE(e->causes.size() == 1);
    CHECK(e->causes[0] == s.h(receiver).lastHungerEvent);

    CHECK(hasMemoryOf(s.h(receiver), giver));
    CHECK(s.sys.opinion(s.sim.humans(), receiver, giver, s.sim.tick()) == 26);   // 50*55/100 = 27 fresh, 97% a day later
    CHECK(explanationText(s.h(giver), &s.sim.humans()).find("Chosen: Share with " + s.h(receiver).name) == 0);
}

TEST_CASE("Share: not when the giver is a miser, hungry himself, or has nothing to spare") {
    Scene s(noSteal());
    // miser with plenty
    HumanId g1 = addHuman(s.sim, 10, 10), r1 = addHuman(s.sim, 12, 10);
    // kind giver who is himself hungry (73)
    HumanId g2 = addHuman(s.sim, 40, 10), r2 = addHuman(s.sim, 42, 10);
    // kind giver with exactly shareKeep food
    HumanId g3 = addHuman(s.sim, 10, 40), r3 = addHuman(s.sim, 12, 40);
    miser(s.h(g1));          s.h(g1).inv.food = 8;
    compassionate(s.h(g2));  s.h(g2).inv.food = 8;  s.h(g2).hunger = 70;
    compassionate(s.h(g3));  s.h(g3).inv.food = Tuning().human.shareKeep;
    for (HumanId r : {r1, r2, r3}) s.h(r).hunger = 80;

    s.sim.run(1);

    CHECK(s.h(g1).action != ActionType::Share);
    CHECK(s.h(g2).action != ActionType::Share);
    CHECK(s.h(g3).action != ActionType::Share);
    CHECK(s.sys.stats().shares == 0);
    CHECK(s.h(r1).inv.food == 0);
    CHECK(s.h(r2).inv.food == 0);
    CHECK(s.h(r3).inv.food == 0);
}

TEST_CASE("Share: reciprocity - a selfish-ish giver feeds somebody he likes, but not a stranger or somebody he dislikes") {
    Scene s(noSteal());
    HumanId g[3], r[3];
    for (int i = 0; i < 3; ++i) {
        g[i] = addHuman(s.sim, 10 + 30 * (i % 2), 10 + 30 * (i / 2));
        r[i] = addHuman(s.sim, 12 + 30 * (i % 2), 10 + 30 * (i / 2));
        thief(s.h(g[i]));                             // greed 65, empathy 20: a stranger gets nothing
        s.h(g[i]).inv.food = 8;
        s.h(r[i]).hunger = 80;
    }
    memory::RecencyTable rt;
    const HumanTuning T;
    Memory liked;    liked.event = -1;    liked.tick = 0;    liked.other = r[0];    liked.salience = 60;    liked.valence = 100;    liked.confidence = 100;
    Memory disliked; disliked.event = -1; disliked.tick = 0; disliked.other = r[2]; disliked.salience = 80; disliked.valence = -80; disliked.confidence = 100;
    REQUIRE(memory::remember(s.h(g[0]), liked, 0, rt, T));      // fed him once: opinion +60
    REQUIRE(memory::remember(s.h(g[2]), disliked, 0, rt, T));   // he robbed him: opinion -64

    s.sim.run(1);

    CHECK(s.h(g[0]).action == ActionType::Share);     // likes him
    CHECK(s.h(r[0]).inv.food == 3);
    CHECK(s.h(g[1]).action != ActionType::Share);     // stranger
    CHECK(s.h(r[1]).inv.food == 0);
    CHECK(s.h(g[2]).action != ActionType::Share);     // dislikes him
    CHECK(s.h(r[2]).inv.food == 0);
}

// ------------------------------------------------------------------ Hoard

TEST_CASE("Hoard: a greedy human fills his pack to carryMax from a big pile, a modest one does not; food is conserved") {
    Scene s(noShare());
    setTile(s.sim, 10, 10, Terrain::Grass, 40);
    setTile(s.sim, 30, 30, Terrain::Grass, 40);
    HumanId greedy = addHuman(s.sim, 10, 10);
    HumanId modest = addHuman(s.sim, 30, 30);
    miser(s.h(greedy));   s.h(greedy).foraging = 50;
    setTraits(s.h(modest), 30, 70, 70);   s.h(modest).foraging = 50;
    const long long total = totalFood(s.sim);
    REQUIRE(total == 80);

    s.sim.run(12);

    CHECK(s.h(greedy).inv.food == Tuning().human.carryMax);     // 16: far more than the 6 an ordinary forager gathers
    CHECK(s.h(modest).inv.food == 0);                           // not hungry, not greedy: nothing to do
    CHECK(s.sim.world().tile({10, 10}).stock[(int)Resource::Food] == 40 - 16 + (int)s.sys.stats().foodEaten);
    CHECK(totalFood(s.sim) + s.sys.stats().foodEaten == total);
}

TEST_CASE("Hoarding: a big pack seen by a hungry neighbour becomes ONE event per cooldown and a bad memory") {
    Scene s(noShare());
    HumanId hoarder = addHuman(s.sim, 10, 10);
    HumanId hungry = addHuman(s.sim, 12, 10);          // distance 2, hungry
    HumanId fed = addHuman(s.sim, 10, 12);             // distance 2, not hungry: does not mind
    HumanId far = addHuman(s.sim, 30, 30);             // hungry but far away
    miser(s.h(hoarder));
    setTraits(s.h(hungry), 0, 100, 100);               // too decent to steal, whatever happens
    const int pack = Tuning().human.hoardLimit + 2;
    auto reset = [&]() {
        s.h(hoarder).inv.food = pack;  s.h(hoarder).hunger = 0;  s.h(hoarder).thirst = 0;
        s.h(hungry).hunger = 80;       s.h(hungry).thirst = 0;   s.h(hungry).health = 100;
        s.h(fed).hunger = 0;           s.h(far).hunger = 80;     s.h(far).health = 100;  s.h(far).thirst = 0;
    };
    reset();
    s.sim.run(1);

    CHECK(countEvents(s.sim, EventType::Hoarding) == 1);
    const EventRecord* e = findEvent(s.sim, EventType::Hoarding);
    REQUIRE(e != nullptr);
    CHECK(e->actors.size() == 1);
    CHECK(e->actors[0] == hoarder);
    CHECK(e->param == pack);
    CHECK(hasMemoryOf(s.h(hungry), hoarder));
    CHECK_FALSE(hasMemoryOf(s.h(fed), hoarder));
    CHECK_FALSE(hasMemoryOf(s.h(far), hoarder));
    CHECK(s.sys.opinion(s.sim.humans(), hungry, hoarder, s.sim.tick()) == -19);   // -40*50/100 = -20 fresh, 97% a day later

    for (int i = 0; i < 20; ++i) { reset(); s.sim.run(1); }
    CHECK(countEvents(s.sim, EventType::Hoarding) == 1);          // still inside the 30-day cooldown
    for (int i = 0; i < 15; ++i) { reset(); s.sim.run(1); }
    CHECK(countEvents(s.sim, EventType::Hoarding) == 2);          // the cooldown has passed: a second event
    CHECK(s.sys.stats().hoardingEvents == 2);
}

// ------------------------------------------------------------------ a whole starving village

TEST_CASE("Famine village: determinism, food conservation, bounded memory, no one on an impassable tile") {
    Famine a(2, 1), b(2, 1);
    for (int day = 0; day < 100; ++day) {
        a.sim.run(1);
        b.sim.run(1);
        for (size_t i = 0; i < a.sim.humans().size(); ++i)
            if (a.sim.humans()[i].alive) REQUIRE(a.sim.world().passable(a.sim.humans()[i].pos));
        // every theft and gift only MOVES food: tiles + packs + eaten never changes (no regrowth here)
        REQUIRE(totalFood(a.sim) + a.sys.stats().foodEaten == a.start);
    }
    CHECK(a.sim.stateHash() == b.sim.stateHash());
    CHECK(a.sys.stats().shares > 0);                  // hunger is real, so people help each other
    CHECK(a.sys.stats().hoardingEvents > 0);          // and the greedy sit on food

    int memories = 0;
    for (size_t i = 0; i < a.sim.humans().size(); ++i) {
        const Human& h = a.sim.humans()[i];
        CHECK(h.memoryCount <= MEMORY_SLOTS);
        memories += h.memoryCount;
        for (int k = 0; k < h.memoryCount; ++k) {
            const Memory& m = h.memory[k];
            CHECK(m.other >= 0);
            CHECK((size_t)m.other < a.sim.humans().size());
            CHECK(m.other != h.id);                   // nobody remembers himself
            CHECK(m.event >= 0);
            CHECK((size_t)m.event < a.sim.history().size());
            CHECK(m.salience >= Tuning().human.memoryMinSalience);
        }
    }
    CHECK(memories > 0);
}

TEST_CASE("Famine villages: thefts do happen, only to hungry thieves, and every theft cites a cause when one exists") {
    int totalThefts = 0;
    for (uint64_t seed = 1; seed <= 6; ++seed) {
        Famine f(seed, 1);
        f.sim.run(180);
        totalThefts += (int)f.sys.stats().thefts;
        CHECK(f.sim.metrics().thefts == (int)f.sys.stats().thefts);
        CHECK(countEvents(f.sim, EventType::Theft) == f.sim.metrics().thefts);
        const auto& evs = f.sim.history().events();
        for (size_t i = 0; i < evs.size(); ++i) {
            if (evs[i].type != EventType::Theft) continue;
            REQUIRE(evs[i].actors.size() == 2);
            CHECK(evs[i].actors[0] != evs[i].actors[1]);
            CHECK(evs[i].param >= 1);
            CHECK(evs[i].param <= Tuning().human.stealMax);
            CHECK(evs[i].causes.size() >= 1);         // in a famine every thief is inside a hunger episode
            for (size_t c = 0; c < evs[i].causes.size(); ++c)
                CHECK(evs[i].causes[c] < evs[i].id);  // a cause is always an EARLIER event
        }
    }
    CHECK(totalThefts > 0);
}

TEST_CASE("Famine village: save in the middle, load into a fresh sim, same future (memories included)") {
    Famine a(5, 2, 60);
    a.sim.run(80);

    Famine c(5, 2, 60);
    c.sim.run(40);
    std::string json = SaveLoad::toJson(c.sim);

    Simulation d(5, 0);
    P3Ecology ecoD(0, 2);
    HumanSystem sysD;
    d.addSystem(&ecoD);
    d.addSystem(&sysD);
    REQUIRE(SaveLoad::fromJson(d, json));
    CHECK(d.stateHash() == c.sim.stateHash());
    d.run(40);
    CHECK(d.stateHash() == a.sim.stateHash());
}
