// wasm_run.mjs — esegue un modulo wasm32-wasi con node:wasi (WASI preview1).
//
// PERCHÉ ESISTE. L'esecuzione di un `.wasm` da Node era un heredoc dentro
// `tools/sh/wasm_test_boot.sh`: non era riusabile e ogni nuovo consumatore (F1:
// `gmb_c99native_run.sh --rid wasm32-wasi`) avrebbe ricopiato lo stesso boilerplate.
// Qui è UNA implementazione, chiamata da entrambi.
//
// Uso: node tools/sh/wasm_run.mjs [--preopen <guest>=<host>]... [--canvas-log] [--audio-log] <prog.wasm> [argomenti del programma...]
// Esce con il codice di `proc_exit` del programma (0 se termina normalmente).
//
// PREOPEN. WASI non vede il file system dell'host se non attraverso un "preopen": una coppia
// `<guest>=<host>` che monta la cartella host dentro lo spazio del programma. Di default NON
// se ne passa nessuno (ambiente minimo, come la sonda F0): un programma che non tocca file
// resta identico. I test che leggono fixture o scrivono in `/tmp` li chiedono esplicitamente
// (`--preopen /samples=/path/shared/samples`, `--preopen /tmp=/tmp`): la mappa è del
// chiamante, non cablata qui, così l'ambiente del programma è sempre dichiarato.
//
// CANVAS (F12 passo B). Un modulo costruito con `--ui canvas` importa le funzioni del modulo
// `gmbui` (`present`, `should_quit`, e `poll_key`/`poll_mouse` per l'input) che nel browser
// dipingono un <canvas> e leggono l'anello condiviso. Fuori dal browser
// non esiste alcun canvas: qui si fornisce una superficie FINTA che non disegna, ma che rende
// il modulo eseguibile e VERIFICABILE — conta i frame e ne calcola il checksum FNV-1a del
// framebuffer (lo stesso che calcola il glue del browser, quindi le due misure si confrontano).
// Con `--canvas-log` la riga `[canvas] present WxH sum=…` va su STDERR: l'output del programma
// (stdout) resta l'oracolo, intatto. Gli import `gmbui` si forniscono SOLO se il modulo li
// dichiara: un `.wasm` headless continua a girare col solo `wasi_snapshot_preview1`.
//
// AUDIO (F12 passo D). Un modulo `--ui canvas` importa anche `gmbau.push`: il runtime
// gli consegna il PCM S16 stereo reso ai confini di frame (più il flush finale, che
// il `main` emesso registra con `atexit`). Fuori dal browser non c'è device: qui si
// contano i blocchi, i frame e il picco, e con `--audio-log` si stampa su STDERR la
// riga `[audio] tot blocks=… frames=… peak=…`. È la prova che il percorso produce
// campioni; il contenuto è lo stesso motore C che il nativo usa col suo device.
//
// NIENTE variabili d'ambiente (AGENTS, regola primaria): l'ambiente WASI è vuoto per
// scelta — un programma non deve poter cambiare comportamento da `env`.
//
// TIME LIMIT (2026-12-09). Un `.wasm` GMBASIC può restare appeso (loop d'attesa, blocking
// su poll_oneoff senza eventi): senza limite, lo sweep del corpus si fermava sul primo
// (`ai/gen_AI_AgentSwarm`, misurato). Il limite NON sta qui: `wasi.start()` è SINCRONO e
// blocca l'event loop, quindi un timer JS non scatterebbe mai. Il timeout è del processo
// figlio, in `wasm_test_boot.sh` (`timeout`), così uccide davvero il modulo e il chiamante
// lo classifica `SLOW` invece di bloccarsi.
import { readFileSync } from "node:fs";
import { WASI } from "node:wasi";

const [, , ...rest] = process.argv;

// I flag stanno PRIMA del percorso del modulo; il primo argomento che non è un flag è il
// `.wasm`, e tutto ciò che segue sono argomenti del programma.
const preopens = {};
let canvasLog = false;
let audioLog = false;
let i = 0;
while (i < rest.length && rest[i].startsWith("--")) {
  const a = rest[i];
  if (a === "--preopen") {
    const spec = rest[i + 1] || "";
    const eq = spec.indexOf("=");
    if (eq <= 0 || eq === spec.length - 1) {
      console.error(`wasm_run: --preopen vuole <guest>=<host>, ricevuto: '${spec}'`);
      process.exit(2);
    }
    preopens[spec.slice(0, eq)] = spec.slice(eq + 1);
    i += 2;
  } else if (a === "--canvas-log") {
    canvasLog = true;
    i += 1;
  } else if (a === "--audio-log") {
    audioLog = true;
    i += 1;
  } else {
    break;
  }
}
const wasmPath = rest[i];
const args = rest.slice(i + 1);
if (!wasmPath) {
  console.error("uso: node tools/sh/wasm_run.mjs [--preopen <guest>=<host>]... [--canvas-log] [--audio-log] <prog.wasm> [argomenti...]");
  process.exit(2);
}

const wasi = new WASI({
  version: "preview1",
  args: ["prog", ...args],
  env: {},
  preopens,
  returnOnExit: true,
});

const module = await WebAssembly.compile(readFileSync(wasmPath));
const wanted = new Set(WebAssembly.Module.imports(module).map((im) => im.module));

// Superficie FINTA del canvas: nessun pixel dipinto, ma il frame esiste (dimensioni + somma).
// `sum` = FNV-1a a 32 bit su w*h*4 byte di framebuffer (0xAARRGGBB), identico al glue del
// browser (`tools/sh/wasm_browser/canvas.mjs`): è il confronto fra Node e browser.
let instance = null;
let frameCount = 0;
const FNV_OFFSET = 0x811c9dc5;
const FNV_PRIME = 0x01000193;
function fnv1a(bytes) {
  let h = FNV_OFFSET;
  for (let k = 0; k < bytes.length; k++) {
    h ^= bytes[k];
    h = Math.imul(h, FNV_PRIME) >>> 0;
  }
  return h >>> 0;
}
const uiImports = {
  present(ptr, w, h) {
    if (!instance || !instance.exports.memory) return;
    const n = w * h * 4;
    if (n <= 0) return;
    const mem = new Uint8Array(instance.exports.memory.buffer, ptr >>> 0, n);
    frameCount += 1;
    if (canvasLog) {
      const sum = fnv1a(mem).toString(16).padStart(8, "0");
      console.error(`[canvas] present ${w}x${h} sum=${sum}`);
    }
  },
  should_quit() {
    return 0; // fuori dal browser nessuno ha chiesto la chiusura
  },
  // INPUT (F12 passo B2). Fuori dal browser non esiste alcuna sorgente di tasti o
  // mouse: le due funzioni dichiarano "coda vuota" invece di inventare eventi. È
  // così che `CanvasKeys.bas` misura una BASELINE deterministica (key=0) da
  // confrontare con il browser, dove il DOM scrive nell'anello condiviso.
  poll_key() {
    return 0;
  },
  poll_mouse() {
    return 0;
  },
};

// AUDIO (F12 passo D): il runtime consegna PCM S16 stereo (frames × 2 campioni).
// Fuori dal browser non si suona: si contano i blocchi, i frame e il picco.
let audioBlocks = 0;
let audioFrames = 0;
let audioPeak = 0;
const audioImports = {
  push(ptr, frames) {
    if (!instance || !instance.exports.memory || frames <= 0) return;
    // S16 stereo interleaved: frames × 2 campioni = frames × 4 byte.
    const view = new Int16Array(instance.exports.memory.buffer, ptr >>> 0, frames * 2);
    for (let k = 0; k < view.length; k++) {
      const a = view[k] < 0 ? -view[k] : view[k];
      if (a > audioPeak) audioPeak = a;
    }
    audioBlocks += 1;
    audioFrames += frames;
  },
};

const imports = wasi.getImportObject();
if (wanted.has("gmbui")) imports.gmbui = uiImports;
if (wanted.has("gmbau")) imports.gmbau = audioImports;
instance = await WebAssembly.instantiate(module, imports);
const rc = wasi.start(instance);
if (canvasLog) console.error(`[canvas] frames=${frameCount}`);
if (audioLog) console.error(`[audio] tot blocks=${audioBlocks} frames=${audioFrames} peak=${audioPeak}`);
process.exit(rc);
