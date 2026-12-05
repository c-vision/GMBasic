// wasm_run.mjs — esegue un modulo wasm32-wasi con node:wasi (WASI preview1).
//
// PERCHÉ ESISTE. L'esecuzione di un `.wasm` da Node era un heredoc dentro
// `tools/sh/wasm_test_boot.sh`: non era riusabile e ogni nuovo consumatore (F1:
// `gmb_c99native_run.sh --rid wasm32-wasi`) avrebbe ricopiato lo stesso boilerplate.
// Qui è UNA implementazione, chiamata da entrambi.
//
// Uso: node tools/sh/wasm_run.mjs <prog.wasm> [argomenti del programma...]
// Esce con il codice di `proc_exit` del programma (0 se termina normalmente).
//
// NIENTE variabili d'ambiente (AGENTS, regola primaria): l'ambiente WASI è vuoto per
// scelta — un programma non deve poter cambiare comportamento da `env`.
import { readFileSync } from "node:fs";
import { WASI } from "node:wasi";

const [, , wasmPath, ...args] = process.argv;
if (!wasmPath) {
  console.error("uso: node tools/sh/wasm_run.mjs <prog.wasm> [argomenti...]");
  process.exit(2);
}

const wasi = new WASI({
  version: "preview1",
  args: ["prog", ...args],
  env: {},
  returnOnExit: true,
});

const module = await WebAssembly.compile(readFileSync(wasmPath));
const instance = await WebAssembly.instantiate(module, wasi.getImportObject());
process.exit(wasi.start(instance));
