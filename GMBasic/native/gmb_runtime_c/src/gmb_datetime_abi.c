/* ============================================================================
 * gmb_datetime_abi.c — ABI piatta per CommonLib.DateUtils (P/Invoke).
 * Delega ai kernel gmb_dt_* di gmb_datetime.c (fonte unica condivisa): qui solo
 * copia in buffer mallocato e controllo di validità dell'intervallo PRIMA di
 * chiamare gmb_dt_dateadd/datediff (che sollevano errore runtime su input non valido).
 * ============================================================================ */
#include "gmb_datetime_abi.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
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

static double gmb_dt_round_even(double x) {
    double f = floor(x);
    double d = x - f;
    if (d > 0.5) return f + 1.0;
    if (d < 0.5) return f;
    long long fi = (long long)f;
    return (fi % 2 == 0) ? f : f + 1.0;
}

int gmb_dt_abi_datediff_object(const char* interval, double oa1, double oa2,
                               long long* out_value, int* out_is_timespan) {
    if (out_value) *out_value = 0;
    if (out_is_timespan) *out_is_timespan = 0;
    if (!gmb_dt_interval_valid(interval)) return 0;
    double diff = gmb_dt_datediff(interval, oa1, oa2);
    long long ticks_per = 0;
    if (interval && interval[1] == '\0') {
        char c = (char)tolower((unsigned char)interval[0]);
        if (c == 'd') ticks_per = 864000000000LL;
        else if (c == 'h') ticks_per = 36000000000LL;
        else if (c == 'n') ticks_per = 600000000LL;
        else if (c == 's') ticks_per = 10000000LL;
    }
    if (ticks_per > 0) {
        if (out_value) *out_value = (long long)gmb_dt_round_even(diff * (double)ticks_per);
        if (out_is_timespan) *out_is_timespan = 1;
    } else {
        if (out_value) *out_value = (long long)trunc(diff);
    }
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

static char* dt_error_format(const char* fmt, const char* arg) {
    const char* a = arg ? arg : "";
    size_t cap = strlen(fmt) + strlen(a) + 1;
    char* out = (char*)malloc(cap);
    if (out) snprintf(out, cap, fmt, a);
    return out;
}

char* gmb_dt_abi_error_text(int kind, const char* arg) {
    switch (kind) {
        case 1: return dt_error_format("Invalid interval for DATEADD: '%s'.", arg);
        case 2: return dt_error_format("Invalid interval for DATEDIFF: '%s'.", arg);
        case 3: return strdup("Date values out of range.");
        case 4: return strdup("Time values out of range.");
        case 5: return dt_error_format("String '%s' was not recognized as a valid DateTime.", arg);
        default: return strdup("");
    }
}

void gmb_dt_abi_free(void* p) { free(p); }
