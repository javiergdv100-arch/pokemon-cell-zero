# -*- coding: utf-8 -*-
# Animacion del logo SIN girar (bucle perfecto): pulso de nucleo + luces de color orbitando
# + materiales respirando + destellos latiendo + chispas parpadeando + fragmentos flotando.
# Ejecutar:  blender --background --factory-startup LogoCellZero.blend --python render_anim.py

import bpy
import math
import os
import random

OUT = os.path.dirname(os.path.abspath(__file__))
FRAMES = os.path.join(OUT, "renders", "anim")
os.makedirs(FRAMES, exist_ok=True)

scene = bpy.context.scene
N = 48
TWO_PI = 2.0 * math.pi
rnd = random.Random(77)

root = bpy.data.objects.new("ROOT_Giro", None)
scene.collection.objects.link(root)
coll = bpy.data.collections.get("LOGO")
for ob in list(coll.objects):
    if ob.parent is None:
        ob.parent = root
        ob.matrix_parent_inverse = root.matrix_world.inverted()

chispas = []
fragmentos = []
for ob in coll.objects:
    if ob.name.startswith("chispa_"):
        chispas.append((ob, ob.location.copy(), rnd.uniform(0, TWO_PI), rnd.choice([1, 2]), rnd.choice([-1, 1]), rnd.uniform(0.022, 0.055), rnd.uniform(0.028, 0.062), rnd.uniform(0, TWO_PI), rnd.choice([2, 3, 4])))
    elif ob.name.startswith("fragmento_"):
        fragmentos.append((ob, ob.location.copy(), ob.rotation_euler.copy(), rnd.uniform(0, TWO_PI), rnd.choice([1, 2]), rnd.choice([-1, 1])))

nucleo = bpy.data.objects.get("nucleo")
halo = bpy.data.objects.get("halo_nucleo")
dest_c = bpy.data.objects.get("destello_central")
dest_d = bpy.data.objects.get("destello_diag")
dest_small = []
for nm in ("destello_b", "destello_c", "destello_d", "destello_e", "destello_f", "destello_g"):
    o = bpy.data.objects.get(nm)
    if o:
        dest_small.append((o, rnd.uniform(0, TWO_PI), rnd.choice([3, 4])))
luz = bpy.data.objects.get("luz_nucleo")
luz2 = bpy.data.objects.get("luz_azul")

CRISTALES = ["M_Cristal_Verde", "M_Cristal_Azul", "M_Cristal_Esmeralda", "M_Cristal_Turquesa",
             "M_Cristal_Menta", "M_Cristal_Profundo", "M_Hielo_Brillo"]
drivers = []
for i, mn in enumerate(CRISTALES):
    m = bpy.data.materials.get(mn)
    if not m or not m.use_nodes:
        continue
    for nd in m.node_tree.nodes:
        if nd.type == "EMISSION" and nd.inputs["Strength"].is_linked:
            lk = nd.inputs["Strength"].links[0].from_node
            if lk.type == "MATH" and lk.operation == "MULTIPLY_ADD":
                drivers.append((lk, lk.inputs[1].default_value, lk.inputs[2].default_value, i))
                break
print("drivers:", len(drivers), "chispas:", len(chispas), "fragmentos:", len(fragmentos))


def look_at(ob, target):
    from mathutils import Vector
    d = Vector(target) - ob.location
    ob.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()


orb_specs = [
    ("luz_orb_cian", (0.25, 0.85, 1.0), 0.0, 300.0),
    ("luz_orb_verde", (0.35, 1.0, 0.55), TWO_PI / 3.0, 280.0),
    ("luz_orb_azul", (0.35, 0.45, 1.0), 2.0 * TWO_PI / 3.0, 300.0),
]
orbs = []
for nm, col, ph, en in orb_specs:
    ld = bpy.data.lights.new(nm, type="AREA")
    ld.energy = en
    ld.color = col
    ld.size = 1.6
    lo = bpy.data.objects.new(nm, ld)
    scene.collection.objects.link(lo)
    orbs.append((lo, ph, en))

scene.render.resolution_x = 720
scene.render.resolution_y = 720
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = "PNG"
scene.render.image_settings.color_mode = "RGBA"
scene.render.film_transparent = True
try:
    scene.cycles.samples = 96
    scene.cycles.adaptive_threshold = 0.03
except Exception as e:
    print("cycles:", e)
try:
    cp = bpy.context.preferences.addons["cycles"].preferences
    cp.compute_device_type = "OPTIX"
    cp.get_devices()
    for d in cp.devices:
        d.use = d.type in ("OPTIX", "CUDA")
    scene.cycles.device = "GPU"
except Exception as e:
    print("gpu:", e)

print("START ANIM RENDER", N, "frames")
for f in range(1, N + 1):
    t = (f - 1) / float(N)

    # flotacion natural del cristal: sube/baja, se mece a los lados y gira muy levemente
    bob = math.sin(TWO_PI * t)
    side = math.sin(TWO_PI * t + 1.05)
    root.location = (0.020 * side, 0.052 * bob, 0.0)
    root.rotation_euler = (0.016 * math.sin(TWO_PI * t + 0.6), 0.024 * math.sin(TWO_PI * t + 0.35), 0.022 * side)

    pulse = 0.5 - 0.5 * math.cos(TWO_PI * 2.0 * t)
    if nucleo:
        s = 1.0 + 0.26 * pulse
        nucleo.scale = (s, s, s)
    if halo:
        hs = 1.0 + 0.18 * pulse
        halo.scale = (hs, hs, hs)
    if luz:
        luz.data.energy = 9.0 + 16.0 * pulse
    if luz2:
        luz2.data.energy = 10.0 + 8.0 * (1.0 - pulse)

    if dest_c:
        ds = 0.92 + 0.24 * pulse
        dest_c.scale = (ds, ds, ds)
    if dest_d:
        ds2 = 0.85 + 0.3 * (0.5 + 0.5 * math.sin(TWO_PI * 3.0 * t + 1.0))
        dest_d.scale = (ds2, ds2, ds2)
    for o, ph, fr in dest_small:
        tw = 0.55 + 0.65 * (0.5 + 0.5 * math.sin(TWO_PI * fr * t + ph))
        o.scale = (tw, tw, tw)

    for o, p0, ph, kk, dirn, rx, ry, ph2, fr in chispas:
        tw = 0.30 + 0.95 * (0.5 + 0.5 * math.sin(TWO_PI * fr * t + ph)) ** 1.5
        o.scale = (tw, tw, tw)
        th = dirn * TWO_PI * kk * t + ph
        o.location = (p0.x + rx * math.cos(th), p0.y + ry * math.sin(th), p0.z + 0.015 * math.sin(TWO_PI * kk * t + ph2))

    for o, p0, r0, ph, fr, dr in fragmentos:
        o.location = (p0.x + 0.022 * math.sin(TWO_PI * t + ph), p0.y + 0.016 * math.cos(TWO_PI * t + ph), p0.z + 0.06 * math.sin(TWO_PI * fr * t + ph))
        o.rotation_euler = (r0.x, r0.y, r0.z)

    for nd, a0, b0, idx in drivers:
        k = 0.78 + 0.42 * (0.5 + 0.5 * math.sin(TWO_PI * 2.0 * t + idx * 1.05))
        nd.inputs[1].default_value = a0 * k
        nd.inputs[2].default_value = b0 * k

    for lo, ph, en in orbs:
        ang = -TWO_PI * t + ph
        lo.location = (2.35 * math.cos(ang), 2.35 * math.sin(ang), 1.25 + 0.35 * math.sin(TWO_PI * t + ph))
        look_at(lo, (0.0, 0.0, 0.1))
        lo.data.energy = en * (0.75 + 0.45 * (0.5 + 0.5 * math.sin(TWO_PI * t + ph * 2.0)))

    scene.render.filepath = os.path.join(FRAMES, "f_%04d.png" % f)
    bpy.ops.render.render(write_still=True)
    if f % 8 == 0:
        print("frame", f)
print("DONE ANIM RENDER")
