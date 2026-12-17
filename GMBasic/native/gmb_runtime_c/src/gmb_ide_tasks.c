/* ============================================================================
 * gmb_ide_tasks.c — task list dai commenti (vedi include/gmb_ide_tasks.h).
 * ============================================================================ */
#include "gmb_ide_tasks.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

static const char* const k_markers[] = { "TODO", "FIXME", "HACK", NULL };

static int is_word_char(int c)
{
    return isalnum((unsigned char)c) || c == '_';
}

/* 1 se `text` (lunghezza `len`) comincia con il marker `m` a parola intera. */
static int marker_at(const char* text, size_t len, const char* m)
{
    size_t n = strlen(m);
    if (len < n) return 0;
    if (strncasecmp(text, m, n) != 0) return 0;
    if (text + n < text + len && is_word_char(text[n])) return 0;
    return 1;
}

/* Posizione (indice) dell'inizio del commento nella riga, o -1 se non c'e'.
 * Le stringhe "" (con escape "") non aprono un commento. */
static int comment_start(const char* line, int len)
{
    int i = 0;
    /* Rem a inizio riga (dopo spazi): e' un commento anche senza apostrofo. */
    while (i < len && (line[i] == ' ' || line[i] == '\t')) i++;
    if (len - i >= 3 && strncasecmp(line + i, "rem", 3) == 0 &&
        (len - i == 3 || line[i + 3] == ' ' || line[i + 3] == '\t' || line[i + 3] == '\''))
        return i;
    for (i = 0; i < len; i++) {
        if (line[i] == '"') {
            i++;
            while (i < len) {
                if (line[i] == '"') {
                    if (i + 1 < len && line[i + 1] == '"') { i += 2; continue; }
                    break;
                }
                i++;
            }
            continue;
        }
        if (line[i] == '\'') return i;
    }
    return -1;
}

/* Copia il testo del task: salta separatori iniziali, trim finale. */
static void copy_task_text(char* dst, int cap, const char* begin, const char* end)
{
    int n = 0;
    while (begin < end && (*begin == ' ' || *begin == '\t' || *begin == ':' ||
                           *begin == '-' || *begin == '='))
        begin++;
    while (end > begin && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r')) end--;
    while (begin < end && n < cap - 1) dst[n++] = *begin++;
    dst[n] = '\0';
}

int gmb_ide_tasks_scan(const char* text, gmb_ide_task_t* out, int cap)
{
    int count = 0;
    int line_no = 1;
    if (!out || cap <= 0) return -1;
    if (!text) return 0;

    while (*text) {
        const char* line = text;
        const char* nl = strchr(text, '\n');
        int len = nl ? (int)(nl - text) : (int)strlen(text);
        int cs = comment_start(line, len);

        if (cs >= 0 && count < cap) {
            int i = cs;
            while (i < len) {
                if (isalpha((unsigned char)line[i]) && (i == 0 || !is_word_char(line[i - 1]))) {
                    for (int m = 0; k_markers[m]; m++) {
                        if (!marker_at(line + i, (size_t)(len - i), k_markers[m])) continue;
                        gmb_ide_task_t* t = &out[count];
                        t->line = line_no;
                        t->column = i + 1;
                        snprintf(t->marker, sizeof(t->marker), "%s", k_markers[m]);
                        copy_task_text(t->text, (int)sizeof(t->text),
                                       line + i + strlen(k_markers[m]), line + len);
                        count++;
                        i = len;   /* un task per commento */
                        break;
                    }
                }
                if (i >= len) break;
                i++;
            }
        }

        if (!nl) break;
        text = nl + 1;
        line_no++;
    }
    return count;
}

int gmb_ide_tasks_format(const gmb_ide_task_t* tasks, int count, char* out, int cap)
{
    int w = 0;
    if (!out || cap <= 0) return 0;
    out[0] = '\0';
    if (!tasks || count <= 0) return 0;
    for (int i = 0; i < count; i++) {
        const char* marker = tasks[i].marker[0] ? tasks[i].marker : "TODO";
        int n;
        if (w && w + 1 < cap) out[w++] = '\n';
        if (w >= cap - 1) break;
        n = snprintf(out + w, (size_t)(cap - w), "%d: %s%s%s", tasks[i].line, marker,
                     tasks[i].text[0] ? " " : "", tasks[i].text);
        if (n < 0) break;
        if (w + n >= cap) { w = cap - 1; break; }
        w += n;
    }
    out[w] = '\0';
    return w;
}
