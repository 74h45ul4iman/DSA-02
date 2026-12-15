# Attribute registry (P3)

Rule: every attribute must change somewhere AND be read by a mechanism. If not, delete it.
Ranges are 0..100 unless noted. "Status" says what exists TODAY (after Day 4) and what is planned.
Every attribute is written through `Human::setAttr` (the single clamp). Attribute numbers come from `enum class Attr`
in `core/humans/Human.h`; selectors 0..3 (hunger, health, wealth, happiness) are P1's original EditAttribute numbers.

| Attribute | Changes when | Read by | Status |
|---|---|---|---|
| hunger | +hungerPerTick per day; falls when eating | Eat, Forage (unmet hunger), Hunger event, health loss | ACTIVE (Day 3) |
| thirst | +thirstPerTick per day; falls when drinking | Drink, health loss | ACTIVE (Day 3) |
| health | -starveDamage while hunger or thirst is 100; +regen while both are low | death check | ACTIVE (Day 3); fire/flood/violence damage planned |
| energy | -exertionCost per walking/foraging action; +restGain per Rest | Rest | ACTIVE (Day 3); "work speed" planned |
| stress | famine, fire, flood, being robbed, scandal | decision noise, aggression | PLANNED (Day 4+); nothing writes or reads it yet |
| greed | slow drift from success/scarcity | Steal (+), Hoard (+), Share (-); Embezzle planned | ACTIVE (Day 4, read only; drift planned) |
| empathy | slow drift from kindness/trauma | Share (+), Steal (-), Hoard (-); Rescue planned | ACTIVE (Day 4, read only; drift planned) |
| aggression | anger events | Revenge | PLANNED (Fight is not a separate action; violence happens inside Revenge) |
| honesty | slow drift | Steal (-: dishonesty counts FOR stealing); lying in gossip, Embezzle planned | ACTIVE (Day 4, read only); gossip use PLANNED (Day 5) |
| ambition | success/failure | leader election, Work | PLANNED (Day 6) |
| jealousy | partner near others, rival success | gossip about rival, infidelity reaction | PLANNED (partly romance) |
| loyalty | shared hardship | Share with kin/partner, Revenge for kin | PLANNED |
| laziness | slow drift | Forage (counts AGAINST), later Work vs Rest | ACTIVE (Day 3, read only; drift planned) |
| sociability | slow drift | Socialize, gossip frequency | PLANNED (Day 5) |
| intelligence | fixed (inherits) | lie detection, ledger audits | PLANNED (Day 5-6) |
| foraging | should grow with practice | Forage yield (1..forageMax) | ACTIVE (Day 3, read only; growth with practice NOT built yet) |
| fighting | grows with practice | Revenge outcome | PLANNED |
| anger | events | action utilities (Revenge) | PLANNED |
| loneliness | falls when socializing | Socialize utility | PLANNED |
| romanticDrive | age-based | Court eligibility | PLANNED, cuttable (romance is cut first) |
| wealth | derived every tick: food + 2*wood + 3*stone | P1 wealth index / Gini | ACTIVE (derived; not a mechanism) |
| happiness | P1 legacy | nothing yet | candidate for deletion (needs P1's OK: selector 3 must stay stable) |

Day 4 adds no attribute. It adds MEMORY (Human::memory[24], already saved and hashed) which is the source of opinions:
`HumanSystem::opinion(humans, who, about, now)` and `reputation(humans, who, now)` are derived from memories and never
stored. Reputation = (average opinion of the observers who hold one + 100) / 2, 50 if nobody does.

Deleted (no mechanism): sadness, female (Day 1); farming, creativity and the Farm action (Day 3, decision D3).

Death cause numbers (must match Narrator::deathCause; `deathCauseName()` in Human.h gives the words):
0 starvation, 1 old age, 2 fire, 3 flood, 4 sickness, 5 violence (narrator says "a feud"), 6 exposure,
7 thirst (the narrator needs "case 7"; until P1 adds it, a thirst death reads "misadventure").

Attributes that are still PLANNED are allowed for now because Days 4-6 add their mechanisms. If one has no
mechanism by the Day 11 feature freeze, delete it.
