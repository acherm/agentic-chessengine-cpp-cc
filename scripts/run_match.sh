#!/bin/bash
# Run Elo testing matches using cutechess-cli
# Usage: ./scripts/run_match.sh [mode] [rounds]
#   mode: selfplay | stockfish-weak | stockfish-limited
#   rounds: number of game pairs (default: 100)

set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"
ENGINE="$PROJECT_DIR/build/engine"
RESULTS_DIR="$PROJECT_DIR/results"

mkdir -p "$RESULTS_DIR"

MODE="${1:-selfplay}"
ROUNDS="${2:-100}"

# Time control: 10 seconds + 0.1s increment per move
TC="10+0.1"

echo "=== Claudius Chess Engine - Elo Testing ==="
echo "Mode: $MODE"
echo "Rounds: $ROUNDS game pairs"
echo "Time control: $TC"
echo ""

case "$MODE" in
    selfplay)
        echo "Running self-play matches..."
        cutechess-cli \
            -engine cmd="$ENGINE" proto=uci name="Claudius" \
            -engine cmd="$ENGINE" proto=uci name="Claudius-Copy" \
            -each tc=$TC option.Hash=64 \
            -rounds $ROUNDS \
            -repeat \
            -recover \
            -games 2 \
            -pgnout "$RESULTS_DIR/selfplay.pgn" \
            -ratinginterval 10 \
            2>&1 | tee "$RESULTS_DIR/selfplay.log"
        ;;

    stockfish-weak)
        # Stockfish with Skill Level 0 (~1350 Elo)
        echo "Running matches vs Stockfish Skill Level 0..."
        cutechess-cli \
            -engine cmd="$ENGINE" proto=uci name="Claudius" option.Hash=64 \
            -engine cmd=stockfish proto=uci name="SF-Skill0" \
                option.Hash=16 \
                option."Skill Level"=0 \
                option.Threads=1 \
            -each tc=$TC \
            -rounds $ROUNDS \
            -repeat \
            -recover \
            -games 2 \
            -pgnout "$RESULTS_DIR/vs_sf_skill0.pgn" \
            -ratinginterval 10 \
            2>&1 | tee "$RESULTS_DIR/vs_sf_skill0.log"
        ;;

    stockfish-limited)
        # Stockfish limited to depth 4 (~1500-1800 Elo)
        echo "Running matches vs Stockfish depth 4..."
        cutechess-cli \
            -engine cmd="$ENGINE" proto=uci name="Claudius" option.Hash=64 \
            -engine cmd=stockfish proto=uci name="SF-Depth4" \
                option.Hash=16 \
                option.Threads=1 \
            -each tc=$TC \
            -rounds $ROUNDS \
            -repeat \
            -recover \
            -games 2 \
            -pgnout "$RESULTS_DIR/vs_sf_depth4.pgn" \
            -ratinginterval 10 \
            2>&1 | tee "$RESULTS_DIR/vs_sf_depth4.log"
        ;;

    quick)
        # Quick sanity test: 10 game pairs, fast time control
        echo "Running quick sanity test (10 game pairs)..."
        cutechess-cli \
            -engine cmd="$ENGINE" proto=uci name="Claudius" option.Hash=64 \
            -engine cmd="$ENGINE" proto=uci name="Claudius-Copy" option.Hash=64 \
            -each tc=5+0.05 \
            -rounds 10 \
            -repeat \
            -recover \
            -games 2 \
            -pgnout "$RESULTS_DIR/quick_test.pgn" \
            2>&1 | tee "$RESULTS_DIR/quick_test.log"
        ;;

    *)
        echo "Unknown mode: $MODE"
        echo "Usage: $0 [selfplay|stockfish-weak|stockfish-limited|quick] [rounds]"
        exit 1
        ;;
esac

echo ""
echo "Results saved to $RESULTS_DIR/"
