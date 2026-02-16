#include "bitboard.h"
#include <cstring>

namespace BB {

Bitboard SquareBB[SQUARE_NB];
Bitboard PawnAttacks[COLOR_NB][SQUARE_NB];
Bitboard KnightAttacks[SQUARE_NB];
Bitboard KingAttacks[SQUARE_NB];
Bitboard BetweenBB[SQUARE_NB][SQUARE_NB];
Bitboard LineBB[SQUARE_NB][SQUARE_NB];

Magic BishopMagics[SQUARE_NB];
Magic RookMagics[SQUARE_NB];

// Attack tables storage
static Bitboard BishopTable[5248];
static Bitboard RookTable[102400];

// Known-good magic numbers for rook
static const Bitboard RookMagicNumbers[SQUARE_NB] = {
    0x0080001020400080ULL, 0x0040001000200040ULL, 0x0080081000200080ULL, 0x0080040800100080ULL,
    0x0080020400080080ULL, 0x0080010200040080ULL, 0x0080008001000200ULL, 0x0080002040800100ULL,
    0x0000800020400080ULL, 0x0000400020005000ULL, 0x0000801000200080ULL, 0x0000800800100080ULL,
    0x0000800400080080ULL, 0x0000800200040080ULL, 0x0000800100020080ULL, 0x0000800040800100ULL,
    0x0000208000400080ULL, 0x0000404000201000ULL, 0x0000808010002000ULL, 0x0000808008001000ULL,
    0x0000808004000800ULL, 0x0000808002000400ULL, 0x0000010100020004ULL, 0x0000020000408104ULL,
    0x0000208080004000ULL, 0x0000200040005000ULL, 0x0000100080200080ULL, 0x0000080080100080ULL,
    0x0000040080080080ULL, 0x0000020080040080ULL, 0x0000010080800200ULL, 0x0000800080004100ULL,
    0x0000204000800080ULL, 0x0000200040401000ULL, 0x0000100080802000ULL, 0x0000080080801000ULL,
    0x0000040080800800ULL, 0x0000020080800400ULL, 0x0000020001010004ULL, 0x0000800040800100ULL,
    0x0000204000808000ULL, 0x0000200040008080ULL, 0x0000100020008080ULL, 0x0000080010008080ULL,
    0x0000040008008080ULL, 0x0000020004008080ULL, 0x0000010002008080ULL, 0x0000004081020004ULL,
    0x0000204000800080ULL, 0x0000200040008080ULL, 0x0000100020008080ULL, 0x0000080010008080ULL,
    0x0000040008008080ULL, 0x0000020004008080ULL, 0x0000800100020080ULL, 0x0000800041000080ULL,
    0x00FFFCDDFCED714AULL, 0x007FFCDDFCED714AULL, 0x003FFFCDFFD88096ULL, 0x0000040810002101ULL,
    0x0001000204080011ULL, 0x0001000204000801ULL, 0x0001000082000401ULL, 0x0001FFFAABFAD1A2ULL,
};

// Known-good magic numbers for bishop
static const Bitboard BishopMagicNumbers[SQUARE_NB] = {
    0x0002020202020200ULL, 0x0002020202020000ULL, 0x0004010202000000ULL, 0x0004040080000000ULL,
    0x0001104000000000ULL, 0x0000821040000000ULL, 0x0000410410400000ULL, 0x0000104104104000ULL,
    0x0000040404040400ULL, 0x0000020202020200ULL, 0x0000040102020000ULL, 0x0000040400800000ULL,
    0x0000011040000000ULL, 0x0000008210400000ULL, 0x0000004104104000ULL, 0x0000002082082000ULL,
    0x0004000808080800ULL, 0x0002000404040400ULL, 0x0001000202020200ULL, 0x0000800802004000ULL,
    0x0000800400A00000ULL, 0x0000200100884000ULL, 0x0000400082082000ULL, 0x0000200041041000ULL,
    0x0002080010101000ULL, 0x0001040008080800ULL, 0x0000208004010400ULL, 0x0000404004010200ULL,
    0x0000840000802000ULL, 0x0000404002011000ULL, 0x0000808001041000ULL, 0x0000404000820800ULL,
    0x0001041000202000ULL, 0x0000820800101000ULL, 0x0000104400080800ULL, 0x0000020080080080ULL,
    0x0000404040040100ULL, 0x0000808100020100ULL, 0x0001010100020800ULL, 0x0000808080010400ULL,
    0x0000820820004000ULL, 0x0000410410002000ULL, 0x0000082088001000ULL, 0x0000002011000800ULL,
    0x0000080100400400ULL, 0x0001010101000200ULL, 0x0002020202000400ULL, 0x0001010101000200ULL,
    0x0000410410400000ULL, 0x0000208208200000ULL, 0x0000002084100000ULL, 0x0000000020880000ULL,
    0x0000001002020000ULL, 0x0000040408020000ULL, 0x0004040404040000ULL, 0x0002020202020000ULL,
    0x0000104104104000ULL, 0x0000002082082000ULL, 0x0000000020841000ULL, 0x0000000000208800ULL,
    0x0000000010020200ULL, 0x0000000404080200ULL, 0x0000040404040400ULL, 0x0002020202020200ULL,
};

// Compute sliding attacks for a given square, directions, and occupied squares
static Bitboard sliding_attack(Square sq, Bitboard occupied, const Direction deltas[4]) {
    Bitboard attack = 0;
    for (int i = 0; i < 4; ++i) {
        Square s = sq;
        while (true) {
            int f = file_of(s), r = rank_of(s);
            int df = 0, dr = 0;
            if (deltas[i] == NORTH) dr = 1;
            else if (deltas[i] == SOUTH) dr = -1;
            else if (deltas[i] == EAST) df = 1;
            else if (deltas[i] == WEST) df = -1;
            else if (deltas[i] == NORTH_EAST) { df = 1; dr = 1; }
            else if (deltas[i] == NORTH_WEST) { df = -1; dr = 1; }
            else if (deltas[i] == SOUTH_EAST) { df = 1; dr = -1; }
            else if (deltas[i] == SOUTH_WEST) { df = -1; dr = -1; }
            f += df; r += dr;
            if (f < 0 || f > 7 || r < 0 || r > 7) break;
            s = make_square(File(f), Rank(r));
            attack |= square_bb(s);
            if (occupied & square_bb(s)) break;
        }
    }
    return attack;
}

static Bitboard compute_rook_mask(Square s) {
    const Direction deltas[] = { NORTH, SOUTH, EAST, WEST };
    Bitboard edges = ((Rank1BB | Rank8BB) & ~RankBB[rank_of(s)]) |
                     ((FileABB | FileHBB) & ~FileBB[file_of(s)]);
    return sliding_attack(s, 0, deltas) & ~edges;
}

static Bitboard compute_bishop_mask(Square s) {
    const Direction deltas[] = { NORTH_EAST, NORTH_WEST, SOUTH_EAST, SOUTH_WEST };
    Bitboard edges = (Rank1BB | Rank8BB | FileABB | FileHBB);
    return sliding_attack(s, 0, deltas) & ~edges;
}

static void init_magics(Magic magics[], Bitboard table[], const Bitboard magic_numbers[],
                         const Direction deltas[4]) {
    Bitboard* ptr = table;
    for (Square s = SQ_A1; s <= SQ_H8; ++s) {
        Magic& m = magics[s];
        m.mask = (deltas[0] == NORTH) ? compute_rook_mask(s) : compute_bishop_mask(s);
        m.magic = magic_numbers[s];
        m.shift = 64 - popcount(m.mask);
        m.attacks = ptr;

        int size = 1 << popcount(m.mask);

        // Enumerate all subsets of the mask
        Bitboard occ = 0;
        do {
            unsigned idx = m.index(occ);
            m.attacks[idx] = sliding_attack(s, occ, deltas);
            occ = (occ - m.mask) & m.mask; // Carry-Rippler
        } while (occ);

        ptr += size;
    }
}

void init() {
    // Square bitboards
    for (Square s = SQ_A1; s <= SQ_H8; ++s)
        SquareBB[s] = 1ULL << s;

    // Pawn attacks
    for (Square s = SQ_A1; s <= SQ_H8; ++s) {
        Bitboard bb = square_bb(s);
        PawnAttacks[WHITE][s] = shift_north_east(bb) | shift_north_west(bb);
        PawnAttacks[BLACK][s] = shift_south_east(bb) | shift_south_west(bb);
    }

    // Knight attacks
    for (Square s = SQ_A1; s <= SQ_H8; ++s) {
        Bitboard bb = square_bb(s);
        KnightAttacks[s] = 0;
        // All 8 knight moves with edge wrapping checks
        KnightAttacks[s] |= (bb & ~(FileABB | FileBBB)) << 6;   // NNW-like
        KnightAttacks[s] |= (bb & ~FileABB) << 15;              // NWW-like
        KnightAttacks[s] |= (bb & ~FileHBB) << 17;              // NEE-like
        KnightAttacks[s] |= (bb & ~(FileGBB | FileHBB)) << 10;  // NNE-like
        KnightAttacks[s] |= (bb & ~(FileGBB | FileHBB)) >> 6;   // SSE-like
        KnightAttacks[s] |= (bb & ~FileHBB) >> 15;              // SEE-like
        KnightAttacks[s] |= (bb & ~FileABB) >> 17;              // SWW-like
        KnightAttacks[s] |= (bb & ~(FileABB | FileBBB)) >> 10;  // SSW-like
    }

    // King attacks
    for (Square s = SQ_A1; s <= SQ_H8; ++s) {
        Bitboard bb = square_bb(s);
        KingAttacks[s] = shift_north(bb) | shift_south(bb) | shift_east(bb) | shift_west(bb)
                       | shift_north_east(bb) | shift_north_west(bb)
                       | shift_south_east(bb) | shift_south_west(bb);
    }

    // Magic bitboards
    const Direction rook_deltas[] = { NORTH, SOUTH, EAST, WEST };
    const Direction bishop_deltas[] = { NORTH_EAST, NORTH_WEST, SOUTH_EAST, SOUTH_WEST };
    init_magics(RookMagics, RookTable, RookMagicNumbers, rook_deltas);
    init_magics(BishopMagics, BishopTable, BishopMagicNumbers, bishop_deltas);

    // BetweenBB and LineBB
    std::memset(BetweenBB, 0, sizeof(BetweenBB));
    std::memset(LineBB, 0, sizeof(LineBB));

    for (Square s1 = SQ_A1; s1 <= SQ_H8; ++s1) {
        for (Square s2 = SQ_A1; s2 <= SQ_H8; ++s2) {
            if (s1 == s2) continue;

            // Check if they're on same rook or bishop line
            Bitboard r1 = rook_attacks(s1, 0);
            Bitboard b1 = bishop_attacks(s1, 0);

            if (r1 & square_bb(s2)) {
                LineBB[s1][s2] = (rook_attacks(s1, 0) & rook_attacks(s2, 0)) | square_bb(s1) | square_bb(s2);
                BetweenBB[s1][s2] = rook_attacks(s1, square_bb(s2)) & rook_attacks(s2, square_bb(s1));
            } else if (b1 & square_bb(s2)) {
                LineBB[s1][s2] = (bishop_attacks(s1, 0) & bishop_attacks(s2, 0)) | square_bb(s1) | square_bb(s2);
                BetweenBB[s1][s2] = bishop_attacks(s1, square_bb(s2)) & bishop_attacks(s2, square_bb(s1));
            }
        }
    }
}

} // namespace BB
