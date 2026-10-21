// Offline support: network first (so a new build shows up as soon as you're
// online), falling back to the last copy when there's no signal.
const CACHE = "lifedial";

self.addEventListener("install", () => self.skipWaiting());
self.addEventListener("activate", (e) => e.waitUntil(self.clients.claim()));

self.addEventListener("fetch", (e) => {
  const req = e.request, url = new URL(req.url);
  if (req.method !== "GET" || url.pathname.startsWith("/api/")) return;
  e.respondWith((async () => {
    const cache = await caches.open(CACHE);
    try {
      const res = await fetch(req);
      if (res.ok || res.type === "opaque") {
        await cache.put(req, res.clone());
        // dial.js/.wasm carry ?v=<build>: drop the copies from older builds
        if (url.searchParams.has("v"))
          for (const k of await cache.keys()) {
            const u = new URL(k.url);
            if (u.pathname === url.pathname && u.search !== url.search) cache.delete(k);
          }
      }
      return res;
    } catch (err) {
      const hit = (await cache.match(req)) || (req.mode === "navigate" && (await cache.match("./", { ignoreSearch: true })));
      if (hit) return hit;
      throw err;
    }
  })());
});
