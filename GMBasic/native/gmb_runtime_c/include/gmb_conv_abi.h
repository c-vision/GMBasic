/* ============================================================================
 * gmb_conv_abi.h — ABI piatta per CommonLib.ConversionUtils (P/Invoke).
 * VAL/CSTR/HEX/OCT/BIN e formattazione scalare PRINT/GFX sopra i kernel C
 * (gmb_parse_num, gmb_str_basic, gmb_str_hex/oct/bin, gmb_exp_upper).
 * ============================================================================ */
#ifndef GMB_CONV_ABI_H
#define GMB_CONV_ABI_H

#include "gmb_runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

double gmb_conv_val(const char* s);
char*  gmb_conv_cstr_double(double v);
char*  gmb_conv_cstr_int(long long v);
char*  gmb_conv_cstr_ulong(unsigned long long v);
char*  gmb_conv_cstr_err(const char* number, const char* line, int has_line, const char* desc);
/* Wrappa un testo numerico generico secondo la convenzione BASIC: spazio iniziale se
 * value >= 0; se trailing != 0 aggiunge sempre uno spazio finale. Ritorna heap. */
char*  gmb_conv_text_wrap(const char* text, double value, int trailing);
char*  gmb_conv_hex(long long v);
char*  gmb_conv_oct(long long v);
char*  gmb_conv_bin(long long v);
char*  gmb_conv_fmt_print(double v, int is_single);
char*  gmb_conv_fmt_print_int(long long v);
char*  gmb_conv_fmt_print_ulong(unsigned long long v);
char*  gmb_conv_fmt_gfx(double v, int is_single);
/* Testi/struttura BASIC: "True"/"False" e delimitatori contenitore (0=[ 1=] 2={ 3=} 4=", "
 * 5=": "). Puntatori statici, non liberare. */
const char* gmb_conv_bool_text(int value);
const char* gmb_conv_delimiter(int id);
void   gmb_conv_free(void* p);

#ifdef __cplusplus
}
#endif

#endif /* GMB_CONV_ABI_H */
