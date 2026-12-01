/* gmb_ns.h — namespace builtin noti (derivati da StdLib.BuiltinNamespaceNames).
 * Usato dal parser per risolvere NS.FUNZIONE → FUNZIONE (la qualifica non e' mai
 * dispatchata; l'emitter riceve il nome nudo). Generato da tools/audit --namespaces.
 *
 * ALLINEAMENTO 2026-10-29: la lista era STALE rispetto a StdLib.BuiltinNamespaceNames
 * (il riferimento): mancavano ASR, CONTROLS e GREP — tutti e tre registrati nel C#
 * (`StdLib.Controls.cs` -> ns "CONTROLS"; `StdLib.AI`/`StdLib.Grep` per ASR/GREP) e
 * presenti nei 69 namespace del registry canonico (shared/spec/registry).
 * Conseguenza: `IMPORT CONTROLS` nei moduli di shared/Controls/*.bas veniva rifiutato con
 * "nessun modulo con NAMESPACE CONTROLS (né namespace builtin)" anche se NESSUN file
 * .inc/.bas dichiara quel namespace: CONTROLS è builtin, non un modulo da trovare su disco.
 * Rigenerare con `tools/audit --namespaces` appena l'audit compila (riferimenti di progetto
 * da ripuntare, vedi tools/audit/README.md): queste tre voci sono quelle che il generatore
 * deve riemettere. */
#ifndef GMB_NS_H
#define GMB_NS_H

static const char* const gmb_ns_names[] = {
    "AI",
    "ANALYSIS",
    "ARRAYS",
    "ASR",
    "ATOMIC",
    "AUTH",
    "BLOCKCHAIN",
    "CHART",
    "CLIP",
    "COLLECTIONS",
    "COMPRESSION",
    "CONCURRENCY",
    "CONSOLE",
    "CONSTANTS",
    "CONTEXT",
    "CONTROLS",
    "CONVERSIONS",
    "CONVERT",
    "CRYPTOGRAPHY",
    "DATETIME",
    "DBF",
    "FIELD",      /* P7 blocco 9: INPUT a campi (FIELD.TEXT/MASK/MONEY/DATE/ERROR) */
    "FORMDECL",   /* P7 blocco 7: UI dichiarativa (FORMDECL.COUNT/NAME/TYPE/HANDLE/FIND/VALUE/TEXT) */
    "GRAPHICS",
    "GREP",
    "HTTP",
    "IO",
    "ISAM",
    "JOY",
    "JSON",
    "LAYER",
    "LEDGER",
    "MATH",
    "MATRIX",
    "MEMORYMAP",
    "MOUSE",
    "MUTEX",
    "NET",
    "ONKEY",
    "OPTIMIZE",
    "POOL",
    "PROVIDER",
    "RDD",
    "SIGNAL",
    "SIGNALS",
    "SPECIAL",
    "SPEED",
    "SQL",
    "STATS",
    "STRINGS",
    "SYNCMAP",
    "SYSTEM",
    "TIMESERIES",
    "TORCH",
    "TRADING",
    "TRADING.BACKTESTS",
    "TRADING.BONDS",
    "TRADING.METRICS",
    "TRADING.OPTIONS",
    "TRADING.PORTFOLIO",
    "TYPEINFO",
    "VECTOR",
    "VECTORDB",
    "WINDOWS",
    /* Motore 3D: namespace BUILTIN (StdLib.World.cs), non implicito — serve a riconoscere
     * `IMPORT WORLD` senza cercarlo su disco e a scomporre `WORLD.TIME()` in (ns, membro).
     * Senza IMPORT il dominio è chiuso dal gate `gmb_p_require_import`. */
    "WORLD",
    /* Motore 3D — renderer mesh (2026-11-24, P3): namespace BUILTIN (StdLib.Scene.cs), non
     * implicito — riconosce `IMPORT SCENE` e scompone `SCENE.VERTS()` in (ns, membro). Come
     * WORLD, senza IMPORT sia il comando sia le letture sono chiuse dal gate. */
    "SCENE",
    /* Tempo a passo fisso (2026-11-20): namespace BUILTIN (StdLib.Clock.cs), non implicito —
     * riconosce `IMPORT CLOCK` e scompone `CLOCK.DT()` in (ns, membro). Come WORLD, senza
     * IMPORT sia il comando sia le letture sono chiuse dal gate. */
    "CLOCK",
    /* Second Brain (2026-09-01): namespace autonomi AI/GRAPH/VAULT/NOTE/INGEST. */
    "GRAPH",
    "BRAINS",
    "VAULT",
    "NOTE",
    "INGEST",
    "AGENT",
    "BROWSER",
    "COMPUTER",
    "TOOL",
    "UI",
    "LLM",
    "TRAY",
    "TUI",
};
#define GMB_NS_COUNT (sizeof(gmb_ns_names)/sizeof(gmb_ns_names[0]))
#endif
