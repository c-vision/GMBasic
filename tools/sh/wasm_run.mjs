// wasm_run.mjs — esegue un modulo wasm32-wasi con node:wasi (WASI preview1).
//
// PERCHÉ ESISTE. L'esecuzione di un `.wasm` da Node era un heredoc dentro
// `tools/sh/wasm_test_boot.sh`: non era riusabile e ogni nuovo consumatore (F1:
// `gmb_c99native_run.sh --rid wasm32-wasi`) avrebbe ricopiato lo stesso boilerplate.
// Qui è UNA implementazione, chiamata da entrambi.
//
// Uso: node tools/sh/wasm_run.mjs [--preopen <guest>=<host>]... <prog.wasm> [argomenti del programma...]
// Esce con il codice di `proc_exit` del programma (0 se termina normalmente).
//
// PREOPEN. WASI non vede il file system dell'host se non attraverso un "preopen": una coppia
// `<guest>=<host>` che monta la cartella host dentro lo spazio del programma. Di default NON
// se ne passa nessuno (ambiente minimo, come la sonda F0): un programma che non tocca file
// resta identico. I test che leggono fixture o scrivono in `/tmp` li chiedono esplicitamente
// (`--preopen /samples=/path/shared/samples`, `--preopen /tmp=/tmp`): la mappa è del
// chiamante, non cablata qui, così l'ambiente del programma è sempre dichiarato.
//
// NIENTE variabili d'ambiente (AGENTS, regola primaria): l'ambiente WASI è vuoto per
// scelta — un programma non deve poter cambiare comportamento da `env`.
import { readFileSync } from "node:fs";
import { WASI } from "node:wasi";

const [, , ...rest] = process.argv;

// I `--preopen` stanno PRIMA del percorso del modulo; il primo argomento che non è un
// `--preopen` è il `.wasm`, e tutto ciò che segue sono argomenti del programma.
const preopens = {};
let i = 0;
while (i < rest.length && rest[i] === "--preopen") {
  const spec = rest[i + 1] || "";
  const eq = spec.indexOf("=");
  if (eq <= 0 || eq === spec.length - 1) {
    console.error(`wasm_run: --preopen vuole <guest>=<host>, ricevuto: '${spec}'`);
    process.exit(2);
  }
  preopens[spec.slice(0, eq)] = spec.slice(eq + 1);
  i += 2;
}
const wasmPath = rest[i];
const args = rest.slice(i + 1);
if (!wasmPath) {
  console.error("uso: node tools/sh/wasm_run.mjs [--preopen <guest>=<host>]... <prog.wasm> [argomenti...]");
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
const instance = await WebAssembly.instantiate(module, wasi.getImportObject());
process.exit(wasi.start(instance));
