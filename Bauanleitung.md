# Ausrichthilfe für den MSM Nomad

Kleines Kästchen (92 x 44 x 24 mm, ca. 60–70 g mit Akku), das beim Aufbau anzeigt, wie weit Azimut (wahrer Süden) und Polhöhe noch danebenliegen. Damit steht die Wiege schon auf etwa 1–2° genau, bevor du in den Polsucher schaust. Die Feinausrichtung auf Sigma Octantis machst du wie gewohnt mit dem Polsucher.

![Vorschau](gehaeuse/Vorschau.png)

## So misst es

Das Gerät steckt mit der untergeschraubten Schnellwechselplatte **in der Klemme der Wiege** (dort, wo der Nomad sitzt). Ohne Platte kannst du es auch auf die Wiege legen oder auf deren 1/4"-Schraube drehen. **Wie herum es dort liegt, ist egal.** Die Firmware rechnet mit der Neigung der Platte: Die Fallrichtung der Platte ist die Polachse des Nomad. Aus Schwerkraft und Magnetfeld ergeben sich daraus Azimut und Polhöhe.

Warum vor dem Aufsetzen des Nomad: Im Nomad steckt ein Schrittmotor mit Magnet. Der verfälscht jeden Kompass in der Nähe. Darum erst ohne Nomad ausrichten, dann den Nomad aufsetzen und mit dem Polsucher fein nachstellen.

Die Missweisung ist pro Ort fest hinterlegt (WMM2025, Januar 2027). Im Kruger ändert sie sich von Nord nach Süd um 4,5°, darum gibt es jedes große Camp einzeln:

| Ort | Breite | Missweisung |
|---|---|---|
| Punda Maria | 22,7° S | −16,5° |
| Shingwedzi | 23,1° S | −17,3° |
| Letaba | 23,9° S | −18,5° |
| Olifants | 24,0° S | −18,8° |
| Satara | 24,4° S | −19,4° |
| Skukuza | 25,0° S | −20,3° |
| Lower Sabie | 25,1° S | −20,7° |
| Pretoriuskop | 25,2° S | −20,5° |
| Berg-en-Dal | 25,4° S | −21,0° |
| Wilderness/George | 34,0° S | −29,1° |
| Test Nord (Südwest-DE) | 49° N | +3,7° |
| Eigener Ort | vom Handy | automatisch (südl. Afrika) |

„Test Nord“ ist zum Ausprobieren daheim. Dann zeigt das Ziel nach Norden, und du kannst das Ergebnis mit dem Polarstern im Polsucher vergleichen. Wohnst du deutlich weiter nördlich, trägst du `lat` im Programm ein (Zeile `ORTE`).

## Einkaufsliste (ca. 12–15 €, ESP32-C3 SuperMini hast du schon)

| Teil | Hinweis | ca. € |
|---|---|---|
| ESP32-C3 SuperMini | wie beim Flatpanel | (3) |
| GY-521 (MPU6050) | Neigung | 3 |
| GY-273 / GY-271 (QMC5883L oder HMC5883L) | Kompass. Was drauf ist, erkennt die Firmware | 3,50 |
| OLED 0,96" 128x64 I2C (SSD1306), 4 Pins | weiß oder blau, wird rot gefiltert | 3–4 |
| TP4056-Lademodul **USB-C mit Schutzschaltung** (6 Pads: IN, B+, B−, OUT+, OUT−) | Laden des Akkus | 1 |
| LiPo 1S, 400–600 mAh, **max. 35 x 30 x 6 mm** (z. B. 503035) | reicht für viele Nächte (ca. 40 mA) | 4 |
| Schiebeschalter SS12D00 (Hebel 4 mm) | Ein/Aus | 0,20 |
| Taster 6 x 6 mm, **Höhe 5 mm** | Bedienung | 0,10 |
| 2x Widerstand 100 kΩ | Akkuspannung messen | |
| Messing-Reduzierhülse 3/8" → 1/4" (hast du) | Stativgewinde unten im Gehäuse | – |
| Schnellwechselplatte 38 x 40 x 10 mm mit 1/4"-Schraube (hast du) | damit klemmt das Gerät in der Wiege wie der Nomad | – |
| 2x Schraube M2 x 8, **Messing oder A2**, selbstschneidend | Deckel | |
| dünne Litze, doppelseitiges Klebeband (dünn, nicht Schaum) | | |
| optional: Stück rote Filterfolie oder rotes Acryl 0,8 mm | falls du kein rot-transparentes Filament hast | |

Statt GY-521 + GY-273 geht auch: **GY-87** (MPU6050 + Kompass auf einer Platine) oder **BNO085** (ca. 15–25 €, kalibriert den Kompass selbst). Beide passen ins Sensorfeld (max. 21 x 37 mm).

**Möglichst kein Stahl in der Nähe des Sensors:** Messing- oder A2-Schrauben, Messinghülse. Die Stahlschraube der Schnellwechselplatte sitzt am USB-Ende, ca. 55 mm vom Sensor weg. Weil sie fest am Gerät bleibt, rechnet die Kalibrierung sie heraus. **Darum die Platte vor dem Kalibrieren anschrauben und dranlassen.** Was fest im Gerät sitzt, rechnet die Kalibrierung zwar heraus, aber je weniger, desto stabiler.

## Druck (PETG, Bambu H2C)

| Datei | Lage auf dem Bett | Hinweis |
|---|---|---|
| 1_Gehaeuse_PETG | Boden aufs Bett | keine Stützen |
| 2_Deckel_PETG | **Oberseite aufs Bett** (Pfeil-Gravur unten) | keine Stützen |
| 3_Rotfilter_rot-transparent | flach | dein rotes transluzentes PETG, Einstellungen siehe unten |
| 0_Zusammenbau | | nur zum Anschauen (grün = Bauteile) |

0,4-mm-Düse, 0,2 mm Schichten, 3 Wände, 15 % Füllung. Der Boden des Gehäuses muss plan sein, also kein Elefantenfuß (die 0,5-mm-Fase unten hilft).

### Rotfilter aus rotem transluzentem PETG

Das weiße 1,5"-Display bleibt, der gedruckte Filter macht es rot. Damit es klar und gleichmäßig durchscheint:

- **Dicke 0,6–0,8 mm** (3–4 Schichten zu 0,2 mm). Dünner wird es fleckig, dicker zu dunkel. Wenn die Schrift zu blass ist, im Slicer auf 0,6 mm skalieren (nur Höhe).
- **100 % Füllung**, Füllmuster oben und unten **konzentrisch** (Bambu Studio: Qualität/Stärke, „Muster obere/untere Fläche“ = Konzentrisch). Dann sieht man keine Zickzack-Linien vor dem Display.
- Linienbreite 0,42 mm und **Flussrate 100–105 %**, damit keine Lücken zwischen den Bahnen bleiben (Lücken lassen weißes Licht durch).
- **Auf die glatte Druckplatte** (Smooth PEI oder Glas), dann wird die Unterseite glänzend und klar. Diese Seite kommt zum Betrachter.
- Langsam drucken (Außenwand/Füllung ca. 50 mm/s), Kühlung eher wenig (30–50 %), Düse ca. 240 °C: Das PETG verschmilzt besser und wird durchsichtiger.
- **Test:** Filter auf das leuchtende Display legen, im Dunkeln anschauen. Es darf nirgends weißes Licht durchkommen. Wenn doch: eine Schicht dicker.

Die Maße passen zum Display-Fenster. Weil das Gehäuse für das 1,5"-Display (SH1107) ohnehin noch umgebaut wird, passe ich den Filter dann mit an (ca. 36 x 30 mm Sichtfeld).

## Verdrahtung

![Schaltplan](gehaeuse/Schaltplan.png)

- I2C: **SDA = GPIO6, SCL = GPIO7**, alle Module parallel (OLED, GY-521, GY-273), VCC an **3V3**.
- Taster: GPIO5 → Taster → GND.
- Akku: LiPo an B+/B− des TP4056. OUT+ → Schiebeschalter → **5V** des ESP32. OUT− → GND.
- Akkuspannung: hinter dem Schalter 100 kΩ nach GPIO3, von GPIO3 100 kΩ nach GND.
- Rote Power-LED des ESP32 mit schwarzem Klebeband oder Lack abdecken. Die blaue LED (GPIO8) schaltet die Firmware aus.
- **Zum Flashen über den USB-C des ESP32 den Schiebeschalter ausschalten.**

## Zusammenbau

1. Messing-Reduzierhülse von **unten** mit einem breiten Schlitzschraubendreher in das 8,3-mm-Loch eindrehen (die Ablage ist dort massiv, die Hülse schneidet sich ihr 3/8"-Gewinde selbst), bis sie bündig oder knapp unter der Bodenfläche sitzt. Ein Tropfen Sekundenkleber sichert sie. Dann die Schnellwechselplatte mit ihrer 1/4"-Schraube darunterschrauben. Die Platte darf beliebig verdreht sitzen, das stört die Messung nicht.
2. ESP32 (links, USB-C an die Wand) und TP4056 (rechts) mit dünnem Klebeband auf die Ablage kleben, beide USB-C-Buchsen bündig an die Öffnungen.
3. Akku ins Mittelfeld kleben, Schalter innen an den Schlitz in der Seitenwand kleben (Heißkleber an den Seiten, Hebel muss frei laufen).
4. **Sensoren** auf die erhöhte Fläche an der Nase (Pfeilspitze), **satt und flach** mit dünnem Klebeband:
   - GY-521: Bauteilseite oben, **X-Pfeil zur Nase**.
   - GY-273 daneben, ebenfalls Bauteilseite oben. Die Ausrichtung des Kompasses ist egal, die Firmware erkennt seine Achsen bei der Kalibrierung selbst.
5. Rotfilter in die flache Tasche unter dem Fenster legen, OLED mit dem Glas nach oben darauf in den Rahmen drücken (Pins zur offenen Rahmenseite), mit zwei Punkten Heißkleber sichern.
6. Taster in seinen Halter unter dem Deckel kleben, Stößel durch das Loch (sitzt 0,5 mm versenkt, damit er im Rucksack nicht gedrückt wird).
7. Deckel: zuerst die Zunge an der Nase in den Schlitz schieben, dann absenken und mit den zwei M2-Schrauben festmachen.

## Firmware

Ordner `firmware/`: PlatformIO (`platformio.ini` + `src/main.cpp`) oder Arduino-IDE (`Ausrichthilfe/Ausrichthilfe.ino`, gleicher Code).

Arduino-IDE: Board „ESP32C3 Dev Module“, „USB CDC On Boot: Enabled“. Bibliotheken über den Bibliotheksverwalter: **U8g2** (olikraus) und **Adafruit BNO08x** (die braucht es zum Kompilieren auch ohne BNO085).

Display-Typ oben bei `OLED_TYP` wählen: 0 = 0,96" SSD1306, 1 = 1,3" SH1106, 2 = 1,5" SH1107 128x128 (voreingestellt, große Ziffern).

## Handy-App (Bluetooth): GPS-Position, Uhrzeit, Live-Anzeige

Ordner `app/`: Browser-App für Chrome auf Android (wie beim Vario-Projekt über GitHub Pages, dann „Zum Startbildschirm hinzufügen“). Sie funktioniert danach offline.
Oben wählst du den **Standort** (GPS vom Handy oder ein fester Ort). Alle Bereiche rechnen damit. Im südlichen Afrika zeigt die App immer Südafrika-Zeit.

- **Ausrichten:** Verbinden → Gerät „Ausrichthilfe“ wählen, die Uhrzeit wird sofort übertragen. „Standort ans Gerät senden“ stellt das Gerät auf den Standort oben ein. Live-Abweichung von Azimut und Polhöhe mit Pfeilen, Akkustand des Geräts (oben rechts, Warnung unter 15 %), Zielliste für die Anzeige ZIEL.
- **Polsucher:** zeigt, wo Sigma Octantis (Süden) oder Polaris (Norden) im Polsucher-Kreis stehen muss, als Uhrzeit („auf 9:37 Uhr“). Ersetzt PS Align Pro. Einmal bei Tag prüfen, ob dein Polsucher das Bild auf den Kopf stellt, und das Häkchen passend setzen.
- **Nacht:** Sonnenuntergang, richtig dunkel ab/bis, Mondauf- und -untergang, Mondphase, die mondfreie dunkle Zeit und das beste Zeitfenster für ein Ziel, mit Höhenkurve. Darunter die **Bewölkung** je Stunde (Vorhersage von Open-Meteo, mit Tau- und Windwarnung) und die klaren, dunklen Stunden ohne Mond. Die Vorhersage braucht Internet, die zuletzt geladene bleibt aber gespeichert, also im Camp mit WLAN aktualisieren. Ganz unten die nächsten 14 Nächte im Überblick, mit Wolken-Mittel, soweit die Vorhersage reicht (ca. 7 Tage).
- **Belichtung:** Objektiv, Brennweite, Blende, Ziel und Einnord-Genauigkeit wählen. Zeigt Startwert und Höchstwert mit Nomad, die NPF- und 500er-Regel ohne Nomad, ISO und wie viele Bilder du für die gewünschte Gesamtzeit brauchst. Mit einem Tipp ins Logbuch übernehmen.
- **Temperatur und Luftdruck** (Barometer BMP180 auf dem GY-87) stehen unter dem Akku. Die Temperatur wird beim Logbuch-Eintrag automatisch eingetragen, so findest du später passende Darks. Sie wird im Gehäuse gemessen und liegt darum etwas über der Außentemperatur. Der Luftdruck-Trend über 3 Stunden ist eine einfache Wetterwarnung: Fällt er um 3 hPa oder mehr, kommen oft Wolken. Den Trend gibt es nach etwa 40 Minuten Laufzeit. Feuchte misst der BMP180 nicht, eine Tauwarnung gibt es also nicht.
- **Checkliste:** Packen, Aufbau, Kamera, Ende der Nacht zum Abhaken. Bleibt gespeichert, „Neue Nacht“ entfernt alle Haken.
- **Logbuch:** pro Aufnahme Ziel, Ort, Brennweite, Blende, Zeit, ISO, Anzahl, Darks/Flats, Notiz. Bleibt auf dem Handy. „Als Tabelle teilen“ gibt eine CSV-Datei für Excel/Google Tabellen, „Sicherung“ eine Datei zum Ablegen in Google Drive, die du mit „Sicherung einspielen“ wieder laden kannst.
- **Flatpanel:** steuert das Flatpanel per Bluetooth (Rot, Flat-Stufe, Lightpainting-Farben und Effekte). Braucht die neue Flatpanel-Firmware. Beide Geräte können gleichzeitig verbunden sein.

Die Firmware braucht dafür das Partitionsschema **„Minimal SPIFFS (1.9MB APP with OTA)“** (Arduino-IDE: Werkzeuge > Partition Scheme; PlatformIO ist schon eingestellt), sonst passt WLAN + Bluetooth nicht in den Speicher.

## Handy verbinden per WLAN: Firmware-Update (und Uhrzeit/Ort von Hand)

Taste lang → Menü → **Handy verbinden**. Handy ins WLAN **Ausrichthilfe** (Passwort `sternenhimmel`, änderbar oben im Programm), im Browser **192.168.4.1** öffnen. Taste am Gerät = fertig.

- **Uhrzeit:** wird beim Öffnen der Seite automatisch übernommen. Sie ist nur für die Anzeige ZIEL nötig und geht beim Ausschalten verloren (kein Uhrenbaustein). Also pro Nacht einmal verbinden, wenn du ZIEL nutzen willst.
- **Standort:** Breite und Länge eintippen, dann „Als Eigener Ort speichern“. Die Zahlen bekommst du z. B. aus Google Maps, wenn du lange auf deinen Punkt drückst (funktioniert auch offline mit heruntergeladener Karte). Der Knopf „Standort vom Handy“ klappt meist nicht, weil die Browser das GPS nur über HTTPS herausgeben. Im südlichen Afrika rechnet das Gerät Missweisung und Feldstärke selbst aus (Näherung an WMM2025, unter 0,6° Fehler). Anderswo trägst du die Missweisung von Hand ein. Danach ist „Eigener Ort“ ausgewählt, und das Ziel für die Polhöhe ist genau deine Breite. Das lohnt sich im Kruger: Der Park reicht von 22,3° bis 25,5° Süd.
- **Firmware-Update:** In der Arduino-IDE **Sketch > Kompilierte Binärdatei exportieren** wählen und die `.bin` (nicht „merged“/„bootloader“) auf der Seite hochladen. Danach startet das Gerät neu, Kalibrierung und Einstellungen bleiben erhalten. Die allererste Firmware muss einmal per USB drauf.

Das WLAN ist nur in diesem Menüpunkt an, sonst ist der Funk aus.

## Anzeige ZIEL (Objekt finden)

Menü → **Ziel** wählt: Große und Kleine Magellansche Wolke, Carina-Nebel, Kreuz des Südens, Omega Centauri, 47 Tucanae, Orionnebel, Milchstraßenzentrum, Sigma Octantis, Polarstern. Die Anzeige ZIEL (Taste kurz, nach ACHSE) zeigt dann mit Pfeilen, wohin die **Pfeilspitze des Gehäuses** noch schwenken muss. Hältst du das Gerät parallel zum Objektiv (oder legst es auf die Kamera), findest du damit das Objekt. Genauigkeit ca. 1–2°, das reicht bei 50 mm (Bildfeld ca. 27 x 18°) locker und bei 250 mm (5 x 3,5°) meist. Liegt das Objekt unter dem Horizont, steht das dort.

Wichtig: Auf der Wiege liegend misst das Gerät nur die Polachse, nicht die Kamera. Für ZIEL muss es an der Kamera bzw. am Objektiv anliegen, und Metall (Kamera, Objektiv) stört den Kompass etwas. Vorher kurz prüfen, ob „STOERFELD?“ erscheint.

## Bedienung

Ein Taster: **kurz** = nächste Anzeige (LIBELLE → PLATTE → ACHSE → ZIEL → INFO), **lang (1 s)** = Menü. Im Menü: kurz = weiter, lang = auswählen.

Hauptanzeige: oben die Azimut-Abweichung, unten die Polhöhe. Rechts klein Ist- und Sollwert.
- **◀ / ▶**: Wiege nach links bzw. rechts drehen (du stehst hinter dem Tracker und schaust Richtung Pol).
- **▲ / ▼**: Polhöhe höher bzw. tiefer stellen.
- **OK**: besser als 0,3°.
- **STOERFELD?** blinkt: Feldstärke oder Inklination passt nicht zum Ort. Dann ist Metall in der Nähe (Stativ, Auto, Nomad), oder die Kalibrierung stimmt nicht mehr.

Anzeige **ACHSE**: Hier zeigt die Pfeilspitze auf dem Deckel selbst zum Pol, etwa wenn du das Gerät an eine Kante anlegst. Für die Wiege nimmst du PLATTE.

## Anzeige LIBELLE (Stativ leveln)

Startanzeige. Gerät flach (Deckel oben) auf die Nivellierbasis legen, also noch ohne Wiege, oder auf die auf 0° gestellte Wiege. Die Blase wandert wie bei einer Dosenlibelle zur hohen Seite, der kleine Kreis entspricht 1°, der Rand 5°. Daneben steht die Neigung längs (Richtung Pfeilspitze) und quer. Unter 0,2° wird die Blase voll und es erscheint „OK“. Genauer als die Blasenlibelle am Stativ, sofern „6 Seiten“ und „Lage 180“ kalibriert sind. Dann Taste kurz → PLATTE.

## Einmalig kalibrieren (daheim, Menü)

Reihenfolge einhalten, alles wird dauerhaft gespeichert:

1. **6 Seiten (Neigung):** Gerät nacheinander ruhig auf alle 6 Seiten legen (Tisch muss nicht genau waagrecht sein). Jede erkannte Seite bekommt einen Stern. Gleicht die Fehler des Beschleunigungssensors aus (sonst bis 3° Fehler).
2. **Kompass kal.:** weg von Metall (nicht am Schreibtisch mit PC, besser draußen oder mitten im Raum). Gerät 30–60 s langsam in **alle** Richtungen drehen, auch kopfüber, bis „Oktanten 8/8“ und mindestens 150 Punkte, dann Taste. Danach siehst du Feldstärke, Inklination und ob die Achsen „eindeutig“ erkannt wurden. Bei „UNSICHER“ noch einmal mit mehr Drehen.
3. **Lage 180 Grad:** Gerät mit dem Deckel nach oben auf eine feste Fläche legen, Taste. Dann um 180° drehen, an dieselbe Stelle legen, Taste. So weiß die Firmware, wie schief der Sensor im Gehäuse klebt.

Danach unter INFO prüfen: Inklination daheim ca. +65°, Feld ca. 49 µT.

**In Südafrika:** Ort im Menü wählen, dann einmal **Kompass kal.** wiederholen (30 s Drehen reicht). Das Erdfeld ist dort nur etwa halb so stark, darum lohnt sich das. 6 Seiten und Lage bleiben gültig.

## Am Stativ

1. Stativ aufstellen, Nivellierbasis waagrecht, Wiege grob nach Süden und auf die Breite stellen. **Noch ohne Nomad.**
2. Gerät mit der Schnellwechselplatte in die Klemme der Wiege setzen (oder auflegen), Anzeige PLATTE.
3. Wiege drehen, bis AZ „OK“ zeigt, dann die Polhöhe, bis HÖHE „OK“ zeigt.
4. Prüfen (nur wenn aufgelegt statt geklemmt): Gerät auf der Platte um 90° drehen. Die Werte sollen gleich bleiben (±0,5°). Springen sie, ist Metall nah (Stativschrauben, Nivellierbasis): dann Gerät auf der Platte möglichst weit nach außen legen und mehrere Lagen mitteln.
5. Gerät weg, Nomad drauf, Feinausrichtung mit dem Polsucher.

Genauigkeit realistisch: 1–2° im Azimut, ca. 0,3° in der Höhe. Das reicht, damit Sigma Octantis im Gesichtsfeld des Polsuchers liegt, und bei 16–50 mm für kurze Belichtungen schon ohne Polsucher.

## Hinweise

- Die Firmware ist **noch nicht auf echter Hardware getestet** und konnte hier nicht kompiliert werden (der Download der ESP32-Werkzeuge war gesperrt). Meldungen vom ersten Kompilieren bitte schicken, die behebe ich.
- Neue GY-273 haben oft einen **QMC5883P** (Adresse 0x2C) statt QMC5883L/HMC5883L. Den kann die Firmware auch.
- Gehäuse ändern: `ausrichthilfe_generator.py` (CadQuery) mit Ausgabeordner aufrufen, erzeugt STL + STEP.
