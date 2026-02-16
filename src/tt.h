#pragma once
#include "types.h"
#include "move.h"
#include <cstring>
#include <memory>

enum Bound : uint8_t {
    BOUND_NONE  = 0,
    BOUND_UPPER = 1,
    BOUND_LOWER = 2,
    BOUND_EXACT = BOUND_UPPER | BOUND_LOWER
};

struct TTEntry {
    uint32_t key32;   // Upper 32 bits of position key for verification
    uint16_t move16;  // Best move raw data
    int16_t value;    // Search value
    int16_t eval;     // Static evaluation
    uint8_t depth;    // Search depth
    uint8_t bound;    // Bound type
    uint8_t age;      // Generation for replacement
    uint8_t padding[2]; // Pad to 16 bytes

    Move move() const { return Move(move16); }

    void save(Key k, int v, Bound b, int d, Move m, int e, uint8_t g) {
        uint32_t k32 = (uint32_t)(k >> 32);
        // Preserve move if we don't have a new one
        if (m || k32 != key32)
            move16 = m.raw();
        // Only overwrite with deeper searches or different position
        if (b == BOUND_EXACT || k32 != key32 || d + 4 > depth || g != age) {
            key32 = k32;
            value = (int16_t)v;
            eval = (int16_t)e;
            depth = (uint8_t)d;
            bound = (uint8_t)b;
            age = g;
        }
    }
};

static_assert(sizeof(TTEntry) == 16, "TTEntry must be 16 bytes");

class TranspositionTable {
public:
    TranspositionTable() : table_(nullptr), size_(0), generation_(0) {}
    ~TranspositionTable() { delete[] table_; }

    void resize(size_t mb);
    void clear();
    void new_search() { generation_++; }

    TTEntry* probe(Key key, bool& found) const;
    uint8_t generation() const { return generation_; }
    int hashfull() const;

private:
    TTEntry* table_;
    size_t size_; // Number of entries
    uint8_t generation_;
};

extern TranspositionTable TT;
