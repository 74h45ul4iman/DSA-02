// UnionFindTest.cpp - path compression + union by rank, counters, trace invariance.
#include "doctest.h"
#include "core/dsa/UnionFind.h"
#include "core/viz/TraceSink.h"

using namespace tge;

TEST_CASE("union-find merges and compresses") {
    UnionFind uf;
    uf.reset(8);
    CHECK(uf.sets() == 8);
    CHECK(uf.unite(0, 1) >= 0);
    CHECK(uf.unite(2, 3) >= 0);
    CHECK(uf.unite(1, 3) >= 0);
    CHECK(uf.connected(0, 3));
    CHECK_FALSE(uf.connected(0, 4));
    CHECK(uf.sets() == 5);
    CHECK(uf.unite(0, 3) == -1);          // already together
    // build a two-level tree (union by rank), then compress a leaf up to the root
    UnionFind chain;
    chain.reset(8);
    chain.unite(0, 1); chain.unite(2, 3); chain.unite(0, 2);   // rank-2 root 0
    chain.unite(4, 5); chain.unite(6, 7); chain.unite(4, 6);   // rank-2 root 4
    chain.unite(0, 4);                                        // rank-3 root 0, parent[4]=0
    const int root = chain.find(0);
    CHECK(chain.parent(7) != root);       // leaf still two hops away
    chain.find(7);
    CHECK(chain.parent(7) == root);       // path compression flattened the leaf
    CHECK(chain.compressions > 0);
    CHECK(chain.unions == 7);
}

TEST_CASE("union-find tracing never changes the result") {
    UnionFind a, b;
    a.reset(16); b.reset(16);
    TraceSink sink;
    for (int i = 0; i + 1 < 16; i += 2) { a.unite(i, i + 1); b.unite(i, i + 1, &sink); }
    for (int i = 0; i < 16; ++i) CHECK(a.find(i) == b.find(i));
    CHECK(a.sets() == b.sets());
    CHECK(sink.size() > 0);
}
