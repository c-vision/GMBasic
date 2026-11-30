/* gmb_rag_embed_http.c — provider embedding HTTP (ollama/openai) per il motore RAG C.
 *
 * PERCHÉ. `rag_embed` (gmb_rag.c) supportava solo fixture esplicito o modello locale
 * (`gmb_ai_embed_*`); il C# ha `OllamaEmbeddingProvider`/`OpenAiEmbeddingProvider` che
 * chiamano `/api/embed` (ollama) e `/embeddings` (OpenAI) via HTTP. Era una feature
 * managed assente in C: qui la stessa semantica (modello dal config, baseUrl, apiKey,
 * timeout, FitDimensions = copia nei dims richiesti + normalizzazione L2).
 *
 * §0bis: nessuna logica nel chiamante; `rag_embed` delega qui quando il provider attivo
 * è HTTP. libcurl è già una dipendenza del runtime (gmb_fetch_curl.c); senza curl la
 * funzione fallisce in modo ESPLICITO (mai un vettore finto).
 */
#include "gmb_rag_internal.h"
#include "gmb_runtime.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if __has_include(<curl/curl.h>)
#include <curl/curl.h>
#define GMB_RAG_HTTP_HAVE_CURL 1
#else
#define GMB_RAG_HTTP_HAVE_CURL 0
#endif

/* Estrae "key": "valore" (o un numero/scalare) dal config JSON del provider. */
static int cfg_get(const char* json, const char* key, char* out, size_t cap)
{
    if (!json || !key || !out || cap == 0) return 0;
    out[0] = 0;
    char pat[128];
    snprintf(pat, sizeof pat, "\"%s\"", key);
    const char* p = strstr(json, pat);
    if (!p) return 0;
    p += strlen(pat);
    while (*p && *p != ':') p++;
    if (!*p) return 0;
    p++;
    while (*p == ' ' || *p == '\t') p++;
    if (*p == '"')
    {
        p++;
        size_t n = 0;
        while (*p && *p != '"' && n + 1 < cap)
        {
            if (*p == '\\' && p[1]) p++;
            out[n++] = *p++;
        }
        out[n] = 0;
        return 1;
    }
    size_t n = 0;
    while (*p && *p != ',' && *p != '}' && *p != ']' && n + 1 < cap) out[n++] = *p++;
    out[n] = 0;
    return n > 0;
}

/* JSON-escape minimale per il testo nel body. */
static void json_escape_append(char* out, size_t cap, const char* s)
{
    size_t n = strlen(out);
    for (const unsigned char* p = (const unsigned char*)(s ? s : ""); *p && n + 7 < cap; p++)
    {
        switch (*p)
        {
        case '"': out[n++] = '\\'; out[n++] = '"'; break;
        case '\\': out[n++] = '\\'; out[n++] = '\\'; break;
        case '\n': out[n++] = '\\'; out[n++] = 'n'; break;
        case '\r': out[n++] = '\\'; out[n++] = 'r'; break;
        case '\t': out[n++] = '\\'; out[n++] = 't'; break;
        default:
            if (*p < 0x20) { n += (size_t)snprintf(out + n, cap - n, "\\u%04x", (unsigned)*p); }
            else out[n++] = (char)*p;
        }
    }
    out[n] = 0;
}

#if GMB_RAG_HTTP_HAVE_CURL
typedef struct
{
    char* data;
    size_t len;
    size_t cap;
} rag_http_buf;

static size_t rag_http_write(void* ptr, size_t size, size_t nmemb, void* ud)
{
    rag_http_buf* b = (rag_http_buf*)ud;
    size_t n = size * nmemb;
    if (b->len + n + 1 > b->cap)
    {
        size_t nc = b->cap ? b->cap : 4096;
        while (nc < b->len + n + 1) nc *= 2;
        char* p = (char*)realloc(b->data, nc);
        if (!p) return 0;
        b->data = p;
        b->cap = nc;
    }
    memcpy(b->data + b->len, ptr, n);
    b->len += n;
    b->data[b->len] = 0;
    return n;
}

/* POST JSON; ritorna 0 e il body in *out (malloc), altrimenti -1. */
static int rag_http_post(const char* url, const char* body, const char* api_key,
                         long timeout_ms, char** out)
{
    *out = NULL;
    CURL* c = curl_easy_init();
    if (!c) return -1;
    rag_http_buf b = {0};
    struct curl_slist* hdr = NULL;
    hdr = curl_slist_append(hdr, "Content-Type: application/json");
    if (api_key && api_key[0])
    {
        char auth[1200];
        snprintf(auth, sizeof auth, "Authorization: Bearer %s", api_key);
        hdr = curl_slist_append(hdr, auth);
    }
    curl_easy_setopt(c, CURLOPT_URL, url);
    curl_easy_setopt(c, CURLOPT_POST, 1L);
    curl_easy_setopt(c, CURLOPT_POSTFIELDS, body);
    curl_easy_setopt(c, CURLOPT_POSTFIELDSIZE, (long)strlen(body));
    curl_easy_setopt(c, CURLOPT_HTTPHEADER, hdr);
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, rag_http_write);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &b);
    curl_easy_setopt(c, CURLOPT_TIMEOUT_MS, timeout_ms > 0 ? timeout_ms : 60000L);
    CURLcode rc = curl_easy_perform(c);
    long status = 0;
    curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &status);
    curl_slist_free_all(hdr);
    curl_easy_cleanup(c);
    if (rc != CURLE_OK || status < 200 || status >= 300 || !b.data)
    {
        free(b.data);
        return -1;
    }
    *out = b.data;
    return 0;
}
#endif

/* Cerca `"embedding"` (anche dentro `"embeddings"`) e parsa il primo array di numeri. */
static int parse_embedding(const char* json, float* vals, int cap)
{
    if (!json) return 0;
    const char* p = strstr(json, "\"embedding");   /* anche "embeddings" (ollama) */
    if (!p) return 0;
    p = strchr(p, '[');
    if (!p) return 0;
    p++;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (*p == '[') { p++; while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++; }
    int n = 0;
    while (n < cap)
    {
        char* end = NULL;
        double v = strtod(p, &end);
        if (end == p) break;
        vals[n++] = (float)v;
        p = end;
        while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
        if (*p == ',') { p++; continue; }
        break;
    }
    return n;
}

/* FitDimensions C# (ProviderHttp.FitDimensions): copia nei dims richiesti + Normalize L2. */
static void fit_dimensions(float* vals, int n, int dims, float* out)
{
    memset(out, 0, sizeof(float) * (size_t)dims);
    int m = n < dims ? n : dims;
    for (int i = 0; i < m; i++) out[i] = vals[i];
    double norm = 0.0;
    for (int i = 0; i < dims; i++) norm += (double)out[i] * (double)out[i];
    if (norm == 0.0) return;
    double inv = 1.0 / sqrt(norm);
    for (int i = 0; i < dims; i++) out[i] = (float)((double)out[i] * inv);
}

int rag_embed_http(const char* text, int dims, float* out)
{
    if (!text || !out || dims <= 0) return -1;
    const char* prov = gmb_provider_active("embedding");
    if (!prov || !*prov) return -1;
    const char* kind = gmb_provider_kind(prov);
    int ollama = kind && strcmp(kind, "ollama") == 0;
    int openai = kind && strcmp(kind, "openai") == 0;
    if (!ollama && !openai) return -1;

    char cfg[8192];
    snprintf(cfg, sizeof cfg, "%s", gmb_provider_active_config("embedding"));
    char model[256] = "", base[512] = "", api_key[512] = "", timeout_s[32] = "";
    cfg_get(cfg, "model", model, sizeof model);
    if (!cfg_get(cfg, "baseUrl", base, sizeof base)) cfg_get(cfg, "apiBaseUrl", base, sizeof base);
    cfg_get(cfg, "apiKey", api_key, sizeof api_key);
    cfg_get(cfg, "timeout", timeout_s, sizeof timeout_s);
    if (!model[0]) return -2;
    if (!base[0])
        snprintf(base, sizeof base, "%s", ollama ? "http://localhost:11434" : "https://api.openai.com/v1");
    size_t bl = strlen(base);
    while (bl > 0 && base[bl - 1] == '/') base[--bl] = 0;

    char url[1024];
    snprintf(url, sizeof url, "%s%s", base, ollama ? "/api/embed" : "/embeddings");

    char body[16384];
    snprintf(body, sizeof body, "{\"model\":\"");
    json_escape_append(body, sizeof body, model);
    strncat(body, "\",\"input\":\"", sizeof body - strlen(body) - 1);
    json_escape_append(body, sizeof body, text);
    strncat(body, "\"}", sizeof body - strlen(body) - 1);

#if GMB_RAG_HTTP_HAVE_CURL
    long timeout_ms = timeout_s[0] ? atol(timeout_s) : 60000L;
    char* resp = NULL;
    if (rag_http_post(url, body, api_key, timeout_ms, &resp) != 0) return -3;
    float* vals = (float*)malloc(sizeof(float) * 8192);
    int n = vals ? parse_embedding(resp, vals, 8192) : 0;
    free(resp);
    if (n <= 0) { free(vals); return -3; }
    fit_dimensions(vals, n, dims, out);
    free(vals);
    return 0;
#else
    (void)url; (void)body; (void)api_key;
    return -4;
#endif
}
