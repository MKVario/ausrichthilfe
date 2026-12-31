// Offline-Cache: Seite funktioniert ohne Internet, sobald sie einmal geladen wurde
const CACHE = 'ausrichthilfe-v32';
const FILES = ['./', 'index.html', 'app.js', 'astro.js', 'manifest.webmanifest', 'icon-192.png', 'icon-512.png', 'ziele.json', 'update/firmware.json', 'spickzettel.html', 'kamera.html', 'grundlagen.html',
  'bilder/polar.jpg', 'bilder/still.jpg', 'bilder/action.jpg', 'bilder/voegel.jpg', 'bilder/daemmer.jpg', 'bilder/portrait.jpg', 'bilder/sonne.jpg', 'bilder/eis.jpg', 'bilder/milch.jpg', 'bilder/wasser.jpg', 'bilder/hdr.jpg', 'bilder/basis.jpg'];
self.addEventListener('install', e => e.waitUntil(caches.open(CACHE).then(c => c.addAll(FILES)).then(() => self.skipWaiting())));
self.addEventListener('activate', e => e.waitUntil(caches.keys().then(ks => Promise.all(ks.filter(k => k !== CACHE).map(k => caches.delete(k)))).then(() => self.clients.claim())));
// Netz zuerst (damit Updates ankommen), sonst Cache. Fremde Seiten (Wettervorhersage) nicht cachen, die speichert die App selbst.
self.addEventListener('fetch', e => { if (new URL(e.request.url).origin !== self.location.origin) return; e.respondWith(fetch(e.request).then(r => { const c = r.clone(); caches.open(CACHE).then(ca => ca.put(e.request, c)); return r; }).catch(() => caches.match(e.request, { ignoreSearch: true }))); });
