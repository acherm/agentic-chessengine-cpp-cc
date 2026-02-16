#pragma once
#include "types.h"

// 16-bit move encoding:
// bits 0-5:   from square
// bits 6-11:  to square
// bits 12-13: move type (0=normal, 1=promotion, 2=en passant, 3=castling)
// bits 14-15: promotion piece type (0=knight, 1=bishop, 2=rook, 3=queen)

enum MoveType : int {
    NORMAL    = 0,
    PROMOTION = 1 << 12,
    EN_PASSANT = 2 << 12,
    CASTLING  = 3 << 12
};

class Move {
public:
    Move() : data_(0) {}
    explicit Move(uint16_t d) : data_(d) {}

    static Move make(Square from, Square to) {
        return Move(uint16_t(from | (to << 6)));
    }
    static Move make(Square from, Square to, MoveType type) {
        return Move(uint16_t(from | (to << 6) | type));
    }
    static Move make_promotion(Square from, Square to, PieceType pt) {
        return Move(uint16_t(from | (to << 6) | PROMOTION | ((pt - KNIGHT) << 14)));
    }

    Square from() const { return Square(data_ & 0x3F); }
    Square to() const { return Square((data_ >> 6) & 0x3F); }
    MoveType type() const { return MoveType(data_ & (3 << 12)); }
    PieceType promotion_type() const { return PieceType((data_ >> 14) + KNIGHT); }

    uint16_t raw() const { return data_; }
    bool operator==(Move other) const { return data_ == other.data_; }
    bool operator!=(Move other) const { return data_ != other.data_; }
    explicit operator bool() const { return data_ != 0; }

    std::string to_string() const {
        if (!data_) return "(none)";
        std::string s = square_to_string(from()) + square_to_string(to());
        if (type() == PROMOTION) {
            s += "nbrq"[promotion_type() - KNIGHT];
        }
        return s;
    }

private:
    uint16_t data_;
};

const Move MOVE_NONE = Move();

struct ScoredMove {
    Move move;
    int score;
};
