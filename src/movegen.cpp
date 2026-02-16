#include "movegen.h"
#include <iostream>

namespace {

template<Color Us>
void generate_pawn_moves(const Position& pos, MoveList& list, Bitboard target, GenType type) {
    constexpr Color Them = (Us == WHITE) ? BLACK : WHITE;
    constexpr Direction Up       = (Us == WHITE) ? NORTH : SOUTH;
    constexpr Direction UpLeft   = (Us == WHITE) ? NORTH_WEST : SOUTH_EAST;
    constexpr Direction UpRight  = (Us == WHITE) ? NORTH_EAST : SOUTH_WEST;
    constexpr Bitboard Rank3     = (Us == WHITE) ? BB::Rank3BB : BB::Rank6BB;
    constexpr Bitboard Rank7     = (Us == WHITE) ? BB::Rank7BB : BB::Rank2BB;

    Bitboard pawns = pos.pieces(Us, PAWN);
    Bitboard promo_pawns = pawns & Rank7;
    Bitboard non_promo_pawns = pawns & ~Rank7;
    Bitboard enemies = pos.pieces(Them);
    Bitboard empty = ~pos.pieces();

    // Single push
    if (type != CAPTURES) {
        Bitboard push1 = BB::shift<Up>(non_promo_pawns) & empty;
        Bitboard push2 = BB::shift<Up>(push1 & Rank3) & empty;
        push1 &= target;
        push2 &= target;

        while (push1) {
            Square to = BB::pop_lsb(push1);
            list.add(Move::make(to - Up, to));
        }
        while (push2) {
            Square to = BB::pop_lsb(push2);
            list.add(Move::make(to - Up - Up, to));
        }
    }

    // Captures
    if (type != QUIETS) {
        Bitboard captL = BB::shift<UpLeft>(non_promo_pawns) & enemies & target;
        Bitboard captR = BB::shift<UpRight>(non_promo_pawns) & enemies & target;

        while (captL) {
            Square to = BB::pop_lsb(captL);
            list.add(Move::make(to - UpLeft, to));
        }
        while (captR) {
            Square to = BB::pop_lsb(captR);
            list.add(Move::make(to - UpRight, to));
        }
    }

    // Promotions
    if (promo_pawns) {
        Bitboard promo_push = BB::shift<Up>(promo_pawns) & empty & target;
        Bitboard promo_captL = BB::shift<UpLeft>(promo_pawns) & enemies & target;
        Bitboard promo_captR = BB::shift<UpRight>(promo_pawns) & enemies & target;

        while (promo_push) {
            Square to = BB::pop_lsb(promo_push);
            Square from = to - Up;
            list.add(Move::make_promotion(from, to, QUEEN));
            list.add(Move::make_promotion(from, to, ROOK));
            list.add(Move::make_promotion(from, to, BISHOP));
            list.add(Move::make_promotion(from, to, KNIGHT));
        }
        while (promo_captL) {
            Square to = BB::pop_lsb(promo_captL);
            Square from = to - UpLeft;
            list.add(Move::make_promotion(from, to, QUEEN));
            list.add(Move::make_promotion(from, to, ROOK));
            list.add(Move::make_promotion(from, to, BISHOP));
            list.add(Move::make_promotion(from, to, KNIGHT));
        }
        while (promo_captR) {
            Square to = BB::pop_lsb(promo_captR);
            Square from = to - UpRight;
            list.add(Move::make_promotion(from, to, QUEEN));
            list.add(Move::make_promotion(from, to, ROOK));
            list.add(Move::make_promotion(from, to, BISHOP));
            list.add(Move::make_promotion(from, to, KNIGHT));
        }
    }

    // En passant
    if (pos.ep_square() != SQ_NONE) {
        Square ep = pos.ep_square();
        Bitboard ep_pawns = BB::PawnAttacks[Them][ep] & pawns;
        while (ep_pawns) {
            Square from = BB::pop_lsb(ep_pawns);
            list.add(Move::make(from, ep, EN_PASSANT));
        }
    }
}

template<PieceType Pt>
void generate_piece_moves(const Position& pos, MoveList& list, Color us, Bitboard target) {
    Bitboard pieces = pos.pieces(us, Pt);
    while (pieces) {
        Square from = BB::pop_lsb(pieces);
        Bitboard attacks;
        if constexpr (Pt == KNIGHT) attacks = BB::KnightAttacks[from];
        else if constexpr (Pt == BISHOP) attacks = BB::bishop_attacks(from, pos.pieces());
        else if constexpr (Pt == ROOK) attacks = BB::rook_attacks(from, pos.pieces());
        else if constexpr (Pt == QUEEN) attacks = BB::queen_attacks(from, pos.pieces());

        attacks &= target;
        while (attacks) {
            Square to = BB::pop_lsb(attacks);
            list.add(Move::make(from, to));
        }
    }
}

} // anonymous namespace

void generate_moves(const Position& pos, MoveList& list, GenType type) {
    Color us = pos.side_to_move();
    Color them = ~us;
    Square ksq = pos.king_square(us);
    Bitboard target;

    if (type == CAPTURES)
        target = pos.pieces(them);
    else if (type == QUIETS)
        target = ~pos.pieces();
    else
        target = ~pos.pieces(us); // ALL_MOVES or EVASIONS: anything not our own pieces

    // If in double check, only king moves
    if (pos.checkers() && BB::more_than_one(pos.checkers())) {
        Bitboard king_targets = BB::KingAttacks[ksq] & ~pos.pieces(us);
        if (type == CAPTURES) king_targets &= pos.pieces(them);
        else if (type == QUIETS) king_targets &= ~pos.pieces();
        while (king_targets) {
            Square to = BB::pop_lsb(king_targets);
            list.add(Move::make(ksq, to));
        }
        return;
    }

    // If in single check, restrict target to blocking/capturing the checker
    if (pos.checkers()) {
        Square checker = BB::lsb(pos.checkers());
        Bitboard check_target = BB::BetweenBB[ksq][checker] | BB::square_bb(checker);
        if (type == CAPTURES)
            target = check_target & pos.pieces(them);
        else if (type == QUIETS)
            target = check_target & ~pos.pieces();
        else
            target = check_target;
    }

    // Pawn moves
    if (us == WHITE)
        generate_pawn_moves<WHITE>(pos, list, target, type);
    else
        generate_pawn_moves<BLACK>(pos, list, target, type);

    // Piece moves
    generate_piece_moves<KNIGHT>(pos, list, us, target);
    generate_piece_moves<BISHOP>(pos, list, us, target);
    generate_piece_moves<ROOK>(pos, list, us, target);
    generate_piece_moves<QUEEN>(pos, list, us, target);

    // King moves (always generated, not restricted to check target)
    {
        Bitboard king_target;
        if (type == CAPTURES)
            king_target = BB::KingAttacks[ksq] & pos.pieces(them);
        else if (type == QUIETS)
            king_target = BB::KingAttacks[ksq] & ~pos.pieces();
        else
            king_target = BB::KingAttacks[ksq] & ~pos.pieces(us);

        while (king_target) {
            Square to = BB::pop_lsb(king_target);
            list.add(Move::make(ksq, to));
        }
    }

    // Castling (only when not in check, not captures/evasions)
    if (!pos.checkers() && type != CAPTURES) {
        Bitboard occupied = pos.pieces();

        if (us == WHITE) {
            if ((pos.castling_rights() & WHITE_OO) &&
                !(occupied & ((1ULL << SQ_F1) | (1ULL << SQ_G1)))) {
                list.add(Move::make(SQ_E1, SQ_G1, CASTLING));
            }
            if ((pos.castling_rights() & WHITE_OOO) &&
                !(occupied & ((1ULL << SQ_D1) | (1ULL << SQ_C1) | (1ULL << SQ_B1)))) {
                list.add(Move::make(SQ_E1, SQ_C1, CASTLING));
            }
        } else {
            if ((pos.castling_rights() & BLACK_OO) &&
                !(occupied & ((1ULL << SQ_F8) | (1ULL << SQ_G8)))) {
                list.add(Move::make(SQ_E8, SQ_G8, CASTLING));
            }
            if ((pos.castling_rights() & BLACK_OOO) &&
                !(occupied & ((1ULL << SQ_D8) | (1ULL << SQ_C8) | (1ULL << SQ_B8)))) {
                list.add(Move::make(SQ_E8, SQ_C8, CASTLING));
            }
        }
    }
}

void generate_legal_moves(const Position& pos, MoveList& list) {
    MoveList pseudo;
    generate_moves(pos, pseudo);
    for (const auto& sm : pseudo) {
        if (pos.is_legal(sm.move))
            list.add(sm.move);
    }
}

uint64_t perft(Position& pos, int depth) {
    if (depth == 0) return 1;

    MoveList moves;
    generate_moves(pos, moves);

    if (depth == 1) {
        uint64_t count = 0;
        for (const auto& sm : moves) {
            if (pos.is_legal(sm.move))
                count++;
        }
        return count;
    }

    uint64_t nodes = 0;
    StateInfo st;
    for (const auto& sm : moves) {
        if (!pos.is_legal(sm.move)) continue;
        pos.do_move(sm.move, st);
        nodes += perft(pos, depth - 1);
        pos.undo_move(sm.move);
    }
    return nodes;
}

uint64_t perft_divide(Position& pos, int depth) {
    MoveList moves;
    generate_moves(pos, moves);

    uint64_t total = 0;
    StateInfo st;
    for (const auto& sm : moves) {
        if (!pos.is_legal(sm.move)) continue;
        pos.do_move(sm.move, st);
        uint64_t count = (depth > 1) ? perft(pos, depth - 1) : 1;
        pos.undo_move(sm.move);
        std::cout << sm.move.to_string() << ": " << count << "\n";
        total += count;
    }
    return total;
}
