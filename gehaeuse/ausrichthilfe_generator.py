# Ausrichthilfe fuer MSM Nomad: Gehaeuse (PETG), Version 2 (XIAO ESP32C3, GY-87, 1,5"-OLED SH1107, K12-Taster, Wippschalter)
# Aufruf: python3 ausrichthilfe_generator.py <ausgabeordner>
# Koordinaten: x = Laenge (0 = USB-Ende/hinten, +x = Pfeilspitze/"Nase" mit Sensor), y = Breite, z = Hoehe (0 = Unterseite). Masse in mm.
import os, sys
import cadquery as cq

DX = 10.0                  # alles vor der Lochrasterplatine 10 mm nach vorn (Platine 30,5 x 27 statt 23,6 x 25,4)
L, W = 95.0 + DX, 40.0     # Aussenmasse
WALL, FLOOR = 2.0, 2.0
ZR = 28.0                  # Oberkante Unterteil = Unterseite Deckel (Platine 18,3 + 9 mm Platine/Stiftleiste/XIAO + Luft)
TL = 2.0                   # Deckelstaerke  -> Gesamthoehe 30 mm
RO = 2.5                   # Eckradius aussen (klein, damit der Schalterrahmen hinten plan aufliegt)
YI = W / 2 - WALL          # Innenraum y = -YI..+YI (36 mm)

# Hinten: massive Ablage mit Messing-Reduzierhuelse 3/8" -> 1/4" (von unten eingedreht) fuer die Schnellwechselplatte
SHELF_X1, SHELF_Z = 28.0, 11.0
NUT_X, ADAPT_D, ADAPT_TIEF = 22.5, 8.3, 9.2       # Huelse 9 mm lang, darueber 0,6 mm Deckschicht
# USB-C-Einbaubuchse (2 Draehte, nur Laden): rund 10,6 mit 2 Flaechen (9,4), Mutter 15,5 ueber Ecken, 15 lang mit Kabeln
USB_Y, USB_Z = -9.5, 9.8
USB_D, USB_FL, USB_MUTTER, USB_LANG = 10.6, 9.4, 15.5, 15.0
# Lochrasterplatine 23 x 25,4 (9 x 10 Loecher) mit XIAO ESP32C3 flach darauf (links) und den 2 Widerstaenden
# liegend in einer Reihe daneben (rechts), liegt erhoeht ueber der Buchse
# Matzes fertige Platine: 30,5 lang (x) x 27 breit (y), mit XIAO und Loetstellen unten 12 mm dick (3 mm unter, 9 mm ueber PB_Z)
PB_X0, PB_X1, PB_Y0, PB_Y1 = 6.0, 6.0 + 30.5, -YI + 0.05, -YI + 0.05 + 27.0
PB_T, PB_Z = 1.6, 18.3          # 3 mm Luft unter der Platine fuer Loetstellen/Draehte
# Wippschalter in der rechten Seitenwand (y = +W/2), hinten: Rahmen 21 x 14,8 x 2,3, Koerper 19,8 x 12,2,
# Koerper 11,5 tief, mit Loetfahnen 19,6 tief
SW_X, SW_Z = 13.5, 11.8      # 1 mm tiefer, damit die breitere Platine darueber passt
SW_RAHMEN = (21.0, 14.8)
SW_KOERPER = (19.8, 12.2)     # Teil, der durchs Loch geht -> Loch = Koerper + 0,1 je Seite = 20,0 x 12,4
SW_TIEF, SW_TIEF_FAHNEN = 11.5, 19.6
# Taster K12-TE (M12x1, Mutter SW16) im Deckel, ueber dem Akku
BTN_X, BTN_D = 36.0 + DX, 12.3
# Deckelschrauben M2 in Einschmelzmuttern (Bohrung 3,0, 6,5 tief)
SCREW_X, SCREW_Y = 40.5, 13.6   # hinten: direkt vor der Lochrasterplatine, etwas nach innen (Antenne links an der Wand)
# vorne: 2 weitere Dome unter den vorderen Display-Loechern; die Schraube geht durch Deckel und Display-Platine
# (haelt das Display mit fest). Dom endet knapp unter der Display-Platine.
# Display GERUI 1,5" SH1107: Platine 34 x 47, Loecher 29 x 41,75, Glas 33,8 x 37,3 (5 mm ab Pin-Kante), Dicke 4,6
D_X0 = 45.3 + DX                                  # Pin-Kante (hinten)
D_L, D_W, D_T = 47.0, 34.0, 4.6
VIS_X0, VIS_X1, VIS_Y = D_X0 + 5 + 2, D_X0 + 5 + 37.3 - 7.8, 33.8 / 2 - 3.5   # sichtbare Flaeche
FILT_T, FILT_RAND = 0.4, 1.0                 # Rotfilter: oberste 0,4 mm des Deckels, 1 mm breiter als das Fenster
D_UP = TL - FILT_T                           # Display sitzt 1,6 mm hoeher in einer Glas-Tasche im Deckel: Glas liegt direkt am Rotfilter an
GLAS_X0, GLAS_X1, GLAS_Y = D_X0 + 5, D_X0 + 5 + 37.3, 33.8 / 2
FS_X, FS_Y = D_X0 + 2.625 + 41.75, 14.5          # vordere Schrauben = vordere Display-Loecher
# Klebeantenne 40 x 20 an der linken Seitenwand (y = -W/2), zwischen Platine und Sensor
ANT_X0 = 30.0 + DX
# Akku 33 x 19,3 x 5,7 unter Taster und Display
AK_X0, AK_L, AK_W, AK_T = SHELF_X1 + 0.3, 33.0, 19.3, 5.7
# GY-87 (21,8 x 17,3 x 1,2) vorne an der Nase. Lange Kante mit der Pinleiste auf der +y-Seite,
# Befestigungsloch (3,5) vorne auf der -y-Seite, Y-Pfeil der Platine zeigt zur Nase (Firmware GEH_X = 0,1,0)
GY_X0, GY_L, GY_W = 67.5 + DX, 22.2, 17.7
GY_HOLE = (GY_X0 + GY_L - 0.2 - 2.6, -GY_W / 2 + 0.2 + 2.6)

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
    b = rbox(0, -W/2, 0, L, W/2, ZR, RO)
    b = b.faces("<Z").edges().chamfer(0.5)
    b = b.cut(rbox(WALL, -YI, FLOOR, L - WALL, YI, ZR + 1, 0.6))
    # Ablage hinten (massiv) fuer Lochrasterplatine + Schalter, darin die Messinghuelse
    b = b.union(box(WALL - 0.01, -YI - 0.01, FLOOR - 0.01, SHELF_X1, YI + 0.01, SHELF_Z))
    b = b.cut(cyl(NUT_X, 0, -1, ADAPT_TIEF, ADAPT_D / 2))
    b = b.cut(cq.Workplane().circle(ADAPT_D / 2 + 0.6).workplane(offset=0.6).circle(ADAPT_D / 2).loft().translate((NUT_X, 0, 0)))
    # Lochrasterplatine liegt auf zwei Leisten (Oberkante PB_Z), darunter sitzt die USB-Buchse
    for (y0, y1) in ((PB_Y0 - 0.01, PB_Y0 + 1.5), (PB_Y1 - 1.5, PB_Y1)):
        b = b.union(box(PB_X0 + 0.5, y0, SHELF_Z - 0.01, min(PB_X1, SHELF_X1), y1, PB_Z))
    b = b.union(box(SHELF_X1 - 0.01, PB_Y0 - 0.01, FLOOR - 0.01, PB_X1 - 0.5, PB_Y0 + 1.5, PB_Z))   # Stuetze vorne links neben dem Akku
    # USB-C-Einbaubuchse: Loch rund 10,8 mit Flaechen oben/unten (9,6), innen Platz fuer Mutter und Kabel
    loch = cq.Workplane("YZ").circle(USB_D / 2 + 0.1).extrude(WALL + 2).translate((-1, USB_Y, USB_Z))
    b = b.cut(loch.intersect(box(-2, USB_Y - 6, USB_Z - USB_FL / 2 - 0.1, WALL + 2, USB_Y + 6, USB_Z + USB_FL / 2 + 0.1)))
    mr = USB_MUTTER / 2 + 0.5
    b = b.cut(box(WALL - 0.01, USB_Y - mr, FLOOR - 0.5, WALL + 3.8, USB_Y + mr, ZR))          # Mutter
    b = b.cut(cq.Workplane("YZ").circle(USB_D / 2 + 0.7).extrude(USB_LANG).translate((WALL, USB_Y, USB_Z)))   # Koerper
    b = b.cut(box(WALL + 8, USB_Y - 3, USB_Z, WALL + USB_LANG + 1, USB_Y + 3, ZR))              # Kabel nach oben
    # Wippschalter: Ausschnitt 13,2 x 8,2, Wand dort auf 1,5 mm ausgeduennt (Rastnasen greifen)
    kw, kh = SW_KOERPER[0] / 2 + 0.1, SW_KOERPER[1] / 2 + 0.1
    b = b.cut(box(SW_X - kw, YI - 1, SW_Z - kh, SW_X + kw, W / 2 + 1, SW_Z + kh))                    # Loch
    b = b.cut(box(max(WALL, SW_X - kw - 1.5), YI - 0.01, SW_Z - kh - 1.5, SW_X + kw + 1.5, YI + 0.5, ZR + 0.1))  # Wand innen auf 1,5 mm
    b = b.cut(box(WALL - 0.01, W / 2 - SW_TIEF - 1.0, SW_Z - kh - 0.5, SW_X + kw + 1.0, YI + 0.01, ZR + 0.1))  # Platz in der Ablage
    b = b.cut(box(SW_X - 7.5, W / 2 - SW_TIEF_FAHNEN - 0.8, SW_Z - 3.0, SW_X + 7.5, W / 2 - SW_TIEF + 0.1, PB_Z - 0.01))  # Loetfahnen
    # Schraubsaeulen fuer Einschmelzmuttern M2 (Bohrung 3,0 x 6,5, oben kleine Einfuehrfase)
    for s in (-1, 1):
        b = b.union(cyl(SCREW_X, s * SCREW_Y, FLOOR - 0.01, ZR, 3.0).intersect(box(0, -W/2 + 0.5, 0, L, W/2 - 0.5, ZR)))
        b = b.cut(cyl(SCREW_X, s * SCREW_Y, ZR - 6.5, ZR + 1, 1.5))
        b = b.cut(cq.Workplane().circle(1.5).workplane(offset=0.41).circle(1.9).loft().translate((SCREW_X, s * SCREW_Y, ZR - 0.4)))
        fz = ZR + D_UP - D_T - 0.1    # Oberkante vorderer Dom = Unterseite Display-Platine
        b = b.union(cyl(FS_X, s * FS_Y, FLOOR - 0.01, fz, 3.0).intersect(box(0, -W/2 + 0.5, 0, L, W/2 - 0.5, ZR)))
        b = b.cut(cyl(FS_X, s * FS_Y, fz - 6.5, fz + 1, 1.5))
    # Akku-Fach: seitliche Rippen und vorderer Anschlag (2 mm hoch)
    ay = AK_W / 2 + 0.3
    b = b.union(box(AK_X0 + 3, ay, FLOOR - 0.01, AK_X0 + AK_L - 3, ay + 1.2, FLOOR + 2.0))
    b = b.union(box(AK_X0 + 3, -ay - 1.2, FLOOR - 0.01, AK_X0 + AK_L - 3, -ay, FLOOR + 2.0))
    b = b.union(box(AK_X0 + AK_L + 0.4, -6, FLOOR - 0.01, AK_X0 + AK_L + 1.6, 6, FLOOR + 2.0))
    # GY-87: Rahmen 1,6 mm hoch, auf der Pin-Seite (+y) offen fuer die Draehte, Zapfen im Befestigungsloch (kein Metall!)
    gx1, gy = GY_X0 + GY_L, GY_W / 2
    rim = box(GY_X0 - 1.2, -gy - 1.2, FLOOR - 0.01, gx1 + 1.2, gy + 1.2, FLOOR + 1.6).cut(box(GY_X0, -gy, FLOOR - 1, gx1, gy, FLOOR + 2))
    rim = rim.cut(box(GY_X0 + 2, gy - 0.1, FLOOR - 1, gx1 - 2, gy + 2, FLOOR + 2))
    b = b.union(rim)
    b = b.union(cyl(GY_HOLE[0], GY_HOLE[1], FLOOR - 0.01, FLOOR + 2.0, 1.55))
    # Flache Tasche 40 x 20 fuer die Klebeantenne (U.FL) innen an der linken Seitenwand, 0,6 tief
    b = b.cut(box(ANT_X0 - 0.3, -YI - 0.6, FLOOR + 0.2, ANT_X0 + 40.3, -YI + 0.01, FLOOR + 20.8))
    # Schlitz fuer die Deckelzunge an der Nase
    b = b.cut(box(L - WALL - 0.01, -10.3, ZR - 1.9, L - WALL + 1.0, 10.3, ZR - 0.4))
    return b

def filter_body():   # rotes transluzentes PETG, sitzt in der Deckel-Oberseite (gemeinsam mit dem Deckel drucken)
    m = FILT_RAND
    return rbox(VIS_X0 - 0.3 - m, -VIS_Y - 0.3 - m, ZR + TL - FILT_T, VIS_X1 + 0.3 + m, VIS_Y + 0.3 + m, ZR + TL, 1.5)

def lid():
    t = rbox(0, -W/2, ZR, L, W/2, ZR + TL, RO)
    g = 0.25
    # Zentrierrand nur hinten (vorne fuellt das Display die Breite), offen zur Display-Seite
    lip = box(WALL + g, -YI + g, ZR - 2.0, D_X0 - 0.8, YI - g, ZR + 0.01)
    lip = lip.cut(box(WALL + g + 1.2, -YI + g + 1.2, ZR - 2.1, D_X0, YI - g - 1.2, ZR + 0.1))
    for s in (-1, 1):
        lip = lip.cut(cyl(SCREW_X, s * SCREW_Y, ZR - 3, ZR + 0.1, 3.4))
    lip = lip.cut(box(SW_X - SW_KOERPER[0] / 2 - 2, 0, ZR - 2.1, SW_X + SW_KOERPER[0] / 2 + 2, W, ZR + 0.1))   # Platz ueber dem Schalter
    t = t.union(lip)
    # Zunge an der Nase (greift in den Schlitz im Unterteil)
    t = t.union(box(L - WALL - 0.5, -9.8, ZR - 1.7, L - WALL - 0.05, 9.8, ZR + 0.01))
    t = t.union(box(L - WALL - 0.5, -9.8, ZR - 1.7, L - WALL + 0.8, 9.8, ZR - 0.6))
    # Schraubloecher M2 mit Senkung fuer den Kopf
    for s in (-1, 1):
        t = t.cut(cyl(SCREW_X, s * SCREW_Y, ZR - 1, ZR + TL + 1, 1.15))
        t = t.cut(cyl(SCREW_X, s * SCREW_Y, ZR + TL - 1.1, ZR + TL + 1, 2.1))
        t = t.cut(cyl(FS_X, s * FS_Y, ZR - 5, ZR + TL + 1, 1.15))   # vorne: Linsenkopf M2 x 10 liegt oben auf
        t = t.cut(cyl(FS_X, s * FS_Y, ZR + TL - FILT_T, ZR + TL + 1, 2.1))   # Kopf-Vertiefung vorne nur 0,4 tief: direkt darunter liegt das Display-Glas
    # Taster K12 (M12x1)
    t = t.cut(cyl(BTN_X, 0, ZR - 1, ZR + TL + 1, BTN_D / 2))
    # Glas-Tasche (Glas + 0,3) von unten bis 0,4 mm unter die Oberseite: Glas liegt direkt am Rotfilter an
    t = t.cut(box(GLAS_X0 - 0.3, -GLAS_Y - 0.3, ZR - 1, GLAS_X1 + 0.3, GLAS_Y + 0.3, ZR + TL - FILT_T))
    # Rotfilter (0,4 mm) oben im Fenster
    t = t.cut(filter_body())
    # Zapfen durch die 4 Display-Loecher (Platine mit Heisskleber an den Zapfen sichern)
    for dx in (2.625,):   # hinten Zapfen, vorne die Schrauben
        for dy in (-14.5, 14.5):
            t = t.union(cyl(D_X0 + dx, dy, ZR + D_UP - 4.2, ZR + 0.01, 1.0))
    # Pfeil zur Nase (0,6 mm Tasche, gefuellt mit eigenem Koerper Pfeil_Farbe) = Messachse
    # (liegt hinter der Glas-Tasche, dort ist der Deckel voll 2 mm dick)
    t = t.cut(pfeil_body(1.0))
    return t

def pfeil_body(h=0.6):   # Pfeil als eigener Koerper (fuellt die 0,6-mm-Tasche, eigene Farbe)
    return (cq.Workplane().polyline([(88.6 + DX, -1.3), (90.6 + DX, -1.3), (90.6 + DX, -3.4), (93.8 + DX, 0), (90.6 + DX, 3.4), (90.6 + DX, 1.3), (88.6 + DX, 1.3)]).close()
            .extrude(h).translate((0, 0, ZR + TL - 0.6)))

def dummies():   # nur fuer die Zusammenbau-Ansicht
    d = {}
    z = PB_Z
    d["Lochraster"] = box(PB_X0 + 0.2, PB_Y0, z, PB_X1 - 0.2, PB_Y1, z + PB_T).union(
        box(PB_X0 + 2, PB_Y0 + 2, z - 2.8, PB_X1 - 2, PB_Y1 - 2, z))   # Loetstellen/Draehte unten
    xy0 = PB_Y0 + 0.5
    for i in range(2):   # Widerstaende 1/4 W liegend, Rastermass 10,16
        d["Widerstand_%d" % (i + 1)] = cq.Workplane("YZ").circle(1.25).extrude(6.5).translate((PB_X0 + 2.3 + i * 11, PB_Y1 - 2.5, z + PB_T + 1.25))
    zx = z + PB_T + 2.5   # XIAO auf Stiftleiste: Platine + Leiste + XIAO + USB-C = 9,0 mm
    d["XIAO_ESP32C3"] = box(PB_X0 + 0.6, xy0, zx, PB_X0 + 21.6, xy0 + 17.5, zx + 1.0).union(
        box(PB_X0 + 0.2, xy0 + 4.5, zx + 1.0, PB_X0 + 7.2, xy0 + 13, z + 9.0))
    usb = cq.Workplane("YZ").circle(USB_D / 2).extrude(12).translate((WALL - 1, USB_Y, USB_Z))
    usb = usb.intersect(box(-5, USB_Y - 6, USB_Z - USB_FL / 2, 20, USB_Y + 6, USB_Z + USB_FL / 2))
    usb = usb.union(cq.Workplane("YZ").circle(6.5).extrude(1.5).translate((-1.5, USB_Y, USB_Z)))
    usb = usb.union(cq.Workplane("YZ").polygon(6, USB_MUTTER).extrude(2.5).translate((WALL + 0.2, USB_Y, USB_Z)))
    d["USB-C-Buchse"] = usb
    d["Wippschalter"] = box(SW_X - SW_KOERPER[0] / 2, W / 2 - SW_TIEF, SW_Z - SW_KOERPER[1] / 2, SW_X + SW_KOERPER[0] / 2, W / 2, SW_Z + SW_KOERPER[1] / 2).union(
        box(SW_X - SW_RAHMEN[0] / 2, W / 2, SW_Z - SW_RAHMEN[1] / 2, SW_X + SW_RAHMEN[0] / 2, W / 2 + 2.3, SW_Z + SW_RAHMEN[1] / 2))
    d["Akku"] = box(AK_X0, -AK_W / 2, FLOOR, AK_X0 + AK_L, AK_W / 2, FLOOR + AK_T)
    d["Taster_K12"] = cyl(BTN_X, 0, ZR + TL - 12.6, ZR + TL + 2.5, 6.0).union(
        cq.Workplane().polygon(6, 18.5).extrude(2.5).translate((BTN_X, 0, ZR - 2.5)))
    zt = ZR + D_UP   # Glas-Oberkante
    d["Display"] = box(D_X0, -D_W / 2, zt - D_T, D_X0 + D_L, D_W / 2, zt - 1.8).union(
        box(GLAS_X0, -GLAS_Y, zt - 1.8, GLAS_X1, GLAS_Y, zt))
    for dx in (2.625, 2.625 + 41.75):
        for dy in (-14.5, 14.5):
            d["Display"] = d["Display"].cut(cyl(D_X0 + dx, dy, 0, 30, 1.5))
    d["GY-87"] = box(GY_X0 + 0.2, -8.65, FLOOR, GY_X0 + 22.0, 8.65, FLOOR + 1.2).cut(cyl(GY_HOLE[0], GY_HOLE[1], 0, 9, 1.75)).union(
        box(GY_X0 + 1, 8.65 - 2.5, FLOOR + 1.2, GY_X0 + 21, 8.65 - 0.5, FLOOR + 2.4))   # Loetstellen der Pinleiste
    d["Huelse_3-8_auf_1-4"] = cyl(NUT_X, 0, 0, 9.0, 4.75).cut(cyl(NUT_X, 0, -1, 10, 3.2))
    d["Schnellwechselplatte"] = box(NUT_X - 19.1, -19.9, -10.0, NUT_X + 19.1, 19.9, 0).union(cyl(NUT_X, 0, -2, 8.5, 3.15))
    return d

if __name__ == "__main__":
    out = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(out, exist_ok=True)
    geh, deckel, filt, pfeil = base(), lid(), filter_body(), pfeil_body()
    parts = {"1_Gehaeuse_PETG": geh, "2_Deckel_PETG": deckel, "2_Rotfilter_rot-transparent": filt, "2_Pfeil_Farbe": pfeil}
    for n, p in parts.items():
        print(n, "Volumen %.2f cm3" % (p.val().Volume() / 1000))
    # Nur STEP-Dateien. Deckel und Rotfilter zusammen in EINER Datei (zwei Koerper, fuer den Zweifarbdruck)
    cq.exporters.export(geh, os.path.join(out, "1_Gehaeuse_PETG.step"))
    dk = cq.Assembly(name="2_Deckel_mit_Rotfilter")
    dk.add(deckel, name="Deckel_PETG", color=cq.Color("orange"))
    dk.add(filt, name="Rotfilter_rot-transparent", color=cq.Color("red"))
    dk.add(pfeil, name="Pfeil_Farbe", color=cq.Color("white"))
    dk.export(os.path.join(out, "2_Deckel_mit_Rotfilter.step"))
    asm = cq.Assembly(name="0_Zusammenbau")
    cols = {"1_Gehaeuse_PETG": "gray", "2_Deckel_PETG": "orange", "2_Rotfilter_rot-transparent": "red", "2_Pfeil_Farbe": "white"}
    for n, p in parts.items(): asm.add(p, name=n, color=cq.Color(cols[n]))
    dm = dummies()
    for n, p in dm.items(): asm.add(p, name=n, color=cq.Color("green"))
    asm.export(os.path.join(out, "0_Zusammenbau.step"))
    if "--pruefen" in sys.argv:   # Kollisionspruefung (nur Info)
        teile = dict(parts); teile.update(dm)
        namen = list(teile)
        for i in range(len(namen)):
            for j in range(i + 1, len(namen)):
                a, b2 = namen[i], namen[j]
                if {a, b2} <= {"Huelse_3-8_auf_1-4", "Schnellwechselplatte", "1_Gehaeuse_PETG"}: continue
                if {a, b2} == {"Taster_K12", "2_Deckel_PETG"}: continue
                try:
                    v = teile[a].intersect(teile[b2]).val().Volume()
                except Exception:
                    continue
                if v > 0.5: print("Ueberschneidung %s / %s: %.1f mm3" % (a, b2, v))
