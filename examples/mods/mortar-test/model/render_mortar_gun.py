# Blender (5.2) script: the mortar car's gun of the mortar-test mod, rendered the way the game's sprites look.
#
#   blender -b --factory-startup -P render_mortar_gun.py -- <out folder> [<cell px, 100>] [preview]
#
# (preview: STAND in eight directions and the firing of direction 8 only, for a look.)
#
# The game's car mortar crossed with Charybdis's living mortar: an armoured olive turret on a riveted drum, drawn
# like the game's car guns (VID 21, 26), holding a living barrel like Charybdis's (VID 258) - a mottled ochre bulb,
# neck and flared lip - tilted 55 degrees. The frames come out in the game's
# order for a row with nDir 32, STAND 1 and FIGHT 6 (the game's car gun VID 26 has the same): STAND in the 32
# directions (frames 0-31), then FIGHT, direction by direction, its 6 steps each (32 + 6 * direction + step) - the
# barrel's recoil and the muzzle's flash. For every frame two PNGs: color_NNN.png (RGBA) and height_NNN.png (16-bit grey, (world Z + 1) /
# 256, 0 = empty). The scene is also saved as mortar_gun.blend in the out folder.
#
# The camera and the light are those measured on the game's sprites (docs/dev/mods.md "A picture of one's own"):
# orthographic, pitched 45 degrees (Blender: Rotation X 45, location y = -z), looking north; 1 Blender unit = 1 screen
# pixel across; direction 0 is north (into the screen), the following ones turn clockwise seen from above; the light
# from the left, the viewer's side and above.
import bpy, math, os, sys
from mathutils import Vector

args = sys.argv[sys.argv.index("--") + 1:]
OUT = os.path.abspath(args[0])
CELL = int(args[1]) if len(args) > 1 else 100
NDIR = 32
# FIGHT, step by step as the game's car guns fire (VID 26): the barrel's recoil along its axis (px), a flash that lights
# the whole gun - strongest in the second and third steps, gone by the sixth -, and the living barrel's reaction as
# Charybdis's mortar has it: the bulb squeezes the shell out and the lip opens, then it swells back and settles
#        recoil  flash  bulb  lip
FIGHT = [(-2.0, 0.6, 0.86, 1.15), (-4.0, 1.0, 0.82, 1.25), (-3.0, 0.9, 0.92, 1.15), (-2.0, 0.6, 1.06, 1.0),
         (-1.0, 0.3, 1.03, 0.97), (0.0, 0.1, 1.0, 1.0)]
THETA = math.radians(45)
LIGHT = Vector((-0.49, -0.35, 0.80))                    # toward the light: left, toward the viewer, up
TILT = math.radians(55)
os.makedirs(OUT, exist_ok=True)

bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene


def material(name, rgb, metallic=0.85, roughness=0.32, worn=None):
    """A metal; `worn` = (dark, light) colours for the game's look: the base colour mottled between them by a fine
    noise, darker grime in pits and seams (a Voronoi), and a little bump - not a smooth computer-graphics surface."""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*rgb, 1)
    b.inputs["Metallic"].default_value = metallic
    b.inputs["Roughness"].default_value = roughness
    if worn:
        tc = nt.nodes.new("ShaderNodeTexCoord")
        noise = nt.nodes.new("ShaderNodeTexNoise")
        noise.inputs["Scale"].default_value = 0.14   # patches of a few pixels: finer ones average out in a pixel
        noise.inputs["Detail"].default_value = 8
        noise.inputs["Roughness"].default_value = 0.65
        ramp = nt.nodes.new("ShaderNodeValToRGB")
        ramp.color_ramp.elements[0].position = 0.38
        ramp.color_ramp.elements[0].color = (*worn[0], 1)
        ramp.color_ramp.elements[1].position = 0.62
        ramp.color_ramp.elements[1].color = (*worn[1], 1)
        pits = nt.nodes.new("ShaderNodeTexVoronoi")
        pits.inputs["Scale"].default_value = 0.3
        edge = nt.nodes.new("ShaderNodeMapRange")
        edge.inputs["From Min"].default_value = 0.0
        edge.inputs["From Max"].default_value = 0.3
        edge.inputs["To Min"].default_value = 0.3
        edge.inputs["To Max"].default_value = 1.0
        mix = nt.nodes.new("ShaderNodeVectorMath")   # the mottled colour darkened in the pits (a plain scale)
        mix.operation = "SCALE"
        bump = nt.nodes.new("ShaderNodeBump")
        bump.inputs["Strength"].default_value = 0.5
        nt.links.new(tc.outputs["Object"], noise.inputs["Vector"])
        nt.links.new(tc.outputs["Object"], pits.inputs["Vector"])
        nt.links.new(noise.outputs["Fac"], ramp.inputs["Fac"])
        nt.links.new(pits.outputs["Distance"], edge.inputs["Value"])
        nt.links.new(ramp.outputs["Color"], mix.inputs[0])
        nt.links.new(edge.outputs["Result"], mix.inputs["Scale"])
        nt.links.new(mix.outputs["Vector"], b.inputs["Base Color"])
        nt.links.new(noise.outputs["Fac"], bump.inputs["Height"])
        nt.links.new(bump.outputs["Normal"], b.inputs["Normal"])
    return m


# the game's car guns: olive armour with hard yellow highlights, darker iron below, khaki barrels
OLIVE = material("olive armour", (0.42, 0.44, 0.17), 0.45, 0.4, worn=((0.16, 0.18, 0.05), (0.62, 0.62, 0.24)))
DARK = material("dark iron", (0.10, 0.12, 0.05), 0.4, 0.5, worn=((0.03, 0.04, 0.02), (0.20, 0.22, 0.09)))


def flesh():
    """Charybdis's mortar's ochre, mottled with brown patches (a noise in the object's own space), a little bumpy."""
    m = bpy.data.materials.new("living ochre")
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    b.inputs["Metallic"].default_value = 0.15
    b.inputs["Roughness"].default_value = 0.45
    tc = nt.nodes.new("ShaderNodeTexCoord")
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 0.16
    noise.inputs["Detail"].default_value = 6
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].position = 0.44
    ramp.color_ramp.elements[0].color = (0.30, 0.17, 0.05, 1)
    ramp.color_ramp.elements[1].position = 0.56
    ramp.color_ramp.elements[1].color = (0.95, 0.78, 0.36, 1)
    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.6
    nt.links.new(tc.outputs["Object"], noise.inputs["Vector"])
    nt.links.new(noise.outputs["Fac"], ramp.inputs["Fac"])
    nt.links.new(ramp.outputs["Color"], b.inputs["Base Color"])
    nt.links.new(noise.outputs["Fac"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], b.inputs["Normal"])
    return m


FLESH = flesh()
SOOT = material("soot", (0.02, 0.02, 0.02), 0.0, 0.9)

pivot = bpy.data.objects.new("pivot", None)
sc.collection.objects.link(pivot)
SCALE = 1.05   # the model below in px: about 37 x 42 px seen from above, as the game's car guns (VID 21, 26)
pivot.scale = (SCALE, SCALE, SCALE)


def add(obj, mat, parent=None, bevel=0.0):
    obj.data.materials.append(mat)
    obj.parent = parent or pivot
    if bevel:
        b = obj.modifiers.new("bevel", "BEVEL")
        b.width = bevel
        b.segments = 2
    bpy.ops.object.shade_smooth()
    return obj


def box(size, location, mat, bevel, parent=None):
    bpy.ops.mesh.primitive_cube_add(size=1, location=location)
    o = add(bpy.context.object, mat, parent, bevel)
    o.scale = size
    return o


# the drum it turns on, riveted round its side
bpy.ops.mesh.primitive_cylinder_add(vertices=40, radius=14.5, depth=9, location=(0, 0, 4.5))
add(bpy.context.object, DARK, bevel=0.6)
for k in range(12):
    a = 2 * math.pi * k / 12
    bpy.ops.mesh.primitive_uv_sphere_add(segments=8, ring_count=6, radius=1.4, location=(14.7 * math.cos(a), 14.7 * math.sin(a), 5))
    add(bpy.context.object, OLIVE)
bpy.ops.mesh.primitive_cylinder_add(vertices=40, radius=13.5, depth=3, location=(0, 0, 10))
add(bpy.context.object, OLIVE, bevel=0.5)
# the armoured housing - a big round pot, as on the game's car mortar -, a hatch's dome at its back with a periscope,
# boxes on its sides
bpy.ops.mesh.primitive_uv_sphere_add(segments=40, ring_count=20, radius=13, location=(0, -1, 13))
add(bpy.context.object, OLIVE).scale = (1, 1, 0.72)
bpy.ops.mesh.primitive_torus_add(major_radius=12.6, minor_radius=1.3, major_segments=40, minor_segments=10, location=(0, -1, 14))
add(bpy.context.object, DARK)
bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=12, radius=7, location=(0, -7, 20))
add(bpy.context.object, OLIVE).scale = (1, 1, 0.7)
bpy.ops.mesh.primitive_cylinder_add(vertices=12, radius=1.6, depth=4, location=(3.5, -8, 24.5))
add(bpy.context.object, DARK)
for x in (-13.5, 13.5):
    box((6, 12, 9), (x, -3, 12), DARK, 1.4)
    for y in (-6, 0):
        bpy.ops.mesh.primitive_uv_sphere_add(segments=8, ring_count=6, radius=1.0, location=(x * 1.19, y, 13.5))
        add(bpy.context.object, OLIVE)
# the cheeks that hold the barrel's trunnion
for x in (-9, 9):
    box((6, 13, 11), (x, 2, 17), OLIVE, 1.6)

# the barrel: a pivot at the trunnion, tilted 55 degrees forward (north), recoiling along its own axis
trunnion = bpy.data.objects.new("trunnion", None)
sc.collection.objects.link(trunnion)
trunnion.parent = pivot
trunnion.location = (0, 2, 18)
trunnion.rotation_euler = (-TILT, 0, 0)   # the barrel's axis (local +Z) leans toward +Y, north; local +Y is its underside
slide = bpy.data.objects.new("slide", None)
sc.collection.objects.link(slide)
slide.parent = trunnion

bpy.ops.mesh.primitive_cylinder_add(vertices=24, radius=4.5, depth=19, location=(0, 0, 0))   # the axle through the cheeks
add(bpy.context.object, DARK, trunnion).rotation_euler = (0, math.pi / 2, 0)
# the barrel: Charybdis's living mortar (VID 258) - a bulb, a neck and a flared lip of mottled ochre - held in the
# turret's olive clamps
bpy.ops.mesh.primitive_uv_sphere_add(segments=32, ring_count=16, radius=9.5, location=(0, 0, 3))   # the bulb
bulb = add(bpy.context.object, FLESH, slide, 0.0)
bulb.scale = (1, 1, 1.05)
bpy.ops.mesh.primitive_cone_add(vertices=32, radius1=7.5, radius2=5.8, depth=4, location=(0, 0, 11.5))   # the neck
neck = add(bpy.context.object, FLESH, slide)
bpy.ops.mesh.primitive_cone_add(vertices=32, radius1=5.8, radius2=7.8, depth=3.5, location=(0, 0, 15))   # the lip
lip = add(bpy.context.object, FLESH, slide)
bpy.ops.mesh.primitive_torus_add(major_radius=7.6, minor_radius=1.5, major_segments=32, minor_segments=10, location=(0, 0, 16.9))
lip_ring = add(bpy.context.object, FLESH, slide)
# the bore: a tube cut down through the lip, the neck and the bulb, sooty inside (the cut's faces take the cutter's
# material), so the barrel is hollow and its inside is lower than its rim in the height pass too
bpy.ops.mesh.primitive_cylinder_add(vertices=32, radius=4.6, depth=20, location=(0, 0, 12))
cutter = bpy.context.object
cutter.data.materials.append(SOOT)
cutter.parent = slide
cutter.hide_render = True
cutter.display_type = "WIRE"
for part in (bulb, neck, lip):
    bore = part.modifiers.new("bore", "BOOLEAN")
    bore.operation = "DIFFERENCE"
    bore.object = cutter
    bore.solver = "EXACT"
    bore.material_mode = "TRANSFER"

for z, r in ((-1.0, 8.6), (8.0, 8.4)):   # the clamps
    bpy.ops.mesh.primitive_torus_add(major_radius=r, minor_radius=1.5, major_segments=32, minor_segments=8, location=(0, 0, z))
    add(bpy.context.object, OLIVE, slide)
bpy.ops.mesh.primitive_cylinder_add(vertices=16, radius=2.0, depth=10, location=(0, 9.0, 3))   # the recoil cylinder under it
add(bpy.context.object, DARK, slide)

sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
SUN = 5.0
sun.data.energy = SUN
sun.rotation_euler = LIGHT.normalized().to_track_quat("Z", "Y").to_euler()
sc.collection.objects.link(sun)
world = bpy.data.worlds.new("world")
sc.world = world
world.use_nodes = True
bg = world.node_tree.nodes["Background"]
bg.inputs["Color"].default_value = (0.55, 0.6, 0.7, 1)
bg.inputs["Strength"].default_value = 0.25

cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
cam.data.type = "ORTHO"
cam.data.ortho_scale = CELL
cam.data.clip_end = 5000
D = 1000
cam.location = (0, -D * math.cos(THETA), D * math.sin(THETA))
cam.rotation_euler = (math.pi / 2 - THETA, 0, 0)
sc.collection.objects.link(cam)
sc.camera = cam

r = sc.render
r.engine = "CYCLES"
sc.cycles.device = "CPU"
sc.cycles.use_denoising = False
r.resolution_x = r.resolution_y = CELL
r.resolution_percentage = 100
r.film_transparent = True
r.dither_intensity = 0
r.image_settings.file_format = "PNG"

# height pass: emission = (world Z + 1) / 256, no filtering, linear output
hm = bpy.data.materials.new("height")
hm.use_nodes = True
nt = hm.node_tree
nt.nodes.clear()
geo = nt.nodes.new("ShaderNodeNewGeometry")
sep = nt.nodes.new("ShaderNodeSeparateXYZ")
plus = nt.nodes.new("ShaderNodeMath")
plus.operation = "ADD"
plus.inputs[1].default_value = 1
div = nt.nodes.new("ShaderNodeMath")
div.operation = "DIVIDE"
div.inputs[1].default_value = 256
em = nt.nodes.new("ShaderNodeEmission")
out = nt.nodes.new("ShaderNodeOutputMaterial")
nt.links.new(geo.outputs["Position"], sep.inputs[0])
nt.links.new(sep.outputs["Z"], plus.inputs[0])
nt.links.new(plus.outputs[0], div.inputs[0])
nt.links.new(div.outputs[0], em.inputs["Color"])
nt.links.new(em.outputs[0], out.inputs["Surface"])

# the scene's data only: a save of the whole file (wm.save_as_mainfile) also stores the file browser's last folder of
# the computer that made it
bpy.data.libraries.write(os.path.join(OUT, "mortar_gun.blend"), set(bpy.data.scenes), compress=True)


# the muzzle's flash: a warm light at the mouth, on only while firing
flash = bpy.data.objects.new("flash", bpy.data.lights.new("flash", "POINT"))
flash.data.color = (1.0, 0.85, 0.5)
flash.data.shadow_soft_size = 3
flash.data.energy = 0
sc.collection.objects.link(flash)
flash.parent = slide
flash.location = (0, 0, 22)


def render(frame, direction, recoil, glow=0.0, squeeze=1.0, open_=1.0):
    pivot.rotation_euler = (0, 0, -2 * math.pi * direction / NDIR)
    slide.location = (0, 0, recoil)
    bulb.scale = (squeeze, squeeze, 1.05 * (2 - squeeze))   # narrower and longer when it squeezes
    lip.scale = (open_, open_, 1)
    lip_ring.scale = (open_, open_, 1)
    flash.data.energy = 120000 * glow
    sun.data.energy = SUN * (1 + 1.3 * glow)
    bpy.context.view_layer.update()
    sc.view_layers[0].material_override = None
    bg.inputs["Strength"].default_value = 0.25
    sc.cycles.samples = 64
    sc.cycles.filter_width = 1.0
    sc.view_settings.view_transform = "Standard"
    r.image_settings.color_mode = "RGBA"
    r.image_settings.color_depth = "8"
    r.filepath = os.path.join(OUT, "color_%03d.png" % frame)
    bpy.ops.render.render(write_still=True)
    sc.view_layers[0].material_override = hm
    bg.inputs["Strength"].default_value = 0
    sc.cycles.samples = 1
    sc.cycles.filter_width = 0.01
    sc.view_settings.view_transform = "Raw"
    r.image_settings.color_mode = "BW"
    r.image_settings.color_depth = "16"
    r.filepath = os.path.join(OUT, "height_%03d.png" % frame)
    bpy.ops.render.render(write_still=True)


if "preview" in args:
    for d in (0, 4, 8, 12, 16, 20, 24, 28):
        render(d, d, 0.0)
    for s, step in enumerate(FIGHT):   # the firing of direction 8
        render(NDIR + 8 * len(FIGHT) + s, 8, *step)
    sys.exit(0)
for d in range(NDIR):
    render(d, d, 0.0)
for d in range(NDIR):
    for s, step in enumerate(FIGHT):
        render(NDIR + d * len(FIGHT) + s, d, *step)
