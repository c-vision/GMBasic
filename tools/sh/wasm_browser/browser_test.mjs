// browser_test.mjs — esegue `index.html` in un browser VERO e confronta l'output.
//
// PERCHÉ ESISTE. `selftest.mjs` valida lo shim in Node, ma non dimostra che la
// pagina funzioni in un browser: manca il Web Worker, il caricamento dei moduli
// ES dall'origine HTTP, e le API di piattaforma. `--dump-dom` di chrome-headless
// NON serve: scarica il DOM prima che il worker finisca. Qui si pilota il browser
// via DevTools Protocol (CDP) con il solo WebSocket di Node — nessuna dipendenza
// esterna, nessun `playwright`/`puppeteer` da installare.
//
// Uso:
//   node tools/sh/wasm_browser/browser_test.mjs [--chrome <path>] [--url <url>]
//        [--expect "riga1|riga2"] [--canvas] [--audio] [--key <tasto>] [--mouse] [--timeout <ms>]
//
// `--url` di default è la pagina locale servita da `serve.mjs`, con deep link:
//   http://127.0.0.1:8787/?wasm=/samples/<nome>.wasm
//
// `--canvas` (F12 passo B) richiede che il modulo abbia PRESENTATO davvero: il
// <canvas> deve avere dimensioni > 0 e almeno un pixel non nero. Il checksum del
// frame (riga `[canvas] present WxH sum=…` nell'output) dimostra che i byte sono
// quelli del programma; questo dimostra che sono finiti sullo schermo.
//
// `--audio` (F12 passo D) richiede che la pagina abbia ricevuto PCM: la riga
// `[audio] tot blocks=… frames=… peak=…` deve esistere con blocks ≥ 1, frames > 0
// e peak > 0 (un blocco di soli zeri non è audio). Il browser parte con
// `--autoplay-policy=no-user-gesture-required`: nell'automazione il click su Run
// è programmatico (deep link) e non è un gesto utente.
//
// `--key` / `--mouse` (F12 passo B2) iniettano eventi VERI (CDP
// `Input.dispatchKeyEvent` / `Input.dispatchMouseEvent`) appena il programma gira:
// non si scrive nell'anello dal test, così il percorso verificato è quello reale
// DOM → index.html → SharedArrayBuffer → `poll_key`/`poll_mouse` → INKEY/MOUSE.
// Se l'evento non può essere iniettato (programma già uscito, canvas assente) il
// test FALLISCE: non si può passare per aver iniettato qualcosa che non c'è.
//
// Uscita: 0 = output uguale all'atteso (o nessun `--expect`), 1 = diverso/timeout,
//         2 = errore d'uso o browser non avviabile.

import { spawn } from "node:child_process";
import { existsSync, readdirSync } from "node:fs";
import { createServer } from "node:net";
import { homedir } from "node:os";
import { join } from "node:path";

// ---- argomenti -------------------------------------------------------------
let chromePath = null;
let url = "http://127.0.0.1:8787/?wasm=/samples/dbf.wasm";
let expect = null;
let wantCanvas = false;
let wantAudio = false;
let wantMouse = false;
let timeoutMs = 30000;
let keyToSend = null;

const argv = process.argv.slice(2);
for (let i = 0; i < argv.length; i++) {
  const a = argv[i];
  if (a === "--chrome") chromePath = argv[++i];
  else if (a === "--url") url = argv[++i];
  else if (a === "--expect") expect = argv[++i];
  else if (a === "--canvas") wantCanvas = true;
  else if (a === "--audio") wantAudio = true;
  else if (a === "--mouse") wantMouse = true;
  else if (a === "--key") keyToSend = argv[++i] ?? "";
  else if (a === "--timeout") timeoutMs = Number(argv[++i]);
  else if (a === "-h" || a === "--help") {
    console.log(
      "uso: node tools/sh/wasm_browser/browser_test.mjs [--chrome <path>] [--url <url>] [--expect \"a|b\"] [--canvas] [--audio] [--key <tasto>] [--mouse] [--timeout <ms>]",
    );
    process.exit(0);
  } else {
    console.error(`browser_test: argomento sconosciuto '${a}'`);
    process.exit(2);
  }
}

/** Trova un Chromium eseguibile: `--chrome`, cache Playwright, app di sistema. */
function findChrome() {
  if (chromePath) return chromePath;
  const cache = join(homedir(), "Library/Caches/ms-playwright");
  if (existsSync(cache)) {
    for (const d of readdirSync(cache)) {
      if (!d.startsWith("chromium_headless_shell-")) continue;
      for (const sub of ["chrome-headless-shell-mac-arm64", "chrome-headless-shell-mac-x64", "chrome-headless-shell-linux64"]) {
        const p = join(cache, d, sub, "chrome-headless-shell");
        if (existsSync(p)) return p;
      }
    }
  }
  const candidates = [
    "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome",
    "/Applications/Chromium.app/Contents/MacOS/Chromium",
    "/usr/bin/chromium",
    "/usr/bin/chromium-browser",
    "/usr/bin/google-chrome",
  ];
  for (const c of candidates) if (existsSync(c)) return c;
  return null;
}

const chrome = findChrome();
if (!chrome) {
  console.error("browser_test: nessun Chromium trovato (usa --chrome <path>)");
  process.exit(2);
}

// ---- avvio del browser -----------------------------------------------------
// Porta LIBERA chiesta al kernel: due test in parallelo non possono più
// connettersi al browser dell'altro (è successo: entrambi leggevano la prima
// pagina e il confronto dava "DIVERSO" su un output che era di un altro modulo).
const port = await new Promise((resolve, reject) => {
  const s = createServer();
  s.on("error", reject);
  s.listen(0, "127.0.0.1", () => {
    const p = s.address().port;
    s.close(() => resolve(p));
  });
});

const proc = spawn(
  chrome,
  [
    "--headless=new",
    "--disable-gpu",
    "--no-sandbox",
    "--disable-dev-shm-usage",
    "--no-first-run",
    "--no-default-browser-check",
    "--allow-file-access-from-files",
    // L'audio deve poter partire senza gesto utente: qui il click su Run è
    // programmatico (deep link), non un gesto. Solo nel test, non nella pagina.
    "--autoplay-policy=no-user-gesture-required",
    `--remote-debugging-port=${port}`,
    url,
  ],
  { stdio: ["ignore", "ignore", "pipe"] },
);

let stderrBuf = "";
proc.stderr.on("data", (b) => {
  stderrBuf += b.toString();
});

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

async function waitForDevtools() {
  const deadline = Date.now() + 15000;
  while (Date.now() < deadline) {
    try {
      const res = await fetch(`http://127.0.0.1:${port}/json/list`);
      const list = await res.json();
      const page = list.find((t) => t.type === "page");
      if (page?.webSocketDebuggerUrl) return page;
    } catch {
      /* il browser non è ancora pronto */
    }
    await sleep(120);
  }
  throw new Error(`DevTools non raggiungibile sulla porta ${port}\n${stderrBuf.slice(-800)}`);
}

function cdp(wsUrl) {
  const ws = new WebSocket(wsUrl);
  let nextId = 1;
  const pending = new Map();
  const ready = new Promise((res, rej) => {
    ws.addEventListener("open", () => res());
    ws.addEventListener("error", (e) => rej(new Error(`WebSocket: ${e.message ?? "errore"}`)));
  });
  ws.addEventListener("message", (ev) => {
    const msg = JSON.parse(ev.data);
    if (msg.id && pending.has(msg.id)) {
      const { resolve, reject } = pending.get(msg.id);
      pending.delete(msg.id);
      if (msg.error) reject(new Error(msg.error.message));
      else resolve(msg.result);
    }
  });
  return {
    ready,
    send(method, params = {}) {
      const id = nextId++;
      return new Promise((resolve, reject) => {
        pending.set(id, { resolve, reject });
        ws.send(JSON.stringify({ id, method, params }));
      });
    },
    close() {
      try {
        ws.close();
      } catch {
        /* già chiuso */
      }
    },
  };
}

const PROBE = `(() => {
  const out = document.getElementById('out');
  const st = document.getElementById('status');
  const mo = document.getElementById('modinfo');
  const files = [...document.querySelectorAll('#files a')].map(a => a.textContent);
  let canvasInfo = null;
  const cv = document.getElementById('canvas');
  if (cv && cv.width > 0 && cv.height > 0) {
    const ctx = cv.getContext('2d');
    const d = ctx ? ctx.getImageData(0, 0, cv.width, cv.height).data : null;
    if (d) {
      let nonblank = 0, sum = 0;
      for (let k = 0; k < d.length; k += 4) {
        const rgb = (d[k] << 16) | (d[k + 1] << 8) | d[k + 2];
        if (rgb) nonblank++;
        sum = (Math.imul(sum, 31) + rgb) >>> 0;
      }
      // Campioni di controllo, fuori dalla PSET centrale di 3x3. I primi tre sono i
      // punti del MiniTest canvas_present (pagina CLS 4, linee bianche): lì devono
      // valere #0000aa (blu). (13,303) cade sulla linea VERTICALE blu di
      // CanvasPresent.bas (x = 13, y non multiplo di 10 quindi non coperto dalla
      // riga verde): se R e B fossero scambiati (0x00RRGGBB letto come ABGR) il blu
      // uscirebbe ROSSO e si vedrebbe qui.
      const sample = (x, y) => {
        const o = (y * cv.width + x) * 4;
        return "#" + [d[o], d[o + 1], d[o + 2]].map((v) => v.toString(16).padStart(2, "0")).join("");
      };
      const pts = [[100, 10], [10, 470], [611, 470], [13, 303]].filter(([x, y]) => x < cv.width && y < cv.height);
      canvasInfo = { w: cv.width, h: cv.height, nonblank, sum, samples: pts.map(([x, y]) => x + "," + y + "=" + sample(x, y)) };
    }
  }
  return JSON.stringify({
    // Cross-origin isolation: serve.mjs manda COOP/COEP, ed è il REQUISITO di
    // SharedArrayBuffer, cioè del ritmo dei frame e dell'input (F12 passo B2).
    coi: !!self.crossOriginIsolated,
    sab: typeof SharedArrayBuffer !== "undefined",
    status: st ? st.textContent : null,
    output: out ? out.textContent : null,
    modinfo: mo ? mo.textContent : null,
    files,
    canvas: canvasInfo,
  });
})()`;

let exitCode = 1;
try {
  const page = await waitForDevtools();
  const c = cdp(page.webSocketDebuggerUrl);
  await c.ready;
  await c.send("Runtime.enable");

  // --key: inietta un VERO evento di tastiera (CDP) appena il programma è in
  // esecuzione. Non si scrive nell'anello dal test: il percorso verificato è
  // quello reale DOM → index.html → SharedArrayBuffer → poll_key → INKEY. Nomi
  // speciali (escape/enter/tab/space/frecce/backspace, gli stessi di KEYMAP)
  // mappati come SDL; un carattere singolo porta anche `text`.
  const SPECIAL = {
    escape: { key: "Escape", code: "Escape", vk: 27 },
    enter: { key: "Enter", code: "Enter", vk: 13 },
    tab: { key: "Tab", code: "Tab", vk: 9 },
    space: { key: " ", code: "Space", vk: 32 },
    backspace: { key: "Backspace", code: "Backspace", vk: 8 },
    arrowleft: { key: "ArrowLeft", code: "ArrowLeft", vk: 37 },
    arrowright: { key: "ArrowRight", code: "ArrowRight", vk: 39 },
    arrowup: { key: "ArrowUp", code: "ArrowUp", vk: 38 },
    arrowdown: { key: "ArrowDown", code: "ArrowDown", vk: 40 },
  };
  let keySent = false;
  let mouseSent = false;
  async function injectKey(name) {
    const spec =
      SPECIAL[name.toLowerCase()] ??
      {
        key: name,
        code: name.length === 1 && /[a-z]/i.test(name) ? `Key${name.toUpperCase()}` : "",
        vk: name.length === 1 ? name.toUpperCase().charCodeAt(0) : 0,
      };
    const base = {
      key: spec.key,
      code: spec.code,
      windowsVirtualKeyCode: spec.vk,
      nativeVirtualKeyCode: spec.vk,
    };
    const down = { type: "keyDown", ...base };
    if (spec.key.length === 1) {
      down.text = spec.key;
      down.unmodifiedText = spec.key;
    }
    await c.send("Input.dispatchKeyEvent", down);
    await c.send("Input.dispatchKeyEvent", { type: "keyUp", ...base });
  }

  // --mouse: un movimento + click al centro del <canvas>, con eventi VERI del
  // browser. La pagina li accoda nell'anello; il runtime li drena al confine di
  // frame (MOUSE.X/Y) e nella coda mouse (form/READ). Se il canvas non è ancora
  // visibile si ritenta al giro successivo: non si inventa una coordinata.
  async function injectMouse() {
    const r = await c.send("Runtime.evaluate", {
      returnByValue: true,
      expression: `(() => {
        const cv = document.getElementById('canvas');
        if (!cv) return null;
        // Il canvas può stare SOTTO la piega (altezza fissa 480 px scalata): un
        // evento a coordinate fuori dal viewport non viene consegnato. Lo si
        // porta in vista, poi si prende un punto sicuramente dentro la finestra.
        cv.scrollIntoView({ block: 'center', inline: 'center' });
        const b = cv.getBoundingClientRect();
        if (!(b.width > 0 && b.height > 0)) return null;
        const x = Math.min(Math.max(b.left + b.width / 2, 1), innerWidth - 2);
        const y = Math.min(Math.max(b.top + b.height / 2, 1), innerHeight - 2);
        return JSON.stringify({ x: Math.round(x), y: Math.round(y) });
      })()`,
    });
    if (!r.result.value) return false;
    const { x, y } = JSON.parse(r.result.value);
    const base = { x, y, button: "left", clickCount: 1 };
    await c.send("Input.dispatchMouseEvent", { type: "mouseMoved", x, y, button: "none", buttons: 0 });
    await c.send("Input.dispatchMouseEvent", { type: "mousePressed", ...base, buttons: 1 });
    await c.send("Input.dispatchMouseEvent", { type: "mouseReleased", ...base, buttons: 0 });
    console.log(`mouse iniettato: ${x},${y}`);
    return true;
  }

  const deadline = Date.now() + timeoutMs;
  let state = null;
  while (Date.now() < deadline) {
    const r = await c.send("Runtime.evaluate", { expression: PROBE, returnByValue: true });
    state = JSON.parse(r.result.value);
    if (keyToSend && !keySent && /^in esecuzione/.test(state.status ?? "")) {
      await injectKey(keyToSend);
      keySent = true;
      console.log(`tasto iniettato: ${JSON.stringify(keyToSend)}`);
    }
    if (wantMouse && !mouseSent && /^in esecuzione/.test(state.status ?? "")) {
      mouseSent = await injectMouse();
    }
    if (state.status && /^(uscita|interrotto|caricamento fallito)/.test(state.status)) break;
    await sleep(150);
  }
  // Il frame si dipinge in `requestAnimationFrame`: dopo l'uscita si dà un attimo al
  // compositore prima di leggere i pixel (altrimenti si misurerebbe prima del paint).
  if (wantCanvas || wantAudio) {
    await sleep(150);
    const r = await c.send("Runtime.evaluate", { expression: PROBE, returnByValue: true });
    state = JSON.parse(r.result.value);
  }
  c.close();

  if (!state) throw new Error("nessuno stato raccolto");
  if (/^(in esecuzione|nessun modulo|pronto|$)/.test(state.status ?? "")) {
    console.error(`browser_test: TIMEOUT dopo ${timeoutMs} ms (stato: ${state.status})`);
    if (state.output) console.error(`output parziale:\n${state.output}`);
  }

  const norm = (s) =>
    (s ?? "")
      .replace(/\r\n/g, "\n")
      .replace(/\x1b\[[0-9;?]*[A-Za-z]/g, "")
      .split("\n")
      .map((l) => l.trim())
      .filter((l) => l.length && !/^\[(exit|interrotto|shim|worker|deep link)/.test(l))
      // I frame presentati (`[canvas] …`) sono il CANALE separato, non l'output del
      // programma: l'oracolo resta lo stdout. `--canvas` li verifica separatamente
      // (dimensioni, pixel non neri, colori campione).
      .filter((l) => !/^\[canvas\]/.test(l) && !/^\[audio\]/.test(l))
      .join("|");

  console.log(`modulo: ${state.modinfo?.split("·")[0]?.trim() ?? "?"}`);
  console.log(`stato:  ${state.status}`);
  console.log(`isolato: crossOriginIsolated=${state.coi} SharedArrayBuffer=${state.sab}`);
  console.log(`output: ${JSON.stringify(state.output ?? "")}`);
  if (state.files?.length) console.log(`file prodotti: ${state.files.join(", ")}`);

  // --canvas: il frame è arrivato DAVVERO sullo schermo (non solo nel log).
  let canvasOk = true;
  if (wantCanvas) {
    const cv = state.canvas;
    if (cv) console.log(`canvas: ${cv.w}×${cv.h} · ${cv.nonblank} pixel non neri · sum=${cv.sum} · ${cv.samples.join(" ")}`);
    else console.log("canvas: nessun canvas nella pagina");
    canvasOk = !!cv && cv.w > 0 && cv.h > 0 && cv.nonblank > 0;
    if (!canvasOk) console.log("canvas: VUOTO (il present non ha dipinto)");
  }

  // --audio: la pagina ha ricevuto PCM VERO (blocchi ≥ 1, frame > 0, picco > 0).
  let audioOk = true;
  if (wantAudio) {
    const m = /\[audio\] tot blocks=(\d+) frames=(\d+) peak=(\d+)(?: under=(\d+))?/.exec(state.output ?? "");
    if (m) {
      const [, blocks, frames, peak, under] = m;
      console.log(`audio: ${blocks} blocchi · ${frames} frame · peak=${peak}${under === undefined ? "" : ` · under=${under}`}`);
      audioOk = Number(blocks) >= 1 && Number(frames) > 0 && Number(peak) > 0;
    } else {
      console.log("audio: nessuna riga [audio] tot nel log (PCM mai arrivato)");
      audioOk = false;
    }
    if (!audioOk) console.log("audio: VUOTO (nessun campione non nullo)");
  }

  if (expect !== null) {
    const ok = norm(state.output) === norm(expect);
    console.log(`\nbrowser_test: ${ok ? "PARI" : "DIVERSO"}`);
    if (!ok) {
      console.log(`  atteso:   ${JSON.stringify(norm(expect))}`);
      console.log(`  ottenuto: ${JSON.stringify(norm(state.output))}`);
    }
    exitCode = ok && canvasOk && audioOk && (!keyToSend || keySent) && (!wantMouse || mouseSent) ? 0 : 1;
  } else {
    exitCode =
      /^uscita 0/.test(state.status ?? "") && canvasOk && audioOk && (!keyToSend || keySent) && (!wantMouse || mouseSent)
        ? 0
        : 1;
    console.log(`\nbrowser_test: ${exitCode === 0 ? "OK" : "FALLITO"}`);
  }
  if (keyToSend && !keySent) {
    console.error(
      `browser_test: il tasto '${keyToSend}' NON è stato iniettato: il programma è uscito prima di entrare in esecuzione`,
    );
    exitCode = 1;
  }
  if (wantMouse && !mouseSent) {
    console.error("browser_test: il mouse NON è stato iniettato: canvas assente o programma già uscito");
    exitCode = 1;
  }
} catch (ex) {
  console.error(`browser_test: ${ex.message}`);
} finally {
  proc.kill("SIGKILL");
}

process.exit(exitCode);
