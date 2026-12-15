// Tuning.h - gameplay tuning knobs (P1 owns the file; P3 owns the HumanTuning block).
// Purpose: ONE place for balance numbers so tuning is one edit. All values are integers.
// Rule: tuning is NOT changed while a simulation runs, so it is neither saved nor hashed.
//       If an experiment ever changes tuning at runtime, add those fields to save + hash FIRST.
// Complexity: O(1).
// Who uses it: P2 environment (the three top-level fields), P3 humans/society (tune.human.*).
// NOTE: every value in HumanTuning is a PLACEHOLDER first guess. Tune from Day 7.
#pragma once

namespace tge {

// Everything P3 can tune. Read it as: need -> action -> score -> crime.
struct HumanTuning {
    // ---- Needs (per tick = per day) ----
    int hungerPerTick         = 3;    // hunger gained per day
    int thirstPerTick         = 4;    // thirst gained per day
    int hungerEventOn         = 70;   // record a Hunger event when hunger reaches this
    int hungerEventOff        = 40;   // re-arm when hunger falls to this (hysteresis)
    int starveDamage          = 5;    // health lost per tick while hunger or thirst is 100
    int healthRegenPerTick    = 1;    // health gained per tick ...
    int regenBelow            = 50;   // ... while hunger AND thirst are both below this

    // ---- Doing things (Day 3 actions) ----
    int eatRelief             = 20;   // hunger removed by ONE food (GUESS: 1 food = a snack)
    int eatUntil              = 20;   // Eat finishes when hunger is at or below this
    int drinkRelief           = 40;   // thirst removed by one Drink action
    int drinkUntil            = 10;   // Drink finishes when thirst is at or below this
    int forageMax             = 3;    // most food one Forage action can pick up (skill lowers it)
    int forageGoal            = 6;    // Forage finishes when the pack holds this much food
    int searchRadius          = 12;   // how far (in tiles) a human looks for food or water
    int restGain              = 10;   // energy gained per Rest action
    int restUntil             = 90;   // Rest finishes when energy reaches this
    int exertionCost          = 2;    // energy lost per walking/foraging action

    // ---- Decisions: utility weights (see HumanSystem.cpp, one block per action) ----
    int idleScore             = 35;   // baseline: Idle wins when nothing scores higher
    int switchMargin          = 10;   // a new action must beat the current one by this much
    int urgentNeed            = 80;   // a need above this interrupts the current action
    int nearFalloff           = 8;    // "nearby" value = 100 - nearFalloff * distance (min 0)
    int wEatHunger            = 10;   // Eat: hunger (quadratic)
    int wForageHunger         = 8;    // Forage: hunger not covered by carried food (quadratic)
    int wForageNear           = 2;    // Forage: food is close
    int wForageLazy           = 2;    // Forage: laziness counts AGAINST
    int wDrinkThirst          = 8;    // Drink: thirst (quadratic)
    int wDrinkNear            = 2;    // Drink: water is close
    int wRestTired            = 1;    // Rest: tiredness (quadratic)

    // ---- Carrying (Day 4) ----
    int carryMax              = 16;   // most food one human can carry; Hoard fills the pack to this

    // ---- Steal (Day 4): needs a hungry thief + a victim with food within theftRadius ----
    int theftRadius           = 3;    // victim must be within this many tiles (Chebyshev distance)
    int witnessRadius         = 4;    // humans within this many tiles of the thief see the theft
    int stealHungerMin        = 70;   // NEED: below this unmet hunger nobody steals, whatever their traits (= the Hunger event level)
    int stealVictimMinFood    = 2;    // only a pack with at least this much is worth robbing
    int stealMax              = 2;    // most food one theft takes
    int stealDesperate        = 85;   // at this hunger even an honest person's score jumps (threshold curve; Phase 1 tuning: was 90)
    int watcherFear           = 40;   // "witnesses nearby" input = this per watcher (capped at 100)
    int wStealHunger          = 3;    // Steal: hunger not covered by the pack (quadratic)
    int wStealDesperate       = 12;   // Steal: starving (threshold at stealDesperate)
    int wStealGreed           = 3;    // Steal: greed
    int wStealDishonest       = 3;    // Steal: 100 - honesty
    int wStealGrudge          = 2;    // Steal: a bad memory of the victim (revenge by theft)
    int wStealEmpathy         = 3;    // Steal: empathy counts AGAINST
    int wStealWatchers        = 2;    // Steal: people watching count AGAINST
    int wStealFond            = 1;    // Steal: liking the victim counts AGAINST

    // ---- Share (Day 4): give food to a hungry neighbour ----
    int shareRadius           = 3;    // receiver must be within this many tiles
    int shareNeedMin          = 60;   // the receiver must be at least this hungry (and carry no food)
    int shareGiverHungerMax   = 60;   // a giver this hungry or more keeps his food
    int shareKeep             = 2;    // the giver never gives away the last shareKeep food
    int shareMax              = 3;    // most food one gift hands over
    int wShareNeed            = 1;    // Share: receiver's hunger (quadratic); the gate shareNeedMin already filters
    int wShareEmpathy         = 3;    // Share: empathy
    int wShareLikes           = 4;    // Share: the giver's good opinion of the receiver (from memories)
    int wShareDislikes        = 2;    // Share: a bad opinion counts AGAINST
    int wShareGreed           = 3;    // Share: greed counts AGAINST

    // ---- Hoard (Day 4): Forage that ignores "enough" ----
    int hoardLimit            = 12;   // a pack bigger than this, seen by a hungry neighbour, is a Hoarding event
    int hoardWitnessHunger    = 70;   // a witness must be at least this hungry to mind
    int hoardCooldown         = 30;   // a witness who remembers a Hoarding event this recent does not trigger a new one
    int hoardUnmetMax         = 50;   // hoarding is for the fed: a human whose unmet hunger is this high forages instead
    int pileFull              = 25;   // a food pile of this size or more counts as plenty (small-pile input = 0)
    int wHoardGreed           = 8;    // Hoard: greed (quadratic)
    int wHoardScarce          = 2;    // Hoard: the pile is small (grab it before it is gone)
    int wHoardEmpathy         = 1;    // Hoard: empathy counts AGAINST

    // ---- Memory (Day 4): at most 24 slots per human, lowest score is evicted ----
    int memoryDecayPct        = 97;   // recency decay per day (100 now, about 74 at 10 days, 40 at 30)
    int memoryMinSalience     = 30;   // a memory below this is not worth a slot
    int memWeightRecency      = 1;    // eviction score = (recency*this + salience*that) / (this + that)
    int memWeightSalience     = 1;
    int memRobbedValence      = -80;  // the victim of a theft
    int memRobbedSalience     = 80;
    int memSawTheftValence    = -50;  // a witness of a theft
    int memSawTheftSalience   = 55;
    int memSawHoardValence    = -40;  // a hungry witness of hoarding
    int memSawHoardSalience   = 50;
    int memGiftValence        = 50;   // the receiver of a gift
    int memGiftSalience       = 55;
    int grudgeOpinion         = -20;  // an opinion this low or lower counts as a grudge (cited as a cause)

    // ---- Rumors (Day 5+) ----
    int beliefThreshold       = 30;   // below this a human will not repeat a rumor
    int minBelief             = 5;    // below this a rumor is not even believed
    int theftChancePct        = 8;    // original P1 skeleton field (not used: theft is a decision, not a dice roll)
    int rumorSpreadChancePct  = 20;   // original P1 skeleton field (not used yet)

    // ---- Society (Day 6+) ----
    int leaderVoteThreshold   = 5;    // original P1 skeleton field (not used yet)
    int embezzleChancePct     = 5;    // original P1 skeleton field (not used yet)

    // ---- Families (cut first) ----
    int gestationDays         = 270;
    int personalityDriftDays  = 30;   // personality moves at most +-1 per this many ticks

    // ---- Population generator ----
    int popNoise              = 15;   // +- noise added to each template trait
    int popSpawnRadius        = 6;    // village radius in tiles
    int popMiddlePct          = 20;   // % of humans aged 36-55
    int popElderPct           = 10;   // % of humans aged 60-78

    // ---- Wildfire (Phase 7): a living human this close to a burning tile flees (steps away) ----
    int fleeRadius            = 3;

    // ---- P1 skeleton field that nothing uses (the death rule is "hunger or thirst == 100") ----
    int starveDamageThreshold = 90;
};

struct Tuning {
    // Environment (P2) - unchanged and still loose, as agreed
    int foodRegrowthPerTick   = 2;    // LEGACY: tools/P3Ecology only (old placeholder tests)
    int foodRegrowDays        = 10;   // core Ecology: a tile at fertility 50 regains 1 food every this many days (0 = never)
    int fireSpreadChancePct   = 15;   // LEGACY: unused (Wildfire uses the fields below)
    // Wildfire (Phase 7): chance % a burning tile ignites a 4-neighbour each day =
    //   fireSpreadBasePct * vegetation/100 * (100 - moisture)/100 * wind (downwind 2, across 1, upwind 1/2)
    int fireSpreadBasePct     = 25;
    int fireBurnDays          = 4;    // a tile ignited by spread burns this many days, then burns out
    int fireWindPeriod        = 30;   // the wind turns 45 degrees every this many days (derived from the tick)
    int fireDamage            = 40;   // health lost per day by a person standing in fire
    int floodRecedePerTick    = 5;

    // Humans and society (P3)
    HumanTuning human;
};

} // namespace tge
