/* ============================================================================
 * gmb_fs_abi.c — operazioni filesystem di CommonLib.FileSystemUtils sul
 * runtime C condiviso.
 * ============================================================================ */
#include "gmb_fs_abi.h"
#include "gmb_runtime.h"
#include "gmb_fsutil.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <dirent.h>
#include "gmb_compat_win.h"

#if defined(_WIN32) || defined(_WIN64)
#  include <direct.h>
#  include <windows.h>
#else
#  include <unistd.h>
#  include <strings.h>
#endif

static int fs_all_space(const char* s)
{
    if (!s) return 1;
    for (const char* p = s; *p; p++)
        if (*p != ' ' && *p != '\t' && *p != '\r' && *p != '\n' && *p != '\v' && *p != '\f') return 0;
    return 1;
}

static void fs_join(const char* a, const char* b, char* out, size_t cap)
{
    if (!out || !cap) return;
    if (!a || !*a) { snprintf(out, cap, "%s", b ? b : ""); return; }
    if (b && b[0] == '/') { snprintf(out, cap, "%s", b); return; }
#if defined(_WIN32) || defined(_WIN64)
    if (b && b[0] == '\\') { snprintf(out, cap, "%s", b); return; }
#endif
    size_t al = strlen(a);
    while (al > 1 && (a[al - 1] == '/' || a[al - 1] == '\\')) al--;
    if (b && *b) snprintf(out, cap, "%.*s/%s", (int)al, a, b);
    else snprintf(out, cap, "%.*s", (int)al, a);
}

static void fs_dirname(const char* in, char* out, size_t cap)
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

static int fs_isdir(const char* p)
{
    struct stat st;
    return p && *p && stat(p, &st) == 0 && S_ISDIR(st.st_mode);
}

static int fs_isfile(const char* p)
{
    struct stat st;
    return p && *p && stat(p, &st) == 0 && S_ISREG(st.st_mode);
}

/* 0 ok, 2 errore */
static int fs_rmtree_err(const char* path)
{
    struct stat st;
    if (lstat(path, &st) != 0) return 2;
    if (!S_ISDIR(st.st_mode)) return remove(path) == 0 ? 0 : 2;
    DIR* d = opendir(path);
    if (!d) return 2;
    int rc = 0;
    struct dirent* e;
    while ((e = readdir(d)) != NULL)
    {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char child[4096];
        snprintf(child, sizeof(child), "%s/%s", path, e->d_name);
        if (fs_rmtree_err(child) != 0) rc = 2;
    }
    closedir(d);
#if defined(_WIN32) || defined(_WIN64)
    if (_rmdir(path) != 0) rc = 2;
#else
    if (rmdir(path) != 0) rc = 2;
#endif
    return rc;
}

static int fs_copy_one(const char* src, const char* dst)
{
    FILE* fi = fopen(src, "rb");
    if (!fi) return 2;
    FILE* fo = fopen(dst, "wb");
    if (!fo) { fclose(fi); return 2; }
    char buf[8192];
    size_t n;
    int rc = 0;
    while ((n = fread(buf, 1, sizeof(buf), fi)) > 0)
    {
        if (fwrite(buf, 1, n, fo) != n) { rc = 2; break; }
    }
    if (ferror(fi)) rc = 2;
    fclose(fi);
    if (fclose(fo) != 0) rc = 2;
    return rc;
}

int gmb_fsabi_normalize(const char* path, char* out, size_t cap)
{
    if (!out || !cap) return 0;
    out[0] = '\0';
    if (fs_all_space(path)) return 1;
#if defined(_WIN32) || defined(_WIN64)
    char full[4096];
    if (_fullpath(full, path, sizeof(full))) snprintf(out, cap, "%s", full);
    else snprintf(out, cap, "%s", path);
    for (char* p = out; *p; p++) if (*p == '/') *p = '\\';
    return 1;
#else
    gmb_string_t in = gmb_string_alloc(path);
    gmb_string_t norm = gmb_fs_normalize_path(in);
    if (norm.data) snprintf(out, cap, "%s", norm.data);
    free(norm.data);
    free(in.data);
    return 1;
#endif
}

int gmb_fsabi_resolve_file(const char* fileName, const char* default_dir,
                           const char* search_joined, char* out, size_t cap)
{
    if (!out || !cap) return 0;
    out[0] = '\0';
    if (fs_all_space(fileName)) return 1;
#if defined(_WIN32) || defined(_WIN64)
    int rooted = fileName[0] == '/' || fileName[0] == '\\' ||
        (((fileName[0] >= 'A' && fileName[0] <= 'Z') || (fileName[0] >= 'a' && fileName[0] <= 'z')) && fileName[1] == ':');
#else
    int rooted = fileName[0] == '/';
#endif
    if (rooted) { snprintf(out, cap, "%s", fileName); return 1; }
    char full[4096];
    fs_join(default_dir ? default_dir : "", fileName, full, sizeof(full));
    if (fs_isfile(full)) { snprintf(out, cap, "%s", full); return 1; }
    if (search_joined && *search_joined)
    {
        const char* p = search_joined;
        while (*p)
        {
            const char* end = strchr(p, '\n');
            size_t len = end ? (size_t)(end - p) : strlen(p);
            char sp[4096];
            if (len >= sizeof(sp)) len = sizeof(sp) - 1;
            memcpy(sp, p, len);
            sp[len] = '\0';
            fs_join(sp, fileName, full, sizeof(full));
            if (fs_isfile(full)) { snprintf(out, cap, "%s", full); return 1; }
            if (!end) break;
            p = end + 1;
        }
    }
    fs_join(default_dir ? default_dir : "", fileName, full, sizeof(full));
    snprintf(out, cap, "%s", full);
    return 1;
}

int gmb_fsabi_cwd(char* out, size_t cap)
{
    if (!out || !cap) return 0;
#if defined(_WIN32) || defined(_WIN64)
    if (!_getcwd(out, (int)cap)) out[0] = '\0';
#else
    if (!getcwd(out, cap)) out[0] = '\0';
#endif
    return out[0] ? 1 : 0;
}

int gmb_fsabi_set_cwd(const char* path)
{
    if (!path || !*path || !fs_isdir(path)) return 0;
#if defined(_WIN32) || defined(_WIN64)
    return _chdir(path) == 0 ? 1 : 0;
#else
    return chdir(path) == 0 ? 1 : 0;
#endif
}

int gmb_fsabi_project_path(const char* app_path, char* out, size_t cap)
{
    if (!out || !cap) return 0;
    out[0] = '\0';
    if (!app_path || !*app_path) return 0;
    char app[4096];
    snprintf(app, sizeof(app), "%s", app_path);
    size_t n = strlen(app);
    while (n > 1 && (app[n - 1] == '/' || app[n - 1] == '\\')) app[--n] = '\0';
    const char* binmark = "/bin/";
#if defined(_WIN32) || defined(_WIN64)
    binmark = "\\bin\\";
#endif
    if (!strstr(app, binmark)) { snprintf(out, cap, "%s", app); return 1; }
    char p1[4096], p2[4096], p3[4096];
    fs_dirname(app, p1, sizeof(p1));
    fs_dirname(p1, p2, sizeof(p2));
    fs_dirname(p2, p3, sizeof(p3));
    if (p3[0] && fs_isdir(p3)) snprintf(out, cap, "%s", p3);
    else snprintf(out, cap, "%s", app);
    return 1;
}

static int fs_name_matches(const char* name)
{
    size_t n = strlen(name);
    const char* ext[2] = { ".csproj", ".sln" };
    for (int k = 0; k < 2; k++)
    {
        size_t el = strlen(ext[k]);
        if (n >= el && !strcmp(name + n - el, ext[k])) return 1;
    }
    return 0;
}

int gmb_fsabi_source_project_root(const char* start_dir, char* out, size_t cap)
{
    if (!out || !cap) return 0;
    out[0] = '\0';
    if (!start_dir || !*start_dir) return 0;
    char cur[4096];
    snprintf(cur, sizeof(cur), "%s", start_dir);
    size_t n = strlen(cur);
    while (n > 1 && (cur[n - 1] == '/' || cur[n - 1] == '\\')) cur[--n] = '\0';
    while (cur[0])
    {
        DIR* d = opendir(cur);
        if (d)
        {
            int found = 0;
            struct dirent* e;
            while ((e = readdir(d)) != NULL)
            {
                if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
                if (fs_name_matches(e->d_name)) { found = 1; break; }
            }
            closedir(d);
            if (found) { snprintf(out, cap, "%s", cur); return 1; }
        }
        char parent[4096];
        fs_dirname(cur, parent, sizeof(parent));
        if (!parent[0] || !strcmp(parent, cur)) break;
        snprintf(cur, sizeof(cur), "%s", parent);
    }
    snprintf(out, cap, "%s", start_dir);
    return 1;
}

int gmb_fsabi_delete_dir(const char* path, int recursive)
{
    if (!path || !*path || !fs_isdir(path)) return 1;
    if (recursive) return fs_rmtree_err(path);
#if defined(_WIN32) || defined(_WIN64)
    return _rmdir(path) == 0 ? 0 : 2;
#else
    return rmdir(path) == 0 ? 0 : 2;
#endif
}

int gmb_fsabi_move_dir(const char* src, const char* dst)
{
    if (!src || !dst || !*src || !*dst) return 1;
    if (!fs_isdir(src)) return 1;
    return rename(src, dst) == 0 ? 0 : 2;
}

static int fs_copy_dir_rec(const char* src, const char* dst, int copy_subdirs, int overwrite)
{
    if (!gmb_fs_mkdir_p(dst)) return 2;
    DIR* d = opendir(src);
    if (!d) return 2;
    int rc = 0;
    struct dirent* e;
    while ((e = readdir(d)) != NULL && rc == 0)
    {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char s[4096], t[4096];
        snprintf(s, sizeof(s), "%s/%s", src, e->d_name);
        snprintf(t, sizeof(t), "%s/%s", dst, e->d_name);
        struct stat st;
        if (stat(s, &st) != 0) { rc = 2; break; }
        if (S_ISDIR(st.st_mode))
        {
            if (copy_subdirs) rc = fs_copy_dir_rec(s, t, copy_subdirs, overwrite);
        }
        else
        {
            if (!overwrite && fs_isfile(t)) { rc = 3; break; }
            rc = fs_copy_one(s, t);
        }
    }
    closedir(d);
    return rc;
}

int gmb_fsabi_copy_dir(const char* src, const char* dst, int copy_subdirs, int overwrite)
{
    if (!src || !dst || !*src || !*dst) return 1;
    if (!fs_isdir(src)) return 1;
    return fs_copy_dir_rec(src, dst, copy_subdirs ? 1 : 0, overwrite ? 1 : 0);
}

static long long fs_dir_size_rec(const char* path, int recursive)
{
    DIR* d = opendir(path);
    if (!d) return 0;
    long long total = 0;
    struct dirent* e;
    while ((e = readdir(d)) != NULL)
    {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char child[4096];
        snprintf(child, sizeof(child), "%s/%s", path, e->d_name);
        struct stat st;
        if (stat(child, &st) != 0) continue;
        if (S_ISDIR(st.st_mode))
        {
            if (recursive) total += fs_dir_size_rec(child, recursive);
        }
        else total += (long long)st.st_size;
    }
    closedir(d);
    return total;
}

long long gmb_fsabi_dir_size(const char* path, int recursive)
{
    if (!path || !*path || !fs_isdir(path)) return 0;
    return fs_dir_size_rec(path, recursive ? 1 : 0);
}

int gmb_fsabi_delete_file(const char* path)
{
    if (!path || !*path || !fs_isfile(path)) return 1;
    return remove(path) == 0 ? 0 : 2;
}

int gmb_fsabi_move_file(const char* src, const char* dst)
{
    if (!src || !dst || !*src || !*dst) return 1;
    if (!fs_isfile(src)) return 1;
#if defined(_WIN32) || defined(_WIN64)
    if (!MoveFileExA(src, dst, MOVEFILE_REPLACE_EXISTING)) return 2;
    return 0;
#else
    return rename(src, dst) == 0 ? 0 : 2;
#endif
}

int gmb_fsabi_copy_file(const char* src, const char* dst, int overwrite)
{
    if (!src || !dst || !*src || !*dst) return 1;
    if (!fs_isfile(src)) return 1;
    if (!overwrite && (fs_isfile(dst) || fs_isdir(dst))) return 3;
    return fs_copy_one(src, dst);
}

int gmb_fsabi_count_lines(const char* path)
{
    if (!path || !*path || !fs_isfile(path)) return 0;
    FILE* f = fopen(path, "rb");
    if (!f) return 0;
    int lines = 0;
    int last = 0;
    int any = 0;
    int prev_cr = 0;
    int c;
    while ((c = fgetc(f)) != EOF)
    {
        any = 1;
        if (c == '\n')
        {
            if (!prev_cr) lines++;
            prev_cr = 0;
        }
        else if (c == '\r')
        {
            lines++;
            prev_cr = 1;
        }
        else prev_cr = 0;
        last = c;
    }
    fclose(f);
    if (any && last != '\n' && last != '\r') lines++;
    return lines;
}

long long gmb_fsabi_file_size(const char* path)
{
    struct stat st;
    if (!path || !*path || stat(path, &st) != 0 || !S_ISREG(st.st_mode)) return 0;
    return (long long)st.st_size;
}

int gmb_fsabi_file_exists(const char* path) { return fs_isfile(path); }
int gmb_fsabi_dir_exists(const char* path) { return fs_isdir(path); }

int gmb_fsabi_create_empty_file(const char* path)
{
    if (!path || !*path) return 2;
    char dir[4096];
    fs_dirname(path, dir, sizeof(dir));
    if (dir[0] && !fs_isdir(dir))
    {
        if (!gmb_fs_mkdir_p(dir)) return 2;
    }
    FILE* f = fopen(path, "wb");
    if (!f) return 2;
    fclose(f);
    return 0;
}

int gmb_fsabi_mkdir_p(const char* path)
{
    if (!path || !*path) return 0;
    return gmb_fs_mkdir_p(path) ? 1 : 0;
}

static int fs_is_sep(char c)
{
#if defined(_WIN32) || defined(_WIN64)
    return c == '/' || c == '\\';
#else
    return c == '/';
#endif
}

/* Parità System.IO.Path.GetDirectoryName (ritorna 1 se la directory non è vuota). */
static int fs_path_dirname_net(const char* path, char* out, size_t cap)
{
    if (!out || !cap) return 0;
    out[0] = '\0';
    if (!path || !*path) return 0;
    size_t n = strlen(path);
    if (fs_is_sep(path[n - 1]))
    {
        size_t e = n;
        while (e > 0 && fs_is_sep(path[e - 1])) e--;
        if (e == 0)
        {
            if (n == 1) return 0;
            snprintf(out, cap, "%c", path[0]);
            return 1;
        }
        snprintf(out, cap, "%.*s", (int)e, path);
        return 1;
    }
    size_t i = n;
    while (i > 0 && !fs_is_sep(path[i - 1])) i--;
    if (i == 0) return 0;
    size_t cut = i - 1;
    while (cut > 0 && fs_is_sep(path[cut - 1])) cut--;
    if (cut == 0) { snprintf(out, cap, "%c", path[0]); return 1; }
    snprintf(out, cap, "%.*s", (int)cut, path);
    return 1;
}

int gmb_fsabi_trim_trailing_seps(const char* path, char* out, size_t cap)
{
    if (!out || !cap) return 0;
    out[0] = '\0';
    if (!path) return 0;
    size_t n = strlen(path);
    while (n > 0 && fs_is_sep(path[n - 1])) n--;
    snprintf(out, cap, "%.*s", (int)n, path);
    return 1;
}

int gmb_fsabi_path_dirname(const char* path, char* out, size_t cap)
{
    return fs_path_dirname_net(path, out, cap);
}

int gmb_fsabi_path_parent_of_file_dir(const char* path, char* out, size_t cap)
{
    if (!out || !cap) return 1;
    out[0] = '\0';
    if (fs_all_space(path)) return 1;
    char dir[4096];
    if (!fs_path_dirname_net(path, dir, sizeof(dir)) || fs_all_space(dir)) return 2;
    char parent[4096];
    if (!fs_path_dirname_net(dir, parent, sizeof(parent)) || fs_all_space(parent)) return 3;
    snprintf(out, cap, "%s", parent);
    return 0;
}

int gmb_fsabi_path_extension(const char* path, char* out, size_t cap)
{
    if (!out || !cap) return 0;
    out[0] = '\0';
    if (!path || !*path) return 0;
    size_t n = strlen(path);
    if (fs_is_sep(path[n - 1])) return 0;
    size_t start = n;
    while (start > 0 && !fs_is_sep(path[start - 1])) start--;
    const char* base = path + start;
    size_t blen = n - start;
    if (blen == 0) return 0;
    size_t dot = blen;
    for (size_t i = blen; i > 0; i--)
        if (base[i - 1] == '.') { dot = i - 1; break; }
    if (dot == blen || dot + 1 == blen) return 0;
    snprintf(out, cap, "%s", base + dot);
    return 1;
}

int gmb_fsabi_path_filename(const char* path, char* out, size_t cap)
{
    if (!out || !cap) return 0;
    out[0] = '\0';
    if (!path || !*path) return 0;
    size_t n = strlen(path);
    if (fs_is_sep(path[n - 1])) return 0;
    size_t start = n;
    while (start > 0 && !fs_is_sep(path[start - 1])) start--;
    snprintf(out, cap, "%s", path + start);
    return 1;
}

int gmb_fsabi_path_filename_noext(const char* path, char* out, size_t cap)
{
    if (!out || !cap) return 0;
    out[0] = '\0';
    if (!path || !*path) return 0;
    size_t n = strlen(path);
    if (fs_is_sep(path[n - 1])) return 0;
    size_t start = n;
    while (start > 0 && !fs_is_sep(path[start - 1])) start--;
    const char* base = path + start;
    size_t blen = n - start;
    if (blen == 0) return 0;
    size_t dot = blen;
    for (size_t i = blen; i > 0; i--)
        if (base[i - 1] == '.') { dot = i - 1; break; }
    size_t len = dot;
    snprintf(out, cap, "%.*s", (int)len, base);
    return 1;
}

int gmb_fsabi_path_change_extension(const char* path, const char* ext, char* out, size_t cap)
{
    if (!out || !cap) return 0;
    out[0] = '\0';
    if (!path || !*path) return 0;
    size_t n = strlen(path);
    size_t cut = n;
    for (size_t i = n; i > 0; i--)
    {
        char c = path[i - 1];
        if (fs_is_sep(c)) break;
        if (c == '.') { cut = i - 1; break; }
    }
    if (!ext)
        snprintf(out, cap, "%.*s", (int)cut, path);
    else
        snprintf(out, cap, "%.*s%s%s", (int)cut, path, ext[0] == '.' ? "" : ".", ext);
    return 1;
}

int gmb_fsabi_path_is_rooted(const char* path)
{
    if (!path || !*path) return 0;
    if (fs_is_sep(path[0])) return 1;
#if defined(_WIN32) || defined(_WIN64)
    if (((path[0] >= 'A' && path[0] <= 'Z') || (path[0] >= 'a' && path[0] <= 'z')) && path[1] == ':')
        return 1;
#endif
    return 0;
}

int gmb_fsabi_relative_path(const char* relative_to, const char* path, char* out, size_t cap)
{
    if (!out || !cap) return 0;
    out[0] = '\0';
    gmb_string_t a_in = gmb_string_alloc(relative_to ? relative_to : "");
    gmb_string_t a_norm = gmb_fs_normalize_path(a_in);
    gmb_string_t b_in = gmb_string_alloc(path ? path : "");
    gmb_string_t b_norm = gmb_fs_normalize_path(b_in);
    char abuf[2048], bbuf[2048];
    snprintf(abuf, sizeof(abuf), "%s", a_norm.data ? a_norm.data : "/");
    snprintf(bbuf, sizeof(bbuf), "%s", b_norm.data ? b_norm.data : "/");
    free(a_norm.data); free(a_in.data);
    free(b_norm.data); free(b_in.data);

    char* as[256]; char* bs[256];
    int an = 0, bn = 0;
    char* save = NULL;
    for (char* tok = strtok_r(abuf, "/", &save); tok && an < 256; tok = strtok_r(NULL, "/", &save))
        as[an++] = tok;
    save = NULL;
    for (char* tok = strtok_r(bbuf, "/", &save); tok && bn < 256; tok = strtok_r(NULL, "/", &save))
        bs[bn++] = tok;

    int common = 0;
    while (common < an && common < bn && strcmp(as[common], bs[common]) == 0) common++;
    size_t o = 0;
    for (int i = common; i < an; i++)
    {
        if (o > 0 && o < cap) out[o++] = '/';
        if (o + 3 > cap) break;
        out[o++] = '.'; out[o++] = '.'; out[o] = '\0';
    }
    for (int i = common; i < bn; i++)
    {
        if (o > 0 && o < cap) out[o++] = '/';
        size_t l = strlen(bs[i]);
        if (o + l + 1 > cap) break;
        memcpy(out + o, bs[i], l); o += l; out[o] = '\0';
    }
    if (o == 0) snprintf(out, cap, ".");
    return 1;
}

int gmb_fsabi_path_combine_joined(const char* joined, char* out, size_t cap)
{
    if (!out || !cap) return 0;
    out[0] = '\0';
    if (!joined || !*joined) return 1;
    const char* p = joined;
    while (*p)
    {
        const char* end = strchr(p, '\n');
        size_t len = end ? (size_t)(end - p) : strlen(p);
        if (len > 0)
        {
            char seg[4096];
            if (len >= sizeof(seg)) len = sizeof(seg) - 1;
            memcpy(seg, p, len);
            seg[len] = '\0';
            size_t olen = strlen(out);
            if (gmb_fsabi_path_is_rooted(seg))
                snprintf(out, cap, "%s", seg);
            else
            {
                size_t slen = strlen(seg);
                if (slen > 0)
                {
                    if (olen == 0) snprintf(out, cap, "%s", seg);
                    else if (olen < cap)
                    {
                        int outSep = fs_is_sep(out[olen - 1]);
                        int segSep = fs_is_sep(seg[0]);
#if defined(_WIN32) || defined(_WIN64)
                        const char* sep = "\\";
#else
                        const char* sep = "/";
#endif
                        snprintf(out + olen, cap - olen, "%s%s", (outSep || segSep) ? "" : sep, seg);
                    }
                }
            }
        }
        if (!end) break;
        p = end + 1;
    }
    return 1;
}

int gmb_fsabi_path_join(const char* a, const char* b, char* out, size_t cap)
{
    if (!out || !cap) return 0;
    out[0] = '\0';
    char joined[8192];
    snprintf(joined, sizeof(joined), "%s\n%s", a ? a : "", b ? b : "");
    return gmb_fsabi_path_combine_joined(joined, out, cap);
}

static int fs_glob_match(const char* name, const char* pat)
{
    while (*pat)
    {
        if (*pat == '*')
        {
            while (*pat == '*') pat++;
            if (!*pat) return 1;
            while (*name)
            {
                if (fs_glob_match(name, pat)) return 1;
                name++;
            }
            return 0;
        }
        if (!*name) return 0;
        if (*pat != '?')
        {
#if defined(_WIN32) || defined(_WIN64)
            char a = *pat, b = *name;
            if (a >= 'A' && a <= 'Z') a = (char)(a + 32);
            if (b >= 'A' && b <= 'Z') b = (char)(b + 32);
            if (a != b) return 0;
#else
            if (*pat != *name) return 0;
#endif
        }
        pat++;
        name++;
    }
    return *name == '\0';
}

typedef struct { char** items; int count; int cap; int ok; } fs_list_t;

static int fs_list_add_n(fs_list_t* l, const char* s, size_t len)
{
    if (!l || !l->ok) return 0;
    if (l->count >= l->cap)
    {
        int nc = l->cap ? l->cap * 2 : 16;
        char** ni = (char**)realloc(l->items, (size_t)nc * sizeof(char*));
        if (!ni) { l->ok = 0; return 0; }
        l->items = ni;
        l->cap = nc;
    }
    char* copy = (char*)malloc(len + 1);
    if (!copy) { l->ok = 0; return 0; }
    if (len) memcpy(copy, s, len);
    copy[len] = '\0';
    l->items[l->count++] = copy;
    return 1;
}

static void fs_list_add(fs_list_t* l, const char* path)
{
    fs_list_add_n(l, path ? path : "", path ? strlen(path) : 0);
}

static void fs_list_walk(const char* dir, const char* pattern, int kind, int recursive, fs_list_t* out)
{
    DIR* d = opendir(dir);
    if (!d) return;
    struct dirent* e;
    while ((e = readdir(d)) != NULL)
    {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char full[4096];
        fs_join(dir, e->d_name, full, sizeof(full));
        struct stat st;
        if (stat(full, &st) != 0) continue;
        int is_dir = S_ISDIR(st.st_mode) ? 1 : 0;
        int is_file = S_ISREG(st.st_mode) ? 1 : 0;
        int want = (kind == 0 && is_file) || (kind == 1 && is_dir) || (kind == 2 && (is_file || is_dir));
        if (want && fs_glob_match(e->d_name, pattern)) fs_list_add(out, full);
        if (recursive && is_dir)
        {
            struct stat lst;
            int is_link = lstat(full, &lst) == 0 && S_ISLNK(lst.st_mode);
            if (!is_link) fs_list_walk(full, pattern, kind, recursive, out);
        }
        if (!out->ok) break;
    }
    closedir(d);
}

int gmb_fsabi_list_dir(const char* dir, const char* pattern, int kind, int recursive,
                       char*** out_items, int* out_count)
{
    if (out_items) *out_items = NULL;
    if (out_count) *out_count = 0;
    if (!dir || !*dir || !out_items || !out_count || kind < 0 || kind > 2) return 0;
    fs_list_t l;
    memset(&l, 0, sizeof(l));
    l.ok = 1;
    const char* pat = (pattern && *pattern) ? pattern : "*";
    fs_list_walk(dir, pat, kind, recursive != 0, &l);
    if (!l.ok)
    {
        if (l.items)
        {
            for (int i = 0; i < l.count; i++) free(l.items[i]);
            free(l.items);
        }
        return 0;
    }
    *out_items = l.items;
    *out_count = l.count;
    return 1;
}

static int fs_list_has(const fs_list_t* l, const char* s) {
    for (int i = 0; i < l->count; i++) if (!strcmp(l->items[i], s)) return 1;
    return 0;
}
int gmb_fsabi_list_dir_multi(const char* dir, const char* const* patterns, int n,
                             int kind, int recursive, char*** out_items, int* out_count)
{
    if (out_items) *out_items = NULL;
    if (out_count) *out_count = 0;
    if (!dir || !*dir || !patterns || n <= 0 || !out_items || !out_count || kind < 0 || kind > 2) return 0;
    fs_list_t out; memset(&out, 0, sizeof(out)); out.ok = 1;
    for (int p = 0; p < n && out.ok; p++) {
        fs_list_t tmp; memset(&tmp, 0, sizeof(tmp)); tmp.ok = 1;
        const char* pat = (patterns[p] && *patterns[p]) ? patterns[p] : "*";
        fs_list_walk(dir, pat, kind, recursive != 0, &tmp);
        if (!tmp.ok) out.ok = 0;
        for (int i = 0; i < tmp.count; i++) {
            if (out.ok && !fs_list_has(&out, tmp.items[i])) fs_list_add(&out, tmp.items[i]);
            free(tmp.items[i]);
        }
        free(tmp.items);
    }
    if (!out.ok) {
        for (int i = 0; i < out.count; i++) free(out.items[i]);
        free(out.items);
        return 0;
    }
    *out_items = out.items;
    *out_count = out.count;
    return 1;
}

void gmb_fsabi_free_list(char** items, int count)
{
    if (!items) return;
    for (int i = 0; i < count; i++) free(items[i]);
    free(items);
}

int gmb_fsabi_read_all(const char* path, unsigned char** out_data, size_t* out_len)
{
    if (out_data) *out_data = NULL;
    if (out_len) *out_len = 0;
    if (!path || !*path || !out_data || !out_len) return 0;
    FILE* f = fopen(path, "rb");
    if (!f) return 2;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return 0; }
    long sz = ftell(f);
    if (sz < 0 || fseek(f, 0, SEEK_SET) != 0) { fclose(f); return 0; }
    unsigned char* buf = NULL;
    if (sz > 0)
    {
        buf = (unsigned char*)malloc((size_t)sz);
        if (!buf) { fclose(f); return 0; }
        size_t rd = fread(buf, 1, (size_t)sz, f);
        if (rd != (size_t)sz || ferror(f)) { free(buf); fclose(f); return 0; }
    }
    fclose(f);
    *out_data = buf;
    *out_len = (size_t)sz;
    return 1;
}

int gmb_fsabi_read_all_text(const char* path, char** out_text, size_t* out_len)
{
    if (out_text) *out_text = NULL;
    if (out_len) *out_len = 0;
    if (!out_text) return 0;
    unsigned char* data = NULL;
    size_t len = 0;
    int rc = gmb_fsabi_read_all(path, &data, &len);
    if (rc != 1) return rc;
    size_t off = (len >= 3 && data[0] == 0xEF && data[1] == 0xBB && data[2] == 0xBF) ? 3 : 0;
    char* s = (char*)malloc(len - off + 1);
    if (!s) { free(data); return 0; }
    if (len > off) memcpy(s, data + off, len - off);
    s[len - off] = '\0';
    free(data);
    *out_text = s;
    if (out_len) *out_len = len - off;
    return 1;
}

int gmb_fsabi_write_all(const char* path, const unsigned char* data, size_t len, int append)
{
    if (!path || !*path || (!data && len > 0)) return 0;
    FILE* f = fopen(path, append ? "ab" : "wb");
    if (!f) return 0;
    size_t wr = len ? fwrite(data, 1, len, f) : 0;
    int ok = (wr == len && !ferror(f)) ? 1 : 0;
    if (fclose(f) != 0) ok = 0;
    return ok;
}

int gmb_fsabi_write_lines(const char* path, const char* const* items, int count, int append)
{
    if (!path || !*path || count < 0) return 0;
    FILE* f = fopen(path, append ? "ab" : "wb");
    if (!f) return 0;
#ifdef _WIN32
    static const char nl[] = "\r\n";
#else
    static const char nl[] = "\n";
#endif
    int ok = 1;
    for (int i = 0; i < count && ok; i++)
    {
        const char* s = items && items[i] ? items[i] : "";
        size_t n = strlen(s);
        if (n && fwrite(s, 1, n, f) != n) ok = 0;
        if (ok && fwrite(nl, 1, sizeof(nl) - 1, f) != sizeof(nl) - 1) ok = 0;
    }
    if (ferror(f)) ok = 0;
    if (fclose(f) != 0) ok = 0;
    return ok;
}

static FILE* fs_open_encoded(const char* path, const unsigned char* pre, size_t pre_len, int append, int* ok)
{
    *ok = 0;
    if (!path || !*path) return NULL;
    FILE* f = fopen(path, append ? "ab+" : "wb");
    if (!f) return NULL;
    int need = !append;
    if (append && fseek(f, 0, SEEK_END) == 0) need = ftell(f) == 0;
    if (need && pre_len && fwrite(pre, 1, pre_len, f) != pre_len) { fclose(f); return NULL; }
    *ok = 1;
    return f;
}

int gmb_fsabi_write_encoded_text(const char* path, const unsigned char* pre, size_t pre_len,
                                 const unsigned char* data, size_t len, int append)
{
    if (len > 0 && !data) return 0;
    int ok = 0;
    FILE* f = fs_open_encoded(path, pre, pre_len, append, &ok);
    if (!f) return 0;
    size_t wr = len ? fwrite(data, 1, len, f) : 0;
    if (wr != len || ferror(f)) ok = 0;
    if (fclose(f) != 0) ok = 0;
    return ok;
}

int gmb_fsabi_write_encoded_lines(const char* path, const unsigned char* pre, size_t pre_len,
                                  const unsigned char* nl, size_t nl_len,
                                  const unsigned char* const* lines, const size_t* lens,
                                  int count, int append)
{
    if (count < 0 || (count > 0 && (!lines || !lens)) || (nl_len > 0 && !nl)) return 0;
    int ok = 0;
    FILE* f = fs_open_encoded(path, pre, pre_len, append, &ok);
    if (!f) return 0;
    for (int i = 0; i < count && ok; i++)
    {
        size_t n = lens[i];
        if (n && (!lines[i] || fwrite(lines[i], 1, n, f) != n)) ok = 0;
        if (ok && nl_len && fwrite(nl, 1, nl_len, f) != nl_len) ok = 0;
    }
    if (ferror(f)) ok = 0;
    if (fclose(f) != 0) ok = 0;
    return ok;
}

int gmb_fsabi_read_lines(const char* path, char*** out_items, int* out_count)
{
    if (out_items) *out_items = NULL;
    if (out_count) *out_count = 0;
    if (!path || !*path || !out_items || !out_count) return 0;
    unsigned char* data = NULL;
    size_t rd = 0;
    int rc = gmb_fsabi_read_all(path, &data, &rd);
    if (rc != 1) return rc;
    int ok = gmb_file_split_lines_bytes(data, rd, 1, out_items, out_count);
    free(data);
    return ok ? 1 : 0;
}

int gmb_fsabi_same_path(const char* a, const char* b)
{
    if (!a || !b) return 0;
    char na[4096], nb[4096];
    gmb_fsabi_normalize(a, na, sizeof(na));
    gmb_fsabi_normalize(b, nb, sizeof(nb));
    if (!na[0] || !nb[0]) return 0;
#if defined(_WIN32) || defined(_WIN64)
    return _stricmp(na, nb) == 0 ? 1 : 0;
#else
    return strcasecmp(na, nb) == 0 ? 1 : 0;
#endif
}

int gmb_fsabi_temp_dir(char* out, size_t cap)
{
    if (!out || cap == 0) return 0;
    out[0] = '\0';
    char* d = gmb_path_temp_dir();
    if (!d) return 0;
    int ok = d[0] != '\0';
    if (ok) snprintf(out, cap, "%s", d);
    free(d);
    return ok && out[0] != '\0';
}

int gmb_fsabi_temp_file(char* out, size_t cap)
{
    if (!out || cap == 0) return 0;
    out[0] = '\0';
    char* p = gmb_path_temp_file();
    if (!p) return 0;
    int ok = p[0] != '\0';
    if (ok) snprintf(out, cap, "%s", p);
    free(p);
    return ok && out[0] != '\0';
}

int gmb_fsabi_file_time_ticks(const char* path, int which, long long* out_ticks)
{
    if (out_ticks) *out_ticks = 0;
    if (!path || !*path || !out_ticks || which < 0 || which > 2) return 0;
    struct stat st;
    if (stat(path, &st) != 0) return 0;
#if defined(_WIN32) || defined(_WIN64)
    time_t sec = which == 0 ? st.st_atime : which == 1 ? st.st_mtime : st.st_ctime;
    *out_ticks = (long long)sec * 10000000LL;
#elif defined(__APPLE__)
    struct timespec ts = which == 0 ? st.st_atimespec : which == 1 ? st.st_mtimespec : st.st_birthtimespec;
    *out_ticks = (long long)ts.tv_sec * 10000000LL + (long long)(ts.tv_nsec / 100);
#else
    struct timespec ts = which == 0 ? st.st_atim : which == 1 ? st.st_mtim : st.st_ctim;
    *out_ticks = (long long)ts.tv_sec * 10000000LL + (long long)(ts.tv_nsec / 100);
#endif
    return 1;
}

long long gmb_fsabi_read_slice(const char* path, long long start, long long count,
                               unsigned char* out, int out_cap)
{
    if (!path || !*path || count <= 0 || !out || out_cap <= 0) return -1;
    FILE* f = fopen(path, "rb");
    if (!f) return -2;
    if (start < 0) start = 0;
    if (start > 0 && fseek(f, (long)start, SEEK_SET) != 0) { fclose(f); return -1; }
    long long want = count < (long long)out_cap ? count : (long long)out_cap;
    size_t got = 0;
    while (got < (size_t)want)
    {
        size_t r = fread(out + got, 1, (size_t)want - got, f);
        if (r == 0) break;
        got += r;
    }
    fclose(f);
    return (long long)got;
}

int gmb_fsabi_write_if_changed(const char* dst, const char* content, size_t len)
{
    if (!dst || !*dst || (!content && len > 0)) return -1;
    if (fs_isfile(dst))
    {
        FILE* f = fopen(dst, "rb");
        if (f)
        {
            int same = 1;
            char buf[4096];
            size_t total = 0, n;
            while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
            {
                if (total + n > len || memcmp(buf, content + total, n) != 0) { same = 0; break; }
                total += n;
            }
            if (fclose(f) != 0) same = 0;
            if (same && total == len) return 0;
        }
    }
    char dir[4096];
    fs_dirname(dst, dir, sizeof(dir));
    if (dir[0] && !fs_isdir(dir))
    {
        if (!gmb_fs_mkdir_p(dir)) return -1;
    }
    FILE* out = fopen(dst, "wb");
    if (!out) return -1;
    size_t wr = len ? fwrite(content, 1, len, out) : 0;
    int rc = (wr == len) ? 1 : -1;
    if (fclose(out) != 0) rc = -1;
    return rc;
}

int gmb_fsabi_copy_if_newer(const char* src, const char* dst)
{
    if (!src || !*src || !dst || !*dst) return -1;
    struct stat ss;
    if (stat(src, &ss) != 0 || !S_ISREG(ss.st_mode)) return 0;
    char dir[4096];
    fs_dirname(dst, dir, sizeof(dir));
    if (dir[0] && !fs_isdir(dir))
    {
        if (!gmb_fs_mkdir_p(dir)) return -1;
    }
    struct stat ds;
    if (stat(dst, &ds) == 0)
    {
        if (!S_ISREG(ds.st_mode)) return -1;
        if (ds.st_size == ss.st_size && ds.st_mtime >= ss.st_mtime) return 0;
    }
    int rc = fs_copy_one(src, dst);
    return rc == 0 ? 1 : -1;
}

typedef struct { char* buf; size_t len, cap; int ok; } fs_paths_t;

static void fs_paths_append(fs_paths_t* p, const char* path)
{
    if (!p->ok) return;
    size_t n = strlen(path);
    if (p->len + n + 2 > p->cap)
    {
        size_t nc = p->cap ? p->cap * 2 : 1024;
        while (nc < p->len + n + 2) nc *= 2;
        char* nb = (char*)realloc(p->buf, nc);
        if (!nb) { p->ok = 0; return; }
        p->buf = nb; p->cap = nc;
    }
    memcpy(p->buf + p->len, path, n);
    p->len += n;
    p->buf[p->len++] = '\n';
    p->buf[p->len] = '\0';
}

static void fs_copy_tree_rec(const char* src, const char* dst, fs_paths_t* paths, int* count)
{
    DIR* d = opendir(src);
    if (!d) return;
    struct dirent* e;
    while ((e = readdir(d)) != NULL)
    {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char s[4096], t[4096];
        snprintf(s, sizeof(s), "%s/%s", src, e->d_name);
        snprintf(t, sizeof(t), "%s/%s", dst, e->d_name);
        struct stat st;
        if (stat(s, &st) != 0) continue;
        if (S_ISDIR(st.st_mode))
        {
            fs_copy_tree_rec(s, t, paths, count);
        }
        else if (S_ISREG(st.st_mode))
        {
            if (gmb_fsabi_copy_if_newer(s, t) == 1)
            {
                fs_paths_append(paths, t);
                (*count)++;
            }
        }
    }
    closedir(d);
}

char* gmb_fsabi_copy_tree_newer(const char* src_dir, const char* dst_dir)
{
    if (!src_dir || !*src_dir || !dst_dir || !*dst_dir || !fs_isdir(src_dir)) return NULL;
    fs_paths_t paths = {0};
    paths.ok = 1;
    int count = 0;
    fs_copy_tree_rec(src_dir, dst_dir, &paths, &count);
    if (!paths.buf) return strdup("");
    if (!paths.ok) { free(paths.buf); return NULL; }
    return paths.buf;
}

char* gmb_fsabi_copy_top_files_newer(const char* src_dir, const char* dst_dir)
{
    if (!src_dir || !*src_dir || !dst_dir || !*dst_dir || !fs_isdir(src_dir)) return NULL;
    fs_paths_t paths = {0};
    paths.ok = 1;
    DIR* d = opendir(src_dir);
    if (d)
    {
        struct dirent* e;
        while ((e = readdir(d)) != NULL)
        {
            if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
            char s[4096], t[4096];
            snprintf(s, sizeof(s), "%s/%s", src_dir, e->d_name);
            snprintf(t, sizeof(t), "%s/%s", dst_dir, e->d_name);
            struct stat st;
            if (stat(s, &st) != 0 || !S_ISREG(st.st_mode)) continue;
            if (gmb_fsabi_copy_if_newer(s, t) == 1) fs_paths_append(&paths, t);
        }
        closedir(d);
    }
    if (!paths.buf) return strdup("");
    if (!paths.ok) { free(paths.buf); return NULL; }
    return paths.buf;
}

void gmb_fsabi_free(void* p) { free(p); }
