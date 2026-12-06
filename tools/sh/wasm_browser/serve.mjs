// serve.mjs — server statico MINIMO per la pagina del browser.
//
// PERCHÉ ESISTE. `index.html` carica moduli ES (`worker.mjs`, `wasi_min.mjs`,
// `vfs.mjs`): da `file://` il browser li rifiuta per policy CORS. Serve quindi
// un'origine HTTP. Non c'è nulla di più: nessun bundler, nessuna dipendenza,
// nessun build step.
//
// PERCHÉ LE INTESTAZIONI COOP/COEP. Non sono necessarie oggi (il profilo non usa
// thread né SharedArrayBuffer), ma sono innocue e rendono la pagina già pronta se
// in futuro un programma volesse `Atomics.wait` invece del busy-wait dichiarato
// in `wasi_min.mjs`.
//
// Uso: node tools/sh/wasm_browser/serve.mjs [--port 8787] [--mount /samples=<dir>]...
//      poi aprire http://localhost:8787/
//
// `--mount` monta una directory ESTERNA sotto un prefisso URL. Serve per servire
// artefatti di build (i `.wasm` prodotti in una workdir) senza copiarli dentro
// `tools/`: nel repo non entra nessun binario.

import { createServer } from "node:http";
import { createReadStream, statSync } from "node:fs";
import { extname, join, normalize, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = resolve(fileURLToPath(new URL(".", import.meta.url)));

const MIME = {
  ".html": "text/html; charset=utf-8",
  ".mjs": "text/javascript; charset=utf-8",
  ".js": "text/javascript; charset=utf-8",
  ".wasm": "application/wasm",
  ".json": "application/json; charset=utf-8",
  ".css": "text/css; charset=utf-8",
  ".map": "application/json; charset=utf-8",
};

let port = 8787;
const mounts = []; // { prefix, dir }
const argv = process.argv.slice(2);
for (let i = 0; i < argv.length; i++) {
  if (argv[i] === "--port") port = Number(argv[++i]);
  else if (argv[i] === "--mount") {
    const spec = argv[++i] ?? "";
    const eq = spec.indexOf("=");
    if (eq <= 0) {
      console.error(`serve: --mount vuole <prefisso>=<dir>, ricevuto '${spec}'`);
      process.exit(2);
    }
    let prefix = spec.slice(0, eq);
    if (!prefix.startsWith("/")) prefix = "/" + prefix;
    mounts.push({ prefix: prefix.replace(/\/$/, ""), dir: resolve(spec.slice(eq + 1)) });
  } else if (argv[i] === "-h" || argv[i] === "--help") {
    console.log("uso: node tools/sh/wasm_browser/serve.mjs [--port 8787] [--mount /samples=<dir>]...");
    process.exit(0);
  } else {
    console.error(`serve: argomento sconosciuto '${argv[i]}'`);
    process.exit(2);
  }
}

/** Risolve un percorso URL in un percorso assoluto dell'host, o null. */
function resolvePath(rel) {
  for (const m of mounts) {
    if (rel === m.prefix || rel.startsWith(m.prefix + "/")) {
      const sub = rel.slice(m.prefix.length) || "/";
      const abs = normalize(join(m.dir, sub));
      return abs.startsWith(m.dir) ? abs : null;
    }
  }
  const abs = normalize(join(ROOT, rel));
  return abs.startsWith(ROOT) ? abs : null;
}


const server = createServer((req, res) => {
  const url = new URL(req.url, "http://localhost");
  let rel = decodeURIComponent(url.pathname);
  if (rel === "/" || rel === "") rel = "/index.html";

  // niente traversal: il percorso risolto deve restare dentro la radice scelta
  const abs = resolvePath(rel);
  if (!abs) {
    res.writeHead(403).end("forbidden");
    return;
  }

  let st;
  try {
    st = statSync(abs);
  } catch {
    res.writeHead(404, { "content-type": "text/plain; charset=utf-8" }).end(`404 ${rel}`);
    return;
  }
  if (st.isDirectory()) {
    res.writeHead(302, { location: rel.replace(/\/?$/, "/") + "index.html" }).end();
    return;
  }

  const headers = {
    "content-type": MIME[extname(abs).toLowerCase()] ?? "application/octet-stream",
    "content-length": st.size,
    "cache-control": "no-store",
    "cross-origin-opener-policy": "same-origin",
    "cross-origin-embedder-policy": "require-corp",
    "cross-origin-resource-policy": "same-origin",
  };
  res.writeHead(200, headers);
  if (req.method === "HEAD") {
    res.end();
    return;
  }
  createReadStream(abs).pipe(res);
});

server.listen(port, "127.0.0.1", () => {
  console.log(`GMBASIC wasm browser: http://localhost:${port}/`);
  console.log(`radice servita: ${ROOT}`);
  console.log("Ctrl-C per fermare.");
});
