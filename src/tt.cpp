#include "tt.h"
#include <cstring>

TranspositionTable TT;

void TranspositionTable::resize(size_t mb) {
    delete[] table_;
    size_ = (mb * 1024 * 1024) / sizeof(TTEntry);
    // Round down to power of 2 for fast modulo
    size_t s = 1;
    while (s * 2 <= size_) s *= 2;
    size_ = s;
    table_ = new TTEntry[size_];
    clear();
}

void TranspositionTable::clear() {
    if (table_)
        std::memset(table_, 0, size_ * sizeof(TTEntry));
    generation_ = 0;
}

TTEntry* TranspositionTable::probe(Key key, bool& found) const {
    TTEntry* entry = &table_[key & (size_ - 1)];
    found = (entry->key32 == (uint32_t)(key >> 32));
    return entry;
}

int TranspositionTable::hashfull() const {
    int cnt = 0;
    for (size_t i = 0; i < 1000 && i < size_; ++i)
        if (table_[i].key32 != 0 && table_[i].age == generation_)
            cnt++;
    return cnt;
}
