// worker.mjs — esegue il modulo wasm32-wasi FUORI dal thread della UI.
//
// PERCHÉ UN WORKER E NON IL THREAD PRINCIPALE. Lo shim (`wasi_min.mjs`) implementa
// `poll_oneoff` su clock con un BUSY-WAIT dichiarato: un browser non ha un
// `nanosleep` sincrono e `Atomics.wait` richiede SharedArrayBuffer + cross-origin
// isolation. Sul thread principale un programma che dorme congelerebbe la pagina
// (pulsante Stop compreso, cioè nessun modo di interromperlo). Nel worker la
// pagina resta viva, l'output arriva in streaming e `worker.terminate()` è lo Stop.
//
// PROTOCOLLO. Il thread UI manda UN messaggio:
//   { type: "run", bytes: ArrayBuffer, args: string[], stdin: string,
//     files: Array<{ path: string, data: ArrayBuffer }>,
//     preopens: string[] }        // guest da montare vuoti, es. ["/tmp"]
// Il worker risponde con:
//   { type: "out"|"err", chunk: Uint8Array }        (streaming)
//   { type: "exit", code: number, files: [...] }    (fine)
//   { type: "fail", message: string }               (errore dello shim/modulo)
//
// NIENTE variabili d'ambiente: argv, stdin e i file sono argomenti espliciti.

import { Vfs } from "./vfs.mjs";
import { createWasi, WasiExit } from "./wasi_min.mjs";

/** Elenca i file regolari del VFS (per il download a fine esecuzione). */
function collectFiles(vfs, dir = vfs.root, prefix = "") {
  const out = [];
  for (const [name, node] of dir.children) {
    const path = `${prefix}/${name}`;
    if (node.type === "dir") out.push(...collectFiles(vfs, node, path));
    else if (node.type === "file") out.push({ path, data: node.buf.slice(0, node.size) });
  }
  return out;
}

self.onmessage = async (ev) => {
  const msg = ev.data;
  if (msg?.type !== "run") return;

  try {
    const vfs = new Vfs();
    for (const guest of msg.preopens ?? []) vfs.mkdirp(guest);
    for (const f of msg.files ?? []) {
      const parent = f.path.slice(0, f.path.lastIndexOf("/")) || "/";
      vfs.mkdirp(parent);
      const r = vfs.createFile(f.path);
      if (r.errno !== 0) throw new Error(`impossibile montare '${f.path}' (errno ${r.errno})`);
      const data = new Uint8Array(f.data);
      r.node.buf = data;
      r.node.size = data.length;
    }

    const wasi = createWasi({
      args: msg.args ?? [],
      stdin: msg.stdin ?? "",
      vfs,
      preopens: (msg.preopens ?? []).map((guest) => ({ guest })),
      onStdout: (chunk) => {
        const c = chunk.slice();
        self.postMessage({ type: "out", chunk: c }, [c.buffer]);
      },
      onStderr: (chunk) => {
        const c = chunk.slice();
        self.postMessage({ type: "err", chunk: c }, [c.buffer]);
      },
    });

    const { instance } = await WebAssembly.instantiate(msg.bytes, {
      wasi_snapshot_preview1: wasi.imports,
    });
    wasi.attach(instance);

    let code = 0;
    try {
      instance.exports._start();
    } catch (ex) {
      if (ex instanceof WasiExit) code = ex.code;
      else throw ex;
    }

    const files = collectFiles(vfs);
    self.postMessage({ type: "exit", code, files });
  } catch (ex) {
    self.postMessage({ type: "fail", message: String(ex && ex.stack ? ex.stack : ex) });
  }
};
