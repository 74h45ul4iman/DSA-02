// MaxHeapNameIndexTest.cpp - Phase 4 structures: MaxHeap vs std::priority_queue (100k random ops),
// traced heap/hash/AVL operations give the same results as untraced ones, NameIndex finds everyone.
#include "doctest.h"
#include <queue>
#include <vector>
#include <string>
#include "core/dsa/MaxHeap.h"
#include "core/dsa/MinHeap.h"
#include "core/dsa/HashTable.h"
#include "core/dsa/AvlTree.h"
#include "core/humans/NameIndex.h"
#include "core/common/Rng.h"

using namespace tge;

namespace {
struct RefLess {   // std::priority_queue keeps the LARGEST on top: "x below y" when x comes later
    bool operator()(const HeapItem& x, const HeapItem& y) const {
        return x.key < y.key || (x.key == y.key && x.seq > y.seq);
    }
};
} // namespace

TEST_CASE("MaxHeap matches std::priority_queue over 100000 random ops") {
    Rng r(9001);
    MaxHeap h;
    std::priority_queue<HeapItem, std::vector<HeapItem>, RefLess> ref;
    int32_t seq = 0;
    for (int i = 0; i < 100000; ++i) {
        if (r.range(0, 9) < 6 || ref.empty()) {
            HeapItem it{r.range(0, 100), seq++, r.range(0, 1000)};   // many equal keys: tiebreak matters
            h.push(it);
            ref.push(it);
        } else {
            const HeapItem a = h.pop(), b = ref.top();
            ref.pop();
            CHECK(a.key == b.key);
            CHECK(a.seq == b.seq);
            CHECK(a.payload == b.payload);
        }
        REQUIRE(h.size() == ref.size());
        if (!ref.empty()) CHECK(h.peek().seq == ref.top().seq);
    }
}

TEST_CASE("MaxHeap children are never above their parent; tracing changes nothing") {
    Rng r(5);
    MaxHeap a, b;
    TraceSink t;
    for (int i = 0; i < 500; ++i) {
        HeapItem it{r.range(0, 100), i, i};
        a.push(it);
        b.push(it, &t);
    }
    for (int i = 0; i < 100; ++i) {
        const HeapItem x = a.pop(), y = b.pop(&t);
        CHECK(x.seq == y.seq);
    }
    REQUIRE(a.size() == b.size());
    for (size_t i = 0; i < a.size(); ++i) {
        CHECK(a.at(i).seq == b.at(i).seq);
        if (i > 0) CHECK(a.at((i - 1) / 2).key >= a.at(i).key);
    }
    int swaps = 0;
    for (size_t i = 0; i < t.size(); ++i)
        if (t[i].kind == TraceKind::SiftUp || t[i].kind == TraceKind::SiftDown) ++swaps;
    CHECK(swaps > 0);
}

TEST_CASE("MinHeap traced push/pop equals untraced push/pop") {
    Rng r(11);
    MinHeap a, b;
    TraceSink t;
    for (int i = 0; i < 2000; ++i) {
        if (r.range(0, 3) < 3 || a.empty()) {
            HeapItem it{r.range(0, 50), i, i};
            a.push(it);
            b.push(it, &t);
        } else {
            CHECK(a.pop().seq == b.pop(&t).seq);
        }
        REQUIRE(a.size() == b.size());
    }
    CHECK(t.size() > 2000);
}

TEST_CASE("HashTable::getTraced equals get, and the trace walks one real chain") {
    Rng r(3);
    HashTable<int> h;
    for (int i = 0; i < 3000; ++i) h.put(r.range(-100000, 100000), i);
    CHECK(h.resizeCount() > 0);
    for (int i = 0; i < 2000; ++i) {
        const int k = r.range(-100000, 100000);
        int a = -1, b = -1;
        TraceSink t;
        const bool fa = h.get(k, a), fb = h.getTraced(k, b, &t);
        CHECK(fa == fb);
        if (fa) CHECK(a == b);
        REQUIRE(t.size() >= 3);
        CHECK(t[1].a == (int32_t)h.bucketIndex(k));
        CHECK(t[t.size() - 1].kind == (fa ? TraceKind::Hit : TraceKind::Miss));
    }
    size_t live = 0;
    for (size_t b = 0; b < h.bucketCount(); ++b)
        for (int32_t i = h.bucketHead(b); i != -1; i = h.entryAt((size_t)i).next) ++live;
    CHECK(live == h.size());
}

TEST_CASE("AvlTree::findTraced equals find; accessors show a balanced tree") {
    Rng r(8);
    AvlTree<int64_t, int> t;
    for (int i = 0; i < 1000; ++i) t.insert(r.range(0, 5000), i);
    for (int i = 0; i < 1000; ++i) {
        const int64_t k = r.range(0, 5000);
        int a = -1, b = -1;
        TraceSink s;
        CHECK(t.find(k, a) == t.findTraced(k, b, &s));
        CHECK(a == b);
        CHECK((int)s.size() <= 2 * t.treeHeight() + 2);
    }
    // Every node: |balance| <= 1 and height = 1 + max(child heights).
    DynArray<int32_t> stack;
    stack.push_back(t.root());
    while (!stack.empty()) {
        const int32_t h = stack.back();
        stack.pop_back();
        if (h == -1) continue;
        CHECK(t.balanceOf(h) >= -1);
        CHECK(t.balanceOf(h) <= 1);
        const int hl = t.nodeHeight(t.left(h)), hr = t.nodeHeight(t.right(h));
        CHECK(t.nodeHeight(h) == 1 + (hl > hr ? hl : hr));
        stack.push_back(t.left(h));
        stack.push_back(t.right(h));
    }
}

TEST_CASE("NameIndex finds every human by name and reports unknown names as missing") {
    DynArray<Human> hs;
    const char* names[] = {"Edda", "Udo", "Tessa", "Fenn", "Ada", "Udo"};   // a duplicate name
    for (int i = 0; i < 6; ++i) {
        Human h;
        h.id = i;
        h.name = names[i];
        hs.push_back(h);
    }
    NameIndex idx;
    idx.update(hs);
    CHECK(idx.find(hs, "Edda") == 0);
    CHECK(idx.find(hs, "Udo") == 1);           // the first Udo
    CHECK(idx.find(hs, "Ada") == 4);
    CHECK(idx.find(hs, "Nobody") == -1);
    CHECK(idx.table().size() == 5);
    Human late;
    late.id = 6;
    late.name = "Mira";
    hs.push_back(late);
    idx.update(hs);
    TraceSink t;
    CHECK(idx.find(hs, "Mira", &t) == 6);
    CHECK(t[t.size() - 1].kind == TraceKind::Hit);
}
