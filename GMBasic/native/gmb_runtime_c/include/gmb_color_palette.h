/* ============================================================================
 * gmb_color_palette.h — registro palette condiviso (CommonLib.Screens.PaletteManager).
 * ============================================================================ */
#ifndef GMB_PALETTE_H
#define GMB_PALETTE_H

#ifdef __cplusplus
extern "C" {
#endif

/* Validazione nome palette: 0 ok, 1 null, 2 vuoto/solo whitespace. */
int gmb_color_palette_name_status(const char* name);
/* Registra/sostituisce una palette (nome case-insensitive). rgb = count*3 byte.
 * Ritorna 1 ok, 0 errore. */
int gmb_color_palette_register(const char* name, const unsigned char* rgb, int count);
/* Numero di colori della palette, o -1 se assente. */
int gmb_color_palette_count(const char* name);
/* Copia fino a cap_colors colori in out (rgb piatto). Ritorna colori copiati o -1. */
int gmb_color_palette_get(const char* name, unsigned char* out, int cap_colors);
/* Appiattisce righe RGB (puntatori + lunghezze, count righe) in out (count*3 byte):
 * riga null/vuota → nero (0,0,0), canali mancanti → 0. */
void gmb_color_palette_flatten_rows(const unsigned char* const* rows, const int* lens,
                                    int count, unsigned char* out);
/* Messaggi errore palette (heap, gmb_color_palette_error_free):
 * kind 1 vuoto, 2 registrazione fallita (name), 3 palette non trovata (name), 4 resolve fallita. */
char* gmb_color_palette_error_text(int kind, const char* name);
void  gmb_color_palette_error_free(void* p);

#ifdef __cplusplus
}
#endif

#endif /* GMB_PALETTE_H */
