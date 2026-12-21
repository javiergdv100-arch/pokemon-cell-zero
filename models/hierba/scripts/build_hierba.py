# -*- coding: utf-8 -*-
# Hierba alta Pokemon 2.5D / pixel-art / low-poly, texturas 100% PROCEDURALES
# hechas con materiales de Blender (sin imagenes): rejilla de "pixeles" por UV,
# rampa de color escalonada, sombreado por columnas y dithering con ruido blanco.
#   - PROTO_Hojas: 6 hojas low-poly (cinta con pliegue central + UVs) y 4 materiales pixel
#   - GN_Penacho:  genera un penacho con N hojas aleatorias (instancias)
#   - GN_Campo_Hierba: esparce penachos infinitos sobre CUALQUIER superficie
# Salida: HierbaPokemon.blend + renders/*.png
# Ejecutar: blender --background --factory-startup --python build_hierba.py

import bpy
import math
import os
from mathutils import Matrix, Vector

OUT = r"C:\Users\Javier\Desktop\Modelos Pokemon"
REND = os.path.join(OUT, "renders")
os.makedirs(REND, exist_ok=True)

# ----------------------------------------------------------------------------
# Color
# ----------------------------------------------------------------------------
def _s2l(c):
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4

def hex_lin(h):
    h = h.lstrip("#")
    r, g, b = (int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4))
    return (_s2l(r), _s2l(g), _s2l(b), 1.0)

# ----------------------------------------------------------------------------
# Reset / colecciones
# ----------------------------------------------------------------------------
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.unit_settings.system = "METRIC"

def new_coll(name):
    c = bpy.data.collections.new(name)
    scene.collection.children.link(c)
    return c

COL_HOJAS = new_coll("PROTO_Hojas (fuente)")
COL_PENACHOS = new_coll("PROTO_Penachos (fuente)")
COL_ASSETS = new_coll("ASSETS_Hierba")
COL_PREV = new_coll("PREVIEW (suelo, luces, camara)")

PARK_Z = -40.0   # los PROTO se aparcan bajo tierra; Collection Info los instancia con Reset Children

# ----------------------------------------------------------------------------
# Paleta y materiales
# ----------------------------------------------------------------------------
PALETTE = {
    "g0": "#0B2A1B",
    "g1": "#124024",
    "g2": "#1A5A2B",
    "g3": "#247734",
    "g4": "#34983C",
    "g5": "#59BD46",
    "g6": "#A2DE55",
    "g7": "#DDF58C",
    "suelo": "#E9E2CD",
}
PAL_LIN = {k: hex_lin(v) for k, v in PALETTE.items()}

# ----------------------------------------------------------------------------
# Material pixel-art procedural (sin imagenes): UV -> rejilla de pixeles -> rampa
# ----------------------------------------------------------------------------
PIX_W = 5     # columnas de "pixel" a lo ancho de la hoja
PIX_H = 13    # filas de "pixel" a lo largo de la hoja

# rampas: (posicion v, color) con interpolacion CONSTANTE
RAMPS = {
    # frente (brillante, punta amarilla)
    "frente": [(0.00, "g1"), (0.16, "g2"), (0.36, "g3"), (0.56, "g4"), (0.74, "g5"), (0.88, "g6"), (0.96, "g7")],
    # lado (medio)
    "lado":   [(0.00, "g0"), (0.22, "g1"), (0.44, "g2"), (0.64, "g3"), (0.82, "g4"), (0.93, "g5")],
    # fondo (oscuro)
    "fondo":  [(0.00, "g0"), (0.25, "g1"), (0.52, "g2"), (0.80, "g2"), (0.92, "g3")],
    # corta (muy brillante)
    "corta":  [(0.00, "g2"), (0.20, "g3"), (0.45, "g4"), (0.68, "g5"), (0.86, "g6"), (0.95, "g7")],
}


def make_pixel_material(name, stops, emis=0.55):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    nodes, links = nt.nodes, nt.links
    bsdf = nodes.get("Principled BSDF")
    bsdf.location = (700, 0)

    tc = nodes.new("ShaderNodeTexCoord"); tc.location = (-1500, 0)
    sep = nodes.new("ShaderNodeSeparateXYZ"); sep.location = (-1320, 0)
    links.new(tc.outputs["UV"], sep.inputs["Vector"])

    def math(op, a=None, b=None, loc=(0, 0)):
        n = nodes.new("ShaderNodeMath"); n.operation = op; n.location = loc
        if isinstance(a, (int, float)):
            n.inputs[0].default_value = float(a)
        elif a is not None:
            links.new(a, n.inputs[0])
        if isinstance(b, (int, float)):
            n.inputs[1].default_value = float(b)
        elif b is not None:
            links.new(b, n.inputs[1])
        return n.outputs[0]

    # cu = floor(u * W) ; cv = floor(v * H)
    cu = math("FLOOR", math("MULTIPLY", sep.outputs["X"], PIX_W, (-1120, 120)), loc=(-960, 120))
    cv = math("FLOOR", math("MULTIPLY", sep.outputs["Y"], PIX_H, (-1120, -80)), loc=(-960, -80))

    # vq = (cv + 0.5) / H
    vq = math("MULTIPLY", math("ADD", cv, 0.5, (-800, -80)), 1.0 / PIX_H, (-640, -80))

    # columnas: izquierda +luz, centro-derecha -sombra, derecha -sombra fuerte (cel-shading pixel)
    eps = 0.4
    def cu_is(value, y):
        n = nodes.new("ShaderNodeMath"); n.operation = "COMPARE"; n.location = (-800, y)
        links.new(cu, n.inputs[0]); n.inputs[1].default_value = float(value); n.inputs[2].default_value = eps
        return n.outputs[0]
    m_left = cu_is(0, 160)
    m_pen = cu_is(PIX_W - 2, 60)
    m_right = cu_is(PIX_W - 1, -40)
    bias = math("SUBTRACT",
                math("SUBTRACT",
                     math("MULTIPLY", m_left, 0.10, (-640, 160)),
                     math("MULTIPLY", m_pen, 0.05, (-640, 60)), (-520, 110)),
                math("MULTIPLY", m_right, 0.13, (-640, -40)), (-400, 70))

    # dithering sutil: ruido blanco 2D por pixel -> unos pocos pixeles +1 / -1 escalon
    wn = nodes.new("ShaderNodeTexWhiteNoise"); wn.noise_dimensions = "2D"; wn.location = (-960, -320)
    comb = nodes.new("ShaderNodeCombineXYZ"); comb.location = (-1120, -320)
    links.new(cu, comb.inputs["X"]); links.new(cv, comb.inputs["Y"])
    links.new(comb.outputs["Vector"], wn.inputs["Vector"])
    hi = math("MULTIPLY", math("GREATER_THAN", wn.outputs["Value"], 0.93, (-760, -280)), 0.05, (-600, -280))
    lo = math("MULTIPLY", math("LESS_THAN", wn.outputs["Value"], 0.06, (-760, -380)), 0.04, (-600, -380))
    dither = math("SUBTRACT", hi, lo, (-440, -330))

    vf = math("ADD", math("ADD", vq, bias, (-250, -40)), dither, (-120, -80))

    ramp = nodes.new("ShaderNodeValToRGB"); ramp.location = (40, 0)
    cr = ramp.color_ramp
    cr.interpolation = "CONSTANT"
    # primer y ultimo elemento ya existen
    cr.elements[0].position = stops[0][0]
    cr.elements[0].color = PAL_LIN[stops[0][1]]
    cr.elements[1].position = stops[-1][0]
    cr.elements[1].color = PAL_LIN[stops[-1][1]]
    for pos, ck in stops[1:-1]:
        el = cr.elements.new(pos)
        el.color = PAL_LIN[ck]
    links.new(vf, ramp.inputs["Fac"])

    col = ramp.outputs["Color"]
    bsdf.inputs["Base Color"].default_value = PAL_LIN[stops[2][1]]
    links.new(col, bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = 1.0
    for k in ("Specular IOR Level", "Specular"):
        if k in bsdf.inputs:
            bsdf.inputs[k].default_value = 0.0
    if "Emission Color" in bsdf.inputs:
        links.new(col, bsdf.inputs["Emission Color"])
        bsdf.inputs["Emission Strength"].default_value = emis
    m.diffuse_color = PAL_LIN[stops[2][1]]
    m.use_backface_culling = False
    return m


MATS = {
    "pix_frente": make_pixel_material("M_Hoja_Pixel_Frente", RAMPS["frente"], 0.38),
    "pix_lado":   make_pixel_material("M_Hoja_Pixel_Lado", RAMPS["lado"], 0.34),
    "pix_fondo":  make_pixel_material("M_Hoja_Pixel_Fondo", RAMPS["fondo"], 0.30),
    "pix_corta":  make_pixel_material("M_Hoja_Pixel_Corta", RAMPS["corta"], 0.42),
}

# ----------------------------------------------------------------------------
# Hoja low-poly con UVs: cinta afilada con pliegue central (V)
# ----------------------------------------------------------------------------
TS = (0.0, 0.16, 0.34, 0.54, 0.74, 0.90)   # secciones; la punta va en t=1
RIDGE = 0.032


class MeshBuilder:
    def __init__(self):
        self.verts = []
        self.uvs = []
        self.faces = []
        self.fmat = []
        self.mat_names = []

    def mi(self, mat):
        if mat not in self.mat_names:
            self.mat_names.append(mat)
        return self.mat_names.index(mat)

    def add_leaf(self, spec):
        H = spec["H"]
        hw0 = spec["hw"]
        C = spec["C"]
        ridge = RIDGE
        mat = spec["mat"]
        mi = self.mi(mat)

        def xc(t):
            return C * (t ** 2.0)

        def hw(t):
            return hw0 * ((1.0 - t) ** 0.72)

        sec = []
        for t in TS:
            z = t * H
            cx = xc(t)
            w = hw(t)
            sec.append(((cx - w, 0.0, z, 0.0, t), (cx, ridge, z, 0.5, t), (cx + w, 0.0, z, 1.0, t)))
        tip = (xc(1.0), 0.0, H, 0.5, 1.0)

        base_i = len(self.verts)
        for (L, Cc, Rr) in sec:
            for (x, y, z, u, v) in (L, Cc, Rr):
                self.verts.append((x, y, z))
                self.uvs.append((u, v))
        tip_i = len(self.verts)
        self.verts.append(tip[:3])
        self.uvs.append(tip[3:])

        def idx(s, k):
            return base_i + s * 3 + k

        ns = len(TS) - 1   # 5 tramos de quad + punta
        for s in range(ns):
            self.faces.append((idx(s, 0), idx(s, 1), idx(s + 1, 1), idx(s + 1, 0)))
            self.fmat.append(mi)
            self.faces.append((idx(s, 1), idx(s, 2), idx(s + 1, 2), idx(s + 1, 1)))
            self.fmat.append(mi)
        last = len(TS) - 1
        self.faces.append((idx(last, 0), idx(last, 1), tip_i))
        self.fmat.append(mi)
        self.faces.append((idx(last, 1), idx(last, 2), tip_i))
        self.fmat.append(mi)


def build_mesh(name, builder, coll):
    me = bpy.data.meshes.new(name)
    me.from_pydata(builder.verts, [], builder.faces)
    for mn in builder.mat_names:
        me.materials.append(MATS[mn])
    for poly, mi in zip(me.polygons, builder.fmat):
        poly.material_index = mi
        poly.use_smooth = False
    uvl = me.uv_layers.new(name="UVMap")
    for poly in me.polygons:
        for li in poly.loop_indices:
            vi = me.loops[li].vertex_index
            uvl.data[li].uv = builder.uvs[vi]
    me.validate()
    me.update()
    ob = bpy.data.objects.new(name, me)
    coll.objects.link(ob)
    return ob


# 6 hojas prototipo (orden alfabetico = Instance Index 0..5)
BLADE_SPECS = [
    ("Hoja_A_Fondo",   dict(H=0.54, hw=0.100, C=0.05,  mat="pix_fondo")),
    ("Hoja_B_FrenteL", dict(H=0.62, hw=0.105, C=-0.24, mat="pix_frente")),
    ("Hoja_C_FrenteR", dict(H=0.62, hw=0.105, C=0.24,  mat="pix_frente")),
    ("Hoja_D_LadoL",   dict(H=0.50, hw=0.095, C=-0.30, mat="pix_lado")),
    ("Hoja_E_LadoR",   dict(H=0.50, hw=0.095, C=0.30,  mat="pix_lado")),
    ("Hoja_F_Corta",   dict(H=0.42, hw=0.085, C=0.05,  mat="pix_corta")),
]
for bname, spec in BLADE_SPECS:
    mb = MeshBuilder()
    mb.add_leaf(spec)
    ob = build_mesh(bname, mb, COL_HOJAS)
    ob.location = (0.0, 0.0, PARK_Z)

NUM_HOJAS_VARIANTS = len(BLADE_SPECS)

# ----------------------------------------------------------------------------
# Geometry Nodes: GN_Penacho (una hoja -> penacho aleatorio de N hojas)
# ----------------------------------------------------------------------------
def add_socket(itf, name, stype, default=None, mn=None, mx=None):
    s = itf.new_socket(name=name, in_out="INPUT", socket_type=stype)
    if default is not None:
        s.default_value = default
    if mn is not None:
        s.min_value = mn
    if mx is not None:
        s.max_value = mx
    return s


def make_penacho_tree(hojas_coll, n_variants):
    ng = bpy.data.node_groups.new("GN_Penacho", "GeometryNodeTree")
    itf = ng.interface
    add_socket(itf, "Hojas", "NodeSocketInt", 12, 1, 60)
    add_socket(itf, "Radio", "NodeSocketFloat", 0.05, 0.0, 1.0)
    add_socket(itf, "Giro Aleatorio", "NodeSocketFloat", 0.35, 0.0, 3.14159)
    add_socket(itf, "Inclinacion Min", "NodeSocketFloat", 0.10, 0.0, 1.4)
    add_socket(itf, "Inclinacion Max", "NodeSocketFloat", 0.50, 0.0, 1.4)
    add_socket(itf, "Escala Min", "NodeSocketFloat", 0.62, 0.05, 3.0)
    add_socket(itf, "Escala Max", "NodeSocketFloat", 1.10, 0.05, 3.0)
    add_socket(itf, "Semilla", "NodeSocketInt", 0, 0, 100000)
    itf.new_socket(name="Geometry", in_out="OUTPUT", socket_type="NodeSocketGeometry")

    N, L = ng.nodes, ng.links
    gi = N.new("NodeGroupInput"); gi.location = (-1500, 0)
    go = N.new("NodeGroupOutput"); go.location = (950, 0)

    # anillo de puntos (uno por hoja)
    circle = N.new("GeometryNodeMeshCircle"); circle.location = (-1200, 300)
    circle.fill_type = "NONE"
    L.new(gi.outputs["Hojas"], circle.inputs["Vertices"])
    L.new(gi.outputs["Radio"], circle.inputs["Radius"])
    m2p = N.new("GeometryNodeMeshToPoints"); m2p.location = (-980, 300)
    L.new(circle.outputs["Mesh"], m2p.inputs["Mesh"])

    # yaw base = angulo del punto en el anillo (mira hacia fuera)
    pos = N.new("GeometryNodeInputPosition"); pos.location = (-1200, 560)
    sep = N.new("ShaderNodeSeparateXYZ"); sep.location = (-1000, 560)
    L.new(pos.outputs["Position"], sep.inputs["Vector"])
    neg_y = N.new("ShaderNodeMath"); neg_y.operation = "MULTIPLY"; neg_y.location = (-820, 470)
    neg_y.inputs[1].default_value = -1.0
    L.new(sep.outputs["Y"], neg_y.inputs[0])
    ang = N.new("ShaderNodeMath"); ang.operation = "ARCTAN2"; ang.location = (-650, 560)
    L.new(sep.outputs["X"], ang.inputs[0])
    L.new(neg_y.outputs[0], ang.inputs[1])

    def seeded(k):
        n = N.new("ShaderNodeMath"); n.operation = "ADD"; n.location = (-1100, -400 - k * 30)
        n.inputs[1].default_value = float(k)
        L.new(gi.outputs["Semilla"], n.inputs[0])
        return n.outputs[0]

    # giro aleatorio +-Giro
    neg_g = N.new("ShaderNodeMath"); neg_g.operation = "MULTIPLY"; neg_g.location = (-1100, 150)
    neg_g.inputs[1].default_value = -1.0
    L.new(gi.outputs["Giro Aleatorio"], neg_g.inputs[0])
    r_giro = N.new("FunctionNodeRandomValue"); r_giro.data_type = "FLOAT"; r_giro.location = (-850, 180)
    L.new(neg_g.outputs[0], r_giro.inputs["Min"])
    L.new(gi.outputs["Giro Aleatorio"], r_giro.inputs["Max"])
    L.new(seeded(11), r_giro.inputs["Seed"])
    yaw = N.new("ShaderNodeMath"); yaw.operation = "ADD"; yaw.location = (-650, 300)
    L.new(ang.outputs[0], yaw.inputs[0])
    L.new(r_giro.outputs["Value"], yaw.inputs[1])

    # inclinacion aleatoria
    r_lean = N.new("FunctionNodeRandomValue"); r_lean.data_type = "FLOAT"; r_lean.location = (-850, -40)
    L.new(gi.outputs["Inclinacion Min"], r_lean.inputs["Min"])
    L.new(gi.outputs["Inclinacion Max"], r_lean.inputs["Max"])
    L.new(seeded(23), r_lean.inputs["Seed"])

    euler = N.new("ShaderNodeCombineXYZ"); euler.location = (-450, 120)
    L.new(r_lean.outputs["Value"], euler.inputs["X"])
    L.new(yaw.outputs[0], euler.inputs["Z"])
    e2r = N.new("FunctionNodeEulerToRotation"); e2r.location = (-280, 120)
    L.new(euler.outputs["Vector"], e2r.inputs["Euler"])

    # escala aleatoria uniforme
    r_scale = N.new("FunctionNodeRandomValue"); r_scale.data_type = "FLOAT"; r_scale.location = (-850, -260)
    L.new(gi.outputs["Escala Min"], r_scale.inputs["Min"])
    L.new(gi.outputs["Escala Max"], r_scale.inputs["Max"])
    L.new(seeded(37), r_scale.inputs["Seed"])
    scl = N.new("ShaderNodeCombineXYZ"); scl.location = (-450, -260)
    for k in ("X", "Y", "Z"):
        L.new(r_scale.outputs["Value"], scl.inputs[k])

    # hoja aleatoria de la coleccion
    r_idx = N.new("FunctionNodeRandomValue"); r_idx.data_type = "INT"; r_idx.location = (-850, -480)
    r_idx.inputs["Min"].default_value = 0
    r_idx.inputs["Max"].default_value = n_variants - 1
    L.new(seeded(41), r_idx.inputs["Seed"])

    coll = N.new("GeometryNodeCollectionInfo"); coll.location = (-450, 420)
    coll.inputs["Collection"].default_value = hojas_coll
    coll.inputs["Separate Children"].default_value = True
    coll.inputs["Reset Children"].default_value = True

    iop = N.new("GeometryNodeInstanceOnPoints"); iop.location = (-50, 220)
    iop.inputs["Pick Instance"].default_value = True
    L.new(m2p.outputs["Points"], iop.inputs["Points"])
    L.new(coll.outputs["Instances"], iop.inputs["Instance"])
    L.new(r_idx.outputs["Value"], iop.inputs["Instance Index"])
    L.new(e2r.outputs["Rotation"], iop.inputs["Rotation"])
    L.new(scl.outputs["Vector"], iop.inputs["Scale"])
    L.new(iop.outputs["Instances"], go.inputs["Geometry"])

    for l in L:
        if not l.is_valid:
            print("INVALID LINK in GN_Penacho:", l.from_node.name, l.from_socket.name, "->", l.to_node.name, l.to_socket.name)
    return ng


# ----------------------------------------------------------------------------
# Geometry Nodes: GN_Campo_Hierba (superficie -> penachos infinitos)
# ----------------------------------------------------------------------------
def make_campo_tree(penachos_coll, n_variants):
    ng = bpy.data.node_groups.new("GN_Campo_Hierba", "GeometryNodeTree")
    itf = ng.interface
    itf.new_socket(name="Geometry", in_out="INPUT", socket_type="NodeSocketGeometry")
    add_socket(itf, "Densidad", "NodeSocketFloat", 4.0, 0.0, 200.0)
    add_socket(itf, "Escala Min", "NodeSocketFloat", 0.82, 0.05, 3.0)
    add_socket(itf, "Escala Max", "NodeSocketFloat", 1.22, 0.05, 3.0)
    add_socket(itf, "Semilla", "NodeSocketInt", 0, 0, 100000)
    itf.new_socket(name="Geometry", in_out="OUTPUT", socket_type="NodeSocketGeometry")

    N, L = ng.nodes, ng.links
    gi = N.new("NodeGroupInput"); gi.location = (-1100, 0)
    go = N.new("NodeGroupOutput"); go.location = (800, 0)

    dist = N.new("GeometryNodeDistributePointsOnFaces"); dist.location = (-800, 260)
    dist.distribute_method = "RANDOM"
    L.new(gi.outputs["Geometry"], dist.inputs["Mesh"])
    L.new(gi.outputs["Densidad"], dist.inputs["Density"])
    L.new(gi.outputs["Semilla"], dist.inputs["Seed"])

    def seeded(k):
        n = N.new("ShaderNodeMath"); n.operation = "ADD"; n.location = (-800, -420 - k * 20)
        n.inputs[1].default_value = float(k)
        L.new(gi.outputs["Semilla"], n.inputs[0])
        return n.outputs[0]

    # giro aleatorio 0..2pi
    r_rot = N.new("FunctionNodeRandomValue"); r_rot.data_type = "FLOAT"; r_rot.location = (-620, -80)
    r_rot.inputs["Min"].default_value = 0.0
    r_rot.inputs["Max"].default_value = 2.0 * math.pi
    L.new(seeded(7), r_rot.inputs["Seed"])
    rot_xyz = N.new("ShaderNodeCombineXYZ"); rot_xyz.location = (-420, -80)
    L.new(r_rot.outputs["Value"], rot_xyz.inputs["Z"])
    rot = N.new("FunctionNodeEulerToRotation"); rot.location = (-250, -80)
    L.new(rot_xyz.outputs["Vector"], rot.inputs["Euler"])

    # escala aleatoria
    r_scale = N.new("FunctionNodeRandomValue"); r_scale.data_type = "FLOAT"; r_scale.location = (-620, -300)
    L.new(gi.outputs["Escala Min"], r_scale.inputs["Min"])
    L.new(gi.outputs["Escala Max"], r_scale.inputs["Max"])
    L.new(seeded(13), r_scale.inputs["Seed"])
    scl = N.new("ShaderNodeCombineXYZ"); scl.location = (-420, -300)
    for k in ("X", "Y", "Z"):
        L.new(r_scale.outputs["Value"], scl.inputs[k])

    # penacho aleatorio
    r_idx = N.new("FunctionNodeRandomValue"); r_idx.data_type = "INT"; r_idx.location = (-620, -520)
    r_idx.inputs["Min"].default_value = 0
    r_idx.inputs["Max"].default_value = n_variants - 1
    L.new(seeded(19), r_idx.inputs["Seed"])

    coll = N.new("GeometryNodeCollectionInfo"); coll.location = (-400, 320)
    coll.inputs["Collection"].default_value = penachos_coll
    coll.inputs["Separate Children"].default_value = True
    coll.inputs["Reset Children"].default_value = True

    iop = N.new("GeometryNodeInstanceOnPoints"); iop.location = (-40, 160)
    iop.inputs["Pick Instance"].default_value = True
    L.new(dist.outputs["Points"], iop.inputs["Points"])
    L.new(coll.outputs["Instances"], iop.inputs["Instance"])
    L.new(r_idx.outputs["Value"], iop.inputs["Instance Index"])
    L.new(rot.outputs["Rotation"], iop.inputs["Rotation"])
    L.new(scl.outputs["Vector"], iop.inputs["Scale"])
    L.new(iop.outputs["Instances"], go.inputs["Geometry"])

    for l in L:
        if not l.is_valid:
            print("INVALID LINK in GN_Campo_Hierba:", l.from_node.name, l.from_socket.name, "->", l.to_node.name, l.to_socket.name)
    return ng


def set_gn_inputs(mod, tree, values):
    # Blender 5.2: mod.properties.inputs.<identifier>.value
    ids = {}
    for item in tree.interface.items_tree:
        if item.item_type == "SOCKET" and item.in_out == "INPUT":
            ids[item.name] = item.identifier
    for k, v in values.items():
        getattr(mod.properties.inputs, ids[k]).value = v


def add_gn(ob, tree, values=None):
    mod = ob.modifiers.new("GeometryNodes", "NODES")
    mod.node_group = tree
    if values:
        set_gn_inputs(mod, tree, values)
    return mod


def make_host(name, coll):
    me = bpy.data.meshes.new(name + "_Host")
    me.from_pydata([(0.0, 0.0, 0.0)], [], [])
    me.update()
    ob = bpy.data.objects.new(name, me)
    coll.objects.link(ob)
    return ob


# ----------------------------------------------------------------------------
# Construir node groups y prototipos
# ----------------------------------------------------------------------------
GN_PENACHO = make_penacho_tree(COL_HOJAS, NUM_HOJAS_VARIANTS)

PENACHO_SEEDS = [1, 2, 3, 4]
for i, seed in enumerate(PENACHO_SEEDS):
    ob = make_host("Penacho_Proto_%s" % "ABCD"[i], COL_PENACHOS)
    add_gn(ob, GN_PENACHO, {"Semilla": seed, "Hojas": 12})
    ob.location = (0.0, 0.0, PARK_Z)

GN_CAMPO = make_campo_tree(COL_PENACHOS, len(PENACHO_SEEDS))

# ----------------------------------------------------------------------------
# ASSETS
# ----------------------------------------------------------------------------
penacho_ob = make_host("Hierba_Penacho", COL_ASSETS)
add_gn(penacho_ob, GN_PENACHO, {"Semilla": 11, "Hojas": 12})

def make_plane(name, size, coll):
    h = size / 2.0
    me = bpy.data.meshes.new(name)
    me.from_pydata([(-h, -h, 0), (h, -h, 0), (h, h, 0), (-h, h, 0)], [], [(0, 1, 2, 3)])
    me.update()
    ob = bpy.data.objects.new(name, me)
    coll.objects.link(ob)
    return ob

tile_ob = make_plane("Hierba_Tile_1m", 1.0, COL_ASSETS)
add_gn(tile_ob, GN_CAMPO, {"Densidad": 4.5, "Escala Min": 0.80, "Escala Max": 1.15, "Semilla": 5})

campo_ob = make_plane("Hierba_Campo_6m", 6.0, COL_ASSETS)
add_gn(campo_ob, GN_CAMPO, {"Densidad": 6.0, "Escala Min": 0.85, "Escala Max": 1.22, "Semilla": 7})

# ----------------------------------------------------------------------------
# Escena de preview
# ----------------------------------------------------------------------------
world = bpy.data.worlds.new("World")
scene.world = world
world.use_nodes = True
bg = world.node_tree.nodes.get("Background")
bg.inputs[0].default_value = hex_lin("#DCE5E2")
bg.inputs[1].default_value = 0.75

gm = bpy.data.materials.new("M_preview_suelo")
gm.use_nodes = True
gb = gm.node_tree.nodes.get("Principled BSDF")
gcol = hex_lin(PALETTE["suelo"])
gb.inputs["Base Color"].default_value = gcol
gb.inputs["Roughness"].default_value = 1.0
for k in ("Specular IOR Level", "Specular"):
    if k in gb.inputs:
        gb.inputs[k].default_value = 0.0
gme = bpy.data.meshes.new("Preview_Suelo")
gme.from_pydata([(-25, -25, 0), (25, -25, 0), (25, 25, 0), (-25, 25, 0)], [], [(0, 1, 2, 3)])
gme.materials.append(gm)
ground_ob = bpy.data.objects.new("Preview_Suelo", gme)
COL_PREV.objects.link(ground_ob)

def add_sun(name, rot_deg, energy, color, angle_deg=4.0, shadow=True):
    ld = bpy.data.lights.new(name, type="SUN")
    ld.energy = energy
    ld.color = color
    ld.angle = math.radians(angle_deg)
    ld.use_shadow = shadow
    lo = bpy.data.objects.new(name, ld)
    lo.rotation_euler = tuple(math.radians(a) for a in rot_deg)
    COL_PREV.objects.link(lo)
    return lo

add_sun("Sol_Key", (50, 0, -35), 3.2, (1.0, 0.97, 0.90), angle_deg=5.0, shadow=True)
add_sun("Sol_Fill", (58, 0, 50), 0.9, (0.82, 0.90, 1.0), angle_deg=20.0, shadow=False)

cam_data = bpy.data.cameras.new("Camara")
cam_data.clip_start = 0.02
cam_data.clip_end = 200.0
cam = bpy.data.objects.new("Camara", cam_data)
COL_PREV.objects.link(cam)
scene.camera = cam

scene.render.engine = "BLENDER_EEVEE"
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = "PNG"
scene.render.image_settings.color_mode = "RGB"
scene.render.film_transparent = False
scene.view_settings.view_transform = "Standard"
scene.view_settings.look = "None"
scene.view_settings.exposure = 0.0
scene.view_settings.gamma = 1.0
try:
    scene.eevee.taa_render_samples = 48
except Exception as e:
    print("eevee samples:", e)

def cam_place(az_deg, el_deg, dist, target):
    az = math.radians(az_deg)
    el = math.radians(el_deg)
    d = Vector((math.cos(el) * math.cos(az), math.cos(el) * math.sin(az), math.sin(el)))
    cam.location = Vector(target) + d * dist
    look = Vector(target) - cam.location
    cam.rotation_euler = look.to_track_quat("-Z", "Y").to_euler()

def render(path, res, az, el, dist, target, ortho=None, lens=50.0):
    scene.render.resolution_x, scene.render.resolution_y = res
    cam_data.type = "ORTHO" if ortho is not None else "PERSP"
    if ortho is not None:
        cam_data.ortho_scale = ortho
    else:
        cam_data.lens = lens
    cam_place(az, el, dist, target)
    scene.render.filepath = os.path.join(REND, path)
    bpy.ops.render.render(write_still=True)
    print("RENDERED", path)

def show_only(penacho=False, tile=False, campo=False):
    penacho_ob.hide_render = not penacho
    tile_ob.hide_render = not tile
    campo_ob.hide_render = not campo

# --- Shots -----------------------------------------------------------------
penacho_ob.location = (0, 0, 0)
tile_ob.location = (0, 0, 0)
campo_ob.location = (0, 0, 0)

show_only(penacho=True)
render("01_tuft_25d.png", (1200, 1000), az=-90, el=38, dist=4.0, target=(0, 0, 0.27), ortho=0.95)
render("02_tuft_persp.png", (1200, 1000), az=-52, el=20, dist=1.55, target=(0, 0, 0.26), lens=55)
render("06_detalle_tuft.png", (1200, 900), az=-44, el=8, dist=0.95, target=(0, 0, 0.30), lens=80)

show_only(tile=True)
render("03_tile_25d.png", (1200, 1000), az=-90, el=40, dist=5.0, target=(0, 0, 0.20), ortho=1.50)

show_only(campo=True)
render("04_campo_25d.png", (1400, 1000), az=-90, el=45, dist=8.0, target=(0, 0, 0.15), ortho=7.4)
render("05_campo_persp.png", (1400, 900), az=-62, el=17, dist=6.2, target=(0, 0, 0.22), lens=42)

# ----------------------------------------------------------------------------
# Estado final del .blend: escaparate
# ----------------------------------------------------------------------------
show_only(penacho=True, tile=True, campo=True)
campo_ob.location = (-1.7, 0.0, 0.0)
tile_ob.location = (3.2, -1.25, 0.0)
penacho_ob.location = (3.2, 0.95, 0.0)
cam_place(az_deg=-72, el_deg=34, dist=10.5, target=(-0.2, 0.0, 0.05))
cam_data.type = "PERSP"
cam_data.lens = 42
scene.render.resolution_x, scene.render.resolution_y = 1400, 1000

# Stats
bpy.context.view_layer.update()
deps = bpy.context.evaluated_depsgraph_get()
counts = {penacho_ob.name: 0, tile_ob.name: 0, campo_ob.name: 0}
for inst in deps.object_instances:
    if inst.is_instance:
        par = inst.parent.original if getattr(inst, "parent", None) is not None and hasattr(inst.parent, "original") else None
        if par is not None and par.name in counts:
            counts[par.name] += 1
for k, v in counts.items():
    print("STATS %s -> %d instancias de hoja" % (k, v))
for bname, spec in BLADE_SPECS:
    ob = bpy.data.objects[bname]
    print("STATS hoja %s verts=%d tris=%d" % (bname, len(ob.data.vertices), sum(len(p.vertices) - 2 for p in ob.data.polygons)))

blend_path = os.path.join(OUT, "HierbaPokemon.blend")
bpy.ops.wm.save_as_mainfile(filepath=blend_path)
print("SAVED", blend_path)
