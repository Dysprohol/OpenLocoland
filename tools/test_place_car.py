r"""map_tool `place` of a car (an engine or a wagon, the class ENGINE) makes no map the editor dies on (588): a car
copied with --from kept the other map's rail points and cars in its data, and the editor's next save of the map
read through the point that was not there (RailPos_Load 0x4354d0 leaves it empty, RailPos_Save 0x435400 writes its
x unchecked) and ended the game. Now `place` puts a car on this map's rails, its data made from their points and in
no train, and refuses a point off the rails. Without the game (the maps of game/maps.new).

    python tools\test_place_car.py
"""
import os
import shutil
import struct
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import map_tool as mt  # noqa: E402

failed = []


def check(what, ok, detail=""):
    print(("ok    " if ok else "FAIL  ") + what + (f" - {detail}" if detail and not ok else ""))
    if not ok:
        failed.append(what)


def maps_new(name):   # POLIGON's files are the tests' map rigtest since changes.md 666
    if name == "rigtest":
        return os.path.join(REPO, "tools", "test_maps", name)
    return os.path.join(REPO, "game", "maps.new", name)


# the shipped maps' cars are whole: the checker itself reads them right
for name in ("rigtest", "SANDBOX"):
    model = mt.load_map(maps_new(name))
    cars = [r for r in model["objects"] if mt.parse_int(r["nvid"]) in mt.CAR_NVIDS]
    problems = mt.car_problems(model)
    check(f"{name}: its {len(cars)} cars stand on its own rail points, in trains of its own cars", cars and not problems,
          str(problems[:3]))

# a car of POLIGON with its data, in another map: what `place --from` did - the checker names it
poligon = mt.load_map(maps_new("rigtest"))
other = mt.load_map(maps_new("SANDBOX"))
copied = dict(next(r for r in poligon["objects"] if mt.parse_int(r["nvid"]) == 5), id="999999999")
other["objects"].append(copied)
named = [p for p in mt.car_problems(other) if p[0] == 999999999]
check("a car whose data is another map's: its ends on no rail point, its train's cars not there",
      any("no rail point" in p[2] for p in named) and any("not a car of the map" in p[2] for p in named), str(named))

with tempfile.TemporaryDirectory() as tmp:
    folder = os.path.join(tmp, "carmap")
    shutil.copytree(maps_new("rigtest"), folder)
    model = mt.load_map(folder)
    rail = next(r for r in model["objects"] if mt.parse_int(r["nvid"]) == 610)
    x, y = float(rail["x"]), float(rail["y"])
    for nvid in (5, 10):
        row = mt.place_object(folder, nvid, x + 3, y, direction=64)   # its state from the map's own car
        placed = mt.load_map(folder)
        mine = [p for p in mt.car_problems(placed) if p[0] == mt.parse_int(row["id"])]
        raw = bytes.fromhex(row["data"])
        ahead, behind = struct.unpack_from("<2I", raw, 32)
        check(f"place {nvid} on a rail: its ends on this map's rail points, linked", not mine, str(mine))
        check(f"place {nvid} on a rail: a train of its own (no car in front or behind)", ahead == 0 and behind == 0,
              f"{ahead} {behind}")
        check(f"place {nvid} on a rail: put on the rail's way", abs(float(row["x"]) - x) < 40 and abs(float(row["y"]) - y) < 40,
              f"{row['x']},{row['y']} for {x},{y}")
    try:
        mt.place_object(folder, 5, 5.0, 5.0)
        check("place 5 off the rails: refused", False, "placed")
    except mt.DataError as e:
        check("place 5 off the rails: refused with the distance and the rule", "from the nearest rail" in str(e), str(e))
    try:
        mt.copy_objects(folder, os.path.join(tmp, "no-such.map"), 5)
        check("copy of cars from another map: refused", False, "copied")
    except mt.DataError as e:
        check("copy of cars from another map: refused, place them instead", "with `place` instead" in str(e), str(e))
    bare = os.path.join(tmp, "bare")
    shutil.copytree(maps_new("template"), bare)
    try:
        mt.place_object(bare, 5, 500.0, 500.0)
        check("place 5 on a map without rails: refused", False, "placed")
    except mt.DataError as e:
        check("place 5 on a map without rails: refused, lay track first", "lay track" in str(e), str(e))

# the trains' code is one: the cars one behind the other, 48 px apart, along a straight track
pts = [(100 + 50 * i, 200, 76) for i in range(8)]
cars = mt.train_cars(pts, 3, front=200)
check("train_cars: three cars 48 px apart along the track", [round(c[0]) for c in cars] == [276, 228, 180],   # the front 200 px from x 100
      str([round(c[0]) for c in cars]))
f, r = cars[0][4], cars[0][5]
check("car_data: 40 bytes, the ends' points and the links", len(bytes.fromhex(mt.car_data(f, r, 7, 9))) == 40)

print("ok" if not failed else f"FAILED: {len(failed)}")
sys.exit(1 if failed else 0)
