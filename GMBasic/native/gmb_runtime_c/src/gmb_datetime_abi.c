/* ============================================================================
 * gmb_datetime_abi.c — ABI piatta per CommonLib.DateUtils (P/Invoke).
 * Delega ai kernel gmb_dt_* di gmb_datetime.c (fonte unica condivisa): qui solo
 * copia in buffer mallocato e controllo di validità dell'intervallo PRIMA di
 * chiamare gmb_dt_dateadd/datediff (che sollevano errore runtime su input non valido).
 * ============================================================================ */
#include "gmb_datetime_abi.h"
#include <stdlib.h>
#include <string.h>

static char* gmb_dt_take(gmb_string_t s) {
    char* out = strdup(s.data ? s.data : "");
    gmb_string_free(&s);
    return out;
}

int gmb_dt_abi_datevalue(const char* s, double* out_oa) {
    return gmb_dt_datevalue_checked(s, out_oa);
}

int gmb_dt_abi_stod(const char* s, double* out_oa) {
    return gmb_dt_stod_checked(s, out_oa);
}

int gmb_dt_abi_dateserial(int y, int m, int d, double* out_oa) {
    return gmb_dt_dateserial_checked(y, m, d, out_oa);
}

int gmb_dt_abi_timeserial(int h, int mi, int s, double* out_oa) {
    return gmb_dt_timeserial_checked(h, mi, s, out_oa);
}

int gmb_dt_abi_dateadd(const char* interval, double oa, double amount, double* out_oa) {
    if (!gmb_dt_interval_valid(interval)) return 0;
    double r = gmb_dt_dateadd(interval, oa, amount);
    if (out_oa) *out_oa = r;
    return 1;
}

int gmb_dt_abi_datediff(const char* interval, double oa1, double oa2, double* out_diff) {
    if (!gmb_dt_interval_valid(interval)) return 0;
    double r = gmb_dt_datediff(interval, oa1, oa2);
    if (out_diff) *out_diff = r;
    return 1;
}

double gmb_dt_abi_ctod(const char* s) {
    gmb_string_t a = gmb_string_alloc(s ? s : "");
    double r = gmb_dt_ctod(a);
    gmb_string_free(&a);
    return r;
}

char* gmb_dt_abi_cdow(double oa) { return gmb_dt_take(gmb_dt_cdow(oa)); }
char* gmb_dt_abi_cmonth(double oa) { return gmb_dt_take(gmb_dt_cmonth(oa)); }
char* gmb_dt_abi_dtoc(double oa) { return gmb_dt_take(gmb_dt_dtoc(oa)); }
char* gmb_dt_abi_dtos(double oa) { return gmb_dt_take(gmb_dt_dtos(oa)); }
char* gmb_dt_abi_date_string(void) { return gmb_dt_take(gmb_dt_date_string()); }
char* gmb_dt_abi_time_string(void) { return gmb_dt_take(gmb_time_string()); }

void gmb_dt_abi_free(void* p) { free(p); }
