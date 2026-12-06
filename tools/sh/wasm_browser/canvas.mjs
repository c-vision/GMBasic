// canvas.mjs — il present e l'INPUT del profilo wasm (`--ui canvas`) nel browser.
//
// PERCHÉ ESISTE. Il modulo wasm non sa cosa sia un canvas né un evento DOM: importa
// poche funzioni (`gmbui.*`) e delega a chi lo ospita. Nel browser il padrone è questa
// pagina; in Node (gate) è `wasm_run.mjs`, che fornisce la stessa superficie con un
// checksum. Le due misure devono coincidere: è il confronto che dimostra che il frame
// che il browser dipinge è quello che il programma ha disegnato.
//
// NESSUN DISEGNO QUI. La pagina grafica è già rasterizzata in memoria dal runtime
// (`g_gfx.pages[]`, uint32 0x00RRGGBB); questo file la COPIA in un ImageData e la
// dipinge. Nessuna primitiva BASIC reinventata in JS, nessuna conversione di coordinate.
//
// FORMATO. I pixel sono 0x00RRGGBB (alpha 0: serve solo RGB). `ImageData` vuole
// RGBA con alpha: si scambia R/B rispetto al byte order little-endian e si forza 255.
//
// INPUT (F12 passo B2). Il Worker esegue il wasm in modo SINCRONO: dentro una chiamata
// wasm non c'è modo di fargli leggere un `postMessage`. Il thread UI e il worker
// condividono quindi una `SharedArrayBuffer` (serve la cross-origin isolation che
// `serve.mjs` garantisce con COOP/COEP): il thread UI scrive i tasti/mouse in un
// anello, il wasm li drena con `poll_key`/`poll_mouse` quando il runtime polla. Gli
// eventi NON diventano task GPM qui: entrano nella stessa coda che su SDL riempie il
// pump nativo, e il dispatch (ON KEY ecc.) resta quello del runtime.

/** FNV-1a a 32 bit — identico a `wasm_run.mjs`: è la firma del frame. */
export function fnv1a(bytes) {
  let h = 0x811c9dc5;
  for (let k = 0; k < bytes.length; k++) {
    h ^= bytes[k];
    h = Math.imul(h, 0x01000193) >>> 0;
  }
  return h >>> 0;
}

/** Dimensioni dell'anello dell'host, condivise con `index.html` (produttore). */
export const HOST = {
  CTL_I32: 8, // WAKE, KHEAD, KTAIL, MHEAD, MTAIL, QUIT, liberi
  KEY_BYTES: 4096, // record: 1 byte di lunghezza + byte UTF-8
  MOUSE_EVENTS: 256, // 5 int32 per evento: type, x, y, button, wheel
};

/** SAB dell'host: 8 int32 + anello tasti + anello mouse. */
export function hostLayout(ctl, key, mouse) {
  return { ctl, key, mouse };
}

/**
 * Costruisce gli import `gmbui`.
 * @param {() => WebAssembly.Memory | null} getMemory memoria del modulo (lazy: esiste
 *        solo dopo `instantiate`, ma gli import vengono chiamati a runtime).
 * @param {(frame: {w:number,h:number,sum:string,bytes:Uint8Array}) => void} onFrame
 *        riceve una vista sui pixel della pagina: chi la trattiene DEVE copiarla.
 * @param {{ctl: Int32Array, key: Uint8Array, mouse: Int32Array}|null} host
 *        anello condiviso con il thread UI (null = nessun input, pagina non isolata).
 */
export function makeUiImports(getMemory, onFrame, host = null) {
  return {
    present(ptr, w, h) {
      const mem = getMemory();
      const n = w * h * 4;
      if (!mem || n <= 0) return;
      const bytes = new Uint8Array(mem.buffer, ptr >>> 0, n);
      onFrame({ w, h, sum: fnv1a(bytes).toString(16).padStart(8, "0"), bytes });
    },
    should_quit() {
      // La pagina non ha un "chiudi": lo Stop è `worker.terminate()`. Un programma che
      // chiede la chiusura riceve 0 (nessuna richiesta), come la superficie di Node.
      return 0;
    },
    /**
     * Un tasto dalla coda dell'host (record: len + byte). Ritorna la lunghezza scritta
     * in `out` (NUL-terminata), 0 se la coda è vuota.
     */
    poll_key(out, cap) {
      if (!host || cap <= 1) return 0;
      const { ctl, key } = host;
      const head = Atomics.load(ctl, 1);
      const tail = Atomics.load(ctl, 2);
      if (head === tail) return 0;
      const mem = getMemory();
      if (!mem) return 0;
      const size = key.length;
      const len = key[head % size];
      const n = Math.min(len, cap - 1);
      const dst = new Uint8Array(mem.buffer, out >>> 0, n + 1);
      for (let i = 0; i < n; i++) dst[i] = key[(head + 1 + i) % size];
      dst[n] = 0;
      Atomics.store(ctl, 1, head + 1 + len);
      return n;
    },
    /** Un evento mouse: 5 int32 (type, x, y, button, wheel). 1 = scritto. */
    poll_mouse(out) {
      if (!host) return 0;
      const { ctl, mouse } = host;
      const head = Atomics.load(ctl, 3);
      const tail = Atomics.load(ctl, 4);
      if (head === tail) return 0;
      const mem = getMemory();
      if (!mem) return 0;
      const slots = Math.floor(mouse.length / 5);
      const base = (head % slots) * 5;
      const dv = new DataView(mem.buffer, out >>> 0, 20);
      for (let i = 0; i < 5; i++) dv.setInt32(i * 4, mouse[base + i], true);
      Atomics.store(ctl, 3, head + 1);
      return 1;
    },
  };
}

/** Dipinge un frame su un <canvas>, ridimensionandolo se la pagina cambia misura. */
export function paintFrame(canvas, frame) {
  if (canvas.width !== frame.w || canvas.height !== frame.h) {
    canvas.width = frame.w;
    canvas.height = frame.h;
  }
  const ctx = canvas.getContext("2d", { alpha: false });
  if (!ctx) return false;
  const img = ctx.createImageData(frame.w, frame.h);
  const dst = img.data;
  const dv = new DataView(frame.bytes.buffer, frame.bytes.byteOffset, frame.bytes.byteLength);
  for (let i = 0, j = 0; i < frame.w * frame.h; i++, j += 4) {
    const c = dv.getUint32(i * 4, true);
    dst[j] = (c >> 16) & 255; // R
    dst[j + 1] = (c >> 8) & 255; // G
    dst[j + 2] = c & 255; // B
    dst[j + 3] = 255; // alpha: la pagina è opaca
  }
  ctx.putImageData(img, 0, 0);
  return true;
}
