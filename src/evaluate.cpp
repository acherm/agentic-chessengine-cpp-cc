#include "evaluate.h"
#include "bitboard.h"
#include <algorithm>
#include <cstdlib>

namespace Eval {

// Piece-Square Tables (from White's perspective, flipped for Black)
static int PST_MG[PIECE_TYPE_NB][SQUARE_NB];
static int PST_EG[PIECE_TYPE_NB][SQUARE_NB];

// Material values (mg, eg)
static constexpr int MaterialMG[PIECE_TYPE_NB] = { 0, 82, 337, 365, 477, 1025, 0 };
static constexpr int MaterialEG[PIECE_TYPE_NB] = { 0, 94, 281, 297, 512, 936, 0 };

// Phase weights
static constexpr int PhaseWeight[PIECE_TYPE_NB] = { 0, 0, 1, 1, 2, 4, 0 };
static constexpr int TotalPhase = 24;

// PST values from PeSTO
static const int PawnMG[SQUARE_NB] = {
      0,   0,   0,   0,   0,   0,  0,   0,
     98, 134,  61,  95,  68, 126, 34, -11,
     -6,   7,  26,  31,  65,  56, 25, -20,
    -14,  13,   6,  21,  23,  12, 17, -23,
    -27,  -2,  -5,  12,  17,   6, 10, -25,
    -26,  -4,  -4, -10,   3,   3, 33, -12,
    -35,  -1, -20, -23, -15,  24, 38, -22,
      0,   0,   0,   0,   0,   0,  0,   0,
};

static const int PawnEG[SQUARE_NB] = {
      0,   0,   0,   0,   0,   0,   0,   0,
    178, 173, 158, 134, 147, 132, 165, 187,
     94, 100,  85,  67,  56,  53,  82,  84,
     32,  24,  13,   5,  -2,   4,  17,  17,
     13,   9,  -3,  -7,  -7,  -8,   3,  -1,
      4,   7,  -6,   1,   0,  -5,  -1,  -8,
     13,   8,   8, -10,  13,   0,   2,  -7,
      0,   0,   0,   0,   0,   0,   0,   0,
};

static const int KnightMG[SQUARE_NB] = {
    -167, -89, -34, -49,  61, -97, -15, -107,
     -73, -41,  72,  36,  23,  62,   7,  -17,
     -47,  60,  37,  65,  84, 129,  73,   44,
      -9,  17,  19,  53,  37,  69,  18,   22,
     -13,   4,  16,  13,  28,  19,  21,   -8,
     -23,  -9,  12,  10,  19,  17,  25,  -16,
     -29, -53, -12,  -3,  -1,  18, -14,  -19,
    -105, -21, -58, -33, -17, -28, -19,  -23,
};

static const int KnightEG[SQUARE_NB] = {
    -58, -38, -13, -28, -31, -27, -63, -99,
    -25,  -8, -25,  -2,  -9, -25, -24, -52,
    -24, -20,  10,   9,  -1,  -9, -19, -41,
    -17,   3,  22,  22,  22,  11,   8, -18,
    -18,  -6,  16,  25,  16,  17,   4, -18,
    -23,  -3,  -1,  15,  10,  -3, -20, -22,
    -42, -20, -10,  -5,  -2, -20, -23, -44,
    -29, -51, -23, -15, -22, -18, -50, -64,
};

static const int BishopMG[SQUARE_NB] = {
    -29,   4, -82, -37, -25, -42,   7,  -8,
    -26,  16, -18, -13,  30,  59,  18, -47,
    -16,  37,  43,  40,  35,  50,  37,  -2,
     -4,   5,  19,  50,  37,  37,   7,  -2,
     -6,  13,  13,  26,  34,  12,  10,   4,
      0,  15,  15,  15,  14,  27,  18,  10,
      4,  15,  16,   0,   7,  21,  33,   1,
    -33,  -3, -14, -21, -13, -12, -39, -21,
};

static const int BishopEG[SQUARE_NB] = {
    -14, -21, -11,  -8, -7,  -9, -17, -24,
     -8,  -4,   7, -12, -3, -13,  -4, -14,
      2,  -8,   0,  -1, -2,   6,   0,   4,
     -3,   9,  12,   9, 14,  10,   3,   2,
     -6,   3,  13,  19,  7,  10,  -3,  -9,
    -12,  -3,   8,  10, 13,   3,  -7, -15,
    -14, -18,  -7,  -1,  4,  -9, -15, -27,
    -23,  -9, -23,  -5, -9, -16,  -5, -17,
};

static const int RookMG[SQUARE_NB] = {
     32,  42,  32,  51, 63,  9,  31,  43,
     27,  32,  58,  62, 80, 67,  26,  44,
     -5,  19,  26,  36, 17, 45,  61,  16,
    -24, -11,   7,  26, 24, 35,  -8, -20,
    -36, -26, -12,  -1,  9, -7,   6, -23,
    -45, -25, -16, -17,  3,  0,  -5, -33,
    -44, -16, -20,  -9, -1, 11,  -6, -71,
    -19, -13,   1,  17, 16,  7, -37, -26,
};

static const int RookEG[SQUARE_NB] = {
    13, 10, 18, 15, 12,  12,   8,   5,
    11, 13, 13, 11, -3,   3,   8,   3,
     7,  7,  7,  5,  4,  -3,  -5,  -3,
     4,  3, 13,  1,  2,   1,  -1,   2,
     3,  5,  8,  4, -5,  -6,  -8, -11,
    -4,  0, -5, -1, -7, -12,  -8, -16,
    -6, -6,  0,  2, -9,  -9, -11,  -3,
    -9,  2,  3, -1, -5, -13,   4, -20,
};

static const int QueenMG[SQUARE_NB] = {
    -28,   0,  29,  12,  59,  44,  43,  45,
    -24, -39,  -5,   1, -16,  57,  28,  54,
    -13, -17,   7,   8,  29,  56,  47,  57,
    -27, -27, -16, -16,  -1,  17,  -2,   1,
     -9, -26,  -9, -10,  -2,  -4,   3,  -3,
    -14,   2, -11,  -2,  -5,   2,  14,   5,
    -35,  -8,  11,   2,   8,  15,  -3,   1,
     -1, -18,  -9,  10, -15, -25, -31, -50,
};

static const int QueenEG[SQUARE_NB] = {
     -9,  22,  22,  27,  27,  19,  10,  20,
    -17,  20,  32,  41,  58,  25,  30,   0,
    -20,   6,   9,  49,  47,  35,  19,   9,
      3,  22,  24,  45,  57,  40,  57,  36,
    -18,  28,  19,  47,  31,  34,  39,  23,
    -16, -27,  15,   6,   9,  17,  10,   5,
    -22, -23, -30, -16, -16, -23, -36, -32,
    -33, -28, -22, -43,  -5, -32, -20, -41,
};

static const int KingMG[SQUARE_NB] = {
    -65,  23,  16, -15, -56, -34,   2,  13,
     29,  -1, -20,  -7,  -8,  -4, -38, -29,
     -9,  24,   2, -16, -20,   6,  22, -22,
    -17, -20, -12, -27, -30, -25, -14, -36,
    -49,  -1, -27, -39, -46, -44, -33, -51,
    -14, -14, -22, -46, -44, -30, -15, -27,
      1,   7,  -8, -64, -43, -16,   9,   8,
    -15,  36,  12, -54,   8, -28,  24,  14,
};

static const int KingEG[SQUARE_NB] = {
    -74, -35, -18, -18, -11,  15,   4, -17,
    -12,  17,  14,  17,  17,  38,  23,  11,
     10,  17,  23,  15,  20,  45,  44,  13,
     -8,  22,  24,  27,  26,  33,  26,   3,
    -18,  -4,  21,  24,  27,  23,   9, -11,
    -19,  -3,  11,  21,  23,  16,   7,  -9,
    -27, -11,   4,  13,  14,   4,  -5, -17,
    -53, -34, -21, -11, -28, -14, -24, -43,
};

// Evaluation parameters
static constexpr int BISHOP_PAIR_MG = 30;
static constexpr int BISHOP_PAIR_EG = 50;
static constexpr int ROOK_OPEN_FILE_MG = 25;
static constexpr int ROOK_OPEN_FILE_EG = 10;
static constexpr int ROOK_SEMI_OPEN_FILE_MG = 12;
static constexpr int ROOK_SEMI_OPEN_FILE_EG = 8;
static constexpr int DOUBLED_PAWN_MG = -10;
static constexpr int DOUBLED_PAWN_EG = -20;
static constexpr int ISOLATED_PAWN_MG = -15;
static constexpr int ISOLATED_PAWN_EG = -20;
static constexpr int PASSED_PAWN_BONUS_MG[RANK_NB] = { 0, 5, 10, 20, 35, 60, 100, 0 };
static constexpr int PASSED_PAWN_BONUS_EG[RANK_NB] = { 0, 10, 20, 40, 70, 120, 200, 0 };
static constexpr int MOBILITY_KNIGHT_MG = 4;
static constexpr int MOBILITY_KNIGHT_EG = 4;
static constexpr int MOBILITY_BISHOP_MG = 5;
static constexpr int MOBILITY_BISHOP_EG = 5;
static constexpr int MOBILITY_ROOK_MG = 3;
static constexpr int MOBILITY_ROOK_EG = 4;
static constexpr int MOBILITY_QUEEN_MG = 1;
static constexpr int MOBILITY_QUEEN_EG = 2;
static constexpr int KING_PAWN_SHIELD_MG = 10;
static constexpr int KING_OPEN_FILE_PENALTY_MG = -25;

void init() {
    const int* mg_tables[PIECE_TYPE_NB] = { nullptr, PawnMG, KnightMG, BishopMG, RookMG, QueenMG, KingMG };
    const int* eg_tables[PIECE_TYPE_NB] = { nullptr, PawnEG, KnightEG, BishopEG, RookEG, QueenEG, KingEG };

    for (int pt = PAWN; pt <= KING; ++pt) {
        for (Square s = SQ_A1; s <= SQ_H8; ++s) {
            PST_MG[pt][s] = mg_tables[pt][s] + MaterialMG[pt];
            PST_EG[pt][s] = eg_tables[pt][s] + MaterialEG[pt];
        }
    }
}

static Square flip(Square s) { return Square(s ^ 56); }

// Adjacent files mask (for isolated pawn detection)
static Bitboard adjacent_files(File f) {
    Bitboard adj = 0;
    if (f > FILE_A) adj |= BB::FileBB[f - 1];
    if (f < FILE_H) adj |= BB::FileBB[f + 1];
    return adj;
}

// Passed pawn: no enemy pawns on same or adjacent files ahead
static Bitboard passed_pawn_mask(Color c, Square s) {
    File f = file_of(s);
    Rank r = rank_of(s);
    Bitboard mask = 0;
    Bitboard files = BB::FileBB[f] | adjacent_files(f);

    if (c == WHITE) {
        for (Rank rr = Rank(r + 1); rr <= RANK_7; rr = Rank(rr + 1))
            mask |= files & BB::RankBB[rr];
    } else {
        for (int rr = r - 1; rr >= RANK_2; --rr)
            mask |= files & BB::RankBB[rr];
    }
    return mask;
}

int evaluate(const Position& pos) {
    int mg[COLOR_NB] = {0, 0};
    int eg[COLOR_NB] = {0, 0};
    int phase = 0;

    Bitboard all_pawns[COLOR_NB] = { pos.pieces(WHITE, PAWN), pos.pieces(BLACK, PAWN) };
    Bitboard occupied = pos.pieces();

    // --- PST + Material ---
    for (Color c : {WHITE, BLACK}) {
        for (int pt = PAWN; pt <= KING; ++pt) {
            Bitboard bb = pos.pieces(c, PieceType(pt));
            while (bb) {
                Square s = BB::pop_lsb(bb);
                Square table_sq = (c == WHITE) ? s : flip(s);
                mg[c] += PST_MG[pt][table_sq];
                eg[c] += PST_EG[pt][table_sq];
                phase += PhaseWeight[pt];
            }
        }
    }

    // --- Pawn structure ---
    for (Color c : {WHITE, BLACK}) {
        Bitboard pawns = all_pawns[c];
        Bitboard temp = pawns;
        while (temp) {
            Square s = BB::pop_lsb(temp);
            File f = file_of(s);
            Rank r = (c == WHITE) ? rank_of(s) : Rank(RANK_8 - rank_of(s));

            // Doubled pawns
            if (BB::popcount(pawns & BB::FileBB[f]) > 1) {
                mg[c] += DOUBLED_PAWN_MG / 2; // Divide by 2 since counted once per pawn
                eg[c] += DOUBLED_PAWN_EG / 2;
            }

            // Isolated pawns
            if (!(pawns & adjacent_files(f))) {
                mg[c] += ISOLATED_PAWN_MG;
                eg[c] += ISOLATED_PAWN_EG;
            }

            // Passed pawns
            if (!(all_pawns[~c] & passed_pawn_mask(c, s))) {
                mg[c] += PASSED_PAWN_BONUS_MG[r];
                eg[c] += PASSED_PAWN_BONUS_EG[r];

                // King distance bonus (EG only, capped conservatively)
                Square own_ksq = pos.king_square(c);
                Square enemy_ksq = pos.king_square(~c);
                int own_dist = std::max(std::abs(file_of(own_ksq) - f),
                                        std::abs(rank_of(own_ksq) - rank_of(s)));
                int enemy_dist = std::max(std::abs(file_of(enemy_ksq) - f),
                                          std::abs(rank_of(enemy_ksq) - rank_of(s)));
                eg[c] += std::max(-10, std::min(15, (enemy_dist - own_dist) * 2));
            }
        }
    }

    // --- Bishop pair ---
    for (Color c : {WHITE, BLACK}) {
        if (pos.piece_count(c, BISHOP) >= 2) {
            mg[c] += BISHOP_PAIR_MG;
            eg[c] += BISHOP_PAIR_EG;
        }
    }

    // --- Rook on open/semi-open files ---
    for (Color c : {WHITE, BLACK}) {
        Bitboard rooks = pos.pieces(c, ROOK);
        while (rooks) {
            Square s = BB::pop_lsb(rooks);
            File f = file_of(s);
            bool own_pawns = all_pawns[c] & BB::FileBB[f];
            bool enemy_pawns = all_pawns[~c] & BB::FileBB[f];

            if (!own_pawns && !enemy_pawns) {
                mg[c] += ROOK_OPEN_FILE_MG;
                eg[c] += ROOK_OPEN_FILE_EG;
            } else if (!own_pawns) {
                mg[c] += ROOK_SEMI_OPEN_FILE_MG;
                eg[c] += ROOK_SEMI_OPEN_FILE_EG;
            }
        }
    }

    // --- Mobility ---
    // Count safe squares: not attacked by enemy pawns, not occupied by own pieces
    for (Color c : {WHITE, BLACK}) {
        Bitboard enemy_pawn_attacks = (c == WHITE)
            ? (BB::shift<SOUTH_EAST>(all_pawns[BLACK]) | BB::shift<SOUTH_WEST>(all_pawns[BLACK]))
            : (BB::shift<NORTH_EAST>(all_pawns[WHITE]) | BB::shift<NORTH_WEST>(all_pawns[WHITE]));
        Bitboard safe = ~(pos.pieces(c) | enemy_pawn_attacks);

        // Knight mobility
        Bitboard knights = pos.pieces(c, KNIGHT);
        while (knights) {
            Square s = BB::pop_lsb(knights);
            int mob = BB::popcount(BB::KnightAttacks[s] & safe);
            mg[c] += (mob - 4) * MOBILITY_KNIGHT_MG;
            eg[c] += (mob - 4) * MOBILITY_KNIGHT_EG;
        }

        // Bishop mobility
        Bitboard bishops = pos.pieces(c, BISHOP);
        while (bishops) {
            Square s = BB::pop_lsb(bishops);
            int mob = BB::popcount(BB::bishop_attacks(s, occupied) & safe);
            mg[c] += (mob - 7) * MOBILITY_BISHOP_MG;
            eg[c] += (mob - 7) * MOBILITY_BISHOP_EG;
        }

        // Rook mobility
        Bitboard rooks = pos.pieces(c, ROOK);
        while (rooks) {
            Square s = BB::pop_lsb(rooks);
            int mob = BB::popcount(BB::rook_attacks(s, occupied) & safe);
            mg[c] += (mob - 7) * MOBILITY_ROOK_MG;
            eg[c] += (mob - 7) * MOBILITY_ROOK_EG;
        }

        // Queen mobility
        Bitboard queens = pos.pieces(c, QUEEN);
        while (queens) {
            Square s = BB::pop_lsb(queens);
            int mob = BB::popcount(BB::queen_attacks(s, occupied) & safe);
            mg[c] += (mob - 14) * MOBILITY_QUEEN_MG;
            eg[c] += (mob - 14) * MOBILITY_QUEEN_EG;
        }
    }

    // --- King safety (middlegame only) ---
    for (Color c : {WHITE, BLACK}) {
        Square ksq = pos.king_square(c);
        File kf = file_of(ksq);

        // Pawn shield bonus
        Bitboard shield_area = BB::KingAttacks[ksq];
        if (c == WHITE) shield_area &= (BB::Rank2BB | BB::Rank3BB);
        else shield_area &= (BB::Rank6BB | BB::Rank7BB);
        int shield_pawns = BB::popcount(shield_area & all_pawns[c]);
        mg[c] += shield_pawns * KING_PAWN_SHIELD_MG;

        // Penalty for open files near king
        for (int df = -1; df <= 1; ++df) {
            int f = kf + df;
            if (f < 0 || f > 7) continue;
            if (!(all_pawns[c] & BB::FileBB[f]))
                mg[c] += KING_OPEN_FILE_PENALTY_MG;
        }
    }

    // Tempo bonus: small bonus for having the move
    static constexpr int TEMPO_MG = 15;
    static constexpr int TEMPO_EG = 10;
    mg[pos.side_to_move()] += TEMPO_MG;
    eg[pos.side_to_move()] += TEMPO_EG;

    int mg_score = mg[pos.side_to_move()] - mg[~pos.side_to_move()];
    int eg_score = eg[pos.side_to_move()] - eg[~pos.side_to_move()];

    // Tapered eval
    if (phase > TotalPhase) phase = TotalPhase;
    int score = (mg_score * phase + eg_score * (TotalPhase - phase)) / TotalPhase;

    return score;
}

} // namespace Eval
