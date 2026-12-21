# -*- coding: utf-8 -*-
# GIF simple: el logo girando 360 grados (bucle perfecto).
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
    t = (f - 1) / float(N)
    root.rotation_euler = (0.0, 0.0, 2.0 * math.pi * t)
    scene.render.filepath = os.path.join(FRAMES, "f_%04d.png" % f)
    bpy.ops.render.render(write_still=True)
    if f % 9 == 0:
        print("frame", f)
print("DONE ANIM RENDER")
