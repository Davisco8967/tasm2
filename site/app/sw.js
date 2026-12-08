/* TASM2 Web offline support: the whole app is cached on first visit, so it
   keeps working in class even when the Wi-Fi does not. Files are served from
   the cache and refreshed in the background (stale-while-revalidate). */
var CACHE = 'tasm2-web-v6';
var FILES = [
  './',
  'index.html',
  'app.css',
  'manifest.webmanifest',
  'engine/tasm2-engine.js',
  'vendor/qrcode.js',
  'js/lang-en.js',
  'js/i18n.js',
  'js/engine.js',
  'js/highlight.js',
  'js/guide.js',
  'js/app.js',
  'fonts/plex-sans-400.woff2',
  'fonts/plex-sans-400i.woff2',
  'fonts/plex-sans-500.woff2',
  'fonts/plex-sans-600.woff2',
  'fonts/plex-mono-400.woff2',
  'fonts/plex-mono-500.woff2',
  'fonts/plex-mono-600.woff2',
  'fonts/archivo-var.woff2',
  'icons/icon-192.png',
  'icons/favicon-32.png'
];

self.addEventListener('install', function (event) {
  // 'reload' skips the browser's HTTP cache, so a new version stores the new files.
  event.waitUntil(caches.open(CACHE).then(function (cache) {
    return cache.addAll(FILES.map(function (file) { return new Request(file, { cache: 'reload' }); }));
  }).then(function () { return self.skipWaiting(); }));
});

self.addEventListener('activate', function (event) {
  event.waitUntil(caches.keys().then(function (keys) {
    return Promise.all(keys.filter(function (key) { return key !== CACHE; }).map(function (key) { return caches.delete(key); }));
  }).then(function () { return self.clients.claim(); }));
});

self.addEventListener('fetch', function (event) {
  var request = event.request;
  if (request.method !== 'GET' || new URL(request.url).origin !== location.origin) { return; }
  event.respondWith(caches.open(CACHE).then(function (cache) {
    return cache.match(request, { ignoreSearch: true }).then(function (cached) {
      var network = fetch(request).then(function (response) {
        if (response && response.ok) { cache.put(request, response.clone()); }
        return response;
      }).catch(function () { return cached; });
      return cached || network;
    });
  }));
});
