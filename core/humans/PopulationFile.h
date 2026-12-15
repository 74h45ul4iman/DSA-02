// PopulationFile.h - per-person overrides for a generated population (P3).
// Purpose: scenarios and the demo need specific people (a greedy hoarder, a corrupt leader
//          candidate, a gossip). Overrides are applied AFTER PopulationGen by id (== index).
// Format:  {"schemaVersion":1,"overrides":[{"id":0,"name":"X","age":41,"greed":90,"inv":{"food":5}}]}
//          Allowed keys: id, name, age (years, 18..90), inv{food,water,wood,stone 0..1000},
//          and any attribute name from attrName() (0..100; wealth 0..1000000).
// Atomic:  everything is validated first; on any error NOTHING is changed.
// Complexity: O(overrides * keys).
// Who uses it: tools/P3Run, tests, later the scenario loader.
#pragma once
#include <string>
#include "core/sim/Simulation.h"

namespace tge {
namespace PopulationFile {

bool applyOverrides(Simulation& sim, const std::string& jsonText, std::string& err);
bool applyOverridesFile(Simulation& sim, const std::string& path, std::string& err);

} // namespace PopulationFile
} // namespace tge