/* gmb_rag_http_selfcheck.c — provider embedding HTTP (ollama/openai) contro un server
 * LOCALE (nessuna rete esterna): verifica URL, body, Bearer, parsing e FitDimensions.
 * Parità con C# OllamaEmbeddingProvider/OpenAiEmbeddingProvider.
 */
#include "gmb_rag_internal.h"
#include "gmb_runtime.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32) || defined(_WIN64)
int main(void) { printf("gmb_rag_http_selfcheck: SKIP (server locale non implementato su Windows)\n"); return 0; }
#else

#include <arpa/inet.h>
#include <netinet/in.h>
#include <pthread.h>
#include <sys/socket.h>
#include <unistd.h>

static int fails = 0, checks = 0;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %d: %s\n", __LINE__, #c); } } while (0)

static int g_port = 0;
static volatile int g_stop = 0;
static volatile int g_requests = 0;
static volatile int g_saw_auth = 0;
static volatile int g_saw_ollama_body = 0;
static volatile int g_saw_openai_body = 0;

static int send_all(int fd, const void* buf, size_t n)
{
    const char* p = (const char*)buf;
    size_t off = 0;
    while (off < n)
    {
        ssize_t w = send(fd, p + off, n - off, 0);
        if (w <= 0) return 0;
        off += (size_t)w;
    }
    return 1;
}

static void* server_main(void* arg)
{
    (void)arg;
    int lfd = socket(AF_INET, SOCK_STREAM, 0);
    if (lfd < 0) return NULL;
    int one = 1;
    setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    a.sin_port = 0;
    if (bind(lfd, (struct sockaddr*)&a, sizeof a) != 0) { close(lfd); return NULL; }
    socklen_t al = sizeof a;
    if (getsockname(lfd, (struct sockaddr*)&a, &al) != 0) { close(lfd); return NULL; }
    g_port = ntohs(a.sin_port);
    listen(lfd, 8);
    while (!g_stop && g_requests < 16)
    {
        int fd = accept(lfd, NULL, NULL);
        if (fd < 0) break;
        char req[8192];
        size_t used = 0;
        while (used + 1 < sizeof req)
        {
            ssize_t n = recv(fd, req + used, sizeof req - 1 - used, 0);
            if (n <= 0) break;
            used += (size_t)n;
            req[used] = 0;
            if (strstr(req, "\r\n\r\n")) break;
        }
        g_requests++;
        if (strstr(req, "Authorization: Bearer sekret")) g_saw_auth = 1;
        if (strstr(req, "/api/embed")) g_saw_ollama_body = (strstr(req, "\"model\":\"m\"") && strstr(req, "\"input\":\"hello\""));
        if (strstr(req, "/embeddings")) g_saw_openai_body = (strstr(req, "\"model\":\"m\"") && strstr(req, "\"input\":\"hello\""));
        const char* body;
        if (strstr(req, "/api/embed"))
            body = "{\"embeddings\":[[1.0,0.0,0.0,0.0]]}";
        else
            body = "{\"data\":[{\"embedding\":[0.0,3.0,0.0,0.0]}]}";
        char hdr[512];
        int hn = snprintf(hdr, sizeof hdr,
                          "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n%s",
                          strlen(body), body);
        send_all(fd, hdr, (size_t)hn);
        close(fd);
    }
    close(lfd);
    return NULL;
}

int main(void)
{
    pthread_t th;
    if (pthread_create(&th, NULL, server_main, NULL) != 0) { printf("gmb_rag_http_selfcheck: FAIL (thread)\n"); return 1; }
    for (int i = 0; i < 200 && g_port == 0; i++) usleep(5000);

    char cfg[256];
    snprintf(cfg, sizeof cfg, "{\"model\":\"m\",\"baseUrl\":\"http://127.0.0.1:%d\",\"apiKey\":\"sekret\"}", g_port);

    /* ollama */
    CHECK(gmb_provider_register_kind("embedding", "emb-local", "ollama", cfg) == 1);
    CHECK(gmb_provider_set_active_explicit("embedding", "emb-local") == 1);
    CHECK(gmb_rag_embedding_available() == 1);
    {
        float out[4] = {9, 9, 9, 9};
        int rc = rag_embed("hello", 4, out);
        CHECK(rc == 0);
        CHECK(out[0] > 0.99f && out[0] <= 1.0f);
        CHECK(out[1] == 0.0f && out[2] == 0.0f && out[3] == 0.0f);
        if (rc != 0) printf("  ollama rc=%d\n", rc);
    }
    CHECK(g_saw_ollama_body == 1);

    /* openai (Bearer + data[0].embedding, normalizzato) */
    CHECK(gmb_provider_register_kind("embedding", "emb-oai", "openai", cfg) == 1);
    CHECK(gmb_provider_set_active_explicit("embedding", "emb-oai") == 1);
    {
        float out[4] = {9, 9, 9, 9};
        int rc = rag_embed("hello", 4, out);
        CHECK(rc == 0);
        CHECK(out[1] > 0.99f && out[1] <= 1.0f);
        CHECK(out[0] == 0.0f && out[2] == 0.0f && out[3] == 0.0f);
        if (rc != 0) printf("  openai rc=%d\n", rc);
    }
    CHECK(g_saw_openai_body == 1);
    CHECK(g_saw_auth == 1);

    /* Sveglia accept() con una connessione usa-e-getta, poi join (altrimenti resta
     * bloccato su accept e il selfcheck non termina). */
    g_stop = 1;
    {
        int w = socket(AF_INET, SOCK_STREAM, 0);
        if (w >= 0)
        {
            struct sockaddr_in wa;
            memset(&wa, 0, sizeof wa);
            wa.sin_family = AF_INET;
            wa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            wa.sin_port = htons((unsigned short)g_port);
            connect(w, (struct sockaddr*)&wa, sizeof wa);
            close(w);
        }
    }
    pthread_join(th, NULL);
    if (fails == 0) { printf("gmb_rag_http_selfcheck: ALL PASS (%d checks)\n", checks); return 0; }
    printf("gmb_rag_http_selfcheck: FAIL (%d/%d)\n", fails, checks);
    return 1;
}
#endif
