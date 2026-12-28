// Ausrichthilfe-App: Bluetooth zur Ausrichthilfe und zum Flatpanel, Polsucher-Uhr, Nacht-Planer,
// Belichtungsrechner, Checkliste, Logbuch. Alles offline, gespeichert nur auf dem Handy.
'use strict';
const $ = id => document.getElementById(id);
const A = window.Astro;

// ---------- Speicher (lokal auf dem Handy) ----------
const store = {
  get(k, d) { try { const v = localStorage.getItem('ah.' + k); return v === null ? d : JSON.parse(v); } catch (e) { return d; } },
  set(k, v) { try { localStorage.setItem('ah.' + k, JSON.stringify(v)); return true; } catch (e) { return false; } }
};
try { if (navigator.storage && navigator.storage.persist) navigator.storage.persist(); } catch (e) {}

// ---------- Orte (gleiche Reihenfolge wie ORTE[] in der Firmware) ----------
const ORTE = [
  ['Punda Maria', -22.69, 31.02], ['Shingwedzi', -23.11, 31.43], ['Letaba', -23.85, 31.58], ['Olifants', -24.01, 31.74],
  ['Satara', -24.39, 31.78], ['Skukuza', -24.99, 31.59], ['Lower Sabie', -25.12, 31.92], ['Pretoriuskop', -25.17, 31.27],
  ['Berg-en-Dal', -25.43, 31.45], ['Wilderness', -33.99, 22.58], ['Zuhause (Test Nord)', 49.0, 8.4]
];
let fix = null;
function standort() {
  const v = $('standort').value;
  if (v === 'gps') {
    if (fix) return { name: 'GPS', lat: fix.latitude, lon: fix.longitude, gps: true };
    return { name: 'Skukuza (noch kein GPS)', lat: ORTE[5][1], lon: ORTE[5][2], gps: false, ersatz: true };
  }
  const o = ORTE[+v];
  return { name: o[0], lat: o[1], lon: o[2], idx: +v };
}
// Zeitzone: im suedlichen Afrika immer Suedafrika-Zeit (UTC+2), sonst die des Handys
function tzMin(loc, t) {
  if (loc.lat < -15 && loc.lon > 15 && loc.lon < 36) return 120;
  return -new Date(t || Date.now()).getTimezoneOffset();
}
function tzName(loc) { return (loc.lat < -15 && loc.lon > 15 && loc.lon < 36) ? 'Uhrzeit Südafrika' : 'Uhrzeit Handy'; }
function hhmm(t, loc) { return new Date(t + tzMin(loc, t) * 60000).toISOString().slice(11, 16); }
function dauer(ms) { const m = Math.round(ms / 60000); return Math.floor(m / 60) + ':' + String(m % 60).padStart(2, '0') + ' h'; }
const de = (x, n = 1) => x.toFixed(n).replace('.', ',');

function standortListe() {
  const s = $('standort');
  s.innerHTML = '<option value="gps">GPS vom Handy</option>' + ORTE.map((o, i) => `<option value="${i}">${o[0]}</option>`).join('');
  s.value = store.get('standort', 'gps');
  if (![...s.options].some(o => o.value === s.value)) s.value = 'gps';
}
function zeigeStandort() {
  const l = standort();
  $('ortInfo').textContent = `${de(Math.abs(l.lat), 2)}° ${l.lat < 0 ? 'S' : 'N'}, ${de(Math.abs(l.lon), 2)}° ${l.lon < 0 ? 'W' : 'O'}` +
    (l.ersatz ? ' · warte auf GPS, rechne solange mit Skukuza' : '') + ` · ${tzName(l)}`;
}

// ---------- Tabs ----------
const TABS = ['ausrichten', 'polsucher', 'fokus', 'nacht', 'belichtung', 'liste', 'log', 'flat'];
let tab = store.get('tab', 'ausrichten');
function zeigeTab(t) {
  if (!TABS.includes(t)) t = 'ausrichten';
  tab = t; store.set('tab', t);
  document.querySelectorAll('#nav button').forEach(b => b.classList.toggle('on', b.dataset.t === t));
  document.querySelectorAll('.tab').forEach(s => s.classList.toggle('on', s.id === 't-' + t));
  aktualisiere();
}
function aktualisiere() {
  zeigeStandort();
  if (tab === 'ausrichten') zeigeZiele();
  if (tab === 'polsucher') zeichnePolsucher();
  if (tab === 'fokus') zeigeFokus();
  if (tab === 'nacht') nachtPlaner();
  if (tab === 'belichtung') belichtung();
}

// =====================================================================
// 1) Ausrichthilfe per Bluetooth
// =====================================================================
const SVC = '7a1c0001-8f3b-4c55-9e1a-6d2b5a7c0001';
const CMD = '7a1c0002-8f3b-4c55-9e1a-6d2b5a7c0001';
const STA = '7a1c0003-8f3b-4c55-9e1a-6d2b5a7c0001';
let cmdChar = null;

async function send(txt) {
  if (!cmdChar) return false;
  try { await cmdChar.writeValue(new TextEncoder().encode(txt)); return true; } catch (e) { $('msg').textContent = 'Senden fehlgeschlagen: ' + e.message; return false; }
}
// Ziel oder Stern (ra, dec, name) fuer die Anzeige ZIEL ans Geraet schicken, das Geraet springt dorthin
async function zielSenden(z) {
  const kurz = z.name.normalize('NFD').replace(/[\u0300-\u036f]/g, '').replace(/ß/g, 'ss').replace(/[χ]/g, 'chi').slice(0, 17);
  return await send('T,' + Date.now()) && await send(`Z,${z.ra},${z.dec},${kurz}`);
}
function arrowAz(d) { return Math.abs(d) < 0.3 ? 'OK' : (d > 0 ? '◀ ' : '▶ ') + de(Math.abs(d)) + '°'; }
function arrowAlt(d) { return Math.abs(d) < 0.3 ? 'OK' : (d > 0 ? '▼ ' : '▲ ') + de(Math.abs(d)) + '°'; }

function onStatus(ev) {
  const s = new TextDecoder().decode(ev.target.value).split(';');
  // ort;breite;missweisung;zeitOk;az;hoehe;dAz;dHoehe;feld;akku;antwort[;volt;temp;druck;trend]
  const [ort, lat, decl, zeit, az, alt, dAz, dAlt, feld, akku, antw, volt, temp, druck, trend] = s;
  const azOk = parseFloat(az) >= 0;
  $('dAz').textContent = azOk ? arrowAz(parseFloat(dAz)) : '–';
  $('dAlt').textContent = arrowAlt(parseFloat(dAlt));
  $('az').textContent = azOk ? `ist ${de(parseFloat(az))}°, Ziel ${parseFloat(lat) < 0 ? 180 : 0}°` : 'Platte zu flach';
  $('alt').textContent = `ist ${de(parseFloat(alt))}°, Ziel ${de(Math.abs(parseFloat(lat)))}°`;
  $('info').textContent = `Gerät: ${ort} (${de(parseFloat(lat), 2)}°, Missweisung ${decl}°) · Uhrzeit ${zeit === '1' ? 'ok' : 'fehlt'} · Feld ${feld} µT`;
  zeigeAkku(parseInt(akku, 10), parseFloat(volt));
  zeigeWetter(parseFloat(temp), parseFloat(druck), parseFloat(trend));
  if (antw) $('msg').textContent = antw;
}

// 5) Akkustand
function zeigeAkku(p, v) {
  const pill = $('pAkku'), box = $('akkuBox');
  if (isNaN(p)) { pill.hidden = true; box.hidden = true; return; }
  pill.hidden = false; box.hidden = false;
  const vt = isNaN(v) || v < 2.5 ? '' : ` (${de(v, 2)} V)`;
  if (p < 0) {
    pill.textContent = 'Gerät: USB'; pill.classList.remove('warn');
    $('akkuBar').style.width = '100%'; $('akkuTxt').textContent = 'USB'; $('akkuWarn').textContent = '';
    return;
  }
  pill.textContent = `Gerät ${p} %`; pill.classList.toggle('warn', p <= 15);
  $('akkuBar').style.width = p + '%'; $('akkuTxt').textContent = p + ' %' + vt;
  $('akkuWarn').textContent = p <= 15 ? 'Akku fast leer: bald per USB-C an die Powerbank.' : (p <= 30 ? 'Akku unter einem Drittel, reicht noch für etwa eine Ausrichtung.' : '');
}

// Barometer (BMP180 im GY-87): Temperatur im Gehaeuse, Luftdruck, Trend auf 3 Stunden
let geraetTemp = NaN;
function zeigeWetter(t, p, tr) {
  const box = $('wetterBox'), pill = $('pWetter');
  if (isNaN(p)) { box.hidden = true; pill.hidden = true; return; }
  box.hidden = false; geraetTemp = t;
  $('wTemp').textContent = isNaN(t) ? '–' : de(t) + ' °C';
  $('wDruck').textContent = de(p, 0) + ' hPa';
  let txt, warn = false;
  if (isNaN(tr)) txt = 'Trend nach ca. 40 Minuten';
  else if (tr <= -3) { txt = `fällt stark (${de(tr)} hPa in 3 h): Wetterumschwung, Wolken möglich`; warn = true; }
  else if (tr <= -1.5) { txt = `fällt (${de(tr)} hPa in 3 h): Himmel im Auge behalten`; warn = true; }
  else if (tr >= 1.5) txt = `steigt (+${de(tr)} hPa in 3 h): eher stabil`;
  else txt = `gleichbleibend (${tr >= 0 ? '+' : ''}${de(tr)} hPa in 3 h)`;
  $('wTrend').textContent = txt;
  pill.hidden = !warn; pill.textContent = 'Druck fällt'; pill.classList.toggle('warn', warn);
}

async function ahVerbinde(dev) {
  const srv = await dev.gatt.connect();
  const svc = await srv.getPrimaryService(SVC);
  const cmd = await svc.getCharacteristic(CMD);
  const sta = await svc.getCharacteristic(STA);
  sta.addEventListener('characteristicvaluechanged', onStatus);
  await sta.startNotifications();
  cmdChar = cmd;
  $('conn').textContent = 'verbunden mit ' + (dev.name || 'Ausrichthilfe');
  await send('T,' + Date.now());
  updButtons();
  await updAh.verbunden(dev, svc);
}
let ahDev = null;
$('btnConn').onclick = async () => {
  if (!navigator.bluetooth) { $('conn').textContent = 'Dieser Browser kann kein Bluetooth. Bitte Chrome auf Android nehmen.'; return; }
  try {
    const dev = await navigator.bluetooth.requestDevice({ filters: [{ services: [SVC] }] });
    if (dev !== ahDev) dev.addEventListener('gattserverdisconnected', () => { cmdChar = null; $('conn').textContent = 'getrennt'; $('pAkku').hidden = true; $('pWetter').hidden = true; updButtons(); updAh.getrennt(); });
    ahDev = dev;
    $('conn').textContent = 'verbinde ...';
    await ahVerbinde(dev);
  } catch (e) { $('conn').textContent = 'Fehler: ' + e.message; }
};

$('btnOrtSenden').onclick = async () => {
  const l = standort();
  if (l.gps) await send(`P,${l.lat.toFixed(4)},${l.lon.toFixed(4)}`);
  else if (l.idx !== undefined) await send('O,' + l.idx);
  else { $('msg').textContent = 'Noch kein GPS. Warte kurz oder wähle oben einen festen Ort.'; return; }
  await send('T,' + Date.now());
};
function updButtons() {
  $('btnOrtSenden').disabled = !cmdChar;
  $('sConn').hidden = !!cmdChar; $('sSenden').hidden = !cmdChar;
  if (!cmdChar) $('sMsg').textContent = '';
}

if ('geolocation' in navigator) {
  navigator.geolocation.watchPosition(p => {
    const erstes = !fix; fix = p.coords;
    $('gps').textContent = `GPS: ${fix.latitude.toFixed(4)}°, ${fix.longitude.toFixed(4)}° (±${Math.round(fix.accuracy)} m)`;
    if (erstes && $('standort').value === 'gps') aktualisiere(); else zeigeStandort();
  }, e => { $('gps').textContent = 'GPS nicht verfügbar: ' + e.message; }, { enableHighAccuracy: true, maximumAge: 60000, timeout: 60000 });
} else $('gps').textContent = 'kein GPS im Browser';

// ---- Zielliste (ziele.json, offline aus dem Cache) ----
let ZIELE = [];
function himmel(az) { return ['N', 'NO', 'O', 'SO', 'S', 'SW', 'W', 'NW'][Math.round(az / 45) % 8]; }
function zeigeZiele() {
  const box = $('ziele'); box.innerHTML = '';
  const l = standort(), now = Date.now();
  let liste = ZIELE.map(z => Object.assign({}, z, A.altAz(z.ra, z.dec, l.lat, l.lon, now)));
  if ($('nurSicht').checked) liste = liste.filter(z => z.alt > 15);
  liste.sort((a, b) => b.alt - a.alt);
  if (!liste.length) box.innerHTML = '<div class="small">gerade nichts davon hoch genug</div>';
  for (const z of liste) {
    const d = document.createElement('div'); d.className = 'ziel';
    d.innerHTML = `<div><div class="zn"></div><div class="small"></div><div class="small hi emp"></div></div>
      <div class="small" style="text-align:right">${z.alt.toFixed(0)}° hoch<br>${himmel(z.az)} ${z.az.toFixed(0)}°<br><button class="zr" style="width:auto;padding:.2rem .5rem;font-size:.8rem;margin:.2rem 0 0">Rechner</button></div>`;
    d.querySelector('.zn').textContent = z.name;
    d.querySelector('.small').textContent = `${z.typ} · ${z.hinweis}`;
    const e = empfehlung(z), zb = d.querySelector('.zr');
    if (e) {
      d.querySelector('.emp').textContent = empfehlungTxt(e);
      zb.onclick = ev => { ev.stopPropagation(); zielInRechner(z, e); };
    } else zb.remove();
    d.onclick = async () => {
      if (!cmdChar) { $('msg').textContent = 'Erst verbinden.'; return; }
      await zielSenden(z);
    };
    box.appendChild(d);
  }
}
$('nurSicht').onchange = zeigeZiele;
function zielInRechner(z, e) {
  $('bObj').value = e.o; belichtungObjektiv(true);
  $('bF').value = e.f; blendeGewaehlt = false; flatMerken = true;
  $('bZiel').value = ZIELE.indexOf(ZIELE.find(x => x.name === z.name));
  $('bAusr').value = e.polsucher ? '5' : '30';
  $('bGesamt').value = String(e.gesamt);
  zeigeTab('belichtung');
}

// =====================================================================
// 2) Polsucher-Uhr
// =====================================================================
function zeichnePolsucher() {
  const l = standort(), now = Date.now();
  const p = A.polUhr(l.lat, l.lon, now);
  const umg = $('polUmgedreht').checked;
  const w = umg ? (p.uhr + 180) % 360 : p.uhr;            // Winkel im Polsucher, im Uhrzeigersinn ab 12
  const cv = $('polCanvas'), c = cv.getContext('2d'), S = cv.width, M = S / 2;
  c.clearRect(0, 0, S, S);
  c.fillStyle = '#050000'; c.beginPath(); c.arc(M, M, M - 4, 0, 2 * Math.PI); c.fill();
  c.strokeStyle = '#4a0e0b'; c.lineWidth = 2; c.stroke();
  const r = M * 0.68;                                       // Kreis, auf dem der Polstern steht
  c.strokeStyle = '#a8302a'; c.lineWidth = 2;
  c.beginPath(); c.arc(M, M, r, 0, 2 * Math.PI); c.stroke();
  c.beginPath(); c.moveTo(M - M * 0.9, M); c.lineTo(M + M * 0.9, M); c.moveTo(M, M - M * 0.9); c.lineTo(M, M + M * 0.9); c.stroke();
  c.fillStyle = '#a8302a'; c.font = `${S * 0.06}px system-ui`; c.textAlign = 'center'; c.textBaseline = 'middle';
  for (let h = 1; h <= 12; h++) {
    const a = h * 30 * Math.PI / 180, rr = M * 0.82;
    if (h % 3 === 0) c.fillText(String(h), M + rr * Math.sin(a), M - rr * Math.cos(a));
    else { c.beginPath(); c.arc(M + rr * Math.sin(a), M - rr * Math.cos(a), S * 0.008, 0, 2 * Math.PI); c.fill(); }
  }
  const a = w * Math.PI / 180, x = M + r * Math.sin(a), y = M - r * Math.cos(a);
  c.strokeStyle = '#ff4a3d'; c.lineWidth = 3; c.beginPath(); c.moveTo(M, M); c.lineTo(x, y); c.stroke();
  c.fillStyle = '#ff8a7a'; c.beginPath(); c.arc(x, y, S * 0.03, 0, 2 * Math.PI); c.fill();
  c.fillStyle = '#ff4a3d'; c.beginPath(); c.arc(M, M, S * 0.012, 0, 2 * Math.PI); c.fill();
  // Uhrzeit-Text
  const std = w / 30, h = Math.floor(std) || 12, min = Math.round((std - Math.floor(std)) * 60);
  const hh = min === 60 ? (h % 12) + 1 : h, mm = min === 60 ? 0 : min;
  $('polTitel').textContent = `Polsucher-Uhr: ${p.name}`;
  $('polText').textContent = `${p.name} auf ${hh}:${String(mm).padStart(2, '0')} Uhr`;
  $('polText2').textContent = `${de(w, 0)}° im Uhrzeigersinn ab 12 · ${de(p.abstand, 2)}° vom Pol · Bild ${umg ? 'umgedreht' : 'aufrecht'} · ${hhmm(now, l)} ${tzName(l)}`;
  $('polHinweis').textContent = l.lat < 0
    ? 'Sigma Octantis ist sehr schwach (5,4 mag). Im Polsucher siehst du ihn gut, mit bloßem Auge kaum. Er steht 1,16° vom Pol entfernt.'
    : 'Polaris ist hell und leicht zu finden. Er steht 0,62° vom Pol entfernt.';
}
$('polUmgedreht').checked = store.get('polUmgedreht', true);
$('polUmgedreht').onchange = () => { store.set('polUmgedreht', $('polUmgedreht').checked); zeichnePolsucher(); };

// =====================================================================
// 2b) Fokussiersterne: helle Sterne in der Naehe des Ziels
// =====================================================================
// Name, RA, Dek (Grad, J2000), Helligkeit (mag), woran man ihn erkennt
const FOKUSSTERNE = [
  ['Sirius', 101.287, -16.716, -1.46, 'hellster Stern am Himmel, weiß, Großer Hund'],
  ['Canopus', 95.988, -52.696, -0.74, 'zweithellster Stern, weiß, Schiffskiel'],
  ['Alpha Centauri', 219.902, -60.834, -0.27, 'gelblich, zeigt mit Hadar zum Kreuz des Südens. Doppelstern, ab 200 mm leicht länglich'],
  ['Arktur', 213.915, 19.182, -0.05, 'orange, Bootes'],
  ['Wega', 279.235, 38.784, 0.03, 'bläulich-weiß, Leier'],
  ['Capella', 79.172, 45.998, 0.08, 'gelblich, Fuhrmann'],
  ['Rigel', 78.634, -8.202, 0.13, 'bläulich-weiß, Fuß des Orion'],
  ['Prokyon', 114.825, 5.225, 0.34, 'weiß, Kleiner Hund'],
  ['Achernar', 24.429, -57.237, 0.46, 'bläulich, Ende des Flusses Eridanus'],
  ['Beteigeuze', 88.793, 7.407, 0.5, 'orange-rot, Schulter des Orion'],
  ['Hadar', 210.956, -60.373, 0.61, 'bläulich, neben Alpha Centauri'],
  ['Atair', 297.696, 8.868, 0.76, 'weiß, Adler'],
  ['Acrux', 186.65, -63.099, 0.77, 'bläulich, unteres (langes) Ende vom Kreuz des Südens'],
  ['Aldebaran', 68.98, 16.509, 0.86, 'orange, Auge des Stiers'],
  ['Antares', 247.352, -26.432, 0.96, 'orange-rot, Herz des Skorpions'],
  ['Spica', 201.298, -11.161, 0.97, 'bläulich, Jungfrau'],
  ['Pollux', 116.329, 28.026, 1.14, 'gelb-orange, Zwillinge'],
  ['Fomalhaut', 344.413, -29.622, 1.16, 'weiß, steht recht allein, Südlicher Fisch'],
  ['Deneb', 310.358, 45.28, 1.25, 'weiß, Schwanz des Schwans'],
  ['Mimosa', 191.93, -59.689, 1.25, 'bläulich, Kreuz des Südens'],
  ['Regulus', 152.093, 11.967, 1.35, 'bläulich-weiß, Löwe'],
  ['Kastor', 113.65, 31.888, 1.58, 'weiß, Zwillinge, neben Pollux'],
  ['Shaula', 263.402, -37.104, 1.62, 'bläulich, Stachel des Skorpions'],
  ['Gacrux', 187.791, -57.113, 1.63, 'orange-rot, oberes Ende vom Kreuz des Südens'],
  ['Miaplacidus', 138.3, -69.717, 1.67, 'weiß, Schiffskiel, nahe der Großen Magellanschen Wolke'],
  ['Alnair', 332.058, -46.961, 1.74, 'bläulich, Kranich'],
  ['Alioth', 193.507, 55.96, 1.77, 'weiß, Deichsel des Großen Wagens'],
  ['Mirfak', 51.081, 49.861, 1.79, 'gelblich-weiß, Perseus'],
  ['Dubhe', 165.932, 61.751, 1.79, 'gelb-orange, hintere obere Ecke vom Kasten des Großen Wagens'],
  ['Kaus Australis', 276.043, -34.385, 1.85, 'bläulich-weiß, Schütze'],
  ['Alkaid', 206.885, 49.313, 1.86, 'bläulich, Ende der Deichsel des Großen Wagens'],
  ['Peacock', 306.412, -56.735, 1.94, 'bläulich, Pfau'],
  ['Polarstern', 37.955, 89.264, 1.98, 'genau im Norden, bleibt auch ohne Nomad fast stehen'],
  ['Hamal', 31.793, 23.462, 2.0, 'orange, Widder'],
  ['Alpheratz', 2.097, 29.09, 2.06, 'bläulich-weiß, Ecke des Pegasus-Vierecks']
].map(([name, ra, dec, mag, info]) => ({ name, ra, dec, mag, info }));
const FOKUS_MIN = 20, FOKUS_MAX = 80;    // darunter Dunst und Baeume, darueber kommt man schlecht ans Display

// Abstand (Grad) und Richtung von a nach b, so wie man es am Himmel sieht (oben = zum Zenit)
function vonNach(a, b) {
  const r = A.R, s = x => Math.sin(x * r), c = x => Math.cos(x * r), dAz = b.az - a.az;
  const x = c(b.alt) * s(dAz), y = c(a.alt) * s(b.alt) - s(a.alt) * c(b.alt) * c(dAz);
  const abstand = Math.atan2(Math.hypot(x, y), s(a.alt) * s(b.alt) + c(a.alt) * c(b.alt) * c(dAz)) / r;
  const w = A.norm(Math.atan2(x, y) / r);
  return { abstand, wo: ['oberhalb', 'rechts oberhalb', 'rechts', 'rechts unterhalb', 'unterhalb', 'links unterhalb', 'links', 'links oberhalb'][Math.round(w / 45) % 8] };
}
function faeuste(grad) { const n = Math.round(grad / 5) / 2; return n < 1 ? 'weniger als eine Faust' : n === 1 ? 'etwa eine Faust' : `etwa ${de(n, n % 1 ? 1 : 0)} Fäuste`; }
// Beste Fokussiersterne zuerst. Mit Ziel zaehlt vor allem die Naehe, ohne Ziel die Helligkeit.
function fokusSterne(loc, t, ziel) {
  const z = ziel && A.altAz(ziel.ra, ziel.dec, loc.lat, loc.lon, t), zielOben = !!z && z.alt > 0;
  const sterne = FOKUSSTERNE.map(s => Object.assign({}, s, A.altAz(s.ra, s.dec, loc.lat, loc.lon, t)))
    .filter(s => s.alt >= FOKUS_MIN);
  for (const s of sterne) {
    if (zielOben) s.rel = vonNach(z, s);
    s.rang = (zielOben ? s.rel.abstand : 0) + 10 * s.mag + (s.alt > FOKUS_MAX ? 30 : 0);
  }
  return { sterne: sterne.sort((a, b) => a.rang - b.rang), zielOben };
}
function fokusZielAuswahl() {
  $('sZiel').innerHTML = '<option value="">egal, einfach hell</option>' + ZIELE.map(z => `<option value="${esc(z.name)}">${esc(z.name)}</option>`).join('');
  const n = store.get('fokusZiel', '');
  $('sZiel').value = ZIELE.some(z => z.name === n) ? n : '';
}
let sZeitOpts = '', fokusBester = null;
function zeigeFokus() {
  const l = standort(), jetzt = Date.now(), wahl = +$('sZeit').value || 0, t = Math.max(wahl, jetzt);
  // naechste 12 volle Stunden; nur neu aufbauen, wenn sich etwas aendert (sonst klappt die offene Auswahl zu)
  const voll = Math.ceil(jetzt / 3600000) * 3600000;
  const opts = '<option value="0">jetzt</option>' + [...Array(12)].map((_, i) => voll + i * 3600000).map(x => `<option value="${x}">${hhmm(x, l)} Uhr</option>`).join('');
  if (opts !== sZeitOpts) { sZeitOpts = opts; $('sZeit').innerHTML = opts; $('sZeit').value = wahl >= voll ? String(wahl) : '0'; }
  const ziel = ZIELE.find(z => z.name === $('sZiel').value);
  const { sterne, zielOben } = fokusSterne(l, t, ziel);
  const so = A.sun(t), hell = A.altAz(so.ra, so.dec, l.lat, l.lon, t).alt > -6;
  $('sHinweis').textContent = [
    hell ? (wahl > jetzt ? 'Um diese Zeit ist es noch oder schon wieder hell.' : 'Es ist gerade noch hell. Wähle bei „Wann?“ eine Uhrzeit nach Sonnenuntergang.') : '',
    ziel && !zielOben ? `${ziel.name} steht dann unter dem Horizont. Gezeigt werden darum einfach die hellsten Sterne.` : ''
  ].filter(Boolean).join(' ');
  const wo = s => `${himmel(s.az)} ${s.az.toFixed(0)}° · ${s.alt.toFixed(0)}° hoch`;
  const rel = s => s.rel ? `${s.rel.abstand.toFixed(0)}° ${s.rel.wo} vom Ziel (${faeuste(s.rel.abstand)})` : '';
  const b = sterne[0];
  fokusBester = b; $('sSenden').textContent = b ? `${b.name} an die Ausrichthilfe senden` : ''; $('sSenden').disabled = !b;
  $('sBest').innerHTML = b ? `<div class="big" style="margin-top:.6rem">${esc(b.name)}</div>
    <div class="hi">${esc(b.info)}</div>
    <div class="grid" style="margin-top:.5rem">
      <div><div class="lab">Richtung</div><div class="mid">${himmel(b.az)} ${b.az.toFixed(0)}°</div></div>
      <div><div class="lab">Höhe</div><div class="mid">${b.alt.toFixed(0)}°</div><div class="small">${faeuste(b.alt)} über dem Horizont</div></div>
    </div>${b.rel ? `<div style="margin-top:.4rem">${rel(b)}</div>` : ''}` : '<div class="small">Gerade steht kein heller Stern hoch genug.</div>';
  $('sListe').innerHTML = sterne.slice(1, 9).map(s => `<div class="ziel" data-stern="${esc(s.name)}"><div><div class="zn">${esc(s.name)}</div>
    <div class="small">${esc(s.info)}</div>${s.rel ? `<div class="small hi">${rel(s)}</div>` : ''}</div>
    <div class="small" style="text-align:right;white-space:nowrap">${wo(s).replace(' · ', '<br>')}</div></div>`).join('') || '<div class="small">keine weiteren</div>';
}
$('sZiel').onchange = () => { store.set('fokusZiel', $('sZiel').value); zeigeFokus(); };
$('sZeit').onchange = zeigeFokus;
async function sternSenden(s) {
  if (!cmdChar) { $('sMsg').textContent = 'Erst mit der Ausrichthilfe verbinden.'; return; }
  $('sMsg').textContent = `sende ${s.name} ...`;
  $('sMsg').textContent = await zielSenden(s) ? `${s.name} ist gesendet. Das Gerät zeigt jetzt ZIEL.` : 'Senden hat nicht geklappt. Bitte neu verbinden.';
}
$('sSenden').onclick = () => { if (fokusBester) sternSenden(fokusBester); };
$('sListe').onclick = ev => {
  const d = ev.target.closest('[data-stern]'), s = d && FOKUSSTERNE.find(x => x.name === d.dataset.stern);
  if (!s) return;
  sternSenden(s); $('sMsg').scrollIntoView({ block: 'center', behavior: 'smooth' });
};
$('sConn').onclick = async () => {
  $('sMsg').textContent = 'verbinde ...';
  await $('btnConn').onclick();
  $('sMsg').textContent = $('conn').textContent;
};

// =====================================================================
// 3) Nacht-Planer
// =====================================================================
function heuteNacht(loc) {
  // Nacht = lokales Datum 12 Stunden vorher (um 2 Uhr frueh gilt noch die Nacht von gestern)
  const t = Date.now() + tzMin(loc) * 60000 - 12 * 3600000;
  return new Date(t).toISOString().slice(0, 10);
}
function nachtStart(datum, loc) {   // lokaler Mittag des Datums als UTC-ms
  const [y, m, d] = datum.split('-').map(Number);
  const t = Date.UTC(y, m - 1, d, 12);
  return t - tzMin(loc, t) * 60000;
}
function nachtDaten(datum, loc, ziel, schritt) {
  const t0 = nachtStart(datum, loc);
  return A.nacht(loc.lat, loc.lon, t0, t0 + 24 * 3600000, schritt, ziel);
}
const dunkelBed = p => p.sonne < -18 && p.mond < 0;
function summe(ab) { return ab.reduce((s, a) => s + a[1] - a[0], 0); }

function nachtPlaner() {
  const loc = standort();
  if (!$('nDatum').value) $('nDatum').value = heuteNacht(loc);
  const datum = $('nDatum').value;
  const zi = $('nZiel').value, ziel = zi === '' ? null : ZIELE[+zi];
  const minAlt = +$('nMin').value;
  const pts = nachtDaten(datum, loc, ziel, 2);
  const k = (f, w) => A.kreuzungen(pts, f, w);
  const auf = k(p => p.sonne, -0.833), astro = k(p => p.sonne, -18), mondK = k(p => p.mond, 0);
  const unter = auf.find(e => !e.steigt), aufg = auf.find(e => e.steigt);
  const aEnde = astro.find(e => !e.steigt), aBeginn = astro.find(e => e.steigt);
  const mitte = pts[Math.floor(pts.length / 2)];
  const mondPct = Math.round(mitte.illum * 100);
  const dunkel = A.abschnitte(pts, dunkelBed);
  const f = t => hhmm(t, loc);

  const rows = [];
  if (unter) rows.push(['Sonnenuntergang', f(unter.t)]);
  if (aEnde) rows.push(['Richtig dunkel ab', f(aEnde.t)]);
  if (aBeginn) rows.push(['Dunkel bis', f(aBeginn.t)]);
  if (aufg) rows.push(['Sonnenaufgang', f(aufg.t)]);
  if (!aEnde && pts.some(p => p.sonne < -18)) rows.push(['Ganze Nacht dunkel', '']);
  if (!pts.some(p => p.sonne < -18)) rows.push(['Wird nicht ganz dunkel', '(Sonne nie 18° unter Horizont)']);
  for (const e of mondK) rows.push([e.steigt ? 'Mondaufgang' : 'Monduntergang', f(e.t)]);
  rows.push(['Mond', `${mondPct} % beleuchtet, ${mitte.waxing ? 'zunehmend' : 'abnehmend'}`]);
  rows.push(['Mondfrei dunkel', dunkel.length ? dunkel.map(a => f(a[0]) + '–' + f(a[1])).join(', ') + ` (${dauer(summe(dunkel))})` : 'gar nicht']);

  let zielHtml = '';
  if (ziel) {
    let best = pts[0]; for (const p of pts) if (p.sonne < -12 && (best.sonne >= -12 || p.ziel > best.ziel)) best = p;
    const fenster = A.abschnitte(pts, p => dunkelBed(p) && p.ziel >= minAlt);
    const mondHell = A.abschnitte(pts, p => p.sonne < -18 && p.mond >= 0 && p.ziel >= minAlt);
    zielHtml = `<h2 style="margin-top:.8rem">${esc(ziel.name)}</h2><table>`;
    zielHtml += `<tr><td>Am höchsten (nachts)</td><td class="num">${best.sonne < -12 ? f(best.t) + ', ' + best.ziel.toFixed(0) + '°' : '–'}</td></tr>`;
    zielHtml += `<tr class="${fenster.length ? 'gut' : ''}"><td>Bestes Zeitfenster<br><span class="small">dunkel, kein Mond, über ${minAlt}°</span></td><td class="num">${fenster.length ? fenster.map(a => f(a[0]) + '–' + f(a[1])).join('<br>') + `<br>(${dauer(summe(fenster))})` : 'keins'}</td></tr>`;
    if (mondHell.length && mondPct > 5) zielHtml += `<tr><td>Hoch genug, aber Mond am Himmel</td><td class="num">${mondHell.map(a => f(a[0]) + '–' + f(a[1])).join('<br>')}</td></tr>`;
    zielHtml += '</table>';
    if (!fenster.length) zielHtml += `<p class="small">Tipp: anderes Datum, anderes Ziel oder niedrigere Mindesthöhe probieren.</p>`;
  }
  $('nTitel').textContent = `Nacht vom ${datum.split('-').reverse().join('.')} · ${loc.name}`;
  $('nErgebnis').innerHTML = '<table>' + rows.map(r => `<tr><td>${r[0]}</td><td class="num">${r[1]}</td></tr>`).join('') + '</table>' + zielHtml;
  zeichneNacht(pts, loc, ziel, minAlt);
  wolkenZeigen(pts, loc, ziel, minAlt);
  nachtTabelle(datum, loc);
  wolkenAuto(loc);
}

// ---- Bewoelkung: Vorhersage von Open-Meteo (kostenlos, ohne Schluessel), zwischengespeichert ----
let WOLKEN = store.get('wolken', null), wolkenVersuch = 0;
function wolkenPasst(loc) { return WOLKEN && Math.abs(WOLKEN.lat - loc.lat) < 0.3 && Math.abs(WOLKEN.lon - loc.lon) < 0.3; }
function wolkeBei(t) {   // Werte der naechsten vollen Stunde, oder null
  if (!WOLKEN) return null;
  const i = Math.round((t - WOLKEN.t[0]) / 3600000);
  if (i < 0 || i >= WOLKEN.t.length || WOLKEN.c[i] == null) return null;
  return { c: WOLKEN.c[i], lo: WOLKEN.lo[i], mi: WOLKEN.mi[i], hi: WOLKEN.hi[i], temp: WOLKEN.temp[i], tau: WOLKEN.tau[i], wind: WOLKEN.wind[i] };
}
async function wolkenLaden() {
  const loc = standort();
  $('wolkenInfo').textContent = 'lade Vorhersage ...';
  wolkenVersuch = Date.now();
  try {
    const url = 'https://api.open-meteo.com/v1/forecast?latitude=' + loc.lat.toFixed(3) + '&longitude=' + loc.lon.toFixed(3) +
      '&hourly=cloud_cover,cloud_cover_low,cloud_cover_mid,cloud_cover_high,temperature_2m,dew_point_2m,wind_speed_10m&forecast_days=8&timezone=GMT&timeformat=unixtime';
    const r = await fetch(url, { cache: 'no-store' });
    if (!r.ok) throw new Error('Server antwortet ' + r.status);
    const h = (await r.json()).hourly;
    WOLKEN = { lat: loc.lat, lon: loc.lon, ort: loc.name, geladen: Date.now(), t: h.time.map(x => x * 1000), c: h.cloud_cover,
      lo: h.cloud_cover_low, mi: h.cloud_cover_mid, hi: h.cloud_cover_high, temp: h.temperature_2m, tau: h.dew_point_2m, wind: h.wind_speed_10m };
    store.set('wolken', WOLKEN);
    if (tab === 'nacht') nachtPlaner();
  } catch (e) {
    $('wolkenInfo').textContent = 'Vorhersage nicht ladbar (kein Internet?). ' + (WOLKEN ? 'Gezeigt wird die gespeicherte.' : '');
  }
}
function wolkenAuto(loc) {
  const alt = !WOLKEN || Date.now() - WOLKEN.geladen > 3 * 3600000 || !wolkenPasst(loc);
  if (alt && navigator.onLine !== false && Date.now() - wolkenVersuch > 5 * 60000) wolkenLaden();
}
$('wolkenLaden').onclick = wolkenLaden;
function wolkenAlter() {
  const m = Math.round((Date.now() - WOLKEN.geladen) / 60000);
  return m < 60 ? `vor ${m} min` : m < 48 * 60 ? `vor ${Math.round(m / 60)} h` : `vor ${Math.round(m / 1440)} Tagen`;
}
function wolkenZeigen(pts, loc, ziel, minAlt) {
  const box = $('wolken'), info = $('wolkenInfo');
  if (!WOLKEN) { box.innerHTML = ''; info.textContent = 'Noch keine Vorhersage geladen.'; return; }
  const t18 = pts[0].t + 6 * 3600000;
  let html = '<div class="wstd">', n = 0, tau = false, wind = false;
  for (let h = 0; h <= 12; h++) {
    const t = t18 + h * 3600000, w = wolkeBei(t);
    html += `<div class="h">${hhmm(t, loc).slice(0, 2)}</div>`;
  }
  for (let h = 0; h <= 12; h++) {
    const t = t18 + h * 3600000, w = wolkeBei(t);
    if (!w) { html += '<div class="h">·</div>'; continue; }
    n++;
    const a = 0.08 + 0.6 * w.c / 100, mark = (w.temp - w.tau <= 2 ? 'T' : '') + (w.wind >= 25 ? 'W' : '');
    if (mark.includes('T')) tau = true; if (mark.includes('W')) wind = true;
    html += `<div style="background:rgba(255,120,100,${a.toFixed(2)});color:${w.c > 60 ? '#200' : 'var(--fg)'}">${Math.round(w.c)}${mark ? '<br>' + mark : ''}</div>`;
  }
  html += '</div>';
  if (!n) { box.innerHTML = ''; info.textContent = `Für diese Nacht gibt es noch keine Vorhersage (reicht ca. 7 Tage). Stand ${wolkenAlter()}.`; return; }
  const f = t => hhmm(t, loc);
  const klar = A.abschnitte(pts, p => { const w = wolkeBei(p.t); return dunkelBed(p) && w && w.c < 30 && (!ziel || p.ziel >= minAlt); });
  html += `<div class="${klar.length ? 'hi' : ''}" style="margin:.3rem 0">${ziel ? 'Klar, dunkel, ohne Mond und Ziel hoch genug' : 'Klar, dunkel und ohne Mond'}: <b>${klar.length ? klar.map(a => f(a[0]) + '–' + f(a[1])).join(', ') + ` (${dauer(summe(klar))})` : 'leider nicht'}</b></div>`;
  if (tau) html += '<div class="small hi">Taugefahr: Heizband von Anfang an einschalten.</div>';
  if (wind) html += '<div class="small hi">Windig: Stativ niedrig lassen, Gewicht an den Haken.</div>';
  box.innerHTML = html;
  info.textContent = `Vorhersage für ${WOLKEN.ort}, geladen ${wolkenAlter()}${wolkenPasst(loc) ? '' : ' (anderer Ort, bitte aktualisieren)'}.`;
}

function zeichneNacht(pts, loc, ziel, minAlt) {
  const cv = $('nCanvas'), c = cv.getContext('2d'), W = cv.width, H = cv.height;
  const L = 52, Rr = 30, T = 12, B = 36, pw = W - L - Rr, ph = H - T - B;
  // Ausschnitt: 18 bis 6 Uhr Ortszeit
  const t0 = pts[0].t + 6 * 3600000, t1 = pts[0].t + 18 * 3600000;
  const X = t => L + (t - t0) / (t1 - t0) * pw, Y = a => T + (1 - (a + 10) / 100) * ph;
  c.clearRect(0, 0, W, H);
  // Hintergrund nach Sonnenstand: je dunkler, desto schwaerzer
  for (let i = 1; i < pts.length; i++) {
    const p = pts[i]; if (p.t < t0 || p.t > t1) continue;
    const s = p.sonne, g = s > 0 ? 0.55 : s > -6 ? 0.4 : s > -12 ? 0.25 : s > -18 ? 0.12 : 0;
    c.fillStyle = `rgba(120,20,15,${g})`;
    c.fillRect(X(pts[i - 1].t), T, X(p.t) - X(pts[i - 1].t) + 1, ph);
    if (dunkelBed(p)) { c.fillStyle = 'rgba(255,74,61,0.10)'; c.fillRect(X(pts[i - 1].t), T + ph - 6, X(p.t) - X(pts[i - 1].t) + 1, 6); }
  }
  // Raster
  c.strokeStyle = '#4a0e0b'; c.lineWidth = 1; c.fillStyle = '#a8302a'; c.font = '22px system-ui';
  c.textAlign = 'right'; c.textBaseline = 'middle';
  for (const a of [0, 30, 60, 90]) { c.beginPath(); c.moveTo(L, Y(a)); c.lineTo(W - Rr, Y(a)); c.stroke(); c.fillText(a + '°', L - 4, Y(a)); }
  c.textAlign = 'center'; c.textBaseline = 'top';
  for (let h = 0; h <= 12; h += 2) { const t = t0 + h * 3600000; c.beginPath(); c.moveTo(X(t), T); c.lineTo(X(t), T + ph); c.stroke(); c.fillText(hhmm(t, loc), X(t), T + ph + 6); }
  if (ziel) { c.setLineDash([2, 4]); c.strokeStyle = '#a8302a'; c.beginPath(); c.moveTo(L, Y(minAlt)); c.lineTo(W - Rr, Y(minAlt)); c.stroke(); c.setLineDash([]); }
  const kurve = (f, farbe, breite, strich) => {
    c.strokeStyle = farbe; c.lineWidth = breite; c.setLineDash(strich || []); c.beginPath(); let an = false;
    for (const p of pts) { if (p.t < t0 || p.t > t1) continue; const y = Y(Math.max(-10, f(p))); an ? c.lineTo(X(p.t), y) : c.moveTo(X(p.t), y); an = true; }
    c.stroke(); c.setLineDash([]);
  };
  kurve(p => p.mondHoch, '#c06a60', 2, [8, 6]);
  if (ziel) kurve(p => p.ziel, '#ff4a3d', 4);
  $('nLegende').textContent = (ziel ? 'Durchgezogen: Höhe des Ziels · ' : '') + 'gestrichelt: Mond · dunkler Hintergrund = Nacht · Balken unten = mondfrei dunkel';
}

function nachtTabelle(datum, loc) {
  const zeilen = [];
  const [y, m, d] = datum.split('-').map(Number);
  for (let i = 0; i < 14; i++) {
    const dt = new Date(Date.UTC(y, m - 1, d + i)).toISOString().slice(0, 10);
    const pts = nachtDaten(dt, loc, null, 6);
    const dun = summe(A.abschnitte(pts, dunkelBed));
    const mitte = pts[Math.floor(pts.length / 2)];
    const ws = pts.filter(p => p.sonne < -18).map(p => wolkeBei(p.t)).filter(Boolean);
    const wolke = ws.length > 20 ? Math.round(ws.reduce((x, w) => x + w.c, 0) / ws.length) : null;
    zeilen.push({ dt, dun, mond: Math.round(mitte.illum * 100), wolke });
  }
  const tage = ['So', 'Mo', 'Di', 'Mi', 'Do', 'Fr', 'Sa'];
  $('nTabelle').innerHTML = '<table><tr><th>Nacht</th><th class="num">mondfrei dunkel</th><th class="num">Mond</th><th class="num">Wolken</th></tr>' +
    zeilen.map(z => {
      const wd = tage[new Date(z.dt + 'T12:00:00Z').getUTCDay()];
      return `<tr data-dt="${z.dt}" class="${z.dun >= 4 * 3600000 ? 'gut' : ''}" style="cursor:pointer"><td>${wd} ${z.dt.slice(8)}.${z.dt.slice(5, 7)}.</td><td class="num">${z.dun ? dauer(z.dun) : '–'}</td><td class="num">${z.mond} %</td><td class="num">${z.wolke == null ? '–' : z.wolke + ' %'}</td></tr>`;
    }).join('') + '</table>';
  $('nTabelle').querySelectorAll('tr[data-dt]').forEach(tr => tr.onclick = () => { $('nDatum').value = tr.dataset.dt; nachtPlaner(); window.scrollTo({ top: 0, behavior: 'smooth' }); });
}
['nDatum', 'nZiel', 'nMin'].forEach(id => $(id).onchange = nachtPlaner);

// =====================================================================
// 4) Belichtungsrechner
// =====================================================================
const PITCH = 4.22;   // Z50 II: 23,5 mm / 5568 Pixel
const OBJ = [
  { min: 16, max: 50, blende: [[16, 3.5], [24, 4.2], [35, 5.3], [50, 6.3]] },
  { min: 50, max: 250, blende: [[50, 4.5], [70, 4.8], [100, 5.3], [135, 5.6], [200, 6.3], [250, 6.3]] },
  { min: 9, max: 9, blende: [[9, 2.8]], name: 'Viltrox 9 mm' },  // Festbrennweite, Weitwinkel fuer Milchstrasse + Landschaft
  // Viltrox AF 85 mm F2 EVO. stern = vorgeschlagene Blende fuer Sterne, vorlaeufig, bis die Ecken bei f/2 und f/2,8 am Himmel verglichen sind
  { min: 85, max: 85, blende: [[85, 2]], stern: 2.8, name: 'Viltrox 85 mm' }
];
const OBJ_NAME = ['16–50', '50–250', 'Viltrox 9 mm', 'Viltrox 85 mm'];
const BLENDEN = [2, 2.2, 2.5, 2.8, 3.2, 3.5, 4, 4.5, 5, 5.6, 6.3, 7.1, 8];
const ZEITEN = [1, 1.3, 1.6, 2, 2.5, 3, 4, 5, 6, 8, 10, 13, 15, 20, 25, 30, 40, 50, 60, 90, 120, 150, 180, 240, 300];
const NOMAD_K = 6000;   // Erfahrungswert Gleichlauf: etwa 120 s bei 50 mm, 30 s bei 200 mm
function abrunden(t) { let r = ZEITEN[0]; for (const z of ZEITEN) if (z <= t) r = z; return r; }
function zeitTxt(t) { return t >= 60 ? (t % 60 ? `${Math.floor(t / 60)} min ${t % 60} s` : `${t / 60} min`) : de(t, t < 10 && t % 1 ? 1 : 0) + ' s'; }
function offeneBlende(o, f) {
  const b = OBJ[o].blende;
  for (let i = 1; i < b.length; i++) if (f <= b[i][0]) { const [f0, n0] = b[i - 1], [f1, n1] = b[i]; return n0 + (n1 - n0) * (f - f0) / (f1 - f0); }
  return b[b.length - 1][1];
}
function belichtungObjektiv(neu) {
  const o = +$('bObj').value, ob = OBJ[o], s = $('bF');
  s.min = ob.min; s.max = ob.max;
  if (neu) { s.value = o === 0 ? 50 : o === 1 ? 200 : ob.min; blendeGewaehlt = false; }
  s.disabled = ob.min === ob.max;
  belichtung();
}
let belErgebnis = null, blendeGewaehlt = false, flatMerken = false;   // flatMerken: Blende wurde vom Nutzer gewaehlt, fuer die Flats merken
// Flat-Einstellung zur Blende der Sternbilder: Panel FP2, ISO 100, Ziel etwa 35 % im RAW.
// FLAT_HELL = FLAT_LEVELS der Firmware (Stufe 0 bis 7). FLAT_ZIEL = Helligkeit * Zeit / Blende² aus den Test-Flats (f/8, Stufe 1, 1/30 s ergab 27 %).
const FLAT_HELL = [80, 56, 40, 28, 20, 14, 10, 7], FLAT_ZEITEN = [30, 25, 20, 15, 13, 10, 8, 6, 5, 4], FLAT_ZIEL = 0.0372;
function flatEinstellung(N) {
  const nenner = h => h / (N * N * FLAT_ZIEL);       // passende Zeit = 1/nenner s
  // hellste Stufe, bei der die Zeit nicht kuerzer als etwa 1/30 s wird (kuerzer ist nicht auf Streifen geprueft)
  let stufe = FLAT_HELL.findIndex(h => nenner(h) <= 35); if (stufe < 0) stufe = FLAT_HELL.length - 1;
  const n = nenner(FLAT_HELL[stufe]);
  const zeit = FLAT_ZEITEN.reduce((a, b) => Math.abs(Math.log(b / n)) < Math.abs(Math.log(a / n)) ? b : a);
  return { stufe, zeit };
}
// Belichtung fuer Brennweite f, Blende N, Deklination dec, Einnord-Fehler (Bogenminuten), Kamera-Hoechstzeit
// Z50 II: ohne 'Verlaengerte Belichtungszeiten (M)' hoechstens 30 s (danach nur Bulb/Time ohne Intervall-Timer)
function rechne(f, N, dec, fehler, kamMax) {
  const npf = A.npf(N, f, PITCH, dec), r500 = 500 / (f * 1.5);
  const tAusr = A.nachfuehrZeit(fehler, f, PITCH, 1.5);
  const tMax = Math.min(tAusr, NOMAD_K / f, 300);
  const startFrei = abrunden(tMax / 2);
  const max = Math.min(abrunden(tMax), kamMax), start = Math.min(startFrei, kamMax);
  // ISO wie fuer die ungebremste Zeit, dann um die gekuerzte Zeit hochgerechnet (volle Stufen, hoechstens 3200, sonst rauscht es zu stark)
  // lichtstarke Objektive (unter f/4,5) brauchen weniger ISO, z. B. 9 mm f/2,8 -> ISO 400
  const isoFrei = (startFrei >= 60 ? 800 : startFrei >= 20 ? 1600 : 3200) * Math.min(1, (N / 4.5) ** 2);
  const iso = [400, 800, 1600, 3200].find(i => i >= isoFrei * startFrei / start * 0.85) || 3200;
  // Vordergrund ohne Nomad (U2): zwischen NPF (ganz scharf) und 500er-Regel, hoechstens 30 s
  const u2 = Math.min(30, abrunden((npf + r500) / 2));
  return { npf, r500, tAusr, tMax, startFrei, max, start, iso, u2 };
}
// Empfehlung fuer ein Ziel aus ziele.json (Feld f = empfohlene Brennweite)
function empfehlung(z) {
  if (!z.f) return null;
  const o = z.f < 16 ? 2 : z.f < 50 ? 0 : z.f === 85 ? 3 : 1;        // 9 und 85 mm = Viltrox; 50 mm mit dem 50-250 (f/4,5 statt f/6,3)
  const N = OBJ[o].stern || Math.round(offeneBlende(o, z.f) * 10) / 10;
  const fehler = z.f > 85 ? 5 : 30;                 // ueber 85 mm mit Polsucher feinjustieren
  const kamMax = store.get('bLang', true) ? 900 : 30;
  const r = rechne(z.f, N, z.dec, fehler, kamMax);
  const gesamt = z.f > 50 ? 60 : 30;
  return { o, f: z.f, N, t: r.start, iso: r.iso, anz: Math.ceil(gesamt * 60 / r.start), gesamt, polsucher: fehler === 5 };
}
function empfehlungTxt(e) {
  return `${OBJ[e.o].min === OBJ[e.o].max ? OBJ_NAME[e.o] : OBJ_NAME[e.o] + ' bei ' + e.f + ' mm'} · f/${de(e.N)} · ${zeitTxt(e.t)} · ISO ${e.iso} · ${e.anz} Bilder (${e.gesamt} min) · U1` + (e.polsucher ? ' · Polsucher' : '');
}
function belichtung() {
  const o = +$('bObj').value, f = +$('bF').value;
  const offen = Math.round(offeneBlende(o, f) * 10) / 10;
  const alt = $('bBlende').value;
  $('bBlende').innerHTML = BLENDEN.filter(n => n >= offen - 0.05).map(n => `<option value="${n}">f/${de(n)}</option>`).join('');
  if (!BLENDEN.some(n => Math.abs(n - offen) < 0.05)) $('bBlende').insertAdjacentHTML('afterbegin', `<option value="${offen}">f/${de(offen)} (offen)</option>`);
  if (blendeGewaehlt && [...$('bBlende').options].some(x => x.value === alt)) $('bBlende').value = alt;
  else if (OBJ[o].stern) $('bBlende').value = OBJ[o].stern; else $('bBlende').selectedIndex = 0;
  const N = +$('bBlende').value;
  const zi = $('bZiel').value, dec = zi === '' ? 0 : ZIELE[+zi].dec;
  const fehler = +$('bAusr').value;
  $('bFtxt').textContent = f + ' mm';
  const kamMax = $('bLang').checked ? 900 : 30;
  const { npf, r500, tAusr, tMax, startFrei, max, start, iso, u2 } = rechne(f, N, dec, fehler, kamMax);
  $('bStart').textContent = zeitTxt(start);
  let grund = tMax >= 300 ? 'Mehr als 5 min pro Bild bringt kaum etwas (Flugzeuge, Wind, Tau).' : tAusr < NOMAD_K / f ? 'Grenze hier: Genauigkeit beim Einnorden.' : 'Grenze hier: Gleichlauf des Nomad.';
  if (startFrei > kamMax) grund = `Grenze hier: die Kamera (${kamMax} s). Der Nomad würde bis ${zeitTxt(abrunden(tMax))} schaffen, darum ISO etwas höher. Mit „Verlängerte Belichtungszeiten (M)“ geht mehr.`;
  $('bStartTxt').textContent = `bei f/${de(N)}, ISO ${iso}. ${grund} ${start < max ? 'Sind die Sterne im Probebild rund, Richtung „höchstens“ verlängern.' : ''}`;
  if (o === 0 && f >= 45) $('bStartTxt').textContent += ' Tipp: Das 50–250 ist bei 50 mm mit f/4,5 lichtstärker als das 16–50 (f/6,3).';
  if (o === 1 && f >= 70 && f <= 100) $('bStartTxt').textContent += ' Tipp: Das Viltrox 85 mm ist hier viel lichtstärker (f/2,8 oder f/2).';
  if (o === 3) $('bStartTxt').textContent += N < 2.75 ? ' Bei dieser Blende im Probebild die Ecken prüfen. Sterne dort nicht rund: f/2,8.' : N < 2.85 ? ' f/2,8 ist ein vorsichtiger Startwert. Sind die Sterne in den Ecken auch bei f/2 rund, nimm f/2: doppelt so viel Licht.' : '';
  $('bMax').textContent = zeitTxt(max);
  $('bNpf').textContent = zeitTxt(Math.max(0.5, Math.floor(npf * 10) / 10)).replace(/^0,/, '0,');
  $('b500').textContent = zeitTxt(Math.floor(r500 * 10) / 10);
  $('bIso').textContent = `${iso} (ohne Nomad: 3200–6400)`;
  $('bU2').textContent = `${zeitTxt(u2)}, ISO 3200`;
  const ges = +$('bGesamt').value * 60, anz = Math.ceil(ges / start);
  $('bAnzahl').textContent = `= ${anz} Bilder à ${zeitTxt(start)} (Intervall-Timer), dazu 15–20 Darks, 20–30 Flats und 20–30 Flat-Darks.`;
  const fl = flatEinstellung(N);
  $('bFlat').textContent = `Flats bei f/${de(N)}: Flat-Stufe ${fl.stufe}, 1/${fl.zeit} s, ISO 100 (Ablauf im Tab Flatpanel).`;
  if (flatMerken) { flatMerken = false; store.set('flatBlende', N); flatEmpfehlung(); }
  belErgebnis = { f, N, t: start, iso, anz, ziel: zi === '' ? '' : ZIELE[+zi].name };
}
$('bObj').onchange = () => { flatMerken = true; belichtungObjektiv(true); };
$('bF').oninput = () => { flatMerken = true; belichtung(); };
['bZiel', 'bAusr', 'bGesamt'].forEach(id => $(id).onchange = belichtung);
$('bLang').checked = store.get('bLang', true);
$('bLang').onchange = () => { store.set('bLang', $('bLang').checked); belichtung(); };
$('bBlende').onchange = () => { blendeGewaehlt = true; flatMerken = true; belichtung(); };
$('bLog').onclick = () => {
  if (!belErgebnis) return;
  logFormLeeren();
  const e = belErgebnis;
  $('gZiel').value = e.ziel; $('gF').value = e.f; $('gN').value = e.N; $('gT').value = e.t; $('gIso').value = e.iso; $('gAnz').value = e.anz;
  zeigeTab('log'); $('gMsg').textContent = 'Werte aus dem Belichtungsrechner übernommen. Anpassen und speichern.';
};

// =====================================================================
// 5) Checkliste
// =====================================================================
const CHECK = [
  ['Vor dem Losgehen', [
    'Kamera-Akkus, Nomad, Ausrichthilfe und Powerbank voll', 'Ersatzakku in die Hosentasche', 'Speicherkarte leer und eingelegt',
    'Heizband, Gegenlichtblende, Bahtinov-Maske', 'Stirnlampe auf Rotlicht', 'Polsucher, Inbusschlüssel, Kabel', 'Mückenschutz, feste Schuhe, warme Jacke']],
  ['Aufbau', [
    'Stativ auf festen Boden, ein Bein grob nach Süden', 'Nivellierbasis waagrecht (Anzeige LIBELLE „OK“)', 'Wiege drauf, Neigung grob auf den Breitengrad',
    'Ausrichthilfe in die Wiege, Anzeige PLATTE: Azimut und Höhe „OK“', 'Nomad drauf, einschalten, auf S (Südhalbkugel)',
    'Nur 200 mm: mit dem Polsucher feinjustieren (Tab Polsucher)', 'Kamera aufsetzen, Schrauben fest, Finger weg vom Stativ']],
  ['Kamera', [
    'Modus M, RAW, Bildstabilisator aus', 'Fokus manuell (MF), Weißabgleich ca. 4000 K', 'Selbstauslöser 2 s oder Intervall-Timer, Display dunkel',
    'Fokus an hellem Stern (Tab Fokus, Lupe / Bahtinov), Ring mit Klebeband sichern', 'Heizband an', 'Probebild: in die Ecken zoomen, Sterne rund?']],
  ['Am Ende', [
    'Darks: Deckel drauf, gleiche Zeit und ISO, 15–20 Bilder', 'Flats mit dem Flatpanel (Tab Flatpanel): ISO 100, Fokus und Blende nicht verstellen, Hälfte mit Panel um 180° gedreht', 'Flat-Darks: Deckel drauf, gleiche Zeit und ISO wie die Flats, 20–30 Bilder', 'Logbuch-Eintrag gemacht',
    'Nomad und Ausrichthilfe aus', 'Objektivdeckel erst drauf, wenn das Objektiv trocken ist']]
];
function checkliste() {
  const st = store.get('check', {});
  let n = 0, fertig = 0;
  const box = $('lListe'); box.innerHTML = '';
  CHECK.forEach(([gruppe, punkte], gi) => {
    const g = document.createElement('div'); g.className = 'gruppe'; g.textContent = gruppe; box.appendChild(g);
    punkte.forEach((txt, pi) => {
      const id = gi + '.' + pi, an = !!st[id]; n++; if (an) fertig++;
      const l = document.createElement('label'); l.className = 'check' + (an ? ' done' : '');
      l.innerHTML = `<input type="checkbox" ${an ? 'checked' : ''}><span></span>`;
      l.querySelector('span').textContent = txt;
      l.querySelector('input').onchange = e => { const s = store.get('check', {}); s[id] = e.target.checked; store.set('check', s); checkliste(); };
      box.appendChild(l);
    });
  });
  $('lStand').textContent = `${fertig} von ${n}`;
  $('lBar').style.width = (100 * fertig / n) + '%';
}
let resetBereit = false;
$('lReset').onclick = () => {
  if (!resetBereit) { resetBereit = true; $('lReset').textContent = 'Wirklich alle Haken entfernen? Nochmal tippen'; setTimeout(() => { resetBereit = false; $('lReset').textContent = 'Neue Nacht: alle Haken entfernen'; }, 4000); return; }
  resetBereit = false; store.set('check', {}); $('lReset').textContent = 'Neue Nacht: alle Haken entfernen'; checkliste();
};

// =====================================================================
// 6) Logbuch
// =====================================================================
let bearbeite = null;
const esc = s => String(s == null ? '' : s).replace(/[&<>"]/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));
function logLaden() { return store.get('log', []); }
function logFormLeeren() {
  bearbeite = null; $('gTitel').textContent = 'Neuer Eintrag'; $('gMsg').textContent = '';
  const l = standort();
  $('gDatum').value = heuteNacht(l); $('gOrt').value = l.gps ? `${l.lat.toFixed(3)}, ${l.lon.toFixed(3)}` : l.name.replace(' (noch kein GPS)', '');
  ['gZiel', 'gF', 'gN', 'gT', 'gIso', 'gAnz', 'gNotiz'].forEach(id => $(id).value = '');
  $('gTemp').value = isNaN(geraetTemp) ? '' : geraetTemp.toFixed(1);
  $('gDarks').checked = false; $('gFlats').checked = false;
}
$('gNeu').onclick = logFormLeeren;
$('gSpeichern').onclick = () => {
  const e = {
    id: bearbeite || Date.now(), datum: $('gDatum').value, ort: $('gOrt').value.trim(), ziel: $('gZiel').value.trim(),
    f: $('gF').value, n: $('gN').value, t: $('gT').value, iso: $('gIso').value, anz: $('gAnz').value,
    darks: $('gDarks').checked, flats: $('gFlats').checked, notiz: $('gNotiz').value.trim(),
    temp: $('gTemp').value || (isNaN(geraetTemp) ? '' : geraetTemp.toFixed(1))
  };
  if (!e.ziel && !e.notiz) { $('gMsg').textContent = 'Bitte mindestens ein Ziel oder eine Notiz eintragen.'; return; }
  const log = logLaden().filter(x => x.id !== e.id); log.push(e);
  log.sort((a, b) => (b.datum || '').localeCompare(a.datum || '') || b.id - a.id);
  if (!store.set('log', log)) { $('gMsg').textContent = 'Speichern ging nicht (Speicher voll oder gesperrt).'; return; }
  logFormLeeren(); $('gMsg').textContent = 'Gespeichert.'; logListe();
};
function logListe() {
  const log = logLaden(), box = $('gListe');
  if (!log.length) { box.innerHTML = '<div class="small">Noch keine Einträge.</div>'; return; }
  box.innerHTML = '';
  let tag = null;
  for (const e of log) {
    if (e.datum !== tag) { tag = e.datum; const h = document.createElement('div'); h.className = 'gruppe'; h.textContent = 'Nacht vom ' + (tag || '').split('-').reverse().join('.'); box.appendChild(h); }
    const d = document.createElement('div'); d.className = 'eintrag';
    const werte = [e.f && e.f + ' mm', e.n && 'f/' + String(e.n).replace('.', ','), e.t && e.t + ' s', e.iso && 'ISO ' + e.iso, e.anz && e.anz + ' Bilder', e.temp && String(e.temp).replace('.', ',') + ' °C', e.darks && 'Darks', e.flats && 'Flats'].filter(Boolean).join(' · ');
    d.innerHTML = `<div class="zn">${esc(e.ziel || '(ohne Ziel)')} <span class="small">${esc(e.ort)}</span></div>
      <div class="small">${esc(werte)}</div>${e.notiz ? `<div class="small">${esc(e.notiz)}</div>` : ''}
      <div class="row"><button data-a="edit">Bearbeiten</button><button data-a="copy">Kopie</button><button data-a="del">Löschen</button></div>`;
    d.querySelector('[data-a=edit]').onclick = () => logFuellen(e, true);
    d.querySelector('[data-a=copy]').onclick = () => logFuellen(e, false);
    const del = d.querySelector('[data-a=del]');
    del.onclick = () => {
      if (del.dataset.sicher) { store.set('log', logLaden().filter(x => x.id !== e.id)); logListe(); return; }
      del.dataset.sicher = '1'; del.textContent = 'Sicher?'; setTimeout(() => { delete del.dataset.sicher; del.textContent = 'Löschen'; }, 4000);
    };
    box.appendChild(d);
  }
}
function logFuellen(e, edit) {
  bearbeite = edit ? e.id : null;
  $('gTitel').textContent = edit ? 'Eintrag bearbeiten' : 'Neuer Eintrag (Kopie)';
  $('gDatum').value = edit ? e.datum : heuteNacht(standort()); $('gOrt').value = e.ort; $('gZiel').value = e.ziel;
  $('gF').value = e.f; $('gN').value = e.n; $('gT').value = e.t; $('gIso').value = e.iso; $('gAnz').value = e.anz;
  $('gDarks').checked = !!e.darks; $('gFlats').checked = !!e.flats; $('gNotiz').value = edit ? e.notiz : '';
  $('gTemp').value = edit ? (e.temp || '') : (isNaN(geraetTemp) ? '' : geraetTemp.toFixed(1));
  $('gMsg').textContent = ''; window.scrollTo({ top: 0, behavior: 'smooth' });
}
async function teileDatei(name, typ, inhalt) {
  const blob = new Blob([inhalt], { type: typ });
  try {
    const file = new File([blob], name, { type: typ });
    if (navigator.canShare && navigator.canShare({ files: [file] })) { await navigator.share({ files: [file], title: name }); return; }
  } catch (e) { if (e.name === 'AbortError') return; }
  const a = document.createElement('a'); a.href = URL.createObjectURL(blob); a.download = name;
  document.body.appendChild(a); a.click(); a.remove(); setTimeout(() => URL.revokeObjectURL(a.href), 5000);
}
$('gCsv').onclick = () => {
  const log = logLaden(); if (!log.length) { $('gMsg').textContent = 'Noch keine Einträge.'; return; }
  const q = v => '"' + String(v == null ? '' : v).replace(/"/g, '""') + '"';
  const kopf = ['Nacht', 'Ort', 'Ziel', 'Brennweite mm', 'Blende', 'Belichtung s', 'ISO', 'Bilder', 'Temperatur °C', 'Darks', 'Flats', 'Notiz'];
  const zeilen = log.map(e => [e.datum, e.ort, e.ziel, e.f, String(e.n).replace('.', ','), String(e.t).replace('.', ','), e.iso, e.anz, String(e.temp || '').replace('.', ','), e.darks ? 'ja' : '', e.flats ? 'ja' : '', e.notiz].map(q).join(';'));
  teileDatei('Logbuch-Astro.csv', 'text/csv', '﻿' + [kopf.map(q).join(';')].concat(zeilen).join('\r\n'));
};
$('gJson').onclick = () => teileDatei(`Logbuch-Sicherung-${new Date().toISOString().slice(0, 10)}.json`, 'application/json',
  JSON.stringify({ app: 'ausrichthilfe', version: 1, log: logLaden(), check: store.get('check', {}), meineFarben: store.get('meineFarben', []) }, null, 1));
$('gImport').onclick = () => $('gDatei').click();
$('gDatei').onchange = async ev => {
  const f = ev.target.files[0]; if (!f) return;
  try {
    const j = JSON.parse(await f.text());
    if (!Array.isArray(j.log)) throw new Error('keine Logbuch-Sicherung');
    const ids = new Set(logLaden().map(x => x.id));
    const neu = logLaden().concat(j.log.filter(x => x && x.id && !ids.has(x.id)));
    neu.sort((a, b) => (b.datum || '').localeCompare(a.datum || '') || b.id - a.id);
    store.set('log', neu); logListe();
    if (Array.isArray(j.meineFarben)) { const mf = store.get('meineFarben', []); j.meineFarben.forEach(c => { if (/^[0-9a-f]{6}$/.test(c) && !mf.includes(c)) mf.push(c); }); store.set('meineFarben', mf); fMeineZeigen(); }
    $('gMsg').textContent = `${neu.length - ids.size} Einträge dazugeladen.`;
  } catch (e) { $('gMsg').textContent = 'Datei nicht lesbar: ' + e.message; }
  ev.target.value = '';
};

// =====================================================================
// 7) Flatpanel per Bluetooth
// =====================================================================
const F_SVC = '7a1c0101-8f3b-4c55-9e1a-6d2b5a7c0001';
const F_CMD = '7a1c0102-8f3b-4c55-9e1a-6d2b5a7c0001';
const F_STA = '7a1c0103-8f3b-4c55-9e1a-6d2b5a7c0001';
const F_FARBEN = ['ffb478', 'ff0000', 'ff5000', 'ffff00', '00ff00', '00ffff', '0000ff', 'a000ff', 'ff00ff'];
const F_FX = ['Regenbogen', 'Blinken weiß', 'Blinken bunt', 'Atmen', 'Stroboskop'];
let fCmd = null, fState = null;
async function fSend(txt) {
  if (!fCmd) { $('fStatus').textContent = 'Erst verbinden.'; return; }
  try { await fCmd.writeValue(new TextEncoder().encode(txt)); } catch (e) { $('fStatus').textContent = 'Senden fehlgeschlagen: ' + e.message; }
}
function fZeige(s) {
  fState = s;
  document.querySelectorAll('[data-mode]').forEach(b => b.classList.toggle('on', s.on && +b.dataset.mode === s.mode));
  document.querySelector('[data-mode="3"]').style.display = (fCmd && s.work === undefined) ? 'none' : '';   // alte Firmware kennt kein Arbeitslicht
  for (let i = 0; i < 4; i++) $('fM' + i).style.display = (!fCmd || s.mode === i) ? '' : 'none';
  $('fEmpf').style.display = (!fCmd || s.mode < 2) ? '' : 'none';   // auch bei Rot zeigen, damit startet das Panel
  $('fRed').value = s.red; $('fFlat').value = s.flat; $('fBri').value = s.bri; $('fSpd').value = s.spd; fBlinkZeige(); if (s.work !== undefined) $('fWork').value = s.work;
  document.querySelectorAll('#fFx button').forEach((b, i) => b.classList.toggle('on', s.prog === F_FARBEN.length + i));
  $('fPwr').textContent = s.on ? 'Ausschalten' : 'Einschalten';
  $('pFlat').hidden = false; $('pFlat').textContent = 'Flatpanel ' + (s.on ? ['Rot', 'Flat', 'Licht', 'Arbeitslicht'][s.mode] : 'aus');
}
F_FARBEN.forEach((c, i) => { const b = document.createElement('button'); b.className = 'sw'; b.style.background = '#' + c; b.setAttribute('aria-label', 'Farbe ' + (i + 1)); b.onclick = () => fSend('prog=' + i); $('fFarben').appendChild(b); });
F_FX.forEach((f, i) => { const b = document.createElement('button'); b.textContent = f; b.onclick = () => fSend('prog=' + (F_FARBEN.length + i)); $('fFx').appendChild(b); });
document.querySelectorAll('[data-mode]').forEach(b => b.onclick = () => fSend('mode=' + b.dataset.mode));
// Empfohlene Flat-Einstellung, Blende kommt aus dem Belichtungsrechner (gemerkt) oder von Hand
function flatEmpfehlung() {
  const N = store.get('flatBlende', 2.8), liste = [...new Set([...BLENDEN, N])].sort((a, b) => a - b), e = flatEinstellung(N);
  $('fN').innerHTML = liste.map(n => `<option value="${n}">f/${de(n)}</option>`).join(''); $('fN').value = N;
  $('fEmpfTxt').textContent = `Stufe ${e.stufe} · 1/${e.zeit} s · ISO 100`;
  $('fEmpfHell').hidden = N > 2.3;
  $('fEmpfAn').textContent = `Flat mit Stufe ${e.stufe} einschalten`;
  $('fTab').innerHTML = '<tr><th>Blende</th><th class="num">Stufe</th><th class="num">Zeit</th></tr>' + liste.map(n => {
    const x = flatEinstellung(n);
    return `<tr class="${n === N ? 'gut' : ''}"><td>f/${de(n)}</td><td class="num">${x.stufe}</td><td class="num">1/${x.zeit} s</td></tr>`;
  }).join('');
}
$('fN').onchange = () => { store.set('flatBlende', +$('fN').value); flatEmpfehlung(); };
$('fEmpfAn').onclick = () => fSend('flat=' + flatEinstellung(store.get('flatBlende', 2.8)).stufe + '&mode=1');
flatEmpfehlung();
$('fPwr').onclick = () => fSend('pwr=1');
$('fCol').oninput = e => fSend('col=' + e.target.value.slice(1));
// Eigene Farben im Handy speichern (bleiben auch nach Neustart der App)
let fLoeschen = false;
function fMeineZeigen() {
  const liste = store.get('meineFarben', []), box = $('fMeine'); box.innerHTML = '';
  liste.forEach(c => {
    const b = document.createElement('button'); b.className = 'sw'; b.style.background = '#' + c;
    if (fLoeschen) b.style.outline = '3px dashed #ff4a3d';
    b.setAttribute('aria-label', 'Meine Farbe #' + c);
    b.onclick = () => {
      if (fLoeschen) { store.set('meineFarben', store.get('meineFarben', []).filter(x => x !== c)); fMeineZeigen(); fPulsFarbenZeigen(); return; }
      $('fCol').value = '#' + c; fSend('col=' + c);
    };
    box.appendChild(b);
  });
  $('fColDel').classList.toggle('on', fLoeschen);
  $('fColDel').textContent = fLoeschen ? 'Fertig mit Löschen' : 'Farben löschen';
  $('fColDel').style.display = liste.length || fLoeschen ? '' : 'none';
  $('fMeineInfo').textContent = fLoeschen ? 'Tippe auf eine Farbe, um sie zu löschen.'
    : liste.length ? 'Tippen = Farbe einschalten.' : 'Noch keine Farben gespeichert. Farbe oben einstellen und auf „Farbe speichern“ tippen.';
}
$('fColSave').onclick = () => {
  const c = $('fCol').value.slice(1).toLowerCase(), liste = store.get('meineFarben', []);
  if (!liste.includes(c)) { liste.push(c); store.set('meineFarben', liste); }
  fLoeschen = false; fMeineZeigen(); fPulsFarbenZeigen();
};
$('fColDel').onclick = () => { fLoeschen = !fLoeschen; fMeineZeigen(); };
fMeineZeigen();
[['fRed', 'red'], ['fFlat', 'flat'], ['fBri', 'bri'], ['fSpd', 'spd'], ['fWork', 'work']].forEach(([id, k]) => $(id).onchange = e => fSend(k + '=' + e.target.value));
// Blinkzeiten: An und Aus getrennt als Zahl, wahlweise in ms oder s.
// Neue Firmware meldet ton/toff (ms, 10 bis 60000). Alte Firmware kennt nur blk (An = Aus, 50 bis 1000 ms, wird vom Tempo mit verändert).
function fNeueBlinkFw() { return !fState || fState.ton !== undefined; }
function fZeitTxt(ms) {
  if (fEinheit === 's') return de(ms / 1000, ms % 1000 === 0 ? 0 : ms % 100 === 0 ? 1 : ms % 10 === 0 ? 2 : 3) + ' s';
  return Math.round(ms) + ' ms';
}
function fEingabe(ms) { return fEinheit === 's' ? String(+(ms / 1000).toFixed(3)).replace('.', ',') : String(Math.round(ms)); }
function fBlinkZeiten() {
  if (!fState) return null;
  if (fState.ton !== undefined) return { an: fState.ton, aus: fState.toff };
  const ms = fState.blk * 100 / (fState.spd || 100);     // alte Firmware: Tempo staucht auch das Blinken
  return { an: ms, aus: ms };
}
function fBlinkZeige() {
  const neu = fNeueBlinkFw(), z = fBlinkZeiten();
  document.querySelectorAll('.fEin').forEach(e => e.textContent = fEinheit);
  $('fEinMs').classList.toggle('on', fEinheit === 'ms'); $('fEinS').classList.toggle('on', fEinheit === 's');
  $('fToffBox').style.display = neu ? '' : 'none';
  document.querySelector('label[for="fTon"]').firstChild.textContent = neu ? 'An (' : 'An = Aus (';
  if (!z) { $('fBlkInfo').textContent = ''; $('fBlkHinweis').textContent = 'Nach dem Verbinden steht hier, wie lange das Panel an und aus ist.'; return; }
  if (document.activeElement !== $('fTon')) $('fTon').value = fEingabe(neu ? z.an : fState.blk);
  if (document.activeElement !== $('fToff')) $('fToff').value = fEingabe(z.aus);
  const takt = z.an + z.aus;
  $('fBlkInfo').textContent = `${fZeitTxt(z.an)} an · ${fZeitTxt(z.aus)} aus`;
  $('fBlkHinweis').textContent = (takt > 0 ? `Ein Blinker dauert ${fZeitTxt(takt)} (${de(1000 / takt, 1000 / takt >= 10 ? 0 : 1)} pro Sekunde). ` : '')
    + (neu ? 'Erlaubt sind 10 ms bis 60 s.' : 'Diese Firmware kann nur An = Aus (50 bis 1000 ms, das Tempo verändert es mit). Für getrennte Zeiten die neue Flatpanel-Firmware aufspielen.');
}
function fBlinkSenden(id) {
  const roh = $(id).value.replace(',', '.'); if (roh === '' || isNaN(+roh)) { fBlinkZeige(); return; }
  let ms = Math.round(+roh * (fEinheit === 's' ? 1000 : 1));
  if (fNeueBlinkFw()) { ms = Math.min(60000, Math.max(10, ms)); fSend((id === 'fTon' ? 'ton=' : 'toff=') + ms); }
  else fSend('blk=' + Math.min(1000, Math.max(50, ms)));
  $(id).value = fEingabe(ms); $(id).blur();
}
let fEinheit = store.get('blinkEinheit', 'ms');
$('fTon').onchange = () => fBlinkSenden('fTon');
$('fToff').onchange = () => fBlinkSenden('fToff');
[['fEinMs', 'ms'], ['fEinS', 's']].forEach(([id, e]) => $(id).onclick = () => { fEinheit = e; store.set('blinkEinheit', e); $('fTon').blur(); $('fToff').blur(); fBlinkZeige(); });
fBlinkZeige();
let fDev = null;
async function fVerbinde(dev) {
  const srv = await dev.gatt.connect();
  const svc = await srv.getPrimaryService(F_SVC);
  const cmd = await svc.getCharacteristic(F_CMD);
  const sta = await svc.getCharacteristic(F_STA);
  sta.addEventListener('characteristicvaluechanged', ev => { try { fZeige(JSON.parse(new TextDecoder().decode(ev.target.value))); } catch (e) {} });
  fCmd = cmd;
  await sta.startNotifications();
  try { fZeige(JSON.parse(new TextDecoder().decode(await sta.readValue()))); } catch (e) {}
  $('fStatus').textContent = 'verbunden mit ' + (dev.name || 'Flatpanel');
  await updFp.verbunden(dev, svc);
}
$('fConn').onclick = async () => {
  if (!navigator.bluetooth) { $('fStatus').textContent = 'Dieser Browser kann kein Bluetooth. Bitte Chrome auf Android nehmen.'; return; }
  try {
    const dev = await navigator.bluetooth.requestDevice({ filters: [{ services: [F_SVC] }] });
    if (dev !== fDev) dev.addEventListener('gattserverdisconnected', () => { fCmd = null; $('fStatus').textContent = 'getrennt'; $('pFlat').hidden = true; updFp.getrennt(); });
    fDev = dev;
    $('fStatus').textContent = 'verbinde ...';
    await fVerbinde(dev);
  } catch (e) { $('fStatus').textContent = 'Fehler: ' + e.message; }
};

// Einmal kurz aufleuchten: Panel aus, Vorlauf, in der gewählten Farbe an, nach der Leuchtdauer wieder aus.
// Die Zeit misst die App, darum geht es auch mit der vorhandenen Firmware.
// "mode" schaltet immer ein und "pwr" schaltet um, zusammen in einem Befehl ist das Panel danach sicher aus.
const F_AUS = 'mode=2&pwr=1';
const F_PULS_STD = { zeit: 1, vor: 5, bri: 3, farbe: F_FARBEN[0] };
let fPulsLauf = null;
const fWarte = ms => new Promise(r => setTimeout(r, Math.max(0, ms)));
const fSchreib = txt => { if (!fCmd) throw new Error('nicht verbunden'); return fCmd.writeValue(new TextEncoder().encode(txt)); };
// Ausschalten darf nicht verloren gehen: 15 s lang wiederholen, bei Abriss neu verbinden
async function fSicherAus() {
  const ende = performance.now() + 15000;
  while (performance.now() < ende) {
    try { await fSchreib(F_AUS); return true; } catch (e) {}
    await fWarte(100);
    if (!fCmd && fDev) { try { await Promise.race([fVerbinde(fDev), fWarte(5000)]); } catch (e) {} }
  }
  return false;
}
const F_NAMEN = ['Warmweiß', 'Rot', 'Orange', 'Gelb', 'Grün', 'Cyan', 'Blau', 'Violett', 'Magenta'];
let fPulsFarbe = F_FARBEN[0];
function fPulsFarbenZeigen() {
  const eigene = store.get('meineFarben', []).filter(c => !F_FARBEN.includes(c)), box = $('fPulsFarben');
  if (!F_FARBEN.includes(fPulsFarbe) && !eigene.includes(fPulsFarbe)) fPulsFarbe = F_FARBEN[0];   // eigene Farbe wurde gelöscht
  const name = c => F_NAMEN[F_FARBEN.indexOf(c)] || 'eigene Farbe';
  box.innerHTML = '';
  [...F_FARBEN, ...eigene].forEach(c => {
    const b = document.createElement('button'), an = c === fPulsFarbe;
    b.className = 'sw' + (an ? ' an' : ''); b.style.background = '#' + c;
    b.setAttribute('aria-label', name(c)); b.setAttribute('aria-pressed', an);
    b.onclick = () => { fPulsFarbe = c; fPulsSpeichern(); };
    box.appendChild(b);
  });
  $('fPulsFarbeName').textContent = name(fPulsFarbe);
}
function fPulsSpeichern() { const w = fPulsWerte(); store.set('flatPuls', w); fPulsZeige(w); }
function fPulsWerte() {
  const zahl = (id, std, min, max) => { const roh = $(id).value.trim().replace(',', '.'), x = +roh; return roh === '' || !isFinite(x) ? std : Math.min(max, Math.max(min, x)); };
  return { zeit: zahl('fPulsZeit', F_PULS_STD.zeit, 0.1, 60), vor: zahl('fPulsVor', F_PULS_STD.vor, 0, 120), bri: +$('fPulsBri').value, farbe: fPulsFarbe };
}
function fPulsZeige(w) {
  const txt = x => String(x).replace('.', ',');
  $('fPulsZeit').value = txt(w.zeit); $('fPulsVor').value = txt(w.vor); $('fPulsBri').value = w.bri;
  fPulsFarbe = w.farbe; fPulsFarbenZeigen();
  $('fPulsStart').textContent = `${txt(w.zeit)} s leuchten` + (w.vor ? ` (in ${txt(w.vor)} s)` : '');
}
fPulsZeige({ ...F_PULS_STD, ...store.get('flatPuls', {}) });
['fPulsZeit', 'fPulsVor', 'fPulsBri'].forEach(id => $(id).onchange = fPulsSpeichern);
$('fPulsStart').onclick = async () => {
  if (fPulsLauf) return;
  if (!fCmd) { $('fPulsMsg').textContent = 'Erst oben mit dem Flatpanel verbinden.'; return; }
  const w = fPulsWerte(), lauf = fPulsLauf = { stop: false };
  let sperre = null, msg = '', gesendet = false;
  $('fPulsMsg').textContent = ''; $('fPulsZahl').textContent = ''; $('fPulsDunkel').hidden = false;
  try { sperre = await navigator.wakeLock.request('screen'); } catch (e) {}
  try {
    const start = performance.now() + w.vor * 1000;
    if (w.vor) await fSchreib(F_AUS);
    for (let rest; !lauf.stop && (rest = start - performance.now()) > 0;) {
      $('fPulsZahl').textContent = Math.ceil(rest / 1000);
      await fWarte(Math.min(rest, 100));
    }
    if (!lauf.stop) {
      $('fPulsZahl').textContent = '';
      gesendet = true;
      const i = F_FARBEN.indexOf(w.farbe);
      await fSchreib((i >= 0 ? 'prog=' + i : 'col=' + w.farbe) + '&bri=' + w.bri);
      const ende = performance.now() + w.zeit * 1000;
      for (let rest; !lauf.stop && (rest = ende - performance.now()) > 0;) await fWarte(Math.min(rest, 100));
    }
    msg = lauf.stop ? 'Abgebrochen, das Panel ist aus.' : 'Fertig, das Panel ist wieder aus.';
  } catch (e) { msg = 'Hat nicht geklappt: ' + e.message + '. Bitte noch einmal versuchen.'; }
  if (gesendet && !await fSicherAus()) msg = 'Keine Verbindung: Das Panel leuchtet vielleicht noch. Taster am Panel 3 s halten oder Strom abziehen.';
  $('fPulsDunkel').hidden = true; $('fPulsMsg').textContent = msg; fPulsLauf = null;
  if (sperre) sperre.release().catch(() => {});
};
// Abbrechen nur mit langem Druck, damit eine Berührung in der Tasche nichts auslöst
let fHalteUhr = 0;
$('fPulsDunkel').addEventListener('pointerdown', () => { clearTimeout(fHalteUhr); fHalteUhr = setTimeout(() => { if (fPulsLauf) fPulsLauf.stop = true; }, 1000); });
['pointerup', 'pointercancel', 'pointerleave'].forEach(t => $('fPulsDunkel').addEventListener(t, () => clearTimeout(fHalteUhr)));
$('fPulsDunkel').addEventListener('contextmenu', e => e.preventDefault());

// =====================================================================
// 8) Firmware-Update per Bluetooth (Ablauf: siehe firmware/src/ble_update.h, Dateien: Ordner update/)
// =====================================================================
let fwListe = null;
const fwWarte = ms => new Promise(r => setTimeout(r, ms));
const fwFrist = (p, ms, txt) => { let u; return Promise.race([p, new Promise((_, n) => { u = setTimeout(() => n(new Error(txt)), ms); })]).finally(() => clearTimeout(u)); };
const fwText = v => new TextDecoder().decode(v);

class FwUpdate {
  // c: schluessel in firmware.json, id im Geraet, tab, steuer/daten = Charakteristiken, box = Element, verbinde(dev)
  constructor(c) { this.c = c; this.dev = null; this.st = null; this.da = null; this.version = null; this.alt = false; this.laeuft = false; this.msg = ''; this.proz = 0; }
  get neu() { return fwListe && fwListe[this.c.schluessel]; }
  // nach jedem Verbinden: Version lesen. Aeltere Firmware kennt die Charakteristik noch nicht.
  async verbunden(dev, svc) {
    this.dev = dev; this.alt = false;
    try {
      const st = await svc.getCharacteristic(this.c.steuer), da = await svc.getCharacteristic(this.c.daten);
      const v = parseInt(fwText(await st.readValue()).split(';')[1], 10);
      this.st = st; this.da = da; this.version = v; store.set('fw.' + this.c.schluessel, v);
    } catch (e) {
      this.st = this.da = this.version = null; this.alt = e.name === 'NotFoundError';
    }
    if (!this.laeuft) this.msg = '';
    this.zeige(); fwPille();
    fwLaden();
  }
  getrennt() { this.st = this.da = null; if (this.ab) this.ab(new Error('Verbindung getrennt')); this.zeige(); }
  zeige() {
    const b = $(this.c.box), n = this.neu, name = this.c.name;
    if (this.laeuft) {
      if (!b.querySelector('.akkubar')) b.innerHTML = `<h2>Firmware-Update</h2><div class="akku"><div class="akkubar"><div></div></div><span class="hi"></span></div><p class="small"></p>`;
      b.hidden = false;
      b.querySelector('.akkubar > div').style.width = this.proz + '%'; b.querySelector('.akku span').textContent = Math.floor(this.proz) + ' %';
      b.querySelector('p').textContent = this.msg; return;
    }
    const msg = this.msg ? `<p class="hi">${esc(this.msg)}</p>` : '';
    b.innerHTML = ''; b.hidden = true;
    if (this.alt && n) {
      b.innerHTML = `<h2>Update per Knopfdruck einrichten</h2><p class="small">Dafür braucht ${esc(name)} einmal von Hand Firmware ${n.version}. Danach reicht hier ein Knopf.</p>
        <details><summary>So geht es</summary><ol class="small"><li><a href="update/${esc(n.datei)}" download>${esc(n.datei)}</a> herunterladen.</li>${this.c.schritte.map(x => `<li>${x}</li>`).join('')}</ol>
        <p class="small">Schon aufgespielt? Dann Bluetooth am Handy einmal aus- und wieder einschalten und neu verbinden.</p></details>`;
      b.hidden = false;
    } else if (this.st && n && this.version < n.version) {
      b.innerHTML = `<h2>Neue Firmware verfügbar</h2><p>Version ${n.version} (installiert: ${this.version})</p><p class="small">${esc(n.neu)}</p>${msg}<button data-u>Update</button>
        <p class="small">Dauert ein paar Minuten. Handy daneben legen, App offen lassen.</p>`;
      b.hidden = false;
    } else if (this.st) {
      b.innerHTML = `${msg}<details><summary class="small">Firmware ${this.version}${n ? ' · aktuell' : ''}</summary>${n && this.version === n.version ? '<button data-u>Dieselbe Version noch einmal aufspielen</button>' : ''}</details>`;
      b.hidden = false;
    } else if (msg) { b.innerHTML = `<h2>Firmware-Update</h2>${msg}`; b.hidden = false; }
    const k = b.querySelector('[data-u]'); if (k) k.onclick = () => this.start();
  }
  melde(txt, proz) { this.msg = txt; if (proz !== undefined) this.proz = proz; this.zeige(); }

  async start() {
    if (this.laeuft || !this.st) return;
    const n = this.neu, dev = this.dev; let sperre = null;
    this.laeuft = true; this.melde('Lade Firmware …', 0);
    try { sperre = await navigator.wakeLock.request('screen'); } catch (e) {}
    const wach = async () => { if (document.visibilityState === 'visible') try { sperre = await navigator.wakeLock.request('screen'); } catch (e) {} };
    document.addEventListener('visibilitychange', wach);
    let ende;
    try {
      const datei = await this.holen(n);
      this.melde('Starte die Übertragung …', 0);
      await this.uebertragen(datei, n);
      this.melde('Übertragen und geprüft. Das Gerät startet neu …', 100);
      ende = await this.neuVerbinden(dev, n);
    } catch (e) { ende = `Update nicht fertig: ${e.message.replace(/[.?]*$/, m => m || '.')} Die bisherige Version ist weiter drauf. Bitte noch einmal versuchen.`; }
    document.removeEventListener('visibilitychange', wach);
    if (sperre) sperre.release().catch(() => {});
    this.laeuft = false; this.melde(ende); fwPille();
  }
  async holen(n) {
    let r;
    try { r = await fetch(`update/${n.datei}?v=${n.version}`); } catch (e) { throw new Error('Firmware nicht geladen, kein Internet'); }
    if (!r.ok) throw new Error('Firmware nicht geladen (' + r.status + ')');
    const d = new Uint8Array(await r.arrayBuffer());
    const h = [...new Uint8Array(await crypto.subtle.digest('SHA-256', d))].map(x => x.toString(16).padStart(2, '0')).join('');
    if (d.length !== n.groesse || h !== n.sha256) throw new Error('Die geladene Datei ist unvollständig oder veraltet');
    return d;
  }
  async uebertragen(d, n) {
    const st = this.st, da = this.da;
    let paket = 0, fenster = 0, gesendet = 0, ok = 0, fertig = false, fehler = null, wecker = null;
    const wecke = () => { if (wecker) { const w = wecker; wecker = null; w(); } };
    this.ab = e => { fehler = fehler || e; wecke(); };
    const horch = ev => {
      const [art, a, b] = fwText(ev.target.value).split(',');
      if (art === 'S') { paket = +a; fenster = +b; }
      else if (art === 'P') ok = Math.max(ok, +a);
      else if (art === 'R') { ok = Math.max(ok, +a); gesendet = +a; }
      else if (art === 'F') fertig = true;
      else if (art === 'X') fehler = new Error(fwText(ev.target.value).slice(2));
      wecke();
    };
    // Es darf immer nur ein Bluetooth-Befehl unterwegs sein. Ist gerade ein anderer dran, kurz warten.
    const schreib = async f => { for (let i = 0; ; i++) { try { return await f(); } catch (e) { if (fehler) throw fehler; if (!this.st || i > 50) throw e; await fwWarte(20); } } };
    const warte = async (ms, txt) => { if (!fehler && !fertig) await fwFrist(new Promise(r => { wecker = r; }), ms, txt); };
    st.addEventListener('characteristicvaluechanged', horch);
    try {
      await schreib(() => st.startNotifications());
      await schreib(() => st.writeValueWithResponse(new TextEncoder().encode(`B,${this.c.id},${d.length},${n.md5}`)));
      while (!paket) { if (fehler) throw fehler; await warte(12000, this.c.stumm); }
      const t0 = performance.now(); let gezeigt = 0;
      while (!fertig) {
        if (fehler) throw fehler;
        const len = Math.min(paket, d.length - gesendet);
        if (len > 0 && gesendet + len - ok <= fenster) {
          const p = new Uint8Array(4 + len), pos = gesendet;
          new DataView(p.buffer).setUint32(0, pos, true); p.set(d.subarray(pos, pos + len), 4);
          gesendet = pos + len;
          await schreib(() => da.writeValueWithoutResponse(p));
        } else await warte(25000, 'Das Gerät antwortet nicht mehr');
        const t = performance.now();
        if (t - gezeigt > 300) {
          gezeigt = t; const rest = ok > 50000 ? Math.ceil((d.length - ok) * (t - t0) / ok / 1000) : 0;
          this.melde(`Übertrage Version ${n.version} …` + (rest ? ` noch etwa ${rest >= 90 ? Math.round(rest / 60) + ' min' : rest + ' s'}` : ''), ok / d.length * 100);
        }
      }
    } catch (e) {
      if (!this.st && gesendet === d.length && ok > d.length - 8192) return;   // Neustart war schneller als die Meldung: Version nachsehen
      if (!fertig) { if (this.st) await st.writeValueWithResponse(new TextEncoder().encode('A')).catch(() => {}); throw e; }
    } finally { this.ab = null; st.removeEventListener('characteristicvaluechanged', horch); }
  }
  // Das Geraet startet neu: wieder verbinden und nachsehen, welche Version jetzt laeuft
  async neuVerbinden(dev, n) {
    const ende = performance.now() + 60000;
    await fwWarte(3000); try { dev.gatt.disconnect(); } catch (e) {}
    await fwWarte(3000);
    this.version = null;
    while (performance.now() < ende) {
      try { await fwFrist(this.c.verbinde(dev), 15000, 'keine Verbindung'); if (this.version) break; } catch (e) { try { dev.gatt.disconnect(); } catch (x) {} }
      await fwWarte(1500);
    }
    if (!this.version) return `Version ${n.version} ist übertragen. Bitte neu verbinden, dann steht hier die Version.`;
    return this.version === n.version ? `Update fertig, Version ${n.version} läuft.` : `Das Gerät ist zur Version ${this.version} zurückgekehrt. Bitte noch einmal versuchen.`;
  }
}
const FW_WLAN = (netz, adr) => [`Das Handy mit dem WLAN „${netz}“ verbinden (Passwort „sternenhimmel“). Die Meldung „kein Internet“ mit „verbunden bleiben“ bestätigen.`, `Im Browser <b>${adr}</b> öffnen, die Datei auswählen und auf „Hochladen“ tippen.`, 'Warten, bis das Gerät neu gestartet ist, dann hier neu verbinden.'];
const updAh = new FwUpdate({ schluessel: 'ausrichthilfe', id: 'AH', name: 'die Ausrichthilfe', tab: 'ausrichten', box: 'uAh', verbinde: d => ahVerbinde(d),
  steuer: '7a1c0004-8f3b-4c55-9e1a-6d2b5a7c0001', daten: '7a1c0005-8f3b-4c55-9e1a-6d2b5a7c0001',
  stumm: 'Die Ausrichthilfe antwortet nicht. Ist dort noch das Menü offen?',
  schritte: ['An der Ausrichthilfe: Taste lang drücken, im Menü „Handy verbinden“ öffnen.', ...FW_WLAN('Ausrichthilfe', 'http://192.168.4.1')] });
const updFp = new FwUpdate({ schluessel: 'flatpanel', id: 'FP', name: 'das Flatpanel', tab: 'flat', box: 'uFp', verbinde: d => fVerbinde(d),
  steuer: '7a1c0104-8f3b-4c55-9e1a-6d2b5a7c0001', daten: '7a1c0105-8f3b-4c55-9e1a-6d2b5a7c0001',
  stumm: 'Das Flatpanel antwortet nicht', schritte: FW_WLAN('Flatpanel', 'http://192.168.4.1/update') });
// Hinweis oben in der App, auch ohne Verbindung: zuletzt gesehene Version ist aelter als die neueste
function fwPille() {
  const u = [updAh, updFp].find(x => x.neu && store.get('fw.' + x.c.schluessel, Infinity) < x.neu.version);
  $('pUpd').hidden = !u; if (u) $('pUpd').onclick = () => zeigeTab(u.c.tab);
}
async function fwLaden() {
  try { const r = await fetch('update/firmware.json', { cache: 'no-cache' }); if (r.ok) fwListe = await r.json(); } catch (e) {}
  [updAh, updFp].forEach(x => { if (!x.laeuft) x.zeige(); }); fwPille();
}
fwLaden();

// =====================================================================
// Start
// =====================================================================
standortListe();
$('standort').onchange = () => { store.set('standort', $('standort').value); $('nDatum').value = ''; aktualisiere(); };
document.querySelectorAll('#nav button').forEach(b => b.onclick = () => zeigeTab(b.dataset.t));
checkliste(); logFormLeeren(); logListe(); updButtons();

function zielAuswahl() {
  const opts = ZIELE.map((z, i) => `<option value="${i}">${esc(z.name)}</option>`).join('');
  const n = $('nZiel').value, b = $('bZiel').value;
  $('nZiel').innerHTML = '<option value="">kein bestimmtes Ziel</option>' + opts;
  $('bZiel').innerHTML = '<option value="">Himmelsäquator (ungünstigster Fall)</option>' + opts;
  $('nZiel').value = n || (ZIELE.length ? '0' : ''); $('bZiel').value = b || (ZIELE.length ? '0' : '');
  fokusZielAuswahl();
  $('gZielListe').innerHTML = ZIELE.map(z => `<option value="${esc(z.name)}">`).join('');
}
fetch('ziele.json').then(r => r.json()).then(j => { ZIELE = j.ziele; zielAuswahl(); belichtungObjektiv(false); aktualisiere(); })
  .catch(e => { $('ziele').textContent = 'Zielliste nicht ladbar: ' + e; zielAuswahl(); belichtungObjektiv(false); aktualisiere(); });
zeigeTab(tab);
setInterval(() => { if (tab === 'ausrichten') zeigeZiele(); if (tab === 'polsucher') zeichnePolsucher(); if (tab === 'fokus') zeigeFokus(); }, 10000);

if ('serviceWorker' in navigator) navigator.serviceWorker.register('sw.js');
