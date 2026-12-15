// Templates.h - trait templates (archetypes) loaded from JSON.
// Purpose: a template sets the MEAN of every trait; PopulationGen adds +-noise per human.
// Complexity: parse O(templates * traits).
// Who uses it: P3 PopulationGen; later the scenario loader and GUI.
#pragma once
#include <string>
#include "core/humans/Human.h"
#include "core/dsa/DynArray.h"

namespace tge {

struct Template {
    std::string name;
    int mean[ATTR_COUNT];            // indexed by Attr; only Greed..Fighting are used
    Template() { for (int i = 0; i < ATTR_COUNT; ++i) mean[i] = 50; }
};

// Parse JSON text: {"templates":[{"name":"x","greed":20,...}, ...]}. A missing trait means 50.
// On failure returns false, fills err, and leaves `out` empty.
bool parseTemplates(const std::string& jsonText, DynArray<Template>& out, std::string& err);
bool loadTemplatesFile(const std::string& path, DynArray<Template>& out, std::string& err);

} // namespace tge