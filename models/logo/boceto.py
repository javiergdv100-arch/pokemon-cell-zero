# -*- coding: utf-8 -*-
# Boceto / esquema 2D del logo (para validar la forma antes del render 3D)
import math
from PIL import Image, ImageDraw, ImageFont

W = H = 1100
img = Image.new("RGB", (W, H), "#0a1014")
d = ImageDraw.Draw(img, "RGBA")
cx, cy = W // 2 - 30, H // 2 + 10
U = 330.0


def P(r, ang_deg):
    a = math.radians(ang_deg)
    return (cx + r * U * math.cos(a), cy - r * U * math.sin(a))


font = ImageFont.truetype(r"C:\Windows\Fonts\arialbd.ttf", 21)
font_s = ImageFont.truetype(r"C:\Windows\Fonts\arial.ttf", 17)

# salpicadura de hielo
pts = []
for i in range(72):
    a = 360.0 * i / 72
    ar = math.radians(a)
    rr = 1.34 * (1 + 0.13 * math.sin(8 * ar + 0.6) + 0.06 * math.sin(17 * ar + 1.3))
    pts.append(P(rr, a))
d.polygon(pts, fill=(70, 170, 230, 46), outline=(120, 220, 255, 220))
for i, w in enumerate([(2, 6, 0.14), (40, 5, 0.09), (75, 9, 0.12), (120, 6, 0.08), (160, 5, 0.10), (200, 7, 0.09), (240, 5, 0.12), (290, 8, 0.10), (330, 5, 0.07)]):
    pass

# cristales en rombo (8)  -> verde a la izquierda/arriba, azul a la derecha/abajo
blades = [
    # ang, r1, halfw, color, nombre
    (90, 1.08, 0.27, (60, 235, 165), "esmeralda"),
    (45, 0.99, 0.25, (90, 200, 240), "hielo/cian"),
    (0, 1.04, 0.26, (70, 130, 255), "zafiro"),
    (315, 1.00, 0.26, (55, 95, 240), "zafiro"),
    (270, 1.08, 0.27, (50, 85, 230), "zafiro"),
    (225, 0.99, 0.25, (70, 200, 225), "turquesa"),
    (180, 1.05, 0.26, (50, 225, 160), "esmeralda"),
    (135, 1.00, 0.26, (60, 235, 170), "esmeralda"),
]
for ang, r1, hw, col, name in blades:
    r0, rm = 0.15, 0.52
    A = P(r0, ang)
    L = P(rm, ang) 
    # puntos perpendiculares
    a = math.radians(ang)
    nx, ny = -math.sin(a), -math.cos(a)
    lx, ly = cx + rm * U * math.cos(a) + hw * U * nx, cy - rm * U * math.sin(a) + hw * U * ny
    rx, ry = cx + rm * U * math.cos(a) - hw * U * nx, cy - rm * U * math.sin(a) - hw * U * ny
    T = P(r1, ang)
    d.polygon([A, (lx, ly), T, (rx, ry)], fill=col + (95,), outline=col + (255,))
    d.line([A, T], fill=(235, 255, 245, 230), width=3)
    d.line([(lx, ly), T], fill=col + (255,), width=2)
    d.line([(rx, ry), T], fill=col + (255,), width=2)

# capa interior girada 22.5
for k in range(8):
    ang = 22.5 + 45 * k
    col = (80, 160, 255) if k % 2 == 0 else (70, 240, 170)
    r0, r1, rm, hw = 0.10, 0.60, 0.32, 0.16
    a = math.radians(ang)
    nx, ny = -math.sin(a), -math.cos(a)
    A = P(r0, ang)
    lx, ly = cx + rm * U * math.cos(a) + hw * U * nx, cy - rm * U * math.sin(a) + hw * U * ny
    rx, ry = cx + rm * U * math.cos(a) - hw * U * nx, cy - rm * U * math.sin(a) - hw * U * ny
    T = P(r1, ang)
    d.polygon([A, (lx, ly), T, (rx, ry)], fill=col + (85,), outline=col + (255,))
    d.line([A, T], fill=(235, 255, 245, 200), width=2)

# estrella interior
inner = []
for i in range(16):
    rr = 0.36 if i % 2 == 0 else 0.17
    inner.append(P(rr, 90 + 22.5 * i))
d.polygon(inner, fill=(90, 255, 190, 150), outline=(220, 255, 240, 255))

# bucles cuadrados de luz (diamante + cuadrado girado)
d.polygon([P(0.72, a) for a in (45, 135, 225, 315)], outline=(200, 255, 150, 140))
d.polygon([P(0.46, a) for a in (0, 90, 180, 270)], outline=(170, 255, 200, 170))
d.polygon([P(0.30, a) for a in (45, 135, 225, 315)], outline=(230, 255, 220, 200))

# nucleo + destellos
d.ellipse([cx - 0.085 * U, cy - 0.085 * U, cx + 0.085 * U, cy + 0.085 * U], fill=(245, 255, 235, 255))
for ang in (0, 45, 90, 135):
    d.line([P(0.02, ang), P(0.30 if ang % 90 == 0 else 0.16, ang)], fill=(240, 255, 235, 255), width=5)

# gotas / fragmentos
for ang, rr, sz in [(20, 1.50, 0.045), (65, 1.42, 0.03), (105, 1.52, 0.05), (160, 1.46, 0.035), (205, 1.55, 0.05), (250, 1.44, 0.035), (300, 1.52, 0.045), (340, 1.42, 0.03)]:
    x, y = P(rr, ang)
    r = sz * U
    d.polygon([(x, y - r), (x + r * 0.7, y), (x, y + r), (x - r * 0.7, y)], fill=(190, 240, 255, 230))

# etiquetas
labels = [
    ((30, 92), "1. Salpicadura de hielo (halo cian translucido + gotas)", (130, 215, 255)),
    ((30, 132), "2. 8 cristales en rombo facetados:", (220, 240, 250)),
    ((46, 160), "esmeralda (arriba/izq)  ·  zafiro con estrellas (abajo/dcha)  ·  cian (diagonales)", (190, 230, 240)),
    ((30, 200), "3. Capa interior girada 22.5 (8 rombos mas pequenos)", (220, 240, 250)),
    ((30, 232), "4. Estrella interior + nucleo blanco-verde + destellos de 4 puntas", (220, 240, 250)),
    ((30, 264), "5. Lineas de luz facetadas (rombos/cuadrados concetricos)", (220, 240, 250)),
]
for pos, txt, col in labels:
    d.text((pos[0], pos[1]), txt, font=font_s if pos[1] > 100 else font, fill=col)

img.save(r"C:\Users\Javier\Projects\PokemonCellZero\models\logo\renders\boceto.png")
print("saved boceto")
