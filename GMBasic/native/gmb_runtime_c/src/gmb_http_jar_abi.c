/* ============================================================================
 * gmb_http_jar_abi.c — ABI handle del jar cookie condiviso per CommonLib.Http.CookieJar.
 * ============================================================================ */
#include "gmb_http_jar_abi.h"
#include "gmb_network.h"
#include <stdlib.h>

static void jar_free_values(gmb_dict_t* d)
{
    if (!d) return;
    for (size_t i = 0; i < d->count; i++)
    {
        if (d->items[i].value.kind == GMB_TYPE_STRING && d->items[i].value.v_string.data)
            free(d->items[i].value.v_string.data);
    }
    gmb_dict_clear(d);
}

void* gmb_http_jar_abi_new(void)
{
    gmb_dict_t* d = (gmb_dict_t*)malloc(sizeof(*d));
    if (!d) return NULL;
    *d = gmb_dict_new();
    return d;
}

void gmb_http_jar_abi_free(void* jar)
{
    if (!jar) return;
    gmb_dict_t* d = (gmb_dict_t*)jar;
    jar_free_values(d);
    gmb_dict_free(d);
    free(d);
}

void gmb_http_jar_abi_clear(void* jar)
{
    if (!jar) return;
    jar_free_values((gmb_dict_t*)jar);
}

char* gmb_http_jar_abi_header(void* jar)
{
    if (!jar) return NULL;
    return gmb_http_jar_cookie_header((const gmb_dict_t*)jar);
}

void gmb_http_jar_abi_capture(void* jar, const char* headers_block)
{
    if (!jar || !headers_block) return;
    gmb_http_jar_capture((gmb_dict_t*)jar, headers_block);
}

void gmb_http_jar_abi_free_str(char* s) { free(s); }
