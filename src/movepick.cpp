#include "movepick.h"

MovePicker::MovePicker(const Position& pos, Move ttMove, Move killer1, Move killer2,
                       Move countermove, const SearchHistory& history,
                       const CaptureHistory* cap_history,
                       const ContinuationHistory* cont_history,
                       Piece prev_piece, Square prev_to,
                       const ContinuationHistory* cont_history_2,
                       Piece prev2_piece, Square prev2_to)
    : pos_(pos), tt_move_(ttMove), countermove_(countermove), history_(&history),
      capture_history_(cap_history), cont_history_(cont_history),
      cont_history_2_(cont_history_2),
      prev_piece_(prev_piece), prev_to_(prev_to),
      prev2_piece_(prev2_piece), prev2_to_(prev2_to),
      stage_(TT_MOVE), qsearch_(false), cap_idx_(0), quiet_idx_(0), killer_idx_(0)
{
    killers_[0] = killer1;
    killers_[1] = killer2;

    // Validate TT move
    if (!tt_move_) stage_ = GENERATE_CAPTURES;
}

MovePicker::MovePicker(const Position& pos, Move ttMove, const CaptureHistory* cap_history)
    : pos_(pos), tt_move_(ttMove), countermove_(MOVE_NONE), history_(nullptr),
      capture_history_(cap_history), cont_history_(nullptr), cont_history_2_(nullptr),
      prev_piece_(NO_PIECE), prev_to_(SQ_A1),
      prev2_piece_(NO_PIECE), prev2_to_(SQ_A1),
      stage_(TT_MOVE), qsearch_(true), cap_idx_(0), quiet_idx_(0), killer_idx_(0)
{
    killers_[0] = killers_[1] = MOVE_NONE;
    if (!tt_move_) stage_ = GENERATE_CAPTURES;
}

void MovePicker::score_captures() {
    for (int i = 0; i < captures_.count; ++i) {
        Move m = captures_.moves[i].move;
        PieceType captured = type_of(pos_.piece_on(m.to()));
        PieceType moving = type_of(pos_.piece_on(m.from()));
        // MVV-LVA: Most Valuable Victim - Least Valuable Attacker
        captures_.moves[i].score = PieceValue[captured] * 10 - PieceValue[moving];
        if (m.type() == PROMOTION)
            captures_.moves[i].score += PieceValue[m.promotion_type()] * 10;
        if (m.type() == EN_PASSANT)
            captures_.moves[i].score = PieceValue[PAWN] * 10 - PieceValue[PAWN];
        // Add capture history bonus
        if (capture_history_) {
            PieceType cap_pt = (m.type() == EN_PASSANT) ? PAWN : captured;
            captures_.moves[i].score += capture_history_->get(pos_.piece_on(m.from()), m.to(), cap_pt) / 8;
        }
    }
}

void MovePicker::score_quiets() {
    if (!history_) return;
    for (int i = 0; i < quiets_.count; ++i) {
        Move m = quiets_.moves[i].move;
        int score = history_->get(pos_.side_to_move(), m);
        // Add 1-ply continuation history bonus
        if (cont_history_ && prev_piece_ != NO_PIECE) {
            score += cont_history_->get(prev_piece_, prev_to_,
                                        pos_.piece_on(m.from()), m.to()) / 2;
        }
        // Add 2-ply continuation history bonus
        if (cont_history_2_ && prev2_piece_ != NO_PIECE) {
            score += cont_history_2_->get(prev2_piece_, prev2_to_,
                                          pos_.piece_on(m.from()), m.to()) / 4;
        }
        quiets_.moves[i].score = score;
    }
}

ScoredMove* MovePicker::pick_best(ScoredMove* begin, ScoredMove* end) {
    ScoredMove* best = begin;
    for (ScoredMove* it = begin + 1; it < end; ++it) {
        if (it->score > best->score)
            best = it;
    }
    std::swap(*begin, *best);
    return begin;
}

Move MovePicker::next_move() {
    while (true) {
        switch (stage_) {
        case TT_MOVE:
            stage_ = GENERATE_CAPTURES;
            if (tt_move_ && pos_.is_pseudo_legal(tt_move_) && pos_.is_legal(tt_move_))
                return tt_move_;
            tt_move_ = MOVE_NONE;
            break;

        case GENERATE_CAPTURES:
            generate_moves(pos_, captures_, CAPTURES);
            score_captures();
            cap_idx_ = 0;
            stage_ = GOOD_CAPTURES;
            break;

        case GOOD_CAPTURES:
            while (cap_idx_ < captures_.count) {
                pick_best(&captures_.moves[cap_idx_], &captures_.moves[captures_.count]);
                Move m = captures_.moves[cap_idx_].move;
                if (m == tt_move_) { cap_idx_++; continue; }
                // Move bad captures to end for later
                if (!qsearch_ && !pos_.see_ge(m, 0)) {
                    bad_captures_[bad_cap_count_++] = m;
                    cap_idx_++;
                    continue;
                }
                cap_idx_++;
                if (pos_.is_legal(m))
                    return m;
            }
            if (qsearch_) { stage_ = DONE; break; }
            stage_ = GENERATE_KILLERS;
            break;

        case GENERATE_KILLERS:
            killer_idx_ = 0;
            stage_ = KILLERS;
            break;

        case KILLERS:
            while (killer_idx_ < 3) {
                Move m;
                if (killer_idx_ < 2)
                    m = killers_[killer_idx_++];
                else {
                    m = countermove_;
                    killer_idx_++;
                    // Skip countermove if it duplicates tt or killers
                    if (m == killers_[0] || m == killers_[1])
                        continue;
                }
                if (m && m != tt_move_
                    && pos_.is_pseudo_legal(m)
                    && pos_.piece_on(m.to()) == NO_PIECE  // killers/countermove are quiet moves
                    && pos_.is_legal(m))
                    return m;
            }
            stage_ = GENERATE_QUIETS;
            break;

        case GENERATE_QUIETS:
            generate_moves(pos_, quiets_, QUIETS);
            score_quiets();
            quiet_idx_ = 0;
            stage_ = QUIET_MOVES;
            break;

        case QUIET_MOVES:
            while (quiet_idx_ < quiets_.count) {
                pick_best(&quiets_.moves[quiet_idx_], &quiets_.moves[quiets_.count]);
                Move m = quiets_.moves[quiet_idx_++].move;
                if (m == tt_move_ || m == killers_[0] || m == killers_[1] || m == countermove_)
                    continue;
                if (pos_.is_legal(m))
                    return m;
            }
            bad_cap_idx_ = 0;
            stage_ = BAD_CAPTURES;
            break;

        case BAD_CAPTURES:
            while (bad_cap_idx_ < bad_cap_count_) {
                Move m = bad_captures_[bad_cap_idx_++];
                if (m == tt_move_) continue;
                if (pos_.is_legal(m))
                    return m;
            }
            stage_ = DONE;
            break;

        case DONE:
            return MOVE_NONE;
        }
    }
}
