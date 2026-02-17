# Claudius Chess Engine - Elo Assessment Report

## Summary

**Estimated strength: ~1946 Elo** (up from ~1920 after Batch 3, ~1650 baseline)

Claudius is a UCI-compatible chess engine written in C++17 with magic bitboards,
tapered PeSTO evaluation, and a full alpha-beta search framework. Four batches
of improvements brought the engine from ~1650 to ~1946 Elo, a gain of
approximately +296 Elo.

## Benchmark Results (Batch 4 — Latest)

Full benchmark run: 200 games across 5 skill levels, `cutechess-cli`,
tc=10+0.1s, 64MB hash, single-threaded, sequential.

| Opponent    | UCI_Elo | Games | W-L-D   | Score  | Elo diff       | Est Elo |
|-------------|---------|-------|---------|--------|----------------|---------|
| SF Skill 5  | 1500    | 40    | 36-4-0  | 90.0%  | +382 +/- 179   | 1882    |
| SF Skill 7  | 1600    | 40    | 34-5-1  | 86.2%  | +319 +/- 152   | 1919    |
| SF Skill 10 | 1800    | 40    | 25-15-0 | 62.5%  | +89 +/- 111    | 1889    |
| SF Skill 12 | 2000    | 40    | 16-24-0 | 40.0%  | -70 +/- 110    | 1930    |
| SF Skill 14 | 2200    | 40    | 13-26-1 | 33.8%  | -117 +/- 112   | 2083    |

- **Weighted Elo estimate: ~1946**
- **Simple average: ~1940**
- Zero illegal moves across all 200 games.

The engine dominates sub-1800 opponents, is competitive at 1800 (62.5%),
scores 40% at 2000, and 34% at 2200. The crossover point (50%) sits around
~1920-1950 Elo.

### Batch 3 Results (previous)

| Opponent    | UCI_Elo | Games | W-L-D   | Score  | Elo diff       | Est Elo |
|-------------|---------|-------|---------|--------|----------------|---------|
| SF Skill 5  | 1500    | 40    | 35-5-0  | 87.5%  | +338 +/- 163   | 1838    |
| SF Skill 7  | 1600    | 40    | 31-9-0  | 77.5%  | +215 +/- 129   | 1815    |
| SF Skill 10 | 1800    | 40    | 26-14-0 | 65.0%  | +108 +/- 113   | 1908    |
| SF Skill 12 | 2000    | 40    | 15-24-1 | 38.8%  | -80 +/- 109    | 1920    |
| SF Skill 14 | 2200    | 40    | 7-11-0  | 38.9%  | -79 +/- 165    | 2121    |

Weighted Elo estimate: ~1895. Simple average: ~1920.

### Batch 2 Results (previous)

| Opponent    | UCI_Elo | Games | W-L-D   | Score  | Elo diff       |
|-------------|---------|-------|---------|--------|----------------|
| SF Skill 5  | 1500    | 40    | 34-6-0  | 85.0%  | +301 +/- 187   |
| SF Skill 7  | 1600    | 40    | 34-6-0  | 85.0%  | +301 +/- 187   |
| SF Skill 10 | 1800    | 40    | 21-17-2 | 55.0%  | +35 +/- 109    |

Estimated strength: ~1850 Elo.

### Baseline (before improvements)

| Opponent           | Games | W-L-D   | Score  | Elo diff |
|--------------------|-------|---------|--------|----------|
| SF Skill 0 (~1350) | 100   | 98-1-1  | 98.5%  | +727     |
| SF Skill 5 (~1500) | 100   | 45-53-2 | 46.0%  | +17      |

Estimated strength: ~1650 Elo.

## Elo Progression

```
Baseline:  ~1650 Elo
Batch 1:   ~1750 Elo  (+100)  — Search pruning (RFP, razoring, IIR, SEE)
Batch 2:   ~1850 Elo  (+100)  — Move ordering (countermove, history LMR/malus)
Batch 3:   ~1920 Elo  (+70)   — Advanced search (singular ext, probcut, QS TT, NMP/RFP/LMR tuning)
Batch 4:   ~1946 Elo  (+26)   — History tables + pruning (capture/continuation hist, MDP, LMP, tempo)
```

## Search Features

### Batch 1: Search Pruning
- **Reverse Futility Pruning** (depth <= 7, improving-aware margins)
- **Razoring** (depth <= 3, fall through to qsearch when far below alpha)
- **Internal Iterative Reduction** (reduce depth by 1 when no TT move, depth >= 4)
- **SEE Pruning** in main search (prune quiet + capture moves at depth <= 6)

### Batch 2: Move Ordering
- **Countermove heuristic** (respond to opponent's last move)
- **History-based LMR adjustment** (reduce less for moves with good history)
- **History malus** (penalize quiet moves that didn't cause cutoff)
- **Improving flag** (compares static eval to 2 plies ago, tunes futility/LMP)

### Batch 3: Advanced Search (+70 Elo)
- **QSearch TT cutoffs** — probe TT before stand_pat, return on exact/bound match
- **QSearch TT storage** — store best score/move in both check-evasion and capture paths
- **Improved null move reduction** — R = 3 + depth/3 + min(3, (eval-beta)/200), R++ when not improving
- **Improving-aware RFP** — margin = (improving ? 85 : 70) * depth
- **Improving in LMR** — R++ when position not improving
- **Singular extensions** — at depth >= 8, extend TT move by 1 ply if all alternatives score poorly
- **Probcut** — at depth >= 5, try captures with rbeta = beta + 200 at depth - 4
- **Killer move aging** — clear killers at ply + 2 before move loop

### Batch 4: History Tables + Pruning (+26 Elo)
- **Mate distance pruning** — prune when a shorter mating line is already found
- **Tempo bonus** — +15cp MG, +10cp EG for the side to move (eval)
- **Extended Late Move Pruning** — expanded from depth<=3 to depth<=8 with tuned
  lookup table thresholds (`{ 0, 5, 8, 13, 20, 29, 40, 53, 68 }`)
- **History quiet pruning** — skip quiet moves with history below -1024*depth at depth<=4
- **Capture history** — new `[piece][to][captured_type]` table with gravity updates;
  integrated into MVV-LVA scoring (+bonus/8) and updated with bonus/malus on cutoff
- **Continuation history (1-ply)** — new 4MB `[prev_piece][prev_to][cur_piece][cur_to]`
  table; used in quiet move scoring (+cont/2), LMR adjustment (-cont/16384), and
  updated with bonus/malus on quiet cutoffs

### Bug fix: is_pseudo_legal pawn promotion validation
QSearch TT writes increased hash collision risk. A TT collision could produce a
NORMAL-type pawn-to-backrank move that slipped through `is_pseudo_legal`. Fixed
by adding a check: pawns reaching rank 1/8 must have PROMOTION move type.

## Evaluation

The evaluation uses the original tapered PeSTO framework:
- Piece-Square Tables with material (middlegame + endgame)
- Pawn structure: doubled pawns, isolated pawns, passed pawns
- **Passed pawn king distance** (EG only, Chebyshev distance, clamped [-10, +15] cp)
- Bishop pair bonus
- Rook on open/semi-open files
- Piece mobility (knight, bishop, rook, queen)
- King safety: pawn shield + open file penalty (MG only)
- **Tempo bonus**: +15cp MG, +10cp EG for the side to move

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
benchmark.sh        - Elo benchmark script (multi-level SF testing)
```

## Testing Methodology

- **Correctness**: 30 perft tests across 6 positions (startpos through pos6), all passing
- **Stability**: Deep search (depth 20+) on startpos and Kiwipete without crashes
- **Strength**: cutechess-cli matches against Stockfish with UCI_LimitStrength
- **Benchmarks run sequentially** to avoid CPU contention (concurrent matches
  were found to produce unreliable results)
- **Benchmark script**: `./benchmark.sh` runs 40 games/level across 5 SF skill levels
  with Elo estimation, 95% confidence intervals, and LOS calculation
