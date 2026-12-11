"""Zeichnet den Roboter (sitzend, nach links schauend, Floete am Mund) als Pixelbild
und schreibt src/gen_robot.h. Vorschau: werkzeug/robot_vorschau.png (8x)."""
import pathlib
from PIL import Image, ImageDraw

R = pathlib.Path(__file__).resolve().parent.parent
WID, HEI = 48, 56
T = 0  # transparent
# Palettenindizes (wie in demo.c)
K, D, M, L, Wt, Ru, Rd, G, F, Fs, Fo, E, Hz, A = 96, 97, 98, 99, 100, 101, 102, 103, 104, 105, 106, 108, 109, 110

img = Image.new("P", (WID, HEI), T)
d = ImageDraw.Draw(img)

def box(x0, y0, x1, y1, fill, outline=K):
    d.rectangle([x0, y0, x1, y1], fill=fill, outline=outline)

# --- Beine (sitzend, Knie vorne hochgezogen) ---
def glied(p0, p1, w, fill):
    d.line([p0, p1], fill=K, width=w + 2)
    d.line([p0, p1], fill=fill, width=w)
glied((30, 43), (15, 35), 4, D)        # hinterer Oberschenkel
glied((15, 35), (13, 50), 4, D)        # hinterer Unterschenkel
box(7, 50, 17, 53, D)
glied((33, 45), (19, 38), 5, M)        # vorderer Oberschenkel
glied((19, 38), (18, 51), 5, M)        # vorderer Unterschenkel
d.line([(17, 41), (16, 50)], fill=L)
box(11, 51, 23, 55, M)
d.line([(12, 52), (21, 52)], fill=L)
d.ellipse([(16, 35), (22, 41)], fill=M, outline=K)                      # Knie
d.point((18, 37), fill=L)
# --- Rumpf ---
box(24, 24, 40, 46, M)
d.line([(25, 25), (25, 45)], fill=L)                                     # Mondlicht-Kante links
d.line([(39, 25), (39, 45)], fill=D)
box(27, 29, 35, 37, K)                                                   # Herz-Klappe
HERZ = [(29, 31), (30, 31), (32, 31), (33, 31), (28, 32), (29, 32), (30, 32), (31, 32), (32, 32), (33, 32), (34, 32),
               (28, 33), (29, 33), (30, 33), (31, 33), (32, 33), (33, 33), (34, 33), (29, 34), (30, 34), (31, 34), (32, 34),
               (33, 34), (30, 35), (31, 35), (32, 35), (31, 36)]
for (x, y) in HERZ:
    d.point((x, y), fill=Hz)
for (x, y) in [(37, 27), (37, 40), (26, 40), (36, 44)]:
    d.point((x, y), fill=G)                                              # Nieten
d.point([(38, 33), (38, 34), (37, 35), (26, 43), (27, 44)], fill=Ru)     # Rost
d.point([(39, 34), (38, 36)], fill=Rd)
# --- Hals ---
box(29, 20, 34, 24, D)
d.line([(30, 21), (33, 21)], fill=G); d.line([(30, 23), (33, 23)], fill=G)
# --- Kopf ---
box(20, 6, 40, 20, M)
d.line([(21, 7), (21, 19)], fill=L)
d.line([(22, 7), (38, 7)], fill=L)
d.point((22, 8), fill=Wt)
d.line([(39, 8), (39, 19)], fill=D)
d.ellipse([(22, 9), (28, 15)], fill=K)                                   # Auge (Fassung)
d.ellipse([(23, 10), (27, 14)], fill=E)
d.point([(27, 18), (28, 18), (29, 18), (30, 18)], fill=K)                # Mund-Schlitz
d.point([(35, 11), (36, 12), (34, 16)], fill=Ru)
d.point([(36, 11)], fill=Rd)
box(40, 10, 42, 15, D)                                                   # Ohr-Schraube
# Antenne
d.line([(32, 6), (33, 1)], fill=K)
d.point((33, 0), fill=A); d.point((34, 1), fill=A)
# --- hinterer Arm (hinter der Floete) ---
glied((30, 27), (23, 32), 2, D)
glied((23, 32), (16, 25), 2, D)
# --- Floete: vom Mund schraeg nach links unten ---
d.line([(27, 19), (2, 32)], fill=K, width=4)
d.line([(27, 19), (2, 32)], fill=F, width=2)
d.line([(26, 18), (3, 31)], fill=Wt)
for i in range(4):
    x = 21 - i * 4
    d.point((x, 22 + i * 2), fill=Fo)
# --- vorderer Arm (vor der Floete) ---
glied((31, 28), (25, 35), 3, M)
glied((25, 35), (11, 29), 3, M)
d.point((25, 35), fill=G)
box(8, 26, 13, 30, L)                                                    # Hand vorn
box(14, 23, 18, 26, D)                                                   # Hand hinten
d.ellipse([(27, 24), (34, 31)], fill=M, outline=K)                       # Schulter
d.point((29, 26), fill=L)

box(27, 29, 35, 37, K)
for (x, y) in HERZ:
    d.point((x, y), fill=Hz)

px = list(img.get_flattened_data()) if hasattr(img,'get_flattened_data') else list(img.getdata())
lines = []
for y in range(HEI):
    lines.append(",".join(str(px[y * WID + x]) for x in range(WID)))
h = f"#define ROBOT_W {WID}\n#define ROBOT_H {HEI}\nstatic const unsigned char robot_spr[{WID*HEI}] = {{\n" + ",\n".join(lines) + "\n};\n"
(R / "src/gen_robot.h").write_text(h, encoding="ascii")

# Vorschau mit Nachtfarben
farben = {0: (10, 14, 40), K: (8, 8, 16), D: (60, 66, 84), M: (110, 118, 140), L: (180, 195, 220), Wt: (240, 245, 255),
          Ru: (150, 80, 40), Rd: (100, 50, 30), G: (30, 30, 40), F: (200, 200, 170), Fs: (120, 110, 90), Fo: (40, 30, 20),
          E: (120, 255, 255), Hz: (255, 80, 110), A: (255, 220, 120)}
v = Image.new("RGB", (WID, HEI))
v.putdata([farben.get(p, (255, 0, 255)) for p in px])
v.resize((WID * 8, HEI * 8), Image.NEAREST).save(R / "werkzeug/robot_vorschau.png")
print("ok")
