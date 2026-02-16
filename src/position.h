#pragma once
#include "types.h"
#include "bitboard.h"
#include "move.h"
#include <string>

struct StateInfo {
    Key        key;
    CastlingRight castling;
    Square     ep_square;
    int        halfmove_clock;
    int        fullmove;
    Piece      captured;
    int        plies_from_null;

    // Incremental evaluation scores
    int pst_mg[COLOR_NB];
    int pst_eg[COLOR_NB];
    int game_phase;
};

class Position {
public:
    Position();
    Position& set(const std::string& fen);
    std::string fen() const;

    // Piece access
    Bitboard pieces() const;
    Bitboard pieces(Color c) const;
    Bitboard pieces(PieceType pt) const;
    Bitboard pieces(Color c, PieceType pt) const;
    Bitboard pieces(PieceType pt1, PieceType pt2) const;
    Bitboard pieces(Color c, PieceType pt1, PieceType pt2) const;
    Piece piece_on(Square s) const;
    Square king_square(Color c) const;
    int piece_count(Color c, PieceType pt) const;

    // State
    Color side_to_move() const;
    CastlingRight castling_rights() const;
    Square ep_square() const;
    int halfmove_clock() const;
    Key key() const;
    bool is_draw() const;
    int game_phase() const;

    // Check detection
    Bitboard checkers() const;
    Bitboard attackers_to(Square s) const;
    Bitboard attackers_to(Square s, Bitboard occupied) const;
    bool is_in_check() const;

    // Move legality
    bool is_pseudo_legal(Move m) const;
    bool is_legal(Move m) const;
    bool gives_check(Move m) const;

    // Pin detection
    Bitboard pinned_pieces(Color c) const;
    Bitboard blockers_for_king(Color c) const;

    // Make/unmake
    void do_move(Move m, StateInfo& new_st);
    void undo_move(Move m);
    void do_null_move(StateInfo& new_st);
    void undo_null_move();

    // SEE
    bool see_ge(Move m, int threshold) const;

    // Debug
    void print() const;

    // Zobrist keys
    static void init_zobrist();

private:
    void put_piece(Piece pc, Square s);
    void remove_piece(Square s);
    void move_piece(Square from, Square to);
    void update_checkers();

    Bitboard by_type_[PIECE_TYPE_NB];
    Bitboard by_color_[COLOR_NB];
    Piece board_[SQUARE_NB];
    Color side_to_move_;
    static constexpr int MAX_STATE = MAX_PLY + 512;
    StateInfo state_stack_[MAX_STATE];
    int state_idx_;

    Bitboard checkers_;
    Bitboard pinned_[COLOR_NB];

    // Castling helpers
    static const Square CastlingKingTo[4];    // {SQ_G1, SQ_C1, SQ_G8, SQ_C8}
    static const Square CastlingRookFrom[4];  // {SQ_H1, SQ_A1, SQ_H8, SQ_A8}
    static const Square CastlingRookTo[4];    // {SQ_F1, SQ_D1, SQ_F8, SQ_D8}

    // Castling path squares that must be empty and not attacked
    static const Bitboard CastlingPath[4];

    static Key zobrist_piece[PIECE_NB][SQUARE_NB];
    static Key zobrist_ep[FILE_NB];
    static Key zobrist_castling[CASTLING_RIGHT_NB];
    static Key zobrist_side;
};

// Inline implementations
inline Bitboard Position::pieces() const { return by_color_[WHITE] | by_color_[BLACK]; }
inline Bitboard Position::pieces(Color c) const { return by_color_[c]; }
inline Bitboard Position::pieces(PieceType pt) const { return by_type_[pt]; }
inline Bitboard Position::pieces(Color c, PieceType pt) const { return by_color_[c] & by_type_[pt]; }
inline Bitboard Position::pieces(PieceType pt1, PieceType pt2) const { return by_type_[pt1] | by_type_[pt2]; }
inline Bitboard Position::pieces(Color c, PieceType pt1, PieceType pt2) const { return by_color_[c] & (by_type_[pt1] | by_type_[pt2]); }
inline Piece Position::piece_on(Square s) const { return board_[s]; }
inline Square Position::king_square(Color c) const { return BB::lsb(pieces(c, KING)); }
inline Color Position::side_to_move() const { return side_to_move_; }
inline CastlingRight Position::castling_rights() const { return state_stack_[state_idx_].castling; }
inline Square Position::ep_square() const { return state_stack_[state_idx_].ep_square; }
inline int Position::halfmove_clock() const { return state_stack_[state_idx_].halfmove_clock; }
inline Key Position::key() const { return state_stack_[state_idx_].key; }
inline Bitboard Position::checkers() const { return checkers_; }
inline bool Position::is_in_check() const { return checkers_ != 0; }
inline int Position::game_phase() const { return state_stack_[state_idx_].game_phase; }
