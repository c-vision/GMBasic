/* ============================================================================
 * gmb_bsp_page.c — compilatore completo di pagine .bsp (direttive, layout,
 * sezioni, partial, @Model/@Html.*, anti-XSS, RENDERBODY/COMPONENT).
 * Sorgente unica C dietro CommonLib.Http.BspCompiler (§0bis).
 * ============================================================================ */
#include "gmb_bsp.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#if defined(_WIN32) || defined(_WIN64)
#include <direct.h>
#define bp_getcwd(buf, n) _getcwd(buf, n)
#else
#include <unistd.h>
#define bp_getcwd(buf, n) getcwd(buf, n)
#endif

typedef struct { char* p; size_t n, cap; } sb_t;

static int sb_addn(sb_t* b, const char* s, size_t n)
{
    if (!b) return 0;
    if (b->n + n + 1 > b->cap) {
        size_t nc = b->cap ? b->cap * 2 : 512;
        while (nc < b->n + n + 1) nc *= 2;
        char* np = (char*)realloc(b->p, nc);
        if (!np) return 0;
        b->p = np; b->cap = nc;
    }
    if (n) memcpy(b->p + b->n, s, n);
    b->n += n;
    b->p[b->n] = '\0';
    return 1;
}
static int sb_add(sb_t* b, const char* s) { return sb_addn(b, s ? s : "", s ? strlen(s) : 0); }
static int sb_line(sb_t* b, const char* s) { return sb_add(b, s) && sb_add(b, "\n"); }
static int sb_ch(sb_t* b, char c) { return sb_addn(b, &c, 1); }
static char* sb_take(sb_t* b)
{
    if (!b->p) { b->p = (char*)calloc(1, 1); }
    return b->p;
}

static char* bp_strndup(const char* s, size_t n)
{
    char* p = (char*)malloc(n + 1);
    if (!p) return NULL;
    if (n) memcpy(p, s, n);
    p[n] = '\0';
    return p;
}
static char* bp_dup(const char* s) { return bp_strndup(s ? s : "", s ? strlen(s) : 0); }

static int bp_starts_ci(const char* s, const char* p)
{
    if (!s || !p) return 0;
    size_t n = strlen(p);
    return strncasecmp(s, p, n) == 0;
}
static int bp_ends_ci(const char* s, const char* suf)
{
    if (!s || !suf) return 0;
    size_t sl = strlen(s), fl = strlen(suf);
    if (fl > sl) return 0;
    return strncasecmp(s + sl - fl, suf, fl) == 0;
}

typedef struct { char* key; char* val; } kv_t;
typedef struct { kv_t* it; int n, cap; } kvmap_t;

static const char* kv_get(const kvmap_t* m, const char* key)
{
    for (int i = 0; i < m->n; i++)
        if (strcasecmp(m->it[i].key, key) == 0) return m->it[i].val;
    return NULL;
}
static int kv_set(kvmap_t* m, const char* key, const char* val)
{
    for (int i = 0; i < m->n; i++) {
        if (strcasecmp(m->it[i].key, key) == 0) {
            char* nv = bp_dup(val);
            if (!nv) return 0;
            free(m->it[i].val);
            m->it[i].val = nv;
            return 1;
        }
    }
    if (m->n >= m->cap) {
        int nc = m->cap ? m->cap * 2 : 8;
        kv_t* ni = (kv_t*)realloc(m->it, (size_t)nc * sizeof(kv_t));
        if (!ni) return 0;
        m->it = ni; m->cap = nc;
    }
    m->it[m->n].key = bp_dup(key);
    m->it[m->n].val = bp_dup(val);
    if (!m->it[m->n].key || !m->it[m->n].val) return 0;
    m->n++;
    return 1;
}
static int kv_append(kvmap_t* m, const char* key, const char* val)
{
    const char* old = kv_get(m, key);
    if (!old) return kv_set(m, key, val);
    sb_t b; memset(&b, 0, sizeof b);
    sb_add(&b, old); sb_add(&b, ", "); sb_add(&b, val);
    int ok = kv_set(m, key, b.p ? b.p : "");
    free(b.p);
    return ok;
}
static void kv_free(kvmap_t* m)
{
    for (int i = 0; i < m->n; i++) { free(m->it[i].key); free(m->it[i].val); }
    free(m->it);
    memset(m, 0, sizeof *m);
}

typedef struct { char** it; int n, cap; } strset_t;
static int set_has_ci(const strset_t* s, const char* v)
{
    for (int i = 0; i < s->n; i++)
        if (strcasecmp(s->it[i], v) == 0) return 1;
    return 0;
}
static int set_add_ci(strset_t* s, const char* v)
{
    if (set_has_ci(s, v)) return 0;
    if (s->n >= s->cap) {
        int nc = s->cap ? s->cap * 2 : 8;
        char** ni = (char**)realloc(s->it, (size_t)nc * sizeof(char*));
        if (!ni) return 0;
        s->it = ni; s->cap = nc;
    }
    s->it[s->n] = bp_dup(v);
    if (!s->it[s->n]) return 0;
    s->n++;
    return 1;
}
static void set_free(strset_t* s)
{
    for (int i = 0; i < s->n; i++) free(s->it[i]);
    free(s->it);
    memset(s, 0, sizeof *s);
}

/* ---------------------------------------------------------------- filesystem */
static char* bp_full_path(const char* path)
{
    if (!path) return bp_dup("");
    int absolute = (path[0] == '/' || path[0] == '\\'
                    || (isalpha((unsigned char)path[0]) && path[1] == ':'));
    if (absolute) return bp_dup(path);
    char cwd[4096];
    if (!bp_getcwd(cwd, sizeof cwd)) return bp_dup(path);
    sb_t b; memset(&b, 0, sizeof b);
    sb_add(&b, cwd); sb_ch(&b, '/'); sb_add(&b, path);
    return sb_take(&b);
}

static void bp_dirname(const char* path, char* out, size_t cap)
{
    if (!path || !*path) { snprintf(out, cap, "."); return; }
    const char* slash = NULL;
    for (const char* p = path; *p; p++) if (*p == '/' || *p == '\\') slash = p;
    if (!slash) { snprintf(out, cap, "."); return; }
    if (slash == path) { snprintf(out, cap, "/"); return; }
    size_t n = (size_t)(slash - path);
    if (n >= cap) n = cap - 1;
    memcpy(out, path, n);
    out[n] = '\0';
}

static char* bp_combine(const char* dir, const char* rel)
{
    if (!rel) return NULL;
    int absolute = (rel[0] == '/' || rel[0] == '\\'
                    || (isalpha((unsigned char)rel[0]) && rel[1] == ':'));
    if (absolute) return bp_dup(rel);
    sb_t b; memset(&b, 0, sizeof b);
    sb_add(&b, dir && *dir ? dir : ".");
    sb_ch(&b, '/');
    sb_add(&b, rel);
    return sb_take(&b);
}

static int bp_file_exists(const char* path)
{
    FILE* f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

static char* bp_read_file(const char* path)
{
    FILE* f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n < 0) { fclose(f); return NULL; }
    char* buf = (char*)malloc((size_t)n + 1);
    if (!buf) { fclose(f); return NULL; }
    size_t r = fread(buf, 1, (size_t)n, f);
    fclose(f);
    buf[r] = '\0';
    return buf;
}

/* ---------------------------------------------------------------- helpers */
static char* bp_escaped_basic_string(const char* s)
{
    sb_t b; memset(&b, 0, sizeof b);
    sb_ch(&b, '"');
    for (const char* p = s ? s : ""; *p; p++) {
        if (*p == '"') sb_add(&b, "\"\"");
        else sb_ch(&b, *p);
    }
    sb_ch(&b, '"');
    return sb_take(&b);
}

static char* bp_to_basic_string_expr(const char* line)
{
    size_t len = strlen(line);
    size_t lead = 0, trail = 0;
    while (lead < len && line[lead] == '"') lead++;
    while (trail < len - lead && line[len - 1 - trail] == '"') trail++;
    sb_t b; memset(&b, 0, sizeof b);
    for (size_t i = 0; i < lead; i++) sb_add(&b, "CHR$(34) + ");
    sb_ch(&b, '"');
    for (size_t i = lead; i < len - trail; i++) {
        if (line[i] == '"') sb_add(&b, "\"\"");
        else sb_ch(&b, line[i]);
    }
    sb_ch(&b, '"');
    for (size_t i = 0; i < trail; i++) sb_add(&b, " + CHR$(34)");
    return sb_take(&b);
}

static char* bp_normalize_newlines(const char* s)
{
    sb_t b; memset(&b, 0, sizeof b);
    for (const char* p = s ? s : ""; *p; p++) {
        if (*p == '\r') {
            if (p[1] == '\n') p++;
            sb_ch(&b, '\n');
        } else sb_ch(&b, *p);
    }
    return sb_take(&b);
}

static char* bp_trim_dup(const char* s)
{
    if (!s) return bp_dup("");
    while (*s && isspace((unsigned char)*s)) s++;
    size_t n = strlen(s);
    while (n > 0 && isspace((unsigned char)s[n - 1])) n--;
    return bp_strndup(s, n);
}

static void bp_emit_html(const char* html, sb_t* sb)
{
    if (!html) return;
    char* norm = bp_normalize_newlines(html);
    char* starts = norm;
    int all_ws = 1;
    for (const char* p = norm; *p; p++) if (!isspace((unsigned char)*p)) { all_ws = 0; break; }
    if (all_ws) { free(norm); return; }
    char* p = starts;
    while (*p) {
        char* nl = strchr(p, '\n');
        size_t len = nl ? (size_t)(nl - p) : strlen(p);
        if (len > 0) {
            char* line = bp_strndup(p, len);
            char* expr = bp_to_basic_string_expr(line);
            sb_line(sb, "PRINT ");
            /* rimuove il newline appena aggiunto: serve "PRINT <expr>\n" */
            if (sb->n > 0 && sb->p[sb->n - 1] == '\n') sb->p[--sb->n] = '\0';
            sb_add(sb, expr); sb_line(sb, "");
            free(expr); free(line);
        }
        if (!nl) break;
        p = nl + 1;
    }
    free(norm);
}

/* forward */
static int bp_emit_content(const char* content, sb_t* sb, const char* page_path,
                           strset_t* included, kvmap_t* sections);
static int bp_compile_core(const char* source, const char* page_path, sb_t* sb,
                           strset_t* included, int emit_preamble);

static int bp_read_balanced_expr(const char* s, size_t open_idx, char** inner_out, size_t* end_pos)
{
    size_t len = strlen(s);
    if (open_idx >= len || s[open_idx] != '(') return 0;
    int depth = 0, in_str = 0;
    for (size_t i = open_idx; i < len; i++) {
        char c = s[i];
        if (in_str) {
            if (c == '"') in_str = 0;
            continue;
        }
        if (c == '"') { in_str = 1; continue; }
        if (c == '(') depth++;
        else if (c == ')') {
            depth--;
            if (depth == 0) {
                *inner_out = bp_trim_dup(bp_strndup(s + open_idx + 1, i - open_idx - 1));
                if (end_pos) *end_pos = i + 1;
                return 1;
            }
        }
    }
    return 0;
}

static int bp_parse_section(const char* input, char** name_out, char** body_out, size_t* consumed)
{
    /* ^section\s+([A-Za-z_][A-Za-z0-9_]*)\s*\{ */
    if (!bp_starts_ci(input, "section")) return 0;
    const char* p = input + 7;
    while (*p && isspace((unsigned char)*p)) p++;
    const char* ns = p;
    if (!(*p == '_' || isalpha((unsigned char)*p))) return 0;
    p++;
    while (*p && (*p == '_' || isalnum((unsigned char)*p))) p++;
    size_t nlen = (size_t)(p - ns);
    if (nlen == 0) return 0;
    while (*p && isspace((unsigned char)*p)) p++;
    if (*p != '{') return 0;
    p++;
    int depth = 1;
    const char* start = p;
    const char* q = p;
    for (; *q; q++) {
        if (*q == '{') depth++;
        else if (*q == '}') { depth--; if (depth == 0) break; }
    }
    if (!*q) return 0;
    *name_out = bp_strndup(ns, nlen);
    *body_out = bp_trim_dup(bp_strndup(start, (size_t)(q - start)));
    if (consumed) *consumed = (size_t)(q - input) + 1;
    return 1;
}

static char* bp_match_quoted_call(const char* s, const char* prefix, size_t* consumed)
{
    size_t plen = strlen(prefix);
    if (strncasecmp(s, prefix, plen) != 0) return NULL;
    const char* p = s + plen;
    while (*p && isspace((unsigned char)*p)) p++;
    if (*p != '"') return NULL;
    p++;
    const char* start = p;
    while (*p && *p != '"') p++;
    if (*p != '"') return NULL;
    const char* end = p;
    p++;
    while (*p && isspace((unsigned char)*p)) p++;
    if (*p != ')') return NULL;
    p++;
    if (consumed) *consumed = (size_t)(p - s);
    return bp_strndup(start, (size_t)(end - start));
}

static int bp_emit_partial(const char* file, const char* page_path, sb_t* sb,
                           strset_t* included, kvmap_t* sections)
{
    char dir[4096];
    char* full_page = bp_full_path(page_path);
    bp_dirname(full_page, dir, sizeof dir);
    char* combined = bp_combine(dir, file);
    char* partial = bp_full_path(combined);
    free(combined);
    free(full_page);
    if (!set_add_ci(included, partial)) {
        sb_line(sb, "' Partial loop evitato: ");
        /* ricostruisce la riga completa */
        if (sb->n >= 2 && sb->p[sb->n - 2] == '\n') {
            sb->n -= 2; sb->p[sb->n] = '\0';
            sb_add(sb, "' Partial loop evitato: "); sb_add(sb, file); sb_line(sb, "");
        }
        free(partial);
        return 1;
    }
    if (!bp_file_exists(partial)) {
        sb_add(sb, "' Partial non trovato: "); sb_add(sb, file); sb_line(sb, "");
        free(partial);
        return 1;
    }
    char* src = bp_read_file(partial);
    free(partial);
    if (!src) return 1;
    char* norm = bp_normalize_newlines(src);
    free(src);
    sb_t content; memset(&content, 0, sizeof content);
    char* p = norm;
    while (*p) {
        char* nl = strchr(p, '\n');
        size_t len = nl ? (size_t)(nl - p) : strlen(p);
        char* raw = bp_strndup(p, len);
        char* t = bp_trim_dup(raw);
        if (!(t[0] && strncmp(t, "<%@", 3) == 0 && t[strlen(t) - 1] == '%' && strlen(t) >= 4 && strcmp(t + strlen(t) - 2, "%>") == 0)) {
            if (content.n > 0) sb_ch(&content, '\n');
            sb_addn(&content, raw, len);
        }
        free(t); free(raw);
        if (!nl) break;
        p = nl + 1;
    }
    free(norm);
    int rc = bp_emit_content(content.p ? content.p : "", sb, page_path, included, sections);
    free(content.p);
    return rc;
}

static int bp_emit_template_html(const char* html, sb_t* sb, const char* page_path,
                                 strset_t* included, kvmap_t* sections)
{
    size_t len = strlen(html);
    size_t pos = 0;
    while (pos < len) {
        const char* atp = strchr(html + pos, '@');
        if (!atp) {
            char* seg = bp_strndup(html + pos, len - pos);
            bp_emit_html(seg, sb);
            free(seg);
            return 1;
        }
        size_t at = (size_t)(atp - html);
        if (at > pos) {
            char* seg = bp_strndup(html + pos, at - pos);
            bp_emit_html(seg, sb);
            free(seg);
        }
        const char* rest = html + at + 1;
        size_t consumed = 0;
        if (bp_starts_ci(rest, "section ")) {
            char* name = NULL; char* body = NULL;
            if (bp_parse_section(rest, &name, &body, &consumed)) {
                if (!name) name = bp_dup("unnamed");
                kv_set(sections, name, body ? body : "");
                pos = at + 1 + consumed;
                free(name); free(body);
                continue;
            }
            bp_emit_html(rest, sb);
            return 1;
        }
        if (bp_starts_ci(rest, "RenderSection")) {
            char* name = bp_match_quoted_call(rest, "RenderSection(", &consumed);
            if (name) {
                sb_add(sb, "PRINT PAGE[\"__sec_"); sb_add(sb, name); sb_line(sb, "\"];");
                pos = at + 1 + consumed;
                free(name);
                continue;
            }
        }
        if (bp_starts_ci(rest, "Html.Partial") || bp_starts_ci(rest, "Html.RenderPartial")) {
            char* file = bp_match_quoted_call(rest, "Html.RenderPartial(", &consumed);
            if (!file) file = bp_match_quoted_call(rest, "Html.Partial(", &consumed);
            if (file) {
                bp_emit_partial(file, page_path, sb, included, sections);
                pos = at + 1 + consumed;
                free(file);
                continue;
            }
        }
        if (bp_starts_ci(rest, "Html.Encode(") || bp_starts_ci(rest, "Html.Raw(")) {
            int is_raw = bp_starts_ci(rest, "Html.Raw(");
            const char* open = strchr(rest, '(');
            size_t open_idx = open ? (size_t)(open - rest) : 0;
            char* inner = NULL; size_t end_pos = 0;
            if (open && bp_read_balanced_expr(rest, open_idx, &inner, &end_pos)) {
                sb_add(sb, is_raw ? "PRINT " : "PRINT STRINGS.HTMLENCODE(");
                sb_add(sb, inner ? inner : "");
                sb_line(sb, is_raw ? ";" : ");");
                pos = at + 1 + end_pos;
                free(inner);
                continue;
            }
            free(inner);
        }
        if (bp_starts_ci(rest, "Model.")) {
            const char* f = rest + 6;
            if (*f == '_' || isalpha((unsigned char)*f)) {
                const char* q = f + 1;
                while (*q && (*q == '_' || isalnum((unsigned char)*q))) q++;
                char* field = bp_strndup(f, (size_t)(q - f));
                sb_add(sb, "PRINT STRINGS.HTMLENCODE(MODEL.");
                sb_add(sb, field);
                sb_line(sb, ");");
                free(field);
                pos = at + 1 + 6 + (size_t)(q - f);
                continue;
            }
        }
        bp_emit_html("@", sb);
        pos = at + 1;
    }
    return 1;
}

static int bp_process_special_blocks(const char* code, sb_t* sb)
{
    char* p = (char*)code;
    while (*p) {
        const char* nl = strchr(p, '\n');
        size_t len = nl ? (size_t)(nl - p) : strlen(p);
        char* raw = bp_strndup(p, len);
        size_t l = strlen(raw);
        while (l > 0 && raw[l - 1] == '\r') raw[--l] = '\0';
        const char* s = raw;
        while (*s && isspace((unsigned char)*s)) s++;
        if (*s) {
            if (bp_starts_ci(s, "RENDERCOMPONENT ")) {
                const char* rest = s + 16;
                while (*rest && isspace((unsigned char)*rest)) rest++;
                if (*rest == '"') {
                    const char* end = strchr(rest + 1, '"');
                    if (end) {
                        char* name = bp_strndup(rest + 1, (size_t)(end - rest - 1));
                        const char* after = end + 1;
                        while (*after && isspace((unsigned char)*after)) after++;
                        sb_add(sb, "REM BspRenderComponent \"");
                        sb_add(sb, name);
                        if (bp_starts_ci(after, "WITH ")) {
                            const char* we = after + 5;
                            while (*we && isspace((unsigned char)*we)) we++;
                            sb_add(sb, "\", ");
                            sb_add(sb, we);
                            sb_line(sb, "");
                        } else {
                            sb_line(sb, "\"");
                        }
                        free(name);
                        if (!nl) break; p = (char*)nl + 1; continue;
                    }
                }
            }
            if (bp_starts_ci(s, "RENDERBODY")) {
                sb_line(sb, "REM BspRenderBody");
                if (!nl) break; p = (char*)nl + 1; continue;
            }
            sb_line(sb, s);
        }
        if (!nl) break;
        p = (char*)nl + 1;
    }
    return 1;
}

static int bp_emit_content(const char* content, sb_t* sb, const char* page_path,
                           strset_t* included, kvmap_t* sections)
{
    size_t len = strlen(content);
    size_t pos = 0;
    int in_block = 0;
    size_t block_start = 0;
    while (pos < len) {
        if (!in_block) {
            const char* tag = strstr(content + pos, "<%");
            if (!tag) {
                char* seg = bp_strndup(content + pos, len - pos);
                bp_emit_template_html(seg, sb, page_path, included, sections);
                free(seg);
                break;
            }
            size_t tag_pos = (size_t)(tag - content);
            if (tag_pos > pos) {
                char* seg = bp_strndup(content + pos, tag_pos - pos);
                bp_emit_template_html(seg, sb, page_path, included, sections);
                free(seg);
            }
            pos = tag_pos + 2;
            if (pos < len && content[pos] == '=') {
                pos++;
                const char* end = strstr(content + pos, "%>");
                if (!end) break;
                char* raw = bp_strndup(content + pos, (size_t)(end - (content + pos)));
                char* expr = bp_trim_dup(raw);
                free(raw);
                int is_raw = bp_ends_ci(expr, "| raw");
                if (is_raw) {
                    size_t el = strlen(expr);
                    if (el >= 5) expr[el - 5] = '\0';
                    char* t = bp_trim_dup(expr);
                    free(expr);
                    expr = t;
                }
                if (is_raw) { sb_add(sb, "PRINT "); sb_add(sb, expr); sb_line(sb, ";"); }
                else {
                    sb_add(sb, "PRINT STRINGS.HTMLENCODE(");
                    sb_add(sb, expr);
                    sb_line(sb, ");");
                }
                free(expr);
                pos = (size_t)(end - content) + 2;
            } else {
                in_block = 1;
                block_start = pos;
            }
        } else {
            const char* end = strstr(content + pos, "%>");
            if (!end) {
                char* raw = bp_strndup(content + block_start, len - block_start);
                char* code = bp_trim_dup(raw);
                free(raw);
                if (*code) bp_process_special_blocks(code, sb);
                free(code);
                break;
            }
            char* raw = bp_strndup(content + block_start, (size_t)(end - (content + block_start)));
            char* code = bp_trim_dup(raw);
            free(raw);
            if (*code) bp_process_special_blocks(code, sb);
            free(code);
            pos = (size_t)(end - content) + 2;
            in_block = 0;
        }
    }
    return 1;
}

static void bp_parse_directive(const char* line, kvmap_t* directives)
{
    size_t len = strlen(line);
    if (len < 5) return;
    char* inner = bp_strndup(line + 3, len - 5); /* senza <%@ e %> */
    char* t = bp_trim_dup(inner);
    free(inner);
    char* sp = strchr(t, ' ');
    if (!sp) { free(t); return; }
    *sp = '\0';
    char* key = bp_trim_dup(t);
    for (char* p = key; *p; p++) *p = (char)toupper((unsigned char)*p);
    char* val = bp_trim_dup(sp + 1);
    size_t vl = strlen(val);
    while (vl > 0 && (val[vl - 1] == '"')) val[--vl] = '\0';
    while (vl > 0 && val[0] == '"') { memmove(val, val + 1, vl); vl--; }
    kv_append(directives, key, val);
    free(key); free(val); free(t);
}

static int bp_emit_sections(sb_t* sb, const kvmap_t* sections)
{
    for (int i = 0; i < sections->n; i++) {
        char* esc = bp_escaped_basic_string(sections->it[i].val);
        sb_add(sb, "PAGE[\"__sec_");
        sb_add(sb, sections->it[i].key);
        sb_add(sb, "\"] = ");
        sb_add(sb, esc);
        sb_line(sb, "");
        free(esc);
    }
    return 1;
}

static int bp_compile_core(const char* source, const char* page_path, sb_t* sb,
                           strset_t* included, int emit_preamble)
{
    char* norm = bp_normalize_newlines(source ? source : "");
    kvmap_t directives; memset(&directives, 0, sizeof directives);
    sb_t content; memset(&content, 0, sizeof content);
    char* p = norm;
    int first_line = 1;
    while (*p) {
        char* nl = strchr(p, '\n');
        size_t len = nl ? (size_t)(nl - p) : strlen(p);
        char* raw = bp_strndup(p, len);
        char* t = bp_trim_dup(raw);
        if (bp_starts_ci(t, "<%@") && bp_ends_ci(t, "%>")) {
            bp_parse_directive(t, &directives);
            free(t); free(raw);
        } else {
            if (!first_line) sb_ch(&content, '\n');
            sb_addn(&content, raw, len);
            first_line = 0;
            free(t); free(raw);
        }
        if (!nl) break;
        p = nl + 1;
    }
    free(norm);

    const char* content_s = content.p ? content.p : "";
    if (emit_preamble) {
        sb_line(sb, "' Generated BSP: ");
        /* la riga sopra va completata col path */
        if (sb->n >= 2) {
            sb->n -= 2; sb->p[sb->n] = '\0';
            sb_add(sb, "' Generated BSP: ");
            sb_add(sb, page_path ? page_path : "");
            sb_line(sb, "");
        }
        sb_line(sb, "IMPORT HTTP");
        sb_line(sb, "IMPORT STRINGS");
        const char* imports = kv_get(&directives, "IMPORT");
        if (imports) {
            char* icopy = bp_dup(imports);
            char* save = NULL;
            for (char* ns = strtok_r(icopy, ",", &save); ns; ns = strtok_r(NULL, ",", &save)) {
                char* nt = bp_trim_dup(ns);
                if (*nt && strcasecmp(nt, "HTTP") != 0) {
                    sb_add(sb, "IMPORT "); sb_add(sb, nt); sb_line(sb, "");
                }
                free(nt);
            }
            free(icopy);
        }
        sb_line(sb, "ON ERROR GOTO BspErrorHandler");
        sb_line(sb, "");
        sb_line(sb, "' === Variabili built-in BSP ===");
        sb_line(sb, "' REQ/RES/SESSION sono DICHIARATI (non solo pre-registrati) perché il backend IL");
        sb_line(sb, "' ha un emitter statico: campo/metodo su di essi (RES.StatusCode, RES.Send, REQ.Path)");
        sb_line(sb, "' si risolve solo con un tipo dichiarato (HttpRequestType/HttpResponseType/JsonType —");
        sb_line(sb, "' JsonFieldGet/JsonFieldSet/CollectionInvoke). Il backend P-Code li semina per NOME");
        sb_line(sb, "' in ogni caso (GlobalSlots): i DIM non interferiscono con il seeding. FORM/QUERY sono");
        sb_line(sb, "' keyword del linguaggio (TokenKind.Form/SqlQuery) e restano non dichiarate: vengono");
        sb_line(sb, "' usate solo via accesso a indice (FORM(\"x\"), QUERY(\"x\")), che il backend IL emette");
        sb_line(sb, "' come JsonIndexGet/JsonIndexSet anche su un globale non tipizzato.");
        sb_line(sb, "DIM REQ AS HTTPREQUEST");
        sb_line(sb, "DIM RES AS HTTPRESPONSE");
        sb_line(sb, "DIM SESSION AS JSON");
        sb_line(sb, "' PAGE DEVE essere inizializzata con NEW JSON: senza, il PCodeVM la lascia null e");
        sb_line(sb, "' ogni scrittura (PAGE[\"__sec_...\"] = \"...\", PAGE[\"Title\"] = \"\") fallisce in");
        sb_line(sb, "' silenzio → le sezioni del layout non vengono mai viste. REQ/RES/SESSION invece");
        sb_line(sb, "' sono seminate dall'host (BspDispatch/TryServeBspPage) nello slot globale, quindi");
        sb_line(sb, "' il DIM nudo basta per il type-checking statico del backend IL.");
        sb_line(sb, "DIM PAGE AS JSON = NEW JSON");
        sb_line(sb, "PAGE[\"Title\"] = \"\"");
        sb_line(sb, "");
    }

    const char* model = kv_get(&directives, "MODEL");
    if (model) {
        char* mt = bp_trim_dup(model);
        sb_add(sb, "' === Model ("); sb_add(sb, mt); sb_line(sb, ") ===");
        sb_add(sb, "DIM MODEL AS "); sb_line(sb, mt);
        sb_add(sb, "MODEL = NEW "); sb_line(sb, mt);
        sb_line(sb, "");
        free(mt);
    }

    const char* auth = kv_get(&directives, "AUTHORIZE");
    if (auth) {
        char* role = bp_trim_dup(auth);
        size_t rl = strlen(role);
        while (rl > 0 && role[0] == '"') { memmove(role, role + 1, rl--); }
        while (rl > 0 && role[rl - 1] == '"') role[--rl] = '\0';
        sb_line(sb, "' === Authorization guard ===");
        sb_line(sb, "IF SESSION(\"user\") = \"\" THEN");
        sb_line(sb, "  RES.StatusCode = 401");
        sb_line(sb, "  PRINT \"<h1>401 - Unauthorized</h1>\";");
        sb_line(sb, "  PRINT \"<p>Please login.</p>\";");
        sb_line(sb, "  END");
        sb_line(sb, "END IF");
        if (*role && strcasecmp(role, "TRUE") != 0) {
            sb_add(sb, "IF SESSION(\"role\") <> \""); sb_add(sb, role); sb_line(sb, "\" THEN");
            sb_line(sb, "  RES.StatusCode = 403");
            sb_line(sb, "  PRINT \"<h1>403 - Forbidden</h1>\";");
            sb_add(sb, "  PRINT \"<p>Role '"); sb_add(sb, role); sb_line(sb, "' required.</p>\";");
            sb_line(sb, "  END");
            sb_line(sb, "END IF");
        }
        sb_line(sb, "");
        free(role);
    }

    sb_line(sb, "' === Inizializzazione REQ/RES (iniettata dal server HTTP) ===");
    sb_line(sb, "' REQ, RES, SESSION, FORM, QUERY sono popolati dall'host prima dell'esecuzione");
    sb_line(sb, "");

    const char* layout = kv_get(&directives, "LAYOUT");
    if (!layout) layout = kv_get(&directives, "MASTER");
    const char* cache = kv_get(&directives, "CACHE");
    if (cache) { sb_add(sb, "REM BspSetCache "); sb_line(sb, cache); }

    if (layout) {
        kvmap_t sections; memset(&sections, 0, sizeof sections);
        sb_t body; memset(&body, 0, sizeof body);
        bp_emit_content(content_s, &body, page_path, included, &sections);
        bp_emit_sections(sb, &sections);
        char dir[4096];
        char* full_page = bp_full_path(page_path);
        bp_dirname(full_page, dir, sizeof dir);
        char* layout_path = bp_combine(dir, layout);
        free(full_page);
        if (bp_file_exists(layout_path)) {
            char* layout_src = bp_read_file(layout_path);
            sb_t layout_code; memset(&layout_code, 0, sizeof layout_code);
            if (layout_src) {
                bp_compile_core(layout_src, layout_path, &layout_code, included, 0);
                free(layout_src);
            }
            const char* body_s = body.p ? body.p : "";
            const char* marker = "REM BspRenderBody";
            const char* lc = layout_code.p ? layout_code.p : "";
            const char* hit = strstr(lc, marker);
            if (!hit) sb_add(sb, lc);
            else {
                while (hit) {
                    sb_addn(sb, lc, (size_t)(hit - lc));
                    sb_add(sb, body_s);
                    lc = hit + strlen(marker);
                    hit = strstr(lc, marker);
                }
                sb_add(sb, lc);
            }
            free(layout_code.p);
        } else {
            sb_add(sb, "' Layout not found: "); sb_line(sb, layout_path);
            sb_add(sb, body.p ? body.p : "");
        }
        free(layout_path);
        free(body.p);
        kv_free(&sections);
    } else {
        kvmap_t sections; memset(&sections, 0, sizeof sections);
        bp_emit_content(content_s, sb, page_path, included, &sections);
        bp_emit_sections(sb, &sections);
        kv_free(&sections);
    }

    if (emit_preamble) {
        sb_line(sb, "");
        sb_line(sb, "END");
        sb_line(sb, "' === Error handler BSP ===");
        sb_line(sb, "BspErrorHandler:");
        sb_line(sb, "  RES.StatusCode = 500");
        sb_line(sb, "  PRINT \"<h1>500 - Server Error</h1>\";");
        sb_line(sb, "  PRINT \"<pre>\"; ERROR$; \"</pre>\";");
        sb_line(sb, "  RESUME NEXT");
    }
    free(content.p);
    kv_free(&directives);
    return 1;
}

int gmb_bsp_compile_page(const char* src, const char* page_path, int emit_preamble, char** out_bas)
{
    if (!out_bas) return -1;
    *out_bas = NULL;
    sb_t sb; memset(&sb, 0, sizeof sb);
    strset_t included; memset(&included, 0, sizeof included);
    char* full = bp_full_path(page_path ? page_path : "");
    set_add_ci(&included, full);
    free(full);
    bp_compile_core(src ? src : "", page_path ? page_path : "", &sb, &included, emit_preamble ? 1 : 0);
    set_free(&included);
    *out_bas = sb_take(&sb);
    return *out_bas ? 0 : -1;
}
