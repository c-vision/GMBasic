/* ============================================================================
 * gmb_settings_abi.c — discovery percorsi settings per CommonLib.SettingsLoader.
 * ============================================================================ */
#include "gmb_settings_abi.h"
#include "gmb_fs_abi.h"

#include <stdio.h>
#include <string.h>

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
