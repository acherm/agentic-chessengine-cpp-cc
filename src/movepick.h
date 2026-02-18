#pragma once
#include "position.h"
#include "movegen.h"
#include "move.h"

// History heuristic table
struct SearchHistory {
    int table[COLOR_NB][SQUARE_NB][SQUARE_NB];

    void clear() {
        std::memset(table, 0, sizeof(table));
    }

    int get(Color c, Move m) const {
        return table[c][m.from()][m.to()];
    }

    void update(Color c, Move m, int bonus) {
        int& entry = table[c][m.from()][m.to()];
        // Gravity: scale bonus and cap
        entry += bonus - entry * abs(bonus) / 16384;
    }
};

// Capture history table indexed by [piece][to_square][captured_piece_type]
struct CaptureHistory {
    int table[PIECE_NB][SQUARE_NB][PIECE_TYPE_NB];

    void clear() { std::memset(table, 0, sizeof(table)); }

    int get(Piece pc, Square to, PieceType captured) const {
        return table[pc][to][captured];
    }

    void update(Piece pc, Square to, PieceType captured, int bonus) {
        int& entry = table[pc][to][captured];
        entry += bonus - entry * abs(bonus) / 16384;
    }
};

// Continuation history: indexed by [prev_piece][prev_to][cur_piece][cur_to]
struct ContinuationHistory {
    int table[PIECE_NB][SQUARE_NB][PIECE_NB][SQUARE_NB];

    void clear() { std::memset(table, 0, sizeof(table)); }

    int get(Piece prev_pc, Square prev_to, Piece cur_pc, Square cur_to) const {
        return table[prev_pc][prev_to][cur_pc][cur_to];
    }

    void update(Piece prev_pc, Square prev_to, Piece cur_pc, Square cur_to, int bonus) {
        int& entry = table[prev_pc][prev_to][cur_pc][cur_to];
        entry += bonus - entry * abs(bonus) / 16384;
    }
};

class MovePicker {
public:
    enum Stage {
        TT_MOVE,
        GENERATE_CAPTURES,
        GOOD_CAPTURES,
        GENERATE_KILLERS,
        KILLERS,
        GENERATE_QUIETS,
        QUIET_MOVES,
        BAD_CAPTURES,
        DONE
    };

    MovePicker(const Position& pos, Move ttMove, Move killer1, Move killer2,
               Move countermove, const SearchHistory& history,
               const CaptureHistory* cap_history = nullptr,
               const ContinuationHistory* cont_history = nullptr,
               Piece prev_piece = NO_PIECE, Square prev_to = SQ_A1,
               const ContinuationHistory* cont_history_2 = nullptr,
               Piece prev2_piece = NO_PIECE, Square prev2_to = SQ_A1);

    // For quiescence search (captures only, with optional capture history)
    MovePicker(const Position& pos, Move ttMove, const CaptureHistory* cap_history = nullptr);

    Move next_move();

private:
    void score_captures();
    void score_quiets();
    ScoredMove* pick_best(ScoredMove* begin, ScoredMove* end);

    const Position& pos_;
    Move tt_move_;
    Move killers_[2];
    Move countermove_;
    const SearchHistory* history_;
    const CaptureHistory* capture_history_;
    const ContinuationHistory* cont_history_;
    const ContinuationHistory* cont_history_2_;
    Piece prev_piece_;
    Square prev_to_;
    Piece prev2_piece_;
    Square prev2_to_;
    Stage stage_;
    bool qsearch_;

    MoveList captures_;
    MoveList quiets_;
    Move bad_captures_[MAX_MOVES];
    int bad_cap_count_ = 0;
    int bad_cap_idx_ = 0;
    int cap_idx_;
    int quiet_idx_;
    int killer_idx_;
};
