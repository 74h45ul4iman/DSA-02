// PopulationGen.h - builds the starting population (P3). Tuning: tune.human.pop*.
// Purpose: turn templates + noise into humans placed on LAND in a village cluster.
// Determinism: uses ONLY the population RNG stream (sim.rngPop()); fixed iteration order.
// Complexity: O(count + tiles near the village centre).
// Who uses it: tests now; the headless runner, scenarios and GUI later.
#pragma once
#include "core/sim/Simulation.h"
#include "core/humans/Templates.h"
#include "core/common/Tuning.h"

namespace tge {
namespace PopulationGen {

// Land the village may stand on (not ocean, lake, mountain or snow).
bool isSpawnable(Terrain t);

// Fills a simulation (normally constructed with initialPop = 0) with `count` humans.
// Humans are created through Simulation::birthHuman (single id authority), then overwritten.
// sim.metrics().births is restored afterwards: the starting population is not "births".
// Returns how many humans were created (0 if there was no usable land or no templates).
int populate(Simulation& sim, int count, const DynArray<Template>& templates, const Tuning& tune);

// populate() + three generations of family. The `count` living humans keep ids 0..count-1 (so
// override files still point at the same people). Then, using only the population stream:
//   elders (58+) pair up as couples; they are the oldest generation;
//   the middle-aged (36-57) pair up, and each gets parents: a living elder couple or two founders
//     who died before the experiment;
//   young adults (18-35) get parents: a living middle-aged couple, or a couple who died before the
//     experiment (who get founder parents of their own), so most young people have a 3-level tree.
// Every parent is at least 18 years older than the child and at most 4 children share a couple.
// Dead ancestors are Simulation::addAncestor records (alive = false, a Death event at a negative
// tick flagged EF_PREHISTORY); their ids follow the living ones. Partners point at each other.
// Returns the number of LIVING humans created (= count), 0 on failure.
int populateFamilies(Simulation& sim, int count, const DynArray<Template>& templates, const Tuning& tune);

} // namespace PopulationGen
} // namespace tge