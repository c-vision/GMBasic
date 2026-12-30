/* ============================================================================
 * gmb_libs_abi.c — estrazione entry ZIP singola e alias linker per LibsResolver.
 * ============================================================================ */
#include "gmb_libs_abi.h"
#include "gmb_compress.h"
#include "gmb_archive.h"
#include "gmb_fs_abi.h"
#include "gmb_paths_host_abi.h"
#include "gmb_runtime.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "gmb_compat_win.h"
#if defined(_WIN32) || defined(_WIN64)
#  include <windows.h>
#else
#  include <unistd.h>
#endif

typedef struct {
    const char* want;
    const char* root_slash;
    const char* dest;
    int found;
    int preferred;
    int wrote;
} libs_ext_ctx_t;

static int libs_suffix_match(const char* norm, const char* want)
{
    size_t nl = strlen(norm), wl = strlen(want);
    if (nl < wl) return 0;
    if (nl == wl && !strcmp(norm, want)) return 1;
    if (nl > wl && norm[nl - wl - 1] == '/' && !strcmp(norm + nl - wl, want)) return 1;
    return 0;
}

static int libs_extract_cb(const char* name, const unsigned char* content, size_t clen, void* user)
{
    libs_ext_ctx_t* ctx = (libs_ext_ctx_t*)user;
    char norm[2048];
    snprintf(norm, sizeof(norm), "%s", name ? name : "");
    for (char* p = norm; *p; p++) if (*p == '\\') *p = '/';
    if (!libs_suffix_match(norm, ctx->want)) return 0;
    int pref = (ctx->root_slash && *ctx->root_slash && strstr(norm, ctx->root_slash) != NULL) ? 1 : 0;
    if (ctx->found && !pref) return 0;
    FILE* f = fopen(ctx->dest, "wb");
    if (!f) return 0;
    size_t wr = clen ? fwrite(content, 1, clen, f) : 0;
    int ok = (wr == clen) && (fclose(f) == 0);
    if (!ok) { remove(ctx->dest); return 0; }
    ctx->found = 1;
    ctx->preferred = pref;
    ctx->wrote = 1;
    return 0;
}

int gmb_libs_extract_entry(const char* archive, const char* name,
                           const char* extract_root, const char* dest)
{
    if (!archive || !*archive || !name || !*name || !dest || !*dest) return 0;
    FILE* f = fopen(archive, "rb");
    if (!f) return 0;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return 0; }
    long sz = ftell(f);
    if (sz <= 0) { fclose(f); return 0; }
    if (fseek(f, 0, SEEK_SET) != 0) { fclose(f); return 0; }
    unsigned char* data = (unsigned char*)malloc((size_t)sz);
    if (!data) { fclose(f); return 0; }
    size_t rd = fread(data, 1, (size_t)sz, f);
    fclose(f);
    if (rd != (size_t)sz) { free(data); return 0; }
    char root_slash[1024];
    root_slash[0] = '\0';
    if (extract_root && *extract_root)
    {
        snprintf(root_slash, sizeof(root_slash), "%s/", extract_root);
        for (char* p = root_slash; *p; p++) if (*p == '\\') *p = '/';
    }
    libs_ext_ctx_t ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.want = name;
    ctx.root_slash = root_slash;
    ctx.dest = dest;
    gmb_zip_foreach_mem(data, rd, libs_extract_cb, &ctx);
    free(data);
    return ctx.wrote ? 1 : 0;
}

static int libs_is_digits_dots(const char* s)
{
    if (!s || !*s) return 0;
    int has_digit = 0;
    for (const char* p = s; *p; p++)
    {
        if (*p >= '0' && *p <= '9') { has_digit = 1; continue; }
        if (*p == '.') continue;
        return 0;
    }
    return has_digit;
}

static int libs_strip_version(char* stem)
{
    size_t n = strlen(stem);
    size_t p = n;
    while (p > 0 && ((stem[p - 1] >= '0' && stem[p - 1] <= '9') || stem[p - 1] == '.')) p--;
    if (p == n) return 0;         /* nessuna coda numerica */
    if (stem[p] != '.' || p + 1 >= n || !(stem[p + 1] >= '0' && stem[p + 1] <= '9')) return 0;
    stem[p] = '\0';
    return 1;
}

static int libs_alias_name(const char* name, char* out, size_t cap)
{
    if (!name || strncmp(name, "lib", 3) != 0) return 0;
    size_t len = strlen(name);
    const char* canonical_ext = NULL;
    size_t suffix_pos = 0;
    if (len > 6 && !strcmp(name + len - 6, ".dylib")) { canonical_ext = ".dylib"; suffix_pos = len - 6; }
    else if (len > 4 && !strcmp(name + len - 4, ".dll")) { canonical_ext = ".dll"; suffix_pos = len - 4; }
    else
    {
        for (size_t i = 3; i + 3 <= len; i++)
        {
            if (strncmp(name + i, ".so", 3) != 0) continue;
            const char* tail = name + i + 3;
            if (*tail == '\0' || (*tail == '.' && libs_is_digits_dots(tail + 1)))
            {
                canonical_ext = ".so";
                suffix_pos = i;
                break;
            }
        }
    }
    if (!canonical_ext) return 0;
    char stem[1024];
    if (suffix_pos >= sizeof(stem)) return 0;
    memcpy(stem, name, suffix_pos);
    stem[suffix_pos] = '\0';
    libs_strip_version(stem);
    size_t sl = strlen(stem);
    /* base = lib.+? (almeno un carattere dopo "lib") */
    if (sl < 4) return 0;
    if (strncmp(stem, "lib", 3) != 0) return 0;
    snprintf(out, cap, "%s%s", stem, canonical_ext);
    return 1;
}

int gmb_libs_ensure_alias(const char* path)
{
    if (!path || !*path) return 0;
    const char* slash = strrchr(path, '/');
#if defined(_WIN32) || defined(_WIN64)
    const char* bs = strrchr(path, '\\');
    if (bs && (!slash || bs > slash)) slash = bs;
#endif
    const char* name = slash ? slash + 1 : path;
    char alias[1024];
    if (!libs_alias_name(name, alias, sizeof(alias))) return 1;
    if (!strcmp(alias, name)) return 1;
    char alias_path[2048];
    if (slash)
    {
        size_t dl = (size_t)(slash - path);
        if (dl + 1 + strlen(alias) >= sizeof(alias_path)) return 0;
        memcpy(alias_path, path, dl);
        alias_path[dl] = '/';
        snprintf(alias_path + dl + 1, sizeof(alias_path) - dl - 1, "%s", alias);
    }
    else snprintf(alias_path, sizeof(alias_path), "%s", alias);
    struct stat st;
    if (lstat(alias_path, &st) == 0) return 1;
#if defined(_WIN32) || defined(_WIN64)
    if (!CreateSymbolicLinkA(alias_path, name, 0)) return 1; /* best-effort come C# */
    return 1;
#else
    if (symlink(name, alias_path) != 0) return 1; /* best-effort come C# */
    return 1;
#endif
}

/* ── Import legacy (LibsResolver.EnsureOneAsync non indicizzato) ─────────────────────── */
static void libs_trim_trailing(char* s)
{
    size_t n = strlen(s);
    while (n > 1 && (s[n - 1] == '/' || s[n - 1] == '\\')) s[--n] = '\0';
}

static void libs_path_join(const char* a, const char* b, char* out, size_t cap)
{
    char joined[8192];
    snprintf(joined, sizeof(joined), "%s\n%s", a ? a : "", b ? b : "");
    gmb_fsabi_path_combine_joined(joined, out, cap);
}

static void libs_legacy_dirs(const char* rid, const char* app_base, char dirs[3][4096])
{
    char libs_dir[4096] = "";
    gmb_paths_host_libs_dir(libs_dir, sizeof(libs_dir));
    libs_path_join(libs_dir, rid ? rid : "", dirs[0], 4096);

    char root[4096] = "", repo_libs[4096] = "";
    gmb_paths_repo_root(root, sizeof(root));
    gmb_paths_host_repo_libs_dir(root, repo_libs, sizeof(repo_libs));
    snprintf(dirs[1], 4096, "%s", repo_libs);

    char base[4096] = "", app_libs[4096] = "";
    snprintf(base, sizeof(base), "%s", app_base ? app_base : "");
    libs_trim_trailing(base);
    libs_path_join(base, "libs", app_libs, sizeof(app_libs));
    libs_path_join(app_libs, rid ? rid : "", dirs[2], 4096);
}

char* gmb_libs_legacy_dirs_joined(const char* rid, const char* app_base)
{
    if (!rid || !*rid) return strdup("");
    char dirs[3][4096];
    libs_legacy_dirs(rid, app_base, dirs);
    size_t total = 0;
    for (int i = 0; i < 3; i++) total += strlen(dirs[i]) + (i > 0 ? 1 : 0);
    char* out = (char*)malloc(total + 1);
    if (!out) return NULL;
    size_t o = 0;
    for (int i = 0; i < 3; i++)
    {
        if (i > 0) out[o++] = '\n';
        size_t l = strlen(dirs[i]);
        memcpy(out + o, dirs[i], l);
        o += l;
    }
    out[o] = '\0';
    return out;
}

int gmb_libs_import_legacy(const char* rid, const char* fileName, const char* dest,
                           const char* app_base, char* out_src, size_t src_cap,
                           char* out_tried, size_t tried_cap)
{
    if (out_src && src_cap > 0) out_src[0] = '\0';
    if (out_tried && tried_cap > 0) out_tried[0] = '\0';
    if (!rid || !*rid || !fileName || !*fileName || !dest || !*dest) return -1;

    char dirs[3][4096];
    libs_legacy_dirs(rid, app_base, dirs);
    char tried[16384];
    tried[0] = '\0';
    size_t tl = 0;
    const char* sep = " · ";
    size_t sl = strlen(sep);

    for (int i = 0; i < 3; i++)
    {
        if (i > 0 && tl + sl + 1 < sizeof(tried))
        {
            memcpy(tried + tl, sep, sl);
            tl += sl;
            tried[tl] = '\0';
        }
        size_t dl = strlen(dirs[i]);
        if (tl + dl + 1 < sizeof(tried))
        {
            memcpy(tried + tl, dirs[i], dl);
            tl += dl;
            tried[tl] = '\0';
        }

        char cand[4096];
        libs_path_join(dirs[i], fileName, cand, sizeof(cand));
        if (!gmb_fsabi_file_exists(cand))
        {
            char base[1024] = "";
            if (gmb_fsabi_path_filename(fileName, base, sizeof(base)) && base[0])
            {
                char tess[4096] = "", cand2[4096] = "";
                libs_path_join(dirs[i], "tessdata", tess, sizeof(tess));
                libs_path_join(tess, base, cand2, sizeof(cand2));
                if (gmb_fsabi_file_exists(cand2))
                    snprintf(cand, sizeof(cand), "%s", cand2);
            }
        }
        if (!gmb_fsabi_file_exists(cand)) continue;
        if (out_src && src_cap > 0) snprintf(out_src, src_cap, "%s", cand);
        if (gmb_fsabi_copy_file(cand, dest, 1) != 0) return 2;
        return 1;
    }
    if (out_tried && tried_cap > 0) snprintf(out_tried, tried_cap, "%s", tried);
    return 0;
}

void gmb_libs_free(void* p) { free(p); }

/* ── Percorso cache e stato file (LibsResolver.CachePath/Status) ───────────────────────── */
static void libs_normalize_rel(const char* in, char* out, size_t cap)
{
    if (!out || cap == 0) return;
    size_t o = 0;
    for (const char* p = in ? in : ""; *p && o + 1 < cap; p++)
    {
        char c = *p;
#if defined(_WIN32) || defined(_WIN64)
        if (c == '/') c = '\\';
#endif
        out[o++] = c;
    }
    out[o] = '\0';
}

int gmb_libs_cache_path(const char* rid, const char* name, char* out, size_t cap)
{
    if (out && cap > 0) out[0] = '\0';
    if (!rid || !*rid || !name || !*name || !out || cap == 0) return 0;
    char dir[4096];
    if (!gmb_paths_host_libs_cache_dir_for(rid, dir, sizeof(dir)) || !dir[0]) return 0;
    char rel[4096];
    libs_normalize_rel(name, rel, sizeof(rel));
    char joined[8192];
    snprintf(joined, sizeof(joined), "%s\n%s", dir, rel);
    gmb_fsabi_path_combine_joined(joined, out, cap);
    return out[0] ? 1 : 0;
}

int gmb_libs_file_status(const char* path, const char* sha256)
{
    if (!path || !*path) return -1;
    if (!gmb_fsabi_file_exists(path)) return 1;
    return gmb_archive_verify_sha256(path, sha256) ? 0 : 2;
}

static int libs_cache_root(const char* name, char* out, size_t cap)
{
    if (out && cap > 0) out[0] = '\0';
    if (!out || cap == 0) return 0;
    char root[4096];
    gmb_paths_libs_cache_dir(root, sizeof(root));
    libs_path_join(root, name, out, cap);
    return out[0] ? 1 : 0;
}

int gmb_libs_manifest_local_path(const char* shared_config_dir, char* out, size_t cap)
{
    if (out && cap > 0) out[0] = '\0';
    if (!out || cap == 0) return 0;
    libs_path_join(shared_config_dir ? shared_config_dir : "", "libs-manifest.json", out, cap);
    return out[0] ? 1 : 0;
}

int gmb_libs_manifest_shipped_path(const char* app_base, char* out, size_t cap)
{
    if (out && cap > 0) out[0] = '\0';
    if (!out || cap == 0) return 0;
    char base[4096];
    snprintf(base, sizeof(base), "%s", app_base ? app_base : "");
    libs_trim_trailing(base);
    char cfg[4096];
    libs_path_join(base, "config", cfg, sizeof(cfg));
    libs_path_join(cfg, "libs-manifest.json", out, cap);
    return out[0] ? 1 : 0;
}

int gmb_libs_manifest_cache_path(char* out, size_t cap)
{
    return libs_cache_root(".manifest.json", out, cap);
}

int gmb_libs_downloads_dir(char* out, size_t cap)
{
    return libs_cache_root(".downloads", out, cap);
}

int gmb_libs_download_archive_path(const char* group, const char* archive, char* out, size_t cap)
{
    if (out && cap > 0) out[0] = '\0';
    if (!group || !*group || !out || cap == 0) return 0;
    char dir[4096];
    if (!libs_cache_root(".downloads", dir, sizeof(dir))) return 0;
    char name[2048];
    if (archive && *archive) snprintf(name, sizeof(name), "%s", archive);
    else snprintf(name, sizeof(name), "%s.zip", group);
    libs_path_join(dir, name, out, cap);
    return out[0] ? 1 : 0;
}

static int libs_ci_eq(const char* a, const char* b)
{
    if (!a) a = "";
    if (!b) b = "";
    for (; *a && *b; a++, b++)
    {
        unsigned char ca = (unsigned char)*a, cb = (unsigned char)*b;
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return 0;
    }
    return *a == *b;
}

static int libs_cmp_str(const void* a, const void* b)
{
    const char* sa = *(const char* const*)a;
    const char* sb = *(const char* const*)b;
    return strcmp(sa ? sa : "", sb ? sb : "");
}

int gmb_libs_group_files(const char* const* names, const char* const* groups, int count,
                         const char* group, char*** out_items, int* out_count)
{
    if (out_items) *out_items = NULL;
    if (out_count) *out_count = 0;
    if (!out_items || !out_count || count < 0 || (count > 0 && (!names || !groups))) return 0;
    char** list = NULL;
    int n = 0;
    for (int i = 0; i < count; i++)
    {
        if (!libs_ci_eq(groups[i], group)) continue;
        char** nl = (char**)realloc(list, (size_t)(n + 1) * sizeof(char*));
        if (!nl) { gmb_libs_free_strings(list, n); return 0; }
        list = nl;
        const char* nm = names[i] ? names[i] : "";
        list[n] = strdup(nm);
        if (!list[n]) { gmb_libs_free_strings(list, n); return 0; }
        n++;
    }
    if (n > 1) qsort(list, (size_t)n, sizeof(char*), libs_cmp_str);
    *out_items = list;
    *out_count = n;
    return 1;
}

void gmb_libs_free_strings(char** items, int count)
{
    if (!items) return;
    for (int i = 0; i < count; i++) free(items[i]);
    free(items);
}

typedef struct { char* key; int files; long long bytes; } libs_grp_sum_t;

static int libs_grp_cmp(const void* a, const void* b)
{
    return strcmp(((const libs_grp_sum_t*)a)->key, ((const libs_grp_sum_t*)b)->key);
}

char* gmb_libs_groups_summary(const char* const* groups, const long long* sizes, int count)
{
    if (count <= 0) return strdup("");
    if (!groups || !sizes) return NULL;
    libs_grp_sum_t* arr = NULL;
    int n = 0;
    for (int i = 0; i < count; i++)
    {
        const char* g = groups[i] ? groups[i] : "";
        int idx = -1;
        for (int k = 0; k < n; k++)
            if (libs_ci_eq(arr[k].key, g)) { idx = k; break; }
        if (idx < 0)
        {
            libs_grp_sum_t* na = (libs_grp_sum_t*)realloc(arr, (size_t)(n + 1) * sizeof(*arr));
            if (!na) { for (int k = 0; k < n; k++) free(arr[k].key); free(arr); return NULL; }
            arr = na;
            arr[n].key = strdup(g);
            if (!arr[n].key) { for (int k = 0; k < n; k++) free(arr[k].key); free(arr); return NULL; }
            arr[n].files = 0;
            arr[n].bytes = 0;
            idx = n++;
        }
        arr[idx].files++;
        arr[idx].bytes += sizes[i];
    }
    qsort(arr, (size_t)n, sizeof(*arr), libs_grp_cmp);
    size_t need = 1;
    for (int k = 0; k < n; k++) need += strlen(arr[k].key) + 64;
    char* out = (char*)malloc(need);
    if (!out) { for (int k = 0; k < n; k++) free(arr[k].key); free(arr); return NULL; }
    size_t pos = 0;
    for (int k = 0; k < n; k++)
        pos += (size_t)snprintf(out + pos, need - pos, "%s\t%d\t%lld\n", arr[k].key, arr[k].files, arr[k].bytes);
    for (int k = 0; k < n; k++) free(arr[k].key);
    free(arr);
    return out;
}

typedef struct { const char* name; int status; } libs_status_item_t;

static int libs_cmp_status_item(const void* a, const void* b)
{
    const libs_status_item_t* x = (const libs_status_item_t*)a;
    const libs_status_item_t* y = (const libs_status_item_t*)b;
    return strcmp(x->name ? x->name : "", y->name ? y->name : "");
}

static int libs_wanted_has(const char* g, const char* const* wanted, int n)
{
    for (int i = 0; i < n; i++) if (libs_ci_eq(g, wanted[i])) return 1;
    return 0;
}

int gmb_libs_status_scan_filtered(const char* rid, const char* const* names,
                                  const char* const* groups, const char* const* shas,
                                  int count, const char* const* wanted, int wanted_count,
                                  int has_filter, char*** out_names, int** out_statuses,
                                  int* out_count)
{
    if (out_names) *out_names = NULL;
    if (out_statuses) *out_statuses = NULL;
    if (out_count) *out_count = 0;
    if (!rid || !*rid || !out_names || !out_statuses || !out_count || count < 0
        || (count > 0 && (!names || !groups)) || (has_filter && wanted_count > 0 && !wanted)) return 0;
    libs_status_item_t* items = NULL;
    int n = 0;
    for (int i = 0; i < count; i++)
    {
        if (has_filter && !libs_wanted_has(groups[i], wanted, wanted_count)) continue;
        libs_status_item_t* ni = (libs_status_item_t*)realloc(items, (size_t)(n + 1) * sizeof(*items));
        if (!ni) { free(items); return 0; }
        items = ni;
        items[n].name = names[i] ? names[i] : "";
        char path[4096];
        if (!gmb_libs_cache_path(rid, items[n].name, path, sizeof(path))) items[n].status = -1;
        else items[n].status = gmb_libs_file_status(path, shas ? shas[i] : NULL);
        n++;
    }
    if (n > 1) qsort(items, (size_t)n, sizeof(*items), libs_cmp_status_item);
    char** on = n > 0 ? (char**)calloc((size_t)n, sizeof(char*)) : NULL;
    int* os = n > 0 ? (int*)calloc((size_t)n, sizeof(int)) : NULL;
    if (n > 0 && (!on || !os)) { free(items); free(on); free(os); return 0; }
    for (int k = 0; k < n; k++)
    {
        on[k] = strdup(items[k].name);
        os[k] = items[k].status;
        if (!on[k])
        {
            for (int j = 0; j < k; j++) free(on[j]);
            free(on); free(os); free(items);
            return 0;
        }
    }
    free(items);
    *out_names = on;
    *out_statuses = os;
    *out_count = n;
    return 1;
}

void gmb_libs_free_ints(int* p) { free(p); }

int gmb_libs_distinct_names(const char* const* names, int count,
                            char*** out_items, int* out_count)
{
    if (out_items) *out_items = NULL;
    if (out_count) *out_count = 0;
    if (!out_items || !out_count || count < 0 || (count > 0 && !names)) return 0;
    char** list = NULL;
    int n = 0;
    for (int i = 0; i < count; i++)
    {
        const char* nm = names[i] ? names[i] : "";
        int seen = 0;
        for (int k = 0; k < n; k++) if (!strcmp(list[k], nm)) { seen = 1; break; }
        if (seen) continue;
        char** nl = (char**)realloc(list, (size_t)(n + 1) * sizeof(char*));
        if (!nl) { gmb_libs_free_strings(list, n); return 0; }
        list = nl;
        list[n] = strdup(nm);
        if (!list[n]) { gmb_libs_free_strings(list, n); return 0; }
        n++;
    }
    *out_items = list;
    *out_count = n;
    return 1;
}

int gmb_libs_partition_missing(const char* const* names, const char* const* groups,
                               const int* has_url, int count,
                               char*** out_groups, int** out_direct_counts,
                               int** out_archived_counts, char*** out_ordered_names,
                               int* out_group_count, int* out_name_count)
{
    if (out_groups) *out_groups = NULL;
    if (out_direct_counts) *out_direct_counts = NULL;
    if (out_archived_counts) *out_archived_counts = NULL;
    if (out_ordered_names) *out_ordered_names = NULL;
    if (out_group_count) *out_group_count = 0;
    if (out_name_count) *out_name_count = 0;
    if (!out_groups || !out_direct_counts || !out_archived_counts || !out_ordered_names
        || !out_group_count || !out_name_count || count < 0
        || (count > 0 && (!names || !groups || !has_url))) return 0;
    char** glist = NULL;
    int ng = 0;
    for (int i = 0; i < count; i++)
    {
        const char* g = groups[i] ? groups[i] : "";
        int found = -1;
        for (int k = 0; k < ng; k++) if (libs_ci_eq(glist[k], g)) { found = k; break; }
        if (found >= 0) continue;
        char** nl = (char**)realloc(glist, (size_t)(ng + 1) * sizeof(char*));
        if (!nl) { gmb_libs_free_strings(glist, ng); return 0; }
        glist = nl;
        glist[ng] = strdup(g);
        if (!glist[ng]) { gmb_libs_free_strings(glist, ng); return 0; }
        ng++;
    }
    int* dc = (int*)calloc((size_t)(ng > 0 ? ng : 1), sizeof(int));
    int* ac = (int*)calloc((size_t)(ng > 0 ? ng : 1), sizeof(int));
    char** ordered = (char**)calloc((size_t)(count > 0 ? count : 1), sizeof(char*));
    if (!dc || !ac || !ordered)
    {
        free(dc); free(ac); free(ordered);
        gmb_libs_free_strings(glist, ng);
        return 0;
    }
    int no = 0, ok = 1;
    for (int k = 0; k < ng && ok; k++)
    {
        for (int pass = 0; pass < 2 && ok; pass++)
        {
            for (int i = 0; i < count; i++)
            {
                if (!libs_ci_eq(groups[i], glist[k])) continue;
                int direct = has_url[i] != 0;
                if ((pass == 0) != direct) continue;
                ordered[no] = strdup(names[i] ? names[i] : "");
                if (!ordered[no]) { ok = 0; break; }
                no++;
                if (direct) dc[k]++; else ac[k]++;
            }
        }
    }
    if (!ok)
    {
        for (int i = 0; i < no; i++) free(ordered[i]);
        free(ordered); free(dc); free(ac);
        gmb_libs_free_strings(glist, ng);
        return 0;
    }
    *out_groups = glist;
    *out_direct_counts = dc;
    *out_archived_counts = ac;
    *out_ordered_names = ordered;
    *out_group_count = ng;
    *out_name_count = no;
    return 1;
}

int gmb_libs_base_groups_for_manifest(const char* const* groups, int count,
                                      char*** out_items, int* out_count)
{
    if (out_items) *out_items = NULL;
    if (out_count) *out_count = 0;
    if (!out_items || !out_count || count < 0 || (count > 0 && !groups)) return 0;
    int has_runtime = 0, has_ffi = 0;
    for (int i = 0; i < count; i++)
    {
        if (libs_ci_eq(groups[i], "runtime")) has_runtime = 1;
        else if (libs_ci_eq(groups[i], "ffi")) has_ffi = 1;
    }
    int base_n = has_runtime ? 1 : 3;
    int n = base_n + (has_ffi ? 1 : 0);
    char** list = (char**)calloc((size_t)n, sizeof(char*));
    if (!list) return 0;
    int k = 0;
    if (has_runtime) list[k++] = strdup("runtime");
    else
    {
        list[k++] = strdup("support");
        list[k++] = strdup("core");
        list[k++] = strdup("engine");
    }
    if (has_ffi) list[k++] = strdup("ffi");
    for (int i = 0; i < n; i++)
    {
        if (!list[i]) { gmb_libs_free_strings(list, n); return 0; }
    }
    *out_items = list;
    *out_count = n;
    return 1;
}

int gmb_libs_manifest_candidates(const char* shared_config_dir, const char* app_base,
                                 char*** out_items, int* out_count)
{
    if (out_items) *out_items = NULL;
    if (out_count) *out_count = 0;
    if (!out_items || !out_count) return 0;
    char local[4096], shipped[4096], cached[4096];
    if (!gmb_libs_manifest_local_path(shared_config_dir, local, sizeof(local))
        || !gmb_libs_manifest_shipped_path(app_base, shipped, sizeof(shipped))
        || !gmb_libs_manifest_cache_path(cached, sizeof(cached))) return 0;
    char** list = (char**)calloc(3, sizeof(char*));
    if (!list) return 0;
    list[0] = strdup(local);
    list[1] = strdup(shipped);
    list[2] = strdup(cached);
    if (!list[0] || !list[1] || !list[2]) { gmb_libs_free_strings(list, 3); return 0; }
    *out_items = list;
    *out_count = 3;
    return 1;
}

int gmb_libs_missing_files(const char* rid, const char* const* names, const char* const* shas,
                           int count, char*** out_items, int* out_count)
{
    if (out_items) *out_items = NULL;
    if (out_count) *out_count = 0;
    if (!rid || !*rid || !out_items || !out_count || count < 0 || (count > 0 && !names)) return 0;
    char** list = NULL;
    int n = 0;
    for (int i = 0; i < count; i++)
    {
        const char* nm = names[i] ? names[i] : "";
        char path[4096];
        int status = 1;
        if (gmb_libs_cache_path(rid, nm, path, sizeof(path)))
            status = gmb_libs_file_status(path, shas ? shas[i] : NULL);
        if (status == 0) continue;
        char** nl = (char**)realloc(list, (size_t)(n + 1) * sizeof(char*));
        if (!nl) { gmb_libs_free_strings(list, n); return 0; }
        list = nl;
        list[n] = strdup(nm);
        if (!list[n]) { gmb_libs_free_strings(list, n); return 0; }
        n++;
    }
    *out_items = list;
    *out_count = n;
    return 1;
}

char* gmb_libs_format_size(long long bytes, const char* decimal_sep)
{
    const char* sep = (decimal_sep && *decimal_sep) ? decimal_sep : ".";
    char buf[64];
    if (bytes >= 1048576)
        snprintf(buf, sizeof(buf), "%.1f MB", (double)bytes / 1048576.0);
    else if (bytes >= 1024)
        snprintf(buf, sizeof(buf), "%.0f KB", (double)bytes / 1024.0);
    else
        snprintf(buf, sizeof(buf), "%lld B", bytes);
    const char* dot = strchr(buf, '.');
    if (!dot) return strdup(buf);
    size_t prefix = (size_t)(dot - buf);
    size_t sl = strlen(sep);
    size_t rest = strlen(dot + 1);
    char* out = (char*)malloc(prefix + sl + rest + 1);
    if (!out) return NULL;
    memcpy(out, buf, prefix);
    memcpy(out + prefix, sep, sl);
    memcpy(out + prefix + sl, dot + 1, rest + 1);
    return out;
}

static char* libs_msg_fmt(const char* fmt, ...)
{
    va_list ap, ap2;
    va_start(ap, fmt);
    va_copy(ap2, ap);
    int need = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);
    if (need < 0) { va_end(ap2); return NULL; }
    char* out = (char*)malloc((size_t)need + 1);
    if (out) vsnprintf(out, (size_t)need + 1, fmt, ap2);
    va_end(ap2);
    return out;
}

char* gmb_libs_message_text(int kind, int n, int n2,
                            const char* a, const char* b, const char* c, const char* d)
{
    const char* pa = a ? a : "";
    const char* pb = b ? b : "";
    const char* pc = c ? c : "";
    const char* pd = d ? d : "";
    (void)pd;
    switch (kind) {
        case 1: return libs_msg_fmt("indice non valido: %s", pa);
        case 2: return libs_msg_fmt("Impossibile scrivere il manifest in cache: %s", pa);
        case 3: return libs_msg_fmt("Stato cache non valido per '%s'", pa);
        case 4: return libs_msg_fmt("il gruppo '%s' non ha file per il RID '%s' nell'indice (version %s)", pa, pb, pc);
        case 5: return libs_msg_fmt("RID '%s' assente nell'indice (version %s)", pa, pb);
        case 6: return libs_msg_fmt("gruppo '%s' senza URL per il RID '%s' nell'indice (version %s)", pa, pb, pc);
        case 7: return libs_msg_fmt("Percorso cache libreria non calcolabile: %s/%s", pa, pb);
        case 8: return libs_msg_fmt("Impossibile creare la directory: %s", pa);
        case 9: return libs_msg_fmt("'%s': URL assente nell'indice", pa);
        case 10: return libs_msg_fmt("sha256 di '%s' NON valido dopo il download (asset appena ripubblicato? la CDN può servire byte vecchi: riprova tra 1-2 minuti)", pa);
        case 11: return libs_msg_fmt("Impossibile spostare '%s' in '%s'", pa, pb);
        case 12: return libs_msg_fmt("'%s' non è stato installato correttamente in %s", pa, pb);
        case 13: return libs_msg_fmt("Impossibile copiare '%s' in '%s'", pa, pb);
        case 14: return libs_msg_fmt("Import legacy fallito per '%s'.", pa);
        case 15: return libs_msg_fmt("'%s' non è nell'indice delle librerie (version %s) e non esiste in: %s. Aggiungerlo a un gruppo con tools/libs_publish_gh.sh.", pa, pb, pc);
        case 16: return libs_msg_fmt("gruppo '%s': URL mancante per il RID '%s'", pa, pb);
        case 17: return libs_msg_fmt("sha256 dell'archivio '%s' NON valido dopo %d tentativi (asset appena ripubblicato? la CDN può servire i byte vecchi: riprova tra 1-2 minuti)", pa, n);
        case 18: return libs_msg_fmt("'%s' non è dentro il bundle '%s' (%s) — indice e asset divergono", pa, pb, pc);
        case 19: return libs_msg_fmt("sha256 di '%s' NON valido dopo l'estrazione (bundle '%s')", pa, pb);
        case 20: return libs_msg_fmt("[libs] manifest illeggibile (%s): %s", pa, pb);
        case 21: return libs_msg_fmt("[libs] scarico l'indice: %s", pa);
        case 22: return libs_msg_fmt("[libs] scarico %s (%s)", pa, pb);
        case 23: return libs_msg_fmt("[libs]   ✓ %s", pa);
        case 24: return libs_msg_fmt("[libs] '%s' importato dal checkout: %s", pa, pb);
        case 25: return libs_msg_fmt("[libs] scarico il gruppo '%s' (%s) — %s", pa, pb, pc);
        case 26: return libs_msg_fmt("[libs] scarico il gruppo '%s' (%s) — %s  (tentativo %d/%d)", pa, pb, pc, n, n2);
        case 27: return libs_msg_fmt("[libs]   %d%% (%s/%s)", n, pa, pb);
        case 28: return libs_msg_fmt("[libs]   sha non corrispondente (CDN in aggiornamento) — riprovo tra 5s…");
        case 29: return libs_msg_fmt("[libs] archivio '%s' già scaricato e verificato: %s", pa, pb);
        case 30: return libs_msg_fmt("[libs]   ✓ %s (%s)", pa, pb);
        default: return strdup("");
    }
}
