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
//        [--expect "riga1|riga2"] [--timeout <ms>]
//
// `--url` di default è la pagina locale servita da `serve.mjs`, con deep link:
//   http://127.0.0.1:8787/?wasm=/samples/<nome>.wasm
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
let timeoutMs = 30000;

const argv = process.argv.slice(2);
for (let i = 0; i < argv.length; i++) {
  const a = argv[i];
  if (a === "--chrome") chromePath = argv[++i];
  else if (a === "--url") url = argv[++i];
  else if (a === "--expect") expect = argv[++i];
  else if (a === "--timeout") timeoutMs = Number(argv[++i]);
  else if (a === "-h" || a === "--help") {
    console.log(
      "uso: node tools/sh/wasm_browser/browser_test.mjs [--chrome <path>] [--url <url>] [--expect \"a|b\"] [--timeout <ms>]",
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
  return JSON.stringify({
    status: st ? st.textContent : null,
    output: out ? out.textContent : null,
    modinfo: mo ? mo.textContent : null,
    files,
  });
})()`;

let exitCode = 1;
try {
  const page = await waitForDevtools();
  const c = cdp(page.webSocketDebuggerUrl);
  await c.ready;
  await c.send("Runtime.enable");

  const deadline = Date.now() + timeoutMs;
  let state = null;
  while (Date.now() < deadline) {
    const r = await c.send("Runtime.evaluate", { expression: PROBE, returnByValue: true });
    state = JSON.parse(r.result.value);
    if (state.status && /^(uscita|interrotto|caricamento fallito)/.test(state.status)) break;
    await sleep(150);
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
      .join("|");

  console.log(`modulo: ${state.modinfo?.split("·")[0]?.trim() ?? "?"}`);
  console.log(`stato:  ${state.status}`);
  console.log(`output: ${JSON.stringify(state.output ?? "")}`);
  if (state.files?.length) console.log(`file prodotti: ${state.files.join(", ")}`);

  if (expect !== null) {
    const ok = norm(state.output) === norm(expect);
    console.log(`\nbrowser_test: ${ok ? "PARI" : "DIVERSO"}`);
    if (!ok) {
      console.log(`  atteso:   ${JSON.stringify(norm(expect))}`);
      console.log(`  ottenuto: ${JSON.stringify(norm(state.output))}`);
    }
    exitCode = ok ? 0 : 1;
  } else {
    exitCode = /^uscita 0/.test(state.status ?? "") ? 0 : 1;
    console.log(`\nbrowser_test: ${exitCode === 0 ? "OK" : "FALLITO"}`);
  }
} catch (ex) {
  console.error(`browser_test: ${ex.message}`);
} finally {
  proc.kill("SIGKILL");
}

process.exit(exitCode);
