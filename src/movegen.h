#pragma once
#include "position.h"
#include "move.h"

enum GenType { ALL_MOVES, CAPTURES, QUIETS, EVASIONS };

struct MoveList {
    ScoredMove moves[MAX_MOVES];
    int count = 0;

    void add(Move m) {
        moves[count++] = {m, 0};
    }

    ScoredMove* begin() { return moves; }
    ScoredMove* end() { return moves + count; }
    const ScoredMove* begin() const { return moves; }
    const ScoredMove* end() const { return moves + count; }
    int size() const { return count; }
};

// Generate all pseudo-legal moves, then caller filters with is_legal()
void generate_moves(const Position& pos, MoveList& list, GenType type = ALL_MOVES);

// Generate legal moves only
void generate_legal_moves(const Position& pos, MoveList& list);

// Perft
uint64_t perft(Position& pos, int depth);
uint64_t perft_divide(Position& pos, int depth);
