// SimHost.h - owns the running simulation for the GUI and turns new events into feed lines.
// Purpose: one place that creates the world (seed, population with families, Ecology + HumanSystem),
//          steps it, saves/loads it, and keeps the narrator feed. Panes READ through const accessors;
//          the only writes are step() (the clock) and Commands (God Mode), never direct field edits.
// Narration: uses a GUI-owned Rng (seeded from the world seed), NOT sim.rngNarr(), so showing the feed
//          never changes the simulation or its stateHash.
// Complexity: step O(sim step + new events); feed append O(1) amortised.
// Who uses it: MainFrame, WorldPane, MapView, FeedList, LensPane.
#pragma once
#include <memory>
#include <string>
#include <vector>
#include "core/sim/Simulation.h"
#include "core/world/Ecology.h"
#include "core/world/Wildfire.h"
#include "core/humans/HumanSystem.h"
#include "core/humans/Family.h"
#include "core/humans/NameIndex.h"
#include "core/history/Narrator.h"

struct FeedItem {
    tge::Tick tick = 0;
    tge::EventId event = -1;
    tge::HumanId actor = -1;
    int tone = 0;              // 0 info (blue), 1 good (green), 2 bad (red)
    int type = 0;              // EventType as int: the digest chips count/filter by class
    std::wstring text;
};

class SimHost {
    std::unique_ptr<tge::Simulation> sim_;
    std::unique_ptr<tge::Ecology> ecology_;
    std::unique_ptr<tge::Wildfire> wildfire_;
    std::unique_ptr<tge::HumanSystem> humanSys_;
    tge::Family family_;
    tge::NameIndex names_;          // name -> HumanId (Find box, Hash view); not sim state
    tge::Narrator narrator_;
    tge::Rng feedRng_{1};
    size_t eventsSeen_ = 0;
    std::wstring dataDir_;
    std::string lastError_;
    uint64_t seed_ = 55;
    int pop_ = 80;
    int worldW_ = 64, worldH_ = 64;
    bool politics_ = false;

    void wireSystems();
    void collectFeed();

public:
    std::vector<FeedItem> feed;   // oldest first; the list control shows it newest first

    bool init(const std::wstring& dataDir, uint64_t seed, int pop);
    // Scenario-sized world + optional civilization layer (kings/wars/science). The legacy demo
    // (64x64, politics off) stays byte-identical: an inactive Politics system draws no RNG.
    bool initEx(const std::wstring& dataDir, uint64_t seed, int pop, int w, int h, bool politics);
    bool reset(uint64_t seed) { return initEx(dataDir_, seed, pop_, worldW_, worldH_, politics_); }
    bool politicsEnabled() const { return politics_; }
    void step();
    bool save(const std::wstring& path) const;
    bool load(const std::wstring& path);

    bool ready() const { return sim_ != nullptr; }
    const tge::Simulation& sim() const { return *sim_; }
    tge::Simulation& simForCommands() { return *sim_; }   // pushCommand only
    const tge::HumanSystem& humanSystem() const { return *humanSys_; }
    const tge::Wildfire& wildfire() const { return *wildfire_; }
    const tge::Family& family() const { return family_; }
    const tge::NameIndex& names() const { return names_; }
    const tge::Narrator& narrator() const { return narrator_; }
    const std::string& lastError() const { return lastError_; }
    const std::wstring& dataDir() const { return dataDir_; }
    uint64_t seed() const { return seed_; }
    int alive() const;

    // Obituary text for the Lens / dialogs (uses its own throw-away Rng: read-only).
    std::wstring obituary(tge::HumanId id) const;
};

std::wstring widen(const std::string& s);   // UTF-8 -> UTF-16
std::string narrow(const std::wstring& s);  // UTF-16 -> UTF-8
