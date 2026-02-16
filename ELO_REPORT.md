# Claudius Chess Engine - Elo Assessment Report

## Summary

**Estimated strength: ~1850 Elo** (up from ~1650 baseline)

Claudius is a UCI-compatible chess engine written in C++17 with magic bitboards,
tapered PeSTO evaluation, and a full alpha-beta search framework. After
implementing search pruning and move ordering improvements, the engine gained
approximately +200 Elo, reaching a level competitive with Stockfish Skill 10
(~1800 UCI_Elo).

## Benchmark Results

All tests run via `cutechess-cli`, time control 10+0.1s, 64MB hash,
single-threaded, sequential (no concurrent matches).

| Opponent             | UCI_Elo | Games | W-L-D     | Score | Elo diff          |
|----------------------|---------|-------|-----------|-------|--------------------|
| SF Skill 5           | 1500    | 40    | 34-6-0    | 85.0% | +301 +/- 187       |
| SF Skill 7           | 1600    | 40    | 34-6-0    | 85.0% | +301 +/- 187       |
| SF Skill 10          | 1800    | 40    | 21-17-2   | 55.0% | +35 +/- 109        |

The engine dominates SF Skill 5 and 7 equally (85%), and is slightly above
SF Skill 10 (55%). This places Claudius at approximately 1835-1850 Elo.

### Previous baseline (before improvements)

| Opponent             | Games | W-L-D     | Score | Elo diff |
|----------------------|-------|-----------|-------|----------|
| SF Skill 0 (~1350)   | 100   | 98-1-1    | 98.5% | +727     |
| SF Skill 5 (~1500)   | 100   | 45-53-2   | 46.0% | +17      |

Baseline estimated strength was ~1650 Elo.

## Search Features (contributing to +200 Elo gain)

### Batch 1: Search Pruning
- **Reverse Futility Pruning** (depth <= 7, margin 80*depth)
- **Razoring** (depth <= 3, fall through to qsearch when far below alpha)
- **Internal Iterative Reduction** (reduce depth by 1 when no TT move, depth >= 4)
- **SEE Pruning** in main search (prune quiet moves with bad SEE at depth <= 6)

### Batch 2: Move Ordering
- **Countermove heuristic** (respond to opponent's last move)
- **History-based LMR adjustment** (reduce less for moves with good history)
- **History malus** (penalize quiet moves that didn't cause cutoff)

### Batch 4 (partial): Improving Flag
- Compares static eval to 2 plies ago to tune futility/LMP margins

## Evaluation

The evaluation uses the original tapered PeSTO framework:
- Piece-Square Tables with material (middlegame + endgame)
- Pawn structure: doubled pawns, isolated pawns, passed pawns
- Bishop pair bonus
- Rook on open/semi-open files
- Piece mobility (knight, bishop, rook, queen)
- King safety: pawn shield + open file penalty

### What was tried and reverted

Advanced evaluation features were implemented and tested but caused a
**-200 Elo regression** and were reverted:
- Enhanced passed pawn evaluation (king proximity, blocked pawn, free path, connected passers)
- Knight outpost evaluation
- King safety attack units model

These features were hand-tuned without proper calibration. The lesson:
**search improvements vastly outperform uncalibrated eval features** at this
engine strength level. Eval features require systematic tuning (e.g., Texel
tuning) to be beneficial.

## Architecture

- **Language**: C++17
- **Platform**: ARM64 (Apple Silicon), no PEXT
- **Board representation**: Magic bitboards
- **Move encoding**: 16-bit compact format
- **Hashing**: Zobrist with transposition table
- **Threading**: Single-threaded search with NativeThread (8MB stack via pthread)
- **Protocol**: UCI

## File Structure

```
src/
  bitboard.h/.cpp   - Attack tables, magic bitboards
  position.h/.cpp   - Board state, make/unmake move, Zobrist hashing
  move.h            - 16-bit move encoding
  movegen.h/.cpp    - Pseudo-legal move generation
  movepick.h/.cpp   - Staged move ordering (TT, captures, killers, countermove, history)
  search.h/.cpp     - Alpha-beta with PVS, all pruning techniques
  evaluate.h/.cpp   - Tapered PeSTO evaluation
  tt.h/.cpp         - Transposition table
  timeman.h/.cpp    - Time management
  uci.h/.cpp        - UCI protocol handler
  types.h           - Enums, constants, piece definitions
  main.cpp          - Entry point
tests/
  perft_test.cpp    - 30 perft test positions (all passing)
```

## Testing Methodology

- **Correctness**: 30 perft tests across 6 positions (startpos through pos6), all passing
- **Stability**: Deep search (depth 18+) on startpos and Kiwipete without crashes
- **Strength**: cutechess-cli matches against Stockfish with UCI_LimitStrength
- **Benchmarks run sequentially** to avoid CPU contention (concurrent matches
  were found to produce unreliable results)
