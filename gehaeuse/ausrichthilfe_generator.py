# Ausrichthilfe fuer MSM Nomad: Gehaeuse (PETG). Aufruf: python3 ausrichthilfe_generator.py <ausgabeordner>
# Koordinaten: x = Laenge (0 = USB-Ende, +x = Pfeilspitze/"Nase" mit Sensor), y = Breite, z = Hoehe (0 = Unterseite). Masse in mm.
import os, sys, math
import cadquery as cq

L, W = 92.0, 44.0          # Aussenmasse
WALL, FLOOR = 2.0, 2.0
ZR = 22.0                  # Oberkante Unterteil = Unterseite Deckel
TL = 2.0                   # Deckelstaerke
SHELF_X, SHELF_Z = 31.0, 11.0          # Ablage fuer ESP32 + Lademodul (USB-Ende)
NUT_X = 21.0                           # Mitte Stativgewinde
USE_ADAPTER = True                     # True: Messing-Reduzierhuelse 3/8" -> 1/4" von unten eindrehen (schneidet ihr Gewinde in PETG)
ADAPT_D = 8.3                          #       Kernloch fuer 3/8"-16
NUT_SW = 11.3                          # False: 1/4"-20-Mutter (Messing, SW 11,1) von oben in Sechskanttasche
SCREW_X, SCREW_Y = 33.5, 18.0          # zwei Deckelschrauben M2 (Messing/A2)
OLED_X, OLED_Y = 52.5, -3.0            # Mitte OLED-Modul 27,3 x 27,8
OLED_PX, OLED_PY = 27.3 + 0.6, 27.8 + 0.6
WIN_X, WIN_Y = 25.0, 16.0              # Sichtfenster
FILT_X, FILT_Y, FILT_T = 29.0, 20.0, 0.8   # Rotfilter (innen unter dem Deckel)
BTN_X, BTN_Y = 52.5, 15.5              # Taster 6x6x5
USB = [(-10.0, 13.6), (10.0, 14.2)]    # (y, z-Mitte): ESP32-C3 SuperMini, TP4056-USB-C
SW_X, SW_Z = 44.0, 14.0                # Schiebeschalter-Schlitz in der Seitenwand y = -W/2
SENS_X0 = 68.5                         # Sensor-Feld bis zur Nase

def box(x0, y0, z0, x1, y1, z1):
    return cq.Workplane().box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, y0, z0))
def cyl(x, y, z0, z1, r):
    return cq.Workplane().circle(r).extrude(z1 - z0).translate((x, y, z0))
def rbox(x0, y0, z0, x1, y1, z1, r):
    return (cq.Workplane().rect(x1 - x0, y1 - y0).extrude(z1 - z0).edges("|Z").fillet(r)
            .translate(((x0 + x1) / 2, (y0 + y1) / 2, z0)))

def xslot(x0, x1, y, z, w, h, r):   # Durchbruch in x-Richtung, Ecken gerundet
    return cq.Workplane().box(x1 - x0, w, h).edges("|X").fillet(r).translate(((x0 + x1) / 2, y, z))

def base():
    b = rbox(0, -W/2, 0, L, W/2, ZR, 4.0)
    b = b.faces("<Z").edges().chamfer(0.5)
    b = b.cut(rbox(WALL, -W/2 + WALL, FLOOR, L - WALL, W/2 - WALL, ZR + 1, 2.0))
    # Ablage fuer die Platinen (massiv), mit Mutter-Tasche von oben
    shelf = box(WALL - 0.01, -W/2 + WALL - 0.01, FLOOR - 0.01, SHELF_X, W/2 - WALL + 0.01, SHELF_Z)
    b = b.union(shelf)
    if USE_ADAPTER:
        b = b.cut(cyl(NUT_X, 0, -1, SHELF_Z + 1, ADAPT_D / 2))
        b = b.cut(cq.Workplane().circle(ADAPT_D / 2 + 0.6).workplane(offset=0.6).circle(ADAPT_D / 2).loft().translate((NUT_X, 0, 0)))  # Einfuehrfase
    else:
        nut = cq.Workplane().polygon(6, NUT_SW / math.cos(math.radians(30))).extrude(SHELF_Z).translate((NUT_X, 0, FLOOR))
        b = b.cut(nut).cut(cyl(NUT_X, 0, -1, FLOOR + 1, 3.4))
    # Kabelkanal in der Ablage zwischen den Platinen
    b = b.cut(box(SHELF_X - 6, -1.5, SHELF_Z - 3, SHELF_X + 0.1, 1.5, SHELF_Z + 0.1))
    # USB-C-Oeffnungen, Wand dort aussen auf 1,2 mm ausgeduennt (Stecker greift tief genug)
    for (y, z) in USB:
        b = b.cut(xslot(-1, WALL + 1, y, z, 10.0, 4.5, 1.5))
        b = b.cut(xslot(-1, 0.8, y, z, 13.0, 7.5, 2.0))
    # Schiebeschalter (SS12D00, Hebel 4 mm): Schlitz fuer den Hebelweg
    b = b.cut(box(SW_X - 3.5, -W/2 - 1, SW_Z - 1.4, SW_X + 3.5, -W/2 + WALL + 1, SW_Z + 1.4))
    # Schraubsaeulen fuer den Deckel
    for s in (-1, 1):
        b = b.union(cyl(SCREW_X, s * SCREW_Y, FLOOR - 0.01, ZR, 2.75).intersect(box(0, -W/2 + 0.5, 0, L, W/2 - 0.5, ZR)))
        b = b.cut(cyl(SCREW_X, s * SCREW_Y, ZR - 12, ZR + 1, 0.8))
    # Akku-Anschlag (Rippen) und Trennrippe zum Sensorfeld
    b = b.union(box(SENS_X0 - 1.2, -W/2 + WALL - 0.01, FLOOR - 0.01, SENS_X0, -4, FLOOR + 4))
    b = b.union(box(SENS_X0 - 1.2, 4, FLOOR - 0.01, SENS_X0, W/2 - WALL + 0.01, FLOOR + 4))
    # Sensor-Auflage: plane Flaeche 0,6 mm hoch (Sensor muss satt und flach liegen)
    b = b.union(box(SENS_X0 + 1, -W/2 + WALL + 1, FLOOR - 0.01, L - WALL - 1, W/2 - WALL - 1, FLOOR + 0.6))
    # Schlitz fuer die Deckelzunge an der Nase
    b = b.cut(box(L - WALL - 0.01, -10.3, ZR - 1.9, L - WALL + 1.0, 10.3, ZR - 0.4))
    return b

def lid():
    t = rbox(0, -W/2, ZR, L, W/2, ZR + TL, 4.0)
    # Zentrierrand innen
    g = 0.25
    lip = rbox(WALL + g, -W/2 + WALL + g, ZR - 2.0, L - WALL - g, W/2 - WALL - g, ZR + 0.01, 2.0 - g)
    lip = lip.cut(rbox(WALL + g + 1.2, -W/2 + WALL + g + 1.2, ZR - 2.1, L - WALL - g - 1.2, W/2 - WALL - g - 1.2, ZR + 0.1, 0.8))
    for s in (-1, 1):
        lip = lip.cut(cyl(SCREW_X, s * SCREW_Y, ZR - 3, ZR + 0.1, 3.2))
    t = t.union(lip)
    # Zunge an der Nase (greift in den Schlitz im Unterteil)
    t = t.union(box(L - WALL - g - 0.6, -9.8, ZR - 1.7, L - WALL + 0.8, 9.8, ZR - 0.6))
    # Schraubloecher
    for s in (-1, 1):
        t = t.cut(cyl(SCREW_X, s * SCREW_Y, ZR - 1, ZR + TL + 1, 1.2))
        t = t.cut(cyl(SCREW_X, s * SCREW_Y, ZR + TL - 1.0, ZR + TL + 1, 2.2))
    # Display: Fenster, Rotfilter-Tasche innen, Rahmen fuer die Platine (Seite mit den Pins offen)
    t = t.cut(rbox(OLED_X - WIN_X/2, OLED_Y - WIN_Y/2, ZR - 1, OLED_X + WIN_X/2, OLED_Y + WIN_Y/2, ZR + TL + 1, 1.0))
    t = t.cut(box(OLED_X - FILT_X/2, OLED_Y - FILT_Y/2, ZR - 0.01, OLED_X + FILT_X/2, OLED_Y + FILT_Y/2, ZR + FILT_T))
    fx0, fx1 = OLED_X - OLED_PX/2, OLED_X + OLED_PX/2
    fy0, fy1 = OLED_Y - OLED_PY/2, OLED_Y + OLED_PY/2
    fr = box(fx0 - 1.2, fy0 - 1.2, ZR - 3.0, fx1 + 1.2, fy1 + 1.2, ZR + 0.01).cut(box(fx0, fy0, ZR - 3.1, fx1, fy1, ZR + 0.1))
    fr = fr.cut(box(fx0 + 3, fy1 - 0.5, ZR - 3.1, fx1 - 3, fy1 + 1.5, ZR + 0.1))   # Pins/Kabel
    t = t.union(fr)
    # Taster 6x6x5: Halter innen, Stoessel 0,5 mm versenkt
    t = t.cut(cyl(BTN_X, BTN_Y, ZR - 1, ZR + TL + 1, 2.1))
    cr = box(BTN_X - 4.3, BTN_Y - 4.3, ZR - 3.0, BTN_X + 4.3, BTN_Y + 4.3, ZR + 0.01).cut(box(BTN_X - 3.15, BTN_Y - 3.15, ZR - 3.1, BTN_X + 3.15, BTN_Y + 3.15, ZR + 0.1))
    cr = cr.cut(box(BTN_X - 4.4, BTN_Y - 2.0, ZR - 3.1, BTN_X + 4.4, BTN_Y + 2.0, ZR - 1.0))   # Beinchen
    cr = cr.intersect(box(0, -W/2 + WALL + g + 0.01, ZR - 4, L, W/2 - WALL - g - 0.01, ZR + 1))
    t = t.union(cr)
    # Pfeil zur Nase (graviert, 0,6 mm) = Richtung "Achse" bzw. Sensor-X
    arrow = (cq.Workplane().polyline([(70, -2.2), (80, -2.2), (80, -6), (89, 0), (80, 6), (80, 2.2), (70, 2.2)]).close()
             .extrude(1.0).translate((0, 0, ZR + TL - 0.6)))
    t = t.cut(arrow)
    return t

def red_filter():
    return box(OLED_X - FILT_X/2 + 0.15, OLED_Y - FILT_Y/2 + 0.15, ZR, OLED_X + FILT_X/2 - 0.15, OLED_Y + FILT_Y/2 - 0.15, ZR + FILT_T - 0.05)

def dummies():   # nur fuer die Zusammenbau-Ansicht
    d = {}
    d["ESP32-C3"] = box(2.3, -19, SHELF_Z, 24.8, -1, SHELF_Z + 1.0).union(box(2.0, -14.5, SHELF_Z + 1.0, 9.3, -5.5, SHELF_Z + 4.2))
    d["TP4056"] = box(2.3, 1.5, SHELF_Z, 30.3, 18.5, SHELF_Z + 1.6).union(box(2.0, 5.5, SHELF_Z + 1.6, 9.3, 14.5, SHELF_Z + 4.8))
    d["Akku_503035"] = box(31.6, -15, FLOOR, 66.6, 15, FLOOR + 5.2)
    d["GY-521"] = box(SENS_X0 + 0.8, -18.6, FLOOR + 0.6, SENS_X0 + 21.1, -3, FLOOR + 2.2)
    d["GY-273"] = box(SENS_X0 + 1.5, 1, FLOOR + 0.6, SENS_X0 + 19.5, 14.6, FLOOR + 2.2)
    d["OLED"] = box(OLED_X - 13.65, OLED_Y - 13.9, ZR - 3.7, OLED_X + 13.65, OLED_Y + 13.9, ZR - 2.2).union(
                box(OLED_X - 13.3, OLED_Y - 9.5, ZR - 2.2, OLED_X + 13.3, OLED_Y + 7.0, ZR + FILT_T - FILT_T))
    d["Taster"] = box(BTN_X - 3, BTN_Y - 3, ZR - 3.5, BTN_X + 3, BTN_Y + 3, ZR).union(cyl(BTN_X, BTN_Y, ZR, ZR + 1.5, 1.75))
    d["Schalter"] = box(SW_X - 4.3, -W/2 + WALL, SW_Z - 1.8, SW_X + 4.3, -W/2 + WALL + 3.6, SW_Z + 1.8)
    d["Adapter_3-8_auf_1-4"] = cyl(NUT_X, 0, 0, 9.0, 4.75).cut(cyl(NUT_X, 0, -1, 10, 3.2))
    d["Schnellwechselplatte"] = box(NUT_X - 19.1, -19.9, -10.0, NUT_X + 19.1, 19.9, 0).union(cyl(NUT_X, 0, -2, 8.5, 3.15))
    return d

if __name__ == "__main__":
    out = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(out, exist_ok=True)
    parts = {"1_Gehaeuse_PETG": base(), "2_Deckel_PETG": lid(), "3_Rotfilter_rot-transparent": red_filter()}
    for n, p in parts.items():
        cq.exporters.export(p, os.path.join(out, n + ".step"))
        cq.exporters.export(p, os.path.join(out, n + ".stl"), tolerance=0.02, angularTolerance=0.1)
        print(n, "Volumen %.1f cm3" % (p.val().Volume() / 1000))
    asm = cq.Assembly()
    cols = {"1_Gehaeuse_PETG": "gray", "2_Deckel_PETG": "orange", "3_Rotfilter_rot-transparent": "red"}
    for n, p in parts.items(): asm.add(p, name=n, color=cq.Color(cols[n]))
    for n, p in dummies().items(): asm.add(p, name=n, color=cq.Color("green"))
    asm.save(os.path.join(out, "0_Zusammenbau.step"))
