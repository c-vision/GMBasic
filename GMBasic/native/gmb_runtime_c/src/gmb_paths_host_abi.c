/* ============================================================================
 * gmb_paths_host_abi.c — risoluzione percorsi del host C# (GmbiPaths) sul
 * runtime C condiviso: discovery root, settings condivisi, Resources/Samples,
 * packages, libs, componenti, espansione ~ / %VAR%.
 * ============================================================================ */
#include "gmb_paths_host_abi.h"
#include "gmb_runtime.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#if !defined(_WIN32) && !defined(_WIN64)
#include <unistd.h>
#endif

extern char g_pr_root[1024];
extern char g_pr_settings[1024];
extern char g_pr_json[16384];
extern int  g_pr_loaded;
extern char g_pr_app_json[16384];
extern size_t g_pr_app_json_len;
extern size_t g_pr_json_len;
extern char g_host_root[2048];
extern char g_host_base[2048];

void gmb_paths_host_set_root(const char* root)
{
    snprintf(g_host_root, sizeof(g_host_root), "%s", root ? root : "");
    g_pr_loaded = 0;
    g_pr_root[0] = '\0';
    g_pr_settings[0] = '\0';
    g_pr_json[0] = '\0'; g_pr_json_len = 0;
    g_pr_app_json[0] = '\0'; g_pr_app_json_len = 0;
}

void gmb_paths_host_set_base(const char* base)
{
    snprintf(g_host_base, sizeof(g_host_base), "%s", base ? base : "");
}

void gmb_paths_reset_cache(void)
{
    g_pr_loaded = 0;
    g_pr_root[0] = '\0';
    g_pr_settings[0] = '\0';
    g_pr_json[0] = '\0'; g_pr_json_len = 0;
    g_pr_app_json[0] = '\0'; g_pr_app_json_len = 0;
}

static int hp_is_dir(const char* p)
{
    struct stat st;
    return p && *p && stat(p, &st) == 0 && S_ISDIR(st.st_mode);
}

static int hp_is_file(const char* p)
{
    struct stat st;
    return p && *p && stat(p, &st) == 0 && S_ISREG(st.st_mode);
}

static void hp_trim_trailing(char* s)
{
    size_t n = s ? strlen(s) : 0;
    while (n > 1 && (s[n - 1] == '/' || s[n - 1] == '\\')) s[--n] = '\0';
}

static void hp_base_trim(const char* in, char* out, size_t cap)
{
    if (!out || !cap) return;
    snprintf(out, cap, "%s", in ? in : "");
    hp_trim_trailing(out);
}

static void hp_join(const char* a, const char* b, char* out, size_t cap)
{
    if (!out || !cap) return;
    if (!a || !*a) { snprintf(out, cap, "%s", b ? b : ""); return; }
    if (b && b[0] == '/') { snprintf(out, cap, "%s", b); return; }
    size_t al = strlen(a);
    while (al > 1 && (a[al - 1] == '/' || a[al - 1] == '\\')) al--;
    if (b && *b) snprintf(out, cap, "%.*s/%s", (int)al, a, b);
    else snprintf(out, cap, "%.*s", (int)al, a);
}

static void hp_dirname(const char* in, char* out, size_t cap)
{
    if (!out || !cap) return;
    char tmp[4096];
    snprintf(tmp, sizeof(tmp), "%s", in ? in : "");
    hp_trim_trailing(tmp);
    char* slash = strrchr(tmp, '/');
    if (!slash) { out[0] = '\0'; return; }
    if (slash == tmp) { snprintf(out, cap, "/"); return; }
    *slash = '\0';
    snprintf(out, cap, "%s", tmp);
}

static int hp_all_space(const char* s)
{
    if (!s) return 1;
    for (const char* p = s; *p; p++)
        if (*p != ' ' && *p != '\t' && *p != '\r' && *p != '\n' && *p != '\v' && *p != '\f') return 0;
    return 1;
}

static void hp_norm(const char* path, char* out, size_t cap)
{
    if (!out || !cap) return;
    out[0] = '\0';
    if (!path || !*path) return;
#if defined(_WIN32) || defined(_WIN64)
    snprintf(out, cap, "%s", path);
#else
    char absbuf[4096];
    if (path[0] == '/')
    {
        snprintf(absbuf, sizeof(absbuf), "%s", path);
    }
    else
    {
        char cwd[2048];
        if (!getcwd(cwd, sizeof(cwd))) cwd[0] = '\0';
        if (cwd[0]) snprintf(absbuf, sizeof(absbuf), "%s/%s", cwd, path);
        else snprintf(absbuf, sizeof(absbuf), "%s", path);
    }
    char tmp[4096];
    snprintf(tmp, sizeof(tmp), "%s", absbuf);
    char* parts[256];
    int n = 0;
    char* save = NULL;
    for (char* tok = strtok_r(tmp, "/", &save); tok; tok = strtok_r(NULL, "/", &save))
    {
        if (!*tok || !strcmp(tok, ".")) continue;
        if (!strcmp(tok, "..")) { if (n > 0) n--; continue; }
        if (n < 256) parts[n++] = tok;
    }
    size_t o = 0;
    out[o++] = '/';
    for (int i = 0; i < n; i++)
    {
        size_t l = strlen(parts[i]);
        if (o + l + 2 >= cap) break;
        memcpy(out + o, parts[i], l);
        o += l;
        out[o++] = '/';
    }
    if (n > 0) o--;
    out[o] = '\0';
#endif
}

static void hp_home(char* out, size_t cap)
{
    const char* home = getenv("HOME");
#if defined(_WIN32) || defined(_WIN64)
    if (!home || !*home) home = getenv("USERPROFILE");
#endif
    snprintf(out, cap, "%s", home ? home : "");
}

static int hp_is_rooted(const char* p)
{
    if (!p || !*p) return 0;
    if (p[0] == '/' || p[0] == '\\') return 1;
#if defined(_WIN32) || defined(_WIN64)
    if (((p[0] >= 'A' && p[0] <= 'Z') || (p[0] >= 'a' && p[0] <= 'z')) && p[1] == ':') return 1;
#endif
    return 0;
}

int gmb_paths_host_discover_root(const char* start_dir, char* out, size_t cap)
{
    if (!out || !cap) return 0;
    out[0] = '\0';
    char start[4096];
    if (start_dir && *start_dir)
    {
        hp_norm(start_dir, start, sizeof(start));
    }
    else
    {
#if !defined(_WIN32) && !defined(_WIN64)
        if (!getcwd(start, sizeof(start))) start[0] = '\0';
#else
        start[0] = '\0';
#endif
    }
    hp_trim_trailing(start);
    char cur[4096];
    snprintf(cur, sizeof(cur), "%s", start);
    for (int depth = 0; depth < 10 && cur[0]; depth++)
    {
        char probe[4096];
        hp_join(cur, "GMBASIC.sln", probe, sizeof(probe));
        if (hp_is_file(probe)) { snprintf(out, cap, "%s", cur); return 1; }
        hp_join(cur, "GMBasicSharp.slnx", probe, sizeof(probe));
        if (hp_is_file(probe))
        {
            char parent[4096], gm[4096];
            hp_dirname(cur, parent, sizeof(parent));
            hp_join(parent, "GMBasic", gm, sizeof(gm));
            if (hp_is_dir(gm)) { snprintf(out, cap, "%s", gm); return 1; }
        }
        hp_join(cur, "native/gmb_runtime_c/include/gmb_runtime.h", probe, sizeof(probe));
        if (hp_is_file(probe)) { snprintf(out, cap, "%s", cur); return 1; }
        hp_join(cur, "GMBasic/native/gmb_runtime_c/include/gmb_runtime.h", probe, sizeof(probe));
        if (hp_is_file(probe))
        {
            char gm[4096];
            hp_join(cur, "GMBasic", gm, sizeof(gm));
            snprintf(out, cap, "%s", gm);
            return 1;
        }
        if (!strcmp(cur, "/")) break;
        char parent[4096];
        hp_dirname(cur, parent, sizeof(parent));
        if (!parent[0] || !strcmp(parent, cur)) break;
        snprintf(cur, sizeof(cur), "%s", parent);
    }
    snprintf(out, cap, "%s", start);
    return 1;
}

int gmb_paths_host_is_source_checkout(const char* root)
{
    if (!root || !*root) return 0;
    char p[4096];
    hp_join(root, "GMBASIC.sln", p, sizeof(p));
    if (hp_is_file(p)) return 1;
    hp_join(root, "GMBasicSharp.slnx", p, sizeof(p));
    if (hp_is_file(p)) return 1;
    hp_join(root, "native/gmb_runtime_c/include/gmb_runtime.h", p, sizeof(p));
    if (hp_is_file(p)) return 1;
    return 0;
}

int gmb_paths_host_locate_settings(const char* root, const char* app_base, char* out, size_t cap)
{
    if (!out || !cap) return 0;
    out[0] = '\0';
    if (!root || !*root) return 0;
    char base[4096];
    if (app_base && *app_base) hp_base_trim(app_base, base, sizeof(base));
    else base[0] = '\0';
    char c1[4096], c2[4096], tmp[4096];
    hp_join(root, "../shared/settings/system.settings.json", tmp, sizeof(tmp));
    hp_norm(tmp, c1, sizeof(c1));
    hp_join(root, "shared/settings/system.settings.json", tmp, sizeof(tmp));
    hp_norm(tmp, c2, sizeof(c2));
    if (hp_is_file(c1)) { snprintf(out, cap, "%s", c1); return 1; }
    if (hp_is_file(c2)) { snprintf(out, cap, "%s", c2); return 1; }
    if (base[0])
    {
        const char* rels[3] = { "config/system.settings.json", "system.settings.json", "Assets/Config/system.settings.json" };
        for (int i = 0; i < 3; i++)
        {
            hp_join(base, rels[i], tmp, sizeof(tmp));
            hp_norm(tmp, c1, sizeof(c1));
            if (hp_is_file(c1)) { snprintf(out, cap, "%s", c1); return 1; }
        }
    }
    hp_join(root, "../shared/settings/system.settings.json", tmp, sizeof(tmp));
    hp_norm(tmp, out, cap);
    return 1;
}

int gmb_paths_host_repo_libs_dir(const char* root, char* out, size_t cap)
{
    if (!out || !cap) return 0;
    if (!root || !*root) { out[0] = '\0'; return 0; }
    char tmp[4096], shared[4096], local[4096];
    hp_join(root, "../shared/libs", tmp, sizeof(tmp));
    hp_norm(tmp, shared, sizeof(shared));
    if (hp_is_dir(shared)) { snprintf(out, cap, "%s", shared); return 1; }
    hp_join(root, "libs", tmp, sizeof(tmp));
    hp_norm(tmp, local, sizeof(local));
    if (hp_is_dir(local)) { snprintf(out, cap, "%s", local); return 1; }
    snprintf(out, cap, "%s", shared);
    return 1;
}

int gmb_paths_host_shared_config_dir(const char* root, const char* app_base, char* out, size_t cap)
{
    if (!out || !cap) return 0;
    out[0] = '\0';
    if (!root || !*root) return 0;
    int checkout = gmb_paths_host_is_source_checkout(root);
    char base[4096];
    if (app_base && *app_base) hp_base_trim(app_base, base, sizeof(base));
    else base[0] = '\0';
    char cwd[2048];
#if !defined(_WIN32) && !defined(_WIN64)
    if (!getcwd(cwd, sizeof(cwd))) cwd[0] = '\0';
#else
    cwd[0] = '\0';
#endif
    char cands[4][4096];
    int n = 0;
    char tmp[4096];
    if (checkout)
    {
        hp_join(root, "../shared/settings", tmp, sizeof(tmp));
        hp_norm(tmp, cands[n++], sizeof(cands[n - 1]));
        hp_join(root, "shared/settings", tmp, sizeof(tmp));
        hp_norm(tmp, cands[n++], sizeof(cands[n - 1]));
    }
    if (base[0]) { hp_join(base, "config", tmp, sizeof(tmp)); hp_norm(tmp, cands[n++], sizeof(cands[n - 1])); }
    if (cwd[0]) { hp_join(cwd, "config", tmp, sizeof(tmp)); hp_norm(tmp, cands[n++], sizeof(cands[n - 1])); }
    for (int i = 0; i < n; i++)
    {
        char f[4096];
        hp_join(cands[i], "system.settings.json", f, sizeof(f));
        if (hp_is_dir(cands[i]) && hp_is_file(f)) { snprintf(out, cap, "%s", cands[i]); return 1; }
    }
    if (checkout)
    {
        hp_join(root, "../shared/settings", tmp, sizeof(tmp));
        hp_norm(tmp, out, cap);
    }
    else if (base[0])
    {
        hp_join(base, "config", tmp, sizeof(tmp));
        hp_norm(tmp, out, cap);
    }
    else snprintf(out, cap, "shared/settings");
    return 1;
}

int gmb_paths_host_shared_samples_root(const char* root, char* out, size_t cap)
{
    if (!out || !cap) return 0;
    if (!root || !*root) { out[0] = '\0'; return 0; }
    if (gmb_paths_host_is_source_checkout(root))
    {
        char tmp[4096], shared[4096], samples[4096];
        hp_join(root, "../shared", tmp, sizeof(tmp));
        hp_norm(tmp, shared, sizeof(shared));
        hp_join(shared, "samples", samples, sizeof(samples));
        if (hp_is_dir(samples)) { snprintf(out, cap, "%s", shared); return 1; }
    }
    snprintf(out, cap, "%s", root);
    return 1;
}

int gmb_paths_host_shared_resources_dir(const char* root, const char* app_base, char* out, size_t cap)
{
    if (!out || !cap) return 0;
    out[0] = '\0';
    if (!root || !*root) return 0;
    int checkout = gmb_paths_host_is_source_checkout(root);
    char base[4096];
    if (app_base && *app_base) hp_base_trim(app_base, base, sizeof(base));
    else base[0] = '\0';
    char cwd[2048];
#if !defined(_WIN32) && !defined(_WIN64)
    if (!getcwd(cwd, sizeof(cwd))) cwd[0] = '\0';
#else
    cwd[0] = '\0';
#endif
    char cands[4][4096];
    int n = 0;
    char tmp[4096];
    if (checkout)
    {
        hp_join(root, "../Resources", tmp, sizeof(tmp));
        hp_norm(tmp, cands[n++], sizeof(cands[n - 1]));
        hp_join(root, "Resources", tmp, sizeof(tmp));
        hp_norm(tmp, cands[n++], sizeof(cands[n - 1]));
    }
    if (base[0]) { hp_join(base, "Resources", tmp, sizeof(tmp)); hp_norm(tmp, cands[n++], sizeof(cands[n - 1])); }
    if (cwd[0]) { hp_join(cwd, "Resources", tmp, sizeof(tmp)); hp_norm(tmp, cands[n++], sizeof(cands[n - 1])); }
    for (int i = 0; i < n; i++)
    {
        char f[4096];
        hp_join(cands[i], "font.ttf", f, sizeof(f));
        if (hp_is_dir(cands[i]) && hp_is_file(f)) { snprintf(out, cap, "%s", cands[i]); return 1; }
    }
    if (n > 0) snprintf(out, cap, "%s", cands[0]);
    else snprintf(out, cap, "Resources");
    return 1;
}

static int hp_packages_dir_for(const char* root, const char* configured, char* out, size_t cap)
{
    if (!out || !cap) return 0;
    if (configured && !hp_all_space(configured))
    {
        char v[4096];
        snprintf(v, sizeof(v), "%s", configured);
        size_t n = strlen(v);
        while (n > 0 && (v[n - 1] == ' ' || v[n - 1] == '\t' || v[n - 1] == '\r' || v[n - 1] == '\n')) v[--n] = '\0';
        size_t s = 0;
        while (v[s] == ' ' || v[s] == '\t' || v[s] == '\r' || v[s] == '\n') s++;
        char trimmed[4096];
        snprintf(trimmed, sizeof(trimmed), "%s", v + s);
        if (trimmed[0] == '~')
        {
            char home[2048];
            hp_home(home, sizeof(home));
            if (strlen(trimmed) > 1)
            {
                const char* rest = trimmed + 2;
                char comb[4096];
                hp_join(home, rest, comb, sizeof(comb));
                snprintf(trimmed, sizeof(trimmed), "%s", comb);
            }
            else snprintf(trimmed, sizeof(trimmed), "%s", home);
        }
        if (hp_is_rooted(trimmed)) { snprintf(out, cap, "%s", trimmed); return 1; }
        char comb[4096];
        hp_join(root ? root : "", trimmed, comb, sizeof(comb));
        snprintf(out, cap, "%s", comb);
        return 1;
    }
    if (root && *root && gmb_paths_host_is_source_checkout(root))
    {
        char local[4096], parent[4096], alt[4096];
        hp_join(root, "packages", local, sizeof(local));
        if (hp_is_dir(local)) { snprintf(out, cap, "%s", local); return 1; }
        hp_dirname(root, parent, sizeof(parent));
        hp_join(parent, "packages", alt, sizeof(alt));
        if (hp_is_dir(alt)) { snprintf(out, cap, "%s", alt); return 1; }
        snprintf(out, cap, "%s", local);
        return 1;
    }
    char home[2048];
    hp_home(home, sizeof(home));
    if (!home[0])
    {
        char comb[4096];
        hp_join(root ? root : "", "packages", comb, sizeof(comb));
        snprintf(out, cap, "%s", comb);
        return 1;
    }
    char comb[4096];
    hp_join(home, ".gmbasic/packages", comb, sizeof(comb));
    snprintf(out, cap, "%s", comb);
    return 1;
}

int gmb_paths_host_packages_dir_for(const char* root, const char* configured, char* out, size_t cap)
{
    return hp_packages_dir_for(root, configured, out, cap);
}

int gmb_paths_host_packages_dir(char* out, size_t cap)
{
    char root[4096], configured[4096];
    if (!gmb_paths_repo_root(root, sizeof(root))) root[0] = '\0';
    int has = gmb_paths_raw("packagesDir", configured, sizeof(configured));
    return hp_packages_dir_for(root, has ? configured : NULL, out, cap);
}

int gmb_paths_host_local_packages_dir(const char* app_base, char* out, size_t cap)
{
    if (!out || !cap) return 0;
    char base[4096];
    hp_base_trim(app_base, base, sizeof(base));
    hp_join(base, "packages", out, cap);
    return 1;
}

static int hp_ieq_ascii(const char* a, const char* b)
{
    if (!a || !b) return 0;
    while (*a && *b)
    {
        char ca = *a, cb = *b;
        if (ca >= 'A' && ca <= 'Z') ca = (char)(ca + 32);
        if (cb >= 'A' && cb <= 'Z') cb = (char)(cb + 32);
        if (ca != cb) return 0;
        a++; b++;
    }
    return *a == *b;
}

/* PackagesSearchPath: [local, cache] oppure solo [cache] se i percorsi normalizzati coincidono
 * (parità GmbiPaths.PackagesSearchPath). Ritorna il numero di voci, separate da '\n'. */
int gmb_paths_host_packages_search(char* out, size_t cap)
{
    if (!out || !cap) return 0;
    out[0] = '\0';
    char local[4096], cache[4096], nl[4096], nc[4096];
    if (!gmb_paths_host_local_packages_dir(g_host_base, local, sizeof(local))) return 0;
    if (!gmb_paths_host_packages_dir(cache, sizeof(cache))) return 0;
    hp_norm(local, nl, sizeof(nl));
    hp_norm(cache, nc, sizeof(nc));
    if (hp_ieq_ascii(nl, nc))
    {
        snprintf(out, cap, "%s", cache);
        return 1;
    }
    snprintf(out, cap, "%s\n%s", local, cache);
    return 2;
}

int gmb_paths_host_libs_dir(char* out, size_t cap)
{
    if (!out || !cap) return 0;
    out[0] = '\0';
    char root[4096];
    if (!gmb_paths_repo_root(root, sizeof(root))) root[0] = '\0';
    char raw[4096];
    if (gmb_paths_raw("libsDir", raw, sizeof(raw)) && !hp_all_space(raw))
    {
        char exp[4096];
        gmb_paths_host_expand(raw, exp, sizeof(exp));
        if (!hp_all_space(exp) && exp[0])
        {
            if (hp_is_rooted(exp)) { snprintf(out, cap, "%s", exp); return 1; }
            hp_join(root, exp, out, cap);
            return 1;
        }
    }
    gmb_paths_libs_cache_dir(out, cap);
    return 1;
}

int gmb_paths_host_libs_cache_dir_for(const char* rid, char* out, size_t cap)
{
    if (!out || !cap) return 0;
    out[0] = '\0';
    char root[4096];
    gmb_paths_libs_cache_dir(root, sizeof(root));
    hp_join(root, rid ? rid : "", out, cap);
    return out[0] ? 1 : 0;
}

int gmb_paths_host_abi_dir(char* out, size_t cap)
{
    if (!out || !cap) return 0;
    out[0] = '\0';
    char raw[4096];
    if (!gmb_paths_raw("abiDir", raw, sizeof(raw)) || hp_all_space(raw)) return 0;
    gmb_paths_host_expand(raw, out, cap);
    return out[0] ? 1 : 0;
}

int gmb_paths_host_component_dir(const char* comp, const char* rid, char* out, size_t cap)
{
    if (!out || !cap) return 0;
    out[0] = '\0';
    char libs[4096];
    gmb_paths_host_libs_dir(libs, sizeof(libs));
    char tmp[4096];
    hp_join(libs, comp ? comp : "", tmp, sizeof(tmp));
    hp_join(tmp, rid ? rid : "", out, cap);
    return 1;
}

static void hp_expand_env(const char* in, char* out, size_t cap)
{
    size_t o = 0;
    const char* p = in;
    while (*p && o + 1 < cap)
    {
        if (*p == '%')
        {
            const char* end = strchr(p + 1, '%');
            if (end && end > p + 1)
            {
                size_t nl = (size_t)(end - p - 1);
                char name[256];
                if (nl < sizeof(name))
                {
                    memcpy(name, p + 1, nl);
                    name[nl] = '\0';
                    const char* val = getenv(name);
                    if (val)
                    {
                        size_t vl = strlen(val);
                        if (o + vl < cap) { memcpy(out + o, val, vl); o += vl; }
                        p = end + 1;
                        continue;
                    }
                }
            }
        }
        out[o++] = *p++;
    }
    out[o] = '\0';
}

int gmb_paths_host_expand(const char* path, char* out, size_t cap)
{
    if (!out || !cap) return 0;
    out[0] = '\0';
    if (!path) return 0;
    if (hp_all_space(path)) { snprintf(out, cap, "%s", path); return 1; }
    char trimmed[4096];
    snprintf(trimmed, sizeof(trimmed), "%s", path);
    size_t n = strlen(trimmed);
    while (n > 0 && (trimmed[n - 1] == ' ' || trimmed[n - 1] == '\t' || trimmed[n - 1] == '\r' || trimmed[n - 1] == '\n')) trimmed[--n] = '\0';
    size_t s = 0;
    while (trimmed[s] == ' ' || trimmed[s] == '\t' || trimmed[s] == '\r' || trimmed[s] == '\n') s++;
    char* p = trimmed + s;
    if (!strcmp(p, "~"))
    {
        char home[2048];
        hp_home(home, sizeof(home));
        snprintf(out, cap, "%s", home);
        return 1;
    }
    if (p[0] == '~' && (p[1] == '/' || p[1] == '\\'))
    {
        char home[2048], comb[4096];
        hp_home(home, sizeof(home));
        hp_join(home, p + 2, comb, sizeof(comb));
        snprintf(out, cap, "%s", comb);
        return 1;
    }
    hp_expand_env(p, out, cap);
    return 1;
}

int gmb_paths_host_home_root(char* out, size_t cap)
{
    if (!out || !cap) return 0;
    char home[2048];
    hp_home(home, sizeof(home));
    hp_join(home, ".gmbasic", out, cap);
    return 1;
}
