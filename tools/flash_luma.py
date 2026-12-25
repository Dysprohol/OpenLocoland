"""The flashes of a test run, from the game's logs\\luma.txt (LocoFix test mode, LOCOFIX_TEST_LUMA=1; draw_layer.cpp
luma_log: a line per picture shown - the time in ms, the picture's mean relative luminance, the largest share of a
10-degree block that changed by 0.1 or more since the picture before, the means of 5 x 5 such blocks).

    python tools/flash_luma.py <luma.txt> [--from <s>] [--to <s>] [--series]

It prints, for the whole picture and for the worst block: the largest step between two pictures, the general flashes
in all and the most in any one second (WCAG 2.3.1: a flash is a pair of opposing transitions of 0.1 or more of the
relative luminance, the darker state below 0.8; a transition runs between a peak and a valley, turns smaller than
TURN are not taken as peaks), and the largest share of a block that changed in one step - a flash counts for the
area rule when it covers a quarter of a block (WCAG: 25 % of any 10-degree field). --series lists the whole
picture's luminance per picture."""
import argparse
import sys

TRANSITION = 0.1    # WCAG: a change of 10 % of the maximum relative luminance
DARKER_BELOW = 0.8  # ... where the darker state is below 0.8
TURN = 0.02         # a peak or valley: the series turns back by at least this much (picture noise is no turn)
AREA = 0.25         # a quarter of a 10-degree field


def read(path, start, end):
    rows = []
    with open(path) as f:
        for line in f:
            if line.startswith("#") or not line.strip():
                continue
            v = [float(x) for x in line.split()]
            rows.append(v)
    if not rows:
        return rows
    t0 = rows[0][0]
    return [r for r in rows if (start is None or r[0] - t0 >= start * 1000) and (end is None or r[0] - t0 < end * 1000)]


def transitions(times, values):
    """The transitions (end time, size, darker) between the series' peaks and valleys."""
    out = []
    if not values:
        return out
    ext_t, ext_v = times[0], values[0]   # the last turning point
    run_t, run_v = times[0], values[0]   # the farthest point of the current run from it
    direction = 0
    for t, v in zip(times[1:], values[1:]):
        if direction >= 0 and v >= run_v or direction <= 0 and v <= run_v:
            if v != run_v:   # a flat top keeps the time it was reached
                direction = 1 if v > ext_v else -1 if v < ext_v else direction
                run_t, run_v = t, v
        elif abs(v - run_v) >= TURN:   # turned back: the run's end is a peak or a valley
            out.append((run_t, abs(run_v - ext_v), min(run_v, ext_v)))
            ext_t, ext_v = run_t, run_v
            run_t, run_v = t, v
            direction = 1 if v > ext_v else -1
    out.append((run_t, abs(run_v - ext_v), min(run_v, ext_v)))
    return out


def flashes(times, values):
    big = [t for t, size, darker in transitions(times, values) if size >= TRANSITION and darker < DARKER_BELOW]
    worst = 0
    for i, t in enumerate(big):
        n = sum(1 for u in big[i:] if u < t + 1000)
        worst = max(worst, n // 2)
    return len(big) // 2, worst, len(big)


def largest_step(values):
    return max((abs(b - a) for a, b in zip(values, values[1:])), default=0.0)


def main():
    p = argparse.ArgumentParser()
    p.add_argument("file")
    p.add_argument("--from", dest="start", type=float)
    p.add_argument("--to", dest="end", type=float)
    p.add_argument("--series", action="store_true")
    a = p.parse_args()
    rows = read(a.file, a.start, a.end)
    if len(rows) < 2:
        print("no pictures")
        return 1
    times = [r[0] for r in rows]
    span = (times[-1] - times[0]) / 1000
    whole = [r[1] for r in rows]
    print(f"pictures {len(rows)} over {span:.1f} s ({len(rows) / max(span, 0.001):.0f} a second); "
          f"luminance {min(whole):.3f} ... {max(whole):.3f}")
    total, worst, n = flashes(times, whole)
    print(f"whole picture: largest step {largest_step(whole):.3f}, flashes {total} ({n} transitions), "
          f"most in one second {worst}")
    best = None
    for b in range(25):
        series = [r[3 + b] for r in rows]
        total_b, worst_b, n_b = flashes(times, series)
        key = (worst_b, total_b, largest_step(series))
        if best is None or key > best[0]:
            best = (key, b, n_b)
    (worst_b, total_b, step_b), b, n_b = best
    print(f"worst block ({b % 5},{b // 5}): largest step {step_b:.3f}, flashes {total_b} ({n_b} transitions), "
          f"most in one second {worst_b}")
    shares = [r[2] for r in rows]
    large = sum(1 for s in shares if s >= AREA)
    print(f"changed in one step, the largest share of a block: {max(shares):.3f}; pictures with a quarter or more: {large}")
    if a.series:
        for r in rows:
            print(f"{(r[0] - times[0]) / 1000:8.3f} {r[1]:.4f} {r[2]:.3f}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
