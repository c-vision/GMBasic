/* gmb_fsutil.c — mkdir -p, rmtree, isdir/isfile, spazio libero (una sola implementazione).
 * Usate da gmb_brains.c, gmb_fixtures.c e dal motore di download.
 */
#include "gmb_fsutil.h"

#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <dirent.h>
#include "gmb_compat_win.h"   /* lstat (solo su Windows) */

#if defined(_WIN32) || defined(_WIN64)
#  include <direct.h>
#  include <io.h>
#  include <windows.h>
#  define FS_MKDIR(p) _mkdir(p)
#else
#  include <unistd.h>
#  include <sys/statvfs.h>
#  define FS_MKDIR(p) mkdir((p), 0755)
#endif

int gmb_fs_isdir(const char* path)
{
    struct stat st;
    return (path && stat(path, &st) == 0 && S_ISDIR(st.st_mode)) ? 1 : 0;
}

int gmb_fs_isfile(const char* path)
{
    struct stat st;
    return (path && stat(path, &st) == 0 && S_ISREG(st.st_mode)) ? 1 : 0;
}

int gmb_fs_mkdir_p(const char* path)
{
    char tmp[4096];
    if (!path || !*path) return 0;
    snprintf(tmp, sizeof tmp, "%s", path);
    for (char* p = tmp + 1; *p; p++) {
        if (*p != '/') continue;
        *p = '\0';
        FS_MKDIR(tmp);
        *p = '/';
    }
    FS_MKDIR(tmp);
    return gmb_fs_isdir(path);
}

void gmb_fs_rmtree(const char* path)
{
    if (!path || !*path) return;
    struct stat st;
    /* lstat, non stat: un symlink si RIMUOVE come link (mai il contenuto del target). */
    if (lstat(path, &st) != 0) return;
    if (!S_ISDIR(st.st_mode)) { remove(path); return; }
    DIR* d = opendir(path);
    if (d) {
        struct dirent* e;
        while ((e = readdir(d)) != NULL) {
            if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
            char child[4096];
            snprintf(child, sizeof child, "%s/%s", path, e->d_name);
            gmb_fs_rmtree(child);
        }
        closedir(d);
    }
#if defined(_WIN32) || defined(_WIN64)
    _rmdir(path);
#else
    rmdir(path);
#endif
}

unsigned long long gmb_fs_free_bytes(const char* dir)
{
#if defined(_WIN32) || defined(_WIN64)
    ULARGE_INTEGER avail;
    if (!GetDiskFreeSpaceExA(dir, &avail, NULL, NULL)) return (unsigned long long)-1;
    return (unsigned long long)avail.QuadPart;
#else
    struct statvfs vfs;
    if (statvfs(dir, &vfs) != 0) return (unsigned long long)-1;
    return (unsigned long long)vfs.f_bavail * (unsigned long long)(vfs.f_frsize ? vfs.f_frsize : vfs.f_bsize);
#endif
}

static int sf_trim_ws(char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\v' || c == '\f';
}

static int sf_ci_eq_n(const char* a, size_t alen, const char* b)
{
    size_t blen = strlen(b);
    if (alen != blen) return 0;
    for (size_t i = 0; i < alen; i++)
    {
        unsigned char ca = (unsigned char)a[i], cb = (unsigned char)b[i];
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return 0;
    }
    return 1;
}

static const struct { const char* name; int value; } g_sf_table[] = {
    {"Desktop", 0}, {"Programs", 2}, {"MyDocuments", 5}, {"Personal", 5},
    {"Favorites", 6}, {"Startup", 7}, {"Recent", 8}, {"SendTo", 9},
    {"StartMenu", 11}, {"MyMusic", 13}, {"MyVideos", 14}, {"DesktopDirectory", 16},
    {"MyComputer", 17}, {"NetworkShortcuts", 19}, {"Fonts", 20}, {"Templates", 21},
    {"CommonStartMenu", 22}, {"CommonPrograms", 23}, {"CommonStartup", 24},
    {"CommonDesktopDirectory", 25}, {"ApplicationData", 26}, {"PrinterShortcuts", 27},
    {"LocalApplicationData", 28}, {"InternetCache", 32}, {"Cookies", 33},
    {"History", 34}, {"CommonApplicationData", 35}, {"Windows", 36},
    {"System", 37}, {"ProgramFiles", 38}, {"MyPictures", 39}, {"UserProfile", 40},
    {"SystemX86", 41}, {"ProgramFilesX86", 42}, {"CommonProgramFiles", 43},
    {"CommonProgramFilesX86", 44}, {"CommonTemplates", 45}, {"CommonDocuments", 46},
    {"CommonAdminTools", 47}, {"AdminTools", 48}, {"CommonMusic", 53},
    {"CommonPictures", 54}, {"CommonVideos", 55}, {"Resources", 56},
    {"LocalizedResources", 57}, {"CommonOemLinks", 58}, {"CDBurning", 59},
};

int gmb_fs_special_folder_parse(const char* name, int* out_value)
{
    if (out_value) *out_value = 0;
    if (!name || !out_value) return 0;
    const char* p = name;
    int acc = 0, any = 0;
    for (;;)
    {
        while (*p && sf_trim_ws(*p)) p++;
        const char* start = p;
        while (*p && *p != ',') p++;
        const char* end = p;
        while (end > start && sf_trim_ws(end[-1])) end--;
        if (end == start) return 0;
        size_t len = (size_t)(end - start);
        int found = 0, val = 0;
        for (size_t i = 0; i < sizeof(g_sf_table) / sizeof(g_sf_table[0]); i++)
        {
            if (sf_ci_eq_n(start, len, g_sf_table[i].name)) { val = g_sf_table[i].value; found = 1; break; }
        }
        if (!found)
        {
            char tok[64];
            if (len >= sizeof(tok)) return 0;
            memcpy(tok, start, len);
            tok[len] = '\0';
            errno = 0;
            char* ep = NULL;
            long v = strtol(tok, &ep, 10);
            if (errno != 0 || ep == tok || *ep != '\0' || v < INT_MIN || v > INT_MAX) return 0;
            val = (int)v;
        }
        acc |= val;
        any = 1;
        if (*p == ',') { p++; continue; }
        if (*p != '\0') return 0;
        break;
    }
    if (!any) return 0;
    *out_value = acc;
    return 1;
}

char* gmb_fs_special_folder_invalid_error(const char* name)
{
    const char* nm = name ? name : "";
    size_t total = strlen("Nome di cartella speciale non valido: '' . Valori validi: ") + strlen(nm) + 1;
    for (size_t i = 0; i < sizeof(g_sf_table) / sizeof(g_sf_table[0]); i++)
        total += strlen(g_sf_table[i].name) + 2;
    char* out = (char*)malloc(total);
    if (!out) return NULL;
    size_t pos = (size_t)snprintf(out, total, "Nome di cartella speciale non valido: '%s'. Valori validi: ", nm);
    for (size_t i = 0; i < sizeof(g_sf_table) / sizeof(g_sf_table[0]); i++)
    {
        if (i > 0 && pos + 2 < total) { out[pos++] = ','; out[pos++] = ' '; }
        size_t len = strlen(g_sf_table[i].name);
        if (pos + len < total) { memcpy(out + pos, g_sf_table[i].name, len); pos += len; }
    }
    out[pos < total ? pos : total - 1] = '\0';
    return out;
}

void gmb_fs_special_folder_free(char* p) { free(p); }

static char* fs_error_dup(const char* text)
{
    size_t n = strlen(text);
    char* out = (char*)malloc(n + 1);
    if (out) memcpy(out, text, n + 1);
    return out;
}

static char* fs_error_format(const char* fmt, const char* a, const char* b)
{
    const char* pa = a ? a : "";
    const char* pb = b ? b : "";
    size_t cap = strlen(fmt) + strlen(pa) + strlen(pb) + 1;
    char* out = (char*)malloc(cap);
    if (out) snprintf(out, cap, fmt, pa, pb);
    return out;
}

char* gmb_fs_error_text(int kind, const char* a, const char* b)
{
    switch (kind)
    {
        case 1:  return fs_error_format("Impossibile creare la cartella dati utente: %s", a, b);
        case 2:  return fs_error_dup("Il percorso del file non può essere vuoto.");
        case 3:  return fs_error_dup("Impossibile determinare la directory del file (percorso radice?)");
        case 4:  return fs_error_format("Impossibile determinare la directory padre di: %s", a, b);
        case 5:  return fs_error_dup("Il nome della cartella non può essere vuoto.");
        case 6:  return fs_error_dup("Il percorso filePath non è valido.");
        case 7:  return fs_error_format("Impossibile determinare la directory per: '%s'", a, b);
        case 8:  return fs_error_format("Impossibile creare la directory: %s", a, b);
        case 9:  return fs_error_format("Directory non trovata: %s", a, b);
        case 10: return fs_error_format("Impossibile eliminare la directory: %s", a, b);
        case 11: return fs_error_format("Impossibile spostare la directory: %s -> %s", a, b);
        case 12: return fs_error_format("La directory sorgente non esiste: %s", a, b);
        case 13: return fs_error_format("File già esistente nella destinazione: %s", a, b);
        case 14: return fs_error_format("Impossibile copiare la directory: %s -> %s", a, b);
        case 15: return fs_error_format("File non trovato: %s", a, b);
        case 16: return fs_error_format("Impossibile eliminare il file: %s", a, b);
        case 17: return fs_error_format("Impossibile spostare il file: %s -> %s", a, b);
        case 18: return fs_error_format("File già esistente: %s", a, b);
        case 19: return fs_error_format("Impossibile copiare il file: %s -> %s", a, b);
        case 20: return fs_error_format("Impossibile creare il file: %s", a, b);
        case 21: return fs_error_format("Impossibile scrivere il file: %s", a, b);
        case 22: return fs_error_format("Could not find file '%s'.", a, b);
        case 23: return fs_error_format("Impossibile leggere la fetta del file: %s", a, b);
        case 24: return fs_error_format("Impossibile aggiornare il file .env: %s", a, b);
        case 25: return fs_error_dup("La chiave non può essere vuota.");
        case 26: return fs_error_format("Impossibile creare la cartella di output: %s", a, b);
        case 27: return fs_error_format("Impossibile leggere il file: %s", a, b);
        default: return fs_error_dup("");
    }
}

void gmb_fs_error_free(char* p) { free(p); }

long long gmb_fs_read_slice_alloc(const char* path, long long start, long long count,
                                  unsigned char** out, size_t* out_len)
{
    if (out) *out = NULL;
    if (out_len) *out_len = 0;
    if (!out || !out_len || !path || !*path) return -1;
    if (count <= 0) return 0;
    if ((unsigned long long)count > (unsigned long long)SIZE_MAX) return -1;
    FILE* f = fopen(path, "rb");
    if (!f) return -2;
    if (start < 0) start = 0;
    if (start > 0 && fseek(f, (long)start, SEEK_SET) != 0) { fclose(f); return -1; }
    size_t cap = (size_t)count;
    unsigned char* buf = (unsigned char*)malloc(cap);
    if (!buf) { fclose(f); return -1; }
    size_t got = 0;
    while (got < cap)
    {
        size_t r = fread(buf + got, 1, cap - got, f);
        if (r == 0) break;
        got += r;
    }
    fclose(f);
    *out = buf;
    *out_len = got;
    return (long long)got;
}

int gmb_fs_read_bytes_count(int requested, long long available)
{
    if (requested <= 0 || available <= 0) return 0;
    return (long long)requested < available ? requested : (int)available;
}

int gmb_fs_write_bytes_count(int requested, int has_requested, int length)
{
    if (length < 0) return 0;
    int count = has_requested ? requested : length;
    return count > length ? length : count;
}
