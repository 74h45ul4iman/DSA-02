// PopulationFile.cpp - validated, atomic per-person overrides.
#include "core/humans/PopulationFile.h"
#include "core/common/Constants.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include <sstream>

namespace tge {
namespace PopulationFile {

namespace {

using nlohmann::json;

bool intInRange(const json& v, long long lo, long long hi, long long& out) {
    if (!v.is_number_integer()) return false;
    out = v.get<long long>();
    return out >= lo && out <= hi;
}

// Validates one override. If `humans` is not null it also applies it to the real human;
// otherwise it writes into a scratch human, so the same code serves both passes.
bool processOne(const json& o, size_t humanCount, DynArray<Human>* humans, std::string& err) {
    if (!o.is_object()) { err = "an override is not an object"; return false; }
    if (!o.contains("id") || !o["id"].is_number_integer()) {
        err = "an override has no integer \"id\"";
        return false;
    }
    long long id = o["id"].get<long long>();
    if (id < 0 || id >= (long long)humanCount) {
        err = "id " + std::to_string(id) + " does not exist";
        return false;
    }
    const std::string who = "id " + std::to_string(id);

    Human scratch;
    Human& h = humans ? (*humans)[(size_t)id] : scratch;

    for (auto it = o.begin(); it != o.end(); ++it) {
        const std::string key = it.key();
        const json& v = it.value();
        long long n = 0;

        if (key == "id") continue;

        if (key == "name") {
            if (!v.is_string() || v.get<std::string>().empty()) {
                err = who + ": name must be a non-empty string";
                return false;
            }
            h.name = v.get<std::string>();
            continue;
        }
        if (key == "age") {
            if (!intInRange(v, 18, 90, n)) { err = who + ": age must be a whole number 18..90"; return false; }
            h.ageDays = (int)n * TICKS_PER_YEAR;
            continue;
        }
        if (key == "inv") {
            if (!v.is_object()) { err = who + ": inv must be an object"; return false; }
            for (auto jt = v.begin(); jt != v.end(); ++jt) {
                int* field = nullptr;
                if (jt.key() == "food") field = &h.inv.food;
                else if (jt.key() == "water") field = &h.inv.water;
                else if (jt.key() == "wood") field = &h.inv.wood;
                else if (jt.key() == "stone") field = &h.inv.stone;
                if (!field) { err = who + ": unknown inventory item \"" + jt.key() + "\""; return false; }
                if (!intInRange(jt.value(), 0, 1000, n)) {
                    err = who + ": inv." + jt.key() + " must be a whole number 0..1000";
                    return false;
                }
                *field = (int)n;
            }
            continue;
        }

        int* field = nullptr;
        Attr which = Attr::COUNT;
        for (int a = 0; a < ATTR_COUNT; ++a)
            if (key == attrName((Attr)a)) { field = h.attr((Attr)a); which = (Attr)a; break; }
        if (!field) { err = who + ": unknown key \"" + key + "\""; return false; }
        long long hi = (which == Attr::Wealth) ? 1000000 : 100;
        if (!intInRange(v, 0, hi, n)) {
            err = who + ": " + key + " must be a whole number 0.." + std::to_string(hi);
            return false;
        }
        *field = (int)n;
    }
    return true;
}

} // namespace

bool applyOverrides(Simulation& sim, const std::string& jsonText, std::string& err) {
    json j = json::parse(jsonText, nullptr, false);
    if (j.is_discarded()) { err = "not valid JSON"; return false; }
    if (!j.is_object() || !j.contains("overrides") || !j["overrides"].is_array()) {
        err = "missing \"overrides\" array";
        return false;
    }
    DynArray<Human>& humans = sim.humans();

    // Pass 1: validate everything, change nothing.
    DynArray<bool> seen;
    seen.resize(humans.size());
    for (const json& o : j["overrides"]) {
        if (!processOne(o, humans.size(), nullptr, err)) return false;
        size_t id = (size_t)o["id"].get<long long>();   // safe: processOne checked it
        if (seen[id]) { err = "id " + std::to_string(id) + " appears twice"; return false; }
        seen[id] = true;
    }
    // Pass 2: apply.
    std::string ignored;
    for (const json& o : j["overrides"]) processOne(o, humans.size(), &humans, ignored);
    return true;
}

bool applyOverridesFile(Simulation& sim, const std::string& path, std::string& err) {
    std::ifstream in(path);
    if (!in) { err = "cannot open " + path; return false; }
    std::stringstream ss;
    ss << in.rdbuf();
    return applyOverrides(sim, ss.str(), err);
}

} // namespace PopulationFile
} // namespace tge