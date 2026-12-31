/* ============================================================================
 * gmb_settings_abi.c — discovery percorsi settings per CommonLib.SettingsLoader.
 * ============================================================================ */
#include "gmb_settings_abi.h"
#include "gmb_runtime.h"
#include "gmb_fs_abi.h"
#include "gmb_color_palette.h"
#include "gmb_brains.h"
#include "gmb_fixtures.h"
#include "gmb_json_pretty.h"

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

typedef struct sab_lines { char* buf; size_t len, cap; int ok; } sab_lines_t;

static void sab_lines_add(sab_lines_t* l, const char* s)
{
    if (!l || !l->ok) return;
    if (!s) s = "";
    size_t n = strlen(s);
    if (l->len + n + 2 > l->cap)
    {
        size_t nc = l->cap ? l->cap : 256;
        while (nc < l->len + n + 2) nc *= 2;
        char* nb = (char*)realloc(l->buf, nc);
        if (!nb) { l->ok = 0; return; }
        l->buf = nb; l->cap = nc;
    }
    memcpy(l->buf + l->len, s, n);
    l->len += n;
    l->buf[l->len++] = '\n';
    l->buf[l->len] = '\0';
}

static void sab_lines_add_raw(sab_lines_t* l, const char* lines)
{
    if (!l || !l->ok || !lines || !*lines) return;
    size_t n = strlen(lines);
    if (l->len + n + 2 > l->cap)
    {
        size_t nc = l->cap ? l->cap : 256;
        while (nc < l->len + n + 2) nc *= 2;
        char* nb = (char*)realloc(l->buf, nc);
        if (!nb) { l->ok = 0; return; }
        l->buf = nb; l->cap = nc;
    }
    memcpy(l->buf + l->len, lines, n);
    l->len += n;
    if (l->buf[l->len - 1] != '\n') l->buf[l->len++] = '\n';
    l->buf[l->len] = '\0';
}

static char* sab_lines_take(sab_lines_t* l)
{
    if (!l) return NULL;
    if (!l->ok) { free(l->buf); l->buf = NULL; l->len = l->cap = 0; return NULL; }
    if (!l->buf) return strdup("");
    char* out = l->buf;
    l->buf = NULL; l->len = l->cap = 0;
    return out;
}

int gmb_settingsabi_bundle_copy_config(const char* app_path, const char* shared_config_dir,
                                       const char* output_dir, char** out_written,
                                       char** out_missing)
{
    if (out_written) *out_written = NULL;
    if (out_missing) *out_missing = NULL;
    if (!out_written || !out_missing || !output_dir) return -1;
    sab_lines_t written = {0}, missing = {0};
    written.ok = missing.ok = 1;
    char** names = NULL;
    int n = 0;
    if (!gmb_settingsabi_bundle_config_names(app_path, &names, &n))
    {
        free(written.buf); free(missing.buf);
        return -1;
    }
    char app_dir[4096] = "", app_cfg[4096] = "";
    if (app_path && *app_path && gmb_fsabi_path_dirname(app_path, app_dir, sizeof(app_dir)))
        sa_join(app_dir, "config", app_cfg, sizeof(app_cfg));
    for (int i = 0; i < n; i++)
    {
        const char* name = names[i] ? names[i] : "";
        if (!*name) continue;
        char own[4096] = "", seed[4096] = "", dst[4096] = "";
        const char* src = NULL;
        if (app_cfg[0])
        {
            sa_join(app_cfg, name, own, sizeof(own));
            if (sa_file(own)) src = own;
        }
        if (!src && shared_config_dir && *shared_config_dir)
        {
            sa_join(shared_config_dir, name, seed, sizeof(seed));
            if (sa_file(seed)) src = seed;
        }
        if (!src)
        {
            if (strcmp(name, "providers.json") != 0) sab_lines_add(&missing, name);
            continue;
        }
        sa_join(output_dir, "config", dst, sizeof(dst));
        size_t dl = strlen(dst);
        snprintf(dst + dl, sizeof(dst) - dl, "/%s", name);
        if (gmb_fsabi_copy_if_newer(src, dst) == 1) sab_lines_add(&written, dst);
    }
    gmb_settingsabi_free_strings(names, n);
    char* w = sab_lines_take(&written);
    char* m = sab_lines_take(&missing);
    if (!w || !m) { free(w); free(m); return -1; }
    *out_written = w;
    *out_missing = m;
    return 0;
}

int gmb_settingsabi_bundle_copy_declared(const char* app_path, const char* key,
                                         const char* src_root, const char* output_dir,
                                         const char* kind, char** out_written,
                                         char** out_missing)
{
    if (out_written) *out_written = NULL;
    if (out_missing) *out_missing = NULL;
    if (!out_written || !out_missing || !key || !output_dir || !kind) return -1;
    sab_lines_t written = {0}, missing = {0};
    written.ok = missing.ok = 1;
    char** names = NULL;
    int n = 0;
    if (!gmb_settingsabi_bundle_declared_names(app_path, key, &names, &n)) n = 0;
    for (int i = 0; i < n; i++)
    {
        const char* name = names[i] ? names[i] : "";
        if (!*name) continue;
        char src[4096] = "", dst_root[4096] = "";
        sa_join(src_root ? src_root : "", name, src, sizeof(src));
        if (!gmb_fsabi_dir_exists(src))
        {
            sab_lines_add(&missing, name);
            continue;
        }
        sa_join(output_dir, kind, dst_root, sizeof(dst_root));
        size_t dl = strlen(dst_root);
        snprintf(dst_root + dl, sizeof(dst_root) - dl, "/%s", name);
        char* lines = gmb_fsabi_copy_tree_newer(src, dst_root);
        if (lines)
        {
            sab_lines_add_raw(&written, lines);
            gmb_fsabi_free(lines);
        }
    }
    gmb_settingsabi_free_strings(names, n);
    char* w = sab_lines_take(&written);
    char* m = sab_lines_take(&missing);
    if (!w || !m) { free(w); free(m); return -1; }
    *out_written = w;
    *out_missing = m;
    return 0;
}

int gmb_settingsabi_bundle_copy_resources(const char* shared_resources_dir,
                                          const char* output_dir, char** out_written)
{
    if (out_written) *out_written = NULL;
    if (!out_written || !output_dir) return -1;
    *out_written = strdup("");
    if (!*out_written) return -1;
    if (!shared_resources_dir || !gmb_fsabi_dir_exists(shared_resources_dir)) return 0;
    char dst[4096];
    sa_join(output_dir, "Resources", dst, sizeof(dst));
    char* lines = gmb_fsabi_copy_top_files_newer(shared_resources_dir, dst);
    if (!lines) return 0;
    char* copy = strdup(lines);
    gmb_fsabi_free(lines);
    if (!copy) return -1;
    free(*out_written);
    *out_written = copy;
    return 0;
}

int gmb_settingsabi_bundle_prepare_brains(const char* app_path, const char* shared_config_dir,
                                          const char* output_dir, const char* exe_path,
                                          char** out_written, char** out_index)
{
    if (out_written) *out_written = NULL;
    if (out_index) *out_index = NULL;
    if (!out_written || !out_index || !output_dir) return -1;
    sab_lines_t written = {0};
    written.ok = 1;
    char manifest_dst[4096] = "", settings_dst[4096] = "";
    sa_join(output_dir, "settings", settings_dst, sizeof(settings_dst));
    sa_join(settings_dst, "brains-manifest.json", manifest_dst, sizeof(manifest_dst));
    const char* manifest_for_index = NULL;
    if (shared_config_dir && *shared_config_dir)
    {
        char manifest_src[4096];
        sa_join(shared_config_dir, "brains-manifest.json", manifest_src, sizeof(manifest_src));
        if (sa_file(manifest_src))
        {
            manifest_for_index = manifest_dst;
            if (gmb_fsabi_copy_if_newer(manifest_src, manifest_dst) == 1)
                sab_lines_add(&written, manifest_dst);
        }
    }
    char index_path[4096] = "";
    if (app_path && *app_path && sa_file(app_path))
    {
        sa_join(output_dir, "brains.txt", index_path, sizeof(index_path));
        if (gmb_brains_emit_index(app_path, manifest_for_index, index_path) > 0)
        {
            sab_lines_add(&written, index_path);
            if (exe_path && *exe_path)
            {
                char beside[4096];
                snprintf(beside, sizeof(beside), "%s.brains.txt", exe_path);
                if (sa_file(index_path) && gmb_fsabi_copy_file(index_path, beside, 1) == 0)
                    sab_lines_add(&written, beside);
            }
        }
    }
    char* w = sab_lines_take(&written);
    if (!w) return -1;
    char* idx = strdup(index_path);
    if (!idx) { free(w); return -1; }
    *out_written = w;
    *out_index = idx;
    return 0;
}

int gmb_settingsabi_bundle_ensure_fixtures(const char* app_path)
{
    if (!app_path || !*app_path || !sa_file(app_path)) return 0;
    gmb_fetch_opts op;
    gmb_fetch_opts_default(&op);
    op.quiet = 1;
    return gmb_fixtures_ensure_declared(app_path, NULL, &op, NULL, 0);
}

int gmb_settingsabi_bundle_app_path(const char* bas_file, char* out, size_t cap)
{
    if (!out || !cap) return 0;
    out[0] = '\0';
    if (!bas_file || !*bas_file) return 0;
    char norm[4096], dir[4096];
    if (!gmb_fsabi_normalize(bas_file, norm, sizeof(norm)) || !norm[0]) return 0;
    if (!gmb_fsabi_path_dirname(norm, dir, sizeof(dir)) || !dir[0]) return 0;
    sa_join(dir, "app.settings.json", out, cap);
    return out[0] ? 1 : 0;
}

static char* sab_log_fmt(const char* fmt, const char* a, const char* b, const char* c)
{
    const char* pa = a ? a : "";
    const char* pb = b ? b : "";
    const char* pc = c ? c : "";
    size_t n = strlen(fmt) + strlen(pa) + strlen(pb) + strlen(pc) + 1;
    char* out = (char*)malloc(n);
    if (out) snprintf(out, n, fmt, pa, pb, pc);
    return out;
}

char* gmb_settingsabi_bundle_log_text(int kind, int count, const char* a, const char* b, const char* c)
{
    char num[32];
    switch (kind)
    {
        case 1: return sab_log_fmt("[bundle] non scritto %s", a, b, c);
        case 2: return sab_log_fmt("[bundle] %s", a, b, c);
        case 3: return sab_log_fmt("[bundle] settings non generati: %s", a, b, c);
        case 4: return sab_log_fmt("[bundle] cervelli non indicizzati: %s", a, b, c);
        case 5: return sab_log_fmt("[bundle] indice cervelli -> %s", a, b, c);
        case 6: snprintf(num, sizeof num, "%d", count);
                return sab_log_fmt("[bundle] fixture scaricate: %s", num, b, c);
        case 7: return sab_log_fmt("[bundle] fixture non scaricate: %s", a, b, c);
        case 8: snprintf(num, sizeof num, "%d", count);
                return sab_log_fmt("[bundle] skills/plugins dichiarati: %s file", num, b, c);
        case 9: return sab_log_fmt("[bundle] skills/plugins non copiati: %s", a, b, c);
        case 10: return sab_log_fmt("[bundle] config non copiata: %s", a, b, c);
        case 11: return sab_log_fmt("[bundle] config '%s' non trovato (né in app/config né in shared/settings)", a, b, c);
        case 12: return sab_log_fmt("[bundle] %s '%s' non trovato in %s: non copiato", a, b, c);
        default: return strdup("");
    }
}

int gmb_settingsabi_bundle_is_manifest(const char* path)
{
    if (!path) return 0;
    static const char suffix[] = "brains-manifest.json";
    size_t n = strlen(path), s = sizeof(suffix) - 1;
    return (n >= s && memcmp(path + n - s, suffix, s) == 0) ? 1 : 0;
}

static int sab_append_log(char** out, size_t* len, size_t* cap, char* line)
{
    if (!line) return 0;
    size_t l = strlen(line);
    if (l == 0) { free(line); return 1; }
    size_t need = *len + (*len ? 1 : 0) + l + 1;
    if (need > *cap)
    {
        size_t nc = *cap ? *cap * 2 : 128;
        while (nc < need) nc *= 2;
        char* no = (char*)realloc(*out, nc);
        if (!no) { free(line); return 0; }
        *out = no; *cap = nc;
    }
    if (*len) (*out)[(*len)++] = '\n';
    memcpy(*out + *len, line, l);
    *len += l;
    (*out)[*len] = '\0';
    free(line);
    return 1;
}

static char* sab_log_from_lines(int mode, const char* kind, const char* src_root, const char* lines)
{
    char* out = (char*)malloc(1);
    if (!out) return NULL;
    out[0] = '\0';
    size_t len = 0, cap = 1;
    if (!lines) return out;
    const char* p = lines;
    while (*p)
    {
        const char* e = strchr(p, '\n');
        size_t n = e ? (size_t)(e - p) : strlen(p);
        if (n > 0)
        {
            char* line = (char*)malloc(n + 1);
            if (!line) { free(out); return NULL; }
            memcpy(line, p, n);
            line[n] = '\0';
            char* msg = NULL;
            if (mode == 1 || mode == 2)
            {
                if (mode == 1 || gmb_settingsabi_bundle_is_manifest(line))
                {
                    char fn[1024];
                    const char* use = line;
                    if (gmb_fsabi_path_filename(line, fn, sizeof fn) == 1) use = fn;
                    msg = gmb_settingsabi_bundle_log_text(2, 0, use, NULL, NULL);
                }
            }
            else if (mode == 3)
                msg = gmb_settingsabi_bundle_log_text(11, 0, line, NULL, NULL);
            else if (mode == 4)
                msg = gmb_settingsabi_bundle_log_text(12, 0, kind, line, src_root);
            free(line);
            if (msg && !sab_append_log(&out, &len, &cap, msg))
            {
                free(out);
                return NULL;
            }
        }
        if (!e) break;
        p = e + 1;
    }
    return out;
}

char* gmb_settingsabi_bundle_path_logs(const char* lines)
{
    return sab_log_from_lines(1, NULL, NULL, lines);
}

char* gmb_settingsabi_bundle_manifest_logs(const char* lines)
{
    return sab_log_from_lines(2, NULL, NULL, lines);
}

char* gmb_settingsabi_bundle_missing_config_logs(const char* names)
{
    return sab_log_from_lines(3, NULL, NULL, names);
}

char* gmb_settingsabi_bundle_declared_missing_logs(const char* kind, const char* src_root, const char* names)
{
    return sab_log_from_lines(4, kind, src_root, names);
}

int gmb_settingsabi_bundle_write_runtime_settings(const char* shared_config_dir, const char* app_path,
                                                  const char* output_dir)
{
    if (!output_dir || !*output_dir) return -1;
    char sys_path[4096] = "", dest_path[4096] = "";
    if (shared_config_dir && *shared_config_dir)
        sa_join(shared_config_dir, "system.settings.json", sys_path, sizeof(sys_path));
    sa_join(output_dir, "app.settings.json", dest_path, sizeof(dest_path));
    if (app_path && *app_path && gmb_fsabi_same_path(dest_path, app_path)) return 0;
    char* compact = gmb_settingsabi_build_runtime_settings(sys_path, app_path);
    if (!compact) return 0;
    char* pretty = gmb_json_pretty_csharp(compact);
    free(compact);
    if (!pretty) return -1;
    int rc = gmb_fsabi_write_if_changed(dest_path, pretty, strlen(pretty));
    free(pretty);
    return rc;
}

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

int gmb_settingsabi_register_palette_status(const char* name, const unsigned char* rgb,
                                            int count, int has_data)
{
    int ns = gmb_color_palette_name_status(name);
    if (ns != 0) return ns;
    if (!has_data) return 3;
    if (count < 0) return 4;
    if (gmb_color_palette_register(name, rgb, count) == 0) return 4;
    return 0;
}

static char* sap_custom_warn(const char* name, const char* reason)
{
    const char* nm = name ? name : "";
    const char* rs = reason ? reason : "";
    const char* pre = "[AVVISO] Impossibile registrare la palette custom '";
    const char* mid = "': ";
    size_t n = strlen(pre) + strlen(nm) + strlen(mid) + strlen(rs) + 1;
    char* out = (char*)malloc(n);
    if (!out) return NULL;
    snprintf(out, n, "%s%s%s%s", pre, nm, mid, rs);
    return out;
}

char* gmb_settingsabi_custom_palette_warning(const char* name, const unsigned char* rgb,
                                             int count, int has_data)
{
    int st = gmb_settingsabi_register_palette_status(name, rgb, count, has_data);
    if (st == 0) return NULL;
    const char* nm = name ? name : "";
    if (st == 4)
    {
        size_t rn = strlen(nm) + 64;
        char* reason = (char*)malloc(rn);
        if (!reason) return NULL;
        snprintf(reason, rn, "Registrazione palette fallita: '%s'", nm);
        char* out = sap_custom_warn(nm, reason);
        free(reason);
        return out;
    }
    const char* reason = st == 1 ? "Value cannot be null. (Parameter 'name')"
                       : st == 2 ? "Il nome della palette non può essere vuoto. (Parameter 'name')"
                                 : "Value cannot be null. (Parameter 'data')";
    return sap_custom_warn(nm, reason);
}

char* gmb_settingsabi_palette_resolve_warning(int status, const char* name)
{
    if (status != 2 && status != 3) return NULL;
    const char* nm = name ? name : "";
    const char* fmt = status == 2
        ? "[AVVISO] Impossibile registrare la palette inline '%s'. Verrà usata una palette di default."
        : "[AVVISO] Palette '%s' non trovata. Verrà usata Console.";
    size_t n = strlen(fmt) + strlen(nm) + 1;
    char* out = (char*)malloc(n);
    if (!out) return NULL;
    snprintf(out, n, fmt, nm);
    return out;
}

static char* sap_warn_arg(const char* fmt, const char* arg)
{
    if (!fmt) return NULL;
    const char* a = arg ? arg : "";
    size_t n = strlen(fmt) + strlen(a) + 8;
    char* out = (char*)malloc(n);
    if (!out) return NULL;
    snprintf(out, n, fmt, a);
    return out;
}

char* gmb_settingsabi_system_read_warning(const char* message)
{
    return sap_warn_arg("AVVISO: Impossibile leggere o parsare 'system.settings.json'. Verranno usate le impostazioni predefinite. Errore: %s", message);
}

char* gmb_settingsabi_app_read_warning(const char* message)
{
    return sap_warn_arg("ERRORE: Impossibile leggere o parsare 'app.settings.json'. Il file verrà ignorato. Errore: %s", message);
}

char* gmb_settingsabi_palette_converter_warning(int kind, const char* name)
{
    if (kind == 0) return sap_warn_arg("[AVVISO] Palette '%s' non registrata. Usata Console.", name);
    if (kind == 1) return sap_warn_arg("[AVVISO] Formato palette inline non valido. Usata Console.", "");
    return NULL;
}

char* gmb_settingsabi_flags_line(const char* joined, int count)
{
    if (count <= 0) return strdup("");
    const char* src = joined ? joined : "";
    size_t len = strlen(src);
    char* out = (char*)malloc(len + 2);
    if (!out) return NULL;
    out[0] = ' ';
    for (size_t i = 0; i < len; i++)
        out[i + 1] = src[i] == '\n' ? ' ' : src[i];
    out[len + 1] = '\0';
    return out;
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

char* gmb_settingsabi_error_text(int kind)
{
    const char* s = (kind == 1) ? "CompilerSettings.Apply: merge C fallito." : "";
    size_t n = strlen(s) + 1;
    char* out = (char*)malloc(n);
    if (out) memcpy(out, s, n);
    return out;
}
