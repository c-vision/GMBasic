// vfs.mjs — file system IN MEMORIA per lo shim WASI del browser.
//
// PERCHÉ ESISTE. Un browser non ha un file system (e non DEVE vederlo): i preopen
// di WASI possono essere montati solo su una struttura che vive nella pagina.
// Questo modulo è quella struttura: un albero di directory/file con la sola
// semantica che serve al profilo wasm32-wasi di GMBASIC (nessun symlink creato
// dai programmi, nessun permesso, nessun device).
//
// CONSEGUENZA DICHIARATA: i file scritti da un programma restano nella scheda e
// spariscono quando la pagina si chiude. Non è una limitazione aggirata: è il
// contratto del browser. Per scaricare un artefatto prodotto dal programma si
// legge il nodo con `vfs.exportFile(path)` (la UI lo offre come "download").
//
// NIENTE variabili d'ambiente (AGENTS, regola primaria): qualunque parametro
// arriva da argomenti espliciti dell'API, mai da `env`.

/** errno WASI preview1 (solo quelli che questo VFS può produrre). */
export const E = {
  SUCCESS: 0,
  ACCES: 2,
  BADF: 8,
  EXIST: 20,
  FAULT: 21,
  INVAL: 28,
  ISDIR: 31,
  NAMETOOLONG: 37,
  NOENT: 44,
  NOSPC: 51,
  NOSYS: 52,
  NOTDIR: 54,
  NOTEMPTY: 55,
  NOTSUP: 58,
  PERM: 63,
  RANGE: 68,
  SPIPE: 70,
};

/** Tipo di file WASI (`fdstat.fs_filetype`, `filestat.filetype`). */
export const T = {
  UNKNOWN: 0,
  BLOCK: 1,
  CHAR: 2,
  DIR: 3,
  FILE: 4,
  SOCK_DGRAM: 5,
  SOCK_STREAM: 6,
  LINK: 7,
};

let g_ino = 1;

function makeDir() {
  return { type: "dir", children: new Map(), mtime: Date.now(), ino: g_ino++, nlink: 2 };
}

function makeFile() {
  return {
    type: "file",
    buf: new Uint8Array(0),
    size: 0,
    mtime: Date.now(),
    atime: Date.now(),
    ino: g_ino++,
    nlink: 1,
  };
}

/** Normalizza un percorso GUEST assoluto: toglie `.`, risolve `..`, niente slash finale. */
export function normPath(p) {
  const out = [];
  for (const seg of String(p).split("/")) {
    if (seg === "" || seg === ".") continue;
    if (seg === "..") {
      out.pop();
      continue;
    }
    out.push(seg);
  }
  return "/" + out.join("/");
}

/** Unisce una directory (già normalizzata) con un percorso relativo o assoluto. */
export function joinPath(dir, p) {
  const s = String(p);
  if (s.startsWith("/")) return normPath(s);
  return normPath(dir === "/" ? "/" + s : dir + "/" + s);
}

export function parentOf(p) {
  const i = p.lastIndexOf("/");
  return i <= 0 ? "/" : p.slice(0, i);
}

export function baseOf(p) {
  const i = p.lastIndexOf("/");
  return p.slice(i + 1);
}

export class Vfs {
  constructor() {
    this.root = makeDir();
  }

  /** Crea tutte le directory del percorso; non fallisce se esistono. */
  mkdirp(p) {
    const parts = normPath(p).split("/").filter(Boolean);
    let cur = this.root;
    for (const seg of parts) {
      let next = cur.children.get(seg);
      if (!next) {
        next = makeDir();
        cur.children.set(seg, next);
      } else if (next.type !== "dir") {
        return E.NOTDIR;
      }
      cur = next;
    }
    return E.SUCCESS;
  }

  /** Nodo al percorso, o null. Segue i symlink (il profilo non ne crea). */
  lookup(p, depth = 0) {
    if (depth > 16) return null;
    const parts = normPath(p).split("/").filter(Boolean);
    let cur = this.root;
    for (const seg of parts) {
      if (cur.type === "link") {
        const t = this.lookup(cur.target, depth + 1);
        if (!t) return null;
        cur = t;
      }
      if (cur.type !== "dir") return null;
      const next = cur.children.get(seg);
      if (!next) return null;
      cur = next;
    }
    return cur;
  }

  /** Crea un file vuoto; errno se il padre manca o il nome è occupato. */
  createFile(p) {
    const parent = this.lookup(parentOf(p));
    if (!parent) return { errno: E.NOENT };
    if (parent.type !== "dir") return { errno: E.NOTDIR };
    const name = baseOf(p);
    if (!name) return { errno: E.INVAL };
    const existing = parent.children.get(name);
    if (existing) {
      if (existing.type === "dir") return { errno: E.ISDIR };
      return { errno: E.SUCCESS, node: existing, existed: true };
    }
    const f = makeFile();
    parent.children.set(name, f);
    parent.mtime = Date.now();
    return { errno: E.SUCCESS, node: f, existed: false };
  }
}

// ---- operazioni sui file (capacità + dimensione logica) --------------------

export function ensureCap(f, need) {
  if (f.buf.length >= need) return;
  let cap = f.buf.length || 256;
  while (cap < need) cap *= 2;
  const nb = new Uint8Array(cap);
  nb.set(f.buf.subarray(0, f.size));
  f.buf = nb;
}

export function writeAt(f, pos, bytes) {
  ensureCap(f, pos + bytes.length);
  f.buf.set(bytes, pos);
  if (pos + bytes.length > f.size) {
    // i buchi (seek oltre la fine + write) sono zeri, come su POSIX
    if (pos > f.size) f.buf.fill(0, f.size, pos);
    f.size = pos + bytes.length;
  }
  f.mtime = Date.now();
}

export function readAt(f, pos, len) {
  if (pos >= f.size) return new Uint8Array(0);
  const end = Math.min(f.size, pos + len);
  return f.buf.slice(pos, end);
}

export function truncate(f, n) {
  ensureCap(f, n);
  if (n > f.size) f.buf.fill(0, f.size, n);
  f.size = n;
  f.mtime = Date.now();
}
