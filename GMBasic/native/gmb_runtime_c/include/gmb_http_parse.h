/* ============================================================================
 * gmb_http_parse.h — parser HTTP/1.1 incrementale e body parser condivisi.
 * Sorgente unica C per i backend managed (CommonLib.Http.RequestParser /
 * RequestBodyParser) e per il runtime condiviso (§0bis).
 * ============================================================================ */
#ifndef GMB_HTTP_PARSE_H
#define GMB_HTTP_PARSE_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Stati (parità CommonLib.Http.ParsingState). */
#define GMB_HTTP_STATE_REQUEST_LINE 0
#define GMB_HTTP_STATE_HEADERS 1
#define GMB_HTTP_STATE_BODY 2
#define GMB_HTTP_STATE_COMPLETE 3
#define GMB_HTTP_STATE_INVALID 4

typedef struct gmb_http_parser gmb_http_parser_t;

typedef struct gmb_http_parsed_request {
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
} gmb_http_parsed_request_t;

gmb_http_parser_t* gmb_http_parser_new(void);
void gmb_http_parser_free(gmb_http_parser_t* p);
void gmb_http_parser_reset(gmb_http_parser_t* p);
int  gmb_http_parser_state(const gmb_http_parser_t* p);
/* Feed dei byte dal buffer di rete. Ritorna 1 = richiesta completa,
 * 0 = servono altri dati, -1 = malformata. *consumed = byte consumati. */
int  gmb_http_parser_feed(gmb_http_parser_t* p, const unsigned char* data,
                          size_t len, size_t* consumed);
/* Estrae la richiesta completa e resetta il parser (keep-alive). 1 = ok. */
int  gmb_http_parser_take(gmb_http_parser_t* p, gmb_http_parsed_request_t* out);
void gmb_http_parsed_request_free(gmb_http_parsed_request_t* req);

/* Form URL-encoded (application/x-www-form-urlencoded): coppie URL-decodificate
 * (anche '+' -> spazio). Le coppie senza '=' sono ignorate; body vuoto = 0 coppie.
 * Ritorna 0 ok. Liberare con gmb_http_form_free. */
int  gmb_http_form_parse_body(const char* body, char*** keys_out, char*** vals_out, int* n_out);

/* Multipart/form-data con lunghezze esplicite (i file possono contenere NUL).
 * Ritorna 0 se parsato, -1 se Content-Type non multipart o malformato.
 * Le stringhe sono malloc; i file hanno data malloc + lunghezza. */
int  gmb_http_multipart_parse_bin(const unsigned char* body, size_t body_len,
                                  const char* content_type,
                                  char*** out_fn, char*** out_fv, size_t** out_fvl, int* out_nf,
                                  char*** out_fln, char*** out_ffn, char*** out_ft,
                                  unsigned char*** out_fd, size_t** out_fdl, int* out_nfl);
void gmb_http_multipart_free_bin(char** fn, char** fv, size_t* fvl, int nf,
                                 char** fln, char** ffn, char** ft,
                                 unsigned char** fd, size_t* fdl, int nfl);

/* Streaming HTTP: classificazione header di framing, testa chunked, prefisso chunk,
 * frase di stato (gmb_http_reason_phrase in gmb_network.c) e free degli heap C. */
int  gmb_http_is_framing_header(const char* name);
/* Transizioni idempotenti dello stato del sink streaming (atomiche): ritornano 1 se
 * il chiamante deve eseguire l'azione, 0 se già eseguita. */
int  gmb_http_sink_try_begin(int* began);
int  gmb_http_sink_try_end(int* ended);
char* gmb_http_build_chunked_head(int status, const char* content_type,
                                  const char* const* names, const char* const* values,
                                  int count, int keep_alive);
int  gmb_http_format_chunk_prefix(size_t count, char* out, size_t cap);
void gmb_http_free(void* p);

/* Risoluzione certificato server TLS (PEM con chiave nello stesso file o accanto, oppure
 * PKCS#12). out_is_pem=1 → cert_path/key_path; 0 → PKCS#12 su cert_path. Ritorna 0 ok. */
int  gmb_http_cert_resolve(const char* path, int* out_is_pem,
                           char** out_cert_path, char** out_key_path);

/* ETag debole FNV-1a 64 + matching If-None-Match + gzip rapido (BspRuntime). */
char* gmb_http_etag_weak(const unsigned char* body, size_t len);
int   gmb_http_etag_matches(const char* if_none_match, const char* etag);
int   gmb_http_accepts_gzip(const char* accept_encoding);
unsigned char* gmb_http_gzip_fast(const unsigned char* body, size_t len, size_t* out_len);

/* Header di risposta: parsing/raggruppamento case-insensitive e estrazione Set-Cookie. */
int  gmb_http_headers_parse(const char* raw, char*** names_out, char*** vals_out, int* n_out);
void gmb_http_headers_free(char** names, char** vals, int n);
int  gmb_http_extract_set_cookies(const char* raw, char*** vals_out, int* n_out);
void gmb_http_strings_free(char** vals, int n);
/* Messaggio errore HTTP (heap, gmb_http_free): kind 1 = "<a> (<b>)" se b non vuoto, altrimenti a. */
char* gmb_http_error_text(int kind, const char* a, const char* b);
/* Messaggi errore ABI HTTP/BSP core (heap, gmb_http_abi_error_free): kind 1..7. */
char* gmb_http_abi_error_text(int kind);
void  gmb_http_abi_error_free(void* p);

#ifdef __cplusplus
}
#endif

#endif /* GMB_HTTP_PARSE_H */
