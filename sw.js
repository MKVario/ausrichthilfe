// Offline-Cache: Seite funktioniert ohne Internet, sobald sie einmal geladen wurde
const CACHE = 'ausrichthilfe-v13';
const FILES = ['./', 'index.html', 'app.js', 'astro.js', 'manifest.webmanifest', 'icon-192.png', 'icon-512.png', 'ziele.json', 'spickzettel.html', 'kamera.html'];
self.addEventListener('install', e => e.waitUntil(caches.open(CACHE).then(c => c.addAll(FILES)).then(() => self.skipWaiting())));
self.addEventListener('activate', e => e.waitUntil(caches.keys().then(ks => Promise.all(ks.filter(k => k !== CACHE).map(k => caches.delete(k)))).then(() => self.clients.claim())));
// Netz zuerst (damit Updates ankommen), sonst Cache. Fremde Seiten (Wettervorhersage) nicht cachen, die speichert die App selbst.
self.addEventListener('fetch', e => { if (new URL(e.request.url).origin !== self.location.origin) return; e.respondWith(fetch(e.request).then(r => { const c = r.clone(); caches.open(CACHE).then(ca => ca.put(e.request, c)); return r; }).catch(() => caches.match(e.request, { ignoreSearch: true }))); });
