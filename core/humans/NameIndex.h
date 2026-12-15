// NameIndex.h - "find a person by name": a HashTable<HumanId> keyed by a 32-bit FNV-1a hash of
//          the name, so the hash table does a real job (the Lens Find-person box and Hash view).
// Design: key = fnv1a32(name) as int32. The table stores the FIRST human with that name (people
//          are added in id order; a later duplicate name keeps the earlier id). A lookup checks the
//          real name of the id it gets back, so a 32-bit hash collision can never return a wrong
//          person: it reads as "not found".
// Not simulation state: never hashed, never saved; rebuilt from the humans array when it grows.
// Complexity: build O(n); add O(1) average; find O(1) average (one bucket chain walk).
// Who uses it: gui SimHost (Find box, Hash view), tests.
#pragma once
#include <cstdint>
#include <string>
#include "core/common/Types.h"
#include "core/dsa/DynArray.h"
#include "core/dsa/HashTable.h"
#include "core/humans/Human.h"
#include "core/viz/TraceSink.h"

namespace tge {

class NameIndex {
    HashTable<HumanId> table_;
    size_t built_ = 0;               // how many humans have been added (ids 0..built_-1)
public:
    static int32_t keyOf(const std::string& name) {
        uint32_t h = 2166136261u;                       // FNV-1a 32-bit
        for (unsigned char ch : name) { h ^= ch; h *= 16777619u; }
        return (int32_t)h;
    }
    // Adds every human not added yet (call after births). O(new humans).
    void update(const DynArray<Human>& humans) {
        for (; built_ < humans.size(); ++built_) {
            const int32_t k = keyOf(humans[built_].name);
            if (!table_.contains(k)) table_.put(k, (HumanId)built_);
        }
    }
    void reset() { table_ = HashTable<HumanId>(); built_ = 0; }
    // The id with exactly this name, or -1. Optional trace = the real bucket-chain walk.
    HumanId find(const DynArray<Human>& humans, const std::string& name, TraceSink* trace = nullptr) const {
        HumanId id = -1;
        if (!table_.getTraced(keyOf(name), id, trace)) return -1;
        if (id < 0 || (size_t)id >= humans.size() || humans[(size_t)id].name != name) return -1;
        return id;
    }
    const HashTable<HumanId>& table() const { return table_; }
};

} // namespace tge
