// RingBuffer.h - hand-written fixed-capacity circular buffer that OVERWRITES the oldest entry when full.
// Purpose: the per-human ActionLog (the last 16 decisions) shown by the DSA Lens Actions view.
// Design: slots live in a DynArray allocated once (capacity never changes). head_ = slot of the OLDEST
//         entry, count_ = how many slots are in use. The next write goes to slot (head_ + count_) % cap.
//         When the buffer is full that slot IS head_, so the oldest entry is overwritten and head_ moves
//         on by one. No element is ever moved; only two indices change.
//         at(i) = i-th oldest (0 = oldest, size-1 = newest); slot(k) = raw slot k (for drawing the circle).
// Trace (optional, never changes results): push writes Write (line 2, a = slot, b = 1 if it overwrote)
//         then, if it overwrote, Evict (line 3, a = slot); lines = data/pseudocode/ring.txt.
// Complexity: push O(1); popOldest O(1); at/slot O(1); memory O(capacity), fixed.
// Who uses it: HumanSystem (ActionLog), gui/lens ActionsView, tests/unit/RingBufferTest.cpp.
// Idea from: none beyond the textbook circular queue.
#pragma once
#include <cstddef>
#include <utility>
#include "core/dsa/DynArray.h"
#include "core/viz/TraceSink.h"

namespace tge {

template <typename T>
class RingBuffer {
    DynArray<T> slots_;
    size_t cap_ = 0;
    size_t head_ = 0;          // slot of the oldest entry
    size_t count_ = 0;         // slots in use (<= cap_)
    unsigned long long writes_ = 0;   // pushes since construction (never wraps in practice)

public:
    explicit RingBuffer(size_t capacity = 16) : cap_(capacity ? capacity : 1) { slots_.resize(cap_); }

    size_t capacity() const { return cap_; }
    size_t size() const { return count_; }
    bool empty() const { return count_ == 0; }
    bool full() const { return count_ == cap_; }
    size_t head() const { return head_; }                              // oldest slot
    size_t nextWrite() const { return (head_ + count_) % cap_; }       // where the next push goes
    unsigned long long writes() const { return writes_; }

    // Returns the slot that was written.
    size_t push(T v, TraceSink* trace = nullptr) {
        const size_t s = nextWrite();
        const bool overwrite = full();
        slots_[s] = std::move(v);
        if (overwrite) head_ = (head_ + 1) % cap_;
        else ++count_;
        ++writes_;
        if (trace) trace->add(TraceKind::Write, 2, (int)s, overwrite ? 1 : 0);
        if (trace && overwrite) trace->add(TraceKind::Evict, 3, (int)s);   // head moved past the overwritten slot
        return s;
    }

    // Removes and returns the oldest entry. Precondition: !empty().
    T popOldest() {
        T v = std::move(slots_[head_]);
        head_ = (head_ + 1) % cap_;
        --count_;
        return v;
    }

    void clear() { head_ = 0; count_ = 0; }

    const T& at(size_t i) const { return slots_[(head_ + i) % cap_]; }   // 0 = oldest
    const T& newest() const { return at(count_ - 1); }
    const T& slot(size_t k) const { return slots_[k]; }                  // raw slot (may be stale if unused)
    bool slotUsed(size_t k) const { return ((k + cap_ - head_) % cap_) < count_; }
};

} // namespace tge
