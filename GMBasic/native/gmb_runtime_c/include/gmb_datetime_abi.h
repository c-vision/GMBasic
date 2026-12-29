/* ============================================================================
 * gmb_datetime_abi.h — ABI piatta (char* mallocate / out-param) per
 * CommonLib.DateUtils (DateUtilsNative.cs). I kernel vivono in gmb_datetime.c.
 * ============================================================================ */
#ifndef GMB_DATETIME_ABI_H
#define GMB_DATETIME_ABI_H

#include "gmb_runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

int    gmb_dt_abi_datevalue(const char* s, double* out_oa);
int    gmb_dt_abi_stod(const char* s, double* out_oa);
int    gmb_dt_abi_dateserial(int y, int m, int d, double* out_oa);
int    gmb_dt_abi_timeserial(int h, int mi, int s, double* out_oa);
int    gmb_dt_abi_dateadd(const char* interval, double oa, double amount, double* out_oa);
int    gmb_dt_abi_datediff(const char* interval, double oa1, double oa2, double* out_diff);
/* DATEDIFF verso il tipo oggetto di CommonLib: per d/h/n/s ritorna ticks (timespan=1,
 * arrotondamento ties-to-even come Math.Round), altrimenti il valore troncato (timespan=0). */
int    gmb_dt_abi_datediff_object(const char* interval, double oa1, double oa2,
                                  long long* out_value, int* out_is_timespan);
double gmb_dt_abi_ctod(const char* s);
char*  gmb_dt_abi_cdow(double oa);
char*  gmb_dt_abi_cmonth(double oa);
char*  gmb_dt_abi_dtoc(double oa);
char*  gmb_dt_abi_dtos(double oa);
char*  gmb_dt_abi_date_string(void);
char*  gmb_dt_abi_time_string(void);
/* Messaggi errore CommonLib.DateUtils (heap, liberare con gmb_dt_abi_free):
 * 1 DATEADD intervallo (arg), 2 DATEDIFF intervallo (arg), 3 data fuori range,
 * 4 orario fuori range, 5 stringa data non valida (arg). */
char*  gmb_dt_abi_error_text(int kind, const char* arg);
void   gmb_dt_abi_free(void* p);

#ifdef __cplusplus
}
#endif

#endif /* GMB_DATETIME_ABI_H */
