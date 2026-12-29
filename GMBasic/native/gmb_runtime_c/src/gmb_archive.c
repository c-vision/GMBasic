/* ============================================================================
 * gmb_archive.c — download (gmb_fetch), estrazione ZIP/TAR/GZIP/TGZ condivisa.
 * Sorgente unica C dietro CommonLib.ArchiveFetcher (§0bis).
 * ============================================================================ */
#include "gmb_archive.h"
#include "gmb_compress.h"
#include "gmb_fetch.h"
#include "gmb_fsutil.h"
#include "gmb_runtime.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#if defined(_WIN32) || defined(_WIN64)
#include <direct.h>
#include <process.h>
#define ARCH_MKDIR(p) _mkdir(p)
#define ARCH_SEP '\\'
#define ARCH_GETPID() ((unsigned long)_getpid())
#else
#include <unistd.h>
#define ARCH_MKDIR(p) mkdir(p, 0755)
#define ARCH_SEP '/'
#define ARCH_GETPID() ((unsigned long)getpid())
#endif

#ifdef __has_include
#if __has_include(<zlib.h>)
#define GMB_ARCH_HAVE_ZLIB 1
#include <zlib.h>
#endif
#else
#include <zlib.h>
#define GMB_ARCH_HAVE_ZLIB 1
#endif

static int arch_ends_ci(const char* s, const char* suf)
{
    if (!s || !suf) return 0;
    size_t sl = strlen(s), fl = strlen(suf);
    if (fl > sl) return 0;
    return strncasecmp(s + sl - fl, suf, fl) == 0;
}

static const char* arch_base(const char* path)
{
    const char* b = path;
    for (const char* p = path; *p; p++)
        if (*p == '/' || *p == '\\') b = p + 1;
    return b;
}

static char* arch_dup(const char* s)
{
    if (!s) return NULL;
    size_t n = strlen(s);
    char* p = (char*)malloc(n + 1);
    if (p) memcpy(p, s, n + 1);
    return p;
}

static char* arch_join(const char* dir, const char* rel)
{
    size_t dl = strlen(dir), rl = strlen(rel);
    char* out = (char*)malloc(dl + rl + 2);
    if (!out) return NULL;
    memcpy(out, dir, dl);
    out[dl] = '/';
    memcpy(out + dl + 1, rel, rl + 1);
    return out;
}

static void arch_mkdir_p(const char* path)
{
    if (!path || !*path) return;
    size_t n = strlen(path);
    char* tmp = (char*)malloc(n + 1);
    if (!tmp) return;
    memcpy(tmp, path, n + 1);
    for (size_t i = 1; i < n; i++) {
        if (tmp[i] == '/' || tmp[i] == '\\') {
            char c = tmp[i];
            tmp[i] = '\0';
            ARCH_MKDIR(tmp);
            tmp[i] = c;
        }
    }
    ARCH_MKDIR(tmp);
    free(tmp);
}

static void arch_mkdir_parent(const char* full)
{
    char* tmp = arch_dup(full);
    if (!tmp) return;
    char* slash = NULL;
    for (char* p = tmp; *p; p++) if (*p == '/' || *p == '\\') slash = p;
    if (slash) { *slash = '\0'; arch_mkdir_p(tmp); }
    free(tmp);
}

int gmb_archive_download(const char* url, const char* dest_path,
                         gmb_archive_progress_fn progress, void* progress_user,
                         gmb_archive_cancel_fn cancel, void* cancel_user,
                         char* err, size_t errcap)
{
    if (err && errcap) err[0] = '\0';
    if (!url || !*url || !dest_path || !*dest_path) {
        if (err && errcap) snprintf(err, errcap, "argomenti download mancanti");
        return -1;
    }
    const gmb_fetch_transport* tr = gmb_fetch_transport_curl();
    if (!tr) {
        if (err && errcap) snprintf(err, errcap, "trasporto HTTP C non disponibile");
        return -1;
    }
    gmb_fetch_request req;
    memset(&req, 0, sizeof req);
    req.url = url;
    req.dest_path = dest_path;
    gmb_fetch_opts opts;
    gmb_fetch_opts_default(&opts);
    opts.quiet = 1;
    opts.progress = progress;
    opts.progress_user = progress_user;
    opts.cancel = cancel;
    opts.cancel_user = cancel_user;
    int rc = gmb_fetch_to_file(&req, &opts, tr, err, errcap);
    if (rc != GMB_FETCH_OK)
    {
        if (err && errcap && !err[0]) snprintf(err, errcap, "%s", "HTTP download failed");
        return -1;
    }
    return 0;
}

/* ---------------------------------------------------------------- stream */
typedef struct {
    FILE* f;
#ifdef GMB_ARCH_HAVE_ZLIB
    gzFile gz;
#endif
} arch_src_t;

static size_t arch_read(arch_src_t* s, void* buf, size_t n)
{
#ifdef GMB_ARCH_HAVE_ZLIB
    if (s->gz) {
        int r = gzread(s->gz, buf, (unsigned)n);
        return r > 0 ? (size_t)r : 0;
    }
#endif
    return s->f ? fread(buf, 1, n, s->f) : 0;
}

static int arch_read_exact(arch_src_t* s, void* buf, size_t n)
{
    unsigned char* p = (unsigned char*)buf;
    size_t got = 0;
    while (got < n) {
        size_t r = arch_read(s, p + got, n - got);
        if (r == 0) return 0;
        got += r;
    }
    return 1;
}

static int arch_skip(arch_src_t* s, unsigned long long n)
{
    unsigned char buf[8192];
    while (n > 0) {
        size_t chunk = n > sizeof buf ? sizeof buf : (size_t)n;
        if (!arch_read_exact(s, buf, chunk)) return 0;
        n -= chunk;
    }
    return 1;
}

/* ---------------------------------------------------------------- tar */
static unsigned long long tar_octal(const unsigned char* f, size_t n)
{
    unsigned long long v = 0;
    size_t i = 0;
    while (i < n && (f[i] == ' ' || f[i] == '\0')) i++;
    for (; i < n; i++) {
        if (f[i] < '0' || f[i] > '7') break;
        v = (v << 3) | (unsigned long long)(f[i] - '0');
    }
    return v;
}

static void tar_field(const unsigned char* f, size_t n, char* out, size_t cap)
{
    size_t l = 0;
    while (l < n && f[l]) l++;
    if (l >= cap) l = cap - 1;
    memcpy(out, f, l);
    out[l] = '\0';
}

static char* pax_lookup(const char* data, size_t len, const char* key)
{
    size_t klen = strlen(key);
    size_t i = 0;
    while (i < len) {
        size_t rec_len = 0;
        size_t j = i;
        while (j < len && isdigit((unsigned char)data[j])) { rec_len = rec_len * 10 + (size_t)(data[j] - '0'); j++; }
        if (rec_len == 0 || i + rec_len > len || j >= len || data[j] != ' ') return NULL;
        j++;
        const char* rec_end = data + i + rec_len;
        if ((size_t)(rec_end - data) > j + klen + 1 && strncmp(data + j, key, klen) == 0 && data[j + klen] == '=') {
            const char* vs = data + j + klen + 1;
            const char* ve = rec_end;
            while (ve > vs && (ve[-1] == '\n' || ve[-1] == '\r')) ve--;
            size_t vl = (size_t)(ve - vs);
            char* v = (char*)malloc(vl + 1);
            if (!v) return NULL;
            memcpy(v, vs, vl); v[vl] = '\0';
            return v;
        }
        i += rec_len;
    }
    return NULL;
}

static int tar_extract_src(arch_src_t* s, const char* dest_dir)
{
    unsigned char hdr[512];
    char* next_name = NULL;
    char* next_link = NULL;
    while (1) {
        if (!arch_read_exact(s, hdr, sizeof hdr)) break;
        int all_zero = 1;
        for (size_t i = 0; i < sizeof hdr; i++) if (hdr[i]) { all_zero = 0; break; }
        if (all_zero) break;
        unsigned long long size = tar_octal(hdr + 124, 12);
        char type = (char)hdr[156];
        if (type == 'L' || type == 'K') {
            size_t n = (size_t)size;
            char* buf = (char*)malloc(n + 1);
            if (!buf || !arch_read_exact(s, buf, n)) { free(buf); free(next_name); free(next_link); return -1; }
            buf[n] = '\0';
            size_t trimmed = n;
            while (trimmed > 0 && (buf[trimmed - 1] == '\n' || buf[trimmed - 1] == '\r')) buf[--trimmed] = '\0';
            if (type == 'L') { free(next_name); next_name = buf; }
            else { free(next_link); next_link = buf; }
            size_t pad = (size_t)((512 - (size % 512)) % 512);
            if (!arch_skip(s, pad)) { free(next_name); free(next_link); return -1; }
            continue;
        }
        if (type == 'x' || type == 'g') {
            size_t n = (size_t)size;
            char* buf = (char*)malloc(n + 1);
            if (!buf || !arch_read_exact(s, buf, n)) { free(buf); free(next_name); free(next_link); return -1; }
            buf[n] = '\0';
            if (type == 'x') {
                char* p = pax_lookup(buf, n, "path");
                if (p) { free(next_name); next_name = p; }
                char* lp = pax_lookup(buf, n, "linkpath");
                if (lp) { free(next_link); next_link = lp; }
            }
            free(buf);
            size_t pad = (size_t)((512 - (size % 512)) % 512);
            if (!arch_skip(s, pad)) { free(next_name); free(next_link); return -1; }
            continue;
        }
        char name[101] = {0}, prefix[156] = {0}, linkname[101] = {0};
        tar_field(hdr, 100, name, sizeof name);
        tar_field(hdr + 345, 155, prefix, sizeof prefix);
        tar_field(hdr + 157, 100, linkname, sizeof linkname);
        char assembled[512];
        if (prefix[0] && !next_name)
            snprintf(assembled, sizeof assembled, "%s/%s", prefix, name);
        else
            snprintf(assembled, sizeof assembled, "%s", name);
        const char* raw_name = next_name ? next_name : assembled;
        const char* raw_link = next_link ? next_link : linkname;

        char safe[1024];
        int safe_ok = gmb_zip_entry_safe(raw_name, safe, sizeof safe);
        char* full = safe_ok ? arch_join(dest_dir, safe) : NULL;
        size_t pad = (size_t)((512 - (size % 512)) % 512);

        int rc = 0;
        if (full && type == '5') {
            arch_mkdir_p(full);
            if (!arch_skip(s, (size_t)size + pad)) rc = -1;
        } else if (full && (type == '0' || type == '\0' || type == '7')) {
            arch_mkdir_parent(full);
            FILE* out = fopen(full, "wb");
            if (!out) rc = -1;
            else {
                unsigned char buf[65536];
                unsigned long long left = size;
                while (left > 0) {
                    size_t chunk = left > sizeof buf ? sizeof buf : (size_t)left;
                    if (!arch_read_exact(s, buf, chunk)) { rc = -1; break; }
                    if (fwrite(buf, 1, chunk, out) != chunk) { rc = -1; break; }
                    left -= chunk;
                }
                fclose(out);
                if (rc == 0 && !arch_skip(s, pad)) rc = -1;
            }
        } else if (full && (type == '2' || type == '1') && raw_link && *raw_link) {
            char link_safe[1024];
            if (gmb_zip_entry_safe(raw_link, link_safe, sizeof link_safe)) {
                if (type == '2') {
                    char* target = arch_dup(raw_link);
                    if (target && strstr(target, "..")) { free(target); target = NULL; }
#if !defined(_WIN32) && !defined(_WIN64)
                    if (target) { arch_mkdir_parent(full); symlink(target, full); }
#endif
                    free(target);
                } else {
                    char* old = arch_join(dest_dir, link_safe);
#if !defined(_WIN32) && !defined(_WIN64)
                    if (old) { arch_mkdir_parent(full); link(old, full); }
#endif
                    free(old);
                }
            }
            if (!arch_skip(s, (size_t)size + pad)) rc = -1;
        } else {
            if (!arch_skip(s, (size_t)size + pad)) rc = -1;
            if (!safe_ok) rc = 0;   /* entry non sicura: scartata */
        }
        free(full);
        free(next_name); next_name = NULL;
        free(next_link); next_link = NULL;
        if (rc != 0) return rc;
    }
    free(next_name); free(next_link);
    return 0;
}

static int arch_extract_tar(const char* archive_path, const char* dest_dir, int gzip)
{
    arch_src_t src;
    memset(&src, 0, sizeof src);
#ifdef GMB_ARCH_HAVE_ZLIB
    if (gzip) {
        src.gz = gzopen(archive_path, "rb");
        if (!src.gz) return -1;
        int rc = tar_extract_src(&src, dest_dir);
        gzclose(src.gz);
        return rc;
    }
#else
    if (gzip) return -1;
#endif
    src.f = fopen(archive_path, "rb");
    if (!src.f) return -1;
    int rc = tar_extract_src(&src, dest_dir);
    fclose(src.f);
    return rc;
}

static int arch_copy_stream(arch_src_t* src, const char* out_path)
{
    arch_mkdir_parent(out_path);
    FILE* out = fopen(out_path, "wb");
    if (!out) return -1;
    unsigned char buf[65536];
    size_t r;
    int rc = 0;
    while ((r = arch_read(src, buf, sizeof buf)) > 0) {
        if (fwrite(buf, 1, r, out) != r) { rc = -1; break; }
    }
    fclose(out);
    return rc;
}

static int arch_extract_gz_file(const char* archive_path, const char* dest_dir)
{
#ifdef GMB_ARCH_HAVE_ZLIB
    arch_src_t src;
    memset(&src, 0, sizeof src);
    src.gz = gzopen(archive_path, "rb");
    if (!src.gz) return -1;
    const char* base = arch_base(archive_path);
    size_t bl = strlen(base);
    char* outname = (char*)malloc(bl + 1);
    if (!outname) { gzclose(src.gz); return -1; }
    memcpy(outname, base, bl + 1);
    if (bl > 3 && strcasecmp(outname + bl - 3, ".gz") == 0) outname[bl - 3] = '\0';
    char* outpath = arch_join(dest_dir, outname);
    free(outname);
    if (!outpath) { gzclose(src.gz); return -1; }
    int rc = arch_copy_stream(&src, outpath);
    free(outpath);
    gzclose(src.gz);
    return rc;
#else
    (void)archive_path; (void)dest_dir;
    return -1;
#endif
}

int gmb_archive_verify_sha256(const char* path, const char* expected_sha)
{
    if (!expected_sha || !*expected_sha) return 1;
    return gmb_fetch_verify_file(path, expected_sha, 0);
}

int gmb_archive_extract(const char* archive_path, const char* dest_dir)
{
    if (!archive_path || !*archive_path || !dest_dir || !*dest_dir) return -1;
    arch_mkdir_p(dest_dir);
    if (arch_ends_ci(archive_path, ".zip"))
        return gmb_unzip_files(archive_path, dest_dir) == 0 ? 0 : -1;
    if (arch_ends_ci(archive_path, ".tar.gz") || arch_ends_ci(archive_path, ".tgz"))
        return arch_extract_tar(archive_path, dest_dir, 1);
    if (arch_ends_ci(archive_path, ".tar"))
        return arch_extract_tar(archive_path, dest_dir, 0);
    if (arch_ends_ci(archive_path, ".gz"))
        return arch_extract_gz_file(archive_path, dest_dir);
    /* file singolo */
    arch_src_t src;
    memset(&src, 0, sizeof src);
    src.f = fopen(archive_path, "rb");
    if (!src.f) return -1;
    char* outpath = arch_join(dest_dir, arch_base(archive_path));
    if (!outpath) { fclose(src.f); return -1; }
    int rc = arch_copy_stream(&src, outpath);
    free(outpath);
    fclose(src.f);
    return rc;
}

/* Estensione del file archivio dall'URL (stessa policy di FetchArchiveAsync:
 * ".tar.gz" se l'URL termina così, altrimenti Path.GetExtension(AbsolutePath)). */
static void arch_url_suffix(const char* url, char* out, size_t cap)
{
    if (!out || cap == 0) return;
    out[0] = '\0';
    if (!url) return;
    if (arch_ends_ci(url, ".tar.gz")) { snprintf(out, cap, ".tar.gz"); return; }
    const char* path = NULL;
    const char* scheme = strstr(url, "://");
    if (scheme)
    {
        path = strchr(scheme + 3, '/');
        if (!path) return;
    }
    else
    {
        path = strchr(url, '/');
        if (!path) return;
    }
    size_t plen = strcspn(path, "?#");
    size_t last_slash = 0, dot = 0;
    int has_dot = 0;
    for (size_t i = 0; i < plen; i++)
    {
        if (path[i] == '/') { last_slash = i; has_dot = 0; }
        else if (path[i] == '.') { dot = i; has_dot = 1; }
    }
    if (!has_dot || dot <= last_slash || dot + 1 >= plen) return;
    size_t len = plen - dot;
    if (len >= cap) len = cap - 1;
    memcpy(out, path + dot, len);
    out[len] = '\0';
}

static int arch_make_temp_dir(char* out, size_t cap)
{
    if (!out || cap == 0) return 0;
    out[0] = '\0';
    char root[2048];
    gmb_paths_temp_dir(root, sizeof root);
    size_t n = strlen(root);
    while (n > 1 && (root[n - 1] == '/' || root[n - 1] == '\\')) root[--n] = '\0';
    if (!root[0]) snprintf(root, sizeof root, "/tmp");
    static unsigned long seq = 0;
    for (int attempt = 0; attempt < 1000; attempt++)
    {
        unsigned long id = ++seq;
        snprintf(out, cap, "%s/gmb_fetch_%lu_%lu", root, ARCH_GETPID(), id);
        if (gmb_fs_isdir(out)) continue;
        if (!gmb_fs_mkdir_p(out)) return 0;
        return 1;
    }
    return 0;
}

int gmb_archive_fetch(const char* url, const char* dest_dir, const char* expected_sha,
                      gmb_archive_progress_fn progress, void* progress_user,
                      gmb_archive_cancel_fn cancel, void* cancel_user,
                      long long* out_bytes, char** out_error)
{
    if (out_bytes) *out_bytes = 0;
    if (out_error) *out_error = NULL;
    if (!url || !*url || !dest_dir || !*dest_dir)
    {
        if (out_error) *out_error = arch_dup("argomenti fetch mancanti");
        return -1;
    }
    char tmp[4096];
    if (!arch_make_temp_dir(tmp, sizeof tmp))
    {
        if (out_error) *out_error = arch_dup("Impossibile creare la cartella temporanea");
        return -3;
    }
    int result = -1;
    char suffix[32];
    arch_url_suffix(url, suffix, sizeof suffix);
    char archive[4096];
    snprintf(archive, sizeof archive, "%s/archive%s", tmp, suffix);
    char err[512] = "";
    if (gmb_archive_download(url, archive, progress, progress_user, cancel, cancel_user,
                             err, sizeof err) != 0)
    {
        if (cancel && cancel(cancel_user))
            result = -2;
        else
        {
            if (out_error) *out_error = arch_dup(err[0] ? err : "HTTP download failed");
            result = -1;
        }
        goto done;
    }
    long long bytes = 0;
    struct stat st;
    if (stat(archive, &st) == 0) bytes = (long long)st.st_size;
    if (out_bytes) *out_bytes = bytes;
    if (!gmb_archive_verify_sha256(archive, expected_sha))
    {
        if (out_error)
            *out_error = arch_dup("sha256 non combacia dopo il download (archivio corrotto o URL cambiato)");
        result = 1;
        goto done;
    }
    if (gmb_archive_extract(archive, dest_dir) != 0)
    {
        if (out_error) *out_error = gmb_archive_error_text(1, archive);
        result = -4;
        goto done;
    }
    result = 0;
done:
    gmb_fs_rmtree(tmp);
    return result;
}

void gmb_archive_free_str(char* p) { free(p); }

char* gmb_archive_error_text(int kind, const char* arg)
{
    if (kind == 1)
    {
        const char* a = arg ? arg : "";
        size_t n = strlen("Estrazione archivio fallita: ") + strlen(a) + 1;
        char* out = (char*)malloc(n);
        if (out) snprintf(out, n, "Estrazione archivio fallita: %s", a);
        return out;
    }
    return arch_dup("");
}
