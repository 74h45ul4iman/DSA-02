// SortingTest.cpp — merge sort & heap sort vs std::sort on 100k random ints + stability.
#include "doctest.h"
#include <vector>
#include <algorithm>
#include "core/dsa/Sorting.h"
#include "core/dsa/DynArray.h"
#include "core/common/Rng.h"

namespace {
bool lessInt(const int& a, const int& b) { return a < b; }
struct Rec { int key; int idx; };
bool lessKey(const Rec& a, const Rec& b) { return a.key < b.key; }
}

TEST_CASE("mergeSort matches std::sort on 100000 random ints") {
    tge::Rng r(1);
    tge::DynArray<int> a;
    std::vector<int> v;
    for (int i = 0; i < 100000; ++i) { int x = r.range(-1000000, 1000000); a.push_back(x); v.push_back(x); }
    tge::mergeSort(a, lessInt);
    std::sort(v.begin(), v.end());
    REQUIRE(a.size() == v.size());
    for (size_t i = 0; i < v.size(); ++i) CHECK(a[i] == v[i]);
}

TEST_CASE("heapSort matches std::sort on 100000 random ints") {
    tge::Rng r(2);
    tge::DynArray<int> a;
    std::vector<int> v;
    for (int i = 0; i < 100000; ++i) { int x = r.range(-1000000, 1000000); a.push_back(x); v.push_back(x); }
    tge::heapSort(a, lessInt);
    std::sort(v.begin(), v.end());
    REQUIRE(a.size() == v.size());
    for (size_t i = 0; i < v.size(); ++i) CHECK(a[i] == v[i]);
}

TEST_CASE("mergeSort is stable (equal keys keep original order)") {
    tge::Rng r(3);
    tge::DynArray<Rec> a;
    for (int i = 0; i < 20000; ++i) a.push_back(Rec{r.range(0, 50), i});
    tge::mergeSort(a, lessKey);
    for (size_t i = 0; i + 1 < a.size(); ++i) {
        CHECK(a[i].key <= a[i + 1].key);
        if (a[i].key == a[i + 1].key) CHECK(a[i].idx < a[i + 1].idx);
    }
}

TEST_CASE("sorting empty and single-element arrays is safe") {
    tge::DynArray<int> e;
    tge::mergeSort(e, lessInt);
    tge::heapSort(e, lessInt);
    CHECK(e.empty());
    tge::DynArray<int> s; s.push_back(42);
    tge::mergeSort(s, lessInt);
    tge::heapSort(s, lessInt);
    CHECK(s[0] == 42);
}

namespace {
// Replays a sort trace on a copy using positions only (what the Lens Sorting view does).
std::vector<int> replayMerge(std::vector<int> cur, const tge::TraceSink& t) {
    std::vector<int> snap;
    int lo = 0;
    for (size_t k = 0; k < t.size(); ++k) {
        const tge::TraceStep& s = t[k];
        if (s.kind == tge::TraceKind::Visit) { lo = s.a; snap.assign(cur.begin() + s.a, cur.begin() + s.c); }
        if (s.kind == tge::TraceKind::Write) cur[(size_t)s.a] = snap[(size_t)(s.b - lo)];
    }
    return cur;
}
std::vector<int> replayHeap(std::vector<int> cur, const tge::TraceSink& t) {
    for (size_t k = 0; k < t.size(); ++k)
        if (t[k].kind == tge::TraceKind::Swap) std::swap(cur[(size_t)t[k].a], cur[(size_t)t[k].b]);
    return cur;
}
} // namespace

TEST_CASE("Sorting trace: traced == untraced (result and stats), and replaying the trace rebuilds the sorted array") {
    tge::Rng r(8642);
    for (int round = 0; round < 300; ++round) {
        const int n = r.range(0, 200);
        std::vector<int> v((size_t)n);
        for (int i = 0; i < n; ++i) v[(size_t)i] = r.range(0, 40);      // many duplicates
        tge::DynArray<int> m1, m2, h1, h2;
        for (int x : v) { m1.push_back(x); m2.push_back(x); h1.push_back(x); h2.push_back(x); }
        tge::DsaStats sm1, sm2, sh1, sh2;
        tge::TraceSink tm, th;
        tge::mergeSort(m1, lessInt, &sm1);
        tge::mergeSort(m2, lessInt, &sm2, &tm);
        tge::heapSort(h1, lessInt, &sh1);
        tge::heapSort(h2, lessInt, &sh2, &th);
        std::vector<int> want = v;
        std::sort(want.begin(), want.end());
        for (int i = 0; i < n; ++i) {
            REQUIRE(m1[(size_t)i] == want[(size_t)i]);
            REQUIRE(m2[(size_t)i] == want[(size_t)i]);
            REQUIRE(h1[(size_t)i] == want[(size_t)i]);
            REQUIRE(h2[(size_t)i] == want[(size_t)i]);
        }
        CHECK(sm1.comparisons == sm2.comparisons);
        CHECK(sm1.swaps == sm2.swaps);
        CHECK(sh1.comparisons == sh2.comparisons);
        CHECK(sh1.swaps == sh2.swaps);
        CHECK(replayMerge(v, tm) == want);
        CHECK(replayHeap(v, th) == want);
        size_t swapsTraced = 0;
        for (size_t k = 0; k < th.size(); ++k) swapsTraced += th[k].kind == tge::TraceKind::Swap;
        CHECK(swapsTraced == sh2.swaps);                             // every counted swap is in the trace
        size_t cmpMerge = 0, cmpHeap = 0;
        for (size_t k = 0; k < tm.size(); ++k) cmpMerge += tm[k].kind == tge::TraceKind::Compare;
        for (size_t k = 0; k < th.size(); ++k) cmpHeap += th[k].kind == tge::TraceKind::Compare;
        CHECK(cmpMerge == sm2.comparisons);                          // the counters count exactly the traced comparisons
        CHECK(cmpHeap == sh2.comparisons);
    }
}
