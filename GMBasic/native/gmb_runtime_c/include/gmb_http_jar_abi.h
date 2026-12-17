/* ============================================================================
 * gmb_http_jar_abi.h — handle opaco per CookieJar managed sul jar dict C condiviso
 * (`gmb_http_jar_cookie_header`/`gmb_http_jar_capture` di gmb_network.c).
 * ============================================================================ */
#ifndef GMB_HTTP_JAR_ABI_H
#define GMB_HTTP_JAR_ABI_H

#ifdef __cplusplus
extern "C" {
#endif

void* gmb_http_jar_abi_new(void);
void  gmb_http_jar_abi_free(void* jar);
void  gmb_http_jar_abi_clear(void* jar);
char* gmb_http_jar_abi_header(void* jar);
void  gmb_http_jar_abi_capture(void* jar, const char* headers_block);
void  gmb_http_jar_abi_free_str(char* s);

#ifdef __cplusplus
}
#endif

#endif /* GMB_HTTP_JAR_ABI_H */
