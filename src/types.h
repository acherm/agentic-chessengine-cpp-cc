#pragma once
#include <cstdint>
#include <cassert>
#include <string>

using Bitboard = uint64_t;
using Key = uint64_t;

enum Color : int { WHITE, BLACK, COLOR_NB = 2 };

enum PieceType : int {
    NO_PIECE_TYPE, PAWN, KNIGHT, BISHOP, ROOK, QUEEN, KING,
    PIECE_TYPE_NB = 7
};

enum Piece : int {
    NO_PIECE,
    W_PAWN = 1, W_KNIGHT, W_BISHOP, W_ROOK, W_QUEEN, W_KING,
    B_PAWN = 9, B_KNIGHT, B_BISHOP, B_ROOK, B_QUEEN, B_KING,
    PIECE_NB = 16
};

enum Square : int {
    SQ_A1, SQ_B1, SQ_C1, SQ_D1, SQ_E1, SQ_F1, SQ_G1, SQ_H1,
    SQ_A2, SQ_B2, SQ_C2, SQ_D2, SQ_E2, SQ_F2, SQ_G2, SQ_H2,
    SQ_A3, SQ_B3, SQ_C3, SQ_D3, SQ_E3, SQ_F3, SQ_G3, SQ_H3,
    SQ_A4, SQ_B4, SQ_C4, SQ_D4, SQ_E4, SQ_F4, SQ_G4, SQ_H4,
    SQ_A5, SQ_B5, SQ_C5, SQ_D5, SQ_E5, SQ_F5, SQ_G5, SQ_H5,
    SQ_A6, SQ_B6, SQ_C6, SQ_D6, SQ_E6, SQ_F6, SQ_G6, SQ_H6,
    SQ_A7, SQ_B7, SQ_C7, SQ_D7, SQ_E7, SQ_F7, SQ_G7, SQ_H7,
    SQ_A8, SQ_B8, SQ_C8, SQ_D8, SQ_E8, SQ_F8, SQ_G8, SQ_H8,
    SQ_NONE = 64, SQUARE_NB = 64
};

enum File : int { FILE_A, FILE_B, FILE_C, FILE_D, FILE_E, FILE_F, FILE_G, FILE_H, FILE_NB };
enum Rank : int { RANK_1, RANK_2, RANK_3, RANK_4, RANK_5, RANK_6, RANK_7, RANK_8, RANK_NB };

enum CastlingRight : int {
    NO_CASTLING,
    WHITE_OO  = 1,
    WHITE_OOO = 2,
    BLACK_OO  = 4,
    BLACK_OOO = 8,
    ALL_CASTLING = 15,
    CASTLING_RIGHT_NB = 16
};

enum Direction : int {
    NORTH =  8, SOUTH = -8, EAST =  1, WEST = -1,
    NORTH_EAST = 9, NORTH_WEST = 7,
    SOUTH_EAST = -7, SOUTH_WEST = -9
};

// Score type for tapered eval (mg, eg packed into int)
enum Score : int { SCORE_ZERO };

constexpr int VALUE_ZERO     = 0;
constexpr int VALUE_DRAW     = 0;
constexpr int VALUE_MATE     = 32000;
constexpr int VALUE_INFINITE = 32001;
constexpr int VALUE_NONE     = 32002;

constexpr int VALUE_MATE_IN_MAX_PLY = VALUE_MATE - 128;
constexpr int VALUE_MATED_IN_MAX_PLY = -VALUE_MATE_IN_MAX_PLY;

constexpr int MAX_PLY   = 128;
constexpr int MAX_MOVES = 256;

// Piece values
constexpr int PieceValue[PIECE_TYPE_NB] = { 0, 100, 320, 330, 500, 900, 0 };

// Operator overloads for enum arithmetic
constexpr Square operator+(Square s, Direction d) { return Square(int(s) + int(d)); }
constexpr Square operator-(Square s, Direction d) { return Square(int(s) - int(d)); }
inline Square& operator+=(Square& s, Direction d) { return s = s + d; }
inline Square& operator-=(Square& s, Direction d) { return s = s - d; }
inline Square& operator++(Square& s) { return s = Square(int(s) + 1); }

constexpr Color operator~(Color c) { return Color(c ^ 1); }
constexpr CastlingRight operator|(CastlingRight a, CastlingRight b) { return CastlingRight(int(a) | int(b)); }
constexpr CastlingRight operator&(CastlingRight a, CastlingRight b) { return CastlingRight(int(a) & int(b)); }
inline CastlingRight& operator|=(CastlingRight& a, CastlingRight b) { return a = a | b; }
inline CastlingRight& operator&=(CastlingRight& a, CastlingRight b) { return a = a & b; }
constexpr CastlingRight operator~(CastlingRight c) { return CastlingRight(~int(c) & 15); }

constexpr Direction operator*(int i, Direction d) { return Direction(i * int(d)); }
constexpr Direction operator-(Direction d) { return Direction(-int(d)); }

constexpr Square make_square(File f, Rank r) { return Square((r << 3) + f); }
constexpr File file_of(Square s) { return File(s & 7); }
constexpr Rank rank_of(Square s) { return Rank(s >> 3); }
constexpr Rank relative_rank(Color c, Rank r) { return Rank(r ^ (c * 7)); }
constexpr Rank relative_rank(Color c, Square s) { return relative_rank(c, rank_of(s)); }
constexpr Direction pawn_push(Color c) { return c == WHITE ? NORTH : SOUTH; }

constexpr Piece make_piece(Color c, PieceType pt) { return Piece((c << 3) | pt); }
constexpr PieceType type_of(Piece p) { return PieceType(p & 7); }
constexpr Color color_of(Piece p) { return Color(p >> 3); }

constexpr bool is_ok(Square s) { return s >= SQ_A1 && s <= SQ_H8; }

inline std::string square_to_string(Square s) {
    return std::string{char('a' + file_of(s)), char('1' + rank_of(s))};
}
