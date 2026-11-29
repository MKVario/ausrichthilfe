// Himmelsrechnungen fuer die Ausrichthilfe-App (offline, ohne Bibliotheken)
// Genauigkeit: Sonne ~0,01°, Mond ~0,3° (reicht fuer Auf-/Untergang auf 1-2 min), Polsterne mit Praezession.
(function (root) {
  const R = Math.PI / 180;
  const sin = x => Math.sin(x * R), cos = x => Math.cos(x * R);
  const norm = x => ((x % 360) + 360) % 360;
  const jd = t => t / 86400000 + 2440587.5;

  function gmst(t) { return norm(280.46061837 + 360.98564736629 * (jd(t) - 2451545.0)); }
  function lst(t, lon) { return norm(gmst(t) + lon); }

  // RA/Dek (Grad) -> Hoehe/Azimut (Grad, Azimut ab Nord ueber Ost)
  function altAz(ra, dec, lat, lon, t) {
    const ha = lst(t, lon) - ra;
    const alt = Math.asin(sin(lat) * sin(dec) + cos(lat) * cos(dec) * cos(ha)) / R;
    const az = Math.atan2(-sin(ha) * cos(dec), cos(lat) * sin(dec) - sin(lat) * cos(dec) * cos(ha)) / R;
    return { alt, az: norm(az) };
  }

  function eclToEq(lam, bet, eps) {
    const ra = Math.atan2(sin(lam) * cos(eps) - Math.tan(bet * R) * sin(eps), cos(lam)) / R;
    const dec = Math.asin(sin(bet) * cos(eps) + cos(bet) * sin(eps) * sin(lam)) / R;
    return { ra: norm(ra), dec };
  }

  // Sonne (Astronomical Almanac, niedrige Genauigkeit)
  function sun(t) {
    const n = jd(t) - 2451545.0;
    const L = norm(280.460 + 0.9856474 * n), g = norm(357.528 + 0.9856003 * n);
    const lam = L + 1.915 * sin(g) + 0.020 * sin(2 * g);
    const eps = 23.439 - 0.0000004 * n;
    return Object.assign({ lam }, eclToEq(lam, 0, eps));
  }

  // Mond (Hauptterme nach Meeus), mit Horizontalparallaxe und Beleuchtung
  function moon(t) {
    const T = (jd(t) - 2451545.0) / 36525;
    const Lp = norm(218.3165 + 481267.8813 * T), D = norm(297.8502 + 445267.1115 * T);
    const M = norm(357.5291 + 35999.0503 * T), Mp = norm(134.9634 + 477198.8676 * T);
    const F = norm(93.2721 + 483202.0175 * T);
    const lam = Lp + 6.289 * sin(Mp) + 1.274 * sin(2 * D - Mp) + 0.658 * sin(2 * D) + 0.214 * sin(2 * Mp)
      - 0.186 * sin(M) - 0.114 * sin(2 * F) + 0.059 * sin(2 * D - 2 * Mp) + 0.057 * sin(2 * D - M - Mp)
      + 0.053 * sin(2 * D + Mp) + 0.046 * sin(2 * D - M) - 0.041 * sin(M - Mp) - 0.035 * sin(D) - 0.030 * sin(M + Mp);
    const bet = 5.128 * sin(F) + 0.281 * sin(Mp + F) + 0.278 * sin(Mp - F) + 0.173 * sin(2 * D - F)
      + 0.055 * sin(2 * D - Mp + F) + 0.046 * sin(2 * D - Mp - F) + 0.033 * sin(2 * D + F) + 0.017 * sin(2 * Mp + F);
    const dist = 385001 - 20905 * cos(Mp) - 3699 * cos(2 * D - Mp) - 2956 * cos(2 * D) - 570 * cos(2 * Mp)
      + 246 * cos(2 * Mp - 2 * D) - 205 * cos(M - 2 * D) - 171 * cos(Mp + 2 * D) - 152 * cos(Mp + M - 2 * D);
    const eps = 23.439 - 0.0000004 * (jd(t) - 2451545.0);
    const eq = eclToEq(lam, bet, eps);
    const s = sun(t);
    const elong = Math.acos(cos(bet) * cos(lam - s.lam)) / R;      // Winkel Sonne-Mond
    const illum = (1 - cos(elong)) / 2;                              // beleuchteter Anteil 0..1
    const waxing = norm(lam - s.lam) < 180;
    const hp = Math.asin(6378.14 / dist) / R;                        // Horizontalparallaxe
    return Object.assign({ lam, bet, dist, illum, waxing, hp, age: norm(lam - s.lam) / 360 * 29.53 }, eq);
  }

  // Praezession J2000 -> Datum (IAU 1976), fuer Polaris und Sigma Octantis
  function precess(ra0, dec0, t) {
    const T = (jd(t) - 2451545.0) / 36525;
    const zeta = (2306.2181 * T + 0.30188 * T * T + 0.017998 * T * T * T) / 3600;
    const z = (2306.2181 * T + 1.09468 * T * T + 0.018203 * T * T * T) / 3600;
    const th = (2004.3109 * T - 0.42665 * T * T - 0.041833 * T * T * T) / 3600;
    const A = cos(dec0) * sin(ra0 + zeta);
    const B = cos(th) * cos(dec0) * cos(ra0 + zeta) - sin(th) * sin(dec0);
    const C = sin(th) * cos(dec0) * cos(ra0 + zeta) + cos(th) * sin(dec0);
    return { ra: norm(Math.atan2(A, B) / R + z), dec: Math.asin(C) / R };
  }

  const POLSTERNE = {
    nord: { name: 'Polaris', ra: 37.95456, dec: 89.26411 },
    sued: { name: 'Sigma Octantis', ra: 317.19529, dec: -88.95650 }
  };

  // Lage des Polsterns um den Pol. uhr = Grad im Uhrzeigersinn ab "12 Uhr" (oben = zum Zenit),
  // so wie man mit blossem Auge zum Pol schaut (Polsucher-Bild ggf. um 180° gedreht).
  function polUhr(lat, lon, t) {
    const sued = lat < 0;
    const st = POLSTERNE[sued ? 'sued' : 'nord'];
    const p = precess(st.ra, st.dec, t);
    const ha = norm(lst(t, lon) - p.ra);
    const winkel = sued ? ha : norm(360 - ha);
    return { name: st.name, ha, uhr: winkel, abstand: 90 - Math.abs(p.dec), ra: p.ra, dec: p.dec };
  }

  // ---- Nacht-Planer: Kurven abtasten und Ereignisse suchen ----
  // h0: Sonne -0,833 (Auf/Untergang), -6/-12/-18 Daemmerungen; Mond: 0,7275*hp - 0,5667
  function nacht(lat, lon, t0, t1, schrittMin, ziel) {
    const n = Math.round((t1 - t0) / (schrittMin * 60000));
    const pts = [];
    for (let i = 0; i <= n; i++) {
      const t = t0 + i * schrittMin * 60000;
      const s = sun(t), m = moon(t);
      const sa = altAz(s.ra, s.dec, lat, lon, t).alt;
      const mg = altAz(m.ra, m.dec, lat, lon, t).alt;                 // geozentrische Hoehe
      // mond > 0 = Mond ueber dem Horizont (Oberrand, mit Refraktion); mondHoch = sichtbare Hoehe (Mitte)
      const p = { t, sonne: sa, mond: mg - (0.7275 * m.hp - 0.5667), mondHoch: mg - m.hp * cos(mg), illum: m.illum, waxing: m.waxing };
      if (ziel) p.ziel = altAz(ziel.ra, ziel.dec, lat, lon, t).alt;
      pts.push(p);
    }
    return pts;
  }
  // Zeitpunkte, an denen f(p) - wert das Vorzeichen wechselt (linear interpoliert)
  function kreuzungen(pts, f, wert) {
    const out = [];
    for (let i = 1; i < pts.length; i++) {
      const a = f(pts[i - 1]) - wert, b = f(pts[i]) - wert;
      if ((a < 0) !== (b < 0)) out.push({ t: pts[i - 1].t + (pts[i].t - pts[i - 1].t) * a / (a - b), steigt: b > a });
    }
    return out;
  }
  // zusammenhaengende Abschnitte, in denen bed(p) wahr ist
  function abschnitte(pts, bed) {
    const out = []; let start = null;
    for (const p of pts) {
      if (bed(p)) { if (start === null) start = p.t; }
      else if (start !== null) { out.push([start, p.t]); start = null; }
    }
    if (start !== null) out.push([start, pts[pts.length - 1].t]);
    return out;
  }

  // ---- Belichtung ----
  // NPF-Regel (Frédéric Michaud): t = (16,856*N + 0,0997*f + 13,713*p) / (f * cos(dek))
  function npf(N, f, pitch, dec) { return (16.856 * N + 0.0997 * f + 13.713 * pitch) / (f * Math.max(cos(dec), 0.05)); }
  // Nachfuehrung: Drift durch Einnord-Fehler fehlerBogenmin, erlaubt 'px' Pixel Verschmierung
  function nachfuehrZeit(fehlerBogenmin, f, pitch, px) {
    const erlaubt = px * pitch * 206.265 / f;                     // Bogensekunden
    const rate = fehlerBogenmin * 60 * 2 * Math.PI / 86164;       // Bogensekunden pro Sekunde (schlimmster Fall)
    return erlaubt / rate;
  }

  const api = { R, norm, jd, gmst, lst, altAz, sun, moon, precess, polUhr, POLSTERNE, nacht, kreuzungen, abschnitte, npf, nachfuehrZeit };
  if (typeof module !== 'undefined') module.exports = api; else root.Astro = api;
})(this);
