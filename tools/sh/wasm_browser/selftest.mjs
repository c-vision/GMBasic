// selftest.mjs — valida lo shim browser SENZA il browser, da Node.
//
// PERCHÉ ESISTE. `index.html` esegue i moduli con lo shim (`wasi_min.mjs`); se lo
// shim avesse un bug, lo si scoprirebbe solo aprendo la pagina a mano. Qui lo
// stesso codice gira in Node e confronta l'output con l'atteso: è il gate
// automatico del percorso browser, e non usa `node:wasi` (che è l'implementazione
// di riferimento di Node, non la nostra).
//
// Uso:
//   node tools/sh/wasm_browser/selftest.mjs [--expect "testo"] [--preopen <guest>[=<dir-host>]]... <prog.wasm>
//
// `--preopen`:
//   * `/tmp`            → directory VUOTA in memoria (il programma scrive lì, si vede niente);
//   * `/samples=<dir>`  → copia il contenuto di `<dir>` nell'albero in memoria (sola lettura
//                         di fatto: le scritture restano nel VFS e non toccano l'host).
//
// Uscita: 0 = output uguale all'atteso (o nessun `--expect`), 1 = diverso, 2 = errore d'uso.
//
// NIENTE variabili d'ambiente: tutto arriva da argomenti.

import { readFileSync, readdirSync, statSync } from "node:fs";
import { join, resolve } from "node:path";
import { Vfs } from "./vfs.mjs";
import { runWasm } from "./wasi_min.mjs";

function usage(msg) {
  if (msg) console.error(`selftest: ${msg}`);
  console.error(
    "uso: node tools/sh/wasm_browser/selftest.mjs [--expect \"testo\"] [--preopen <guest>[=<dir>]]... <prog.wasm>",
  );
  process.exit(2);
}

/** Copia ricorsivamente una directory dell'host dentro il VFS (snapshot). */
function copyDir(vfs, hostDir, guestDir) {
  vfs.mkdirp(guestDir);
  for (const name of readdirSync(hostDir)) {
    const h = join(hostDir, name);
    const g = `${guestDir === "/" ? "" : guestDir}/${name}`;
    const st = statSync(h);
    if (st.isDirectory()) {
      copyDir(vfs, h, g);
    } else if (st.isFile()) {
      const r = vfs.createFile(g);
      if (r.errno !== 0) throw new Error(`preopen: impossibile creare '${g}'`);
      const data = readFileSync(h);
      r.node.buf = new Uint8Array(data.length);
      r.node.buf.set(data);
      r.node.size = data.length;
    }
  }
}

const argv = process.argv.slice(2);
let expect = null;
const preopenSpecs = [];
let wasmPath = null;

for (let i = 0; i < argv.length; i++) {
  const a = argv[i];
  if (a === "--expect") {
    expect = argv[++i] ?? usage("--expect vuole un valore");
  } else if (a === "--preopen") {
    preopenSpecs.push(argv[++i] ?? usage("--preopen vuole un valore"));
  } else if (a.startsWith("-")) {
    usage(`opzione sconosciuta: ${a}`);
  } else if (wasmPath === null) {
    wasmPath = a;
  } else {
    usage(`argomento in più: ${a}`);
  }
}
if (!wasmPath) usage("manca il percorso del .wasm");

const vfs = new Vfs();
const preopens = [];
for (const spec of preopenSpecs) {
  const eq = spec.indexOf("=");
  const guest = eq < 0 ? spec : spec.slice(0, eq);
  const host = eq < 0 ? null : spec.slice(eq + 1);
  vfs.mkdirp(guest);
  if (host) copyDir(vfs, resolve(host), guest);
  preopens.push({ guest });
}

const bytes = readFileSync(wasmPath);
const t0 = Date.now();
const res = await runWasm(bytes, { preopens, vfs });
const ms = Date.now() - t0;

if (res.stderr) process.stderr.write(res.stderr);
process.stdout.write(res.stdout);

// STESSA normalizzazione dell'harness (`tools/sh/test_minitests_c99native`, §confronto
// EXPECT): via le sequenze ANSI, trim di ogni riga, righe vuote scartate, righe unite
// con `|`. Se il selftest normalizzasse diversamente dal gate, "PARI" qui non
// significherebbe "PARI" nel gate — e sarebbe un falso verde.
const norm = (s) =>
  s
    .replace(/\r\n/g, "\n")
    .replace(/\x1b\[[0-9;?]*[A-Za-z]/g, "")
    .split("\n")
    .map((l) => l.trim())
    .filter((l) => l.length > 0)
    .join("|");
if (expect !== null) {
  const ok = norm(res.stdout) === norm(expect);
  console.error(`\nselftest: ${ok ? "PARI" : "DIVERSO"} (exit ${res.code}, ${ms} ms)`);
  if (!ok) {
    console.error(`  atteso:   ${JSON.stringify(norm(expect))}`);
    console.error(`  ottenuto: ${JSON.stringify(norm(res.stdout))}`);
  }
  process.exit(ok ? 0 : 1);
}

if (res.code !== 0) {
  console.error(`\nselftest: il programma è uscito con ${res.code} (${ms} ms)`);
  process.exit(1);
}
console.error(`\nselftest: eseguito, nessun confronto (exit 0, ${ms} ms)`);
