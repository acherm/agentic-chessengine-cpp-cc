#include "search.h"
#include "evaluate.h"
#include "movegen.h"
#include <algorithm>
#include <cstring>
#include <iostream>
#include <cmath>

// LMR reduction table
static int LMR_TABLE[64][64];

static void init_lmr() {
    for (int d = 1; d < 64; ++d)
        for (int m = 1; m < 64; ++m)
            LMR_TABLE[d][m] = int(0.75 + log(d) * log(m) / 2.25);
}

static bool lmr_initialized = []{ init_lmr(); return true; }();

Search::Search() : stopped(false), pos_(nullptr), nodes_(0),
    continuation_history_(std::make_unique<ContinuationHistory>()),
    continuation_history_2_(std::make_unique<ContinuationHistory>()) {
    (void)lmr_initialized;
    clear();
}

void Search::clear() {
    std::memset(killers_, 0, sizeof(killers_));
    std::memset(countermoves_, 0, sizeof(countermoves_));
    history_.clear();
    capture_history_.clear();
    continuation_history_->clear();
    continuation_history_2_->clear();
    std::memset(pv_table_, 0, sizeof(pv_table_));
    std::memset(pv_length_, 0, sizeof(pv_length_));
}

void Search::set_position(Position& pos) {
    pos_ = &pos;
}

void Search::check_time() {
    if (nodes_ % 4096 == 0) {
        if (!limits_.infinite && !limits_.depth && timer_.time_up())
            stopped = true;
    }
}

void Search::go(const SearchLimits& limits) {
    limits_ = limits;
    stopped = false;
    nodes_ = 0;

    std::memset(stack_, 0, sizeof(stack_));

    timer_.init(limits, pos_->side_to_move(), 0);
    timer_.start();

    TT.new_search();

    int max_depth = limits.depth > 0 ? limits.depth : MAX_PLY - 1;
    Move best_move = MOVE_NONE;
    int best_score = -VALUE_INFINITE;

    // Iterative deepening
    int alpha = -VALUE_INFINITE;
    int beta = VALUE_INFINITE;

    for (int depth = 1; depth <= max_depth; ++depth) {
        // Aspiration windows (from depth 5)
        int delta = 16;
        if (depth >= 5) {
            alpha = std::max(best_score - delta, -VALUE_INFINITE);
            beta = std::min(best_score + delta, VALUE_INFINITE);
        }

        int score;
        int fail_count = 0;
        while (true) {
            pv_length_[0] = 0;
            score = alpha_beta(alpha, beta, depth, 0, true);

            if (stopped) break;

            // Handle aspiration window failures
            if (score <= alpha) {
                beta = (alpha + beta) / 2;  // shrink beta on fail-low
                alpha = std::max(score - delta, -VALUE_INFINITE);
                delta += delta / 2 + 5;
                fail_count++;
            } else if (score >= beta) {
                beta = std::min(score + delta, VALUE_INFINITE);
                delta += delta / 2 + 5;
                fail_count++;
            } else {
                break;
            }

            if (fail_count >= 3) {
                alpha = -VALUE_INFINITE;
                beta = VALUE_INFINITE;
            }
        }

        if (stopped && depth > 1) break;

        best_score = score;
        if (pv_length_[0] > 0)
            best_move = pv_table_[0][0];

        // Update time management with best-move stability
        timer_.on_iteration_complete(best_move.raw(), score, depth);

        // Output info
        if (on_info) {
            SearchInfo info;
            info.depth = depth;
            info.score = score;
            info.nodes = nodes_;
            info.time_ms = timer_.elapsed();
            info.pv_length = pv_length_[0];
            for (int i = 0; i < pv_length_[0]; ++i)
                info.pv[i] = pv_table_[0][i];
            on_info(info);
        }

        // Check if we should stop after this iteration (stability-adjusted soft limit)
        if (!limits_.infinite && !limits_.depth) {
            int64_t soft_limit = (int64_t)(timer_.optimum_time() * timer_.time_scale() * 0.5);
            if (timer_.elapsed() > soft_limit)
                break;
        }
    }

    // Fallback: if no best move found (e.g. stopped during depth 1), pick any legal move
    if (!best_move) {
        MoveList pseudo;
        generate_moves(*pos_, pseudo);
        for (const auto& sm : pseudo) {
            if (pos_->is_legal(sm.move)) {
                best_move = sm.move;
                break;
            }
        }
    }

    if (on_bestmove)
        on_bestmove(best_move);
}

void Search::stop() {
    stopped = true;
}

int Search::alpha_beta(int alpha, int beta, int depth, int ply, bool do_null) {
    if (stopped) return 0;

    bool is_pv = (beta - alpha) > 1;
    bool in_check = pos_->is_in_check();
    bool is_root = (ply == 0);

    pv_length_[ply] = 0;

    // Check extension
    if (in_check) depth++;

    // Drop into quiescence
    if (depth <= 0) return quiescence(alpha, beta, ply);

    nodes_++;
    check_time();
    if (stopped) return 0;

    // Draw detection
    if (!is_root && pos_->is_draw())
        return VALUE_DRAW;

    // Mate distance pruning
    {
        int mating_score = VALUE_MATE - ply;
        if (mating_score < beta) {
            beta = mating_score;
            if (alpha >= mating_score)
                return mating_score;
        }
        int mated_score = -VALUE_MATE + ply;
        if (mated_score > alpha) {
            alpha = mated_score;
            if (beta <= mated_score)
                return mated_score;
        }
    }

    if (ply >= MAX_PLY - 1)
        return Eval::evaluate(*pos_);

    // Transposition table lookup
    bool tt_hit;
    TTEntry* tte = TT.probe(pos_->key(), tt_hit);
    Move tt_move = tt_hit ? tte->move() : MOVE_NONE;
    int tt_value = tt_hit ? (int)tte->value : VALUE_NONE;
    int tt_eval = tt_hit ? (int)tte->eval : VALUE_NONE;
    int tt_depth = tt_hit ? (int)tte->depth : 0;
    uint8_t tt_bound = tt_hit ? tte->bound : BOUND_NONE;

    // TT cutoff (skip when in singular extension search)
    if (!is_pv && tt_hit && tt_depth >= depth && !stack_[ply].excluded) {
        if ((tt_bound == BOUND_EXACT)
            || (tt_bound == BOUND_LOWER && tt_value >= beta)
            || (tt_bound == BOUND_UPPER && tt_value <= alpha)) {
            return tt_value;
        }
    }

    // Internal Iterative Reduction (IIR)
    if (depth >= 4 && !tt_move)
        depth--;

    // Static evaluation
    int static_eval;
    if (in_check) {
        static_eval = -VALUE_INFINITE;
    } else if (tt_eval != VALUE_NONE) {
        static_eval = tt_eval;
    } else {
        static_eval = Eval::evaluate(*pos_);
    }

    stack_[ply].static_eval = static_eval;

    // Improving flag: are we doing better than 2 plies ago?
    bool improving = !in_check && ply >= 2
        && static_eval > stack_[ply - 2].static_eval;

    // Reverse Futility Pruning (Static Null Move Pruning)
    if (!is_pv && !in_check && depth <= 7
        && static_eval - (improving ? 85 : 70) * depth >= beta
        && static_eval < VALUE_MATE_IN_MAX_PLY)
        return static_eval;

    // Razoring
    if (!is_pv && !in_check && depth <= 3
        && static_eval + 300 * depth <= alpha) {
        int razor_score = quiescence(alpha, beta, ply);
        if (razor_score <= alpha)
            return razor_score;
    }

    // Null move pruning
    bool has_non_pawn = pos_->pieces(pos_->side_to_move()) & ~pos_->pieces(PAWN) & ~pos_->pieces(KING);
    if (!is_pv && !in_check && do_null && depth >= 3
        && static_eval >= beta
        && has_non_pawn
        && static_eval >= beta - 20 * depth) {
        int R = 3 + depth / 3 + std::min(3, (static_eval - beta) / 200);
        if (!improving) R++;
        StateInfo st;
        pos_->do_null_move(st);
        int null_score = -alpha_beta(-beta, -beta + 1, depth - R - 1, ply + 1, false);
        pos_->undo_null_move();
        if (stopped) return 0;
        if (null_score >= beta) {
            if (null_score >= VALUE_MATE_IN_MAX_PLY)
                null_score = beta; // Don't return unproven mate
            // Verification at high depths to catch zugzwang
            if (depth >= 12) {
                int v = alpha_beta(beta - 1, beta, depth - R - 1, ply, false);
                if (stopped) return 0;
                if (v >= beta) return null_score;
                // Verification failed — continue search
            } else {
                return null_score;
            }
        }
    }

    // Probcut
    if (!is_pv && !in_check && depth >= 5
        && std::abs(beta) < VALUE_MATE_IN_MAX_PLY) {
        int rbeta = beta + 200;
        MovePicker pc_mp(*pos_, tt_move);
        Move pc_move;
        while ((pc_move = pc_mp.next_move()) != MOVE_NONE) {
            if (!pos_->is_legal(pc_move)) continue;
            StateInfo st;
            pos_->do_move(pc_move, st);
            int pc_score = -alpha_beta(-rbeta, -rbeta + 1, depth - 4, ply + 1, false);
            pos_->undo_move(pc_move);
            if (stopped) return 0;
            if (pc_score >= rbeta) return pc_score;
        }
    }

    // Futility pruning condition
    bool futility_pruning = !is_pv && !in_check && depth <= 8
                          && static_eval + (improving ? 120 : 180) * depth <= alpha;

    // Look up countermove and previous move info for continuation history
    Move countermove = MOVE_NONE;
    Piece prev_piece = NO_PIECE;
    Square prev_to = SQ_A1;
    if (ply > 0 && stack_[ply - 1].current_move) {
        prev_piece = stack_[ply - 1].moved_piece;
        prev_to = stack_[ply - 1].current_move.to();
        if (prev_piece != NO_PIECE)
            countermove = countermoves_[prev_piece][prev_to];
    }

    // 2-ply predecessor info for continuation history
    Piece prev2_piece = NO_PIECE;
    Square prev2_to = SQ_A1;
    if (ply > 1 && stack_[ply - 2].current_move) {
        prev2_piece = stack_[ply - 2].moved_piece;
        prev2_to = stack_[ply - 2].current_move.to();
    }

    // Killer move aging
    if (ply + 2 < MAX_PLY) {
        killers_[ply + 2][0] = MOVE_NONE;
        killers_[ply + 2][1] = MOVE_NONE;
    }

    // Move loop
    MovePicker mp(*pos_, tt_move, killers_[ply][0], killers_[ply][1], countermove, history_,
                  &capture_history_, continuation_history_.get(), prev_piece, prev_to,
                  continuation_history_2_.get(), prev2_piece, prev2_to);
    Move best_move = MOVE_NONE;
    int best_score = -VALUE_INFINITE;
    int move_count = 0;
    Move quiets_searched[64];
    int quiet_count = 0;
    Move captures_searched[64];
    Piece cap_pieces[64];         // piece that moved (for capture history)
    PieceType cap_victims[64];    // captured piece type
    int capture_count = 0;
    Move move;

    while ((move = mp.next_move()) != MOVE_NONE) {
        // Skip excluded move (for singular extension search)
        if (move == stack_[ply].excluded)
            continue;

        move_count++;

        bool is_capture = pos_->piece_on(move.to()) != NO_PIECE || move.type() == EN_PASSANT;
        bool is_promotion = move.type() == PROMOTION;
        bool gives_check = pos_->gives_check(move);

        // Futility pruning
        if (futility_pruning && move_count > 1 && !is_capture && !is_promotion && !gives_check)
            continue;

        // Late Move Pruning (extended to depth <= 8)
        {
            static constexpr int LMP_THRESHOLD[9] = { 0, 5, 8, 13, 20, 29, 40, 53, 68 };
            if (!is_pv && !in_check && depth <= 8 && !is_capture && !is_promotion && !gives_check) {
                int lmp_limit = LMP_THRESHOLD[depth] + (improving ? depth : 0);
                if (move_count > lmp_limit)
                    continue;
            }
        }

        // SEE pruning
        if (!is_pv && depth <= 6 && move_count > 1 && !is_promotion) {
            if (!is_capture && !gives_check && !pos_->see_ge(move, -20 * depth * depth))
                continue;
            if (is_capture && !pos_->see_ge(move, -100 * depth))
                continue;
        }

        // History pruning: skip quiets with terrible history at low depths
        if (!is_pv && depth <= 4 && !is_capture && !is_promotion && !gives_check && move_count > 1) {
            int hist = history_.get(pos_->side_to_move(), move);
            if (hist < -1024 * depth)
                continue;
        }

        // Track quiet moves for history malus
        if (!is_capture && quiet_count < 64)
            quiets_searched[quiet_count++] = move;

        // Track captures for capture history malus
        Piece moving_piece = pos_->piece_on(move.from());
        PieceType captured_pt = NO_PIECE_TYPE;
        if (is_capture && capture_count < 64) {
            captured_pt = (move.type() == EN_PASSANT) ? PAWN : type_of(pos_->piece_on(move.to()));
            captures_searched[capture_count] = move;
            cap_pieces[capture_count] = moving_piece;
            cap_victims[capture_count] = captured_pt;
            capture_count++;
        }

        // Singular extensions
        int extension = 0;
        if (depth >= 8
            && move == tt_move
            && !is_root
            && !stack_[ply].excluded
            && tt_hit
            && tt_depth >= depth - 3
            && (tt_bound & BOUND_LOWER)
            && tt_value != VALUE_NONE
            && std::abs(tt_value) < VALUE_MATE_IN_MAX_PLY)
        {
            int singular_beta = tt_value - 3 * depth;
            int singular_depth = (depth - 1) / 2;
            stack_[ply].excluded = move;
            int singular_score = alpha_beta(singular_beta - 1, singular_beta,
                                             singular_depth, ply, do_null);
            stack_[ply].excluded = MOVE_NONE;
            if (stopped) return 0;
            if (singular_score < singular_beta)
                extension = 1;
        }

        // Store current move and piece in stack for countermove/continuation lookups
        stack_[ply].current_move = move;
        stack_[ply].moved_piece = moving_piece;

        StateInfo st;
        pos_->do_move(move, st);

        int score;
        int new_depth = depth - 1 + extension;

        // Late Move Reductions
        if (depth >= 3 && move_count > 1 && !is_capture && !is_promotion) {
            int R = LMR_TABLE[std::min(depth, 63)][std::min(move_count, 63)];
            if (!is_pv) R++;
            if (gives_check) R--;
            if (!improving) R++;
            // History-based LMR adjustment (side flipped after do_move)
            int hist = history_.get(~pos_->side_to_move(), move);
            R -= hist / 8192;
            // Continuation history LMR adjustment (1-ply)
            if (prev_piece != NO_PIECE) {
                int cont_hist = continuation_history_->get(prev_piece, prev_to, moving_piece, move.to());
                R -= cont_hist / 16384;
            }
            // Continuation history LMR adjustment (2-ply)
            if (prev2_piece != NO_PIECE) {
                int cont2_hist = continuation_history_2_->get(prev2_piece, prev2_to, moving_piece, move.to());
                R -= cont2_hist / 16384;
            }
            R = std::max(0, std::min(R, depth - 2));

            // Reduced depth search
            score = -alpha_beta(-alpha - 1, -alpha, new_depth - R, ply + 1, true);

            // Re-search at full depth if it beats alpha
            if (score > alpha && R > 0)
                score = -alpha_beta(-alpha - 1, -alpha, new_depth, ply + 1, true);
        } else if (!is_pv || move_count > 1) {
            // PVS null-window search
            score = -alpha_beta(-alpha - 1, -alpha, new_depth, ply + 1, true);
        } else {
            score = alpha + 1; // Ensure full search for first move in PV
        }

        // Full PV search if needed
        if (is_pv && (move_count == 1 || score > alpha))
            score = -alpha_beta(-beta, -alpha, new_depth, ply + 1, true);

        pos_->undo_move(move);

        if (stopped) return 0;

        if (score > best_score) {
            best_score = score;
            best_move = move;

            if (score > alpha) {
                alpha = score;

                // Update PV
                pv_table_[ply][0] = move;
                for (int i = 0; i < pv_length_[ply + 1]; ++i)
                    pv_table_[ply][i + 1] = pv_table_[ply + 1][i];
                pv_length_[ply] = 1 + pv_length_[ply + 1];

                if (score >= beta) {
                    int bonus = depth * depth;
                    // Update killers and history for quiet moves
                    if (!is_capture) {
                        if (killers_[ply][0] != move) {
                            killers_[ply][1] = killers_[ply][0];
                            killers_[ply][0] = move;
                        }
                        // Update countermove (reuse prev_piece/prev_to from above)
                        if (prev_piece != NO_PIECE)
                            countermoves_[prev_piece][prev_to] = move;
                        // Update history: bonus for cutoff move
                        history_.update(pos_->side_to_move(), move, bonus);
                        // History malus: penalize all previously searched quiets
                        for (int i = 0; i < quiet_count - 1; i++)
                            history_.update(pos_->side_to_move(), quiets_searched[i], -bonus);
                        // Continuation history: update for cutoff quiet (1-ply)
                        if (prev_piece != NO_PIECE) {
                            continuation_history_->update(prev_piece, prev_to, moving_piece, move.to(), bonus);
                            for (int i = 0; i < quiet_count - 1; i++) {
                                Piece qpc = pos_->piece_on(quiets_searched[i].from());
                                continuation_history_->update(prev_piece, prev_to, qpc, quiets_searched[i].to(), -bonus);
                            }
                        }
                        // Continuation history: update for cutoff quiet (2-ply)
                        if (prev2_piece != NO_PIECE) {
                            continuation_history_2_->update(prev2_piece, prev2_to, moving_piece, move.to(), bonus);
                            for (int i = 0; i < quiet_count - 1; i++) {
                                Piece qpc = pos_->piece_on(quiets_searched[i].from());
                                continuation_history_2_->update(prev2_piece, prev2_to, qpc, quiets_searched[i].to(), -bonus);
                            }
                        }
                    } else {
                        // Capture history: bonus for cutoff capture, malus for prior captures
                        capture_history_.update(moving_piece, move.to(), captured_pt, bonus);
                        for (int i = 0; i < capture_count - 1; i++)
                            capture_history_.update(cap_pieces[i], captures_searched[i].to(), cap_victims[i], -bonus);
                    }
                    break; // Beta cutoff
                }
            }
        }
    }

    // Checkmate / stalemate detection
    if (move_count == 0) {
        if (in_check)
            return -VALUE_MATE + ply; // Checkmate
        return VALUE_DRAW; // Stalemate
    }

    // Store in TT
    Bound bound = best_score >= beta  ? BOUND_LOWER :
                  best_score > alpha - 1 ? BOUND_EXACT : BOUND_UPPER;
    // For PV nodes that improved alpha, it's EXACT
    if (is_pv && best_move)
        bound = BOUND_EXACT;
    else if (best_score >= beta)
        bound = BOUND_LOWER;
    else
        bound = BOUND_UPPER;

    tte->save(pos_->key(), best_score, bound, depth, best_move, static_eval, TT.generation());

    return best_score;
}

int Search::quiescence(int alpha, int beta, int ply) {
    if (stopped) return 0;
    nodes_++;
    check_time();
    if (stopped) return 0;

    if (ply >= MAX_PLY - 1)
        return Eval::evaluate(*pos_);

    int orig_alpha = alpha;
    bool in_check = pos_->is_in_check();

    // TT probe
    bool tt_hit;
    TTEntry* tte = TT.probe(pos_->key(), tt_hit);
    Move tt_move = tt_hit ? tte->move() : MOVE_NONE;
    int tt_value = tt_hit ? (int)tte->value : VALUE_NONE;

    // TT cutoff (not when in check — need to verify no mate)
    if (tt_hit && !in_check) {
        if ((tte->bound == BOUND_EXACT)
            || (tte->bound == BOUND_LOWER && tt_value >= beta)
            || (tte->bound == BOUND_UPPER && tt_value <= alpha))
            return tt_value;
    }

    int stand_pat;
    if (in_check) {
        stand_pat = -VALUE_INFINITE;
    } else {
        stand_pat = Eval::evaluate(*pos_);
        if (stand_pat >= beta) {
            tte->save(pos_->key(), stand_pat, BOUND_LOWER, 0, MOVE_NONE, stand_pat, TT.generation());
            return stand_pat;
        }
        if (stand_pat > alpha) alpha = stand_pat;
    }

    int best_score = stand_pat;
    Move best_qmove = MOVE_NONE;

    // In check: generate all legal moves (evasions)
    if (in_check) {
        MoveList pseudo;
        generate_moves(*pos_, pseudo);

        int move_count = 0;
        for (const auto& sm : pseudo) {
            if (!pos_->is_legal(sm.move)) continue;
            move_count++;

            StateInfo st;
            pos_->do_move(sm.move, st);
            int score = -quiescence(-beta, -alpha, ply + 1);
            pos_->undo_move(sm.move);

            if (score > best_score) {
                best_score = score;
                best_qmove = sm.move;
                if (score > alpha) {
                    alpha = score;
                    if (score >= beta) break;
                }
            }
        }

        if (move_count == 0)
            return -VALUE_MATE + ply;

        Bound bound = best_score >= beta ? BOUND_LOWER :
                      best_score > orig_alpha ? BOUND_EXACT : BOUND_UPPER;
        tte->save(pos_->key(), best_score, bound, 0, best_qmove, -VALUE_INFINITE, TT.generation());
        return best_score;
    }

    // Normal qsearch: captures only (with capture history for ordering)
    MovePicker mp(*pos_, tt_move, &capture_history_);
    Move move;

    while ((move = mp.next_move()) != MOVE_NONE) {
        // Delta pruning
        int captured_value = PieceValue[type_of(pos_->piece_on(move.to()))];
        if (move.type() == EN_PASSANT) captured_value = PieceValue[PAWN];
        if (move.type() == PROMOTION) captured_value += PieceValue[move.promotion_type()] - PieceValue[PAWN];
        if (stand_pat + captured_value + 200 < alpha)
            continue;

        if (!pos_->is_legal(move)) continue;

        StateInfo st;
        pos_->do_move(move, st);
        int score = -quiescence(-beta, -alpha, ply + 1);
        pos_->undo_move(move);

        if (score > best_score) {
            best_score = score;
            best_qmove = move;
            if (score > alpha) {
                alpha = score;
                if (score >= beta) break;
            }
        }
    }

    // TT storage
    Bound bound = best_score >= beta ? BOUND_LOWER :
                  best_score > orig_alpha ? BOUND_EXACT : BOUND_UPPER;
    tte->save(pos_->key(), best_score, bound, 0, best_qmove, stand_pat, TT.generation());
    return best_score;
}
