// Firmware-Update per Bluetooth aus der Handy-App (Ausrichthilfe und Flatpanel benutzen dieselbe Datei).
//
// Ablauf (Text auf der Steuer-Charakteristik, Antworten als Notify auf derselben):
//   App:   "B,<Geraet>,<Bytes>,<MD5>"          Start, Geraet = "AH" oder "FP"
//   Geraet "S,<Daten je Paket>,<Fenster>"      bereit. Die App darf hoechstens <Fenster> Bytes vorauseilen.
//   App:   [Position, 4 Byte, klein zuerst][Daten]   auf der Daten-Charakteristik, ohne Antwort
//   Geraet "P,<Position>"                      bis hier geschrieben
//   Geraet "R,<Position>"                      ein Paket fehlt, bitte ab hier noch einmal
//   Geraet "F"                                 fertig und geprueft, startet neu
//   Geraet "X,<Grund>"                         Fehler, die alte Firmware bleibt
//   App:   "A"                                 abbrechen
// Lesen der Steuer-Charakteristik: "<Geraet>;<Version>"
//
// Sicherheit: geschrieben wird immer in die gerade unbenutzte Haelfte des Speichers. Umgeschaltet wird erst, wenn alles da ist
// und die Pruefsumme stimmt. Startet die neue Version nicht, nimmt der Bootloader beim naechsten Start wieder die alte
// (updateBestaetigen() meldet erst nach ein paar Sekunden Betrieb "laeuft").
#pragma once
#include <Arduino.h>
#include <Update.h>
#include <freertos/stream_buffer.h>
#include <esp_ota_ops.h>

class BleUpdate {
 public:
  static const uint32_t FENSTER = 8192;
  static const uint16_t PAKET_MAX = 240;                 // passt mit Kopf in ein Funkpaket (MTU 247)
  static const uint32_t MELDE_ALLE = 2048, STILL_MS = 1000, AUFGEBEN_MS = 20000;

  volatile bool aktiv = false;                           // Update laeuft, die Hauptschleife soll nur noch schritt() rufen
  bool fertig = false;                                   // alles geprueft, jetzt neu starten
  volatile uint16_t paket = 20;                          // Nutzdaten je Paket, vom Sketch nach dem Verbinden gesetzt

  void begin(const char *geraet, void (*senden)(const char *)) { id = geraet; sende = senden; }
  int prozent() const { return groesse ? (int)((uint64_t)geschrieben * 100 / groesse) : 0; }

  // --- aus dem Bluetooth-Task ---
  void steuerung(const uint8_t *d, size_t n) {
    if (n && d[0] == 'A') { abbruch = true; startDa = false; return; }
    if (aktiv || startDa || n < 2 || n >= sizeof(startText) || d[0] != 'B') return;
    memcpy(startText, d, n); startText[n] = 0; abbruch = false; startDa = true;
  }
  void daten(const uint8_t *d, size_t n) {
    if (!annehmen || n <= 4) return;
    uint32_t pos = d[0] | (uint32_t)d[1] << 8 | (uint32_t)d[2] << 16 | (uint32_t)d[3] << 24;
    n -= 4;
    if (pos < empfangen) return;                                             // doppelt, haben wir schon
    if (pos > empfangen || n > groesse - empfangen || xStreamBufferSpacesAvailable(puffer) < n) {
      if (!luecke) { luecke = true; lueckeMelden = true; }
      return;
    }
    xStreamBufferSend(puffer, d + 4, n, 0);
    empfangen = empfangen + n; luecke = false;
  }
  void getrennt() { abbruch = true; startDa = false; }

  // --- aus der Hauptschleife --- Rueckgabe: true = es hat sich etwas Wichtiges geaendert
  void schritt() {
    if (!aktiv) { if (startDa) starten(); return; }
    if (fertig) return;
    if (abbruch) { fehler("abgebrochen"); return; }
    uint32_t t = millis();
    size_t n = xStreamBufferReceive(puffer, block, sizeof(block), 0);
    if (n) {
      if (Update.write(block, n) != n) { fehler(Update.errorString()); return; }
      geschrieben += n; zuletzt = gemeldetUm = t;
    }
    if (geschrieben == groesse) {
      annehmen = false;
      if (!Update.end()) { fehler(Update.errorString()); return; }
      sende("F"); fertig = true; return;
    }
    if (lueckeMelden && !n) { lueckeMelden = false; gemeldetUm = t; melde('R', empfangen); }
    else if (geschrieben - gemeldet >= MELDE_ALLE) { gemeldet = geschrieben; melde('P', geschrieben); }
    else if (t - gemeldetUm > STILL_MS) { gemeldetUm = t; gemeldet = geschrieben; melde('R', empfangen); }
    if (t - zuletzt > AUFGEBEN_MS) fehler("keine Daten mehr vom Handy");
  }
  void abbrechen(const char *grund) { if (aktiv && !fertig) fehler(grund); }

 private:
  const char *id = ""; void (*sende)(const char *) = nullptr;
  char startText[80]; volatile bool startDa = false, abbruch = false, annehmen = false, luecke = false, lueckeMelden = false;
  StreamBufferHandle_t puffer = nullptr;
  uint32_t groesse = 0, geschrieben = 0, gemeldet = 0, zuletzt = 0, gemeldetUm = 0;
  volatile uint32_t empfangen = 0;
  uint8_t block[1024];

  void melde(char art, uint32_t pos) { char b[16]; snprintf(b, sizeof(b), "%c,%lu", art, (unsigned long)pos); sende(b); }
  void fehler(const char *grund) {
    annehmen = false;
    if (Update.isRunning()) Update.abort();
    char b[90]; snprintf(b, sizeof(b), "X,%s", grund); sende(b);
    aktiv = false;
  }
  void starten() {
    char g[8] = "", md5[40] = ""; unsigned long n = 0;
    int felder = sscanf(startText, "B,%7[^,],%lu,%32[0-9a-fA-F]", g, &n, md5);
    startDa = false; abbruch = false;
    if (felder != 3 || strlen(md5) != 32) { fehler("Startbefehl unklar"); return; }
    if (strcmp(g, id)) { fehler("Datei ist fuer ein anderes Geraet"); return; }
    if (!puffer) puffer = xStreamBufferCreate(FENSTER, 1);
    if (!puffer) { fehler("zu wenig Speicher"); return; }
    xStreamBufferReset(puffer);
    if (!Update.begin(n)) { fehler(Update.errorString()); return; }
    Update.setMD5(md5);
    groesse = n; geschrieben = gemeldet = empfangen = 0; luecke = lueckeMelden = false; fertig = false;
    zuletzt = gemeldetUm = millis();
    aktiv = true; annehmen = true;
    char b[24]; snprintf(b, sizeof(b), "S,%u,%lu", (unsigned)(paket < PAKET_MAX ? paket : PAKET_MAX), (unsigned long)FENSTER);
    sende(b);
  }
};

// Ein frisch aufgespieltes Programm gilt erst als gut, wenn die Hauptschleife 5 s gelaufen ist (in loop() aufrufen).
// Vorher ausgeschaltet oder abgestuerzt: der Bootloader startet wieder die alte Version.
bool verifyRollbackLater() { return true; }
inline void updateBestaetigen() {
  static uint32_t t0 = 0; static bool erledigt = false;
  if (erledigt) return;
  if (!t0) t0 = millis() | 1;
  if (millis() - t0 < 5000) return;
  erledigt = true;
  esp_ota_mark_app_valid_cancel_rollback();
}
