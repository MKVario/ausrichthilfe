# Ausrichthilfe für den MSM Nomad

Kleines Kästchen (105 x 40 x 30 mm, ca. 65 g mit Akku), das beim Aufbau anzeigt, wie weit Azimut (wahrer Süden) und Polhöhe noch danebenliegen. Damit steht die Wiege schon auf etwa 1–2° genau, bevor du in den Polsucher schaust. Die Feinausrichtung auf Sigma Octantis machst du wie gewohnt mit dem Polsucher.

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

## Teileliste (alles da)

| Teil | Hinweis |
|---|---|
| Seeed **XIAO ESP32C3** mit Klebeantenne (U.FL) | Rechner, Bluetooth/WLAN, **lädt den Akku selbst** (über 5V-Pin) |
| **GY-87** (HW-290): MPU6050 + Kompass + BMP180 | Neigung, Kompass, Temperatur/Luftdruck |
| Display 1,5" SH1107 128x128 (GERUI), 4 Pins | wird durch den eingedruckten Filter rot |
| LiPo 1S 300 mAh, 33 x 19,3 x 5,7 mm | reicht für mehrere Nächte |
| Wippschalter, Rahmen 21 x 14,8 mm, Körper 19,8 x 12,2 mm (Loch 20,0 x 12,4), 11,5 mm tief, mit Lötfahnen 19,6 mm | Ein/Aus, in der rechten Seitenwand hinten |
| USB-C-Einbaubuchse rund (10,6 mm, 2 Flächen 9,4 mm), Mutter 15,5 mm, 2 Drähte | Laden, in der Rückwand |
| Taster **K12-TE** Edelstahl (M12) | Bedienung, im Deckel hinten |
| Lochrasterplatine 2,54 mm, 1,6 mm dick, bis **30,5 x 27 mm** | XIAO und die 2 Widerstände; mit Lötstellen unten und XIAO höchstens 12 mm dick. Liegt hinten, lange Seite in Gehäuselänge |
| 2x Widerstand 100 kΩ | Akkuspannung messen |
| 4x Einschmelzmutter M2 (Messing, 4 mm lang); 2x Schraube **M2 x 6** (hinten) und 2x **M2 x 10 Linsenkopf** (vorn, durch die Display-Platine), alle **Kunststoff oder Messing** | Deckel, vorne hält es auch das Display |
| Messing-Reduzierhülse 3/8" → 1/4" | Stativgewinde unten im Gehäuse |
| Schnellwechselplatte 38 x 40 x 10 mm mit 1/4"-Schraube | damit klemmt das Gerät in der Wiege wie der Nomad |
| dünne Litze, Heißkleber, dünnes doppelseitiges Klebeband | |

**Möglichst kein Stahl in der Nähe des Sensors:** Messing- oder A2-Schrauben, Messinghülse. Der Edelstahl-Taster sitzt über 50 mm vom Kompass weg. Die Stahlschraube der Schnellwechselplatte sitzt am USB-Ende. Was fest im Gerät sitzt, rechnet die Kalibrierung heraus. **Darum erst alles einbauen und zuschrauben (auch die Platte), dann kalibrieren.**

## Druck (PETG, Bambu H2C)

Alle Teile gibt es nur als **STEP-Datei** (Bambu Studio und Fusion 360 öffnen sie direkt).

| Datei | Lage auf dem Bett | Hinweis |
|---|---|---|
| 1_Gehaeuse_PETG.step | Boden aufs Bett | keine Stützen |
| 2_Deckel_mit_Rotfilter.step | **Oberseite aufs Bett** (Pfeil-Gravur unten) | eine Datei mit zwei Körpern: Deckel + Rotfilter, zwei Farben (siehe unten) |
| 0_Zusammenbau.step | | nur zum Anschauen (grün = Bauteile) |

0,4-mm-Düse, 0,2 mm Schichten, 3 Wände, 15 % Füllung. Der Boden des Gehäuses muss plan sein, also kein Elefantenfuß (die 0,5-mm-Fase unten hilft). Gehäuse außen 105 x 40 x 30 mm.

### Deckel mit eingedrucktem Rotfilter (zwei Farben)

Der Filter ist ein eigener Körper in derselben Datei. Er ist 0,4 mm dick und bildet die oberste Schicht im Display-Fenster (1 mm breiter als das Fenster). Darunter hat der Deckel eine Tasche für das Displayglas, so liegt das Glas direkt am Filter an.

1. `2_Deckel_mit_Rotfilter.step` in Bambu Studio öffnen. Die Frage „Als ein Objekt mit mehreren Teilen laden?“ mit **Ja** beantworten. Dann sitzen beide Körper genau richtig zueinander.
2. Links in der Objektliste dem Teil „Rotfilter_rot-transparent“ das **rote transluzente PETG** zuweisen, dem „Deckel_PETG“ dein normales (am besten schwarzes) PETG.
3. Objekt markieren, „Auf Fläche legen“ (Taste F) und die **Oberseite** (die mit der Pfeil-Gravur) anklicken, damit sie unten liegt. Der Filter ist dann ganz unten.
4. Auf die **glatte Druckplatte** (Smooth PEI), dann wird der Filter außen glänzend und klar.
5. Unter Qualität/Stärke „Muster obere/untere Fläche“ = **Konzentrisch**, dann sieht man keine Zickzack-Linien. Flussrate 100–105 %.
6. Spülturm/Prime-Tower an lassen (Farbwechsel).

**Test:** Display einschalten, im Dunkeln anschauen. Es darf nirgends weißes Licht durchkommen. Ist die Schrift zu blass, die Filterdicke im Generator (`FILT_T`) auf 0,6 mm stellen, ist sie zu hell, auf 0,8 mm.

## Verdrahtung

![Schaltplan](gehaeuse/Schaltplan.png)

- I2C: **SDA = D4 (GPIO6), SCL = D5 (GPIO7)**, Display und GY-87 parallel. Display VCC an **3V3** (nicht an 5V: der 5V-Pin hat nur Strom, wenn USB steckt, am Akku bliebe das Display dunkel), GY-87 an den Pin **3.3V** (nicht VCC_IN). Alle GND zusammen.
- Taster: D3 (GPIO5) → Taster → GND.
- Akku: **Stecker abschneiden.** Plus (rot) → Wippschalter → Pad **BAT+** unten am XIAO. Minus (schwarz) → Pad **BAT−**. Die Pads sind auf der Unterseite, darum **zuerst** die zwei Drähte an den XIAO löten, dann den XIAO auf die Lochrasterplatine.
- Akkuspannung: hinter dem Schalter 100 kΩ nach D1 (GPIO3), von D1 100 kΩ nach GND (beides auf der Lochrasterplatine).
- **USB-C-Einbaubuchse:** Plus (rot) an **5V** des XIAO, Minus an **GND**. Sie hat nur 2 Drähte, also nur Strom.
- **Laden:** Schalter auf **EIN** und Kabel in die Buchse hinten. Bei AUS ist der Akku abgetrennt.
- **Firmware:** das erste Mal **vor dem Einbau** direkt über den USB-C am XIAO aufspielen. Danach kommen Updates per WLAN (Menü „Handy verbinden“), dafür muss nichts aufgeschraubt werden.
- Antenne auf die U.FL-Buchse des XIAO drücken (klickt hörbar).

## Zusammenbau (Schritt für Schritt)

![Vorschau](gehaeuse/Vorschau.png)

So ist das Gehäuse aufgeteilt (von hinten nach vorn): hinten links die USB-C-Einbaubuchse, darüber auf zwei Leisten die Lochrasterplatine mit dem XIAO, rechts in der Seitenwand der Wippschalter. Darunter steckt die Messinghülse. In der Mitte am Boden der Akku, darüber im Deckel der Taster. Vorn unter dem Display liegt das GY-87, ganz vorn an der Nase (Pfeilspitze), möglichst weit weg von Akku und Taster.

1. **Einschmelzmuttern:** Die vier M2-Muttern mit dem Lötkolben (ca. 220 °C) gerade in die vier Säulen drücken, bis sie bündig sind (zwei hinter dem Taster, zwei vorn neben dem Sensor).
2. **Messinghülse:** von **unten** mit einem breiten Schlitzschraubendreher in das 8,3-mm-Loch eindrehen. Sie schneidet sich ihr Gewinde selbst. Bündig mit der Bodenfläche, ein Tropfen Sekundenkleber sichert sie. Darüber bleibt eine dünne Deckschicht, damit die 1/4"-Schraube nicht in die Elektronik sticht.
3. **USB-C-Einbaubuchse** von außen in das runde Loch hinten links stecken (die zwei Flächen oben und unten), innen die Mutter aufdrehen und festziehen. Die Kabel zeigen nach vorn und kommen durch den Schlitz nach oben.
4. **Lochrasterplatine** vorbereiten: Firmware zuerst über den USB-C am XIAO aufspielen und kurz testen. Dann die Akku-Drähte an BAT+/BAT− unten am XIAO löten (siehe Verdrahtung). XIAO auf seiner **Stiftleiste** auf die linke Seite der Platine löten (lange Seite an der Kante, Platine + Leiste + XIAO max. 9 mm hoch). Die zwei 100-kΩ-Widerstände **liegend** in die freien 2–3 Reihen rechts daneben, hintereinander (je 4 Löcher Abstand). Platine auf die zwei Leisten über der USB-Buchse legen (darunter sind gut 3 mm frei für Lötstellen und Drähte) (der XIAO-USB-Anschluss zeigt nach hinten, wird aber nicht mehr gebraucht) und mit zwei Punkten Heißkleber sichern.
5. **Wippschalter** von außen in den Ausschnitt der rechten Seitenwand (hinten) drücken, bis er einrastet. Die Wand ist dort innen auf 1,5 mm ausgedünnt, damit die Rastnasen greifen. Sitzt er zu stramm, das Loch innen mit einer Feile leicht nacharbeiten. Sitzt er locker, ein Tropfen Heißkleber innen. Plus vom Akku auf einen Anschluss, der Draht zu BAT+ auf den anderen.
6. **Akku** in das Fach in der Mitte am Boden legen (zwischen die Rippen), mit Klebeband fixieren. Die Drähte laufen durch den Kanal nach hinten.
7. **GY-87** vorn in den flachen Rahmen legen, Bauteilseite oben: **Pinleiste zur Seite** (dort ist der Rahmen offen), **Befestigungsloch vorn** über dem Kunststoff-Zapfen, der kleine **Y-Pfeil zeigt zur Nase**. Mit einem Punkt Heißkleber am Zapfen sichern. 4 Drähte (3.3V, GND, SCL, SDA) seitlich am Akku vorbei nach hinten. **Kein Metall** (keine Schraube) am Sensor!
   - Die Firmware ist darauf eingestellt (`GEH_X = v3(0, 1, 0)`). Liegt die Platine anders, diese Zeile anpassen: X-Pfeil zur Nase → `v3(1, 0, 0)`, X-Pfeil nach hinten → `v3(-1, 0, 0)`, Y-Pfeil nach hinten → `v3(0, -1, 0)`.
8. **Taster** von oben durch das 12,3-mm-Loch im Deckel stecken, von innen die Mutter (SW16) festziehen. Zwei Drähte (zu D3 und GND).
9. **Display** mit dem Glas nach oben in den Deckel legen (der Deckel liegt dabei verkehrt herum vor dir): Die 4 Kunststoff-Zapfen gehen durch die 4 Löcher der Display-Platine, **die Pins zeigen nach hinten zum Taster**. Das Glas sitzt in der Tasche im Deckel: **satt hineindrücken, bis es am Rotfilter anliegt**, dann auf jeden Zapfen einen Punkt Heißkleber. 4 Drähte an die Pins löten (VCC, GND, SCL, SDA).
10. **Antenne (40 x 20 mm):** innen an die **linke Seitenwand** in die flache Tasche kleben (zwischen Platine und Sensor, hinter der Schraubensäule). Kabel an der Wand entlang nach hinten, auf die U.FL-Buchse des XIAO drücken, bis sie klickt.
11. Alle Drähte auf der Lochrasterplatine verbinden (siehe Schaltplan). Kurz einschalten und testen, bevor der Deckel zugeht.
12. **Deckel schließen:** zuerst die Zunge an der Nase in den Schlitz schieben, dann hinten absenken und mit den vier M2-Schrauben festmachen. Die zwei vorderen gehen durch die vorderen Löcher der Display-Platine. Vorn **keine Stahlschrauben**, der Kompass sitzt direkt darunter.
13. **Schnellwechselplatte** unten in die Messinghülse schrauben und dranlassen.
14. **Erst jetzt kalibrieren** (siehe „Einmalig kalibrieren“). Alles, was magnetisch ist (Taster, Schrauben, Akku), sitzt dann an seinem endgültigen Platz und wird herausgerechnet.

## Firmware

Ordner `firmware/`: PlatformIO (`platformio.ini` + `src/main.cpp`) oder Arduino-IDE (`Ausrichthilfe/Ausrichthilfe.ino`, gleicher Code).

Arduino-IDE: Board **„XIAO_ESP32C3“**, Partition Scheme **„Minimal SPIFFS (1.9MB APP with OTA)“**, „USB CDC On Boot: Enabled“. ESP32-Paket (Espressif) **Version 3.3.x** (mit 4.0 nicht getestet). Bibliotheken über den Bibliotheksverwalter: **U8g2** (olikraus), **NimBLE-Arduino** (h2zero, Version 2.5.x) und **Adafruit BNO08x** (die braucht es zum Kompilieren auch ohne BNO085). Getestet: kompiliert und geflasht am 1.12.2026 (1,38 MB, 70 % des App-Speichers).

**Steht das Bild auf dem Kopf**, in der Zeile `U8G2_SH1107_128X128_F_HW_I2C u8g2(U8G2_R0, ...` das `U8G2_R0` durch `U8G2_R2` ersetzen (dreht um 180°).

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
- **Flatpanel:** steuert das Flatpanel per Bluetooth (Rot, Flat-Stufe, Lightpainting-Farben und Effekte). Zeigt zur Blende der Sternbilder die passende Flat-Stufe und Belichtungszeit (ISO 100) und stellt sie auf Knopfdruck ein. Braucht die neue Flatpanel-Firmware. Beide Geräte können gleichzeitig verbunden sein.

Die Firmware braucht dafür das Partitionsschema **„Minimal SPIFFS (1.9MB APP with OTA)“** (Arduino-IDE: Werkzeuge > Partition Scheme; PlatformIO ist schon eingestellt), sonst passt WLAN + Bluetooth nicht in den Speicher.

## Firmware-Update aus der App

Ab Firmware 4: In der App mit der Ausrichthilfe verbinden. Gibt es eine neuere Version, steht dort „Neue Firmware verfügbar“ mit dem Knopf **Update**. Am Gerät darf dabei kein Menü offen sein. Bricht die Übertragung ab, bleibt die bisherige Version drauf. Kalibrierung und Einstellungen bleiben erhalten. Neue Versionen bereitstellen: siehe `update/README.md`.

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

## Fernauslöser für die Nikon Z50 II

Menü → **Fernauslöser**. Das Gerät gibt sich per Bluetooth als Nikon-Fernbedienung ML-L7 aus. Solange dieses Menü offen ist, ist die Verbindung zur Handy-App getrennt.

**Einmal koppeln:** An der Kamera die Bluetooth-Verbindung zum Handy ausschalten, Flugmodus aus. Dann Netzwerkmenü → „Funkfernst.optionen (ML-L7)“ → „Funkfernsteuerung speichern“, während am Gerät das Menü Fernauslöser offen ist. Oben steht erst „Nicht gekoppelt“, dann „Verbunden“. Die Kamera merkt sich nur eine Fernbedienung.

**Einstellen:** kurz = nächster Punkt, lang = Punkt öffnen. Im geöffneten Punkt (Wert hell hinterlegt): kurz = Wert ändern, lang = fertig. Auf STARTEN: lang = Start.
- **Modus:** Einzelbild (jeder kurze Druck ein Bild), Bild an Bild, Intervall (mit Pause).
- **Belichtung:** genau wie an der Kamera einstellen (Modus M, Fokus MF). Die Kamera meldet das Ende der Aufnahme nicht, darum muss das Gerät die Zeit kennen. Kürzer als 1 s: „1 s“ wählen.
- **Pause, Anzahl** (bis „endlos“), **Start in, Display aus** (10 s bis 5 min oder nie).
- **Flatpanel:** „aus“ oder die Leuchtdauer (0,3 bis 5 s). Dann leuchtet das LED-Flatpanel bei jedem Bild einmal kurz auf, etwa eine halbe Sekunde nach dem Start der Aufnahme, und geht wieder aus. Dazu kommen **Panel-Farbe** und **Panel-Licht** (Stufe 1 = am dunkelsten). Das Flatpanel verbindet sich von selbst, es darf dabei nicht mit der Handy-App verbunden sein. Nach dem Start steht auf dem Display „Flatpanel bereit“ oder „nicht da“.

**Während der Serie:** „12 von 30“, Restzeit für Bild und Serie, Akkustand. Ist das Display dunkel, weckt ein Druck es nur. Lang drücken stoppt die Serie, das laufende Bild macht die Kamera noch fertig. Bricht die Verbindung ab, wartet das Gerät und holt das Bild nach. Im Modus Einzelbild bleibt das Display an.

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

- Die Firmware kompiliert (ESP32-Paket 3.3.12) und ist auf den XIAO geflasht. Mit Sensoren und Display ist sie noch nicht getestet. Fehlermeldungen bitte schicken, die behebe ich.
- Auf manchen GY-87 sitzt ein **QMC5883L**-Klon statt HMC5883L. Die Firmware erkennt beide.
- Gehäuse ändern: `ausrichthilfe_generator.py` (CadQuery) mit Ausgabeordner aufrufen, erzeugt die STEP-Dateien.
