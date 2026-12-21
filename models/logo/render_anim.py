# -*- coding: utf-8 -*-
# Renderiza la animacion del logo (giro 360 + pulso del nucleo) fotograma a fotograma.
# Ejecutar:  blender --background --factory-startup LogoCellZero.blend --python render_anim.py

import bpy
import math
import os

OUT = os.path.dirname(os.path.abspath(__file__))
FRAMES = os.path.join(OUT, "renders", "anim")
os.makedirs(FRAMES, exist_ok=True)

scene = bpy.context.scene
N = 36

root = bpy.data.objects.new("ROOT_Giro", None)
scene.collection.objects.link(root)
coll = bpy.data.collections.get("LOGO")
for ob in list(coll.objects):
    if ob.parent is None:
        ob.parent = root
        ob.matrix_parent_inverse = root.matrix_world.inverted()

nucleo = bpy.data.objects.get("nucleo")
halo = bpy.data.objects.get("halo_nucleo")
dest = bpy.data.objects.get("destello_central")
luz = bpy.data.objects.get("luz_nucleo")
em_n = em_h = None
for m, which in ((bpy.data.materials.get("M_Nucleo"), "n"), (bpy.data.materials.get("M_Nucleo_Verde"), "h")):
    if m and m.use_nodes:
        for nd in m.node_tree.nodes:
            if nd.type == "EMISSION":
                if which == "n":
                    em_n = nd
                else:
                    em_h = nd

scene.render.resolution_x = 720
scene.render.resolution_y = 720
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = "PNG"
scene.render.image_settings.color_mode = "RGB"
scene.render.film_transparent = False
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
    t = (f - 1) / float(N)                     # 0..1 (bucle perfecto)
    root.rotation_euler = (0.0, 0.0, 2.0 * math.pi * t)
    pulse = 0.5 - 0.5 * math.cos(2.0 * math.pi * 2.0 * t)   # 2 pulsos por vuelta
    if nucleo:
        s = 1.0 + 0.22 * pulse
        nucleo.scale = (s, s, s)
    if halo:
        hs = 1.0 + 0.16 * pulse
        halo.scale = (hs, hs, hs)
    if dest:
        ds = 0.94 + 0.18 * pulse
        dest.scale = (ds, ds, ds)
    if em_n:
        em_n.inputs["Strength"].default_value = 8.0 + 7.0 * pulse
    if em_h:
        em_h.inputs["Strength"].default_value = 2.6 + 2.4 * pulse
    if luz:
        luz.data.energy = 10.0 + 10.0 * pulse
    scene.render.filepath = os.path.join(FRAMES, "f_%04d.png" % f)
    bpy.ops.render.render(write_still=True)
    if f % 6 == 0:
        print("frame", f)
print("DONE ANIM RENDER")
