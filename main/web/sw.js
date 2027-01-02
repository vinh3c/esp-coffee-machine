// Only for the HTTPS copy made by scripts/build_pwa.py; boards do not serve this.
// Opens the stored page without any network. Each build has its own cache, filled
// completely before it replaces the one before it.
const CACHE = 'page-__BUILD__';
const FILES = __FILES__;

self.addEventListener('install', event => {
  event.waitUntil(caches.open(CACHE)
    .then(cache => cache.addAll(FILES.map(path => new Request(path, { cache: 'reload' }))))
    .then(() => self.skipWaiting()));
});

self.addEventListener('activate', event => {
  event.waitUntil(caches.keys()
    .then(names => Promise.all(names.filter(name => name !== CACHE).map(name => caches.delete(name))))
    .then(() => self.clients.claim()));
});

self.addEventListener('fetch', event => {
  const url = new URL(event.request.url);
  // Device requests are never stored or answered from here.
  if (event.request.method !== 'GET' || url.origin !== location.origin || !FILES.includes(url.pathname)) return;
  event.respondWith(caches.open(CACHE)
    .then(cache => cache.match(url.pathname))
    .then(stored => stored || fetch(event.request)));
});
