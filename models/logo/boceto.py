# -*- coding: utf-8 -*-
# Boceto / esquema 2D del logo actual (racimo vertical de cristales en punta).
import math
from PIL import Image, ImageDraw, ImageFont

W = H = 1100
img = Image.new("RGB", (W, H), "#3a3d3f")
d = ImageDraw.Draw(img, "RGBA")
cx, cy = W // 2 + 10, H // 2 + 55
U = 250.0


def P(r, ang_deg):
    a = math.radians(ang_deg)
    return (cx + r * U * math.cos(a), cy - r * U * math.sin(a))


font = ImageFont.truetype(r"C:\Windows\Fonts\arialbd.ttf", 22)
font_s = ImageFont.truetype(r"C:\Windows\Fonts\arial.ttf", 17)

VERDE = (60, 235, 165)
TURQ = (70, 220, 235)
AZUL = (70, 120, 255)
PROF = (40, 70, 200)
MENTA = (170, 240, 140)
CIAN = (120, 220, 250)

# (ang, r1, halfw, color, capa)
BLADES = [
    # capa 0: puntas grandes
    (90, 1.44, 0.30, TURQ, 0), (270, 1.38, 0.31, PROF, 0),
    (45, 1.04, 0.25, AZUL, 0), (0, 0.97, 0.24, AZUL, 0),
    (315, 1.05, 0.26, AZUL, 0), (225, 1.02, 0.26, MENTA, 0),
    (180, 0.95, 0.24, VERDE, 0), (135, 1.06, 0.26, TURQ, 0),
    # capa 1: corona girada 22.5
    (22.5, 1.00, 0.21, AZUL, 1), (67.5, 0.96, 0.21, TURQ, 1), (112.5, 0.93, 0.20, VERDE, 1),
    (157.5, 0.95, 0.20, VERDE, 1), (202.5, 0.92, 0.20, TURQ, 1), (247.5, 0.98, 0.21, PROF, 1),
    (292.5, 0.94, 0.20, AZUL, 1), (337.5, 0.96, 0.21, VERDE, 1),
    # capa 2: astillas medianas
    (12, 0.66, 0.135, VERDE, 2), (56, 0.74, 0.145, AZUL, 2), (79, 0.80, 0.150, MENTA, 2),
    (101, 0.78, 0.150, VERDE, 2), (124, 0.70, 0.140, VERDE, 2), (147, 0.66, 0.135, TURQ, 2),
    (170, 0.62, 0.130, MENTA, 2), (193, 0.66, 0.135, VERDE, 2), (216, 0.72, 0.140, TURQ, 2),
    (238, 0.70, 0.140, AZUL, 2), (260, 0.78, 0.150, PROF, 2), (283, 0.70, 0.140, AZUL, 2),
    (306, 0.72, 0.140, VERDE, 2), (329, 0.66, 0.135, TURQ, 2), (352, 0.60, 0.130, AZUL, 2),
    # capa 3: corona frontal
    (0, 0.50, 0.125, VERDE, 3), (45, 0.52, 0.130, AZUL, 3), (90, 0.56, 0.135, MENTA, 3),
    (135, 0.50, 0.125, VERDE, 3), (180, 0.46, 0.120, TURQ, 3), (225, 0.50, 0.125, VERDE, 3),
    (270, 0.52, 0.130, PROF, 3), (315, 0.48, 0.122, TURQ, 3),
]
R0 = {0: 0.12, 1: 0.10, 2: 0.08, 3: 0.05}
ZO = {0: 0.0, 1: 0.07, 2: 0.13, 3: 0.20}
for ang, r1, hw, col, layer in BLADES:
    r0 = R0[layer]
    rm = r0 + (r1 - r0) * 0.48
    a = math.radians(ang)
    nx, ny = -math.sin(a), -math.cos(a)
    A = P(r0, ang)
    mx, my = cx + rm * U * math.cos(a), cy - rm * U * math.sin(a)
    L = (mx + hw * U * nx, my + hw * U * ny)
    R = (mx - hw * U * nx, my - hw * U * ny)
    T = P(r1, ang)
    off = ZO[layer] * 14
    d.polygon([(A[0] + off, A[1] - off), (L[0] + off, L[1] - off), (T[0] + off, T[1] - off), (R[0] + off, R[1] - off)],
              fill=col + (110,), outline=col + (255,))
    d.line([(A[0] + off, A[1] - off), (T[0] + off, T[1] - off)], fill=(240, 255, 248, 220), width=2)
    d.line([(L[0] + off, L[1] - off), (T[0] + off, T[1] - off)], fill=col + (255,), width=2)
    d.line([(R[0] + off, R[1] - off), (T[0] + off, T[1] - off)], fill=col + (255,), width=2)

# estrella interior + nucleo + destellos
inner = []
for i in range(16):
    rr = 0.34 if i % 2 == 0 else 0.27 if i % 4 == 0 else 0.16
    inner.append(P(rr, 22.5 + 22.5 * i))
d.polygon(inner, fill=(110, 255, 200, 170), outline=(230, 255, 240, 255))
d.ellipse([cx - 0.07 * U, cy - 0.07 * U, cx + 0.07 * U, cy + 0.07 * U], fill=(250, 255, 240, 255))
for ang in (0, 45, 90, 135):
    d.line([P(0.02, ang), P(0.42 if ang % 90 == 0 else 0.24, ang)], fill=(245, 255, 240, 255), width=5)

# fragmentos flotantes
for ang, rr, sz in [(28, 1.30, 0.045), (72, 1.44, 0.055), (108, 1.28, 0.035), (150, 1.40, 0.05), (198, 1.28, 0.04),
                    (242, 1.44, 0.055), (286, 1.28, 0.04), (322, 1.40, 0.05), (352, 1.24, 0.035)]:
    x, y = P(rr, ang)
    r = sz * U
    d.polygon([(x, y - r), (x + r * 0.6, y), (x, y + r), (x - r * 0.6, y)], fill=(200, 245, 255, 235))

# etiquetas
labels = [
    ("1. Punta superior turquesa + punta inferior zafiro/azul profundo", TURQ),
    ("2. 8 cristales grandes en rombo al fondo (turquesa, zafiro, esmeralda, menta)", (225, 240, 250)),
    ("3. Segunda corona girada 22.5 (8 cristales)", (225, 240, 250)),
    ("4. 15 astillas medianas que rompen la silueta", (225, 240, 250)),
    ("5. Corona frontal de 8 cristales + estrella interior", (225, 240, 250)),
    ("6. Nucleo blanco-verde + destellos en cruz + polvo de estrellas", (225, 240, 250)),
    ("7. 9 fragmentos flotantes alrededor (fondo transparente en el GIF)", (225, 240, 250)),
]
for i, (txt, col) in enumerate(labels):
    d.text((24, 16 + i * 25), txt, font=font_s, fill=col)

img.save(r"C:\Users\Javier\Projects\PokemonCellZero\models\logo\renders\boceto.png")
print("saved boceto")
