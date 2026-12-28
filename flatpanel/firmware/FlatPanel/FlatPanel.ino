// LED-Flatpanel 4-in-1: Flatpanel (weiss), Rotlicht, Lightpainting (Farben/Effekte), Arbeitslicht (hell, weiss)
// Hardware: ESP32-C3 SuperMini, einzelne WS2812B/NeoPixel innen an der Gehaeusewand, 1 Taster, Strom per USB-C (Powerbank)
//
// Bedienung (ein Taster):
//   kurz drücken      -> naechste Stufe (Flat/Rot/Arbeitslicht: Helligkeit, Lightpainting: naechste Farbe/Effekt)
//   doppelt drücken   -> Lightpainting: Helligkeit; sonst: eine Stufe zurueck
//   lang halten (1 s) -> naechster Modus  Rot -> Flat -> Lightpainting -> Arbeitslicht -> Rot ...
//                        (Arbeitslicht startet per Taster immer mit der dunkelsten Stufe, damit es nicht blendet)
//   sehr lang (3 s)   -> aus / wieder an (an = Rot, dunkelste Stufe)
//
// Handy: WLAN "Flatpanel" (Passwort unten) verbinden, die Steuerseite oeffnet sich meist von selbst,
//        sonst im Browser http://192.168.4.1 aufrufen. Keine App noetig. Der Taster funktioniert weiter.
//        "WLAN aus" auf der Seite schaltet das Funkmodul ab (Strom sparen); naechstes Einstecken = wieder an.
// Bluetooth: die Ausrichthilfe-App (Tab Flatpanel) steuert dasselbe per Bluetooth LE, ohne WLAN-Wechsel am Handy.
//        Service 7a1c0101-..., Befehle als Text auf 7a1c0102 (z. B. "mode=1&flat=3"), Zustand als JSON auf 7a1c0103 (Notify).
// Firmware-Update per WLAN: mit dem WLAN "Flatpanel" verbinden, http://192.168.4.1/update oeffnen, .bin-Datei hochladen.
//        Die .bin-Datei erzeugt die Arduino IDE mit Sketch > Kompilierte Binaerdatei exportieren (FlatPanel.ino.bin, nicht die merged-Datei).
//        Waehrend des Updates sind die LEDs aus, danach startet das Panel neu.
// WICHTIG beim Flashen: Partition Scheme "Minimal SPIFFS (1.9MB APP with OTA/190KB SPIFFS)", sonst geht kein Update per WLAN.
//        Das erste Mal nach dem Wechsel der Partition muss per USB-Kabel geflasht werden.
// Nach dem Einschalten startet es immer im roten Arbeitslicht, dunkelste Stufe (schont die Dunkeladaption).
// Die zuletzt benutzte Flat-Stufe wird gespeichert, damit Flats immer gleich hell sind.
// Blinken weiss/bunt: An- und Aus-Zeit getrennt in ms (ton/toff, 10 ms bis 60 s), werden gespeichert. Das Tempo wirkt darauf nicht.

#include <Arduino.h>
#include <FastLED.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <Update.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLE2902.h>
#include "ble_update.h"

const int FW_VERSION = 2;   // bei jeder neuen Version erhoehen, die App vergleicht damit (siehe update/README.md)

// ---------- Anpassen ----------
#ifndef PANEL
#define PANEL        2       // 1 = altes Panel (12 LEDs innen an der Wand), 2 = flaches Panel FP2 (70 LEDs als Spirale)
#endif
#if PANEL == 1
#define NUM_LEDS     12
#else
#define NUM_LEDS     70
#endif
#define PIN_DATA     4       // GPIO4 -> 330-Ohm-Widerstand -> DIN des Streifens
#define PIN_BUTTON   3       // GPIO3 -> Taster -> GND
#define MAX_MA       900     // Strombegrenzung fuer die LEDs (Powerbank / USB), mit ESP32 zusammen rund 1 A
const char *WIFI_NAME = "Flatpanel";
const char *WIFI_PASS = "sternenhimmel";   // mind. 8 Zeichen

// Weissabgleich fuer Flats: so einstellen, dass im Flat-Foto die drei Kanaele im Histogramm etwa gleich hoch liegen.
// WS2812-Weiss ist meist blaeulich, darum Blau etwas zurueck.
const uint8_t FLAT_R = 255, FLAT_G = 225, FLAT_B = 190;

// Flat-Stufen: Helligkeit (0-255) und "jede n-te LED an". Dunkler lieber ueber weniger LEDs als ueber sehr kleine Werte.
struct Level { uint8_t value; uint8_t stride; };
#if PANEL == 1
const Level FLAT_LEVELS[] = { {255,1}, {160,1}, {100,1}, {64,1}, {64,2}, {40,2}, {40,4}, {24,4} };
#else   // 70 LEDs: ueber ca. 85 greift die Strombegrenzung. Immer alle LEDs an, sonst wird das flache Panel fleckig.
const Level FLAT_LEVELS[] = { {80,1}, {56,1}, {40,1}, {28,1}, {20,1}, {14,1}, {10,1}, {7,1} };
#endif
// Helligkeitskeil (nur Flat-Modus): gleicht aus, wenn eine Seite im Flat heller ist. Einstellbar auf der WLAN-Seite.
// Staerke s in Prozent: Rand auf der hellen Seite -s, gegenueberliegender Rand +s (danach so normiert, dass nichts ueber 255 geht).
// Richtung in Grad = helle Seite, die gedimmt wird: 0 = rechts, 90 = oben, aus Sicht der KAMERA auf die Lichtseite, Lasche unten.
const float KEIL_STAERKE_STD = 6.0f, KEIL_STAERKE_MAX = 20.0f, KEIL_RICHTUNG_STD = 10.0f;
const uint8_t RED_LEVELS[] = { 2, 4, 8, 16, 32, 64 };   // Rotlicht, 2 = gerade noch sichtbar
const uint8_t WORK_LEVELS[] = { 5, 15, 35, 65, 100 };   // Arbeitslicht weiss, Prozent der Helligkeit, die mit MAX_MA moeglich ist
const uint8_t PAINT_BRIGHT[] = { 255, 128, 48, 16 };
// ------------------------------

CRGB leds[NUM_LEDS];
Preferences prefs;

enum Mode : uint8_t { MODE_RED, MODE_FLAT, MODE_PAINT, MODE_WORK, MODE_COUNT };   // Nummern stehen auch in der App, neue nur hinten anhaengen
Mode mode = MODE_RED;
bool powerOn = true;
uint8_t flatLevel = 3, redLevel = 0, paintProg = 0, paintBright = 1, workLevel = 2;

const CRGB PAINT_COLORS[] = { CRGB(255,180,120), CRGB::Red, CRGB(255,80,0), CRGB::Yellow, CRGB::Green,
                              CRGB::Cyan, CRGB::Blue, CRGB(160,0,255), CRGB::Magenta };
const uint8_t N_COLORS = sizeof(PAINT_COLORS) / sizeof(PAINT_COLORS[0]);
// Programme: 0..N_COLORS-1 feste Farben, danach Effekte
enum { FX_FADE = 0, FX_BLINK, FX_BLINK_COLORS, FX_BREATHE, FX_STROBE, FX_COUNT };
const uint8_t N_PAINT = N_COLORS + FX_COUNT + 1;   // letztes Programm = eigene Farbe vom Handy
const uint8_t PROG_CUSTOM = N_COLORS + FX_COUNT;
CRGB customColor = CRGB(255, 120, 0);
uint16_t fxSpeed = 100;          // Prozent, 25..400
uint32_t blinkOn = 250, blinkOff = 250;   // Blinken: so lange an / so lange aus (ms), fuer Strichlinien
const uint32_t BLINK_MIN = 10, BLINK_MAX = 60000;
bool wifiOn = true;

template <typename T, size_t N> constexpr size_t countOf(const T (&)[N]) { return N; }

// ---------- Helligkeitskeil fuer Flats ----------
float keilStaerke = KEIL_STAERKE_STD;     // Prozent, 0 = aus
float keilRichtung = KEIL_RICHTUNG_STD;   // Grad, 0 <= Richtung < 360
CRGB flatFarbe[NUM_LEDS];                 // fertige Flat-Farbe je LED, wird nur in keilBerechnen() neu gerechnet
#if PANEL == 2
// LED-Mitten in mm, Reihenfolge der Datenleitung: LED 0 = aeusseres Ende der Spirale an der Lasche, LED 69 = innen.
// Kamerasicht auf die Lichtseite, Panelmitte = 0, x nach rechts, y nach oben, Lasche unten.
// Quelle: Flatpanel_Raster/FP2_Spirale.json (= Taschen im gedruckten Traeger). Dort Blick von hinten mit Lasche oben, darum y umgedreht.
const float LED_X[NUM_LEDS] = {
    17.6,   26.8,   34.8,   41.1,   45.4,   47.5,   47.3,   44.8,   40.1,   33.5,
    25.1,   15.5,    5.2,   -5.3,  -15.5,  -24.6,  -32.3,  -38.1,  -41.5,  -42.4,
   -40.8,  -36.5,  -30.0,  -21.6,  -11.9,   -1.5,    8.9,   18.6,   26.8,   32.9,
    36.5,   37.1,   34.8,   29.6,   22.1,   12.7,    2.4,   -8.1,  -17.5,  -25.2,
   -30.2,  -32.0,  -30.3,  -25.3,  -17.5,   -7.7,    2.8,   12.7,   20.7,   25.6,
    26.6,   23.4,   16.5,    6.9,   -3.6,  -13.1,  -19.5,  -21.5,  -18.2,  -10.4,
    -0.1,    9.7,   15.6,   15.2,    8.2,   -2.3,  -10.2,   -9.2,    0.6,    5.1 };
const float LED_Y[NUM_LEDS] = {
   -46.5,  -41.4,  -34.5,  -26.1,  -16.5,   -6.2,    4.4,   14.6,   24.0,   32.2,
    38.6,   42.9,   45.0,   44.5,   41.7,   36.5,   29.4,   20.5,   10.6,    0.1,
   -10.3,  -19.9,  -28.2,  -34.5,  -38.5,  -39.8,  -38.4,  -34.3,  -27.7,  -19.1,
    -9.2,    1.3,   11.5,   20.7,   28.0,   32.8,   34.6,   33.2,   28.7,   21.5,
    12.3,    1.9,   -8.5,  -17.7,  -24.8,  -28.7,  -29.0,  -25.5,  -18.7,   -9.3,
     1.2,   11.2,   19.1,   23.5,   23.5,   19.0,   10.7,    0.4,   -9.7,  -16.8,
   -18.8,  -15.0,   -6.3,    4.2,   12.0,   13.1,    6.1,   -4.4,   -8.2,    1.4 };
#endif

void keilBerechnen() {
  float g[NUM_LEDS], gMax = 0;
  for (int i = 0; i < NUM_LEDS; i++) g[i] = 1.0f;
#if PANEL == 2
  float r2 = 0;
  for (int i = 0; i < NUM_LEDS; i++) r2 = max(r2, LED_X[i] * LED_X[i] + LED_Y[i] * LED_Y[i]);
  const float radius = sqrtf(r2), phi = keilRichtung * DEG_TO_RAD, c = cosf(phi), s = sinf(phi);
  for (int i = 0; i < NUM_LEDS; i++) g[i] = 1.0f - keilStaerke / 100.0f * (LED_X[i] * c + LED_Y[i] * s) / radius;
#endif
  for (int i = 0; i < NUM_LEDS; i++) gMax = max(gMax, g[i]);
  for (int i = 0; i < NUM_LEDS; i++) {
    const float f = g[i] / gMax;
    flatFarbe[i] = CRGB((uint8_t)lroundf(FLAT_R * f), (uint8_t)lroundf(FLAT_G * f), (uint8_t)lroundf(FLAT_B * f));
  }
}

void fillFlat(uint8_t stride) {
  for (int i = 0; i < NUM_LEDS; i++) leds[i] = (i % stride == 0) ? flatFarbe[i] : CRGB(CRGB::Black);
}

// kurze Rueckmeldung beim Moduswechsel: Anzahl Blinker = Modus (1 Rot, 2 Flat, 3 Lightpainting, 4 Arbeitslicht), sehr dunkel
void indicate(uint8_t n, CRGB c) {
  for (uint8_t k = 0; k < n; k++) {
    FastLED.setBrightness(255);
    fill_solid(leds, NUM_LEDS, CRGB::Black); leds[0] = c; leds[NUM_LEDS / 2] = c; FastLED.show(); delay(150);
    fill_solid(leds, NUM_LEDS, CRGB::Black); FastLED.show(); delay(200);
  }
}

void render() {
  uint32_t t = millis();
  if (!powerOn) { FastLED.setBrightness(0); fill_solid(leds, NUM_LEDS, CRGB::Black); FastLED.show(); return; }
  switch (mode) {
    case MODE_RED:
      FastLED.setBrightness(255);
      fill_solid(leds, NUM_LEDS, CRGB(RED_LEVELS[redLevel], 0, 0));
      break;
    case MODE_FLAT: {
      const Level &l = FLAT_LEVELS[flatLevel];
      FastLED.setBrightness(l.value);
      fillFlat(l.stride);
      break;
    }
    case MODE_PAINT: {
      FastLED.setBrightness(PAINT_BRIGHT[paintBright]);
      if (paintProg < N_COLORS) { fill_solid(leds, NUM_LEDS, PAINT_COLORS[paintProg]); break; }
      if (paintProg == PROG_CUSTOM) { fill_solid(leds, NUM_LEDS, customColor); break; }
      uint8_t fx = paintProg - N_COLORS;
      if (fx == FX_BLINK || fx == FX_BLINK_COLORS) {     // feste Zeiten in ms, Tempo wirkt hier nicht
        uint32_t takt = blinkOn + blinkOff, phase = t % takt;
        CRGB c = (fx == FX_BLINK) ? CRGB(CRGB::White) : CRGB(CHSV((t / takt) * 40, 255, 255));
        fill_solid(leds, NUM_LEDS, phase < blinkOn ? c : CRGB(CRGB::Black));
        break;
      }
      t = (uint32_t)((uint64_t)t * fxSpeed / 100);
      if (fx == FX_FADE)        fill_solid(leds, NUM_LEDS, CHSV((t / 40) & 0xFF, 255, 255));        // Regenbogen-Verlauf ~10 s
      else if (fx == FX_BREATHE) fill_solid(leds, NUM_LEDS, CRGB(255, 180, 120).nscale8(beatsin8(20, 5, 255)));
      else if (fx == FX_STROBE)  fill_solid(leds, NUM_LEDS, ((t % 100) < 15) ? CRGB::White : CRGB::Black);
      break;
    }
    case MODE_WORK: {
      fill_solid(leds, NUM_LEDS, CRGB(FLAT_R, FLAT_G, FLAT_B));
      // hellster Wert innerhalb der Strombegrenzung, davon die Stufe in Prozent (so ist jede Stufe wirklich verschieden hell)
      uint32_t maxB = calculate_max_brightness_for_power_mW(leds, NUM_LEDS, 255, 5UL * MAX_MA);
      FastLED.setBrightness(max<uint32_t>(1, maxB * WORK_LEVELS[workLevel] / 100));
      break;
    }
    default: break;
  }
  FastLED.show();
}

void saveFlat() { prefs.putUChar("flat", flatLevel); }
void saveBlink() { prefs.putUInt("ton", blinkOn); prefs.putUInt("toff", blinkOff); }   // Blinkzeiten bleiben nach dem Ausstecken

void onShort() {
  if (!powerOn) return;
  if (mode == MODE_RED)   redLevel = (redLevel + 1) % countOf(RED_LEVELS);
  if (mode == MODE_FLAT)  { flatLevel = (flatLevel + 1) % countOf(FLAT_LEVELS); saveFlat(); }
  if (mode == MODE_PAINT) paintProg = (paintProg + 1) % N_PAINT;
  if (mode == MODE_WORK)  workLevel = (workLevel + 1) % countOf(WORK_LEVELS);
}
void onDouble() {
  if (!powerOn) return;
  if (mode == MODE_RED)   redLevel = (redLevel + countOf(RED_LEVELS) - 1) % countOf(RED_LEVELS);
  if (mode == MODE_FLAT)  { flatLevel = (flatLevel + countOf(FLAT_LEVELS) - 1) % countOf(FLAT_LEVELS); saveFlat(); }
  if (mode == MODE_PAINT) paintBright = (paintBright + 1) % countOf(PAINT_BRIGHT);
  if (mode == MODE_WORK)  workLevel = (workLevel + countOf(WORK_LEVELS) - 1) % countOf(WORK_LEVELS);
}
void onLong() {
  if (!powerOn) return;
  mode = Mode((mode + 1) % MODE_COUNT);
  if (mode == MODE_WORK) workLevel = 0;      // nicht blenden
  indicate(mode + 1, mode == MODE_RED ? CRGB(24, 0, 0) : CRGB(12, 12, 12));
}
void onVeryLong() {
  powerOn = !powerOn;
  if (powerOn) { mode = MODE_RED; redLevel = 0; }
}

// ---------- Taster: kurz / doppelt / lang / sehr lang ----------
const uint16_t DEBOUNCE = 25, DOUBLE_GAP = 350, LONG_MS = 1000, VLONG_MS = 3000;
bool lastRaw = HIGH, stable = HIGH; uint32_t tChange = 0, tDown = 0, tUp = 0;
bool longFired = false, vlongFired = false, pendingShort = false;

void pollButton() {
  uint32_t now = millis();
  bool raw = digitalRead(PIN_BUTTON);
  if (raw != lastRaw) { lastRaw = raw; tChange = now; }
  if (now - tChange > DEBOUNCE && raw != stable) {
    stable = raw;
    if (stable == LOW) { tDown = now; longFired = vlongFired = false; }
    else if (!longFired && !vlongFired) {                 // losgelassen nach kurzem Druck
      if (pendingShort && now - tUp < DOUBLE_GAP) { pendingShort = false; onDouble(); }
      else { pendingShort = true; tUp = now; }
    }
  }
  if (stable == LOW) {
    if (!longFired && now - tDown > LONG_MS && powerOn) { longFired = true; pendingShort = false; onLong(); }
    if (!vlongFired && now - tDown > VLONG_MS) {
      vlongFired = true;
      if (longFired && powerOn) mode = Mode((mode + MODE_COUNT - 1) % MODE_COUNT); // Moduswechsel von eben zuruecknehmen
      longFired = true; onVeryLong();
    }
  }
  if (pendingShort && now - tUp >= DOUBLE_GAP) { pendingShort = false; onShort(); }
}


// ---------- WLAN-Steuerseite ----------
WebServer server(80);
DNSServer dns;

const char PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="de"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Flatpanel</title>
<style>body{font-family:sans-serif;background:#111;color:#c33;margin:0;padding:12px;max-width:480px}
h1{font-size:20px}button{background:#300;color:#e44;border:1px solid #622;border-radius:8px;padding:12px;margin:3px;font-size:16px;min-width:30%}
button.on{background:#822;color:#fff}.row{margin:12px 0}input[type=range]{width:100%}input[type=number]{background:#300;color:#e44;border:1px solid #622;border-radius:8px;padding:12px;margin:3px;font-size:16px;width:30%}label{display:block;margin-top:8px}
.sw{width:36px;height:36px;min-width:0;padding:0;border-radius:50%}</style></head><body>
<h1>Flatpanel</h1>
<div class="row" id="modes"><button data-m="0">Rot</button><button data-m="1">Flat</button><button data-m="2">Lightpainting</button><button data-m="3">Arbeitslicht</button></div>
<div id="m0"><label>Helligkeit Rot</label><input type="range" id="red" min="0" max="5"></div>
<div id="m1"><label>Flat-Stufe (0 = hellste)</label><input type="range" id="flat" min="0" max="7">
<label>Keil Stärke (%, 0 = aus)</label><input type="number" id="keil" min="0" max="20" step="0.5">
<label>Keil Richtung (°, helle Seite: 0 = rechts, 90 = oben, Kamerasicht, Lasche unten)</label><input type="number" id="keilr" min="0" max="359" step="1">
<button id="ksave">Keil speichern</button></div>
<div id="m2"><div class="row" id="sw"></div>
<label>Eigene Farbe</label><input type="color" id="col" value="#ff7800">
<div class="row" id="fx"></div>
<label>Helligkeit</label><input type="range" id="bri" min="0" max="3">
<label>Tempo Regenbogen/Stroboskop (%)</label><input type="range" id="spd" min="25" max="400" step="25">
<label>Blinken: an (ms) / aus (ms)</label><input type="number" id="ton" min="10" max="60000"><input type="number" id="toff" min="10" max="60000"></div>
<div id="m3"><label>Helligkeit Arbeitslicht (rechts = am hellsten)</label><input type="range" id="work" min="0" max="4"></div>
<div class="row"><button id="pwr">Aus/An</button><button id="wifi">WLAN aus</button></div>
<div class="row"><a href="/update" style="color:#c33">Firmware-Update</a></div>
<script>
const C=["ffb478","ff0000","ff5000","ffff00","00ff00","00ffff","0000ff","a000ff","ff00ff"],F=["Regenbogen","Blinken weiß","Blinken bunt","Atmen","Stroboskop"];
let S={};const $=i=>document.getElementById(i);
function set(q){fetch("/set?"+q).then(r=>r.json()).then(show)}
function show(s){S=s;document.querySelectorAll("#modes button").forEach(b=>b.className=(b.dataset.m==s.mode?"on":""));
for(let i=0;i<4;i++)$("m"+i).style.display=(s.mode==i?"":"none");$("red").value=s.red;$("flat").value=s.flat;$("bri").value=s.bri;$("spd").value=s.spd;$("ton").value=s.ton;$("toff").value=s.toff;$("work").value=s.work;$("keil").value=s.keil;$("keilr").value=s.keilr;
document.querySelectorAll("#fx button").forEach((b,i)=>b.className=(s.prog==C.length+i?"on":""));}
document.querySelectorAll("#modes button").forEach(b=>b.onclick=()=>set("mode="+b.dataset.m));
C.forEach((c,i)=>{let b=document.createElement("button");b.className="sw";b.style.background="#"+c;b.onclick=()=>set("prog="+i);$("sw").appendChild(b)});
F.forEach((f,i)=>{let b=document.createElement("button");b.textContent=f;b.onclick=()=>set("prog="+(C.length+i));$("fx").appendChild(b)});
$("col").oninput=e=>set("col="+e.target.value.slice(1));
["red","flat","bri","spd","ton","toff","work"].forEach(k=>$(k).onchange=e=>set(k+"="+e.target.value));
$("ksave").onclick=()=>{let a=$("keil").value,b=$("keilr").value;if(a!==""&&b!=="")set("keil="+a+"&keilr="+b)};
$("pwr").onclick=()=>set("pwr=1");$("wifi").onclick=()=>{if(confirm("WLAN ausschalten? Wieder an nach neuem Einstecken."))set("wifi=0")};
fetch("/state").then(r=>r.json()).then(show);
</script></body></html>)HTML";

const char UPDATE_PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="de"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Flatpanel Update</title>
<style>body{font-family:sans-serif;background:#111;color:#c33;margin:0;padding:12px;max-width:480px}
button,input{background:#300;color:#e44;border:1px solid #622;border-radius:8px;padding:12px;margin:6px 0;font-size:16px;width:100%}</style></head><body>
<h1>Firmware-Update</h1>
<p>Datei FlatPanel.ino.bin auswählen und hochladen. Die LEDs gehen aus, nach ca. 10 s startet das Panel neu.</p>
<form method="POST" action="/update" enctype="multipart/form-data">
<input type="file" name="fw" accept=".bin"><button>Hochladen</button></form>
<p><a href="/" style="color:#c33">Zurück</a></p></body></html>)HTML";

String stateJson() {
  char b[256];
  snprintf(b, sizeof(b), "{\"mode\":%d,\"on\":%d,\"red\":%d,\"flat\":%d,\"prog\":%d,\"bri\":%d,\"spd\":%d,\"blk\":%u,\"ton\":%u,\"toff\":%u,\"work\":%d,\"keil\":%.1f,\"keilr\":%.1f}",
           (int)mode, (int)powerOn, redLevel, flatLevel, paintProg, paintBright, fxSpeed,
           (unsigned)blinkOn, (unsigned)blinkOn, (unsigned)blinkOff, workLevel, keilStaerke, keilRichtung);
  return String(b);
}

bool wifiOffRequested = false;
// ein Einstellwert (gemeinsam fuer WLAN-Seite und Bluetooth)
void applyArg(const String &k, const String &v) {
  if (k == "mode") { mode = Mode(constrain((int)v.toInt(), 0, MODE_COUNT - 1)); powerOn = true; }
  else if (k == "red")  redLevel  = constrain((int)v.toInt(), 0, (int)countOf(RED_LEVELS) - 1);
  else if (k == "flat") { flatLevel = constrain((int)v.toInt(), 0, (int)countOf(FLAT_LEVELS) - 1); saveFlat(); }
  else if (k == "prog") { paintProg = constrain((int)v.toInt(), 0, N_PAINT - 1); mode = MODE_PAINT; powerOn = true; }
  else if (k == "col")  { customColor = CRGB(strtoul(v.c_str(), nullptr, 16)); paintProg = PROG_CUSTOM; mode = MODE_PAINT; powerOn = true; }
  else if (k == "bri")  paintBright = constrain((int)v.toInt(), 0, (int)countOf(PAINT_BRIGHT) - 1);
  else if (k == "spd")  fxSpeed = constrain((int)v.toInt(), 25, 400);
  else if (k == "blk")  blinkOn = blinkOff = (uint32_t)constrain(v.toInt(), (long)BLINK_MIN, (long)BLINK_MAX);   // alte App: An = Aus
  else if (k == "ton")  { blinkOn  = (uint32_t)constrain(v.toInt(), (long)BLINK_MIN, (long)BLINK_MAX); saveBlink(); }
  else if (k == "toff") { blinkOff = (uint32_t)constrain(v.toInt(), (long)BLINK_MIN, (long)BLINK_MAX); saveBlink(); }
  else if (k == "work") workLevel = constrain((int)v.toInt(), 0, (int)countOf(WORK_LEVELS) - 1);
  else if (k == "keil") {
    float f = v.toFloat(); if (!isfinite(f)) return;
    keilStaerke = constrain(f, 0.0f, KEIL_STAERKE_MAX); prefs.putFloat("keil", keilStaerke); keilBerechnen();
  }
  else if (k == "keilr") {
    float f = v.toFloat(); if (!isfinite(f)) return;
    f = fmodf(f, 360.0f); if (f < 0) f += 360.0f; if (f >= 360.0f) f = 0;
    keilRichtung = f; prefs.putFloat("keilr", keilRichtung); keilBerechnen();
  }
  else if (k == "pwr")  onVeryLong();
  else if (k == "wifi") wifiOffRequested = true;
}
void handleSet() {
  for (int i = 0; i < server.args(); i++) applyArg(server.argName(i), server.arg(i));
  server.send(200, "application/json", stateJson());
}

// ---------- Firmware-Update per WLAN ----------
bool updating = false;          // waehrend des Uploads: LEDs aus, kein Bluetooth
uint32_t restartAt = 0;         // Neustart kurz nach erfolgreichem Update
void handleUpdateUpload() {
  HTTPUpload &up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    updating = true;
    fill_solid(leds, NUM_LEDS, CRGB::Black); FastLED.show();
    if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) Update.printError(Serial);
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (!Update.hasError() && Update.write(up.buf, up.currentSize) != up.currentSize) Update.printError(Serial);
  } else if (up.status == UPLOAD_FILE_END) {
    if (!Update.hasError() && !Update.end(true)) Update.printError(Serial);
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    Update.abort();
    updating = false;
  }
}
void handleUpdateDone() {
  bool ok = Update.isFinished() && !Update.hasError();
  server.sendHeader("Connection", "close");
  if (ok) {
    server.send(200, "text/html; charset=utf-8", "<meta charset=utf-8><body style='background:#111;color:#c33;font-family:sans-serif'>Update ok, das Panel startet neu.</body>");
    restartAt = millis() + 1500;
  } else {
    server.send(500, "text/plain; charset=utf-8", String("Update fehlgeschlagen: ") + Update.errorString());
    updating = false;
  }
}

// ---------- Bluetooth LE (fuer die Ausrichthilfe-App) ----------
#define BLE_SVC "7a1c0101-8f3b-4c55-9e1a-6d2b5a7c0001"
#define BLE_CMD "7a1c0102-8f3b-4c55-9e1a-6d2b5a7c0001"
#define BLE_STA "7a1c0103-8f3b-4c55-9e1a-6d2b5a7c0001"
#define BLE_UPD "7a1c0104-8f3b-4c55-9e1a-6d2b5a7c0001"   // Firmware-Update: Steuerung, siehe ble_update.h
#define BLE_UPDD "7a1c0105-8f3b-4c55-9e1a-6d2b5a7c0001"  // Firmware-Update: Daten
BLECharacteristic *bleState = nullptr, *bleUpd = nullptr;
BleUpdate update;
volatile bool bleConnected = false;
String blePending;
portMUX_TYPE bleMux = portMUX_INITIALIZER_UNLOCKED;
String lastSent;
class SrvCb : public BLEServerCallbacks {
  void onConnect(BLEServer *s) override { bleConnected = true; lastSent = ""; }
  void onDisconnect(BLEServer *s) override { bleConnected = false; update.getrennt(); s->startAdvertising(); }
};
class CmdCb : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *c) override {
    String v = String(c->getValue().c_str());
    portENTER_CRITICAL(&bleMux); blePending = v; portEXIT_CRITICAL(&bleMux);
  }
};
// Lesen liefert immer die Version, auch nachdem die App etwas geschrieben hat
void bleUpdVersion() { char b[12]; int n = snprintf(b, sizeof(b), "FP;%d", FW_VERSION); bleUpd->setValue((uint8_t *)b, n); }
class UpdCb : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *c, ble_gap_conn_desc *desc) override {
    const uint8_t *d = c->getData(); size_t n = c->getLength();
    if (c != bleUpd) { update.daten(d, n); return; }
    if (n && d[0] == 'B') {
      BLEServer *srv = BLEDevice::getServer();
      update.paket = min<int>(srv->getPeerMTU(desc->conn_handle) - 3, 244) - 4;
      srv->requestConnParams(desc->conn_handle, 9, 12, 0, 500);   // schnelle Verbindung fuer die Uebertragung
    }
    update.steuerung(d, n);
    bleUpdVersion();
  }
};
void bleInit() {
  BLEDevice::init("Flatpanel");
  BLEDevice::setMTU(247);                      // Zustand passt in eine Meldung, Update-Pakete in ein Funkpaket
  BLEServer *srv = BLEDevice::createServer();
  srv->setCallbacks(new SrvCb());
  BLEService *svc = srv->createService(BLEUUID(BLE_SVC), 20);   // 20 = Platz fuer alle Charakteristiken
  BLECharacteristic *cmd = svc->createCharacteristic(BLE_CMD, BLECharacteristic::PROPERTY_WRITE);
  cmd->setCallbacks(new CmdCb());
  bleState = svc->createCharacteristic(BLE_STA, BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
  bleState->addDescriptor(new BLE2902());
  String st = stateJson(); bleState->setValue((uint8_t *)st.c_str(), st.length());
  // neue Charakteristiken immer hinten anhaengen: das Handy merkt sich die Reihenfolge
  bleUpd = svc->createCharacteristic(BLE_UPD, BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_NOTIFY);
  bleUpd->addDescriptor(new BLE2902());
  BLECharacteristic *updDaten = svc->createCharacteristic(BLE_UPDD, BLECharacteristic::PROPERTY_WRITE_NR);
  static UpdCb updCb;
  bleUpd->setCallbacks(&updCb); updDaten->setCallbacks(&updCb);
  update.begin("FP", [](const char *t) { bleUpd->setValue((uint8_t *)t, strlen(t)); bleUpd->notify(); bleUpdVersion(); });
  bleUpdVersion();
  svc->start();
  BLEAdvertising *adv = BLEDevice::getAdvertising();
  adv->addServiceUUID(BLE_SVC);
  adv->setScanResponse(true);
  BLEDevice::startAdvertising();
}
// im loop(): Befehle "k=v&k=v" ausfuehren und Zustand melden, wenn er sich geaendert hat
uint32_t lastNotify = 0;
void bleHandle() {
  String cmd;
  portENTER_CRITICAL(&bleMux); cmd = blePending; blePending = ""; portEXIT_CRITICAL(&bleMux);
  int start = 0;
  while (start < (int)cmd.length()) {
    int amp = cmd.indexOf('&', start); if (amp < 0) amp = cmd.length();
    String part = cmd.substring(start, amp); int eq = part.indexOf('=');
    if (eq > 0) applyArg(part.substring(0, eq), part.substring(eq + 1));
    start = amp + 1;
  }
  String st = stateJson();
  bleState->setValue((uint8_t *)st.c_str(), st.length());
  if (bleConnected && (st != lastSent || millis() - lastNotify > 5000) && millis() - lastNotify > 100) {
    bleState->notify(); lastSent = st; lastNotify = millis();
  }
}

void startWifi() {
  WiFi.mode(WIFI_AP);
  WiFi.softAP(WIFI_NAME, WIFI_PASS);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);          // reicht fuer ein paar Meter, spart Strom
  dns.start(53, "*", WiFi.softAPIP());          // jede Adresse -> Steuerseite (Captive Portal)
  server.on("/", [] { server.send_P(200, "text/html", PAGE); });
  server.on("/set", handleSet);
  server.on("/state", [] { server.send(200, "application/json", stateJson()); });
  server.on("/update", HTTP_GET, [] { server.send_P(200, "text/html", UPDATE_PAGE); });
  server.on("/update", HTTP_POST, handleUpdateDone, handleUpdateUpload);
  server.onNotFound([] { server.sendHeader("Location", "http://192.168.4.1/"); server.send(302, "text/plain", ""); });
  server.begin();
}

void stopWifi() {
  server.stop(); dns.stop();
  WiFi.softAPdisconnect(true); WiFi.mode(WIFI_OFF);
  wifiOn = false;
}

void setup() {
  setCpuFrequencyMhz(80);                    // spart Strom, reicht auch fuer WLAN
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  FastLED.addLeds<WS2812B, PIN_DATA, GRB>(leds, NUM_LEDS);
  FastLED.setMaxPowerInVoltsAndMilliamps(5, MAX_MA);
  FastLED.setDither(0);                      // kein zeitliches Dithering (wichtig fuer gleichmaessige Flats)
  prefs.begin("panel", false);
  flatLevel = prefs.getUChar("flat", 3) % countOf(FLAT_LEVELS);
  blinkOn  = constrain(prefs.getUInt("ton", 250), BLINK_MIN, BLINK_MAX);
  blinkOff = constrain(prefs.getUInt("toff", 250), BLINK_MIN, BLINK_MAX);
  keilStaerke = prefs.getFloat("keil", KEIL_STAERKE_STD);
  if (!(keilStaerke >= 0 && keilStaerke <= KEIL_STAERKE_MAX)) keilStaerke = KEIL_STAERKE_STD;
  keilRichtung = prefs.getFloat("keilr", KEIL_RICHTUNG_STD);
  if (!(keilRichtung >= 0 && keilRichtung < 360)) keilRichtung = KEIL_RICHTUNG_STD;
  keilBerechnen();
  render();
  startWifi();
  bleInit();
}

// Firmware-Update aus der App: LEDs und WLAN aus, damit Bluetooth den Funk allein hat. Danach startet das Panel in jedem Fall neu.
void updateLauf() {
  fill_solid(leds, NUM_LEDS, CRGB::Black); FastLED.show();
  if (wifiOn) stopWifi();
  while (update.aktiv && !update.fertig) { update.schritt(); delay(1); }
  delay(1500);                                  // letzte Meldung noch zur App schicken
  ESP.restart();
}

void loop() {
  updateBestaetigen();
  if (wifiOn) {
    dns.processNextRequest(); server.handleClient();
    if (wifiOffRequested) { delay(200); stopWifi(); }
  }
  if (restartAt && (int32_t)(millis() - restartAt) >= 0) ESP.restart();
  if (updating) { delay(1); return; }   // waehrend des Updates nur den Upload bedienen
  update.schritt();
  if (update.aktiv) updateLauf();
  pollButton();
  bleHandle();
  render();
  delay(5);
}
