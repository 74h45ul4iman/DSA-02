// Templates.cpp - JSON loading for trait templates.
#include "core/humans/Templates.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include <sstream>

namespace tge {

bool parseTemplates(const std::string& jsonText, DynArray<Template>& out, std::string& err) {
    out.clear();
    nlohmann::json j = nlohmann::json::parse(jsonText, nullptr, false);
    if (j.is_discarded()) { err = "not valid JSON"; return false; }
    if (!j.is_object() || !j.contains("templates") || !j["templates"].is_array()) {
        err = "missing \"templates\" array";
        return false;
    }
    try {
        for (const nlohmann::json& t : j["templates"]) {
            if (!t.is_object() || !t.contains("name") || !t["name"].is_string()) {
                err = "a template has no name";
                out.clear();
                return false;
            }
            Template tpl;
            tpl.name = t["name"].get<std::string>();
            for (int a = ATTR_FIRST_TRAIT; a <= ATTR_LAST_TRAIT; ++a) {
                const std::string key = attrName((Attr)a);
                if (!t.contains(key)) continue;          // missing trait stays 50
                int v = t.at(key).get<int>();
                if (v < 0 || v > 100) {
                    err = "template \"" + tpl.name + "\": " + key + " must be 0..100";
                    out.clear();
                    return false;
                }
                tpl.mean[a] = v;
            }
            out.push_back(std::move(tpl));
        }
    } catch (const std::exception& e) {
        err = e.what();
        out.clear();
        return false;
    }
    if (out.size() == 0) { err = "no templates"; return false; }
    return true;
}

bool loadTemplatesFile(const std::string& path, DynArray<Template>& out, std::string& err) {
    std::ifstream in(path);
    if (!in) { err = "cannot open " + path; out.clear(); return false; }
    std::stringstream ss;
    ss << in.rdbuf();
    return parseTemplates(ss.str(), out, err);
}

} // namespace tge