r"""The waters' model of a map (src/LocoFix/water_layers.h) read from its .map file: the same layers, generators and
regions as the editor builds from the held level, the same text as its test step writes to LocoFix.log - to compare the
two, and to look at the waters of many maps at once. The table of kinds is read from water_layers.h itself (KINDS).

    python tools\water_layers.py dump <map or folder>...      the model of each map, as the log's dump
    python tools\water_layers.py table <map or folder>...     a line a map and its layers, and what is odd
    python tools\water_layers.py compare <LocoFix.log> <tag> <map>
                                                             the log's dump of that tag (test step W<tag>) against this one,
                                                             of the map as the editor holds it once loaded (as_loaded)
"""
import argparse
import math
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import map_tool  # noqa: E402

HEADER = os.path.join(REPO, "src", "LocoFix", "water_layers.h")


def read_kinds(path=HEADER):
    """KINDS of water_layers.h: [{nvid, key, english, bed, effect, effect_spacing, second, second_spacing, splash, below}]."""
    text = open(path, encoding="utf-8").read()
    body = text[text.index("KINDS[] = {"):]
    body = body[:body.index("};")]
    rows = re.findall(r'\{(\d+), "(\w+)", "([^"]+)", (\d+), (\d+), (\d+), (\d+), (\d+), (\d+), (\d+)\}', body)
    if not rows:
        raise SystemExit(f"{path}: no KINDS rows")
    names = ["nvid", "key", "english", "bed", "effect", "effect_spacing", "second", "second_spacing", "splash", "below"]
    return [dict(zip(names, [int(r[0]), r[1], r[2]] + [int(v) for v in r[3:]])) for r in rows]


KINDS = read_kinds()
VID_REGION_WATER, VID_REGION, VID_REGION_RAIN = 750, 751, 752
REGION_WHOLE_MAP = 8
SPLASH_REACH = 25.0
OWN_REGION_LEVELS = 2.0
ACT_LAYER, MAGIC = 174, 0x72746157
TILE = 128.0
TOUCH = TILE + 1.0 / 32
PAST_SIDE, PAST_BOTTOM = 512.0, 512.0 + 51 * 8 + 400
SPLASH_OF = {338: 1, 528: 2}


def level_of(z):
    return int(math.floor(z + 0.5))


def kind_index(nvid):
    for k, kind in enumerate(KINDS):
        if kind["nvid"] == nvid:
            return k
    return -1


def is_effect(nvid):
    return any(nvid == k["effect"] or (k["second"] and nvid == k["second"]) for k in KINDS)


def is_region_vid(nvid):
    return VID_REGION_WATER <= nvid <= VID_REGION_RAIN


class Obj:
    def __init__(self, handle=0, nvid=0, x=0.0, y=0.0, z=0.0, mark=0):
        self.handle, self.nvid, self.x, self.y, self.z, self.mark = handle, nvid, x, y, z, mark
        self.uplink = 0   # a part of a link chain the engine makes (never in a .map): left out, as water_layers.h does
        self.w = self.h = 0.0
        self.flags = self.splash = self.fog_low = self.fog_high = self.fog_colour = 0


class Box:
    def __init__(self, l=0.0, t=0.0, r=0.0, b=0.0):
        self.l, self.t, self.r, self.b = l, t, r, b

    def empty(self):
        return not (self.r > self.l and self.b > self.t)

    def contains(self, x, y):
        return self.l <= x < self.r and self.t <= y < self.b

    def meets(self, o):
        return self.l < o.r and o.l < self.r and self.t < o.b and o.t < self.b

    def add(self, o):
        if o.empty():
            return
        if self.empty():
            self.l, self.t, self.r, self.b = o.l, o.t, o.r, o.b
            return
        self.l, self.t, self.r, self.b = min(self.l, o.l), min(self.t, o.t), max(self.r, o.r), max(self.b, o.b)


def tile_box(x, y, level):
    return Box(x - TILE / 2, y - level - TILE / 2, x + TILE / 2, y - level + TILE / 2)


class Tile:
    def __init__(self, handle, x, y):
        self.handle, self.x, self.y = handle, x, y
        self.i = self.j = 0
        self.on_grid = True


class Layer:
    def __init__(self):
        self.id = 0
        self.kind = -1
        self.level = 0
        self.from_region = False
        self.region = 0
        self.ox = self.oy = 0.0
        self.tiles = []
        self.effects = []
        self.splash_play, self.own_regions = [], []
        self.fogs = []
        self.box = Box()
        self.touched = self.conflict = False
        self.off_grid = self.duplicates = 0
        self.i0 = self.j0 = self.cw = self.ch = 0
        self.cells = []
        self.off = []

    def nvid(self):
        return KINDS[self.kind]["nvid"]

    def cell(self, i, j):
        i -= self.i0
        j -= self.j0
        return 0 if i < 0 or j < 0 or i >= self.cw or j >= self.ch else self.cells[j * self.cw + i]

    def covers(self, sx, sy):
        if not self.box.contains(sx, sy):
            return False
        if self.cw > 0 and self.cell(math.floor((sx - self.ox) / TILE), math.floor((sy + self.level - self.oy) / TILE)):
            return True
        return any(b.contains(sx, sy) for b in self.off)

    def meets(self, q):
        if not self.box.meets(q):
            return False
        if self.cw > 0:
            ia = max(self.i0, math.floor((q.l - self.ox) / TILE))
            ib = min(self.i0 + self.cw - 1, math.ceil((q.r - self.ox) / TILE) - 1)
            ja = max(self.j0, math.floor((q.t + self.level - self.oy) / TILE))
            jb = min(self.j0 + self.ch - 1, math.ceil((q.b + self.level - self.oy) / TILE) - 1)
            for j in range(ja, jb + 1):
                for i in range(ia, ib + 1):
                    if self.cell(i, j):
                        return True
        return any(b.meets(q) for b in self.off)

    def covers_map(self, x, y):
        return self.covers(x, y - self.level)

    def meets_map(self, q):
        return self.meets(Box(q.l, q.t - self.level, q.r, q.b - self.level))


class Region:
    def __init__(self, o):
        self.handle, self.nvid, self.x, self.y, self.z, self.w, self.h = o.handle, o.nvid, o.x, o.y, o.z, o.w, o.h
        self.flags, self.splash, self.fog_low, self.fog_high, self.mark = o.flags, o.splash, o.fog_low, o.fog_high, o.mark
        self.fog_colour = o.fog_colour
        self.layer = 0
        self.play, self.own, self.fogged = [], [], []

    def whole_map(self):
        return bool(self.flags & REGION_WHOLE_MAP)

    def fog(self):
        return self.fog_high > self.fog_low

    def loose(self):
        return not self.layer and not self.play and not self.own and not self.fogged

    def area(self):
        return Box(self.x - self.w / 2, self.y - self.h / 2, self.x + self.w / 2, self.y + self.h / 2)

    def screen(self):
        return Box(self.x - self.w / 2, self.y - self.z - self.h / 2, self.x + self.w / 2, self.y - self.z + self.h / 2)


def phase(v):
    p = v - TILE / 2 - TILE * math.floor((v - TILE / 2) / TILE)
    p = math.floor(p * 16 + 0.5) / 16
    return p - TILE if p >= TILE else p


def touch(ax, ay, bx, by):
    return abs(ax - bx) <= TOUCH and abs(ay - by) <= TOUCH


def touching_groups(points):
    parent = list(range(len(points)))

    def find(a):
        while parent[a] != a:
            parent[a] = parent[parent[a]]
            a = parent[a]
        return a

    grid = {}
    for k, (x, y) in enumerate(points):
        grid.setdefault((math.floor(x / 256), math.floor(y / 256)), []).append(k)
    for k, (x, y) in enumerate(points):
        bx, by = math.floor(x / 256), math.floor(y / 256)
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                for o in grid.get((bx + dx, by + dy), ()):
                    if o > k and touch(x, y, points[o][0], points[o][1]):
                        a, b = find(k), find(o)
                        if a != b:
                            parent[max(a, b)] = min(a, b)
    return [find(k) for k in range(len(points))]


class Model:
    def __init__(self):
        self.layers, self.regions, self.owner = [], [], {}
        self.stats = dict.fromkeys(["layers", "tile_layers", "region_layers", "tiles", "effects", "loose_effects", "regions",
                                    "loose_regions", "off_grid", "duplicates", "mark_conflicts", "touched"], 0)

    def get(self, lid):
        return next((l for l in self.layers if l.id == lid), None)

    def higher(self, a, b):
        return a.level > b.level if a.level != b.level else a.id > b.id


def build(objects, frame_w=1024.0, frame_h=768.0):
    """The model of the objects (Obj), as water::Model::rebuild builds it."""
    m = Model()
    objects = [o for o in objects if not o.uplink]
    regions = [o for o in objects if is_region_vid(o.nvid)
               and (o.nvid in (VID_REGION_WATER, VID_REGION_RAIN) or o.splash or o.fog_high > o.fog_low)]
    regions.sort(key=lambda o: (o.nvid, o.y, o.x, o.z, o.w, o.h, o.handle))
    m.regions = [Region(o) for o in regions]

    tiles = [(o, kind_index(o.nvid), level_of(o.z)) for o in objects if kind_index(o.nvid) >= 0]
    m.stats["tiles"] = len(tiles)
    by_key = {}
    for k, (o, kind, level) in enumerate(tiles):
        by_key.setdefault((o.mark, kind, level), []).append(k)
    groups, group_mark = [], []
    for key in sorted(by_key):
        members = by_key[key]
        if key[0]:
            groups.append(members)
            group_mark.append(key[0])
            continue
        g = touching_groups([(tiles[k][0].x, tiles[k][0].y) for k in members])
        slot = {}
        for n, root in enumerate(g):
            if root not in slot:
                slot[root] = len(groups)
                groups.append([members[n]])
                group_mark.append(0)
            else:
                groups[slot[root]].append(members[n])

    layers = []
    for g, members in enumerate(groups):
        l = Layer()
        l.kind, l.level = tiles[members[0]][1], tiles[members[0]][2]
        l.touched = group_mark[g] != 0
        l.id = group_mark[g]
        phases = {}
        for k in members:
            o = tiles[k][0]
            key = (phase(o.x), phase(o.y))
            phases[key] = phases.get(key, 0) + 1
            l.tiles.append(Tile(o.handle, o.x, o.y))
        most = 0
        for key in sorted(phases):
            if phases[key] > most:
                most, (l.ox, l.oy) = phases[key], key
        l.tiles.sort(key=lambda t: (t.y, t.x, t.handle))
        cells = []
        for t in l.tiles:
            t.i = math.floor((t.x - TILE / 2 - l.ox) / TILE + 0.5)
            t.j = math.floor((t.y - TILE / 2 - l.oy) / TILE + 0.5)
            t.on_grid = abs(t.x - (l.ox + TILE / 2 + TILE * t.i)) < 1 / 32 and abs(t.y - (l.oy + TILE / 2 + TILE * t.j)) < 1 / 32
            l.box.add(tile_box(t.x, t.y, l.level))
            if not t.on_grid:
                l.off_grid += 1
                l.off.append(tile_box(t.x, t.y, l.level))
            else:
                cells.append((t.i, t.j))
        if cells:
            l.i0, l.j0 = min(c[0] for c in cells), min(c[1] for c in cells)
            l.cw, l.ch = max(c[0] for c in cells) - l.i0 + 1, max(c[1] for c in cells) - l.j0 + 1
            l.cells = [0] * (l.cw * l.ch)
            for i, j in cells:
                n = (j - l.j0) * l.cw + (i - l.i0)
                if l.cells[n]:
                    l.duplicates += 1
                l.cells[n] += 1
        layers.append(l)
    for r, g in enumerate(m.regions):
        if g.nvid != VID_REGION_WATER:
            continue
        l = Layer()
        l.kind, l.level, l.from_region, l.region = 0, level_of(g.z), True, g.handle
        l.id, l.touched = g.mark, g.mark != 0
        l.ox, l.oy = phase(g.x - g.w / 2 + TILE / 2), phase(g.y - g.h / 2 + TILE / 2)
        l.box = Box(g.x - g.w / 2, g.y - g.z - g.h / 2, g.x + g.w / 2, g.y - g.z + g.h / 2)
        if not l.box.empty():
            l.off.append(l.box)
        if g.fog():
            l.fogs.append(r)
        layers.append(l)

    claimed = {}
    for n, l in enumerate(layers):
        if not l.id:
            continue
        if l.id not in claimed:
            claimed[l.id] = n
        elif len(layers[claimed[l.id]].tiles) < len(l.tiles):
            layers[claimed[l.id]].conflict = True
            claimed[l.id] = n
        else:
            l.conflict = True
    fresh = [l for l in layers if not l.id or l.conflict]
    fresh.sort(key=lambda l: (l.conflict, l.kind, l.level, l.from_region, l.box.t, l.box.l, l.tiles[0].x if l.tiles else 0.0, l.id))
    top = 1   # the lowest ids no mark has, in the order of their place
    for l in fresh:
        if l.conflict:
            m.stats["mark_conflicts"] += 1
        while top in claimed:
            top += 1
        l.id = top
        top += 1
    layers.sort(key=lambda l: l.id)
    m.layers = layers
    for l in layers:
        for t in l.tiles:
            m.owner[t.handle] = l.id
        if l.from_region:
            m.owner[l.region] = l.id
            for g in m.regions:
                if g.handle == l.region:
                    g.layer = l.id

    for o in objects:
        if not is_effect(o.nvid):
            continue
        m.stats["effects"] += 1
        best, distance, own = None, 0.0, False
        for l in layers:
            if not l.covers_map(o.x, o.y):
                continue
            d = abs(o.z - 1 - l.level)
            k = KINDS[l.kind]
            mine = o.nvid == k["effect"] or (k["second"] and o.nvid == k["second"])
            if best is None or d < distance or (d == distance and mine and not own) or (d == distance and mine == own and m.higher(l, best)):
                best, distance, own = l, d, mine
        if best is None:
            m.stats["loose_effects"] += 1
            continue
        best.effects.append(o.handle)
        m.owner[o.handle] = best.id

    for r, g in enumerate(m.regions):   # in play (Vid_GetTerrainVariant's rule) and the editor's own region, apart
        rain = g.splash or (1 if g.nvid == VID_REGION_RAIN else 0)
        marked = bool(g.mark) and g.nvid != VID_REGION_WATER and m.get(g.mark) is not None   # a layer's own wherever it is
        for l in layers:
            reaches = g.whole_map() or l.meets_map(g.area())
            if rain and KINDS[l.kind]["splash"] == rain and reaches and l.level < g.z + SPLASH_REACH:
                l.splash_play.append(r)
                g.play.append(l.id)
            if (g.mark == l.id if marked else
                    (g.splash and g.nvid != VID_REGION_WATER and KINDS[l.kind]["splash"] == g.splash and abs(g.z - l.level) < OWN_REGION_LEVELS
                     and (g.whole_map() or l.meets(g.screen())))):
                l.own_regions.append(r)
                g.own.append(l.id)
            if g.fog() and reaches and l.level <= g.fog_high and g.layer != l.id:
                l.fogs.append(r)
                g.fogged.append(l.id)
        if g.loose():
            m.stats["loose_regions"] += 1

    s = m.stats
    s["layers"], s["regions"] = len(layers), len(m.regions)
    for l in layers:
        s["region_layers" if l.from_region else "tile_layers"] += 1
        s["off_grid"] += l.off_grid
        s["duplicates"] += l.duplicates
        s["touched"] += l.touched
    return m


def dump(m):
    """The model as lines of text, as water::Model::dump writes them."""
    s = m.stats

    def lst(v):
        return "[" + ",".join(str(x) for x in v) + "]"

    out = [("water model: %d layers (%d of tiles, %d of regions), %d tiles, %d effects (%d over no water), %d regions of water (%d over no "
            "water), off grid %d, duplicates %d, mark conflicts %d, touched %d")
           % (s["layers"], s["tile_layers"], s["region_layers"], s["tiles"], s["effects"], s["loose_effects"], s["regions"], s["loose_regions"],
              s["off_grid"], s["duplicates"], s["mark_conflicts"], s["touched"])]
    for l in m.layers:
        out.append("layer %d %s (VID %d) level %d from %s, %d tiles, origin %.1f,%.1f, off grid %d, box %.1f,%.1f-%.1f,%.1f, effects %d, "
                   "splash in play %s, own regions %s, fog %s, touched %d"
                   % (l.id, KINDS[l.kind]["english"], l.nvid(), l.level, "a region" if l.from_region else "tiles", len(l.tiles), l.ox, l.oy,
                      l.off_grid, l.box.l, l.box.t, l.box.r, l.box.b, len(l.effects), lst(l.splash_play), lst(l.own_regions), lst(l.fogs),
                      1 if l.touched else 0))
    for r, g in enumerate(m.regions):
        out.append("region %d VID %d at %.1f,%.1f,%.1f size %.1fx%.1f flags %d splash %d fog %d-%d, water of layer %d, in play %s, own of %s, "
                   "fog over %s"
                   % (r, g.nvid, g.x, g.y, g.z, g.w, g.h, g.flags, g.splash, g.fog_low, g.fog_high, g.layer, lst(g.play), lst(g.own),
                      lst(g.fogged)))
    return out


# ---------------------------------------------------------------- maps ----

def f32(text):
    """A column's number as the float32 the game holds."""
    try:
        return struct.unpack("<f", map_tool.float_bytes(text))[0]
    except Exception:
        return float(text)


def map_objects(path):
    """(objects, frame w, h, notes) of a .map file: its tiles, generators and regions as the model reads them."""
    model = map_tool.read_map(open(path, "rb").read(), {})
    if "objects" not in model:
        raise map_tool.DataError("no objects read")
    head = model["info"]["head"]
    w, h = map_tool.grid_size(model["info"])
    objects, notes = [], []
    for row in model["objects"]:
        nvid = int(row["nvid"])
        if not (kind_index(nvid) >= 0 or is_effect(nvid) or is_region_vid(nvid)):
            continue
        o = Obj(int(row["id"]), nvid, f32(row["x"]), f32(row["y"]), f32(row["z"]))
        for c in row["commands"].split():
            act, v1, _v2, v3 = (int(v) for v in c.split(","))
            if act == ACT_LAYER and v3 == MAGIC:
                o.mark = v1
            elif act == ACT_LAYER:
                notes.append("object %s (VID %d) has command 174 with %s" % (row["id"], nvid, c))
        if is_region_vid(nvid):
            data = bytes.fromhex(row["data"])
            if len(data) < 80:
                notes.append("region %s: %d bytes of data" % (row["id"], len(data)))
                continue
            v = struct.unpack("<8i12i", data[-80:])
            o.flags, o.fog_high, o.fog_low, o.fog_colour = v[0] & 0xffffffff, v[1], v[2], v[3] & 0xffffffff
            o.w, o.h = struct.unpack("<ff", data[-80 + 16:-80 + 24])
            o.splash = SPLASH_OF.get(v[9], 0)
        objects.append(o)
    del head
    return objects, w * 8.0, h * 8.0, notes


def as32(v):
    return struct.unpack("<f", struct.pack("<f", v))[0]


def as_loaded(objects, w, h):
    """The objects as the editor holds them once the map is loaded (editor_edit.cpp tidy_map_edges): a generator off the
    frame taken away, a splash region reaching past the frame cut to it."""
    out = []
    fw, fh = as32(w - 1), as32(h - 1)
    for o in objects:
        sy = as32(o.y - o.z)
        if is_effect(o.nvid) and not (0 <= o.x < w and 0 <= sy < h):
            continue
        if is_region_vid(o.nvid) and o.splash:
            hw, hh = as32(o.w / 2), as32(o.h / 2)
            past = o.x - hw < 0 or sy - hh < 0 or o.x + hw > fw or sy + hh > fh
            on = o.x + hw > 0 and sy + hh > 0 and o.x - hw < fw and sy - hh < fh
            if past and on:
                l, t = max(0.0, as32(o.x - hw)), max(0.0, as32(sy - hh))
                r, b = min(fw, as32(o.x + hw)), min(fh, as32(sy + hh))
                o.x, o.y = as32(as32(l + r) / 2), as32(as32(as32(t + b) / 2) + o.z)
                o.w, o.h = as32(r - l), as32(b - t)
        out.append(o)
    return out


def maps_of(paths):
    out = []
    for p in paths:
        if os.path.isdir(p):
            for root, _dirs, files in os.walk(p):
                out += [os.path.join(root, f) for f in sorted(files) if f.lower().endswith(".map")]
        else:
            out.append(p)
    return sorted(out)


def table_line(path, m, notes, objects, w, h):
    s = m.stats
    past = sum(1 for o in objects if is_effect(o.nvid) and o.handle not in m.owner and not (0 <= o.x < w and 0 <= o.y - o.z < h))
    if past:
        notes = notes + ["%d of the effects over no water off the frame (the editor's load takes them away)" % past]
    kinds = {}
    for l in m.layers:
        key = "%s@%d%s" % (KINDS[l.kind]["english"].replace(" water", "").replace("swamp 2", "swamp2"), l.level, " (750)" if l.from_region else "")
        kinds.setdefault(key, []).append(len(l.tiles) if not l.from_region else 0)
    parts = ["%s x%d [%s]" % (k, len(v), ",".join(str(n) for n in sorted(v, reverse=True)[:6]) + ("..." if len(v) > 6 else ""))
             for k, v in sorted(kinds.items())]
    odd = []
    if s["off_grid"]:
        odd.append("%d tiles off their layer's grid" % s["off_grid"])
    if s["duplicates"]:
        odd.append("%d tiles twice in a square" % s["duplicates"])
    if s["loose_effects"]:
        odd.append("%d effects over no water" % s["loose_effects"])
    if s["loose_regions"]:
        odd.append("%d regions over no water" % s["loose_regions"])
    if s["mark_conflicts"] or s["touched"]:
        odd.append("marks: %d layers, %d conflicts" % (s["touched"], s["mark_conflicts"]))
    shared = sum(1 for g in m.regions if g.whole_map() and g.splash and len(g.play) > 1)
    if any(g.play != g.own for g in m.regions if g.splash and g.nvid != VID_REGION_WATER):
        odd.append("splash regions whose water in play is not their own in the editor: %s" % ", ".join(
            "region %d (in play %s, own of %s)" % (r, g.play, g.own) for r, g in enumerate(m.regions)
            if g.splash and g.nvid != VID_REGION_WATER and g.play != g.own))
    if shared:
        odd.append("%d whole-map splash regions shared" % shared)
    several = {}
    for l in m.layers:
        if not l.from_region:
            several.setdefault(l.nvid(), set()).add(l.level)
    many = ["VID %d at %s" % (n, "/".join(str(v) for v in sorted(lv))) for n, lv in sorted(several.items()) if len(lv) > 1]
    if many:
        odd.append("a kind at several levels: " + ", ".join(many))
    odd += notes
    return "%s | %d layers (%d tiles, %d 750) | %d tiles | %d effects | %d regions | %s | %s" % (
        path, s["layers"], s["tile_layers"], s["region_layers"], s["tiles"], s["effects"], s["regions"], "; ".join(parts) or "-",
        "; ".join(odd) or "-")


def log_dump(log, tag):
    """The lines of the last dump of `tag` in LocoFix.log (test step W<tag>)."""
    marker = "water dump %s: " % tag
    blocks, current = [], None
    for line in open(log, encoding="utf-8", errors="replace"):
        at = line.find(marker)
        if at < 0:
            continue
        text = line[at + len(marker):].rstrip("\r\n")
        if text.startswith("water model:"):
            current = []
            blocks.append(current)
        if current is not None:
            current.append(text)
    return blocks[-1] if blocks else None


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    d = sub.add_parser("dump")
    d.add_argument("paths", nargs="+")
    t = sub.add_parser("table")
    t.add_argument("paths", nargs="+")
    c = sub.add_parser("compare")
    c.add_argument("log")
    c.add_argument("tag")
    c.add_argument("map")
    c.add_argument("--objects", help="objects.res for the linked parts (default: the one beside the map's game folder)")
    a = ap.parse_args()
    if a.cmd in ("dump", "table"):
        failed = 0
        for path in maps_of(a.paths):
            try:
                objects, w, h, notes = map_objects(path)
            except (map_tool.DataError, OSError, ValueError, struct.error) as e:
                print("%s | not read: %s" % (path, e))
                failed += 1
                continue
            m = build(objects, w, h)
            if a.cmd == "dump":
                print("== " + path)
                for line in dump(m) + ["note: " + n for n in notes]:
                    print(line)
            else:
                print(table_line(path, m, notes, objects, w, h))
        return 1 if failed else 0
    got = log_dump(a.log, a.tag)
    if got is None:
        print("no dump of %s in %s" % (a.tag, a.log))
        return 1
    objects, w, h, _notes = map_objects(a.map)
    want = dump(build(as_loaded(objects, w, h), w, h))
    differ = [(i, x, y) for i, (x, y) in enumerate(zip(got, want)) if x != y]
    if len(got) != len(want):
        print("the log has %d lines, the file %d" % (len(got), len(want)))
    for i, x, y in differ[:20]:
        print("line %d\n  log:  %s\n  file: %s" % (i, x, y))
    # the linked parts the game left out (water check <tag>: linked parts left out ...) against the file's generators
    # whose VID links a water object (objects.res linkNvid: each bubbles 206 makes its ripples 337)
    parts = linked_parts(a.map, as_loaded(objects, w, h), a.objects)
    line = next((l for l in open(a.log, encoding="utf-8", errors="replace") if ("water check %s: linked parts left out" % a.tag) in l), "")
    logged = int(re.search(r"left out (\d+)", line).group(1)) if line else -1
    if parts is None:
        linked_ok = True
        print("linked parts: the log %s; no objects.res found to count the file's (--objects)" % (logged if logged >= 0 else "none"))
    else:
        linked_ok = logged == sum(parts.values())
        print("linked parts: the log %s, the file's generators make %d (%s)%s" % (
            logged if logged >= 0 else "none", sum(parts.values()), ", ".join("VID %d: %d" % kv for kv in sorted(parts.items())) or "-",
            "" if linked_ok else " - DIFFER"))
    same = not differ and len(got) == len(want)
    print("the same" if same else "%d lines differ" % (len(differ) + abs(len(got) - len(want))))
    return 0 if same and linked_ok else 1


def linked_parts(path, objects, res=None):
    """{child VID: count} of the linked parts the engine makes for these objects: a VID's linkNvid (objects.res) that is a
    water object, one a parent. None without an objects.res."""
    res = res or map_tool.find_objects_res(path)
    if not res:
        return None
    link = {int(r["nvid"]): int(r["linkNvid"]) for r in map_tool.res_tool.read_tables(open(res, "rb").read())["objects"]}
    out = {}
    for o in objects:
        child = link.get(o.nvid, 0)
        if child > 0 and (kind_index(child) >= 0 or is_effect(child) or is_region_vid(child)):
            out[child] = out.get(child, 0) + 1
    return out


if __name__ == "__main__":
    sys.exit(main())
