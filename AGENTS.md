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
