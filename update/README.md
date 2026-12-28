# Firmware für das Update aus der App

Die App liest `firmware.json`, vergleicht mit der Version im Gerät und überträgt die passende `.bin` per Bluetooth (Ablauf: `firmware/src/ble_update.h`).

Neue Version bereitstellen:

1. `FW_VERSION` in `main.cpp` erhöhen, `main.cpp` und `.ino` gleich halten (`ble_update.h` liegt viermal im Repo, auch gleich halten).
2. Kompilieren mit Partitionsschema „Minimal SPIFFS“ (Ausrichthilfe: XIAO_ESP32C3, Flatpanel: ESP32C3 Dev Module mit „USB CDC On Boot: Enabled“).
3. `python3 update/veroeffentlichen.py ausrichthilfe <datei.bin> "Was ist neu"` (oder `flatpanel`), dann nach `main`.

Bricht ein Update ab, bleibt die alte Version. Stürzt die neue in den ersten 5 Sekunden ab, startet der Bootloader wieder die alte.
