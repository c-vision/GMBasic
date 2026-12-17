/* ============================================================================
 * gmb_libs_abi.c — estrazione entry ZIP singola e alias linker per LibsResolver.
 * ============================================================================ */
#include "gmb_libs_abi.h"
#include "gmb_compress.h"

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
