"""Fixes to the game data files applied during the build.

vid\\110.vid, the fort cannon: the birth animation is missing for 12 of 32 directions;
fix_fort_cannon fills them with frames the file already has (details there).

objects.res, SFX section: 24 sounds point to files that do not exist in any release
(the Polish boxed one from 2003, Steam PL, Steam EN). At startup the engine looks for
them and writes errors to error.log, and the scripts of a few missions call four of them
("SOUND: Invalid nsfx"). Such names are replaced with wav\\null.wav - the empty sound the
game itself uses for "no sound". The game sounds as it did (silence); only the errors go.

Only what is really missing gets replaced: the patch checks the wav folder of the
assembled game (after the files from Steam and the repo are copied). If a missing sound
turns up there - from another release, from game/wav in the repo or dropped in by hand -
its entry stays unchanged. If the game has no null.wav either, the patch changes nothing.

vid\\450side.vid, the side tiles of the state bar: the bar (VID 450, vid\\450sbar.vid) is
1024 px wide, so on a wider screen the map shows on both sides of it. make_status_bar_sides
cuts two tiles of its own plates - the left end with its seam and the right one - into a
new image for VID 938 (game/objects.override), each as a repeated tile and as one next to
the bar, their joins cross-faded; LocoFix (status_bar.cpp) lines them up out to the edges
of the screen.

vid\\939edit.vid, the icons of the editor bar: make_editor_icons makes the icons LocoFix's
editor (editor_edit.cpp) needs and the state bar's atlas (vid\\455icon.vid) does not have -
the select arrow, track, a section to delete, the fort, the semaphores green and red, a
decal, a push line, the ground's height, a money crate, all objects - from the game's own sprites in the atlas' style, for VID 939
(game/objects.override).

vid\\958bridges.vid, the editor's Bridges tool: make_editor_bridges makes its icon on the bar and
the pictures of its row - the bridges and the looks each one chains - from the bridges' own sprites, for
VID 958 (game/objects.override).

vid\\481logo.vid, the title board of the intro: maps\\logo.lgc shows VID 481 (the game's
vid\\logo.bmp, LOCOLAND / STEAMLAND on black, per language) for 6 s after the movies.
make_logo_board writes a sprite of the same kind and size (640x480, 16-bit, one frame) with
only the OpenLocoland logo's pixels drawn (tools/icon/openlocoland_logo.png cut to its letters,
logo_letters), so the board is the logo on the game's black and nothing else;
game/objects.override points VID 481 at it.

vid\\465back.vid and vid\\465wide.bmp, the main menu's picture: make_menu_background gives the
machine a short second column of four sockets left of the game's own, level with its top, made
of that column's own pieces and lit as the wall it stands on, and draws the wall beyond the
picture's sides (two wings, mirrored, the pipes going on) for LocoFix to put in the bars of a wide
window (menu_version.cpp). vid\\949olbutt.vid, the column's buttons: make_menu_buttons takes the
game's round menu button (VID 467) in its five looks, without its sign, and draws a sign of our
own on it - OpenLocoland, the map editor, multiplayer, the mods - for VID 949 (game/objects.override;
docs/dev/formats.md "The OPENLOCOLAND page").

objects.res layout: "RES " + size, "DATA", then chunks (4-character name + size).
SFX is the last chunk: entry count, then entries [length u32][data], where data is a
parameter byte, zero-terminated file names and parameter bytes.
"""
import os
import struct
import sys

EMPTY = b"wav\\null.wav"


def fix_objects_res(objects_res, wav_folder, output):
    """Writes to `output` a copy of `objects_res` in which sounds without a file in
    `wav_folder` point to wav\\null.wav. Returns the list of replaced names."""
    d = open(objects_res, "rb").read()
    present = {f.lower() for f in os.listdir(wav_folder)} if os.path.isdir(wav_folder) else set()
    if EMPTY.split(b"\\", 1)[1].decode() not in present:
        open(output, "wb").write(d)
        return []

    sfx = d.find(b"SFX ")
    size = struct.unpack_from("<I", d, sfx + 4)[0]
    if sfx + 8 + size != len(d):
        raise ValueError("SFX is not the last chunk of objects.res - a different data version?")
    chunk = d[sfx + 8:]
    header = chunk[:12]
    count = struct.unpack_from("<I", chunk, 8)[0]

    entries, o, replaced = [], 12, []
    for _ in range(count):
        length = struct.unpack_from("<I", chunk, o)[0]
        data = chunk[o + 4:o + 4 + length]
        o += 4 + length
        names = [n for n in data[1:].split(b"\0") if n.lower().startswith(b"wav\\")]
        for n in names:
            if n.split(b"\\", 1)[1].decode().lower() not in present:
                data = data.replace(n + b"\0", EMPTY + b"\0", 1)
                replaced.append(n.decode())
        entries.append(struct.pack("<I", len(data)) + data)
    if o != len(chunk):
        raise ValueError("unexpected end of the SFX section")

    new_chunk = header + b"".join(entries)
    delta = len(new_chunk) - len(chunk)
    result = bytearray(d[:sfx]) + b"SFX " + struct.pack("<I", size + delta) + new_chunk
    struct.pack_into("<I", result, 4, struct.unpack_from("<I", d, 4)[0] + delta)   # RES
    open(output, "wb").write(result)
    return replaced


def _chunks(d):
    """Offsets of the chunks of a RES container: {id: offset of the id}."""
    found, o = {}, 12
    while o + 8 <= len(d):
        found.setdefault(d[o:o + 4], o)
        o += 8 + (struct.unpack_from("<I", d, o + 4)[0] + 1 & ~1)
    return found


FORT_CANNON_STAND = 32           # frames 0-31: ANI_STAND, one per direction
FORT_CANNON_BIRTH = 128          # after ANI_FIGHT (3 frames x 32 directions)
FORT_CANNON_RENDERED = 20        # directions that have the birth animation


def fix_fort_cannon(vid_file, output):
    """Writes to `output` a copy of vid\\110.vid (the fort cannon, VID 110) with the
    birth animation completed. objects.res gives it 32 directions and 1 + 3 + 6 frames
    per direction (ANI_STAND, ANI_FIGHT, ANI_BIRTH = the cannon rising out of its pit),
    320 frames; the file has 249: the birth was rendered only for directions 0-19, and
    the last frame is a stray copy of frame 129. Vid_Read then reports "noCadr for
    noAnimCadr and noDir" and "14/15/16 noCadr and noAnimCadr and noDir" (animation
    numbers, not directions) and drops the birth animation for all directions, so a
    built cannon just appears.

    The missing directions 20-31 get reference records (data = the index of an earlier
    frame, which SpriteVid_LoadImage shares), no new pictures: the pit, the three
    rising frames of the nearest rendered direction (19 or 0) and twice the standing
    frame of the direction itself, so the animation ends facing the right way.
    Returns True if it patched the file; any other layout is copied unchanged."""
    d = open(vid_file, "rb").read()
    chunks = _chunks(d)
    head, data = chunks.get(b"HEAD"), chunks.get(b"DATA")
    frame_count_at = head + 8 + 12 + 4 + 4 if head is not None else None
    ok = (d[:4] == b"RES " and d[8:12] == b"VID " and head is not None and data is not None
          and struct.unpack_from("<h", d, frame_count_at)[0] == 249
          and data + 8 + struct.unpack_from("<I", d, data + 4)[0] == len(d)
          and struct.unpack_from("<III", d, data + 8) == (0x80000000, 0, 249))
    if ok:
        records, o = [], data + 20
        for _ in range(249):
            length = struct.unpack_from("<I", d, o)[0]
            records.append(d[o:o + 4 + length])
            o += 4 + length
        pit = records[FORT_CANNON_BIRTH]
        ok = (o == len(d) and records[248] == _frame_ref(FORT_CANNON_BIRTH + 1)
              and all(len(records[FORT_CANNON_BIRTH + 6 * k]) == len(pit)   # the pit
                      for k in range(FORT_CANNON_RENDERED)))
    if not ok:
        open(output, "wb").write(d)
        return False

    records = records[:248]
    for direction in range(FORT_CANNON_RENDERED, FORT_CANNON_STAND):
        nearest = (FORT_CANNON_RENDERED - 1
                   if direction - (FORT_CANNON_RENDERED - 1) <= FORT_CANNON_STAND - direction else 0)
        first = FORT_CANNON_BIRTH + 6 * nearest
        for frame in (FORT_CANNON_BIRTH, first + 1, first + 2, first + 3, direction, direction):
            records.append(_frame_ref(frame))
    body = b"".join(records)
    result = bytearray(d[:data]) + b"DATA" + struct.pack("<I", 12 + len(body))
    result += struct.pack("<III", 0x80000000, 0, len(records)) + body
    struct.pack_into("<h", result, frame_count_at, len(records))
    struct.pack_into("<I", result, 4, len(result) - 8)
    open(output, "wb").write(result)
    return True


# The tiles of the state bar's sides, cut from vid\450sbar.vid (1024 x 50): the left one
# from the start of the bar to past its seam (columns 2-107: riveted plate, seam), the right
# one from the right seam to the end (916-1021: seam, riveted plate), so that repeating them
# outward goes plate, seam, plate, ... SIDE_BLEND columns at their joins are cross-faded so
# that the tiles run into each other and into the bar without a visible edge.
SIDE_TILE_WIDTH = 106
SIDE_LEFT, SIDE_RIGHT = 2, 916
SIDE_BLEND = 16


def make_status_bar_sides(bar_vid, output):
    """Writes `output` (vid\\450side.vid): four frames cut from the state bar image `bar_vid`
    in the bar's own sprite format - 0 the left tile, repeated toward the left edge, 1 the
    left tile next to the bar, 2 the right tile next to the bar, 3 the right tile repeated
    toward the right edge (VID 938 has four directions: 0, 64, 128, 192).
    The repeated tiles have their wrap cross-faded (the end of a tile runs into the start of
    the next one, as the bar's own columns would continue), the ones next to the bar fade
    their inner edge into the mirrored first (last) columns of the bar.
    Returns False (and writes nothing) when the bar image is not the 1024 x 50 one."""
    import json
    import shutil
    import tempfile
    from PIL import Image
    import map_tool

    work = tempfile.mkdtemp(prefix="statusbar_")
    try:
        bar = os.path.join(work, "bar")
        map_tool.unpack(bar_vid, bar)
        meta = json.load(open(os.path.join(bar, "vid.json"), encoding="utf-8"))
        if meta.get("kind") != "sprite" or (meta["width"], meta["height"], meta["frameCount"]) != (1024, 50, 1):
            return False
        src = Image.open(os.path.join(bar, "frames.png")).convert("RGBA")
        w, h, f = SIDE_TILE_WIDTH, meta["height"], SIDE_BLEND

        def col(image, x):
            return image.crop((x, 0, x + 1, h))

        def fade(tile, x, other, weight):   # column x of tile toward `other` by weight
            tile.paste(Image.blend(col(tile, x), other, weight), (x, 0))

        # 0: left, repeated - its first columns fade from what follows its end (the plate
        # after the seam) into its own start, so tile after tile runs on
        left = src.crop((SIDE_LEFT, 0, SIDE_LEFT + w, h))
        for x in range(f):
            fade(left, x, col(src, SIDE_LEFT + w + x), 1 - (x + 0.5) / f)
        # 1: left, next to the bar - its last columns fade into the bar's first ones, mirrored
        left_inner = left.copy()
        for k in range(f):
            fade(left_inner, w - 1 - k, col(src, 1 + k), 1 - (k + 0.5) / f)
        # 3: right, repeated - its last columns fade into what comes before its start
        right = src.crop((SIDE_RIGHT, 0, SIDE_RIGHT + w, h))
        for k in range(f):
            fade(right, w - f + k, col(src, SIDE_RIGHT - f + k), (k + 0.5) / f)
        # 2: right, next to the bar - its first columns fade into the bar's last ones, mirrored
        right_inner = right.copy()
        for k in range(f):
            fade(right_inner, k, col(src, 1022 - k), 1 - (k + 0.5) / f)

        frames = [left, left_inner, right_inner, right]
        sheet = Image.new("RGBA", (w * len(frames), h))
        for k, tile in enumerate(frames):
            sheet.paste(tile, (k * w, 0))
        side = os.path.join(work, "side")
        os.makedirs(side)
        sheet.save(os.path.join(side, "frames.png"))
        with open(os.path.join(side, "frames.tsv"), "w", encoding="utf-8", newline="\n") as fo:
            fo.write("frame\treference\tshadow\traw\n")
            for k in range(len(frames)):
                fo.write(f"{k}\t\t\t\n")
        meta.update(frameCount=len(frames), width=w,
                    sheet={"columns": len(frames), "cellWidth": w, "cellHeight": h})
        with open(os.path.join(side, "vid.json"), "w", encoding="utf-8") as f:
            json.dump(meta, f, indent=2)
        map_tool.pack(side, output)
        return True
    finally:
        shutil.rmtree(work, ignore_errors=True)


# The minimap's frame on a high screen (LocoFix minimap.cpp): vid\464map.vid, the 104 x 78 brass
# frame, enlarged two and three times pixel by pixel - as the game itself stretches a small map's
# picture (nearest pixel) - for VIDs 950 and 951 (game/objects.override).
MINIMAP_FRAME = (104, 78)


def make_minimap_frames(frame_vid, *outputs):
    """Writes `outputs` (vid\\464x2.vid, vid\\464x3.vid): the frame of `frame_vid` enlarged 2, 3...
    times. objects.res always gets VIDs 950 and 951 (game/objects.override), so every output is
    written whenever `frame_vid` is there: a frame this cannot enlarge (another size or layout, a
    raw or shadowed frame, any error of unpacking or packing) is copied as it is - LocoFix uses a
    bigger VID only when its picture really is 2 or 3 times the original's, else the original size.
    Returns "enlarged", "copied", or False when `frame_vid` is missing (nothing written)."""
    import csv
    import glob
    import json
    import shutil
    import tempfile
    from PIL import Image
    import map_tool

    if not os.path.isfile(frame_vid):
        return False
    work = tempfile.mkdtemp(prefix="minimap_")
    try:
        try:
            frame = os.path.join(work, "frame")
            map_tool.unpack(frame_vid, frame)
            meta = json.load(open(os.path.join(frame, "vid.json"), encoding="utf-8"))
            with open(os.path.join(frame, "frames.tsv"), encoding="utf-8") as f:
                rows = list(csv.DictReader(f, delimiter="\t"))
            if (meta.get("kind") != "sprite" or (meta["width"], meta["height"], meta["frameCount"]) != (*MINIMAP_FRAME, 1)
                    or any((r.get("raw") or "").strip() or (r.get("shadow") or "").strip() for r in rows)):
                raise ValueError("not the frame this enlarges")
            made = []
            for k, output in enumerate(outputs, 2):
                big = os.path.join(work, "x%d" % k)
                shutil.copytree(frame, big)
                w, h = MINIMAP_FRAME[0] * k, MINIMAP_FRAME[1] * k
                # every picture of the frame (frames.png; depth.png with imageFlags 4; a palette image
                # stays indexed) pixel by pixel
                for png in glob.glob(os.path.join(big, "*.png")):
                    image = Image.open(png)
                    image.load()
                    image.resize((image.width * k, image.height * k), Image.NEAREST).save(png)
                m = dict(meta, width=w, height=h, sheet={"columns": 1, "cellWidth": w, "cellHeight": h})
                with open(os.path.join(big, "vid.json"), "w", encoding="utf-8") as f:
                    json.dump(m, f, indent=2)
                temp = output + ".part"
                map_tool.pack(big, temp)
                made.append((temp, output))
            for temp, output in made:
                os.replace(temp, output)
            return "enlarged"
        except Exception:   # never stop the build: the original frame, which LocoFix leaves at its size
            for output in outputs:
                if os.path.exists(output + ".part"):
                    os.remove(output + ".part")
                shutil.copyfile(frame_vid, output)
            return "copied"
    finally:
        shutil.rmtree(work, ignore_errors=True)


# The settings page's preview of the minimap (LocoFix menu_version.cpp): the frame at the sizes 1, 2
# and 3 as plain pictures, drawn on the final picture in the window's corner while the page is open
# (the menu's own sprites live in its 1024x768 picture, which is stretched and cannot reach that
# corner). 24-bit BMP, magenta where the frame is transparent (the colour key).
PREVIEW_KEY = (255, 0, 255)


def make_minimap_previews(frame_vid, *outputs):
    """Writes `outputs` (vid\\464preview1.bmp ...): the frame of `frame_vid` 1, 2, 3 ... times, pixel
    by pixel. Returns False (and writes nothing) when the frame is missing or not the 104 x 78 one -
    then the page shows no preview."""
    import json
    import shutil
    import tempfile
    from PIL import Image
    import map_tool

    if not os.path.isfile(frame_vid):
        return False
    work = tempfile.mkdtemp(prefix="minimap_preview_")
    try:
        try:
            frame = os.path.join(work, "frame")
            map_tool.unpack(frame_vid, frame)
            meta = json.load(open(os.path.join(frame, "vid.json"), encoding="utf-8"))
            if meta.get("kind") != "sprite" or (meta["width"], meta["height"]) != MINIMAP_FRAME:
                return False
            src = Image.open(os.path.join(frame, "frames.png")).convert("RGBA")
        except Exception:
            return False
        flat = Image.new("RGB", src.size, PREVIEW_KEY)
        opaque = src.split()[3].point(lambda a: 255 if a >= 128 else 0)
        # no picture pixel may be the key colour
        body = src.convert("RGB")
        pixels = body.load()
        for y in range(body.height):
            for x in range(body.width):
                if pixels[x, y] == PREVIEW_KEY:
                    pixels[x, y] = (247, 0, 247)
        flat.paste(body, (0, 0), opaque)
        for k, output in enumerate(outputs, 1):
            flat.resize((flat.width * k, flat.height * k), Image.NEAREST).save(output, "BMP")
        return True
    finally:
        shutil.rmtree(work, ignore_errors=True)


# The interface at two and three times its size (LocoFix interface_scale.cpp): the state bar's pictures,
# its fonts and (for the messages, the tooltip) their fonts, enlarged pixel by pixel - as the minimap's
# frame - into VIDs of their own, 1100 + i for twice and 1150 + i for three times, i the place in
# INTERFACE_VIDS (LocoFix has the same table). Their objects.res rows are the edition's own rows of the
# originals with the box (sizeX/Y/Z) times the scale and the picture's name changed, so the engine places
# and hit-tests them by the bigger size; their animations are the originals'. The minimap's own bigger
# frames stay VIDs 950/951 (make_minimap_frames).
INTERFACE_SCALES = (2, 3)
INTERFACE_FIRST_VID = {2: 1100, 3: 1150}
INTERFACE_VIDS = (450, 938, 455, 456, 457, 458, 459, 463, 469, 497, 498, 499, 502, 503, 4, 2, 8, 6, 14, 16, 17,
                  18, 449,
                  # the editor's own (its interface size, LocoFix editor_edit.cpp): its icons, the Help and Menu
                  # buttons, the palette's icons, the panels' device, pictures, lamp and buttons, the titles' font
                  # and the lit menu font
                  939, 942, 943, 944, 466, 484, 486, 472, 475, 476, 477, 3, 7,
                  # the palette's search field and magnifier (make_editor_search), the windows' sockets
                  # (make_editor_sockets)
                  946, 947, 948,
                  # the Bridges tool's icon and pictures (make_editor_bridges)
                  958)
INTERFACE_BOX_ONLY = (502, 503)   # vid\empty.vid: nothing drawn, only their box (the money and speed tips) grows
# The panels' device (vid\466back.vid, 1024 x 768) is mostly empty round its middle 579 x 479: its bigger copies
# are only this much of it, centred (so drawn at the same place), 2.8 instead of 7 million pixels at three times.
INTERFACE_CROP = {466: (584, 532)}
_crops = {}   # an enlarged picture's name (lower case) -> its crop, from add_interface_rows
# The factory list's counters and times (LocoFix depot_rows.cpp) stand in the icon's corner on the unit's picture,
# where the price's white font alone was hard to read: a dark copy of that font draws an outline round each. VID 8
# (the price's font) at x1, x2, x3 -> VIDs 1200, 1201, 1202, its characters in SHADOW_COLOUR (not black: black is
# the font's transparent background), from the same picture as the font of that size (enlarge_font).
# The editor's texts on the rows' see-through plate (LocoFix editor_edit.cpp draw_text_shadowed) have a shadow one
# font pixel right and down: VID 2 (the menu font) at x1, x2, x3 -> VIDs 1203, 1204, 1205; the lit menu font (VID 7)
# has the same characters in another colour, so it shares them.
SHADOW_FONTS = {8: 1200, 2: 1203}
SHADOW_COLOUR = (16, 16, 16)   # dark, and not 0 at 16 bits a pixel (5-6-5), where it would turn transparent
_shadows = set()   # the dark copies' file names (lower case, no folder), from add_interface_rows
TEXTURE_MAX = 256   # the biggest texture the engine loads at 16 bits a pixel (GroundVid_LoadImage)


def interface_picture(image_file, k):
    """The enlarged picture's name for an objects.res image name: vid\\450sbar.vid -> vid\\450sbarx2.vid,
    fonts\\font8x13.bmp -> fonts\\font8x13x2.bmp."""
    stem, ext = os.path.splitext(image_file)
    return "%sx%d%s" % (stem, k, ext)


def shadow_picture(image_file, k):
    """The dark copy's name for a font's image name at the scale k: fonts\\font8x13.bmp -> fonts\\font8x13shadow.bmp,
    at 2 fonts\\font8x13x2shadow.bmp."""
    stem, ext = os.path.splitext(interface_picture(image_file, k) if k > 1 else image_file)
    return "%sshadow%s" % (stem, ext)


def add_interface_rows(objects_res):
    """Adds the rows of the bigger interface VIDs to `objects_res` (in place). Returns the pictures they
    name: [(original image file, its enlarged name, k)] - each to be made by make_interface_pictures.
    An original missing from the edition gets no rows."""
    import res_tool
    tables = res_tool.read_tables(open(objects_res, "rb").read())
    objects = {r["nvid"].strip(): r for r in tables["objects"]}
    animations = [r for r in tables["animations"]]
    pictures = []
    for k in INTERFACE_SCALES:
        for i, nvid in enumerate(INTERFACE_VIDS):
            source = objects.get(str(nvid))
            new = str(INTERFACE_FIRST_VID[k] + i)
            if source is None or new in objects:
                continue
            row = dict(source)
            row["nvid"] = new
            row["name"] = "Interface x%d of %d" % (k, nvid)
            for c in ("sizeX", "sizeY", "sizeZ"):
                row[c] = str(int(float(source[c]) * k))
            if nvid not in INTERFACE_BOX_ONLY:
                row["imageFile"] = interface_picture(source["imageFile"], k)
                pictures.append((source["imageFile"], row["imageFile"], k))
                if nvid in INTERFACE_CROP:
                    _crops[row["imageFile"].lower()] = INTERFACE_CROP[nvid]
            tables["objects"].append(row)
            objects[new] = row
            for a in animations:
                if a["nvid"].strip() == str(nvid):
                    tables["animations"].append(dict(a, nvid=new))
    for nvid, first in SHADOW_FONTS.items():
        source = objects.get(str(nvid))
        for k in (1,) + INTERFACE_SCALES:
            new = str(first + k - 1)
            if source is None or new in objects:
                continue
            row = dict(source)
            row["nvid"] = new
            row["name"] = "Shadow x%d of %d" % (k, nvid)
            for c in ("sizeX", "sizeY", "sizeZ"):
                row[c] = str(int(float(source[c]) * k))
            row["imageFile"] = shadow_picture(source["imageFile"], k)
            pictures.append((source["imageFile"], row["imageFile"], k))
            _shadows.add(os.path.basename(row["imageFile"].replace("\\", "/")).lower())
            tables["objects"].append(row)
            objects[new] = row
            for a in animations:
                if a["nvid"].strip() == str(nvid):
                    tables["animations"].append(dict(a, nvid=new))
    open(objects_res, "wb").write(res_tool.write_tables(tables))
    return sorted(set(pictures))


def enlarge_vid(source, output, k, crop=None):
    """Writes `output`: the VID `source` k times bigger, pixel by pixel - a sprite's frames (every picture
    of it: frames, depth, a palette image kept indexed), or a texture's sheets with its tiles' places and
    sizes (a sheet padded to a power of two). With `crop` (w, h) a one-frame sprite is first cut to that much
    of its middle. Raises on a VID of another kind, a raw or shadowed frame."""
    import csv
    import glob
    import json
    import shutil
    import tempfile
    from PIL import Image
    import map_tool

    work = tempfile.mkdtemp(prefix="interface_")
    try:
        folder = os.path.join(work, "vid")
        map_tool.unpack(source, folder)
        meta = json.load(open(os.path.join(folder, "vid.json"), encoding="utf-8"))
        kind = meta.get("kind")
        if kind == "sprite":
            with open(os.path.join(folder, "frames.tsv"), encoding="utf-8") as f:
                rows = list(csv.DictReader(f, delimiter="\t"))
            if any((r.get("raw") or "").strip() or (r.get("shadow") or "").strip() for r in rows):
                raise ValueError("a raw or shadowed frame")
            if crop:
                if meta["frameCount"] != 1 or crop[0] > meta["width"] or crop[1] > meta["height"]:
                    raise ValueError("a crop of a sprite of several frames or bigger than it")
                x0, y0 = (meta["width"] - crop[0]) // 2, (meta["height"] - crop[1]) // 2
            for png in glob.glob(os.path.join(folder, "*.png")):
                image = Image.open(png)
                image.load()
                if crop:
                    if image.size != (meta["width"], meta["height"]):
                        raise ValueError("a picture of another size than the sprite")
                    image = image.crop((x0, y0, x0 + crop[0], y0 + crop[1]))
                image.resize((image.width * k, image.height * k), Image.NEAREST).save(png)
            if crop:
                meta.update(width=crop[0], height=crop[1],
                            sheet=dict(meta["sheet"], columns=1, cellWidth=crop[0], cellHeight=crop[1]))
            sheet = meta["sheet"]
            meta.update(width=meta["width"] * k, height=meta["height"] * k,
                        sheet=dict(sheet, cellWidth=sheet["cellWidth"] * k, cellHeight=sheet["cellHeight"] * k))
        elif kind == "texture" and not meta.get("ground") and not int(meta["imageFlags"], 16) & 0x80c:
            # The engine unpacks a texture into a buffer of 128 KB (GroundVid_LoadImage: 0x20008 bytes), so
            # a texture is at most 256 x 256 at 16 bits: the enlarged tiles are packed anew into sheets of
            # that size, in rows, each tile naming its sheet (a tile shown twice is packed once).
            sheets_in = {}
            for png in glob.glob(os.path.join(folder, "texture_*.png")):
                image = Image.open(png)
                image.load()
                sheets_in[int(os.path.basename(png)[8:11])] = image
                os.remove(png)
            tiles = os.path.join(folder, "tiles.tsv")
            with open(tiles, encoding="utf-8") as f:
                reader = csv.DictReader(f, delimiter="\t")
                columns, rows = reader.fieldnames, list(reader)
            size = TEXTURE_MAX
            sheets, placed = [], {}
            x = y = shelf = 0
            for r in rows:
                box = (int(r["texture"]), int(r["offsetX"]), int(r["offsetY"]), int(r["width"]), int(r["height"]))
                if box not in placed:
                    source = sheets_in[box[0]]
                    w, h = box[3] * k, box[4] * k
                    if w > size or h > size:
                        raise ValueError("a tile bigger than a texture")
                    if x + w > size:
                        x, y, shelf = 0, y + shelf, 0
                    if not sheets or y + h > size:
                        sheets.append(Image.new(source.mode, (size, size)))
                        x = y = shelf = 0
                    piece = source.crop((box[1], box[2], box[1] + box[3], box[2] + box[4]))
                    sheets[-1].paste(piece.resize((w, h), Image.NEAREST), (x, y))
                    placed[box] = (len(sheets) - 1, x, y)
                    x, shelf = x + w, max(shelf, h)
                sheet, px, py = placed[box]
                r.update(texture=str(sheet), offsetX=str(px), offsetY=str(py), width=str(box[3] * k),
                         height=str(box[4] * k), x=str(int(r["x"]) * k), y=str(int(r["y"]) * k))
            for i, sheet in enumerate(sheets):
                sheet.save(os.path.join(folder, "texture_%03d.png" % i))
            meta["textures"] = len(sheets)
            with open(tiles, "w", encoding="utf-8", newline="\n") as f:
                f.write("\t".join(columns) + "\n")
                for r in rows:
                    f.write("\t".join(r[c] for c in columns) + "\n")
            meta.update(width=meta["width"] * k, height=meta["height"] * k)
        else:
            raise ValueError("not a sprite or a texture")
        with open(os.path.join(folder, "vid.json"), "w", encoding="utf-8") as f:
            json.dump(meta, f, indent=2)
        map_tool.pack(folder, output)
    finally:
        shutil.rmtree(work, ignore_errors=True)


def enlarge_font(source, output, k):
    """Writes `output`: the font picture `source` (a grid of 16 x 16 cells, each a character and a one-pixel
    grid line on its right and bottom; the engine's FontVidConverter cuts a cell of a sixteenth less that
    line) with every character k times bigger and the grid line kept one pixel. A cell is k - 1 rows taller
    than the character (rows of the character's own background colour): the engine steps text lines by the
    font's height + 1 (MessageList_ShowLine, _Scroll, _Update), so that step comes out exactly k times the
    original's. Raises on another shape."""
    from collections import Counter
    from PIL import Image
    image = Image.open(source)
    image.load()
    if image.width % 16 or image.height % 16 or image.width < 32 or image.height < 32:
        raise ValueError("not a 16 x 16 grid")
    cw, ch = image.width // 16, image.height // 16
    nw, nh = (cw - 1) * k + 1, ch * k
    big = Image.new(image.mode, (16 * nw, 16 * nh))
    if image.mode == "P":
        big.putpalette(image.getpalette())
    # the characters' background: the colour most cells' areas have most (the grid line's is another)
    background = Counter(image.crop((c * cw, r * ch, c * cw + cw - 1, r * ch + ch - 1)).getpixel((0, 0))
                         for r in range(16) for c in range(16)).most_common(1)[0][0]
    for row in range(16):
        for column in range(16):
            x, y = column * cw, row * ch
            cell = Image.new(image.mode, (nw, nh), image.getpixel((x + cw - 1, y + ch - 1)))   # the grid line
            cell.paste(Image.new(image.mode, (nw - 1, nh - 1), background), (0, 0))
            glyph = image.crop((x, y, x + cw - 1, y + ch - 1))
            cell.paste(glyph.resize((glyph.width * k, glyph.height * k), Image.NEAREST), (0, 0))
            big.paste(cell, (column * nw, row * nh))
    big.save(output, "BMP")


def darken_font(source, output, k):
    """Writes `output`: the font picture `source` as enlarge_font makes it at k (as it is at 1) with every pixel of
    its characters in SHADOW_COLOUR - the background (the colour most cells have, the transparent one) and the grid
    line kept. Raises on another shape."""
    from collections import Counter
    from PIL import Image
    if k > 1:
        enlarge_font(source, output, k)
        source = output
    image = Image.open(source)
    image.load()
    image = image.convert("RGB")
    if image.width % 16 or image.height % 16 or image.width < 32 or image.height < 32:
        raise ValueError("not a 16 x 16 grid")
    cw, ch = image.width // 16, image.height // 16
    background = Counter(image.crop((c * cw, r * ch, c * cw + cw - 1, r * ch + ch - 1)).getpixel((0, 0))
                         for r in range(16) for c in range(16)).most_common(1)[0][0]
    px = image.load()
    for y in range(image.height):
        if y % ch == ch - 1:
            continue   # a grid line
        for x in range(image.width):
            if x % cw != cw - 1 and px[x, y] != background:
                px[x, y] = SHADOW_COLOUR
    image.save(output, "BMP")


# The settings page's preview of the interface's size (LocoFix menu_version.cpp): the bottom of a screen 3840 px
# wide as the state bar stands there at the normal size - the side tiles out to the edges, the base in the middle,
# the two round buttons, ten empty slots with their empty lines - laid out as Player_ShowStateBar and status_bar.cpp
# lay them out, from the same pictures. The page shows the middle of it, as wide as the window, enlarged pixel by
# pixel to the scale the game would use (the bigger VIDs are the same pictures enlarged the same way) and the
# minimap's frame (make_minimap_previews) on top in the corner. 24-bit BMP, magenta where nothing is (the key).
BAR_PREVIEW_WIDTH = 3840


def make_bar_preview(vid_folder, output):
    """Writes `output` (vid\\barpreview.bmp) from the pictures of `vid_folder` (the assembled game's vid folder,
    which has 450side.vid). Returns False (and writes nothing) when a picture is missing or not the expected one."""
    import csv
    import json
    import shutil
    import tempfile
    from PIL import Image
    import map_tool

    work = tempfile.mkdtemp(prefix="barpreview_")
    try:
        def unpack(name):
            folder = os.path.join(work, name)
            map_tool.unpack(os.path.join(vid_folder, name + ".vid"), folder)
            return folder, json.load(open(os.path.join(folder, "vid.json"), encoding="utf-8"))

        def sprite_frame(name, index):
            folder, meta = unpack(name)
            sheet = Image.open(os.path.join(folder, "frames.png"))
            sheet.load()
            if sheet.mode == "P":
                key = meta.get("transparentIndex")
                sheet = sheet.convert("RGBA") if key is None else _palette_rgba(sheet, key)
            else:
                sheet = sheet.convert("RGBA")
            c = meta["sheet"]
            index = index if index >= 0 else meta["frameCount"] + index
            x, y = (index % c["columns"]) * c["cellWidth"], (index // c["columns"]) * c["cellHeight"]
            return sheet.crop((x, y, x + c["cellWidth"], y + c["cellHeight"]))

        def texture_frame(name, index):
            folder, meta = unpack(name)
            with open(os.path.join(folder, "tiles.tsv"), encoding="utf-8") as f:
                t = list(csv.DictReader(f, delimiter="	"))[index]
            tex = Image.open(os.path.join(folder, "texture_%03d.png" % int(t["texture"]))).convert("RGBA")
            ox, oy, w, h = (int(t[k]) for k in ("offsetX", "offsetY", "width", "height"))
            frame = Image.new("RGBA", (meta["width"], meta["height"]))
            frame.paste(tex.crop((ox, oy, ox + w, oy + h)), (int(t["x"]), int(t["y"])))
            return frame

        try:
            base = sprite_frame("450sbar", 0)
            sides = [sprite_frame("450side", i) for i in range(4)]
            icon, b498, b499 = texture_frame("455icon", 0), texture_frame("498", 0), texture_frame("499", 0)
            lines = {n: sprite_frame(n, -1) for n in ("463", "457", "458")}
        except Exception:
            return False
        if base.size != (1024, 50) or any(t.size != (106, 50) for t in sides):
            return False
        width, height = BAR_PREVIEW_WIDTH, 50
        strip = Image.new("RGBA", (width, height))

        def put(picture, cx, cy):   # centred on (cx, cy), as the engine draws a FRAME's picture
            _paste_clipped(strip, picture, cx - picture.width // 2, cy - picture.height // 2)

        cx = width // 2
        left = cx - 512
        first = True
        while left > 0:   # status_bar.cpp add_sides
            put(sides[1] if first else sides[0], left - 53, 25)
            left -= 106
            first = False
        right, first = cx + 512, True
        while right < width:
            put(sides[2] if first else sides[3], right + 53, 25)
            right += 106
            first = False
        put(base, cx, 25)
        x0, y0 = cx - 225, 50 - 25 - 2   # Player_ShowStateBar's fVar2, fVar3 (screen 3840 wide, the strip's rows)
        put(b498, x0 - 49, y0 + 8)
        put(b499, x0 - 11, y0 + 3)
        for i in range(1, 11):
            x = x0 + 41 * i
            put(lines["463"], x + 3, y0 + 22)
            put(lines["457"], x + 3, y0 + 21)
            put(lines["458"], x + 3, y0 + 24)
            put(icon, x, y0)
        flat = Image.new("RGB", strip.size, PREVIEW_KEY)
        body = strip.convert("RGB")
        px = body.load()
        for y in range(body.height):
            for x in range(body.width):
                if px[x, y] == PREVIEW_KEY:
                    px[x, y] = (247, 0, 247)
        flat.paste(body, (0, 0), strip.split()[3].point(lambda a: 255 if a >= 128 else 0))
        flat.save(output, "BMP")
        return True
    finally:
        shutil.rmtree(work, ignore_errors=True)


def _palette_rgba(image, key):
    """A palette image as RGBA, the palette index `key` transparent."""
    rgba = image.convert("RGBA")
    alpha = image.point(lambda i: 0 if i == key else 255, "L")
    rgba.putalpha(alpha)
    return rgba


def _paste_clipped(target, picture, x, y):
    box = (max(0, -x), max(0, -y), min(picture.width, target.width - x), min(picture.height, target.height - y))
    if box[0] < box[2] and box[1] < box[3]:
        target.alpha_composite(picture.crop(box), (x + box[0], y + box[1]))


def make_interface_pictures(game_folder, pictures, outputs):
    """Makes each enlarged picture of add_interface_rows: pictures[i] = (original, enlarged name, k) into
    outputs[i], from `game_folder` (the assembled game; a font of a language pack is made for every
    lang\\<code>\\ that has the original - the game opens the pack's copy of the bigger name too). A picture
    that cannot be enlarged is copied as it is, so every row has its file; LocoFix uses a scale only when
    all of its pictures really are that many times bigger. Returns the originals copied (not enlarged)."""
    import shutil
    copied = []
    for (original, name, k), output in zip(pictures, outputs):
        source = os.path.join(game_folder, original)
        try:
            if os.path.basename(name.replace("\\", "/")).lower() in _shadows:   # a font's dark copy
                darken_font(source, output, k)
            elif original.lower().endswith(".bmp"):
                enlarge_font(source, output, k)
            else:
                enlarge_vid(source, output + ".part", k, _crops.get(interface_picture(original, k).lower()))
                os.replace(output + ".part", output)
        except Exception:   # never stop the build: the original, which LocoFix sees as not enlarged
            if os.path.exists(output + ".part"):
                os.remove(output + ".part")
            if os.path.basename(name.replace("\\", "/")).lower() in _shadows:
                try:   # a shadow that could not be made: nothing drawn (all of it the transparent black)
                    from PIL import Image
                    Image.new("RGB", Image.open(source).size, (0, 0, 0)).save(output, "BMP")
                    continue
                except Exception:
                    pass
            if os.path.isfile(source):
                shutil.copyfile(source, output)
            copied.append(original)
    return copied


# The editor's icons (vid\939edit.vid, VID 939): the tools of LocoFix's editor bar that the
# state bar's atlas (vid\455icon.vid) has no icon for, made from the game's own sprites in
# the atlas' style - a 40 x 40 cell with the gold frame and the dark striped ground of the
# atlas' cells and the object in light grey. Frame: (what, the sprites drawn into the cell).
EDITOR_ICON = 40
EDITOR_ICON_ART = 34                    # the picture fits in this square of the cell
# How a picture is made smaller for an icon: the average of the pixels it covers (BOX). Lanczos, used
# before, rings at the sprites' hard mask edges: the transparent side gets a faint rim of the edge's colour
# pushed to full brightness, which the cell's dark ground showed as bright outlines round every object.
SHRINK = 4   # PIL.Image.BOX (Resampling.BOX), a number so the module still loads without Pillow
EDITOR_ICONS = ["select", "track", "mine", "fort", "semaphore_green", "semaphore_red", "decal",
                "push_line", "height", "crate", "palette", "paint", "water", "region", "settings", "view_wall"]
# the flat straight rails of vid\610.vid
RAIL_DIAGONAL, RAIL_HORIZONTAL = 2, 1         # the flat frames of shapes 2 and 1
ATLAS_BACKGROUND = 5                    # frame of 455icon.vid whose left columns are plain ground
ATLAS_CROSS, ATLAS_EXIT = 3, 1          # the cross (delete) and the green arrow (exit) of the atlas
ATLAS_NEXT = 6                          # the atlas' ">" (next)


def make_editor_icons(vid_folder, output):
    """Writes `output` (vid\\939edit.vid), a texture image like vid\\455icon.vid with one
    40 x 40 frame per EDITOR_ICONS entry, made from the images in `vid_folder` (the game's
    vid\\ folder): the cursor arrow (001curs), two rails (610),
    the fort (162), the mine (165), the semaphore in its green and red state (152), a bush (135)
    and the cross and the green arrow of the atlas (455icon). Returns False (and writes nothing)
    when one of them is not the image this expects."""
    import csv
    import json
    import shutil
    import tempfile
    from PIL import Image, ImageChops
    import map_tool

    work = tempfile.mkdtemp(prefix="editoricons_")
    try:
        def unpack(name):
            folder = os.path.join(work, name)
            path = os.path.join(vid_folder, name + ".vid")
            if not os.path.isfile(path):
                return None, None
            map_tool.unpack(path, folder)
            return folder, json.load(open(os.path.join(folder, "vid.json"), encoding="utf-8"))

        def sprite(name, frame):   # an RLE sprite frame as RGBA
            folder, meta = unpack(name)
            if not meta or meta["kind"] != "sprite" or frame >= meta["frameCount"]:
                return None
            sheet = Image.open(os.path.join(folder, "frames.png"))
            w, h = meta["width"], meta["height"]
            cols = meta["sheet"]["columns"]
            cell = (frame % cols * w, frame // cols * h, frame % cols * w + w, frame // cols * h + h)
            if sheet.mode == "P":
                with open(os.path.join(folder, "palette.tsv"), encoding="utf-8") as f:
                    palette = {int(r["index"]): (int(r["red"]), int(r["green"]), int(r["blue"]))
                               for r in csv.DictReader((l for l in f if not l.startswith("#")), delimiter="\t")}
                index = sheet.crop(cell)
                mask = None
                if os.path.isfile(os.path.join(folder, "mask.png")):
                    mask = Image.open(os.path.join(folder, "mask.png")).convert("L").crop(cell)
                out = Image.new("RGBA", index.size)
                src, dst = index.load(), out.load()
                for y in range(index.size[1]):
                    for x in range(index.size[0]):
                        i = src[x, y]
                        drawn = mask.getpixel((x, y)) if mask else i != meta.get("transparentIndex")
                        if drawn:
                            dst[x, y] = palette.get(i, (0, 0, 0)) + (255,)
                return out
            return sheet.convert("RGBA").crop(cell)

        def texture(name, frame):  # a one-tile texture frame as RGB
            folder, meta = unpack(name)
            if not meta or meta["kind"] != "texture" or frame >= meta["frameCount"]:
                return None
            with open(os.path.join(folder, "tiles.tsv"), encoding="utf-8") as f:
                t = list(csv.DictReader((l for l in f if not l.startswith("#")), delimiter="\t"))[frame]
            image = Image.open(os.path.join(folder, "texture_%03d.png" % int(t["texture"]))).convert("RGB")
            x, y = int(t["offsetX"]), int(t["offsetY"])
            return image.crop((x, y, x + int(t["width"]), y + int(t["height"])))

        atlas_meta = unpack("455icon")[1]
        if not atlas_meta or (atlas_meta["kind"], atlas_meta["width"], atlas_meta["height"]) != ("texture", 40, 40):
            return False
        cell_frame = texture("455icon", ATLAS_BACKGROUND)
        cross = texture("455icon", ATLAS_CROSS)
        exit_arrow = texture("455icon", ATLAS_EXIT)
        next_arrow = texture("455icon", ATLAS_NEXT)
        arrow = texture("001curs", 0)
        rail_diagonal, rail_horizontal = sprite("610", RAIL_DIAGONAL), sprite("610", RAIL_HORIZONTAL)
        fort = sprite("162", 0)
        mine = sprite("165", 0)
        green, red = sprite("152", 4), sprite("152", 12)   # STAND and STAND_OPEN, direction 4
        bush = sprite("135", 0)
        crate = sprite("169", 0)
        water = texture("204", 0)   # the light water's tile
        parts = [cell_frame, cross, exit_arrow, next_arrow, arrow, rail_diagonal, rail_horizontal, fort, mine, green, red, bush, crate,
                 water]
        if any(p is None for p in parts):
            return False

        # the cell: the gold frame of an atlas cell, inside it the ground of its left columns
        # (plain, the stripes run across) repeated
        size = EDITOR_ICON
        ground = cell_frame.copy()
        strip = cell_frame.crop((1, 1, 7, size - 1))
        for x in range(1, size - 1, strip.size[0]):
            ground.paste(strip.crop((0, 0, min(strip.size[0], size - 1 - x), strip.size[1])), (x, 1))

        def keyed(image):          # a texture picture on black: black is not drawn
            out = image.convert("RGBA")
            alpha = image.convert("L").point(lambda v: 255 if v > 24 else 0)
            out.putalpha(alpha)
            return out

        def pictogram(image):      # the white sign of an atlas cell, without its ground
            inner = image.crop((1, 1, size - 1, size - 1)).convert("RGBA")
            inner.putalpha(image.crop((1, 1, size - 1, size - 1)).convert("L").point(lambda v: 255 if v > 90 else 0))
            return inner

        def grey(image, keep=lambda r, g, b: False, gain=1.25):
            """The object in the atlas' light grey; pixels for which `keep` is true keep their
            colour (the semaphore's lamp)."""
            out = image.copy()
            px = out.load()
            for y in range(out.size[1]):
                for x in range(out.size[0]):
                    r, g, b, a = px[x, y]
                    if a and not keep(r, g, b):
                        v = min(255, int((0.299 * r + 0.587 * g + 0.114 * b) * gain + 12))
                        px[x, y] = (v, v, v, a)
            return out

        def fit(image, box=EDITOR_ICON_ART, grow=3.0):
            image = image.crop(image.getbbox())
            scale = min(box / image.size[0], box / image.size[1], grow)
            return image.resize((max(1, round(image.size[0] * scale)), max(1, round(image.size[1] * scale))),
                                SHRINK if scale < 1 else Image.NEAREST)

        def icon(*layers):         # pictures centred on the cell, the first at the bottom
            out = ground.copy().convert("RGBA")
            for picture in layers:
                out.alpha_composite(picture, ((size - picture.size[0]) // 2, (size - picture.size[1]) // 2))
            return out.convert("RGB")

        def middle(rail, span):    # the middle of a rail (the whole one is a thin line in a cell)
            out = rail.copy()
            l, t, r, b = out.getbbox()
            cx, cy = (l + r) // 2, (t + b) // 2
            return out.crop((cx - span // 2, cy - span // 2, cx + span // 2, cy + span // 2))

        lamp = lambda r, g, b: (g > r + 30 and g > b + 30) or (r > 150 and g < 90 and b < 90)
        track = fit(grey(middle(rail_diagonal, 48), gain=1.6), grow=1.0)
        line = fit(grey(middle(rail_horizontal, 48), gain=1.6), grow=1.0)
        # the green arrow of the atlas' exit button, without its gold plate, turned to the right
        exit_sign = exit_arrow.crop((1, 1, size - 1, size - 1)).convert("RGBA")
        px = exit_sign.load()
        for y in range(exit_sign.size[1]):
            for x in range(exit_sign.size[0]):
                r, g, b, _ = px[x, y]
                px[x, y] = (r, g, b, 255 if g > r + 40 and g > b + 40 else 0)
        exit_sign = fit(exit_sign.rotate(-90, expand=True), box=22)
        # the ground's height: the atlas' ">" turned up and down, side by side
        up = fit(pictogram(next_arrow).rotate(90, expand=True), box=16)
        down = fit(pictogram(next_arrow).rotate(-90, expand=True), box=16)
        arrows = Image.new("RGBA", (up.size[0] + down.size[0] + 2, max(up.size[1], down.size[1]) + 6))
        arrows.alpha_composite(up, (0, 0))
        arrows.alpha_composite(down, (up.size[0] + 2, 6))
        # all objects: four of them in the quarters of the cell
        quarters = Image.new("RGBA", (34, 34))
        for k, picture in enumerate([fit(grey(fort), box=16), fit(grey(bush), box=16), fit(grey(green, lamp, gain=0.95), box=16),
                                     fit(grey(crate, gain=1.1), box=16)]):
            quarters.alpha_composite(picture, (k % 2 * 18 + (16 - picture.size[0]) // 2, k // 2 * 18 + (16 - picture.size[1]) // 2))
        from PIL import ImageDraw
        # the ground's paint: a brush stroke in the atlas' light grey, round at its ends
        stroke = Image.new("RGBA", (34, 34))
        ImageDraw.Draw(stroke).line([(6, 27), (14, 14), (22, 18), (28, 7)], fill=(215, 215, 215, 255), width=7, joint="curve")
        for x, y in ((6, 27), (28, 7)):
            ImageDraw.Draw(stroke).ellipse((x - 3, y - 3, x + 3, y + 3), fill=(215, 215, 215, 255))
        # water: a round pool of the light water's own picture
        pool = water.convert("RGBA").resize((30, 22))
        pool_mask = Image.new("L", pool.size, 0)
        ImageDraw.Draw(pool_mask).ellipse((0, 0, pool.size[0] - 1, pool.size[1] - 1), fill=255)
        pool.putalpha(pool_mask)
        # a region: a dashed rectangle
        frame = Image.new("RGBA", (32, 24))
        d = ImageDraw.Draw(frame)
        for x in range(0, 32, 6):
            d.line([(x, 0), (min(31, x + 3), 0)], fill=(215, 215, 215, 255), width=2)
            d.line([(x, 23), (min(31, x + 3), 23)], fill=(215, 215, 215, 255), width=2)
        for y in range(0, 24, 6):
            d.line([(0, y), (0, min(23, y + 3))], fill=(215, 215, 215, 255), width=2)
            d.line([(31, y), (31, min(23, y + 3))], fill=(215, 215, 215, 255), width=2)
        # the mission's settings: a gear in the atlas' light grey - eight teeth round a ring with a hole
        import math
        gear = Image.new("RGBA", (32, 32))
        d = ImageDraw.Draw(gear)
        cx = cy = 15.5
        teeth = []
        for k in range(8):
            a = k * math.pi / 4
            for da, r in ((-0.22, 9.5), (-0.17, 14.5), (0.17, 14.5), (0.22, 9.5)):
                teeth.append((cx + r * math.cos(a + da), cy + r * math.sin(a + da)))
            d.polygon(teeth[-4:], fill=(215, 215, 215, 255))
        d.ellipse((cx - 11, cy - 11, cx + 11, cy + 11), fill=(215, 215, 215, 255))
        d.ellipse((cx - 4.5, cy - 4.5, cx + 4.5, cy + 4.5), fill=(0, 0, 0, 0))
        # a view wall: the editor's violet curtain - a broken line standing on the ground, its top dotted, square points
        wall = Image.new("RGBA", (34, 30))
        d = ImageDraw.Draw(wall)
        points = [(2, 25), (12, 15), (22, 22), (31, 10)]
        for (x0, y0), (x1, y1) in zip(points, points[1:]):
            d.polygon([(x0, y0), (x1, y1), (x1, y1 - 9), (x0, y0 - 9)], fill=(150, 90, 230, 150))
            for k in range(0, 10, 3):
                t = k / 9
                d.point((round(x0 + (x1 - x0) * t), round(y0 - 9 + (y1 - y0) * t)), fill=(225, 200, 255, 255))
        d.line(points, fill=(190, 130, 255, 255), width=2)
        for x, y in points:
            d.rectangle((x - 2, y - 2, x + 2, y + 2), fill=(245, 235, 255, 255), outline=(90, 40, 150, 255))
        icons = {
            "view_wall": icon(wall),
            "settings": icon(gear),
            "paint": icon(stroke),
            "water": icon(pool),
            "region": icon(frame),
            "select": icon(fit(keyed(arrow), box=30)),
            "track": icon(track),
            "mine": icon(fit(grey(mine))),
            "fort": icon(fit(grey(fort))),
            "semaphore_green": icon(fit(grey(green, lamp, gain=0.95))),
            "semaphore_red": icon(fit(grey(red, lamp, gain=0.95))),
            "decal": icon(fit(grey(bush))),
            "push_line": icon(line, exit_sign),
            "height": icon(arrows),
            "crate": icon(fit(grey(crate, gain=1.1))),
            "palette": icon(quarters),
        }

        # the texture: 6 cells a row, as the atlas
        columns = 256 // size
        sheet = Image.new("RGB", (256, 256))
        out = os.path.join(work, "out")
        os.makedirs(out)
        with open(os.path.join(out, "tiles.tsv"), "w", encoding="utf-8", newline="\n") as f:
            f.write("tile\tunknown_00\ttexture\toffsetX\toffsetY\twidth\theight\tx\ty\tnext\n")
            for k, name in enumerate(EDITOR_ICONS):
                x, y = k % columns * size, k // columns * size
                sheet.paste(icons[name], (x, y))
                f.write(f"{k}\t0x00000000\t0\t{x}\t{y}\t{size}\t{size}\t0\t0\t0\n")
        sheet.save(os.path.join(out, "texture_000.png"))
        meta = dict(atlas_meta, frameCount=len(EDITOR_ICONS), textures=1)
        with open(os.path.join(out, "vid.json"), "w", encoding="utf-8") as f:
            json.dump(meta, f, indent=2)
        map_tool.pack(out, output)
        return True
    finally:
        shutil.rmtree(work, ignore_errors=True)


# The editor's Bridges tool (vid\958bridges.vid, VID 958; LocoFix editor_edit.cpp, editor_bridges.cpp): a texture of
# 40 x 40 cells like the editor's icons. Frame 0 the tool's icon on the bar - two pieces of the arched bridge 776
# joined, in the atlas' style (its gold frame, dark striped ground, the object in light grey), lit green as the
# bar draws VID 939 (the gamma applied here: VID 958 itself is drawn as it is, for the row); frames 1-6 the
# bridges for the row (the palette's cell: the bridge's look across, in colour, fitted into the cell); frames
# 7 + bridge * 4 + look each bridge's four looks it chains, in editor_bridges.cpp's order (across, down to the
# right, up and down, up to the right) - BRIDGE_FRAMES lists the frame of each look, the same table.
BRIDGE_FRAMES = [("776", (0, 1, 2, 3)), ("777", (0, 1, 2, 3)), ("191", (2, 3, 0, 1)), ("907", (2, 3, 0, 1)),
                 ("906", (0, 1, 2, 3)), ("184", (1, 3, 0, 2))]
BRIDGE_ICON_STEP = 64   # the two pieces of the icon: the missions' step of 776 across (63.75)


def make_editor_bridges(vid_folder, output):
    """Writes `output` (vid\\958bridges.vid) from the bridges' images and vid\\455icon.vid in `vid_folder`.
    Returns False (and writes nothing) when one of them is missing or not the image this expects."""
    import json
    import shutil
    import tempfile
    from PIL import Image
    import map_tool

    work = tempfile.mkdtemp(prefix="bridges_")
    try:
        frames_dir = os.path.join(work, "frames")
        os.makedirs(frames_dir)
        background = _image_frame(os.path.join(vid_folder, "455icon.vid"), 5, frames_dir)
        if background is None or background.size != (EDITOR_ICON, EDITOR_ICON):
            return False
        size, art = EDITOR_ICON, EDITOR_ICON_ART
        ground = background.copy()
        strip = background.crop((1, 1, 7, size - 1))
        for x in range(1, size - 1, strip.size[0]):
            ground.paste(strip.crop((0, 0, min(strip.size[0], size - 1 - x), strip.size[1])), (x, 1))
        pictures = {}
        for nvid, looks in BRIDGE_FRAMES:
            for frame in looks:
                picture = _image_frame(os.path.join(vid_folder, nvid + ".vid"), frame, frames_dir)
                if picture is None or picture.getbbox() is None:
                    return False
                pictures[nvid, frame] = picture.crop(picture.getbbox())

        def fit(picture, box=art, grow=2.0):
            scale = min(box / picture.size[0], box / picture.size[1], grow)
            return picture.resize((max(1, round(picture.size[0] * scale)), max(1, round(picture.size[1] * scale))),
                                  SHRINK if scale < 1 else Image.NEAREST)

        def cell(picture):
            out = ground.copy().convert("RGBA")
            out.alpha_composite(picture, ((size - picture.size[0]) // 2, (size - picture.size[1]) // 2))
            return out.convert("RGB")

        def grey(picture, gain=1.25):   # the atlas' light grey, as make_editor_icons' objects
            out = picture.copy()
            px = out.load()
            for y in range(out.size[1]):
                for x in range(out.size[0]):
                    r, g, b, a = px[x, y]
                    if a:
                        v = min(255, int((0.299 * r + 0.587 * g + 0.114 * b) * gain + 12))
                        px[x, y] = (v, v, v, a)
            return out

        arch = _image_frame(os.path.join(vid_folder, "776.vid"), 0, frames_dir)
        pair = Image.new("RGBA", (arch.size[0] + BRIDGE_ICON_STEP, arch.size[1]))
        pair.alpha_composite(arch, (0, 0))
        pair.alpha_composite(arch, (BRIDGE_ICON_STEP, 0))
        pair = pair.crop(pair.getbbox())
        # the bar's icon lit as the bar's others are drawn (LocoFix set_army_gammas gives VIDs 455 and 939 the
        # game's MENU_GAMMA 0x1FF351: red - 63, green + 25, blue - 162); VID 958 keeps its own colours for the row
        lit = cell(fit(grey(pair), grow=1.0))
        r, g, b = lit.split()
        cells = [Image.merge("RGB", (r.point(lambda v: max(0, v - 63)), g.point(lambda v: min(255, v + 25)),
                                     b.point(lambda v: max(0, v - 162))))]
        cells += [cell(fit(pictures[nvid, looks[0]])) for nvid, looks in BRIDGE_FRAMES]
        cells += [cell(fit(pictures[nvid, frame])) for nvid, looks in BRIDGE_FRAMES for frame in looks]

        atlas = os.path.join(work, "atlas")
        os.makedirs(atlas)
        columns = 256 // size
        if len(cells) > columns * columns:
            return False
        sheet = Image.new("RGB", (256, 256))
        with open(os.path.join(atlas, "tiles.tsv"), "w", encoding="utf-8", newline="\n") as f:
            f.write("tile\tunknown_00\ttexture\toffsetX\toffsetY\twidth\theight\tx\ty\tnext\n")
            for k, c in enumerate(cells):
                x, y = k % columns * size, k // columns * size
                sheet.paste(c, (x, y))
                f.write(f"{k}\t0x00000000\t0\t{x}\t{y}\t{size}\t{size}\t0\t0\t0\n")
        sheet.save(os.path.join(atlas, "texture_000.png"))
        meta = {"chunks": ["HEAD", "SURF", "DATA"], "imageFlags": "0x21", "frameSpeed": 71,
                "frameCount": len(cells), "width": size, "height": size, "kind": "texture",
                "textures": 1, "ground": False}
        with open(os.path.join(atlas, "vid.json"), "w", encoding="utf-8") as f:
            json.dump(meta, f, indent=2)
        map_tool.pack(atlas, output)
        return True
    finally:
        shutil.rmtree(work, ignore_errors=True)


# The editor's two buttons in the round sockets at the left end of the bar, where the game puts
# its pause button (VID 498, 25 px) and its "up to the menu" button (VID 499, 38 px): the same
# discs with another sign - "?" (the editor's help) on the small one and three bars (the
# editor's menu) on the big one. Each image has the two frames of its model, lit and dark.
EDITOR_BUTTONS = [("498", "help", 0.33), ("499", "menu", 0.35)]   # model, name, sign area
BUTTON_SIGNS = {
    "help": [".####.",
             "##..##",
             "....##",
             "...##.",
             "..##..",
             "..##..",
             "......",
             "..##..",
             "..##.."],
    "menu": ["################",
             "################",
             "################",
             "................",
             "................",
             "................",
             "################",
             "################",
             "################",
             "................",
             "................",
             "................",
             "################",
             "################",
             "################"],
}


# The editor's palette (editor_edit.cpp): every object kind the missions use, grouped by theme,
# listed in game/editor/palette.tsv. make_editor_palette writes the game's copy of the list with
# each object's icon frame and, for a unit, the state (behave, build list) of the first one on the
# missions' maps - an object the editor places takes it, as map_tool.py place does - and the icons:
# vid\944pal.vid (VID 944), a texture image of 40 x 40 cells, six a row in 256 x 256 textures, each
# the atlas' dark cell with the object's own picture (frame 0 or PALETTE_ICON_FRAME's, in colour) fitted into it, an effect that draws
# nothing what it makes (effect_cell, EFFECT_SOURCES); an object listed in several groups has one cell. The first
# frames are the Track tool's kinds of rail and the Water tool's kinds (RAIL_ICON_KINDS, WATER_ICON_KINDS). The group DECALS_GROUP must list every decal of objects.res
# (spriteClass 8) once: it is the list the editor's Decals tool works from.
PALETTE_UNIT_CLASSES = {"UNIT", "BUILDING", "AVIA", "CIV_ROBOT", "ENGINE", "DEPO", "CREATURE", "BALLOON"}
VEHICLE_GROUP = "GroupTrain"   # the groups of the vehicles palette (the cars, ENGINE)
DECALS_GROUP = "GroupDecals"   # the group that lists every decal (spriteClass 8): the Decals tool's row and the palette share it
# cars whose state bar icon is another car's: the explosive tank (56, the oil tank's sprite) has the
# passenger car's icon 31 in objects.res (its weapon 32), so the two showed the same picture - it gets
# its own sprite, as a car without an icon does
STATE_BAR_ICON_NOT_ITS_OWN = {"56"}
# objects whose icon is another frame than 0: the pumpkin (545) grows through its 30 frames of STAND from a bud a few
# pixels wide, so the icon shows it grown (frame 29)
PALETTE_ICON_FRAME = {"545": 29}


def palette_looks(text, nvid=""):
    """A palette row's looks column ("0-3 of 8 half", "1,3,5 of 16"): (the looks in turning order, the VID's number of
    looks, half a turn) - the looks of one kind of a VID whose looks are two different things -, or None when empty.
    The game's copy has it as "<looks>/<n>[h]" ("0,1,2,3/8h"; editor_panel.cpp load_palette)."""
    text = (text or "").strip()
    if not text:
        return None
    import re
    m = re.fullmatch(r"([\d,\- ]+?)\s+of\s+(\d+)(\s+half)?", text)
    if not m:
        sys.exit(f"palette.tsv: VID {nvid}: looks '{text}' - expected e.g. '0-3 of 8 half' or '1,3,5 of 16'")
    looks = []
    for part in m.group(1).replace(" ", "").split(","):
        a, _, b = part.partition("-")
        looks += list(range(int(a), int(b) + 1)) if b else [int(a)]
    count = int(m.group(2))
    if len(set(looks)) != len(looks) or any(k < 0 or k >= count for k in looks):
        sys.exit(f"palette.tsv: VID {nvid}: looks '{text}' - each look once, below {count}")
    return looks, count, bool(m.group(3))


def _image_frame(path, frame, work):
    """Frame `frame` of the image file `path` as RGBA - a sprite's (following a frame that reuses
    another) or a one-tile texture's (black not drawn) - or None."""
    import csv
    import json
    from PIL import Image
    import map_tool
    if not os.path.isfile(path):
        return None
    folder = os.path.join(work, "img%d" % len(os.listdir(work)))
    try:
        map_tool.unpack(path, folder)
    except Exception:   # an image the tool cannot read: no icon
        return None
    meta = json.load(open(os.path.join(folder, "vid.json"), encoding="utf-8"))

    def table(name):
        with open(os.path.join(folder, name), encoding="utf-8") as f:
            return list(csv.DictReader((l for l in f if not l.startswith("#")), delimiter="\t"))
    if meta["kind"] == "sprite":
        rows = table("frames.tsv")
        seen = set()
        while frame < len(rows) and rows[frame]["reference"].strip() and frame not in seen:
            seen.add(frame)
            frame = int(rows[frame]["reference"])
        if frame >= meta["frameCount"]:
            return None
        sheet = Image.open(os.path.join(folder, "frames.png"))
        w, h, cols = meta["width"], meta["height"], meta["sheet"]["columns"]
        cell = (frame % cols * w, frame // cols * h, frame % cols * w + w, frame // cols * h + h)
        if sheet.mode != "P":
            return sheet.convert("RGBA").crop(cell)
        palette = {int(r["index"]): (int(r["red"]), int(r["green"]), int(r["blue"])) for r in table("palette.tsv")}
        index = sheet.crop(cell)
        mask = None
        if os.path.isfile(os.path.join(folder, "mask.png")):
            mask = Image.open(os.path.join(folder, "mask.png")).convert("L").crop(cell)
        out = Image.new("RGBA", index.size)
        src, dst = index.load(), out.load()
        for y in range(index.size[1]):
            for x in range(index.size[0]):
                i = src[x, y]
                if (mask.getpixel((x, y)) if mask else i != meta.get("transparentIndex")):
                    dst[x, y] = palette.get(i, (0, 0, 0)) + (255,)
        return out
    if meta["kind"] == "texture" and not meta.get("ground"):
        rows = table("tiles.tsv")
        if frame >= len(rows):
            return None
        t = rows[frame]
        name = os.path.join(folder, "texture_%03d.png" % int(t["texture"]))
        if not os.path.isfile(name):
            return None
        image = Image.open(name).convert("RGB")
        x, y = int(t["offsetX"]), int(t["offsetY"])
        part = image.crop((x, y, x + int(t["width"]), y + int(t["height"]))).convert("RGBA")
        part.putalpha(part.convert("L").point(lambda v: 255 if v > 24 else 0))
        return part
    return None


# The atlas' first frames, before the objects' icons (editor_edit.cpp takes them by their place): the Track tool's
# kinds of rail in its row's order (RAIL_KINDS there), the Water tool's kinds (WATER_KINDS there) and what the Track
# tool's UNDER IT lays (under_icon there). A rail kind's icon is the middle of its straight across (frame
# RAIL_ICON_FRAME of its 37), RAIL_ICON_SPAN px square around the middle of the intact kind's rails (so a destroyed one
# shows its break in the same place), fitted into the cell's inside: a straight piece of track running out of the cell
# at both sides, the destroyed kinds broken in the middle - the rails alone, what goes under them is UNDER IT's (until
# 2026-11-30 the swamp rails stood on their wooden supports here). An UNDER IT icon is the four gravel beds and the swamp's
# wooden supports (UNDER_ICON_KINDS: the VID and how far down the screen it is drawn under the rail) with a short piece
# of plain rail lying on it, UNDER_ICON_SPAN px square around the rail's middle and half that depth below it, fitted into
# the cell: a bed with the rail across its middle (the decal's top centred on the rail, as the band of gravel in play;
# the editor draws the object 18 lower, where it lies), the supports 25 under a plain rail as the editor lays them.
# A water kind's icon is the middle WATER_ICON_SPAN px of its tile's first frame, filling the cell's inside.
RAIL_ICON_KINDS = ((610, 610), (600, 600), (611, 610), (601, 600), (613, 613), (614, 613))   # (VID, intact VID)
WATER_ICON_KINDS = (204, 199, 205, 229, 293)
UNDER_ICON_KINDS = ((612, 0), (615, 0), (616, 0), (617, 0), (602, 25))   # (VID, px under the rail on the screen)
UNDER_ICON_RAIL = 610
RAIL_ICON_FRAME, RAIL_ICON_SPAN, UNDER_ICON_SPAN, WATER_ICON_SPAN = 1, 54, 64, 80
# The effects that draw nothing on a held level (a generator's picture is vid\generator.vid, or empty.vid): their
# icon is what they make, from the player's own pictures - the particle the generator puts out (the child of its
# STAND or DEATH animation in objects.res, followed while it draws nothing), at its liveliest frame (the most
# light), fitted into the cell; the VID stays in a corner, small. EFFECT_SOURCES names the source where the data
# does not: what a script makes (ai_default_event.lgc: F505_0 the polar bears 511-513, F506_14 the fireflies
# 507), the fireworks' sparks (their link VIDs 580 / 581, the sparks themselves are empty.vid) and the sparks of
# 520 / 101, drawn as many (a column, a fountain). The lights 311, 365 and 555 (a colour VID: the engine lights the
# ground round them) are a soft round light of their colour. What makes only a sound (510) or nothing to see on
# purpose (87, 99), and the regions, keep the mark (no_picture_cell).
EFFECT_SOURCES = {505: ("bear", 511), 506: ("best", 507), 550: ("burst", 580), 552: ("burst", 581),
                  520: ("column", 366), 101: ("fountain", 366), 421: ("funnel", 420)}
EFFECT_NO_PICTURE = {510, 87, 99}
EFFECT_MARK = (0x40, 0xd8, 0xff)   # the generator's mark's cyan (editor_edit.cpp draw_regions): the VID's colour


def _vid_frames(path, work):
    """(kind, frames, colours) of an image file: every frame as RGBA - a sprite's with its mask, a texture's as it
    is (alpha 255 where it has none: a picture on black, drawn adding light) - or a colour VID's colours; None when
    the file cannot be read."""
    import csv
    import json
    from PIL import Image
    import map_tool
    if not os.path.isfile(path):
        return None
    folder = os.path.join(work, "frames%d" % len(os.listdir(work)))
    try:
        map_tool.unpack(path, folder)
    except Exception:
        return None
    meta = json.load(open(os.path.join(folder, "vid.json"), encoding="utf-8"))

    def table(name):
        with open(os.path.join(folder, name), encoding="utf-8") as f:
            return list(csv.DictReader((l for l in f if not l.startswith("#")), delimiter="\t"))
    if meta["kind"] == "color":
        return "color", [], [int(r["color"], 16) & 0xffffff for r in table("colors.tsv")]
    if meta["kind"] == "sprite":
        return "sprite", [_image_frame(path, k, work) for k in range(meta["frameCount"])], []
    if meta["kind"] == "texture" and not meta.get("ground"):
        sheets, frames = {}, []
        for t in table("tiles.tsv"):
            k, name = int(t["texture"]), os.path.join(folder, "texture_%03d.png" % int(t["texture"]))
            if k not in sheets:
                sheets[k] = Image.open(name) if os.path.isfile(name) else None
            if sheets[k] is None:   # an empty picture (generator.vid)
                frames.append(None)
                continue
            x, y = int(t["offsetX"]), int(t["offsetY"])
            frames.append(sheets[k].crop((x, y, x + int(t["width"]), y + int(t["height"]))).convert("RGBA"))
        return "texture", frames, []
    return None


def _light(image):
    """How much light a frame gives (its pixels' brightness times their alpha)."""
    from PIL import ImageStat
    return ImageStat.Stat(image.convert("RGB").convert("L")).sum[0] * ImageStat.Stat(image.getchannel("A")).mean[0] / 255


def _tiny_number(cell, number, colour, right, bottom):
    """The VID in the cell's corner in digits 3 x 5 px of our own (the lit font's 8 x 13 would cover the picture)."""
    digits = {"0": "111101101101111", "1": "010110010010111", "2": "111001111100111", "3": "111001111001111",
              "4": "101101111001001", "5": "111100111001111", "6": "111100111101111", "7": "111001010010010",
              "8": "111101111101111", "9": "111101111001111"}
    px = cell.load()
    x0 = right - 4 * len(number) + 1
    for d, c in ((1, (0, 0, 0)), (0, colour)):   # a dark shadow under it first
        for n, ch in enumerate(number):
            for k, bit in enumerate(digits.get(ch, "")):
                x, y = x0 + n * 4 + k % 3 + d, bottom - 4 + k // 3 + d
                if bit == "1" and 0 <= x < cell.size[0] and 0 <= y < cell.size[1]:
                    px[x, y] = c + (255,) if cell.mode == "RGBA" else c


def make_editor_palette(game_folder, palette_tsv, output_tsv, output_vid):
    """Writes `output_tsv` (the game's editor\\palette.tsv) and `output_vid` (vid\\944pal.vid) from
    the repository's `palette_tsv`, with the images and maps of `game_folder` (the Steam game).
    Returns the number of objects, 0 when the atlas cannot be made."""
    import csv
    import json
    import shutil
    import tempfile
    from PIL import Image
    import map_tool
    import res_tool

    with open(palette_tsv, encoding="utf-8") as f:
        rows = list(csv.DictReader((l for l in f if not l.startswith("#")), delimiter="\t"))
    tables = res_tool.read_tables(open(os.path.join(game_folder, "objects.res"), "rb").read())
    objects = {r["nvid"]: r for r in tables["objects"]}
    # the state of a unit: the first one of the missions' maps
    units = {r["nvid"] for r in rows if res_tool.class_name(objects.get(r["nvid"], {}).get("spriteClass", "")) in PALETTE_UNIT_CLASSES}
    state = {}
    info = map_tool.object_info(os.path.join(game_folder, "objects.res"))
    for n in range(1, 21):
        path = os.path.join(game_folder, "maps", "l%02d" % n, "l%02d.map" % n)
        if len(state) == len(units) or not os.path.isfile(path):
            continue
        model = map_tool.read_map(open(path, "rb").read(), info)
        for o in model.get("objects", []):
            if o["nvid"] in units and o["nvid"] not in state:
                state[o["nvid"]] = (o["behave"].strip(), o["items"].strip())
    work = tempfile.mkdtemp(prefix="palette_")
    try:
        atlas = os.path.join(work, "atlas")
        frames_dir = os.path.join(work, "frames")
        os.makedirs(frames_dir)
        # the cell: as the editor's own icons, the gold frame and dark ground of an atlas cell
        icon_vid = os.path.join(game_folder, "vid", "455icon.vid")
        background = _image_frame(icon_vid, 5, frames_dir)
        if background is None:
            return 0
        size, art = EDITOR_ICON, EDITOR_ICON_ART
        ground = background.copy()
        strip = background.crop((1, 1, 7, size - 1))
        for x in range(1, size - 1, strip.size[0]):
            ground.paste(strip.crop((0, 0, min(strip.size[0], size - 1 - x), strip.size[1])), (x, 1))
        weapons = {w["index"]: w for w in tables["weapons"]}
        anims = {}
        for a in tables["animations"]:
            anims.setdefault(a["nvid"], []).append(a)

        def inside(picture):   # a picture filling the cell's inside (the gold frame round it), as it is
            cell = ground.copy().convert("RGBA")
            cell.alpha_composite(picture.convert("RGBA"), (1, 1))
            return cell.convert("RGB")

        def straight(nvid):   # an object's straight across (the rails' frame: the beds and the supports have their 37 too)
            o = objects.get(str(nvid))
            return _image_frame(os.path.join(game_folder, o["imageFile"]), RAIL_ICON_FRAME, frames_dir) if o else None

        def rail_picture(nvid, under=None):   # the rail's straight across; `under` (VID, depth): with that under it, as laid
            rail = straight(nvid)
            below = straight(under[0]) if rail is not None and under else None
            if below is None:
                return rail
            depth = under[1]
            out = Image.new("RGBA", (max(rail.size[0], below.size[0]), max(rail.size[1], below.size[1] + depth)))
            out.alpha_composite(below, (0, depth))   # a picture `depth` lower on the screen: the object that much under it
            out.alpha_composite(rail)
            return out

        def rail_cell(nvid, intact, under=None):
            picture, middle = rail_picture(nvid, under), rail_picture(intact, under)
            if picture is None or middle is None or middle.getbbox() is None:
                return ground.copy().convert("RGB")
            l, t, r, b = middle.getbbox()
            cx, cy, h = (l + r) // 2, (t + b) // 2, RAIL_ICON_SPAN // 2
            if under:   # around the rail's own middle and half the way down to what is under it
                l, t, r, b = straight(intact).getbbox()
                cx, cy, h = (l + r) // 2, (t + b) // 2 + under[1] // 2, UNDER_ICON_SPAN // 2
            return inside(picture.crop((cx - h, cy - h, cx + h, cy + h)).resize((size - 2, size - 2), SHRINK))

        def water_cell(nvid):
            o = objects.get(str(nvid))
            got = _vid_frames(os.path.join(game_folder, o["imageFile"]), frames_dir) if o else None
            if not got or not got[1]:
                return ground.copy().convert("RGB")
            tile = got[1][0].convert("RGB")
            l, t = (tile.size[0] - WATER_ICON_SPAN) // 2, (tile.size[1] - WATER_ICON_SPAN) // 2
            return inside(tile.crop((l, t, l + WATER_ICON_SPAN, t + WATER_ICON_SPAN)).resize((size - 2, size - 2), SHRINK))

        def draws_nothing(o):
            return os.path.basename(o["imageFile"]).lower() in ("generator.vid", "empty.vid", "emptfast.vid")

        def effect_source(nvid):
            """(how, the object whose picture shows it) of an effect, or None."""
            if int(nvid) in EFFECT_SOURCES:
                how, source = EFFECT_SOURCES[int(nvid)]
                return how, str(source)
            seen, n = set(), nvid
            while n in objects and n not in seen and draws_nothing(objects[n]):
                seen.add(n)
                children = [a["childNvid"] for a in anims.get(n, []) if a["anim"] in ("STAND", "DEATH") and a["childNvid"] not in ("", "0")]
                if not children:
                    return None
                n = str(abs(int(children[0])))
            return ("best", n) if n in objects and n not in seen else None

        def effect_cell(nvid):
            """The icon of an effect that draws nothing on a held level, or None."""
            import math
            from PIL import ImageChops, ImageDraw
            o = objects.get(nvid)
            if not o or int(nvid) in EFFECT_NO_PICTURE or res_tool.class_name(o["spriteClass"]) == "REGION":
                return None
            got = _vid_frames(os.path.join(game_folder, o["imageFile"]), frames_dir)
            if got and got[0] == "color" and got[2]:   # a light: a soft round light of its colour
                c = got[2][0]
                r, g, b = (c >> 16) & 255, (c >> 8) & 255, c & 255
                picture = Image.new("RGB", (34, 34))
                d = ImageDraw.Draw(picture)
                for k in range(17, 0, -1):
                    f = (1 - k / 17.0) ** 1.6
                    d.ellipse((17 - k, 17 - k, 17 + k, 17 + k), fill=(int(r * f), int(g * f), int(b * f)))
                additive = True
            else:
                source = effect_source(nvid)
                if not source:
                    return None
                how, n = source
                got = _vid_frames(os.path.join(game_folder, objects[n]["imageFile"]), frames_dir)
                frames = [f for f in (got[1] if got else []) if f is not None and f.getbbox()]
                if not frames:
                    return None
                additive = got[0] == "texture"
                if additive:   # on black, as the engine adds it to the scene: its colour times its alpha
                    frames = [Image.composite(f.convert("RGB"), Image.new("RGB", f.size), f.getchannel("A")) for f in frames]
                if how in ("burst", "column", "fountain"):   # many sparks: the frames scattered in the effect's shape
                    canvas = Image.new("RGB", (80, 80) if how == "burst" else (40, 40))   # the fireworks' sparks are 7 px, the others' 3
                    spots = {"burst": [(40 + r * math.cos(a * math.pi / 12), 40 + r * math.sin(a * math.pi / 12))
                                       for r in (16, 34) for a in range(0, 24, 1 if r > 20 else 2)],
                             "column": [(20 + (k * 7 % 5) - 2, 37 - k * 2.2) for k in range(16)],
                             "fountain": [(20 + 17 * math.sin(a / 8.0) * (k % 3 + 2) / 4, 37 - 30 * math.cos(a / 8.0) * (k % 3 + 2) / 4)
                                          for k, a in enumerate(range(-10, 11))]}[how]
                    for k, (x, y) in enumerate(spots):
                        spark = frames[(k * 7 + 3) % len(frames)].convert("RGB")
                        layer = Image.new("RGB", canvas.size)
                        layer.paste(spark, (int(x - spark.size[0] / 2), int(y - spark.size[1] / 2)))
                        canvas = ImageChops.add(canvas, layer)
                    picture, additive = canvas, True
                elif how == "funnel":   # the tornado: its parts one above another, wider up (as it stands on the map)
                    parts = frames[8:34:4]
                    width = max(f.size[0] for f in parts)
                    canvas = Image.new("RGB", (width, 24 * len(parts) + max(f.size[1] for f in parts)))
                    for k, f in enumerate(parts):
                        layer = Image.new("RGB", canvas.size)
                        layer.paste(f, ((width - f.size[0]) // 2, canvas.size[1] - f.size[1] - 24 * k))
                        canvas = ImageChops.add(canvas, layer)
                    picture = canvas
                elif how == "bear":   # risen the highest: the most of it seen
                    picture = max(frames, key=lambda f: f.getchannel("A").point(lambda v: 255 if v else 0).histogram()[255])
                else:   # the liveliest frame: the most light
                    picture = max(frames, key=_light if not additive else lambda f: _light(f.convert("RGBA")))
                if additive:   # a dark smoke on the dark cell: as light as a light one (its shape and shades kept)
                    from PIL import ImageStat
                    top = max(1, ImageStat.Stat(picture.convert("L")).extrema[0][1])
                    if top < 200:
                        picture = picture.point(lambda v: min(255, int(v * 200 / top)))
            lit = picture.convert("L").point(lambda v: 255 if v > 10 else 0) if additive else picture.getchannel("A")
            box = lit.getbbox()
            if not box:
                return None
            picture = picture.crop(box)
            scale = min(art / picture.size[0], art / picture.size[1], 2.0)
            picture = picture.resize((max(1, round(picture.size[0] * scale)), max(1, round(picture.size[1] * scale))),
                                     SHRINK if scale < 1 else Image.NEAREST)
            cell = ground.copy().convert("RGB")
            at = ((size - picture.size[0]) // 2, (size - picture.size[1]) // 2)
            if additive:
                layer = Image.new("RGB", cell.size)
                layer.paste(picture.convert("RGB"), at)
                cell = ImageChops.add(cell, layer)
            else:
                cell = cell.convert("RGBA")
                cell.alpha_composite(picture.convert("RGBA"), at)
                cell = cell.convert("RGB")
            _tiny_number(cell, nvid, EFFECT_MARK, size - 3, size - 3)
            return cell

        def state_bar_icon(o):
            """A car's icon of the state bar's atlas: its turret's weapon iconFrame, else its own;
            None when that is 0 or an empty cell."""
            frame = 0
            turret = objects.get(o.get("linkNvid", "0")) if o.get("linkNvid", "0") != "0" else None
            for source in (turret, o):
                if source and frame == 0:
                    frame = int(weapons.get(source["weaponIndex"], {}).get("iconFrame", "0"))
            if frame <= 0:
                return None
            icon = _image_frame(icon_vid, frame, frames_dir)
            if icon is None or icon.size != background.size:
                return None
            from PIL import ImageStat
            inner = icon.convert("L").crop((4, 4, size - 4, size - 4))   # a flat cell (the stone's 29) is no icon
            return icon.convert("RGB") if ImageStat.Stat(inner).stddev[0] > 12 else None

        # the DECORATIONS group is the one list of the decals (the Decals tool's row and the palette
        # read it): every spriteClass 8 object of objects.res once, nothing else
        decals = [o["nvid"] for o in tables["objects"] if res_tool.class_name(o["spriteClass"]) == "8"]
        in_group = [r["nvid"] for r in rows if r["group"] == DECALS_GROUP]
        if sorted(in_group) != sorted(decals):
            sys.exit(f"{palette_tsv}: {DECALS_GROUP} must list every decal of objects.res once - "
                     f"missing {[n for n in decals if n not in in_group]}, not decals or listed twice "
                     f"{[n for n in in_group if n not in decals or in_group.count(n) > 1]}")

        def cell_of(r):
            o = objects.get(r["nvid"])
            if o and r["group"].startswith(VEHICLE_GROUP) and r["nvid"] not in STATE_BAR_ICON_NOT_ITS_OWN:   # a car: the state bar's own icon
                icon = state_bar_icon(o)
                if icon is not None:
                    return icon
            frame = PALETTE_ICON_FRAME.get(r["nvid"], 0)
            kind = palette_looks(r.get("looks"), r["nvid"])
            if kind and o:   # one kind of a VID of two: its own first look (STAND comes first, each look `frames` long)
                stand = next((int(a["frames"]) for a in anims.get(r["nvid"], []) if a["anim"] == "STAND"), 1)
                frame = kind[0][0] * max(1, stand)
            picture = _image_frame(os.path.join(game_folder, o["imageFile"]), frame, frames_dir) if o else None
            cell = ground.copy().convert("RGBA")
            box = picture.getbbox() if picture is not None else None
            if box:
                picture = picture.crop(box)
                scale = min(art / picture.size[0], art / picture.size[1], 2.0)
                picture = picture.resize((max(1, round(picture.size[0] * scale)), max(1, round(picture.size[1] * scale))),
                                         SHRINK if scale < 1 else Image.NEAREST)
                cell.alpha_composite(picture, ((size - picture.size[0]) // 2, (size - picture.size[1]) // 2))
            else:   # nothing to draw: what the effect makes, else the editor's mark of such an object and its VID
                effect = effect_cell(r["nvid"])
                if effect is not None:
                    return effect
                no_picture_cell(cell, r["nvid"], o is not None and res_tool.class_name(o["spriteClass"]) == "REGION")
            return cell.convert("RGB")

        lit_font = os.path.join(game_folder, "fonts", "font8x13light.bmp")
        font = Image.open(lit_font).convert("RGB") if os.path.isfile(lit_font) else None

        def no_picture_cell(cell, number, region):
            """What the editor shows of an object that draws nothing on a held level (editor_edit.cpp draw_regions):
            a generator's mark (a dark rim, cyan, a dark middle) enlarged, a region's dashed white frame; under it
            the VID in the lit menu font."""
            from PIL import ImageDraw
            d = ImageDraw.Draw(cell)
            cx, cy = size // 2, 13
            if region:
                for u in range(cx - 12, cx + 12, 4):
                    d.line((u, cy - 8, u + 1, cy - 8), fill=(255, 255, 255, 255))
                    d.line((u, cy + 7, u + 1, cy + 7), fill=(255, 255, 255, 255))
                for u in range(cy - 8, cy + 8, 4):
                    d.line((cx - 12, u, cx - 12, u + 1), fill=(255, 255, 255, 255))
                    d.line((cx + 11, u, cx + 11, u + 1), fill=(255, 255, 255, 255))
            else:
                d.rectangle((cx - 8, cy - 8, cx + 8, cy + 8), fill=(0, 0, 0, 255))
                d.rectangle((cx - 6, cy - 6, cx + 6, cy + 6), fill=(0x40, 0xd8, 0xff, 255))
                d.rectangle((cx - 2, cy - 2, cx + 2, cy + 2), fill=(0x00, 0x20, 0x30, 255))
            if font is None:
                return
            w, h = font.size[0] // 16, font.size[1] // 16   # a cell; its last column and row are the grid's lines
            x = (size - (w - 1) * len(number)) // 2
            for ch in number:
                c = ord(ch)
                glyph = font.crop((c % 16 * w, c // 16 * h, c % 16 * w + w - 1, c // 16 * h + h - 1)).convert("RGBA")
                glyph.putalpha(glyph.convert("L").point(lambda v: 255 if v > 24 else 0))
                cell.alpha_composite(glyph, (x, cy + 10))
                x += w - 1

        frames = {}   # nvid -> its cell: an object listed in several groups (a decal under its terrain and under DECORATIONS) has one icon
        # first the kinds of rail and of water, then UNDER IT's (RAIL_ICON_KINDS, WATER_ICON_KINDS, UNDER_ICON_KINDS)
        cells = ([rail_cell(n, intact) for n, intact in RAIL_ICON_KINDS] + [water_cell(n) for n in WATER_ICON_KINDS] +
                 [rail_cell(UNDER_ICON_RAIL, UNDER_ICON_RAIL, under) for under in UNDER_ICON_KINDS])
        # a VID's kinds (palette_looks): their rows' looks together are the VID's, each look in one kind at most
        kinds = {}
        for r in rows:
            kind = palette_looks(r.get("looks"), r["nvid"])
            if not kind:
                continue
            o = objects.get(r["nvid"])
            if not o or int(o["nDir"]) != kind[1]:
                sys.exit(f"{palette_tsv}: VID {r['nvid']}: looks of {kind[1]}, objects.res has {o['nDir'] if o else 'no such VID'}")
            seen = kinds.setdefault(r["nvid"], [])
            if set(seen) & set(kind[0]):
                sys.exit(f"{palette_tsv}: VID {r['nvid']}: a look in two kinds")
            seen += kind[0]
        cell_key = lambda r: (r["nvid"], (r.get("looks") or "").strip())
        for r in rows:
            if cell_key(r) not in frames:
                frames[cell_key(r)] = len(cells)
                cells.append(cell_of(r))
        per_texture = (256 // size) ** 2
        textures = (len(cells) + per_texture - 1) // per_texture
        os.makedirs(atlas)
        with open(os.path.join(atlas, "tiles.tsv"), "w", encoding="utf-8", newline="\n") as f:
            f.write("tile\tunknown_00\ttexture\toffsetX\toffsetY\twidth\theight\tx\ty\tnext\n")
            for k in range(len(cells)):
                i = k % per_texture
                f.write(f"{k}\t0x00000000\t{k // per_texture}\t{i % 6 * size}\t{i // 6 * size}\t{size}\t{size}\t0\t0\t0\n")
        for t in range(textures):
            sheet = Image.new("RGB", (256, 256))
            for i, cell in enumerate(cells[t * per_texture:(t + 1) * per_texture]):
                sheet.paste(cell, (i % 6 * size, i // 6 * size))
            sheet.save(os.path.join(atlas, "texture_%03d.png" % t))
        meta = {"chunks": ["HEAD", "SURF", "DATA"], "imageFlags": "0x21", "frameSpeed": 71,
                "frameCount": len(cells), "width": size, "height": size, "kind": "texture",
                "textures": textures, "ground": False}
        with open(os.path.join(atlas, "vid.json"), "w", encoding="utf-8") as f:
            json.dump(meta, f, indent=2)
        map_tool.pack(atlas, output_vid)
        os.makedirs(os.path.dirname(output_tsv), exist_ok=True)
        with open(output_tsv, "w", encoding="utf-8", newline="\n") as f:
            f.write("group\tnvid\tarmy\tkey\tenglish\tframe\tbehave\titems\tlooks\n")
            for r in rows:
                behave, items = state.get(r["nvid"], ("", ""))
                kind = palette_looks(r.get("looks"), r["nvid"])
                looks = "%s/%d%s" % (",".join(map(str, kind[0])), kind[1], "h" if kind[2] else "") if kind else ""
                f.write("\t".join([r["group"], r["nvid"], r["army"], r["key"], r["english"], str(frames[cell_key(r)]), behave,
                                   items, looks]) + "\n")
        return len(rows)
    finally:
        shutil.rmtree(work, ignore_errors=True)

def make_editor_buttons(vid_folder, help_output, menu_output):
    """Writes `help_output` (vid\\942help.vid) and `menu_output` (vid\\943menu.vid): the discs of
    vid\\498.vid and vid\\499.vid with their sign (pause, the arrow up) taken away and "?" or
    three bars drawn instead, in the colours of the old sign in both frames of the models (0
    dark, 1 lit: the green sign and ring). The place of the old sign is filled from the disc itself, turned by
    a quarter, a half or three quarters where that is not sign too, and the rest from its
    neighbours. Returns False (and writes nothing) when a model is not the image this expects."""
    import csv
    import json
    import shutil
    import tempfile
    from PIL import Image
    import map_tool

    work = tempfile.mkdtemp(prefix="editorbuttons_")
    try:
        made = {}
        for model, name, area in EDITOR_BUTTONS:
            path = os.path.join(vid_folder, model + ".vid")
            if not os.path.isfile(path):
                return False
            folder = os.path.join(work, name)
            map_tool.unpack(path, folder)
            meta = json.load(open(os.path.join(folder, "vid.json"), encoding="utf-8"))
            if meta["kind"] != "texture" or meta["frameCount"] != 2 or meta.get("textures") != 1:
                return False
            with open(os.path.join(folder, "tiles.tsv"), encoding="utf-8") as f:
                tiles = list(csv.DictReader((l for l in f if not l.startswith("#")), delimiter="\t"))
            sheet = Image.open(os.path.join(folder, "texture_000.png")).convert("RGBA")
            for frame, t in enumerate(tiles):
                x0, y0, w, h = (int(t[k]) for k in ("offsetX", "offsetY", "width", "height"))
                disc = sheet.crop((x0, y0, x0 + w, y0 + h))
                sheet.paste(_resign(disc, BUTTON_SIGNS[name], area), (x0, y0))
            sheet.save(os.path.join(folder, "texture_000.png"))
            made[name] = folder
        for name, output in (("help", help_output), ("menu", menu_output)):
            map_tool.pack(made[name], output)
        return True
    finally:
        shutil.rmtree(work, ignore_errors=True)


# The "edit the map" icon of the custom maps page (vid\945edit.vid, VID 945): the hammer and the
# wrench of the state bar's atlas (frame ATLAS_TOOLS of vid\455icon.vid) drawn as the page's green
# glyphs, CUSTOM_EDIT_ICON px square, in the kind of image of the page's lamp (vid\472.vid): green
# with an alpha. Four frames, as the animations of VID 945: STAND and STOP_MOVE dim, GO and
# START_MOVE lit (the menu shows STOP_MOVE, act_menustandup, and START_MOVE under the mouse).
ATLAS_TOOLS = 2
CUSTOM_EDIT_ICON = 22


def make_custom_edit_icon(vid_folder, output):
    """Writes `output` (vid\\945edit.vid) from vid\\455icon.vid and vid\\472.vid in `vid_folder`.
    Returns False (and writes nothing) when they are not the images this expects."""
    import csv
    import json
    import shutil
    import tempfile
    from PIL import Image
    import map_tool

    work = tempfile.mkdtemp(prefix="customedit_")
    try:
        folders = {}
        for name in ("455icon", "472"):
            path = os.path.join(vid_folder, name + ".vid")
            if not os.path.isfile(path):
                return False
            folders[name] = os.path.join(work, name)
            map_tool.unpack(path, folders[name])
        atlas = json.load(open(os.path.join(folders["455icon"], "vid.json"), encoding="utf-8"))
        folder = folders["472"]
        lamp = json.load(open(os.path.join(folder, "vid.json"), encoding="utf-8"))
        if atlas["kind"] != "texture" or (atlas["width"], atlas["height"]) != (40, 40) or lamp["kind"] != "texture":
            return False
        with open(os.path.join(folders["455icon"], "tiles.tsv"), encoding="utf-8") as f:
            tiles = list(csv.DictReader((l for l in f if not l.startswith("#")), delimiter="\t"))
        t = tiles[ATLAS_TOOLS]
        x, y = int(t["offsetX"]), int(t["offsetY"])
        cell = Image.open(os.path.join(folders["455icon"], "texture_%03d.png" % int(t["texture"]))).convert("L")
        # the light grey tools inside the gold frame, as the glyph's coverage
        size = CUSTOM_EDIT_ICON
        glyph = cell.crop((x + 3, y + 3, x + 37, y + 37)).point(lambda v: max(0, min(255, (v - 70) * 2)))
        glyph = glyph.resize((size, size), Image.LANCZOS)
        sheet = Image.new("RGBA", (64, 64), (0, 0, 0, 0))
        frames = []
        for frame, lit in enumerate((False, False, True, True)):
            image = Image.new("RGBA", (size, size), (40, 255, 40, 0) if lit else (20, 200, 20, 0))
            image.putalpha(glyph if lit else glyph.point(lambda v: v * 9 // 20))
            frames.append((frame % 2 * 32, frame // 2 * 32))
            sheet.paste(image, frames[-1])
        sheet.save(os.path.join(folder, "texture_000.png"))
        with open(os.path.join(folder, "tiles.tsv"), encoding="utf-8") as f:
            rows = list(csv.DictReader((l for l in f if not l.startswith("#")), delimiter="\t"))
        header = list(rows[0].keys())
        with open(os.path.join(folder, "tiles.tsv"), "w", encoding="utf-8", newline="\n") as f:
            f.write("\t".join(header) + "\n")
            for k, (ox, oy) in enumerate(frames):
                row = {"tile": k, "unknown_00": rows[0]["unknown_00"] if k == 0 else "0x00000000", "texture": 0,
                       "offsetX": ox, "offsetY": oy, "width": size, "height": size, "x": 0, "y": 0, "next": 0}
                f.write("\t".join(str(row[c]) for c in header) + "\n")
        lamp.update(frameCount=len(frames), width=size, height=size, textures=1)
        json.dump(lamp, open(os.path.join(folder, "vid.json"), "w", encoding="utf-8"), indent=2)
        map_tool.pack(folder, output)
        return True
    finally:
        shutil.rmtree(work, ignore_errors=True)


# The way of a players' campaign's map page (menu.lgc CreateCampMenu, VID 971): direction 0 a dot of the way,
# 1-20 the ring of a place not made yet - drawn here in the light green of the way on the game's own campaign
# map (vid\482menu.vid), soft-edged as that line is; the container is the mission point's (vid\468.vid: 20 x 20
# frames, a 12 x 12 tile at 4, 4), nothing of its picture kept.
CAMPAIGN_WAY_COLOUR = (46, 166, 6)   # the core of the game map's way (its line: 45,160-168,0 on 18,80,0)
CAMPAIGN_WAY_FRAMES = 21


def make_campaign_way(vid_folder, output):
    """Writes `output` (vid\\971way.vid) in the container of vid\\468.vid of `vid_folder`. False (nothing
    written) when that is not the image this expects."""
    import csv
    import json
    import shutil
    import tempfile
    from PIL import Image, ImageDraw
    import map_tool

    path = os.path.join(vid_folder, "468.vid")
    if not os.path.isfile(path):
        return False
    work = tempfile.mkdtemp(prefix="campaignway_")
    try:
        folder = os.path.join(work, "468")
        map_tool.unpack(path, folder)
        meta = json.load(open(os.path.join(folder, "vid.json"), encoding="utf-8"))
        if meta["kind"] != "texture" or (meta["width"], meta["height"]) != (20, 20):
            return False

        def soft(draw_shape):   # drawn four times as big and reduced: soft edges
            big = Image.new("L", (48, 48), 0)
            draw_shape(ImageDraw.Draw(big))
            alpha = big.resize((12, 12), Image.LANCZOS)
            image = Image.new("RGBA", (12, 12), CAMPAIGN_WAY_COLOUR + (0,))
            image.putalpha(alpha)
            return image

        dot = soft(lambda d: d.ellipse((18, 18, 29, 29), fill=255))   # about 3 px: one line at 2 px apart
        ring = soft(lambda d: d.ellipse((5, 5, 42, 42), outline=255, width=6))
        sheet = Image.new("RGBA", (64, 64), (0, 0, 0, 0))
        sheet.paste(dot, (0, 0))
        sheet.paste(ring, (16, 0))
        sheet.save(os.path.join(folder, "texture_000.png"))
        with open(os.path.join(folder, "tiles.tsv"), encoding="utf-8") as f:
            rows = list(csv.DictReader((l for l in f if not l.startswith("#")), delimiter="\t"))
        header = list(rows[0].keys())
        with open(os.path.join(folder, "tiles.tsv"), "w", encoding="utf-8", newline="\n") as f:
            f.write("\t".join(header) + "\n")
            for k in range(CAMPAIGN_WAY_FRAMES):
                row = {"tile": k, "unknown_00": rows[0]["unknown_00"] if k == 0 else "0x00000000", "texture": 0,
                       "offsetX": 0 if k == 0 else 16, "offsetY": 0, "width": 12, "height": 12, "x": 4, "y": 4, "next": 0}
                f.write("\t".join(str(row[c]) for c in header) + "\n")
        meta.update(frameCount=CAMPAIGN_WAY_FRAMES, textures=1)
        json.dump(meta, open(os.path.join(folder, "vid.json"), "w", encoding="utf-8"), indent=2)
        map_tool.pack(folder, output)
        return True
    finally:
        shutil.rmtree(work, ignore_errors=True)


# The MULTIPLAYER page of the menu (menu.lgc, HOST GAME / JOIN GAME) on a picture of its own and with the game's own text fields.
# The page (vid\964page.vid, VID 964): the empty page picture (vid\484menu.vid) without its bar of three boxes at
# the bottom - those rows taken from the player page's picture (vid\483menu.vid), the same picture without the bar;
# the two differ nowhere else but in that page's six rows of name fields. A text field (vid\965field.vid, VID 965)
# is drawn as the player page draws its name fields: the picture under it darkened (red to nothing, green and blue
# to MENU_FIELD_DARK: measured on the player page) in a box MENU_FIELD_H high; a sprite cannot blend, so the field
# is that darkened piece of the new page itself, one direction for each row a field stands in (rows 0 and 1 of the
# page: the game's name and password, ADD MANUALLY's host and port), at the place menu.lgc puts it.
MENU_PAGE_BAR_ROWS = (266, 306)   # the rows of the empty page's bar, taken from the player page
MENU_FIELD_W = 222
MENU_FIELD_H = 17
MENU_FIELD_DARK = 0.54
MENU_FIELD_X = 150                # the field's left edge on the page (menu.lgc: MP_VALUE_X - 6 from the centre)
MENU_FIELD_ROW_Y = (84, 102)      # its top edge in rows 0 and 1 (MP_Y + 18 * row - 1 from the centre, less 8)


def _menu_page_image(vid_folder, work):
    """The empty page with the player page's rows for its bar, and the folder of the empty page's VID (its container);
    (None, None) when they are not the pictures this expects."""
    import json
    from PIL import Image
    import map_tool

    pages = {}
    for name in ("483menu", "484menu"):
        path = os.path.join(vid_folder, name + ".vid")
        if not os.path.isfile(path):
            return None, None
        folder = os.path.join(work, name)
        map_tool.unpack(path, folder)
        meta = json.load(open(os.path.join(folder, "vid.json"), encoding="utf-8"))
        if meta.get("kind") != "sprite" or (meta["width"], meta["height"]) != (393, 306) or meta.get("frameCount") != 1:
            return None, None
        pages[name] = (Image.open(os.path.join(folder, "frames.png")).convert("RGBA"), folder)
    page = pages["484menu"][0].copy()
    y0, y1 = MENU_PAGE_BAR_ROWS
    page.paste(pages["483menu"][0].crop((0, y0, 393, y1)), (0, y0))
    return page, pages["484menu"][1]


def make_menu_page(vid_folder, output):
    """Writes `output` (vid\\964page.vid) from vid\\483menu.vid and vid\\484menu.vid. False (nothing written) when
    they are not the pictures this expects."""
    import shutil
    import tempfile
    import map_tool

    work = tempfile.mkdtemp(prefix="menupage_")
    try:
        page, folder = _menu_page_image(vid_folder, work)
        if page is None:
            return False
        page.save(os.path.join(folder, "frames.png"))
        map_tool.pack(folder, output)
        return True
    finally:
        shutil.rmtree(work, ignore_errors=True)


def make_menu_field(vid_folder, output):
    """Writes `output` (vid\\965field.vid): the page's two text fields, darkened pieces of the MULTIPLAYER page's
    picture (make_menu_page). False (nothing written) when the pictures are not the ones this expects."""
    import json
    import shutil
    import tempfile
    from PIL import Image
    import map_tool

    work = tempfile.mkdtemp(prefix="menufield_")
    try:
        page, folder = _menu_page_image(vid_folder, work)
        if page is None:
            return False
        w, h = MENU_FIELD_W, MENU_FIELD_H
        sheet = Image.new("RGBA", (w * len(MENU_FIELD_ROW_Y), h), (0, 0, 0, 255))
        for k, top in enumerate(MENU_FIELD_ROW_Y):
            piece = page.crop((MENU_FIELD_X, top, MENU_FIELD_X + w, top + h))
            px = piece.load()
            for y in range(h):
                for x in range(w):
                    r, g, b, a = px[x, y]
                    # never black: black is a sprite's transparent colour
                    px[x, y] = (0, max(8, int(g * MENU_FIELD_DARK)), int(b * MENU_FIELD_DARK), 255)
            sheet.paste(piece, (k * w, 0))
        sheet.save(os.path.join(folder, "frames.png"))
        meta = json.load(open(os.path.join(folder, "vid.json"), encoding="utf-8"))
        meta.update(frameCount=len(MENU_FIELD_ROW_Y), width=w, height=h,
                    sheet={"columns": len(MENU_FIELD_ROW_Y), "cellWidth": w, "cellHeight": h})
        json.dump(meta, open(os.path.join(folder, "vid.json"), "w", encoding="utf-8"), indent=2)
        with open(os.path.join(folder, "frames.tsv"), "w", encoding="utf-8", newline="\n") as f:
            f.write("frame\treference\tshadow\traw\n")
            for k in range(len(MENU_FIELD_ROW_Y)):
                f.write("%d\t\t\t\n" % k)
        map_tool.pack(folder, output)
        return True
    finally:
        shutil.rmtree(work, ignore_errors=True)


# The settings page's sound row one row lower (game/maps/script/optfields.lgc, change 678): the page's picture
# (vid\485menu.vid, the main menu's and the Esc menu's) has the dark slot of the sound row's arrows and bar at
# OPTIONS_SLOT_ROWS[0] and the plain panel OPTIONS_SLOT_ROWS[1] under it. vid\973slot.vid (VID 973) holds the two
# strips, OPTIONS_SLOT_X wide: direction 0 the slot, drawn where the sound row now stands, direction 1 the plain
# panel, drawn over the slot the row has left.
OPTIONS_SLOT_ROWS = (121, 141)   # the strips' top rows on the page
OPTIONS_SLOT_X = (196, 358)      # the left arrow's box to the right arrow's box
OPTIONS_SLOT_H = 17


def make_options_slot(vid_folder, output):
    """Writes `output` (vid\\973slot.vid) from vid\\485menu.vid of `vid_folder`. False (nothing written) when it is
    not the picture this expects."""
    import json
    import shutil
    import tempfile
    from PIL import Image
    import map_tool

    path = os.path.join(vid_folder, "485menu.vid")
    if not os.path.isfile(path):
        return False
    work = tempfile.mkdtemp(prefix="optslot_")
    try:
        folder = os.path.join(work, "485menu")
        map_tool.unpack(path, folder)
        meta = json.load(open(os.path.join(folder, "vid.json"), encoding="utf-8"))
        if meta.get("kind") != "sprite" or (meta["width"], meta["height"]) != (393, 306) or meta.get("frameCount") != 1:
            return False
        page = Image.open(os.path.join(folder, "frames.png")).convert("RGBA")
        x0, x1 = OPTIONS_SLOT_X
        w, h = x1 - x0, OPTIONS_SLOT_H
        # the slot is there: its bar's box is dark, the plain panel's is not
        slot_g = [page.getpixel((x, OPTIONS_SLOT_ROWS[0] + 8))[1] for x in range(220, 335)]
        plain_g = [page.getpixel((x, OPTIONS_SLOT_ROWS[1] + 8))[1] for x in range(220, 335)]
        if sum(slot_g) / len(slot_g) > 70 or sum(plain_g) / len(plain_g) < 60:
            return False
        sheet = Image.new("RGBA", (w * 2, h), (0, 0, 0, 255))
        for k, top in enumerate(OPTIONS_SLOT_ROWS):
            piece = page.crop((x0, top, x1, top + h))
            px = piece.load()
            for y in range(h):
                for x in range(w):
                    r, g, b, a = px[x, y]
                    px[x, y] = (r, max(g, 8), b, 255)   # never black: black is a sprite's transparent colour
            sheet.paste(piece, (k * w, 0))
        sheet.save(os.path.join(folder, "frames.png"))
        meta.update(frameCount=2, width=w, height=h, sheet={"columns": 2, "cellWidth": w, "cellHeight": h})
        json.dump(meta, open(os.path.join(folder, "vid.json"), "w", encoding="utf-8"), indent=2)
        with open(os.path.join(folder, "frames.tsv"), "w", encoding="utf-8", newline="\n") as f:
            f.write("frame\treference\tshadow\traw\n")
            for k in range(2):
                f.write("%d\t\t\t\n" % k)
        map_tool.pack(folder, output)
        return True
    finally:
        shutil.rmtree(work, ignore_errors=True)


# The palette's search (LocoFix editor_panel.cpp): its field, a brass plate with one long green read-out
# under the menu device's window (vid\946search.vid, VID 946), and the magnifier in the device's round
# socket at the window's bottom right (vid\947lens.vid, VID 947). The plate is the state bar's money plate
# (vid\469back.vid, 122 x 25: two read-outs, the speed's and the money's) made SEARCH_PLATE wide: the right
# end of its money read-out, mirrored for the left end, and a clean column of it repeated between. Both are
# 16-bit sprites without a palette, two frames: 0 dark, 1 lit (the read-out's green, the magnifier's glass
# glowing); the magnifier has a third, 2 off - the game's off look (lit glass, faint sign), for the windows
# that have no search (Arrivals, a factory's panel, Menu). Black is a sprite's transparent colour, so no drawn pixel is darker than DARKEST.
SEARCH_PLATE = 252
SEARCH_PLATE_END = 100        # the money plate's columns from here to its right edge: the right end
SEARCH_PLATE_MIDDLE = 99      # the column repeated (brass, read-out, brass; no sign, no rivet)
SEARCH_LENS = 30              # the socket's dark disc, 30 px across
DARKEST = 12


def _search_frames_png(frames, path):
    """Saves `frames` (RGBA images of one size) side by side as a sprite's frames.png, a transparent pixel
    transparent and no drawn one darker than DARKEST."""
    from PIL import Image
    w, h = frames[0].size
    sheet = Image.new("RGBA", (w * len(frames), h), (0, 0, 0, 0))
    for i, frame in enumerate(frames):
        px = frame.load()
        for y in range(h):
            for x in range(w):
                r, g, b, a = px[x, y]
                if a >= 128:
                    sheet.putpixel((i * w + x, y), (max(r, DARKEST), max(g, DARKEST), max(b, DARKEST), 255))
    sheet.save(path)


def _search_sprite(folder, frames, output):
    import json
    import map_tool
    os.makedirs(folder, exist_ok=True)
    w, h = frames[0].size
    _search_frames_png(frames, os.path.join(folder, "frames.png"))
    with open(os.path.join(folder, "frames.tsv"), "w", encoding="utf-8", newline="\n") as f:
        f.write("frame\treference\tshadow\traw\n" + "".join("%d\t\t\t\n" % i for i in range(len(frames))))
    json.dump({"chunks": ["HEAD", "DATA"], "imageFlags": "0x11", "frameSpeed": 71, "frameCount": len(frames),
               "width": w, "height": h, "kind": "sprite", "sheet": {"columns": len(frames), "cellWidth": w, "cellHeight": h}},
              open(os.path.join(folder, "vid.json"), "w", encoding="utf-8"), indent=2)
    map_tool.pack(folder, output)


def _readout(rgb):
    """Whether a pixel of the money plate is its green read-out (not the brass round it)."""
    r, g, b = rgb[:3]
    return g > r + 30 and g > b + 30


def _lit(rgb):
    """A read-out's pixel lit: its green brighter, as a lamp behind it."""
    r, g, b = rgb[:3]
    return (min(255, r + 6), min(255, g * 3 // 2 + 16), min(255, b + 6), 255)


def make_editor_search(vid_folder, plate_output, lens_output):
    """Writes `plate_output` (vid\\946search.vid) from vid\\469back.vid and `lens_output` (vid\\947lens.vid).
    Returns False (and writes nothing) when the money plate is not the image this expects."""
    import json
    import math
    import shutil
    import tempfile
    from PIL import Image, ImageDraw
    import map_tool

    path = os.path.join(vid_folder, "469back.vid")
    if not os.path.isfile(path):
        return False
    work = tempfile.mkdtemp(prefix="editorsearch_")
    try:
        map_tool.unpack(path, os.path.join(work, "469"))
        meta = json.load(open(os.path.join(work, "469", "vid.json"), encoding="utf-8"))
        if meta["kind"] != "sprite" or (meta["width"], meta["height"]) != (122, 25):
            return False
        money = Image.open(os.path.join(work, "469", "frames.png")).convert("RGBA").crop((0, 0, 122, 25))
        h = money.height
        right = money.crop((SEARCH_PLATE_END, 0, money.width, h))
        column = money.crop((SEARCH_PLATE_MIDDLE, 0, SEARCH_PLATE_MIDDLE + 1, h))
        if not any(_readout(column.getpixel((0, y))) for y in range(h)):
            return False
        plate = Image.new("RGBA", (SEARCH_PLATE, h))
        plate.paste(right.transpose(Image.FLIP_LEFT_RIGHT), (0, 0))
        for x in range(right.width, SEARCH_PLATE - right.width):
            plate.paste(column, (x, 0))
        plate.paste(right, (SEARCH_PLATE - right.width, 0))
        for x in range(SEARCH_PLATE):   # opaque everywhere: the money plate's cut corner is not mirrored in
            for y in range(h):
                if plate.getpixel((x, y))[3] < 128:
                    plate.putpixel((x, y), plate.getpixel((x, y - 1)) if y else (90, 70, 40, 255))
        lit = plate.copy()
        px = lit.load()
        for y in range(h):
            for x in range(SEARCH_PLATE):
                if _readout(px[x, y]):
                    px[x, y] = _lit(px[x, y])
        _search_sprite(os.path.join(work, "plate"), [plate, lit], plate_output)

        # the magnifier: drawn four times as big and reduced, on the socket's dark glass (the read-out's
        # green), a ring and a handle in the read-outs' signs' green (the speed's arrows, the money's $);
        # off: the game's own off look, as the frame's sockets that do nothing in a window - its buttons' OPEN, the
        # glass lit olive and the sign faint in it (VID 471's colours, measured), softened as theirs is
        k, n = 4, SEARCH_LENS
        frames = []
        for look in ("dark", "lit", "off"):
            on = look == "lit"
            big = Image.new("RGBA", (n * k, n * k), (0, 0, 0, 0))
            d = ImageDraw.Draw(big)
            glass = (0, 104, 0) if on else (72, 88, 48) if look == "off" else (0, 46, 0)
            rim = (0, 70, 0) if on else (52, 66, 26) if look == "off" else (0, 30, 0)
            d.ellipse((0, 0, n * k - 1, n * k - 1), fill=rim + (255,))
            d.ellipse((2 * k, 2 * k, (n - 2) * k - 1, (n - 2) * k - 1), fill=glass + (255,))
            sign = (150, 255, 60) if on else (56, 72, 22) if look == "off" else (40, 150, 0)
            cx, cy, r = 12.5 * k, 12.5 * k, 6.5 * k   # the lens, up and left of the middle
            d.ellipse((cx - r, cy - r, cx + r, cy + r), outline=sign + (255,), width=int(2.2 * k))
            if on:   # light in the lens
                d.ellipse((cx - r + 3 * k, cy - r + 3 * k, cx + r - 3 * k, cy + r - 3 * k), fill=(70, 170, 30, 255))
            a = math.radians(45)
            x0, y0 = cx + r * math.cos(a), cy + r * math.sin(a)
            d.line((x0, y0, 22.5 * k, 22.5 * k), fill=sign + (255,), width=int(3.4 * k))
            small = big.resize((n, n), Image.LANCZOS)
            if look == "off":   # blurred as the game's off buttons, the disc's edge kept
                from PIL import ImageFilter
                soft = small.filter(ImageFilter.GaussianBlur(0.8))
                small = Image.composite(soft, small, small.getchannel("A").point(lambda a: 255 if a == 255 else 0))
            px = small.load()
            for y in range(n):   # the disc's soft edge laid onto the socket's black
                for x in range(n):
                    r_, g_, b_, a_ = px[x, y]
                    px[x, y] = (r_ * a_ // 255, g_ * a_ // 255, b_ * a_ // 255, 255) if a_ >= 64 else (0, 0, 0, 0)
            frames.append(small)
        _search_sprite(os.path.join(work, "lens"), frames, lens_output)
        return True
    finally:
        shutil.rmtree(work, ignore_errors=True)


# The seven sockets down the left of the editor's windows (LocoFix editor_panel.cpp, "the frame's sockets"):
# vid\948sockets.vid, VID 948, a texture like the pause menu's buttons (vid\471butt.vid, VID 471) it is cut
# from. VID 471 has seven pictures (its directions: the briefing's notes, restart, options, ?, the face of the
# credits, the door of ABORT GAME, the play arrow of CONTINUE GAME) in five looks (its animations: STAND the
# normal button, STOP_MOVE the page that is open, GO and START_MOVE the two under the mouse, OPEN off).
# VID 948 has SOCKET_PICTURES pictures in SOCKET_LOOKS looks, frame = picture * SOCKET_LOOKS + look: the
# notes, restart (the editor's undo), options, ?, the door and the arrow of VID 471, then the flag of the
# main menu's buttons (vid\467butt.vid, its direction 1) in the four armies' colours - the game's green as
# it is, the enemy's red, the neutrals' yellow, the pirates' grey: its green disc and sign recoloured by their
# brightness (a pixel of brightness `light` gets the colour itself, so the lit sign stays apart from the lit
# disc), the brass rim kept (the game's own army shift on the green button turns red into orange).
# The looks: 0 normal (STAND), 1 the chosen (STOP_MOVE), 2 under the mouse (GO), 3 off (OPEN).
SOCKET_FROM_471 = (0, 1, 2, 3, 5, 6)   # VID 471's directions, the pictures 0-5
SOCKET_FLAG_DIRECTION = 1              # VID 467's flag
SOCKET_ARMY_COLOURS = (None, ((225, 45, 30), 175), ((235, 205, 40), 175), ((105, 105, 105), 140))   # (colour, light)
SOCKET_ANIMATIONS = (0, 1, 2, 4)       # STAND, STOP_MOVE, GO, OPEN of VIDs 467/471 (OPEN is their fifth)
SOCKET_PICTURES = len(SOCKET_FROM_471) + len(SOCKET_ARMY_COLOURS)
SOCKET_LOOKS = len(SOCKET_ANIMATIONS)
SOCKET_TILE = 35                       # the buttons' tiles, 35 px, the disc's rim 15 px from the middle


def _army_flag(tile, colour):
    """`tile` (a button, RGBA) with its disc in `colour` = (rgb, light) by its brightness: a pixel as bright as
    `light` gets rgb; the rim and the light edge round it as they are. None: as it is."""
    if colour is None:
        return tile
    tile = tile.copy()
    px = tile.load()
    (tr, tg, tb), light = colour
    middle = (SOCKET_TILE - 1) / 2
    for y in range(tile.height):
        for x in range(tile.width):
            r, g, b, a = px[x, y]
            if (x - middle) ** 2 + (y - middle) ** 2 > 15.2 ** 2 or (r > 200 and g > 200 and b > 150):
                continue
            k = (0.3 * r + 0.59 * g + 0.11 * b) / light
            px[x, y] = (min(255, int(tr * k)), min(255, int(tg * k)), min(255, int(tb * k)), a)
    return tile


# The off look is the buttons' own (OPEN, the lit glass with the sign faint, as the game's menus show a button
# that does nothing), in every army's colour the same: the flag's OPEN as it is. Until 2026-12-10 it was a dark
# grey disc, for the two looks are close side by side; the maintainer asked for the game's lit look.


def make_editor_sockets(vid_folder, output):
    """Writes `output` (vid\\948sockets.vid) from vid\\471butt.vid and vid\\467butt.vid. Returns False (and
    writes nothing) when they are not the images this expects."""
    import csv
    import json
    import shutil
    import tempfile
    from PIL import Image
    import map_tool

    work = tempfile.mkdtemp(prefix="editorsockets_")
    try:
        tiles_of, sheets, metas = {}, {}, {}
        for name in ("471butt", "467butt"):
            path = os.path.join(vid_folder, name + ".vid")
            if not os.path.isfile(path):
                return False
            folder = os.path.join(work, name)
            map_tool.unpack(path, folder)
            meta = json.load(open(os.path.join(folder, "vid.json"), encoding="utf-8"))
            if meta["kind"] != "texture" or meta["frameCount"] != 35 or meta.get("textures") != 1:
                return False
            with open(os.path.join(folder, "tiles.tsv"), encoding="utf-8") as f:
                tiles_of[name] = list(csv.DictReader((l for l in f if not l.startswith("#")), delimiter="\t"))
            sheets[name] = Image.open(os.path.join(folder, "texture_000.png")).convert("RGBA")
            metas[name] = meta

        def tile(name, frame):
            t = tiles_of[name][frame]
            x, y, w, h = (int(t[k]) for k in ("offsetX", "offsetY", "width", "height"))
            if (w, h) != (SOCKET_TILE, SOCKET_TILE):
                raise ValueError("a tile of another size")
            return sheets[name].crop((x, y, x + w, y + h))

        frames = []   # (image, the model's tile row for its place)
        try:
            for picture in range(SOCKET_PICTURES):
                for animation in SOCKET_ANIMATIONS:
                    if picture < len(SOCKET_FROM_471):
                        name, frame, colour = "471butt", animation * 7 + SOCKET_FROM_471[picture], None
                    else:
                        name, frame = "467butt", animation * 7 + SOCKET_FLAG_DIRECTION
                        colour = SOCKET_ARMY_COLOURS[picture - len(SOCKET_FROM_471)]
                    image = (tile(name, frame) if animation == SOCKET_ANIMATIONS[-1]
                             else _army_flag(tile(name, frame), colour))
                    frames.append((image, tiles_of[name][frame]))
        except ValueError:
            return False
        per_row = 256 // SOCKET_TILE
        sheet = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
        folder = os.path.join(work, "471butt")
        header = list(tiles_of["471butt"][0].keys())
        with open(os.path.join(folder, "tiles.tsv"), "w", encoding="utf-8", newline="\n") as f:
            f.write("\t".join(header) + "\n")
            for k, (image, model) in enumerate(frames):
                ox, oy = k % per_row * SOCKET_TILE, k // per_row * SOCKET_TILE
                sheet.paste(image, (ox, oy))
                row = dict(model, tile=k, texture=0, offsetX=ox, offsetY=oy, next=0)
                row["unknown_00"] = tiles_of["471butt"][0]["unknown_00"] if k == 0 else "0x00000000"
                f.write("\t".join(str(row[c]) for c in header) + "\n")
        sheet.save(os.path.join(folder, "texture_000.png"))
        meta = dict(metas["471butt"], frameCount=len(frames))
        json.dump(meta, open(os.path.join(folder, "vid.json"), "w", encoding="utf-8"), indent=2)
        map_tool.pack(folder, output)
        return True
    finally:
        shutil.rmtree(work, ignore_errors=True)


# The title board of the intro (vid\481logo.vid, VID 481): the OpenLocoland logo cut to its letters
# and LOGO_WIDTH wide (logo_letters; the game's own board has its title about 460 px wide),
# centred in a 640x480 sprite like the game's own board - 16-bit, no palette, one frame - with
# only the logo's pixels drawn, so the board is the logo over whatever the game draws beneath
# (its black). A sprite without a palette has no alpha, so the logo's soft edge is laid onto black
# (premultiplied) and drawn wherever the logo has any coverage: over black that is the same picture.
BOARD_SIZE = (640, 480)
LOGO_WIDTH = 560


def logo_letters(logo_png, width=LOGO_WIDTH):
    """The logo (RGBA, a transparent PNG) cut to its letters and scaled to `width`."""
    from PIL import Image
    logo = Image.open(logo_png).convert("RGBA")
    box = logo.split()[3].getbbox()
    if box is None:
        raise ValueError(f"{logo_png}: the picture is empty")
    letters = logo.crop(box)
    return letters.resize((width, max(1, round(letters.height * width / letters.width))), Image.LANCZOS)


def make_logo_board(logo_png, output):
    """Writes `output` (vid\\481logo.vid) from the logo `logo_png`. Returns False (and writes
    nothing) when the picture is missing."""
    import json
    import shutil
    import tempfile
    from PIL import Image
    import map_tool

    if not os.path.isfile(logo_png):
        return False
    letters = logo_letters(logo_png)
    w, h = BOARD_SIZE
    frame = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    frame.alpha_composite(letters, ((w - letters.width) // 2, (h - letters.height) // 2))
    px = frame.load()
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            px[x, y] = (r * a // 255, g * a // 255, b * a // 255, 255) if a else (0, 0, 0, 0)
    work = tempfile.mkdtemp(prefix="logoboard_")
    try:
        frame.save(os.path.join(work, "frames.png"))
        with open(os.path.join(work, "frames.tsv"), "w", encoding="utf-8", newline="\n") as f:
            f.write("frame\treference\tshadow\traw\n0\t\t\t\n")
        json.dump({"chunks": ["HEAD", "DATA"], "imageFlags": "0x1", "frameSpeed": 71, "frameCount": 1,
                   "width": w, "height": h, "kind": "sprite",
                   "sheet": {"columns": 1, "cellWidth": w, "cellHeight": h}},
                  open(os.path.join(work, "vid.json"), "w", encoding="utf-8"), indent=2)
        map_tool.pack(work, output)
        return True
    finally:
        shutil.rmtree(work, ignore_errors=True)


def _resign(disc, sign, area):
    """The disc with its sign replaced by `sign` (rows of '#' and '.'); the old sign lies within
    `area` x the width from the middle, inside the ring. A lit disc has a bright green sign, a
    dark one a nearly black sign."""
    w, h = disc.size
    cx, cy, reach = (w - 1) / 2, (h - 1) / 2, w * area
    px = disc.load()

    def green(r, g, b):
        return g > 150 and g > r + 40 and g > b + 60

    lit = any(green(*px[x, y][:3]) for y in range(h) for x in range(w)
              if (x - cx) ** 2 + (y - cy) ** 2 <= reach ** 2)

    def is_sign(x, y):
        r, g, b, a = px[x, y]
        if not a or (x - cx) ** 2 + (y - cy) ** 2 > reach ** 2:
            return False
        if lit:
            return green(r, g, b)
        return 0.299 * r + 0.587 * g + 0.114 * b < 45

    old = {(x, y) for y in range(h) for x in range(w) if is_sign(x, y)}
    if not old:
        return disc
    colours = sorted(px[x, y] for x, y in old)
    colour = colours[len(colours) // 2]
    out = disc.copy()
    o = out.load()
    left = set()
    for x, y in old:   # the disc turned about its middle, where that is not the sign
        for turn in (1, 2, 3):
            dx, dy = x - cx, y - cy
            for _ in range(turn):
                dx, dy = -dy, dx
            sx, sy = round(cx + dx), round(cy + dy)
            if 0 <= sx < w and 0 <= sy < h and (sx, sy) not in old and px[sx, sy][3]:
                o[x, y] = px[sx, sy]
                break
        else:
            left.add((x, y))
    while left:        # the rest from the neighbours, from the outside in
        done = set()
        for x, y in left:
            near = [o[x + dx, y + dy] for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))
                    if 0 <= x + dx < w and 0 <= y + dy < h and (x + dx, y + dy) not in left]
            if near:
                o[x, y] = tuple(sum(c[i] for c in near) // len(near) for i in range(4))
                done.add((x, y))
        if not done:
            break
        left -= done
    sw, sh = len(sign[0]), len(sign)
    ox, oy = round(cx - (sw - 1) / 2), round(cy - (sh - 1) / 2)
    for row, line in enumerate(sign):
        for col, c in enumerate(line):
            if c == "#":
                o[ox + col, oy + row] = colour
    return out


# The main menu's background (vid\465back.vid, VID 465: the metal wall with the machine, 1024 x 768; the
# main menu, the end screens and the intro show it): make_menu_background writes it with a second, short
# column of MENU_SIDE_SOCKETS sockets left of the game's own seven, level with its top - OpenLocoland's
# buttons (menu.lgc) - built from the game's column itself: its top (the cap with its pipe and valve, and
# the first socket), a middle socket, the last socket and the foot, MENU_SIDE_SHIFT px to the left and
# behind it (the game's column stays in front). Its wall is faded into the picture's (MENU_SIDE_FADE px at
# its left, at its foot), and it is lit as the wall where it stands: the picture's light falls off to the
# left, so each of its pixels is darkened by the wall's light there over the wall's light where it was
# taken (_wall_light: the wall's brightness without the machine, the pipes and the valves, smoothed).
# The left pipe at the height of its last socket runs into it.
#
# And vid\465wide.bmp, the wall beyond the picture's sides on a wide screen (LocoFix screen_scaling.cpp
# draws the menus 4:3 in the middle, stretched): MENU_WING px each side, at the picture's scale, made so the
# wall goes on across the picture's edge with no line (_menu_wings): next to each edge the picture's own
# wall there (its last MENU_EDGE_STRIP columns, which hold no pipe, mirrored at the edge and on), giving
# way over MENU_EDGE_BLEND px to a wider wall - the clean wall at the picture's right edge (MENU_DONOR)
# laid mirrored over and over, the rows of the pipe there (MENU_PIPE_ROWS) taken MENU_PIPE_SHIFT rows
# higher; for the left wing its mirror image - lit row by row as that edge is (the light smoothed over
# MENU_LIGHT_ROWS rows, so a shadow's band at the edge is not carried out); a plate's seam that meets the
# edge (a row MENU_SEAM_STEP off its neighbours there) goes on the whole way. Darker outward, from the
# edge's own light to MENU_WING_DARK of it at the wing's end. The pipe the picture ends flat just short of
# its right edge (MENU_PIPE_BAND) runs on, in the picture and over the right wing, so it goes on out of the
# window rather than stopping in the middle of the wall. One 24-bit BMP, 2 * MENU_WING x 768: the
# left wing, then the right one. (LocoFix rounds its colours to the screen's, so the edge meets the
# picture's own pixels exactly.)
MENU_COLUMN = (236, 327)          # the game's column, from the wall left of it to the screen's frame
MENU_COLUMN_FRONT = 246           # its left edge
MENU_SOCKET = (288, 225, 47)      # its first socket's middle and the step down to the next
MENU_SIDE_SHIFT = 80
MENU_SIDE_SOCKETS = 4
MENU_SIDE_PIECES = ((160, 246), (293, 340), (481, 562))   # the top, a middle socket, the last and the foot
MENU_SIDE_FADE = 18               # its foot's shadow fades into the wall
MENU_EDGE_SCAN = (238, 262)       # where a row of the game's column begins: searched from here
MENU_EDGE_LIGHT = 1.4             # brighter than the wall by this
MENU_EDGE_RIM = 2                 # its dark rim, left of that
MENU_PIPES_IN = 247               # in the rows of the pipes that run into it, from its own edge
MENU_PIPES_IN_ROWS = ((305, 360), (415, 468))
# the top of the game's column: the valve (its wheel, its tee with the pipe through it and the stub down into
# the cap; x0, x1, y0, y1), the pipe's rows, and the elbow from the cap up and to the right (x0, x1) - the
# side column's pipe runs on above the cap to the elbow, which becomes a tee
MENU_VALVE = (305, 333, 168, 199)
MENU_PIPE = (180, 195)
MENU_ELBOW = (283, 305)
MENU_STRAIGHT, MENU_STRAIGHT_W = 336, 24   # a straight piece of that pipe, right of the valve
MENU_WING = 448
MENU_DONOR = (930, 1015)
MENU_PIPE_ROWS = (416, 464)
MENU_PIPE_SHIFT = 52
MENU_WING_DARK = 0.6
MENU_EDGE_STRIP = 9               # the columns at each edge of the picture with no pipe in any row
MENU_EDGE_BLEND = 40              # px over which the edge's own wall gives way to the wider one
MENU_LIGHT_ROWS = 48
MENU_SEAM_STEP = 5
# the pipe at the right edge, which the picture ends flat MENU_PIPE_END px in (cut off with the wall going on
# past it): its rows with its shadow (y0, y1; MENU_PIPE_FEATHER rows at each end blended into the wall) and a
# straight piece of it (x0, x1), laid mirrored and on from x1 - over the picture's last columns and the wing
MENU_PIPE_BAND = (422, 482)
MENU_PIPE_FEATHER = 3
MENU_PIPE_STRAIGHT = (960, 1012)
MENU_PIPE_END = 1015
# what is not wall on the left half, for _wall_light: the column, the screen, the pipes, the valves
MENU_NOT_WALL = ((236, 160, 340, 570), (320, 170, 800, 610), (0, 305, 250, 360), (0, 415, 250, 465),
                 (0, 340, 125, 768), (215, 385, 252, 490), (240, 160, 415, 210), (60, 690, 330, 768))


def _wall_light(image):
    """The light on the wall of the menu's picture (RGB): its brightness where it is wall, spread over the
    rest and smoothed, as an L image of floats (mode F)."""
    from PIL import Image, ImageDraw, ImageFilter
    lum = image.convert("L")
    mask = Image.new("L", image.size, 255)
    d = ImageDraw.Draw(mask)
    for box in MENU_NOT_WALL:
        d.rectangle(box, fill=0)
    radius = 28
    weight = mask.filter(ImageFilter.GaussianBlur(radius))
    light = Image.composite(lum, Image.new("L", image.size, 0), mask).filter(ImageFilter.GaussianBlur(radius))
    w, l = weight.load(), light.load()
    out = Image.new("F", image.size)
    o = out.load()
    for y in range(image.height):
        for x in range(image.width):
            o[x, y] = l[x, y] * 255.0 / w[x, y] if w[x, y] > 8 else 0.0
    return out


def _pipe_on(px, x, y):
    """The colour at column x (>= MENU_PIPE_STRAIGHT[1], past the picture's edge too) and row y of the right
    pipe running on: its straight piece mirrored and on."""
    s0, s1 = MENU_PIPE_STRAIGHT
    k = (x - s1) % (2 * (s1 - s0))
    return px[s1 - 1 - k if k < s1 - s0 else s0 + (k - (s1 - s0)), y]


def _pipe_weight(y):
    """How much of row y is the running pipe (0 outside MENU_PIPE_BAND, rising over its feather rows)."""
    y0, y1 = MENU_PIPE_BAND
    if not y0 <= y < y1:
        return 0.0
    return min(1.0, (y - y0 + 1) / (MENU_PIPE_FEATHER + 1), (y1 - y) / (MENU_PIPE_FEATHER + 1))


def _run_pipe_on(image):
    """The right pipe run on from MENU_PIPE_END to the picture's edge, in `image` (RGB) itself."""
    px = image.load()
    for y in range(*MENU_PIPE_BAND):
        a = _pipe_weight(y)
        for x in range(MENU_PIPE_END, image.width):
            o, p = px[x, y], _pipe_on(px, x, y)
            px[x, y] = tuple(round(o[i] + (p[i] - o[i]) * a) for i in range(3))


def _menu_wings(image, lit=None):
    """The wings of vid\\465wide.bmp for the menu's picture `image` (RGB; its light measured on `lit`, the
    picture before the pipe was run on, when given): an RGB image 2 * MENU_WING x its height, the left wing
    (its edge at the right) and the right one (its edge at the left)."""
    from PIL import Image
    px = image.load()
    lx = (lit or image).load()
    w, h = image.size
    d0, d1 = MENU_DONOR
    donor_w = d1 - d0

    def smooth(values, radius):
        out = []
        for i in range(len(values)):
            part = values[max(0, i - radius):i + radius + 1]
            out.append(sum(part) / len(part))
        return out

    def wide(x, y):   # the wider wall x px out from the edge: the donor mirrored at its right end and on
        k = x % (2 * donor_w)
        dx = d1 - 1 - k if k < donor_w else d0 + (k - donor_w)
        return px[dx, y - MENU_PIPE_SHIFT if MENU_PIPE_ROWS[0] <= y < MENU_PIPE_ROWS[1] else y]

    both = Image.new("RGB", (2 * MENU_WING, h))
    out = both.load()
    for side in (0, 1):
        def own(x, y, p=px):   # the edge's own wall x px out: its last columns mirrored at the edge and on
            k = x % (2 * MENU_EDGE_STRIP)
            j = k if k < MENU_EDGE_STRIP else 2 * MENU_EDGE_STRIP - 1 - k
            return p[w - 1 - j, y] if side else p[j, y]

        edge = [sum(sum(own(x, y, lx)) for x in range(MENU_EDGE_STRIP)) / (3.0 * MENU_EDGE_STRIP) for y in range(h)]
        around = smooth(edge, 8)
        seam = [abs(edge[y] - around[y]) >= MENU_SEAM_STEP for y in range(h)]
        seam = [any(seam[max(0, y - 1):y + 2]) for y in range(h)]
        # the wider wall made the edge's colour row by row, channel by channel (the two edges' walls differ in
        # hue too: the left one greener, the right one redder)
        light = [smooth([sum(own(x, y, lx)[i] for x in range(MENU_EDGE_STRIP)) / MENU_EDGE_STRIP for y in range(h)],
                        MENU_LIGHT_ROWS // 2) for i in range(3)]
        theirs = [smooth([sum(wide(x, y)[i] for x in range(MENU_EDGE_BLEND)) / MENU_EDGE_BLEND for y in range(h)],
                         MENU_LIGHT_ROWS // 2) for i in range(3)]
        for y in range(h):
            gain = [light[c][y] / theirs[c][y] if theirs[c][y] > 1 else 1.0 for c in range(3)]
            pipe = _pipe_weight(y) if side and lit is not None else 0.0
            for x in range(MENU_WING):
                a = 0.0 if seam[y] else min(1.0, x / MENU_EDGE_BLEND)
                o, f = own(x, y, lx if pipe else px), wide(x, y)
                c = [o[i] + (f[i] * gain[i] - o[i]) * a for i in range(3)]
                if pipe:   # the right pipe on, over the wall the wing has there
                    p = _pipe_on(px, w + x, y)
                    c = [c[i] + (p[i] - c[i]) * pipe for i in range(3)]
                dark = 1.0 - (1.0 - MENU_WING_DARK) * x / (MENU_WING - 1)
                out[MENU_WING + x if side else MENU_WING - 1 - x, y] = tuple(
                    min(255, max(0, round(c[i] * dark))) for i in range(3))
    return both


def make_menu_background(vid_folder, background_output, wide_output):
    """Writes `background_output` (vid\\465back.vid) and `wide_output` (vid\\465wide.bmp) from vid\\465back.vid
    in `vid_folder`. Returns False (and writes nothing) when it is not the picture this expects."""
    import json
    import shutil
    import tempfile
    from PIL import Image
    import map_tool

    path = os.path.join(vid_folder, "465back.vid")
    if not os.path.isfile(path):
        return False
    work = tempfile.mkdtemp(prefix="menuback_")
    try:
        folder = os.path.join(work, "465")
        map_tool.unpack(path, folder)
        meta = json.load(open(os.path.join(folder, "vid.json"), encoding="utf-8"))
        if meta["kind"] != "sprite" or (meta["width"], meta["height"]) != (1024, 768) or meta["frameCount"] != 1:
            return False
        sheet = Image.open(os.path.join(folder, "frames.png")).convert("RGBA")
        image = sheet.convert("RGB")
        px = image.load()
        sx, sy, step = MENU_SOCKET
        for k in range(7):   # the seven sockets: dark holes in a bright rim, where menu.lgc puts the buttons
            hole = sum(px[sx, sy + k * step]) / 3
            rim = max(sum(px[sx + dx, sy + k * step]) / 3 for dx in range(-19, -12))
            if hole > 70 or rim < hole + 60:
                return False

        # the side column
        x0, x1 = MENU_COLUMN
        pieces = [MENU_SIDE_PIECES[0]] + [MENU_SIDE_PIECES[1]] * (MENU_SIDE_SOCKETS - 2) + [MENU_SIDE_PIECES[2]]
        column = Image.new("RGB", (x1 - x0, sum(b - a for a, b in pieces)))
        rows = []   # the picture's row each row of the column comes from
        for a, b in pieces:
            column.paste(image.crop((x0, a, x1, b)), (0, len(rows)))
            rows += range(a, b)
        light = _wall_light(image).load()
        left, top = x0 - MENU_SIDE_SHIFT, MENU_SIDE_PIECES[0][0]
        width = MENU_COLUMN_FRONT - left   # the part left of the game's column, which stays in front
        out = image.copy()
        o, c = out.load(), column.load()
        fade_y = MENU_SIDE_FADE
        # the column's own left edge in each row: the first pixel brighter than the wall (the pipes that run into
        # the game's column are not searched), its dark rim with it, the lowest of the row and its neighbours (no
        # notches); left of it the picture's wall stays, so the pipe that runs into the side column meets it
        found = []
        for y in range(column.height):
            s0 = MENU_PIPES_IN if any(a <= rows[y] < b for a, b in MENU_PIPES_IN_ROWS) else MENU_EDGE_SCAN[0]
            found.append(next((x - x0 for x in range(s0, MENU_EDGE_SCAN[1])
                               if sum(px[x, rows[y]]) / 3 > MENU_EDGE_LIGHT * max(light[x, rows[y]], 1)),
                              MENU_COLUMN_FRONT - x0))
        for y in range(column.height):
            edge = min(found[max(0, y - 1):y + 2]) - MENU_EDGE_RIM
            for x in range(max(0, edge - 1), width):
                here, there = light[left + x, top + y], light[x0 + x, rows[y]]
                k = min(1.0, here / there) if there > 1 else 1.0
                a = (0.5 if x < edge else 1.0) * min(1.0, (column.height - 1 - y) / fade_y)
                r, g, b = c[x, y]
                pr, pg, pb = o[left + x, top + y]
                o[left + x, top + y] = (round(pr + (r * k - pr) * a), round(pg + (g * k - pg) * a),
                                        round(pb + (b * k - pb) * a))
        # its top pipe on to the game's column, above that column's cap: the rest of its valve (the wheel and the
        # tee, whole) and then the pipe alone, as far as the game's column's top
        def side(x, y, plain=0.0):
            r, g, b = px[x0 + x, rows[y]]
            here, there = light[left + x, top + y], light[x0 + x, rows[y]]
            k = min(1.0, here / there) if there > 1 else 1.0
            k += (1.0 - k) * plain
            o[left + x, top + y] = (round(r * k), round(g * k), round(b * k))
        v0, v1, vy0, vy1 = MENU_VALVE
        for y in range(vy0 - top, vy1 - top):
            for x in range(width, v1 - MENU_SIDE_SHIFT - left):
                side(x, y)
        p0, p1 = MENU_PIPE
        a0, a1 = v1 - MENU_SIDE_SHIFT - left, MENU_ELBOW[0] - left
        for y in range(p0 - top, p1 - top):
            for x in range(a0, a1):
                side(x, y, (x - a0) / (a1 - a0))   # its light into the game's pipe's at the joint
        # and the game's column's elbow (its pipe up from the cap and to the right) becomes a joint: the straight
        # pipe right of the valve runs through it both ways, its leg from the cap meeting it from below
        e0, e1 = MENU_ELBOW
        for y in range(p0, p1):
            for x in range(e0, e1):
                o[x, y] = px[MENU_STRAIGHT + (x - e0) % (MENU_STRAIGHT_W), y]
        _run_pipe_on(out)   # the right pipe on to the edge, so it goes on into the wall beyond it
        result = sheet.copy()
        result.paste(out, (0, 0))
        result.putalpha(sheet.getchannel("A"))
        result.save(os.path.join(folder, "frames.png"))
        map_tool.pack(folder, background_output)

        _menu_wings(out, image).save(wide_output, "BMP")
        return True
    finally:
        shutil.rmtree(work, ignore_errors=True)


# OpenLocoland's four buttons in the side column of the main menu (menu.lgc; vid\949olbutt.vid, VID 949, a
# texture like the game's buttons, vid\467butt.vid, VID 467, it is made from): the game's disc in its five
# looks (VID 467's animations STAND, STOP_MOVE - the page that is open -, GO under the mouse, START_MOVE,
# OPEN off), with the sign taken away - each look's disc is the middle value of its seven buttons', pixel by
# pixel, so no sign is left - and a sign of ours drawn on in the colour of that look's sign (the "?" button's,
# by the pixels that differ most from the bare disc; the off look's sign blurred as the game's are):
# direction 0 OpenLocoland's page (the OL of its logo with the bar under the letters), 1 the map editor (a
# hammer and a wrench crossed), 2 multiplayer (two arrows, one each way: the MULTIPLAYER page), 3
# the mods (a cog) - all drawn here in the signs' lines. frame = look * 4 + direction, as VID 467's frames
# are look * 7 + direction.
MENU_SIGNS = ("ol", "editor", "multi", "mods")   # the directions, top to bottom
MENU_BUTTONS = len(MENU_SIGNS)
MENU_SIGNS_OFF = ()   # drawn off in every look: a page not there yet, but its mouse tip shows (menu.lgc)
MENU_BUTTON_LOOKS = 5
MENU_BUTTON_TILE = 35
MENU_SIGN_LIT = 0.06     # the share of the "?" button's pixels taken as its sign
MENU_OLD_SIGN = 60       # a pixel this near the sign's colour (the sum of the three differences) is a sign's
MENU_DISC_INSIDE = 10.5  # the disc inside the ring round its sign, px from its middle
MENU_SIGN_OFF = 0.6      # the off look's sign, as dark as its disc times this
MENU_SIGN_SCALE = 4      # the signs drawn this many times as big, then reduced: soft edges as the game's


def _menu_sign(name):
    """The coverage (L, MENU_BUTTON_TILE square: 255 the sign, 0 the disc) of one of the side column's signs,
    as the game's signs are drawn: lines about two pixels wide with soft edges (drawn MENU_SIGN_SCALE times
    as big and reduced), open shapes, not much ink - so they sit in the disc as the game's do."""
    from PIL import Image, ImageDraw
    n, k = MENU_BUTTON_TILE, MENU_SIGN_SCALE
    big = Image.new("L", (n * k, n * k), 0)
    d = ImageDraw.Draw(big)

    def at(points):   # a pixel's middle, in the big picture
        return [((x + 0.5) * k, (y + 0.5) * k) for x, y in points]

    def line(points, width=2.0):
        d.line(at(points), fill=255, width=round(width * k), joint="curve")

    def ring(x0, y0, x1, y1, width=2.0):
        (a0, b0), (a1, b1) = at([(x0, y0), (x1, y1)])
        d.ellipse((a0, b0, a1, b1), outline=255, width=round(width * k))

    if name == "multi":    # two arrows, one each way
        line([(9, 12), (24, 12)])
        d.polygon(at([(27, 12), (23, 9), (23, 15)]), fill=255)
        line([(11, 22), (26, 22)])
        d.polygon(at([(8, 22), (12, 19), (12, 25)]), fill=255)
    elif name == "mods":   # a cog: its ring and eight short teeth
        import math
        ring(11, 11, 23, 23)
        for t in range(8):
            a = t * math.pi / 4
            line([(17 + 6.5 * math.cos(a), 17 + 6.5 * math.sin(a)), (17 + 9.5 * math.cos(a), 17 + 9.5 * math.sin(a))], 2.5)
    elif name == "editor":   # a hammer and a wrench crossed
        line([(11, 24), (19, 16)])                          # the wrench's handle
        ring(18, 8, 26, 16)                                 # its ring
        d.polygon(at([(22.5, 6), (29, 6), (29, 12.5)]), fill=0)   # its open jaw
        line([(24, 24), (14, 14)])                          # the hammer's handle
        line([(9, 14), (14, 9)], 3.0)                       # its head
    else:                  # OL: the O's top right corner cut as in the logo, a bar under each letter
        # (all of it within MENU_DISC_INSIDE of the middle, as the game's signs keep off the disc's rim)
        line([(10, 10), (13.5, 10), (15.5, 12), (15.5, 21), (10, 21), (10, 10)])
        line([(19, 10), (19, 21), (24, 21)])
        line([(10, 24), (15.5, 24)])
        line([(19, 24), (24, 24)])
    return big.resize((n, n), Image.BOX)


def make_menu_buttons(vid_folder, output):
    """Writes `output` (vid\\949olbutt.vid) from vid\\467butt.vid and vid\\455icon.vid in `vid_folder`. Returns
    False (and writes nothing) when they are not the images this expects."""
    import csv
    import json
    import shutil
    import tempfile
    from PIL import Image, ImageFilter
    import map_tool

    work = tempfile.mkdtemp(prefix="menubuttons_")
    try:
        folders = {}
        for name in ("467butt", "455icon"):
            path = os.path.join(vid_folder, name + ".vid")
            if not os.path.isfile(path):
                return False
            folders[name] = os.path.join(work, name)
            map_tool.unpack(path, folders[name])
        meta = json.load(open(os.path.join(folders["467butt"], "vid.json"), encoding="utf-8"))
        atlas = json.load(open(os.path.join(folders["455icon"], "vid.json"), encoding="utf-8"))
        if (meta["kind"] != "texture" or meta["frameCount"] != 35 or meta.get("textures") != 1
                or atlas["kind"] != "texture" or (atlas["width"], atlas["height"]) != (40, 40)):
            return False

        def table(folder):
            with open(os.path.join(folder, "tiles.tsv"), encoding="utf-8") as f:
                return list(csv.DictReader((l for l in f if not l.startswith("#")), delimiter="\t"))
        tiles = table(folders["467butt"])
        sheet = Image.open(os.path.join(folders["467butt"], "texture_000.png")).convert("RGBA")
        n = MENU_BUTTON_TILE

        def tile(frame):
            t = tiles[frame]
            x, y, w, h = (int(t[c]) for c in ("offsetX", "offsetY", "width", "height"))
            if (w, h) != (n, n):
                raise ValueError("a tile of another size")
            return sheet.crop((x, y, x + n, y + n))
        signs = [_menu_sign(s) for s in MENU_SIGNS]

        frames = []   # (image, VID 467's tile row of that look, for its place)
        try:
            for look in range(MENU_BUTTON_LOOKS):
                discs = [tile(look * 7 + d) for d in range(7)]
                ps = [d.load() for d in discs]
                middle = Image.new("RGBA", (n, n))
                b = middle.load()
                for yy in range(n):
                    for xx in range(n):
                        b[xx, yy] = tuple(sorted(p[xx, yy][c] for p in ps)[3] for c in range(4))
                q = discs[4].load()   # the "?" button: its sign is what differs most from the middle disc
                diff = sorted(((sum(abs(q[xx, yy][c] - b[xx, yy][c]) for c in range(3)), q[xx, yy][:3])
                               for yy in range(n) for xx in range(n) if q[xx, yy][3]), reverse=True)
                lit = sorted((c for _, c in diff[:max(1, int(len(diff) * MENU_SIGN_LIT))]), key=sum)
                disc = sum(sum(b[xx, n // 2][:3]) for xx in range(8, n - 8)) / (n - 16)
                if look == MENU_BUTTON_LOOKS - 1:   # off: a dim sign, darker than its disc, blurred
                    colour = tuple(round(sum(b[xx, n // 2][i] for xx in range(8, n - 8)) / (n - 16) * MENU_SIGN_OFF)
                                   for i in range(3))
                    old_sign = lambda v: sum(v[:3]) < disc * 0.8
                elif sum(lit[len(lit) // 2]) > disc:   # a lit sign: its brightest green
                    colour = lit[len(lit) * 9 // 10][:3]
                    old_sign = lambda v: sum(abs(v[i] - colour[i]) for i in range(3)) < MENU_OLD_SIGN
                else:   # a dark sign: its darkest, as the game's unlit signs read (its middle is the edges' mix)
                    colour = lit[len(lit) // 10][:3]
                    old_sign = lambda v: sum(abs(v[i] - colour[i]) for i in range(3)) < MENU_OLD_SIGN
                # the bare disc: the middle of the seven, and where signs overlapped so much that it still holds
                # some (in the disc's middle), filled from around, from the outside in
                bare = middle
                b = bare.load()
                c0 = (n - 1) / 2
                left = {(xx, yy) for yy in range(n) for xx in range(n)
                        if (xx - c0) ** 2 + (yy - c0) ** 2 <= MENU_DISC_INSIDE ** 2 and old_sign(b[xx, yy])}
                left |= {(xx + dx, yy + dy) for xx, yy in left for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))}
                while left:
                    done = {}
                    for xx, yy in left:
                        near = [b[xx + dx, yy + dy] for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))
                                if (xx + dx, yy + dy) not in left]
                        if near:
                            done[xx, yy] = tuple(sum(v[i] for v in near) // len(near) for i in range(4))
                    if not done:
                        break
                    for xy, v in done.items():
                        b[xy] = v
                    left -= set(done)
                for sign in signs:
                    cover = sign.filter(ImageFilter.GaussianBlur(1.0)) if look == MENU_BUTTON_LOOKS - 1 else sign
                    image = bare.copy()
                    o, s = image.load(), cover.load()
                    for yy in range(n):
                        for xx in range(n):
                            a = s[xx, yy] / 255
                            if a and o[xx, yy][3]:
                                o[xx, yy] = tuple(round(o[xx, yy][i] + (colour[i] - o[xx, yy][i]) * a)
                                                  for i in range(3)) + (o[xx, yy][3],)
                    frames.append((image, tiles[look * 7]))
        except ValueError:
            return False
        for d, name in enumerate(MENU_SIGNS):   # a button not there yet: the off look in every look
            if name in MENU_SIGNS_OFF:
                off = frames[(MENU_BUTTON_LOOKS - 1) * MENU_BUTTONS + d][0]
                for look in range(MENU_BUTTON_LOOKS - 1):
                    frames[look * MENU_BUTTONS + d] = (off, frames[look * MENU_BUTTONS + d][1])
        per_row = 256 // n
        out = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
        folder = folders["467butt"]
        header = list(tiles[0].keys())
        with open(os.path.join(folder, "tiles.tsv"), "w", encoding="utf-8", newline="\n") as f:
            f.write("\t".join(header) + "\n")
            for k, (image, model) in enumerate(frames):
                ox, oy = k % per_row * n, k // per_row * n
                out.paste(image, (ox, oy))
                row = dict(model, tile=k, texture=0, offsetX=ox, offsetY=oy, next=0)
                row["unknown_00"] = tiles[0]["unknown_00"] if k == 0 else "0x00000000"
                f.write("\t".join(str(row[c]) for c in header) + "\n")
        out.save(os.path.join(folder, "texture_000.png"))
        json.dump(dict(meta, frameCount=len(frames)), open(os.path.join(folder, "vid.json"), "w", encoding="utf-8"),
                  indent=2)
        map_tool.pack(folder, output)
        return True
    finally:
        shutil.rmtree(work, ignore_errors=True)


def _frame_ref(frame):
    """A DATA record that reuses an earlier frame: size 2, then the frame index."""
    return struct.pack("<IIh", 6, 2, frame)


if __name__ == "__main__":
    import sys
    if len(sys.argv) == 3:
        print("patched" if fix_fort_cannon(sys.argv[1], sys.argv[2]) else "unknown layout, copied")
    elif len(sys.argv) == 4:
        for n in fix_objects_res(sys.argv[1], sys.argv[2], sys.argv[3]):
            print("->", n)
    else:
        sys.exit("usage: patch_data.py <objects.res> <game wav folder> <output objects.res>\n"
                 "       patch_data.py <vid\\110.vid> <output vid>")
