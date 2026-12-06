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
//     hostSab: SharedArrayBuffer|null,  // anello input (F12 passo B2)
//     preopens: string[] }        // guest da montare vuoti, es. ["/tmp"]
// Il worker risponde con:
//   { type: "out"|"err", chunk: Uint8Array }        (streaming)
//   { type: "frame", w, h, sum, px }                (un frame grafico; px trasferito)
//   { type: "audio", frames, pcm }                  (un blocco PCM; pcm trasferito)
//   { type: "exit", code: number, files: [...] }    (fine)
//   { type: "fail", message: string }               (errore dello shim/modulo)
//
// AUDIO (F12 passo D). Se il modulo importa `gmbau` (build `--ui canvas`), qui si
// fornisce `push`: il runtime consegna il PCM ai confini di frame e ogni blocco
// diventa un messaggio `audio` col buffer copiato (la memoria wasm cambia al
// blocco dopo). La pagina lo accoda sull'`AudioContext` (`audio.mjs`). L'ultimo
// flush lo fa il programma stesso (`atexit` nel `main` emesso) PRIMA di uscire:
// quindi i blocchi finali arrivano prima del messaggio `exit`.
//
// CANVAS (F12 passo B). Se il modulo importa `gmbui` (build `--ui canvas`), qui si
// forniscono `present`/`should_quit` e (`hostSab` presente) `poll_key`/`poll_mouse`:
// ogni present diventa un messaggio `frame` col framebuffer copiato (il buffer del
// wasm cambia al frame dopo) e il checksum FNV-1a del frame. Il thread UI dipinge
// l'ULTIMO frame ricevuto (latest-wins).
//
// INPUT E RITMO (B2). Il wasm gira in modo sincrono, quindi gli eventi DOM non
// possono arrivare per `postMessage` finché la chiamata wasm non ritorna: passano da
// una `SharedArrayBuffer` (anello scritto dal thread UI, drenato da `poll_key`/
// `poll_mouse`) e la stessa SAB serve l'attesa di `poll_oneoff` (`Atomics.wait`), così
// `SLEEP`/`DOEVENTS` non bruciano un core. Senza SAB (pagina non isolata) restano
// il busy-wait dichiarato e nessun input. Vedi `canvas.mjs`.
//
// NIENTE variabili d'ambiente: argv, stdin e i file sono argomenti espliciti.

import { Vfs } from "./vfs.mjs";
import { createWasi, WasiExit } from "./wasi_min.mjs";
import { makeUiImports, HOST } from "./canvas.mjs";
import { makeAudioImports } from "./audio.mjs";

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

    // Pacing senza busy-wait (F12 passo B2): con SharedArrayBuffer disponibile
    // (pagina cross-origin isolated) l'attesa di `poll_oneoff` diventa un
    // `Atomics.wait` con timeout, quindi un `SLEEP`-`DOEVENTS` non brucia un core.
    // Senza SAB resta il busy-wait dichiarato dello shim. La STESSA SAB è l'anello
    // dell'input: sveglia e dati stanno in un solo blocco condiviso.
    let host = null;
    if (msg.hostSab instanceof SharedArrayBuffer) {
      const ctl = new Int32Array(msg.hostSab, 0, HOST.CTL_I32);
      const key = new Uint8Array(msg.hostSab, 64, HOST.KEY_BYTES);
      const mouse = new Int32Array(msg.hostSab, 64 + HOST.KEY_BYTES, HOST.MOUSE_EVENTS * 5);
      host = { ctl, key, mouse };
    }

    const wasi = createWasi({
      args: msg.args ?? [],
      stdin: msg.stdin ?? "",
      vfs,
      preopens: (msg.preopens ?? []).map((guest) => ({ guest })),
      sleeper: host ? host.ctl : null,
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
      gmbui: makeUiImports(
        () => instance?.exports?.memory ?? null,
        (frame) => {
          // COPIA: `frame.bytes` è una vista sulla memoria wasm, che il frame dopo
          // riscrive. Il trasferimento evita una seconda copia sul posto.
          const px = frame.bytes.slice();
          self.postMessage({ type: "frame", w: frame.w, h: frame.h, sum: frame.sum, px }, [px.buffer]);
        },
        host,
      ),
      gmbau: makeAudioImports(
        () => instance?.exports?.memory ?? null,
        (frames, pcm) => {
          // Stessa regola dei frame: `pcm` è una copia già indipendente, si trasferisce.
          self.postMessage({ type: "audio", frames, pcm }, [pcm.buffer]);
        },
      ),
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
