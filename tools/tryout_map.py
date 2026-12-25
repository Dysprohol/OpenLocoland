r"""The try-out map: a generator that builds it from the description below (docs/dev/tryout-map.md).

    python tools\tryout_map.py plan <picture.png>
    python tools\tryout_map.py build <game folder> <output folder>
    python tools\tryout_map.py check <unpacked map folder>
    python tools\tryout_map.py verify [<game folder> <scratch folder>]

The map is kept in the repository as `build` made it (game/maps.new/SANDBOX, its ground picture and heights
too); after a change here: build into that folder (delete it first) and commit the map's files with
tools/tryout_map.sha256, which `build` writes there. `verify` checks the kept files against it (CI:
tools/test_tryout_map.py); with a game folder it also builds again and compares the bytes.

`plan` draws the plan of the lines from the description alone (no game needed): the network as the
generator lays it, the terrain shaded, the places named. `build` writes the unpacked map (the format of
game/maps.new: map.json, objects.tsv, grid.txt, vid\) with its script, texts and the scenario file the
editor reads in the test rig (`M<file>` of tools\test_game.ps1: the settings, the arrivals, the plans);
the game folder gives objects.res, the editor's textures and the reference states of the units. `check`
runs the track rules (map_tool.py check-track) and walks the rail network as the engine links it, both
ways, with the one-way lines - every line meant to be driven must be reachable from the player's yard.

Everything that makes the map is in the tables of this file: change a waypoint, a building or a
height there and build again. The lines are laid by a router on the rail lattice (71 x 50 px, curves of
45 degrees), so a waypoint moved by a few hundred pixels needs no other change.
"""
import array
import heapq
import math
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import map_tool as mt  # noqa: E402

NAME = "SANDBOX"             # the map's folder, its title too (docs/dev/tryout-map.md "The name")
TITLE = "SANDBOX"            # its title: on the page, the briefing's header (LocoFix custom_maps.cpp name_title)
W, H = 3072, 2304            # the map's size (the largest missions')
BASE = 70                    # the ground's level of the plains (a new map's)
HX, HY = 35.5, 25.0          # half a rail: the lattice's step
RAIL_Z = BASE - 4            # rails on the plains (66; their points at 76)

# headings: 0 east, 1 north-east, 2 north ... 7 south-east (the screen's y grows down)
E, NE, N, NW, WEST, SW, S, SE = range(8)
DIRS = [(2, 0), (2, -2), (0, -2), (-2, -2), (-2, 0), (-2, 2), (0, 2), (2, 2)]


def px(p):
    return (p[0] * HX, p[1] * HY)


def lattice(x, y):
    return (round(x / HX), round(y / HY))


def step_of(h_from, h_to):
    """The lattice step of a rail from heading h_from to h_to (the same: a straight; one apart: a curve)."""
    if h_from == h_to:
        return DIRS[h_from]
    a, b = DIRS[h_from], DIRS[h_to]
    return ((a[0] + b[0]) // 2, (a[1] + b[1]) // 2)


# ------------------------------------------------------------------ terrain ----
# Levels of the ground (GRID units = px of height). A function of the place, so the plan, the router
# and the build read the same terrain.

RIVER = [(1250, -100), (1215, 260), (1265, 620), (1345, 980), (1385, 1330), (1355, 1680), (1395, 2030), (1440, 2420)]
RIVER_HALF, RIVER_BANK, RIVER_BED = 82, 70, 12      # water half-width, the bank's slope, the bed's level
LAKE = (600, 430, 270, 150)                         # centre, half-axes of the deep lake
LAKE_SHORE, LAKE_BED = 70, 0
WATER_LEVEL = 32                                    # both waters (light in the river, dark in the lake): the
                                                    # rails at 66 stand 34 over it, as the editor lays bridges
BRIDGE_STEP = 63.75                                 # the arched bridge 776 across: the editor's Bridges tool's step
RIDGE = ((2020, 620), (2330, 1150))                 # the highland's spine
RIDGE_CORE, RIDGE_FALL, RIDGE_TOP = 120, 240, 92    # its flat top's half-width, slope, height over the plain
SADDLE = (2140, 830)                                # the pass
SADDLE_SIGMA, SADDLE_KEEP = 175, 0.46
HILLS = [((880, 1180), 90, 170, 22),                # knolls (centre, plateau radius, slope, height)
         ((520, 1050), 60, 140, 16),
         ((2650, 2170), 60, 150, 18)]


def _smooth(t):
    t = min(1.0, max(0.0, t))
    return t * t * (3 - 2 * t)


def _seg_dist(p, a, b):
    ax, ay = a
    bx, by = b
    ux, uy = bx - ax, by - ay
    t = max(0.0, min(1.0, ((p[0] - ax) * ux + (p[1] - ay) * uy) / (ux * ux + uy * uy)))
    return math.hypot(p[0] - ax - ux * t, p[1] - ay - uy * t), t


def river_distance(x, y):
    return min(_seg_dist((x, y), a, b)[0] for a, b in zip(RIVER, RIVER[1:]))


def lake_distance(x, y):
    """Approximate distance outside the lake's ellipse (negative inside)."""
    cx, cy, ax, ay = LAKE
    r = math.hypot((x - cx) / ax, (y - cy) / ay)
    return (r - 1) * min(ax, ay)


def _noise(x, y):
    return (math.sin(x * 0.0071 + 1.3) * math.cos(y * 0.0093 + 0.4) + 0.6 * math.sin((x + y) * 0.013)
            + 0.4 * math.cos((x - 2 * y) * 0.011))


def ground_level(x, y):
    """The ground's natural level at a point, before the track and the buildings shape it."""
    z = BASE + 1.4 * _noise(x, y)
    d, _ = _seg_dist((x, y), *RIDGE)
    ridge = RIDGE_TOP * _smooth(1 - (d - RIDGE_CORE) / RIDGE_FALL) + 6 * _noise(y * 1.7, x * 1.3) * _smooth(1 - d / 400)
    sd = math.hypot(x - SADDLE[0], y - SADDLE[1])
    ridge *= 1 - (1 - SADDLE_KEEP) * math.exp(-sd * sd / (2 * SADDLE_SIGMA * SADDLE_SIGMA))
    z += ridge
    for (hx, hy), plateau, fall, top in HILLS:
        z += top * _smooth(1 - (math.hypot(x - hx, y - hy) - plateau) / fall)
    rd = river_distance(x, y)
    if rd < RIVER_HALF + RIVER_BANK:
        z = RIVER_BED + (z - RIVER_BED) * _smooth((rd - RIVER_HALF * 0.55) / (RIVER_HALF * 0.45 + RIVER_BANK))
    ld = lake_distance(x, y)
    if ld < LAKE_SHORE:
        z = LAKE_BED + (z - LAKE_BED) * _smooth((ld + 40) / (LAKE_SHORE + 40))
    return z


def wet(x, y):
    """Which water lies at a point: 'river', 'lake' or None (by the shapes, not the levels)."""
    if river_distance(x, y) < RIVER_HALF + 18:
        return "river"
    if lake_distance(x, y) < 14:
        return "lake"
    return None


# ------------------------------------------------------------------ network ----

class Way:
    """A waypoint of a line: a place, the heading there, the level of the rails (0 the plain; k: k ramps up),
    and how the segment that ends here may go: bridge (over water and valleys), pass (over high ground),
    outside (past the map's edge), cross (it may cross other lines here, within its radius)."""

    def __init__(self, x, y, h, level=0, bridge=False, high=False, outside=False, exact=False):
        self.x, self.y, self.h, self.level = x, y, h, level
        self.bridge, self.high, self.outside = bridge, high, outside
        self.exact = exact
        self.reach = False     # the last of a dead end: reached, not passed short of it


class From:
    """The start (or with `end` the end) of a line on another line: the point of `line` nearest to x, y,
    the line's heading there (or its reverse, `reverse`), and the first (last) rail a curve to the left or
    right ('L' / 'R') - a Y junction as the missions build them. turn None: the line goes straight on
    from the other line's end."""

    def __init__(self, line, x, y, turn, reverse=False):
        self.line, self.x, self.y, self.turn, self.reverse = line, x, y, turn, reverse


class Line:
    def __init__(self, name, start, ways, end=None, kind="main", cross=(), clear=None):
        self.name, self.start, self.ways, self.end, self.kind = name, start, ways, end, kind
        self.cross = list(cross)       # (x, y, radius): places where it crosses other lines
        self.clear = clear
        self.points = []               # lattice points
        self.heads = []                # the heading at each point (the way it was laid)
        self.levels = []               # the level at each point (0 plain, k ramps up)
        self.bridge = []               # per rail: on a bridge
        self.high = []                 # per rail: over high ground (its level follows the ground)
        self.dead_start = self.dead_end = False


CLEAR = 34            # px between two lines that do not meet (parallel tracks lie 50 px apart)
JUNCTION_FREE = 150   # px round a junction where the lines may come near
RAIL_SEP = 12         # ... but not run on each other
STEP_COST_CURVE = 14  # px a curve costs more than its length: straight lines are preferred
WAY_ALONG, WAY_ASIDE = 150, 36   # how far from a waypoint (along its heading, aside) a line may pass it


class NoWay(Exception):
    pass


class Network:
    def __init__(self):
        self.lines = {}
        self.order = []
        self.cells = {}          # spatial hash: (cx, cy) -> [(x, y, line)]

    # -- occupancy ----------------------------------------------------------
    def _samples(self, a, b, n=6):
        (ax, ay), (bx, by) = px(a), px(b)
        return [(ax + (bx - ax) * k / n, ay + (by - ay) * k / n) for k in range(n + 1)]

    def _occupy(self, a, b, line):
        for x, y in self._samples(a, b):
            self.cells.setdefault((int(x // 64), int(y // 64)), []).append((x, y, line))

    def _near(self, x, y, r, own, free):
        for cx in range(int((x - r) // 64), int((x + r) // 64) + 1):
            for cy in range(int((y - r) // 64), int((y + r) // 64) + 1):
                for ox, oy, line in self.cells.get((cx, cy), ()):
                    if line == own:
                        continue
                    d2 = (ox - x) ** 2 + (oy - y) ** 2
                    if d2 < r * r:
                        # in a free zone (round a junction, a crossing) only rails on each other count
                        if any((x - fx) ** 2 + (y - fy) ** 2 < fr * fr and d2 >= sep * sep for fx, fy, fr, sep in free):
                            continue
                        return True
        return False

    # -- routing ------------------------------------------------------------
    def route(self, line, start, h0, goal, hg, way, free, own_points, exact=False, banned=()):
        """A* on the lattice from (start, h0) to (goal, hg): the rails' points between them, or None. A
        waypoint that is not `exact` is reached within a step of the lattice (a straight line cannot move by
        half a step), at a point not in `banned`."""
        clear = line.clear or CLEAR
        gx, gy = px(goal)
        lo_i, hi_i = (-12, int(W / HX) + 12) if way.outside or line.start_outside else (1, int(W / HX) - 1)
        lo_j, hi_j = (-12, int(H / HY) + 12) if way.outside or line.start_outside else (2, int(H / HY) - 2)

        def blocked(a, b):
            for x, y in self._samples(a, b, 4)[1:]:
                if self._near(x, y, clear, line.name, free):
                    return True
                cx, cy = int(x // 64), int(y // 64)
                for c in ((cx + a, cy + b) for a in (-1, 0, 1) for b in (-1, 0, 1)):
                    for ox, oy in own_points.get(c, ()):
                        d2 = (ox - x) ** 2 + (oy - y) ** 2
                        if d2 < clear * clear and not any(
                                (x - fx) ** 2 + (y - fy) ** 2 < fr * fr and d2 >= sep * sep for fx, fy, fr, sep in free):
                            return True
                if not way.bridge and wet(x, y):
                    return True
                if not way.high and not way.bridge and 0 <= x < W and 0 <= y < H and ground_level(x, y) > BASE + 14:
                    return True
            return False

        ux, uy = DIRS[hg][0] * HX, DIRS[hg][1] * HY
        ul = math.hypot(ux, uy)
        ux, uy = ux / ul, uy / ul

        def near_goal(i, j):
            # a waypoint is a place to pass heading its way: up to WAY_ALONG px before or after it, a step aside
            dx, dy = i * HX - gx, j * HY - gy
            along = dx * ux + dy * uy
            return (-10 if way.reach else -WAY_ALONG) <= along <= WAY_ALONG and abs(-dx * uy + dy * ux) <= WAY_ASIDE

        start_state = (start[0], start[1], h0)
        frontier = [(0.0, 0.0, start_state)]
        came = {start_state: None}
        cost = {start_state: 0.0}
        seen = 0
        while frontier:
            _f, g, state = heapq.heappop(frontier)
            if g > cost.get(state, 1e18):
                continue
            i, j, h = state
            if h == hg and (i, j) not in banned and ((i, j) == goal or (not exact and near_goal(i, j))):
                path = []
                while state:
                    path.append(state)
                    state = came[state]
                return path[::-1]
            seen += 1
            if seen > 150000:
                break
            for h2 in (h, (h + 1) % 8, (h - 1) % 8):
                d = step_of(h, h2)
                n = (i + d[0], j + d[1], h2)
                if not (lo_i <= n[0] <= hi_i and lo_j <= n[1] <= hi_j):
                    continue
                ax, ay = px((i, j))
                bx, by = px(n[:2])
                length = math.hypot(bx - ax, by - ay) + (STEP_COST_CURVE if h2 != h else 0)
                ng = g + length
                if ng >= cost.get(n, 1e18):
                    continue
                if blocked((i, j), n[:2]):
                    continue
                cost[n] = ng
                came[n] = state
                heapq.heappush(frontier, (ng + math.hypot(gx - bx, gy - by), ng, n))
        return None

    def nearest(self, name, x, y):
        line = self.lines[name]
        k = min(range(len(line.points)), key=lambda k: (px(line.points[k])[0] - x) ** 2 + (px(line.points[k])[1] - y) ** 2)
        return line, k

    def add(self, line):
        """Lay a line. A line starting at a free end (a dead end, the map's edge) whose way cannot be
        found from its start tries the start a step of the lattice over: the lattice's parity there
        decides which junction points the line can reach."""
        if not isinstance(line.start, Way):
            try:
                return self._add(line, (0, 0))
            except NoWay as e:
                raise SystemExit(str(e))
        for shift in ((0, 0), (1, 0), (0, 1), (1, 1), (-1, 0), (0, -1)):
            try:
                return self._add(line, shift)
            except NoWay as e:
                err = e
                line.bridge, line.high = [], []
        raise SystemExit(str(err))

    def _add(self, line, shift):
        line.start_outside = isinstance(line.start, Way) and line.start.outside
        free = [(c[0], c[1], c[2], 0) for c in line.cross]
        # the start
        if isinstance(line.start, From):
            other, k = self.nearest(line.start.line, line.start.x, line.start.y)
            p = other.points[k]
            h = other.heads[k]
            if line.start.reverse:
                h = (h + 4) % 8
            lvl = other.levels[k]
            points, heads, levels = [p], [h], [lvl]
            free += [(*px(p), JUNCTION_FREE, RAIL_SEP), (*px(p), 20, 0)]
            if line.start.turn:
                h2 = (h + (1 if line.start.turn == "L" else -1)) % 8
                d = step_of(h, h2)
                p = (p[0] + d[0], p[1] + d[1])
                h = h2
                points.append(p)
                heads.append(h)
                levels.append(lvl)
        else:
            p = lattice(line.start.x, line.start.y)
            p = (p[0] + shift[0], p[1] + shift[1])
            h = line.start.h
            lvl = line.start.level
            points, heads, levels = [p], [h], [lvl]
        ways = list(line.ways)
        if line.end is None and ways:
            ways[-1].reach = True
        # the end on another line: its point, and the point before the last curve
        tail = None
        if line.end is not None:
            other, k = self.nearest(line.end.line, line.end.x, line.end.y)
            q = other.points[k]
            hq = other.heads[k]
            if line.end.reverse:
                hq = (hq + 4) % 8
            free += [(*px(q), JUNCTION_FREE, RAIL_SEP), (*px(q), 20, 0)]
            if line.end.turn:
                hp = (hq + (-1 if line.end.turn == "L" else 1)) % 8
                d = step_of(hp, hq)
                before = (q[0] - d[0], q[1] - d[1])
                last_way = ways[-1] if ways else Way(0, 0, hq)
                ways.append(Way(*px(before), hp, level=other.levels[k], bridge=last_way.bridge, high=last_way.high))
                ways[-1].exact = True
                tail = (q, hq, other.levels[k])
            else:
                ways.append(Way(*px(q), hq, level=other.levels[k]))
                ways[-1].exact = True
        # each segment to its waypoint; where one finds no way (the lattice's parity, mostly), the one
        # before it ends at another point near its waypoint
        paths, banned, k, tries = [], [set() for _ in ways], 0, 0
        while k < len(ways):
            way = ways[k]
            sp, sh = (paths[-1][-1][:2], paths[-1][-1][2]) if paths else (p, h)
            # the line's own rails so far, but the last two (it goes on from them), keep their distance too
            so_far = list(points) + [q[:2] for path in paths for q in path[1:]]
            own = {}
            for q0, q1 in zip(so_far[:-3], so_far[1:-2]):
                for x, y in self._samples(q0, q1):
                    own.setdefault((int(x // 64), int(y // 64)), []).append((x, y))
            goal = lattice(way.x, way.y)
            path = [(sp[0], sp[1], sh)] if goal == sp and way.h == sh else \
                self.route(line, sp, sh, goal, way.h, way, free, own, way.exact, banned[k])
            if path is None:
                tries += 1
                back = k - 1
                if back < 0 or ways[back].exact or tries > 40:
                    raise NoWay(f"line {line.name}: no way from {px(sp)} heading {sh} to {px(goal)} heading {way.h}"
                                f" (waypoint {k + 1} of {len(ways)}; move it or the one before by a rail)")
                banned[back].add(paths[-1][-1][:2])
                for later in banned[k:]:
                    later.clear()
                paths.pop()
                k = back
                continue
            paths.append(path)
            k += 1
        for way, path in zip(ways, paths):
            for i, j, hh in path[1:]:
                points.append((i, j))
                heads.append(hh)
            levels += [levels[-1]] * (len(path) - 1)     # set by the ground below
            line.bridge += [way.bridge] * (len(path) - 1)
            line.high += [way.high] * (len(path) - 1)
        if tail:
            points.append(tail[0])
            heads.append(tail[1])
            levels.append(tail[2])
            line.bridge.append(False)
            line.high.append(False)
        # the first rails of a line started on another line are not on a bridge
        line.bridge = [False] * (len(points) - 1 - len(line.bridge)) + line.bridge
        line.high = [False] * (len(points) - 1 - len(line.high)) + line.high
        line.points, line.heads = points, heads
        line.levels = self.levels_of(line, points, levels[0], levels[-1])
        for a, b in zip(points, points[1:]):
            self._occupy(a, b, line.name)
        self.lines[line.name] = line
        self.order.append(line.name)
        return line

    @staticmethod
    def levels_of(line, points, first, last):
        """The level of each point (0 the plain; k: k ramps up, 11 px each): over high ground the rails
        follow the ground as far as one ramp in two rails lets them (cuttings where they cannot), and the
        ends keep the levels of the lines they start and end on. Two flat rails at each end."""
        n = len(points)
        want = []
        for k, q in enumerate(points):
            high = (k > 0 and line.high[k - 1]) or (k < n - 1 and line.high[k])
            z = ground_level(*px(q)) if high else BASE
            want.append(max(0.0, math.floor((z - BASE + 4) / 11)))
        for k in range(min(3, n)):
            want[k] = first
        for k in range(max(0, n - 3), n):
            want[k] = last
        # one climb and one descent: the dips on the way up and over the top are filled (an embankment)
        up = [max(want[:k + 1]) for k in range(n)]
        down = [max(want[k:]) for k in range(n)]
        want = [min(a, b) for a, b in zip(up, down)]
        # at most one level in two rails: the climb limited going forward, the descent going back - both
        # only lower the rails (a cutting), so the ends keep their levels
        v = list(want)
        for k in range(1, n):
            v[k] = min(v[k], v[k - 1] + 0.5)
        for k in range(n - 2, -1, -1):
            v[k] = min(v[k], v[k + 1] + 0.5)
        return [int(math.floor(x + 1e-9)) for x in v]

    def beside(self, name, trunk, a, b, side, kind="loop", length=None, shift=None):
        """A track beside a trunk from near point a to near point b of it, on the trunk's left or right
        ('L' / 'R' as its driver sees it): a passing loop, or with length (px along) a siding that leaves at
        a and ends there. The trunk must run straight there, horizontally (tracks 50 px apart) or vertically
        (71 px apart)."""
        t = self.lines[trunk]
        _, k = self.nearest(trunk, *a)
        # the first point from there on where the trunk runs straight (the branch leaves a straight rail)
        while k + 1 < len(t.points) and not (t.heads[k] in (E, WEST, N, S) and t.heads[k + 1] == t.heads[k]
                                             and (k == 0 or t.heads[k - 1] == t.heads[k])):
            k += 1
        a = px(t.points[k])
        h = t.heads[k]
        dx, dy = DIRS[h]
        if h not in (E, WEST, N, S):
            raise SystemExit(f"{name}: the trunk {trunk} is not straight east-west or north-south at {a}")
        # the left of heading h is heading h + 2
        lx, ly = DIRS[(h + (2 if side == "L" else -2)) % 8]
        off = shift or (50 if dy == 0 else 71)
        ox, oy = lx / 2 * (off / HX if dx == 0 else 0), ly / 2 * (off / HY if dy == 0 else 0)
        ax, ay = px(t.points[k])
        ux, uy = dx / 2, dy / 2
        start = (ax + ux * 3 * HX * 2 + ox * HX, ay + uy * 3 * HY * 2 + oy * HY)
        if length:
            return self.add(Line(name, From(trunk, *a, side), [Way(start[0] + ux * length, start[1] + uy * length, h)],
                                 kind=kind))
        _, kb = self.nearest(trunk, *b)
        bx, by = px(t.points[kb])
        stop = (bx - ux * 3 * HX * 2 + ox * HX, by - uy * 3 * HY * 2 + oy * HY)
        # back onto the trunk the loop turns the same way it left it (left away, left back in)
        return self.add(Line(name, From(trunk, *a, side), [Way(*start, h), Way(*stop, h)],
                             end=From(trunk, *b, side), kind=kind))

    def dead_ends(self, name):
        """The dead ends of a line as (the point before, the end point): a free start or end that is not
        past the map's edge and that no other line goes on from."""
        line = self.lines[name]
        starts = {self.lines[n].points[0] for n in self.order if n != name}
        out = []
        if isinstance(line.start, Way) and not line.start.outside:
            out.append((line.points[1], line.points[0]))
        if line.end is None and line.points[-1] not in starts:
            out.append((line.points[-2], line.points[-1]))
        return out

    def rails(self):
        """(line, a, b, level_a, level_b, bridge) of every rail, line by line."""
        out = []
        for name in self.order:
            line = self.lines[name]
            for k, (a, b) in enumerate(zip(line.points, line.points[1:])):
                out.append((name, a, b, line.levels[k], line.levels[k + 1], line.bridge[k]))
        return out


# ------------------------------------------------------------------ the layout ----
# The lines in the order they are laid: a branch needs its trunk first. Coordinates are the map's (px).

def layout():
    net = Network()
    add = net.add
    # THE RING (the long loop). The south main from past the west edge (the level's entry) along the
    # bottom, over the south bridge, round the south-east corner, up the east side and round the north-east
    # corner; the north line on from there west along the top, over the north bridge, past the lake and
    # down the west side into the south main again at the player's base.
    add(Line("south main", Way(-249, 1925, E, outside=True), [
        Way(1100, 1925, E),
        Way(1700, 1925, E, bridge=True),
        Way(2700, 1925, E),
        Way(2950, 1650, N),
        Way(2950, 400, N),
        Way(2700, 175, WEST)]))
    add(Line("north line", From("south main", 2700, 175, None), [
        Way(1450, 175, WEST),
        Way(1000, 175, WEST, bridge=True),
        Way(250, 175, WEST),
        Way(175, 450, S),
        Way(175, 1600, S)], end=From("south main", 250, 1925, "L")))
    # the second track of the south main: double from the player's base to the south-east corner
    add(Line("south main 2", From("south main", 380, 1925, "R"), [
        Way(1100, 1975, E),
        Way(1700, 1975, E, bridge=True),
        Way(2350, 1975, E)], end=From("south main", 2550, 1925, "R")))
    # S-crossovers between the two tracks, one each way
    # (the west one ends on the south main before the repair loop comes back to it)
    add(Line("crossover west", From("south main 2", 787, 1975, "L"), [],
             end=From("south main", 937, 1925, "R"), kind="link"))
    add(Line("crossover east", From("south main", 1950, 1925, "R"), [],
             end=From("south main 2", 2100, 1975, "L"), kind="link"))

    # THE PLAYER'S BASE (south-west): the factory on a spur, the repair point on a loop's leg, the yard
    add(Line("factory spur", From("south main", 520, 1925, "L"), [Way(640, 1560, N)], kind="spur"))
    # (two tracks out - 100 px: at 50 its repair point's front lay on the south main's sleepers; the authors' repair points
    # stand 22 px and more clear of any other track, median 80)
    net.beside("repair loop", "south main", (680, 1925), (1171, 1925), "L", shift=100)
    # the yard: a ladder - a lead on the diagonal, three parking sidings off it 50 px apart, buffers at the ends
    add(Line("yard 3", From("south main 2", 560, 1975, "R"), [Way(1080, 2175, E)], kind="siding"))
    add(Line("yard 1", From("yard 3", 674, 2050, "L"), [Way(1080, 2075, E)], kind="siding"))
    add(Line("yard 2", From("yard 3", 745, 2100, "L"), [Way(1080, 2125, E)], kind="siding"))

    # THE WEST SIDE: a passing loop, and the lakeside branch with its station and turning loop
    net.beside("west loop", "north line", (213, 850), (213, 1450), "L")
    add(Line("lakeside", From("north line", 175, 640, "L"), [Way(330, 720, E), Way(830, 720, E)], kind="branch"))
    add(Line("turning loop", From("lakeside", 830, 720, "R"), [Way(1136, 725, N)],
             end=From("lakeside", 830, 720, "R", reverse=True), kind="one-way"))

    # THE CROSSROADS (east of the river): a north-south line from the north line to the south main, and
    # an east-west line from a dead end at the river over it (the diamond) and up through the pass
    add(Line("central line", From("north line", 1620, 175, "L"), [Way(1620, 400, S), Way(1620, 1700, S)],
             end=From("south main", 1800, 1925, "L"), kind="main"))
    # the neutral factory to capture on its spur, the neutral repair point on a loop beside the central line
    add(Line("crossroads spur", From("central line", 1620, 1480, "L"), [Way(1800, 1625, E), Way(2200, 1625, E)],
             kind="spur"))
    net.beside("crossroads loop", "central line", (1620, 1180), (1620, 1450), "R")
    # the middle line: from the west loop east under the knolls, over the MIDDLE BRIDGE (the third crossing of
    # the river), over the central line (the diamond) and up through the pass - the third way between the bases
    add(Line("pass line", From("west loop", 246, 1150, "L"), [
        Way(600, 1400, E),
        Way(950, 1400, E),
        Way(1250, 1100, E),
        Way(1500, 1100, E, bridge=True),
        Way(1900, 1100, E),
        Way(2140, 830, NE, high=True),
        Way(2600, 675, E, high=True)], end=From("south main", 2950, 560, "L"),
        cross=[(1620, 1100, 70)], kind="main"))
    # THE ENEMY'S BASE (north-east): a loop off the north line for the repair point, a siding, the
    # factory's spur off the east side, and the entry of its reinforcements from the north edge
    net.beside("enemy loop", "north line", (2620, 175), (2080, 175), "L")
    net.beside("enemy siding", "enemy loop", (2480, 225), None, "L", kind="siding", length=260)
    # (at 875, 200 px south of the pass line, 3 rails straight into the factory: at 775 its picture covered the pass
    # line and the pass wye, and one corner stood on the wye's rail)
    add(Line("enemy factory spur", From("south main", 2950, 1000, "L"), [Way(2560, 860, WEST)], kind="spur"))
    add(Line("enemy entry", Way(2450, -249, S, outside=True), [Way(2450, 75, S)],
             end=From("north line", 2330, 175, "R"), kind="branch"))

    # THE RANGE (south-east): a loop off the south main past the targets, two dead-end stubs crossing on
    # the diagonal under the citadel
    add(Line("range loop", From("south main", 2250, 1925, "L"), [Way(2300, 1600, N), Way(2380, 1480, E),
                                                                Way(2750, 1480, E)],
             end=From("south main", 2950, 1330, "L"), kind="loop"))
    add(Line("stub a", From("range loop", 2380, 1480, "R"), [Way(2760, 1750, SE)], cross=[(2680, 1690, 90)], kind="spur"))
    add(Line("stub b", From("south main", 2950, 1500, "R", reverse=True), [Way(2560, 1775, SW)],
             cross=[(2680, 1690, 90)], kind="spur"))

    # VERSION 2: more ways (docs/dev/tryout-map.md "More ways")
    # the river siding: a dead end by the middle line, for parking and for a dead end to try
    net.beside("river siding", "pass line", (620, 1400), None, "R", kind="siding", length=260)
    # the lake link: the lakeside joined to the north line by the north bridge - a second way round the lake
    add(Line("lake link", From("lakeside", 760, 720, "L"), [Way(1000, 450, N)],
             end=From("north line", 1010, 175, "R", reverse=True), kind="link"))
    # the crossroads-range link: from the neutral factory's spur to the range, missing the south main
    add(Line("range link", From("crossroads spur", 1950, 1625, "R"), [Way(2150, 1800, E)],
             end=From("range loop", 2300, 1750, "L"), kind="link"))
    # the south climb: a second crossing of the ridge, over its south end, from the crossroads to the range
    add(Line("south climb", From("central line", 1620, 1300, "L"), [
        Way(1950, 1300, E),
        Way(2330, 1300, E, high=True)], end=From("range loop", 2730, 1480, "L"), kind="main"))
    # passing loops on the long single lines: the north line east of the bridge, the east side
    net.beside("north loop", "north line", (1980, 175), (1480, 175), "R")
    net.beside("east loop", "south main", (2950, 1120), (2950, 640), "R")
    # the second legs of the junctions (wyes, as the missions build them): a train enters the branch from
    # either way along its trunk
    add(Line("lakeside wye", From("west loop", 246, 1000, "R", reverse=True), [],
             end=From("lakeside", 520, 720, "R"), kind="link"))
    add(Line("entry wye", From("enemy entry", 2450, 10, "L"), [],
             end=From("north line", 2663, 175, "L", reverse=True), kind="link"))
    # one more crossover on the double track, east of the south bridge; a station loop on the central line
    add(Line("crossover mid", From("south main", 1620, 1925, "R"), [],
             end=From("south main 2", 1770, 1975, "L"), kind="link"))
    net.beside("central loop", "central line", (1620, 520), (1620, 950), "L")
    # more passing loops, and crossovers inside the loops (a train changes track halfway)
    net.beside("northwest loop", "north line", (900, 175), (420, 175), "R")
    net.beside("east loop 2", "south main", (2950, 1640), (2950, 1260), "R")
    add(Line("north crossover", From("north line", 1800, 175, "R"), [], end=From("north loop", 1640, 125, "L"), kind="link"))
    add(Line("northwest crossover", From("north line", 700, 175, "R"), [], end=From("northwest loop", 560, 125, "L"),
             kind="link"))
    # (no crossover into the east loop from the south: the enemy's repair point stands on that leg, its line clear)
    add(Line("east crossover b", From("east loop", 3021, 800, "L"), [], end=From("south main", 2950, 700, "R"), kind="link"))
    add(Line("east 2 crossover", From("south main", 2950, 1450, "R"), [], end=From("east loop 2", 3021, 1350, "L"),
             kind="link"))
    add(Line("west crossover", From("north line", 175, 1180, "L"), [], end=From("west loop", 246, 1280, "R"), kind="link"))
    add(Line("central crossover", From("central line", 1620, 650, "L"), [], end=From("central loop", 1691, 750, "R"),
             kind="link"))
    add(Line("crossover far", From("south main 2", 2250, 1975, "L"), [], end=From("south main", 2400, 1925, "R"),
             kind="link"))
    # three more wyes: into the range from the east, into the neutral factory's spur from the south, from the
    # pass down the east side
    add(Line("range wye", From("south main", 2416, 1925, "R", reverse=True), [], end=From("range loop", 2343, 1828, "R"),
             kind="link"))
    add(Line("crossroads wye", From("central line", 1620, 1732, "R", reverse=True), [],
             end=From("crossroads spur", 1780, 1625, "R"), kind="link"))
    add(Line("pass wye", From("pass line", 2580, 675, "R"), [], end=From("south main", 2950, 780, "R", reverse=True),
             kind="link"))
    return net


def on_bridge(line, k):
    """Whether rail k of a line stands on a bridge: it may (its segment crosses water or a valley) and the
    ground under its middle is water or lies well below the plain."""
    if not line.bridge[k]:
        return False
    (ax, ay), (bx, by) = px(line.points[k]), px(line.points[k + 1])
    mx, my = (ax + bx) / 2, (ay + by) / 2
    return wet(mx, my) is not None or ground_level(mx, my) < BASE - 12


# ------------------------------------------------------------------ the buildings ----
# Armies: 0 the player, 1 the enemy, 2 the neutrals, 3 the pirates. Where a building stands is given by the
# track it belongs to, so it moves with its line:
#   ("end", line)               at the line's dead end, 22 px inside, its door the way out (a factory)
#   ("on", line, x, y)          on the straight rail of the line nearest to (x, y), turned along it
#   ("off", line, x, y, d)      d px beside that rail (+ to the left of the line's way, - to its right)
#   ("cross", line1, line2)     over the crossing of two lines, 8 px south of it (the citadel)
#   ("at", x, y)                at that map point, on the ground (a tower set between tracks)
# Guns go into the sockets of their host (MAP_RULES.md 6): (VID, army) per socket.
PLAYER, ENEMY, NEUTRAL, PIRATES = 0, 1, 2, 3
CANNON, MISSILE, PIRATE_MISSILE, MG = 110, 115, 117, 148

# A station comes as the authors' set (l09; l02 beside a north-south track): (VID, dx, dy, dz over the ground,
# direction) around it, the station itself `lift` over the ground (on its platform); the flag is the station's army's.
STATION_SETS = {
    "platform": {"lift": 25, "parts": [(804, -1, 9, 0, 0), (818, -99, -6, 2, 16), (818, 96, -6, 2, 144),
                                       (773, -1, 2, 148, 32), (151, -95, 23, 7, 0), (151, 96, 24, 7, 0)]},
    "flag": {"lift": 0, "parts": [(770, 0, 3, 129, 32), (151, -48, 48, 0, 0), (151, 48, 48, 0, 0)]},
}

BUILDINGS = [
    # the player's base
    ("factory", 102, PLAYER, ("end", "factory spur"), {}),
    # (a factory or a repair point is placed as with the editor: at its line's dead end, or clicked at (x, y) - the rail
    # point of its leg it is to stand on; editor_building)
    ("repair point", 104, PLAYER, ("on", "repair loop", 905, 1825), {}),
    ("station", 170, PLAYER, ("off", "south main", 330, 1925, 45), {}),
    # the crossroads: to capture. The stations as the authors': across the track, 55-80 px from it and 100 px
    # and more from a switch, with their set (MAP_RULES.md 6e)
    ("factory", 102, NEUTRAL, ("end", "crossroads spur"), {}),
    # (its chimney beside the central line's rails, turned north its tower: the loop cannot go further out, the river is
    # west of it - a question for the maintainer, changes.md 664)
    ("repair point", 104, NEUTRAL, ("on", "crossroads loop", 1562, 1312), {}),
    ("station", 170, NEUTRAL, ("off", "central line", 1633, 825, -80), {"dir": 128, "set": "flag"}),
    # (west of the lake's southmost point: 93 px of shore behind it, its picture as little over the water as the
    # set allows - further west the stairs reach the line's curve)
    ("station", 170, NEUTRAL, ("off", "lakeside", 426, 725, 55), {"dir": 128, "set": "platform"}),
    # the neutrals' gates: on the ways into the crossroads, out of the pirates' reach (no two sides but the player's
    # in range of each other at the start: MAP_RULES.md 6e)
    ("fort", 162, NEUTRAL, ("on", "central line", 1633, 1625), {"guns": [(MISSILE, NEUTRAL), (MISSILE, NEUTRAL)]}),
    ("fort", 162, NEUTRAL, ("on", "pass line", 1775, 1125), {"guns": [(CANNON, NEUTRAL), (MISSILE, NEUTRAL)]}),
    ("mining plant", 165, NEUTRAL, ("on", "south climb", 1988, 1325), {"guns": [(CANNON, NEUTRAL)]}),
    # the enemy's base and the gate of the pass. Its repair point on the east loop's leg, turned so that its chimney
    # is on the free side and its picture clear of the east main: on the enemy loop the north line ran behind it
    # and the siding's turnout under it (the east loop's crossover to the main is not built, for its line)
    ("factory", 102, ENEMY, ("end", "enemy factory spur"), {}),
    ("repair point", 104, ENEMY, ("on", "east loop", 2982, 937), {"dir": 128}),
    ("fort", 162, ENEMY, ("on", "pass line", 2330, 680), {"guns": [(CANNON, ENEMY), (CANNON, ENEMY)]}),
    # the range: the pirates' citadel over the stubs' crossing, its watch towers round it (l04, l18)
    # (between the tracks round the citadel where neither their foot nor their picture is on a rail: the west one 30 px
    # east and 27 south of where it stood with its top over the range loop, the east one 40 px east, off stub b's rails)
    ("MG turret", MG, PIRATES, ("at", 2849, 1692), {"dir": 160}),
    ("MG turret", MG, PIRATES, ("at", 2657, 1582), {"dir": 64}),
    ("citadel", 149, PIRATES, ("cross", "stub a", "stub b"), {"guns": [(PIRATE_MISSILE, PIRATES)]}),
]

# the names of the places (the plan; the regions of the map)
PLACES = [
    ("HOME YARD", 560, 2230), ("WEST LINE", 330, 1180), ("LAKE", 600, 440), ("TURNING LOOP", 1010, 900),
    ("NORTH BRIDGE", 1250, 95), ("SOUTH BRIDGE", 1400, 2090), ("CROSSROADS", 1800, 1250), ("THE PASS", 2150, 760),
    ("RIDGE", 2330, 1060), ("ENEMY BASE", 2540, 420), ("RANGE", 2560, 1560), ("FLAT WAY ROUND", 2580, 2050),
    ("MIDDLE BRIDGE", 1440, 1040),
]

GAME_DIR = {E: 64, NE: 32, N: 0, NW: 224, WEST: 192, SW: 160, S: 128, SE: 96}   # a heading as the game's direction


def straight_rail(line, x, y):
    """The index of the straight rail of a line whose middle is nearest to (x, y)."""
    best = None
    for k in range(len(line.points) - 1):
        if line.heads[k + 1] != line.heads[k]:          # a curve (the heading changes along it)
            continue
        (ax, ay), (bx, by) = px(line.points[k]), px(line.points[k + 1])
        d = ((ax + bx) / 2 - x) ** 2 + ((ay + by) / 2 - y) ** 2
        if best is None or d < best[0]:
            best = (d, k)
    if best is None:
        raise SystemExit(f"{line.name}: no straight rail")
    return best[1]


def crossing(l1, l2):
    """Where two lines cross (the first pair of rails that do)."""
    for a, b in zip(l1.points, l1.points[1:]):
        (ax, ay), (bx, by) = px(a), px(b)
        for c, d in zip(l2.points, l2.points[1:]):
            (cx, cy), (dx, dy) = px(c), px(d)
            den = (bx - ax) * (dy - cy) - (by - ay) * (dx - cx)
            if abs(den) < 1e-9:
                continue
            t = ((cx - ax) * (dy - cy) - (cy - ay) * (dx - cx)) / den
            u = ((cx - ax) * (by - ay) - (cy - ay) * (bx - ax)) / den
            if 0 <= t <= 1 and 0 <= u <= 1:
                return ax + (bx - ax) * t, ay + (by - ay) * t
    raise SystemExit(f"{l1.name} and {l2.name} do not cross")


def place_buildings(net):
    """(label, vid, army, x, y, direction, extra) of every building of BUILDINGS."""
    out = []
    points = None
    for label, vid, army, where, extra in BUILDINGS:
        kind = where[0]
        if vid in (102, 104):
            # the factory and the repair point where the editor puts them, put at the line's dead end or at (x, y)
            points = points or RailPoints([r[:4] for r in rail_rows(net)])
            line = net.lines[where[1]]
            if vid == 102:
                cx, cy, wanted = *px(line.points[-1]), 0
            else:
                cx, cy = where[2], where[3]
                wanted = extra.get("dir", GAME_DIR[line.heads[straight_rail(line, cx, cy) + 1]])
            e = editor_building(points, vid, cx, cy, wanted)
            out.append((label, vid, army, e["x"], e["y"], e["dir"], dict(extra, editor=e)))
            continue
        if kind == "end":
            line = net.lines[where[1]]
            (ax, ay), (bx, by) = px(line.points[-2]), px(line.points[-1])
            ln = math.hypot(bx - ax, by - ay)
            x, y = bx - (bx - ax) / ln * 22, by - (by - ay) / ln * 22
            d = GAME_DIR[(line.heads[-1] + 4) % 8]
        elif kind in ("on", "off"):
            line = net.lines[where[1]]
            k = straight_rail(line, where[2], where[3])
            (ax, ay), (bx, by) = px(line.points[k]), px(line.points[k + 1])
            x, y = (ax + bx) / 2, (ay + by) / 2
            h = line.heads[k + 1]
            d = GAME_DIR[h]
            if kind == "off":
                ln = math.hypot(bx - ax, by - ay)
                lx, ly = (by - ay) / ln, -(bx - ax) / ln      # the left of the line's way
                x, y = x + lx * where[4], y + ly * where[4]
                d = GAME_DIR[h] if vid != 165 else (GAME_DIR[h] + (64 if where[4] < 0 else 192)) % 256
        elif kind == "cross":
            x, y = crossing(net.lines[where[1]], net.lines[where[2]])
            y += 8
            d = 0
        elif kind == "at":
            x, y, d = where[1], where[2], 0
        d = extra.get("dir", d)
        out.append((label, vid, army, round(x), round(y), d, extra))
    return out


# ------------------------------------------------------------------ the plan picture ----

LINE_COLOURS = {"main": (255, 255, 255), "link": (255, 255, 255), "loop": (235, 235, 235), "branch": (255, 225, 120),
                "spur": (255, 200, 140), "siding": (170, 200, 255), "one-way": (255, 140, 140)}
ARMY_COLOURS = {PLAYER: (90, 235, 90), ENEMY: (250, 70, 60), NEUTRAL: (235, 235, 235), PIRATES: (200, 120, 255)}
RAMP, BRIDGE = (255, 110, 255), (120, 210, 255)


def _font(size):
    from PIL import ImageFont
    try:
        return ImageFont.load_default(size=size)
    except TypeError:
        return ImageFont.load_default()


def draw_plan(net, path, scale=1 / 3):
    """The plan: the terrain shaded by height, the lines (by kind; ramps and bridges marked), the buildings
    by army, the names of the places and a legend."""
    from PIL import Image, ImageDraw
    w, h = int(W * scale), int(H * scale)
    pad, foot = 50, 120
    im = Image.new("RGB", (w + 2 * pad, h + pad + foot), (24, 24, 24))
    pix = im.load()
    for yy in range(h):
        for xx in range(w):
            x, y = (xx + 0.5) / scale, (yy + 0.5) / scale
            z = ground_level(x, y)
            kind = wet(x, y) if z < WATER_LEVEL else None
            if kind == "river":
                c = (70, 120, 170)
            elif kind == "lake":
                c = (35, 60, 110)
            else:
                t = max(0.0, min(1.0, (z - 40) / 110))
                # light from the north-west: the slope darkens or lightens the height's colour
                s = max(-1.0, min(1.0, (ground_level(x - 6, y - 6) - z) / 6))
                f = 1 - 0.25 * s
                c = tuple(int(min(255, v * f)) for v in (70 + 120 * t, 110 + 80 * t, 60 + 60 * t))
            pix[xx + pad, yy + pad] = c
    d = ImageDraw.Draw(im)
    d.rectangle([pad, pad, pad + w, pad + h], outline=(200, 200, 200))
    S = lambda x, y: (x * scale + pad, y * scale + pad)   # noqa: E731
    for name in net.order:
        line = net.lines[name]
        col = LINE_COLOURS.get(line.kind, (255, 255, 255))
        for k, (a, b) in enumerate(zip(line.points, line.points[1:])):
            c = RAMP if line.levels[k] != line.levels[k + 1] else BRIDGE if on_bridge(line, k) else col
            d.line([S(*px(a)), S(*px(b))], fill=c, width=3)
        for a, b in net.dead_ends(name):                # the buffer stops
            (ax, ay), (bx, by) = px(a), px(b)
            ln = math.hypot(bx - ax, by - ay)
            nx, ny = -(by - ay) / ln * 18, (bx - ax) / ln * 18
            d.line([S(bx - nx, by - ny), S(bx + nx, by + ny)], fill=(255, 220, 0), width=3)
    f_small, f_big = _font(13), _font(17)
    for label, vid, army, x, y, direction, extra in place_buildings(net):
        c = ARMY_COLOURS[army]
        cx, cy = S(x, y)
        r = 9
        if vid == 102:
            d.rectangle([cx - r, cy - r, cx + r, cy + r], fill=c, outline=(0, 0, 0))
            d.text((cx + 12, cy - 8), "F", fill=c, font=f_small)
        elif vid == 104:
            d.rectangle([cx - r, cy - 3, cx + r, cy + 3], fill=c)
            d.rectangle([cx - 3, cy - r, cx + 3, cy + r], fill=c)
            d.text((cx + 12, cy - 8), "R", fill=c, font=f_small)
        elif vid == 162:
            d.ellipse([cx - r, cy - r, cx + r, cy + r], outline=c, width=3)
            d.text((cx + 12, cy - 8), "fort", fill=c, font=f_small)
        elif vid == 165:
            d.polygon([(cx, cy - r), (cx + r, cy + r), (cx - r, cy + r)], fill=c, outline=(0, 0, 0))
            d.text((cx + 12, cy - 8), "mine", fill=c, font=f_small)
        elif vid == 149:
            d.polygon([(cx, cy - 12), (cx + 12, cy), (cx, cy + 12), (cx - 12, cy)], fill=c, outline=(0, 0, 0))
            d.text((cx + 14, cy - 8), "citadel", fill=c, font=f_small)
        elif vid == MG:
            d.ellipse([cx - 5, cy - 5, cx + 5, cy + 5], fill=c)
            d.text((cx + 8, cy - 8), "MG", fill=c, font=f_small)
        elif vid == 170:
            d.rectangle([cx - 10, cy - 4, cx + 10, cy + 4], fill=(40, 40, 40), outline=c, width=2)
            d.text((cx + 12, cy - 8), "station", fill=c, font=f_small)
    for name, x, y in PLACES:
        tx, ty = S(x, y)
        bb = d.textbbox((0, 0), name, font=f_big)
        tw, th = bb[2] - bb[0], bb[3] - bb[1]
        d.text((tx - tw / 2 + 1, ty - th / 2 + 1), name, fill=(0, 0, 0), font=f_big)
        d.text((tx - tw / 2, ty - th / 2), name, fill=(255, 255, 210), font=f_big)
    # one screen of 1920 x 1080 for scale, in the corner
    x0, y0 = pad + w - 1920 * scale - 8, pad + h - 1080 * scale - 8
    d.rectangle([x0, y0, x0 + 1920 * scale, y0 + 1080 * scale], outline=(205, 205, 205))
    d.text((x0 + 6, y0 + 1080 * scale - 20), "one screen at 1920 x 1080", fill=(225, 225, 225), font=f_small)
    # the legend
    ly = pad + h + 14
    items = [("main line", LINE_COLOURS["main"]), ("branch", LINE_COLOURS["branch"]), ("spur", LINE_COLOURS["spur"]),
             ("siding", LINE_COLOURS["siding"]), ("turning loop", LINE_COLOURS["one-way"]), ("ramp", RAMP),
             ("bridge", BRIDGE), ("buffer stop", (255, 220, 0))]
    lx = pad
    for name, c in items:
        d.line([(lx, ly + 8), (lx + 26, ly + 8)], fill=c, width=4)
        d.text((lx + 32, ly), name, fill=(230, 230, 230), font=f_small)
        lx += 40 + d.textbbox((0, 0), name, font=f_small)[2] + 18
    ly += 26
    lx = pad
    for name, c in [("player", ARMY_COLOURS[PLAYER]), ("enemy", ARMY_COLOURS[ENEMY]), ("neutral", ARMY_COLOURS[NEUTRAL]),
                    ("pirates", ARMY_COLOURS[PIRATES])]:
        d.rectangle([lx, ly + 2, lx + 14, ly + 16], fill=c)
        d.text((lx + 20, ly), name, fill=(230, 230, 230), font=f_small)
        lx += 110
    d.text((lx + 10, ly), "F factory   R repair point   fort (with its guns)   mine: mining plant   MG turret",
           fill=(230, 230, 230), font=f_small)
    ly += 26
    rails = sum(len(l.points) - 1 for l in net.lines.values())
    d.text((pad, ly), f"{NAME.upper()} - {W} x {H} px, {rails} rails, {len(net.lines)} lines. Drawn by tools/tryout_map.py plan.",
           fill=(200, 200, 200), font=f_small)
    im.save(path)
    return im.size


# ------------------------------------------------------------------ the rest of the map ----
# What stands beside the buildings: (VID, army, where, extra) - `where` as in BUILDINGS; extra "z" lifts it
# over the ground, "command" gives it one (a red post).
LAMP, STATION, BORDER_POST, BUFFER, POST, MINE, CRATE = 151, 170, 145, 150, 152, 86, 169
FURNITURE = [
    # lamps at the stations, the bases and the bridges' ends
    (LAMP, PLAYER, ("off", "south main", 270, 1925, 40)), (LAMP, PLAYER, ("off", "south main", 400, 1925, 40)),
    (LAMP, PLAYER, ("off", "factory spur", 640, 1650, -40)), (LAMP, PLAYER, ("off", "repair loop", 950, 1875, 40)),
    (LAMP, PLAYER, ("off", "yard 1", 1000, 2075, 40)),
    # (the stations' lamps come with their sets; a lamp south of a flat track stands 65 px off, or its picture
    # covers the rail - the authors' median 63)
    (LAMP, NEUTRAL, ("off", "crossroads spur", 2100, 1625, 40)),
    (LAMP, NEUTRAL, ("off", "north line", 1040, 175, -40)), (LAMP, NEUTRAL, ("off", "north line", 1440, 175, -40)),
    (LAMP, NEUTRAL, ("off", "south main", 1200, 1925, 40)), (LAMP, NEUTRAL, ("off", "south main 2", 1560, 1975, -65)),
    (LAMP, ENEMY, ("off", "enemy factory spur", 2780, 760, 65)), (LAMP, ENEMY, ("off", "east loop", 2982, 975, -40)),
    # the enemy's border: a post either side of each line into its corner (the trains that pass wake it), 66 px
    # off (the authors' median), its corkscrew on it
    # (the north line's and the pass line's on their north side only: south of them the ground climbs, and a post there,
    # 120 px high with its corkscrew, stood in front of the rails behind it - the enemy's siding, the pass line - and
    # covered them; the first of each pair is the wake post)
    (BORDER_POST, ENEMY, ("off", "north line", 2030, 175, -66)),
    (BORDER_POST, ENEMY, ("off", "pass line", 2470, 700, 66)),
    (BORDER_POST, ENEMY, ("off", "south main", 2950, 1180, 66)), (BORDER_POST, ENEMY, ("off", "south main", 2950, 1180, -66)),
    # the enemy's watch tower by the north line (destroyed, it wakes the enemy); a rail west of the siding's dead end
    (MG, ENEMY, ("off", "north line", 1775, 175, 70)),
    # mines at the far end of a stub of the range, money crates on the track here and there
    (MINE, PIRATES, ("on", "stub b", 2600, 1750)), (MINE, PIRATES, ("on", "stub a", 2740, 1740)),
    (CRATE, PIRATES, ("on", "lakeside", 640, 720)), (CRATE, PIRATES, ("on", "west loop", 284, 1150)),
    (CRATE, PIRATES, ("on", "crossroads spur", 1950, 1625)), (CRATE, PIRATES, ("on", "turning loop", 1100, 760)),
    # robots: the player's by the station, the enemy's by its factory
    (70, PLAYER, ("off", "south main", 330, 1925, 90)), (72, PLAYER, ("off", "south main", 370, 1925, 95)),
    (77, PLAYER, ("off", "south main", 300, 1925, 100)),
    # (the enemy's south of its siding: a robot strolls about (72 to a house), and by the factory one walked into
    # the pirates' reach in 30 s; here they are 1400 px from them)
    (70, ENEMY, ("off", "enemy siding", 2150, 275, 60)), (72, ENEMY, ("off", "enemy siding", 2210, 275, 90)),
]

# The trains on the map at the start: (army, line, x, y, way, cars from the first, order). `way` +1: the first car
# looks along the line's points, -1 against them. An order: (task, fields) as the runner's order_* (editor-mission.md
# "The trains' orders"): -2 drive to `to`, -3 patrol to `to`, -4 target the object `tvid` at `to`, -5 area (radius),
# -7 guard `to`; `wait`: the second it starts (SLEEP: when the enemy wakes).
SLEEP = 36000
TRAINS = [
    # the player's: in the yard and on the west line, no orders - the player's own to try
    (PLAYER, "yard 1", 900, 2075, -1, [5, 20, 20], None),
    (PLAYER, "yard 2", 900, 2125, -1, [10, 25, 25], None),
    (PLAYER, "yard 3", 900, 2175, -1, [5, 85, 45], None),
    (PLAYER, "river siding", 900, 1450, 1, [5, 20], None),
    # The others stand as the authors' waiting trains (MAP_RULES.md 6a): every car on straight rail,
    # 43 px and more from a switch (their median 117), 243 and more from a bridge, on a siding where there is one.
    # the neutrals': a patrol over the diamond, a guard of the north bridge's west way in (on the lake link, where
    # it stands: the north line by the bridge has a switch every 150 px), an area at the crossroads
    (NEUTRAL, "central line", 1633, 872, 1, [5, 20], (-3, {"to": (1620, 1500)})),
    # (a guard drives till its end is at its point: the point at its south end, so it stays on the straight)
    (NEUTRAL, "lake link", 994, 380, 1, [10, 20, 20], (-7, {"to": (994, 500)})),
    # (between two switches 142 px apart: 32 px from one, the authors' p10; clear of the money crate)
    (NEUTRAL, "crossroads spur", 1834, 1625, -1, [5, 25], (-5, {"radius": 400})),
    # the enemy's, asleep: a patrol of the north line, a guard of the pass, an attack on the player's factory
    # (deep in the siding; the patrol on the north line it patrols: the siding holds one of them)
    (ENEMY, "north line", 2136, 175, 1, [20, 5, 20], (-3, {"to": (1700, 175), "wait": SLEEP})),
    (ENEMY, "pass line", 2384, 675, -1, [10, 25, 20], (-7, {"to": (2380, 680), "wait": SLEEP})),
    (ENEMY, "enemy siding", 2098, 275, -1, [20, 10, 20, 20], (-4, {"target": "player factory", "wait": SLEEP})),
]

# The enemy's reinforcements: from past the north edge when it wakes, three waves 180 s apart, attacking.
ENEMY_ARRIVAL = {"cars": [20, 5, 20], "waves": 3, "every": 180}


def _sign(v):
    return (v > 0) - (v < 0)


def rail_shape(line, k):
    """(x, y, shape, first, second) of rail k of a line: of the sprites that join its two points, the one whose
    end at each point lies along the line's heading there (a curve between vertical and diagonal has two)."""
    A, B = px(line.points[k]), px(line.points[k + 1])
    ha, hb = DIRS[line.heads[k]], DIRS[line.heads[k + 1]]
    want_first = (-_sign(ha[0]), -_sign(ha[1]))
    want_second = (_sign(hb[0]), _sign(hb[1]))
    for c in mt.rail_candidates(A, B):
        if tuple(c[3]) == want_first and tuple(c[4]) == want_second:
            return c
    raise SystemExit(f"{line.name}: no rail joins {A} heading {line.heads[k]} and {B} heading {line.heads[k + 1]}")


def rail_rows(net):
    """The rail objects of the network, line by line: (x, y, z, direction, line, k, bridge) - a ramp is the
    shape's frame of group 1 (end 0 raised) or 2 (end 1), MAP_RULES.md 3."""
    out = []
    for name in net.order:
        line = net.lines[name]
        for k, (a, b) in enumerate(zip(line.points, line.points[1:])):
            x, y, shape, first, _second = rail_shape(line, k)
            la, lb = line.levels[k], line.levels[k + 1]
            z = RAIL_Z + 11 * min(la, lb)
            if la == lb:
                d = mt.RAIL_DIRECTION[shape]
            else:
                a_is_end0 = tuple(mt.RAIL_ENDS[shape][0]) == tuple(first)
                group = 1 if (la > lb) == a_is_end0 else 2
                d = int((shape + 12 * group) * 256 / 37)
            r = mt.rail_of(x, y, z, d)
            want = (RAIL_Z + 11 * la + 10, RAIL_Z + 11 * lb + 10)
            got = (r[3], r[4]) if a_is_end0_of(shape, first) else (r[4], r[3])
            if got != want:
                raise SystemExit(f"{name}: rail {k} at {x},{y} has its points at {got}, not {want}")
            out.append((x, y, z, d, name, k, on_bridge(line, k)))
    return out


def a_is_end0_of(shape, first):
    return tuple(mt.RAIL_ENDS[shape][0]) == tuple(first)


# ---- the ground (GRID) ----

GW, GH = W // 8, H // 8
CARVE_FLAT, CARVE_BLEND = 14, 46     # px from the track's line: at its level, then blending into the land


def track_samples(net):
    """(x, y, level of the ground there) every few px along every rail not on a bridge."""
    out = []
    for name in net.order:
        line = net.lines[name]
        for k, (a, b) in enumerate(zip(line.points, line.points[1:])):
            if on_bridge(line, k):
                continue
            (ax, ay), (bx, by) = px(a), px(b)
            za, zb = BASE + 11 * line.levels[k], BASE + 11 * line.levels[k + 1]
            n = 12
            for i in range(n + 1):
                t = i / n
                out.append((ax + (bx - ax) * t, ay + (by - ay) * t, za + (zb - za) * t))
    return out


def make_grid(net):
    """The GRID: the land of ground_level, the track's bed cut or built at the rails' level (flat 14 px either
    side, blending into the land over 46 px more - cuttings and embankments with slopes, not walls)."""
    cells = {}
    for x, y, z in track_samples(net):
        cells.setdefault((int(x // 32), int(y // 32)), []).append((x, y, z))
    reach = CARVE_FLAT + CARVE_BLEND
    grid = []
    for cy in range(GH):
        row = []
        for cx in range(GW):
            x, y = cx * 8 + 4, cy * 8 + 4
            nat = ground_level(x, y)
            best, bz = reach * reach, None
            for gx in range(int((x - reach) // 32), int((x + reach) // 32) + 1):
                for gy in range(int((y - reach) // 32), int((y + reach) // 32) + 1):
                    for sx, sy, sz in cells.get((gx, gy), ()):
                        d2 = (sx - x) ** 2 + (sy - y) ** 2
                        if d2 < best:
                            best, bz = d2, sz
            if bz is None:
                z = nat
            else:
                d = math.sqrt(best)
                t = _smooth((d - CARVE_FLAT) / CARVE_BLEND)
                z = bz + (nat - bz) * t
            row.append(int(round(z)))
        grid.append(row)
    return grid


def grid_at(grid, x, y):
    """The ground's height at a point, as the editor's Grid::at (between the cells' middles)."""
    fx, fy = x / 8 - 0.5, y / 8 - 0.5
    x0, y0 = math.floor(fx), math.floor(fy)
    tx, ty = fx - x0, fy - y0

    def cell(cx, cy):
        return grid[max(0, min(GH - 1, cy))][max(0, min(GW - 1, cx))]
    top = cell(x0, y0) + (cell(x0 + 1, y0) - cell(x0, y0)) * tx
    bottom = cell(x0, y0 + 1) + (cell(x0 + 1, y0 + 1) - cell(x0, y0 + 1)) * tx
    return top + (bottom - top) * ty


# ---- the picture ----

SUN = (-0.2756, 0.5513, 0.7875)      # editor_ground.cpp: the sun of the editor's light


def light_of(dx, dy):
    n = math.sqrt(dx * dx + dy * dy + 1)
    return 0.5 + 0.5 * max(0.0, (-dx * SUN[0] - dy * SUN[1] + SUN[2]) / n) / SUN[2]


def world_texture(net, grid, textures, buildings):
    """The colours of the land seen from straight above (RGB565, world coordinates), blended per place as the
    Paint tool's soft brush would leave them: grass varied by two slow noises (lush, light), dry grass up the
    knolls and the ridge, scree on its slopes and rock on its top, sand on the shores, the beds under the water,
    dry clay under the bases. The weights are worked out for each GRID cell and each pixel takes them from a
    cell near it, a few px off by a grain, so no edge is straight."""
    T = textures
    bases = [(x, y) for label, vid, army, x, y, d, extra in buildings if vid in (102, 104, 162, 165, 149)]
    layers = ("TexLushGrass", "TexLightGrass", "TexScrub", "TexScree", "TexRock", "TexSand", "TexLakeBed", "TexClay")
    weights = []
    for cy in range(GH):
        row = []
        for cx in range(GW):
            x, y = cx * 8 + 4, cy * 8 + 4
            z = grid[cy][cx]
            sx = (grid[cy][min(GW - 1, cx + 1)] - grid[cy][max(0, cx - 1)]) / 16
            sy = (grid[min(GH - 1, cy + 1)][cx] - grid[max(0, cy - 1)][cx]) / 16
            slope = math.hypot(sx, sy)
            n1 = math.sin(x * 0.0043 + 0.7) * math.cos(y * 0.0051 + 1.9) + 0.5 * math.sin((x - y) * 0.0097 + 2.3)
            n2 = math.cos(x * 0.0067 + 4.1) * math.sin(y * 0.0059 + 0.3) + 0.4 * math.cos((x + 2 * y) * 0.0081)
            w = [0.65 * _smooth((n1 + 0.1) / 0.9), 0.45 * _smooth((n2 - 0.2) / 0.8),
                 0.5 * _smooth((z - BASE - 8) / 34), 0.7 * _smooth((slope - 0.22) / 0.3) * _smooth((z - BASE - 12) / 18),
                 0.65 * _smooth((z - BASE - 58) / 22), 0.0, 0.0, 0.0]
            if z < WATER_LEVEL + 12:
                w[5] = 0.7 * _smooth((WATER_LEVEL + 12 - z) / 8)
            if z < WATER_LEVEL:
                w[6] = _smooth((WATER_LEVEL - z) / 6)
            near = min((math.hypot(x - bx, y - by) for bx, by in bases), default=999)
            if near < 110:
                w[7] = 0.45 * _smooth((110 - near) / 50)
            row.append([(T[k], v) for k, v in zip(layers, w) if v > 0.03])
        weights.append(row)
    base = T["TexGrass"]
    tex = array.array("H", bytes(2 * W * H))
    sample, blend, hsh = mt._sample, mt._blend, mt._hash
    for y in range(H):
        o = y * W
        for x in range(W):
            g = hsh(x, y)
            cx = min(GW - 1, max(0, (x + (g & 7) - 4) >> 3))
            cy = min(GH - 1, max(0, (y + ((g >> 3) & 7) - 4) >> 3))
            c = sample(base, x, y)
            for patch, v in weights[cy][cx]:
                c = blend(c, sample(patch, x, y), v)
            tex[o + x] = c
    return tex


def render_picture(grid, tex):
    """The ground's picture and its heights as the editor's relief draws them (editor-ground.md "The relief and
    the heights of objects"): a column at a time from the bottom of the map up, every row of the picture the
    first ground point that reaches it (y - z), its colour lit by the slope there, its height 1026 + 8 z."""
    pic = array.array("H", bytes(2 * W * H))
    depth = array.array("H", bytes(2 * W * H))
    # the light on a 4 px lattice
    LW, LH = W // 4 + 2, (H + 240) // 4 + 2
    light = []
    for j in range(LH):
        y = j * 4
        row = bytearray(LW)
        for i in range(LW):
            x = i * 4
            dx = (grid_at(grid, x + 4, y) - grid_at(grid, x - 4, y)) / 8
            dy = (grid_at(grid, x, y + 4) - grid_at(grid, x, y - 4)) / 8
            row[i] = max(0, min(255, int(light_of(dx, dy) * 128)))
        light.append(row)
    lut5 = [[min(31, (v * l) >> 7) for v in range(32)] for l in range(256)]
    lut6 = [[min(63, (v * l) >> 7) for v in range(64)] for l in range(256)]
    # each column as the editor's each_seen walks it (editor_ground.cpp): at x + 0.5, from the GRID's bottom edge up
    # through the cells' middles 8 px apart, the ground linear between them; a row is the first point that reaches it.
    # The rows no point reaches (under the bottom edge's ground) show the last row's point again - the editor leaves
    # them as they are (rows past the GRID).
    gh8 = GH * 8
    for x in range(W):
        fx = (x + 0.5) / 8 - 0.5
        x0 = math.floor(fx)
        tx = fx - x0
        c0, c1 = max(0, min(GW - 1, x0)), max(0, min(GW - 1, x0 + 1))
        col = [r[c0] + (r[c1] - r[c0]) * tx for r in grid]
        lcol = x // 4

        def zat(y):
            fy = y / 8 - 0.5
            y0 = math.floor(fy)
            ty = fy - y0
            a_ = col[max(0, min(GH - 1, y0))]
            b_ = col[max(0, min(GH - 1, y0 + 1))]
            return a_ + (b_ - a_) * ty

        def put(r, wy, wz):
            ty = int(wy)
            if ty >= H:
                ty = max(0, 2 * (H - 1) - ty)      # past the bottom edge: the texture mirrored
            ty = max(0, ty)
            t = tex[ty * W + x]
            lv = light[min(LH - 1, max(0, int(wy) >> 2))][lcol]
            i = r * W + x
            pic[i] = (lut5[lv][t >> 11] << 11) | (lut6[lv][(t >> 5) & 63] << 5) | lut5[lv][t & 31]
            depth[i] = max(0, min(65535, int(round(1026 + 8 * wz))))
        reached = 1 << 20
        ya = float(gh8)
        za = zat(ya)
        first_row = None
        for m in range(GH - 1, -2, -1):
            if ya <= 0:
                break
            yb = float(max(0, 8 * m + 4))
            zb = zat(yb)
            sa, sb = ya - za, yb - zb
            if sb < sa:
                first = min(reached - 1, math.ceil(sa) - 1)
                last = math.ceil(sb)
                for r in range(first, last - 1, -1):
                    y = ya - (sa - r) * (ya - yb) / (sa - sb)
                    z = za + (zb - za) * (ya - y) / (ya - yb)
                    reached = r
                    if 0 <= r < H:
                        if first_row is None:
                            first_row = (r, y, z)
                        put(r, y, z)
            ya, za = yb, zb
        if first_row is not None:
            r0, y0_, z0_ = first_row
            for r in range(r0 + 1, H):
                put(r, y0_ + (r - r0), z0_)
    return pic, depth


# ---- the objects ----

REFERENCE_MAPS = ["l04", "l09", "l10", "l11", "l15", "l18", "l02", "l05", "l14", "l16", "l17", "l19", "l20", "l01", "l03",
                  "l06", "l07", "l08", "l12", "l13"]


def reference_rows(game, needed):
    """{VID: an object of it} to copy the state of a unit from: POLIGON's own (the tests' map rigtest), then the missions'."""
    rows = {}
    here = os.path.dirname(os.path.abspath(__file__))
    for r in mt.load_map(os.path.join(here, "test_maps", "rigtest"))["objects"]:
        rows.setdefault(int(r["nvid"]), r)
    info = mt.object_info(os.path.join(game, "objects.res"))
    for name in REFERENCE_MAPS:
        if all(n in rows for n in needed):
            break
        path = os.path.join(game, "maps", name, name + ".map")
        if os.path.exists(path):
            for r in mt.read_map(open(path, "rb").read(), info).get("objects", []):
                rows.setdefault(int(r["nvid"]), r)
    return rows


class Objects:
    """The map's objects as they are written: ids in order, the state of each unit copied from a reference."""

    def __init__(self, model, refs, info):
        self.rows = model["objects"]
        self.refs, self.info = refs, info
        self.next = max(int(r["id"]) for r in self.rows) + 1

    def add(self, nvid, x, y, z, direction=0, army=0, command="", behave=None, items=None, data=None):
        ref = self.refs.get(nvid)
        if ref is None and self.info.get(nvid, ("", ""))[1] in mt.UNIT_CLASSES:
            raise SystemExit(f"no object {nvid} to copy the state from")
        row = {"id": str(self.next), "nvid": str(nvid), "name": self.info.get(nvid, ("", ""))[0],
               "x": f"{x:g}", "y": f"{y:g}", "z": f"{z:g}", "direction": str(direction % 256), "army": str(army),
               "commands": command,
               "behave": behave if behave is not None else (ref["behave"] if ref else ""),
               "items": items if items is not None else (ref["items"] if ref else ""),
               "data": data if data is not None else (ref["data"] if ref else "")}
        self.rows.append(row)
        self.next += 1
        return row


FORT_SOCKETS = {0: [(-47, 0), (47, 0)], 32: [(-32, -24), (33, 23)], 64: [(0, -33), (0, 34)],
                96: [(-33, 23), (33, -24)]}
MINING_SOCKETS = [(-46, 1), (-33, -23), (1, -31), (34, -22), (47, 2), (34, 23), (-1, 31), (-33, 24)]
PLAYER_ITEMS = "5 10 20 25 80 85 45 30 35 82 97 90 75 62"


def where_of(net, grid, where):
    """(x, y, z, direction, line, k) of a place given as in BUILDINGS (z: the ground there)."""
    kind = where[0]
    if kind == "end":
        line = net.lines[where[1]]
        (ax, ay), (bx, by) = px(line.points[-2]), px(line.points[-1])
        ln = math.hypot(bx - ax, by - ay)
        return (bx - (bx - ax) / ln * 22, by - (by - ay) / ln * 22, BASE + 11 * line.levels[-1],
                GAME_DIR[(line.heads[-1] + 4) % 8], line, len(line.points) - 2)
    if kind == "cross":
        x, y = crossing(net.lines[where[1]], net.lines[where[2]])
        return x, y + 8, BASE, 0, None, None
    if kind == "at":
        return where[1], where[2], grid_at(grid, where[1], where[2]), 0, None, None
    line = net.lines[where[1]]
    k = straight_rail(line, where[2], where[3])
    (ax, ay), (bx, by) = px(line.points[k]), px(line.points[k + 1])
    x, y = (ax + bx) / 2, (ay + by) / 2
    h = line.heads[k + 1]
    z = BASE + 11 * line.levels[k]
    if kind == "off":
        ln = math.hypot(bx - ax, by - ay)
        x, y = x + (by - ay) / ln * where[4], y - (bx - ax) / ln * where[4]
        z = grid_at(grid, x, y)
    return x, y, z, GAME_DIR[h], line, k


screen_dir = mt.screen_dir   # the game's direction of a way on the map (map_tool, shared with `place`)


# ---- the factory and the repair point as the editor places them ----
# The editor's own placing (src/LocoFix/editor_edit.cpp snap_factory, snap_repair, building_line, walk, line_posts,
# BUILDING_UNDER_POINTS; the maintainer, 2026-12-24: "as the editor does it, with the track visibly running into them
# and through them"), on the engine's rail points: a factory at the dead end's point nearest to where it is put, 22 px
# from it the way out and turned that way; a repair point on the straight point (two links opposite) nearest, turned
# along its track the way nearest to the one asked for; both 18 under their rail point, so the rails are seen through
# the floor (the missions' stand 13-21 under, the editor's placing of 2026-12-09). Its push line: a factory's from its
# dead end 140 px out along the track, a repair point's 120 px each way from its point, flag 1, the ends on rail points;
# their posts as the editor's line_posts puts them. Proved against the editor itself in the test rig (changes.md 664).
FACTORY_INSIDE, FACTORY_LINE, REPAIR_LINE_HALF, BUILDING_UNDER_POINTS, POST_SIDE = 22, 140, 120, 18, 24


def _lround(v):
    return int(math.floor(abs(v) + 0.5)) * (1 if v >= 0 else -1)


def editor_direction(dx, dy):
    """editor_edit.cpp direction_of: the way of a vector in the 8 of a semaphore (0 north, 64 east)."""
    return (_lround(math.atan2(dx, -dy) * 128 / math.pi / 32) * 32) % 256


def _round32(d):
    return ((d + 16) & 255) // 32 * 32


def _gap(a, b):
    return min((a - b) & 255, (b - a) & 255)


class RailPoints:
    """The engine's rail points of rails (x, y, z, direction) and their links: each rail's two points a quarter of
    its size in from its ends (whole px, map_tool._engine_point; at the heights rail_of gives), one point for those
    within 2 px at one height, a rail's two points linked, and a rail end's point linked to the point of another rail
    within 2 px of its look-out (RailMap_FindDot)."""

    def __init__(self, rails):
        self.links, self.points = {}, []
        ends = []
        for x, y, z, d in rails:
            _x, _y, shape, z0, z1 = mt.rail_of(x, y, z, d)
            a, b = mt.RAIL_ENDS[shape]
            pa = self._add(mt._engine_point((x, y), a, 0.25) + (z0,))
            pb = self._add(mt._engine_point((x, y), b, 0.25) + (z1,))
            self._link(pa, pb)
            ends += [(pa, mt._engine_point((x, y), a, 0.75) + (z0,)), (pb, mt._engine_point((x, y), b, 0.75) + (z1,))]
        for p, look in ends:
            q = self._find(look)
            if q is not None and q != p:
                self._link(p, q)

    def _find(self, p):
        for q in self.points:
            if q[2] == p[2] and abs(q[0] - p[0]) < 2 and abs(q[1] - p[1]) < 2:
                return q
        return None

    def _add(self, p):
        q = self._find(p)
        if q is None:
            self.points.append(p)
            self.links[p] = []
            q = p
        return q

    def _link(self, p, q):
        if q not in self.links[p]:
            self.links[p].append(q)
            self.links[q].append(p)

    @staticmethod
    def unit(p, q):
        vx, vy = q[0] - p[0], q[1] - p[1]
        ln = math.hypot(vx, vy)
        return (vx / ln, vy / ln) if ln else (0.0, 0.0)

    def straight(self, p):
        ls = self.links[p]
        if len(ls) != 2:
            return False
        (ax, ay), (bx, by) = self.unit(p, ls[0]), self.unit(p, ls[1])
        return ax * bx + ay * by < -0.95

    def nearest(self, x, y, reach, test):
        best, bd = None, reach
        for p in self.points:
            if test(p):
                d = math.hypot(p[0] - x, p[1] - y)
                if d < bd:
                    best, bd = p, d
        return best

    def walk(self, p, vx, vy, length):
        """editor_edit.cpp walk: along the track the way (vx, vy) goes until `length` px (screen) or the track's end;
        the points passed, p first."""
        done, path = 0.0, [p]
        while done < length:
            best, bd = None, 0.5
            for q in self.links[p]:
                lx, ly = self.unit(p, q)
                if lx * vx + ly * vy > bd:
                    best, bd = q, lx * vx + ly * vy
            if best is None:
                break
            vx, vy = self.unit(p, best)
            done += math.hypot(best[0] - p[0], (best[1] - best[2]) - (p[1] - p[2]))
            p = best
            path.append(p)
        return path


def editor_line_posts(path, links, width, height):
    """editor_edit.cpp line_posts: (x, y, direction, red) of the posts of a line whose rail points are `path`
    (`links`: RailPoints.links)."""
    (bx, by, _bz), (b1x, b1y, _b1z) = path[0], path[1]
    (ex, ey, _ez), (e1x, e1y, _e1z) = path[-1], path[-2]
    ax, ay = ex, ey
    if ex < 40 or ey < 40 or ex > width - 40 or ey > height - 40:
        ln = math.hypot(ex - e1x, ey - e1y)
        ax, ay = ax + (ex - e1x) / ln * 33, ay + (ey - e1y) / ln * 33
    out = []

    def post(x, y, mx, my, red):
        ln = math.hypot(mx, my)
        out.append((x - my / ln * POST_SIDE, y + mx / ln * POST_SIDE, editor_direction(-mx, -my), red))
    post(ax, ay, e1x - ex, e1y - ey, True)
    if bx < 0 or by < 0 or bx >= width or by >= height:
        post(ax, ay, ex - e1x, ey - e1y, False)
    elif len(links[path[0]]) > 1:
        post(bx, by, b1x - bx, b1y - by, False)
    return out


def editor_building(points, vid, x, y, wanted):
    """Where the editor puts a factory (102) or a repair point (104) placed at the map point (x, y) - `wanted` the
    direction asked for (R / E) - and its push line and posts: {x, y, z, dir, line: (bx, by, ex, ey) on the screen,
    posts: [(x, y, direction, red)]}."""
    if vid == 102:
        end = points.nearest(x, y, 150, lambda p: len(points.links[p]) == 1)
        if end is None:
            raise SystemExit(f"a factory at {x},{y}: no dead end within 150 px")
        vx, vy = points.unit(end, points.links[end][0])
        bx, by = end[0] + vx * FACTORY_INSIDE, end[1] + vy * FACTORY_INSIDE
        d = _round32(editor_direction(vx, vy))
        z = end[2] - BUILDING_UNDER_POINTS
        a = d * 2 * math.pi / 256
        fx, fy = math.sin(a), -math.cos(a)
        path = points.walk(end, fx, fy, FACTORY_LINE)
    else:
        mid = points.nearest(x, y, 100, points.straight)
        if mid is None:
            raise SystemExit(f"a repair point at {x},{y}: no straight rail point within 100 px")
        da, db = (_round32(editor_direction(*points.unit(mid, q))) for q in points.links[mid])
        ga, gb = _gap(da, wanted), _gap(db, wanted)
        d = da if ga < gb else db if gb < ga else min(da, db)
        bx, by, z = mid[0], mid[1], mid[2] - BUILDING_UNDER_POINTS
        a = d * 2 * math.pi / 256
        fx, fy = math.sin(a), -math.cos(a)
        back = points.walk(mid, -fx, -fy, REPAIR_LINE_HALF)
        path = back[::-1] + points.walk(mid, fx, fy, REPAIR_LINE_HALF)[1:]
    (p, q) = path[0], path[-1]
    return {"x": float(bx), "y": float(by), "z": z, "dir": d, "path": path,
            "line": (p[0], p[1] - p[2], q[0], q[1] - q[2]), "posts": editor_line_posts(path, points.links, W, H)}


# ---- trains ----


def line_points(rails_of_line):
    """The engine's points along a line, in its order: each rail's point at the end it starts from, then at the
    end it goes to (whole px, the rail's z + 10)."""
    out = []
    for x, y, shape, first, second, z0, z1 in rails_of_line:
        a = mt._engine_point((x, y), first, 0.25) + (z0,)
        b = mt._engine_point((x, y), second, 0.25) + (z1,)
        if not out or out[-1] != a:
            out.append(a)
        out.append(b)
    return out


def place_train(objects, pts, start, way, cars, army):
    """Cars on a line's engine points `pts` (in the line's order): the first car's front at the point nearest to
    `start`, the train behind it against `way` (map_tool train_cars: the code `place` puts a car on the rails with).
    Each car's data: its front and rear ends and the ids of the cars in front and behind (map_tool car_data).
    Returns the rows, the first car first."""
    rows, ends = [], []
    for vid, (x, y, z, d, f, r) in zip(cars, mt.train_cars(pts, len(cars), way=way, start=start)):
        rows.append(objects.add(vid, x, y, z, d, army))
        ends.append((f, r))
    for n, row in enumerate(rows):
        ahead = int(rows[n - 1]["id"]) if n else 0
        behind = int(rows[n + 1]["id"]) if n + 1 < len(rows) else 0
        row["data"] = mt.car_data(*ends[n], ahead, behind)
    return rows


# ---- the script ----

def c_array(values):
    return "{" + ",".join(str(v) for v in list(values) + [0]) + "}"


def set_array(script, name, values):
    old = f"int {name}[]={{0}};"
    if old not in script:
        raise SystemExit(f"the template has no {old}")
    return script.replace(old, f"int {name}[]={c_array(values)};")


def set_define(script, name, value):
    import re
    new, n = re.subn(rf"^#define {name} .*$", f"#define {name} {value}", script, count=1, flags=re.M)
    if not n:
        raise SystemExit(f"the template has no #define {name}")
    return new


OWN_CODE = r"""
// ---- the try-out map: its own code (tools/tryout_map.py; docs/dev/tryout-map.md) ----
// The enemy sleeps until a train of the player passes one of its border posts or the player destroys its
// watch tower: then the orders of its trains start and its reinforcements come (their times, far off until then,
// are brought to now). WAKE_AT_START 1 wakes it at once; TRYOUT_LOSE 1 lets the map be lost (everything
// lost and no factory), off by default; TRYOUT_DRIVE_TEST drives a train of the player over every line
// (see TryoutDriveTact) and logs "DRIVE" lines.
#define WAKE_AT_START 0
#define TRYOUT_LOSE 0
int tryout_awake=0;
int tryout_last=-1;
int tryout_tower=0;
int tryout_post_x[]=@POST_X@;
int tryout_post_y[]=@POST_Y@;
// TryoutWake(t): the sleeping orders of the enemy and arrivals (a time of @SLEEP@ s or more) start now - the
// runner starts an order once t >= order_wait and an arrival once t >= arrival_first.
TryoutWake(int t)
{
  int i;
  tryout_awake=1;
  for( i=0; i<ORDERS; i++ )
    if( order_wait[i]>=@SLEEP@ )
      order_wait[i]=0;
  for( i=0; i<ARRIVALS; i++ )
    if( arrival_first[i]>=@SLEEP@ )
      arrival_first[i]=0;
  Log("TRYOUT the enemy wakes at "+itoa(t)+" s");
}
TryoutTact()
{
  int t,i,u;
  t=GetTime()/1000;
  if( t==tryout_last || tryout_awake )
    return 0;
  tryout_last=t;
  if( WAKE_AT_START )
  {
    Log("TRYOUT WAKE_AT_START");
    TryoutWake(t);
    return 0;
  }
  // the tower is looked for again each second (the number of a destroyed unit is not asked about)
  u=FindNearestSprite(GETSPRITE_VID+@TOWER_VID@,@TOWER_X@,@TOWER_Y@,30);
  if( u )
    tryout_tower=1;
  else if( tryout_tower )
  {
    Log("TRYOUT its watch tower is destroyed");
    TryoutWake(t);
    return 0;
  }
  for( i=0; i<@POSTS@; i++ )
  {
    u=FindNearestSprite(GETSPRITE_CLASS+B_ENGINE+GETSPRITE_ARMY0,tryout_post_x[i],tryout_post_y[i],@POST_RADIUS@);
    if( u )
    {
      Log("TRYOUT a train of the player at the border post "+itoa(tryout_post_x[i])+","+itoa(tryout_post_y[i]));
      TryoutWake(t);
      return 0;
    }
  }
}
#ifdef TRYOUT_DRIVE_TEST
// The scripted drive: the first train of the player in the yard is sent to each point in turn (ACT_MOVE) and logs
// where it is every 5 s; a point not reached in 150 s is logged and left. The guns that would stop it - the
// enemy at the pass and the tower of the citadel - are taken away first, and the enemy does not wake.
int drive_x[]=@DRIVE_X@;
int drive_y[]=@DRIVE_Y@;
// the part driven: points drive_from to drive_to - 1 (a run of the rig takes half: drive_from 0 or @HALF@)
int drive_from=0;
int drive_to=@DRIVES@;
int drive_i=-1,drive_since=0,drive_unit=0,drive_seen=0,drive_still=0;
TryoutDriveTact()
{
  int t,u,d;
  t=GetTime()/1000;
  if( t==drive_seen )
    return 0;
  drive_seen=t;
  if( drive_i<0 )
  {
    // one a second: the guns that would shoot it (not those of the neutrals), the trains of the other armies
    for( u=FirstUnit(U_UNIT); u; u=NextUnit() )
      if( ((GetUnitVid(u)==110 || GetUnitVid(u)==115 || GetUnitVid(u)==117) && Action(u,act_getarmy,0,0)!=2)
          || (GetVid(GetUnitVid(u),VID_CLASS)==B_ENGINE && Action(u,act_getarmy,0,0)!=0) )
      {
        Log("DRIVE takes away VID "+itoa(GetUnitVid(u))+" at "+itoa(GetX(u))+","+itoa(GetY(u)));
        Destroy(u);
        return 0;
      }
    drive_unit=FindNearestSprite(GETSPRITE_VID+@DRIVE_VID@,@DRIVE_FROM_X@,@DRIVE_FROM_Y@,30);
    drive_i=drive_from;
    drive_since=t;
    if( !drive_unit )
    {
      Log("DRIVE no train of the player found at @DRIVE_FROM_X@,@DRIVE_FROM_Y@");
      drive_i=drive_to;
      return 0;
    }
    Action(drive_unit,ACT_MOVE,drive_x[drive_i],drive_y[drive_i]);
    Log("DRIVE start "+itoa(drive_unit)+" at "+itoa(GetX(drive_unit))+","+itoa(GetY(drive_unit)));
    return 0;
  }
  if( drive_i>=drive_to || !drive_unit )
    return 0;
  if( t%5==0 )
    Log("DRIVE at "+itoa(t)+" s point "+itoa(drive_i+1)+" train at "+itoa(GetX(drive_unit))+","+itoa(GetY(drive_unit))+" speed "+itoa(Action(drive_unit,ACT_GET_SPEED)));
  // reached: the head within 90 px, or the train stopped by itself within 160 px for 5 s (ACT_MOVE stops a
  // train with its middle at the point, the head a car or two short of it)
  d=SizeTo(drive_unit,drive_x[drive_i],drive_y[drive_i]);
  if( Action(drive_unit,ACT_GET_SPEED)==0 && d<160 )
    drive_still++;
  else
    drive_still=0;
  if( d<90 || drive_still>=5 || t-drive_since>150 )
  {
    drive_still=0;
    if( d<160 && (d<90 || t-drive_since<=150) )
      Log("DRIVE reached "+itoa(drive_i+1)+" "+itoa(drive_x[drive_i])+","+itoa(drive_y[drive_i])+" at "+itoa(t)+" s");
    else
      Log("DRIVE missed "+itoa(drive_i+1)+" "+itoa(drive_x[drive_i])+","+itoa(drive_y[drive_i])+" at "+itoa(t)+" s, the train at "+itoa(GetX(drive_unit))+","+itoa(GetY(drive_unit)));
    drive_i++;
    drive_since=t;
    if( drive_i<drive_to )
      Action(drive_unit,ACT_MOVE,drive_x[drive_i],drive_y[drive_i]);
    else
      Log("DRIVE done at "+itoa(t)+" s");
  }
}
#endif
"""


# ---- the texts (each pack's code page, capitals, 44 characters a line at most) ----

# English in the map's folder; the other packs in lang/<code>/game/briefings/<NAME>/ (the language's files are found
# by the map's path, maps\<NAME>\..., so they sit under the folder's name, not the title's)
CODEPAGES = {"en": "cp1252", "pl": "cp1250", "cs": "cp1250", "hu": "cp1250", "de": "cp1252", "ru": "cp1251"}

TEXTS = {
    "en": {
        "objectives.txt": "TRY OUT TRAINS, ORDERS AND THE EDITOR\r\n",
        "win.txt": "THE ENEMY'S FACTORY IS DOWN. YOU WIN!\r\n",
        "loose.txt": "EVERYTHING IS LOST.\r\n",
        "brief.txt": ("A MAP TO TRY THINGS ON: A RING OF TRACK\r\nROUND THE VALLEY, THREE CROSSINGS OF THE\r\n"
                      "RIVER, A PASS OVER THE RIDGE AND A FLAT\r\nWAY ROUND IT, A TURNING LOOP BY THE LAKE,\r\n"
                      "A YARD, A RANGE OF TARGETS AND A NEUTRAL\r\nFACTORY TO CAPTURE AT THE CROSSROADS.\r\n\r\n"
                      "THE ENEMY IN THE NORTH-EAST SLEEPS UNTIL\r\nA TRAIN OF OURS PASSES ITS BORDER POSTS\r\n"
                      "OR ITS WATCH TOWER FALLS.\r\n\r\n- DESTROY THE ENEMY FACTORY TO WIN\r\n"),
    },
    "pl": {
        "objectives.txt": "WYPRÓBUJ POCIĄGI, ROZKAZY I EDYTOR\r\n",
        "win.txt": "FABRYKA WROGA ZNISZCZONA. PRÓBA WYGRANA.\r\n",
        "loose.txt": "WSZYSTKO STRACONE.\r\n",
        "brief.txt": ("MAPA DO PRÓB: PIERŚCIEŃ TORÓW DOOKOŁA\r\nDOLINY, TRZY PRZEPRAWY PRZEZ RZEKĘ,\r\n"
                      "PRZEŁĘCZ PRZEZ GRZBIET I PŁASKI OBJAZD,\r\nPĘTLA ZWROTNA NAD JEZIOREM, TORY\r\n"
                      "POSTOJOWE, STRZELNICA I NEUTRALNA\r\nFABRYKA DO PRZEJĘCIA NA SKRZYŻOWANIU.\r\n\r\n"
                      "WRÓG NA PÓŁNOCNYM WSCHODZIE ŚPI, DOPÓKI\r\nNASZ POCIĄG NIE MINIE JEGO SŁUPKÓW\r\n"
                      "GRANICZNYCH ALBO NIE PADNIE JEGO WIEŻA.\r\n\r\n- ZNISZCZ FABRYKĘ WROGA, BY WYGRAĆ\r\n"),
    },
    "cs": {
        "objectives.txt": "VYZKOUŠEJ VLAKY, ROZKAZY A EDITOR\r\n",
        "win.txt": "NEPŘÁTELSKÁ TOVÁRNA PADLA. ZKOUŠKA VYHRÁNA.\r\n",
        "loose.txt": "VŠECHNO JE ZTRACENO.\r\n",
        "brief.txt": ("MAPA NA ZKOUŠENÍ: OKRUH TRATÍ KOLEM\r\nÚDOLÍ, TŘI PŘECHODY PŘES ŘEKU, PRŮSMYK\r\n"
                      "PŘES HŘEBEN A ROVNÁ CESTA KOLEM NĚJ,\r\nOTOČNÁ SMYČKA U JEZERA, ODSTAVNÉ KOLEJE,\r\n"
                      "STŘELNICE A NEUTRÁLNÍ TOVÁRNA K DOBYTÍ\r\nNA KŘIŽOVATCE.\r\n\r\n"
                      "NEPŘÍTEL NA SEVEROVÝCHODĚ SPÍ, DOKUD\r\nNÁŠ VLAK NEPROJEDE KOLEM JEHO HRANIČNÍCH\r\n"
                      "SLOUPKŮ NEBO NEPADNE JEHO STRÁŽNÍ VĚŽ.\r\n\r\n- ZNIČTE NEPŘÁTELSKOU TOVÁRNU A VYHRAJETE\r\n"),
    },
    "de": {
        "objectives.txt": "PROBIERE ZÜGE, BEFEHLE UND DEN EDITOR AUS\r\n",
        "win.txt": "DIE FEINDFABRIK IST ZERSTÖRT. GEWONNEN!\r\n",
        "loose.txt": "ALLES IST VERLOREN.\r\n",
        "brief.txt": ("EINE KARTE ZUM AUSPROBIEREN: EIN RING\r\nAUS GLEISEN UM DAS TAL, DREI WEGE ÜBER\r\n"
                      "DEN FLUSS, EIN PASS ÜBER DEN KAMM UND EIN\r\nFLACHER WEG DRUMHERUM, EINE WENDESCHLEIFE\r\n"
                      "AM SEE, ABSTELLGLEISE, EIN SCHIESSPLATZ\r\nUND EINE NEUTRALE FABRIK ZUM EROBERN AN\r\n"
                      "DER KREUZUNG.\r\n\r\n"
                      "DER FEIND IM NORDOSTEN SCHLÄFT, BIS EIN\r\nZUG VON UNS SEINE GRENZPFÄHLE PASSIERT\r\n"
                      "ODER SEIN WACHTURM FÄLLT.\r\n\r\n- ZERSTÖRE DIE FEINDLICHE FABRIK\r\n"),
    },
    "hu": {
        "objectives.txt": "PRÓBÁLD KI A VONATOKAT ÉS A SZERKESZTŐT\r\n",
        "win.txt": "AZ ELLENSÉG GYÁRA ELESETT. NYERTÉL!\r\n",
        "loose.txt": "MINDEN ELVESZETT.\r\n",
        "brief.txt": ("PRÓBAPÁLYA: KÖRVASÚT A VÖLGY KÖRÜL,\r\nHÁROM ÁTKELŐ A FOLYÓN, HÁGÓ A GERINCEN\r\n"
                      "ÁT ÉS SÍK KERÜLŐÚT, FORDULÓHUROK A TÓNÁL,\r\nTÁROLÓVÁGÁNYOK, LŐTÉR ÉS EGY SEMLEGES\r\n"
                      "GYÁR A KERESZTEZŐDÉSNÉL, AMIT ELFOGLALHATSZ.\r\n\r\n"
                      "AZ ÉSZAKKELETI ELLENSÉG ALSZIK, AMÍG EGY\r\nVONATUNK EL NEM HALAD A HATÁRKÖVEI MELLETT\r\n"
                      "VAGY LE NEM DŐL AZ ŐRTORNYA.\r\n\r\n- A GYŐZELEMHEZ PUSZTÍTSD EL A GYÁRUKAT\r\n"),
    },
    "ru": {
        "objectives.txt": "ИСПЫТАЙ ПОЕЗДА, ПРИКАЗЫ И РЕДАКТОР\r\n",
        "win.txt": "ЗАВОД ВРАГА УНИЧТОЖЕН. ПОБЕДА!\r\n",
        "loose.txt": "ВСЕ ПОТЕРЯНО.\r\n",
        "brief.txt": ("КАРТА ДЛЯ ИСПЫТАНИЙ: КОЛЬЦО ПУТЕЙ ВОКРУГ\r\nДОЛИНЫ, ТРИ ПЕРЕПРАВЫ ЧЕРЕЗ РЕКУ, ПЕРЕВАЛ\r\n"
                      "ЧЕРЕЗ ХРЕБЕТ И РОВНЫЙ ОБЪЕЗД, ПЕТЛЯ\r\nДЛЯ РАЗВОРОТА У ОЗЕРА, ОТСТОЙНЫЕ ПУТИ,\r\n"
                      "СТРЕЛЬБИЩЕ И НЕЙТРАЛЬНЫЙ ЗАВОД НА\r\nПЕРЕКРЕСТКЕ, КОТОРЫЙ МОЖНО ЗАХВАТИТЬ.\r\n\r\n"
                      "ВРАГ НА СЕВЕРО-ВОСТОКЕ СПИТ, ПОКА НАШ\r\nПОЕЗД НЕ МИНУЕТ ЕГО ПОГРАНИЧНЫЕ СТОЛБЫ\r\n"
                      "ИЛИ НЕ ПАДЕТ ЕГО СТОРОЖЕВАЯ БАШНЯ.\r\n\r\n- ДЛЯ ПОБЕДЫ УНИЧТОЖЬТЕ ЗАВОД ВРАГА\r\n"),
    },
}


def write_texts(folder, repo):
    for code, texts in TEXTS.items():
        target = folder if code == "en" else os.path.join(repo, "lang", code, "game", "briefings", NAME)
        os.makedirs(target, exist_ok=True)
        for file, text in texts.items():
            for line in text.split("\r\n"):
                if len(line) > 44:
                    raise SystemExit(f"{code} {file}: a line of {len(line)} characters: {line}")
            with open(os.path.join(target, file), "w", encoding=CODEPAGES[code], newline="") as f:
                f.write(text)
    with open(os.path.join(folder, "brief.lst"), "w", encoding="cp1252", newline="") as f:
        f.write(f"maps\\{NAME}\\brief.txt")


# ---- build ----

def build(game, out):
    repo = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
    net = layout()
    buildings = place_buildings(net)
    objects_res = os.path.join(game, "objects.res")
    info = mt.object_info(objects_res)
    vids = mt.vid_info(objects_res)
    template = os.path.join(game, "maps", "template", "template.map")
    if os.path.exists(out):
        raise SystemExit(f"{out} is there already - give a new folder")
    print("the map ...")
    mt.new_map(template, out, objects_res, vid=f"maps\\{NAME}\\{NAME}.vid", script=True, size=(W, H))
    model = mt.load_map(out)
    print("the ground ...")
    grid = make_grid(net)
    # the buildings' footprints flat at their level
    for label, vid, army, x, y, d, extra in buildings:
        v = vids.get(vid)
        if v and info.get(vid, ("", ""))[1] in mt.BUILDING_CLASSES and vid not in (162, 149):
            model["grid"] = grid
            # (the factory and the repair point as the editor's placing flattens: at the cell under the middle)
            level = grid[int(y) // 8][int(x) // 8] if vid in (102, 104) else int(round(grid_at(grid, x, y)))
            mt._flatten_footprint(model, x, y, float(v["sizeX"]), float(v["sizeY"]), level)
    model["grid"] = grid

    needed = {610, 776, 204, 199, 504, 510, 751, 102, 104, 162, 165, 149, 117, 146, 142, CANNON, MISSILE, MG, LAMP,
              STATION, BORDER_POST, BUFFER, POST, MINE, CRATE, 70, 72, 77, 5, 10, 20, 25, 45, 85, 804, 818, 773, 770}
    refs = reference_rows(game, needed)
    objects = Objects(model, refs, info)

    print("the track ...")
    rails = rail_rows(net)
    for x, y, z, d, name, k, bridge in rails:
        objects.add(610, x, y, z, d, 0, behave="", items="", data="")
    # the bridges: under each span of track over the water or a valley a chain of the arched bridge as the editor's
    # Bridges tool lays it (src/LocoFix/editor_bridges.cpp, editor_edit.cpp "the Bridges tool"), AT THE TRACK pressed
    # on the span's rails and dragged along them: each piece BRIDGE_STEP after the one before on the rails' own line,
    # its deck at the rails' level (81 under the rail, as on the missions), the chain centred on the span from the
    # whole pixel the press is at. The missions' chains of 776 are so, 62-64 px apart; until 2026-12-24 the pieces
    # were 71 apart (a gap at every joint) and a line laid westward got two pieces at every rail's joint
    spans = []
    for x, y, z, d, name, k, bridge in sorted(rails, key=lambda r: (r[4], r[1], r[0])):
        if bridge:
            if d != 6:
                raise SystemExit(f"a bridge rail of {name} at {x},{y} is not across: the table lays only the look across")
            if spans and spans[-1][0] == name and spans[-1][2] == y and abs(spans[-1][4] - (x - 35.5)) < 1:
                spans[-1][4] = x + 35.5
            else:
                spans.append([name, z, y, x - 35.5, x + 35.5])
    for name, z, y, x0, x1 in spans:
        n = max(1, round((x1 - x0) / BRIDGE_STEP))
        x = round(x0 + (x1 - x0 - n * BRIDGE_STEP) / 2)
        for i in range(n + 1):
            objects.add(776, x + BRIDGE_STEP * i, y, z - 81, 0, 0)

    print("the water ...")
    for j in range(H // 128):
        for i in range(W // 128):
            cx, cy = 64 + 128 * i, 64 + 128 * j
            kinds = set()
            for yy in range(cy - 64, cy + 64, 8):
                for xx in range(cx - 64, cx + 64, 8):
                    if grid_at(grid, xx + 4, yy + 4) < WATER_LEVEL + 1:
                        kinds.add(wet(xx + 4, yy + 4) or ("lake" if lake_distance(xx, yy) < river_distance(xx, yy) else "river"))
            if kinds:
                objects.add(199 if kinds == {"lake"} else 204, cx, cy, WATER_LEVEL, 0, 0)
    for y in range(40, H, 52):
        for x in range(40, W, 52):
            jx, jy = x + (y * 7 % 23) - 11, y + (x * 5 % 19) - 9
            if grid_at(grid, jx, jy) < WATER_LEVEL - 6:
                objects.add(504, jx, jy, WATER_LEVEL + 1, 0, 0)
    objects.add(510, 1300, 900, WATER_LEVEL + 1, 0, 0)
    objects.add(510, LAKE[0], LAKE[1], WATER_LEVEL + 1, 0, 0)

    print("the buildings ...")
    lines = []
    placed = {}
    for (label, vid, army, _x, _y, d, extra), (_l, _v, _a, where, _e) in zip(buildings, BUILDINGS):
        x, y, z, _d, line, k = where_of(net, grid, where)
        items = PLAYER_ITEMS if vid == 102 else None
        if vid in (102, 104):
            e = extra["editor"]
            x, y, z = e["x"], e["y"], e["z"]
        if vid in (102, 104, 162, 165):
            row = objects.add(vid, x, y, z, d, army, items=items)
        elif vid == 149:
            z = BASE
            row = objects.add(vid, x, y, z, 0, army)
            for gvid, garmy in extra.get("guns", []):
                objects.add(gvid, x, y, z + 112, 0, garmy)
            for dx, dy, dd in ((-34, 23, 128), (36, 25, 0), (-34, -27, 0), (36, -25, 128)):
                objects.add(146, x + dx, y + dy, z - 33, dd, army)
            for dx, dy, dz in ((0, -49, 77), (2, 57, 76), (-73, 3, 78), (77, 5, 77)):
                objects.add(142, x + dx, y + dy, z + dz, 0, army)
        elif vid == STATION and "set" in extra:
            s = STATION_SETS[extra["set"]]
            for pvid, dx, dy, dz, pd in s["parts"]:
                objects.add(pvid, x + dx, y + dy, grid_at(grid, x + dx, y + dy) + dz, pd, army if pvid in (770, 773) else 0)
            row = objects.add(vid, x, y, z + s["lift"], d, army)
        else:
            row = objects.add(vid, x, y, z, d, army)
        placed[f"{['player', 'enemy', 'neutral', 'pirate'][army]} {label}"] = (vid, x, y, z)
        guns = extra.get("guns", [])
        if vid == 162:
            sockets = FORT_SOCKETS[d % 128]
            for (gvid, garmy), (sx, sy) in zip(guns, sockets):
                objects.add(gvid, x + sx, y + sy, z + 93, d, garmy)
        if vid == 165:
            sx, sy = MINING_SOCKETS[(d // 32) % 8]
            for gvid, garmy in guns:
                objects.add(gvid, x + sx, y + sy, z + 94, d, garmy)
        # the lines of the factory and the repair point, and their posts: the editor's (editor_building)
        if vid in (102, 104):
            bx, by, ex, ey = e["line"]
            lines.append((bx, by, ex, ey, 1, round(x), round(y)))
            for px_, py_, pd, red in e["posts"]:
                objects.add(POST, px_, py_, RAIL_Z + 4, pd, PLAYER, command="10,0,0,0" if red else "")
    # the entries: from past the edge onto the map, pushing in, a pair of posts where they come in
    for name, inside in (("south main", (60, 1925)), ("enemy entry", (2485, 60))):
        line = net.lines[name]
        (ax, ay), (bx, by) = px(line.points[0]), px(line.points[1])
        ux, uy = (bx - ax) / math.hypot(bx - ax, by - ay), (by - ay) / math.hypot(bx - ax, by - ay)
        ix, iy = inside
        if ux:
            iy = ay
        else:
            ix = ax
        lines.append((round(ax + ux * 18), round(ay + uy * 18 - RAIL_Z - 10), round(ix), round(iy - RAIL_Z - 10), 1, 0, 0))
        # green for the trains coming in (moving +u: on their right, facing back at them), red for those going out
        objects.add(POST, ix - uy * 24, iy + ux * 24, BASE, screen_dir(-ux, -uy), PLAYER)
        objects.add(POST, ix + uy * 24, iy - ux * 24, BASE, screen_dir(ux, uy), PLAYER, command="10,0,0,0")

    print("the rest ...")
    # buffer stops at the dead ends (not where a factory stands)
    factory_ends = {net.lines[w[1]].points[-1] for _l, v, _a, w, _e in BUILDINGS if v == 102}
    for name in net.order:
        for a, b in net.dead_ends(name):
            if b in factory_ends:
                continue
            (ax, ay), (bx, by) = px(a), px(b)
            ln = math.hypot(bx - ax, by - ay)
            ux, uy = (bx - ax) / ln, (by - ay) / ln
            # the rail's point lies a quarter of the rail inside its end; the stop 5 px past it
            x, y = bx - ux * (ln / 4 - 5), by - uy * (ln / 4 - 5)
            d = 128 if abs(uy) < 0.01 else 0 if abs(ux) < 0.01 else (64 if ux * uy < 0 else 192)
            objects.add(BUFFER, x, y, RAIL_Z + 11 * net.lines[name].levels[-1 if b == net.lines[name].points[-1] else 0], d, 0)
    for vid, army, where in FURNITURE:
        x, y, z, d, line, k = where_of(net, grid, where)
        if vid == CRATE:
            z = RAIL_Z + 11 * line.levels[k] + 15
        elif vid == MINE:
            z = RAIL_Z + 11 * line.levels[k] + 10
        objects.add(vid, x, y, z, d if vid in (LAMP, BORDER_POST, POST) else 0, army)
        if vid == BORDER_POST:
            objects.add(142, x + 1, y + 1, z + 58, 0, army)     # its corkscrew (the authors' every time)
    # the regions: one marker for each place
    for name, x, y in PLACES:
        objects.add(751, x, y, int(round(grid_at(grid, x, y))), 0, 0)

    print("the trains ...")
    by_line = {}
    for x, y, z, d, name, k, bridge in rails:
        line = net.lines[name]
        _x, _y, shape, first, second = rail_shape(line, k)
        r = mt.rail_of(x, y, z, d)
        z0, z1 = (r[3], r[4]) if a_is_end0_of(shape, first) else (r[4], r[3])
        by_line.setdefault(name, []).append((x, y, shape, first, second, z0, z1))
    orders = []
    for army, name, sx, sy, way, cars, order in TRAINS:
        rows = place_train(objects, line_points(by_line[name]), (sx, sy), way, cars, army)
        if order:
            head = rows[0]
            task, f = order
            o = {"vid": int(head["nvid"]), "x": round(float(head["x"])), "y": round(float(head["y"])), "task": task,
                 "wait": f.get("wait", 0), "radius": f.get("radius", 0)}
            if "to" in f:
                o["to"] = (round(f["to"][0]), round(f["to"][1] - (RAIL_Z + 10)), RAIL_Z + 10)
            if "target" in f:
                tvid, tx, ty, tz = placed[f["target"]]
                o["tvid"], o["to"] = tvid, (round(tx), round(ty - tz), round(tz))
            orders.append(o)
    mt.save_map(model, out)

    print("the picture ...")
    textures = mt.editor_textures(game)
    tex = world_texture(net, grid, textures, buildings)
    pic, depth = render_picture(grid, tex)
    bed_rails = [(x, y, z, d) for x, y, z, d, name, k, bridge in rails if not bridge]
    mt.paint_bed(pic, W, H, bed_rails, mt.bed_patch(game, 612))
    vid = os.path.join(out, "vid")
    meta = mt.new_ground(vid, W, H)
    meta["frameSpeed"] = 72          # lit by the editor's sun (editor_ground.cpp GROUND_SPEED_LIT)
    mt.save_json(os.path.join(vid, "vid.json"), meta)
    mt.rgb565_image(pic.tobytes(), W, H).save(os.path.join(vid, "ground.png"))
    from PIL import Image
    Image.frombytes("I;16", (W, H), depth.tobytes()).save(os.path.join(vid, "height.png"))

    print("the script ...")
    path = os.path.join(out, NAME + ".lgc")
    script = open(path, encoding="latin-1").read()
    # the title is not the folder's name (the editor writes the same on every save: custom_maps.cpp name_title)
    script = script.replace(f"// title: {NAME.upper()}\n", f"// title: {TITLE}\n", 1)
    script = script.replace(f'#define BRIEF_HEADER "{NAME.upper()}"', f'#define BRIEF_HEADER "{TITLE}"', 1)
    script = set_define(script, "MONEY", 20000)
    script = set_define(script, "FIRSTATTACKTIME", SLEEP)
    script = set_define(script, "ORDERS", len(orders))
    for key, field in (("vid", "vid"), ("x", "x"), ("y", "y"), ("task", "task")):
        script = set_array(script, f"order_{key}", [o[field] for o in orders])
    script = set_array(script, "order_to_x", [o.get("to", (0, 0, 0))[0] for o in orders])
    script = set_array(script, "order_to_y", [o.get("to", (0, 0, 0))[1] for o in orders])
    script = set_array(script, "order_to_z", [o.get("to", (0, 0, 0))[2] for o in orders])
    script = set_array(script, "order_tvid", [o.get("tvid", 0) for o in orders])
    script = set_array(script, "order_wait", [o["wait"] for o in orders])
    script = set_array(script, "order_radius", [o["radius"] for o in orders])
    for key in ("type", "from_x", "from_y", "from_z", "target", "chase", "home_x", "home_y", "unit", "state", "army"):
        script = set_array(script, f"order_{key}", [0] * len(orders))
    # the enemy's reinforcements from the north edge, asleep
    entry = net.lines["enemy entry"]
    ex, ey = px(entry.points[0])
    script = set_define(script, "ARRIVALS", 1)
    script = script.replace("#define ARRIVALS 1", "#define ARRIVALS 1\nint this_train40[]=" + c_array(ENEMY_ARRIVAL["cars"]) + ";")
    for key, value in (("army", ENEMY), ("type", 40), ("x", round(ex)), ("y", round(-60 - RAIL_Z - 10)),
                       ("z", RAIL_Z + 10), ("first", SLEEP), ("every", ENEMY_ARRIVAL["every"]),
                       ("times", ENEMY_ARRIVAL["waves"]), ("task", "ATA_FIGHT"), ("msg", 1)):
        script = set_array(script, f"arrival_{key}", [value])
    for key in ("if", "if_n", "or", "to_x", "to_y", "to_z", "to2_x", "to2_y", "raid", "done", "last", "unit", "part",
                "car", "head", "at_x", "at_y", "since", "in_x", "in_y", "out_x", "out_y", "rev"):
        script = set_array(script, f"arrival_{key}", [0])
    # the push lines
    block = f"#define PUSH_LINES {len(lines)}\n"
    for key, n in (("bx", 0), ("by", 1), ("ex", 2), ("ey", 3), ("of_x", 5), ("of_y", 6)):
        block += f"int push_{key}[]={c_array([l[n] for l in lines])};\n"
    script = script.replace("int order_vid[]=", block + "int order_vid[]=", 1)
    calls = "".join(f"    SetPushLine({a}, {b}, {c}, {d}, {f});\n" for a, b, c, d, f, _ox, _oy in lines)
    script = script.replace("    // </editor main>", calls + "    // </editor main>", 1)
    # the map's own code: the enemy wakes, the drive test, no loss unless switched on
    # the wake posts: the first border post of each line
    wake = {}
    for vid, army, w in FURNITURE:
        if vid == BORDER_POST and w[1] not in wake:
            wake[w[1]] = where_of(net, grid, w)[:2]
    posts = list(wake.values())
    tower = next(w for vid, army, w in FURNITURE if vid == MG and army == ENEMY)
    tx, ty = where_of(net, grid, tower)[:2]
    drive = drive_route(net)
    first_train = next(t for t in TRAINS if t[0] == PLAYER)
    head = place_train_head(objects, first_train)
    own = (OWN_CODE.replace("@POST_X@", c_array([round(p[0]) for p in posts]))
           .replace("@POST_Y@", c_array([round(p[1]) for p in posts])).replace("@POSTS@", str(len(posts)))
           .replace("@POST_RADIUS@", "150").replace("@SLEEP@", str(SLEEP)).replace("@TOWER_VID@", str(MG))
           .replace("@TOWER_X@", str(round(tx))).replace("@TOWER_Y@", str(round(ty)))
           .replace("@DRIVE_X@", c_array([p[0] for p in drive])).replace("@DRIVE_Y@", c_array([p[1] for p in drive]))
           .replace("@DRIVES@", str(len(drive))).replace("@HALF@", str(len(drive) // 2)).replace("@DRIVE_VID@", str(head[0]))
           .replace("@DRIVE_FROM_X@", str(head[1])).replace("@DRIVE_FROM_Y@", str(head[2])))
    script = script.replace("int script_status=0;", own + "\nint script_status=0;", 1)
    script = script.replace("      ArrivalsTact();\n      // </editor tact>",
                            "      ArrivalsTact();\n      // </editor tact>\n#ifdef TRYOUT_DRIVE_TEST\n      TryoutDriveTact();\n"
                            "#else\n      TryoutTact();\n#endif", 1)
    script = script.replace("else if( map_player && IsNoDepo() && !ArrivalsLeft(0) )",
                            "else if( TRYOUT_LOSE && map_player && IsNoDepo() && !ArrivalsLeft(0) )", 1)
    if "TryoutTact();" not in script or "TRYOUT_LOSE && map_player" not in script:
        raise SystemExit("the template's main() is not as expected")
    with open(path, "w", encoding="latin-1", newline="\n") as f:
        f.write(script)
    write_texts(out, repo)
    rails_n = len(rails)
    print(f"{out}: {len(model['objects'])} objects, {rails_n} rails, {len(lines)} push lines, {len(orders)} orders")
    if os.path.normcase(os.path.abspath(out)) == os.path.normcase(os.path.join(repo, *MAP_DIR.split("/"))):
        with open(os.path.join(repo, *MANIFEST.split("/")), "w", encoding="utf-8", newline="\n") as f:
            f.write(manifest_text(repo))
        print(f"{MANIFEST} written: commit it with the map's files")
    return 0


# ---- what the repository keeps of it ----

# The map's files are kept in the repository as the generator made them, its ground picture and heights too: build.py,
# release.py and CI pack them as they are (the generator needs the game's objects.res and template, which CI has not,
# and its floating point is not promised the same bytes on every machine). MANIFEST lists every file it made with its
# SHA-256, and the generator's own; `verify` (tools/test_tryout_map.py in CI) fails when a kept file is not the one the
# generator made, or the generator changed since - then run `build` again into MAP_DIR and commit what it writes.
MAP_DIR = "game/maps.new/" + NAME
MANIFEST = "tools/tryout_map.sha256"


def sha256_of(path, text=False):
    import hashlib
    data = open(path, "rb").read()
    if text:
        data = data.replace(b"\r\n", b"\n")   # a checkout's line ends (the generator's own source)
    return hashlib.sha256(data).hexdigest()


def made_files(repo):
    """The files of the repository the generator makes: the map's folder and its texts in the packs (paths with /)."""
    out = []
    for top in [MAP_DIR] + [f"lang/{code}/game/briefings/{NAME}" for code in TEXTS if code != "en"]:
        for dirpath, _dirs, files in os.walk(os.path.join(repo, *top.split("/"))):
            for name in files:
                out.append(os.path.relpath(os.path.join(dirpath, name), repo).replace("\\", "/"))
    return sorted(out)


def manifest_text(repo):
    lines = [f"{sha256_of(os.path.join(repo, 'tools', 'tryout_map.py'), text=True)}  tools/tryout_map.py (the generator)"]
    lines += [f"{sha256_of(os.path.join(repo, *p.split('/')))}  {p}" for p in made_files(repo)]
    return "# SHA-256 of the files tools/tryout_map.py build made (written by it; tools/test_tryout_map.py checks them)\n" + \
        "\n".join(lines) + "\n"


def verify(game=None, scratch=None):
    """The kept files against MANIFEST; with `game`, the generator run again into `scratch` and its files compared."""
    repo = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
    bad = []
    want = {}
    for line in open(os.path.join(repo, *MANIFEST.split("/")), encoding="utf-8"):
        if line.strip() and not line.startswith("#"):
            digest, path = line.rstrip("\n").split("  ", 1)
            want[path] = digest
    generator = want.pop("tools/tryout_map.py (the generator)", None)
    if generator != sha256_of(os.path.join(repo, "tools", "tryout_map.py"), text=True):
        bad.append("tools/tryout_map.py changed since the map was made: run `tryout_map.py build` into "
                   f"{MAP_DIR} again and commit it")
    have = made_files(repo)
    for p in sorted(set(want) | set(have)):
        if p not in have:
            bad.append(f"{p}: missing (the generator made it)")
        elif p not in want:
            bad.append(f"{p}: not made by the generator")
        elif sha256_of(os.path.join(repo, *p.split("/"))) != want[p]:
            bad.append(f"{p}: not the generator's bytes")
    print(f"{MANIFEST}: {len(want)} files, {len(want) - len([b for b in bad if not b.startswith('tools/')])} as made")
    if game:
        import filecmp
        import shutil
        out = os.path.join(scratch, NAME)
        if os.path.exists(out):
            shutil.rmtree(out)
        build_into = os.path.abspath(out)
        # the packs' texts go to the repository's lang/ as always - the same bytes (TEXTS), compared by the manifest
        if build(game, build_into):
            bad.append("the generator failed")
        else:
            for p in want:
                if p.startswith(MAP_DIR + "/"):
                    made = os.path.join(build_into, *p[len(MAP_DIR) + 1:].split("/"))
                    if not os.path.exists(made) or not filecmp.cmp(made, os.path.join(repo, *p.split("/")), shallow=False):
                        bad.append(f"{p}: the generator now makes other bytes")
            shutil.rmtree(build_into)
    for b in bad:
        print("  " + b)
    return 1 if bad else 0


def place_train_head(objects, train):
    """(VID, x, y) of the first car of a train of TRAINS as the map has it."""
    army, name, sx, sy, way, cars, order = train
    best = None
    for r in objects.rows:
        if int(r["nvid"]) == cars[0] and int(r["army"]) == army:
            d = (float(r["x"]) - sx) ** 2 + (float(r["y"]) - sy) ** 2
            if best is None or d < best[0]:
                best = (d, r)
    r = best[1]
    return int(r["nvid"]), round(float(r["x"])), round(float(r["y"]))


def drive_route(net):
    """The points of the scripted drive (world coordinates): the middle of every line (a spur's first third), in a
    round from the yard by the nearest next, and back to the yard. That the lines can be driven both ways is
    `check`'s question; the drive shows the trains do it."""
    pts = []
    for name in net.order:
        # not the entry from the north, the yard's sidings (trains stand there) and the factories' spurs (their
        # lines let no train in)
        if name == "enemy entry" or name.startswith("yard") or "factory spur" in name or name == "crossroads spur":
            continue
        if net.lines[name].kind == "siding":
            continue                                # parking: trains stand there
        if net.lines[name].kind == "link" and name not in ("lake link", "range link"):
            continue                                # the crossovers and wyes: a few rails, driven on the way
        line = net.lines[name]
        k = len(line.points) // 2
        if line.end is None and not isinstance(line.start, Way):
            k = max(1, len(line.points) // 3)       # a spur: well short of its end (the mines, the factory)
        x, y = px(line.points[k])
        pts.append((round(x), round(y)))
    route, here = [], (900, 2075)
    left = pts[:]
    while left:
        p = min(left, key=lambda q: (q[0] - here[0]) ** 2 + (q[1] - here[1]) ** 2)
        left.remove(p)
        route.append(p)
        here = p
    return route + [(900, 2075)]


# ---- check ----

def check(folder):
    """The joints (map_tool.py check-track) and the reachability: from the yard every rail end of every line is
    reached by a train both ways, walking the links the engine makes."""
    model = mt.load_map(folder)
    objs = mt.rail_objects(model)
    problems = mt.network_report(objs)
    bad = [p for p in problems if p[0] not in ("deadend",)]
    print(f"check-track: {len(problems)} places listed, {len(bad)} other than the ends of track")
    for p in bad[:30]:
        print("  ", p)
    net, nodes = mt.rail_network(objs)
    dots = net.dots
    # the push lines of the script, in screen coordinates: the links on each one way only
    import re
    script = open(os.path.join(folder, os.path.basename(os.path.normpath(folder)) + ".lgc"), encoding="latin-1").read()
    pushes = [tuple(int(v) for v in m) for m in re.findall(r"SetPushLine\((-?\d+), (-?\d+), (-?\d+), (-?\d+), \d\)", script)]

    def nearest_dot(sx, sy):
        return min((n for n in range(len(dots)) if dots[n][3]), key=lambda n: (dots[n][0] - sx) ** 2 + (dots[n][1] - dots[n][2] - sy) ** 2)

    def turn_ok(f, d, e):
        a = next(dr for dot, dr in dots[f][3] if dot == d)
        b = next(dr for dot, dr in dots[d][3] if dot == e)
        return min((a - b) & 0xff, (b - a) & 0xff) < 0x20
    forbidden, made = set(), []
    for bx, by, ex, ey in pushes:
        b, e = nearest_dot(bx, by), nearest_dot(ex, ey)
        prev, todo = {b: None}, [b]
        while todo and e not in prev:
            n = todo.pop(0)
            for m, _dr in dots[n][3]:
                if m not in prev:
                    prev[m] = n
                    todo.append(m)
        if e not in prev:
            print(f"  push line {bx},{by} -> {ex},{ey}: its points are not joined")
            bad.append(("push", (bx, by)))
            continue
        n = e
        while prev[n] is not None:
            forbidden.add((n, prev[n]))          # against the line
            made.append((prev[n], n))            # a train made on it (a factory's, an arrival) goes along it
            n = prev[n]
    # from the yard, both ways, and from where trains are made: (from, to) states; on along links turning less
    # than 0x20, or turned round
    yard = nearest_dot(900, 2075 - (RAIL_Z + 10))
    start = [(yard, m) for m, _dr in dots[yard][3]] + made
    for n0, n1 in nodes:                         # and from a dead end behind a line: the factory's door
        for a, b in ((n0, n1), (n1, n0)):
            if len(dots[a][3]) == 1 and (b, a) in forbidden:
                start.append((a, b))
    start = list(dict.fromkeys(start))
    seen, todo = set(start), list(start)
    while todo:
        f, d = todo.pop()
        nxt = [(d, e) for e, _dr in dots[d][3] if e != f and (d, e) not in forbidden and turn_ok(f, d, e)]
        if (d, f) not in forbidden:
            nxt.append((d, f))                    # a train may stop and go back
        for s in nxt:
            if s not in seen:
                seen.add(s)
                todo.append(s)
    both = one = none = 0
    for n0, n1 in nodes:
        a, b = (n0, n1) in seen, (n1, n0) in seen
        if a and b:
            both += 1
        elif a or b:
            one += 1
        else:
            none += 1
            if none <= 10:
                print(f"  not reached: the rail at {dots[n0][:3]} - {dots[n1][:3]}")
    print(f"reachability from the yard: {both} rails both ways, {one} one way (push lines), {none} not at all")
    return 0 if not bad and not none else 1


def main(argv):
    if len(argv) >= 2 and argv[0] == "plan":
        net = layout()
        print(draw_plan(net, argv[1]), sum(len(l.points) - 1 for l in net.lines.values()), "rails")
        return 0
    if len(argv) >= 3 and argv[0] == "build":
        return build(argv[1], argv[2])
    if len(argv) >= 2 and argv[0] == "check":
        return check(argv[1])
    if argv and argv[0] == "verify":   # verify [<game> <scratch folder>]
        return verify(*argv[1:3]) if len(argv) >= 3 else verify()
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
