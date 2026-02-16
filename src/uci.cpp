#include "uci.h"
#include "movegen.h"
#include "tt.h"
#include <iostream>
#include <sstream>

UCI::~UCI() {
    wait_for_search();
}

void UCI::wait_for_search() {
    search_.stop();
    search_thread_.join();
}

void UCI::loop() {
    std::string line;

    // Set up callbacks
    search_.on_info = [](const SearchInfo& info) {
        std::cout << "info depth " << info.depth
                  << " score ";
        if (info.score > VALUE_MATE_IN_MAX_PLY)
            std::cout << "mate " << (VALUE_MATE - info.score + 1) / 2;
        else if (info.score < -VALUE_MATE_IN_MAX_PLY)
            std::cout << "mate " << -(VALUE_MATE + info.score) / 2;
        else
            std::cout << "cp " << info.score;

        std::cout << " nodes " << info.nodes;
        if (info.time_ms > 0) {
            std::cout << " time " << info.time_ms;
            std::cout << " nps " << (info.nodes * 1000 / std::max(info.time_ms, (int64_t)1));
        }
        std::cout << " hashfull " << TT.hashfull();
        std::cout << " pv";
        for (int i = 0; i < info.pv_length; ++i)
            std::cout << " " << info.pv[i].to_string();
        std::cout << std::endl;
    };

    search_.on_bestmove = [](Move m) {
        std::cout << "bestmove " << m.to_string() << std::endl;
    };

    while (std::getline(std::cin, line)) {
        std::istringstream is(line);
        std::string cmd;
        is >> cmd;

        if (cmd == "uci") cmd_uci();
        else if (cmd == "isready") { wait_for_search(); cmd_isready(); }
        else if (cmd == "setoption") { wait_for_search(); cmd_setoption(line); }
        else if (cmd == "ucinewgame") { wait_for_search(); cmd_ucinewgame(); }
        else if (cmd == "position") { wait_for_search(); cmd_position(line); }
        else if (cmd == "go") cmd_go(line);
        else if (cmd == "stop") cmd_stop();
        else if (cmd == "quit") { wait_for_search(); break; }
        else if (cmd == "d") pos_.print();
        else if (cmd == "perft") {
            int depth = 6;
            is >> depth;
            cmd_perft(depth);
        }
    }
}

void UCI::cmd_uci() {
    std::cout << "id name Claudius 1.0\n";
    std::cout << "id author Claude\n";
    std::cout << "option name Hash type spin default 64 min 1 max 4096\n";
    std::cout << "uciok" << std::endl;
}

void UCI::cmd_isready() {
    std::cout << "readyok" << std::endl;
}

void UCI::cmd_setoption(const std::string& line) {
    std::istringstream is(line);
    std::string token;
    is >> token; // "setoption"
    is >> token; // "name"

    std::string name;
    while (is >> token && token != "value")
        name += (name.empty() ? "" : " ") + token;

    std::string value;
    while (is >> token)
        value += (value.empty() ? "" : " ") + token;

    if (name == "Hash") {
        int mb = std::stoi(value);
        TT.resize(mb);
    }
}

void UCI::cmd_ucinewgame() {
    TT.clear();
    search_.clear();
    pos_.set("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
}

void UCI::cmd_position(const std::string& line) {
    std::istringstream is(line);
    std::string token;
    is >> token; // "position"
    is >> token;

    if (token == "startpos") {
        pos_.set("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
        is >> token; // consume "moves" if present
    } else if (token == "fen") {
        std::string fen;
        while (is >> token && token != "moves")
            fen += (fen.empty() ? "" : " ") + token;
        pos_.set(fen);
    }

    // Parse moves
    while (is >> token) {
        if (token == "moves") continue;
        if (token.length() < 4) continue;

        Square from = make_square(File(token[0] - 'a'), Rank(token[1] - '1'));
        Square to   = make_square(File(token[2] - 'a'), Rank(token[3] - '1'));

        Move move = MOVE_NONE;

        MoveList legal;
        generate_legal_moves(pos_, legal);
        for (const auto& sm : legal) {
            if (sm.move.from() == from && sm.move.to() == to) {
                if (sm.move.type() == PROMOTION) {
                    if (token.length() < 5) continue;
                    char promo = token[4];
                    PieceType pt = QUEEN;
                    if (promo == 'n') pt = KNIGHT;
                    else if (promo == 'b') pt = BISHOP;
                    else if (promo == 'r') pt = ROOK;
                    if (sm.move.promotion_type() != pt) continue;
                }
                move = sm.move;
                break;
            }
        }

        if (move) {
            StateInfo st;
            pos_.do_move(move, st);
        }
    }
}

void UCI::cmd_go(const std::string& line) {
    wait_for_search();

    std::istringstream is(line);
    std::string token;
    is >> token; // "go"

    SearchLimits limits;
    while (is >> token) {
        if (token == "depth") is >> limits.depth;
        else if (token == "nodes") is >> limits.nodes;
        else if (token == "movetime") is >> limits.movetime;
        else if (token == "wtime") is >> limits.wtime;
        else if (token == "btime") is >> limits.btime;
        else if (token == "winc") is >> limits.winc;
        else if (token == "binc") is >> limits.binc;
        else if (token == "movestogo") is >> limits.movestogo;
        else if (token == "infinite") limits.infinite = true;
        else if (token == "perft") {
            int d = 6;
            is >> d;
            cmd_perft(d);
            return;
        }
    }

    search_.set_position(pos_);
    search_.stopped = false;

    search_thread_.start([this, limits]() {
        search_.go(limits);
    });
}

void UCI::cmd_stop() {
    wait_for_search();
}

void UCI::cmd_perft(int depth) {
    auto start = std::chrono::steady_clock::now();
    uint64_t nodes = perft_divide(pos_, depth);
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start).count();

    std::cout << "\nNodes: " << nodes << std::endl;
    std::cout << "Time:  " << elapsed << " ms" << std::endl;
    if (elapsed > 0)
        std::cout << "NPS:   " << (nodes * 1000 / elapsed) << std::endl;
}
