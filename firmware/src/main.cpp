// Ausrichthilfe fuer den MSM Nomad (Polausrichtung Stativ/Wiege)
// Zeigt, wie weit Azimut (wahrer Sued bzw. Nord) und Polhoehe noch daneben liegen.
//
// Hardware: ESP32-C3 (SuperMini oder XIAO ESP32C3), OLED SSD1306/SH1106/SH1107 (I2C), Taster, LiPo + TP4056-Lader, Schiebeschalter
// Sensor (automatisch erkannt, alle am selben I2C-Bus):
//   a) GY-521 (MPU6050) + GY-273/GY-271 (QMC5883L, QMC5883P oder HMC5883L)
//   b) GY-87 (MPU6050 + HMC/QMC auf einer Platine)
//   c) BNO085 / BNO080 (z. B. Adafruit 4754, SparkFun, GY-BNO08x)
//
// Bedienung (ein Taster):
//   kurz          -> naechste Anzeige: LIBELLE -> PLATTE -> ACHSE -> ZIEL -> INFO
//   lang (1 s)    -> Menue. Im Menue: kurz = naechster Punkt, lang = auswaehlen
//
// Anzeigen:
//   LIBELLE: Stativ/Nivellierbasis waagrecht stellen (Geraet flach auflegen), Blase + Neigung laengs/quer.
//   PLATTE: Geraet liegt flach auf der Wiegenplatte (dort, wo der Nomad sitzt) oder ist auf deren 1/4"-Schraube
//           geschraubt. Wie herum es liegt, ist egal: gerechnet wird mit der Neigung der Platte.
//   ACHSE:  Die Pfeilspitze auf dem Deckel zeigt selbst zum Pol (z. B. Geraet an eine Kante angelegt).
//   Pfeile: <  >  = Wiege nach links/rechts drehen (du stehst hinter dem Tracker und schaust Richtung Pol)
//           ^  v  = Polhoehe hoeher/tiefer stellen.  "OK" = innerhalb 0.3 Grad.
//   ZIEL:   wie ACHSE, aber Sollwert = ein Himmelsobjekt (Menue "Ziel"). Braucht die Uhrzeit vom Handy.
//   Handy:  App (Bluetooth, siehe Ordner app/) schickt GPS-Position und Uhrzeit, zeigt die Werte live.
//   Fernausloeser (Menue): loest die Nikon Z50 II per Bluetooth aus, einzeln oder als Serie mit Intervall.
//           Option "Flatpanel": das LED-Flatpanel leuchtet bei jedem Bild kurz auf (Personen im Nachtfoto).
//           Menue "Handy verbinden" -> WLAN "Ausrichthilfe", Browser 192.168.4.1: Firmware-Update (und Uhrzeit/Ort von Hand).
//
// Erst-Einrichtung (Menue): 1. "6 Seiten"  2. "Kompass kal."  3. "Lage 180"  -> wird dauerhaft gespeichert.

#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Update.h>
#include <Adafruit_BNO08x.h>
#include <math.h>
#include <sys/time.h>
#include <NimBLEDevice.h>
#include "ble_update.h"

const int FW_VERSION = 4;   // bei jeder neuen Version erhoehen, die App vergleicht damit (siehe update/README.md)

// Typen vorab: die Arduino-IDE setzt automatisch erzeugte Funktions-Prototypen vor die erste Funktion,
// dort muessen diese Typen schon bekannt sein.
struct V3 { float x, y, z; };
struct Ziel { char name[18]; float ra, dec; };
struct Meas { bool ok; float az, alt; float feld, dip; };
struct __attribute__((packed)) KamNachricht { uint8_t stufe, zeit[8], id[8]; };          // Anmeldung bei der Kamera
struct FernSet { uint8_t modus, bel, pause, anzahl, start, aus; };                        // Einstellungen, Index in die Listen
// Ablauf einer Bilderserie. Ein Bild zaehlt erst, wenn die Kamera den Start der Aufnahme gemeldet hat;
// bleibt die Meldung aus (Verbindung weg, Kamera noch beschaeftigt), wird das Bild nachgeholt.
struct Serie {
  enum Phase { START, RUFT, BELICHTET, PAUSE, ENDE };
  static const uint32_t RESERVE = 300, NEU_NACH = 4000, VORLAUF = 700;   // ms; VORLAUF = Druck bis Meldung, nur fuer die Restzeit
  uint32_t bel = 0, pause = 0, start = 0; uint16_t anzahl = 0;           // ms; anzahl 0 = endlos
  Phase phase = START; uint32_t seit = 0, druckZeit = 0, zaehler = 0; uint16_t gemacht = 0;
  bool gedrueckt = false, gestoppt = false, neu = true;
  void begin(uint32_t t) { phase = START; seit = t; gemacht = 0; gedrueckt = gestoppt = false; neu = true; }
  bool schritt(uint32_t t, bool bereit, uint32_t z) {   // true = jetzt ausloesen
    if (phase == START && t - seit >= start) { phase = RUFT; neu = true; }
    if (phase == PAUSE && t - seit >= pause) { phase = RUFT; neu = true; }
    if (phase == BELICHTET && t - seit >= bel + RESERVE) {
      gemacht++; seit = t;
      phase = anzahl && gemacht >= anzahl ? ENDE : PAUSE;
    }
    if (phase != RUFT) return false;
    if (neu) { neu = false; zaehler = z; gedrueckt = false; }
    if (z != zaehler) { phase = BELICHTET; seit = t; return false; }
    if (gedrueckt && t - druckZeit >= NEU_NACH) gedrueckt = false;
    if (gedrueckt || !bereit) return false;
    gedrueckt = true; druckZeit = t;
    return true;
  }
  void stopp(uint32_t t) {   // ein laufendes Bild wird in der Kamera noch fertig und zaehlt mit
    if (phase == ENDE) return;
    if (phase == BELICHTET) gemacht++; else seit = t - bel;
    phase = ENDE; gestoppt = true;
  }
  static uint32_t rest(uint32_t dauer, uint32_t vorbei) { return dauer > vorbei ? dauer - vorbei : 0; }
  uint32_t bildRest(uint32_t t) const { return rest(bel, t - seit); }
  uint32_t phaseRest(uint32_t t) const {
    return phase == START ? rest(start, t - seit) : phase == PAUSE ? rest(pause, t - seit) : phase == BELICHTET ? bildRest(t) : 0;
  }
  uint32_t serieRest(uint32_t t) const {
    uint32_t offen = anzahl - gemacht, einBild = bel + RESERVE + VORLAUF;
    if (phase == ENDE || offen == 0) return 0;
    if (phase == BELICHTET) return bildRest(t) + (offen - 1) * (einBild + pause);
    return phaseRest(t) + offen * einBild + (offen - 1) * pause;
  }
};

// ---------- Anpassen ----------
#define PIN_SDA    6
#define PIN_SCL    7
// Testversion fuer einen XIAO ohne Sensoren und Display: mit -DTEST_XIAO kompilieren. BOOT ist dann der Taster,
// nach dem Start oeffnet sich direkt der Fernausloeser, das Menue wird auf dem seriellen Monitor mitgeschrieben.
#ifdef TEST_XIAO
#define PIN_BTN    9
#else
#define PIN_BTN    5      // Taster gegen GND
#endif
#define PIN_VBAT   3      // Akku ueber Teiler 100k/100k (Mitte an GPIO3)
#define PIN_LED    8      // blaue Onboard-LED (wird ausgeschaltet)
#define OLED_TYP    2     // 0 = 0,96" SSD1306 128x64, 1 = 1,3" SH1106 128x64, 2 = 1,5" SH1107 128x128
#define TOL_OK     0.3f   // Grad: ab hier "OK"

struct Ort { char name[12]; float lat; float lon; float decl; float dip; float feld; };
// Werte aus dem Erdmagnetfeldmodell WMM2025 fuer Januar 2027.
// lat: Breite (Sued negativ), lon: Laenge (Ost positiv), decl: Missweisung (Ost positiv), dip: Inklination, feld: Gesamtfeld in uT
Ort ORTE[] = {   // Kruger-Camps von Nord nach Sued: die Missweisung aendert sich im Park um 4,5 Grad!
  {"Punda Maria", -22.69f, 31.02f, -16.5f, -59.0f, 29.6f},
  {"Shingwedzi",  -23.11f, 31.43f, -17.3f, -59.1f, 29.6f},
  {"Letaba",      -23.85f, 31.58f, -18.5f, -59.6f, 29.5f},
  {"Olifants",    -24.01f, 31.74f, -18.8f, -59.6f, 29.5f},
  {"Satara",      -24.39f, 31.78f, -19.4f, -59.8f, 29.5f},
  {"Skukuza",     -24.99f, 31.59f, -20.3f, -60.2f, 29.3f},
  {"Lower Sabie", -25.12f, 31.92f, -20.7f, -60.2f, 29.4f},
  {"Pretoriusk.", -25.17f, 31.27f, -20.5f, -60.4f, 29.2f},
  {"Berg-en-Dal", -25.43f, 31.45f, -21.0f, -60.4f, 29.2f},
  {"Wilderness",  -33.99f, 22.58f, -29.1f, -63.5f, 25.7f},   // Wilderness/George
  {"Test Nord",    49.0f,   8.4f,   3.7f,  65.0f, 48.9f},    // Zuhause testen (Suedwest-DE), Ziel = Polarstern-Richtung
  {"Eigener Ort", -30.0f,  25.0f, -24.0f, -62.0f, 27.0f},    // wird vom Handy gesetzt (Menue "Handy verbinden")
};
const uint8_t ORT_EIGEN = sizeof(ORTE) / sizeof(ORTE[0]) - 1;
// Erdfeld im suedlichen Afrika (22-35 S, 16-33 O) als Naeherung an WMM2025/2027, Fehler < 0,6 Grad
bool feldModell(float la, float lo, Ort &o) {
  // Mitteleuropa (zum Testen zu Hause): einfache Naeherung an WMM2025 fuer 2027, ca. +-0,5 Grad in Deutschland
  if (la >= 43 && la <= 57 && lo >= -5 && lo <= 25) {
    o.decl = 3.2f + 0.32f * (lo - 7.8f);
    o.dip  = 64.2f + 0.72f * (la - 48.0f);
    o.feld = 48.4f + 0.27f * (la - 48.0f);
    return true;
  }
  if (la > -21 || la < -36 || lo < 15 || lo > 34) return false;
  o.decl = 22.71456f + 1.836891f*la + 0.406698f*lo + 0.017343f*la*la - 0.003827f*lo*lo + 0.021605f*la*lo;
  o.dip  = -41.029628f + 2.138687f*la + 0.576535f*lo + 0.038553f*la*la - 0.000835f*lo*lo + 0.009073f*la*lo;
  o.feld = 45.343471f + 0.90826f*la - 0.437422f*lo + 0.008622f*la*la + 0.007534f*lo*lo - 0.009576f*la*lo;
  return true;
}
// Ziele fuer die Anzeige ZIEL (J2000, Grad)
Ziel ZIELE[] = {
  {"Gr. Mag. Wolke", 80.89f, -69.76f},
  {"Kl. Mag. Wolke", 13.19f, -72.83f},
  {"Carina-Nebel", 161.27f, -59.68f},
  {"Kreuz d. Südens", 186.75f, -60.0f},
  {"Omega Centauri", 201.70f, -47.48f},
  {"47 Tucanae", 6.02f, -72.08f},
  {"Orionnebel", 83.82f, -5.39f},
  {"Milchstr.-Zentrum", 266.42f, -29.01f},
  {"Sigma Octantis", 317.19f, -88.96f},
  {"Polarstern", 37.95f, 89.26f},
  {"App-Ziel", 10.68f, 41.27f},   // wird von der Handy-App gesetzt (Liste mit Nord- und Suedhimmel)
};
const uint8_t N_ZIELE = sizeof(ZIELE) / sizeof(ZIELE[0]);
const uint8_t ZIEL_APP = N_ZIELE - 1;
bool zielAzAlt(const Ziel &z, const Ort &o, float &az, float &alt);   // steht weiter unten
const uint8_t N_ORTE = sizeof(ORTE) / sizeof(ORTE[0]);
const uint8_t KONTRAST[] = {0, 6, 30, 120, 255};   // Stufe 0 = dunkelste
const char *OTA_SSID = "Ausrichthilfe";
const char *OTA_PASS = "sternenhimmel";   // mind. 8 Zeichen
// ------------------------------

#if OLED_TYP == 2
// 1,5"-Module mit SH1107: falls das Bild verschoben ist, U8G2_SH1107_SEEED_128X128_F_HW_I2C oder ..._PIMORONI_... probieren
U8G2_SH1107_128X128_F_HW_I2C u8g2(U8G2_R2,   // R2 = 180 Grad gedreht (so wie das Display im Gehaeuse sitzt)
   U8X8_PIN_NONE, PIN_SCL, PIN_SDA);
const bool BIG = true;
#elif OLED_TYP == 1
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE, PIN_SCL, PIN_SDA);
const bool BIG = false;
#else
U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE, PIN_SCL, PIN_SDA);
const bool BIG = false;
#endif
Preferences prefs;
Adafruit_BNO08x bno(-1);

// ---------- Vektoren ----------
static V3 v3(float x, float y, float z) { V3 r = {x, y, z}; return r; }
static V3 operator+(V3 a, V3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static V3 operator-(V3 a, V3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static V3 operator*(V3 a, float s) { return v3(a.x * s, a.y * s, a.z * s); }
static float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V3 cross(V3 a, V3 b) { return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static float len(V3 a) { return sqrtf(dot(a, a)); }
static V3 norm(V3 a) { float l = len(a); return l > 1e-9f ? a * (1.0f / l) : v3(0, 0, 1); }
static float comp(V3 a, int i) { return i == 0 ? a.x : (i == 1 ? a.y : a.z); }
static float deg(float r) { return r * 57.2957795f; }
static float wrap180(float a) { while (a > 180) a -= 360; while (a <= -180) a += 360; return a; }
static float wrap360(float a) { while (a >= 360) a -= 360; while (a < 0) a += 360; return a; }

// ---------- Kalibrierung (dauerhaft) ----------
struct Cal {
  uint32_t magic;
  float magOff[3], magScl[3];   // Magnetometer: Hard-/Soft-Iron (in uT, im eigenen Achsensystem)
  int8_t map[9];                // Achsen-Zuordnung Magnetometer -> Beschleunigungssensor (3x3, Eintraege -1/0/1)
  float accOff[3], accScl[3];   // Beschleunigung: 6-Seiten-Kalibrierung
  float nc[3];                  // Gehaeuse-Normale (Deckel oben) im Sensor-System
  float feldRef;                // Feldstaerke bei der Kalibrierung (uT)
  uint8_t flags;                // Bit0 Kompass, Bit1 6-Seiten, Bit2 Lage
};
const uint32_t CAL_MAGIC = 0xA11C0DE3;
Cal cal;
enum { SCR_LIBELLE, SCR_PLATTE, SCR_ACHSE, SCR_KOMPASS, SCR_ZIEL, SCR_INFO, SCR_N };
uint8_t ortIdx = 0, kontrast = 1, screen = SCR_LIBELLE, zielIdx = 0;
bool zeitOk = false;   // Uhrzeit vom Handy erhalten (geht beim Ausschalten verloren)

void calDefaults() {
  memset(&cal, 0, sizeof(cal));
  cal.magic = CAL_MAGIC;
  for (int i = 0; i < 3; i++) { cal.magScl[i] = 1; cal.accScl[i] = 1; }
  cal.map[0] = cal.map[4] = cal.map[8] = 1;
  cal.nc[2] = 1;
  cal.feldRef = 0;
}
void saveAll() {
  prefs.putBytes("cal", &cal, sizeof(cal));
  prefs.putUChar("ort", ortIdx);
  prefs.putUChar("kon", kontrast);
  prefs.putUChar("ziel", zielIdx);
  prefs.putBytes("appziel", &ZIELE[ZIEL_APP], sizeof(Ziel));
  prefs.putBytes("eigen", &ORTE[ORT_EIGEN], sizeof(Ort));
}

// ---------- Sensoren ----------
enum MagTyp { MAG_NONE, MAG_QMC5883L, MAG_QMC5883P, MAG_HMC5883L };
const char *MAG_NAMES[] = {"-", "QMC5883L", "QMC5883P", "HMC5883L"};
MagTyp magTyp = MAG_NONE;
bool haveMpu = false, haveBno = false;
uint8_t mpuAddr = 0x68, bnoAcc = 0;
V3 rawAcc = {0, 0, 1}, rawMag = {1, 0, 0};   // rawAcc in g ("oben"), rawMag in uT (eigene Achsen)
bool newAcc = false, newMag = false;

bool i2cPresent(uint8_t a) { Wire.beginTransmission(a); return Wire.endTransmission() == 0; }
void wr(uint8_t a, uint8_t r, uint8_t v) { Wire.beginTransmission(a); Wire.write(r); Wire.write(v); Wire.endTransmission(); }
bool rd(uint8_t a, uint8_t r, uint8_t *buf, uint8_t n) {
  Wire.beginTransmission(a); Wire.write(r);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)a, (int)n) != n) return false;
  for (uint8_t i = 0; i < n; i++) buf[i] = Wire.read();
  return true;
}

void initSensors() {
  // 1) BNO085 / BNO080
  for (uint8_t a : {0x4A, 0x4B}) {
    if (i2cPresent(a) && bno.begin_I2C(a, &Wire)) { haveBno = true; break; }
  }
  if (haveBno) {
    Wire.setClock(100000);
    bno.enableReport(SH2_GRAVITY, 20000);
    bno.enableReport(SH2_MAGNETIC_FIELD_CALIBRATED, 20000);
    return;
  }
  // 2) MPU6050 (auch GY-87): aufwecken, Tiefpass 5 Hz, +-2 g, I2C-Bypass fuer den Kompass auf dem GY-87
  for (uint8_t a : {0x68, 0x69}) if (i2cPresent(a)) { mpuAddr = a; haveMpu = true; break; }
  if (haveMpu) {
    wr(mpuAddr, 0x6B, 0x01); delay(50);
    wr(mpuAddr, 0x1A, 0x03);   // Tiefpass 44 Hz (vorher 5 Hz = traege)
    wr(mpuAddr, 0x1C, 0x00);
    wr(mpuAddr, 0x6A, 0x00);
    wr(mpuAddr, 0x37, 0x02);
    delay(10);
  }
  // 3) Kompass (GY-87/HW-290: HMC5883L an 0x1E oder QMC5883L-Klon an 0x0D, beide hinter dem MPU-Bypass)
  //    bis zu 3 Versuche, weil manche Module nach dem Einschalten etwas brauchen
  uint8_t id[3];
  for (int versuch = 0; versuch < 3 && magTyp == MAG_NONE; versuch++) {
  if (versuch > 0) { delay(100); if (haveMpu) { wr(mpuAddr, 0x6A, 0x00); wr(mpuAddr, 0x37, 0x02); delay(20); } }
  if (i2cPresent(0x1E) && rd(0x1E, 0x0A, id, 3) && id[0] == 'H') {
    magTyp = MAG_HMC5883L;
    wr(0x1E, 0x00, 0x70);   // 8-fach mitteln, 15 Hz
    wr(0x1E, 0x01, 0x20);   // +-1,3 Gauss, 1090 LSB/Gauss
    wr(0x1E, 0x02, 0x00);   // Dauerbetrieb
  } else if (i2cPresent(0x0D)) {
    magTyp = MAG_QMC5883L;
    wr(0x0D, 0x0A, 0x80); delay(10);   // Soft-Reset
    wr(0x0D, 0x0B, 0x01);   // SET/RESET-Periode
    wr(0x0D, 0x09, 0x05);   // OSR 512, +-2 Gauss, 50 Hz, Dauerbetrieb
  } else if (i2cPresent(0x2C)) {
    magTyp = MAG_QMC5883P;
    wr(0x2C, 0x29, 0x06);   // Achsenvorzeichen
    wr(0x2C, 0x0B, 0x08);   // +-8 Gauss, SET/RESET an
    wr(0x2C, 0x0A, 0xCF);   // Dauerbetrieb, 200 Hz, Filter
  }
  }
  // Bypass wieder aus: mit Bypass an ist das Display am Bus nicht mehr erreichbar (GY-87 + GME128128)
  if (haveMpu) wr(mpuAddr, 0x37, 0x00);
}

void readSensors() {
  if (haveBno) {
    if (bno.wasReset()) {
      bno.enableReport(SH2_GRAVITY, 20000);
      bno.enableReport(SH2_MAGNETIC_FIELD_CALIBRATED, 20000);
    }
    sh2_SensorValue_t ev;
    while (bno.getSensorEvent(&ev)) {
      if (ev.sensorId == SH2_GRAVITY) {
        rawAcc = v3(ev.un.gravity.x, ev.un.gravity.y, ev.un.gravity.z) * (1.0f / 9.80665f); newAcc = true;
      } else if (ev.sensorId == SH2_MAGNETIC_FIELD_CALIBRATED) {
        rawMag = v3(ev.un.magneticField.x, ev.un.magneticField.y, ev.un.magneticField.z); newMag = true;
        bnoAcc = ev.status & 3;
      }
    }
    return;
  }
  uint8_t b[6];
  if (haveMpu && rd(mpuAddr, 0x3B, b, 6)) {
    rawAcc = v3((int16_t)(b[0] << 8 | b[1]), (int16_t)(b[2] << 8 | b[3]), (int16_t)(b[4] << 8 | b[5])) * (1.0f / 16384.0f);
    newAcc = true;
  }
  bool bypass = haveMpu && magTyp != MAG_NONE;
  if (bypass) wr(mpuAddr, 0x37, 0x02);   // Bypass nur kurz fuer die Kompass-Messung an
  switch (magTyp) {
    case MAG_QMC5883L:
      if (rd(0x0D, 0x00, b, 6))
        { rawMag = v3((int16_t)(b[1] << 8 | b[0]), (int16_t)(b[3] << 8 | b[2]), (int16_t)(b[5] << 8 | b[4])) * (1.0f / 120.0f); newMag = true; }
      break;
    case MAG_QMC5883P:
      if (rd(0x2C, 0x01, b, 6))
        { rawMag = v3((int16_t)(b[1] << 8 | b[0]), (int16_t)(b[3] << 8 | b[2]), (int16_t)(b[5] << 8 | b[4])) * (1.0f / 37.5f); newMag = true; }
      break;
    case MAG_HMC5883L:   // Reihenfolge X, Z, Y
      if (rd(0x1E, 0x03, b, 6))
        { rawMag = v3((int16_t)(b[0] << 8 | b[1]), (int16_t)(b[4] << 8 | b[5]), (int16_t)(b[2] << 8 | b[3])) * (1.0f / 10.9f); newMag = true; }
      break;
    default: break;
  }
  if (bypass) wr(mpuAddr, 0x37, 0x00);   // und gleich wieder aus, sonst ist das Display weg
}


// ---------- Luftdruck und Temperatur (BMP180 auf dem GY-87, auch BMP280) ----------
// Temperatur = im Gehaeuse (etwas waermer als draussen), fuer das Logbuch/Darks.
// Luftdruck-Trend ueber bis zu 3 Stunden als einfache Wetterwarnung.
uint8_t bmpTyp = 0, bmpAddr = 0;   // 0 = keiner, 1 = BMP180, 2 = BMP280
int16_t b1_ac1, b1_ac2, b1_ac3, b1_b1, b1_b2, b1_mc, b1_md; uint16_t b1_ac4, b1_ac5, b1_ac6;
uint16_t b2_t1, b2_p1; int16_t b2_t2, b2_t3, b2_p[10];
float bmpTemp = NAN, bmpDruck = NAN;          // Grad C, hPa (geglaettet)
float druckHist[19]; int druckN = 0;          // alle 10 min ein Wert, 3 Stunden
uint32_t lastBmp = 0, lastHist = 0;

void bmpInit() {
  uint8_t id;
  for (uint8_t a : {0x77, 0x76}) {
    if (!i2cPresent(a) || !rd(a, 0xD0, &id, 1)) continue;
    uint8_t c[24];
    if (id == 0x55 && rd(a, 0xAA, c, 22)) {
      auto s16 = [&](int i) { return (int16_t)(c[i] << 8 | c[i + 1]); };
      b1_ac1 = s16(0); b1_ac2 = s16(2); b1_ac3 = s16(4); b1_ac4 = (uint16_t)s16(6); b1_ac5 = (uint16_t)s16(8); b1_ac6 = (uint16_t)s16(10);
      b1_b1 = s16(12); b1_b2 = s16(14); b1_mc = s16(18); b1_md = s16(20);
      bmpTyp = 1; bmpAddr = a; return;
    }
    if ((id == 0x58 || id == 0x60) && rd(a, 0x88, c, 24)) {   // BMP280 (0x60 = BME280, Feuchte wird nicht genutzt)
      auto u = [&](int i) { return (uint16_t)(c[i + 1] << 8 | c[i]); };
      b2_t1 = u(0); b2_t2 = (int16_t)u(2); b2_t3 = (int16_t)u(4); b2_p1 = u(6);
      for (int k = 2; k <= 9; k++) b2_p[k] = (int16_t)u(6 + (k - 1) * 2);
      wr(a, 0xF5, 0xB0); wr(a, 0xF4, 0x57);   // 1 s Takt, Filter 16, Normalbetrieb
      bmpTyp = 2; bmpAddr = a; return;
    }
  }
}
bool bmpLesen(float &t, float &p) {
  uint8_t b[6];
  if (bmpTyp == 1) {
    const int oss = 3;
    wr(bmpAddr, 0xF4, 0x2E); delay(5);
    if (!rd(bmpAddr, 0xF6, b, 2)) return false;
    int32_t ut = b[0] << 8 | b[1];
    wr(bmpAddr, 0xF4, 0x34 + (oss << 6)); delay(26);
    if (!rd(bmpAddr, 0xF6, b, 3)) return false;
    int32_t up = (((int32_t)b[0] << 16) | ((int32_t)b[1] << 8) | b[2]) >> (8 - oss);
    int32_t x1 = ((ut - (int32_t)b1_ac6) * (int32_t)b1_ac5) >> 15;
    int32_t x2 = ((int32_t)b1_mc << 11) / (x1 + b1_md);
    int32_t b5 = x1 + x2;
    t = ((b5 + 8) >> 4) / 10.0f;
    int32_t b6 = b5 - 4000;
    x1 = (b1_b2 * ((b6 * b6) >> 12)) >> 11; x2 = (b1_ac2 * b6) >> 11;
    int32_t x3 = x1 + x2, b3 = ((((int32_t)b1_ac1 * 4 + x3) << oss) + 2) / 4;
    x1 = (b1_ac3 * b6) >> 13; x2 = (b1_b1 * ((b6 * b6) >> 12)) >> 16; x3 = ((x1 + x2) + 2) >> 2;
    uint32_t b4 = ((uint32_t)b1_ac4 * (uint32_t)(x3 + 32768)) >> 15;
    uint32_t b7 = ((uint32_t)up - b3) * (uint32_t)(50000 >> oss);
    int32_t pa = b7 < 0x80000000 ? (b7 * 2) / b4 : (b7 / b4) * 2;
    x1 = (pa >> 8) * (pa >> 8); x1 = (x1 * 3038) >> 16; x2 = (-7357 * pa) >> 16;
    pa += (x1 + x2 + 3791) >> 4;
    p = pa / 100.0f; return true;
  }
  if (bmpTyp == 2) {
    if (!rd(bmpAddr, 0xF7, b, 6)) return false;
    int32_t ap = ((int32_t)b[0] << 12) | ((int32_t)b[1] << 4) | (b[2] >> 4);
    int32_t at = ((int32_t)b[3] << 12) | ((int32_t)b[4] << 4) | (b[5] >> 4);
    double v1 = (at / 16384.0 - b2_t1 / 1024.0) * b2_t2;
    double v2 = (at / 131072.0 - b2_t1 / 8192.0); v2 = v2 * v2 * b2_t3;
    double tf = v1 + v2; t = tf / 5120.0;
    v1 = tf / 2.0 - 64000.0; v2 = v1 * v1 * b2_p[6] / 32768.0; v2 += v1 * b2_p[5] * 2.0; v2 = v2 / 4.0 + b2_p[4] * 65536.0;
    v1 = (b2_p[3] * v1 * v1 / 524288.0 + b2_p[2] * v1) / 524288.0; v1 = (1.0 + v1 / 32768.0) * b2_p1;
    if (v1 == 0) return false;
    double pa = 1048576.0 - ap; pa = (pa - v2 / 4096.0) * 6250.0 / v1;
    v1 = b2_p[9] * pa * pa / 2147483648.0; v2 = pa * b2_p[8] / 32768.0; pa += (v1 + v2 + b2_p[7]) / 16.0;
    p = pa / 100.0; return true;
  }
  return false;
}
// im loop(): alle 10 s messen, alle 10 min einen Wert fuer den Trend merken
void bmpSchritt() {
  if (!bmpTyp || millis() - lastBmp < 10000) return;
  lastBmp = millis();
  float t, p;
  if (!bmpLesen(t, p) || p < 300 || p > 1200) return;
  bmpTemp = isnan(bmpTemp) ? t : bmpTemp + (t - bmpTemp) * 0.3f;
  bmpDruck = isnan(bmpDruck) ? p : bmpDruck + (p - bmpDruck) * 0.3f;
  if (druckN == 0 || millis() - lastHist >= 600000UL) {
    lastHist = millis();
    if (druckN == 19) { memmove(druckHist, druckHist + 1, 18 * sizeof(float)); druckN = 18; }
    druckHist[druckN++] = bmpDruck;
  }
}
// Aenderung in hPa, hochgerechnet auf 3 Stunden (NAN, solange weniger als 40 min Daten)
float druckTrend3h() {
  if (druckN < 1) return NAN;
  float span = (druckN - 1) * 10.0f + (millis() - lastHist) / 60000.0f;
  if (span < 40) return NAN;
  return (bmpDruck - druckHist[0]) * 180.0f / span;
}

bool sensorsOk() { return haveBno || (haveMpu && magTyp != MAG_NONE); }
const char *sensorName() {
  static char s[24];
  if (haveBno) return "BNO08x";
  snprintf(s, sizeof(s), "%s+%s", haveMpu ? "MPU6050" : "-", MAG_NAMES[magTyp]);
  return s;
}

V3 applyMap(const int8_t *m, V3 a) {
  return v3(m[0] * a.x + m[1] * a.y + m[2] * a.z, m[3] * a.x + m[4] * a.y + m[5] * a.z, m[6] * a.x + m[7] * a.y + m[8] * a.z);
}
V3 accCal(V3 a) { return v3((a.x - cal.accOff[0]) / cal.accScl[0], (a.y - cal.accOff[1]) / cal.accScl[1], (a.z - cal.accOff[2]) / cal.accScl[2]); }
V3 magHS(V3 m) {   // nur Hard-/Soft-Iron (eigene Achsen)
  if (haveBno) return m;
  return v3((m.x - cal.magOff[0]) * cal.magScl[0], (m.y - cal.magOff[1]) * cal.magScl[1], (m.z - cal.magOff[2]) * cal.magScl[2]);
}
V3 magCal(V3 m) { return haveBno ? m : applyMap(cal.map, magHS(m)); }

// geglaettete, kalibrierte Werte (Sensor-System)
V3 fUp = {0, 0, 1}, fMag = {1, 0, 0};
void filterStep() {
  readSensors();
  // anpassende Glaettung: bei Bewegung folgt die Anzeige schnell, in Ruhe wird sie ruhig und genau
  if (newAcc) { V3 a = accCal(rawAcc); float k = len(a - fUp) > 0.03f ? 0.5f : 0.08f; fUp = fUp + (a - fUp) * k; newAcc = false; }
  if (newMag) { V3 g = magCal(rawMag); float k = len(g - fMag) > 0.05f * fmaxf(len(fMag), 1e-3f) ? 0.5f : 0.08f; fMag = fMag + (g - fMag) * k; newMag = false; }
}

// ---------- Taster ----------
uint32_t btnDown = 0; bool btnHeld = false, longFired = false;
int btnEvent() {   // 0 nichts, 1 kurz, 2 lang
  bool p = digitalRead(PIN_BTN) == LOW;
  uint32_t t = millis();
  if (p && !btnHeld) { btnHeld = true; btnDown = t; longFired = false; }
  if (p && btnHeld && !longFired && t - btnDown > 900) { longFired = true; return 2; }
  if (!p && btnHeld) { btnHeld = false; if (!longFired && t - btnDown > 30) return 1; }
  return 0;
}

// ---------- Anzeige-Helfer ----------
void applyContrast() {
  u8g2.setContrast(KONTRAST[kontrast]);
#if OLED_TYP != 2   // beim 1,5" SH1107 (GME128128) machen diese Befehle das Display ganz dunkel
  if (kontrast == 0) { u8g2.sendF("ca", 0xD9, 0x11); u8g2.sendF("ca", 0xDB, 0x00); }   // extra dunkel
  else               { u8g2.sendF("ca", 0xD9, 0xF1); u8g2.sendF("ca", 0xDB, 0x40); }
#endif
}
// Zeile in der gewuenschten Schrift; passt sie nicht in die Breite, automatisch die kleine 5x8-Schrift
void drawFit(int x, int y, const char *s, const uint8_t *font) {
  u8g2.setFont(font);
  if (x + u8g2.getUTF8Width(s) > 128) u8g2.setFont(u8g2_font_5x8_tf);
  u8g2.drawUTF8(x, y, s);
}
void msg(const char *a, const char *b = "", const char *c = "", const char *d = "", const char *e = "") {
  u8g2.clearBuffer();
  const char *l[] = {a, b, c, d, e};
  for (int i = 0; i < 5; i++) drawFit(0, 10 + i * 12, l[i], u8g2_font_6x10_tf);
  u8g2.sendBuffer();
}
int waitButton() { int e; while ((e = btnEvent()) == 0) { filterStep(); delay(10); } return e; }

float battVolt() {
  uint32_t mv = 0; for (int i = 0; i < 8; i++) mv += analogReadMilliVolts(PIN_VBAT);
  return mv / 8.0f * 2.0f / 1000.0f;
}
int battPct(float v) {
  if (v < 2.5f) return -1;   // kein Akku angeschlossen (USB)
  const float t[] = {3.30f, 3.60f, 3.70f, 3.75f, 3.80f, 3.87f, 3.95f, 4.05f, 4.15f};
  for (int i = 0; i < 9; i++) if (v < t[i]) return i * 100 / 8;
  return 100;
}

// ---------- Lade-Erkennung ----------
// Der XIAO meldet nicht, ob er laedt. Erkannt wird es am Spannungsverlauf des Akkus:
// Sprung nach oben = Ladegeraet angesteckt, Sprung nach unten = abgesteckt, langsamer Anstieg ueber 3 min = laedt.
// "voll": beim Laden 1 min lang ueber 4,17 V.
float akkuHist[36]; int akkuN = 0; float akkuSum = 0; int akkuCnt = 0;
uint8_t ladeStatus = 0;   // 0 = entlaedt/unbekannt, 1 = laedt, 2 = voll
uint32_t vollSeit = 0, lastAkku = 0;
void akkuSchritt() {
  if (millis() - lastAkku < 500) return;
  lastAkku = millis();
  akkuSum += battVolt(); akkuCnt++;
  if (akkuCnt < 10) return;                     // alle 5 s ein gemittelter Wert
  float v = akkuSum / akkuCnt; akkuSum = 0; akkuCnt = 0;
  if (v < 2.5f) { ladeStatus = 0; akkuN = 0; vollSeit = 0; return; }   // kein Akku
  float vor20s = akkuN >= 4 ? akkuHist[(akkuN - 4) % 36] : v;
  float vor3min = akkuN >= 36 ? akkuHist[akkuN % 36] : NAN;
  if (v - vor20s > 0.035f) ladeStatus = 1;
  else if (vor20s - v > 0.035f) { ladeStatus = 0; vollSeit = 0; }
  else if (!isnan(vor3min) && v - vor3min > 0.015f && ladeStatus == 0) ladeStatus = 1;
  else if (!isnan(vor3min) && vor3min - v > 0.015f && ladeStatus == 1) ladeStatus = 0;
  if (ladeStatus == 1 && v >= 4.17f) { if (!vollSeit) vollSeit = millis(); else if (millis() - vollSeit > 60000) ladeStatus = 2; }
  else if (ladeStatus == 1) vollSeit = 0;
  if (ladeStatus == 2 && v < 4.10f) { ladeStatus = 0; vollSeit = 0; }
  akkuHist[akkuN % 36] = v; akkuN++;
}

// ---------- Kalibrier-Routinen ----------
// 1) 6 Seiten: Gehaeuse nacheinander auf alle 6 Seiten legen (Tisch muss nicht exakt waagrecht sein)
void calSixSides() {
  float pos[3] = {0, 0, 0}, neg[3] = {0, 0, 0}; bool got[6] = {false};
  const char *lab[6] = {"X+", "X-", "Y+", "Y-", "Z+", "Z-"};
  V3 buf[40]; int n = 0; uint32_t last = 0;
  while (true) {
    int e = btnEvent();
    if (e == 2) { msg("Abgebrochen"); delay(1000); return; }
    if (millis() - last < 25) { delay(2); continue; }
    last = millis();
    readSensors();
    if (!newAcc) continue;
    newAcc = false;
    buf[n++ % 40] = rawAcc;
    // still? (letzte 40 Werte = 1 s)
    int done = 0; for (int i = 0; i < 6; i++) done += got[i];
    char l2[32] = "", l3[32] = "";
    for (int i = 0; i < 6; i++) { strcat(l2, lab[i]); strcat(l2, got[i] ? "* " : "_ "); }
    if (n >= 40) {
      V3 mean = {0, 0, 0}; for (int i = 0; i < 40; i++) mean = mean + buf[i]; mean = mean * (1.0f / 40);
      float dev = 0; for (int i = 0; i < 40; i++) dev = fmaxf(dev, len(buf[i] - mean));
      int ax = 0; for (int i = 1; i < 3; i++) if (fabsf(comp(mean, i)) > fabsf(comp(mean, ax))) ax = i;
      float v = comp(mean, ax);
      if (dev < 0.015f && fabsf(v) > 0.6f) {   // 0,6: MPU6050 hat oft bis 0,25 g Z-Offset
        int slot = ax * 2 + (v < 0);
        if (!got[slot]) { got[slot] = true; if (v > 0) pos[ax] = v; else neg[ax] = v; n = 0; }
        snprintf(l3, sizeof(l3), "liegt: %s ruhig", lab[slot]);
      } else if (dev < 0.015f) snprintf(l3, sizeof(l3), "flach legen %c%+.2f", 'x' + ax, v);
      else snprintf(l3, sizeof(l3), "...still halten");
    }
    if (done == 6) break;
    msg("6 SEITEN", "Auf jede Seite legen,", l3, l2, "lang = Abbruch");
  }
  for (int i = 0; i < 3; i++) { cal.accOff[i] = (pos[i] + neg[i]) / 2; cal.accScl[i] = (pos[i] - neg[i]) / 2; }
  cal.flags |= 2; saveAll();
  char a[32], b[32];
  snprintf(a, sizeof(a), "Off %.3f %.3f %.3f", cal.accOff[0], cal.accOff[1], cal.accOff[2]);
  snprintf(b, sizeof(b), "Scl %.3f %.3f %.3f", cal.accScl[0], cal.accScl[1], cal.accScl[2]);
  msg("6 Seiten gespeichert", a, b, "", "Taste = weiter"); waitButton();
}

// 2) Kompass: langsam in alle Richtungen drehen. Danach Ellipsoid-Fit + automatische Achsen-Erkennung.
const int MAXS = 500;
V3 sMag[MAXS], sAcc[MAXS];

bool solve6(double A[6][7]) {   // Gauss-Elimination, Ergebnis in Spalte 6
  for (int c = 0; c < 6; c++) {
    int p = c; for (int r = c + 1; r < 6; r++) if (fabs(A[r][c]) > fabs(A[p][c])) p = r;
    if (fabs(A[p][c]) < 1e-12) return false;
    for (int k = 0; k < 7; k++) { double t = A[c][k]; A[c][k] = A[p][k]; A[p][k] = t; }
    for (int r = 0; r < 6; r++) if (r != c) {
      double f = A[r][c] / A[c][c];
      for (int k = c; k < 7; k++) A[r][k] -= f * A[c][k];
    }
  }
  for (int r = 0; r < 6; r++) A[r][6] /= A[r][r];
  return true;
}

void calCompass() {
  if (haveBno) {
    msg("BNO08x kalibriert", "sich selbst: langsam", "in alle Richtungen", "drehen bis Gen. 3/3.", "Taste = fertig");
    while (btnEvent() == 0) {
      filterStep();
      char l[24]; snprintf(l, sizeof(l), "Genauigkeit %d/3", bnoAcc);
      msg("BNO08x Kompass-Kal.", "langsam in alle", "Richtungen drehen", l, "Taste = speichern");
      delay(50);
    }
    sh2_saveDcdNow();
    cal.feldRef = len(fMag); cal.flags |= 1; saveAll();
    msg("Gespeichert"); delay(1000); return;
  }
  int n = 0; uint32_t t0 = millis(), last = 0; uint8_t oct = 0;
  V3 mn = {1e9, 1e9, 1e9}, mx = {-1e9, -1e9, -1e9};
  while (true) {
    int e = btnEvent();
    if (e == 2) { msg("Abgebrochen"); delay(1000); return; }
    if (e == 1 && n >= 150) break;
    if (n >= MAXS || millis() - t0 > 90000) break;
    if (millis() - last < 30) { delay(2); continue; }
    last = millis();
    readSensors();
    if (!newMag || !newAcc) continue;
    newMag = newAcc = false;
    V3 m = rawMag;
    // nur aufnehmen, wenn sich die Richtung um > 4 Grad geaendert hat
    if (n > 0 && dot(norm(m - (mn + mx) * 0.5f), norm(sMag[n - 1] - (mn + mx) * 0.5f)) > 0.9976f) continue;
    sMag[n] = m; sAcc[n] = rawAcc; n++;
    mn = v3(fminf(mn.x, m.x), fminf(mn.y, m.y), fminf(mn.z, m.z));
    mx = v3(fmaxf(mx.x, m.x), fmaxf(mx.y, m.y), fmaxf(mx.z, m.z));
    V3 c = norm(m - (mn + mx) * 0.5f);
    oct |= 1 << ((c.x > 0) | ((c.y > 0) << 1) | ((c.z > 0) << 2));
    char l3[24], l4[24]; int no = 0; for (int i = 0; i < 8; i++) no += (oct >> i) & 1;
    snprintf(l3, sizeof(l3), "Punkte %d  Oktanten %d/8", n, no);
    snprintf(l4, sizeof(l4), "%s", n >= 150 && no == 8 ? "Taste = fertig" : "weiterdrehen...");
    msg("KOMPASS KAL.", "langsam in ALLE Richt.", "drehen (auch kopfüber)", l3, l4);
  }
  // Ellipsoid (achsparallel): A x^2 + B y^2 + C z^2 + D x + E y + F z = 1
  double M[6][7]; memset(M, 0, sizeof(M));
  for (int i = 0; i < n; i++) {
    double r[6] = {sMag[i].x * sMag[i].x, sMag[i].y * sMag[i].y, sMag[i].z * sMag[i].z, sMag[i].x, sMag[i].y, sMag[i].z};
    for (int a = 0; a < 6; a++) { for (int b = 0; b < 6; b++) M[a][b] += r[a] * r[b]; M[a][6] += r[a]; }
  }
  bool ok = solve6(M);
  double A = M[0][6], B = M[1][6], C = M[2][6];
  if (ok && A > 0 && B > 0 && C > 0) {
    double cx = -M[3][6] / (2 * A), cy = -M[4][6] / (2 * B), cz = -M[5][6] / (2 * C);
    double G = 1 + A * cx * cx + B * cy * cy + C * cz * cz;
    double rx = sqrt(G / A), ry = sqrt(G / B), rz = sqrt(G / C), rm = (rx + ry + rz) / 3;
    cal.magOff[0] = cx; cal.magOff[1] = cy; cal.magOff[2] = cz;
    cal.magScl[0] = rm / rx; cal.magScl[1] = rm / ry; cal.magScl[2] = rm / rz;
  } else {   // Notloesung Min/Max
    for (int i = 0; i < 3; i++) {
      float lo = comp(mn, i), hi = comp(mx, i), r = (comp(mx - mn, 0) + comp(mx - mn, 1) + comp(mx - mn, 2)) / 6;
      cal.magOff[i] = (lo + hi) / 2; cal.magScl[i] = r / ((hi - lo) / 2);
    }
  }
  // Achsen-Erkennung: richtige Zuordnung -> Winkel zwischen Schwerkraft und Magnetfeld bleibt konstant
  float best = 1e9, second = 1e9; int8_t bestMap[9]; float bestMean = 0, rsum = 0;
  int perm[6][3] = {{0,1,2},{0,2,1},{1,0,2},{1,2,0},{2,0,1},{2,1,0}};
  for (int p = 0; p < 6; p++) for (int s = 0; s < 8; s++) {
    int8_t m[9] = {0};
    for (int r = 0; r < 3; r++) m[r * 3 + perm[p][r]] = (s >> r) & 1 ? -1 : 1;
    int det = m[0] * (m[4] * m[8] - m[5] * m[7]) - m[1] * (m[3] * m[8] - m[5] * m[6]) + m[2] * (m[3] * m[7] - m[4] * m[6]);
    if (det != 1) continue;
    double sum = 0, sq = 0; int k = 0;
    for (int i = 0; i < n; i++) {
      V3 a = (cal.flags & 2) ? accCal(sAcc[i]) : sAcc[i];
      if (fabsf(len(a) - 1) > 0.08f) continue;
      float d = dot(norm(a), norm(applyMap(m, magHS(sMag[i]))));
      sum += d; sq += d * d; k++;
    }
    if (k < 50) continue;
    float var = sq / k - (sum / k) * (sum / k);
    if (var < best) { second = best; best = var; memcpy(bestMap, m, 9); bestMean = sum / k; }
    else if (var < second) second = var;
  }
  for (int i = 0; i < n; i++) rsum += len(magHS(sMag[i]));
  if (best < 1e8) memcpy(cal.map, bestMap, 9);
  cal.feldRef = rsum / n;
  cal.flags |= 1; saveAll();
  char a[32], b[32], c[32];
  snprintf(a, sizeof(a), "Feld %.1f uT", cal.feldRef);
  snprintf(b, sizeof(b), "Inklination %.1f", -deg(asinf(fmaxf(-1, fminf(1, bestMean)))));
  snprintf(c, sizeof(c), "Streuung %.1f %s", deg(sqrtf(fmaxf(best, 0))), best < 0.3f * second ? "eindeutig" : "UNSICHER");
  msg("Kompass gespeichert", a, b, c, "Taste = weiter"); waitButton();
}

// 3) Lage: Gehaeuse-Normale im Sensor-System. Zwei Messungen, dazwischen 180 Grad gedreht.
V3 avgUp(int ms) {
  V3 s = {0, 0, 0}; int k = 0; uint32_t t0 = millis();
  while (millis() - t0 < (uint32_t)ms) { readSensors(); if (newAcc) { s = s + norm(accCal(rawAcc)); k++; newAcc = false; } delay(10); }
  return norm(s * (1.0f / (k ? k : 1)));
}
void calLage() {
  msg("LAGE 180", "Deckel oben auf eine", "feste Fläche legen,", "Umriss merken.", "Taste = messen");
  if (waitButton() == 2) return;
  msg("Messe...", "still halten"); delay(500); V3 u1 = avgUp(2000);
  msg("LAGE 180", "Jetzt um 180 Grad", "drehen, gleiche Stelle", "(Umriss), Deckel oben.", "Taste = messen");
  if (waitButton() == 2) return;
  msg("Messe...", "still halten"); delay(500); V3 u2 = avgUp(2000);
  V3 n = norm(u1 + u2);
  cal.nc[0] = n.x; cal.nc[1] = n.y; cal.nc[2] = n.z; cal.flags |= 4; saveAll();
  char a[32], b[32];
  snprintf(a, sizeof(a), "Sensor schief %.2f", deg(acosf(fminf(1, fabsf(n.z)))));
  snprintf(b, sizeof(b), "Fläche schief %.2f", deg(acosf(fminf(1, dot(u1, n)))));
  msg("Lage gespeichert", a, b, "", "Taste = weiter"); waitButton();
}

// Richtung der Pfeilspitze (Gehaeuse-Nase) im System des Beschleunigungssensors (X-/Y-Pfeil auf der Sensorplatine).
// Zeigt der X-Pfeil auf der Platine zur Nase: v3(1,0,0). Zeigt er nach hinten: v3(-1,0,0).
// Zeigt der Y-Pfeil zur Nase: v3(0,1,0), Y-Pfeil nach hinten: v3(0,-1,0).
const V3 GEH_X = v3(0, 1, 0);   // HW-290 im Gehaeuse: Y-Pfeil der Platine zeigt zur Nase

// ---------- Messung ----------
// Weltachsen im Sensor-System: oben = fUp, Ost = unten x Feld, Nord = Ost x unten
Meas measure(bool plate) {
  Meas r = {false, 0, 0, 0, 0};
  V3 up = norm(fUp), down = up * -1.0f;
  V3 east = cross(down, fMag);
  if (len(east) < 1e-3f) return r;
  east = norm(east);
  V3 north = cross(east, down);
  V3 nc = norm(v3(cal.nc[0], cal.nc[1], cal.nc[2]));
  const Ort &o = ORTE[ortIdx];
  if (plate) {   // Platte: Normale kippt um die Polhoehe vom Pol weg
    float nn = dot(nc, north), ne = dot(nc, east), nu = dot(nc, up);
    r.alt = deg(acosf(fmaxf(-1, fminf(1, nu))));
    r.az = wrap360(deg(atan2f(ne, nn)) + 180.0f + o.decl);
    r.ok = r.alt > 4.0f;
  } else {       // Achse: Gehaeuse-X (Pfeil auf dem Deckel)
    V3 x = norm(GEH_X - nc * dot(nc, GEH_X));
    r.alt = deg(asinf(fmaxf(-1, fminf(1, dot(x, up)))));
    r.az = wrap360(deg(atan2f(dot(x, east), dot(x, north))) + o.decl);
    r.ok = fabsf(r.alt) < 80.0f;
  }
  r.feld = len(fMag);
  r.dip = deg(asinf(fmaxf(-1, fminf(1, dot(norm(fMag), down)))));
  return r;
}

void drawDeg(int x, int y) { u8g2.drawCircle(x, y, 2); }
// eine Zeile: Pfeil + grosse Abweichung + kleine Ist/Soll-Werte
// klein (128x64): Zeile 24 px hoch, Ist/Soll rechts.  gross (128x128): Zeile 54 px, Ist/Soll als Textzeile oben.
void drawArrow(int x, int y, int sz, float delta, bool horiz) {   // sz = Hoehe
  int h = sz / 2, w = sz * 4 / 5;
  if (horiz) {   // delta > 0: zu weit im Uhrzeigersinn -> nach links drehen
    if (delta > 0) u8g2.drawTriangle(x, y + h, x + w, y, x + w, y + sz);
    else           u8g2.drawTriangle(x + w, y + h, x, y, x, y + sz);
  } else {       // delta > 0: zu hoch -> runter
    if (delta > 0) u8g2.drawTriangle(x, y + 2, x + sz - 2, y + 2, x + h - 1, y + sz);
    else           u8g2.drawTriangle(x, y + sz, x + sz - 2, y + sz, x + h - 1, y + 2);
  }
}
void drawRow(int y, const char *lab, float delta, float ist, float soll, bool horiz, bool valid) {
  char s[24];
  float a = fabsf(delta);
  if (BIG) {
    if (valid) snprintf(s, sizeof(s), "%s %.1f  Ziel %.1f", lab, ist, soll);
    else snprintf(s, sizeof(s), "%s --  Ziel %.1f", lab, soll);
    drawFit(0, y + 9, s, u8g2_font_6x10_tf);
    u8g2.setFont(u8g2_font_logisoso32_tr);
    if (!valid) { u8g2.drawUTF8(40, y + 48, "--"); return; }
    if (a < TOL_OK) { u8g2.drawUTF8(0, y + 48, "OK"); return; }
    drawArrow(0, y + 14, 34, delta, horiz);
    snprintf(s, sizeof(s), a >= 100 ? "%.0f" : "%.1f", a);
    int w = u8g2.drawUTF8(40, y + 48, s);
    u8g2.drawCircle(40 + w + 5, y + 18, 3);
    return;
  }
  u8g2.setFont(u8g2_font_5x8_tf);
  u8g2.drawUTF8(96, y + 7, lab);
  if (valid) { snprintf(s, sizeof(s), "%.1f", ist); u8g2.drawUTF8(96, y + 15, s); }
  snprintf(s, sizeof(s), "%.1f", soll); u8g2.drawUTF8(96, y + 23, s);
  u8g2.setFont(u8g2_font_logisoso20_tr);
  if (!valid) { u8g2.drawUTF8(26, y + 22, "--"); return; }
  if (a < TOL_OK) { u8g2.drawUTF8(0, y + 22, "OK"); return; }
  drawArrow(0, y + 1, 20, delta, horiz);
  snprintf(s, sizeof(s), a >= 100 ? "%.0f" : "%.1f", a);
  int w = u8g2.drawUTF8(26, y + 22, s);
  drawDeg(26 + w + 3, y + 3);
}

void drawMain() {
  const Ort &o = ORTE[ortIdx];
  bool plate = screen == SCR_PLATTE;
  Meas m = measure(plate);
  float azSoll = o.lat < 0 ? 180.0f : 0.0f, altSoll = fabsf(o.lat);
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_5x8_tf);
  char h[32];
  bool stoer = cal.feldRef > 1 && o.feld > 1 && (fabsf(m.feld / cal.feldRef - 1) > 0.08f || fabsf(m.dip - o.dip) > 5.0f);
  int bp = battPct(battVolt());
  if (stoer && (millis() / 500) % 2) snprintf(h, sizeof(h), "STÖRFELD? Metall weg!");
  else if (!(cal.flags & 1)) snprintf(h, sizeof(h), "%s  KOMPASS KAL.!", plate ? "PLATTE" : "ACHSE");
  else if (bp >= 0 && ladeStatus == 2) snprintf(h, sizeof(h), "%s %s voll", plate ? "PLATTE" : "ACHSE", o.name);
  else if (bp >= 0) snprintf(h, sizeof(h), "%s %s %d%%%s", plate ? "PLATTE" : "ACHSE", o.name, bp, ladeStatus == 1 ? "+" : "");
  else snprintf(h, sizeof(h), "%s %s USB", plate ? "PLATTE" : "ACHSE", o.name);
  u8g2.drawUTF8(0, 7, h);
  drawRow(BIG ? 14 : 10, "AZ", wrap180(m.az - azSoll), m.az, azSoll, true, m.ok);
  drawRow(BIG ? 72 : 38, "HÖHE", m.alt - altSoll, m.alt, altSoll, false, true);
  u8g2.sendBuffer();
}

// KOMPASS: Richtung der Pfeilspitze (geografisch, Missweisung eingerechnet) + Kompassrose.
// Die Rose dreht sich: oben = Pfeilspitze. Der Himmelspol (Sueden auf der Suedhalbkugel, sonst Norden) ist als Dreieck markiert.
void drawKompass() {
  const Ort &o = ORTE[ortIdx];
  Meas m = measure(false);
  bool sued = o.lat < 0;
  float pol = sued ? 180.0f : 0.0f;
  char s[32];
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_5x8_tf);
  if (!(cal.flags & 1)) snprintf(s, sizeof(s), "KOMPASS  Kal. fehlt!"); else snprintf(s, sizeof(s), "KOMPASS  %s", o.name);
  u8g2.drawUTF8(0, 7, s);
  if (!m.ok) {
    u8g2.setFont(u8g2_font_6x10_tf);
    u8g2.drawUTF8(0, 40, "keine Richtung:");
    u8g2.drawUTF8(0, 54, "Gerät flacher halten");
    u8g2.sendBuffer(); return;
  }
  float az = fmodf(m.az + 360.0f, 360.0f);
  static const char *R8[] = {"N", "NO", "O", "SO", "S", "SW", "W", "NW"};
  const char *rl = R8[(int)((az + 22.5f) / 45.0f) % 8];
  int top = BIG ? 46 : 30;
  u8g2.setFont(BIG ? u8g2_font_logisoso32_tr : u8g2_font_logisoso20_tr);
  snprintf(s, sizeof(s), "%.0f", az);
  int w = u8g2.drawUTF8(0, top, s);
  drawDeg(w + 4, top - (BIG ? 30 : 18));
  u8g2.drawUTF8(127 - u8g2.getUTF8Width(rl), top, rl);
  // Rose
  int R = BIG ? 32 : 14, cx = BIG ? 64 : 112, cy = BIG ? 88 : 47;
  u8g2.drawCircle(cx, cy, R);
  u8g2.drawTriangle(cx - 4, cy - R - 6, cx + 4, cy - R - 6, cx, cy - R + 1);   // Marke oben = Pfeilspitze
  u8g2.setFont(u8g2_font_5x8_tf);
  static const char *R4[] = {"N", "O", "S", "W"};
  for (int i = 0; i < 8; i++) {
    float a = (i * 45.0f - az) * 0.01745329f;
    float sx = sinf(a), sy = -cosf(a);
    int r0 = i % 2 ? R - 3 : R - 6;
    u8g2.drawLine(cx + (int)(sx * r0), cy + (int)(sy * r0), cx + (int)(sx * R), cy + (int)(sy * R));
    if (BIG && i % 2 == 0) {
      const char *t = R4[i / 2];
      int tx = cx + (int)(sx * (R - 13)) - u8g2.getUTF8Width(t) / 2, ty = cy + (int)(sy * (R - 13)) + 4;
      u8g2.drawUTF8(tx, ty, t);
    }
  }
  { // Himmelspol als gefuelltes Dreieck aussen
    float a = (pol - az) * 0.01745329f, sx = sinf(a), sy = -cosf(a), qx = cosf(a), qy = sinf(a);
    int px = cx + (int)(sx * (R - 1)), py = cy + (int)(sy * (R - 1));
    int bx = cx + (int)(sx * (R - 10)), by = cy + (int)(sy * (R - 10));
    u8g2.drawTriangle(px, py, bx + (int)(qx * 5), by + (int)(qy * 5), bx - (int)(qx * 5), by - (int)(qy * 5));
  }
  if (BIG) {
    // unten links/rechts in den freien Ecken neben der Rose
    snprintf(s, sizeof(s), "Pol %s", sued ? "Süd" : "Nord"); u8g2.drawUTF8(0, 127, s);
    snprintf(s, sizeof(s), "%+.0f°", wrap180(pol - az));    u8g2.drawUTF8(127 - u8g2.getUTF8Width(s), 127, s);
  }
  u8g2.sendBuffer();
}

// ZIEL: Pfeilspitze des Gehaeuses (Modus ACHSE) auf ein Objekt richten, z. B. Geraet parallel zum Objektiv halten
void drawZiel() {
  const Ort &o = ORTE[ortIdx];
  const Ziel &z = ZIELE[zielIdx];
  Meas m = measure(false);
  float zaz, zalt;
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_5x8_tf);
  char h[32]; snprintf(h, sizeof(h), "ZIEL %s", z.name);
  u8g2.drawUTF8(0, 7, h);
  if (!zielAzAlt(z, o, zaz, zalt)) {
    u8g2.setFont(u8g2_font_6x10_tf);
    u8g2.drawUTF8(0, 24, "Uhrzeit fehlt:");
    u8g2.drawUTF8(0, 36, "Menü > Handy");
    u8g2.drawUTF8(0, 48, "verbinden");
  } else if (zalt < -2) {
    u8g2.setFont(u8g2_font_6x10_tf);
    char l[32]; snprintf(l, sizeof(l), "unter Horizont (%.0f)", zalt);
    u8g2.drawUTF8(0, 30, l);
    snprintf(l, sizeof(l), "Azimut %.0f", zaz); u8g2.drawUTF8(0, 44, l);
  } else {
    drawRow(BIG ? 14 : 10, "AZ", wrap180(m.az - zaz), m.az, zaz, true, m.ok);
    drawRow(BIG ? 72 : 38, "HÖHE", m.alt - zalt, m.alt, zalt, false, true);
  }
  u8g2.sendBuffer();
}

// LIBELLE: Stativ / Nivellierbasis waagrecht stellen. Geraet flach (Deckel oben) auflegen.
// Die Blase wandert wie bei einer echten Dosenlibelle zur hohen Seite; Zahlen = Neigung laengs (zur Pfeilspitze) und quer.
void drawLibelle() {
  V3 up = norm(fUp);
  V3 nc = norm(v3(cal.nc[0], cal.nc[1], cal.nc[2]));
  V3 xc = norm(GEH_X - nc * dot(nc, GEH_X));
  V3 yc = cross(nc, xc);
  float tx = deg(asinf(fmaxf(-1, fminf(1, dot(xc, up)))));   // > 0: Pfeilspitze liegt hoeher
  float ty = deg(asinf(fmaxf(-1, fminf(1, dot(yc, up)))));
  float tot = deg(acosf(fmaxf(-1, fminf(1, dot(nc, up)))));
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_5x8_tf);
  u8g2.drawUTF8(0, 7, "LIBELLE");
  int cx = BIG ? 64 : 32, cy = BIG ? 64 : 36, R = BIG ? 44 : 26;
  u8g2.drawCircle(cx, cy, R);
  u8g2.drawCircle(cx, cy, R / 5);          // Zielkreis = 1 Grad
  u8g2.drawHLine(cx - R, cy, 2 * R + 1); u8g2.drawVLine(cx, cy - R, 2 * R + 1);
  // Skala: Rand = 5 Grad, Blase geht zur hohen Seite (= Gegenrichtung der Schwerkraft-Neigung)
  // Display im Gehaeuse: oben = Nase (Laengsrichtung), rechts = rechte Gehaeuseseite (-y)
  float sx = tx / 5.0f, sy = ty / 5.0f, l = sqrtf(sx * sx + sy * sy);
  if (l > 1) { sx /= l; sy /= l; }
  int bx = cx - (int)(sy * (R - 5)), by = cy - (int)(sx * (R - 5));
  if (tot < 0.2f) u8g2.drawDisc(bx, by, BIG ? 7 : 4); else u8g2.drawCircle(bx, by, BIG ? 7 : 4);
  char s[24];
  if (BIG) {
    u8g2.setFont(u8g2_font_6x10_tf);
    // rechtsbuendig, damit nichts ueber den rechten Rand hinausragt
    // kleine Schrift, damit sich links und rechts nie ueberlappen (wie auf Matzes Geraet getestet)
    u8g2.setFont(u8g2_font_5x8_tf);
    snprintf(s, sizeof(s), "längs %+.1f", tx); u8g2.drawUTF8(0, 124, s);
    snprintf(s, sizeof(s), "quer %+.1f", ty);  u8g2.drawUTF8(127 - u8g2.getUTF8Width(s), 124, s);
    u8g2.setFont(u8g2_font_logisoso16_tr);
    if (tot < 0.2f) snprintf(s, sizeof(s), "OK"); else snprintf(s, sizeof(s), "%.1f", tot);
    u8g2.drawUTF8(127 - u8g2.getUTF8Width(s), 26, s);
  } else {
    u8g2.setFont(u8g2_font_6x10_tf);
    snprintf(s, sizeof(s), "L %+.1f", tx); u8g2.drawUTF8(66, 26, s);
    snprintf(s, sizeof(s), "Q %+.1f", ty); u8g2.drawUTF8(66, 40, s);
    u8g2.setFont(u8g2_font_logisoso16_tr);
    if (tot < 0.2f) u8g2.drawUTF8(66, 62, "OK"); else { snprintf(s, sizeof(s), "%.1f", tot); u8g2.drawUTF8(66, 62, s); }
  }
  u8g2.sendBuffer();
}

void drawInfo() {
  const Ort &o = ORTE[ortIdx];
  Meas m = measure(true);
  V3 u = norm(fUp);
  char l[7][32];
  snprintf(l[0], 32, "%s", sensorName());
  snprintf(l[1], 32, "Feld %.1fuT ref %.1f", m.feld, cal.feldRef);
  snprintf(l[2], 32, "Inkl %.1f soll %.1f", m.dip, o.dip);
  snprintf(l[3], 32, "Neig X%.1f Y%.1f", deg(asinf(fmaxf(-1, fminf(1, u.x)))), deg(asinf(fmaxf(-1, fminf(1, u.y)))));
  float v = battVolt();
  snprintf(l[4], 32, "Akku %.2fV%s Kal %c%c%c", v, ladeStatus == 1 ? " lädt" : ladeStatus == 2 ? " voll" : "", cal.flags & 1 ? 'K' : '-', cal.flags & 2 ? 'S' : '-', cal.flags & 4 ? 'L' : '-');
  if (haveBno) snprintf(l[5], 32, "BNO Genauigkeit %d/3", bnoAcc);
  else snprintf(l[5], 32, "Achsen %d%d%d %d%d%d %d%d%d", cal.map[0], cal.map[1], cal.map[2], cal.map[3], cal.map[4], cal.map[5], cal.map[6], cal.map[7], cal.map[8]);
  if (bmpTyp) snprintf(l[6], 32, "%.1fC %.1fhPa %+.1f/3h", bmpTemp, bmpDruck, druckTrend3h());
  else snprintf(l[6], 32, "kein Barometer");
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_5x8_tf);
  for (int i = 0; i < (BIG ? 7 : 6); i++) u8g2.drawUTF8(0, 8 + i * 11, l[i]);
  u8g2.sendBuffer();
}

// ---------- Uhrzeit / eigener Ort setzen (von Web-Seite oder Bluetooth-App) ----------
bool setZeit(double ms) {
  if (ms < 1.6e12) return false;
  struct timeval tv; tv.tv_sec = (time_t)(ms / 1000); tv.tv_usec = (suseconds_t)(fmod(ms, 1000.0) * 1000);
  settimeofday(&tv, nullptr); zeitOk = true; return true;
}
// Rueckgabe: Meldungstext (ASCII). ok = gespeichert
String setEigenerOrt(float la, float lo, bool hatDecl, float decl, bool &ok) {
  ok = false;
  if (fabsf(la) > 90 || fabsf(lo) > 180 || (la == 0 && lo == 0)) return "Breite/Laenge ungueltig";
  Ort e = ORTE[ORT_EIGEN];
  e.lat = la; e.lon = lo;
  bool modell = feldModell(la, lo, e);
  if (hatDecl) e.decl = decl;
  else if (!modell) return "Ausserhalb suedl. Afrika: Missweisung angeben";
  if (!modell) { e.dip = la >= 0 ? 65 : -62; e.feld = 0; }   // unbekannt: Stoerfeld-Warnung aus
  ORTE[ORT_EIGEN] = e; ortIdx = ORT_EIGEN; saveAll(); ok = true;
  char b[96]; snprintf(b, sizeof(b), "Gespeichert: %.3f / %.3f, Missweisung %.1f, Polhoehe %.1f", e.lat, e.lon, e.decl, fabsf(e.lat));
  return String(b);
}

// ---------- Handy verbinden: Uhrzeit, Standort, Firmware-Update ----------
// Menue "Handy verbinden": eigenes WLAN, im Browser 192.168.4.1 oeffnen. Die Seite schickt sofort die Uhrzeit des Handys.
// Standort: Knopf "vom Handy" (klappt nur, wenn der Browser es ohne HTTPS erlaubt) oder Breite/Laenge eintippen
// (z. B. aus Google Maps: lange auf den Punkt druecken). Taste am Geraet = fertig.
const char WEB_PAGE[] PROGMEM = R"HTML(<!doctype html><html><head><meta name=viewport content="width=device-width">
<title>Ausrichthilfe</title><style>body{font-family:sans-serif;background:#100;color:#e44;padding:1em;max-width:30em}
input,button{font-size:1.1em;margin:.3em 0;background:#200;color:#f66;border:1px solid #733;padding:.3em}
h3{margin-top:1.5em}</style></head><body><h2>Ausrichthilfe</h2><p id=z>Uhrzeit wird gesendet...</p>
<h3>Standort</h3><button onclick=geo()>Standort vom Handy</button><p id=g></p>
Breite (S negativ): <input id=la size=9 inputmode=decimal><br>L&auml;nge (O positiv): <input id=lo size=9 inputmode=decimal><br>
Missweisung (leer = automatisch im s&uuml;dl. Afrika): <input id=de size=6 inputmode=decimal><br>
<button onclick=ort()>Als &quot;Eigener Ort&quot; speichern</button><p id=o></p>
<h3>Firmware-Update</h3><form method=POST action=/update enctype=multipart/form-data><input type=file name=fw accept=.bin><br><button>Hochladen</button></form>
<script>
function q(u,el){fetch(u).then(r=>r.text()).then(t=>document.getElementById(el).innerHTML=t).catch(e=>document.getElementById(el).innerHTML='Fehler: '+e);}
q('/zeit?t='+Date.now(),'z');
function geo(){var g=document.getElementById('g');
 if(!navigator.geolocation||!window.isSecureContext){g.innerHTML='Der Browser gibt den Standort hier nicht heraus (kein HTTPS). Bitte Zahlen eintippen, z.B. aus Google Maps.';return;}
 navigator.geolocation.getCurrentPosition(p=>{la.value=p.coords.latitude.toFixed(3);lo.value=p.coords.longitude.toFixed(3);g.innerHTML='ok';},e=>g.innerHTML='nicht erlaubt: '+e.message,{enableHighAccuracy:true,timeout:15000});}
function ort(){var u='/ort?lat='+encodeURIComponent(la.value.replace(',','.'))+'&lon='+encodeURIComponent(lo.value.replace(',','.'));
 if(de.value)u+='&decl='+encodeURIComponent(de.value.replace(',','.'));q(u,'o');}
</script></body></html>)HTML";

void phoneMode() {
  WebServer server(80);
  WiFi.mode(WIFI_AP);
  WiFi.softAP(OTA_SSID, OTA_PASS);
  bool done = false, ok = false;
  server.on("/", HTTP_GET, [&]() { server.send_P(200, "text/html", WEB_PAGE); });
  server.on("/zeit", HTTP_GET, [&]() {
    server.send(200, "text/plain", setZeit(atof(server.arg("t").c_str())) ? "Uhrzeit uebernommen." : "Uhrzeit ungueltig.");
  });
  server.on("/ort", HTTP_GET, [&]() {
    if (server.arg("lat") == "" || server.arg("lon") == "") { server.send(200, "text/plain", "Breite/Laenge fehlt"); return; }
    bool ok;
    String r = setEigenerOrt(atof(server.arg("lat").c_str()), atof(server.arg("lon").c_str()),
                             server.arg("decl") != "", atof(server.arg("decl").c_str()), ok);
    server.send(200, "text/plain", r);
  });
  server.on("/update", HTTP_POST, [&]() {
    ok = !Update.hasError();
    server.send(200, "text/html", ok ? "<body style='background:#100;color:#e44;font-family:sans-serif'><h2>OK - startet neu</h2></body>"
                                     : "<body style='background:#100;color:#e44;font-family:sans-serif'><h2>Fehler beim Update</h2></body>");
    done = true;
  }, [&]() {
    HTTPUpload &up = server.upload();
    if (up.status == UPLOAD_FILE_START) { msg("UPDATE", "empfange...", up.filename.c_str()); Update.begin(UPDATE_SIZE_UNKNOWN); }
    else if (up.status == UPLOAD_FILE_WRITE) Update.write(up.buf, up.currentSize);
    else if (up.status == UPLOAD_FILE_END) Update.end(true);
    else if (up.status == UPLOAD_FILE_ABORTED) Update.abort();
  });
  server.begin();
  char l2[32]; snprintf(l2, sizeof(l2), "WLAN: %s", OTA_SSID);
  char l3[32]; snprintf(l3, sizeof(l3), "PW: %s", OTA_PASS);
  uint32_t lastMsg = 0;
  while (!done) {
    server.handleClient();
    if (btnEvent() != 0) break;
    if (millis() - lastMsg > 500) {
      lastMsg = millis();
      char l5[32]; snprintf(l5, sizeof(l5), "%s %s", zeitOk ? "Zeit ok," : "Zeit fehlt,", ORTE[ortIdx].name);
      msg("HANDY VERBINDEN", l2, l3, "http://192.168.4.1", l5);
    }
    delay(2);
  }
  if (done) {
    for (uint32_t t = millis(); millis() - t < 1500;) { server.handleClient(); delay(5); }
    msg(ok ? "Update OK" : "Update FEHLER", ok ? "Neustart..." : "Taste = weiter");
    if (ok) { delay(1000); ESP.restart(); }
    waitButton();
  }
  server.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
}

// ---------- Himmelsrechnung fuer ZIEL ----------
// Azimut (ab Nord ueber Ost) und Hoehe eines Objekts jetzt. Genauigkeit ca. 0,5 Grad (ohne Praezession/Refraktion).
bool zielAzAlt(const Ziel &z, const Ort &o, float &az, float &alt) {
  if (!zeitOk) return false;
  struct timeval tv; gettimeofday(&tv, nullptr);
  double jd = tv.tv_sec / 86400.0 + tv.tv_usec / 86400e6 + 2440587.5;
  double gmst = fmod(280.46061837 + 360.98564736629 * (jd - 2451545.0), 360.0);
  double ha = (gmst + o.lon - z.ra) * M_PI / 180.0;
  double ph = o.lat * M_PI / 180.0, de = z.dec * M_PI / 180.0;
  double sa = sin(ph) * sin(de) + cos(ph) * cos(de) * cos(ha);
  alt = asin(sa) * 180.0 / M_PI;
  az = wrap360(atan2(-sin(ha) * cos(de), cos(ph) * sin(de) - sin(ph) * cos(de) * cos(ha)) * 180.0 / M_PI);
  return true;
}

// ---------- Bluetooth LE fuer die Handy-App ----------
// Service 7a1c0001-..., Befehle (Text) auf 7a1c0002: "T,<ms seit 1970>"  "P,<breite>,<laenge>[,<missweisung>]"  "O,<ortnummer>"
//   "Z,<RA Grad>,<Dek Grad>,<Name>" = Ziel fuer die Anzeige ZIEL (schaltet dorthin um)
// Status (Notify, 1x pro Sekunde) auf 7a1c0003: "ort;breite;missweisung;zeitOk;az;hoehe;dAz;dHoehe;feld;akku%;antwort;akkuVolt;tempC;druckHPa;trendHPa3h" (nan = kein Wert)
#define BLE_SVC "7a1c0001-8f3b-4c55-9e1a-6d2b5a7c0001"
#define BLE_CMD "7a1c0002-8f3b-4c55-9e1a-6d2b5a7c0001"
#define BLE_STA "7a1c0003-8f3b-4c55-9e1a-6d2b5a7c0001"
#define BLE_UPD "7a1c0004-8f3b-4c55-9e1a-6d2b5a7c0001"   // Firmware-Update: Steuerung, siehe ble_update.h
#define BLE_UPDD "7a1c0005-8f3b-4c55-9e1a-6d2b5a7c0001"  // Firmware-Update: Daten
NimBLECharacteristic *bleStatus = nullptr, *bleUpd = nullptr;
BleUpdate update;
volatile bool bleConnected = false;
volatile bool kamAn = false;   // Fernausloeser aktiv: dann keine Verbindung zur Handy-App
String blePending, bleAntwort;
portMUX_TYPE bleMux = portMUX_INITIALIZER_UNLOCKED;

class SrvCb : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer *s, NimBLEConnInfo &i) override { bleConnected = true; }
  void onDisconnect(NimBLEServer *s, NimBLEConnInfo &i, int grund) override { bleConnected = false; update.getrennt(); if (!kamAn) NimBLEDevice::startAdvertising(); }
};
class CmdCb : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic *c, NimBLEConnInfo &i) override {
    String v = String(c->getValue().c_str());
    portENTER_CRITICAL(&bleMux); blePending = v; portEXIT_CRITICAL(&bleMux);
  }
};
// Lesen liefert immer die Version, auch nachdem die App etwas geschrieben hat
void bleUpdVersion() { char b[12]; int n = snprintf(b, sizeof(b), "AH;%d", FW_VERSION); bleUpd->setValue((uint8_t *)b, n); }
class UpdCb : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic *c, NimBLEConnInfo &i) override {
    NimBLEAttValue v = c->getValue();
    if (c != bleUpd) { update.daten(v.data(), v.length()); return; }
    if (v.length() && v.data()[0] == 'B') {
      update.paket = min<int>(i.getMTU() - 3, 244) - 4;
      NimBLEDevice::getServer()->updateConnParams(i.getConnHandle(), 9, 12, 0, 500);   // schnelle Verbindung fuer die Uebertragung
    }
    update.steuerung(v.data(), v.length());
    bleUpdVersion();
  }
};
void bleInit() {
  NimBLEDevice::init("Ausrichthilfe");
  NimBLEServer *srv = NimBLEDevice::createServer();
  srv->setCallbacks(new SrvCb());
  srv->advertiseOnDisconnect(false);   // macht SrvCb selbst
  NimBLEService *svc = srv->createService(BLE_SVC);
  NimBLECharacteristic *cmd = svc->createCharacteristic(BLE_CMD, NIMBLE_PROPERTY::WRITE);
  cmd->setCallbacks(new CmdCb());
  bleStatus = svc->createCharacteristic(BLE_STA, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
  // neue Charakteristiken immer hinten anhaengen: das Handy merkt sich die Reihenfolge
  bleUpd = svc->createCharacteristic(BLE_UPD, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::NOTIFY);
  NimBLECharacteristic *updDaten = svc->createCharacteristic(BLE_UPDD, NIMBLE_PROPERTY::WRITE_NR);
  static UpdCb updCb;
  bleUpd->setCallbacks(&updCb); updDaten->setCallbacks(&updCb);
  update.begin("AH", [](const char *t) { bleUpd->notify((const uint8_t *)t, strlen(t)); });
  bleUpdVersion();
  srv->start();
  NimBLEAdvertising *adv = NimBLEDevice::getAdvertising();
  adv->addServiceUUID(BLE_SVC);
  adv->enableScanResponse(true);
  adv->setName("Ausrichthilfe");
  NimBLEDevice::startAdvertising();
}
// im loop(): empfangene Befehle ausfuehren
void bleHandle() {
  String cmd;
  portENTER_CRITICAL(&bleMux); cmd = blePending; blePending = ""; portEXIT_CRITICAL(&bleMux);
  if (cmd.length() < 2) return;
  char t = cmd[0];
  String rest = cmd.substring(2);
  if (t == 'T') bleAntwort = setZeit(atof(rest.c_str())) ? "Uhrzeit uebernommen" : "Uhrzeit ungueltig";
  else if (t == 'P') {
    float v[3] = {0, 0, 0}; int n = 0, start = 0;
    for (int i = 0; i <= (int)rest.length() && n < 3; i++)
      if (i == (int)rest.length() || rest[i] == ',') { v[n++] = atof(rest.substring(start, i).c_str()); start = i + 1; }
    bool ok;
    bleAntwort = n >= 2 ? setEigenerOrt(v[0], v[1], n == 3, v[2], ok) : String("Position fehlt");
  } else if (t == 'Z') {   // Z,<ra>,<dec>,<name>
    int c1 = rest.indexOf(','), c2 = rest.indexOf(',', c1 + 1);
    if (c1 > 0 && c2 > c1) {
      Ziel &z = ZIELE[ZIEL_APP];
      z.ra = atof(rest.substring(0, c1).c_str()); z.dec = atof(rest.substring(c1 + 1, c2).c_str());
      strlcpy(z.name, rest.substring(c2 + 1).c_str(), sizeof(z.name));
      zielIdx = ZIEL_APP; screen = SCR_ZIEL; saveAll();
      bleAntwort = String("Ziel: ") + z.name;
    }
  } else if (t == 'O') {
    int i = atoi(rest.c_str());
    if (i >= 0 && i < N_ORTE) { ortIdx = i; saveAll(); bleAntwort = String("Ort: ") + ORTE[ortIdx].name; }
  }
}
// Firmware-Update aus der App: laeuft, bis alles da ist oder abgebrochen wurde. Danach Neustart bzw. weiter wie vorher.
void updateLauf() {
  uint32_t gezeigt = 0;
  while (update.aktiv && !update.fertig) {
    update.schritt();
    if (btnEvent() == 2) update.abbrechen("am Geraet abgebrochen");
    if (!gezeigt || millis() - gezeigt > 1000) {
      gezeigt = millis() | 1;
      char b[24]; snprintf(b, sizeof(b), "%d %%", update.prozent());
      msg("FIRMWARE-UPDATE", b, "Bitte nicht", "ausschalten.", "lang: abbrechen");
    }
    delay(1);
  }
  if (update.fertig) { msg("Update OK", "Neustart..."); delay(1500); ESP.restart(); }
  msg("Update abgebrochen", "Die bisherige Version", "bleibt drauf."); delay(2500);
}
void bleNotify() {
  if (!bleConnected || !bleStatus) return;
  const Ort &o = ORTE[ortIdx];
  Meas m = measure(true);
  float azSoll = o.lat < 0 ? 180.0f : 0.0f, altSoll = fabsf(o.lat);
  float bv = battVolt();
  int bp = battPct(bv);
  char b[240];
  snprintf(b, sizeof(b), "%s;%.3f;%.1f;%d;%.1f;%.1f;%.1f;%.1f;%.1f;%d;%s;%.2f;%.1f;%.1f;%.1f", o.name, o.lat, o.decl, zeitOk ? 1 : 0,
           m.ok ? m.az : -1.0f, m.alt, m.ok ? wrap180(m.az - azSoll) : 0.0f, m.alt - altSoll, m.feld, bp, bleAntwort.c_str(), bv, bmpTemp, bmpDruck, druckTrend3h());
  bleStatus->setValue((uint8_t *)b, strlen(b));
  bleStatus->notify();
}

// ---------- Fernausloeser fuer die Nikon Z50 II ----------
// Das Geraet gibt sich per Bluetooth als Nikon-Fernbedienung ML-L7 aus (Menue "Fernauslöser").
// Protokoll nach dem Projekt furble, (c) 2020 Guo-Rong Koh, MIT-Lizenz, https://github.com/gkoh/furble
// Am 23.12.2026 mit der Z50 II getestet (Test-Firmware auf einem einzelnen XIAO).
// Solange der Fernausloeser offen ist, ist die Verbindung zur Handy-App aus.
const uint16_t NIKON_ID = 0x0399;
const NimBLEUUID UUID_DIENST("0000de00-3dd4-4255-8d62-6dc7b9bd5561");
const NimBLEUUID UUID_AUSLOESER("00002083-3dd4-4255-8d62-6dc7b9bd5561");
const NimBLEUUID UUID_MELDUNG("00002084-3dd4-4255-8d62-6dc7b9bd5561");
const NimBLEUUID UUID_KOPPLUNG("00002087-3dd4-4255-8d62-6dc7b9bd5561");

uint8_t kamId[8];                          // unsere Kennung: 4 Byte Geraet + 4 Byte Zufall
volatile bool kamGekoppelt = false;        // Kennung ist gespeichert, die Kamera kennt uns
volatile bool kamGefunden = false, kamBereit = false;
volatile bool kamWeg = true;               // Kamera-Task ist beendet
volatile bool kamAuftrag = false;          // bitte einmal ausloesen
volatile bool kamVergessen = false;        // bitte Kopplung loeschen
volatile uint32_t kamZaehler = 0;          // so oft hat die Kamera "Aufnahme gestartet" gemeldet
NimBLEClient *kamClient = nullptr;
NimBLERemoteCharacteristic *kamTaste = nullptr;
NimBLEAddress kamAdresse;
QueueHandle_t kamAntworten = nullptr;

// ----- Flatpanel: leuchtet kurz auf, sobald die Kamera den Start der Aufnahme meldet -----
// Gleiche Befehle wie aus der Handy-App. "mode" schaltet immer ein und "pwr" schaltet um: zusammen ist das Panel sicher aus.
// Das Panel nimmt nur eine Verbindung an, die Handy-App darf also nicht gleichzeitig mit ihm verbunden sein.
const NimBLEUUID UUID_PANEL("7a1c0101-8f3b-4c55-9e1a-6d2b5a7c0001");
const NimBLEUUID UUID_PANEL_BEFEHL("7a1c0102-8f3b-4c55-9e1a-6d2b5a7c0001");
const char *PANEL_AUS = "mode=2&pwr=1";
const uint16_t PANEL_MS[] = {0, 300, 500, 1000, 1500, 2000, 3000, 5000};   // Leuchtdauer, 0 = Flatpanel nicht benutzen
const uint16_t PANEL_NACH = 500;           // ms nach dem gemeldeten Start der Aufnahme
const uint8_t PANEL_STUFEN = 4;            // 0 = am dunkelsten
const char *PANEL_FARBE[] = {"Warmweiß", "Rot", "Orange", "Gelb", "Grün", "Cyan", "Blau", "Violett", "Magenta"};   // Reihenfolge = Programme 0..8 im Panel
const uint8_t PANEL_FARBEN = sizeof(PANEL_FARBE) / sizeof(PANEL_FARBE[0]);
volatile uint8_t panelZeit = 0, panelHell = 0, panelFarbe = 0;
volatile bool panelGefunden = false, panelBereit = false, panelBrennt = false;
volatile bool panelScharf = false;         // Einzelbild oder Serie laeuft
volatile bool panelDunkel = false;         // bitte ausschalten (vor dem ersten Bild und nach jedem neuen Verbinden)
volatile bool panelWeg = true;             // Panel-Task ist beendet
NimBLEClient *panelClient = nullptr;
NimBLERemoteCharacteristic *panelBefehl = nullptr;
NimBLEAddress panelAdresse;
SemaphoreHandle_t panelMutex = nullptr;    // nie gleichzeitig senden und neu verbinden

class PanelCb : public NimBLEClientCallbacks {
  void onDisconnect(NimBLEClient *c, int grund) override { panelBereit = false; Serial.printf("Flatpanel getrennt (%d)\n", grund); }
} panelCb;
bool panelVerbinden() {
  xSemaphoreTake(panelMutex, portMAX_DELAY);
  panelBefehl = nullptr;
  bool ok = panelClient->connect(panelAdresse);
  if (ok) {
    NimBLERemoteService *d = panelClient->getService(UUID_PANEL);
    if (d) panelBefehl = d->getCharacteristic(UUID_PANEL_BEFEHL);
    ok = panelBefehl && panelClient->isConnected();
    if (!ok) panelClient->disconnect();
  }
  if (ok) { if (panelScharf) panelDunkel = true; panelBereit = true; }
  xSemaphoreGive(panelMutex);
  Serial.printf("Flatpanel: %s\n", ok ? "verbunden" : "Verbinden fehlgeschlagen");
  return ok;
}
bool panelSende(const char *t) {
  xSemaphoreTake(panelMutex, portMAX_DELAY);
  bool ok = panelBereit && panelBefehl && panelBefehl->writeValue((const uint8_t *)t, strlen(t), true);
  xSemaphoreGive(panelMutex);
  Serial.printf("Flatpanel %lu: %s %s\n", (unsigned long)millis(), t, ok ? "ok" : "FEHLER");
  return ok;
}
// Eigener Task: die Leuchtdauer stimmt auch dann, wenn gerade die Kamera neu verbunden wird
void panelTask(void *) {
  uint32_t z = kamZaehler, an = 0, aus = 0, stopp = 0; bool geplant = false, endet = false;
  while (true) {
    uint32_t t = millis();
    if (!kamAn) {   // beim Beenden nicht brennen lassen, aber hoechstens 3 s darauf warten
      if (!endet) { endet = true; stopp = t; }
      if (!panelBrennt || t - stopp > 3000) break;
      aus = t;
    }
    if (kamZaehler != z) { z = kamZaehler; geplant = panelScharf && panelZeit; an = t + PANEL_NACH; }
    if (geplant && (int32_t)(t - an) >= 0) {
      geplant = false;
      if (panelScharf && panelBereit && panelZeit) {
        char b[24]; snprintf(b, sizeof(b), "prog=%d&bri=%d", panelFarbe, PANEL_STUFEN - 1 - panelHell);
        panelDunkel = false; panelBrennt = true;   // schon vorher merken: auch nach einem Fehler sicher ausschalten
        bool ok = panelSende(b);
        aus = millis() + (ok ? PANEL_MS[panelZeit] : 0);
      }
    } else if (panelBereit && (panelBrennt ? (int32_t)(t - aus) >= 0 : (bool)panelDunkel)) {
      if (panelSende(PANEL_AUS)) panelBrennt = panelDunkel = false; else delay(100);
    }
    delay(5);
  }
  panelBrennt = false; panelWeg = true;
  vTaskDelete(nullptr);
}

class KamSuche : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice *g) override {
    if (panelZeit && !panelBereit && !panelGefunden && g->isAdvertisingService(UUID_PANEL)) { panelAdresse = g->getAddress(); panelGefunden = true; }
    if (kamGefunden || kamBereit || !g->isAdvertisingService(UUID_DIENST)) return;
    std::string m = g->getManufacturerData();
    const uint8_t *d = (const uint8_t *)m.data();
    // beim ersten Koppeln sendet die Kamera keine Herstellerdaten, spaeter unsere Geraetekennung
    bool passt = kamGekoppelt ? (m.size() >= 6 && (d[0] | (d[1] << 8)) == NIKON_ID && memcmp(d + 2, kamId, 4) == 0) : m.empty();
    if (passt) { kamAdresse = g->getAddress(); kamGefunden = true; }
  }
} kamSuche;
class KamCb : public NimBLEClientCallbacks {
  void onDisconnect(NimBLEClient *c, int grund) override { kamBereit = false; Serial.printf("Kamera getrennt (%d)\n", grund); }
} kamCb;

// schickt eine Stufe der Anmeldung und wartet auf die passende Antwort
bool kamStufe(NimBLERemoteCharacteristic *c, const KamNachricht &n, uint8_t erwartet) {
  KamNachricht a;
  if (!c->writeValue((const uint8_t *)&n, sizeof(n), true)) return false;
  return xQueueReceive(kamAntworten, &a, pdMS_TO_TICKS(10000)) == pdTRUE && a.stufe == erwartet;
}
bool kamAnmelden() {
  NimBLERemoteService *s = kamClient->getService(UUID_DIENST);
  if (!s) return false;
  auto *kopplung = s->getCharacteristic(UUID_KOPPLUNG);
  auto *meldung = s->getCharacteristic(UUID_MELDUNG);
  kamTaste = s->getCharacteristic(UUID_AUSLOESER);
  if (!kopplung || !meldung || !kamTaste) return false;
  // Meldung nach jedem Ausloesen: 00 00 03 80.. = Aufnahme gestartet, ca. 0,6 s spaeter 00 00 00 80..
  // Das Ende einer langen Belichtung meldet die Kamera NICHT.
  if (!meldung->subscribe(false, [](NimBLERemoteCharacteristic *, uint8_t *d, size_t n, bool) {
        if (n >= 3 && d[2] != 0) kamZaehler = kamZaehler + 1;
      })) return false;
  if (!kopplung->subscribe(false, [](NimBLERemoteCharacteristic *, uint8_t *d, size_t n, bool) {
        KamNachricht a = {};
        memcpy(&a, d, n < sizeof(a) ? n : sizeof(a));
        xQueueSend(kamAntworten, &a, 0);
      })) return false;
  xQueueReset(kamAntworten);
  KamNachricht n = {};
  n.stufe = 1; n.zeit[7] = 1; memcpy(n.id, kamId, sizeof(n.id));
  if (!kamStufe(kopplung, n, 2)) return false;
  n = {}; n.stufe = 3;
  return kamStufe(kopplung, n, 4);
}
void kamNeueKennung() {
  NimBLEDevice::deleteAllBonds();
  prefs.remove("kamid");
  esp_fill_random(kamId, sizeof(kamId));
  kamId[0] = 0x01;   // so beginnt auch die Kennung der echten ML-L7
  kamGekoppelt = false; kamGefunden = false;
}
// Eigener Task, weil das Verbinden mehrere Sekunden blockiert: Anzeige und Taster laufen in der Zeit weiter
void kamTask(void *) {
  NimBLEScan *scan = NimBLEDevice::getScan();
  while (kamAn) {
    if (kamVergessen) {
      kamBereit = false;
      if (kamClient->isConnected()) { kamClient->disconnect(); delay(500); }
      kamNeueKennung(); kamVergessen = false;
    }
    if (kamBereit && kamClient->isConnected()) {
      if (kamAuftrag) {
        kamAuftrag = false;
        const uint8_t druck[2] = {0x02, 0x02}, los[2] = {0x02, 0x00};
        bool ok = kamTaste->writeValue(druck, 2, true);
        delay(200);
        ok = kamTaste->writeValue(los, 2, true) && ok;
        Serial.printf("Ausgeloest %s\n", ok ? "ok" : "FEHLER");
      }
    } else {
      kamBereit = false; kamAuftrag = false;   // alte Auftraege nach dem Verbinden nicht nachholen, das macht die Serie selbst
      if (kamGefunden) {
        scan->stop();
        if (kamClient->connect(kamAdresse) && kamAnmelden() && kamClient->isConnected()) {
          if (!kamGekoppelt) { prefs.putBytes("kamid", kamId, sizeof(kamId)); kamGekoppelt = true; }
          kamBereit = true;
          Serial.println("Kamera verbunden");
        } else {
          Serial.println("Kamera: Verbinden fehlgeschlagen");
          kamClient->disconnect();
          delay(1000);
        }
        kamGefunden = false;
      }
    }
    // Flatpanel verbinden, die Kamera hat Vorrang
    bool panelFehlt = panelZeit && !panelBereit;
    if (!panelZeit && panelBereit && !panelBrennt) panelClient->disconnect();
    if (panelFehlt && panelGefunden && !kamGefunden && !kamAuftrag) {
      scan->stop();
      if (!panelClient->isConnected()) panelVerbinden();
      panelGefunden = false;
    }
    bool suchen = !kamBereit || panelFehlt;
    if (suchen && !kamGefunden && !scan->isScanning()) {
      panelGefunden = false;
      scan->setWindow(kamBereit ? 30 : 80);   // steht die Kamera-Verbindung, nur nebenher suchen
      scan->clearResults(); scan->start(5000, false);
    } else if (!suchen && scan->isScanning()) scan->stop();
    delay(5);
  }
  scan->stop();
  while (!panelWeg) delay(20);
  panelClient->disconnect();
  kamBereit = false;
  kamClient->disconnect();
  for (int i = 0; i < 100 && kamClient->isConnected(); i++) delay(20);
  kamWeg = true;
  vTaskDelete(nullptr);
}
void kamStart() {
  kamAn = true;   // ab jetzt keine Werbung mehr fuer die Handy-App
  NimBLEServer *srv = NimBLEDevice::getServer();
  NimBLEDevice::stopAdvertising();
  for (uint16_t h : srv->getPeerDevices()) srv->disconnect(h);
  for (int i = 0; i < 75 && srv->getConnectedCount() > 0; i++) delay(20);
  NimBLEDevice::stopAdvertising();
  NimBLEDevice::setDeviceName("ML-L7");
  NimBLEDevice::setSecurityAuth(true, true, true);
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_DISPLAY_YESNO);
  NimBLEDevice::setSecurityInitKey(BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID);
  NimBLEDevice::setSecurityRespKey(BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID);
  NimBLEDevice::setOwnAddrType(BLE_OWN_ADDR_RPA_PUBLIC_DEFAULT);
  if (!kamClient) {
    kamAntworten = xQueueCreate(4, sizeof(KamNachricht));
    kamClient = NimBLEDevice::createClient();
    kamClient->setClientCallbacks(&kamCb, false);
    kamClient->setConnectTimeout(10000);
    NimBLEScan *scan = NimBLEDevice::getScan();
    scan->setScanCallbacks(&kamSuche);
    scan->setActiveScan(true);
    scan->setInterval(100); scan->setWindow(80);
    panelMutex = xSemaphoreCreateMutex();
    panelClient = NimBLEDevice::createClient();
    panelClient->setClientCallbacks(&panelCb, false);
    panelClient->setConnectTimeout(3000);
  }
  panelGefunden = panelBereit = panelBrennt = panelScharf = panelDunkel = false;
  kamGefunden = false; kamBereit = false; kamAuftrag = false; kamVergessen = false;
  kamGekoppelt = prefs.getBytes("kamid", kamId, sizeof(kamId)) == sizeof(kamId);
  if (!kamGekoppelt) kamNeueKennung();
  panelWeg = false;
  if (xTaskCreate(panelTask, "panel", 4096, nullptr, 1, nullptr) != pdPASS) panelWeg = true;
  kamWeg = false;
  if (xTaskCreate(kamTask, "kamera", 6144, nullptr, 1, nullptr) != pdPASS) kamWeg = true;
}
void kamStopp() {
  msg("Fernauslöser", "wird beendet...");
  kamAn = false;
  while (!kamWeg) {   // laufenden Verbindungsaufbau abbrechen, sonst dauert es bis zu 10 s
    kamClient->cancelConnect();
    if (kamClient->isConnected()) kamClient->disconnect();
    delay(200);
  }
  NimBLEDevice::setOwnAddrType(BLE_OWN_ADDR_PUBLIC);
  NimBLEDevice::setDeviceName("Ausrichthilfe");
  NimBLEDevice::startAdvertising();
}

// ----- Einstellungen und Anzeige -----
// Belichtung: Anzeige in s und echte Dauer in ms. Kameras rechnen in 1/3-Blenden, "30 s" dauert z. B. 32 s.
const uint16_t BEL_S[]   = {1, 2, 3, 4, 5, 6, 8, 10, 13, 15, 20, 25, 30, 60, 90, 120, 180, 240, 300, 480, 600, 720, 900};
const uint16_t BEL_ECHT_30[] = {1000, 2000, 3200, 4000, 5100, 6400, 8000, 10100, 12700, 16000, 20200, 25400, 32000};
const uint16_t PAUSE_S[] = {0, 1, 2, 3, 5, 10, 15, 20, 30, 60, 120, 300};
const uint16_t ANZAHL[]  = {5, 10, 15, 20, 25, 30, 40, 50, 60, 80, 100, 150, 200, 300, 500, 0};   // 0 = endlos
const uint16_t START_S[] = {0, 2, 5, 10, 20, 30, 60};
const uint16_t AUS_S[]   = {10, 30, 60, 300, 0};   // 0 = nie
#define ANZ(a) (sizeof(a) / sizeof(a[0]))
enum { MOD_EINZEL, MOD_BILD_AN_BILD, MOD_INTERVALL, MOD_N };
const char *MOD_NAME[] = {"Einzelbild", "Bild an Bild", "Intervall"};
FernSet fern = {MOD_INTERVALL, 12, 2, 5, 3, 2};   // 30 s, Pause 2 s, 30 Bilder, Start in 10 s, Display aus nach 1 min

uint32_t belMs(uint8_t i) { return i < ANZ(BEL_ECHT_30) ? BEL_ECHT_30[i] : BEL_S[i] * 1000UL; }
void zeitText(char *b, size_t n, uint32_t ms) {
  uint32_t s = (ms + 999) / 1000;
  if (s < 60) snprintf(b, n, "%lu s", (unsigned long)s);
  else if (s < 3600) snprintf(b, n, "%lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
  else snprintf(b, n, "%lu:%02lu:%02lu", (unsigned long)(s / 3600), (unsigned long)(s / 60 % 60), (unsigned long)(s % 60));
}
void sekText(char *b, size_t n, uint16_t s) {
  if (s < 60) snprintf(b, n, "%u s", s);
  else if (s % 60) snprintf(b, n, "%u:%02u min", s / 60, s % 60);
  else snprintf(b, n, "%u min", s / 60);
}
void textRechts(int x, int y, const char *s) { u8g2.drawUTF8(x - u8g2.getUTF8Width(s), y, s); }
void fernKopf() {
  static uint32_t letzte = 0; static int pct = -1;
  if (!letzte || millis() - letzte > 5000) { letzte = millis(); pct = battPct(battVolt()); }
  u8g2.setFont(u8g2_font_5x8_tf);
  u8g2.drawUTF8(0, 8, kamBereit ? "Verbunden" : kamGekoppelt ? "Suche Kamera" : "Nicht gekoppelt");
  char b[16];
  if (pct < 0) snprintf(b, sizeof(b), "USB"); else snprintf(b, sizeof(b), "Akku %d%%", pct);
  textRechts(128, 8, b);
}

// Zeile mit dem Zustand des Flatpanels, nur wenn die Option an ist
void panelZeile(int y) {
  if (!panelZeit) return;
  u8g2.drawUTF8(0, y, "Flatpanel");
  textRechts(128, y, panelBrennt ? "leuchtet" : panelBereit ? "bereit" : "nicht da");
}

void fernHintergrund() { akkuSchritt(); bmpSchritt(); delay(5); }

// Einzelbild: jeder kurze Druck macht sofort ein Bild. Das Display bleibt an.
void fernEinzel() {
  uint32_t start = kamZaehler, letzte = 0;
  while (true) {
    int e = btnEvent();
    if (e == 2) return;
    if (e == 1 && kamBereit) kamAuftrag = true;
    if (e || millis() - letzte >= 100) {
      letzte = millis();
      u8g2.clearBuffer(); fernKopf();
      char b[24]; uint32_t n = kamZaehler - start;
      snprintf(b, sizeof(b), "%lu %s", (unsigned long)n, n == 1 ? "Bild" : "Bilder");
      u8g2.setFont(u8g2_font_10x20_tf);
      u8g2.drawUTF8((128 - u8g2.getUTF8Width(b)) / 2, BIG ? 62 : 32, b);
      u8g2.setFont(u8g2_font_6x10_tf);
      if (BIG) panelZeile(88);
      u8g2.drawUTF8(0, BIG ? 108 : 50, "kurz: auslösen");
      u8g2.drawUTF8(0, BIG ? 122 : 62, "lang: beenden");
      u8g2.sendBuffer();
    }
    fernHintergrund();
  }
}

void fernSerieZeichnen(const Serie &s, uint32_t jetzt) {
  char b[24], z[16];
  u8g2.clearBuffer(); fernKopf();
  if (s.anzahl) snprintf(b, sizeof(b), "%u von %u", s.gemacht, s.anzahl);
  else          snprintf(b, sizeof(b), "%u %s", s.gemacht, s.gemacht == 1 ? "Bild" : "Bilder");
  u8g2.setFont(u8g2_font_10x20_tf);
  u8g2.drawUTF8((128 - u8g2.getUTF8Width(b)) / 2, BIG ? 46 : 28, b);
  u8g2.setFont(u8g2_font_6x10_tf);
  int y1 = BIG ? 74 : 41, y2 = BIG ? 90 : 52, y3 = BIG ? 122 : 63;
  if (s.phase == Serie::ENDE) {
    u8g2.drawUTF8(0, y1, s.gestoppt ? "Gestoppt" : "Fertig");
    if (s.gestoppt && s.bildRest(jetzt) > 0) u8g2.drawUTF8(0, y2, "letztes Bild läuft");
    u8g2.drawUTF8(0, y3, "Taste: zurück");
  } else {
    const char *n = s.phase == Serie::START ? "Start" : s.phase == Serie::PAUSE ? "Pause" : "Bild";
    u8g2.drawUTF8(0, y1, n);
    if (s.phase == Serie::RUFT) snprintf(b, sizeof(b), kamBereit ? "löst aus" : "wartet");
    else { zeitText(z, sizeof(z), s.phaseRest(jetzt)); snprintf(b, sizeof(b), "%s %s", s.phase == Serie::START ? "in" : "noch", z); }
    textRechts(128, y1, b);
    if (s.anzahl) {
      zeitText(z, sizeof(z), s.serieRest(jetzt)); snprintf(b, sizeof(b), "noch %s", z);
      u8g2.drawUTF8(0, y2, "Serie"); textRechts(128, y2, b);
    }
    if (BIG) panelZeile(106);
    u8g2.drawUTF8(0, y3, "lang: stoppen");
  }
  u8g2.sendBuffer();
}
// Bild an Bild und Intervall: laeuft nach "Start in" von allein
void fernSerie() {
  Serie s;
  s.bel = belMs(fern.bel);
  s.pause = fern.modus == MOD_INTERVALL ? PAUSE_S[fern.pause] * 1000UL : 0;
  s.start = START_S[fern.start] * 1000UL;
  s.anzahl = ANZAHL[fern.anzahl];
  s.begin(millis());
  uint32_t letzte = 0, wach = millis();
  bool dunkel = false, schlucken = false;
  int vorher = -1;
  while (true) {
    int e = btnEvent();
    if (dunkel && btnHeld) { u8g2.setPowerSave(0); dunkel = false; schlucken = true; letzte = 0; }   // Druck weckt nur
    if (btnHeld) wach = millis();
    if (schlucken) { e = 0; if (!btnHeld) schlucken = false; }
    if (e && s.phase == Serie::ENDE) break;
    if (e == 2) s.stopp(millis());
    if (s.schritt(millis(), kamBereit, kamZaehler)) kamAuftrag = true;
    if (s.phase != vorher) { vorher = s.phase; Serial.printf("Serie: Phase %d, %u von %u\n", s.phase, s.gemacht, s.anzahl); }
    if (AUS_S[fern.aus] && !dunkel && millis() - wach > AUS_S[fern.aus] * 1000UL) { u8g2.setPowerSave(1); dunkel = true; }
    if (!dunkel && (e || !letzte || millis() - letzte >= 200)) { letzte = millis(); fernSerieZeichnen(s, millis()); }
    fernHintergrund();
  }
}

void fernSpeichern() {
  prefs.putBytes("fern", &fern, sizeof(fern));
  prefs.putUChar("panzeit", panelZeit); prefs.putUChar("panhell", panelHell); prefs.putUChar("panfarbe", panelFarbe);
}
// Menue "Fernauslöser": kurz = naechster Punkt, lang = oeffnen/ausfuehren. Im geoeffneten Punkt: kurz = Wert aendern, lang = fertig.
void fernausloeser() {
  msg("Fernauslöser", "startet...");
  { FernSet f;
    if (prefs.getBytes("fern", &f, sizeof(f)) == sizeof(f) && f.modus < MOD_N && f.bel < ANZ(BEL_S) && f.pause < ANZ(PAUSE_S) &&
        f.anzahl < ANZ(ANZAHL) && f.start < ANZ(START_S) && f.aus < ANZ(AUS_S)) fern = f; }
  panelZeit = prefs.getUChar("panzeit", 0) % ANZ(PANEL_MS);
  panelHell = prefs.getUChar("panhell", 0) % PANEL_STUFEN;
  panelFarbe = prefs.getUChar("panfarbe", 0) % PANEL_FARBEN;
  u8g2.setContrast(KONTRAST[kontrast < 1 ? kontrast : 1]);   // im Dunkeln nur schwach leuchten
  kamStart();
  enum { P_MODUS, P_BEL, P_PAUSE, P_ANZAHL, P_START, P_AUS, P_PANEL, P_FARBE, P_HELL, P_LOS, P_KOPPELN, P_ZURUECK, P_N };
  int sel = P_MODUS; bool offen = false; uint32_t letzte = 0;   // offen = Wert wird gerade geaendert
  while (true) {
    bool einzel = fern.modus == MOD_EINZEL;
    bool da[P_N] = {true, !einzel, fern.modus == MOD_INTERVALL, !einzel, !einzel, !einzel, true, panelZeit > 0, panelZeit > 0, true, true, true};
    int e = btnEvent();
    if (e == 1 && offen) {
      switch (sel) {
        case P_MODUS:  fern.modus = (fern.modus + 1) % MOD_N; break;
        case P_BEL:    fern.bel = (fern.bel + 1) % ANZ(BEL_S); break;
        case P_PAUSE:  fern.pause = (fern.pause + 1) % ANZ(PAUSE_S); break;
        case P_ANZAHL: fern.anzahl = (fern.anzahl + 1) % ANZ(ANZAHL); break;
        case P_START:  fern.start = (fern.start + 1) % ANZ(START_S); break;
        case P_AUS:    fern.aus = (fern.aus + 1) % ANZ(AUS_S); break;
        case P_PANEL:  panelZeit = (panelZeit + 1) % ANZ(PANEL_MS); break;
        case P_FARBE:  panelFarbe = (panelFarbe + 1) % PANEL_FARBEN; break;
        case P_HELL:   panelHell = (panelHell + 1) % PANEL_STUFEN; break;
      }
    } else if (e == 2 && sel < P_LOS) {
      offen = !offen;
    } else if (e == 1) {
      do sel = (sel + 1) % P_N; while (!da[sel]);
    } else if (e == 2 && sel == P_LOS) {
      fernSpeichern();
      if (!kamGekoppelt) {
        msg("Erst Kamera koppeln:", "Netzwerkmenü,", "Funkfernst.optionen,", "Funkfernst. speichern", "Taste = zurück");
        while (!kamGekoppelt && btnEvent() == 0) fernHintergrund();
      } else {
        panelDunkel = panelScharf = panelZeit > 0;   // Panel erst aus, dann leuchtet es bei jedem Bild kurz
        if (einzel) fernEinzel(); else fernSerie();
        panelScharf = panelDunkel = false;
      }
    } else if (e == 2 && sel == P_KOPPELN) {
      msg("Kopplung löschen und", "neu koppeln?", "", "kurz = ja", "lang = nein");
      if (waitButton() == 1) { kamVergessen = true; while (kamVergessen) delay(10); }
    } else if (e == 2) break;

    if (e || !letzte || millis() - letzte >= 200) {
      bool melden = e || !letzte;
      letzte = millis();
      einzel = fern.modus == MOD_EINZEL;
      bool zeigen[P_N] = {true, !einzel, fern.modus == MOD_INTERVALL, !einzel, !einzel, !einzel, true, panelZeit > 0, panelZeit > 0, true, true, true};
      const char *name[P_N] = {"Modus", "Belichtung", "Pause", "Anzahl", "Start in", "Display aus", "Flatpanel", "Panel-Farbe", "Panel-Licht", "STARTEN", "Neu koppeln", "Zurück"};
      char w[P_N][16] = {};
      snprintf(w[P_MODUS], 16, "%s", MOD_NAME[fern.modus]);
      sekText(w[P_BEL], 16, BEL_S[fern.bel]);
      sekText(w[P_PAUSE], 16, PAUSE_S[fern.pause]);
      if (ANZAHL[fern.anzahl]) snprintf(w[P_ANZAHL], 16, "%u", ANZAHL[fern.anzahl]); else snprintf(w[P_ANZAHL], 16, "endlos");
      sekText(w[P_START], 16, START_S[fern.start]);
      if (AUS_S[fern.aus]) sekText(w[P_AUS], 16, AUS_S[fern.aus]); else snprintf(w[P_AUS], 16, "nie");
      if (panelZeit) snprintf(w[P_PANEL], 16, "%u,%u s", PANEL_MS[panelZeit] / 1000, PANEL_MS[panelZeit] / 100 % 10); else snprintf(w[P_PANEL], 16, "aus");
      snprintf(w[P_FARBE], 16, "%s", PANEL_FARBE[panelFarbe]);
      snprintf(w[P_HELL], 16, "Stufe %u", panelHell + 1);
      if (melden) Serial.printf("> %s %s%s\n", name[sel], w[sel], offen ? " (offen)" : "");
      u8g2.clearBuffer(); fernKopf();
      int zeilen = BIG ? 9 : 4, platz = 0, erste = 0;
      for (int i = 0; i <= sel; i++) platz += zeigen[i];
      if (platz > zeilen) erste = platz - zeilen;
      u8g2.setFont(u8g2_font_6x10_tf);
      for (int i = 0, z = 0; i < P_N; i++) {
        if (!zeigen[i]) continue;
        int zeile = z++ - erste;
        if (zeile < 0 || zeile >= zeilen) continue;
        int y = 21 + zeile * 11;
        if (i == sel) u8g2.drawUTF8(0, y, ">");
        u8g2.drawUTF8(8, y, name[i]);
        if (i == sel && offen) {   // geoeffneter Wert: dunkle Schrift auf hellem Feld
          int b = u8g2.getUTF8Width(w[i]);
          u8g2.drawBox(124 - b, y - 9, b + 4, 11);
          u8g2.setDrawColor(0); textRechts(126, y, w[i]); u8g2.setDrawColor(1);
        } else textRechts(128, y, w[i]);
      }
      u8g2.setFont(u8g2_font_5x8_tf);
      u8g2.drawUTF8(0, BIG ? 126 : 63, offen ? "kurz: ändern lang: fertig" : sel < P_LOS ? "kurz: weiter lang: öffnen" : sel == P_LOS ? "kurz: weiter lang: START" : "kurz: weiter lang: OK");
      u8g2.sendBuffer();
    }
    fernHintergrund();
  }
  fernSpeichern();
  kamStopp();
  applyContrast();
}

// ---------- Menue ----------
void menu() {
  int sel = 0; const int N = 10;
  while (true) {
    char items[N][24];
    snprintf(items[0], 24, "Fernauslöser");
    snprintf(items[1], 24, "Ort: %s", ORTE[ortIdx].name);
    snprintf(items[2], 24, "Ziel: %s", ZIELE[zielIdx].name);
    snprintf(items[3], 24, "Handy verbinden");
    snprintf(items[4], 24, "Kompass kal.");
    snprintf(items[5], 24, "6 Seiten (Neigung)");
    snprintf(items[6], 24, "Lage 180 Grad");
    snprintf(items[7], 24, "Helligkeit: %d", kontrast);
    snprintf(items[8], 24, "Kal. löschen");
    snprintf(items[9], 24, "Zurück");
    u8g2.clearBuffer(); u8g2.setFont(u8g2_font_6x10_tf);
    int rows = BIG ? 10 : 5;
    int first = sel > rows - 1 ? sel - (rows - 1) : 0;
    for (int i = first; i < first + rows && i < N; i++) {
      int y = 10 + (i - first) * 12;
      u8g2.setFont(u8g2_font_6x10_tf);
      if (i == sel) u8g2.drawUTF8(0, y, ">");
      drawFit(8, y, items[i], u8g2_font_6x10_tf);
    }
    u8g2.sendBuffer();
    int e = waitButton();
    if (e == 1) { sel = (sel + 1) % N; continue; }
    switch (sel) {
      case 0: fernausloeser(); return;
      case 1: ortIdx = (ortIdx + 1) % N_ORTE; saveAll(); break;
      case 2: zielIdx = (zielIdx + 1) % N_ZIELE; saveAll(); break;
      case 3: phoneMode(); return;
      case 4: calCompass(); return;
      case 5: calSixSides(); return;
      case 6: calLage(); return;
      case 7: kontrast = (kontrast + 1) % sizeof(KONTRAST); applyContrast(); saveAll(); break;
      case 8: { calDefaults(); saveAll(); msg("Kalibrierung gelöscht"); delay(1000); return; }
      default: return;
    }
  }
}

// ---------- Setup / Loop ----------
void setup() {
  setCpuFrequencyMhz(80);
  WiFi.mode(WIFI_OFF);
  pinMode(PIN_LED, OUTPUT); digitalWrite(PIN_LED, HIGH);   // blaue LED aus
  pinMode(PIN_BTN, INPUT_PULLUP);
  analogSetPinAttenuation(PIN_VBAT, ADC_11db);
  Serial.begin(115200);
  Serial.setTxTimeoutMs(0);   // nicht blockieren, wenn am PC kein Programm mitliest (sonst bis 0,4 s Haenger)
  Wire.begin(PIN_SDA, PIN_SCL);
  wr(0x68, 0x37, 0x00); wr(0x69, 0x37, 0x00);   // MPU-Bypass aus (bleibt sonst nach Neustart an und blockiert das Display)
  u8g2.setBusClock(400000);
  u8g2.begin();
#if OLED_TYP == 2
  u8g2.sendF("ca", 0xD3, 0x60);   // Bild-Versatz fuer 1,5" GME128128 (sonst verschoben)
#endif
  Wire.setClock(400000);
  prefs.begin("ausricht", false);
  { Ort e; if (prefs.getBytes("eigen", &e, sizeof(e)) == sizeof(e)) ORTE[ORT_EIGEN] = e; }
  ortIdx = prefs.getUChar("ort", 0) % N_ORTE;
  { Ziel z; if (prefs.getBytes("appziel", &z, sizeof(z)) == sizeof(z)) ZIELE[ZIEL_APP] = z; }
  zielIdx = prefs.getUChar("ziel", 0) % N_ZIELE;
  kontrast = prefs.getUChar("kon", 3) % sizeof(KONTRAST);
  applyContrast();
  if (prefs.getBytes("cal", &cal, sizeof(cal)) != sizeof(cal) || cal.magic != CAL_MAGIC) calDefaults();
  { char v[24]; snprintf(v, sizeof(v), "Firmware %d", FW_VERSION); msg("Ausrichthilfe", v, "Sensoren suchen..."); }
  initSensors();
  bmpInit();
#ifdef TEST_XIAO
  delay(3000);
  Serial.println("TEST_XIAO: Handy-Bluetooth starten"); bleInit(); delay(5000);
  for (int i = 1; i <= 2; i++) {
    Serial.printf("Durchgang %d: Fernausloeser an, frei %lu\n", i, (unsigned long)ESP.getFreeHeap()); kamStart(); delay(12000);
    kamStopp(); Serial.printf("Durchgang %d: wieder aus, Werbung %d, frei %lu\n", i, NimBLEDevice::getAdvertising()->isAdvertising(), (unsigned long)ESP.getFreeHeap()); delay(3000);
  }
  while (true) { Serial.println("Menue Fernausloeser"); fernausloeser(); delay(1000); }
#endif
  if (!sensorsOk()) {
    char a[32]; snprintf(a, sizeof(a), "gefunden: %s", sensorName());
    msg("SENSOR FEHLT", a, "Verkabelung prüfen", "(SDA=6 SCL=7)");
    while (true) delay(1000);
  }
  bleInit();
  for (int i = 0; i < 50; i++) { filterStep(); delay(20); }
  if (!(cal.flags & 7)) { msg("Noch nicht kalibriert", "Taste lang = Menü", "1. 6 Seiten", "2. Kompass kal.", "3. Lage 180 Grad"); delay(3000); }
}

uint32_t lastDraw = 0, lastRead = 0, lastBle = 0;
void loop() {
  if (millis() - lastRead >= 20) { lastRead = millis(); filterStep(); }
  int e = btnEvent();
  if (e == 1) screen = (screen + 1) % SCR_N;   // LIBELLE, PLATTE, ACHSE, KOMPASS, ZIEL, INFO
  if (e == 2) { menu(); lastDraw = 0; }
  updateBestaetigen();
  update.schritt();
  if (update.aktiv) { updateLauf(); lastDraw = 0; }
  bleHandle();
  bmpSchritt();
  akkuSchritt();
  if (millis() - lastBle >= 1000) { lastBle = millis(); bleNotify(); }
  if (millis() - lastDraw >= 100) {   // 10 Bilder pro Sekunde
    lastDraw = millis();
    if (screen == SCR_LIBELLE) drawLibelle();
    else if (screen == SCR_PLATTE || screen == SCR_ACHSE) drawMain();
    else if (screen == SCR_KOMPASS) drawKompass();
    else if (screen == SCR_ZIEL) drawZiel();
    else drawInfo();
    // Debug fuer den seriellen Monitor
    Meas m = measure(true);
    Serial.printf("az %.1f alt %.1f feld %.1f dip %.1f\n", m.az, m.alt, m.feld, m.dip);
  }
  delay(2);
}
