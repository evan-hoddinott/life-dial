#!/usr/bin/env node
// Plays the demo game end to end in headless Chromium against the built page (firmware/web/dist)
// and fails if the real (wasm) Dial ever disagrees with the script. For CI and for checking
// pacing without a visible browser:
//   node firmware/tools/demo_headless.mjs [--shots DIR] [--size 1600x900] [--speed 2]
// Needs chromium (or set CHROME=/path/to/chrome) and a build (firmware/web/build.sh).
import { spawn } from "node:child_process";
import { createServer } from "node:http";
import { mkdirSync, readFileSync, writeFileSync, mkdtempSync, existsSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, extname, join } from "node:path";
import { fileURLToPath } from "node:url";

const arg = (name, dflt) => { const i = process.argv.indexOf(name); return i > 0 ? process.argv[i + 1] : dflt; };
const shots = arg("--shots", null);
const [W, H] = arg("--size", "1600x900").split("x").map(Number);
const speed = +arg("--speed", "1");
const probe = arg("--probe", null);  // a JS expression printed whenever its value changes
const cpu = +arg("--cpu", "1");          // CPU throttling, e.g. 4 = a slow phone; the driver must cope
const pauseAt = +arg("--pause-at", "0");  // seconds in: touch the Dial (pauses), RESUME 3 s later
const faultAt = +arg("--fault", "0");     // seconds in: the driver's next PRESS comes out as a HOLD (a starved frame)
const exitAt = +arg("--exit-at", "0");    // seconds in: press EXIT, then check the visitor's storage came back
const [burstAt, burstN] = arg("--burst", "0:0").split(":").map(Number);  // S:N = N back-to-back shots S seconds in (needs --shots)
const dist = join(dirname(fileURLToPath(import.meta.url)), "../web/dist");
if (!existsSync(join(dist, "demo/player.js"))) { console.error("no build: run firmware/web/build.sh"); process.exit(2); }
const sleep = (ms) => new Promise((ok) => setTimeout(ok, ms));

// A tiny static server for dist/.
const TYPES = { ".html": "text/html", ".js": "text/javascript", ".mjs": "text/javascript", ".css": "text/css", ".json": "application/json",
  ".wasm": "application/wasm", ".png": "image/png", ".webmanifest": "application/manifest+json" };
const server = createServer((req, res) => {
  const path = decodeURIComponent(new URL(req.url, "http://x").pathname);
  const file = join(dist, path.endsWith("/") ? path + "index.html" : path);
  if (!file.startsWith(dist) || !existsSync(file)) { res.writeHead(404); res.end(); return; }
  res.writeHead(200, { "Content-Type": TYPES[extname(file)] || "application/octet-stream" });
  res.end(readFileSync(file));
});
await new Promise((ok) => server.listen(0, "127.0.0.1", ok));
const url = `http://127.0.0.1:${server.address().port}/`;

const profile = mkdtempSync(join(tmpdir(), "demo-chrome-"));
const chrome = spawn(process.env.CHROME || "chromium", ["--headless=new", `--window-size=${W},${H}`, "--remote-debugging-port=0",
  `--user-data-dir=${profile}`, "--autoplay-policy=no-user-gesture-required", "--mute-audio", "about:blank"], { stdio: ["ignore", "ignore", "pipe"] });
const wsUrl = await new Promise((ok, fail) => {
  let buf = "";
  chrome.stderr.on("data", (d) => { buf += d; const m = buf.match(/DevTools listening on (ws:\S+)/); if (m) ok(m[1]); });
  chrome.on("exit", () => fail(new Error("chromium exited")));
  setTimeout(() => fail(new Error("chromium didn't start")), 15000);
});
const done = (code) => { chrome.kill(); server.close(); process.exit(code); };

// Minimal CDP over the browser's WebSocket, attached to one page target.
const ws = new WebSocket(wsUrl);
await new Promise((ok) => ws.addEventListener("open", ok));
let nextId = 1;
const pending = new Map(), listeners = [];
ws.addEventListener("message", (m) => {
  const msg = JSON.parse(m.data);
  if (msg.id && pending.has(msg.id)) { pending.get(msg.id)(msg); pending.delete(msg.id); }
  else for (const l of listeners) l(msg);
});
const send = (method, params = {}, sessionId) => new Promise((ok) => {
  const id = nextId++;
  pending.set(id, ok);
  ws.send(JSON.stringify({ id, method, params, sessionId }));
});
const { result: { targetId } } = await send("Target.createTarget", { url: "about:blank" });
const { result: { sessionId } } = await send("Target.attachToTarget", { targetId, flatten: true });
const page = (method, params) => send(method, params, sessionId);
const logs = [];
listeners.push((msg) => {
  if (msg.method === "Runtime.consoleAPICalled") logs.push(`[${msg.params.type}] ${msg.params.args.map((a) => a.value ?? a.description ?? JSON.stringify(a.preview ?? "")).join(" ")}`);
  if (msg.method === "Runtime.exceptionThrown") logs.push(`[exception] ${msg.params.exceptionDetails.exception?.description ?? msg.params.exceptionDetails.text}`);
});
await page("Runtime.enable");
await page("Page.enable");
await page("Emulation.setDeviceMetricsOverride", { width: W, height: H, deviceScaleFactor: 1, mobile: W <= 820 });
if (cpu > 1) await page("Emulation.setCPUThrottlingRate", { rate: cpu });
await page("Page.navigate", { url });
const js = async (expression) => {
  const r = await page("Runtime.evaluate", { expression, awaitPromise: true, returnByValue: true });
  if (r.result?.exceptionDetails) throw new Error(r.result.exceptionDetails.exception?.description || "evaluate failed");
  return r.result?.result?.value;
};
const shot = async (name) => {
  if (!shots) return;
  mkdirSync(shots, { recursive: true });
  const r = await page("Page.captureScreenshot", { format: "png" });
  writeFileSync(join(shots, `${name}.png`), Buffer.from(r.result.data, "base64"));
};

for (let k = 0; k < 100 && !(await js("typeof fw !== 'undefined' && fw.ready")); ++k) await sleep(100);
await shot("00-start");
// A visitor with their own (made-up) saved data: it must come back byte for byte.
const visitor = await js(`(() => { localStorage.setItem("lifedial.table", "0badc0de"); localStorage.setItem("lifedial.extra", "keep me");
  return JSON.stringify(Object.keys(localStorage).filter((k) => k.startsWith("lifedial.") && !k.startsWith("lifedial.web.")).sort().map((k) => [k, localStorage.getItem(k)])); })()`);
await js(`document.getElementById("watchStart").click()`);
const t0 = Date.now();
let last = "", n = 1, nextShot = 0, lastProbe = "", paused = false, faulted = false, burst = false;
for (;;) {
  await sleep(500);
  const s = await js(`(() => { const d = typeof demo !== "undefined" && demo; if (!d) return { gone: true };
    if (d.ctl && d.speed !== ${speed}) { d.speed = ${speed}; d.applySpeed(1); }
    const l = d.driver && d.driver.last; return { caption: d.captionEl?.textContent, screen: l?.screen, life: l?.life?.slice(0, 4),
      warn: d.driver?.log, winner: d.game?.winner, banner: !!d.bannerEl?.isConnected }; })()`);
  if (probe) { const v = JSON.stringify(await js(probe).catch((e) => e.message)); if (v !== lastProbe) console.log("   probe:", (lastProbe = v)); }
  const t = (Date.now() - t0) / 1000;
  if (pauseAt && t >= pauseAt && !paused) {
    paused = true;
    const p = await js(`(() => { const r = dial.getBoundingClientRect(); dial.dispatchEvent(new PointerEvent("pointerdown", { bubbles: true, clientX: r.left + r.width / 2, clientY: r.top + 10, pointerId: 9 }));
      return demo.paused; })()`);
    console.log(`   paused by a touch on the Dial: ${p}`);
    await sleep(3000);
    await shot("pause");
    console.log(`   still paused after 3 s: ${await js("demo.paused")}; RESUME`);
    await js(`[...document.querySelectorAll(".banner button")].find((b) => b.textContent === "RESUME").click()`);
  }
  if (faultAt && t >= faultAt && !faulted) {
    faulted = true;
    await js(`(() => { const d = demo.driver, press = d.press; d.press = async function (label) { d.press = press; return d.hold(label); }; })()`);
    console.log("   fault: the next PRESS will be a HOLD");
  }
  if (exitAt && t >= exitAt) {
    await js(`document.querySelector('[data-k="exit"]').click()`);
    for (let k = 0; k < 60 && (await js("typeof demo !== 'undefined' && !!demo")); ++k) await sleep(250);
    await sleep(500);
    const after = await js(`JSON.stringify(Object.keys(localStorage).filter((k) => k.startsWith("lifedial.") && !k.startsWith("lifedial.web.")).sort().map((k) => [k, localStorage.getItem(k)]))`);
    const st = await js("dialState()");
    const ok = after === visitor && !(await js("localStorage.getItem('lifedial.web.demo')")) && (/screen=title/.test(st) || !/tour=-1/.test(st));
    console.log(`${ok ? "PASS" : "FAIL"}: exit at ${t.toFixed(1)}s restored ${after === visitor ? "the visitor's storage" : `${after} (was ${visitor})`}; Dial ${st.match(/screen=\S+/)}`);
    done(ok ? 0 : 1);
  }
  if (s.caption !== last) { console.log(`${((Date.now() - t0) / 1000).toFixed(1).padStart(6)}s  ${s.caption}`); last = s.caption; }
  if (burstAt && t >= burstAt && !burst) {
    burst = true;
    for (let k = 0; k < burstN; ++k) await shot(`burst-${String(k).padStart(3, "0")}`);
  }
  if (Date.now() - t0 > nextShot) { await shot(String(n++).padStart(2, "0")); nextShot += 8000; }
  if (s.banner || s.gone || Date.now() - t0 > 420000) {
    await shot("99-end");
    const secs = ((Date.now() - t0) / 1000).toFixed(1);
    const final = JSON.stringify(s.life);
    const errors = logs.filter((l) => /\[(error|exception)\]/.test(l));  // driver recoveries are counted below
    for (const l of logs.filter((l) => l.includes("[demo]") || /error|exception/.test(l))) console.log("   ", l.slice(0, 400));
    // Under throttling the driver may have to recover; it still has to finish on the right totals.
    const ok = s.screen === "victory" && final === "[-1,0,18,39]" && s.winner === 3 && (cpu > 1 || faultAt > 0 || !s.warn?.length) && !errors.length;
    for (const w of s.warn || []) console.log("    driver:", w);
    console.log(`${ok ? "PASS" : "FAIL"}: ${secs}s, Dial ${final} on ${s.screen}, ${s.warn?.length || 0} driver fixes, ${errors.length} errors`);
    done(ok ? 0 : 1);
  }
}
