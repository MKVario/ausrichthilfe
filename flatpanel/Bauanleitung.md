# LED-Flatpanel / Arbeitsleuchte / Lightpainting (3 in 1)

Rundes Panel, Ø 125 mm, 60 mm tief, ca. 130-150 g mit Elektronik. Steckt vorne auf der 50-250-Blende (ab50mm) oder mit Adapter auf der langen 16-50-Blende (ab35mm). Für Stativ, Ast oder Rucksack: 1/4"-Gewinde hinten in der Mitte und zwei Ösen für ein 20-mm-Klettband.

## Teile (nur STEP, für Fusion 360 / Bambu Studio)
| Datei | Material | Druckausrichtung | Hinweis |
|---|---|---|---|
| 1_Gehaeuse_PETG | PETG, am besten weiß (innen soll es hell sein) | Vorderseite (Steckhülse) aufs Bett | 45°-Fase, keine Stützen |
| 2_LED-Traeger_weiss | weiß (PETG oder das matte PLA) | Flansch aufs Bett | trägt die 12 LEDs, keine Stützen |
| 3_Streuscheibe_weiss_1mm | **weißes PETG** | flach | glatte Platte, Bügeln "alle massiven Schichten", 100 % konzentrisch |
| 4_Rueckwand_weiss_PLA | weißes mattes PLA | flach, Innenseite aufs Bett | Texturplatte macht die Innenseite schön matt |
| 5_Deckel_PETG | PETG, beliebige Farbe | Deckelplatte aufs Bett | Ösen und Ohren sind stützenfrei |
| 6_Adapter_16-50mm_PETG | PETG | breite Seite aufs Bett | nur für die lange 16-50-Blende |
| 0_Zusammenbau | | | nur zum Anschauen |

Einstellungen wie bei den Blenden: 0,4-mm-Düse, 0,2 mm Schichten, 3 Wände, 15 % Füllung, keine Stützen. Die Streuscheibe 100 % massiv.

## Einkaufsliste (ca. 8 €, NeoPixel hast du)
- ESP32-C3 SuperMini (USB-C), ca. 3 €
- 6x6-mm-Taster, Stößelhöhe 7 mm
- Widerstand 330 Ω, Elko 1000 µF (hast du; liegt im Deckel in zwei Sätteln, bis Ø 10,5 x 22 mm)
- 1/4"-20-Sechskantmutter (SW 11,1 mm), 3 Schrauben M3 x 10 (selbstschneidend oder normale M3, die schneiden sich in PETG ihr Gewinde)
- Klettband 20 mm, dünne Litze

## LEDs (12 einzelne NeoPixel, Ø 10 mm, Pads hinten)
Die LEDs sitzen auf dem **LED-Träger** (2_LED-Traeger_weiss): innen rund, außen ein 12-Eck. Jede Facette hat eine Tasche für eine Platine (Ø 10,4 mm, 0,6 mm tief, darunter Platz für die Lötstellen). Die LEDs leuchten **nach außen** gegen die weiße Gehäusewand, nicht zur Mitte. So kann keine LED direkt auf die Streuscheibe scheinen.

**Drahtkanäle:** drei Kanäle rundherum (1 mm breit, 1,4 mm tief, 3 mm Abstand, also 2 mm Kunststoffsteg zwischen zwei blanken Drähten). Von vorne (Streuscheibe) nach hinten: **5V, Daten, GND**. Ansicht: Vorschau_LED-Traeger.png.

So verdrahtest du (0,8er Klingeldraht, blank):
1. Drei Drähte, je ca. 45 cm, in die Kanäle legen und an den Ecken leicht knicken. So liegen sie im richtigen Abstand.
2. Wieder herausnehmen und die LEDs auf dem Tisch an die Drähte löten: 5V-Draht an beide 5V-Pads, GND-Draht an beide GND-Pads, Datendraht an DIN und DOUT. **Den Datendraht unter jeder LED zwischen DIN und DOUT durchtrennen** (sonst geht das Signal an der LED vorbei). Die Pfeilrichtung DIN → DOUT ist bei allen LEDs dieselbe.
3. Die fertige Kette in die Kanäle drücken, die Platinen sitzen in den Taschen. Jede LED mit einem kleinen Tropfen Kleber am Rand fixieren.
4. Die erste LED (DIN) gehört auf die Facette mit der Kerbe am oberen Rand. Diese Facette kommt unten neben das Kabelloch der Rückwand, die drei Drähte gehen von dort durch das Loch zum ESP32.
5. Vor dem Einbau mit dem ESP32 testen, ob alle 12 leuchten.

Nach dem Einbau prüfen: Von vorne durch die Öffnung darf man keine LED direkt sehen. Andere LED-Anzahl: `LED_N` im Generator und `NUM_LEDS` im Programm ändern.

## Zusammenbau
1. Streuscheibe von hinten ins Gehäuse legen (liegt an der Schulter an), LED-Träger darauf drücken (Presssitz; wackelt er, ein Streifen Klebeband um den Flansch).
2. NeoPixel einkleben und als Kette verlöten (Schaltplan.png), durch das Loch der Rückwand führen, Rückwand einsetzen.
3. 1/4"-Mutter von innen in den Sechskant im Deckel legen (die Rückwand hält sie später fest).
4. ESP32 in die Wiege legen (USB-C zeigt in den Ausschnitt), mit einem Tropfen Heißkleber fixieren. Taster in den Halter kleben.
5. Löten nach Schaltplan, Programm aufspielen, testen, Deckel mit 3 Schrauben anschrauben.

## Programm aufspielen
- **Arduino IDE:** Boardverwalter "esp32" von Espressif installieren, Board "ESP32C3 Dev Module", "USB CDC On Boot: Enabled", Bibliothek "FastLED" installieren, `firmware/FlatPanel/FlatPanel.ino` öffnen, **Werkzeuge > Partition Scheme > „Huge APP (3MB No OTA)“** wählen (WLAN und Bluetooth zusammen passen sonst nicht), hochladen. PlatformIO ist schon so eingestellt.
- **PlatformIO:** Ordner `firmware` öffnen, Upload.
- Klappt der Upload nicht: BOOT-Taste am Board halten, einstecken, loslassen.

## Bedienung (ein Taster)
| Drücken | Wirkung |
|---|---|
| kurz | Flat/Rot: heller, Lightpainting: nächste Farbe/Effekt |
| doppelt | Flat/Rot: dunkler, Lightpainting: Helligkeit wechseln |
| 1 s halten | nächster Modus: Rot → Flat → Lightpainting (blinkt 1/2/3 mal) |
| 3 s halten | aus / an |

Nach dem Einstecken startet es immer im roten Licht, dunkelste Stufe. Die letzte Flat-Stufe wird gespeichert.
Lightpainting: 9 feste Farben, dann Regenbogen-Verlauf, Blinken weiß (gestrichelte Linien beim Bewegen), Blinken bunt, Atmen, Stroboskop.

## Handysteuerung per Bluetooth (Ausrichthilfe-App)

In der Ausrichthilfe-App gibt es den Bereich **Flatpanel**: „Mit Flatpanel verbinden“ tippen, Gerät „Flatpanel“ wählen. Dann gehen Rot/Flat/Lightpainting, Helligkeit, Farben und Effekte direkt aus der App, ohne das WLAN am Handy zu wechseln. Die Ausrichthilfe kann gleichzeitig verbunden bleiben.

## Handysteuerung (WLAN, keine App)
- Das Panel macht ein eigenes WLAN auf: **Name "Flatpanel", Passwort "sternenhimmel"** (oben im Programm änderbar). Funktioniert ohne Internet, also auch im Busch.
- Mit dem Handy verbinden. Die Steuerseite öffnet sich meist von selbst, sonst im Browser **192.168.4.1** eingeben.
- Auf der Seite: Modus (Rot / Flat / Lightpainting), Helligkeit, Flat-Stufe, 9 Farbknöpfe, freier Farbwähler, Effekte (Regenbogen, Blinken, Atmen, Stroboskop), Effekt-Tempo und Blinklänge (für Strichlinien beim Lightpainting).
- Die Seite ist dunkelrot gehalten, damit sie die Dunkeladaption schont. Handy-Helligkeit trotzdem ganz runter.
- **"WLAN aus"** schaltet das Funkmodul ab und spart Strom. Nach dem nächsten Einstecken ist es wieder an. Der Taster funktioniert immer, auch ohne Handy.
- Das WLAN hat absichtlich wenig Sendeleistung (reicht für etwa 10 m). Das spart Strom und hilft bei den SuperMini-Boards, deren Antenne bei voller Leistung oft schlecht funktioniert.
- Das WLAN beeinflusst die Flats nicht.

## Flats aufnehmen
- Panel auf die Blende stecken, Modus Flat, Belichtung **1 s oder länger** (dann mittelt sich das PWM-Flimmern der LEDs heraus). Mechanischen Verschluss benutzen, nicht den elektronischen.
- Helligkeit so wählen, dass das Histogramm bei etwa 1/3 bis 1/2 liegt. Zu hell bei der dunkelsten Stufe: zweite Streuscheibe einlegen oder ein Blatt Papier davor.
- Weißabgleich: Liegen die Farbkanäle im Histogramm weit auseinander, oben im Programm `FLAT_R/G/B` anpassen.
- **Gleichmäßigkeit prüfen:** Ein Flat in PhotoPaint öffnen und den Kontrast stark hochziehen. Laut Lichtsimulation ist das Panel bis 80 mm Durchmesser auf etwa ±3 % gleichmäßig, ganz außen ca. 10 % dunkler. Das sieht das Objektiv nur in den äußersten Bildecken, und durch die Unschärfe verwischt es zusätzlich. Zeigt der Test einen hellen Ring oder Flecken, sag Bescheid.

## Powerbank-Hinweis
Im roten Licht braucht das Panel nur ca. 40-60 mA (mit WLAN ca. 100 mA). Manche Powerbanks schalten sich dann nach ein paar Sekunden ab. Vorher testen; viele Powerbanks haben einen "Kleinstrom-Modus" (oft zweimal kurz auf den Knopf drücken).

## Technik
- Die LEDs leuchten nicht auf die Streuscheibe, sondern gegen die weiße Wand. Weil sie nach außen zeigen, sieht keine LED die Streuscheibe direkt. Das Licht verteilt sich in der 35 mm tiefen weißen Kammer und kommt nur indirekt durch die Scheibe.
- Rechnerisch geprüft mit einer Lichtsimulation (Monte-Carlo, weiße Wände 85 %, Streuscheibe 40 % Durchlass). Varianten mit Kegel auf der Rückwand oder zweiter Streuscheibe im Lichtring waren schlechter.
- 3,3-V-Datensignal an 5-V-LEDs funktioniert fast immer. Flackern die LEDs: eine Diode (1N4148 / 1N5817) in die +5V-Leitung zu den LEDs, dann reicht das Signal sicher.
- Maße ändern: `flatpanel_generator.py` (Python + cadquery), erzeugt alle STEP-Dateien neu.

## Firmware-Update aus der App

Ab Firmware 2: In der App im Tab Flatpanel verbinden. Gibt es eine neuere Version, erscheint der Knopf **Update**. Während der Übertragung sind LEDs und WLAN aus, danach startet das Panel neu. Bricht die Übertragung ab, bleibt die bisherige Version drauf.
