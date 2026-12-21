// LED-Flatpanel 3-in-1: Flatpanel (weiss), Arbeitslicht (rot), Lightpainting (Farben/Effekte)
// Hardware: ESP32-C3 SuperMini, einzelne WS2812B/NeoPixel innen an der Gehaeusewand, 1 Taster, Strom per USB-C (Powerbank)
//
// Bedienung (ein Taster):
//   kurz drücken      -> naechste Stufe (Flat/Rot: Helligkeit, Lightpainting: naechste Farbe/Effekt)
//   doppelt drücken   -> Lightpainting: Helligkeit; Flat/Rot: eine Stufe zurueck
//   lang halten (1 s) -> naechster Modus  Rot -> Flat -> Lightpainting -> Rot ...
//   sehr lang (3 s)   -> aus / wieder an (an = Rot, dunkelste Stufe)
//
// Handy: WLAN "Flatpanel" (Passwort unten) verbinden, die Steuerseite oeffnet sich meist von selbst,
//        sonst im Browser http://192.168.4.1 aufrufen. Keine App noetig. Der Taster funktioniert weiter.
//        "WLAN aus" auf der Seite schaltet das Funkmodul ab (Strom sparen); naechstes Einstecken = wieder an.
// Arbeitslicht (weiss, hell) und getrennte Blink-Zeiten An/Aus gibt es nur ueber die App bzw. die WLAN-Seite.
// Bluetooth: die Ausrichthilfe-App (Tab Flatpanel) steuert dasselbe per Bluetooth LE, ohne WLAN-Wechsel am Handy.
//        Service 7a1c0101-..., Befehle als Text auf 7a1c0102 (z. B. "mode=1&flat=3"), Zustand als JSON auf 7a1c0103 (Notify).
// WICHTIG beim Flashen: Partition Scheme "Huge APP (3MB No OTA)" (WLAN + Bluetooth zusammen sind zu gross fuer die Standard-Aufteilung).
// Nach dem Einschalten startet es immer im roten Arbeitslicht, dunkelste Stufe (schont die Dunkeladaption).
// Die zuletzt benutzte Flat-Stufe wird gespeichert, damit Flats immer gleich hell sind.

#include <Arduino.h>
#include <FastLED.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLE2902.h>

// ---------- Anpassen ----------
#define NUM_LEDS     12      // einzelne NeoPixel, alle 30 Grad innen an der Wand (andere Anzahl: hier eintragen, gleichmaessig verteilen)
#define PIN_DATA     4       // GPIO4 -> 330-Ohm-Widerstand -> DIN des Streifens
#define PIN_BUTTON   3       // GPIO3 -> Taster -> GND
#define MAX_MA       900     // Strombegrenzung (Powerbank / USB)
const char *WIFI_NAME = "Flatpanel";
const char *WIFI_PASS = "sternenhimmel";   // mind. 8 Zeichen

// Weissabgleich fuer Flats: so einstellen, dass im Flat-Foto die drei Kanaele im Histogramm etwa gleich hoch liegen.
// WS2812-Weiss ist meist blaeulich, darum Blau etwas zurueck.
const uint8_t FLAT_R = 255, FLAT_G = 225, FLAT_B = 190;

// Flat-Stufen: Helligkeit (0-255) und "jede n-te LED an". Dunkler lieber ueber weniger LEDs als ueber sehr kleine Werte.
struct Level { uint8_t value; uint8_t stride; };
const Level FLAT_LEVELS[] = { {255,1}, {160,1}, {100,1}, {64,1}, {64,2}, {40,2}, {40,4}, {24,4} };
const uint8_t RED_LEVELS[] = { 2, 4, 8, 16, 32, 64 };   // Arbeitslicht rot, 2 = gerade noch sichtbar
const uint8_t PAINT_BRIGHT[] = { 255, 128, 48, 16 };
const uint8_t WORK_LEVELS[] = { 24, 64, 128, 192, 255 };  // Arbeitslicht weiss, 4 = am hellsten
// ------------------------------

CRGB leds[NUM_LEDS];
Preferences prefs;

enum Mode : uint8_t { MODE_RED, MODE_FLAT, MODE_PAINT, MODE_WORK, MODE_COUNT };
const uint8_t BUTTON_MODES = 3;   // Taster wechselt nur Rot/Flat/Lightpainting (kein helles Weiss aus Versehen)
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

void fillStride(CRGB c, uint8_t stride) {
  for (int i = 0; i < NUM_LEDS; i++) leds[i] = (i % stride == 0) ? c : CRGB::Black;
}

// kurze Rueckmeldung beim Moduswechsel: Anzahl Blinker = Modus (1 Rot, 2 Flat, 3 Lightpainting), sehr dunkel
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
      fillStride(CRGB(FLAT_R, FLAT_G, FLAT_B), l.stride);
      break;
    }
    case MODE_PAINT: {
      FastLED.setBrightness(PAINT_BRIGHT[paintBright]);
      if (paintProg < N_COLORS) { fill_solid(leds, NUM_LEDS, PAINT_COLORS[paintProg]); break; }
      if (paintProg == PROG_CUSTOM) { fill_solid(leds, NUM_LEDS, customColor); break; }
      uint8_t fx = paintProg - N_COLORS;
      if (fx == FX_BLINK || fx == FX_BLINK_COLORS) {     // feste Zeiten in ms, Tempo wirkt hier nicht
        uint32_t takt = blinkOn + blinkOff, phase = t % takt;
        CRGB c = (fx == FX_BLINK) ? CRGB::White : CRGB(CHSV((t / takt) * 40, 255, 255));
        fill_solid(leds, NUM_LEDS, phase < blinkOn ? c : CRGB::Black);
        break;
      }
      t = (uint32_t)((uint64_t)t * fxSpeed / 100);
      if (fx == FX_FADE)        fill_solid(leds, NUM_LEDS, CHSV((t / 40) & 0xFF, 255, 255));        // Regenbogen-Verlauf ~10 s
      else if (fx == FX_BREATHE) fill_solid(leds, NUM_LEDS, CRGB(255, 180, 120).nscale8(beatsin8(20, 5, 255)));
      else if (fx == FX_STROBE)  fill_solid(leds, NUM_LEDS, ((t % 100) < 15) ? CRGB::White : CRGB::Black);
      break;
    }
    case MODE_WORK:
      FastLED.setBrightness(WORK_LEVELS[workLevel]);
      fill_solid(leds, NUM_LEDS, CRGB(255, 220, 180));
      break;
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
}
void onDouble() {
  if (!powerOn) return;
  if (mode == MODE_RED)   redLevel = (redLevel + countOf(RED_LEVELS) - 1) % countOf(RED_LEVELS);
  if (mode == MODE_FLAT)  { flatLevel = (flatLevel + countOf(FLAT_LEVELS) - 1) % countOf(FLAT_LEVELS); saveFlat(); }
  if (mode == MODE_PAINT) paintBright = (paintBright + 1) % countOf(PAINT_BRIGHT);
}
void onLong() {
  if (!powerOn) return;
  mode = Mode((mode + 1) % BUTTON_MODES);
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
      if (longFired && powerOn) mode = Mode((mode + BUTTON_MODES - 1) % BUTTON_MODES); // Moduswechsel von eben zuruecknehmen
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
button.on{background:#822;color:#fff}.row{margin:12px 0}input[type=range]{width:100%}label{display:block;margin-top:8px}
.sw{width:36px;height:36px;min-width:0;padding:0;border-radius:50%}</style></head><body>
<h1>Flatpanel</h1>
<div class="row" id="modes"><button data-m="0">Rot</button><button data-m="1">Flat</button><button data-m="2">Lightpainting</button><button data-m="3">Arbeitslicht</button></div>
<div id="m0"><label>Helligkeit Rot</label><input type="range" id="red" min="0" max="5"></div>
<div id="m1"><label>Flat-Stufe (0 = hellste)</label><input type="range" id="flat" min="0" max="7"></div>
<div id="m2"><div class="row" id="sw"></div>
<label>Eigene Farbe</label><input type="color" id="col" value="#ff7800">
<div class="row" id="fx"></div>
<label>Helligkeit</label><input type="range" id="bri" min="0" max="3">
<label>Tempo Regenbogen/Stroboskop (%)</label><input type="range" id="spd" min="25" max="400" step="25">
<label>Blinken: an (ms)</label><input type="number" id="ton" min="10" max="60000">
<label>Blinken: aus (ms)</label><input type="number" id="toff" min="10" max="60000"></div>
<div id="m3"><label>Helligkeit Arbeitslicht (rechts = hellste)</label><input type="range" id="work" min="0" max="4"></div>
<div class="row"><button id="pwr">Aus/An</button><button id="wifi">WLAN aus</button></div>
<script>
const C=["ffb478","ff0000","ff5000","ffff00","00ff00","00ffff","0000ff","a000ff","ff00ff"],F=["Regenbogen","Blinken weiß","Blinken bunt","Atmen","Stroboskop"];
let S={};const $=i=>document.getElementById(i);
function set(q){fetch("/set?"+q).then(r=>r.json()).then(show)}
function show(s){S=s;document.querySelectorAll("#modes button").forEach(b=>b.className=(b.dataset.m==s.mode?"on":""));
for(let i=0;i<4;i++)$("m"+i).style.display=(s.mode==i?"":"none");$("red").value=s.red;$("flat").value=s.flat;$("bri").value=s.bri;$("spd").value=s.spd;$("ton").value=s.ton;$("toff").value=s.toff;$("work").value=s.work;
document.querySelectorAll("#fx button").forEach((b,i)=>b.className=(s.prog==C.length+i?"on":""));}
document.querySelectorAll("#modes button").forEach(b=>b.onclick=()=>set("mode="+b.dataset.m));
C.forEach((c,i)=>{let b=document.createElement("button");b.className="sw";b.style.background="#"+c;b.onclick=()=>set("prog="+i);$("sw").appendChild(b)});
F.forEach((f,i)=>{let b=document.createElement("button");b.textContent=f;b.onclick=()=>set("prog="+(C.length+i));$("fx").appendChild(b)});
$("col").oninput=e=>set("col="+e.target.value.slice(1));
["red","flat","bri","spd","ton","toff","work"].forEach(k=>$(k).onchange=e=>set(k+"="+e.target.value));
$("pwr").onclick=()=>set("pwr=1");$("wifi").onclick=()=>{if(confirm("WLAN ausschalten? Wieder an nach neuem Einstecken."))set("wifi=0")};
fetch("/state").then(r=>r.json()).then(show);
</script></body></html>)HTML";

String stateJson() {
  char b[220];
  snprintf(b, sizeof(b), "{\"mode\":%d,\"on\":%d,\"red\":%d,\"flat\":%d,\"prog\":%d,\"bri\":%d,\"spd\":%d,\"blk\":%u,\"ton\":%u,\"toff\":%u,\"work\":%d}",
           (int)mode, (int)powerOn, redLevel, flatLevel, paintProg, paintBright, fxSpeed,
           (unsigned)blinkOn, (unsigned)blinkOn, (unsigned)blinkOff, workLevel);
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
  else if (k == "blk")  blinkOn = blinkOff = (uint32_t)constrain(v.toInt(), (long)BLINK_MIN, (long)BLINK_MAX);   // alt: An = Aus
  else if (k == "ton")  { blinkOn  = (uint32_t)constrain(v.toInt(), (long)BLINK_MIN, (long)BLINK_MAX); saveBlink(); }
  else if (k == "toff") { blinkOff = (uint32_t)constrain(v.toInt(), (long)BLINK_MIN, (long)BLINK_MAX); saveBlink(); }
  else if (k == "work") { workLevel = constrain((int)v.toInt(), 0, (int)countOf(WORK_LEVELS) - 1); mode = MODE_WORK; powerOn = true; }
  else if (k == "pwr")  onVeryLong();
  else if (k == "wifi") wifiOffRequested = true;
}
void handleSet() {
  for (int i = 0; i < server.args(); i++) applyArg(server.argName(i), server.arg(i));
  server.send(200, "application/json", stateJson());
}

// ---------- Bluetooth LE (fuer die Ausrichthilfe-App) ----------
#define BLE_SVC "7a1c0101-8f3b-4c55-9e1a-6d2b5a7c0001"
#define BLE_CMD "7a1c0102-8f3b-4c55-9e1a-6d2b5a7c0001"
#define BLE_STA "7a1c0103-8f3b-4c55-9e1a-6d2b5a7c0001"
BLECharacteristic *bleState = nullptr;
volatile bool bleConnected = false;
String blePending;
portMUX_TYPE bleMux = portMUX_INITIALIZER_UNLOCKED;
String lastSent;
class SrvCb : public BLEServerCallbacks {
  void onConnect(BLEServer *s) override { bleConnected = true; lastSent = ""; }
  void onDisconnect(BLEServer *s) override { bleConnected = false; s->startAdvertising(); }
};
class CmdCb : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *c) override {
    String v = String(c->getValue().c_str());
    portENTER_CRITICAL(&bleMux); blePending = v; portEXIT_CRITICAL(&bleMux);
  }
};
void bleInit() {
  BLEDevice::init("Flatpanel");
  BLEServer *srv = BLEDevice::createServer();
  srv->setCallbacks(new SrvCb());
  BLEService *svc = srv->createService(BLE_SVC);
  BLECharacteristic *cmd = svc->createCharacteristic(BLE_CMD, BLECharacteristic::PROPERTY_WRITE);
  cmd->setCallbacks(new CmdCb());
  bleState = svc->createCharacteristic(BLE_STA, BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
  bleState->addDescriptor(new BLE2902());
  String st = stateJson(); bleState->setValue((uint8_t *)st.c_str(), st.length());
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
  render();
  startWifi();
  bleInit();
}

void loop() {
  if (wifiOn) {
    dns.processNextRequest(); server.handleClient();
    if (wifiOffRequested) { delay(200); stopWifi(); }
  }
  pollButton();
  bleHandle();
  render();
  delay(5);
}
