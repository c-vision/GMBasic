/* ============================================================================
 * gmb_ide_cmd.c — Registro dei comandi dell'IDE (gmb_ide_cmd.h).
 *
 * Catalogo unico per GUI/TUI/LSP + dispatch verso gli handler dell'host +
 * comandi di testo puri (nessuno stato, testabili senza UI).
 * ============================================================================ */
#include "gmb_ide_cmd.h"
#include "gmb_runtime.h"      /* gmb_paths_* per il percorso della keymap utente */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>

/* ============================================================================
 * Catalogo. Gli id sono stabili: sono la chiave che l'utente lega a un tasto,
 * quindi non si rinominano (se ne aggiunge uno nuovo e si ritira il vecchio).
 * ============================================================================ */
static const gmb_ide_cmd_t kCmds[] = {
    /* ---- File ---- */
    { "file.new",              "File: New",                      "cmd+n",         "",              GMB_IDE_CMD_APP,    "Nuovo documento" },
    { "file.open",             "File: Open...",                  "cmd+o",         "",              GMB_IDE_CMD_APP,    "Apre un sorgente .bas/.inc" },
    { "file.openProject",      "File: Open Project...",          "",              "",              GMB_IDE_CMD_APP,    "Apre un progetto (.gmbide.json)" },
    { "file.save",             "File: Save",                     "cmd+s",         "editor_focus",  GMB_IDE_CMD_TEXT,   "Salva il documento attivo" },
    { "file.saveAs",           "File: Save As...",               "cmd+shift+s",   "editor_focus",  GMB_IDE_CMD_TEXT,   "Salva con un altro nome" },
    { "file.saveAll",          "File: Save All",                 "",              "project_open",  GMB_IDE_CMD_APP,    "Salva tutti i documenti modificati" },
    { "file.close",            "File: Close",                    "cmd+w",         "",              GMB_IDE_CMD_WINDOW, "Chiude il documento attivo" },
    { "file.exit",             "File: Exit",                     "cmd+q",         "",              GMB_IDE_CMD_APP,    "Esce dall'IDE" },

    /* ---- Edit ---- */
    { "edit.undo",             "Edit: Undo",                     "cmd+z",         "editor_focus",  GMB_IDE_CMD_TEXT,   "Annulla l'ultima modifica" },
    { "edit.redo",             "Edit: Redo",                     "cmd+shift+z",   "editor_focus",  GMB_IDE_CMD_TEXT,   "Ripete la modifica annullata" },
    { "edit.cut",              "Edit: Cut",                      "cmd+x",         "editor_focus",  GMB_IDE_CMD_TEXT,   "Taglia la selezione" },
    { "edit.copy",             "Edit: Copy",                     "cmd+c",         "editor_focus",  GMB_IDE_CMD_TEXT,   "Copia la selezione" },
    { "edit.paste",            "Edit: Paste",                    "cmd+v",         "editor_focus",  GMB_IDE_CMD_TEXT,   "Incolla" },
    { "edit.selectAll",        "Edit: Select All",               "cmd+a",         "editor_focus",  GMB_IDE_CMD_TEXT,   "Seleziona tutto" },
    { "edit.complete",         "Edit: Complete Word",            "ctrl+space",    "editor_focus",  GMB_IDE_CMD_TEXT,   "Completion dal modello gmb_ide" },
    { "edit.gotoDefinition",   "Edit: Go to Definition",         "f12",           "editor_focus",  GMB_IDE_CMD_TEXT,   "Salta alla definizione del simbolo" },
    { "edit.references",       "Edit: Find References",          "shift+f12",     "editor_focus",  GMB_IDE_CMD_TEXT,   "Elenca gli usi del simbolo" },
    { "edit.rename",           "Edit: Rename Symbol",            "f2",            "editor_focus",  GMB_IDE_CMD_TEXT,   "Rinomina il simbolo (args: from,to)" },
    { "edit.snippet",          "Edit: Insert Snippet...",        "",              "editor_focus",  GMB_IDE_CMD_TEXT,   "Inserisce uno snippet (args: kind)" },
    { "edit.toggleComment",    "Edit: Toggle Comment",           "cmd+/",         "editor_focus",  GMB_IDE_CMD_TEXT,   "Commenta o de-commenta le righe" },
    { "edit.indent",           "Edit: Indent",                   "cmd+]",         "editor_focus",  GMB_IDE_CMD_TEXT,   "Aumenta l'indentazione (args: tab)" },
    { "edit.outdent",          "Edit: Outdent",                  "cmd+[",         "editor_focus",  GMB_IDE_CMD_TEXT,   "Riduce l'indentazione (args: tab)" },
    { "edit.trimTrailing",     "Edit: Trim Trailing Whitespace", "",              "editor_focus",  GMB_IDE_CMD_TEXT,   "Toglie spazi in coda alle righe" },
    { "edit.duplicateLine",    "Edit: Duplicate Lines",          "cmd+d",         "editor_focus",  GMB_IDE_CMD_TEXT,   "Duplica il blocco selezionato" },
    { "edit.deleteLine",       "Edit: Delete Lines",             "cmd+shift+k",   "editor_focus",  GMB_IDE_CMD_TEXT,   "Cancella le righe selezionate" },
    { "edit.moveLineUp",       "Edit: Move Lines Up",            "alt+up",        "editor_focus",  GMB_IDE_CMD_TEXT,   "Sposta il blocco su di una riga" },
    { "edit.moveLineDown",     "Edit: Move Lines Down",          "alt+down",      "editor_focus",  GMB_IDE_CMD_TEXT,   "Sposta il blocco giu' di una riga" },
    { "edit.transformUpper",   "Edit: To Upper Case",            "",              "editor_focus",  GMB_IDE_CMD_TEXT,   "Maiuscole nel blocco selezionato" },
    { "edit.transformLower",   "Edit: To Lower Case",            "",              "editor_focus",  GMB_IDE_CMD_TEXT,   "Minuscole nel blocco selezionato" },
    { "edit.sortLines",        "Edit: Sort Lines",               "",              "editor_focus",  GMB_IDE_CMD_TEXT,   "Ordina le righe (senza distinzione di caso)" },
    { "edit.joinLines",        "Edit: Join Lines",               "",              "editor_focus",  GMB_IDE_CMD_TEXT,   "Unisce le righe in una sola" },

    /* ---- View ---- */
    { "view.outline",          "View: Toggle Outline",           "",              "",              GMB_IDE_CMD_WINDOW, "Mostra/nasconde l'outline dei simboli" },
    { "view.lineNumbers",      "View: Toggle Line Numbers",      "",              "",              GMB_IDE_CMD_WINDOW, "Mostra/nasconde i numeri di riga" },
    { "view.outputPanel",      "View: Toggle Output Panel",      "f4",            "",              GMB_IDE_CMD_WINDOW, "Pannello di output" },
    { "view.watchPanel",       "View: Toggle Watch Panel",       "",              "",              GMB_IDE_CMD_WINDOW, "Pannello watch del debug" },
    { "view.callStackPanel",   "View: Toggle Call Stack",        "",              "",              GMB_IDE_CMD_WINDOW, "Pannello call stack" },
    { "view.problemsPanel",    "View: Toggle Problems",          "",              "",              GMB_IDE_CMD_WINDOW, "Pannello errori/warning" },
    { "view.theme",            "View: Select Theme...",          "",              "",              GMB_IDE_CMD_WINDOW, "Cambia tema dell'IDE" },
    { "view.fullScreen",       "View: Toggle Full Screen",       "ctrl+cmd+f",    "",              GMB_IDE_CMD_WINDOW, "Schermo intero" },

    /* ---- Search ---- */
    { "search.find",           "Search: Find...",                "cmd+f",         "editor_focus",  GMB_IDE_CMD_TEXT,   "Cerca nel documento" },
    { "search.findNext",       "Search: Find Next",              "cmd+g",         "editor_focus",  GMB_IDE_CMD_TEXT,   "Occorrenza successiva" },
    { "search.findPrev",       "Search: Find Previous",          "cmd+shift+g",   "editor_focus",  GMB_IDE_CMD_TEXT,   "Occorrenza precedente" },
    { "search.replace",        "Search: Replace...",             "cmd+h",         "editor_focus",  GMB_IDE_CMD_TEXT,   "Cerca e sostituisci" },
    { "search.gotoLine",       "Search: Go to Line...",          "cmd+l",         "editor_focus",  GMB_IDE_CMD_TEXT,   "Salta a una riga" },
    { "search.findInFiles",    "Search: Find in Files...",       "cmd+shift+f",   "project_open",  GMB_IDE_CMD_APP,    "Cerca in tutto il progetto" },

    /* ---- Run / Build ---- */
    { "run.start",             "Run: Start",                     "f5",            "project_open !debug_paused", GMB_IDE_CMD_APP, "Compila ed esegue il progetto" },
    { "run.restart",           "Run: Restart",                   "cmd+shift+f5",  "project_open",  GMB_IDE_CMD_APP,    "Riavvia l'esecuzione" },
    { "run.continue",          "Run: Continue",                  "f5",            "project_open debug_paused", GMB_IDE_CMD_APP, "Riprende dopo una pausa" },
    { "run.makeExe",           "Run: Make Executable",           "f7",            "project_open",  GMB_IDE_CMD_APP,    "Produce l'eseguibile (C99Native)" },
    { "run.makeLib",           "Run: Make Library",              "",              "project_open",  GMB_IDE_CMD_APP,    "Produce una libreria (senza Main)" },
    { "build.build",           "Build: Build",                   "",              "project_open",  GMB_IDE_CMD_APP,    "Compila (gmb check/build)" },
    { "build.rebuild",         "Build: Rebuild",                 "",              "project_open",  GMB_IDE_CMD_APP,    "Ricompila da zero" },
    { "build.clean",           "Build: Clean",                   "",              "project_open",  GMB_IDE_CMD_APP,    "Pulisce gli artefatti" },
    { "build.errorList",       "Build: Error List",              "",              "project_open",  GMB_IDE_CMD_APP,    "Errori e warning dell'ultima build" },

    /* ---- Debug ---- */
    { "debug.toggleBreakpoint", "Debug: Toggle Breakpoint",      "f9",            "editor_focus",  GMB_IDE_CMD_TEXT,   "Breakpoint sulla riga corrente" },
    { "debug.clearBreakpoints", "Debug: Clear All Breakpoints",  "",              "project_open",  GMB_IDE_CMD_APP,    "Rimuove tutti i breakpoint" },
    { "debug.stepInto",        "Debug: Step Into",               "f8",            "debug_active",  GMB_IDE_CMD_APP,    "Entra nella routine" },
    { "debug.stepOver",        "Debug: Step Over",               "f10",           "debug_active",  GMB_IDE_CMD_APP,    "Esegue la riga senza entrare" },
    { "debug.stepOut",         "Debug: Step Out",                "shift+f10",     "debug_active",  GMB_IDE_CMD_APP,    "Esce dalla routine corrente" },
    { "debug.runToCursor",     "Debug: Run to Cursor",           "",              "editor_focus",  GMB_IDE_CMD_TEXT,   "Esegue fino alla riga del cursore" },
    { "debug.addWatch",        "Debug: Add Watch...",            "",              "debug_active",  GMB_IDE_CMD_APP,    "Aggiunge un'espressione al watch" },
    { "debug.clearWatches",    "Debug: Delete All Watches",      "",              "debug_active",  GMB_IDE_CMD_APP,    "Svuota il watch" },

    /* ---- Tools / Help ---- */
    { "tools.terminal",        "Tools: Terminal",                "",              "",              GMB_IDE_CMD_APP,    "Terminale integrato" },
    { "tools.options",         "Tools: Options...",              "",              "",              GMB_IDE_CMD_APP,    "Impostazioni dell'IDE" },
    { "help.about",            "Help: About GMBasicIDE",         "",              "",              GMB_IDE_CMD_APP,    "Versione e informazioni" },
};
#define GMB_IDE_NCMDS ((int)(sizeof(kCmds) / sizeof(kCmds[0])))

int gmb_ide_cmd_count(void) { return GMB_IDE_NCMDS; }
const gmb_ide_cmd_t* gmb_ide_cmd_at(int i) { return (i >= 0 && i < GMB_IDE_NCMDS) ? &kCmds[i] : NULL; }

const gmb_ide_cmd_t* gmb_ide_cmd_find(const char* id)
{
    if (!id || !*id) return NULL;
    for (int i = 0; i < GMB_IDE_NCMDS; i++)
        if (!strcmp(kCmds[i].id, id)) return &kCmds[i];
    return NULL;
}

/* titolo senza "Categoria: " (è quello che mostra la palette e il menu). */
static const char* short_title(const char* title)
{
    const char* p = title ? strstr(title, ": ") : NULL;
    return p ? p + 2 : (title ? title : "");
}

/* ============================================================================
 * Clausole `when`
 * ============================================================================ */
static bool key_present(const char* keys, const char* key, size_t klen)
{
    if (!keys) return false;
    const char* p = keys;
    while (*p)
    {
        while (*p == ' ') p++;
        const char* s = p;
        while (*p && *p != ' ') p++;
        if ((size_t)(p - s) == klen && !strncmp(s, key, klen)) return true;
    }
    return false;
}

bool gmb_ide_cmd_when_ok(const char* when, const char* when_keys)
{
    if (!when || !*when) return true;
    const char* p = when;
    while (*p)
    {
        while (*p == ' ') p++;
        if (!*p) break;
        bool neg = (*p == '!');
        if (neg) p++;
        const char* s = p;
        while (*p && *p != ' ') p++;
        size_t n = (size_t)(p - s);
        if (n == 0) continue;
        bool present = key_present(when_keys, s, n);
        if (neg ? present : !present) return false;
    }
    return true;
}

/* ============================================================================
 * Fuzzy match (sottosequenza, senza distinzione di caso).
 * Punteggio: 0 = nessun match. Bonus per caratteri consecutivi e per inizio
 * parola; penalità per i caratteri saltati. Ordine di grandezza stabile.
 * ============================================================================ */
int gmb_ide_cmd_fuzzy_score(const char* pattern, const char* text)
{
    if (!pattern || !*pattern) return 1;
    if (!text || !*text) return 0;
    int score = 0, pi = 0, ti = 0, prev = -2;
    int plen = (int)strlen(pattern);
    for (; text[ti] && pi < plen; ti++)
    {
        int pc = tolower((unsigned char)pattern[pi]);
        int tc = tolower((unsigned char)text[ti]);
        if (pc != tc) continue;
        score += 10;
        if (ti == prev + 1) score += 8;                       /* consecutivo */
        if (ti == 0) score += 12;                             /* inizio stringa */
        else
        {
            char b = text[ti - 1];
            if (b == ' ' || b == '.' || b == ':' || b == '_' || b == '-' || b == '/')
                score += 6;                                   /* inizio parola */
        }
        prev = ti;
        pi++;
    }
    if (pi < plen) return 0;                                  /* pattern non consumato */
    score -= (int)strlen(text) - plen;                        /* penalità lunghezza */
    return score > 0 ? score : 1;
}

/* ============================================================================
 * Filtro per la palette
 * ============================================================================ */
int gmb_ide_cmd_filter(const char* query, const char* when_keys, char* out, int cap)
{
    if (!out || cap <= 0) return 0;
    out[0] = 0;

    int idx[GMB_IDE_NCMDS];
    int score[GMB_IDE_NCMDS];
    int n = 0;
    for (int i = 0; i < GMB_IDE_NCMDS; i++)
    {
        const char* t = short_title(kCmds[i].title);
        int s = gmb_ide_cmd_fuzzy_score(query, t);
        if (s == 0)
        {
            /* seconda possibilità: sull'id (chi cerca "debug.step" trova i comandi) */
            s = gmb_ide_cmd_fuzzy_score(query, kCmds[i].id);
            if (s > 0) s -= 4;
        }
        if (s <= 0) continue;
        /* inserimento ordinato: punteggio desc, poi titolo asc */
        int j = n++;
        while (j > 0)
        {
            int p = j - 1;
            bool better = score[p] < s;
            if (score[p] == s && strcasecmp(short_title(kCmds[idx[p]].title), t) > 0) better = true;
            if (!better) break;
            idx[j] = idx[p]; score[j] = score[p];
            j = p;
        }
        idx[j] = i; score[j] = s;
    }

    int w = 0;
    for (int i = 0; i < n; i++)
    {
        const gmb_ide_cmd_t* c = &kCmds[idx[i]];
        char line[256];
        int len = snprintf(line, sizeof(line), "%s\t%s\t%s\t%d\n",
                           c->id, short_title(c->title), gmb_ide_key_for(c->id),
                           gmb_ide_cmd_when_ok(c->when, when_keys) ? 1 : 0);
        if (len <= 0 || w + len + 1 > cap) break;
        memcpy(out + w, line, (size_t)len);
        w += len;
    }
    out[w] = 0;
    return n;
}

/* ============================================================================
 * Keymap — derivata dal catalogo (`keys` è l'unica sorgente)
 * ============================================================================ */
static void put_tok(char* out, int cap, int* w, const char* tok)
{
    int n = (int)strlen(tok);
    if (*w + n + 1 > cap) { *w = -1; return; }
    if (*w > 0) out[(*w)++] = '+';
    if (*w + n + 1 > cap) { *w = -1; return; }
    memcpy(out + *w, tok, (size_t)n);
    *w += n;
    out[*w] = 0;
}

/* nome canonico di un tasto non modificatore ("" se sconosciuto) */
static void canon_key_name(const char* tok, char* out, size_t cap)
{
    static const struct { const char* from; const char* to; } kAlias[] = {
        { "escape", "esc" },   { "return", "enter" },  { "spacebar", "space" },
        { "del", "delete" },   { "pgup", "pageup" },   { "pgdn", "pagedown" },
        { "uparrow", "up" },   { "downarrow", "down" },{ "leftarrow", "left" },
        { "rightarrow", "right" }, { "ins", "insert" }, { "plus", "+" },
    };
    for (int i = 0; i < (int)(sizeof(kAlias) / sizeof(kAlias[0])); i++)
        if (!strcmp(tok, kAlias[i].from)) { snprintf(out, cap, "%s", kAlias[i].to); return; }
    snprintf(out, cap, "%s", tok);
}

int gmb_ide_key_normalize(const char* key, char* out, int cap)
{
    if (!out || cap <= 0) return -1;
    out[0] = 0;
    if (!key) return 0;

    int ctrl = 0, alt = 0, shift = 0, cmd = 0;
    char last[32] = "";
    const char* p = key;
    while (*p)
    {
        const char* s = p;
        while (*p && *p != '+') p++;
        size_t n = (size_t)(p - s);
        if (*p == '+') p++;

        char tok[32];
        size_t k = 0;
        for (; k < n && k + 1 < sizeof(tok); k++) tok[k] = (char)tolower((unsigned char)s[k]);
        tok[k] = 0;
        /* spazi ai bordi ("Cmd + P") */
        char* b = tok;
        while (*b == ' ') b++;
        size_t bl = strlen(b);
        while (bl && b[bl - 1] == ' ') b[--bl] = 0;

        if (!*b) { if (n == 0) snprintf(last, sizeof(last), "+"); continue; }  /* "cmd++" = tasto + */
        if (!strcmp(b, "ctrl") || !strcmp(b, "control") || !strcmp(b, "ctl")) ctrl = 1;
        else if (!strcmp(b, "alt") || !strcmp(b, "option") || !strcmp(b, "opt")) alt = 1;
        else if (!strcmp(b, "shift")) shift = 1;
        else if (!strcmp(b, "cmd") || !strcmp(b, "command") || !strcmp(b, "meta") ||
                 !strcmp(b, "super")) cmd = 1;
        else canon_key_name(b, last, sizeof(last));
    }

    int w = 0;
    if (ctrl)  put_tok(out, cap, &w, "ctrl");
    if (alt)   put_tok(out, cap, &w, "alt");
    if (shift) put_tok(out, cap, &w, "shift");
    if (cmd)   put_tok(out, cap, &w, "cmd");
    if (last[0]) put_tok(out, cap, &w, last);
    if (w < 0) { out[0] = 0; return -1; }
    return w;
}

static int when_clauses(const char* when)
{
    int n = 0;
    if (!when) return 0;
    for (const char* p = when; *p; )
    {
        while (*p == ' ') p++;
        if (!*p) break;
        while (*p && *p != ' ') p++;
        n++;
    }
    return n;
}

/* ============================================================================
 * Keymap esterna — legami dell'utente (JSONC minimale), sopra il catalogo
 * ============================================================================ */
#define GMB_IDE_KEYBIND_MAX 128

typedef struct {
    char key[64];      /* forma canonica: ctrl+alt+shift+cmd+<tasto> */
    char command[96];  /* id del catalogo oppure azione dell'host */
    char when[96];
} gmb_ide_binding_t;

static gmb_ide_binding_t g_binds[GMB_IDE_KEYBIND_MAX];
static int g_bind_count;

/* il comando esiste: id del catalogo oppure azione dell'host */
static bool command_known(const char* id)
{
    static const char* const kHostActions[] = { "palette.commands", "palette.quickOpen" };
    if (!id || !*id) return false;
    if (gmb_ide_cmd_find(id)) return true;
    for (int i = 0; i < (int)(sizeof(kHostActions) / sizeof(kHostActions[0])); i++)
        if (!strcmp(id, kHostActions[i])) return true;
    return false;
}

/* keybind_command_known per gli host: "1"/"0" */
int gmb_ide_keybind_command_known(const char* id) { return command_known(id) ? 1 : 0; }

/* scrive `out` (cap) la stringa JSON `p` (virgoletta corrente); ritorna dopo la
 * virgoletta di chiusura, NULL se la stringa non si chiude. */
static const char* read_json_string(const char* p, char* out, int cap)
{
    if (!p || *p != '"' || !out || cap <= 0) return NULL;
    p++;
    int n = 0;
    while (*p && *p != '"')
    {
        char c = *p;
        if (c == '\\' && p[1])
        {
            p++;
            c = *p == 'n' ? ' ' : *p;
        }
        if (n < cap - 1) out[n++] = c;
        p++;
    }
    out[n] = 0;
    return *p == '"' ? p + 1 : NULL;
}

/* trova "chiave" : "valore" dentro l'oggetto [row,end) e ne scrive il valore */
static int field_in_row(const char* row, const char* end, const char* key, char* out, int cap)
{
    if (!out || cap <= 0) return 0;
    out[0] = 0;
    size_t kl = strlen(key);
    for (const char* p = row; p && p < end; p++)
    {
        if (*p != '"') continue;
        char name[32];
        const char* q = read_json_string(p, name, (int)sizeof(name));
        if (!q) return 0;
        if (strlen(name) != kl || strncmp(name, key, kl) != 0) { p = q - 1; continue; }
        while (q < end && (*q == ' ' || *q == '\t' || *q == '\r' || *q == '\n')) q++;
        if (q >= end || *q != ':') return 0;
        q++;
        while (q < end && (*q == ' ' || *q == '\t' || *q == '\r' || *q == '\n')) q++;
        return read_json_string(q, out, cap) != NULL;
    }
    return 0;
}

/* una riga JSONC = un oggetto { "key": ..., "command": ..., "when": ... } */
static int parse_row(const char* row, const char* end)
{
    char key[128], command[128], when[128];
    if (!field_in_row(row, end, "key", key, (int)sizeof(key))) return -1;
    if (!field_in_row(row, end, "command", command, (int)sizeof(command))) return -2;
    if (!command_known(command)) return -3;
    field_in_row(row, end, "when", when, (int)sizeof(when));
    if (g_bind_count >= GMB_IDE_KEYBIND_MAX) return -4;
    gmb_ide_binding_t* b = &g_binds[g_bind_count];
    if (gmb_ide_key_normalize(key, b->key, (int)sizeof(b->key)) <= 0) return -5;
    snprintf(b->command, sizeof(b->command), "%s", command);
    snprintf(b->when, sizeof(b->when), "%s", when);
    g_bind_count++;
    return 0;
}

int gmb_ide_keybind_load(const char* text, char* errors, int cap)
{
    g_bind_count = 0;
    if (errors && cap > 0) errors[0] = 0;
    if (!text) return 0;

    int ew = 0, line_no = 1;
    const char* p = text;
    while (*p)
    {
        if (*p == '\n') { line_no++; p++; continue; }
        if (p[0] == '/' && p[1] == '/') { while (*p && *p != '\n') p++; continue; }
        if (p[0] == '/' && p[1] == '*') {
            p += 2;
            while (*p && !(p[0] == '*' && p[1] == '/')) { if (*p == '\n') line_no++; p++; }
            if (*p) p += 2;
            continue;
        }
        if (*p == '"') {                       /* stringa fuori da un oggetto: salta */
            p++;
            while (*p && *p != '"') { if (*p == '\\' && p[1]) p++; if (*p == '\n') line_no++; p++; }
            if (*p) p++;
            continue;
        }
        if (*p != '{') { p++; continue; }

        /* oggetto: trova la '}' di chiusura (rispettando stringhe e annidamenti) */
        const char* start = p;
        int depth = 0, in_str = 0, row_line = line_no;
        const char* q = p;
        for (; *q; q++)
        {
            char c = *q;
            if (c == '\n') line_no++;
            if (in_str) {
                if (c == '\\' && q[1]) { if (q[1] == '\n') line_no++; q++; continue; }
                if (c == '"') in_str = 0;
                continue;
            }
            if (c == '"') { in_str = 1; continue; }
            if (c == '{') depth++;
            else if (c == '}' && --depth == 0) { q++; break; }
        }
        const char* end = *q ? q : q;
        int rc = parse_row(start, end);
        if (rc != 0 && errors && cap > 0 && ew < cap)
        {
            static const char* const kWhy[] = {
                "", "riga senza \"key\"", "riga senza \"command\"",
                "comando sconosciuto", "troppe righe (max 128)", "tasto non valido",
            };
            int why = -rc;
            const char* reason = (why > 0 && why <= 5) ? kWhy[why] : "riga non valida";
            int n = snprintf(errors + ew, (size_t)(cap - ew), "%d|%s\n", row_line, reason);
            if (n > 0 && ew + n < cap) ew += n;
        }
        p = q;
    }
    return g_bind_count;
}

int gmb_ide_keybind_count(void) { return g_bind_count; }

int gmb_ide_keybind_at(int i, char* out, int cap)
{
    if (!out || cap <= 0) return 0;
    out[0] = 0;
    if (i < 0 || i >= g_bind_count) return 0;
    const gmb_ide_binding_t* b = &g_binds[i];
    return snprintf(out, (size_t)cap, "%s\t%s\t%s", b->key, b->command, b->when);
}

int gmb_ide_keybind_for(const char* command_id, char* out, int cap)
{
    if (!out || cap <= 0) return 0;
    out[0] = 0;
    if (!command_id || !*command_id) return 0;
    int w = 0, n = 0;
    for (int i = 0; i < g_bind_count; i++)
    {
        const gmb_ide_binding_t* b = &g_binds[i];
        if (strcmp(b->command, command_id) != 0) continue;
        int len = snprintf(out + w, (size_t)(cap - w), "%s\t%s\n", b->key, b->when);
        if (len <= 0 || w + len >= cap) break;
        w += len;
        n++;
    }
    return n;
}

/* risoluzione: default del catalogo */
static const char* lookup_default(const char* norm, const char* when_keys)
{
    const char* best = NULL;
    int best_spec = -1;
    for (int i = 0; i < GMB_IDE_NCMDS; i++)
    {
        if (!kCmds[i].keys || !*kCmds[i].keys) continue;
        char kn[64];
        if (gmb_ide_key_normalize(kCmds[i].keys, kn, sizeof(kn)) <= 0) continue;
        if (strcmp(kn, norm) != 0) continue;
        if (!gmb_ide_cmd_when_ok(kCmds[i].when, when_keys)) continue;
        int spec = when_clauses(kCmds[i].when);
        if (spec > best_spec) { best_spec = spec; best = kCmds[i].id; }
    }
    return best;
}

const char* gmb_ide_key_lookup_merged(const char* key, const char* when_keys)
{
    char norm[64];
    if (gmb_ide_key_normalize(key, norm, sizeof(norm)) <= 0) return NULL;

    /* il file dell'utente vince: ultima riga compatibile con il contesto */
    for (int i = g_bind_count - 1; i >= 0; i--)
    {
        if (strcmp(g_binds[i].key, norm) != 0) continue;
        if (!gmb_ide_cmd_when_ok(g_binds[i].when, when_keys)) continue;
        return g_binds[i].command;
    }
    return lookup_default(norm, when_keys);
}

const char* gmb_ide_key_lookup(const char* key, const char* when_keys)
{
    if (g_bind_count > 0) return gmb_ide_key_lookup_merged(key, when_keys);

    char norm[64];
    if (gmb_ide_key_normalize(key, norm, sizeof(norm)) <= 0) return NULL;
    return lookup_default(norm, when_keys);
}

const char* gmb_ide_key_for(const char* id)
{
    if (!id || !*id) return "";
    /* un legame esterno per questo comando vince ed è quello mostrato */
    for (int i = g_bind_count - 1; i >= 0; i--)
        if (!strcmp(g_binds[i].command, id)) return g_binds[i].key;
    const gmb_ide_cmd_t* c = gmb_ide_cmd_find(id);
    if (!c || !c->keys || !*c->keys) return "";
    /* se il file ha preso quel tasto per un altro comando, non è più il suo */
    const char* cur = gmb_ide_key_lookup(c->keys, c->when);
    if (!cur || strcmp(cur, id) != 0) return "";
    return c->keys;
}

int gmb_ide_key_conflicts(char* out, int cap)
{
    if (!out || cap <= 0) return 0;
    out[0] = 0;

    int found = 0, w = 0;
    for (int i = 0; i < GMB_IDE_NCMDS; i++)
    {
        if (!kCmds[i].keys || !*kCmds[i].keys) continue;
        char a[64];
        if (gmb_ide_key_normalize(kCmds[i].keys, a, sizeof(a)) <= 0) continue;

        /* stesso tasto E stesso contesto = ambiguita' reale (quale dei due?) */
        int dup[8], ndup = 0;
        for (int j = i + 1; j < GMB_IDE_NCMDS && ndup < 8; j++)
        {
            if (!kCmds[j].keys || !*kCmds[j].keys) continue;
            if (strcmp(kCmds[i].when, kCmds[j].when) != 0) continue;
            char b[64];
            if (gmb_ide_key_normalize(kCmds[j].keys, b, sizeof(b)) <= 0) continue;
            if (strcmp(a, b) == 0) dup[ndup++] = j;
        }
        if (!ndup) continue;

        char line[512];
        int len = snprintf(line, sizeof(line), "%s\t%s", a, kCmds[i].id);
        for (int k = 0; k < ndup && len > 0 && len < (int)sizeof(line); k++)
            len += snprintf(line + len, sizeof(line) - (size_t)len, "\t%s", kCmds[dup[k]].id);
        if (len <= 0 || len >= (int)sizeof(line)) continue;
        if (w + len + 2 > cap) break;
        memcpy(out + w, line, (size_t)len);
        w += len;
        out[w++] = '\n';
        out[w] = 0;
        found++;
    }
    return found;
}

/* ============================================================================
 * Handler dell'host
 * ============================================================================ */
static struct { const char* id; gmb_ide_cmd_fn fn; void* ctx; } g_handlers[GMB_IDE_CMD_MAX_HANDLERS];
static int g_handler_count;

int gmb_ide_cmd_set_handler(const char* id, gmb_ide_cmd_fn fn, void* ctx)
{
    if (!id || !*id) return -1;
    for (int i = 0; i < g_handler_count; i++)
        if (!strcmp(g_handlers[i].id, id)) { g_handlers[i].fn = fn; g_handlers[i].ctx = ctx; return 0; }
    if (g_handler_count >= GMB_IDE_CMD_MAX_HANDLERS) return -1;
    g_handlers[g_handler_count].id = id;
    g_handlers[g_handler_count].fn = fn;
    g_handlers[g_handler_count].ctx = ctx;
    g_handler_count++;
    return 0;
}

/* ============================================================================
 * Comandi di testo puri
 * ============================================================================ */
typedef struct {
    char* v[GMB_IDE_MAX_LINES];
    int   n;
    int   trailing;   /* il testo in ingresso finiva con '\n' */
} cmd_lines_t;

static char* dup_str(const char* s)
{
    size_t n = strlen(s) + 1;
    char* p = (char*)malloc(n);
    if (p) memcpy(p, s, n);
    return p;
}

static void lines_free(cmd_lines_t* L)
{
    for (int i = 0; i < L->n; i++) free(L->v[i]);
    L->n = 0;
}

static int lines_from_text(const char* text, cmd_lines_t* L)
{
    memset(L, 0, sizeof(*L));
    const char* p = text ? text : "";
    L->trailing = 0;
    while (L->n < GMB_IDE_MAX_LINES)
    {
        const char* e = p;
        while (*e && *e != '\n') e++;
        size_t n = (size_t)(e - p);
        if (n && p[n - 1] == '\r') n--;
        char* line = (char*)malloc(n + 1);
        if (!line) return -1;
        memcpy(line, p, n); line[n] = 0;
        L->v[L->n++] = line;
        if (!*e) break;
        p = e + 1;
        if (!*p) { L->trailing = 1; break; }
    }
    if (L->n == 0) { L->v[0] = dup_str(""); L->n = 1; }
    return 0;
}

static int lines_join(const cmd_lines_t* L, char* out, int cap)
{
    int w = 0;
    for (int i = 0; i < L->n; i++)
    {
        int n = (int)strlen(L->v[i]);
        int need = n + ((i + 1 < L->n || L->trailing) ? 1 : 0);
        if (w + need + 1 > cap) { out[0] = 0; return -1; }   /* mai troncare un buffer */
        memcpy(out + w, L->v[i], (size_t)n); w += n;
        if (i + 1 < L->n || L->trailing) out[w++] = '\n';
    }
    out[w] = 0;
    return w;
}

/* args: "chiave=valore;chiave=valore" (chiavi senza distinzione di caso). */
static int arg_get(const char* args, const char* key, char* out, int cap)
{
    if (!out || cap <= 0) return 0;
    out[0] = 0;
    if (!args || !key) return 0;
    const char* p = args;
    while (*p)
    {
        while (*p == ' ' || *p == ';') p++;
        if (!*p) break;
        const char* k = p;
        while (*p && *p != '=' && *p != ';') p++;
        size_t klen = (size_t)(p - k);
        while (klen && k[klen - 1] == ' ') klen--;
        if (*p != '=') continue;
        p++;
        const char* v = p;
        while (*p && *p != ';') p++;
        size_t vlen = (size_t)(p - v);
        while (vlen && v[vlen - 1] == ' ') vlen--;
        if (strlen(key) == klen && !strncasecmp(k, key, klen))
        {
            if ((int)vlen >= cap) vlen = (size_t)(cap - 1);
            memcpy(out, v, vlen); out[vlen] = 0;
            return 1;
        }
    }
    return 0;
}

static void range_from_args(const char* args, int n, int* from, int* to)
{
    char b[32];
    *from = 0; *to = n - 1;
    if (arg_get(args, "from", b, sizeof(b))) *from = atoi(b);
    if (arg_get(args, "to", b, sizeof(b))) *to = atoi(b);
    if (*from < 0) *from = 0;
    if (*from > n - 1) *from = n - 1;
    if (*to > n - 1) *to = n - 1;
    if (*to < *from) *to = *from;
}

static int first_nonspace(const char* s)
{
    int i = 0;
    while (s[i] == ' ' || s[i] == '\t') i++;
    return i;
}

static void op_toggle_comment(cmd_lines_t* L, int from, int to)
{
    for (int i = from; i <= to && i < L->n; i++)
    {
        char* s = L->v[i];
        int off = first_nonspace(s);
        if (!s[off]) continue;                        /* riga vuota: non commentare */
        if (s[off] == '\'')
        {
            size_t len = strlen(s);
            memmove(s + off, s + off + 1, len - (size_t)off);     /* include il NUL */
            if (s[off] == ' ') memmove(s + off, s + off + 1, strlen(s + off));
        }
        else
        {
            size_t len = strlen(s);
            char* out = (char*)malloc(len + 3);
            if (!out) continue;
            memcpy(out, s, (size_t)off);
            out[off] = '\'';
            out[off + 1] = ' ';
            memcpy(out + off + 2, s + off, len - (size_t)off + 1);
            free(s); L->v[i] = out;
        }
    }
}

static void op_indent(cmd_lines_t* L, int from, int to, int tab)
{
    if (tab < 1) tab = 1;
    if (tab > 16) tab = 16;
    for (int i = from; i <= to && i < L->n; i++)
    {
        char* s = L->v[i];
        if (!*s) continue;                            /* riga vuota: resta vuota */
        size_t len = strlen(s);
        char* out = (char*)malloc(len + (size_t)tab + 1);
        if (!out) continue;
        memset(out, ' ', (size_t)tab);
        memcpy(out + tab, s, len + 1);
        free(s); L->v[i] = out;
    }
}

static void op_outdent(cmd_lines_t* L, int from, int to, int tab)
{
    if (tab < 1) tab = 1;
    if (tab > 16) tab = 16;
    for (int i = from; i <= to && i < L->n; i++)
    {
        char* s = L->v[i];
        int k = 0;
        while (k < tab && s[k] == ' ') k++;
        if (k == 0 && s[0] == '\t') k = 1;
        if (k == 0) continue;
        memmove(s, s + k, strlen(s + k) + 1);
    }
}

static void op_trim_trailing(cmd_lines_t* L, int from, int to)
{
    for (int i = from; i <= to && i < L->n; i++)
    {
        char* s = L->v[i];
        size_t len = strlen(s);
        while (len && (s[len - 1] == ' ' || s[len - 1] == '\t')) s[--len] = 0;
    }
}

static void op_duplicate(cmd_lines_t* L, int from, int to)
{
    int count = to - from + 1;
    if (count <= 0) return;
    if (L->n + count > GMB_IDE_MAX_LINES) count = GMB_IDE_MAX_LINES - L->n;
    if (count <= 0) return;
    for (int i = L->n - 1; i > to; i--) L->v[i + count] = L->v[i];
    for (int i = 0; i < count; i++) L->v[to + 1 + i] = dup_str(L->v[from + i]);
    L->n += count;
}

static void op_delete(cmd_lines_t* L, int from, int to)
{
    int count = to - from + 1;
    if (count <= 0) return;
    for (int i = 0; i < count; i++) free(L->v[from + i]);
    for (int i = to + 1; i < L->n; i++) L->v[i - count] = L->v[i];
    L->n -= count;
    if (L->n <= 0) { L->v[0] = dup_str(""); L->n = 1; }
}

static void op_move_up(cmd_lines_t* L, int from, int to)
{
    if (from <= 0 || to >= L->n) return;
    char* tmp = L->v[from - 1];
    for (int i = from - 1; i < to; i++) L->v[i] = L->v[i + 1];
    L->v[to] = tmp;
}

static void op_move_down(cmd_lines_t* L, int from, int to)
{
    if (to >= L->n - 1) return;
    char* tmp = L->v[to + 1];
    for (int i = to + 1; i > from; i--) L->v[i] = L->v[i - 1];
    L->v[from] = tmp;
}

static void op_case(cmd_lines_t* L, int from, int to, int upper)
{
    for (int i = from; i <= to && i < L->n; i++)
        for (char* q = L->v[i]; *q; q++)
            *q = (char)(upper ? toupper((unsigned char)*q) : tolower((unsigned char)*q));
}

static int cmp_line(const void* a, const void* b)
{
    const char* x = *(const char* const*)a;
    const char* y = *(const char* const*)b;
    int c = strcasecmp(x, y);
    return c ? c : strcmp(x, y);
}

static void op_sort(cmd_lines_t* L, int from, int to)
{
    if (to <= from) return;
    qsort(&L->v[from], (size_t)(to - from + 1), sizeof(char*), cmp_line);
}

static void op_join(cmd_lines_t* L, int from, int to)
{
    if (to <= from) return;
    size_t total = 0;
    for (int i = from; i <= to; i++) total += strlen(L->v[i]) + 1;
    char* out = (char*)malloc(total + 1);
    if (!out) return;
    size_t w = 0;
    bool first = true;
    for (int i = from; i <= to; i++)
    {
        const char* s = L->v[i];
        while (*s == ' ' || *s == '\t') s++;
        size_t n = strlen(s);
        while (n && (s[n - 1] == ' ' || s[n - 1] == '\t')) n--;
        if (!n) continue;
        if (!first) out[w++] = ' ';
        memcpy(out + w, s, n); w += n;
        first = false;
    }
    out[w] = 0;
    for (int i = from; i <= to; i++) free(L->v[i]);
    L->v[from] = out;
    for (int i = to + 1; i < L->n; i++) L->v[i - (to - from)] = L->v[i];
    L->n -= (to - from);
}

bool gmb_ide_cmd_is_text(const char* id)
{
    static const char* const kText[] = {
        "edit.toggleComment", "edit.indent", "edit.outdent", "edit.trimTrailing",
        "edit.duplicateLine", "edit.deleteLine", "edit.moveLineUp", "edit.moveLineDown",
        "edit.transformUpper", "edit.transformLower", "edit.sortLines", "edit.joinLines"
    };
    if (!id) return false;
    for (int i = 0; i < (int)(sizeof(kText) / sizeof(kText[0])); i++)
        if (!strcmp(id, kText[i])) return true;
    return false;
}

int gmb_ide_cmd_text_apply(const char* id, const char* text, const char* args,
                           char* out, int cap)
{
    if (!id || !out || cap <= 0) return -1;
    if (!gmb_ide_cmd_is_text(id)) return -1;

    cmd_lines_t L;
    if (lines_from_text(text, &L) != 0) return -1;

    int from, to;
    range_from_args(args, L.n, &from, &to);
    char b[32];
    int tab = 2;
    if (arg_get(args, "tab", b, sizeof(b))) tab = atoi(b);

    if      (!strcmp(id, "edit.toggleComment"))  op_toggle_comment(&L, from, to);
    else if (!strcmp(id, "edit.indent"))         op_indent(&L, from, to, tab);
    else if (!strcmp(id, "edit.outdent"))        op_outdent(&L, from, to, tab);
    else if (!strcmp(id, "edit.trimTrailing"))   op_trim_trailing(&L, from, to);
    else if (!strcmp(id, "edit.duplicateLine"))  op_duplicate(&L, from, to);
    else if (!strcmp(id, "edit.deleteLine"))     op_delete(&L, from, to);
    else if (!strcmp(id, "edit.moveLineUp"))     op_move_up(&L, from, to);
    else if (!strcmp(id, "edit.moveLineDown"))   op_move_down(&L, from, to);
    else if (!strcmp(id, "edit.transformUpper")) op_case(&L, from, to, 1);
    else if (!strcmp(id, "edit.transformLower")) op_case(&L, from, to, 0);
    else if (!strcmp(id, "edit.sortLines"))      op_sort(&L, from, to);
    else if (!strcmp(id, "edit.joinLines"))      op_join(&L, from, to);
    else { lines_free(&L); return -1; }

    int w = lines_join(&L, out, cap);
    lines_free(&L);
    return w;
}

/* ============================================================================
 * Dispatch
 * ============================================================================ */
int gmb_ide_cmd_invoke(const char* id, const char* args, char* out, int cap)
{
    if (!id || !*id || !out || cap <= 0) return -1;
    if (!gmb_ide_cmd_find(id)) return -1;

    for (int i = 0; i < g_handler_count; i++)
        if (!strcmp(g_handlers[i].id, id))
            return g_handlers[i].fn(g_handlers[i].ctx, args, out, cap);

    if (gmb_ide_cmd_is_text(id))
    {
        static char tmp[1 << 20];
        gmb_ide_t* ide = gmb_ide_static();
        int idx = gmb_ide_active(ide);
        if (idx < 0) { out[0] = 0; return -2; }
        gmb_ide_doc_text(ide, idx, tmp, (int)sizeof(tmp));
        return gmb_ide_cmd_text_apply(id, tmp, args, out, cap);
    }

    out[0] = 0;
    return -2;                                  /* comando dell'host, handler assente */
}

/* ============================================================================
 * Wrapper FFI-friendly (DECLARE ... LIB "gmb_gfx")
 * ============================================================================ */
static char g_cmd_buf[1 << 18];
static int  g_cmd_rc;

const char* gmb_idef_cmdlist(void)
{
    gmb_ide_cmd_filter("", "", g_cmd_buf, (int)sizeof(g_cmd_buf));
    return g_cmd_buf;
}

const char* gmb_idef_cmdfilter(const char* query, const char* when_keys)
{
    gmb_ide_cmd_filter(query, when_keys, g_cmd_buf, (int)sizeof(g_cmd_buf));
    return g_cmd_buf;
}

const char* gmb_idef_cmdfind(const char* id)
{
    const gmb_ide_cmd_t* c = gmb_ide_cmd_find(id);
    g_cmd_buf[0] = 0;
    if (c)
        snprintf(g_cmd_buf, sizeof(g_cmd_buf), "%s\t%s\t%s\t%s\t%d\t%s",
                 c->id, c->title, c->keys, c->when, c->kind, c->doc);
    return g_cmd_buf;
}

const char* gmb_idef_cmdinvoke(const char* id, const char* args)
{
    g_cmd_rc = gmb_ide_cmd_invoke(id, args, g_cmd_buf, (int)sizeof(g_cmd_buf));
    if (g_cmd_rc < 0) g_cmd_buf[0] = 0;
    return g_cmd_buf;
}

int gmb_idef_cmdrc(void) { return g_cmd_rc; }

int gmb_idef_fuzzy(const char* pattern, const char* text)
{
    return gmb_ide_cmd_fuzzy_score(pattern, text);
}

const char* gmb_idef_keynormalize(const char* key)
{
    gmb_ide_key_normalize(key, g_cmd_buf, (int)sizeof(g_cmd_buf));
    return g_cmd_buf;
}

const char* gmb_idef_keylookup(const char* key, const char* when_keys)
{
    const char* id = gmb_ide_key_lookup(key, when_keys);
    snprintf(g_cmd_buf, sizeof(g_cmd_buf), "%s", id ? id : "");
    return g_cmd_buf;
}

const char* gmb_idef_keyfor(const char* id)
{
    snprintf(g_cmd_buf, sizeof(g_cmd_buf), "%s", gmb_ide_key_for(id));
    return g_cmd_buf;
}

const char* gmb_idef_keyconflicts(void)
{
    gmb_ide_key_conflicts(g_cmd_buf, (int)sizeof(g_cmd_buf));
    return g_cmd_buf;
}

static char g_keybind_err[1 << 12];

int gmb_idef_keyload(const char* text)
{
    return gmb_ide_keybind_load(text, g_keybind_err, (int)sizeof(g_keybind_err));
}

const char* gmb_idef_keyloaderr(void) { return g_keybind_err; }

const char* gmb_idef_keybindlist(void)
{
    g_cmd_buf[0] = 0;
    int w = 0;
    for (int i = 0; i < gmb_ide_keybind_count(); i++)
    {
        int len = gmb_ide_keybind_at(i, g_cmd_buf + w, (int)sizeof(g_cmd_buf) - w);
        if (len <= 0 || w + len + 1 >= (int)sizeof(g_cmd_buf)) break;
        w += len;
        g_cmd_buf[w++] = '\n';
        g_cmd_buf[w] = 0;
    }
    return g_cmd_buf;
}

/* ============================================================================
 * Host TUI: keymap utente, comandi di testo, command palette.
 * ============================================================================ */

/* "Categoria: Nome" → "Categoria" (vuota se manca il separatore). */
static void category_of(const char* title, char* out, size_t cap)
{
    if (!out || cap == 0) return;
    const char* p = title ? strstr(title, ": ") : NULL;
    size_t n = p ? (size_t)(p - title) : 0;
    if (n >= cap) n = cap - 1;
    memcpy(out, title ? title : "", n);
    out[n] = 0;
}

int gmb_idef_cmdistext(const char* id) { return gmb_ide_cmd_is_text(id) ? 1 : 0; }

const char* gmb_idef_keymappath(void)
{
    static char buf[2400];
    gmb_paths_user_root("ide-keybindings.json", buf, sizeof buf);
    return buf;
}

int gmb_idef_keyloadfile(const char* path)
{
    char resolved[2400];
    if (!path || !*path) snprintf(resolved, sizeof resolved, "%s", gmb_idef_keymappath());
    else                  snprintf(resolved, sizeof resolved, "%s", path);
    if (!resolved[0]) return -1;
    FILE* f = fopen(resolved, "rb");
    if (!f) return -1;
    static char text[1 << 16];
    size_t n = fread(text, 1, sizeof text - 1, f);
    fclose(f);
    text[n] = 0;
    return gmb_ide_keybind_load(text, g_keybind_err, (int)sizeof(g_keybind_err));
}

/* ---- catalogo in SOLA LETTURA per gli host che non possono chiamare il C
 * direttamente (TUI in BASIC) ----
 * La palette comandi è un OVERLAY del runtime e va pilotata dalla copia STATICA del
 * runtime (la stessa del frame TUI): il BASIC la popola con `PALETTE ADD` e la apre con
 * `PALETTE OPEN`. Qui si espone solo il CATALOGO: l'host fa il loop, legge un comando per
 * riga e lo registra. NON si espongono funzioni che TOCCHEREBBERO la palette: la dylib
 * FFI (`gmb_gfx`) ha una SUA copia degli stati globali del runtime, quindi una scrittura
 * da lì non è visibile al frame TUI (e viceversa). */
int gmb_idef_cmdcount(void) { return GMB_IDE_NCMDS; }

/* Comando i-esimo come "id\ttitolo breve\ttasto\tcategoria" (il TAB separa i campi,
 * `PALETTE ADD` li vuole già divisi). "" se l'indice è fuori range. */
const char* gmb_idef_cmdat(int i)
{
    const gmb_ide_cmd_t* c = gmb_ide_cmd_at(i);
    if (!c) { g_cmd_buf[0] = 0; return g_cmd_buf; }
    char cat[40];
    category_of(c->title, cat, sizeof cat);
    snprintf(g_cmd_buf, sizeof g_cmd_buf, "%s\t%s\t%s\t%s",
             c->id, short_title(c->title), gmb_ide_key_for(c->id), cat);
    return g_cmd_buf;
}
