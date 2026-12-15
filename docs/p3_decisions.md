# P3 decisions log

Pinned baseline commit: 9d5dac7
Baseline stateHash (runner, DemoSystem, seed 42, 365 days, pop 80): 0xc2ca09c5c57d7731
stateHash after Human.h v1 (same command): 0x858ca1c559fadfd3
stateHash after Human.h v1.1 (same command): 0xc5f546c4b49c2ebb
Day 2 p3run stateHash (seed 42, 60 days, pop 80, demo_overrides, no ecology): 0x85392a45105b4c14
Day 3 p3run stateHash (seed 42, 60 days, pop 80, demo_overrides, P3Ecology + HumanSystem v1): 0x2852bcfe448e7f03
Day 4 p3run stateHash (same command, HumanSystem v2): 0x8435e9ca50814706
Day 4 p3run stateHash (seed 42, 365 days, pop 80, templates.json, no overrides): 0x13db11a511c83c66
Day 4 p3run stateHash (famine: seed 7, 180 days, pop 80, templates.json, --tilefood 1 --regrow 0): 0x3084a6575a780275
(all three identical under g++ and clang++; test suite 123/123 under g++, clang++ via the CI Makefile, and ASan+UBSan)

| Day | Decision / question | Owner | Status |
|---|---|---|---|
| 1 | sadness and female deleted (no mechanism) | P3 | done |
| 1 | No separate Fight action; violence is inside Revenge | P3 | done |
| 1 | Tuning constants nested in `Tuning` (HumanTuning), integers only | P1 | agreed; done Day 3 |
| 1 | DeathCause numbers match Narrator::deathCause | P3 | done; Thirst (7) needs narrator `case 7` (asked) |
| 1 | Humans only created via Simulation::birthHuman | P1 | agreed |
| 1 | Graph edge gets w2, w3 and findEdge | P1 | agreed; due before Day 4 |
| 1 | New EventTypes: Share, Revenge, Punish, Flee, LeaderDeposed, Affair | P1 | agreed; due before narrator lines |
| 1 | `ctx.commands` reference; PlantRumor/SetLeader move to P3 | P1 | agreed |
| 1 | D1 fifth RNG stream for humans | team | agreed (P1 implements). Until then Day 3 code uses NO randomness |
| 1 | D2 theft: decide reads state and queues intents, resolve sorted by mix(tick,id) | team | agreed; built in HumanSystem on Day 3 |
| 1 | D3 Farm: cut | P3 (P2 informed) | DONE Day 3: Farm, farming, creativity removed |
| 1 | D4 cold ignored in v1 | P3 (P2 informed) | settled |
| 1 | D5 food unit: integer, no spoilage, eatRelief 20 hunger per food (replaces "1 food = 1 person-day") | P3 (P2 informed) | settled |
| 1 | D6 Human stores only a target tile | P3 (P2 informed) | settled; used by Forage/Drink since Day 3 |
| 3 | `Human::setAttr` is the single clamp; deathCauseName in Human.h | P3 | done |
| 3 | EditAttribute in Simulation::applyOne should call `setAttr` (P1's file, not touched) | P1 | asked |
| 3 | Walking is part of Forage/Drink; ActionType::Move is not chosen by the engine in v1 | P3 | done (reserved for Work/Flee/Rescue travel) |
| 3 | Forage cares about UNMET hunger (hunger minus what the carried food would cover); Eat cares about hunger | P3 | done |
| 3 | Idle baseline 35 is above every zero-need score, so a human with no needs idles (tested) | P3 | done |
| 3 | A walker commits to a target tile (Human.target, saved and hashed); standing on a good tile beats the target | P3 | done |
| 3 | Death check moved to the END of the tick (eating on the last day saves you) | P3 | done |
| 3 | Wealth is derived from the inventory every tick | P3 | done |
| 3 | HumanQueries.h: the text function is `actionName`, not `toString` (doctest finds tge::toString(enum) by ADL and breaks) | P3 (P4 informed) | done |
| 3 | Explanation::runnerUpScore = -1 means "no runner-up" | P3 (P4 informed) | done |
| 3 | SpatialGrid not used yet (nothing needs neighbours before Steal/witnesses on Day 4) | P3 | deferred |
| 3 | Stats counters in HumanSystem are NOT saved/hashed (diagnostics only); a Metrics.foodEaten from P1 replaces the test counter | P1 | asked |
| 4 | Opinions and reputation come from the 24 memory slots (derived, never stored), NOT from a relationship graph; the graph stays blocked on P1's findEdge / Edge w2,w3 / state hook | P3 | done; graph wiring is Day 5 and depends on P1 |
| 4 | Memory keep-score = (recency*wR + salience*wS)/(wR+wS); recency = integer table of 100*0.97^age (days); the same-event-type relevance term is NOT built | P3 | done |
| 4 | Opinion of X = sum over memories about X of valence*salience*recency*confidence/100^3, clamped to -100..100 | P3 | done |
| 4 | `social::EV_SHARE` = EventType::Trade as a PLACEHOLDER until P1 adds EventType::Share (one-line change in Social.h) | P1 | asked |
| 4 | `Explanation::otherId` added to Human.h (v1.2): the victim or receiver of the chosen action. Additive: not saved, not hashed | P3 (P1/P4 informed) | CONTRACT CHANGE |
| 4 | `explanationText(h, &humans)` overload names the other person ("Steal from Edda"); the one-argument form still works | P3 (P4 informed) | done |
| 4 | SpatialGrid is owned by HumanSystem, rebuilt every tick, neighbour lists sorted by id so results never depend on bucket order | P3 | done |
| 4 | Steal = need gate (unmet hunger >= stealHungerMin 70) then traits/opportunity; a starving human (>= 90) steals whatever his traits; watchers count AGAINST | P3 | done |
| 4 | Theft cause = the thief's Hunger event only while hungerFlag is true, plus an optional grudge event. Never inferred | P3 | done |
| 4 | Contested victim: two thieves, one pack: the intent order (hash of tick,id) decides; the loser fails; items only move (conservation tested) | P3 | done |
| 4 | Share: giver keeps shareKeep 2 food and has hunger < 60; receiver has hunger >= 60 and no food. Liking (from memories) counts FOR, disliking AGAINST | P3 | done |
| 4 | Hoard = Forage that ignores "enough"; feasible only while unmet hunger < 50 and the pack is below carryMax 16 | P3 | done |
| 4 | Hoarding event: a hungry neighbour (hunger >= 70) sees a pack > 12; one event per hoarder per 30 days; witnesses get one bad memory | P3 | done |
| 4 | hoardTrustHit removed from Tuning.h (replaced by memSawHoardValence); unused constants theftChancePct and rumorSpreadChancePct stay until Day 5 | P3 | done |
| 4 | Theft frequency in a famine is far below the guide's band (about 0.5 per 100 days in the 100-seed loop, 61 thefts in 100 seeds x 120 days); calibration needs P2's real world | P3 | OPEN, Day 7 |
| 4 | No randomness anywhere in Day 4 code (the fifth `humanRng` stream is still missing) | P1 | asked |

## Phase 1 (2026-12-14): real world, A*, families, tuning (all under MSVC v145)
The old hashes above are history: the noise island (WorldGen), Ecology, A* walking and
populateFamilies change every run. New reference values (Release x64):
- runner (DemoSystem, seed 42, 365 days, pop 80): 0x02b7217976120218
- p3run seed 42, 365 days, pop 80 (Ecology regrowDays 10, families): 0x72f63dc5eca09c4b
- p3run DEMO seed 55, 180 days, pop 80: 0xc74289c7b4a14ad5 (16 thefts, 51 shares, 4 deaths)
Tuning changes: stealDesperate 90 -> 85 (at 80 the "too decent to steal" saint of SocialTest
steals at hunger 83, which the test forbids); foodRegrowDays = 10 (new). wStealHunger and
searchRadius were tried (3..6, 6..12) and had no effect on the theft count: thefts start when
unmet hunger crosses the "starving" threshold, so that threshold is the real knob.
