#include "timeman.h"
#include "types.h"
#include <algorithm>

void TimeManager::init(const SearchLimits& limits, int color, int /*ply*/) {
    start_time_ = Clock::now();

    // Reset stability tracking
    prev_best_move_ = 0;
    stability_count_ = 0;
    prev_score_ = 0;
    time_scale_ = 1.0;

    if (limits.movetime > 0) {
        optimum_ = limits.movetime;
        maximum_ = limits.movetime;
        return;
    }

    if (limits.infinite || limits.depth > 0) {
        optimum_ = INT64_MAX / 2;
        maximum_ = INT64_MAX / 2;
        return;
    }

    int time_left = (color == WHITE) ? limits.wtime : limits.btime;
    int increment = (color == WHITE) ? limits.winc : limits.binc;
    int movestogo = limits.movestogo > 0 ? limits.movestogo : 40;

    // Basic time allocation: time_left / movestogo + 3/4 * increment
    optimum_ = time_left / movestogo + increment * 3 / 4;
    maximum_ = std::min((int64_t)(time_left / 3), optimum_ * 5);

    // Don't use more than available time minus a safety margin
    int64_t safety = std::min((int64_t)50, (int64_t)(time_left / 10));
    optimum_ = std::max((int64_t)1, std::min(optimum_, (int64_t)time_left - safety));
    maximum_ = std::max((int64_t)1, std::min(maximum_, (int64_t)time_left - safety));
}

bool TimeManager::time_up() const {
    return elapsed() >= optimum_;
}

int64_t TimeManager::elapsed() const {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        Clock::now() - start_time_).count();
}

void TimeManager::on_iteration_complete(uint16_t best_move_raw, int score, int depth) {
    if (depth < 5) { time_scale_ = 1.0; return; }

    // Best-move stability
    if (best_move_raw == prev_best_move_)
        stability_count_ = std::min(stability_count_ + 1, 10);
    else
        stability_count_ = 0;
    prev_best_move_ = best_move_raw;

    // Stability scaling: stable -> less time, unstable -> more time
    static constexpr double STABILITY_SCALE[] = {
        1.25, 1.10, 1.00, 0.92, 0.85, 0.80, 0.75, 0.75, 0.75, 0.75, 0.75
    };
    time_scale_ = STABILITY_SCALE[stability_count_];

    // Score-drop extension
    if (depth >= 7 && prev_score_ != 0) {
        int drop = prev_score_ - score;
        if (drop > 30)
            time_scale_ = std::max(time_scale_, 1.25);
        else if (drop > 15)
            time_scale_ = std::max(time_scale_, 1.10);
    }
    prev_score_ = score;
}
