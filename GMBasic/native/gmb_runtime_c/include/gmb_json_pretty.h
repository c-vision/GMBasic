/* ============================================================================
 * gmb_json_pretty.h — pretty-print JSON in formato System.Text.Json WriteIndented
 * (oggetti/array non vuoti su più righe, 2 spazi per livello, vuoti inline).
 * ============================================================================ */
#ifndef GMB_JSON_PRETTY_H
#define GMB_JSON_PRETTY_H

#ifdef __cplusplus
extern "C" {
#endif

/* Ritorna stringa heap (free) o NULL su input NULL/OOM. */
char* gmb_json_pretty_csharp(const char* src);

#ifdef __cplusplus
}
#endif

#endif /* GMB_JSON_PRETTY_H */
