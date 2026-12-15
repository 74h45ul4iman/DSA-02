# FINISH PLAN (FINAL): The God Experiment

Solo build · 1-3 days · Windows + Visual Studio 2022 + Claude Code · MFC required · graded on report + live demo

> **Agent (Claude Code or any other coding agent), read this first.** This file is the plan. Keep it
> in the repo root as `FINISH_PLAN.md`. Two agents take turns on this repo, so **read `STATUS.md`
> before anything else** and follow the handoff protocol in **section 13**. Rules are in `AGENTS.md`
> (section 4). Work **one phase at a time, in order**. Every phase ends with a green build, passing
> tests and a commit, and the app must be demoable after every commit. Never leave `main` broken.
> When time runs out, the unfinished things must be **absent**, never half-working.

---

## 0. The idea

One window, **split exactly in half**.

- **Left half, "The World":** a dark, pixel-art island where ~80 people live, eat, share, steal and
  die, with a narrator feed in a deadpan documentary voice.
- **Right half, "The DSA Lens":** a clean **white whiteboard with light-blue diagrams**. Pause, click
  anything on the left (person, event, tile) and the right shows the **real data structures in
  memory** behind it: the person's record, their event **linked list**, their **family tree**, the
  **cause graph**, the **hash table** bucket they live in, their node in the **AVL** wealth tree, the
  **heaps**, the A* search. Algorithms **animate step by step** with **pseudocode highlighted line by
  line**. **Everything is clickable**: a name opens that person, an event opens its causes, an
  ancestor opens the ancestor, with Back/Forward via our own **stack**.

The proposal promised **Graphs, Trees, Hash Maps, Priority Queues (Min/Max Heaps)**. All four must be
visible in the Lens. That is non-negotiable.

Why this stands out: every other project in the class is a tool (records, booking, triage,
calculator). Ours is a living system, and the right screen proves the DSA is real and understood.

## 1. Repo state (checked 2026-12-12 on `github.com/Yaascine/DSA-proj`)

**Done and tested (do not rewrite):**
- `core/dsa/`: DynArray, HashTable, MinHeap, LinkedList, Queue, AvlTree, Graph, Sorting (merge + heap
  sort), DsaStats. Hand-written, 100k-op randomized tests vs std.
  - `LinkedList` is pool-based with integer **handles**: public `head() tail() next(h) prev(h) value(h)`.
  - `HashTable`: separate chaining via index links, dense entries, `bucketOf(k)`, `bucketCount()`.
  - `AvlTree`: node pool is private, so it **needs read-only accessors**.
- `core/sim/`: deterministic `Simulation` (step/run/pushCommand/stateHash/snapshot), command `Queue`,
  `Scheduler` (MinHeap, key = (tick, seq)), 4 RNG streams, `WealthMetrics.h`, headless `runner`.
- `core/history/`: event log; **cause graph** (`Graph`, in-edges for reverse BFS);
  **`eventsFor(id)` returns the person's real `LinkedList<EventId>`**; `traceRoots`, `chain`;
  Narrator/Grammar; obituaries.
- `core/persistence/`: JSON save/load. `core/humans/`: needs, utility AI with `Explanation`
  ("why"), 24-slot `Memory` with eviction, Steal/Share/Hoard with witnesses + cause links,
  `SpatialGrid` (owned by HumanSystem, rebuilt each tick), `parent[2]` fields, `PopulationGen`,
  templates, `p3run`. `tools/SeedHunt`. CI on Linux. ~123 tests pass (README wrongly says 57).

**Not done:**
- `World::generate()` is a placeholder (random noise; ~160,000 food so nobody starves).
- `findPath()` returns `{}`. Humans move with greedy `stepToward()` (HumanSystem.cpp ~l.89).
- Fire/flood never spread. No `gui/`. Never compiled with MSVC.
- Daily actions are not stored. The starting population has **no parents**, so a family tree would be
  empty.

## 2. Time reality and tiers

You have **1-3 days**. Tiers are strict. **MUST** = the demo and the grade. Do MUST completely
before touching SHOULD.

| Tier | Phase | Content | Hours |
|---|---|---|---|
| MUST | 0 | MSVC build + tests green, hashes match Linux | 1-2 |
| MUST | 1 | Real world (FastNoiseLite), BFS/Dijkstra/A* with traces, 3-generation families | 4-5 |
| MUST | 2 | Split window + left half (map, controls, feed, selection) | 4-5 |
| MUST | 3 | Lens framework (white canvas, tabs, step controls, pseudocode, clickable nodes, Back/Forward stack) + Home, Person, Events, Family, Causes | 6-8 |
| MUST | 4 | Lens: Hash, Wealth (AVL), Heaps (min + max), Path race. Covers the proposal's 4 techniques | 4-5 |
| MUST | 5 | Code freeze → seed → zip → clean-PC test → backup video → report | 3-4 |
| SHOULD | 6 | Lens: Actions (ring buffer), Memory, Grid, Sorting race | 3-4 |
| NICE | 7 | Complexity Lab (live big-O chart), Wildfire + God Mode, polish | rest |

**Under 24 hours left?** Minimum path: 0 → 1 (worldgen + A* + families) → 2 → 3 (Home, Person,
Events, Family) → 4 (Hash, Wealth, Heaps) → 5. Nothing else.

**CUT, do not build:** romance/affairs, new birth or aging rules, leader/embezzlement work,
experiment runner, weather/seasons, path cache, rumor tracker, relationship-graph viewer, presentation
automation, dockable panes, draggable splitter, threads, flood.

---

## 3. Design spec (binding)

### 3.1 Layout (exact)
```
+------------------------------------+------------------------------------+
| ▶ ❚❚ ⏭  1x 5x 20x   Day 143 · 74 alive| ◀ ▶  Home › Edda #23 › Events       |  44px
|------------------------------------|------------------------------------|
|                                    | Home Person Events Family Causes   |  36px tabs
|                                    | Hash Wealth Heaps Path (…)         |
|                                    |------------------------------------|
|          MAP (dark, pixel art)     |                                    |
|          zoom · pan · click        |          DIAGRAM (white)           |
|                                    |                                    |
|                                    |------------------------------------|
|                                    | 1  while queue not empty           |  pseudocode
|                                    | 2 ▸  e = queue.dequeue()           |  7 lines
|------------------------------------|------------------------------------|
| NARRATOR FEED (newest first)       | |◀ ◀  ▶ Play  ▶ ▶|  step 4/11  ·  1x|  44px
| Day 140 · Edda took 3 bread …      | History::traceRoots · O(V+E) · visited 6 · queue max 3 |  facts 32px
+------------------------------------+------------------------------------+
```
- Split at **exactly `clientWidth / 2`**, fixed, 1px divider. Recompute on `WM_SIZE`. Min window
  1280×720; start maximised. Test everything at **1280×720** (classroom projectors).
- Tabs only for views that exist. Tabs that don't apply to the current selection are dimmed.

### 3.2 Left half: "The World" (dark)

| Token | Hex | Use |
|---|---|---|
| `wBg` | `#14161A` | background |
| `wPanel` | `#1C1F24` | toolbar, feed |
| `wLine` | `#2E333B` | dividers |
| `wText` | `#E6E1D6` | text |
| `wDim` | `#8C8A84` | secondary |
| `wSel` | `#D9A441` | selected human ring |
| `wGood / wBad / wInfo` | `#7FB069 / #C8553D / #5B8FB9` | feed dots: share/rescue · theft/death · rumor/water |

- Map: Kenney **Tiny Town + Tiny Farm** 16×16 CC0 sprites (`data/sprites/`, credited in `CREDITS.md`),
  loaded with MFC `CImage`. Terrain baked once into a cached bitmap (variant = `hash(x,y) % n`), only
  changed tiles re-baked. Integer zoom 1-4× (`StretchBlt` + `COLORONCOLOR`), wheel zoom around the
  cursor, drag pan, culling, double buffer, `OnEraseBkgnd` → TRUE.
- Humans: character sprite (fallback: 6px circle with dark outline); selected = `wSel` ring; the
  selected person's family members get a faint ring when the Family tab is open (left and right linked).
- Dark title bar on Windows 11: `DwmSetWindowAttribute(DWMWA_USE_IMMERSIVE_DARK_MODE)`.
- Feed: `Day N · sentence`, coloured dot, newest first; click → select actor + open Events at that node.

### 3.3 Right half: "The DSA Lens" (white + light blue)

Draw the right half with **GDI+** (built into Windows: `gdiplus.lib`) for anti-aliased lines,
alpha fills and smooth text. GDI alone can't do 50% opacity cleanly.

| Token | Value | Use |
|---|---|---|
| `lBg` | `#FFFFFF` | canvas |
| `lNode` | `#8EC5F0` at **50% alpha** (≈ `#C6E2F7` on white) | every node / cell fill |
| `lStroke` | `#4A90C8`, 1.5px, anti-aliased | node borders, arrows, edges |
| `lText` | `#1B2733` | labels, values |
| `lDim` | `#6B7C8F` | field names, `null`, indices |
| `lCurrent` | `#2F7DC1` solid fill + white text | the current animation step (one at a time) |
| `lVisited` | `#8EC5F0` at 100% | visited / done |
| `lEmpty` | `#B8C7D6` dashed 1px | null pointers, empty slots, dead people |
| `lPointer` | `#E8A33D` | ONLY pointer labels: `head`, `tail`, `root`, `top`, `you are here` |
| `lRule` | `#E3EAF2` | panel separators, pseudocode background |

**Rules that keep it clean:**
- One diagram at a time; ≤ 12 nodes visible (window around the selected node, `… 14 more` markers).
- Nodes: rounded rect radius 4, padding 8, 1.5px `lStroke`; text centred; numbers in a mono font.
- Edges: straight or one right-angle bend; arrowheads 6px; no crossings in trees; never overlap labels.
- Only blues + the single orange pointer colour. No red/green on the right. No gradients, shadows,
  glow, emoji or icons inside diagrams.
- Typography: `Segoe UI` 13pt body, `Segoe UI Semibold` 15pt titles, **`Cascadia Mono`** 12pt for
  numbers/handles/pseudocode (bundle the font file, SIL OFL licence; load with `AddFontResourceEx`;
  fallback `Consolas`).
- Every view has an **empty state sentence**, e.g. *"Pause the world and click a person."*
- 8px spacing grid; 16px canvas margins.

### 3.4 Interaction (identical in every view)
- Clicking the map while running **auto-pauses** and opens **Person**.
- **Every node in every diagram is clickable** (hover: `lStroke` 2.5px + hand cursor + tooltip):
  person node → Person view; event node → Causes; ancestor → that person's Family; heap/AVL/hash
  entry → that person. One shared hit-test: the drawing helper registers each node's rect + target.
- **Back / Forward** (◀ ▶, Alt+←/→, mouse back button) implemented with our hand-written **`Stack`**
  (two stacks: back and forward). Breadcrumb shows the path. The Home view shows the current stack
  depth: it's a data structure too.
- Step controls: `|◀  ◀  ▶Play  ▶  ▶|`, step `i/n`, speed 0.5×/1×/2×. Keys: Space play/pause world (left
  focus) or animation (right focus), `←/→` step, `1-9` tabs, `Esc` clear, `P` path mode, `F` find person
  (opens Hash with the search box), `+/-` Lens zoom (125% "projector mode").
- Pseudocode strip: 5-8 lines of the algorithm the view runs, **current line highlighted** in sync
  with the trace step (text files in `data/pseudocode/*.txt`, one per algorithm). `C` toggles it.

### 3.5 Self-review loop (mandatory for every GUI task)
`TheGodExperiment.exe --shot out.png --size 1280x720 --seed S --days N [--select ID] [--view family] [--step K]`
runs headless to that day, selects, opens the view, advances the animation, renders the full client
area, saves the PNG (`CImage::Save`) and exits. After every GUI change: shoot → open the PNG with the Read
tool → check exact 50/50 split, alignment to the 8px grid, clipped/overlapping text, ≤12 nodes,
contrast, no dead tabs, readability at 1280×720 → fix → re-shoot. Keep good shots in `docs/screenshots/`.

### 3.6 MFC controls (mandatory: the teacher must see real MFC)
Use real MFC classes everywhere a standard control fits, styled to the theme. Custom drawing is
only for the map and the Lens diagrams.

| Where | MFC class |
|---|---|
| App, main window, panes | `CWinApp`, `CFrameWnd`, `CWnd` children (`CWorldPane`, `CLensPane`) |
| Menu bar: File (New world, Save, Load, Exit), View (tabs, projector zoom), Help (About) | `CMenu` |
| Left toolbar: run, pause, step, speed | `CMFCToolBar` (or `CToolBar`) with Fluent icons |
| Status bar: Day · alive · stateHash · FPS | `CStatusBar` |
| Lens tabs | `CMFCTabCtrl` (or owner-draw `CTabCtrl`) |
| Back / Forward / step controls | `CMFCButton` (flat, themed) |
| Find-person box | `CEdit` (with cue banner "Find a person…") |
| Narrator feed | owner-draw `CListCtrl` (report view, coloured dot column) |
| Obituary, About, Save/Load messages | modeless `CDialog` / `CFileDialog` |
| Timer, input | `SetTimer` / `OnTimer`, message maps (`ON_WM_LBUTTONDOWN`, `ON_WM_MOUSEWHEEL` …) |

Q&A line: *"Window, menus, toolbar, status bar, tabs, lists, dialogs and all message handling are
MFC. The DSA diagrams are custom-drawn inside MFC windows, because no standard control can draw a
linked list or an AVL tree."*

---

## 4. `AGENTS.md` + `CLAUDE.md` (create both in the repo root)

The rules live in **`AGENTS.md`** (many coding agents read this file by convention). **`CLAUDE.md`**
contains only these two lines, so Claude Code loads the same rules:
```markdown
# CLAUDE.md
@AGENTS.md
```
If the other agent doesn't read `AGENTS.md` automatically, start its session with the prompt in
section 13.4, which tells it to.

`AGENTS.md`, verbatim:

```markdown
# AGENTS.md: rules for every agent on this repo
Project: The God Experiment (C++20 DSA course project, MFC GUI on Windows). Plan: FINISH_PLAN.md.
Two agents take turns. STATUS.md is the shared memory. FINISH_PLAN.md section 13 is the protocol.

0. START of every session: read STATUS.md, then FINISH_PLAN.md, then run `git status` and
   `git log --oneline -15`. If git disagrees with STATUS.md, trust git and fix STATUS.md first.
   END of every task: update STATUS.md (section 13.2 format) and commit it with the code.
1. Work only on the current phase of FINISH_PLAN.md. Small steps; commit after each green step.
2. Determinism: single thread; only our Rng streams; no rand()/random_device/chrono in sim logic;
   no unordered_map iteration; tiebreakers on every ordering; integer sim state.
3. core/ NEVER includes <windows.h>, <afx*.h>, <gdiplus.h> or any Win32/MFC header.
4. The GUI never mutates sim state: it reads Snapshot/const accessors and pushes Commands.
5. Graded DSA is hand-written: core/dsa (incl. new Stack, MaxHeap, ring buffer), BFS/Dijkstra/A*,
   reverse BFS on the cause graph, family-tree traversal, spatial grid. Never std::priority_queue,
   std::map, std::unordered_map, std::set, std::stack or any library for these.
6. The DSA Lens shows ONLY real data read from live structures (real handles, buckets, indices,
   counters). Never invented or example data. Missing data → empty state.
7. TraceSink recording never changes results: tracing on/off must give identical results and the
   same stateHash (tested).
8. Third-party code allowed ONLY: doctest, nlohmann/json, FastNoiseLite, Kenney CC0 sprites,
   Fluent UI System Icons (MIT, PNG), Cascadia Mono (OFL), Windows GDI+.
9. Never weaken or delete existing tests to make them pass. Fix the code.
10. After every task: build Release x64, run tests, paste the REAL output (last ~20 lines).
11. Every new file: header comment = purpose, big-O, who uses it, and "Idea from: <source>" if a
    reference in FINISH_PLAN.md section 8 influenced it. Plain classes, no clever templates,
    no raw new/delete outside core/dsa containers.
12. GUI: after each visual change run --shot at 1280x720, Read the PNG, critique vs FINISH_PLAN.md
    section 3, fix, re-shoot BEFORE saying done.
13. Never force-push or rewrite history. Commit messages: "Phase N: what changed".
14. Only ONE agent works on the repo at a time. Never start a session while another agent is running.
15. When Yasin says "handoff now" (or you sense you are near your limit), STOP the current edit at
    a safe point and do the handoff in FINISH_PLAN.md section 13.3 immediately.
16. MFC is mandatory: window, menus, toolbar, status bar, tabs, buttons, edit box, list and dialogs
    use real MFC classes (FINISH_PLAN.md section 3.6). Only diagrams and the map are custom-drawn.
```

## 5. One-time setup on the Windows PC (Yasin, ~30 min)

1. **Visual Studio 2022 Community**: workload *Desktop development with C++* + components
   **"C++ MFC for latest v143 build tools (x86 & x64)"** and **"C++ CMake tools for Windows"**.
2. Git for Windows, Node.js LTS, Claude Code.
3. `git clone https://github.com/Yaascine/DSA-proj.git` → copy this file in as `FINISH_PLAN.md`.
4. Launch Claude Code from **"x64 Native Tools Command Prompt for VS 2022"**.
5. **Skills, from Anthropic's official repos only** (third-party skills run with your permissions):
   ```
   /plugin marketplace add anthropics/claude-code
   /plugin install frontend-design@claude-code-plugins
   /plugin marketplace add anthropics/skills
   /plugin install document-skills@anthropic-agent-skills
   ```
   `frontend-design` is for web UI: apply its principles; section 3 here wins on conflicts.
   `document-skills` contains **docx** for the report.
6. Each session: use the start prompt in section 13.4 (the same prompt for either agent).
7. First session only: create `AGENTS.md`, `CLAUDE.md` and `STATUS.md` (template in 13.2) and commit
   them before any code.

---

## 6. The DSA Lens views (all real data, all clickable)

| # | Tab | Opens when | Diagram | Animation + pseudocode | Proves | Tier |
|---|---|---|---|---|---|---|
| 0 | **Home** | start / Esc | **Live system map**: one box per structure in the running sim (`Event log: LinkedList ×80 · 1,204 nodes`, `Cause graph: 1,204 V / 1,630 E`, `Name index: HashTable 128 buckets · load 0.62`, `Scheduler: MinHeap 37`, `Wealth: AVL h=7`, `Nav stack depth 3`), arrows for "who uses what". Click a box → its view | counters tick live while the world runs | the architecture is real | MUST |
| 1 | **Person** | click human | One large **record node** `Human #23 · Edda`: identity, needs (thin blue bars), traits, skills, inventory, action. Linked chips: **parents, children, partner, last 3 events** (clickable). **"Why?" table** from `Explanation` (`what · value × weight = contribution`, chosen + runner-up) | none | struct/record; utility sum | MUST |
| 2 | **Events** | Person → / feed click | The person's **real doubly linked list**: `[h:12 │ Day 40 · Hunger]` ⇄ … with `head`/`tail` pointer labels and dashed `null` ends; wraps into rows | walk head→tail (`node = head; while node ≠ null …`); click node → Causes | LinkedList (pool + handles), O(k) | MUST |
| 3 | **Family** | Person → | **Family tree**: ancestors upward (2 parents, 4 grandparents…), children downward, selected person centred; dead = dashed `lEmpty` + `†year` | BFS over `parent[]` links with the queue row shown; click anyone → their Person/Family; dead → Obituary panel | Tree / DAG traversal, BFS | MUST |
| 4 | **Causes** | Event click | Cause graph around the event, **layered left→right** (roots left); queue row + visited set below | reverse BFS via traced `History::traceRoots`, ends "Root: Hunger, Day 3"; click event → its actor | Graph (adjacency lists) + Queue + BFS, O(V+E) | MUST |
| 5 | **Hash** | `F` search box / Person → | Bucket column `0..m-1` (window around target), chain of entries, formula `hash("Edda") & (m−1) = 37`, load factor, resize count | probe: hash → bucket → walk chain comparing keys → hit/miss | HashTable, chaining, O(1) avg | MUST |
| 6 | **Wealth** | Person → | **AVL tree** of `(wealth, id)`; each node shows key, height, balance; selected person in `lCurrent`; **Top-5 richest** list | search path root→node; reverse in-order for top-5; counter "rotations so far" | AVL balance, O(log n) | MUST |
| 7 | **Heaps** | tab | Toggle **Min-heap: event scheduler** `(tick, seq)` / **Max-heap: hungriest first** `(hunger, id)`; each shown as **array row + tree** (`i → 2i+1, 2i+2`) | push/pop with sift-up/sift-down swaps step by step; click entry → person | Priority queues, Min AND Max, O(log n) | MUST |
| 8 | **Path** | `P` + two tiles | Three side-by-side mini-grids: **BFS / Dijkstra / A\***, explored tiles + path; table `expanded · cost · heap pushes · max heap` | expansion replayed in sync; pseudocode of A* | MinHeap, BFS, Dijkstra, A*, heuristic | MUST |
| 9 | **Actions** | Person → | **Ring buffer** of last 16 actions: circle of 16 slots, `head`/`tail` indices | step the world one tick → watch the write pointer move/overwrite | circular queue, O(1) | SHOULD |
| 10 | **Memory** | Person → | 24-slot fixed array of memories with keep-score bars; lowest marked "next to evict" | new memory arrives → min-score scan → eviction | bounded array, eviction policy | SHOULD |
| 11 | **Grid** | Person → | 8×8-tile spatial-grid cells over a map crop; cells touched by `nearby(pos,r)` | cell scan in order; humans found listed (clickable) | spatial hashing O(cells+k) vs O(n) | SHOULD |
| 12 | **Sorting** | tab | Population by wealth as bars; **merge sort vs heap sort** side by side | comparisons/swaps counters race | O(n log n), stability | SHOULD |
| 13 | **Complexity Lab** | tab | Live line chart from **our counters**: hash `get` vs linear scan, AVL search vs list scan, A* vs BFS expansions, as n grows (n = 10…80 people, 50 random paths) | runs on button press, headless, draws when done | big-O measured, not claimed | NICE |

A view that isn't finished has **no tab**. No dead tabs, ever.

## 7. Architecture for the Lens (core stays pure)

- **`core/viz/TraceSink.h`**: `struct TraceStep { int kind; int line; int a, b, c; }` +
  `DynArray<TraceStep>`. Kinds: `Visit, Enqueue, Dequeue, Compare, Probe, Hit, Miss, Push, Pop, Swap,
  SiftUp, SiftDown, Expand, PathNode, Rotate, Write, Evict`. `line` = pseudocode line to highlight.
- Algorithms take an **optional `TraceSink* trace = nullptr`**: `bfs/dijkstra/astar`,
  `History::traceRoots`, `HashTable::getTraced`, `AvlTree::findTraced`, `MinHeap/MaxHeap push/pop`,
  `SpatialGrid::nearby`, `Family::ancestorsBfs`, sorting functions. With `nullptr` → identical behaviour.
  **Test:** results and `stateHash` identical with tracing on/off.
- **New hand-written structures (core/dsa, with 100k-op randomized tests vs std like the others):**
  - `Stack.h` (DynArray-backed): Lens Back/Forward history.
  - `MaxHeap.h` (or `MinHeap` with a comparator flag; keep it readable): "hungriest first".
  - `RingBuffer.h` (fixed capacity, head/count, overwrite oldest): `ActionLog` per human.
- **Read-only accessors** (const, tested): `AvlTree::root/left/right/key/height`;
  `MinHeap::size/at(i)`; `HashTable::bucketHead(b)/entryNext(i)/entryKey(i)/resizeCount`;
  `SpatialGrid::cellOf/cellSize`; `Memory` slot scores.
- **`NameIndex`**: `HashTable<nameHash → HumanId>` built at spawn/birth, so the hash table does a
  real job (Find-person box).
- **`ActionLog`**: written by HumanSystem each tick. Diagnostics only: **not hashed, not saved**
  (documented, like existing stats counters).
- **Wealth AVL**: reuse `WealthMetrics.h`'s tree if it persists, else build on tab open and say so in
  the facts strip (`built on open · 80 inserts · 23 rotations`).
- **GUI side** (`gui/lens/`): `LensPane` (header, tabs, pseudocode strip, controls, facts, nav stacks),
  one class per view `draw(Gdiplus::Graphics&, RectF, const LensState&)` + `buildTrace(...)`, and
  `LensDraw.h`, the **only** place that draws nodes/edges/labels/pointers and registers hit-rects.
  Layout helpers: `layoutList` (wrap rows), `layoutBinaryTree` (in-order x, depth y),
  `layoutTree` (tidy tree, Reingold–Tilford idea), `layoutLayers` (longest-path layering for the cause
  graph, left→right).

---

## 8. Open-source and references: use what's built

**IMPORT** = used directly (ungraded parts only). **IDEA** = read, then write our own; never copy.
Credit each used row in the file header (`// Idea from: …`) and in the report References.

| Source | Licence | Mode | Phase | Use for | Do NOT |
|---|---|---|---|---|---|
| **FastNoiseLite** (github.com/Auburn/FastNoiseLite; web preview to tune) | MIT | IMPORT | 1 | `Cpp/FastNoiseLite.h`, OpenSimplex2 + FBm elevation/moisture | FastNoise2 |
| **Kenney Tiny Town + Tiny Farm** (kenney.nl) | CC0 | IMPORT | 2 | 16×16 terrain, trees, houses, characters | mix pixel scales |
| **Fluent UI System Icons** (github.com/microsoft/fluentui-system-icons) | MIT | IMPORT | 2-3 | PNG icons for toolbar/Lens buttons (play, pause, step, back, forward, search, home) at 20px, tinted per half | use icons inside diagrams |
| **Cascadia Mono / Code** (github.com/microsoft/cascadia-code) | SIL OFL 1.1 | IMPORT | 3 | mono font for numbers + pseudocode (ship font + licence file) | rename/modify the font |
| **Windows GDI+** (`gdiplus.lib`, part of Windows) | system | IMPORT | 3 | anti-aliasing, 50% alpha fills, smooth text on the Lens | Direct2D (more setup) |
| **nlohmann/json, doctest** | MIT | IMPORT (in repo) | all | as pinned | upgrade now |
| **Red Blob Games: terrain from noise + island shaping** | article; code Apache-2.0 | IDEA | 1 | noise → biome, radial falloff, redistribution | copy JS |
| **Red Blob Games: Intro to A\* + Implementation of A\*** | article; code Apache-2.0 | IDEA | 1, 4 | frontier/came_from/cost_so_far; visited-tile visuals; tie-breaking | `std::priority_queue` |
| **VisuAlgo** (visualgo.net), **USFCA DS Visualizations** (cs.usfca.edu/~galles/visualization) | web tools | IDEA | 3-6 | step pacing, one change per step, pseudocode line highlight, pointer labels | copy assets/code |
| **Reingold–Tilford tidy trees** (1981) / **Buchheim et al.** linear-time variant | papers | IDEA | 3-4 | family-tree and AVL layout aesthetics (parents centred over children, no crossings). A simple in-order layout is enough for the AVL | heavy general graph layout |
| **Sugiyama-style layered drawing** (longest-path layering only) | textbook idea | IDEA | 3 | cause graph left→right by depth | crossing minimisation (overkill) |
| **PyTorchFire** (arXiv 2502.18738), **WARP-CA** (arXiv 2407.02613) | papers | IDEA | 7, report | wildfire spread = product of vegetation, dryness, wind, slope | their code |
| **Generative Agents**, Park et al. 2023 (arXiv 2304.03442) | paper | IDEA (used) | report, Memory view | recency + importance + relevance memory scoring (our integer version) | LLMs/embeddings |
| **Utility AI / IAUS** (Dave Mark; Game AI Pro: Graham, Lewis) | articles | IDEA (used) | report, Person view | considerations + response curves | rebuild engine |
| **Sovereign** (github.com/CodeByBryant/Sovereign) | MIT | IDEA | 2 | cached terrain layer; overlay hotkeys | port TS |
| **Curvature** (github.com/apoch/curvature) | see repo | IDEA, optional | 3 | layout of utility considerations → the "Why?" table | integrate |
| **v0id-core/civilization-sim** | see repo | IDEA, optional | 1 | scarcity drives behaviour → make food scarce | its learning brain |
| Graphviz, OGDF, Azgaar FMG, Cell2Fire, pathfinding libs, colony-sim engines, Dear ImGui | various | SKIP | none | external binary / GPL / Voronoi not grid / replaces graded code / breaks MFC | none |

Licence notes to re-check when downloading: Cascadia (OFL file must ship with the font), Fluent icons
(MIT notice in `CREDITS.md`), Curvature/civilization-sim (ideas only, so no licence needed).

---

## 9. Phases

### Phase 0: Windows build green (MUST, 1-2 h)
- [ ] `cmake -B build -G "Visual Studio 17 2022" -A x64` → Release build → `ctest`.
- [ ] Fix MSVC errors/warnings in `core/` + `tests/` without behaviour change; `/W4 /utf-8`.
- [ ] `runner --seed 42 --days 365 --pop 80` and `p3run` hashes must equal those in
      `docs/p3_decisions.md`. If not, find and fix the cause (evaluation order, int/size_t, tiebreak).
- [ ] Commit "Phase 0: MSVC build + tests green".

### Phase 1: World, navigation, families (MUST, 4-5 h)
1. [ ] Add FastNoiseLite (pin release tag in a comment + README).
2. [ ] Rewrite `World::generate()` (floats only here, store uint8): island elevation (FBm − radial
       falloff), moisture noise, temperature = latitude − elevation, biome table, fertility/vegetation,
       resources with **real scarcity**. Read Red Blob terrain articles first. ASCII preview flag; pick
       2-3 good seeds.
3. [ ] Food regrowth `ISystem` in `core/world/` (absorb `tools/P3Ecology.h` if it already does this) with
       `consumed/regrowth/godmode` totals + invariant test.
4. [ ] `core/navigation/`: `bfs`, `dijkstra`, `astar` on our MinHeap/Queue (4-neighbour, Manhattan × min
       cost, ties (f, h, index)), returning path + expanded + heap pushes + max heap, optional `TraceSink`;
       `multiSourceBfs` distance field. `World::findPath` → A*; replace `stepToward` with path following.
5. [ ] **3-generation population** in `PopulationGen` (population RNG, deterministic): founders
       (grandparents, many already dead), their children (parents), grandchildren; `parent[2]` set;
       ages consistent (parent ≥ 18 years older); partners adults. Dead ancestors are `Human` records with
       `alive=false` and a `Death` event at a negative tick ("before the experiment"). Check History accepts
       negative ticks; if not, use tick 0 with a `PREHISTORY` flag. Narrator obituaries must work for them.
6. [ ] `core/humans/Family.{h,cpp}`: `ancestorsBfs(id, maxDepth, trace)`, `children(id)` (index built
       once: HashTable or DynArray of lists, our structures).
7. [ ] `TraceSink` + tests (trace on/off identical). Tests: same seed → same tiles; Dijkstra == A* cost
       on 1000 pairs; BFS == Dijkstra on uniform cost; no path or human on impassable tiles; invariant;
       family validation (no cycles, parents older, everyone ≤ 2 parents).
8. [ ] Re-tune `Tuning.h` with `p3run`/`seedhunt`: a 180-day run has thefts, shares, a few deaths, not
       extinction. Save the seed in `data/scenarios/demo.json` and the hashes in `docs/p3_decisions.md`.
9. [ ] Commit "Phase 1: real world, A*, families, traces".

### Phase 2: Split window + The World (MUST, 4-5 h)
1. [ ] `gui/CMakeLists.txt`: `set(CMAKE_MFC_FLAG 1)` (static MFC), `WIN32` exe, `UNICODE`, link
       `tge_core` + `gdiplus`. `CMAKE_MSVC_RUNTIME_LIBRARY = MultiThreaded$<$<CONFIG:Debug>:Debug>` for
       **all** targets (else LNK2038). Post-build copies `data/` and fonts next to the exe; exe locates them
       via `GetModuleFileName`.
2. [ ] Shell: `CWinApp` + `CFrameWnd` (no Doc/View) + `CWorldPane | CLensPane`, exact 50/50, divider,
       `Theme.h`, GDI+ startup/shutdown, font loading, dark title bar, `--shot`. Add the MFC menu bar,
       toolbar and status bar from section 3.6 now.
3. [ ] Map: sprites, cache, integer zoom, pan, culling, double buffer.
4. [ ] Humans + `SetTimer` loop (1×/5×/20×), Run/Pause/Step, Day/alive count. Responsive at 20×.
5. [ ] Selection (auto-pause), feed (click → select + Events). Shoot at 1280×720, fix, commit.

### Phase 3: Lens framework + first views (MUST, 6-8 h)
1. [ ] New DSA: `Stack.h` (+ randomized test vs `std::stack` in the test only).
2. [ ] `LensPane`: white GDI+ canvas, header with ◀ ▶ (two Stacks) + breadcrumb, tabs, pseudocode strip,
       step controls with animation timer replaying traces, facts strip, keyboard map, `+/-` projector zoom.
3. [ ] `LensDraw.h`: node, edge, arrow, pointer label, dashed null, bar, hit-rect registry + hover.
       Layout helpers (list, binary tree, tidy tree, layers).
4. [ ] Views: **Home** → **Person** → **Events** → **Family** → **Causes**, each with pseudocode file,
       empty state, clickable nodes, `--shot --view` check at 1280×720. One commit per view.

### Phase 4: The proposal's four techniques complete (MUST, 4-5 h)
1. [ ] Accessors + `NameIndex` + **Hash** view (Find-person box).
2. [ ] AVL accessors + **Wealth** view (search path, top-5, rotations).
3. [ ] `MaxHeap.h` (+ randomized test) + **Heaps** view (min scheduler / max hungriest toggle; array + tree;
       sift animations).
4. [ ] **Path** view (3-way race + table).
5. [ ] Check: Home lists all four techniques with live numbers. Commit "Phase 4: graphs, trees, hash maps, heaps in the Lens".

### Phase 5: Freeze, package, video, report (MUST; never skip)
1. [ ] **Code freeze.** `seedhunt` → pick the demo seed; dry-run section 10 and confirm: a theft with a
       good "why", an event with a ≥3-step cause chain, a person with a 3-level family tree incl. a dead
       ancestor, a death with an obituary.
2. [ ] Release x64 → `dist/TheGodExperiment/` (exe, `data/`, fonts, `CREDITS.md`, licences) → zip. Run it on a
       clean Windows machine/Windows Sandbox **and at 1280×720**.
3. [ ] **Backup video** (Win+G) of the full demo; laptop + USB.
4. [ ] **Report (.docx via docx skill)**, 12-16 pages, 11pt, real numbers and screenshots only:
       1 Title/team/course · 2 Abstract · 3 Concept + screenshot of the split screen · 4 Architecture
       (core vs GUI, Snapshot/Command, tick order, TraceSink, why the Lens can't change the sim) ·
       5 **Proposal techniques → where they live**: Graphs (cause graph, tile graph, family), Trees (AVL,
       family tree), Hash Maps (NameIndex, history index), Priority Queues (min scheduler, max hungriest,
       A* frontier), each with Lens screenshot · 6 Full data-structure table (structure, use, why chosen,
       ops + big-O, test) · 7 Algorithms (BFS/Dijkstra/A* with race numbers; reverse BFS; family BFS; hash
       probing; AVL rotations; heap sifts; utility formula; memory eviction) · 8 Determinism (RNG streams,
       stateHash, MSVC = clang, trace-neutral test) · 9 Testing (counts, randomized vs-STL method, pasted
       summary) · 10 Limitations (honest) + "results come from our model's own rules; they say nothing about
       real societies" · 11 References (section 8 rows used) · Appendix: test output.
5. [ ] Commit "Phase 5: release + report"; GitHub Release with the zip.

### Phase 6: More Lens views (SHOULD, stop anytime)
`RingBuffer.h` + ActionLog + **Actions** → **Memory** → **Grid** → **Sorting**. One commit each, each with tests
for new core code. After any of these, rebuild the zip and re-record only if the demo changes.

### Phase 7: Extras (NICE)
**Complexity Lab** chart (GDI+ lines, real counters) → **Wildfire** `ISystem` (spread = 25 × vegetation ×
dryness × wind factors, burnt tiles lose vegetation/food, blocks movement, Flee via multi-source BFS; tests)
+ small **God Mode** menu (start fire, add food, edit trait via Commands) → save/load buttons → README update,
delete stray `1.py`.

---

## 10. Demo script (7 min · rehearse twice · 1280×720)

1. Split screen open. "Left: a deterministic C++ world. Right: the data structures behind it, live."
   Home view counters ticking.
2. Run 5× for ~10 s, narrator feed scrolls. Pause.
3. **Hand the mouse to the teacher: "Pick anyone."** Their pick opens **Person**; read the "Why?" numbers.
4. **Events**: Play: walk the real linked list; point at handles, `head`, `tail`, `null`.
5. Click a Theft node → **Causes**: reverse BFS animates with the queue row; ends at the root.
6. Click the thief's parent → **Family**: BFS up the tree; click the dead grandfather → obituary. Press ◀ ◀
   to come back: "that's our stack."
7. `F` → type a name → **Hash** probe. **Wealth**: AVL path + top-5. **Heaps**: max-heap hungriest; pop one.
8. `P` → two far tiles → **Path**: "same cost, A* expands fewer nodes." Read the numbers.
9. 20 s in `core/dsa/LinkedList.h`: "these handles are the numbers you just saw."
10. Close: obituary of someone who died in this run.
If anything fails live, switch to the backup video at once.

## 11. Q&A cheat sheet (learn in your own words)

- **Is the Lens real?** It reads live structures through const accessors; animations replay traces recorded
  by the real algorithms; tracing doesn't change the stateHash (tested).
- **Linked list with handles?** Pool-based, no raw pointers, handles survive save/load; O(1) append/remove,
  O(k) walk.
- **Family: tree or graph?** Each person has two parents, so ancestry is a DAG; we traverse it with BFS over
  parent links, O(V+E) of the visited part; drawn as a tree per person.
- **Back/Forward?** Two stacks: visiting pushes onto back and clears forward; Back pops back and pushes
  forward. O(1).
- **Hash table?** Separate chaining, power-of-two buckets (`hash & (m−1)`), resize at load 0.75, dense entry
  array → deterministic iteration. O(1) average, O(n) worst.
- **Min and Max heap?** Same array tree, opposite comparison; O(log n) push/pop; ties broken by seq/id so
  order is deterministic.
- **AVL vs BST?** Height ≤ ~1.44 log₂ n; sorted inserts would make a BST a list. Key (wealth, id) for ties.
- **BFS vs Dijkstra vs A\*?** BFS optimal for uniform costs; Dijkstra for non-negative costs; A* = Dijkstra +
  admissible heuristic (Manhattan × min cost) → same cost, fewer expansions (show the numbers).
- **Cause graph false causation?** Edges only when a rule passes a cause id explicitly; never inferred from timing.
- **Ring buffer / memory?** Fixed memory, O(1) writes; memory evicts the lowest keep-score of 24 slots, O(24).
- **Spatial grid?** `nearby` checks touching cells only: O(cells + k) instead of O(n).
- **Determinism?** Same seed + commands → same FNV-1a stateHash; save/load mid-run → same hash; same on
  MSVC and clang; CI checks every push.

## 12. Emergency rules

- Static MFC fights > 45 min → "Use MFC in a Shared DLL" + ship the redistributable DLLs.
- GDI+ issue → plain GDI with solid `#C6E2F7` fills (looks the same without alpha).
- Sprites slow → flat terrain colours. Clean beats broken.
- Fonts fail to load → Consolas / Segoe UI (system fonts).
- A Lens view messy → fewer nodes (window of 8), fewer labels, never more colours.
- A view not done in its time box → **remove its tab**.
- Tuning breaks the story → `p3run` switches + seed choice; never hard-code events.
- Commit before risky changes; broken > 30 min → `git revert`.
- Commit under your own name: the git log shows who built the project.

---

## 13. Multi-agent handoff protocol (Claude Code ⇄ second agent)

Yasin switches between Claude Code and a second coding agent when one hits its usage limit.
Neither agent remembers anything between sessions. **The repo is the only memory**: `STATUS.md`
(what's true right now), git history (what changed) and this plan (what to do). If those three are
always current, either agent can continue within 2 minutes.

### 13.1 Rules
1. **One agent at a time.** Both work in the same folder on the same PC; never run them together.
2. **`STATUS.md` is updated at the end of every task** (not only every phase). Limits run out
   mid-phase, so per-phase updates would lose hours of context.
3. **Commit often.** A finished, green task = commit (code + STATUS.md together). A task stopped
   mid-way: commit with the message `WIP Phase N: <task> (builds: yes/no)` so nothing lives only in
   the working tree.
4. **Never trust memory over evidence.** The new agent verifies STATUS.md against `git log`,
   `git status` and a real build + test run before continuing.
5. `FINISH_PLAN.md` is never edited by agents (except fixing a factual error, with a note in STATUS.md
   Decisions). Progress is tracked in STATUS.md only, so there's one source of truth.
6. Keep STATUS.md short (under ~150 lines). Older "Session log" entries are condensed into one line each.

### 13.2 `STATUS.md` template (create on the first session; keep this exact structure)

```markdown
# STATUS: The God Experiment
Last updated: <YYYY-MM-DD HH:MM> by <Claude Code | Agent 2>   ·   Commit: <short hash>

## Now
- Phase: <N: name>   ·   Task: <task number + name from FINISH_PLAN.md>
- State: <DONE | IN PROGRESS | BLOCKED>
- Build: <green | red: reason>   ·   Tests: <passed/total>   ·   Last --shot: <path or n/a>
- **Next step (exact):** <one concrete action the next agent does first, e.g.
  "In gui/lens/LensFamilyView.cpp, finish layoutTree() for >2 ancestor levels, then run
  --shot --view family --select 23">

## Progress (tick only when built + tested + committed)
- [x] Phase 0: MSVC build green
- [ ] Phase 1: 1.1 FastNoiseLite · 1.2 worldgen · 1.3 regrowth · 1.4 navigation · 1.5 families · 1.6 Family.cpp · 1.7 tests · 1.8 tuning
- [ ] Phase 2: shell · map · humans+timer · selection+feed
- [ ] Phase 3: Stack · LensPane · LensDraw · Home · Person · Events · Family · Causes
- [ ] Phase 4: Hash · Wealth · MaxHeap+Heaps · Path
- [ ] Phase 5: freeze+seed · zip+clean PC · video · report
- [ ] Phase 6: Actions · Memory · Grid · Sorting
- [ ] Phase 7: Complexity Lab · Wildfire · God Mode · README

## In progress / uncommitted work
- Files touched: <list>
- What works: <…>   ·   What doesn't yet: <…>

## Known issues (open)
- <bug, where, how to reproduce>

## Decisions (append-only, one line each)
- <date> <agent>: <decision + why>  (e.g. "Wealth AVL built on tab open; WealthMetrics tree isn't persistent")

## Key facts
- Demo seed: <S>   ·   stateHash (runner --seed S --days 180 --pop 80): <0x…>
- Build: `cmake --build build --config Release`   ·   Tests: `ctest --test-dir build -C Release`
- Shot: `build\gui\Release\TheGodExperiment.exe --shot out.png --size 1280x720 --seed S --days 60`

## Session log (newest first, one line each)
- <date> <agent>: <what was done> (commits <a1b2c3..d4e5f6>)
```

### 13.3 End-of-session handoff (when the limit is near, or Yasin says "handoff now")
1. Stop at a safe point: finish the current function or revert the half-written edit.
2. Build + run tests. Record the real result (green/red + counts) in STATUS.md, even if red.
3. Fill **Now**, **In progress**, **Known issues**; write a precise **Next step** that names the file,
   the function and the command to verify.
4. Add one line to **Session log** and any new **Decisions**.
5. `git add -A && git commit -m "Phase N: <task> + STATUS handoff"` (or the `WIP …` message if not green).
6. Reply to Yasin with exactly: phase/task, build/test state, next step, commit hash.

If an agent gets cut off before doing this, the next agent runs the **recovery** in 13.4 step 2.

### 13.4 Start-of-session prompt (Yasin pastes the same text into either agent)
```
You are continuing a project another agent was working on. Do this in order:
1. Read STATUS.md, then AGENTS.md, then FINISH_PLAN.md (sections 2, 3, 9, 13 at least).
2. Run: git status, git log --oneline -15, then build Release x64 and run the tests.
   If there are uncommitted changes or the build/tests disagree with STATUS.md, that is
   RECOVERY: inspect `git diff`, decide whether to finish or revert the half-done work, fix
   STATUS.md to match reality, and commit "Recovery: STATUS synced" before anything else.
3. Tell me in 5 lines: current phase/task, build/test state, what you will do next.
4. Continue from STATUS.md "Next step". Follow AGENTS.md rules and the section 13 protocol.
   Update STATUS.md and commit after every finished task.
```

### 13.5 Handoff prompt (Yasin pastes this when switching away)
```
Handoff now. Follow FINISH_PLAN.md section 13.3 exactly: stop at a safe point, build and test,
update STATUS.md (Now, Next step, In progress, Known issues, Decisions, Session log), commit,
and reply with phase/task, build/test state, next step and the commit hash.
```

### 13.6 Phase checkpoint (in addition to per-task updates)
At the end of each phase, the agent also:
- runs the full test suite + the determinism check (two runs, same hash) and pastes the counts into
  STATUS.md;
- takes `--shot` screenshots of every view built so far into `docs/screenshots/phase<N>/`;
- if the demo changed, re-runs the Phase 5 dry run (once Phase 5 exists);
- commits `"Phase N complete: <summary>"` and pushes to GitHub (`git push`), so a copy exists off
  the PC.
