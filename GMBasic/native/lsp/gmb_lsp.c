/* native/lsp/gmb_lsp.c — Language Server (LSP) per GMBASIC, in C.
 *
 * JSON-RPC 2.0 su stdio (Content-Length). Condivide con GUI e TUI:
 *   - gmb_ide_cmd: catalogo comandi + keymap (`gmb/commands`, executeCommand per i
 *     comandi di testo puri, executeCommandProvider in initialize);
 *   - gmb_ide: modello documento (completion, hover, definition, references,
 *     documentSymbol, rename, lint);
 *   - gmb_lexer: token sconosciuti in publishDiagnostics.
 */
#include "gmb_lsp.h"
#include "gmb_lexer.h"
#include "gmb_ide.h"
#include "gmb_ide_cmd.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdarg.h>
#include <ctype.h>
#include <stdbool.h>

#define LSP_MAX_DOCS 64
#define LSP_URI_CAP  2048
#define LSP_MAX_BODY (64L * 1024 * 1024)
#define LSP_CMD_BUF  (1 << 16)
#define LSP_COMP_BUF (1 << 18)

/* ── string builder (JSON in uscita senza limiti fissi) ────────── */

typedef struct { char* data; size_t len, cap; } sb_t;

static void sb_init(sb_t* sb)
{
    sb->cap = 512;
    sb->len = 0;
    sb->data = (char*)malloc(sb->cap);
    if (sb->data) sb->data[0] = 0;
}

static void sb_free(sb_t* sb)
{
    free(sb->data);
    sb->data = NULL;
    sb->len = 0;
    sb->cap = 0;
}

static void sb_append_n(sb_t* sb, const char* s, size_t n)
{
    if (!sb->data || !s || n == 0) return;
    if (sb->len + n + 1 > sb->cap) {
        size_t cap = sb->cap ? sb->cap : 512;
        while (cap < sb->len + n + 1) cap *= 2;
        char* p = (char*)realloc(sb->data, cap);
        if (!p) return;
        sb->data = p;
        sb->cap = cap;
    }
    memcpy(sb->data + sb->len, s, n);
    sb->len += n;
    sb->data[sb->len] = 0;
}

static void sb_append(sb_t* sb, const char* s)
{
    if (s) sb_append_n(sb, s, strlen(s));
}

static void sb_appendf(sb_t* sb, const char* fmt, ...)
{
    char tmp[1024];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (n <= 0) return;
    if (n < (int)sizeof(tmp)) {
        sb_append_n(sb, tmp, (size_t)n);
        return;
    }
    char* big = (char*)malloc((size_t)n + 1);
    if (!big) return;
    va_start(ap, fmt);
    vsnprintf(big, (size_t)n + 1, fmt, ap);
    va_end(ap);
    sb_append_n(sb, big, (size_t)n);
    free(big);
}

/* stringa JSON tra virgolette, con gli escape richiesti dal protocollo */
static void sb_jstr(sb_t* sb, const char* s)
{
    sb_append(sb, "\"");
    if (s) {
        for (const unsigned char* p = (const unsigned char*)s; *p; p++) {
            unsigned char c = *p;
            switch (c) {
            case '"':  sb_append(sb, "\\\""); break;
            case '\\': sb_append(sb, "\\\\"); break;
            case '\n': sb_append(sb, "\\n"); break;
            case '\r': sb_append(sb, "\\r"); break;
            case '\t': sb_append(sb, "\\t"); break;
            default:
                if (c < 0x20) sb_appendf(sb, "\\u%04x", (unsigned)c);
                else sb_append_n(sb, (const char*)p, 1);
                break;
            }
        }
    }
    sb_append(sb, "\"");
}

/* ── parsing JSON minimale (campi piatti + stringhe con escape) ── */

static int json_hex4(const char* p, unsigned* out)
{
    unsigned v = 0;
    for (int i = 0; i < 4; i++) {
        int c = (unsigned char)p[i];
        int d;
        if (c >= '0' && c <= '9') d = c - '0';
        else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
        else return 0;
        v = (v << 4) | (unsigned)d;
    }
    *out = v;
    return 1;
}

static size_t utf8_put(unsigned cp, char* out)
{
    if (cp < 0x80) { out[0] = (char)cp; return 1; }
    if (cp < 0x800) {
        out[0] = (char)(0xC0 | (cp >> 6));
        out[1] = (char)(0x80 | (cp & 0x3F));
        return 2;
    }
    if (cp < 0x10000) {
        out[0] = (char)(0xE0 | (cp >> 12));
        out[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[2] = (char)(0x80 | (cp & 0x3F));
        return 3;
    }
    out[0] = (char)(0xF0 | (cp >> 18));
    out[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
    out[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
    out[3] = (char)(0x80 | (cp & 0x3F));
    return 4;
}

/* decodifica la stringa JSON che inizia in `p` (virgoletta compresa). */
static const char* json_parse_string(const char* p, char* out, int cap)
{
    if (!p || *p != '"' || !out || cap <= 0) return NULL;
    p++;
    int n = 0;
    while (*p) {
        unsigned char c = (unsigned char)*p;
        if (c == '"') { out[n] = 0; return p + 1; }
        if (c == '\\') {
            p++;
            if (!*p) return NULL;
            unsigned cp = 0;
            switch (*p) {
            case '"':  cp = '"';  p++; break;
            case '\\': cp = '\\'; p++; break;
            case '/':  cp = '/';  p++; break;
            case 'b':  cp = '\b'; p++; break;
            case 'f':  cp = '\f'; p++; break;
            case 'n':  cp = '\n'; p++; break;
            case 'r':  cp = '\r'; p++; break;
            case 't':  cp = '\t'; p++; break;
            case 'u': {
                unsigned hi = 0;
                if (!json_hex4(p + 1, &hi)) return NULL;
                p += 5;
                cp = hi;
                if (hi >= 0xD800 && hi <= 0xDBFF && p[0] == '\\' && p[1] == 'u') {
                    unsigned lo = 0;
                    if (json_hex4(p + 2, &lo) && lo >= 0xDC00 && lo <= 0xDFFF) {
                        cp = 0x10000u + ((hi - 0xD800u) << 10) + (lo - 0xDC00u);
                        p += 6;
                    }
                }
                break;
            }
            default: cp = (unsigned char)*p; p++; break;
            }
            char tmp[4];
            size_t k = utf8_put(cp, tmp);
            for (size_t i = 0; i < k && n < cap - 1; i++) out[n++] = tmp[i];
        } else {
            if (n < cap - 1) out[n++] = (char)c;
            p++;
        }
    }
    return NULL;
}

/* valore dopo `"chiave" :` nell'intervallo [js,end). */
static const char* json_value_n(const char* js, const char* end, const char* key)
{
    if (!js || !key) return NULL;
    if (!end) end = js + strlen(js);
    char pat[128];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    size_t pl = strlen(pat);
    const char* p = js;
    while (p < end && (p = strstr(p, pat)) != NULL && p < end) {
        if (p + pl > end) break;
        const char* q = p + pl;
        while (q < end && (*q == ' ' || *q == '\t' || *q == '\r' || *q == '\n')) q++;
        if (q < end && *q == ':') {
            q++;
            while (q < end && (*q == ' ' || *q == '\t' || *q == '\r' || *q == '\n')) q++;
            return q;
        }
        p += pl;
    }
    return NULL;
}

static const char* json_value(const char* js, const char* key)
{
    return js ? json_value_n(js, js + strlen(js), key) : NULL;
}

/* i campi di intestazione (jsonrpc/id/method) stanno prima di "params". */
static const char* json_top_end(const char* js)
{
    const char* p = js ? strstr(js, "\"params\"") : NULL;
    return p ? p : (js ? js + strlen(js) : NULL);
}

static int json_get_string_n(const char* js, const char* end, const char* key,
                             char* out, int cap)
{
    if (!out || cap <= 0) return 0;
    out[0] = 0;
    const char* v = json_value_n(js, end, key);
    if (!v || *v != '"') return 0;
    return json_parse_string(v, out, cap) != NULL;
}

static int json_get_string(const char* js, const char* key, char* out, int cap)
{
    return json_get_string_n(js, NULL, key, out, cap);
}

static int json_get_int(const char* js, const char* key, long* out)
{
    const char* v = json_value(js, key);
    if (!v) return 0;
    if (*v != '-' && !isdigit((unsigned char)*v)) return 0;
    *out = strtol(v, NULL, 10);
    return 1;
}

/* id JSON-RPC (numero o stringa) come token raw, solo prima di "params". */
static void json_get_id(const char* js, char* out, int cap)
{
    if (!out || cap <= 0) return;
    out[0] = 0;
    const char* v = json_value_n(js, json_top_end(js), "id");
    if (!v) return;
    if (*v == '"') {
        json_parse_string(v, out, cap);
        return;
    }
    int n = 0;
    while (*v && *v != ',' && *v != '}' && n < cap - 1) out[n++] = *v++;
    while (n > 0 && isspace((unsigned char)out[n - 1])) n--;
    out[n] = 0;
}

static int get_position(const char* body, long* line, long* ch)
{
    const char* pos = json_value(body, "position");
    if (!pos || *pos != '{') return 0;
    *line = 0;
    *ch = 0;
    return json_get_int(pos, "line", line) && json_get_int(pos, "character", ch);
}

/* elemento stringa `index` dell'array JSON `key` (usato per arguments). */
static int json_array_string(const char* body, int index, char* out, int cap)
{
    if (!out || cap <= 0) return 0;
    out[0] = 0;
    const char* v = json_value(body, "arguments");
    if (!v || *v != '[') return 0;
    const char* p = v + 1;
    int idx = 0;
    while (*p) {
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n' || *p == ',') p++;
        if (!*p || *p == ']') return 0;
        if (*p == '"') {
            char tmp[4096];
            const char* next = json_parse_string(p, tmp, (int)sizeof(tmp));
            if (!next) return 0;
            if (idx == index) {
                snprintf(out, (size_t)cap, "%s", tmp);
                return 1;
            }
            idx++;
            p = next;
        } else {
            int depth = 0;
            while (*p) {
                if (*p == '{' || *p == '[') depth++;
                else if (*p == '}' || *p == ']') {
                    if (depth == 0) break;
                    depth--;
                } else if (*p == ',' && depth == 0) break;
                p++;
            }
            idx++;
        }
    }
    return 0;
}

/* ── framing Content-Length ────────────────────────────────────── */

static long read_content_length(void)
{
    char line[256];
    long len = -1;
    while (fgets(line, sizeof(line), stdin)) {
        if (strcmp(line, "\r\n") == 0 || strcmp(line, "\n") == 0) break;
        if (strncasecmp(line, "Content-Length:", 15) == 0) len = atol(line + 15);
    }
    return len;
}

static char* read_body(long len)
{
    if (len <= 0 || len > LSP_MAX_BODY) return NULL;
    char* buf = (char*)malloc((size_t)len + 1);
    if (!buf) return NULL;
    size_t got = fread(buf, 1, (size_t)len, stdin);
    buf[got] = 0;
    if ((long)got != len) { free(buf); return NULL; }
    return buf;
}

static void write_message(const char* body)
{
    if (!body) return;
    printf("Content-Length: %zu\r\n\r\n%s", strlen(body), body);
    fflush(stdout);
}

static void send_result(const char* id, const char* result)
{
    sb_t sb;
    sb_init(&sb);
    sb_append(&sb, "{\"jsonrpc\":\"2.0\",\"id\":");
    sb_append(&sb, id);
    sb_append(&sb, ",\"result\":");
    sb_append(&sb, result);
    sb_append(&sb, "}");
    write_message(sb.data);
    sb_free(&sb);
}

static void send_error(const char* id, int code, const char* msg)
{
    sb_t sb;
    sb_init(&sb);
    sb_append(&sb, "{\"jsonrpc\":\"2.0\",\"id\":");
    sb_append(&sb, id);
    sb_appendf(&sb, ",\"error\":{\"code\":%d,\"message\":", code);
    sb_jstr(&sb, msg);
    sb_append(&sb, "}}");
    write_message(sb.data);
    sb_free(&sb);
}

/* ── documenti aperti ──────────────────────────────────────────── */

typedef struct { char uri[LSP_URI_CAP]; char* text; } lsp_doc_t;
static lsp_doc_t g_docs[LSP_MAX_DOCS];
static int g_ndocs;
static char g_active_uri[LSP_URI_CAP];

static char* lsp_strdup(const char* s)
{
    size_t n = strlen(s ? s : "");
    char* p = (char*)malloc(n + 1);
    if (p) { if (n) memcpy(p, s, n); p[n] = 0; }
    return p;
}

static int doc_index(const char* uri)
{
    if (!uri) return -1;
    for (int i = 0; i < g_ndocs; i++)
        if (!strcmp(g_docs[i].uri, uri)) return i;
    return -1;
}

static const char* doc_text(const char* uri)
{
    int i = doc_index(uri);
    return i >= 0 ? g_docs[i].text : NULL;
}

static void doc_put(const char* uri, const char* text)
{
    if (!uri || !*uri) return;
    char* copy = lsp_strdup(text ? text : "");
    if (!copy) return;
    int i = doc_index(uri);
    if (i < 0) {
        if (g_ndocs >= LSP_MAX_DOCS) { free(copy); return; }
        i = g_ndocs++;
        snprintf(g_docs[i].uri, sizeof(g_docs[i].uri), "%s", uri);
        g_docs[i].text = NULL;
    }
    free(g_docs[i].text);
    g_docs[i].text = copy;
    snprintf(g_active_uri, sizeof(g_active_uri), "%s", uri);
}

static void doc_del(const char* uri)
{
    int i = doc_index(uri);
    if (i < 0) return;
    free(g_docs[i].text);
    for (int j = i; j < g_ndocs - 1; j++) g_docs[j] = g_docs[j + 1];
    g_ndocs--;
    if (!strcmp(g_active_uri, uri)) {
        if (g_ndocs > 0) snprintf(g_active_uri, sizeof(g_active_uri), "%s", g_docs[g_ndocs - 1].uri);
        else g_active_uri[0] = 0;
    }
}

/* Il modello IDE condiviso (gmb_ide) ha un solo tab attivo: lo sincronizziamo con
 * il documento della richiesta corrente. Il buffer vero resta nei documenti LSP. */
static gmb_ide_t* lsp_model(const char* uri)
{
    static gmb_ide_t* ide = NULL;
    if (!ide) {
        ide = gmb_ide_static();
        gmb_ide_tab_open(ide, "lsp.bas", "");
    }
    const char* text = uri ? doc_text(uri) : NULL;
    gmb_ide_tab_activate(ide, 0);
    gmb_ide_set_text(ide, 0, text ? text : "");
    return ide;
}

/* ── righe, colonne UTF-16, identificatori ─────────────────────── */

static int doc_line_bounds(const char* text, long line0, const char** start, size_t* len)
{
    if (!text || line0 < 0) return 0;
    const char* p = text;
    long line = 0;
    while (line < line0) {
        const char* nl = strchr(p, '\n');
        if (!nl) return 0;
        p = nl + 1;
        line++;
    }
    const char* e = p;
    while (*e && *e != '\n' && *e != '\r') e++;
    *start = p;
    *len = (size_t)(e - p);
    return 1;
}

static size_t utf8_seq_len(unsigned char c)
{
    if ((c & 0xE0) == 0xC0) return 2;
    if ((c & 0xF0) == 0xE0) return 3;
    if ((c & 0xF8) == 0xF0) return 4;
    return 1;
}

static size_t utf16_to_byte(const char* s, size_t len, long u16)
{
    size_t i = 0;
    long units = 0;
    while (i < len && units < u16) {
        size_t sz = utf8_seq_len((unsigned char)s[i]);
        if (i + sz > len) sz = 1;
        i += sz;
        units += (sz == 4) ? 2 : 1;
    }
    return i;
}

static long byte_to_utf16(const char* s, size_t len, size_t byte)
{
    if (byte > len) byte = len;
    size_t i = 0;
    long units = 0;
    while (i < byte) {
        size_t sz = utf8_seq_len((unsigned char)s[i]);
        if (i + sz > len) sz = 1;
        i += sz;
        units += (sz == 4) ? 2 : 1;
    }
    return units;
}

static int ident_char(unsigned char c)
{
    return isalnum(c) || c == '_' || c == '$';
}

static int word_at(const char* text, long line0, long ch0, char* out, int cap)
{
    if (!out || cap <= 0) return 0;
    out[0] = 0;
    const char* line = NULL;
    size_t len = 0;
    if (!doc_line_bounds(text, line0, &line, &len)) return 0;
    size_t off = utf16_to_byte(line, len, ch0);
    if (off > len) off = len;
    size_t s = off, e = off;
    if (off < len && ident_char((unsigned char)line[off])) {
        while (s > 0 && ident_char((unsigned char)line[s - 1])) s--;
        while (e < len && ident_char((unsigned char)line[e])) e++;
    } else if (off > 0 && ident_char((unsigned char)line[off - 1])) {
        while (s > 0 && ident_char((unsigned char)line[s - 1])) s--;
        while (e < len && ident_char((unsigned char)line[e])) e++;
    }
    if (e <= s) return 0;
    int n = (int)(e - s);
    if (n >= cap) n = cap - 1;
    memcpy(out, line + s, (size_t)n);
    out[n] = 0;
    return 1;
}

static void prefix_at(const char* text, long line0, long ch0, char* out, int cap)
{
    if (!out || cap <= 0) return;
    out[0] = 0;
    const char* line = NULL;
    size_t len = 0;
    if (!doc_line_bounds(text, line0, &line, &len)) return;
    size_t off = utf16_to_byte(line, len, ch0);
    if (off > len) off = len;
    size_t s = off;
    while (s > 0 && ident_char((unsigned char)line[s - 1])) s--;
    int n = (int)(off - s);
    if (n >= cap) n = cap - 1;
    memcpy(out, line + s, (size_t)n);
    out[n] = 0;
}

/* ── diagnostica: lexer + lint del modello condiviso ───────────── */

static void diag_add(sb_t* d, int* n, long line, long col, long endcol,
                     int severity, const char* msg)
{
    if (*n) sb_append(d, ",");
    (*n)++;
    sb_appendf(d, "{\"range\":{\"start\":{\"line\":%ld,\"character\":%ld},"
                  "\"end\":{\"line\":%ld,\"character\":%ld}},"
                  "\"severity\":%d,\"source\":\"gmb-lsp\",\"message\":",
               line, col, line, endcol, severity);
    sb_jstr(d, msg);
    sb_append(d, "}");
}

static void send_diagnostics(const char* uri)
{
    const char* text = doc_text(uri);
    if (!text) return;

    sb_t list;
    sb_init(&list);
    int n = 0;

    /* token sconosciuti dal lexer C condiviso */
    gmb_lex_result_t lx = gmb_lexer_scan(text, (long)strlen(text));
    for (int i = 0; i < lx.count; i++) {
        const gmb_token_t* t = &lx.tokens[i];
        if (t->kind != GMB_TOK_Unknown || t->length <= 0) continue;
        long line = t->line > 0 ? (long)t->line - 1 : 0;
        long col = t->col > 0 ? (long)t->col - 1 : 0;
        char msg[512];
        snprintf(msg, sizeof(msg), "Token sconosciuto: %.*s", t->length, t->lexeme);
        diag_add(&list, &n, line, col, col + t->length, 1, msg);
    }
    gmb_lex_result_free(&lx);

    /* lint (tab, parentesi, blocchi aperti) dal modello gmb_ide */
    static char lint[LSP_CMD_BUF];
    lint[0] = 0;
    gmb_ide_t* ide = lsp_model(uri);
    gmb_ide_lint(ide, lint, (int)sizeof(lint));
    const char* p = lint;
    while (*p) {
        const char* semi = strchr(p, ';');
        size_t len = semi ? (size_t)(semi - p) : strlen(p);
        if (len > 0 && len < 500) {
            char item[512];
            memcpy(item, p, len);
            item[len] = 0;
            char* bar = strchr(item, '|');
            if (bar) {
                *bar = 0;
                long ln = strtol(item, NULL, 10);
                if (ln < 0) ln = 0;
                char* msg = bar + 1;
                char* bar2 = strchr(msg, '|');
                if (bar2) *bar2 = 0;
                long endcol = 1;
                const char* ls = NULL;
                size_t ll = 0;
                if (doc_line_bounds(text, ln, &ls, &ll)) endcol = byte_to_utf16(ls, ll, ll);
                int sev = strncmp(msg, "Parentesi", 9) == 0 ? 1 : 2;
                diag_add(&list, &n, ln, 0, endcol, sev, msg);
            }
        }
        if (!semi) break;
        p = semi + 1;
    }

    sb_t body;
    sb_init(&body);
    sb_append(&body, "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/publishDiagnostics\","
                     "\"params\":{\"uri\":");
    sb_jstr(&body, uri);
    sb_append(&body, ",\"diagnostics\":[");
    if (list.data) sb_append(&body, list.data);
    sb_append(&body, "]}}");
    write_message(body.data);
    sb_free(&body);
    sb_free(&list);
}

/* ── richieste ─────────────────────────────────────────────────── */

static const char* lsp_kind_name(int kind)
{
    switch (kind) {
    case GMB_IDE_SYM_SUB: return "SUB";
    case GMB_IDE_SYM_FUNCTION: return "FUNCTION";
    case GMB_IDE_SYM_GENERATOR: return "GENERATOR";
    case GMB_IDE_SYM_CONST: return "CONST";
    case GMB_IDE_SYM_TYPE: return "TYPE";
    default: return "VARIABLE";
    }
}

static int lsp_symbol_kind(int kind)
{
    switch (kind) {
    case GMB_IDE_SYM_SUB:
    case GMB_IDE_SYM_FUNCTION:
    case GMB_IDE_SYM_GENERATOR: return 12;  /* Function */
    case GMB_IDE_SYM_CONST:     return 14;  /* Constant */
    case GMB_IDE_SYM_TYPE:      return 23;  /* Struct */
    default:                    return 13;  /* Variable */
    }
}

static void handle_initialize(const char* id)
{
    sb_t r;
    sb_init(&r);
    sb_append(&r, "{\"capabilities\":{\"textDocumentSync\":1,"
                  "\"completionProvider\":{\"triggerCharacters\":[\".\",\"(\",\" \",\",\"]},"
                  "\"hoverProvider\":true,\"definitionProvider\":true,"
                  "\"referencesProvider\":true,\"documentSymbolProvider\":true,"
                  "\"renameProvider\":true,"
                  "\"executeCommandProvider\":{\"commands\":[");
    int n = 0;
    for (int i = 0; i < gmb_ide_cmd_count(); i++) {
        const gmb_ide_cmd_t* c = gmb_ide_cmd_at(i);
        if (!c || !gmb_ide_cmd_is_text(c->id)) continue;
        if (n++) sb_append(&r, ",");
        sb_jstr(&r, c->id);
    }
    sb_append(&r, "]}},\"serverInfo\":{\"name\":\"gmb-lsp\",\"version\":\"0.2.0\"}}");
    send_result(id, r.data);
    sb_free(&r);
}

/* catalogo comandi condiviso (gmb_ide_cmd): stesso elenco di palette GUI/TUI. */
static void handle_command_list(const char* id)
{
    sb_t r;
    sb_init(&r);
    sb_append(&r, "{\"commands\":[");
    int n = 0;
    for (int i = 0; i < gmb_ide_cmd_count(); i++) {
        const gmb_ide_cmd_t* c = gmb_ide_cmd_at(i);
        if (!c) continue;
        if (n++) sb_append(&r, ",");
        sb_append(&r, "{\"id\":");
        sb_jstr(&r, c->id);
        sb_append(&r, ",\"title\":");
        sb_jstr(&r, c->title ? c->title : "");
        sb_append(&r, ",\"keys\":");
        sb_jstr(&r, c->keys ? c->keys : "");
        sb_append(&r, ",\"when\":");
        sb_jstr(&r, c->when ? c->when : "");
        sb_append(&r, ",\"kind\":");
        sb_jstr(&r, c->kind == GMB_IDE_CMD_TEXT ? "text" :
                    c->kind == GMB_IDE_CMD_WINDOW ? "window" : "app");
        sb_append(&r, gmb_ide_cmd_is_text(c->id) ? ",\"textCommand\":true,\"doc\":"
                                                 : ",\"textCommand\":false,\"doc\":");
        sb_jstr(&r, c->doc ? c->doc : "");
        sb_append(&r, "}");
    }
    sb_append(&r, "]}");
    send_result(id, r.data);
    sb_free(&r);
}

static int complete_kind(gmb_ide_t* ide, const char* word)
{
    if (gmb_ide_is_keyword(word)) return 14;  /* Keyword */
    int count = gmb_ide_sym_count(ide);
    for (int i = 0; i < count; i++) {
        if (strcasecmp(gmb_ide_sym_name(ide, i), word) == 0) {
            int k = gmb_ide_sym_kind(ide, i);
            switch (k) {
            case GMB_IDE_SYM_SUB:
            case GMB_IDE_SYM_FUNCTION:
            case GMB_IDE_SYM_GENERATOR: return 3;   /* Function */
            case GMB_IDE_SYM_CONST:     return 21;  /* Constant */
            case GMB_IDE_SYM_TYPE:      return 22;  /* Struct */
            default:                    return 6;   /* Variable */
            }
        }
    }
    return 6;
}

static void handle_completion(const char* body, const char* id)
{
    char uri[LSP_URI_CAP] = "";
    long line = 0, ch = 0;
    json_get_string(body, "uri", uri, (int)sizeof(uri));
    const char* text = doc_text(uri);
    if (!text || !get_position(body, &line, &ch)) { send_result(id, "null"); return; }

    char prefix[256];
    prefix_at(text, line, ch, prefix, (int)sizeof(prefix));
    gmb_ide_t* ide = lsp_model(uri);
    static char list[LSP_COMP_BUF];
    list[0] = 0;
    gmb_ide_complete(ide, prefix, list, (int)sizeof(list));

    sb_t r;
    sb_init(&r);
    sb_append(&r, "{\"isIncomplete\":false,\"items\":[");
    int n = 0;
    const char* p = list;
    while (*p) {
        const char* semi = strchr(p, ';');
        size_t len = semi ? (size_t)(semi - p) : strlen(p);
        if (len > 0 && len < 240) {
            char word[256];
            memcpy(word, p, len);
            word[len] = 0;
            if (n++) sb_append(&r, ",");
            sb_append(&r, "{\"label\":");
            sb_jstr(&r, word);
            sb_appendf(&r, ",\"kind\":%d,\"insertText\":", complete_kind(ide, word));
            sb_jstr(&r, word);
            sb_append(&r, "}");
        }
        if (!semi) break;
        p = semi + 1;
    }
    sb_append(&r, "]}");
    send_result(id, r.data);
    sb_free(&r);
}

static void handle_hover(const char* body, const char* id)
{
    char uri[LSP_URI_CAP] = "";
    long line = 0, ch = 0;
    json_get_string(body, "uri", uri, (int)sizeof(uri));
    const char* text = doc_text(uri);
    char word[256];
    if (!text || !get_position(body, &line, &ch) ||
        !word_at(text, line, ch, word, (int)sizeof(word))) {
        send_result(id, "null");
        return;
    }

    gmb_ide_t* ide = lsp_model(uri);
    int count = gmb_ide_sym_count(ide);
    int found = -1;
    for (int i = 0; i < count; i++) {
        if (strcasecmp(gmb_ide_sym_name(ide, i), word) == 0) { found = i; break; }
    }
    char md[512];
    if (found >= 0) {
        snprintf(md, sizeof(md), "**%s** `%s` — riga %d",
                 lsp_kind_name(gmb_ide_sym_kind(ide, found)),
                 gmb_ide_sym_name(ide, found), gmb_ide_sym_line(ide, found) + 1);
    } else if (gmb_ide_is_keyword(word)) {
        snprintf(md, sizeof(md), "Parola chiave GMBasic: `%s`", word);
    } else {
        snprintf(md, sizeof(md), "`%s`", word);
    }

    sb_t r;
    sb_init(&r);
    sb_append(&r, "{\"contents\":{\"kind\":\"markdown\",\"value\":");
    sb_jstr(&r, md);
    sb_append(&r, "}}");
    send_result(id, r.data);
    sb_free(&r);
}

static void handle_definition(const char* body, const char* id)
{
    char uri[LSP_URI_CAP] = "";
    long line = 0, ch = 0;
    json_get_string(body, "uri", uri, (int)sizeof(uri));
    const char* text = doc_text(uri);
    char word[256];
    if (!text || !get_position(body, &line, &ch) ||
        !word_at(text, line, ch, word, (int)sizeof(word))) {
        send_result(id, "null");
        return;
    }
    gmb_ide_t* ide = lsp_model(uri);
    long def = gmb_ide_goto_def(ide, word);
    if (def < 0) { send_result(id, "null"); return; }

    sb_t r;
    sb_init(&r);
    sb_append(&r, "{\"uri\":");
    sb_jstr(&r, uri);
    sb_appendf(&r, ",\"range\":{\"start\":{\"line\":%ld,\"character\":0},"
                   "\"end\":{\"line\":%ld,\"character\":0}}}", def, def);
    send_result(id, r.data);
    sb_free(&r);
}

static void handle_references(const char* body, const char* id)
{
    char uri[LSP_URI_CAP] = "";
    long line = 0, ch = 0;
    json_get_string(body, "uri", uri, (int)sizeof(uri));
    const char* text = doc_text(uri);
    char word[256];
    if (!text || !get_position(body, &line, &ch) ||
        !word_at(text, line, ch, word, (int)sizeof(word))) {
        send_result(id, "[]");
        return;
    }
    gmb_ide_t* ide = lsp_model(uri);
    char refs[LSP_CMD_BUF];
    refs[0] = 0;
    gmb_ide_find_refs(ide, word, refs, (int)sizeof(refs));

    sb_t r;
    sb_init(&r);
    sb_append(&r, "[");
    int n = 0;
    const char* p = refs;
    while (*p) {
        const char* semi = strchr(p, ';');
        if (semi) {
            long ln = strtol(p, NULL, 10);
            if (ln >= 0) {
                long endcol = 1;
                const char* ls = NULL;
                size_t ll = 0;
                if (doc_line_bounds(text, ln, &ls, &ll)) endcol = byte_to_utf16(ls, ll, ll);
                if (n++) sb_append(&r, ",");
                sb_append(&r, "{\"uri\":");
                sb_jstr(&r, uri);
                sb_appendf(&r, ",\"range\":{\"start\":{\"line\":%ld,\"character\":0},"
                               "\"end\":{\"line\":%ld,\"character\":%ld}}}", ln, ln, endcol);
                p = semi + 1;
                continue;
            }
        }
        break;
    }
    sb_append(&r, "]");
    send_result(id, r.data);
    sb_free(&r);
}

static void handle_document_symbol(const char* body, const char* id)
{
    char uri[LSP_URI_CAP] = "";
    json_get_string(body, "uri", uri, (int)sizeof(uri));
    const char* text = doc_text(uri);
    if (!text) { send_result(id, "[]"); return; }
    gmb_ide_t* ide = lsp_model(uri);
    int count = gmb_ide_sym_count(ide);

    sb_t r;
    sb_init(&r);
    sb_append(&r, "[");
    int n = 0;
    for (int i = 0; i < count; i++) {
        long ln = gmb_ide_sym_line(ide, i);
        if (ln < 0) continue;
        long endcol = 0;
        const char* ls = NULL;
        size_t ll = 0;
        if (doc_line_bounds(text, ln, &ls, &ll)) endcol = byte_to_utf16(ls, ll, ll);
        if (n++) sb_append(&r, ",");
        sb_append(&r, "{\"name\":");
        sb_jstr(&r, gmb_ide_sym_name(ide, i));
        sb_appendf(&r, ",\"kind\":%d,"
                       "\"range\":{\"start\":{\"line\":%ld,\"character\":0},"
                       "\"end\":{\"line\":%ld,\"character\":%ld}},"
                       "\"selectionRange\":{\"start\":{\"line\":%ld,\"character\":0},"
                       "\"end\":{\"line\":%ld,\"character\":%ld}}}",
                   lsp_symbol_kind(gmb_ide_sym_kind(ide, i)),
                   ln, ln, endcol, ln, ln, endcol);
    }
    sb_append(&r, "]");
    send_result(id, r.data);
    sb_free(&r);
}

static void handle_rename(const char* body, const char* id)
{
    char uri[LSP_URI_CAP] = "";
    char newname[256] = "";
    long line = 0, ch = 0;
    json_get_string(body, "uri", uri, (int)sizeof(uri));
    json_get_string(body, "newName", newname, (int)sizeof(newname));
    const char* text = doc_text(uri);
    char word[256];
    if (!text || !get_position(body, &line, &ch) ||
        !word_at(text, line, ch, word, (int)sizeof(word)) || !word[0]) {
        send_error(id, -32602, "Nessun simbolo sotto il cursore");
        return;
    }
    if (!newname[0] || gmb_ide_is_keyword(newname)) {
        send_error(id, -32602, "Nome non valido (vuoto o parola chiave)");
        return;
    }
    for (const char* p = newname; *p; p++) {
        if (!ident_char((unsigned char)*p)) {
            send_error(id, -32602, "Il nuovo nome deve essere un identificatore");
            return;
        }
    }
    if (!strcmp(word, newname)) { send_result(id, "null"); return; }

    sb_t edits;
    sb_init(&edits);
    int n = 0;
    size_t wl = strlen(word);
    const char* p = text;
    long ln = 0;
    for (;;) {
        const char* e = p;
        while (*e && *e != '\n' && *e != '\r') e++;
        size_t len = (size_t)(e - p);
        for (size_t i = 0; i + wl <= len; ) {
            if (!strncmp(p + i, word, wl) &&
                (i == 0 || !ident_char((unsigned char)p[i - 1])) &&
                (i + wl >= len || !ident_char((unsigned char)p[i + wl]))) {
                long c0 = byte_to_utf16(p, len, i);
                long c1 = byte_to_utf16(p, len, i + wl);
                if (n++) sb_append(&edits, ",");
                sb_appendf(&edits, "{\"range\":{\"start\":{\"line\":%ld,\"character\":%ld},"
                                   "\"end\":{\"line\":%ld,\"character\":%ld}},\"newText\":",
                           ln, c0, ln, c1);
                sb_jstr(&edits, newname);
                sb_append(&edits, "}");
                i += wl;
            } else {
                i++;
            }
        }
        if (!*e) break;
        if (*e == '\r' && e[1] == '\n') e += 2;
        else e += 1;
        p = e;
        ln++;
    }

    sb_t r;
    sb_init(&r);
    sb_append(&r, "{\"changes\":{");
    sb_jstr(&r, uri);
    sb_append(&r, ":[");
    if (edits.data) sb_append(&r, edits.data);
    sb_append(&r, "]}}");
    send_result(id, r.data);
    sb_free(&r);
    sb_free(&edits);
}

static void handle_execute_command(const char* body, const char* id)
{
    char command[256] = "";
    json_get_string(body, "command", command, (int)sizeof(command));
    const gmb_ide_cmd_t* cmd = gmb_ide_cmd_find(command);
    if (!cmd) {
        char msg[400];
        snprintf(msg, sizeof(msg), "Comando sconosciuto: %s", command);
        send_error(id, -32602, msg);
        return;
    }
    if (!gmb_ide_cmd_is_text(command)) {
        char msg[400];
        snprintf(msg, sizeof(msg),
                 "Il comando %s non e' un comando di testo: l'host LSP non puo' eseguirlo",
                 command);
        send_error(id, -32602, msg);
        return;
    }

    char uri[LSP_URI_CAP] = "";
    char args[1024] = "";
    if (!json_array_string(body, 0, uri, (int)sizeof(uri)) || !uri[0])
        snprintf(uri, sizeof(uri), "%s", g_active_uri);
    json_array_string(body, 1, args, (int)sizeof(args));
    if (!uri[0] || !doc_text(uri)) {
        send_error(id, -32602, "Nessun documento aperto (arguments[0] = uri)");
        return;
    }

    const char* text = doc_text(uri);
    int cap = (int)(strlen(text) * 4 + 65536);
    char* out = (char*)malloc((size_t)cap);
    if (!out) { send_error(id, -32000, "Memoria esaurita"); return; }
    int written = gmb_ide_cmd_text_apply(command, text, args, out, cap);
    if (written < 0) {
        free(out);
        send_error(id, -32000, "Applicazione del comando fallita");
        return;
    }

    /* posizione di fine documento in unita' UTF-16 (per lo replace completo) */
    long end_line = 0;
    const char* last = out;
    for (const char* p = out; *p; p++) {
        if (*p == '\n') { end_line++; last = p + 1; }
    }
    size_t tail = (size_t)((out + strlen(out)) - last);
    long end_char = byte_to_utf16(last, tail, tail);

    doc_put(uri, out);
    send_result(id, "{\"applied\":true}");

    /* server -> client: applica la sostituzione al buffer dell'editor */
    static int apply_seq = 0;
    sb_t req;
    sb_init(&req);
    sb_appendf(&req, "{\"jsonrpc\":\"2.0\",\"id\":\"gmb-edit-%d\",\"method\":\"workspace/applyEdit\","
                     "\"params\":{\"edit\":{\"changes\":{", ++apply_seq);
    sb_jstr(&req, uri);
    sb_appendf(&req, ":[{\"range\":{\"start\":{\"line\":0,\"character\":0},"
                     "\"end\":{\"line\":%ld,\"character\":%ld}},\"newText\":",
               end_line, end_char);
    sb_jstr(&req, out);
    sb_append(&req, "}]}}}}");
    write_message(req.data);
    sb_free(&req);
    free(out);
    send_diagnostics(uri);
}

/* ── server ────────────────────────────────────────────────────── */

int gmb_lsp_run(void)
{
    bool shutdown_requested = false;

    for (;;) {
        long len = read_content_length();
        if (len < 0) break;
        char* body = read_body(len);
        if (!body) continue;

        char method[128] = "";
        char id[64] = "";
        json_get_string_n(body, json_top_end(body), "method", method, (int)sizeof(method));
        json_get_id(body, id, (int)sizeof(id));
        bool is_request = id[0] != 0;
        if (!is_request) snprintf(id, sizeof(id), "null");

        if (strcmp(method, "initialize") == 0) {
            handle_initialize(id);
        } else if (strcmp(method, "initialized") == 0) {
            /* notifica: niente risposta */
        } else if (strcmp(method, "shutdown") == 0) {
            shutdown_requested = true;
            send_result(id, "null");
        } else if (strcmp(method, "exit") == 0) {
            free(body);
            return shutdown_requested ? 0 : 1;
        } else if (strcmp(method, "gmb/commands") == 0) {
            if (is_request) handle_command_list(id);
        } else if (strcmp(method, "textDocument/didOpen") == 0) {
            char uri[LSP_URI_CAP] = "";
            json_get_string(body, "uri", uri, (int)sizeof(uri));
            char* text = (char*)malloc(strlen(body) + 1);
            if (text) {
                int cap = (int)(strlen(body) + 1);
                if (!json_get_string(body, "text", text, cap)) text[0] = 0;
                doc_put(uri, text);
                free(text);
                send_diagnostics(uri);
            }
        } else if (strcmp(method, "textDocument/didChange") == 0) {
            char uri[LSP_URI_CAP] = "";
            json_get_string(body, "uri", uri, (int)sizeof(uri));
            const char* cc = json_value(body, "contentChanges");
            char* text = (char*)malloc(strlen(body) + 1);
            if (text) {
                int cap = (int)(strlen(body) + 1);
                if (!(cc && json_get_string(cc, "text", text, cap)) &&
                    !json_get_string(body, "text", text, cap))
                    text[0] = 0;
                doc_put(uri, text);
                free(text);
                send_diagnostics(uri);
            }
        } else if (strcmp(method, "textDocument/didClose") == 0) {
            char uri[LSP_URI_CAP] = "";
            json_get_string(body, "uri", uri, (int)sizeof(uri));
            doc_del(uri);
            sb_t notif;
            sb_init(&notif);
            sb_append(&notif, "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/publishDiagnostics\","
                              "\"params\":{\"uri\":");
            sb_jstr(&notif, uri);
            sb_append(&notif, ",\"diagnostics\":[]}}");
            write_message(notif.data);
            sb_free(&notif);
        } else if (strcmp(method, "textDocument/completion") == 0) {
            handle_completion(body, id);
        } else if (strcmp(method, "textDocument/hover") == 0) {
            handle_hover(body, id);
        } else if (strcmp(method, "textDocument/definition") == 0) {
            handle_definition(body, id);
        } else if (strcmp(method, "textDocument/references") == 0) {
            handle_references(body, id);
        } else if (strcmp(method, "textDocument/documentSymbol") == 0) {
            handle_document_symbol(body, id);
        } else if (strcmp(method, "textDocument/rename") == 0) {
            handle_rename(body, id);
        } else if (strcmp(method, "workspace/executeCommand") == 0) {
            handle_execute_command(body, id);
        } else if (*method && is_request) {
            send_error(id, -32601, "Metodo non implementato");
        }
        free(body);
    }
    return 0;
}
