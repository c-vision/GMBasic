// FILE: Interpreter.Compiler.SysCall.cs

// ReSharper disable InconsistentNaming

namespace Compiler;

/// <summary>
/// Definisce i codici per le chiamate di sistema (SYSCALL)
/// invocate dall'OpCode OP_SYSCALL. Questa lista contiene
/// comandi di I/O, filesystem e grafica che sono troppo specifici
/// per avere un proprio opcode dedicato.
/// </summary>
public enum SysCall : ushort
{
    // --- Console I/O & Grafica a Caratteri (15) ---
    CLS,
    LOCATE,
    PRINT,
    COLOR,
    INPUT,
    LINE_INPUT,
    INKEY,
    GET_KEY,
    WAITKEY,
    CPRINT,
    CLOCATE,
    CCLS,
    SET_ATTRIBUTE,
    CURSOR_STATE,
    CURSOR_SHAPE,

    // --- File I/O (NON-ISAM) (8) ---
    CLOSE_FILE,
    PRINT_FILE,
    INPUT_FILE,
    LINE_INPUT_FILE,
    WRITE_FILE,
    GET_FILE,
    PUT_FILE,
    SEEK_FILE,

    // --- Filesystem (9) ---
    KILL_FILE,
    RENAME_FILE,
    MKDIR,
    RMDIR,
    CHDIR,
    COPY_FILE,
    MOVE_FILE,
    XCOPY_DIR,

    // --- HTTP Internals (AGGIUNTE) ---

    // --- ISAM (21 membri - AGGIORNATA) ---
    // --- RDD: Replaceable Database Drivers ---
    RDD_SET_DEFAULT,
    RDD_USE,
    RDD_RLOCK,
    RDD_FLOCK,
    RDD_UNLOCK,
    RDD_SETLOCKTIMEOUT,
    RDD_APPENDFROM,
    RDD_GET_FIELD,
    RDD_SET_FIELD,
    RDD_ONEVENT,
    RDD_OFFEVENT,
    RDD_TODAY,
    RDD_CTOD,
    RDD_DTOC,
    RDD_CURVAL,
    RDD_BUFFER,
    RDD_TABLEUPDATE,
    RDD_TABLEREVERT,
    RDD_OLDVAL,
    RDD_GETFLDSTATE,
    RDD_SETREPROCESS,
    RDD_SETORDER,
    RDD_CREATEINDEX,
    RDD_CLOSEINDEX,
    RDD_COPYTO,
    RDD_SORTTO,
    RDD_TOTALON,
    RDD_SETDELETED,
    RDD_VALTYPE,
    RDD_FLOAT,
    RDD_EVAL,
    RDD_DELETE_SCOPED,
    RDD_RECALL_SCOPED,
    RDD_REPLACE_SCOPED,
    // --- ISAM (20) ---
    ISAM_USE, // AGGIUNTA
    ISAM_SELECT, // AGGIUNTA
    ISAM_RECORD,
    ISAM_SKIP,
    ISAM_SEEK, // AGGIUNTA
    ISAM_DELETE,
    ISAM_RECALL,
    ISAM_PACK,
    ISAM_REINDEX,
    ISAM_REPAIR,
    ISAM_BACKUP,
    ISAM_APPEND,
    ISAM_LOCK,
    ISAM_UNLOCK,
    ISAM_SET_ORDER,
    ISAM_SET_RELATION, // AGGIUNTA
    ISAM_CREATE_INDEX,
    ISAM_DROP_INDEX,
    ISAM_VALIDATE, // AGGIUNTA
    ISAM_COPY_TO, // AGGIUNTA
    ISAM_JOIN_WITH, // AGGIUNTA
    ISAM_SORT_TO, // AGGIUNTA
    ISAM_SET_FILTER, // AGGIUNTA
    ISAM_INTEGRITY,  // AGGIUNTA
    ISAM_INFO,       // AGGIUNTA
    ISAM_EOF, // AGGIUNTA
    ISAM_BOF, // AGGIUNTA
    TEAM_CREATE, TEAM_ADD_AGENT, TEAM_REMOVE_AGENT, TEAM_MESSAGE, TEAM_RUN, TEAM_SET_ROLE, TEAM_SET_STRATEGY, TEAM_SET_COORDINATOR, TEAM_SAVE, TEAM_LOAD,
    WORKFLOW_DEF, WORKFLOW_STEP, WORKFLOW_END, WORKFLOW_EXECUTE,
    ISAM_PUT, // AGGIUNTA
    // Allineati ai macro C (gmb_db.h): GMB_SYS_ISAM_SET_REPLICATION=107, APPLY=108, FOLLOW=109.
    // Con i valori impliciti (106/107/108) la VM instradava 106 su ISAM_PUT e 107/108 sul trio
    // sbagliato → ISAM.SETREPLICATION ritornava una stringa vuota
    // (§ MiniTests/dbf/isam_replication.bas: VMC "setrepl: no").
    ISAM_SET_REPLICATION = 107,
    ISAM_APPLY_REPLICATION = 108,
    ISAM_FOLLOW_REPLICATION = 109,
    ISAM_APPENDMANY,         // AGGIUNTA
    BEGIN_TRANSACTION,
    COMMIT,
    ROLLBACK,
    EXPORT_TO_FILE,
    IMPORT_FROM_FILE,
    CONVERT_DBF_TO_ISAM,

    // --- DBF (33 membri - AGGIORNATA) ---
    DBF_USE, // AGGIUNTA
    DBF_SELECT, // AGGIUNTA
    DBF_GET_RECORD, // AGGIUNTA
    DBF_REPLACE, // AGGIUNTA
    DBF_DELETE, // AGGIUNTA
    DBF_RECALL, // AGGIUNTA
    DBF_SORT, // AGGIUNTA
    DBF_UPDATE, // AGGIUNTA
    DBF_TOTAL_ON, // AGGIUNTA
    DBF_PACK, // AGGIUNTA
    DBF_ZAP, // AGGIUNTA
    DBF_GO, // AGGIUNTA
    DBF_SKIP, // AGGIUNTA
    DBF_SEEK, // AGGIUNTA
    DBF_CLOSE_DATABASES, // AGGIUNTA
    DBF_SET_DELETED, // AGGIUNTA
    DBF_SET_FILTER, // AGGIUNTA
    DBF_COPY_TO, // AGGIUNTA
    DBF_REINDEX, // AGGIUNTA
    DBF_APPEND_RECORD, // AGGIUNTA
    DBF_APPEND_FROM, // AGGIUNTA
    DBF_JOIN_WITH, // AGGIUNTA
    DBF_COPY_STRUCTURE, // AGGIUNTA
    DBF_SET_ORDER, // AGGIUNTA
    DBF_SET_RELATION, // AGGIUNTA
    DBF_INDEX_ON, // AGGIUNTA
    DBF_SET_EXACT, // AGGIUNTA
    DBF_SET_DEFAULT, // AGGIUNTA
    DBF_SET_PATH, // AGGIUNTA
    DBF_SET_EXCLUSIVE, // AGGIUNTA
    DBF_SET_SCHEMA, // AGGIUNTA
    DBF_APPEND_BLANK, // AGGIUNTA
    DBF_VALIDATE, // AGGIUNTA
    DBF_CONVERT_TO_ISAM, // AGGIUNTA (per CONVERT DBF TO ISAM)
    DBF_RECNO, // AGGIUNTA
    DBF_LASTREC, // AGGIUNTA
    DBF_CREATE_TABLE, // AGGIUNTA
    DBF_APPENDMANY, // AGGIUNTA
    DBF_SET_DURABILITY, // AGGIUNTA
    DBF_BEGIN_GROUP_COMMIT, // AGGIUNTA
    DBF_END_GROUP_COMMIT, // AGGIUNTA
    DBF_CLOSE_CURRENT, // AGGIUNTA - chiude solo l'area DBF corrente
    DBF_SET_REPLICATION, // DBF.SETREPLICATION
    DBF_APPLY_REPLICATION, // DBF.APPLYREPLICATION
    DBF_FOLLOW_REPLICATION, // DBF.FOLLOWREPLICATION
    DBF_LUPDATE, // DBF.LUPDATE() — data ultimo aggiornamento dall'header DBF

    // --- SPEED (17) ---
    SPEED_OPEN,
    SPEED_USE,
    SPEED_CREATE_INDEX,
    SPEED_DROP_INDEX,
    SPEED_GET,
    SPEED_PUT,
    SPEED_DELETE_RECORD,
    SPEED_SEEK,
    SPEED_GO,
    SPEED_SKIP,
    SPEED_SET_ORDER,
    SPEED_SET_FILTER,
    SPEED_SET_RELATION,
    SPEED_SELECT,
    SPEED_CREATE_VIEW,
    SPEED_REFRESH_VIEW,
    SPEED_DROP_VIEW,
    SPEED_SETMANY,

    // --- Ledger (12) ---
    LEDGER_OPEN,
    LEDGER_ADD,
    LEDGER_REGISTER,
    LEDGER_BALANCE,
    LEDGER_GET,
    LEDGER_EDIT,
    LEDGER_DELETE,
    LEDGER_SAVE,
    LEDGER_CLOSE,
    LEDGER_PACK,
    LEDGER_ACCOUNTS,
    LEDGER_VALIDATE,
    LEDGER_BUDGET,
    LEDGER_VARIANCE,
    LEDGER_PLOT,
    LEDGER_IMPORT,

    // --- SQL (12) ---
    SQL_OPEN,
    SQL_CLOSE,
    SQL_EXEC,
    SQL_QUERY,
    SQL_FETCH,
    SQL_CLOSE_RESULT_SET,
    SQL_BEGIN_TRANSACTION,
    SQL_COMMIT,
    SQL_ROLLBACK,
    SQL_SAVEPOINT,
    SQL_RELEASE_SAVEPOINT,
    SQL_ROLLBACK_TO_SAVEPOINT,
    SQL_ATTACH,
    SQL_DETACH,
    SQL_BACKUP,

    // --- Error Handling (1) ---
    THROW_ERROR,

    // --- Grafica a Pixel (20) ---
    SCREEN,
    PSET,
    PRESET,
    POINT,
    LINE,
    CIRCLE,
    PAINT,
    DRAW,
    PCOPY,
    SCREENSET,
    PIXEL_BUFFER,
    FONT,
    IMAGEGET,
    IMAGEPUT,
    IMAGEPUTS,
    POLYGON,
    PALETTE,
    SAVE_SCREEN,
    RESTORE_SCREEN,
    CSAVE_SCREEN,
    CRESTORE_SCREEN,
    VIEWPORT,
    WINDOW,
    BSAVE,
    BLOAD,
    CLEAR_RECT,
    DRAW_TEXTURE,
    LOAD_TEXTURE,
    UNLOAD_RESOURCE,
    DRAW_TEXTURES,
    SYNC,

    // --- Grafica Interna (Generate da PRINT) (AGGIUNTE) ---
    GFX_TAB_ZONE, // AGGIUNTA
    GFX_NEWLINE, // AGGIUNTA
    GFX_TAB, // AGGIUNTA

    // --- Dati & Tipi (5) ---
    SWAP,
    RANDOMIZE,
    JSON_SAVE,
    JSON_WRITE_VALUE,
    JSON_WRITE_SECTION,
    
    RUN,
    STOP,
    
    KEY_GEN,
    VECTORDB_ENSURE_COLLECTION, // AIVECTOR.ENSURECOLLECTION
    VECTORDB_INDEX_TEXT,         // AIVECTOR.INDEXTEXT
    VECTORDB_INDEX_META,         // AIVECTOR.INDEXMETA
    VECTORDB_SEARCH,             // AIVECTOR.SEARCH
    VECTORDB_COUNT,              // AIVECTOR.COUNT
    VECTORDB_LIST_COLLECTIONS,   // AIVECTOR.LISTCOLLECTIONS
    VECTORDB_REMOVE_SOURCE,      // AIVECTOR.REMOVESOURCE
    VECTORDB_LOAD_DOCUMENTS,     // AIVECTOR.LOADDOCUMENTS
    VECTORDB_PURGE_DEPRECATED,   // AIVECTOR.PURGEDEPRECATED
    VECTORDB_GENTEST,            // AIVECTOR.GENTEST
    
    IO_COPY,                     // IO.COPY
    IO_MKDIR,                    // IO.MKDIR
    IO_RMDIR,                    // IO.RMDIR
    IO_CHDIR,                    // IO.CHDIR
    IO_KILL,                     // IO.KILL

    KEY_CLOSE,

    ARRAY_SLICE,
    JSON_TO_OBJECT,

    // --- Clipper TUI ---
    AT_SAY,       // @ row, col SAY expr [PICTURE pic]
    AT_GET,       // @ row, col GET variable [options]
    CLIPPER_READ, // READ (loop interattivo)
    BOX_DRAW,      // BOX statement
    SCROLL_REGION, // SCROLL statement
    // --- Clipper TUI Controls ---
    TUI_CHECKBOX,    // CHECKBOX var, row, col, "caption"
    TUI_LISTBOX,     // LISTBOX var, row, col, w, h, items()
    TUI_COMBOBOX,    // COMBOBOX var, row, col, w, items()
    TUI_MENU,        // MENU var, row, col, items()
    TUI_STATUSBAR,   // STATUSBAR "text"
    TUI_FILEDIALOG,  // FILEDIALOG var, "mask", "title"
    TUI_PRINTER,     // PRINTERDIALOG var, copies, duplex, "title"
    TUI_TOGGLE,      // TOGGLE var, row, col, "caption"
    TUI_RADIOGROUP,  // RADIOGROUP var, row, col, items()
    TUI_SLIDER,      // SLIDER var, r, c, len, min, max, step
    TUI_TAB,         // TAB var, r, c, w, h, tabs()
    TUI_GRID,        // GRID var, r, c, w, h, headers(), data()
    TUI_DATEPICKER,  // DATEPICKER var, r, c
    TUI_COLORPICKER, // COLORPICKER var, r, c, cols
    TUI_TREEVIEW,    // TREEVIEW var, r, c, w, h, tree()
    TUI_SPINNER,     // SPINNER r, c, "preset"
    TUI_TBROWSE,     // TBROWSE var, r, c, w, h, cols(), data() [, opts()]
    TUI_LAST_HANDLE, // () -> handle TUI dell'ultimo controllo creato (ID)
    CONTROL_APPLY_PROPS, // name,tag,tooltip,tabindex,visible,enabled,tabstop -> applica clausole all'ultimo controllo
    SET_CLIPPER,     // SET BELL/CONFIRM/CURSOR/CENTURY/THEME/DATEFORMAT
    // --- Sprite / Tick / Sync ---
    SPRITE_DEF,
    SPRITE_CMD,
    TILEMAP_CMD,
    TICK_PROCESS,
    SYNC_PROCESS,
    ON_WINDOW_EVENT,
    WINDOW_ACTION,
    WINDOW_DEFINE,
    WINDOW_APPEND,      // (name, text) → IlRuntime/VM: aggiunge una riga al buffer finestra
    WINDOW_SET_CONTENT, // (name, lines[]) → imposta il buffer finestra
    WINDOW_CLEAR,       // (name) → svuota il buffer
    WINDOW_SCROLL,      // (name, delta) → scrolla
    WINDOW_EDIT,        // (name, on) → editable
    WINDOW_SELECT,      // (target) → finestra attiva (nome o 0=schermo base)
    WINDOW_THEME,       // (themeName) → imposta tema globale finestre
    WINDOW_DESKTOP,     // (desktopNum) → passa a desktop virtuale
    WINDOW_MOVE_DESKTOP,// (name, desktopNum) → sposta finestra su desktop virtuale
    WINDOW_FRAME,       // (name?, style) → imposta stile cornice (Double/Single/Rounded)
    WINDOW_SHADOW,      // (name?, on) → imposta ombreggiatura 3D
    VIEW_GFX,

    // --- MEMORY MAPPED FILES (IO.MEMORYMAP/MMAPPEEK/MMAPPOKE/MMAPREADBYTES/MMAPWRITEBYTES) ---
    MEMORYMAP_OPEN,       // (path) → handle LONG
    MEMORYMAP_PEEK,       // (handle, offset) → BYTE
    MEMORYMAP_POKE,       // (handle, offset, value)
    MEMORYMAP_READBYTES,  // (handle, offset, count) → BYTE()
    MEMORYMAP_WRITEBYTES, // (handle, offset, byteArray[, count])

    // --- CONSOLE (Caption/SendKey/ScrollMode) ---
    CONSOLE_CAPTION,    // (title) → ConsoleService.Title
    CONSOLE_SENDKEY,    // (keys) → KeyboardService.SendKey
    CONSOLE_SCROLLMODE, // (top, bottom) → ConsoleService.SetScrollRegion
    SOUND_LOAD,         // (filePath, handle) → AudioManager.Load
    SOUND_PLAY_FILE,    // (handle, channel, loops) → AudioManager.PlayAsync
    SOUND_VOLUME,       // (volume, channel) → AudioManager.SetVolume

    // --- MOUSE (config — SDL reale via GraphicsManager) ---
    MOUSE_ENABLE,   // (enabled) → SDL_ShowCursor
    MOUSE_SHOW,     // (visible) → SDL_ShowCursor
    MOUSE_SETPOS,   // (x, y) → SDL_WarpMouseInWindow
    MOUSE_CURSOR,   // (cursorId) → SDL_SetCursor
    MOUSE_LIMIT,    // (x1, y1, x2, y2) → clamp per MouseSetPos
    MOUSE_WAIT,     // (nessun arg) → sync point

    // --- CHART (plotting headless — OxyPlot via GraphicsManager) ---
    CHART_CREATE,     // (title, xLabel?, yLabel?) → handle LONG
    CHART_PLOT,       // (handle, x[], y[], plotType, legend?)
    CHART_FINANCIAL,  // (handle, ohlc[], plotType, legend?)
    CHART_CLEAR,      // (handle)
    CHART_CLOSE,      // (handle)
    CHART_RENDER,     // (isSave, handle, ...)

    // --- PALETTE (console — IConsoleService) ---
    PALETTE_SET,      // (index, r, g, b) → Console.SetPaletteColor
    PALETTE_USE,      // (name) → Console.SetActivePalette
    PALETTE_DEFINE,   // (name, colors) → Console.SetActivePalette (define+use)
    PALETTE_REPLACE,  // (name, colors) → Console.SetActivePalette

    // --- FILE LOCK/UNLOCK ---
    FILE_LOCK,        // (fileNumber, recordNumber?)
    FILE_UNLOCK,      // (fileNumber, recordNumber?)

    // --- EVENTI generici (RAISE/ADD/REMOVE HANDLER) ---
    RAISE_EVENT,      // (eventName, args...)
    ADD_HANDLER,      // (eventName, handlerName)
    REMOVE_HANDLER,   // (eventName, handlerName)
    IO_WATCH,         // (path, eventsMask) → FileSystemWatcher
    IO_UNWATCH,       // (path)
    WINDOW_VIEWPORT,  // (x1, y1, x2, y2, screen) → GraphicsManager.SetWindow/ResetViewport
    PALETTE_SAVE,     // (fileName) → salva la palette attiva in JSON
    PALETTE_LOAD,     // (fileName) → carica la palette da JSON
    DRAW_TEXT,        // (text, x, y, rotation?, align, color?) → testo grafico
    VIEW_PRINT,       // (top, bottom) → ConsoleService.SetScrollRegion (0,0 = reset)
    ISAM_RECNO,       // (alias?) → numero record corrente, mancava un dispatch dedicato: ISAM.RECNO
                      // cadeva nel BuiltInFunction.RECNO generico condiviso con SQL (semantica
                      // "area valida?" 0/1, non il vero numero di record)

    // --- TORCH (comandi legacy, nessun valore di ritorno) ---
    TORCH_SET_DEVICE,   // (deviceName) → imposta il device attivo (auto/cpu/cuda/rocm/mlx)
    TORCH_LOAD_LIB,     // () → carica la lib ML (idempotente)
    TORCH_UNLOAD_LIB,   // () → scarica la lib ML
    TORCH_SET_LIB_PATH, // (dir) → imposta la directory delle librerie
    TORCH_INFO,         // () → stampa lo stato (device attivo, lib path, loaded) su console

    // --- DBF: report/query/listing (Cat3 — implementati nel motore C) ---
    DBF_LIST,           // LIST [fields] [TO FILE/PRINT]
    DBF_CREATE_VIEW,    // CREATE VIEW <nome> ...
    DBF_AGGREGATE,      // AGGREGATE <key> TO <file> FIELDS <agg>...
    DBF_REPORT,         // REPORT FORM <file> ...

    // --- TEAM RecursiveMAS R1/R4 (syscall, in coda per non rinumerare TEAM/WORKFLOW 92-105) ---
    TEAM_SET_RECURSION, // AI TEAM nome SET RECURSION n
    TEAM_SET_LATENT,    // AI TEAM nome SET LATENT mode
    TEAM_SET_LINK,      // AI TEAM nome SET LINK which cfg
    TEAM_SET_THOUGHTS,  // AI TEAM nome SET THOUGHTS n
    TEAM_TRAIN_INNER,   // AI TEAM TRAIN INNER team, agent, dataset (R4)
    TEAM_TRAIN_OUTER,   // AI TEAM TRAIN OUTER team, dataset (R4)

    // --- TEAM estensioni §9 (9.3-9.6) ---
    TEAM_SET_DAG,           // AI TEAM nome SET DAG d,l,n (AGoT 9.4)
    TEAM_SET_COMPLEXITY,    // AI TEAM nome SET COMPLEXITY threshold (AGoT 9.4)
    TEAM_SET_REFLECTION,    // AI TEAM nome SET REFLECTION mode (MAR/MIRROR 9.5)
    TEAM_SET_CRITIC,        // AI TEAM nome SET CRITIC personas, judge (MAR 9.5)
    TEAM_SET_PRUNE,         // AI TEAM nome SET PRUNE topK (ReTreVal 9.5)
    TEAM_TRAIN_THINKING,    // AI TEAM TRAIN THINKING nome, dataset (Quiet-STaR 9.3)
    TEAM_TRAIN_ACTOR_CRITIC, // AI TEAM TRAIN ACTOR CRITIC nome, dataset (DPSDP 9.6)
    TEAM_DISTILL_THINKING,  // AI TEAM DISTILL THINKING nome, dataset (Quiet-STaR 9.3)
    TEAM_BROADCAST,         // AI TEAM name BROADCAST message (L1)
    TEAM_REDEFINE,          // AI TEAM name REDEFINE definition (L1)

    // --- SPEED CLOSE (append-only: in coda per NON rinumerare i codici esistenti) ---
    SPEED_CLOSE,            // SPEED CLOSE [alias | DATABASES] → GMB_SYS_SPEED_CLOSE=380

    // --- CONSOLE mode (TEXTMODE n) — in coda per NON rinumerare (append-only) ---
    TEXTMODE,               // TEXTMODE n — modalita' console (0=%SDL,1=%C64,2=%ANSI,3=%SYSTEM)

    // --- Controlli pixel + form (append-only: 400..409, NON rinumerare i precedenti) ---
    SET_MESSAGE = 481,     // (text$) -> MESSAGE dell'ultimo campo @GET
    SET_ERROR = 482,       // (text$) -> ERROR dell'ultimo campo @GET
    PIXEL_CTRL = 400,      // (kind$, name$, spec$, args[]) -> crea controllo pixel
    FORM_FRAME = 401,      // (ms)
    FORM_CLOSED = 402,     // () -> double (1 chiuso)
    FORM_CLOSE = 403,      // ()
    FORM_CTRL_GET = 404,   // (name$, prop$) -> double
    FORM_CTRL_GETS = 405,  // (name$, prop$) -> string
    FORM_CTRL_SET = 406,   // (name$, prop$, num, str$)
    FORM_CTRL_MOVE = 407,  // (name$, x, y, w, h)
    FORM_CTRL_FOCUS = 408, // (name$)
    FORM_CTRL_ZORDER = 409,// (name$, front)
    FORM_LAST_HANDLE = 410,// () -> handle dell'ultimo controllo creato (ID h)
    FORM_CLICKED = 411,    // (handle) -> 1 se l'ultimo evento di quel controllo e' CLICK
    FORM_DBLCLICKED = 412, // (handle)
    FORM_CHANGED = 413,    // (handle)
    FORM_GOTFOCUSED = 414, // (handle)
    FORM_LOSTFOCUSED = 415,// (handle)
    MOUSE_CLICKED = 416,   // () -> 1 se l'ultimo evento mouse globale e' CLICK
    MOUSE_DBLCLICKED = 417,// ()
    MOUSE_PRESSED = 418,   // () -> 1 se l'ultimo evento mouse globale e' MOUSEDOWN
    KEY_PRESSED = 419,     // () -> 1 se un KEYPRESS globale e' avvenuto (sticky)
    FORM_SET_EVENT_ID = 420,// (handle, event$, sub$) -> registra/rimuove (sub$="" = STOP)
    FORM_FIRE = 421,       // (handle, event$) -> innalza un evento controllo (sincrono)
    MESSAGE_OP,      // MESSAGE <verbo>: (subop, a, b, c)
    ON_MESSAGE,      // ON MESSAGE <sub> CALL <handler>: (sub, handler)
    TUI_NUMERICUPDOWN = 424, // NUMERICUPDOWN var, r, c, len, min, max, step
    TUI_STARRATING = 425,    // STARRATING var, r, c, len, max, value
    TUI_SCROLLBAR = 426,     // SCROLLBAR var, r, c, len, min, max, value
    TUI_SCROLLVIEW = 427,    // SCROLLVIEW var, r, c, w, h, content()
    TUI_LABEL = 428,         // LABEL r, c, w, "text" [INTO var]
    TUI_DATALIST = 429,      // DATALIST var, r, c, w, h, items()
    TUI_PROPERTYGRID = 430,  // PROPERTYGRID var, r, c, w, h, items()
    TUI_LOGVIEW = 431,       // LOGVIEW var, r, c, w, h, records()
    TUI_HEXVIEW = 432,       // HEXVIEW var, r, c, w, h, data$
    TUI_BIGTEXT = 433,       // BIGTEXT r, c, "text" [INTO var]
    TUI_CODEAREA = 434,      // CODEAREA var, r, c, w, h, lines()
    TUI_REORDERLISTBOX = 435, // REORDERLISTBOX var, r, c, w, h, items()
    TUI_ALERTBOX = 436,      // ALERTBOX r, c, w, h, "text" [INTO var]
    TUI_CONFIRMATIONBOX = 437, // CONFIRMATIONBOX var, r, c, w, h, "text"
    TUI_FILEEXPLORER = 438,  // FILEEXPLORER var, r, c, w, h, "path"
    TUI_DASHBOARD = 439,     // DASHBOARD var, r, c, w, h, metrics()
    TUI_SPLITTER = 451,      // SPLITTER var, r, c, w, h, orient
    TUI_CONTEXTMENU = 452,   // CONTEXTMENU var, r, c, w, h, items()
    ISAM_CLOSE = 440,        // ISAM CLOSE [alias]: chiude l'area ISAM (arg: alias stringa o nil = area corrente). Valore esplicito: allineato a GMB_SYS_ISAM_CLOSE (gmb_db.h).
    FORM_CTRL_ADD = 441,     // CONTROL ADD instance, x, y, w, h -> registra un UserControl (classe con metodo Paint)
    FORM_CTRL_REMOVE = 442,  // CONTROL REMOVE instance -> deregistra/Unload il UserControl
    FORM_CTRL_DRAW = 443,    // CONTROL DRAW handle, op, a, b, c, d, str$ -> primitiva del GraphicsContext
    CHART_SET = 444,         // CHART SET handle, "prop", num, "str" -> configurazione grafico
    CHART_GET = 445,         // CHART GET handle, "prop" -> double (INTO var)
    CHART_GETS = 446,        // CHART GETS handle, "prop" -> string (INTO var$)
    CHART_DRAW = 447,        // CHART DRAW handle, "op", args[] -> id (INTO var)
    FORM_CTRL_INVALIDATE = 448, // CONTROL INVALIDATE name -> marca da ridisegnare (§11.7)
    FORM_CTRL_REFRESH = 449,    // CONTROL REFRESH name -> repaint (§11.7)
    FORM_BIND_UC_EVENT = 450,   // (§11.7-3) handle, evIndex, method$, instance -> evento UserControl → metodo-istanza (task GPM)
    PROGRAM_EXIT = 453,         // (n) -> EXIT CODE del processo (FUNCTION Main return); consuma n e pusha 0
    SIGNAL_SUBSCRIBE = 454,     // SIGNAL SUBSCRIBE: (id, types, asset, market, symbols, timeframe) — gmb_signal.h
    ON_SIGNAL = 455,            // ON SIGNAL id CALL handler: (id, handler) — arità 4/5 risolta a runtime
    SIGNAL_EMIT = 456,          // SIGNAL EMIT: (type, symbol, value, asset, market, timeframe)
    SIGNAL_UNSUBSCRIBE = 457,   // SIGNAL UNSUBSCRIBE: (id) — "" = tutte
    SIGNAL_PING = 458,          // SIGNAL PING: nessun argomento
    DBF_CLOSE_AREA = 459,       // DBF CLOSE <alias|area>: chiude SOLO l'area indicata (1 arg)
    CANVAS_OP = 460,            // CANVAS <OP> h, ... , path$ -> handle/colore/dimensione (7 argomenti)
    SCREEN_COORDS = 461,        // SCREEN ... USE CELLS|PIXELS: (mode) -> spazio coordinate DICHIARATO dei controlli
                                //   -1 = AUTO (nessuna clausola), 1 = CELLE, 0 = PIXEL. Il motore e' il runtime C
                                //   (gmb_gfx_set_coord_mode): stessa fonte per TUTTI i backend.

    // --- MOTORE 3D / WORLD (2026-11-19, ponte C#): comandi del dominio WORLD. Stato solo nel
    // runtime C: PCodeProcessor e gmb_vm_core.c inoltrano alla facciata gmb_world_* (§0bis). ---
    WORLD_LOAD = 462,       // (path)            → gmb_world_load
    WORLD_CLOSE = 463,      // ()                → gmb_world_free
    WORLD_TICK = 464,       // (secondi)         → gmb_world_tick
    WORLD_SECMOVE = 465,    // (settore, v, pavimento[, soffitto])
    WORLD_HEIGHT = 466,     // (settore)         → ferma il mover
    WORLD_ANIM = 467,       // (settore, prima, quante, fps)
    WORLD_SCROLL = 468,     // (settore, what, u/s, v/s)
    WORLD_LIGHTFX = 469,    // (settore, modo, amount, rate)
    WORLD_LAMP = 470,       // (x, y, z, raggio, livello)
    WORLD_SECMOVE_CEIL = 471, // (settore, v, pavimento, soffitto): arità diversa da SECMOVE,
                              // quindi syscall separata — l'esecutore non riceve l'argc.
    WORLD_PORTALHOLE = 619, // (settore, x0, y0, x1, y1, to) → gmb_world_portalhole

    // --- TEMPO A PASSO FISSO / CLOCK (2026-11-20): comandi del dominio CLOCK. Stato solo nel
    // runtime C: PCodeProcessor e gmb_vm_core.c inoltrano alla facciata gmb_clock_frame_* (§0bis).
    // 472..475 restano al delegate CONSOLE (nessun codice C# li usa): si parte da 476. ---
    CLOCK_PAUSE = 476,      // ()        → gmb_clock_frame_pause(1)
    CLOCK_RESUME = 477,     // ()        → gmb_clock_frame_pause(0)
    CLOCK_SCALE = 478,      // (secondi) → gmb_clock_frame_set_scale
    CLOCK_FPS = 479,        // (freq)    → gmb_clock_frame_set_fps

    // --- MOTORE 3D / SCENE (2026-11-24, P3): comandi del renderer mesh. Stato solo nel runtime C:
    // PCodeProcessor e gmb_vm_core.c inoltrano alla facciata gmb_scene_* (§0bis). Un verbo, una
    // syscall (l'esecutore non riceve l'arità, ma ogni verbo ha arità fissa). ---
    // 480 libero; 481/482 sono SET_MESSAGE/SET_ERROR (console legacy, ordine storico): la
    // numerazione SCENE parte da 483 per non rubare un codice a chi lo usa già.
    SCENE_RESET = 483,      // ()                        → gmb_scene_reset
    SCENE_VIEW = 484,       // (w, h, fov)               → gmb_scene_view
    SCENE_TEXTURE = 485,    // (celle)                   → gmb_scene_checker
    SCENE_OBJECT = 486,     // (r, g, b)                 → gmb_scene_object
    SCENE_VERTEX = 487,     // (x, y, z, u, v)           → gmb_scene_vertex
    SCENE_QUAD = 488,       // (a, b, c, d)              → gmb_scene_quad
    SCENE_BOX = 489,        // (x0, y0, z0, x1, y1, z1)  → gmb_scene_box
    SCENE_OBJPOS = 490,     // (x, y, z, yaw)            → gmb_scene_objpos
    SCENE_CAMERA = 491,     // (x, y, z, yaw, pitch)     → gmb_scene_camera
    SCENE_RENDER = 492,     // ()                        → gmb_scene_render
    SCENE_SAVE = 493,       // (path)                    → gmb_scene_save
    SCENE_LIGHT = 494,      // (dx, dy, dz, livello)     → gmb_scene_light
    SCENE_SMOOTH = 495,     // (on)                      → gmb_scene_smooth
    SCENE_ALPHA = 496,      // (on)                      → gmb_scene_alpha
    SCENE_TWOSIDED = 497,   // (on)                      → gmb_scene_twosided
    SCENE_PRESENT = 498,    // ()                        → gmb_scene_present
    // P4 (motore 3D): lampade, fog, FAR, cielo, colormap a 32 livelli, thing, flag di oggetto.
    SCENE_LAMP = 499,       // (n, x, y, z, raggio, quantità)          → gmb_scene_lamp
    SCENE_LAMP_SPOT = 500,  // (n, x, y, z, raggio, quantità, dx, dy, dz, angolo) → gmb_scene_lamp_spot
    SCENE_FOG = 501,        // (distanza) | (distanza, r, g, b)        → gmb_scene_fog / gmb_scene_fog_color
    SCENE_FAR = 502,        // (distanza)                              → gmb_scene_far
    SCENE_SKY = 503,        // (repeat, shift)                         → gmb_scene_sky
    SCENE_COLORMAP = 504,   // ()                                      → gmb_scene_colormap
    SCENE_THING = 505,      // (n, x, y, z, w, h)                      → gmb_scene_thing
    SCENE_OBJECT_FLAGS = 506, // (r, g, b, flags, luce)                → gmb_scene_object_flags
    SCENE_VERTEX_N = 507,   // (x, y, z, u, v, nx, ny, nz)             → gmb_scene_vertex_n
    SCENE_AA = 508,         // (on)                                    → gmb_scene_aa
    // SCENE PICK on|off: buffer di id per pixel, additivo e spento di default.
    SCENE_PICK = 509,       // (on)                                    → gmb_scene_pick_enable
    // P5 — superficie interattiva (specifica §3.3). In coda: i codici sono canonici.
    SCENE_ZONE = 510,       // (id, x1, y1, x2, y2, z1, z2 [, tag])     → gmb_scene_zone
    SCENE_PLAYER = 511,     // (raggio, altezza, occhio, step)         → gmb_scene_player
    SCENE_MOVE = 512,       // (avanti, destra)                        → gmb_scene_move
    SCENE_TURN = 513,       // (dyaw, dpitch)                          → gmb_scene_turn
    SCENE_LIFT = 514,       // (dy)                                    → gmb_scene_lift
    // P5/M-KEY — keyframe TRS degli oggetti e tempo di scena. In coda (codici canonici).
    SCENE_KEY = 515,        // (o, t, x, y, z, yaw, pitch, roll)       → gmb_scene_key
    SCENE_TIME = 516,       // (t)                                     → gmb_scene_time
    // P5/M-LOD — livello di dettaglio per oggetto: oltre `dist` si disegna la
    // geometria dell'oggetto `mesh`. In coda (codici canonici).
    SCENE_LOD = 517,        // (o, dist, mesh)                         → gmb_scene_lod
    // P5/M-INST — instancing per materiale: geometria e materiale dell'oggetto
    // `src`, trasformazione e tinta di `o`. In coda (codici canonici).
    SCENE_INSTANCE = 518,   // (o, src)                                → gmb_scene_instance
    // P5/M-SKIN — skinning a 64 ossa: scheletro, posa di un osso (forma corta e
    // forma con pitch/roll) e peso di un vertice. In coda (codici canonici).
    SCENE_BONES = 520,      // (n)                                     → gmb_scene_bones
    SCENE_POSEBONE = 521,   // (b, x, y, z, yaw)                       → gmb_scene_posebone
    SCENE_POSEBONE_TRS = 522, // (b, x, y, z, yaw, pitch, roll)        → gmb_scene_posebone_trs
    SCENE_WEIGHT = 523,     // (o, v, bone, w)                         → gmb_scene_weight
    // P5/M-SKIN-KEY — piste di chiavi degli ossi: chiave al tempo di scena,
    // forma corta e forma con pitch/roll (le campiona RENDER).
    SCENE_ANIM = 524,       // (b, t, x, y, z, yaw)                    → gmb_scene_anim
    SCENE_ANIM_TRS = 525,   // (b, t, x, y, z, yaw, pitch, roll)       → gmb_scene_anim_trs
    // LAYOUT — WINDOW RESIZE w, h: ridimensiona la pagina LOGICA (percorso pixel e
    // percorso a celle) e riapplica il LAYOUT dei controlli (EXPAND/ANCHOR/ALIGN).
    // Unica implementazione nel runtime C (gmb_window_resize), condivisa da VM/C.
    WINDOW_RESIZE = 519,    // (w, h)                                  → gmb_window_resize
    // HANDLE del controllo appena creato, uniforme sui due registry (pixel e celle).
    // Serve ai compilatori che non hanno un INTO (o che debbono leggere l'handle di un
    // controllo creato per nome): stessa sorgente di CONTROL GET "nome","handle".
    CONTROL_LAST_HANDLE = 526, // ()                                   → gmb_control_last_handle
    // P6/M-SND — audio posizionale: sorgente con tono e posizione; il listener è la
    // camera e il pan si applica al PCM sintetizzato. In coda (codici canonici).
    SCENE_SOUND = 527,      // (n, freq, dur, x, y, z, dist, vol)       → gmb_scene_sound
    // P8/M-MESH — SCENE LOAD: modello OBJ / gmb-3d kind:"mesh" / GLB. Due codici per
    // le due forme (oggetto corrente / oggetto esplicito), come KEY/ANIM/LAMP.
    SCENE_LOAD = 531,       // (path$)                                   → gmb_scene_load
    SCENE_LOAD_OBJ = 532,   // (path$, o)                                → gmb_scene_load_obj
    // PALETTE DEI COMANDI (overlay Ctrl+K): `PALETTE <verbo> args…` sullo STESSO registro
    // del C99Native. Argomenti: verbo$ poi n argomenti; ognuno è seguito da un flag
    // (1=stringa, 0=numero) così `KEY 6658` resta numerico e `ADD "id","titolo"` stringhe.
    // La logica è UNA nel runtime C condiviso (`gmb_palette_command_n`).
    PALETTE_COMMAND = 528,  // (verbo$, arg1, isStr1, …)               → gmb_palette_command_n
    // PEEK/POKE della memoria VIRTUALE del programma (64 KB, gmb_peek.c) e DESIGN.
    // In coda, con valore ESPLICITO: la testa dell'enum è implicita e un inserimento a metà
    // rinumererebbe tutti i codici successivi (chunk C# ↔ gmb_syscall_codes.h disallineati).
    MEMORY_POKE = 529,      // (indirizzo, valore)                     → gmb_poke
    DESIGN = 530,           // (id, righe$)                            → gmb_gfx_design
    // P7 blocco 8 — LAYER: i cinque layer indicizzati del riferimento. In coda
    // (mai rinumerare); stesso ordine in native/gmb_vm_c/gmb_syscall_codes.h.
    LAYER_CREATE = 533,     // (kind, w, h)               → gmb_layers_create (lascia l'id)
    LAYER_FREE = 534,       // (id)                       → gmb_layers_free
    LAYER_PRIORITY = 535,   // (id, p)                    → gmb_layers_set_priority
    LAYER_CLEAR = 536,      // (id, indice)               → gmb_layers_clear
    LAYER_SET = 537,        // (id, x, y, indice)         → gmb_layers_set
    LAYER_GET = 538,        // (id, x, y)                 → gmb_layers_get (lascia l'indice)
    LAYER_BLIT = 539,       // ()                         → gmb_layers_blit_page
    LAYER_PALETTE = 540,    // (id, indice, rgb)          → gmb_layers_set_palette_entry
    // P7 blocco 8bis (2026-11-30): le due operazioni globali dei layer.
    LAYER_BACKDROP = 541,   // (rgb)                      → gmb_layers_set_backdrop
    LAYER_RESET = 542,      // ()                         → gmb_layers_reset
    // P7 blocco 4 — TEXTSCREEN: lo schermo di testo 80×25 a celle. In coda (mai rinumerare);
    // stesso ordine in native/gmb_vm_c/gmb_syscall_codes.h.
    TEXTSCREEN_ON = 543,     // ()            → gmb_gfx_textscreen_set(1)
    TEXTSCREEN_OFF = 544,    // ()            → gmb_gfx_textscreen_set(0)
    TEXTSCREEN_CLEAR = 545,  // ()            → gmb_gfx_textscreen_clear
    TEXTSCREEN_PEN = 546,    // (fg, bg)      → gmb_gfx_textscreen_pen
    TEXTSCREEN_LOCATE = 547, // (col, row)    → gmb_gfx_textscreen_locate
    TEXTSCREEN_WRITE = 548,  // (testo$)      → gmb_gfx_textscreen_write
    TEXTSCREEN_SCROLL = 549, // (righe)       → gmb_gfx_textscreen_scroll
    TEXTSCREEN_RENDER = 550, // ()            → gmb_gfx_textscreen_render
    // P7 blocco 5 — PRINT USING: (formato, v1..vn, n) → riga formattata (STRINGA sullo stack).
    // Il formattatore a campi è uno solo (gmb_print_using.c, runtime condiviso): PCodeVM e VM/C
    // chiamano rispettivamente IlRuntime.PrintUsing e gmb_print_using_stmt.
    PRINT_USING = 551,       // (fmt, v1..vn, n) → stringa formattata
    // P7 blocco 7 — FORMDECL: UI dichiarativa sopra il modello form esistente. In coda
    // (mai rinumerare); stesso ordine in native/gmb_vm_c/gmb_syscall_codes.h.
    FORMDECL_LOAD = 552,     // (yaml$)              → gmb_form_decl_live_load
    FORMDECL_SET = 553,      // (nome$, valore)      → gmb_form_decl_live_set_value
    FORMDECL_PUT = 554,      // (nome$, testo$)      → gmb_form_decl_live_set_text
    FORMDECL_CLEAR = 555,    // ()                   → gmb_form_decl_live_clear
    // SCENE v2 — indirizzamento per oggetto (piano §4.2). In coda, come FORMDECL_CLEAR: nessun
    // codice esistente si rinumera. `o` è 1..nobj (ordine di dichiarazione, come KEY/LOD/INSTANCE).
    SCENE_CLEAR = 556,       // ()                                   → gmb_scene_clear
    SCENE_FACE = 557,        // (o, a, b, c)                         → gmb_scene_face
    SCENE_OBJPOS_O = 558,    // (o, x, y, z, yaw)                    → gmb_scene_objpos_o
    SCENE_OBJSHOW = 559,     // (o, on)                              → gmb_scene_obj_show
    SCENE_OBJLIGHT = 560,    // (o, livello)                         → gmb_scene_obj_light
    // SCENE v2 — superficie residua (2026-12-01): texture con handle, forme a oggetto
    // esplicito e verbi per-thing. In coda: nessun codice esistente si rinumera.
    SCENE_TEXTURE_SLOT = 561,      // (n, celle)                        → gmb_scene_texture_slot
    SCENE_TEXTURE_SLOT_FILE = 562, // (n, path)                         → gmb_scene_texture_slot_file
    SCENE_OBJECT_SEL = 563,        // (o)                               → gmb_scene_object_sel
    SCENE_OBJECT_FLAGS_SEL = 564,  // (o, flags)                        → gmb_scene_object_flags_sel
    SCENE_VERTEX_O = 565,          // (o, x, y, z, u, v)                → gmb_scene_vertex_o
    SCENE_VERTEX_NO = 566,         // (o, x, y, z, u, v, nx, ny, nz)    → gmb_scene_vertex_no
    SCENE_BOX_O = 567,             // (o, x0, y0, z0, x1, y1, z1)       → gmb_scene_box_o
    SCENE_THING_POS = 568,         // (n, x, y, z)                      → gmb_scene_thing_pos
    SCENE_THING_TEX = 569,         // (n, tex)                         → gmb_scene_thing_tex
    SCENE_THING_OFF = 570,         // (n, uo, vo)                      → gmb_scene_thing_off
    SCENE_THING_LIGHT = 571,       // (n, livello)                     → gmb_scene_thing_light
    SCENE_THING_TRANS = 572,       // (n, on)                          → gmb_scene_thing_trans
    SCENE_THING_MOVE = 573,        // (n, dx, dy, dz)                  → gmb_scene_thing_move
    // Scissor della vista (P3, §4.2): stessa VIEW, forma a 5 argomenti = origine nella
    // pagina 2D + target. In coda: nessun codice esistente si rinumera.
    SCENE_VIEW_AT = 574,           // (x, y, w, h, fov)                → gmb_scene_view_at
    // Overlay diagnostico (M-DEBUG): wireframe, frustum, normali.
    SCENE_DEBUG = 575,             // (modo 0..3)                      → gmb_scene_debug

    /* DBF GET su una variabile UDT TIPIZZATA (`DIM g AS Row : DBF GET g`).
     * Pila: src (dict nome→valore del record) e dest (istanza UDT, dict con
     * `__class__.FieldNames` per symbolId). Il caso riempie i campi dell'istanza per NOME
     * (i nomi su disco possono essere troncati a 10 caratteri): i membri veri della struct
     * li legge OP_LOAD_MEMBER per symbolId, e il dict del record è chiavizzato per nome.
     * Emesso SOLO dal compilatore PCode; IL/VM-C/C99Native non lo usano. */
    DBF_FILL_UDT = 576,

    // P8/M-LINE — SCENE LINE: un segmento 3D con profondità (geometria dell'oggetto,
    // non l'overlay di SCENE DEBUG). Due codici come LOAD: oggetto corrente o esplicito.
    // In coda: nessun codice esistente si rinumera. Stesso valore in gmb_syscall_codes.h.
    SCENE_LINE = 577,       // (x1, y1, z1, x2, y2, z2)                → gmb_scene_line
    SCENE_LINE_O = 578,     // (o, x1, y1, z1, x2, y2, z2)             → gmb_scene_line_o
    // P10 (piano §P10.2) — terreno georeferenziato: campo in memoria, ancora ENU, tile.
    // In coda: nessun codice esistente si rinumera. Stessi valori in gmb_syscall_codes.h.
    SCENE_TERRAIN_RESET = 579,   // ()                                 → gmb_scene_terrain_reset
    SCENE_TERRAIN_GRID = 580,    // (n, minlon, minlat, maxlon, maxlat) → gmb_scene_terrain_grid
    SCENE_TERRAIN_NODE = 581,    // (i, j, z)                          → gmb_scene_terrain_node
    SCENE_TERRAIN_ORIGIN = 582,  // (lon, lat, h)                      → gmb_scene_terrain_origin
    SCENE_TERRAIN_TILE = 583,    // (lod, x, y)                        → gmb_scene_terrain_tile
    // Far del tronco di vista sulla VIEW (P10): forma a 4 argomenti di SCENE VIEW.
    // In coda: nessun codice esistente si rinumera.
    SCENE_VIEW_FAR = 584,        // (w, h, fov, far)                   → gmb_scene_view_far
    // P10.3 (piano §P10.3) — selezione LOD e residenza automatica dei tile.
    // In coda: nessun codice esistente si rinumera. Stessi valori in gmb_syscall_codes.h.
    SCENE_TERRAIN_SSE = 585,      // (pixel)                            → gmb_scene_terrain_sse
    SCENE_TERRAIN_RESIDENT = 586, // (n)                                → gmb_scene_terrain_resident
    SCENE_TERRAIN_UPDATE = 587,   // ()                                 → gmb_scene_terrain_update
    // P10.4 (piano §P10.4) — morphing quantizzato e skirts di bordo.
    // In coda: nessun codice esistente si rinumera. Stessi valori in gmb_syscall_codes.h.
    SCENE_TERRAIN_MORPH = 588,       // (on)                            → gmb_scene_terrain_morph
    SCENE_TERRAIN_MORPHFACTOR = 589, // (t)                             → gmb_scene_terrain_morphfactor
    SCENE_TERRAIN_SKIRT = 590,       // (metri)                         → gmb_scene_terrain_skirt
    // P10.5/P10.6 (piano §P10.5/P10.6) — lettori MBTiles/TMS/XYZ e cache su disco.
    // In coda: nessun codice esistente si rinumera. Stessi valori in gmb_syscall_codes.h.
    SCENE_TERRAIN_SOURCE = 591,   // (kind$, path$)                  → gmb_scene_terrain_source
    SCENE_TERRAIN_ENCODING = 592, // (k, scale)                      → gmb_scene_terrain_encoding
    SCENE_TERRAIN_CACHE = 593,    // (dir$, MB)                      → gmb_scene_terrain_cache
    SCENE_TERRAIN_OFFLINE = 594,  // (on)                            → gmb_scene_terrain_offline
    // Resti di P10 — griglia della piramide e campo n×n in blocco.
    SCENE_TERRAIN_PROFILE = 595,      // (mode [, maxlod])            → gmb_scene_terrain_profile
    SCENE_TERRAIN_HEIGHTFIELD = 596,  // (n, z())                     → gmb_scene_terrain_heightfield
    // SET NEAR/SOFTSEEK ON|OFF (Clipper): un SEEK fallito lascia il record pointer a EOF
    // (OFF, default) oppure sul record piu' vicino (ON). Stessi valori in gmb_syscall_codes.h.
    DBF_SET_NEAR = 597,           // (on)                            → gmb_db_dbf_set_near
    // LOCATE FOR <cond> / CONTINUE (Clipper): scansione fisica, FOUND()/EOF() aggiornati.
    DBF_LOCATE = 598,             // (cond-text)                     → gmb_db_dbf_locate
    DBF_CONTINUE = 599,           // ()                              → gmb_db_dbf_continue
    // SET UNIQUE ON|OFF: il prossimo INDEX ON crea un indice UNIQUE (una voce per chiave).
    DBF_SET_UNIQUE = 600,         // (on)                            → gmb_db_dbf_set_unique
    // SET INDEX TO <lista>: (path, closeFirst) per ogni indice; closeFirst=1 il primo.
    DBF_SET_INDEX = 601,          // (path, closeFirst)              → gmb_db_dbf_set_index
    // SET RELATION OFF INTO <figlio>: rimuove UNA relazione uscente dal padre corrente.
    DBF_CLEAR_RELATION = 602,     // (childAlias)                    → gmb_db_dbf_clear_relation_from
    // COPY STRUCTURE EXTENDED (destPath) e CREATE <file> FROM <struttura> (destPath, structPath).
    DBF_COPY_STRUCTURE_EXTENDED = 604,
    DBF_CREATE_FROM = 605,
    // P11.1b — immagine del terreno: percorso e box facoltativo. In coda: nessun
    // codice esistente si rinumera. Stesso valore in gmb_syscall_codes.h.
    SCENE_TERRAIN_IMAGE = 606,        // (file$, haveBox, w, s, e, n)     → gmb_scene_terrain_image
    // P11.2 — finestra della riancoratura dell'origine ENU. In coda: nessun
    // codice esistente si rinumera. Stesso valore in gmb_syscall_codes.h.
    SCENE_TERRAIN_REANCHOR = 607,     // (km)                             → gmb_scene_terrain_reanchor
    // P11.4 — ombra del rilievo: flag ON/OFF. In coda: nessun codice esistente si
    // rinumera. Stesso valore in gmb_syscall_codes.h.
    SCENE_TERRAIN_SHADOW = 608,       // (on)                             → gmb_scene_terrain_shadow
    // P11.5 — acqua del terreno: quota z e colore facoltativo (-1 = default).
    // In coda: nessun codice esistente si rinumera. Stesso valore in gmb_syscall_codes.h.
    SCENE_TERRAIN_WATER = 609,        // (z, colore)                      → gmb_scene_terrain_water
    // P11.6 — normal map / dettaglio: file$ e periodo facoltativo (-1 = default).
    SCENE_TERRAIN_DETAIL = 610,       // (file$, metri)                   → gmb_scene_terrain_detail
    // P11.7 — scrittura del rilievo in un tile XYZ/TMS: path facoltativo ("" = sorgente).
    SCENE_TERRAIN_BAKETILE = 611,     // (lod, x, y, path$)               → gmb_scene_terrain_baketile
    // P11.8 — ondulazione del geoide: flag ON/OFF. In coda: nessun codice esistente si
    // rinumera. Stesso valore in gmb_syscall_codes.h.
    SCENE_TERRAIN_GEOID = 612,        // (on)                             → gmb_scene_terrain_geoid
    // P11.9 — tile vettoriali: file GeoJSON proiettato sul rilievo. In coda: nessun
    // codice esistente si rinumera. Stesso valore in gmb_syscall_codes.h.
    SCENE_TERRAIN_VECTOR = 613,       // (path$)                          → gmb_scene_terrain_vector
    // PH — renderer hardware: scelta del renderer (default auto). In coda: nessun
    // codice esistente si rinumera. Stesso valore in gmb_syscall_codes.h.
    SCENE_HARDWARE = 614,             // ()                               → gmb_scene_hardware
    SCENE_SOFTWARE = 615,             // ()                               → gmb_scene_software
    // M-SHADOWS — ombre della direzionale: 0 spento, 1 mappa dura, 2 PCF 2×2.
    // In coda: nessun codice esistente si rinumera. Stesso valore in gmb_syscall_codes.h.
    SCENE_SHADOWS = 616,              // (modo 0..2)                      → gmb_scene_shadows
    // M-FX — post-effect sul frame: 0 spento, 1 vignette, 2 FXAA-lite, 3 entrambi.
    // In coda: nessun codice esistente si rinumera. Stesso valore in gmb_syscall_codes.h.
    SCENE_FX = 617,                   // (modo 0..3)                      → gmb_scene_fx
    // M-PARTICLE — particelle billboard: slot, posizione, lato e colore.
    // In coda: nessun codice esistente si rinumera. Stesso valore in gmb_syscall_codes.h.
    SCENE_PARTICLE = 618,             // (n, x, y, z, size, r, g, b)      → gmb_scene_particle
}

/// <summary>
/// Definisce i codici per i tipi di contenuto speciali gestiti dal runtime.
/// </summary>
public enum ContentTypeCode : byte
{
    Default = 0, // File di testo o binario standard
    Json = 1,
    // In futuro potremmo aggiungere: Xml = 2, Csv = 3, etc.
}