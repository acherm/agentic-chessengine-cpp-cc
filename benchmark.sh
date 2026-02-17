#!/usr/bin/env python3
"""
benchmark.sh — Estimate Claudius Elo by playing against Stockfish at multiple skill levels.

Usage:
  ./benchmark.sh                      # Default: 40 games/level, tc=10+0.1, levels 5,7,10,12,14
  ./benchmark.sh -n 80                # 80 games per level
  ./benchmark.sh -t 5+0.05            # Faster time control
  ./benchmark.sh -l 5,10,12           # Only specific skill levels
  ./benchmark.sh --hash 128           # 128MB hash
  ./benchmark.sh -o results           # Output directory
"""

import argparse
import math
import os
import re
import shutil
import subprocess
import sys
from datetime import datetime

# SF Skill Level -> approximate Elo
SF_ELO = {
    1: 1100, 2: 1200, 3: 1300, 4: 1400, 5: 1500,
    6: 1550, 7: 1600, 8: 1650, 9: 1725, 10: 1800,
    11: 1900, 12: 2000, 13: 2100, 14: 2200, 15: 2300,
    16: 2400, 17: 2500, 18: 2600, 19: 2700, 20: 2850,
}


def elo_from_score(w, l, d):
    """Calculate Elo difference, 95% CI margin, and LOS from W/L/D."""
    n = w + l + d
    if n == 0:
        return 0, 0, 999, 50.0

    score = (w + d * 0.5) / n
    score = max(0.001, min(0.999, score))

    elo = -400 * math.log10(1.0 / score - 1.0)

    # 95% CI using trinomial variance
    w_pct, l_pct, d_pct = w / n, l / n, d / n
    var = (w_pct * (1 - score)**2 + l_pct * score**2 + d_pct * (0.5 - score)**2) / n
    if var > 0 and 0.001 < score < 0.999:
        se = math.sqrt(var)
        deriv = 400 / (math.log(10) * score * (1 - score))
        margin = 1.96 * abs(deriv) * se
    else:
        margin = 999

    # LOS
    if w + l > 0:
        los = 0.5 + 0.5 * math.erf((w - l) / math.sqrt(2.0 * (w + l)))
    else:
        los = 0.5

    return score * 100, elo, margin, los * 100


def parse_score(output):
    """Parse cutechess-cli output for final W-L-D score."""
    for line in reversed(output.splitlines()):
        m = re.search(r'Score of Claudius vs .+?: (\d+) - (\d+) - (\d+)', line)
        if m:
            return int(m.group(1)), int(m.group(2)), int(m.group(3))
    return 0, 0, 0


def run_match(engine, sf, level, games, tc, hash_mb, pgn_path):
    """Run a cutechess-cli match and return (W, L, D, output)."""
    opp_elo = SF_ELO.get(level, 1500)
    cmd = [
        "cutechess-cli",
        "-engine", f"name=Claudius", f"cmd={engine}",
        "-engine", f"name=SF-Skill{level}", f"cmd={sf}",
            f"option.Skill Level={level}",
            "option.UCI_LimitStrength=true",
            f"option.UCI_Elo={opp_elo}",
        "-each", "proto=uci", f"tc={tc}", f"option.Hash={hash_mb}",
        "-rounds", str(games),
        "-concurrency", "1",
        "-pgnout", pgn_path,
    ]
    result = subprocess.run(cmd, capture_output=True, text=True, timeout=games * 120)
    output = result.stdout + result.stderr
    w, l, d = parse_score(output)
    return w, l, d, output


def main():
    parser = argparse.ArgumentParser(description="Benchmark Claudius chess engine")
    parser.add_argument("-n", "--games", type=int, default=40, help="Games per skill level (default: 40)")
    parser.add_argument("-t", "--tc", default="10+0.1", help="Time control (default: 10+0.1)")
    parser.add_argument("-l", "--levels", default="5,7,10,12,14",
                        help="Comma-separated skill levels (default: 5,7,10,12,14)")
    parser.add_argument("--hash", type=int, default=64, help="Hash table size in MB (default: 64)")
    parser.add_argument("-o", "--outdir", default="benchmark_results", help="Output directory")
    parser.add_argument("-e", "--engine", default="./build/engine", help="Engine binary path")
    parser.add_argument("-s", "--stockfish", default="stockfish", help="Stockfish binary path")
    args = parser.parse_args()

    levels = [int(x) for x in args.levels.split(",")]

    # Validate
    if not shutil.which("cutechess-cli"):
        print("ERROR: cutechess-cli not found in PATH")
        sys.exit(1)
    if not shutil.which(args.stockfish):
        print(f"ERROR: stockfish not found at '{args.stockfish}'")
        sys.exit(1)
    if not os.path.isfile(args.engine):
        print(f"ERROR: engine not found at '{args.engine}'")
        print("       Run: mkdir -p build && cd build && cmake .. -DCMAKE_BUILD_TYPE=Release && make -j")
        sys.exit(1)

    os.makedirs(args.outdir, exist_ok=True)
    timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
    summary_path = os.path.join(args.outdir, f"summary_{timestamp}.txt")

    # Header
    header = f"""{'='*64}
  Claudius Chess Engine - Elo Benchmark
{'='*64}
  Date:       {datetime.now().strftime('%Y-%m-%d %H:%M:%S')}
  Engine:     {args.engine}
  Opponent:   {args.stockfish}
  Games/lvl:  {args.games}
  Time ctrl:  {args.tc}
  Hash:       {args.hash}MB
  Levels:     {', '.join(str(l) for l in levels)}
{'='*64}
"""
    print(header)

    # Run matches
    results = {}
    for lvl in levels:
        opp_elo = SF_ELO.get(lvl, "????")
        pgn = os.path.join(args.outdir, f"vs_skill{lvl}_{timestamp}.pgn")

        print(f"--- Skill {lvl} (~{opp_elo} Elo): {args.games} games ---")
        sys.stdout.flush()

        try:
            w, l, d, output = run_match(args.engine, args.stockfish, lvl, args.games, args.tc, args.hash, pgn)
        except subprocess.TimeoutExpired:
            print(f"  TIMEOUT - skipping")
            continue
        except Exception as e:
            print(f"  ERROR: {e}")
            continue

        # Check for illegal moves
        illegal = output.count("illegal move")
        pct, elo_diff, margin, los = elo_from_score(w, l, d)

        results[lvl] = (w, l, d)
        print(f"  Score: +{w} -{l} ={d}  ({pct:.1f}%)")
        print(f"  Elo diff: {elo_diff:+.0f} +/- {margin:.0f}  (LOS: {los:.1f}%)")
        if illegal:
            print(f"  WARNING: {illegal} illegal move(s) detected!")
        print()

    if not results:
        print("No results collected.")
        sys.exit(1)

    # Summary table
    table_header = f"""
{'='*64}
  Elo Estimation
{'='*64}

  {'Opponent':<12} {'Opp Elo':>8} {'W':>4} {'L':>4} {'D':>4} {'Score%':>8} {'Elo diff':>14} {'Est Elo':>9}
  {'--------':<12} {'-------':>8} {'--':>4} {'--':>4} {'--':>4} {'------':>8} {'--------':>14} {'-------':>9}"""
    print(table_header)

    estimates = []
    for lvl in sorted(results.keys()):
        w, l, d = results[lvl]
        n = w + l + d
        opp_elo = SF_ELO.get(lvl, 1500)
        pct, elo_diff, margin, los = elo_from_score(w, l, d)
        est = opp_elo + elo_diff

        # Weight: more games + tighter CI = more weight
        weight = n / margin if margin > 0 and margin < 900 else 0.01
        estimates.append((est, weight, lvl))

        diff_str = f"{elo_diff:+.0f}+/-{margin:.0f}"
        print(f"  {'Skill '+str(lvl):<12} {opp_elo:>8} {w:>4} {l:>4} {d:>4} {pct:>7.1f}% {diff_str:>14} {est:>9.0f}")

    # Weighted average
    total_weight = sum(w for _, w, _ in estimates)
    if total_weight > 0:
        weighted_elo = sum(e * w for e, w, _ in estimates) / total_weight
    else:
        weighted_elo = 0

    # Simple average for comparison
    simple_avg = sum(e for e, _, _ in estimates) / len(estimates) if estimates else 0

    result_block = f"""
  {'='*48}
  Weighted Elo estimate:  {weighted_elo:.0f}
  Simple average:         {simple_avg:.0f}
  {'='*48}

  Method: weighted average of per-level estimates,
  weighted by (games / margin) to favor precise data points.

  Full PGNs:  {args.outdir}/
  Summary:    {summary_path}
"""
    print(result_block)

    # Write summary file
    with open(summary_path, "w") as f:
        f.write(header)
        for lvl in sorted(results.keys()):
            w, l, d = results[lvl]
            opp_elo = SF_ELO.get(lvl, 1500)
            pct, elo_diff, margin, los = elo_from_score(w, l, d)
            est = opp_elo + elo_diff
            f.write(f"Skill {lvl:>2} (~{opp_elo}): +{w} -{l} ={d}  "
                    f"({pct:.1f}%)  Elo: {elo_diff:+.0f} +/- {margin:.0f}  "
                    f"LOS: {los:.1f}%  Est: {est:.0f}\n")
        f.write(f"\nWeighted Elo estimate: {weighted_elo:.0f}\n")
        f.write(f"Simple average:        {simple_avg:.0f}\n")

    print(f"Done. Results saved to {summary_path}")


if __name__ == "__main__":
    main()
