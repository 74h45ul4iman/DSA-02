// P3Run.cpp - headless runner for the real systems (Ecology + HumanSystem + PopulationGen + overrides).
// Usage (from the repo root):
//   p3run [--seed N] [--days N] [--pop N] [--templates path] [--overrides path] [--regrow N] [--tilefood N] [--who ID]
//   p3run --seed N --map : print the generated island as ASCII (legend in core/world/WorldGen.h) and exit
//   --regrow N   : Ecology regrowth period in days at fertility 50 (default Tuning::foodRegrowDays; 0 = no regrowth)
//   --tilefood N : FAMINE SWITCH: cap the food on EVERY tile at N before the run and never regrow above N
//                  (kept for famine experiments; the generated island is already scarce)
//   --who ID     : human whose last decision is printed (default 0)
//   --check      : code-freeze dry run: PASS/FAIL for the four demo needs (exit code 2 on FAIL)
// Prints survivors, Hunger events, deaths by cause, what the humans did (action histogram), food
// accounting, theft / share / hoarding counters, memories and reputations, our sort's counters, the
// stateHash (printed BEFORE narration, because narrating consumes the narration RNG stream, which is part
// of the hash), the first theft with its "why", one Hunger line, one obituary, one explanation.
// Not part of the game; this is how P3 proves things work without the GUI and runs tuning loops.
#include "core/sim/Simulation.h"
#include "core/history/Narrator.h"
#include "core/humans/HumanSystem.h"
#include "core/humans/Family.h"
#include "core/humans/HumanQueries.h"
#include "core/humans/PopulationGen.h"
#include "core/humans/PopulationFile.h"
#include "core/humans/Social.h"
#include "core/humans/Templates.h"
#include "core/world/Ecology.h"
#include "core/world/Wildfire.h"
#include "core/world/WorldGen.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <inttypes.h>
#include <string>

using namespace tge;

namespace {

long long tileFood(const World& w) {
    long long sum = 0;
    for (int y = 0; y < w.height(); ++y)
        for (int x = 0; x < w.width(); ++x)
            sum += w.tile({(int16_t)x, (int16_t)y}).stock[(int)Resource::Food];
    return sum;
}

long long packFood(const Simulation& sim) {
    long long sum = 0;
    for (size_t i = 0; i < sim.humans().size(); ++i) sum += sim.humans()[i].inv.food;
    return sum;
}

// Famine switch: no tile holds more than `cap` food.
void capTileFood(World& w, int cap) {
    for (int y = 0; y < w.height(); ++y)
        for (int x = 0; x < w.width(); ++x) {
            Tile& t = w.tileMut({(int16_t)x, (int16_t)y});
            if ((int)t.stock[(int)Resource::Food] > cap) t.stock[(int)Resource::Food] = (uint16_t)cap;
        }
}

} // namespace

int main(int argc, char** argv) {
    uint64_t seed = 42;
    int days = 180, pop = 80, who = 0;
    int regrow = -1;                                  // -1 = use Tuning's default
    int tilefood = 0;                                 // 0 = no famine switch
    std::string templatesPath = "data/populations/templates.json";
    std::string overridesPath;
    bool mapOnly = false;                             // --map: print the island as ASCII and exit
    bool check = false, checkFailed = false;          // --check: Phase 5 demo dry run (exit code 2 on FAIL)
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--seed") && i + 1 < argc) seed = std::strtoull(argv[++i], nullptr, 10);
        else if (!std::strcmp(argv[i], "--days") && i + 1 < argc) days = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--pop") && i + 1 < argc) pop = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--who") && i + 1 < argc) who = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--regrow") && i + 1 < argc) regrow = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--tilefood") && i + 1 < argc) tilefood = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--templates") && i + 1 < argc) templatesPath = argv[++i];
        else if (!std::strcmp(argv[i], "--overrides") && i + 1 < argc) overridesPath = argv[++i];
        else if (!std::strcmp(argv[i], "--map")) mapOnly = true;
        else if (!std::strcmp(argv[i], "--check")) check = true;
    }

    std::string err;
    DynArray<Template> templates;
    if (!loadTemplatesFile(templatesPath, templates, err)) {
        std::printf("templates error: %s\n(run this from the repo root)\n", err.c_str());
        return 1;
    }

    if (mapOnly) {
        Simulation preview(seed, 0);
        std::printf("seed %" PRIu64 "\n%s", seed, worldgen::ascii(preview.world()).c_str());
        return 0;
    }

    Tuning tune;
    if (regrow >= 0) tune.foodRegrowDays = regrow;
    Simulation sim(seed, 0);
    Ecology ecology(tune.foodRegrowDays);           // registered FIRST: food regrows before humans act
    HumanSystem humanSystem(tune);
    Wildfire wildfire(tune);                        // fire spreads after regrowth, before people act (no fire = no-op)
    sim.addSystem(&ecology);
    sim.addSystem(&wildfire);
    sim.addSystem(&humanSystem);
    if (PopulationGen::populateFamilies(sim, pop, templates, tune) == 0) {
        std::printf("could not create a population (no land?)\n");
        return 1;
    }
    if (!overridesPath.empty() && !PopulationFile::applyOverridesFile(sim, overridesPath, err)) {
        std::printf("overrides error: %s\n", err.c_str());
        return 1;
    }
    if (tilefood > 0) capTileFood(sim.world(), tilefood);

    const long long foodAtStart = tileFood(sim.world()) + packFood(sim);

    // Run day by day (same result as sim.run(days)); remember the first theft while it is fresh.
    // Only copies of text are made here: nothing in this loop touches an RNG stream.
    EventId firstTheft = -1;
    std::string firstTheftWhy;
    int firstTheftOpinion = 0, firstTheftReputation = 50;   // the victim's opinion of the thief, and the village's, RIGHT AFTER the theft
    for (int d = 0; d < days; ++d) {
        const int thefts = sim.metrics().thefts;
        sim.step();
        if (firstTheft < 0 && sim.metrics().thefts > thefts) {
            const auto& evs = sim.history().events();
            for (size_t e = evs.size(); e-- > 0;)
                if (evs[e].type == EventType::Theft) {
                    firstTheft = (EventId)e;
                    const Human& thief = sim.humans()[(size_t)evs[e].actors[0]];
                    firstTheftWhy = explanationText(thief, &sim.humans());
                    firstTheftOpinion = humanSystem.opinion(sim.humans(), evs[e].actors[1], evs[e].actors[0], sim.tick());
                    firstTheftReputation = humanSystem.reputation(sim.humans(), evs[e].actors[0], sim.tick());
                    break;
                }
        }
    }

    int byCause[8] = {0};
    int hungerEvents = 0, hoardEvents = 0, giftEvents = 0, theftEvents = 0;
    const auto& evs = sim.history().events();
    for (size_t i = 0; i < evs.size(); ++i) {
        if (evs[i].type == EventType::Hunger) ++hungerEvents;
        if (evs[i].type == EventType::Hoarding) ++hoardEvents;
        if (evs[i].type == EventType::Theft) ++theftEvents;
        if (evs[i].type == social::EV_SHARE) ++giftEvents;
        if (evs[i].type == EventType::Death && !(evs[i].flags & EF_PREHISTORY) && evs[i].param >= 0 && evs[i].param < 8)
            ++byCause[evs[i].param];
    }
    int alive = 0;
    for (size_t i = 0; i < sim.humans().size(); ++i) if (sim.humans()[i].alive) ++alive;

    std::printf("seed=%" PRIu64 " days=%d pop=%d regrow=%d tilefood=%d\n", seed, days, pop, tune.foodRegrowDays, tilefood);
    std::printf("survivors: %d / %d\n", alive, pop);
    std::printf("hunger events: %d\n", hungerEvents);
    std::printf("deaths:");
    for (int c = 0; c < 8; ++c) std::printf(" %s=%d", deathCauseName((DeathCause)c), byCause[c]);
    std::printf("\n");

    const HumanSystem::Stats& st = humanSystem.stats();
    std::printf("human-days by action:");
    for (int a = 0; a < ACTION_COUNT; ++a)
        if (st.actionDays[a] > 0) std::printf(" %s=%lld", actionName((ActionType)a), st.actionDays[a]);
    std::printf("\n");
    const double humanDays = (double)pop * (double)days;
    std::printf("action changes: %lld (%.2f per human-day), of which a running action was interrupted: %lld\n",
                st.actionSwitches, humanDays > 0 ? (double)st.actionSwitches / humanDays : 0.0, st.interrupts);
    std::printf("steps=%lld drinks=%lld failedTakes=%lld\n", st.steps, st.drinks, st.failedTakes);
    std::printf("thefts: %lld (food stolen %lld, failed attempts %lld, Metrics.thefts %d, Theft events %d)\n",
                st.thefts, st.foodStolen, st.failedThefts, sim.metrics().thefts, theftEvents);
    std::printf("shares: %lld (food shared %lld, failed %lld, gift events %d)\n",
                st.shares, st.foodShared, st.failedShares, giftEvents);
    std::printf("hoarding events: %d (counter %lld)\n", hoardEvents, st.hoardingEvents);

    // memories and reputations (all derived from the saved memories, nothing extra is stored)
    int memories = 0, grudges = 0;
    for (size_t i = 0; i < sim.humans().size(); ++i) {
        const Human& h = sim.humans()[i];
        memories += h.memoryCount;
        for (size_t j = 0; j < sim.humans().size(); ++j)
            if (j != i && h.alive && humanSystem.opinion(sim.humans(), h.id, (HumanId)j, sim.tick()) <= tune.human.grudgeOpinion)
                ++grudges;
    }
    std::printf("memories stored: %d (at most %d per human), grudges (opinion <= %d): %d\n",
                memories, MEMORY_SLOTS, tune.human.grudgeOpinion, grudges);
    {   // the three worst reputations (ties: lower id), among those with an opinion below neutral
        int worstId[3] = {-1, -1, -1}, worstRep[3] = {101, 101, 101};
        for (size_t i = 0; i < sim.humans().size(); ++i) {
            const int rep = humanSystem.reputation(sim.humans(), (HumanId)i, sim.tick());
            if (rep >= 50) continue;
            for (int k = 0; k < 3; ++k)
                if (rep < worstRep[k]) {
                    for (int m = 2; m > k; --m) { worstRep[m] = worstRep[m - 1]; worstId[m] = worstId[m - 1]; }
                    worstRep[k] = rep; worstId[k] = (int)i;
                    break;
                }
        }
        std::printf("worst reputations (50 = neutral):");
        bool any = false;
        for (int k = 0; k < 3; ++k)
            if (worstId[k] >= 0) {
                std::printf(" %s=%d", sim.humans()[(size_t)worstId[k]].name.c_str(), worstRep[k]);
                any = true;
            }
        std::printf("%s\n", any ? "" : " none");
    }

    const long long foodNow = tileFood(sim.world()) + packFood(sim);
    std::printf("food: start=%lld regrown=%lld eaten=%lld now=%lld (start+regrown-eaten=%lld) %s\n",
                foodAtStart, sim.world().ledger().regrown, st.foodEaten, foodNow,
                foodAtStart + sim.world().ledger().regrown - st.foodEaten,
                foodAtStart + sim.world().ledger().regrown - st.foodEaten == foodNow ? "OK" : "MISMATCH");
    std::printf("our mergeSort on the intents: comparisons=%" PRIu64 " moves=%" PRIu64 "\n",
                humanSystem.sortStats().comparisons, humanSystem.sortStats().swaps);
    std::printf("stateHash: 0x%016" PRIx64 "\n", sim.stateHash());

    // Longest cause chain (in events): depth(e) = 1 + max depth of its causes. Causes are always older
    // events (smaller ids), so one pass in id order is enough. Read-only: no RNG, no state.
    {
        const auto& allEvs = sim.history().events();
        DynArray<int> depth;
        depth.resize(allEvs.size());
        size_t best = 0;
        for (size_t i = 0; i < allEvs.size(); ++i) {
            int d = 1;
            for (size_t k = 0; k < allEvs[i].causes.size(); ++k) {
                const EventId c = allEvs[i].causes[k];
                if (c >= 0 && (size_t)c < i && depth[(size_t)c] + 1 > d) d = depth[(size_t)c] + 1;
            }
            depth[i] = d;
            if (d > depth[best]) best = i;
        }
        if (allEvs.size() > 0)
            std::printf("longest cause chain: %d events, ending in %s #%d on day %lld\n", depth[best],
                        eventTypeName(allEvs[best].type), (int)best, (long long)allEvs[best].tick);

        // --check: the Phase 5 code-freeze dry run (FINISH_PLAN.md 5.1). Read-only, like the block above.
        // Each line says the FIRST day the demo can show it, so the presenter knows how long to run.
        if (check) {
            int pass = 0;
            long long theftDay = -1, chainDay = -1, deathDay = -1;
            int theftId = -1, chainId = -1, deathOf = -1;
            for (size_t i = 0; i < allEvs.size(); ++i) {
                const EventRecord& e = allEvs[i];
                if (theftId < 0 && e.type == EventType::Theft && e.causes.size() > 0) { theftId = (int)i; theftDay = e.tick; }
                if (chainId < 0 && depth[i] >= 3) { chainId = (int)i; chainDay = e.tick; }
                if (deathOf < 0 && e.type == EventType::Death && !(e.flags & EF_PREHISTORY)) {
                    deathOf = e.actors[0];
                    deathDay = e.tick;
                }
            }
            // a living person whose tree has 3 levels (self, parents, grandparents) and a dead ancestor
            Family fam;
            fam.build(sim.humans());
            int treeOf = -1, treeSize = 0;
            for (size_t i = 0; i < sim.humans().size() && treeOf < 0; ++i) {
                if (!sim.humans()[i].alive) continue;
                DynArray<Relative> anc;
                fam.ancestorsBfs(sim.humans(), (HumanId)i, 2, anc);
                bool grand = false, dead = false;
                for (size_t k = 0; k < anc.size(); ++k) {
                    if (anc[k].depth == 2) grand = true;
                    if (!sim.humans()[(size_t)anc[k].id].alive) dead = true;
                }
                if (grand && dead) { treeOf = (int)i; treeSize = (int)anc.size(); }
            }
            std::printf("\n-- demo check (FINISH_PLAN.md 5.1), seed %" PRIu64 ", %d days --\n", seed, days);
            auto line = [&](bool ok, const char* what, const std::string& detail) {
                if (ok) ++pass;
                std::printf("  [%s] %s: %s\n", ok ? "PASS" : "FAIL", what, detail.c_str());
            };
            line(theftId >= 0, "theft with a recorded why",
                 theftId < 0 ? "none" : "Theft #" + std::to_string(theftId) + " on day " + std::to_string(theftDay) +
                     " by " + sim.humans()[(size_t)allEvs[(size_t)theftId].actors[0]].name);
            line(chainId >= 0, "cause chain of >= 3 events",
                 chainId < 0 ? "none" : std::string(eventTypeName(allEvs[(size_t)chainId].type)) + " #" +
                     std::to_string(chainId) + " on day " + std::to_string(chainDay) + " (longest " +
                     std::to_string(depth[best]) + ")");
            line(treeOf >= 0, "3-level family tree with a dead ancestor",
                 treeOf < 0 ? "none" : sim.humans()[(size_t)treeOf].name + " #" + std::to_string(treeOf) + " (" +
                     std::to_string(treeSize) + " ancestors)");
            line(deathOf >= 0, "a death with an obituary",
                 deathOf < 0 ? "none" : sim.humans()[(size_t)deathOf].name + " #" + std::to_string(deathOf) +
                     " on day " + std::to_string(deathDay));
            std::printf("  demo check: %s (%d/4)\n", pass == 4 ? "PASS" : "FAIL", pass);
            if (pass != 4) checkFailed = true;
        }
    }

    // ---- from here on narration may draw from the narration RNG: the hash above is already printed
    Narrator nar;
    if (firstTheft >= 0) {
        const EventRecord& e = sim.history().get(firstTheft);
        const Human& thief = sim.humans()[(size_t)e.actors[0]];
        const Human& victim = sim.humans()[(size_t)e.actors[1]];
        std::printf("\n-- first theft (event %d, day %lld) --\n%s\n", e.id, (long long)e.tick,
                    nar.narrate(e, sim.history(), sim.humans(), sim.rngNarr()).c_str());
        std::printf("why did %s do it?\n%s", thief.name.c_str(), firstTheftWhy.c_str());
        std::printf("causes recorded for this theft:");
        if (e.causes.size() == 0) std::printf(" none");
        for (size_t c = 0; c < e.causes.size(); ++c) {
            const EventRecord& ce = sim.history().get(e.causes[c]);
            std::printf(" %s(event %d, day %lld)", eventTypeName(ce.type), ce.id, (long long)ce.tick);
        }
        std::printf("\nright after the theft: %s thought %d of %s (-100 hates .. 100 likes); the village rated %s %d (50 = neutral)\n",
                    victim.name.c_str(), firstTheftOpinion, thief.name.c_str(), thief.name.c_str(), firstTheftReputation);
    } else {
        std::printf("\n(no theft in this run: try --tilefood 2 --regrow 0, or a longer run)\n");
    }
    for (size_t i = 0; i < evs.size(); ++i)
        if (evs[i].type == EventType::Hunger) {
            std::printf("\n%s\n", nar.narrate(evs[i], sim.history(), sim.humans(), sim.rngNarr()).c_str());
            break;
        }
    for (size_t i = 0; i < sim.humans().size(); ++i)
        if (!sim.humans()[i].alive) {
            std::printf("%s\n", nar.obituary(sim.humans()[i].id, sim.history(), sim.humans(), sim.rngNarr()).c_str());
            break;
        }

    if (who >= 0 && (size_t)who < sim.humans().size()) {
        const Human& h = sim.humans()[(size_t)who];
        std::printf("\n-- why did %s (id %d) do it? (last decision, day %d) --\n", h.name.c_str(), h.id, days);
        std::printf("state AFTER that day: %s, hunger %d, thirst %d, energy %d, food carried %d, at (%d,%d)\n",
                    h.alive ? "alive" : "dead", h.hunger, h.thirst, h.energy, h.inv.food, h.pos.x, h.pos.y);
        std::printf("(the inputs below are what he saw when he decided, before he acted)\n");
        std::printf("%s", explanationText(h, &sim.humans()).c_str());

        // the family tree: ancestors by BFS over parent links, then children from the index
        Family fam;
        fam.build(sim.humans());
        DynArray<Relative> anc;
        fam.ancestorsBfs(sim.humans(), h.id, 3, anc);
        std::printf("\n-- family of %s: %d ancestors (BFS, 3 generations), %d children --\n",
                    h.name.c_str(), (int)anc.size(), (int)fam.childrenOf(h.id).size());
        for (size_t k = 0; k < anc.size(); ++k) {
            const Human& a = sim.humans()[(size_t)anc[k].id];
            std::printf("  depth %d: %s (id %d, %s, age %d) via %s\n", anc[k].depth, a.name.c_str(), a.id,
                        a.alive ? "alive" : "dead", a.ageDays / TICKS_PER_YEAR,
                        sim.humans()[(size_t)anc[k].via].name.c_str());
        }
    }
    return checkFailed ? 2 : 0;
}
