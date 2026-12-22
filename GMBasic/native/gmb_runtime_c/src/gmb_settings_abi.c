/* ============================================================================
 * gmb_settings_abi.c — discovery percorsi settings per CommonLib.SettingsLoader.
 * ============================================================================ */
#include "gmb_settings_abi.h"
#include "gmb_runtime.h"
#include "gmb_fs_abi.h"
#include "gmb_color_palette.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern char* gmb_jsonc_strip_comments_alloc(const char* src);

static int sa_file(const char* p)
{
    return p && *p && gmb_fsabi_file_exists(p);
}

static int sa_all_space(const char* s)
{
    if (!s) return 1;
    for (const char* p = s; *p; p++)
        if (*p != ' ' && *p != '\t' && *p != '\r' && *p != '\n' && *p != '\v' && *p != '\f') return 0;
    return 1;
}

static void sa_join(const char* a, const char* b, char* out, size_t cap)
{
    if (!out || !cap) return;
    if (!a || !*a) { snprintf(out, cap, "%s", b ? b : ""); return; }
    if (b && b[0] == '/') { snprintf(out, cap, "%s", b); return; }
    size_t al = strlen(a);
    while (al > 1 && (a[al - 1] == '/' || a[al - 1] == '\\')) al--;
    if (b && *b) snprintf(out, cap, "%.*s/%s", (int)al, a, b);
    else snprintf(out, cap, "%.*s", (int)al, a);
}

static void sa_dirname(const char* in, char* out, size_t cap)
{
    if (!out || !cap) return;
    if (!in || !*in) { out[0] = '\0'; return; }
    char tmp[4096];
    snprintf(tmp, sizeof(tmp), "%s", in);
    size_t n = strlen(tmp);
    while (n > 1 && (tmp[n - 1] == '/' || tmp[n - 1] == '\\')) tmp[--n] = '\0';
    char* slash = strrchr(tmp, '/');
#if defined(_WIN32) || defined(_WIN64)
    char* bs = strrchr(tmp, '\\');
    if (bs && (!slash || bs > slash)) slash = bs;
#endif
    if (!slash) { out[0] = '\0'; return; }
    if (slash == tmp) { snprintf(out, cap, "/"); return; }
    *slash = '\0';
    snprintf(out, cap, "%s", tmp);
}

static void sa_trim_trailing(char* s)
{
    size_t n = strlen(s);
    while (n > 1 && (s[n - 1] == '/' || s[n - 1] == '\\')) s[--n] = '\0';
}

void gmb_settingsabi_project_dir(const char* input, char* out, size_t cap)
{
    if (!out || !cap) return;
    out[0] = '\0';
    if (!input || !*input) return;
    if (sa_file(input))
    {
        char full[4096];
        gmb_fsabi_normalize(input, full, sizeof(full));
        sa_dirname(full, out, cap);
        if (!out[0]) snprintf(out, cap, "%s", input);
        return;
    }
    snprintf(out, cap, "%s", input);
}

void gmb_settingsabi_find_app(const char* project_root, char* out, size_t cap)
{
    if (!out || !cap) return;
    out[0] = '\0';
    if (!project_root || !*project_root) return;
    char start[4096];
    gmb_fsabi_normalize(project_root, start, sizeof(start));
    if (!start[0]) snprintf(start, sizeof(start), "%s", project_root);
    sa_trim_trailing(start);
    char cur[4096];
    snprintf(cur, sizeof(cur), "%s", start);
    while (cur[0])
    {
        char cand[4096];
        sa_join(cur, "app.settings.json", cand, sizeof(cand));
        if (sa_file(cand)) { snprintf(out, cap, "%s", cand); return; }
        char parent[4096];
        sa_dirname(cur, parent, sizeof(parent));
        if (!parent[0] || !strcmp(parent, cur)) break;
        snprintf(cur, sizeof(cur), "%s", parent);
    }
    sa_join(project_root, "app.settings.json", out, cap);
}

int gmb_settingsabi_locate_system(const char* project_root, const char* explicit_path,
                                  const char* app_base, char* out, size_t cap)
{
    if (!out || !cap) return 0;
    out[0] = '\0';
    if (!sa_all_space(explicit_path) && sa_file(explicit_path))
    {
        snprintf(out, cap, "%s", explicit_path);
        return 1;
    }
    char cand[4096];
    sa_join(project_root ? project_root : "", "system.settings.json", cand, sizeof(cand));
    if (sa_file(cand)) { snprintf(out, cap, "%s", cand); return 1; }
    if (app_base && *app_base)
    {
        char base[4096];
        snprintf(base, sizeof(base), "%s", app_base);
        sa_trim_trailing(base);
        sa_join(base, "system.settings.json", cand, sizeof(cand));
        if (sa_file(cand)) { snprintf(out, cap, "%s", cand); return 1; }
        sa_join(base, "Assets/Config/system.settings.json", cand, sizeof(cand));
        if (sa_file(cand)) { snprintf(out, cap, "%s", cand); return 1; }
    }
    return 0;
}

/* ── BuildRuntimeSettings (ProgramBundle) ─────────────────────────────────────────────────── */
static char* sac_slurp(const char* path)
{
    if (!path || !*path) return NULL;
    FILE* f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long n = ftell(f);
    if (n < 0) { fclose(f); return NULL; }
    rewind(f);
    char* b = (char*)malloc((size_t)n + 1);
    if (!b) { fclose(f); return NULL; }
    size_t rd = fread(b, 1, (size_t)n, f);
    fclose(f);
    b[rd] = '\0';
    return b;
}

static char* sac_clean_jsonc(const char* path)
{
    char* raw = sac_slurp(path);
    if (!raw) return NULL;
    const char* p = raw;
    if ((unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF)
        p += 3;
    char* out = gmb_jsonc_strip_comments_alloc(p);
    free(raw);
    if (!out) return NULL;
    /* AllowTrailingCommas: rimuove le virgole prima di } o ] fuori dalle stringhe. */
    size_t w = 0;
    int in_str = 0;
    for (size_t i = 0; out[i]; i++)
    {
        char c = out[i];
        if (in_str)
        {
            out[w++] = c;
            if (c == '\\' && out[i + 1]) { out[w++] = out[i + 1]; i++; }
            else if (c == '"') in_str = 0;
            continue;
        }
        if (c == '"') { in_str = 1; out[w++] = c; continue; }
        if (c == ',')
        {
            size_t j = i + 1;
            while (out[j] == ' ' || out[j] == '\t' || out[j] == '\n' || out[j] == '\r') j++;
            if (out[j] == '}' || out[j] == ']') continue;
        }
        out[w++] = c;
    }
    out[w] = '\0';
    return out;
}

static int sac_is_object(gmb_val_t v)
{
    if (v.kind != GMB_TYPE_OBJECT || !v.v_ptr) return 0;
    gmb_obj_t* o = (gmb_obj_t*)v.v_ptr;
    return o->type_name && strcmp(o->type_name, "gmb_dict") == 0;
}

static gmb_val_t sac_parse_object(const char* path)
{
    char* clean = sac_clean_jsonc(path);
    if (!clean) return gmb_val_nil();
    gmb_val_t v = gmb_json_parse(clean);
    free(clean);
    if (!sac_is_object(v)) return gmb_val_nil();
    return v;
}

static gmb_val_t* sac_dict_find(gmb_dict_t* d, const char* key)
{
    if (!d || !key) return NULL;
    for (size_t i = 0; i < d->count; i++)
        if (d->items[i].key && strcmp(d->items[i].key, key) == 0)
            return &d->items[i].value;
    return NULL;
}

void gmb_settingsabi_free(void* p) { free(p); }

char* gmb_settingsabi_build_runtime_settings(const char* system_path, const char* app_path)
{
    gmb_val_t sys = sac_parse_object(system_path);
    gmb_val_t app = sac_parse_object(app_path);
    int has_sys = sac_is_object(sys);
    int has_app = sac_is_object(app);
    if (!has_sys && !has_app) return NULL;

    gmb_dict_t sd = has_sys ? gmb_val_as_dict(sys) : (gmb_dict_t){0};
    gmb_dict_t ad = has_app ? gmb_val_as_dict(app) : (gmb_dict_t){0};
    static const char* sections[] = { "paths", "consoleConfiguration", "engine" };
    gmb_dict_t result = gmb_dict_new();

    for (size_t si = 0; si < sizeof(sections) / sizeof(sections[0]); si++)
    {
        const char* sec = sections[si];
        gmb_val_t* sp = sac_dict_find(&sd, sec);
        gmb_val_t* ap = sac_dict_find(&ad, sec);
        gmb_val_t sv = sp ? *sp : gmb_val_nil();
        gmb_val_t av = ap ? *ap : gmb_val_nil();
        int s_present = sp && sv.kind != GMB_TYPE_NIL;
        int a_present = ap && av.kind != GMB_TYPE_NIL;
        if (!s_present && !a_present) continue;
        if (s_present && a_present && sac_is_object(sv) && sac_is_object(av))
        {
            gmb_dict_t so = gmb_val_as_dict(sv);
            gmb_dict_t ao = gmb_val_as_dict(av);
            gmb_dict_t merged = gmb_dict_new();
            for (size_t i = 0; i < so.count; i++)
            {
                const char* k = so.items[i].key ? so.items[i].key : "";
                gmb_val_t* ov = sac_dict_find(&ao, k);
                gmb_dict_set(&merged, k, ov ? *ov : so.items[i].value);
            }
            for (size_t i = 0; i < ao.count; i++)
            {
                const char* k = ao.items[i].key ? ao.items[i].key : "";
                if (!sac_dict_find(&so, k))
                    gmb_dict_set(&merged, k, ao.items[i].value);
            }
            gmb_val_t boxed = gmb_make_val_dict_take(&merged);
            gmb_dict_set(&result, sec, boxed);
        }
        else if (a_present)
        {
            gmb_dict_set(&result, sec, av);
        }
        else
        {
            gmb_dict_set(&result, sec, sv);
        }
    }

    gmb_string_t js = gmb_dict_to_json(&result);
    char* out = strdup(js.data ? js.data : "{}");
    gmb_string_free(&js);
    gmb_dict_free(&result);
    if (has_sys) gmb_val_free_temp_dict(sys);
    if (has_app) gmb_val_free_temp_dict(app);
    return out;
}

/* ── Risoluzione palette (SettingsLoader.Merge) ─────────────────────────────────────────── */
static int sap_all_space(const char* s)
{
    if (!s) return 1;
    for (const char* p = s; *p; p++)
        if (*p != ' ' && *p != '\t' && *p != '\r' && *p != '\n' && *p != '\v' && *p != '\f') return 0;
    return 1;
}

static int sap_copy(const unsigned char* rgb, int count, unsigned char** out_rgb, int* out_count)
{
    if (out_rgb) *out_rgb = NULL;
    if (out_count) *out_count = 0;
    if (count < 0) return -1;
    if (count > 0)
    {
        if (!rgb) return -1;
        unsigned char* buf = (unsigned char*)malloc((size_t)count * 3);
        if (!buf) return -1;
        memcpy(buf, rgb, (size_t)count * 3);
        if (out_rgb) *out_rgb = buf; else free(buf);
    }
    if (out_count) *out_count = count;
    return 0;
}

static int sap_fetch(const char* name, unsigned char** out_rgb, int* out_count)
{
    if (out_rgb) *out_rgb = NULL;
    if (out_count) *out_count = 0;
    int n = gmb_color_palette_count(name);
    if (n < 0) return 0;  /* mancante */
    if (n == 0) { if (out_count) *out_count = 0; return 1; }
    unsigned char* buf = (unsigned char*)malloc((size_t)n * 3);
    if (!buf) return -1;
    int got = gmb_color_palette_get(name, buf, n);
    if (got < 0) { free(buf); return -1; }
    if (out_rgb) *out_rgb = buf; else free(buf);
    if (out_count) *out_count = got;
    return 1;
}

int gmb_settingsabi_resolve_palette(const char* name, int has_inline,
                                    const unsigned char* inline_rgb, int inline_count,
                                    unsigned char** out_rgb, int* out_count)
{
    if (out_rgb) *out_rgb = NULL;
    if (out_count) *out_count = 0;
    if (has_inline && inline_count < 0) return -1;
    if (has_inline && inline_count > 0 && !inline_rgb) return -1;
    int has_name = name && name[0] != '\0';

    if (has_name && has_inline)
    {
        if (sap_all_space(name) ||
            gmb_color_palette_register(name, inline_rgb, inline_count) == 0)
        {
            if (sap_fetch("VGA16", out_rgb, out_count) != 1) return -1;
            return 2;
        }
        if (sap_copy(inline_rgb, inline_count, out_rgb, out_count) != 0) return -1;
        return 0;
    }
    if (has_name)
    {
        int got = sap_fetch(name, out_rgb, out_count);
        if (got < 0) return -1;
        if (got == 1) return 1;
        if (sap_fetch("Console", out_rgb, out_count) != 1) return -1;
        return 3;
    }
    if (has_inline)
    {
        if (sap_copy(inline_rgb, inline_count, out_rgb, out_count) != 0) return -1;
        return 4;
    }
    if (sap_fetch("Console", out_rgb, out_count) != 1) return -1;
    return 5;
}

static int sac_is_list(gmb_val_t v)
{
    if (v.kind != GMB_TYPE_OBJECT || !v.v_ptr) return 0;
    gmb_obj_t* o = (gmb_obj_t*)v.v_ptr;
    return o->type_name && strcmp(o->type_name, "gmb_list") == 0;
}

void gmb_settingsabi_free_strings(char** items, int count)
{
    if (!items) return;
    if (count > 0) for (int i = 0; i < count; i++) free(items[i]);
    free(items);
}

int gmb_settingsabi_read_string_array(const char* path, const char* key,
                                      char*** out_items, int* out_count)
{
    if (out_items) *out_items = NULL;
    if (out_count) *out_count = 0;
    if (!path || !key || !out_items || !out_count) return 0;
    gmb_val_t root = sac_parse_object(path);
    if (!sac_is_object(root)) return 0;
    gmb_dict_t rd = gmb_val_as_dict(root);
    gmb_val_t* vp = sac_dict_find(&rd, key);
    int ok = 0;
    if (vp && sac_is_list(*vp))
    {
        gmb_list_t lst = gmb_val_as_list(*vp);
        int n = (int)lst.count;
        char** items = n > 0 ? (char**)calloc((size_t)n, sizeof(char*)) : NULL;
        int m = 0;
        if (n == 0 || items)
        {
            ok = 1;
            for (size_t i = 0; i < lst.count; i++)
            {
                gmb_val_t it = lst.items[i];
                if (it.kind != GMB_TYPE_STRING || !it.v_string.data) continue;
                char* s = strdup(it.v_string.data);
                if (!s) { ok = 0; break; }
                items[m++] = s;
            }
            if (!ok) { gmb_settingsabi_free_strings(items, m); items = NULL; m = 0; }
            else { *out_items = items; *out_count = m; }
        }
    }
    gmb_val_free_temp_dict(root);
    return ok;
}

/* Voci non blank di una lista di stringhe dell'app (chiave `key`): ordine preservato. */
int gmb_settingsabi_bundle_declared_names(const char* app_path, const char* key,
                                          char*** out_items, int* out_count)
{
    if (out_items) *out_items = NULL;
    if (out_count) *out_count = 0;
    if (!out_items || !out_count || !key) return 0;
    char** raw = NULL;
    int nr = 0;
    if (app_path && *app_path)
        gmb_settingsabi_read_string_array(app_path, key, &raw, &nr);
    int n = 0;
    for (int i = 0; i < nr; i++)
        if (!sap_all_space(raw[i] ? raw[i] : "")) n++;
    char** res = n > 0 ? (char**)calloc((size_t)n, sizeof(char*)) : NULL;
    if (n > 0 && !res) { gmb_settingsabi_free_strings(raw, nr); return 0; }
    int k = 0;
    for (int i = 0; i < nr; i++)
    {
        const char* name = raw[i] ? raw[i] : "";
        if (sap_all_space(name)) continue;
        res[k] = strdup(name);
        if (!res[k]) { gmb_settingsabi_free_strings(raw, nr); gmb_settingsabi_free_strings(res, k); return 0; }
        k++;
    }
    gmb_settingsabi_free_strings(raw, nr);
    *out_items = res;
    *out_count = k;
    return 1;
}

/* Elenco config del bundle (ProgramBundle): SEMPRE "providers.json" in testa, poi la chiave
 * "config" dell'app (voci non blank, deduplicate, ordine preservato). Output heap con
 * free_strings; ritorna 1 se prodotto. */
int gmb_settingsabi_bundle_config_names(const char* app_path, char*** out_items, int* out_count)
{
    if (out_items) *out_items = NULL;
    if (out_count) *out_count = 0;
    if (!out_items || !out_count) return 0;
    char** declared = NULL;
    int nd = 0;
    gmb_settingsabi_bundle_declared_names(app_path, "config", &declared, &nd);
    char** res = (char**)calloc((size_t)nd + 1, sizeof(char*));
    if (!res) { gmb_settingsabi_free_strings(declared, nd); return 0; }
    int n = 0;
    res[n] = strdup("providers.json");
    if (!res[n]) { gmb_settingsabi_free_strings(declared, nd); free(res); return 0; }
    n = 1;
    for (int i = 0; i < nd; i++)
    {
        const char* name = declared[i] ? declared[i] : "";
        int dup = 0;
        for (int j = 0; j < n; j++)
            if (strcmp(res[j], name) == 0) { dup = 1; break; }
        if (dup) continue;
        char* copy = strdup(name);
        if (!copy)
        {
            gmb_settingsabi_free_strings(declared, nd);
            gmb_settingsabi_free_strings(res, n);
            return 0;
        }
        res[n++] = copy;
    }
    gmb_settingsabi_free_strings(declared, nd);
    *out_items = res;
    *out_count = n;
    return 1;
}

/* ── CompilerSettings.Apply (merge override per chiave dei settings compiler) ───────────── */
static char* sac_trim_dup(const char* s)
{
    if (!s) s = "";
    while (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r' || *s == '\v' || *s == '\f') s++;
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\n' ||
                     s[n - 1] == '\r' || s[n - 1] == '\v' || s[n - 1] == '\f')) n--;
    char* out = (char*)malloc(n + 1);
    if (!out) return NULL;
    memcpy(out, s, n);
    out[n] = '\0';
    return out;
}

int gmb_settingsabi_compiler_apply(const char* base_cc,
                                   const char* base_cflags, const char* base_ldflags,
                                   const char* base_defines, const char* base_search,
                                   int has_override,
                                   const char* over_cc, const char* over_cflags,
                                   const char* over_ldflags, const char* over_defines,
                                   const char* over_search,
                                   char** out_cc, char** out_cflags, char** out_ldflags,
                                   char** out_defines, char** out_search)
{
    if (out_cc) *out_cc = NULL;
    if (out_cflags) *out_cflags = NULL;
    if (out_ldflags) *out_ldflags = NULL;
    if (out_defines) *out_defines = NULL;
    if (out_search) *out_search = NULL;
    if (!out_cc || !out_cflags || !out_ldflags || !out_defines || !out_search) return -1;

    char* cc = NULL;
    if (has_override && over_cc && !sap_all_space(over_cc))
        cc = sac_trim_dup(over_cc);
    else
        cc = strdup(base_cc ? base_cc : "");
    char* cflags = strdup((has_override && over_cflags) ? over_cflags : (base_cflags ? base_cflags : ""));
    char* ldflags = strdup((has_override && over_ldflags) ? over_ldflags : (base_ldflags ? base_ldflags : ""));
    char* defines = strdup((has_override && over_defines) ? over_defines : (base_defines ? base_defines : ""));
    char* search = strdup((has_override && over_search) ? over_search : (base_search ? base_search : ""));
    if (!cc || !cflags || !ldflags || !defines || !search)
    {
        free(cc); free(cflags); free(ldflags); free(defines); free(search);
        return -1;
    }
    *out_cc = cc;
    *out_cflags = cflags;
    *out_ldflags = ldflags;
    *out_defines = defines;
    *out_search = search;
    return 0;
}

/* Deduplica una lista di stringhe conservando l'ordine di prima occorrenza
 * (parita' Enumerable.Distinct col comparatore ordinal di string). */
int gmb_settingsabi_distinct_list(const char* const* items, int count,
                                  char*** out_items, int* out_count)
{
    if (out_items) *out_items = NULL;
    if (out_count) *out_count = 0;
    if (!out_items || !out_count) return 0;
    if (!items || count <= 0) return 1;
    char** res = (char**)calloc((size_t)count, sizeof(char*));
    if (!res) return 0;
    int n = 0;
    for (int i = 0; i < count; i++)
    {
        const char* s = items[i] ? items[i] : "";
        int dup = 0;
        for (int j = 0; j < n; j++)
            if (strcmp(res[j], s) == 0) { dup = 1; break; }
        if (dup) continue;
        char* copy = strdup(s);
        if (!copy) { gmb_settingsabi_free_strings(res, n); return 0; }
        res[n++] = copy;
    }
    *out_items = res;
    *out_count = n;
    return 1;
}
