// audio.mjs — l'AUDIO del profilo wasm `--ui canvas` (F12 passo D).
//
// PERCHÉ ESISTE. Il runtime C non ha un device audio in wasm (il `dlopen` di
// SDL2_mixer dà NULL): la sintesi avviene lo stesso, con lo stesso
// `gmb_synth_render` del nativo, ma i campioni li deve prendere qualcuno. Il
// modulo li consegna all'import `gmbau.push` a ogni confine di frame (vedi
// `GMBasic/native/gmb_runtime_c/src/gmb_audio_wasm.c`); qui c'è il lato host:
// nel browser un `AudioContext`, in Node (`wasm_run.mjs`) un contatore con
// checksum, come per i frame del canvas.
//
// NESSUN SUONO SINTETIZZATO QUI. I campioni sono già PCM S16 stereo a 44100 Hz
// interleaved: questo file li converte in float e li accoda. Una sola sintesi
// (quella C), nessuna seconda implementazione in JavaScript.
//
// IL TEMPO. I blocchi arrivano a ~60 Hz, ognuno con i campioni del tempo reale
// trascorso. Si programmano sul `currentTime` del contesto con un piccolo
// margine (50 ms): se la coda si svuota (un frame lungo, la scheda in
// background) si riparte da `now + 50 ms` e si conta un underrun, invece di
// accumulare un ritardo che crescerebbe per sempre.
//
// AUTOPLAY. Un `AudioContext` creato fuori da un gesto dell'utente parte
// sospeso. `arm()` va chiamata nel click su Run (gesto vero); `push()` crea il
// contesto come ripiego e, se è sospeso, aspetta il primo gesto: si dichiara nel
// log, non si finge audio.

/** Import `gmbau` per il Worker: copia il PCM (la memoria wasm cambia al blocco dopo). */
export function makeAudioImports(getMemory, onBlock) {
  return {
    push(ptr, frames) {
      const mem = getMemory();
      if (!mem || frames <= 0) return;
      const bytes = new Uint8Array(mem.buffer, ptr >>> 0, frames * 4);
      onBlock(frames, bytes.slice()); // trasferita dal chiamante
    },
  };
}

/**
 * Il sink audio della pagina: contesto, coda e riepilogo.
 * @param {(text: string) => void} log una riga nel log della pagina
 */
export function createAudioSink(log = () => {}) {
  let ctx = null;
  let next = 0; // prossimo istante di partenza (s)
  let blocks = 0;
  let frames = 0;
  let peak = 0; // |campione| massimo, 0..32767
  let under = 0; // ripartenze da coda vuota
  let logged = false;

  function ensureContext() {
    if (ctx) return ctx;
    const AC = globalThis.AudioContext || globalThis.webkitAudioContext;
    if (!AC) {
      log("[audio] AudioContext assente in questo host: audio muto\n");
      return null;
    }
    try {
      ctx = new AC({ sampleRate: 44100 });
    } catch {
      try {
        ctx = new AC();
      } catch {
        ctx = null;
      }
    }
    if (!ctx) {
      log("[audio] AudioContext non creabile: audio muto\n");
      return null;
    }
    if (ctx.state === "suspended") {
      log("[audio] contesto sospeso: riprende al primo gesto (click/tasto)\n");
      const resume = () => {
        if (ctx) ctx.resume().catch(() => {});
        globalThis.removeEventListener?.("pointerdown", resume);
        globalThis.removeEventListener?.("keydown", resume);
      };
      globalThis.addEventListener?.("pointerdown", resume, { once: true });
      globalThis.addEventListener?.("keydown", resume, { once: true });
    }
    if (!logged) {
      logged = true;
      log(`[audio] contesto ${ctx.sampleRate} Hz\n`);
    }
    return ctx;
  }

  return {
    /** Crea il contesto DENTRO il gesto dell'utente (click su Run). */
    arm() {
      ensureContext();
    },

    /** Un blocco PCM S16 stereo interleaved (frames × 2 campioni). */
    push(n, pcm) {
      if (!(n > 0) || !pcm) return;
      const c = ensureContext();
      if (!c) return;
      const view = new Int16Array(pcm.buffer, pcm.byteOffset, n * 2);
      for (let i = 0; i < view.length; i++) {
        const a = view[i] < 0 ? -view[i] : view[i];
        if (a > peak) peak = a;
      }
      const buf = c.createBuffer(2, n, 44100);
      const l = buf.getChannelData(0);
      const r = buf.getChannelData(1);
      for (let i = 0; i < n; i++) {
        l[i] = view[i * 2] / 32768;
        r[i] = view[i * 2 + 1] / 32768;
      }
      const src = c.createBufferSource();
      src.buffer = buf;
      src.connect(c.destination);
      const now = c.currentTime;
      if (next === 0 || next < now + 0.02) {
        if (next !== 0) under += 1;
        next = now + 0.05;
      }
      try {
        src.start(next);
      } catch {
        return; // contesto chiuso: il prossimo run ne crea uno nuovo
      }
      next += n / 44100;
      blocks += 1;
      frames += n;
    },

    /** Riga di riepilogo nel log (solo se è arrivato audio). Una volta per run. */
    finish() {
      if (blocks > 0) {
        log(`[audio] tot blocks=${blocks} frames=${frames} peak=${peak} under=${under}\n`);
        blocks = 0;
        frames = 0;
        peak = 0;
        under = 0;
        next = 0;
      }
    },

    /** Nuovo run: chiude il contesto precedente (audio ancora in coda compreso). */
    reset() {
      if (ctx) {
        try {
          ctx.close();
        } catch {
          /* già chiuso */
        }
      }
      ctx = null;
      next = 0;
      blocks = 0;
      frames = 0;
      peak = 0;
      under = 0;
      logged = false;
    },

    /** Stop: ferma anche l'audio già accodato. */
    close() {
      if (ctx) {
        try {
          ctx.close();
        } catch {
          /* già chiuso */
        }
      }
      ctx = null;
    },
  };
}
