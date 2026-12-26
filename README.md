# Ausrichthilfe

Kleines Gerät mit Kompass und Neigungssensor zum Einnorden einer Nachführung (MSM Nomad) auf der Südhalbkugel, dazu eine Handy-App.

**App öffnen:** https://mkvario.github.io/ausrichthilfe/ (Chrome auf Android, dann „Zum Startbildschirm hinzufügen“, danach geht sie offline)

![App](Vorschau_App.png)

## Was die App kann
- **Ausrichten:** Bluetooth zur Ausrichthilfe, Live-Anzeige Azimut und Polhöhe, GPS-Standort ans Gerät, Akku, Temperatur und Luftdruck-Trend, Zielliste
- **Polsucher:** wo Sigma Octantis (bzw. Polaris) im Polsucher stehen muss
- **Fokus:** heller Stern zum Scharfstellen, passend zu Ort, Uhrzeit und Ziel (Nord- und Südhimmel)
- **Nacht:** Dämmerung, Mond, mondfreie Zeit, Bewölkungsvorhersage, bestes Zeitfenster für ein Ziel, 14-Nächte-Übersicht
- **Belichtung:** NPF-Regel und Nachführzeit für die Nikon Z50 II
- **Checkliste**, **Logbuch** (Export als CSV/Sicherung), **Flatpanel** per Bluetooth
- **Spickzettel** für Südafrika

## Ordner
- Hauptordner: die App (GitHub Pages)
- `firmware/`: Firmware der Ausrichthilfe (ESP32-C3, PlatformIO oder Arduino-IDE)
- `gehaeuse/`: 3D-Druckteile (STL + STEP), Schaltplan. Das Gehäuse wird für XIAO ESP32C3, GY-87 und 1,5"-Display noch umgebaut.
- `flatpanel/`: Firmware des LED-Flatpanels mit Bluetooth
- `Bauanleitung.md`: alles zum Bauen, Flashen und Benutzen
