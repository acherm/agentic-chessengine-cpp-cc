#pragma once
#include "position.h"
#include "movepick.h"
#include "timeman.h"
#include "tt.h"
#include <atomic>
#include <functional>
#include <memory>

struct SearchInfo {
    int depth;
    int score;
    uint64_t nodes;
    int64_t time_ms;
    Move pv[MAX_PLY];
    int pv_length;
};

class Search {
public:
    Search();

    void set_position(Position& pos);
    void go(const SearchLimits& limits);
    void stop();
    void clear();

    std::atomic<bool> stopped;

    // Callback for UCI info output
    std::function<void(const SearchInfo&)> on_info;
    std::function<void(Move)> on_bestmove;

private:
    int alpha_beta(int alpha, int beta, int depth, int ply, bool do_null);
    int quiescence(int alpha, int beta, int ply);
    void check_time();

    Position* pos_;
    TimeManager timer_;
    SearchLimits limits_;
    uint64_t nodes_;

    // Killer moves
    Move killers_[MAX_PLY][2];

    // Countermove heuristic
    Move countermoves_[PIECE_NB][SQUARE_NB];

    // History heuristic
    SearchHistory history_;

    // Capture history
    CaptureHistory capture_history_;

    // Continuation history (1-ply and 2-ply) — heap-allocated (~4MB each)
    std::unique_ptr<ContinuationHistory> continuation_history_;
    std::unique_ptr<ContinuationHistory> continuation_history_2_;

    // PV table
    Move pv_table_[MAX_PLY][MAX_PLY];
    int pv_length_[MAX_PLY];

    // Search stack entry
    struct Stack {
        int ply;
        int static_eval;
        Move current_move;
        Move excluded;
        Piece moved_piece;
    };
    Stack stack_[MAX_PLY + 10];
};
