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
               Move countermove, const SearchHistory& history);

    // For quiescence search (captures only)
    MovePicker(const Position& pos, Move ttMove);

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
