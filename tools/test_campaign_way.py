r"""Checks the campaigns' map pages (src/LocoFix/campaign_way.h) without the game, and draws them.

    python tools\test_campaign_way.py [--draw <folder> --game <game folder>] [<name>:<places> ...]

Without names it lays out every count of places from 1 to 100 for several campaign names and checks each
page's rules: every point inside the map's area, no two points closer than POINT_ROOM, the way (its fine
samples) never within POINT_CLEAR of a point but where it runs into that point, the way never crossing itself,
the first point near a corner and the last away from it (110 px, three points or more), at most PAGE_POINTS a
page, each point's tip (a long one, TIP) inside the map and off its point; it says how many tries the pages took,
which fell back to rows, and how much of the line and how many other points the tips hide. With --draw each page is drawn into
<folder> as the game draws it (the empty menu page VID 484, the line's dots and the points of the game folder's
pictures) - pictures for looking, made of the player's own game files, not for the repository.
"""
import argparse
import math
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from build_locofix import vcvars32  # noqa: E402

OUT_DIR = os.path.join(REPO, "build", "test_campaign_way")
TEST_EXE = os.path.join(OUT_DIR, "test_campaign_way.exe")
NAMES = ["alternative_story", "test001", "my campaign", "Wielka Wyprawa", "x"]
AREA = (-165, -68, 165, 74)   # campaign_way.h AREA_LEFT, AREA_TOP, AREA_RIGHT, AREA_BOTTOM
POINT_ROOM, POINT_CLEAR, PAGE_POINTS = 24, 11, 20
TIP = (190, 14)               # test_campaign_way.cpp TIP_W, TIP_H: a long Polish tip
FIELD = (-186, -80, 186, 92)  # campaigns.cpp campaigns_tip_place
TIP_CLEAR, TIP_POINT = 13, 9  # campaign_way.h


def build():
    os.makedirs(OUT_DIR, exist_ok=True)
    source = os.path.join(HERE, "test_campaign_way.cpp")
    header = os.path.join(REPO, "src", "LocoFix", "campaign_way.h")
    if os.path.isfile(TEST_EXE) and os.path.getmtime(TEST_EXE) >= max(os.path.getmtime(source), os.path.getmtime(header)):
        return
    bat = vcvars32()
    if not bat:
        sys.exit("No MSVC compiler with the C++ tools.")
    script = os.path.join(OUT_DIR, "test_campaign_way.bat")
    with open(script, "w", encoding="ascii") as f:
        f.write("@echo off\r\n")
        f.write(f'call "{bat}" >nul || exit /b 1\r\n')
        f.write(f'cd /d "{OUT_DIR}"\r\n')
        f.write(f'cl /nologo /O2 /MT /EHsc /utf-8 /W4 /std:c++17 "{source}" /Fe:test_campaign_way.exe\r\n')
    result = subprocess.run(["cmd", "/c", script], capture_output=True, text=True, errors="replace")
    if result.returncode != 0:
        sys.exit("test host build failed:\n" + result.stdout + result.stderr)


def layout(pairs):
    """[{name, places, page, tries, free, points, way, dots}] of the host's pages."""
    out = subprocess.run([TEST_EXE] + [x for name, places in pairs for x in (name, str(places))],
                         capture_output=True, text=True, check=True).stdout
    pages = []
    for line in out.splitlines():
        part = line.split(" ")
        if part[0] == "P":
            pages.append({"name": " ".join(part[1:-5]), "places": int(part[-5]), "page": int(part[-4]),
                          "tries": int(part[-3]), "free": part[-2] == "1", "points": [], "way": [], "dots": [],
                          "tips": []})
        else:
            pages[-1][{"p": "points", "w": "way", "d": "dots", "t": "tips"}[part[0]]].append(
                (float(part[1]), float(part[2])))
    return pages


def crosses(a, b, c, d):
    def side(p, q, r):
        return (q[0] - p[0]) * (r[1] - p[1]) - (q[1] - p[1]) * (r[0] - p[0])
    return (side(a, b, c) * side(a, b, d) < 0) and (side(c, d, a) * side(c, d, b) < 0)


def problems(page):
    out = []
    pts, way = page["points"], page["way"]
    if len(pts) > PAGE_POINTS:
        out.append(f"{len(pts)} points on a page")
    for i, p in enumerate(pts):
        if not (AREA[0] <= p[0] <= AREA[2] and AREA[1] <= p[1] <= AREA[3]):
            out.append(f"point {i + 1} outside the area: {p}")
        for j in range(i + 1, len(pts)):
            if math.dist(p, pts[j]) < POINT_ROOM:
                out.append(f"points {i + 1} and {j + 1} {math.dist(p, pts[j]):.1f} apart")
    for i, (x, y) in enumerate(page["tips"]):
        r, b = x + TIP[0], y + TIP[1]
        if x < FIELD[0] or y < FIELD[1] or r > FIELD[2] or b > FIELD[3]:
            out.append(f"the tip of point {i + 1} out of the map")
        q = pts[i]
        if x - TIP_CLEAR + 1 <= q[0] <= r + TIP_CLEAR - 1 and y - TIP_CLEAR + 1 <= q[1] <= b + TIP_CLEAR - 1:
            out.append(f"the tip of point {i + 1} covers its point")
    if page["free"] and len(way) > 1:
        s = [0.0]
        for a, b in zip(way, way[1:]):
            s.append(s[-1] + math.dist(a, b))
        own = []   # each point's place along the way: its nearest sample
        for p in pts:
            k = min(range(len(way)), key=lambda i: math.dist(way[i], p))
            own.append(s[k])
        for i, p in enumerate(pts):
            for k, q in enumerate(way):
                if abs(s[k] - own[i]) > POINT_CLEAR * 1.6 and math.dist(q, p) < POINT_CLEAR:
                    out.append(f"the way passes point {i + 1} at {math.dist(q, p):.1f}")
                    break
        seg = way[::2]
        for i in range(len(seg) - 1):
            for j in range(i + 3, len(seg) - 1):
                if crosses(seg[i], seg[i + 1], seg[j], seg[j + 1]):
                    out.append("the way crosses itself")
                    break
            else:
                continue
            break
        if len(pts) >= 3 and math.dist(pts[0], pts[-1]) < 110:
            out.append("the last point near the first")
        corner = min(math.dist(pts[0], (x, y)) for x in (AREA[0], AREA[2]) for y in (AREA[1], AREA[3]))
        if corner > 45:
            out.append(f"the first point {corner:.0f} px from a corner")
    return out


def draw(pages, folder, game):
    from PIL import Image
    import map_tool
    import tempfile
    work = tempfile.mkdtemp(prefix="campaignway_draw_")
    for name in ("484menu", "468", "971way"):
        map_tool.unpack(os.path.join(game, "vid", name + ".vid"), os.path.join(work, name))
    back = Image.open(os.path.join(work, "484menu", "frames.png")).convert("RGBA")
    dots = Image.open(os.path.join(work, "468", "texture_000.png")).convert("RGBA")
    way = Image.open(os.path.join(work, "971way", "texture_000.png")).convert("RGBA")
    lit, line, ring = dots.crop((240, 0, 252, 12)), way.crop((0, 0, 12, 12)), way.crop((16, 0, 28, 12))
    os.makedirs(folder, exist_ok=True)
    for page in pages:
        im = back.copy()
        cx, cy = im.width // 2, im.height // 2
        for x, y in page["dots"]:
            im.alpha_composite(line, (int(cx + x - 6), int(cy + y - 6)))
        for k, (x, y) in enumerate(page["points"]):
            im.alpha_composite(lit if k == 0 else ring, (int(round(cx + x - 6)), int(round(cy + y - 6))))
        im.save(os.path.join(folder, f"{page['name']}-n{page['places']:03d}-page{page['page'] + 1}.png"))


def main():
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("pairs", nargs="*", help="name:places")
    p.add_argument("--draw", help="draw the pages into this folder")
    p.add_argument("--game", help="the game folder whose pictures --draw uses")
    a = p.parse_args()
    build()
    pairs = [(x.rsplit(":", 1)[0], int(x.rsplit(":", 1)[1])) for x in a.pairs] or \
        [(name, n) for name in NAMES for n in range(1, 101)]
    pages = layout(pairs)
    bad = 0
    for page in pages:
        for problem in problems(page):
            bad += 1
            print(f"{page['name']} {page['places']} page {page['page'] + 1}: {problem}")
    tips = [sum(1 for d in page["dots"] if x - 2 <= d[0] <= x + TIP[0] + 2 and y - 2 <= d[1] <= y + TIP[1] + 2)
            for page in pages for x, y in page["tips"]]
    hiding = sum(1 for page in pages for i, (x, y) in enumerate(page["tips"])
                 if any(j != i and x - TIP_POINT <= q[0] <= x + TIP[0] + TIP_POINT and y - TIP_POINT <= q[1] <= y + TIP[1] + TIP_POINT
                        for j, q in enumerate(page["points"])))
    tries = [page["tries"] for page in pages if page["tries"]]
    rows = [f"{page['name']}:{page['places']}/{page['page'] + 1}" for page in pages if not page["free"]]
    print(f"{len(pages)} pages of {len(pairs)} campaigns; tries per page: at most {max(tries or [0])}, "
          f"{sum(tries) / max(1, len(tries)):.1f} on average; {len(rows)} in rows{': ' + ', '.join(rows) if rows else ''}; "
          f"{bad} problems; a tip covers {sum(tips) / max(1, len(tips)):.1f} of the line's dots on average, "
          f"{max(tips or [0])} at most, none for {sum(1 for t in tips if not t) / max(1, len(tips)):.0%} of the points; "
          f"{hiding} of {len(tips)} tips over another point (a crowded page: no room left for {TIP[0]} px)")
    if a.draw:
        if not a.game:
            sys.exit("--draw needs --game")
        draw(pages, a.draw, a.game)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
