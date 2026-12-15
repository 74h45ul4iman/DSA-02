// PopulationGen.cpp - starting population: template + noise, land-only village, unique names, elders.
#include "core/humans/PopulationGen.h"
#include "core/common/Constants.h"
#include <string>

namespace tge {
namespace PopulationGen {

namespace {

// Neutral invented names. More humans than names => "Ada 2", "Bram 2", ...
const char* const NAME_POOL[] = {
    "Ada", "Bram", "Cora", "Dorn", "Edda", "Finn", "Greta", "Hale", "Iris", "Joran",
    "Kessa", "Liam", "Mira", "Nolan", "Opal", "Piers", "Quinn", "Rosa", "Sten", "Tessa",
    "Ulric", "Vera", "Wren", "Xan", "Yara", "Zev", "Anya", "Bo", "Cyrus", "Dalia",
    "Emil", "Freya", "Hana", "Ivo", "Juno", "Kael", "Lena", "Magnus", "Nia",
    "Alda", "Borin", "Calla", "Doran", "Elin", "Fargo", "Gwen", "Hollis", "Ines", "Jasper",
    "Kira", "Lorne", "Maren", "Nell", "Orla", "Pell", "Rhea", "Silas", "Tamsin", "Udo",
    "Vale", "Wynn", "Yorick", "Zora", "Arlo", "Brisa", "Cato", "Dara", "Esme", "Fenn",
    "Gale", "Hux", "Isla", "Jory", "Kemp", "Lyra", "Moss", "Neve", "Ottis", "Perrin"
};
const int NAME_POOL_SIZE = (int)(sizeof(NAME_POOL) / sizeof(NAME_POOL[0]));

int iabs(int v) { return v < 0 ? -v : v; }
int chebyshev(int dx, int dy) { int ax = iabs(dx), ay = iabs(dy); return ax > ay ? ax : ay; }

// strict = village-centre test (Grass or Forest); otherwise any spawnable land.
bool landOk(const World& w, TileCoord c, bool strict) {
    Terrain t = w.tile(c).terrain;
    bool terrainOk = strict ? (t == Terrain::Grass || t == Terrain::Forest) : isSpawnable(t);
    return terrainOk && w.passable(c);
}

// Scan rings outward from the map centre; first match in a fixed order wins (deterministic).
bool findCentre(const World& w, bool strict, TileCoord& out) {
    const int cx = w.width() / 2, cy = w.height() / 2;
    const int maxR = w.width() > w.height() ? w.width() : w.height();
    for (int r = 0; r <= maxR; ++r) {
        for (int y = cy - r; y <= cy + r; ++y) {
            for (int x = cx - r; x <= cx + r; ++x) {
                if (chebyshev(x - cx, y - cy) != r) continue;
                if (x < 0 || y < 0 || x >= w.width() || y >= w.height()) continue;
                TileCoord c{(int16_t)x, (int16_t)y};
                if (landOk(w, c, strict)) { out = c; return true; }
            }
        }
    }
    return false;
}

} // namespace

bool isSpawnable(Terrain t) {
    return t == Terrain::Grass || t == Terrain::Forest || t == Terrain::Beach ||
           t == Terrain::Hills || t == Terrain::Desert;
}

int populate(Simulation& sim, int count, const DynArray<Template>& templates, const Tuning& tune) {
    if (count <= 0 || templates.size() == 0) return 0;
    World& world = sim.world();
    Rng& rng = sim.rngPop();

    // 1) village centre, then every spawnable tile near it (grow the radius if too few tiles)
    TileCoord centre{0, 0};
    if (!findCentre(world, true, centre) && !findCentre(world, false, centre)) return 0;
    DynArray<TileCoord> cand;
    int radius = tune.human.popSpawnRadius;
    for (;;) {
        cand.clear();
        for (int y = centre.y - radius; y <= centre.y + radius; ++y)
            for (int x = centre.x - radius; x <= centre.x + radius; ++x) {
                if (x < 0 || y < 0 || x >= world.width() || y >= world.height()) continue;
                TileCoord c{(int16_t)x, (int16_t)y};
                if (landOk(world, c, false)) cand.push_back(c);
            }
        if ((int)cand.size() >= count / 2 || radius >= world.width()) break;
        radius += 4;
    }
    if (cand.size() == 0) return 0;

    // 2) unique names: shuffle the pool with the population stream (Fisher-Yates)
    DynArray<int> order;
    for (int i = 0; i < NAME_POOL_SIZE; ++i) order.push_back(i);
    for (int i = NAME_POOL_SIZE - 1; i > 0; --i) {
        int j = rng.range(0, i);
        int tmp = order[(size_t)i];
        order[(size_t)i] = order[(size_t)j];
        order[(size_t)j] = tmp;
    }

    // 3) create the humans
    const int birthsBefore = sim.metrics().births;
    DynArray<Human>& humans = sim.humans();
    for (int k = 0; k < count; ++k) {
        const Template& tpl = templates[(size_t)rng.range(0, (int)templates.size() - 1)];
        TileCoord pos = cand[(size_t)rng.range(0, (int)cand.size() - 1)];
        HumanId id = sim.birthHuman(pos);          // single id authority; id == index
        Human& h = humans[(size_t)id];

        std::string base = NAME_POOL[order[(size_t)(k % NAME_POOL_SIZE)]];
        int round = k / NAME_POOL_SIZE;
        h.name = (round == 0) ? base : base + " " + std::to_string(round + 1);

        // ages: mostly young adults, some middle-aged, a few elders
        int roll = rng.range(0, 99);
        int years;
        if (roll < 100 - tune.human.popMiddlePct - tune.human.popElderPct) years = rng.range(18, 35);
        else if (roll < 100 - tune.human.popElderPct)               years = rng.range(36, 55);
        else                                                  years = rng.range(60, 78);
        h.ageDays = years * TICKS_PER_YEAR + rng.range(0, TICKS_PER_YEAR - 1);

        // traits: template mean +- noise, clamped to 0..100
        for (int a = ATTR_FIRST_TRAIT; a <= ATTR_LAST_TRAIT; ++a)
            h.setAttr((Attr)a, tpl.mean[a] + rng.range(-tune.human.popNoise, tune.human.popNoise));

        // needs and state (every attribute goes through setAttr: the single clamp)
        h.setAttr(Attr::Hunger, rng.range(0, 30));
        h.setAttr(Attr::Thirst, rng.range(0, 30));
        h.setAttr(Attr::Health, 100);
        h.setAttr(Attr::Energy, rng.range(70, 100));
        h.setAttr(Attr::Stress, rng.range(0, 20));
        h.setAttr(Attr::Anger, rng.range(0, 15));
        h.setAttr(Attr::Loneliness, rng.range(0, 20));
        h.setAttr(Attr::RomanticDrive, rng.range(20, 80));
        h.inv.food = rng.range(0, 4);
        h.setAttr(Attr::Wealth, 0);                // HumanSystem derives wealth from the inventory
        h.setAttr(Attr::Happiness, 50);
        h.settlement = 0;                          // ASSUMPTION: one settlement
    }
    sim.metrics().births = birthsBefore;           // the starting population is not "births"
    return count;
}

// ------------------------------------------------------------------ families

namespace {

// Old-fashioned names for people who died before the experiment (never used by the living).
const char* const ANCESTOR_NAMES[] = {
    "Aldric", "Berta", "Conrad", "Dagny", "Edwin", "Frida", "Gunnar", "Hilde", "Ingram", "Jutta",
    "Konrad", "Liesel", "Marek", "Nora", "Osric", "Petra", "Ragnar", "Sigrid", "Tobias", "Ulla",
    "Viggo", "Walda", "Yngve", "Zelda", "Anselm", "Brunhild", "Casimir", "Dorothea", "Egon", "Fenna",
    "Gerold", "Hedda", "Ivar", "Jorun", "Knut", "Lotte", "Mathis", "Nanna", "Oswin", "Runa"
};
const int ANCESTOR_NAME_COUNT = (int)(sizeof(ANCESTOR_NAMES) / sizeof(ANCESTOR_NAMES[0]));

struct Couple {
    HumanId a = -1, b = -1;
    int youngerBorn = 0;   // years ago the younger partner was born
    int olderBorn = 0;     // years ago the older partner was born
    int children = 0;
};

class FamilyBuilder {
    Simulation& sim_;
    Rng& rng_;
    int ancestorsMade_ = 0;
    DynArray<int> bornYearsAgo_;   // indexed by HumanId, filled for living and dead alike

public:
    DynArray<Couple> couples;      // every couple that may have children

    FamilyBuilder(Simulation& sim) : sim_(sim), rng_(sim.rngPop()) {}

    int bornYearsAgo(HumanId id) const { return bornYearsAgo_[(size_t)id]; }
    void noteBorn(HumanId id, int years) {
        while (bornYearsAgo_.size() <= (size_t)id) bornYearsAgo_.push_back(0);
        bornYearsAgo_[(size_t)id] = years;
    }

    std::string nextAncestorName() {
        const int k = ancestorsMade_++;
        std::string base = ANCESTOR_NAMES[k % ANCESTOR_NAME_COUNT];
        const int round = k / ANCESTOR_NAME_COUNT;
        return round == 0 ? base : base + " " + std::to_string(round + 1);
    }

    // A person born `born` years ago who died before the experiment, at an age of at least
    // `minAgeAtDeath` (so he was alive when his youngest child was born).
    HumanId ancestor(int born, int minAgeAtDeath) {
        int lo = minAgeAtDeath, hi = born - 1;
        if (lo > hi) lo = hi;
        const int ageAtDeath = rng_.range(lo, hi);
        const int yearsAgo = born - ageAtDeath;                       // >= 1
        const Tick deathTick = -(Tick)yearsAgo * TICKS_PER_YEAR + rng_.range(0, TICKS_PER_YEAR / 2);
        int cause;
        if (ageAtDeath >= 65) cause = (int)DeathCause::OldAge;
        else {
            const int roll = rng_.range(0, 99);
            cause = roll < 50 ? (int)DeathCause::Sickness : roll < 70 ? (int)DeathCause::Exposure
                  : roll < 85 ? (int)DeathCause::Flood : (int)DeathCause::Fire;
        }
        const HumanId id = sim_.addAncestor(nextAncestorName(),
                                            ageAtDeath * TICKS_PER_YEAR + rng_.range(0, TICKS_PER_YEAR - 1),
                                            deathTick, cause);
        noteBorn(id, born);
        return id;
    }

    void marry(HumanId a, HumanId b) {
        DynArray<Human>& hs = sim_.humans();
        hs[(size_t)a].partner = b;
        hs[(size_t)b].partner = a;
        Couple c;
        c.a = a; c.b = b;
        const int ba = bornYearsAgo(a), bb = bornYearsAgo(b);
        c.youngerBorn = ba < bb ? ba : bb;
        c.olderBorn = ba < bb ? bb : ba;
        couples.push_back(c);
    }

    // Two dead people who married and had a child `childBorn` years ago (or earlier).
    int deadCouple(int childBorn) {
        const int gapA = rng_.range(20, 34);
        int gapB = gapA + rng_.range(-3, 6);
        if (gapB < 20) gapB = 20;
        const HumanId a = ancestor(childBorn + gapA, gapA + 1);
        const HumanId b = ancestor(childBorn + gapB, gapB + 1);
        marry(a, b);
        return (int)couples.size() - 1;
    }

    void setParents(HumanId child, int coupleIndex) {
        Couple& c = couples[(size_t)coupleIndex];
        Human& h = sim_.humans()[(size_t)child];
        h.parent[0] = c.a;
        h.parent[1] = c.b;
        ++c.children;
    }

    // Couples (among [first, end)) that could be the parents of someone born `born` years ago.
    void eligible(int born, size_t first, size_t end, DynArray<int>& out) const {
        out.clear();
        for (size_t i = first; i < end; ++i) {
            const Couple& c = couples[i];
            if (c.children >= 4) continue;
            // whole years with day offsets of up to ~1.5 years: 20 whole years guarantees >= 18 real years
            if (c.youngerBorn < born + 20 || c.olderBorn > born + 45) continue;
            out.push_back((int)i);
        }
    }

    void shuffle(DynArray<HumanId>& v) {
        for (size_t i = v.size(); i > 1; --i) {
            const size_t j = (size_t)rng_.range(0, (int)i - 1);
            const HumanId t = v[i - 1]; v[i - 1] = v[j]; v[j] = t;
        }
    }
    Rng& rng() { return rng_; }
};

bool siblings(const Human& x, const Human& y) {
    return x.parent[0] >= 0 && (x.parent[0] == y.parent[0] || x.parent[0] == y.parent[1]);
}

} // namespace

int populateFamilies(Simulation& sim, int count, const DynArray<Template>& templates, const Tuning& tune) {
    if (populate(sim, count, templates, tune) != count) return 0;
    FamilyBuilder fb(sim);
    DynArray<Human>& hs = sim.humans();
    DynArray<HumanId> elders, middle, young;
    for (int i = 0; i < count; ++i) {
        const int years = hs[(size_t)i].ageDays / TICKS_PER_YEAR;
        fb.noteBorn(i, years);
        if (years >= 58) elders.push_back(i);
        else if (years >= 36) middle.push_back(i);
        else young.push_back(i);
    }

    // 1) the living elders pair up (ascending id); they are the top of their trees
    for (size_t k = 0; k + 1 < elders.size(); k += 2) fb.marry(elders[k], elders[k + 1]);
    const size_t elderCouplesEnd = fb.couples.size();

    // 2) the middle-aged: parents first (a living elder couple sometimes, else two founders), then pair up
    DynArray<int> pick;
    for (size_t k = 0; k < middle.size(); ++k) {
        const HumanId id = middle[k];
        fb.eligible(fb.bornYearsAgo(id), 0, elderCouplesEnd, pick);
        int couple;
        if (pick.size() > 0 && fb.rng().chance(50)) couple = pick[(size_t)fb.rng().range(0, (int)pick.size() - 1)];
        else couple = fb.deadCouple(fb.bornYearsAgo(id));
        fb.setParents(id, couple);
    }
    fb.shuffle(middle);
    for (size_t k = 0; k + 1 < middle.size(); k += 2) {
        if (siblings(hs[(size_t)middle[k]], hs[(size_t)middle[k + 1]])) continue;
        fb.marry(middle[k], middle[k + 1]);
    }

    // 3) the young: a living middle-aged couple, an earlier dead couple (siblings), or a new dead couple
    //    whose own parents are dead founders (so the tree has three levels)
    const size_t parentCouplesStart = elderCouplesEnd;
    for (size_t k = 0; k < young.size(); ++k) {
        const HumanId id = young[k];
        const int born = fb.bornYearsAgo(id);
        fb.eligible(born, parentCouplesStart, fb.couples.size(), pick);
        int couple;
        if (pick.size() > 0 && fb.rng().chance(75)) {
            couple = pick[(size_t)fb.rng().range(0, (int)pick.size() - 1)];
        } else {
            couple = fb.deadCouple(born);
            const Couple c = fb.couples[(size_t)couple];
            for (int side = 0; side < 2; ++side) {
                if (side == 1 && !fb.rng().chance(50)) continue;      // one side always, the other half the time
                const HumanId parent = side == 0 ? c.a : c.b;
                const int grandparents = fb.deadCouple(fb.bornYearsAgo(parent));
                fb.setParents(parent, grandparents);
                fb.couples[(size_t)grandparents].children = 4;       // founders: no more children
            }
        }
        fb.setParents(id, couple);
    }

    // 4) some young adults (22+) are partners too (never siblings)
    fb.shuffle(young);
    for (size_t k = 0; k + 1 < young.size(); k += 2) {
        const Human& x = hs[(size_t)young[k]];
        const Human& y = hs[(size_t)young[k + 1]];
        if (x.ageDays < 22 * TICKS_PER_YEAR || y.ageDays < 22 * TICKS_PER_YEAR) continue;
        if (siblings(x, y) || !fb.rng().chance(35)) continue;
        fb.marry(young[k], young[k + 1]);
    }
    return count;
}

} // namespace PopulationGen
} // namespace tge