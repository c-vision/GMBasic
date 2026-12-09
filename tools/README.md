# tools/ — single home of the monorepo tools

As of 2026-10-29 **all tools live here**. `GMBasic/tools/` and `GMBasicSharp/tools/` were removed:
they were partial copies, and the canonical folder at the root stayed empty.

## Structure

```
tools/
  basic/    gates and generators written in BASIC (51)   e.g. no_stub.bas, check_enum_ids.bas, gen_c_tokenkind.bas
  c/        support tools written in C (16)              e.g. gmb_fixture_stats.c, brain_manifest.c
  sh/       wrappers, harnesses and shell gates (101)    e.g. check_file_size.sh, parity4, test_minitests_c99native
  data/     data read by the tools (3)                   hf_causal_lm_models.txt, llm_arch_allowlist.tsv, base_commit.txt
  fixtures/ minimal fixtures for the parity tests (3)    *.bas + gmb_torch*.o
  audit/    gmb_audit: builtin coverage per backend      Program.cs (legacy project ref: see README)
  registry-export/  registry exporter (.NET)             Program.cs + update.sh
```

The parenthesised numbers are checked against the disk by `bash tools/sh/tools_verify.sh`
(group `readme:conteggi`): `basic/` → `*.bas`, `c/` → `*.c`, `sh/` → `*.sh` + the extensionless
harnesses (`parity4`, `test_minitests_c99native`), `data/` → files, `fixtures/` → `*.bas` (the
`gmb_torch*.o` are build artifacts, not fixtures). A folder that declares a number without a
counting rule fails the gate instead of passing silently.

## Rules

1. **A new tool goes here**, in the subfolder of its language. Never inside a project folder (`GMBasic/`, `GMBasicSharp/`): tooling belongs to the root.
2. **`basic/` and `c/` do not mix** (that was the flaw of the old `GMBasic/tools`: 26 `.bas` and 5 `.c` in the same dir).
3. **No output in `tools/`**: no `work/`, `out/`, `build/`, no `.o` or executable. Scratch goes to **`/tmp`**; a persistent output of a tool goes to **`tools/out/`**. `work/` is not used in tooling (it is reserved for the sample data artifacts).
4. **Shell scripts compute the root by themselves**: `$(dirname "$0")/../../GMBasic` (tools that talk to the compiler) or `../../GMBasicSharp` (test kit). Do not use `$(dirname "$0")/..`, which now points to the monorepo root.
5. **ABI**: the `.gmbarch` descriptors live in `LLMEnv/ABI` (sibling of the monorepo), referenced by the settings. No local copy.

## 3D tooling (P8 of `docs/Piano-Motore-3D.md`)

| tool | one-line use | what it does |
|---|---|---|
| `basic/obj2gmbscene.bas` | `tools/sh/gmb_c99native_run.sh tools/basic/obj2gmbscene.bas conv -- "$(pwd)/in.obj" ["$(pwd)/out.gmbscene"]` | OBJ → document `gmb-3d` v1 `kind:"mesh"` with **flat** geometry (5 numbers per vertex `x,y,z,u,v`, 3 indices per triangle) so a checker can read it index by index. Subset: `v`, `vt`, faces `v`, `v/vt`, `v//vn`, `v/vt/vn`, relative indices, polygon fan triangulation, `o`/`g`/`usemtl` groups; `vn` and materials ignored. `--check FILE` re-reads a mesh (envelope + `counts` ↔ real array length + indices in range); `--selftest` converts a quad it writes itself. Relative paths are resolved against the **program's folder** (the runner `cd`s there). Exit 0/1/2 |
| `c/gltfdump.c` (`gltfdump`) | `gltfdump FILE [--check]` · `gltfdump --selftest DIR` | glTF 2.0 / GLB inspector for the assets `SCENE LOAD` can open: versions, chunk sizes, scene/node/mesh/primitive/accessor counts and, per primitive, `mode`, `POSITION` vertices, `NORMAL`, `TEXCOORD_0`, indices and triangles. Materials/images are printed with a `SLOTS n palette=p totale=n su 8` line: the texture slots the model needs in the scene's 8-slot bank (distinct `baseColorTexture` images, deduplicated per `source`, plus the 16x1 palette), so a model that cannot fit is visible before running it. Reports **FAIL** for what the runtime cannot load (mode outside 4/5/6, accessor past its bufferView or past its buffer, a `baseColorTexture` whose PNG is missing next to the model, more than 8 slots); a missing non-baseColor image is only a `WARN`, since the loader never reads it. Buffer `uri` (base64 or adjacent file) is now accepted, like the loader. `--selftest DIR` writes a minimal GLB it then inspects, so the gate proves the tool even with no `.glb` in the repository. Exit 0/1/2 |
| `sh/check_3d_assets.sh` | `bash tools/sh/check_3d_assets.sh [--quiet] [--dir D] [--keep-work]` | every `.gmbscene` goes through the **real loader** (`gmb_3d_oracle --world` for `kind:"sectors"`) or by `--mesh` (the same `gmb_scene_load` behind `SCENE LOAD`) for `kind:"mesh"`; `.glb`/`.gltf` go through `gltfdump`, whose `--selftest` is part of the gate; 9 hand-broken assets must be **refused** with a message naming the element (7 documents, including an out-of-range triangle index and an empty mesh, plus 2 glTF: a `baseColorTexture` with no file and a model needing 9 texture slots); every `WORLD LOAD "x"`, `SCENE LOAD "x"` and `TEXTURE "x.png"` in the 3D programs must resolve relative to the program's folder (`' ASSET-REFS: allow-missing <name>` declares a deliberate negative case); every 3D program's texture demand is accounted against the scene's `GMB_3D_SCENE_TEXTURE_SLOTS` bank (which `SCENE RESET` does not free): distinct images of its `SCENE LOAD`s are deduplicated the way the runtime does (two loads of the same model, or two models pointing at the same PNG, share one slot), images embedded in the document count once per load, and the `SCENE TEXTURE n, …` slots it names are added — so a model that cannot enter is a FAIL here instead of an error at runtime; a sectors document nothing loads is a WARN |
| `sh/check_3d_renderers.sh` | `bash tools/sh/check_3d_renderers.sh [--quick]` | renderer inventory with `file:line` proof (mesh kernel, sectors, present target); **hardware absent → declared SKIP** (PH criteria unchanged: 10 scenes, mean ≤2/255, differing pixels ≤2%); software parity `parity4 --gfx` on `scene_mesh`/`scene_present` (green on all four legs since 2026-11-29: the old IL/PCode gap was two `libgmb_3d` images per managed process, fixed by routing FFI through the single C resolver). A divergence is a GAP only in that exact declared shape, everything else is FAIL |

The fixture `shared/samples/3d/models/cube.obj` → `cube.gmbscene` belongs to the converter: 8 positions,
4 UVs, 6 quads → 20 unique vertices and 12 triangles (a vertex is a `v/vt` **corner**, not a position).
Regenerate the document with the command in the `.obj` header; do not edit it by hand.

The converter **produces** documents; it no longer is the validator. The shape is checked by the
runtime (`SCENE LOAD`), which the oracle and the sample `shared/samples/3d/mesh_load.bas` drive on
all four legs: `v= 46  t= 24  err= 1  keep= 46/24  drawn= 16  hash= 937363937`.

## wasm32-wasi tooling (F0/F1/F6bis of `Piani/(open) - C99Native-Wasm32-Wasi-e-Gamba-GPM.md`)

The wasm leg runs a `.bas` on `wasm32-wasi` through **one** pipeline: emit C → static FFI table →
runtime archive for wasm → link → run with `node:wasi`. There is no `dlopen` on wasm: the FFI
"loader" is a generated `name → pointer` table, one thunk per symbol whose signature is **exactly**
the cast emitted by the C generator (any width difference makes `wasm-ld` build a
`<sym>_bitcast_invalid` that traps at runtime — the link itself never fails).

| tool | one-line use | what it does |
|---|---|---|
| `sh/wasm_test_boot.sh` | `bash tools/sh/wasm_test_boot.sh [--no-oracle] [--preopen <guest>=<host>]… <workdir> <file.bas> [args…]` | the canonical 5 steps (emit, table, runtime, link, run). With an `EXPECT` it compares and prints `=> PARI`; a program that uses the GPM prints `NON SUPPORTATO (atteso)` (see below); `--no-oracle` runs and propagates the program's exit code. A signature mismatch that involves the FFI table exits **5** instead of trapping later. A program declares its own WASI mounts with `' WASM PREOPEN: <guest>=<host>` in the header (host relative to the repo root); the CLI `--preopen` wins on the same guest, so no requirement lives only in the tool |
| `sh/wasm_ffi_thunk_gen.sh` | `bash tools/sh/wasm_ffi_thunk_gen.sh <emitted.c> <lib families> <root> [<extra test-lib sources>]` | generates `ffimap.c` **from the emitted C** (never a hand-written list): for every `gmb_ffi_dl_sym` call it emits a thunk with the cast signature and converts each argument to the real type. It also writes, next to the emitted C, `<base>.ffi_sigmap.txt` — the `symbol → file<TAB>line` index built in **one** pass over the same candidates in the same priority order, plus `<base>.ffi_syms.txt` / `<base>.ffi_sigtsv.txt`; the 4th argument adds the test libs that live next to a MiniTest (`shared/minitests/ffi/*.c`) |
| `sh/wasm_ffi_signature.sh` | `bash tools/sh/wasm_ffi_signature.sh <symbol> [<cast params>] [<extra sources>] [<index>]` | the **true** prototype of a symbol, normalized for wasm (i32 is `int/long`, i64 is `int64_t`), looked up in the lib headers then in the definitions; the optional 2nd argument disambiguates same-name symbols across libs by arity, the 3rd adds source files outside `shared/libs`/`packages`, the 4th is the index written by the thunk generator: when the symbol is there the ~650-file scan is skipped (a symbol missing from the index falls back to the full search, so the answer does not change) |
| `sh/wasm_ffi_battery.sh` | `bash tools/sh/wasm_ffi_battery.sh <workdir> [files…]` | PASS / KO / SKIP driver over the MiniTests that have an `EXPECT` (default families: `stats finance bits`) |
| `sh/wasm_probe.sh` | `bash tools/sh/wasm_probe.sh measure\|runtime-lib\|run …` | reproducible measurement of the leg: what compiles for wasm, which runtime modules are archived, and which programs run. It is the **only** source of the exclusion list |

`sh/wasm_run.mjs` is the single `node:wasi` runner used by both `wasm_test_boot.sh` and
`gmb_c99native_run.sh --rid wasm32-wasi` (empty WASI environment by design: no `env` switches).
`gmb_link_set.sh` accepts `--rid wasm32-wasi` (no frameworks, no dylibs, no third parties — those
need the cross of F8).

**GPM profile (F2, tappa G1).** The GPM is stackful: on wasm there is no portable way to save and
restore a coroutine stack, so `gmb_ctx_switch` does **not** switch — `gmb_gpm_start` stops at once
with `[GMBASIC] wasm32-wasi: … non disponibile in questo profilo` and exit code **69**. That is the
declared behaviour of the profile, not a failure: `wasm_test_boot.sh` reports
`NON SUPPORTATO (atteso)` and `wasm_probe.sh run` counts it in its `UNSUP` column. Programs that
never call `gmb_gpm_start` are unaffected, and there is **no** `ucontext.h` mask any more (the
header takes the `__wasm32__` branch).

**Null UI backend (F5).** Every program with `PRINT` needs `gmb_print_stage_*`, which lives in
`gmb_console.o`, which references `gmb_clipper_global_state` and `gmb_render_screen`. On wasm those
three faces (`+ gmb_ui_gfx`) come from the runtime now — `src/gmb_ui_null_core.c` (wasm-only, with
a lazy 80×24 buffer and a `gmb_render_screen` that yields no frame and warns **once**, never from
the state accessor, so plain `PRINT` output stays clean) and the real core table
`src/gmb_ui_gfx.c`, both pulled in through `WASM_EXTRA` (the `gmb_ui_` name filter is a false
positive). `stubs.c` keeps only `setjmp`/`longjmp`, i.e. the profile's real absences.
Note that the null UI backend does **not** make the console module linkable:
`console/textmode.bas` still needs `gmb_iconsole_boot`, `gmb_gfx_present_init_main_thread`,
`gmb_form_set_registry_forced` and the WASI-missing `system`.

**Error profile (F4a).** WASI has no `longjmp`, so `ON ERROR GOTO`, `TRY/CATCH` and
`RESUME NEXT` cannot resume on wasm. Instead of stubbing them, `gmb_raise_error` **stops**:
it prints `[GMBASIC] ERROR n: <text> (line L) — wasm32: ON ERROR/TRY-CATCH non disponibile in
questo profilo` plus the same stack trace as the other backends, and exits with the **error
number** (1..255; otherwise `6`, the canonical unhandled-error code). Programs without error paths
pay nothing. `wasm_test_boot.sh` recognises that marker and reports
`NON SUPPORTATO (atteso) … (codice N)`; `wasm_probe.sh run` counts it as `UNSUP`. The native legs
are untouched at the token level (the host preprocessed output of `gmb_core.c` is byte-identical
before/after). The real fix — resuming via error polling instead of `longjmp` — is F4b.

**Error profile (F4b/F4c).** Under `--profile core` the emitter no longer relies on `longjmp`:
every statement is followed by a pending-error poll, and `ON ERROR GOTO`, `TRY/CATCH` and
`RESUME NEXT` work per procedure (`resume_next_statement`, `division_by_zero`, `resume_backward`
are **PARI** on wasm). `RESUME NEXT` with the handler placed **before** the failing statements
jumps to an end-of-procedure dispatch block built from *all* resume points (the earlier inline
`switch` could only see points belonging to statements that cannot fail — it looped). The branch is
core-only: `--profile full` is byte-identical to no flag.

**LLM on wasm (F4c).** `LLM MODEL CONVERT` is an inline builtin, so the core profile carries the
model-compiler closure: `wasm_probe.sh runtime-lib` compiles `llmmodelio_model/imatrix/infer/
tokenizer`, the PUL quant encoders (`iq2_xxs`, `iq4_xs`, `moe_quant`), `llmcodec`, `llmtoken`,
`llmdesc` and their third parties (`pcre2`, `sds`, `cJSON`, resolved by glob under
`LLMEnv/build*/_deps` — never a versioned path; if they are missing the closure is skipped and
said so in `llm.status`). The objects go to `libgmb_llm_wasm.a` and into the merge archive with a
fingerprint, so `on_error_goto_forward` / `on_error_label_in_function` link and run **PARI**.

**Static FFI loader (F6).** There is no `dlopen` on wasm, and on wasm the whole called code is
already in the process, so the loader is a generated `name → pointer` table:
`src/gmb_ffi_dl_wasm.c` (wasm-only, in `WASM_EXTRA`) implements `gmb_ffi_dl_open` — it returns a
non-`NULL` sentinel, so the emitted `if (!lib)` stays false —, `gmb_ffi_dl_sym`
(`gmb_ffimap_lookup`, the table in `ffimap.c`) and `gmb_ffi_dl_set_quiet`/`preload` as no-ops.
A miss is still the emitted explicit `gmb_raise_error(5, …)`. `stubs.c` carries none of these.
The archive holds the base families **plus** the families actually opened by the emitted C
(`FAM`), and its name is derived from that list (`merge.<cksum>.a`): two programs that open
different families never reuse each other's archive, while the per-lib objects stay cached in
`<workdir>/ffi/<lib>/`.

The table generator had to learn the real ABI, and each fix is a test case:
function-pointer **typedefs** (`gor_optb_fx`) are kept by name instead of being folded to `int`
(the `typedef` itself is emitted in the generated TU, because its header may not be among the
included ones);
an inline function-pointer parameter is declared `R (*a1)(…)` (never `R (*)(…) a1`); the arity
check that validates a true signature recomputes the **cast** arity instead of reusing the loop
index left by the previous symbol (that made it discard correct signatures intermittently); the
header set is limited to the headers that actually declare a used symbol, included by **absolute
path** — pulling every family header put three different definitions of `gm_status` in one TU;
and `FP_NAMES` is computed once (0.9 s instead of ~7 min on `mt41_brent`, 221 symbols).
`wasm_ffi_signature.sh` keeps the function-pointer typedefs and the scalar typedef table.

**Cost of the lookup, measured.** The prototype search is *one* `awk` over all candidates(`FILENAME`/`FNR`), not one process per file, and the thunk generator builds the
`symbol → file:line` index once for the whole program; `is_udt` short-circuits base and pointer
types and memoizes the answer. Before, a symbol whose prototype is in no header (`gs_basic_*`
lives only in `shared/libs/stats/src/gs_basic_abi.c`) cost ~10 s of forks, so the `stats`
family looked hung (~25 min); `stats/anova` now does the whole boot in 1:20
(`wasm_ffi_thunk_gen.sh` alone 2:15 → 1:00, `ffimap.c` byte-identical). The remaining time is
the per-symbol call itself (~0.35 s × 144): batching it into one process is possible, not needed.
See `Bugs/(solved) - Wasm-FFI-Thunk-Gen-Lento-Simboli-Senza-Header`.

Baseline unchanged: `math_abs`, `bits/bitfield`, `geom/dist3d`, `special/gammainc`,
`analysis/anova` are all `PARI`.

**Was open on the FFI path, now measured closed.** `opt/mt41_brent` used to stop at **runtime**
with `function signature mismatch` in the BASIC callback trampoline (`gmb_cbtramp_3_0` ←
`optb_t_fx` ← `gmi_opt_brent`): the per-slot trampoline called `f.fn` with the lambda ABI
`(void*, args…)` while a named FUNCTION travels with `.ctx = NULL` and ABI `(args…)` — harmless
UB on arm64/x86-64, fatal type mismatch on wasm. It was an **emitter** issue
(`emit_ffi_cb_tramp` now picks the signature from `f.ctx`, commit `164cfe6a`, 2026-12-05), not an
FFI-tool one. Re-measured 2026-12-08 with the current tooling: **PARI** (`v= 1.414214`,
221 symbols, 10 families, 427 objects, 2:08 here).

**Asyncify needs the module features (GPM programs).** `wasm-opt --strip-dwarf --asyncify` used to
be called with no feature flags; every program that pulls the GPM protocol was then rejected with
`memory.copy/memory.fill … require bulk memory` (10 gate samples). The message says
`STRIP-DWARF FALLITO` but DWARF was never the cause, and the linked module carries **no**
`target_features` section to read them from, so `wasm_test_boot.sh` enables them explicitly:
`--enable-bulk-memory` always, `--enable-nontrapping-float-to-int` for `i64.trunc_sat_*`. Measured
2026-12-09: those 10 samples PASS, gate **117/117 PASS, llm=ok**, rc=0.

## Documentation

The launchers of the C# harnesses (whose projects stay in `GMBasicSharp/`) are in `sh/`; their
reference table is [`KIT-README.md`](KIT-README.md).

`docs/` at the root is **not** the documentation folder: it is reserved for the **printed manual**
and is currently empty (the Clipper 5.3 / controls reference moved to the vault, `Guide/ClipperLib-*`).
The **reports produced by the tools** are in [`reports/`](reports/):
`audit-backends.md`, `audit-stdlib.md`, `recon-stdlib.{md,json}`, `command_desc.tsv`, `manifests/`,
`gmb_env_audit.tsv` (`GMB_*` env audit). The monorepo documentation and the sync log live in the
vault (``); the sync watermark is
[`data/base_commit.txt`](data/base_commit.txt).

`audit/` e `registry-export/` sono progetti .NET **allineati al monorepo**: i `ProjectReference`
puntano a `GMBasicSharp/`, `ResolveRoot()`/`FindMonorepoRoot()` trovano la root da qualunque
directory. Verificato il 2026-11-01: build 0 errori, `audit --list-backends`/`--pcodevm`,
`registry-export --check` e `test_retired_flags.sh` (7/7) verdi.

## Quick invocation

```bash
gmb tools/basic/no_stub.bas --quiet            # anti-stub gate
bash tools/sh/check_file_size.sh --quiet       # 1200-line threshold + escape gate
bash tools/sh/check_option_registry.sh         # OptionCoreTable == g_opt_core[] (nomi, ordine, descrizioni)
tools/sh/parity4 <un-sample>.bas               # 4 legs on one sample
tools/sh/test_minitests_c99native              # C99Native leg
bash tools/sh/test_minitests_parity.sh --all   # 4 legs on all MiniTests
bash tools/sh/tools_verify.sh                  # syntax + C99Native + packages + Structure counts
bash tools/sh/tools_verify.sh --3d             # OPT-IN 3D gates: assets (real loader) + renderers (parity4 --gfx)
bash tools/sh/vaultgate.sh --scope Guide/Tools  # vault: every note linked from an index (exit 1 on orphans)
bash tools/sh/brains_publish_doc.sh --check     # brains index (BRAINS.md) from the manifest
```

## Package cache and lib freshness

`~/.gmbasic/packages` is a **copy** of `packages/`. When the copy lags behind, the symptom is not
"old library" but errors that look like compiler bugs: an export reads as `non definito`, an old
`.inc` lives next to the new one and emission fails with `la procedura 'X' con N parametri e' gia'
definita`, samples run with semantics that differ from the repo. The same class comes from a `lib/`
never rebuilt after its C sources changed: the BASIC API is there, the symbol is not.

| tool | one-line use | what it does |
|---|---|---|
| `sh/gmb_pkg_cache_sync.sh` | `bash tools/sh/gmb_pkg_cache_sync.sh [--check] [--rebuild] [nome...]` | verified copy workspace → cache (`diff -r`, backup, idempotent); `--check` exits 1 on drift; `--rebuild` runs `packages/<n>/<v>/build.sh` on every lib `gmb_pkg_libcheck.sh` flags stale, then copies |
| `sh/gmb_pkg_libcheck.sh` | `bash tools/sh/gmb_pkg_libcheck.sh [--quiet] [nome...]` | flags every `lib/<rid>/*` older than `src/*.c`/`include/*.h` (exit 1); `NOLIB` = sources without a built lib, not an error |
| `sh/gmb_pkg_cache_hook.sh` | `bash tools/sh/gmb_pkg_cache_hook.sh install\|uninstall\|status\|run` | pre-commit hook block: on a commit touching `packages/` it runs the two checks above on the touched packages only (exit 1 + the fix command) |

The order **build → copy** does not have to be remembered: `bash tools/sh/gmb_pkg_cache_sync.sh
--rebuild` rebuilds the stale libs first and copies after; a failed build stops it with exit 2
and the last lines of the log, instead of copying an old lib.

Both checks are also groups of `tools/sh/tools_verify.sh` (`cache:pacchetti`, `dylib:pacchetti`),
and the hook is installed in `.git/hooks/pre-commit` as a marked block (`install` keeps the rest of
the hook, e.g. `no_python_guard`). Hook and gate call the same two tools: one implementation each.

**Brains**: the `.gmbrain.zip` packages are **release assets** of `c-vision/GMBasicBrains`
(never in the tree: `trading` is ~600 MB zipped, beyond the 100 MB per-file limit). The tree of that
repo contains only the **metadata**, generated from the single source `shared/settings/brains-manifest.json`:
`tools/sh/brains_publish_doc.sh` writes `BRAINS.md` (table with `rag`/`graph` shapes, release,
sha256, size) and `README.md`, then commits and pushes (`--check` shows the diff without touching
the repo).
