#include "position.h"
#include <sstream>
#include <iostream>
#include <random>
#include <cstring>
#include <algorithm>

// Castling tables
const Square Position::CastlingKingTo[4]   = { SQ_G1, SQ_C1, SQ_G8, SQ_C8 };
const Square Position::CastlingRookFrom[4] = { SQ_H1, SQ_A1, SQ_H8, SQ_A8 };
const Square Position::CastlingRookTo[4]   = { SQ_F1, SQ_D1, SQ_F8, SQ_D8 };

const Bitboard Position::CastlingPath[4] = {
    (1ULL << SQ_F1) | (1ULL << SQ_G1),                       // WHITE_OO
    (1ULL << SQ_D1) | (1ULL << SQ_C1) | (1ULL << SQ_B1),    // WHITE_OOO
    (1ULL << SQ_F8) | (1ULL << SQ_G8),                       // BLACK_OO
    (1ULL << SQ_D8) | (1ULL << SQ_C8) | (1ULL << SQ_B8),    // BLACK_OOO
};

// Squares the king passes through (must not be attacked)
static const Bitboard CastlingKingPath[4] = {
    (1ULL << SQ_E1) | (1ULL << SQ_F1) | (1ULL << SQ_G1),    // WHITE_OO
    (1ULL << SQ_E1) | (1ULL << SQ_D1) | (1ULL << SQ_C1),    // WHITE_OOO
    (1ULL << SQ_E8) | (1ULL << SQ_F8) | (1ULL << SQ_G8),    // BLACK_OO
    (1ULL << SQ_E8) | (1ULL << SQ_D8) | (1ULL << SQ_C8),    // BLACK_OOO
};

Key Position::zobrist_piece[PIECE_NB][SQUARE_NB];
Key Position::zobrist_ep[FILE_NB];
Key Position::zobrist_castling[CASTLING_RIGHT_NB];
Key Position::zobrist_side;

void Position::init_zobrist() {
    std::mt19937_64 rng(1070372);
    for (int p = 0; p < PIECE_NB; ++p)
        for (int s = 0; s < SQUARE_NB; ++s)
            zobrist_piece[p][s] = rng();
    for (int f = 0; f < FILE_NB; ++f)
        zobrist_ep[f] = rng();
    for (int c = 0; c < CASTLING_RIGHT_NB; ++c)
        zobrist_castling[c] = rng();
    zobrist_side = rng();
}

Position::Position() : side_to_move_(WHITE), state_idx_(0) {
    std::memset(by_type_, 0, sizeof(by_type_));
    std::memset(by_color_, 0, sizeof(by_color_));
    std::memset(board_, 0, sizeof(board_));
    std::memset(state_stack_, 0, sizeof(state_stack_));
    checkers_ = 0;
    pinned_[WHITE] = pinned_[BLACK] = 0;
    state_stack_[0].ep_square = SQ_NONE;
}

void Position::put_piece(Piece pc, Square s) {
    board_[s] = pc;
    by_type_[type_of(pc)] |= BB::square_bb(s);
    by_color_[color_of(pc)] |= BB::square_bb(s);
}

void Position::remove_piece(Square s) {
    Piece pc = board_[s];
    by_type_[type_of(pc)] ^= BB::square_bb(s);
    by_color_[color_of(pc)] ^= BB::square_bb(s);
    board_[s] = NO_PIECE;
}

void Position::move_piece(Square from, Square to) {
    Piece pc = board_[from];
    Bitboard fromTo = BB::square_bb(from) | BB::square_bb(to);
    by_type_[type_of(pc)] ^= fromTo;
    by_color_[color_of(pc)] ^= fromTo;
    board_[from] = NO_PIECE;
    board_[to] = pc;
}

Position& Position::set(const std::string& fen) {
    std::memset(by_type_, 0, sizeof(by_type_));
    std::memset(by_color_, 0, sizeof(by_color_));
    std::memset(board_, 0, sizeof(board_));

    std::istringstream ss(fen);
    std::string board_str, color, castling, ep;
    int halfmove = 0, fullmove = 1;
    ss >> board_str >> color >> castling >> ep;
    if (ss >> halfmove) ss >> fullmove;

    // Parse board
    Square s = SQ_A8;
    for (char c : board_str) {
        if (c == '/') {
            s = Square(s - 16); // Go to start of next rank down
        } else if (c >= '1' && c <= '8') {
            s = Square(s + (c - '0'));
        } else {
            Piece pc = NO_PIECE;
            switch (c) {
                case 'P': pc = W_PAWN;   break; case 'N': pc = W_KNIGHT; break;
                case 'B': pc = W_BISHOP; break; case 'R': pc = W_ROOK;   break;
                case 'Q': pc = W_QUEEN;  break; case 'K': pc = W_KING;   break;
                case 'p': pc = B_PAWN;   break; case 'n': pc = B_KNIGHT; break;
                case 'b': pc = B_BISHOP; break; case 'r': pc = B_ROOK;   break;
                case 'q': pc = B_QUEEN;  break; case 'k': pc = B_KING;   break;
            }
            if (pc != NO_PIECE) put_piece(pc, s);
            ++s;
        }
    }

    side_to_move_ = (color == "b") ? BLACK : WHITE;

    state_idx_ = 0;
    StateInfo& st = state_stack_[0];
    st = {};

    // Castling
    st.castling = NO_CASTLING;
    if (castling != "-") {
        for (char c : castling) {
            if (c == 'K') st.castling |= WHITE_OO;
            if (c == 'Q') st.castling |= WHITE_OOO;
            if (c == 'k') st.castling |= BLACK_OO;
            if (c == 'q') st.castling |= BLACK_OOO;
        }
    }

    // En passant
    st.ep_square = SQ_NONE;
    if (ep != "-" && ep.length() == 2) {
        st.ep_square = make_square(File(ep[0] - 'a'), Rank(ep[1] - '1'));
    }

    st.halfmove_clock = halfmove;
    st.fullmove = fullmove;
    st.captured = NO_PIECE;
    st.plies_from_null = 0;

    // Compute Zobrist key
    st.key = 0;
    for (Square sq = SQ_A1; sq <= SQ_H8; ++sq) {
        if (board_[sq] != NO_PIECE)
            st.key ^= zobrist_piece[board_[sq]][sq];
    }
    if (side_to_move_ == BLACK) st.key ^= zobrist_side;
    st.key ^= zobrist_castling[st.castling];
    if (st.ep_square != SQ_NONE)
        st.key ^= zobrist_ep[file_of(st.ep_square)];

    // Compute game phase and PST scores (initialized in evaluate)
    st.game_phase = 0;
    st.pst_mg[WHITE] = st.pst_mg[BLACK] = 0;
    st.pst_eg[WHITE] = st.pst_eg[BLACK] = 0;

    update_checkers();

    return *this;
}

std::string Position::fen() const {
    std::string s;
    for (Rank r = RANK_8; r >= RANK_1; r = Rank(r - 1)) {
        int empty = 0;
        for (File f = FILE_A; f <= FILE_H; f = File(f + 1)) {
            Piece pc = board_[make_square(f, r)];
            if (pc == NO_PIECE) {
                empty++;
            } else {
                if (empty) { s += char('0' + empty); empty = 0; }
                const char* pieces = " PNBRQK  pnbrqk";
                s += pieces[pc];
            }
        }
        if (empty) s += char('0' + empty);
        if (r > RANK_1) s += '/';
    }

    s += (side_to_move_ == WHITE) ? " w " : " b ";

    const StateInfo& st = state_stack_[state_idx_];
    std::string castling_str;
    if (st.castling & WHITE_OO)  castling_str += 'K';
    if (st.castling & WHITE_OOO) castling_str += 'Q';
    if (st.castling & BLACK_OO)  castling_str += 'k';
    if (st.castling & BLACK_OOO) castling_str += 'q';
    s += castling_str.empty() ? "-" : castling_str;

    s += ' ';
    s += (st.ep_square != SQ_NONE) ? square_to_string(st.ep_square) : "-";
    s += ' ' + std::to_string(st.halfmove_clock);
    s += ' ' + std::to_string(st.fullmove);

    return s;
}

Bitboard Position::attackers_to(Square s) const {
    return attackers_to(s, pieces());
}

Bitboard Position::attackers_to(Square s, Bitboard occupied) const {
    return (BB::PawnAttacks[BLACK][s] & pieces(WHITE, PAWN))
         | (BB::PawnAttacks[WHITE][s] & pieces(BLACK, PAWN))
         | (BB::KnightAttacks[s]      & pieces(KNIGHT))
         | (BB::bishop_attacks(s, occupied) & pieces(BISHOP, QUEEN))
         | (BB::rook_attacks(s, occupied)   & pieces(ROOK, QUEEN))
         | (BB::KingAttacks[s]         & pieces(KING));
}

void Position::update_checkers() {
    assert(pieces(WHITE, KING) && "White king missing!");
    assert(pieces(BLACK, KING) && "Black king missing!");
    Square ksq = king_square(side_to_move_);
    checkers_ = attackers_to(ksq) & pieces(~side_to_move_);

    // Compute pinned pieces
    for (Color c : {WHITE, BLACK}) {
        Square kingSq = king_square(c);
        Bitboard snipers = ((BB::rook_attacks(kingSq, 0) & pieces(ROOK, QUEEN))
                          | (BB::bishop_attacks(kingSq, 0) & pieces(BISHOP, QUEEN)))
                         & pieces(~c);
        pinned_[c] = 0;
        while (snipers) {
            Square sniperSq = BB::pop_lsb(snipers);
            Bitboard between = BB::BetweenBB[kingSq][sniperSq] & pieces();
            if (!BB::more_than_one(between))
                pinned_[c] |= between & pieces(c);
        }
    }
}

Bitboard Position::pinned_pieces(Color c) const {
    return pinned_[c];
}

Bitboard Position::blockers_for_king(Color c) const {
    Square kingSq = king_square(c);
    Bitboard blockers = 0;
    Bitboard snipers = ((BB::rook_attacks(kingSq, 0) & pieces(ROOK, QUEEN))
                      | (BB::bishop_attacks(kingSq, 0) & pieces(BISHOP, QUEEN)))
                     & pieces(~c);
    while (snipers) {
        Square sniperSq = BB::pop_lsb(snipers);
        Bitboard between = BB::BetweenBB[kingSq][sniperSq] & pieces();
        if (!BB::more_than_one(between))
            blockers |= between;
    }
    return blockers;
}

int Position::piece_count(Color c, PieceType pt) const {
    return BB::popcount(pieces(c, pt));
}

bool Position::is_pseudo_legal(Move m) const {
    if (!m) return false;
    Color us = side_to_move_;
    Color them = ~us;
    Square from = m.from();
    Square to = m.to();
    if (!is_ok(from) || !is_ok(to) || from == to) return false;

    Piece pc = board_[from];
    if (pc == NO_PIECE || color_of(pc) != us) return false;
    PieceType pt = type_of(pc);

    Piece target = board_[to];

    // Handle castling
    if (m.type() == CASTLING) {
        if (pt != KING) return false;
        if (checkers_) return false; // Can't castle out of check

        // Determine which castling
        CastlingRight cr = NO_CASTLING;
        if (us == WHITE && from == SQ_E1 && to == SQ_G1) cr = WHITE_OO;
        else if (us == WHITE && from == SQ_E1 && to == SQ_C1) cr = WHITE_OOO;
        else if (us == BLACK && from == SQ_E8 && to == SQ_G8) cr = BLACK_OO;
        else if (us == BLACK && from == SQ_E8 && to == SQ_C8) cr = BLACK_OOO;
        else return false;

        if (!(castling_rights() & cr)) return false;

        // Check rook is present
        Square rookFrom;
        Bitboard path;
        if (cr == WHITE_OO)  { rookFrom = SQ_H1; path = (1ULL << SQ_F1) | (1ULL << SQ_G1); }
        else if (cr == WHITE_OOO) { rookFrom = SQ_A1; path = (1ULL << SQ_D1) | (1ULL << SQ_C1) | (1ULL << SQ_B1); }
        else if (cr == BLACK_OO)  { rookFrom = SQ_H8; path = (1ULL << SQ_F8) | (1ULL << SQ_G8); }
        else { rookFrom = SQ_A8; path = (1ULL << SQ_D8) | (1ULL << SQ_C8) | (1ULL << SQ_B8); }

        if (board_[rookFrom] != make_piece(us, ROOK)) return false;
        if (pieces() & path) return false; // Path must be clear

        return true;
    }

    // Can't capture own piece
    if (target != NO_PIECE && color_of(target) == us) return false;
    // Can't capture king
    if (target != NO_PIECE && type_of(target) == KING) return false;

    // Handle en passant
    if (m.type() == EN_PASSANT) {
        if (pt != PAWN) return false;
        if (to != ep_square()) return false;
        Square capsq = to - pawn_push(us);
        if (board_[capsq] != make_piece(them, PAWN)) return false;
        return true;
    }

    // Handle promotion
    if (m.type() == PROMOTION) {
        if (pt != PAWN) return false;
        Rank promo_rank = (us == WHITE) ? RANK_8 : RANK_1;
        if (rank_of(to) != promo_rank) return false;
    }

    // Normal moves - check piece can reach target
    if (pt == PAWN) {
        // Pawn reaching promotion rank MUST be a PROMOTION move type
        Rank promo_rank = (us == WHITE) ? RANK_8 : RANK_1;
        if (rank_of(to) == promo_rank && m.type() != PROMOTION)
            return false;
        // Pawn captures
        if (BB::PawnAttacks[us][from] & BB::square_bb(to)) {
            // Must be a capture (not EP, handled above)
            return target != NO_PIECE;
        }
        // Single push
        Direction up = pawn_push(us);
        if (to == from + up && target == NO_PIECE)
            return true;
        // Double push
        Rank start_rank = (us == WHITE) ? RANK_2 : RANK_7;
        if (to == from + up + up && rank_of(from) == start_rank
            && target == NO_PIECE && board_[from + up] == NO_PIECE)
            return true;
        return false;
    }

    // Piece move: check the piece can attack the target square
    Bitboard attacks;
    switch (pt) {
        case KNIGHT: attacks = BB::KnightAttacks[from]; break;
        case BISHOP: attacks = BB::bishop_attacks(from, pieces()); break;
        case ROOK:   attacks = BB::rook_attacks(from, pieces()); break;
        case QUEEN:  attacks = BB::queen_attacks(from, pieces()); break;
        case KING:   attacks = BB::KingAttacks[from]; break;
        default:     return false;
    }
    return attacks & BB::square_bb(to);
}

bool Position::is_legal(Move m) const {
    Color us = side_to_move_;
    Square from = m.from();
    Square to = m.to();

    Square ksq = king_square(us);

    // En passant needs special handling
    if (m.type() == EN_PASSANT) {
        Square capsq = to - pawn_push(us);
        Bitboard occupied = (pieces() ^ BB::square_bb(from) ^ BB::square_bb(capsq)) | BB::square_bb(to);
        return !(BB::rook_attacks(ksq, occupied) & pieces(~us, ROOK, QUEEN))
            && !(BB::bishop_attacks(ksq, occupied) & pieces(~us, BISHOP, QUEEN));
    }

    // Castling: king must not pass through attacked squares
    if (m.type() == CASTLING) {
        Direction step = (to > from) ? EAST : WEST;
        for (Square s = from; s != to; s += step) {
            if (attackers_to(s, pieces()) & pieces(~us))
                return false;
        }
        if (attackers_to(to, pieces()) & pieces(~us))
            return false;
        return true; // Already checked not in check in is_pseudo_legal
    }

    // King moves: check the destination isn't attacked
    if (from == ksq) {
        Bitboard occupied = pieces() ^ BB::square_bb(from);
        return !(attackers_to(to, occupied) & pieces(~us));
    }

    // If pinned, the move must be along the pin ray
    if (pinned_[us] & BB::square_bb(from)) {
        if (!(BB::LineBB[ksq][from] & BB::square_bb(to)))
            return false;
    }

    // If in check, the move must block or capture the checker
    if (checkers_) {
        // Double check: only king moves are legal (already handled above)
        if (BB::more_than_one(checkers_))
            return false;
        // Must capture the checker or block
        Square checker = BB::lsb(checkers_);
        Bitboard target_bb = BB::BetweenBB[ksq][checker] | BB::square_bb(checker);
        return target_bb & BB::square_bb(to);
    }

    return true;
}

bool Position::gives_check(Move m) const {
    Square from = m.from();
    Square to = m.to();
    Square ksq = king_square(~side_to_move_);
    PieceType pt = type_of(piece_on(from));

    // Direct check
    if (m.type() == PROMOTION)
        pt = m.promotion_type();

    Bitboard attacks;
    switch (pt) {
        case PAWN:   attacks = BB::PawnAttacks[side_to_move_][to]; break;
        case KNIGHT: attacks = BB::KnightAttacks[to]; break;
        case BISHOP: attacks = BB::bishop_attacks(to, pieces() ^ BB::square_bb(from)); break;
        case ROOK:   attacks = BB::rook_attacks(to, pieces() ^ BB::square_bb(from)); break;
        case QUEEN:  attacks = BB::queen_attacks(to, pieces() ^ BB::square_bb(from)); break;
        default:     attacks = 0; break;
    }
    if (attacks & BB::square_bb(ksq))
        return true;

    // Discovered check
    if (BB::LineBB[ksq][from] && !(BB::LineBB[ksq][from] & BB::square_bb(to))) {
        Bitboard occupied = (pieces() ^ BB::square_bb(from)) | BB::square_bb(to);
        if ((BB::rook_attacks(ksq, occupied) & pieces(side_to_move_, ROOK, QUEEN)) ||
            (BB::bishop_attacks(ksq, occupied) & pieces(side_to_move_, BISHOP, QUEEN)))
            return true;
    }

    // Special cases
    if (m.type() == EN_PASSANT) {
        Square capsq = to - pawn_push(side_to_move_);
        Bitboard occupied = (pieces() ^ BB::square_bb(from) ^ BB::square_bb(capsq)) | BB::square_bb(to);
        return (BB::rook_attacks(ksq, occupied) & pieces(side_to_move_, ROOK, QUEEN)) ||
               (BB::bishop_attacks(ksq, occupied) & pieces(side_to_move_, BISHOP, QUEEN));
    }

    if (m.type() == CASTLING) {
        // The rook might give check
        Square rookTo = CastlingRookTo[0]; // simplified
        // Find which castling this is
        if (to == SQ_G1) rookTo = SQ_F1;
        else if (to == SQ_C1) rookTo = SQ_D1;
        else if (to == SQ_G8) rookTo = SQ_F8;
        else if (to == SQ_C8) rookTo = SQ_D8;
        Bitboard occupied = (pieces() ^ BB::square_bb(from)) | BB::square_bb(to) | BB::square_bb(rookTo);
        return BB::rook_attacks(rookTo, occupied) & BB::square_bb(ksq);
    }

    return false;
}

void Position::do_move(Move m, StateInfo& new_st) {
    Color us = side_to_move_;
    Color them = ~us;
    Square from = m.from();
    Square to = m.to();
    Piece pc = board_[from];
    assert(pc != NO_PIECE);
    assert(color_of(pc) == us);
    Piece captured = (m.type() == EN_PASSANT) ? make_piece(them, PAWN) : board_[to];
    assert(captured == NO_PIECE || type_of(captured) != KING);
    assert(state_idx_ + 1 < MAX_STATE);

    // Save state
    new_st = state_stack_[state_idx_]; // Copy current state
    new_st.captured = captured;
    new_st.plies_from_null = state_stack_[state_idx_].plies_from_null + 1;

    Key k = new_st.key ^ zobrist_side;

    // Remove old ep key
    if (new_st.ep_square != SQ_NONE)
        k ^= zobrist_ep[file_of(new_st.ep_square)];
    new_st.ep_square = SQ_NONE;

    // Remove old castling key, update castling rights
    k ^= zobrist_castling[new_st.castling];

    // Update castling rights
    static const CastlingRight CastlingRightsMask[SQUARE_NB] = {
        CastlingRight(~WHITE_OOO), CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING),
        CastlingRight(~(WHITE_OO | WHITE_OOO)), CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING), CastlingRight(~WHITE_OO),
        CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING),
        CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING),
        CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING),
        CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING),
        CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING),
        CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING),
        CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING),
        CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING),
        CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING),
        CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING),
        CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING),
        CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING),
        CastlingRight(~BLACK_OOO), CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING),
        CastlingRight(~(BLACK_OO | BLACK_OOO)), CastlingRight(ALL_CASTLING), CastlingRight(ALL_CASTLING), CastlingRight(~BLACK_OO),
    };

    new_st.castling &= CastlingRightsMask[from] & CastlingRightsMask[to];
    k ^= zobrist_castling[new_st.castling];

    // Halfmove clock
    new_st.halfmove_clock++;
    if (type_of(pc) == PAWN || captured != NO_PIECE)
        new_st.halfmove_clock = 0;

    // Handle captures
    if (captured != NO_PIECE) {
        Square capsq = to;
        if (m.type() == EN_PASSANT) {
            capsq = to - pawn_push(us);
        }
        k ^= zobrist_piece[captured][capsq];
        remove_piece(capsq);
    }

    // Move the piece
    k ^= zobrist_piece[pc][from] ^ zobrist_piece[pc][to];
    move_piece(from, to);

    // Handle en passant square
    if (type_of(pc) == PAWN) {
        if ((int(to) ^ int(from)) == 16) { // Double push
            Square ep = Square((from + to) / 2);
            // Only set EP if there's actually an enemy pawn that could capture
            if (BB::PawnAttacks[us][ep] & pieces(them, PAWN)) {
                new_st.ep_square = ep;
                k ^= zobrist_ep[file_of(ep)];
            }
        }
    }

    // Handle promotion
    if (m.type() == PROMOTION) {
        Piece promo = make_piece(us, m.promotion_type());
        k ^= zobrist_piece[pc][to] ^ zobrist_piece[promo][to];
        remove_piece(to);
        put_piece(promo, to);
    }

    // Handle castling
    if (m.type() == CASTLING) {
        Square rookFrom, rookTo;
        if (to > from) { // Kingside
            rookFrom = (us == WHITE) ? SQ_H1 : SQ_H8;
            rookTo   = (us == WHITE) ? SQ_F1 : SQ_F8;
        } else { // Queenside
            rookFrom = (us == WHITE) ? SQ_A1 : SQ_A8;
            rookTo   = (us == WHITE) ? SQ_D1 : SQ_D8;
        }
        Piece rook = make_piece(us, ROOK);
        k ^= zobrist_piece[rook][rookFrom] ^ zobrist_piece[rook][rookTo];
        move_piece(rookFrom, rookTo);
    }

    // Update fullmove
    if (us == BLACK) new_st.fullmove++;

    new_st.key = k;

    // Push state
    state_stack_[state_idx_ + 1] = new_st;
    state_idx_++;

    side_to_move_ = them;
    update_checkers();
}

void Position::undo_move(Move m) {
    side_to_move_ = ~side_to_move_;
    Color us = side_to_move_;
    Square from = m.from();
    Square to = m.to();

    // Handle castling - move rook back
    if (m.type() == CASTLING) {
        Square rookFrom, rookTo;
        if (to > from) {
            rookFrom = (us == WHITE) ? SQ_H1 : SQ_H8;
            rookTo   = (us == WHITE) ? SQ_F1 : SQ_F8;
        } else {
            rookFrom = (us == WHITE) ? SQ_A1 : SQ_A8;
            rookTo   = (us == WHITE) ? SQ_D1 : SQ_D8;
        }
        move_piece(rookTo, rookFrom);
    }

    // Handle promotion - replace promoted piece with pawn
    if (m.type() == PROMOTION) {
        remove_piece(to);
        put_piece(make_piece(us, PAWN), to);
    }

    // Move piece back
    move_piece(to, from);

    // Restore captured piece
    Piece captured = state_stack_[state_idx_].captured;
    if (captured != NO_PIECE) {
        Square capsq = to;
        if (m.type() == EN_PASSANT) {
            capsq = to - pawn_push(us);
        }
        put_piece(captured, capsq);
    }

    state_idx_--;
    update_checkers();
}

void Position::do_null_move(StateInfo& new_st) {
    new_st = state_stack_[state_idx_];
    new_st.plies_from_null = 0;

    Key k = new_st.key ^ zobrist_side;
    if (new_st.ep_square != SQ_NONE) {
        k ^= zobrist_ep[file_of(new_st.ep_square)];
        new_st.ep_square = SQ_NONE;
    }
    new_st.key = k;
    new_st.captured = NO_PIECE;

    state_stack_[state_idx_ + 1] = new_st;
    state_idx_++;

    side_to_move_ = ~side_to_move_;
    update_checkers();
}

void Position::undo_null_move() {
    state_idx_--;
    side_to_move_ = ~side_to_move_;
    update_checkers();
}

bool Position::is_draw() const {
    const StateInfo& st = state_stack_[state_idx_];

    // 50-move rule
    if (st.halfmove_clock >= 100)
        return true;

    // Insufficient material
    if (!pieces(PAWN) && !pieces(ROOK) && !pieces(QUEEN)) {
        int wn = piece_count(WHITE, KNIGHT), wb = piece_count(WHITE, BISHOP);
        int bn = piece_count(BLACK, KNIGHT), bb = piece_count(BLACK, BISHOP);
        if (wn + wb <= 1 && bn + bb <= 1)
            return true;
    }

    // Repetition detection
    int end = std::min(st.halfmove_clock, st.plies_from_null);
    if (end >= 4) {
        int count = 0;
        for (int i = state_idx_ - 4; i >= state_idx_ - end; i -= 2) {
            if (i < 0) break;
            if (state_stack_[i].key == st.key) {
                count++;
                if (count >= 1) // Single repetition during search
                    return true;
            }
        }
    }

    return false;
}

bool Position::see_ge(Move m, int threshold) const {
    Square from = m.from();
    Square to = m.to();

    int swap = PieceValue[type_of(piece_on(to))] - threshold;
    if (swap < 0) return false;

    swap = PieceValue[type_of(piece_on(from))] - swap;
    if (swap <= 0) return true;

    Bitboard occupied = pieces() ^ BB::square_bb(from) ^ BB::square_bb(to);
    Color stm = side_to_move_;
    Bitboard attackers = attackers_to(to, occupied);
    Bitboard stmAttackers;
    int res = 1;

    while (true) {
        stm = ~stm;
        attackers &= occupied;
        stmAttackers = attackers & pieces(stm);
        if (!stmAttackers) break;

        // Find least valuable attacker
        PieceType nextPt = PAWN;
        Bitboard bb;
        for (nextPt = PAWN; nextPt <= KING; nextPt = PieceType(nextPt + 1)) {
            bb = stmAttackers & pieces(nextPt);
            if (bb) break;
        }

        // Remove attacker from occupied
        occupied ^= BB::square_bb(BB::lsb(bb));

        // Add potential X-ray attackers
        if (nextPt == PAWN || nextPt == BISHOP || nextPt == QUEEN)
            attackers |= BB::bishop_attacks(to, occupied) & pieces(BISHOP, QUEEN);
        if (nextPt == ROOK || nextPt == QUEEN)
            attackers |= BB::rook_attacks(to, occupied) & pieces(ROOK, QUEEN);

        swap = PieceValue[nextPt] - swap;
        res ^= 1;

        if (swap <= 0) break;
    }

    return res != 0;
}

void Position::print() const {
    std::cout << "\n +---+---+---+---+---+---+---+---+\n";
    for (Rank r = RANK_8; r >= RANK_1; r = Rank(r - 1)) {
        for (File f = FILE_A; f <= FILE_H; f = File(f + 1)) {
            Piece pc = board_[make_square(f, r)];
            const char* pieces_str = " PNBRQK  pnbrqk";
            std::cout << " | " << (pc != NO_PIECE ? pieces_str[pc] : ' ');
        }
        std::cout << " | " << (1 + r) << "\n +---+---+---+---+---+---+---+---+\n";
    }
    std::cout << "   a   b   c   d   e   f   g   h\n\n";
    std::cout << "Fen: " << fen() << "\n";
    std::cout << "Key: " << std::hex << key() << std::dec << "\n";
    std::cout << "Checkers: ";
    Bitboard ch = checkers_;
    while (ch) std::cout << square_to_string(BB::pop_lsb(ch)) << " ";
    std::cout << "\n\n";
}
