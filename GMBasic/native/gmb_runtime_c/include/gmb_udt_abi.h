/* ============================================================================
 * gmb_udt_abi.h — ABI piatta per CommonLib.UdtUtils (P/Invoke):
 * registro handle VARPTR/STRPTR (stesso spazio handle della VM/C, >= 0x100000)
 * e calcolo dell'allineamento UDT. Stato condiviso/thread-safe nel runtime C.
 * ============================================================================ */
#ifndef GMB_UDT_ABI_H
#define GMB_UDT_ABI_H

#include "gmb_runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

long long gmb_udt_varptr(long long key);
int       gmb_udt_aligned(const int* sizes, int count);

#ifdef __cplusplus
}
#endif

#endif /* GMB_UDT_ABI_H */
