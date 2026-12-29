"""Models and renders the plugin's hardware unit in Blender.

    pip install bpy numpy pillow
    python3 Panel/panel.py --out Assets [--width 2800] [--samples 96]

Millimetres. On the front plate x runs right from its left edge and y runs down from its top edge.
The camera is square to the front plate and raised, with a shifted lens, so the plate keeps its true
shape while the top cover shows. The unit is an original design. Writes unit.jpg. The plugin draws the
display, the lamps and the knob's mark itself, so the numbers below must match Source/Editor.cpp.
"""
import argparse
import math
import os

import bpy
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
W, H, DEPTH = 360.0, 74.0, 235.0
CANVAS_W, CANVAS_H = 400.0, 132.0
PLATE_X, PLATE_Y = 20.0, 38.0                     # the plate's top left corner on the canvas
EYE_Y, EYE_Z = 190.0, 900.0                       # camera above the plate's centre, and in front of it
SCREEN = (84.0, 9.0, 264.0, 47.0)
KEYS = [(84.0 + 30.6 * i, 59.5, 111.0 + 30.6 * i, 66.5) for i in range(6)]
LABELS = ["LEVEL", "BODY", "FILTER", "OUTPUT", "PHASE", "COMPARE"]
LABEL_Y, LAMP_DX = 54.6, 1.6
KNOB = (314.0, 37.0, 23.0, 20.0)                  # centre, radius, height


def loc(x, y, z=0.0):
    return Vector((x - W / 2, H / 2 - y, z))


def material(name, colour, rough=0.5, metal=0.0, grain=None, **inputs):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    n, l = m.node_tree.nodes, m.node_tree.links
    b = n["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*colour, 1)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    for key, value in inputs.items():
        b.inputs[key].default_value = value
    if grain:                                     # bead-blasted texture: scale, depth
        coords, noise, bump = n.new("ShaderNodeTexCoord"), n.new("ShaderNodeTexNoise"), n.new("ShaderNodeBump")
        l.new(coords.outputs["Object"], noise.inputs["Vector"])
        noise.inputs["Scale"].default_value = grain[0]
        bump.inputs["Strength"].default_value = 0.25
        bump.inputs["Distance"].default_value = grain[1]
        l.new(noise.outputs["Fac"], bump.inputs["Height"])
        l.new(bump.outputs["Normal"], b.inputs["Normal"])
    return m


def turned(name, colour, rough):
    """Metal with the circular sheen of a lathe-turned face."""
    m = material(name, colour, rough, 1.0, Anisotropic=0.55)
    t = m.node_tree.nodes.new("ShaderNodeTangent")
    t.direction_type, t.axis = "RADIAL", "Z"
    m.node_tree.links.new(t.outputs["Tangent"], m.node_tree.nodes["Principled BSDF"].inputs["Tangent"])
    return m


def add(ob, mat):
    bpy.context.collection.objects.link(ob)
    if mat:
        ob.data.materials.append(mat)
    return ob


def rounded(x0, y0, x1, y1, r, n=12):
    pts = []
    for cx, cy, a0 in ((x1 - r, y0 + r, 0), (x0 + r, y0 + r, 90), (x0 + r, y1 - r, 180), (x1 - r, y1 - r, 270)):
        for i in range(n + 1):
            a = math.radians(a0 + 90 * i / n)
            p = loc(cx + r * math.cos(a), cy - r * math.sin(a))
            pts.append((p.x, p.y))
    return pts


def circle(x, y, r, n=40):
    c = loc(x, y)
    return [(c.x + r * math.cos(2 * math.pi * i / n), c.y + r * math.sin(2 * math.pi * i / n)) for i in range(n)]


def plate(name, outline, holes, z0, z1, bevel, mat):
    cu = bpy.data.curves.new(name, "CURVE")
    cu.dimensions, cu.fill_mode = "2D", "BOTH"
    cu.extrude = (z1 - z0) / 2 - bevel
    cu.bevel_depth, cu.bevel_resolution, cu.offset = bevel, 4, -bevel
    for ring in [outline] + holes:
        sp = cu.splines.new("POLY")
        sp.points.add(len(ring) - 1)
        for p, (x, y) in zip(sp.points, ring):
            p.co = (x, y, 0, 1)
        sp.use_cyclic_u = True
    ob = add(bpy.data.objects.new(name, cu), mat)
    ob.location.z = (z0 + z1) / 2
    return ob


def lathe(name, profile, centre, mat, n=240, vertical=False):
    """Surface of revolution from (radius, height) pairs, facing the viewer or, for the feet, the ceiling."""
    verts, faces = [(0, 0, profile[0][1])], []
    for r, z in profile[1:]:
        verts += [(r * math.cos(2 * math.pi * i / n), r * math.sin(2 * math.pi * i / n), z) for i in range(n)]
    faces += [(0, 1 + i, 1 + (i + 1) % n) for i in range(n)]
    for k in range(len(profile) - 2):
        a, b = 1 + k * n, 1 + (k + 1) * n
        faces += [(a + i, b + i, b + (i + 1) % n, a + (i + 1) % n) for i in range(n)]
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts, [], faces)
    me.shade_smooth()
    ob = add(bpy.data.objects.new(name, me), mat)
    ob.location = centre
    if vertical:
        ob.rotation_euler = (-math.pi / 2, 0, 0)
    ob.modifiers.new("edges", "EDGE_SPLIT").split_angle = math.radians(32)
    return ob


FONTS = {}


def text(body, x, y, cap, mat, style="Regular", spacing=1.0, align="CENTER"):
    """Printed lettering with capitals `cap` high, centred on y."""
    name = f"InstrumentSans-{style}.ttf"
    if name not in FONTS:
        FONTS[name] = bpy.data.fonts.load(os.path.join(HERE, "fonts", name))
    cu = bpy.data.curves.new(body, "FONT")
    cu.body, cu.font, cu.align_x, cu.space_character = body, FONTS[name], align, spacing
    cu.size = cap / 0.70
    ob = add(bpy.data.objects.new(body, cu), mat)
    ob.location = loc(x, y + cap / 2, 0.03)


def build():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    anodised = material("graphite anodising", (0.0065, 0.0068, 0.0078), 0.48, grain=(7.0, 0.03), **{"Specular IOR Level": 0.26})
    cover = material("cover", (0.026, 0.027, 0.030), 0.45, grain=(5.0, 0.04))
    aluminium = turned("turned aluminium", (0.80, 0.80, 0.79), 0.30)
    satin = material("satin aluminium", (0.78, 0.78, 0.77), 0.34, 1.0, grain=(9.0, 0.015))
    glass = material("display glass", (0.002, 0.002, 0.0025), 0.12, **{"Specular IOR Level": 0.04})
    print_ = material("white print", (0.80, 0.80, 0.78), 0.7)
    soft = material("grey print", (0.36, 0.36, 0.35), 0.7)
    deep = material("shadow", (0.002, 0.002, 0.002), 1.0, **{"Specular IOR Level": 0.0})
    ground = material("studio", (0.74, 0.745, 0.75), 0.9, **{"Specular IOR Level": 0.1})

    x0, y0, x1, y1 = SCREEN
    kx, ky, kr, kh = KNOB
    holes = [rounded(x0, y0, x1, y1, 1.6)]
    holes += [rounded(a - 0.35, b - 0.35, c + 0.35, d + 0.35, 1.5) for a, b, c, d in KEYS]
    holes += [circle(a + LAMP_DX, LABEL_Y, 0.85) for a, _, _, _ in KEYS]
    plate("front", rounded(0, 0, W, H, 1.6), holes, -9, 0, 0.8, anodised)
    plate("screen", rounded(x0 - 1, y0 - 1, x1 + 1, y1 + 1, 1.0), [], -6, -0.9, 0.05, glass)
    plate("inside", rounded(4, 4, W - 4, H - 4, 1.0), [], -9.5, -7, 0.05, deep)

    # Case behind the plate; the cover is a separate sheet with a field of long slots
    plate("case", rounded(1.5, 1.5, W - 1.5, H - 1.0, 1.0), [], -DEPTH, -9.6, 0.3, cover)
    slots = [rounded(W / 2 - 90 + 12 * i - 1.6, H / 2 - 34, W / 2 - 90 + 12 * i + 1.6, H / 2 + 34, 1.55) for i in range(16)]
    top = plate("cover", rounded(3, H / 2 - 109, W - 3, H / 2 + 109, 1.5), slots, 0, 1.6, 0.4, cover)
    top.rotation_euler = (-math.pi / 2, 0, 0)
    top.location = (0, H / 2 - 0.7, -(9.6 + DEPTH) / 2)
    plate("slot depth", rounded(20, H / 2 - 60, W - 20, H / 2 + 60, 1), [], 0, 0.2, 0.02, deep)
    bpy.data.objects["slot depth"].rotation_euler = (-math.pi / 2, 0, 0)
    bpy.data.objects["slot depth"].location = (0, H / 2 - 1.35, -(9.6 + DEPTH) / 2)

    for (a, b, c, d), label in zip(KEYS, LABELS):
        plate(label, rounded(a, b, c, d, 1.3), [], -6, 2.4, 0.55, satin)
        text(label, a + 4.3, LABEL_Y, 2.35, print_, spacing=1.10, align="LEFT")
        lathe(label + " lamp", [(0, -0.35), (0.6, -0.42), (0.84, -0.7), (0.84, -4)], loc(a + LAMP_DX, LABEL_Y), deep, 40)

    # The knob: solid, with a fine step at the foot and a polished chamfer
    lathe("knob recess", [(0, 0.05), (kr + 1.3, 0.05)], loc(kx, ky), deep)
    lathe("knob", [(0, kh), (kr - 1.5, kh), (kr - 0.35, kh - 0.9), (kr, kh - 1.5), (kr, 3.4), (kr - 0.5, 3.0), (kr - 0.5, 0)], loc(kx, ky), aluminium)

    text("Esco", 13.2, 16.6, 10.5, print_, style="Italic", spacing=1.02, align="LEFT")
    text("Mastering DAC", 13.7, 28.2, 2.9, soft, style="Italic", spacing=1.08, align="LEFT")
    text("wavRely", 13.7, 63.0, 3.3, soft, spacing=1.05, align="LEFT")

    floor = -H / 2 - 9.0
    for x in (-128, 128):
        for z in (-32, -DEPTH + 30):
            lathe("foot", [(0, 9.6), (21, 9.6), (22, 9.0), (22, 1.0), (21, 0)], Vector((x, floor, z)), satin, vertical=True)

    # Seamless backdrop: floor sweeping up into a wall
    pts = [(floor, 900.0), (floor, -700.0)]
    pts += [(floor + 500 * (1 - math.cos(a)), -700 - 500 * math.sin(a)) for a in [math.pi / 2 * i / 24 for i in range(1, 25)]]
    pts.append((2500.0, -1200.0))
    verts = [(x, y, z) for y, z in pts for x in (-3000.0, 3000.0)]
    me = bpy.data.meshes.new("backdrop")
    me.from_pydata(verts, [], [(2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2) for i in range(len(pts) - 1)])
    me.shade_smooth()
    add(bpy.data.objects.new("backdrop", me), ground)


def light(name, centre, size, energy, colour, target=(0, 0, -60)):
    data = bpy.data.lights.new(name, "AREA")
    data.shape, data.size, data.size_y = "RECTANGLE", size[0], size[1]
    data.energy, data.color = energy, colour
    ob = add(bpy.data.objects.new(name, data), None)
    ob.location = centre
    ob.rotation_euler = (Vector(target) - Vector(centre)).to_track_quat("-Z", "Y").to_euler()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", required=True)
    ap.add_argument("--width", type=int, default=2800)
    ap.add_argument("--samples", type=int, default=96)
    args = ap.parse_args()
    build()

    sc = bpy.context.scene
    light("overhead", (-60, 620, -80), (700, 420), 4.5e6, (1.0, 0.985, 0.965))
    light("front", (-420, 260, 760), (380, 300), 2.4e6, (1.0, 0.99, 0.98))
    light("side", (620, 160, 380), (140, 420), 0.9e6, (0.92, 0.96, 1.0))
    sc.world = bpy.data.worlds.new("world")
    sc.world.use_nodes = True
    sc.world.node_tree.nodes["Background"].inputs[0].default_value = (0.86, 0.88, 0.90, 1)
    sc.world.node_tree.nodes["Background"].inputs[1].default_value = 0.34

    cam = bpy.data.cameras.new("camera")
    cam.sensor_width, cam.lens, cam.clip_end = 36, 36 * EYE_Z / CANVAS_W, 6000
    # Canvas centre relative to the plate's centre, looked at with a shifted lens instead of a tilt
    cx = CANVAS_W / 2 - PLATE_X - W / 2
    cy = PLATE_Y + H / 2 - CANVAS_H / 2
    cam.shift_x, cam.shift_y = cx / CANVAS_W, (cy - EYE_Y) / CANVAS_W
    ob = add(bpy.data.objects.new("camera", cam), None)
    ob.location = (0, EYE_Y, EYE_Z)
    sc.camera = ob
    r = sc.render
    r.engine = "CYCLES"
    r.resolution_x, r.resolution_y = args.width, round(args.width * CANVAS_H / CANVAS_W)
    r.image_settings.file_format, r.image_settings.quality = "JPEG", 95
    sc.view_settings.view_transform = "Standard"
    sc.cycles.samples, sc.cycles.use_denoising, sc.cycles.max_bounces, sc.cycles.seed = args.samples, True, 5, 1
    r.filepath = os.path.join(os.path.abspath(args.out), "unit.jpg")
    bpy.ops.render.render(write_still=True)


main()
