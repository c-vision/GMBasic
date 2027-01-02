// wasi_min.mjs — implementazione MINIMA di WASI preview1 per il browser.
//
// PERCHÉ ESISTE. Il profilo wasm32-wasi di GMBASIC importa SOLO
// `wasi_snapshot_preview1` (26 funzioni, misurate sul modulo reale: nessun
// thread, nessuna memoria condivisa, nessun socket). `node:wasi` non esiste in
// un browser, quindi le 26 funzioni sono reimplementate qui sopra il VFS in
// memoria (`vfs.mjs`) e le API del browser. È l'UNICA implementazione: la
// usano la UI (`index.html`) e il test automatico (`selftest.mjs`), così ciò che
// si valida da riga di comando è esattamente ciò che gira nella pagina.
//
// PERIMETRO — cosa questo shim NON fa (dichiarato, non aggirato):
//   * niente file system dell'utente: i preopen montano alberi in memoria (o
//     file caricati a mano dalla pagina);
//   * niente socket, niente fork/exec: il profilo non li importa;
//   * `poll_oneoff` su clock dorme in `Atomics.wait` quando il chiamante fornisce
//     un `sleeper` (Int32Array su SharedArrayBuffer, cioè pagina cross-origin
//     isolated: `serve.mjs` manda COOP/COEP). Senza, resta il BUSY-WAIT
//     dichiarato: accettabile perché l'esecuzione avviene in un Web Worker
//     (`worker.mjs`), non nel thread della UI — la pagina resta viva e il
//     pulsante Stop termina il worker — ma occupa un core per tutta l'attesa.
//   * niente `random_get`: il modulo non lo importa (misurato). Se un domani lo
//     chiedesse, va aggiunto qui con `crypto.getRandomValues`, non lasciato
//     cadere in silenzio.
//
// NIENTE variabili d'ambiente (AGENTS, regola primaria): `environ_*` risponde
// vuoto per scelta, e ogni parametro è un argomento esplicito dell'API.

import { Vfs, E, T, normPath, joinPath, parentOf, baseOf, writeAt, readAt, truncate } from "./vfs.mjs";

/** Codici di clock di WASI preview1. */
const CLOCK = { REALTIME: 0, MONOTONIC: 1, PROCESS_CPUTIME: 2, THREAD_CPUTIME: 3 };

/** Tutti i diritti: il profilo non ha permessi e wasi-libc li verifica. */
const RIGHTS_ALL = 0xffffffffffffffffn;

/** Uscita richiesta dal programma (`proc_exit`). */
export class WasiExit extends Error {
  constructor(code) {
    super(`proc_exit(${code})`);
    this.name = "WasiExit";
    this.code = code;
  }
}

/** Errore interno dello shim (bug dello shim, non del programma). */
export class WasiTrap extends Error {
  constructor(msg) {
    super(msg);
    this.name = "WasiTrap";
  }
}

function nowMs() {
  return typeof performance !== "undefined" && performance.now ? performance.now() : Date.now();
}

/**
 * Crea un'istanza WASI.
 *
 * @param {object} o
 * @param {string[]} [o.args]            argv (argv[0] = nome del programma)
 * @param {Array<{guest:string, vfs?:Vfs, path?:string}>} [o.preopens]
 *        ogni voce monta una directory del VFS in `guest`
 * @param {Uint8Array|string} [o.stdin]  byte disponibili su fd 0
 * @param {(chunk:Uint8Array)=>void} [o.onStdout]
 * @param {(chunk:Uint8Array)=>void} [o.onStderr]
 */
export function createWasi(o = {}) {
  const args = ["prog", ...(o.args ?? [])];
  const preopens = o.preopens ?? [];
  const onStdout = o.onStdout ?? (() => {});
  const onStderr = o.onStderr ?? (() => {});
  // Attesa su SharedArrayBuffer. Senza, `poll_oneoff` resta il busy-wait
  // dichiarato (pagina non cross-origin isolated). Con, la attesa è un
  // `Atomics.wait` con timeout: il worker si ferma davvero (0% CPU) e il
  // thread UI continua a dipingere. Vedi §B2 della guida.
  const sleeper = o.sleeper ?? null;

  const vfs = o.vfs ?? new Vfs();
  let memory = null;

  /** Tabella fd: 0/1/2 stdio, poi i preopen, poi i file aperti. */
  const fds = new Map();
  let nextFd = 3;

  for (const p of preopens) {
    const guest = normPath(p.guest);
    const src = p.vfs ?? vfs;
    vfs.mkdirp(guest);
    // `path` assente = directory VUOTA nel VFS corrente (il caso normale: `/tmp`
    // scrivibile che non deve vedere né toccare niente dell'host). Trapiantare
    // il root del VFS dentro `/tmp` creerebbe un ciclo — ed è quello che faceva
    // la prima versione.
    if (p.path != null) {
      const node = src.lookup(p.path);
      if (!node) throw new WasiTrap(`preopen: '${p.path}' non esiste nel VFS`);
      if (node.type !== "dir") throw new WasiTrap(`preopen: '${p.path}' non è una directory`);
      vfs.lookup(guest).children = node.children;
    }
    fds.set(nextFd++, { kind: "preopen", guest, dir: vfs.lookup(guest) });
  }

  let stdinPos = 0;
  const stdinBytes =
    o.stdin == null
      ? new Uint8Array(0)
      : typeof o.stdin === "string"
        ? new TextEncoder().encode(o.stdin)
        : o.stdin;

  fds.set(0, { kind: "stdin" });
  fds.set(1, { kind: "stdout" });
  fds.set(2, { kind: "stderr" });

  // ---- accesso alla memoria del modulo -------------------------------------
  const u8 = () => new Uint8Array(memory.buffer);
  const dv = () => new DataView(memory.buffer);
  const u32 = (p) => dv().getUint32(p, true);
  const setU32 = (p, v) => dv().setUint32(p, v >>> 0, true);
  const setU16 = (p, v) => dv().setUint16(p, v & 0xffff, true);
  const setU64 = (p, v) => dv().setBigUint64(p, BigInt(v) & 0xffffffffffffffffn, true);
  const setU8 = (p, v) => dv().setUint8(p, v & 0xff);
  const readStr = (p, len) => new TextDecoder("utf-8").decode(u8().subarray(p, p + len));

  /** Percorso guest assoluto del fd (preopen o file aperto). */
  function fdBase(entry) {
    if (entry.kind === "preopen") return entry.guest;
    if (entry.kind === "file") return entry.dirPath;
    return "/";
  }

  function fdstat(buf, type, flags) {
    setU8(buf, type);
    setU16(buf + 2, flags ?? 0);
    setU64(buf + 8, RIGHTS_ALL);
    setU64(buf + 16, RIGHTS_ALL);
  }

  function filestat(buf, node) {
    const type = node == null ? T.UNKNOWN : node.type === "dir" ? T.DIR : node.type === "link" ? T.LINK : T.FILE;
    setU64(buf, 1); // dev
    setU64(buf + 8, node?.ino ?? 0);
    setU8(buf + 16, type);
    setU64(buf + 24, node?.nlink ?? 1);
    setU64(buf + 32, node?.type === "file" ? node.size : 0);
    const at = BigInt(Math.round((node?.atime ?? Date.now()) * 1e6));
    const mt = BigInt(Math.round((node?.mtime ?? Date.now()) * 1e6));
    setU64(buf + 40, at);
    setU64(buf + 48, mt);
    setU64(buf + 56, mt);
  }

  /** Scrive su un fd di output rispettando la decodifica UTF-8 fatta dal chiamante. */
  function writeFd(entry, bytes) {
    if (entry.kind === "stdout") onStdout(bytes);
    else if (entry.kind === "stderr") onStderr(bytes);
    else if (entry.kind === "file") {
      const node = entry.node;
      if (entry.append) entry.pos = node.size;
      writeAt(node, entry.pos, bytes);
      entry.pos += bytes.length;
    }
  }

  // ---- le 26 funzioni ------------------------------------------------------

  const imports = {
    args_sizes_get(argc, bufSize) {
      setU32(argc, args.length);
      let n = 0;
      for (const a of args) n += new TextEncoder().encode(a).length + 1;
      setU32(bufSize, n);
      return 0;
    },

    args_get(argv, argvBuf) {
      let off = argvBuf;
      const enc = new TextEncoder();
      for (let i = 0; i < args.length; i++) {
        setU32(argv + i * 4, off);
        const b = enc.encode(args[i]);
        u8().set(b, off);
        u8()[off + b.length] = 0;
        off += b.length + 1;
      }
      return 0;
    },

    environ_sizes_get(count, bufSize) {
      setU32(count, 0);
      setU32(bufSize, 0);
      return 0;
    },

    environ_get() {
      return 0;
    },

    clock_time_get(id, _precision, out) {
      let ns;
      if (id === CLOCK.REALTIME) ns = BigInt(Date.now()) * 1000000n;
      else if (id === CLOCK.MONOTONIC) ns = BigInt(Math.round(nowMs() * 1e6));
      else ns = 0n; // cputime: il profilo non lo misura, 0 è la risposta onesta
      setU64(out, ns);
      return 0;
    },

    fd_fdstat_get(fd, buf) {
      const e = fds.get(fd);
      if (!e) return E.BADF;
      if (e.kind === "file") {
        fdstat(buf, e.node.type === "dir" ? T.DIR : T.FILE, e.fdflags);
      } else if (e.kind === "preopen") {
        fdstat(buf, T.DIR, 0);
      } else {
        fdstat(buf, T.CHAR, 0);
      }
      return 0;
    },

    fd_fdstat_set_flags(fd, flags) {
      const e = fds.get(fd);
      if (!e) return E.BADF;
      // wasi-libc lo usa per O_NONBLOCK: qui non esiste attesa bloccante su fd,
      // quindi si registra il flag e si accetta (nessun effetto da simulare).
      e.fdflags = flags;
      if (e.kind === "file") e.append = (flags & 1) !== 0;
      return 0;
    },

    fd_filestat_get(fd, buf) {
      const e = fds.get(fd);
      if (!e) return E.BADF;
      if (e.kind === "file") filestat(buf, e.node);
      else if (e.kind === "preopen") filestat(buf, e.dir);
      else filestat(buf, null);
      return 0;
    },

    fd_filestat_set_size(fd, size) {
      const e = fds.get(fd);
      if (!e) return E.BADF;
      if (e.kind !== "file") return E.INVAL;
      truncate(e.node, Number(size));
      if (e.pos > e.node.size) e.pos = e.node.size;
      return 0;
    },

    fd_prestat_get(fd, buf) {
      const e = fds.get(fd);
      if (!e || e.kind !== "preopen") return E.BADF;
      setU8(buf, 0); // tag 0 = dir
      setU32(buf + 4, new TextEncoder().encode(e.guest).length);
      return 0;
    },

    fd_prestat_dir_name(fd, path, len) {
      const e = fds.get(fd);
      if (!e || e.kind !== "preopen") return E.BADF;
      const b = new TextEncoder().encode(e.guest);
      if (b.length > len) return E.NAMETOOLONG;
      u8().set(b, path);
      return 0;
    },

    fd_read(fd, iovs, iovsLen, nreadOut) {
      const e = fds.get(fd);
      if (!e) return E.BADF;
      if (e.kind === "file" && e.node.type === "dir") return E.ISDIR;
      let total = 0;
      for (let i = 0; i < iovsLen; i++) {
        const buf = u32(iovs + i * 8);
        const len = u32(iovs + i * 8 + 4);
        let chunk;
        if (e.kind === "stdin") {
          chunk = stdinBytes.subarray(stdinPos, Math.min(stdinBytes.length, stdinPos + len));
          stdinPos += chunk.length;
        } else if (e.kind === "file") {
          chunk = readAt(e.node, e.pos, len);
          e.pos += chunk.length;
        } else {
          chunk = new Uint8Array(0);
        }
        if (chunk.length) u8().set(chunk, buf);
        total += chunk.length;
        if (chunk.length < len) break; // EOF: una lettura corta termina il vettore
      }
      setU32(nreadOut, total);
      return 0;
    },

    fd_write(fd, iovs, iovsLen, nwrittenOut) {
      const e = fds.get(fd);
      if (!e) return E.BADF;
      let total = 0;
      for (let i = 0; i < iovsLen; i++) {
        const buf = u32(iovs + i * 8);
        const len = u32(iovs + i * 8 + 4);
        const bytes = u8().slice(buf, buf + len);
        writeFd(e, bytes);
        total += len;
      }
      setU32(nwrittenOut, total);
      return 0;
    },

    fd_pread(fd, iovs, iovsLen, offset, nreadOut) {
      const e = fds.get(fd);
      if (!e) return E.BADF;
      if (e.kind !== "file") return E.BADF;
      if (e.node.type === "dir") return E.ISDIR;
      let pos = Number(offset);
      let total = 0;
      for (let i = 0; i < iovsLen; i++) {
        const buf = u32(iovs + i * 8);
        const len = u32(iovs + i * 8 + 4);
        const chunk = readAt(e.node, pos, len);
        if (chunk.length) u8().set(chunk, buf);
        total += chunk.length;
        pos += chunk.length;
        if (chunk.length < len) break;
      }
      setU32(nreadOut, total);
      return 0;
    },

    fd_pwrite(fd, iovs, iovsLen, offset, nwrittenOut) {
      const e = fds.get(fd);
      if (!e) return E.BADF;
      if (e.kind !== "file") return E.BADF;
      if (e.node.type === "dir") return E.ISDIR;
      let pos = Number(offset);
      let total = 0;
      for (let i = 0; i < iovsLen; i++) {
        const buf = u32(iovs + i * 8);
        const len = u32(iovs + i * 8 + 4);
        const bytes = u8().slice(buf, buf + len);
        writeAt(e.node, pos, bytes);
        pos += bytes.length;
        total += bytes.length;
      }
      setU32(nwrittenOut, total);
      return 0;
    },

    fd_readdir(fd, buf, bufLen, cookie, bufusedOut) {
      const e = fds.get(fd);
      if (!e) return E.BADF;
      let dir = null;
      if (e.kind === "preopen") dir = e.dir;
      else if (e.kind === "file" && e.node.type === "dir") dir = e.node;
      if (!dir || dir.type !== "dir") return E.NOTDIR;
      const entries = [...dir.children.entries()];
      const enc = new TextEncoder();
      let used = 0;
      for (let i = Number(cookie); i < entries.length; i++) {
        const [name, node] = entries[i];
        const nb = enc.encode(name);
        const rec = new Uint8Array(24 + nb.length);
        const rdv = new DataView(rec.buffer);
        rdv.setBigUint64(0, BigInt(i + 1), true);
        rdv.setBigUint64(8, BigInt(node.ino ?? 0), true);
        rdv.setUint32(16, nb.length, true);
        rec[20] = node.type === "dir" ? T.DIR : node.type === "link" ? T.LINK : T.FILE;
        rec.set(nb, 24);
        const room = bufLen - used;
        if (room <= 0) break;
        const take = Math.min(room, rec.length);
        u8().set(rec.subarray(0, take), buf + used);
        used += take;
        if (take < rec.length) break;
      }
      setU32(bufusedOut, used);
      return 0;
    },

    fd_tell(fd, out) {
      const e = fds.get(fd);
      if (!e) return E.BADF;
      if (e.kind !== "file") return E.BADF;
      setU64(out, BigInt(e.pos));
      return 0;
    },

    fd_seek(fd, offset, whence, out) {
      const e = fds.get(fd);
      if (!e) return E.BADF;
      if (e.kind !== "file") return E.BADF;
      const off = Number(offset);
      let base = e.pos;
      if (whence === 0) base = 0;
      else if (whence === 2) base = e.node.size;
      else if (whence !== 1) return E.INVAL;
      const pos = base + off;
      if (pos < 0) return E.INVAL;
      e.pos = pos;
      setU64(out, BigInt(pos));
      return 0;
    },

    fd_sync() {
      // Il VFS è memoria: non c'è niente da scaricare su disco.
      return 0;
    },

    fd_close(fd) {
      const e = fds.get(fd);
      if (!e) return E.BADF;
      if (e.kind === "file" || e.kind === "preopen") fds.delete(fd);
      return 0;
    },

    path_create_directory(fd, p, len) {
      const e = fds.get(fd);
      if (!e) return E.BADF;
      const abs = joinPath(fdBase(e), readStr(p, len));
      const parent = vfs.lookup(parentOf(abs));
      if (!parent) return E.NOENT;
      if (parent.type !== "dir") return E.NOTDIR;
      if (parent.children.has(baseOf(abs))) return E.EXIST;
      return vfs.mkdirp(abs);
    },

    path_filestat_get(fd, _flags, p, len, buf) {
      const e = fds.get(fd);
      if (!e) return E.BADF;
      const node = vfs.lookup(joinPath(fdBase(e), readStr(p, len)));
      if (!node) return E.NOENT;
      filestat(buf, node);
      return 0;
    },

    path_filestat_set_times(fd, _flags, p, len, atim, mtim, fstFlags) {
      const e = fds.get(fd);
      if (!e) return E.BADF;
      const node = vfs.lookup(joinPath(fdBase(e), readStr(p, len)));
      if (!node) return E.NOENT;
      const SET_ATIM = 1, SET_ATIM_NOW = 2, SET_MTIM = 4, SET_MTIM_NOW = 8;
      if (fstFlags & (SET_ATIM | SET_ATIM_NOW)) {
        node.atime = fstFlags & SET_ATIM_NOW ? Date.now() : Number(atim) / 1e6;
      }
      if (fstFlags & (SET_MTIM | SET_MTIM_NOW)) {
        node.mtime = fstFlags & SET_MTIM_NOW ? Date.now() : Number(mtim) / 1e6;
      }
      return 0;
    },

    path_open(fd, _dirflags, p, len, oflags, _base, _inh, fdflags, outFd) {
      const e = fds.get(fd);
      if (!e) return E.BADF;
      const O_CREAT = 1, O_DIRECTORY = 2, O_EXCL = 4, O_TRUNC = 8;
      const abs = joinPath(fdBase(e), readStr(p, len));
      const dirPath = parentOf(abs);
      let node = vfs.lookup(abs);

      if (oflags & O_DIRECTORY) {
        if (!node) return E.NOENT;
        if (node.type !== "dir") return E.NOTDIR;
      } else if (!node) {
        if (!(oflags & O_CREAT)) return E.NOENT;
        const r = vfs.createFile(abs);
        if (r.errno !== E.SUCCESS) return r.errno;
        node = r.node;
      } else if (oflags & (O_CREAT | O_EXCL)) {
        if (oflags & O_CREAT) return E.EXIST;
      }

      if (node.type === "file" && oflags & O_TRUNC) truncate(node, 0);

      const nfd = nextFd++;
      fds.set(nfd, {
        kind: "file",
        node,
        dirPath,
        pos: fdflags & 1 ? node.size : 0,
        append: (fdflags & 1) !== 0,
        fdflags,
      });
      setU32(outFd, nfd);
      return 0;
    },

    path_readlink(fd, p, len, buf, bufLen, outUsed) {
      const e = fds.get(fd);
      if (!e) return E.BADF;
      const node = vfs.lookup(joinPath(fdBase(e), readStr(p, len)));
      if (!node) return E.NOENT;
      if (node.type !== "link") return E.INVAL;
      const b = new TextEncoder().encode(node.target);
      if (b.length > bufLen) return E.RANGE;
      u8().set(b, buf);
      setU32(outUsed, b.length);
      return 0;
    },

    path_remove_directory(fd, p, len) {
      const e = fds.get(fd);
      if (!e) return E.BADF;
      const abs = joinPath(fdBase(e), readStr(p, len));
      const node = vfs.lookup(abs);
      if (!node) return E.NOENT;
      if (node.type !== "dir") return E.NOTDIR;
      if (node.children.size > 0) return E.NOTEMPTY;
      const parent = vfs.lookup(parentOf(abs));
      parent.children.delete(baseOf(abs));
      return 0;
    },

    path_rename(fd, oldP, oldLen, newFd, newP, newLen) {
      const e = fds.get(fd), e2 = fds.get(newFd);
      if (!e || !e2) return E.BADF;
      const from = joinPath(fdBase(e), readStr(oldP, oldLen));
      const to = joinPath(fdBase(e2), readStr(newP, newLen));
      const node = vfs.lookup(from);
      if (!node) return E.NOENT;
      const dstParent = vfs.lookup(parentOf(to));
      if (!dstParent) return E.NOENT;
      const srcParent = vfs.lookup(parentOf(from));
      srcParent.children.delete(baseOf(from));
      dstParent.children.set(baseOf(to), node);
      return 0;
    },

    path_unlink_file(fd, p, len) {
      const e = fds.get(fd);
      if (!e) return E.BADF;
      const abs = joinPath(fdBase(e), readStr(p, len));
      const node = vfs.lookup(abs);
      if (!node) return E.NOENT;
      if (node.type === "dir") return E.ISDIR;
      vfs.lookup(parentOf(abs)).children.delete(baseOf(abs));
      return 0;
    },

    sock_accept(_fd, _flags, outFd) {
      if (outFd) setU32(outFd, 0);
      return E.NOSYS;
    },

    sock_recv(_fd, _riData, _riDataLen, _riFlags, datalenOut, flagsOut) {
      if (datalenOut) setU32(datalenOut, 0);
      if (flagsOut) setU16(flagsOut, 0);
      return E.NOSYS;
    },

    sock_send(_fd, _siData, _siDataLen, _siFlags, datalenOut) {
      if (datalenOut) setU32(datalenOut, 0);
      return E.NOSYS;
    },

    sock_shutdown(_fd, _how) {
      return E.NOSYS;
    },

    poll_oneoff(inPtr, outPtr, nsubs, neventsOut) {
      let written = 0;
      for (let i = 0; i < nsubs; i++) {
        const sub = inPtr + i * 48;
        const userdata = dv().getBigUint64(sub, true);
        const tag = u8()[sub + 8];
        let errno = 0;
        let type = tag;
        let nbytes = 0n;

        if (tag === 0) {
          // clock
          const clockId = u32(sub + 16);
          const timeout = dv().getBigUint64(sub + 24, true);
          const flags = dv().getUint16(sub + 40, true);
          const abs = (flags & 1) !== 0;
          let targetNs;
          if (clockId === CLOCK.REALTIME) targetNs = BigInt(Date.now()) * 1000000n;
          else targetNs = BigInt(Math.round(nowMs() * 1e6));
          const waitNs = abs ? timeout - targetNs : timeout;
          if (waitNs > 0n) {
            const ms = Number(waitNs) / 1e6;
            if (sleeper) {
              // Atomics.wait con timeout: nessun consumo di CPU. Il valore atteso
              // è quello CORRENTE (nessuno lo cambia), quindi si esce sempre per
              // timeout: è un `sleep`, non una condizione da aspettare.
              Atomics.wait(sleeper, 0, Atomics.load(sleeper, 0), Math.max(1, Math.ceil(ms)));
            } else {
              // BUSY-WAIT dichiarato (nessun SharedArrayBuffer): nel worker non
              // congela la pagina, ma occupa un core per tutta l'attesa.
              const deadline = nowMs() + ms;
              while (nowMs() < deadline) {
                /* attesa attiva */
              }
            }
          }
        } else if (tag === 1 || tag === 2) {
          // fd_read / fd_write: nel profilo non c'è I/O che si blocca
          nbytes = 0n;
        } else {
          errno = E.INVAL;
        }

        const ev = outPtr + written * 32;
        dv().setBigUint64(ev, userdata, true);
        setU16(ev + 8, errno);
        setU8(ev + 10, type);
        setU64(ev + 16, nbytes);
        setU16(ev + 24, 0);
        written++;
      }
      setU32(neventsOut, written);
      return 0;
    },

    proc_exit(code) {
      throw new WasiExit(code >>> 0);
    },
  };

  return {
    imports,
    vfs,
    /** Collega la memoria del modulo: va chiamato subito dopo `instantiate`. */
    attach(instance) {
      if (!instance.exports.memory) throw new WasiTrap("il modulo non esporta `memory`");
      memory = instance.exports.memory;
    },
  };
}

/**
 * Esegue un modulo wasm32-wasi interamente nello shim (usato dal selftest e dal worker).
 * Ritorna `{ code, stdout, stderr }`, dove `code` è il valore di `proc_exit`.
 */
export async function runWasm(bytes, o = {}) {
  const out = [];
  const err = [];
  const wasi = createWasi({ ...o, onStdout: (b) => out.push(b), onStderr: (b) => err.push(b) });
  const { instance } = await WebAssembly.instantiate(bytes, { wasi_snapshot_preview1: wasi.imports });
  wasi.attach(instance);
  let code = 0;
  try {
    instance.exports._start();
  } catch (ex) {
    if (ex instanceof WasiExit) code = ex.code;
    else throw ex;
  }
  const dec = (chunks) => {
    const total = chunks.reduce((n, c) => n + c.length, 0);
    const all = new Uint8Array(total);
    let off = 0;
    for (const c of chunks) {
      all.set(c, off);
      off += c.length;
    }
    return new TextDecoder("utf-8").decode(all);
  };
  return { code, stdout: dec(out), stderr: dec(err), vfs: wasi.vfs };
}
