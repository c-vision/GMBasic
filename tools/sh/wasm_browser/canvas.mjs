// canvas.mjs — il present del profilo wasm (`--ui canvas`) su un <canvas> 2D.
//
// PERCHÉ ESISTE. Il modulo wasm non sa cosa sia un canvas: importa due funzioni
// (`gmbui.present`, `gmbui.should_quit`) e delega a chi lo ospita. Nel browser il
// padrone è questa pagina; in Node (gate A) è `wasm_run.mjs`, che fornisce la stessa
// superficie con un checksum. Le due misure devono coincidere: è il confronto che
// dimostra che il frame che il browser dipinge è quello che il programma ha disegnato.
//
// NESSUN DISEGNO QUI. La pagina grafica è già rasterizzata in memoria dal runtime
// (`g_gfx.pages[]`, uint32 0x00RRGGBB); questo file la COPIA in un ImageData e la
// dipinge. Nessuna primitiva BASIC reinventata in JS, nessuna conversione di coordinate.
//
// FORMATO. I pixel sono 0x00RRGGBB (alpha 0: serve solo RGB). `ImageData` vuole
// RGBA con alpha: si scambia R/B rispetto al byte order little-endian e si forza 255.

/** FNV-1a a 32 bit — identico a `wasm_run.mjs`: è la firma del frame. */
export function fnv1a(bytes) {
  let h = 0x811c9dc5;
  for (let k = 0; k < bytes.length; k++) {
    h ^= bytes[k];
    h = Math.imul(h, 0x01000193) >>> 0;
  }
  return h >>> 0;
}

/**
 * Costruisce gli import `gmbui`.
 * @param {() => WebAssembly.Memory | null} getMemory memoria del modulo (lazy: esiste
 *        solo dopo `instantiate`, ma `present` viene chiamato a runtime).
 * @param {(frame: {w:number,h:number,sum:string,bytes:Uint8Array}) => void} onFrame
 *        riceve una vista sui pixel della pagina: chi la trattiene DEVE copiarla.
 */
export function makeUiImports(getMemory, onFrame) {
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
