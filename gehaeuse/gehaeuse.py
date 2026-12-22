"""Feuchtkugelalarm - Aussengehaeuse (build123d). Export: STEP + STL.
Koordinaten: x = Breite (zentriert), y = Hoehe (0 = Unterkante), z = Tiefe (0 = Wandseite, D = Frontoeffnung).
Aufruf: .venv\\Scripts\\python gehaeuse.py
"""
from build123d import *

# ---- Masse (mm) ----
t = 2.4; W = 60; D = 28
Hc = 30          # Innenhoehe Sensorkammer (belueftet)
He = 34          # Innenhoehe Elektronikraum (dicht)
H = t + Hc + t + He + t
yp0 = t + Hc; yp1 = yp0 + t
esp_l, esp_w, esp_t = 22.52, 18.0, 1.2   # ESP32-C3 Super Mini (keine Schraublocher)
esp_gap = 16     # Platz links vom USB-Ende (USB-C-Stecker)
esp_lift = 6
sm_l, sm_w = 21.0, 15.5                   # Sensormodul - NACHMESSEN
sm_hole_dx, sm_hole_dy = 8.5, 0.0         # Schraubloch relativ zur Modulmitte - NACHMESSEN
sm_lift = 4
gland_d = 15.2   # PG9
ear_w, ear_d = 9, 6
lid_t = 3; visor = 16
W2 = W + 2*ear_w

by = yp1 + He/2
bx0 = -W/2 + t + esp_gap; bx1 = bx0 + esp_l
bz = t + esp_lift; btop = bz + esp_t
dome_x = bx1 + 9.5
ear_ys = [yp1 + 8, H - t - 8]

def B(x0, x1, y0, y1, z0, z1):
    return Pos((x0+x1)/2, (y0+y1)/2, (z0+z1)/2) * Box(x1-x0, y1-y0, z1-z0)
def Cz(x, y, z0, h, d):
    return Pos(x, y, z0 + h/2) * Cylinder(d/2, h)
def Cy(x, y0, h, z, d):   # Zylinder entlang y
    return Pos(x, y0 + h/2, z) * (Rot(X=90) * Cylinder(d/2, h))
def Cx(x0, ln, y, z, d):  # Zylinder entlang x
    return Pos(x0 + ln/2, y, z) * (Rot(Y=90) * Cylinder(d/2, ln))

# ================= Gehaeuse =================
body = B(-W/2, W/2, 0, H, 0, D)
for sx in (-1, 1):                       # Deckelohren
    for y in ear_ys:
        x0 = sx*W/2 if sx > 0 else -W/2 - ear_w
        body += B(x0, x0 + ear_w, y - 4.5, y + 4.5, D - ear_d, D)
for y0 in (-12, H):                      # Wandlaschen
    body += B(-11, 11, y0, y0 + 12, 0, 3)
body -= B(-W/2 + t, W/2 - t, t, H - t, t, D + 1)             # Innenraum
for y in (-6, H + 6): body -= Cz(0, y, -1, 5, 4.5)           # Wandschrauben
for sx in (-1, 1):
    for y in ear_ys:
        body -= Cz(sx*(W/2 + ear_w/2), y, D - ear_d - 0.01, ear_d + 1, 2.6)   # M3 Vorbohrung
body -= Cx(-W/2 - 1, t + 2, by, bz + esp_t + 1.6, gland_d)  # PG9 links, Hoehe USB-Buchse
for x in range(-18, 19, 6):                                  # Lueftung unten
    body -= B(x - 1.1, x + 1.1, -1, t + 1, 6, D - 6)
for sx in (-1, 1):                                           # Lueftung seitlich (Sensorkammer)
    for z in (8, 14, 20):
        body -= B(sx*(W/2 - t/2) - t, sx*(W/2 - t/2) + t, t + 5, t + Hc - 5, z - 1.1, z + 1.1)

part_wall = B(-W/2 + t, W/2 - t, yp0, yp1, t, D)             # Trennwand
part_wall -= B(W/2 - t - 12, W/2 - t - 5, yp0 - 1, yp1 + 1, D/2 - 1.5, D/2 + 1.5)  # Kabelschlitz 7x3
body += part_wall

# ESP-Halterung: Auflageleisten, feste Haltenasen am USB-Ende, Dom fuer Halteplaettchen
for s in (-1, 1):
    y_edge = by + s*esp_w/2
    ya, yb = sorted((y_edge, y_edge - s*1.6))
    body += B(bx0, bx1, ya, yb, t, bz)                                       # Leiste
    ya, yb = sorted((y_edge + s*0.3, y_edge + s*2.9))
    body += B(bx0 + 3, bx0 + 6, ya, yb, t, btop + 1.4)                       # Pfosten
    ya, yb = sorted((y_edge - s*1.4, y_edge + s*0.3))
    body += B(bx0 + 3, bx0 + 6, ya, yb, btop + 0.2, btop + 1.4)              # Nase ueber Boardkante
dome = Cz(dome_x, by, t, btop - t, 6) - Cz(dome_x, by, t + 1, btop, 1.8)     # M2 Vorbohrung
body += dome

# Sensormodul: Eckklotze + Dom (M2)
yc = t + Hc/2
for sx in (-1, 1):
    for sy in (-1, 1):
        cx = sx*(sm_l/2 + 1.6); cy = yc + sy*(sm_w/2 + 1.6)
        body += B(cx - 1, cx + 1, cy - 1, cy + 1, t, t + sm_lift + 2.2)
body += Cz(sm_hole_dx, yc + sm_hole_dy, t, sm_lift, 5.5) - Cz(sm_hole_dx, yc + sm_hole_dy, t + 0.8, sm_lift, 1.8)

# ================= Deckel (Montagelage: Innenseite bei z = D) =================
yl0, yl1 = -3, H + 3
lid = B(-W2/2, W2/2, yl0, yl1, D, D + lid_t)
lid += B(-W2/2, W2/2, yl1, yl1 + 2, D, D + lid_t + visor)                    # Regendach
g = 1.3
outer = B(-(W/2 - t/2 + g), W/2 - t/2 + g, yp0 + t/2 - g, H - t/2 + g, D - 0.01, D + 1.4)
inner = B(-(W/2 - t/2 - g), W/2 - t/2 - g, yp0 + t/2 + g, H - t/2 - g, D - 1, D + 2)
lid -= (outer - inner)                                                      # Dichtungsnut (Schnur 2 mm)
for sx in (-1, 1):
    for y in ear_ys:
        x = sx*(W/2 + ear_w/2)
        lid -= Cz(x, y, D - 1, lid_t + 2, 3.4)
        lid -= Pos(x, y, D + lid_t - 1.6) * Cone(1.7, 3.2, 1.6, align=(Align.CENTER, Align.CENTER, Align.MIN))  # Senkung

# ================= Halteplaettchen ESP (M2) =================
clamp_len = (dome_x + 3.5) - (bx1 - 1.6)
clamp = B(bx1 - 1.6, dome_x + 3.5, by - 6, by + 6, btop, btop + 1.6) - Cz(dome_x, by, btop - 1, 4, 2.3)

# ================= Pruefen =================
esp_dummy = B(bx0, bx1, by - esp_w/2, by + esp_w/2, bz, btop)
def vol(s): return round(s.volume, 2)
print(f"Aussenmasse Gehaeuse: {W2:.0f} x {H + 24:.0f} (inkl. Laschen/Ohren) x {D + lid_t + visor:.0f} mm")
print("valid:", body.is_valid, lid.is_valid, clamp.is_valid)
print("Volumen body/lid/clamp [mm3]:", vol(body), vol(lid), vol(clamp))
print("Kollision body<->ESP:", vol(body & esp_dummy), "| clamp<->body:", vol(clamp & body),
      "| clamp<->ESP:", vol(clamp & esp_dummy), "| lid<->body:", vol(lid & body))
print("Raum rechts neben Dom bis Innenwand [mm]:", round(W/2 - t - (dome_x + 3), 2))

# ================= Export =================
body.label, lid.label, clamp.label = "Gehaeuse", "Deckel", "Halteplaettchen"
asm = Compound(children=[body, lid, clamp], label="Feuchtkugelalarm")
export_step(asm, "feuchtkugelalarm_gehaeuse.step")
export_step(body, "teil_gehaeuse.step"); export_step(lid, "teil_deckel.step"); export_step(clamp, "teil_halteplaettchen.step")
# STL in Drucklage: Gehaeuse Rueckseite unten, Deckel Innenseite unten, Plaettchen flach
export_stl(body, "druck_gehaeuse.stl")
export_stl(Pos(0, 0, 0) * (Rot(X=180) * Pos(0, 0, -D)) * lid, "druck_deckel.stl")
export_stl(clamp, "druck_halteplaettchen.stl")
print("Export fertig.")
