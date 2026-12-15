// Navigation.cpp - see Navigation.h. Pseudocode line numbers in the trace calls match
// data/pseudocode/bfs.txt, dijkstra.txt and astar.txt.
#include "core/navigation/Navigation.h"
#include "core/dsa/MinHeap.h"
#include "core/dsa/Queue.h"

namespace tge {
namespace nav {

namespace {

constexpr int INF = 0x3fffffff;
const int DX[4] = {0, 1, 0, -1};   // up, right, down, left (fixed order = deterministic ties)
const int DY[4] = {-1, 0, 1, 0};

void fill(DynArray<int>& a, size_t n, int v) {
    a.resize(n);
    for (size_t i = 0; i < n; ++i) a[i] = v;
}

// Walks came[] back from the goal; the path excludes the start. Cost = sum of entered tiles.
void buildPath(const World& w, const DynArray<int>& came, int start, int goal, PathResult& r,
               TraceSink* trace) {
    DynArray<int> rev;
    for (int at = goal; at != start; at = came[(size_t)at]) rev.push_back(at);
    r.path.clear();
    r.cost = 0;
    for (size_t k = rev.size(); k-- > 0;) {
        const TileCoord c = tileAt(w, rev[k]);
        r.path.push_back(c);
        r.cost += w.moveCost(c);
        if (trace) trace->add(TraceKind::PathNode, 4, rev[k]);
    }
    r.found = true;
}

bool canEnter(const World& w, TileCoord c) { return w.contains(c) && w.passable(c); }

// Shared body of Dijkstra (useHeuristic = false) and A* (true).
PathResult bestFirst(const World& w, TileCoord from, TileCoord to, bool useHeuristic, TraceSink* trace) {
    PathResult r;
    if (!w.contains(from) || !canEnter(w, to)) return r;
    if (from == to) { r.found = true; return r; }

    const size_t V = (size_t)w.width() * (size_t)w.height();
    DynArray<int> g, came;
    fill(g, V, INF);
    fill(came, V, -1);
    const int start = tileIndex(w, from), goal = tileIndex(w, to);

    // key = f in the high bits, h in the low 20 bits: ties on f prefer the tile nearer the goal;
    // the heap's seq (= tile index here) breaks any remaining tie. Dijkstra: h = 0, key = g.
    auto keyOf = [](int f, int h) { return ((int64_t)f << 20) | (int64_t)h; };

    MinHeap open;
    g[(size_t)start] = 0;
    const int h0 = useHeuristic ? heuristic(from, to) : 0;
    open.push(HeapItem{keyOf(h0, h0), start, start});
    r.pushes = 1;
    r.maxFrontier = 1;
    if (trace) trace->add(TraceKind::Push, 1, start, 0, h0);

    while (!open.empty()) {
        const HeapItem top = open.pop();
        const int cur = top.payload;
        const TileCoord cc = tileAt(w, cur);
        const int hCur = useHeuristic ? heuristic(cc, to) : 0;
        if (keyOf(g[(size_t)cur] + hCur, hCur) != top.key) continue;   // stale entry (lazy deletion)
        if (trace) trace->add(TraceKind::Pop, 3, cur, g[(size_t)cur], g[(size_t)cur] + hCur);
        ++r.expanded;
        if (cur == goal) { buildPath(w, came, start, goal, r, trace); return r; }
        if (trace) trace->add(TraceKind::Expand, 5, cur, g[(size_t)cur]);

        for (int d = 0; d < 4; ++d) {
            const TileCoord n{(int16_t)(cc.x + DX[d]), (int16_t)(cc.y + DY[d])};
            if (!canEnter(w, n)) continue;
            const int ni = tileIndex(w, n);
            const int g2 = g[(size_t)cur] + w.moveCost(n);
            if (g2 >= g[(size_t)ni]) continue;
            g[(size_t)ni] = g2;
            came[(size_t)ni] = cur;
            const int hn = useHeuristic ? heuristic(n, to) : 0;
            open.push(HeapItem{keyOf(g2 + hn, hn), ni, ni});
            ++r.pushes;
            if ((int)open.size() > r.maxFrontier) r.maxFrontier = (int)open.size();
            if (trace) trace->add(TraceKind::Push, 7, ni, g2, g2 + hn);
        }
    }
    return r;   // goal unreachable
}

} // namespace

int heuristic(TileCoord a, TileCoord b) {
    const int dx = a.x > b.x ? a.x - b.x : b.x - a.x;
    const int dy = a.y > b.y ? a.y - b.y : b.y - a.y;
    return (dx + dy) * 1;   // * minimum moveCost (Grass/Beach = 1)
}

PathResult bfs(const World& w, TileCoord from, TileCoord to, TraceSink* trace) {
    PathResult r;
    if (!w.contains(from) || !canEnter(w, to)) return r;
    if (from == to) { r.found = true; return r; }

    const size_t V = (size_t)w.width() * (size_t)w.height();
    DynArray<int> came;
    fill(came, V, -2);                          // -2 = not seen yet
    const int start = tileIndex(w, from), goal = tileIndex(w, to);

    Queue<int> q;
    q.push(start);
    came[(size_t)start] = -1;
    r.pushes = 1;
    r.maxFrontier = 1;
    if (trace) trace->add(TraceKind::Enqueue, 1, start);

    while (!q.empty()) {
        const int cur = q.pop();
        if (trace) trace->add(TraceKind::Dequeue, 3, cur);
        ++r.expanded;
        if (cur == goal) { buildPath(w, came, start, goal, r, trace); return r; }
        const TileCoord cc = tileAt(w, cur);
        for (int d = 0; d < 4; ++d) {
            const TileCoord n{(int16_t)(cc.x + DX[d]), (int16_t)(cc.y + DY[d])};
            if (!canEnter(w, n)) continue;
            const int ni = tileIndex(w, n);
            if (came[(size_t)ni] != -2) continue;
            came[(size_t)ni] = cur;
            q.push(ni);
            ++r.pushes;
            if ((int)q.size() > r.maxFrontier) r.maxFrontier = (int)q.size();
            if (trace) trace->add(TraceKind::Enqueue, 7, ni);
        }
    }
    return r;
}

PathResult dijkstra(const World& w, TileCoord from, TileCoord to, TraceSink* trace) {
    return bestFirst(w, from, to, false, trace);
}

PathResult astar(const World& w, TileCoord from, TileCoord to, TraceSink* trace) {
    return bestFirst(w, from, to, true, trace);
}

void multiSourceBfs(const World& w, const DynArray<TileCoord>& sources, DynArray<int>& out) {
    const size_t V = (size_t)w.width() * (size_t)w.height();
    fill(out, V, -1);
    Queue<int> q;
    for (size_t i = 0; i < sources.size(); ++i) {
        if (!w.contains(sources[i])) continue;
        const int s = tileIndex(w, sources[i]);
        if (out[(size_t)s] != -1) continue;
        out[(size_t)s] = 0;
        q.push(s);
    }
    while (!q.empty()) {
        const int cur = q.pop();
        const TileCoord cc = tileAt(w, cur);
        for (int d = 0; d < 4; ++d) {
            const TileCoord n{(int16_t)(cc.x + DX[d]), (int16_t)(cc.y + DY[d])};
            if (!canEnter(w, n)) continue;
            const int ni = tileIndex(w, n);
            if (out[(size_t)ni] != -1) continue;
            out[(size_t)ni] = out[(size_t)cur] + 1;
            q.push(ni);
        }
    }
}

} // namespace nav
} // namespace tge
