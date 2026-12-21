# -*- coding: utf-8 -*-
# LOGO 3D de POKÉMON CELL ZERO  (ver boceto.py / renders/boceto.png)
# Emblema de cristal:
#   1) salpicadura de hielo (halo cian translucido + gotas)
#   2) 8 cristales en rombo facetados (esmeralda arriba/izq, zafiro abajo/dcha, cian diagonales)
#   3) capa interior girada 22.5 (8 rombos mas pequenos)
#   4) estrella interior + nucleo blanco-verde + destellos de 4 puntas
#   5) lineas de luz facetadas (rombos/cuadrados concentricos)
#   6) fragmentos flotantes alrededor
# Materiales 100% procedurales de Blender (sin imagenes).
# Genera: LogoCellZero.blend, logo.glb y renders.
# Ejecutar: blender --background --factory-startup --python build_logo.py [-- final]

import bpy
import bmesh
import math
import os
import random

OUT = os.path.dirname(os.path.abspath(__file__))
REND = os.path.join(OUT, "renders")
os.makedirs(REND, exist_ok=True)

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.unit_settings.system = "METRIC"
rnd = random.Random(20261221)


def _s2l(c):
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def hex_lin(h, a=1.0):
    h = h.lstrip("#")
    r, g, b = (int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4))
    return (_s2l(r), _s2l(g), _s2l(b), a)


# ---------------------------------------------------------------------------
# MATERIALES PROCEDURALES
# ---------------------------------------------------------------------------
def _ramp(nodes, stops, loc=(0, 0)):
    n = nodes.new("ShaderNodeValToRGB")
    n.location = loc
    cr = n.color_ramp
    cr.interpolation = "EASE"
    cr.elements[0].position = stops[0][0]
    cr.elements[0].color = hex_lin(stops[0][1])
    cr.elements[1].position = stops[-1][0]
    cr.elements[1].color = hex_lin(stops[-1][1])
    for pos, col in stops[1:-1]:
        el = cr.elements.new(pos)
        el.color = hex_lin(col)
    return n


def mat_crystal(name, base_stops, emit_stops, *, vein_scale=5.2, vein_width=0.05, vein_strength=1.2,
                starry=0.0, base_fac=0.06, rim_fac=0.65, rim_power=2.2, rough=0.06, ior=1.48,
                emit_strength=3.2, frost=0.10, grad_max=1.12, inner_boost=0.16,
                alt_base=None, alt_emit=None, alt_scale=1.6, alt_pos=(0.46, 0.70)):
    """Cristal joya: Glass + Emission mezclados por fresnel/vetas/centro + polvo de estrellas."""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    nodes, links = nt.nodes, nt.links
    for n in list(nodes):
        if n.type != "OUTPUT_MATERIAL":
            nodes.remove(n)
    out = [n for n in nodes if n.type == "OUTPUT_MATERIAL"][0]
    out.location = (1300, 0)

    tc = nodes.new("ShaderNodeTexCoord"); tc.location = (-1600, 0)
    vlen = nodes.new("ShaderNodeVectorMath"); vlen.operation = "LENGTH"; vlen.location = (-1400, 160)
    links.new(tc.outputs["Object"], vlen.inputs[0])
    mr = nodes.new("ShaderNodeMapRange"); mr.location = (-1200, 160)
    mr.inputs["From Min"].default_value = 0.0
    mr.inputs["From Max"].default_value = grad_max
    mr.clamp = True
    links.new(vlen.outputs["Value"], mr.inputs["Value"])

    base_ramp = _ramp(nodes, base_stops, (-940, 260))
    emit_ramp = _ramp(nodes, emit_stops, (-940, -120))
    links.new(mr.outputs["Result"], base_ramp.inputs["Fac"])
    links.new(mr.outputs["Result"], emit_ramp.inputs["Fac"])
    base_out = base_ramp.outputs["Color"]
    emit_out = emit_ramp.outputs["Color"]

    if alt_base and alt_emit:
        nz_alt = nodes.new("ShaderNodeTexNoise"); nz_alt.location = (-1600, -260)
        nz_alt.inputs["Scale"].default_value = alt_scale
        nz_alt.inputs["Detail"].default_value = 3.0
        nz_alt.inputs["Roughness"].default_value = 0.55
        links.new(tc.outputs["Object"], nz_alt.inputs["Vector"])
        alt_f = nodes.new("ShaderNodeValToRGB"); alt_f.location = (-1380, -260)
        alt_f.color_ramp.interpolation = "EASE"
        alt_f.color_ramp.elements[0].position = alt_pos[0]
        alt_f.color_ramp.elements[1].position = alt_pos[1]
        links.new(nz_alt.outputs["Fac"], alt_f.inputs["Fac"])
        alt_b = _ramp(nodes, alt_base, (-940, 60))
        alt_e = _ramp(nodes, alt_emit, (-940, -340))
        links.new(mr.outputs["Result"], alt_b.inputs["Fac"])
        links.new(mr.outputs["Result"], alt_e.inputs["Fac"])
        mb = nodes.new("ShaderNodeMixRGB"); mb.location = (-700, 240)
        links.new(alt_f.outputs["Color"], mb.inputs["Fac"])
        links.new(base_ramp.outputs["Color"], mb.inputs["Color1"])
        links.new(alt_b.outputs["Color"], mb.inputs["Color2"])
        me = nodes.new("ShaderNodeMixRGB"); me.location = (-700, -120)
        links.new(alt_f.outputs["Color"], me.inputs["Fac"])
        links.new(emit_ramp.outputs["Color"], me.inputs["Color1"])
        links.new(alt_e.outputs["Color"], me.inputs["Color2"])
        base_out = mb.outputs["Color"]
        emit_out = me.outputs["Color"]

    lw = nodes.new("ShaderNodeLayerWeight"); lw.location = (-1200, 480)
    lw.inputs["Blend"].default_value = 0.42
    rim_pow = nodes.new("ShaderNodeMath"); rim_pow.operation = "POWER"; rim_pow.location = (-980, 480)
    rim_pow.inputs[1].default_value = rim_power
    links.new(lw.outputs["Facing"], rim_pow.inputs[0])

    vor = nodes.new("ShaderNodeTexVoronoi"); vor.location = (-1200, -520)
    vor.voronoi_dimensions = "3D"
    vor.feature = "DISTANCE_TO_EDGE"
    vor.inputs["Scale"].default_value = vein_scale
    vor.inputs["Randomness"].default_value = 1.0
    links.new(tc.outputs["Object"], vor.inputs["Vector"])
    vmap = nodes.new("ShaderNodeMapRange"); vmap.location = (-960, -520)
    vmap.inputs["From Min"].default_value = 0.0
    vmap.inputs["From Max"].default_value = vein_width
    vmap.inputs["To Min"].default_value = 1.0
    vmap.inputs["To Max"].default_value = 0.0
    vmap.clamp = True
    links.new(vor.outputs["Distance"], vmap.inputs["Value"])
    vpow = nodes.new("ShaderNodeMath"); vpow.operation = "POWER"; vpow.location = (-740, -520)
    vpow.inputs[1].default_value = 2.0
    links.new(vmap.outputs["Result"], vpow.inputs[0])

    inv = nodes.new("ShaderNodeMath"); inv.operation = "SUBTRACT"; inv.location = (-960, 80)
    inv.inputs[0].default_value = 1.0
    links.new(mr.outputs["Result"], inv.inputs[1])
    invp = nodes.new("ShaderNodeMath"); invp.operation = "POWER"; invp.location = (-740, 80)
    invp.inputs[1].default_value = 2.0
    links.new(inv.outputs[0], invp.inputs[0])
    n_in = nodes.new("ShaderNodeMath"); n_in.operation = "MULTIPLY"; n_in.location = (-540, 80)
    links.new(invp.outputs[0], n_in.inputs[0])
    n_in.inputs[1].default_value = inner_boost

    n_v = nodes.new("ShaderNodeMath"); n_v.operation = "MULTIPLY_ADD"; n_v.location = (-540, -340)
    links.new(vpow.outputs[0], n_v.inputs[0])
    n_v.inputs[1].default_value = vein_strength * 0.62
    n_v.inputs[2].default_value = base_fac

    n_rim = nodes.new("ShaderNodeMath"); n_rim.operation = "MULTIPLY"; n_rim.location = (-540, 340)
    links.new(rim_pow.outputs[0], n_rim.inputs[0])
    n_rim.inputs[1].default_value = rim_fac

    n_s1 = nodes.new("ShaderNodeMath"); n_s1.operation = "ADD"; n_s1.location = (-340, 220)
    links.new(n_v.outputs[0], n_s1.inputs[0])
    links.new(n_rim.outputs[0], n_s1.inputs[1])
    n_s2 = nodes.new("ShaderNodeMath"); n_s2.operation = "ADD"; n_s2.location = (-160, 140)
    links.new(n_s1.outputs[0], n_s2.inputs[0])
    links.new(n_in.outputs[0], n_s2.inputs[1])
    cur = n_s2

    if starry > 0.0:
        vor2 = nodes.new("ShaderNodeTexVoronoi"); vor2.location = (-1200, -820)
        vor2.voronoi_dimensions = "3D"
        vor2.feature = "F1"
        vor2.inputs["Scale"].default_value = 26.0
        vor2.inputs["Randomness"].default_value = 1.0
        links.new(tc.outputs["Object"], vor2.inputs["Vector"])
        dots = nodes.new("ShaderNodeMath"); dots.operation = "LESS_THAN"; dots.location = (-960, -820)
        dots.inputs[1].default_value = 0.095
        links.new(vor2.outputs["Distance"], dots.inputs[0])
        nd = nodes.new("ShaderNodeMath"); nd.operation = "MULTIPLY"; nd.location = (-740, -820)
        links.new(dots.outputs[0], nd.inputs[0])
        nd.inputs[1].default_value = starry
        nsum2 = nodes.new("ShaderNodeMath"); nsum2.operation = "ADD"; nsum2.location = (20, 60)
        links.new(cur.outputs[0], nsum2.inputs[0])
        links.new(nd.outputs[0], nsum2.inputs[1])
        cur = nsum2

    glass = nodes.new("ShaderNodeBsdfGlass"); glass.location = (-420, 580)
    glass.inputs["Roughness"].default_value = rough
    glass.inputs["IOR"].default_value = ior
    links.new(base_out, glass.inputs["Color"])

    if frost > 0:
        nz = nodes.new("ShaderNodeTexNoise"); nz.location = (-1200, 800)
        nz.inputs["Scale"].default_value = 24.0
        nz.inputs["Detail"].default_value = 4.0
        links.new(tc.outputs["Object"], nz.inputs["Vector"])
        bump = nodes.new("ShaderNodeBump"); bump.location = (-760, 760)
        bump.inputs["Strength"].default_value = frost
        bump.inputs["Distance"].default_value = 0.02
        links.new(nz.outputs["Fac"], bump.inputs["Height"])
        links.new(bump.outputs["Normal"], glass.inputs["Normal"])

    emi = nodes.new("ShaderNodeEmission"); emi.location = (-420, -360)
    links.new(emit_out, emi.inputs["Color"])
    estr = nodes.new("ShaderNodeMath"); estr.operation = "MULTIPLY_ADD"; estr.location = (-700, -200)
    links.new(rim_pow.outputs[0], estr.inputs[0])
    estr.inputs[1].default_value = emit_strength * 1.2
    estr.inputs[2].default_value = emit_strength * 0.8
    links.new(estr.outputs[0], emi.inputs["Strength"])

    mix = nodes.new("ShaderNodeMixShader"); mix.location = (320, 180)
    links.new(cur.outputs[0], mix.inputs["Fac"])
    links.new(glass.outputs["BSDF"], mix.inputs[1])
    links.new(emi.outputs["Emission"], mix.inputs[2])
    links.new(mix.outputs["Shader"], out.inputs["Surface"])
    m.diffuse_color = hex_lin(emit_stops[len(emit_stops) // 2][1])
    return m


def mat_halo(name, col_a="#e8fdff", col_b="#46c6ff", strength=0.25, alpha=0.34, rim_boost=6.0):
    """Hielo/agua translucido luminoso: mezcla Transparent + Emission (halo suave)."""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    nodes, links = nt.nodes, nt.links
    for n in list(nodes):
        if n.type != "OUTPUT_MATERIAL":
            nodes.remove(n)
    out = [n for n in nodes if n.type == "OUTPUT_MATERIAL"][0]
    tc = nodes.new("ShaderNodeTexCoord")
    vlen = nodes.new("ShaderNodeVectorMath"); vlen.operation = "LENGTH"
    links.new(tc.outputs["Object"], vlen.inputs[0])
    mr = nodes.new("ShaderNodeMapRange")
    mr.inputs["From Min"].default_value = 0.0
    mr.inputs["From Max"].default_value = 1.32
    mr.clamp = True
    links.new(vlen.outputs["Value"], mr.inputs["Value"])
    ramp = _ramp(nodes, [(0.0, col_a), (0.40, col_a), (0.72, col_b), (1.0, col_b)], (-520, 100))
    links.new(mr.outputs["Result"], ramp.inputs["Fac"])
    lw = nodes.new("ShaderNodeLayerWeight"); lw.inputs["Blend"].default_value = 0.42
    rp = nodes.new("ShaderNodeMath"); rp.operation = "POWER"; rp.inputs[1].default_value = 2.0
    links.new(lw.outputs["Facing"], rp.inputs[0])
    st = nodes.new("ShaderNodeMath"); st.operation = "MULTIPLY_ADD"
    links.new(rp.outputs[0], st.inputs[0])
    st.inputs[1].default_value = strength * rim_boost
    st.inputs[2].default_value = strength * 0.6
    em = nodes.new("ShaderNodeEmission")
    links.new(ramp.outputs["Color"], em.inputs["Color"])
    links.new(st.outputs[0], em.inputs["Strength"])
    tr = nodes.new("ShaderNodeBsdfTransparent")
    mix = nodes.new("ShaderNodeMixShader")
    mix.inputs["Fac"].default_value = alpha
    links.new(tr.outputs["BSDF"], mix.inputs[1])
    links.new(em.outputs["Emission"], mix.inputs[2])
    links.new(mix.outputs["Shader"], out.inputs["Surface"])
    m.diffuse_color = hex_lin(col_b)
    return m


def mat_emission(name, color_hex, strength=10.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    for n in list(nt.nodes):
        if n.type != "OUTPUT_MATERIAL":
            nt.nodes.remove(n)
    out = [n for n in nt.nodes if n.type == "OUTPUT_MATERIAL"][0]
    em = nt.nodes.new("ShaderNodeEmission")
    em.inputs["Color"].default_value = hex_lin(color_hex)
    em.inputs["Strength"].default_value = strength
    nt.links.new(em.outputs["Emission"], out.inputs["Surface"])
    m.diffuse_color = hex_lin(color_hex)
    return m


# --- Paletas ----------------------------------------------------------------
VERDE_BASE = [(0.0, "#dcfff3"), (0.20, "#2af0a8"), (0.46, "#0db877"), (0.72, "#0a8a66"), (0.90, "#0a6a78"), (1.0, "#084a6c")]
VERDE_EMIT = [(0.0, "#f6fff2"), (0.18, "#70ffc4"), (0.42, "#1ff7a2"), (0.66, "#0fe0b4"), (0.86, "#0ab8e0"), (1.0, "#0880c0")]
AZUL_BASE = [(0.0, "#cfe2ff"), (0.24, "#3562ff"), (0.52, "#1328de"), (0.80, "#0a1496"), (1.0, "#040840")]
AZUL_EMIT = [(0.0, "#eef4ff"), (0.22, "#78a6ff"), (0.52, "#3560ff"), (0.78, "#1c30f0"), (1.0, "#0a12a4")]
TURQ_BASE = [(0.0, "#dcfff4"), (0.26, "#2fe0c0"), (0.52, "#0fa5a8"), (0.78, "#0b6f8e"), (1.0, "#07486e")]
TURQ_EMIT = [(0.0, "#f2fffb"), (0.28, "#6affe0"), (0.54, "#1fe0c8"), (0.80, "#0fa8d0"), (1.0, "#0a78c0")]

M_VERDE = mat_crystal(
    "M_Cristal_Verde", VERDE_BASE, VERDE_EMIT,
    vein_scale=11.0, vein_width=0.02, vein_strength=0.12, base_fac=0.05, rim_fac=0.62, rim_power=2.2,
    rough=0.06, ior=1.48, emit_strength=3.3, frost=0.10, grad_max=1.18, inner_boost=0.16,
    alt_base=AZUL_BASE, alt_emit=AZUL_EMIT, alt_scale=1.35, alt_pos=(0.50, 0.70),
)
M_AZUL = mat_crystal(
    "M_Cristal_Azul", AZUL_BASE, AZUL_EMIT,
    vein_scale=11.0, vein_width=0.02, vein_strength=0.10, starry=1.45, base_fac=0.05, rim_fac=0.52, rim_power=2.2,
    rough=0.06, ior=1.48, emit_strength=3.0, frost=0.08, grad_max=1.10, inner_boost=0.12,
    alt_base=VERDE_BASE, alt_emit=VERDE_EMIT, alt_scale=2.1, alt_pos=(0.60, 0.80),
)
M_ESTRELLA_VERDE = mat_crystal(
    "M_Cristal_Esmeralda",
    [(0.0, "#e8fff5"), (0.26, "#43f7b6"), (0.54, "#12c892"), (0.80, "#0b947a"), (1.0, "#0a6878")],
    [(0.0, "#ffffff"), (0.26, "#8affd0"), (0.54, "#27f8b0"), (0.80, "#10dcbe"), (1.0, "#0caad2")],
    vein_scale=12.0, vein_width=0.02, vein_strength=0.12, base_fac=0.055, rim_fac=0.68, rim_power=2.2,
    rough=0.055, ior=1.5, emit_strength=3.5, frost=0.08, grad_max=1.16, inner_boost=0.18,
    alt_base=AZUL_BASE, alt_emit=AZUL_EMIT, alt_scale=2.3, alt_pos=(0.60, 0.80),
)
M_TURQUESA = mat_crystal(
    "M_Cristal_Turquesa", TURQ_BASE, TURQ_EMIT,
    vein_scale=11.0, vein_width=0.02, vein_strength=0.10, starry=0.35, base_fac=0.05, rim_fac=0.6, rim_power=2.2,
    rough=0.06, ior=1.48, emit_strength=3.1, frost=0.09, grad_max=1.14, inner_boost=0.14,
    alt_base=VERDE_BASE, alt_emit=VERDE_EMIT, alt_scale=1.8, alt_pos=(0.52, 0.72),
)
M_HIELO = mat_halo("M_Hielo", "#e8fdff", "#46c6ff", strength=0.25, alpha=0.34, rim_boost=6.0)
M_HIELO_BRILLO = mat_crystal(
    "M_Hielo_Brillo",
    [(0.0, "#ebfcff"), (0.32, "#b8f3ff"), (0.64, "#6ed8ff"), (1.0, "#2a9ae8")],
    [(0.0, "#ffffff"), (0.34, "#c2f5ff"), (0.64, "#78ddff"), (1.0, "#3aaef5")],
    vein_scale=10.0, vein_width=0.02, vein_strength=0.10, base_fac=0.08, rim_fac=0.7, rim_power=2.2,
    rough=0.07, ior=1.36, emit_strength=2.6, frost=0.10, grad_max=0.95, inner_boost=0.15,
)
M_LINEA = mat_emission("M_Linea_Luz", "#dcffe0", 3.0)
M_NUCLEO = mat_emission("M_Nucleo", "#f0ffe6", 9.0)
M_NUCLEO_VERDE = mat_emission("M_Nucleo_Verde", "#64ffb8", 3.0)
M_CHISPA = mat_emission("M_Chispa", "#f6ffe8", 8.0)


# ---------------------------------------------------------------------------
# GEOMETRIA
# ---------------------------------------------------------------------------
COLL = bpy.data.collections.new("LOGO")
scene.collection.children.link(COLL)


def add_obj(name, verts, faces, mat, smooth=False, loc=(0, 0, 0), rot=(0, 0, 0)):
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts, [], faces)
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    me.materials.append(mat)
    for p in me.polygons:
        p.use_smooth = smooth
    me.update()
    ob = bpy.data.objects.new(name, me)
    COLL.objects.link(ob)
    ob.location = loc
    ob.rotation_euler = rot
    return ob


def kite_crystal(name, direction_deg, r0, r1, halfw, h_top, h_bot, mat, z_off=0.0, rm_frac=0.56):
    """Cristal en rombo (cometa facetada) apuntando en direction_deg."""
    rm = r0 + (r1 - r0) * rm_frac
    verts = [
        (rm, 0.0, h_top), (rm, 0.0, -h_bot),
        (r0, 0.0, 0.0), (rm, -halfw, 0.0), (r1, 0.0, 0.0), (rm, halfw, 0.0),
    ]
    faces = [
        (0, 2, 3), (0, 3, 4), (0, 4, 5), (0, 5, 2),
        (1, 3, 2), (1, 4, 3), (1, 5, 4), (1, 2, 5),
    ]
    return add_obj(name, verts, faces, mat, smooth=False, loc=(0, 0, z_off), rot=(0, 0, math.radians(direction_deg)))


def star_gem(name, r_long, r_short, r_valley, h_front, h_back, mat, rot_deg=0.0, loc=(0, 0, 0), points=8):
    """Estrella facetada (n puntas alternas largas/cortas)."""
    rot = math.radians(rot_deg)
    n = points
    verts = [(0.0, 0.0, h_front), (0.0, 0.0, -h_back)]
    P, V = [], []
    for i in range(n):
        ang = rot + i * (2 * math.pi / n)
        r = r_long if i % 2 == 0 else r_short
        P.append((r * math.cos(ang), r * math.sin(ang), 0.0))
        av = ang + math.pi / n
        V.append((r_valley * math.cos(av), r_valley * math.sin(av), 0.0))
    verts += P
    i1 = len(verts)
    verts += V
    faces = []
    for i in range(n):
        Pi = 2 + i
        Vim = i1 + (i - 1) % n
        Vi = i1 + i
        faces.append((0, Vim, Pi))
        faces.append((0, Pi, Vi))
        faces.append((1, Pi, Vim))
        faces.append((1, Vi, Pi))
    return add_obj(name, verts, faces, mat, smooth=False, loc=loc, rot=(0, 0, rot))


def square_loop(name, r_corner, rot_deg, bar_w, bar_h, mat, z):
    """Aro cuadrado de luz (barra fina a lo largo de 4 lados)."""
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    side = r_corner * math.sqrt(2.0)
    ap = r_corner / math.sqrt(2.0)
    rot0 = math.radians(rot_deg)
    for k in range(4):
        ang = rot0 + math.pi / 4 + k * math.pi / 2
        ccx, ccy = ap * math.cos(ang), ap * math.sin(ang)
        res = bmesh.ops.create_cube(bm, size=1.0)
        vs = res["verts"]
        # caja a lo largo de X (lado), ancho Y, alto Z, luego rotada
        ang_box = ang + math.pi / 2
        ca, sa = math.cos(ang_box), math.sin(ang_box)
        for v in vs:
            lx = v.co.x * (side + bar_w)
            ly = v.co.y * bar_w
            lz = v.co.z * bar_h
            x = lx * ca - ly * sa + ccx
            y = lx * sa + ly * ca + ccy
            v.co.x = x
            v.co.y = y
            v.co.z = lz
    bm.to_mesh(me)
    bm.free()
    me.materials.append(mat)
    me.update()
    ob = bpy.data.objects.new(name, me)
    COLL.objects.link(ob)
    ob.location = (0, 0, z)
    return ob


def bipyramid(name, r, h_up, h_dn, sides, mat, loc, rot):
    verts = [(0, 0, h_up), (0, 0, -h_dn)]
    for i in range(sides):
        a = 2 * math.pi * i / sides
        rr = r * (0.82 + 0.36 * rnd.random())
        verts.append((rr * math.cos(a), rr * math.sin(a), 0.0))
    faces = []
    for i in range(sides):
        a = 2 + i
        b = 2 + (i + 1) % sides
        faces.append((0, a, b))
        faces.append((1, b, a))
    return add_obj(name, verts, faces, mat, smooth=False, loc=loc, rot=rot)


def splash_blob(name, radius, lobes, amp, thick, mat, loc=(0, 0, 0), rot_deg=0.0, n=28, seed_phase=0.0, dome=0.95):
    verts = [(0.0, 0.0, thick * dome)]
    ring = []
    for i in range(n):
        a = 2 * math.pi * i / n
        rr = radius * (1.0 + amp * math.sin(lobes * a + seed_phase) + 0.45 * amp * math.sin((lobes * 2 + 1) * a + 1.3 + seed_phase) + 0.22 * (rnd.random() - 0.5))
        z = thick * (0.15 + 0.35 * math.sin(lobes * a + seed_phase * 1.7))
        ring.append((rr * math.cos(a), rr * math.sin(a), z))
    ring2 = [(x, y, z - thick * 0.75) for (x, y, z) in ring]
    verts += ring + ring2
    back_center = len(verts)
    verts.append((0.0, 0.0, -thick * 0.5))
    off = 1
    off2 = 1 + n
    faces = []
    for i in range(n):
        a = off + i
        b = off + (i + 1) % n
        faces.append((0, a, b))
        a2 = off2 + i
        b2 = off2 + (i + 1) % n
        faces.append((back_center, b2, a2))
        faces.append((a, a2, b2))
        faces.append((a, b2, b))
    return add_obj(name, verts, faces, mat, smooth=False, loc=loc, rot=(0, 0, math.radians(rot_deg)))


def sparkle_mesh(name, size, mat, loc, rot_z=0.0, ratio=0.20, thick=0.01):
    verts = [(0, 0, thick), (0, 0, -thick)]
    for i in range(4):
        a = i * math.pi / 2
        verts.append((size * math.cos(a), size * math.sin(a), 0.0))
        a2 = a + math.pi / 4
        verts.append((size * ratio * math.cos(a2), size * ratio * math.sin(a2), 0.0))
    faces = []
    for i in range(8):
        a = 2 + i
        b = 2 + (i + 1) % 8
        faces.append((0, a, b))
        faces.append((1, b, a))
    return add_obj(name, verts, faces, mat, smooth=False, loc=loc, rot=(0, 0, rot_z))


# ---------------------------------------------------------------------------
# MONTAJE (diseno nuevo: racimo de cristales en punta, vertical, SIN halo de agua)
# ---------------------------------------------------------------------------
M_MENTA = mat_crystal(
    "M_Cristal_Menta",
    [(0.0, "#f2ffe0"), (0.26, "#c4f78a"), (0.54, "#6fd96a"), (0.80, "#2a9a6a"), (1.0, "#0c5f66")],
    [(0.0, "#fbfff0"), (0.26, "#dcffa8"), (0.54, "#8cf07e"), (0.80, "#38d68a"), (1.0, "#10a2b4")],
    vein_scale=13.0, vein_width=0.016, vein_strength=0.07, base_fac=0.06, rim_fac=0.75, rim_power=2.3,
    rough=0.06, ior=1.49, emit_strength=3.2, frost=0.05, grad_max=1.1, inner_boost=0.16,
    alt_base=[(0.0, "#d6fff2"), (0.3, "#4ff0c8"), (0.6, "#18b4b4"), (1.0, "#0a6a86")],
    alt_emit=[(0.0, "#f6fffb"), (0.3, "#86ffe6"), (0.6, "#22e0cc"), (1.0, "#0c9ad0")],
    alt_scale=2.2, alt_pos=(0.56, 0.78),
)
M_PROFUNDO = mat_crystal(
    "M_Cristal_Profundo",
    [(0.0, "#9cc0ff"), (0.26, "#1d40e8"), (0.56, "#0c1ca6"), (0.82, "#060f62"), (1.0, "#03062e")],
    [(0.0, "#d6e6ff"), (0.26, "#4f7cff"), (0.56, "#1d38ff"), (0.82, "#0e1cb4"), (1.0, "#060c6a")],
    vein_scale=13.0, vein_width=0.016, vein_strength=0.07, starry=1.5, base_fac=0.06, rim_fac=0.7, rim_power=2.3,
    rough=0.06, ior=1.5, emit_strength=2.8, frost=0.04, grad_max=1.15, inner_boost=0.14,
    alt_base=[(0.0, "#ccfff0"), (0.3, "#2ae0c0"), (0.6, "#0f8fa6"), (1.0, "#07507a")],
    alt_emit=[(0.0, "#f2fffb"), (0.3, "#6affe0"), (0.6, "#17d0d0"), (1.0, "#0a8cc8")],
    alt_scale=2.4, alt_pos=(0.58, 0.80),
)


def blade(name, ang, r0, r1, hw, ht, hb, mat, z, rm=0.48):
    return kite_crystal(name, ang, r0, r1, hw, ht, hb, mat, z_off=z, rm_frac=rm)


# --- CAPA 0: puntas grandes del fondo ---------------------------------------
BACK = [
    (90, 1.44, 0.30, M_TURQUESA, 0.035),
    (45, 1.04, 0.25, M_AZUL, 0.030),
    (0, 0.97, 0.24, M_AZUL, 0.030),
    (315, 1.05, 0.26, M_AZUL, 0.030),
    (270, 1.38, 0.31, M_PROFUNDO, 0.040),
    (225, 1.02, 0.26, M_MENTA, 0.030),
    (180, 0.95, 0.24, M_VERDE, 0.035),
    (135, 1.06, 0.26, M_TURQUESA, 0.035),
]
for ang, r1, hw, mat, zi in BACK:
    blade("cristal_base_%03d" % int(ang), ang, 0.12, r1, hw, 0.135, 0.13, mat, zi, rm=0.46)

# --- CAPA 1: segunda corona girada ~22.5 -------------------------------------
MID = [
    (22.5, 1.00, 0.21, M_AZUL),
    (67.5, 0.96, 0.21, M_TURQUESA),
    (112.5, 0.93, 0.20, M_ESTRELLA_VERDE),
    (157.5, 0.95, 0.20, M_VERDE),
    (202.5, 0.92, 0.20, M_TURQUESA),
    (247.5, 0.98, 0.21, M_PROFUNDO),
    (292.5, 0.94, 0.20, M_AZUL),
    (337.5, 0.96, 0.21, M_ESTRELLA_VERDE),
]
for ang, r1, hw, mat in MID:
    blade("cristal_corona_%03d" % int(ang), ang, 0.10, r1, hw, 0.115, 0.10, mat, 0.115, rm=0.48)

# --- CAPA 2: astillas medianas (rompen la silueta) ---------------------------
SPIKES = [
    (12, 0.66, 0.135, M_ESTRELLA_VERDE, 0.165),
    (56, 0.74, 0.145, M_AZUL, 0.170),
    (79, 0.80, 0.150, M_MENTA, 0.160),
    (101, 0.78, 0.150, M_ESTRELLA_VERDE, 0.165),
    (124, 0.70, 0.140, M_VERDE, 0.170),
    (147, 0.66, 0.135, M_TURQUESA, 0.165),
    (170, 0.62, 0.130, M_MENTA, 0.175),
    (193, 0.66, 0.135, M_VERDE, 0.170),
    (216, 0.72, 0.140, M_TURQUESA, 0.165),
    (238, 0.70, 0.140, M_AZUL, 0.170),
    (260, 0.78, 0.150, M_PROFUNDO, 0.165),
    (283, 0.70, 0.140, M_AZUL, 0.170),
    (306, 0.72, 0.140, M_ESTRELLA_VERDE, 0.165),
    (329, 0.66, 0.135, M_TURQUESA, 0.170),
    (352, 0.60, 0.130, M_AZUL, 0.165),
]
for i, (ang, r1, hw, mat, zi) in enumerate(SPIKES):
    blade("astilla_%02d" % i, ang, 0.08, r1, hw, 0.105, 0.09, mat, zi, rm=0.50)

# --- CAPA 3: corona frontal brillante ----------------------------------------
FRONT = [
    (0, 0.50, 0.125, M_ESTRELLA_VERDE, 0.235),
    (45, 0.52, 0.130, M_AZUL, 0.230),
    (90, 0.56, 0.135, M_MENTA, 0.240),
    (135, 0.50, 0.125, M_VERDE, 0.235),
    (180, 0.46, 0.120, M_TURQUESA, 0.240),
    (225, 0.50, 0.125, M_ESTRELLA_VERDE, 0.235),
    (270, 0.52, 0.130, M_PROFUNDO, 0.230),
    (315, 0.48, 0.122, M_TURQUESA, 0.240),
]
for i, (ang, r1, hw, mat, zi) in enumerate(FRONT):
    blade("cristal_frente_%d" % i, ang, 0.05, r1, hw, 0.085, 0.085, mat, zi, rm=0.52)

# --- Estrella interior + nucleo + destellos ----------------------------------
star_gem("estrella_interior", 0.34, 0.27, 0.16, 0.065, 0.055, M_ESTRELLA_VERDE, rot_deg=22.5, loc=(0, 0, 0.29))

bm = bmesh.new()
bmesh.ops.create_icosphere(bm, subdivisions=2, radius=0.085)
me = bpy.data.meshes.new("halo_nucleo")
bm.to_mesh(me); bm.free()
me.materials.append(M_NUCLEO_VERDE)
for p in me.polygons: p.use_smooth = True
hn = bpy.data.objects.new("halo_nucleo", me); COLL.objects.link(hn); hn.location = (0, 0, 0.35)

bm = bmesh.new()
bmesh.ops.create_icosphere(bm, subdivisions=2, radius=0.048)
me = bpy.data.meshes.new("nucleo")
bm.to_mesh(me); bm.free()
me.materials.append(M_NUCLEO)
for p in me.polygons: p.use_smooth = True
nu = bpy.data.objects.new("nucleo", me); COLL.objects.link(nu); nu.location = (0, 0, 0.405)

# destellos: cruz principal larga y fina + rayos diagonales + chispas
sparkle_mesh("destello_central", 0.40, M_CHISPA, (0, 0, 0.42), rot_z=math.radians(0), ratio=0.085, thick=0.008)
sparkle_mesh("destello_diag", 0.24, M_CHISPA, (0, 0, 0.415), rot_z=math.radians(45), ratio=0.10, thick=0.007)
sparkle_mesh("destello_b", 0.13, M_CHISPA, (0.19, 0.16, 0.40), rot_z=math.radians(20))
sparkle_mesh("destello_c", 0.10, M_CHISPA, (-0.24, -0.11, 0.385), rot_z=math.radians(-15))
sparkle_mesh("destello_d", 0.095, M_CHISPA, (-0.11, 0.26, 0.38), rot_z=math.radians(35))
sparkle_mesh("destello_e", 0.09, M_CHISPA, (0.22, -0.23, 0.37), rot_z=math.radians(8))
sparkle_mesh("destello_f", 0.085, M_CHISPA, (-0.33, 0.22, 0.34), rot_z=math.radians(12))
sparkle_mesh("destello_g", 0.085, M_CHISPA, (0.33, 0.26, 0.33), rot_z=math.radians(-25))

# --- Chispas / polvo de estrellas --------------------------------------------
for i in range(40):
    a = rnd.uniform(0, 2 * math.pi)
    rr = rnd.uniform(0.12, 1.08)
    s = rnd.uniform(0.005, 0.014)
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=1, radius=s)
    me = bpy.data.meshes.new("chispa_%02d" % i)
    bm.to_mesh(me); bm.free()
    me.materials.append(M_CHISPA)
    ob = bpy.data.objects.new("chispa_%02d" % i, me)
    COLL.objects.link(ob)
    ob.location = (rr * math.cos(a), rr * math.sin(a), rnd.uniform(0.16, 0.40))

# --- Fragmentos flotantes alrededor ------------------------------------------
FLOAT = [
    (28, 1.16, 0.075, 0.20, M_HIELO_BRILLO),
    (72, 1.34, 0.10, 0.35, M_AZUL),
    (108, 1.18, 0.06, 0.12, M_AZUL),
    (150, 1.28, 0.085, 0.28, M_ESTRELLA_VERDE),
    (198, 1.16, 0.065, -0.05, M_TURQUESA),
    (242, 1.34, 0.095, 0.30, M_AZUL),
    (286, 1.18, 0.07, 0.10, M_HIELO_BRILLO),
    (322, 1.30, 0.085, 0.26, M_ESTRELLA_VERDE),
    (352, 1.12, 0.06, 0.05, M_AZUL),
]
for i, (ang, rr, sz, zz, mat) in enumerate(FLOAT):
    a = math.radians(ang)
    rot = (rnd.uniform(-0.9, 0.9), rnd.uniform(-0.9, 0.9), rnd.uniform(0, 6.28))
    bipyramid("fragmento_%02d" % i, sz * 0.52, sz, sz * 0.85, rnd.choice([4, 5, 6]), mat,
              loc=(rr * math.cos(a), rr * math.sin(a), zz), rot=rot)

# ---------------------------------------------------------------------------
# ESCENA / LUCES / CAMARA / RENDER
# ---------------------------------------------------------------------------
from mathutils import Vector

world = bpy.data.worlds.new("World")
scene.world = world
world.use_nodes = True
world.node_tree.nodes["Background"].inputs[0].default_value = (0.052, 0.056, 0.06, 1.0)
world.node_tree.nodes["Background"].inputs[1].default_value = 0.9


def look_at(ob, target):
    d = Vector(target) - ob.location
    ob.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()


def add_area(name, loc, target, energy, color, size=3.0):
    ld = bpy.data.lights.new(name, type="AREA")
    ld.energy = energy
    ld.color = color
    ld.size = size
    lo = bpy.data.objects.new(name, ld)
    scene.collection.objects.link(lo)
    lo.location = loc
    look_at(lo, target)
    return lo


add_area("luz_clave", (-2.2, 2.6, 3.8), (0, 0, 0.1), 300.0, (0.92, 0.97, 1.0), 2.4)
add_area("luz_relleno", (2.8, -1.4, 2.6), (0, 0, 0.1), 110.0, (0.55, 0.85, 1.0), 2.5)
add_area("luz_trasera", (-0.4, 2.9, -2.0), (0, 0, 0.1), 150.0, (0.4, 1.0, 0.72), 3.0)
add_area("luz_contra", (0.0, 0.0, -2.2), (0, 0, 0.1), 110.0, (0.5, 0.92, 1.0), 4.0)
add_area("luz_derecha", (2.4, -2.6, -0.8), (0, 0, 0.1), 140.0, (0.3, 0.55, 1.0), 2.5)


def add_point(name, loc, energy, color, radius=0.25):
    ld = bpy.data.lights.new(name, type="POINT")
    ld.energy = energy
    ld.color = color
    ld.shadow_soft_size = radius
    lo = bpy.data.objects.new(name, ld)
    scene.collection.objects.link(lo)
    lo.location = loc
    return lo


add_point("luz_nucleo", (0.0, 0.0, 0.62), 14.0, (0.4, 1.0, 0.68))
add_point("luz_azul", (0.65, -0.45, 0.75), 14.0, (0.25, 0.55, 1.0), 0.3)

camd = bpy.data.cameras.new("Cam")
camd.type = "ORTHO"
camd.ortho_scale = 3.45
cam = bpy.data.objects.new("Cam", camd)
scene.collection.objects.link(cam)
scene.camera = cam
cam.location = (0.0, -0.02, 6.0)
cam.rotation_euler = (0, 0, 0)

scene.render.engine = "CYCLES"
try:
    cp = bpy.context.preferences.addons["cycles"].preferences
    cp.compute_device_type = "OPTIX"
    cp.get_devices()
    for d in cp.devices:
        d.use = d.type in ("OPTIX", "CUDA")
    scene.cycles.device = "GPU"
except Exception as e:
    print("GPU setup:", e)
scene.cycles.samples = 200
scene.cycles.use_adaptive_sampling = True
scene.cycles.adaptive_threshold = 0.015
scene.cycles.max_bounces = 12
scene.cycles.glossy_bounces = 6
scene.cycles.transmission_bounces = 12
scene.cycles.transparent_max_bounces = 12
scene.cycles.sample_clamp_indirect = 8.0
for dn in ("OPTIX", "OPENIMAGEDENOISE"):
    try:
        scene.cycles.use_denoising = True
        scene.cycles.denoiser = dn
        break
    except Exception as e:
        print("denoise", dn, e)

scene.render.image_settings.file_format = "PNG"
scene.render.image_settings.color_mode = "RGBA"
scene.render.film_transparent = False
scene.view_settings.view_transform = "Standard"
try:
    scene.view_settings.look = "None"
except Exception as e:
    print("look:", e)
scene.view_settings.exposure = -0.12

try:
    g = bpy.data.node_groups.new("CompLogo", "CompositorNodeTree")
    scene.compositing_node_group = g
    g.interface.new_socket(name="Image", in_out="OUTPUT", socket_type="NodeSocketColor")
    n_rl = g.nodes.new("CompositorNodeRLayers")
    n_gl = g.nodes.new("CompositorNodeGlare")
    n_gl.inputs["Type"].default_value = "Bloom"
    try:
        n_gl.inputs["Quality"].default_value = "High"
    except Exception as e:
        print("glare quality:", e)
    n_gl.inputs["Threshold"].default_value = 1.35
    n_gl.inputs["Size"].default_value = 0.45
    n_gl.inputs["Strength"].default_value = 0.8
    n_out = g.nodes.new("NodeGroupOutput")
    g.links.new(n_rl.outputs["Image"], n_gl.inputs["Image"])
    g.links.new(n_gl.outputs["Image"], n_out.inputs[0])
    scene.render.use_compositing = True
except Exception as e:
    print("COMP FAIL:", e)

import sys
args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
FINAL = "final" in args

scene.render.resolution_x = 2048 if FINAL else 900
scene.render.resolution_y = 2048 if FINAL else 900
scene.render.resolution_percentage = 100
scene.render.filepath = os.path.join(REND, "logo_2048.png" if FINAL else "logo_test.png")
bpy.ops.render.render(write_still=True)
print("RENDERED", scene.render.filepath)

if FINAL:
    scene.render.film_transparent = True
    scene.render.filepath = os.path.join(REND, "logo_transparent.png")
    bpy.ops.render.render(write_still=True)
    print("RENDERED", scene.render.filepath)
    scene.render.film_transparent = False

    blend_path = os.path.join(OUT, "LogoCellZero.blend")
    bpy.ops.wm.save_as_mainfile(filepath=blend_path)
    print("SAVED", blend_path)

    glb_path = os.path.join(OUT, "logo.glb")
    try:
        bpy.ops.export_scene.gltf(filepath=glb_path, export_format="GLB", export_apply=True, export_yup=True)
        print("EXPORTED", glb_path)
    except Exception as e:
        print("GLB ERR", e)

    tot_tris = 0
    for ob in scene.objects:
        if ob.type == "MESH":
            ev = ob.evaluated_get(bpy.context.evaluated_depsgraph_get())
            mm = ev.to_mesh()
            tot_tris += sum(len(p.vertices) - 2 for p in mm.polygons)
            ev.to_mesh_clear()
    print("STATS tris_total=", tot_tris, "objetos=", len([o for o in scene.objects if o.type == "MESH"]))
