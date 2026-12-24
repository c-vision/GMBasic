/* ============================================================================
 * gmb_string_abi.h — ABI piatta (char* mallocate) per CommonLib.StringUtils
 * via P/Invoke (StringUtilsNative.cs). I kernel vivono in gmb_strings.c.
 * ============================================================================ */
#ifndef GMB_STRING_ABI_H
#define GMB_STRING_ABI_H

#include "gmb_runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

void       gmb_str_abi_free(void* p);
char*      gmb_str_abi_left(const char* s, gmb_int_t n);
char*      gmb_str_abi_right(const char* s, gmb_int_t n);
char*      gmb_str_abi_mid(const char* s, gmb_int_t start, gmb_int_t len);
gmb_int_t  gmb_str_abi_instr(const char* s, const char* sub, gmb_int_t start);
gmb_int_t  gmb_str_abi_chars(const char* s);
gmb_int_t  gmb_str_abi_bytes(const char* s);
char*      gmb_str_abi_repeat(const char* s, gmb_int_t count, const char* sep);
char*      gmb_str_abi_dup_first(gmb_int_t n, const char* s);
char*      gmb_str_abi_dup_cp(gmb_int_t n, int cp);
char*      gmb_str_abi_title(const char* s);
char*      gmb_str_abi_sentence(const char* s);
char*      gmb_str_abi_pascal(const char* s);
char*      gmb_str_abi_camel(const char* s);
char*      gmb_str_abi_wrap(const char* text, gmb_int_t width, gmb_int_t alignment);
gmb_int_t  gmb_str_abi_count(const char* s, const char* value);
int        gmb_str_abi_endswith(const char* s, const char* suffix);
char*      gmb_str_abi_padc(const char* s, gmb_int_t width, const char* pad);
char*      gmb_str_abi_pad_or_truncate(const char* s, gmb_int_t length, int* status);
char*      gmb_str_abi_str_basic(double value, int is_single);
/* CHR$: code point Unicode -> stringa UTF-8 (kernel gmb_chr). */
char*      gmb_str_abi_chr(gmb_int_t code);

/* Split su QUALSIASI carattere di `delims` scartando i token vuoti (semantica
 * String.Split(char[], RemoveEmptyEntries), kernel gmb_str_tokens_strings).
 * Ritorna array heap di stringhe (liberare con gmb_str_abi_free_tokens), NULL se vuoto. */
char**     gmb_str_abi_tokens(const char* s, const char* delims, int* out_count);
void       gmb_str_abi_free_tokens(char** items, int count);

#ifdef __cplusplus
}
#endif

#endif /* GMB_STRING_ABI_H */
