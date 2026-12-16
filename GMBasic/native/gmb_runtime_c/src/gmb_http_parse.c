/* ============================================================================
 * gmb_http_parse.c — parser HTTP/1.1 incrementale + body parser condivisi.
 * Sorgente unica C per i backend managed (CommonLib.Http.RequestParser /
 * RequestBodyParser) e per il C condiviso (§0bis).
 * ============================================================================ */
#include "gmb_http_parse.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

/* ---------------------------------------------------------------- helpers */
static char* hp_strndup(const char* s, size_t n)
{
    char* p = (char*)malloc(n + 1);
    if (!p) return NULL;
    if (n) memcpy(p, s, n);
    p[n] = '\0';
    return p;
}

static const unsigned char* hp_memmem(const unsigned char* hay, size_t hlen,
                                      const char* needle, size_t nlen)
{
    if (!hay || !needle || nlen == 0 || hlen < nlen) return NULL;
    for (size_t i = 0; i + nlen <= hlen; i++)
        if (hay[i] == (unsigned char)needle[0] && memcmp(hay + i, needle, nlen) == 0)
            return hay + i;
    return NULL;
}

static int hp_ci_eq(const char* a, const char* b)
{
    if (!a || !b) return 0;
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
        a++; b++;
    }
    return *a == '\0' && *b == '\0';
}

/* Percent-decode UTF-8 (senza '+' -> spazio: query string / Uri.UnescapeDataString). */
static char* hp_pct_decode(const char* s, size_t n, size_t* out_len)
{
    char* out = (char*)malloc(n + 1);
    if (!out) return NULL;
    size_t w = 0;
    for (size_t i = 0; i < n; i++) {
        if (s[i] == '%' && i + 2 < n && isxdigit((unsigned char)s[i + 1]) && isxdigit((unsigned char)s[i + 2])) {
            int hi = isdigit((unsigned char)s[i + 1]) ? s[i + 1] - '0'
                   : tolower((unsigned char)s[i + 1]) - 'a' + 10;
            int lo = isdigit((unsigned char)s[i + 2]) ? s[i + 2] - '0'
                   : tolower((unsigned char)s[i + 2]) - 'a' + 10;
            out[w++] = (char)((hi << 4) | lo);
            i += 2;
        } else {
            out[w++] = s[i];
        }
    }
    out[w] = '\0';
    if (out_len) *out_len = w;
    return out;
}

/* Form-urlencoded: '+' -> spazio, %XX -> byte. */
static void hp_form_decode(char* s, size_t* out_len)
{
    if (!s) { if (out_len) *out_len = 0; return; }
    char* w = s;
    for (char* r = s; *r; r++) {
        if (*r == '+') { *w++ = ' '; }
        else if (*r == '%' && r[1] && r[2] && isxdigit((unsigned char)r[1]) && isxdigit((unsigned char)r[2])) {
            int hi = isdigit((unsigned char)r[1]) ? r[1] - '0' : tolower((unsigned char)r[1]) - 'a' + 10;
            int lo = isdigit((unsigned char)r[2]) ? r[2] - '0' : tolower((unsigned char)r[2]) - 'a' + 10;
            *w++ = (char)((hi << 4) | lo);
            r += 2;
        } else {
            *w++ = *r;
        }
    }
    *w = '\0';
    if (out_len) *out_len = (size_t)(w - s);
}

/* ---------------------------------------------------------------- parser */
struct gmb_http_parser {
    int state;
    long long content_length;
    char* method;
    char* path;
    char* query_string;
    char** query_keys;
    char** query_vals;
    int query_count;
    char** header_names;
    char** header_values;
    int header_count;
    unsigned char* body;
    size_t body_len;
    size_t body_cap;
};

static void hp_clear_fields(gmb_http_parser_t* p)
{
    free(p->method); free(p->path); free(p->query_string);
    for (int i = 0; i < p->query_count; i++) { free(p->query_keys[i]); free(p->query_vals[i]); }
    free(p->query_keys); free(p->query_vals);
    for (int i = 0; i < p->header_count; i++) { free(p->header_names[i]); free(p->header_values[i]); }
    free(p->header_names); free(p->header_values);
    free(p->body);
    p->method = NULL; p->path = NULL; p->query_string = NULL;
    p->query_keys = NULL; p->query_vals = NULL; p->query_count = 0;
    p->header_names = NULL; p->header_values = NULL; p->header_count = 0;
    p->body = NULL; p->body_len = 0; p->body_cap = 0;
    p->content_length = 0;
}

gmb_http_parser_t* gmb_http_parser_new(void)
{
    gmb_http_parser_t* p = (gmb_http_parser_t*)calloc(1, sizeof(*p));
    if (p) p->state = GMB_HTTP_STATE_REQUEST_LINE;
    return p;
}

void gmb_http_parser_free(gmb_http_parser_t* p)
{
    if (!p) return;
    hp_clear_fields(p);
    free(p);
}

void gmb_http_parser_reset(gmb_http_parser_t* p)
{
    if (!p) return;
    hp_clear_fields(p);
    p->state = GMB_HTTP_STATE_REQUEST_LINE;
}

int gmb_http_parser_state(const gmb_http_parser_t* p)
{
    return p ? p->state : GMB_HTTP_STATE_INVALID;
}

static int hp_add_header(gmb_http_parser_t* p, const char* name, size_t nlen,
                         const char* val, size_t vlen)
{
    char** nn = (char**)realloc(p->header_names, (size_t)(p->header_count + 1) * sizeof(char*));
    if (!nn) return 0;
    p->header_names = nn;
    char** nv = (char**)realloc(p->header_values, (size_t)(p->header_count + 1) * sizeof(char*));
    if (!nv) return 0;
    p->header_values = nv;
    char* k = hp_strndup(name, nlen);
    char* v = hp_strndup(val, vlen);
    if (!k || !v) { free(k); free(v); return 0; }
    p->header_names[p->header_count] = k;
    p->header_values[p->header_count] = v;
    p->header_count++;
    return 1;
}

static int hp_add_query(gmb_http_parser_t* p, const char* key, const char* val)
{
    char** nk = (char**)realloc(p->query_keys, (size_t)(p->query_count + 1) * sizeof(char*));
    if (!nk) return 0;
    p->query_keys = nk;
    char** nv = (char**)realloc(p->query_vals, (size_t)(p->query_count + 1) * sizeof(char*));
    if (!nv) return 0;
    p->query_vals = nv;
    p->query_keys[p->query_count] = hp_strndup(key, strlen(key));
    p->query_vals[p->query_count] = hp_strndup(val, strlen(val));
    if (!p->query_keys[p->query_count] || !p->query_vals[p->query_count]) return 0;
    p->query_count++;
    return 1;
}

static int hp_parse_query(gmb_http_parser_t* p, const char* q)
{
    if (!q || !*q) return 1;
    const char* s = q;
    while (*s) {
        const char* amp = strchr(s, '&');
        size_t seg = amp ? (size_t)(amp - s) : strlen(s);
        if (seg > 0) {
            const char* eq = (const char*)memchr(s, '=', seg);
            size_t klen = eq ? (size_t)(eq - s) : seg;
            size_t vlen = eq ? seg - klen - 1 : 0;
            size_t dklen = 0, dvlen = 0;
            char* k = hp_pct_decode(s, klen, &dklen);
            char* v = hp_pct_decode(eq ? eq + 1 : "", vlen, &dvlen);
            if (k && v && dklen > 0) {
                if (!hp_add_query(p, k, v)) { free(k); free(v); return 0; }
            }
            free(k); free(v);
        }
        if (!amp) break;
        s = amp + 1;
    }
    return 1;
}

static int hp_parse_headers_block(gmb_http_parser_t* p, const unsigned char* data, size_t hlen)
{
    /* request line = fino al primo CRLF */
    const unsigned char* crlf = hp_memmem(data, hlen, "\r\n", 2);
    if (!crlf) { p->state = GMB_HTTP_STATE_INVALID; return -1; }
    size_t line_len = (size_t)(crlf - data);
    size_t sp1 = line_len;
    for (size_t i = 0; i < line_len; i++) if (data[i] == ' ') { sp1 = i; break; }
    if (sp1 >= line_len) { p->state = GMB_HTTP_STATE_INVALID; return -1; }
    size_t p1 = sp1 + 1;
    size_t sp2 = line_len;
    for (size_t i = p1; i < line_len; i++) if (data[i] == ' ') { sp2 = i; break; }
    /* old Split(' ', 3): parts[1] = second token (fino al secondo spazio o fine riga) */
    p->method = hp_strndup((const char*)data, sp1);
    if (!p->method) return -1;
    const char* full = (const char*)(data + p1);
    size_t full_len = sp2 > p1 ? sp2 - p1 : 0;
    const char* qmark = (const char*)memchr(full, '?', full_len);
    if (qmark) {
        size_t plen = (size_t)(qmark - full);
        p->path = hp_strndup(full, plen);
        size_t qlen = full_len - plen - 1;
        p->query_string = hp_strndup(qmark + 1, qlen);
        if (!p->path || !p->query_string || !hp_parse_query(p, p->query_string)) return -1;
    } else {
        p->path = hp_strndup(full, full_len);
        p->query_string = hp_strndup("", 0);
        if (!p->path || !p->query_string) return -1;
    }

    /* header lines dopo la request line */
    const unsigned char* cur = crlf + 2;
    const unsigned char* end = data + hlen;
    while (cur < end) {
        const unsigned char* nl = hp_memmem(cur, (size_t)(end - cur), "\r\n", 2);
        const unsigned char* le = nl ? nl : end;
        size_t llen = (size_t)(le - cur);
        if (llen > 0) {
            const char* colon = (const char*)memchr(cur, ':', llen);
            if (colon) {
                const char* k = (const char*)cur;
                size_t klen = (size_t)(colon - k);
                const char* v = colon + 1;
                size_t vlen = llen - klen - 1;
                while (klen > 0 && isspace((unsigned char)*k)) { k++; klen--; }
                while (klen > 0 && isspace((unsigned char)k[klen - 1])) klen--;
                while (vlen > 0 && isspace((unsigned char)*v)) { v++; vlen--; }
                while (vlen > 0 && isspace((unsigned char)v[vlen - 1])) vlen--;
                if (!hp_add_header(p, k, klen, v, vlen)) return -1;
            }
        }
        if (!nl) break;
        cur = nl + 2;
    }

    /* Content-Length (case-insensitive) */
    for (int i = 0; i < p->header_count; i++) {
        if (hp_ci_eq(p->header_names[i], "Content-Length")) {
            char* endp = NULL;
            long long cl = strtoll(p->header_values[i], &endp, 10);
            if (endp && endp != p->header_values[i] && *endp == '\0' && cl > 0)
                p->content_length = cl;
            break;
        }
    }
    return 0;
}

static int hp_append_body(gmb_http_parser_t* p, const unsigned char* data, size_t n)
{
    if (n == 0) return 1;
    if (p->body_len + n > p->body_cap) {
        size_t nc = p->body_cap ? p->body_cap * 2 : 256;
        while (nc < p->body_len + n) nc *= 2;
        unsigned char* nb = (unsigned char*)realloc(p->body, nc);
        if (!nb) return 0;
        p->body = nb;
        p->body_cap = nc;
    }
    memcpy(p->body + p->body_len, data, n);
    p->body_len += n;
    return 1;
}

static int hp_consume_body(gmb_http_parser_t* p, const unsigned char* data, size_t len,
                           size_t* consumed)
{
    size_t need = (size_t)p->content_length - p->body_len;
    size_t take = len < need ? len : need;
    if (!hp_append_body(p, data, take)) return -1;
    *consumed += take;
    if (p->body_len >= (size_t)p->content_length) {
        p->state = GMB_HTTP_STATE_COMPLETE;
        return 1;
    }
    return 0;
}

int gmb_http_parser_feed(gmb_http_parser_t* p, const unsigned char* data, size_t len,
                         size_t* consumed)
{
    if (consumed) *consumed = 0;
    if (!p) return -1;
    if (p->state == GMB_HTTP_STATE_INVALID) return -1;
    if (p->state == GMB_HTTP_STATE_COMPLETE) return 1;

    if (p->state == GMB_HTTP_STATE_REQUEST_LINE || p->state == GMB_HTTP_STATE_HEADERS) {
        const unsigned char* hdr_end = hp_memmem(data, len, "\r\n\r\n", 4);
        if (!hdr_end) return 0;   /* headers incompleti: nessun byte consumato */
        size_t block = (size_t)(hdr_end - data);
        if (hp_parse_headers_block(p, data, block) != 0) return -1;
        size_t c = block + 4;
        p->state = p->content_length > 0 ? GMB_HTTP_STATE_BODY : GMB_HTTP_STATE_COMPLETE;
        if (p->state == GMB_HTTP_STATE_COMPLETE) {
            if (consumed) *consumed = c;
            return 1;
        }
        const unsigned char* rest = data + c;
        size_t rlen = len - c;
        int rc = hp_consume_body(p, rest, rlen, &c);
        if (consumed) *consumed = c;
        return rc;
    }

    if (p->state == GMB_HTTP_STATE_BODY) {
        size_t c = 0;
        int rc = hp_consume_body(p, data, len, &c);
        if (consumed) *consumed = c;
        return rc;
    }
    return 0;
}

int gmb_http_parser_take(gmb_http_parser_t* p, gmb_http_parsed_request_t* out)
{
    if (!p || !out || p->state != GMB_HTTP_STATE_COMPLETE) return 0;
    memset(out, 0, sizeof(*out));
    out->method = p->method; p->method = NULL;
    out->path = p->path; p->path = NULL;
    out->query_string = p->query_string; p->query_string = NULL;
    out->query_keys = p->query_keys; p->query_keys = NULL;
    out->query_vals = p->query_vals; p->query_vals = NULL;
    out->query_count = p->query_count; p->query_count = 0;
    out->header_names = p->header_names; p->header_names = NULL;
    out->header_values = p->header_values; p->header_values = NULL;
    out->header_count = p->header_count; p->header_count = 0;
    out->body = p->body; p->body = NULL;
    out->body_len = p->body_len;
    p->body_len = 0; p->body_cap = 0; p->content_length = 0;
    p->state = GMB_HTTP_STATE_REQUEST_LINE;
    return 1;
}

void gmb_http_parsed_request_free(gmb_http_parsed_request_t* req)
{
    if (!req) return;
    free(req->method); free(req->path); free(req->query_string);
    for (int i = 0; i < req->query_count; i++) { free(req->query_keys[i]); free(req->query_vals[i]); }
    free(req->query_keys); free(req->query_vals);
    for (int i = 0; i < req->header_count; i++) { free(req->header_names[i]); free(req->header_values[i]); }
    free(req->header_names); free(req->header_values);
    free(req->body);
    memset(req, 0, sizeof(*req));
}

/* ---------------------------------------------------------------- form */
int gmb_http_form_parse_body(const char* body, char*** keys_out, char*** vals_out, int* n_out)
{
    if (keys_out) *keys_out = NULL;
    if (vals_out) *vals_out = NULL;
    if (n_out) *n_out = 0;
    if (!body || !*body) return 0;
    char** keys = NULL; char** vals = NULL; int n = 0, cap = 0;
    const char* p = body;
    while (*p) {
        const char* amp = strchr(p, '&');
        size_t seglen = amp ? (size_t)(amp - p) : strlen(p);
        if (seglen > 0) {
            const char* eq = (const char*)memchr(p, '=', seglen);
            if (eq) {   /* coppie senza '=' ignorate (parità ParseFormData) */
                size_t klen = (size_t)(eq - p);
                size_t vlen = seglen - klen - 1;
                char* k = hp_strndup(p, klen);
                char* v = hp_strndup(eq + 1, vlen);
                if (k && v) {
                    hp_form_decode(k, NULL);
                    hp_form_decode(v, NULL);
                    if (n >= cap) {
                        int nc = cap ? cap * 2 : 8;
                        char** nk = (char**)realloc(keys, (size_t)nc * sizeof(char*));
                        char** nv = (char**)realloc(vals, (size_t)nc * sizeof(char*));
                        if (!nk || !nv) { free(nk ? nk : keys); free(nv ? nv : vals); free(k); free(v); return -1; }
                        keys = nk; vals = nv; cap = nc;
                    }
                    keys[n] = k; vals[n] = v; n++;
                } else { free(k); free(v); }
            }
        }
        if (!amp) break;
        p = amp + 1;
    }
    if (keys_out) *keys_out = keys; else { for (int i = 0; i < n; i++) free(keys[i]); free(keys); }
    if (vals_out) *vals_out = vals; else { for (int i = 0; i < n; i++) free(vals[i]); free(vals); }
    if (n_out) *n_out = n;
    return 0;
}

/* ---------------------------------------------------------------- multipart */
void gmb_http_multipart_free_bin(char** fn, char** fv, size_t* fvl, int nf,
                                 char** fln, char** ffn, char** ft,
                                 unsigned char** fd, size_t* fdl, int nfl)
{
    for (int i = 0; i < nf; i++) { free(fn ? fn[i] : NULL); free(fv ? fv[i] : NULL); }
    free(fn); free(fv); free(fvl);
    for (int i = 0; i < nfl; i++) {
        free(fln ? fln[i] : NULL); free(ffn ? ffn[i] : NULL); free(ft ? ft[i] : NULL);
        free(fd ? fd[i] : NULL);
    }
    free(fln); free(ffn); free(ft); free(fd); free(fdl);
}

static int mp_extract_quoted(const char* start, const char* end, char* out, size_t cap)
{
    if (!start || !end || end <= start) return 0;
    size_t n = (size_t)(end - start);
    while (n > 0 && isspace((unsigned char)*start)) { start++; n--; }
    while (n > 0 && isspace((unsigned char)start[n - 1])) n--;
    if (n > 0 && *start == '"') {
        start++; n--;
        if (n > 0 && start[n - 1] == '"') n--;
    }
    if (n >= cap) n = cap - 1;
    memcpy(out, start, n); out[n] = '\0';
    return 1;
}

int gmb_http_multipart_parse_bin(const unsigned char* body, size_t body_len,
                                 const char* content_type,
                                 char*** out_fn, char*** out_fv, size_t** out_fvl, int* out_nf,
                                 char*** out_fln, char*** out_ffn, char*** out_ft,
                                 unsigned char*** out_fd, size_t** out_fdl, int* out_nfl)
{
    if (out_fn) *out_fn = NULL;
    if (out_fv) *out_fv = NULL;
    if (out_fvl) *out_fvl = NULL;
    if (out_nf) *out_nf = 0;
    if (out_fln) *out_fln = NULL;
    if (out_ffn) *out_ffn = NULL;
    if (out_ft) *out_ft = NULL;
    if (out_fd) *out_fd = NULL;
    if (out_fdl) *out_fdl = NULL;
    if (out_nfl) *out_nfl = 0;
    if (!body || !content_type || strncasecmp(content_type, "multipart/form-data", 19) != 0) return -1;
    const char* bi = strcasestr(content_type, "boundary=");
    if (!bi) return -1;
    bi += 9;
    while (*bi == ' ') bi++;
    char boundary[256];
    size_t bl = 0;
    if (*bi == '"') {
        bi++;
        while (*bi && *bi != '"' && bl < sizeof(boundary) - 1) boundary[bl++] = *bi++;
    } else {
        while (*bi && *bi != ';' && *bi != '\r' && *bi != '\n' && *bi != ' ' && bl < sizeof(boundary) - 1)
            boundary[bl++] = *bi++;
    }
    boundary[bl] = '\0';
    if (bl == 0) return -1;

    char* delim_s = (char*)malloc(bl + 3);
    if (!delim_s) return -1;
    delim_s[0] = '-'; delim_s[1] = '-';
    memcpy(delim_s + 2, boundary, bl + 1);
    size_t delim_len = bl + 2;

    char** fn = NULL; char** fv = NULL; size_t* fvl = NULL; int nf = 0;
    char** fln = NULL; char** ffn = NULL; char** ft = NULL;
    unsigned char** fd = NULL; size_t* fdl = NULL; int nfl = 0;

    const unsigned char* p = body;
    const unsigned char* end = body + body_len;
    const unsigned char* d = hp_memmem(p, (size_t)(end - p), delim_s, delim_len);
    while (d) {
        p = d + delim_len;
        if (p + 2 <= end && p[0] == '-' && p[1] == '-') break;
        if (p < end && *p == '\r') p++;
        if (p < end && *p == '\n') p++;
        if (p >= end) break;

        /* headers della parte */
        const unsigned char* hdr_end = hp_memmem(p, (size_t)(end - p), "\r\n\r\n", 4);
        size_t sep_len = 4;
        if (!hdr_end) {
            hdr_end = hp_memmem(p, (size_t)(end - p), "\n\n", 2);
            sep_len = 2;
        }
        if (!hdr_end) break;
        size_t hlen = (size_t)(hdr_end - p);
        char* hbuf = hp_strndup((const char*)p, hlen);
        if (!hbuf) break;

        char disp_name[512] = {0}, file_name[1024] = {0}, file_type[128] = {0};
        int is_file = 0;
        const char* cd = strcasestr(hbuf, "Content-Disposition:");
        if (cd) {
            const char* cd_end = strchr(cd, '\n');
            const char* nm = strcasestr(cd, "name=");
            if (nm && (!cd_end || nm < cd_end)) {
                const char* vs = nm + 5;
                const char* ve;
                if (*vs == '"') { vs++; ve = strchr(vs, '"'); if (!ve) ve = vs + strlen(vs); }
                else { ve = vs; while (*ve && *ve != ';' && *ve != '\r' && *ve != '\n') ve++; }
                mp_extract_quoted(vs, ve, disp_name, sizeof(disp_name));
            }
            const char* fm = strcasestr(cd, "filename=");
            if (fm && (!cd_end || fm < cd_end)) {
                is_file = 1;
                const char* vs = fm + 9;
                const char* ve;
                if (*vs == '"') { vs++; ve = strchr(vs, '"'); if (!ve) ve = vs + strlen(vs); }
                else { ve = vs; while (*ve && *ve != ';' && *ve != '\r' && *ve != '\n') ve++; }
                mp_extract_quoted(vs, ve, file_name, sizeof(file_name));
            }
        }
        const char* ct = strcasestr(hbuf, "Content-Type:");
        if (ct) {
            const char* vs = ct + 13;
            const char* ve = vs;
            while (*ve && *ve != '\r' && *ve != '\n') ve++;
            mp_extract_quoted(vs, ve, file_type, sizeof(file_type));
        }
        free(hbuf);

        const unsigned char* data_start = hdr_end + sep_len;
        /* prossimo delimitatore: riga `--boundary` (preceduta da CRLF o LF, oppure a inizio parte) */
        const unsigned char* next = NULL;
        for (const unsigned char* q = data_start; q + delim_len <= end; q++) {
            if (memcmp(q, delim_s, delim_len) == 0) {
                if (q == data_start) { next = q; break; }
                if (q >= data_start + 2 && q[-1] == '\n' && q[-2] == '\r') { next = q - 2; break; }
                if (q >= data_start + 1 && q[-1] == '\n') { next = q - 1; break; }
            }
        }
        if (!next) break;
        size_t dlen = (size_t)(next - data_start);
        unsigned char* part = (unsigned char*)malloc(dlen + 1);
        if (!part) break;
        if (dlen) memcpy(part, data_start, dlen);
        part[dlen] = 0;

        if (is_file) {
            int i = nfl;
            char** n1 = (char**)realloc(fln, (size_t)(nfl + 1) * sizeof(char*));
            if (!n1) { free(part); break; } fln = n1;
            char** n2 = (char**)realloc(ffn, (size_t)(nfl + 1) * sizeof(char*));
            if (!n2) { free(part); break; } ffn = n2;
            char** n3 = (char**)realloc(ft, (size_t)(nfl + 1) * sizeof(char*));
            if (!n3) { free(part); break; } ft = n3;
            unsigned char** n4 = (unsigned char**)realloc(fd, (size_t)(nfl + 1) * sizeof(unsigned char*));
            if (!n4) { free(part); break; } fd = n4;
            size_t* n5 = (size_t*)realloc(fdl, (size_t)(nfl + 1) * sizeof(size_t));
            if (!n5) { free(part); break; } fdl = n5;
            fln[i] = hp_strndup(disp_name, strlen(disp_name));
            ffn[i] = hp_strndup(file_name, strlen(file_name));
            ft[i] = hp_strndup(file_type, strlen(file_type));
            fd[i] = part;
            fdl[i] = dlen;
            if (!fln[i] || !ffn[i] || !ft[i]) { free(part); break; }
            nfl++;
        } else {
            int i = nf;
            char** n1 = (char**)realloc(fn, (size_t)(nf + 1) * sizeof(char*));
            if (!n1) { free(part); break; } fn = n1;
            char** n2 = (char**)realloc(fv, (size_t)(nf + 1) * sizeof(char*));
            if (!n2) { free(part); break; } fv = n2;
            size_t* n3 = (size_t*)realloc(fvl, (size_t)(nf + 1) * sizeof(size_t));
            if (!n3) { free(part); break; } fvl = n3;
            fn[i] = hp_strndup(disp_name, strlen(disp_name));
            fv[i] = (char*)part;
            fvl[i] = dlen;
            if (!fn[i]) { free(part); break; }
            nf++;
        }
        const unsigned char* bd = next;
        if (bd + 2 <= end && bd[0] == '\r' && bd[1] == '\n') bd += 2;
        else if (bd < end && bd[0] == '\n') bd += 1;
        if (bd + delim_len > end || memcmp(bd, delim_s, delim_len) != 0) break;
        d = bd;
    }
    free(delim_s);

    if (out_fn) *out_fn = fn; else { for (int i = 0; i < nf; i++) free(fn[i]); free(fn); }
    if (out_fv) *out_fv = fv; else { for (int i = 0; i < nf; i++) free(fv[i]); free(fv); }
    if (out_fvl) *out_fvl = fvl; else free(fvl);
    if (out_nf) *out_nf = nf;
    if (out_fln) *out_fln = fln; else { for (int i = 0; i < nfl; i++) free(fln[i]); free(fln); }
    if (out_ffn) *out_ffn = ffn; else { for (int i = 0; i < nfl; i++) free(ffn[i]); free(ffn); }
    if (out_ft) *out_ft = ft; else { for (int i = 0; i < nfl; i++) free(ft[i]); free(ft); }
    if (out_fd) *out_fd = fd; else { for (int i = 0; i < nfl; i++) free(fd[i]); free(fd); }
    if (out_fdl) *out_fdl = fdl; else free(fdl);
    if (out_nfl) *out_nfl = nfl;
    return 0;
}
