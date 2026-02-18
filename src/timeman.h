#pragma once
#include <chrono>
#include <cstdint>
#include <algorithm>

class Move;  // forward declaration

struct SearchLimits {
    int depth = 0;          // Max depth (0 = unlimited)
    int64_t nodes = 0;      // Max nodes (0 = unlimited)
    int movetime = 0;       // Fixed time per move in ms (0 = use time control)
    int wtime = 0, btime = 0;
    int winc = 0, binc = 0;
    int movestogo = 0;
    bool infinite = false;
    bool perft = false;
    int perft_depth = 0;
};

class TimeManager {
public:
    using Clock = std::chrono::steady_clock;
    using TimePoint = Clock::time_point;

    void init(const SearchLimits& limits, int color, int ply);
    bool time_up() const;
    int64_t elapsed() const;
    int64_t optimum_time() const { return optimum_; }
    int64_t maximum_time() const { return maximum_; }

    void on_iteration_complete(uint16_t best_move_raw, int score, int depth);
    double time_scale() const { return time_scale_; }

    void start() { start_time_ = Clock::now(); }

private:
    TimePoint start_time_;
    int64_t optimum_ = 0;
    int64_t maximum_ = 0;
    uint16_t prev_best_move_ = 0;
    int stability_count_ = 0;
    int prev_score_ = 0;
    double time_scale_ = 1.0;
};
