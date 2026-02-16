#include "bitboard.h"
#include "position.h"
#include "movegen.h"
#include "evaluate.h"
#include "uci.h"
#include "tt.h"
#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    BB::init();
    Position::init_zobrist();
    Eval::init();
    TT.resize(64); // 64 MB default

    // If "perft" argument, run perft
    if (argc >= 2 && std::string(argv[1]) == "perft") {
        int depth = 6;
        if (argc >= 3) depth = std::stoi(argv[2]);
        std::string fen = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
        if (argc >= 4) {
            fen = "";
            for (int i = 3; i < argc; ++i)
                fen += std::string(argv[i]) + " ";
        }
        Position pos;
        pos.set(fen);
        auto start = std::chrono::steady_clock::now();
        uint64_t nodes = perft_divide(pos, depth);
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start).count();
        std::cout << "\nNodes: " << nodes << std::endl;
        std::cout << "Time: " << elapsed << " ms" << std::endl;
        if (elapsed > 0)
            std::cout << "NPS: " << (nodes * 1000 / elapsed) << std::endl;
        return 0;
    }

    // If "bench" argument, run a quick benchmark
    if (argc >= 2 && std::string(argv[1]) == "bench") {
        Position pos;
        pos.set("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
        Search search;
        search.set_position(pos);
        SearchLimits limits;
        limits.depth = 8;
        search.on_info = [](const SearchInfo& info) {
            std::cout << "depth " << info.depth << " score " << info.score
                      << " nodes " << info.nodes << std::endl;
        };
        search.on_bestmove = [](Move m) {
            std::cout << "bestmove " << m.to_string() << std::endl;
        };
        search.go(limits);
        return 0;
    }

    // Default: UCI mode
    UCI uci;
    uci.loop();

    return 0;
}
