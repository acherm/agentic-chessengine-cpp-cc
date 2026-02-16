#include "timeman.h"
#include "types.h"
#include <algorithm>

void TimeManager::init(const SearchLimits& limits, int color, int /*ply*/) {
    start_time_ = Clock::now();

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
