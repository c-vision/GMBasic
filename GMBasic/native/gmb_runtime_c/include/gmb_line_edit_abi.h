/* ============================================================================
 * gmb_line_edit_abi.h — editor di riga testuale condiviso per CommonLib.Keyboard
 * (buffer di code point + cursore; Backspace/Delete/frecce/Home/End).
 * ============================================================================ */
#ifndef GMB_LINE_EDIT_ABI_H
#define GMB_LINE_EDIT_ABI_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

void* gmb_line_edit_abi_new(void);
void  gmb_line_edit_abi_free(void* h);
char* gmb_line_edit_abi_text(void* h);
void  gmb_line_edit_abi_free_str(char* s);
int   gmb_line_edit_abi_cursor(void* h);
int   gmb_line_edit_abi_length(void* h);
void  gmb_line_edit_abi_set_cursor(void* h, int pos);
void  gmb_line_edit_abi_insert(void* h, unsigned int ch);
/* Sostituisce il testo con una stringa UTF-8 (decodifica i code point in C). */
void  gmb_line_edit_abi_set_text(void* h, const char* text);
/* Applica un tasto di editing (ConsoleKey: BS=8, Del=46, Left=37, Right=39,
 * Home=36, End=35). Ritorna 1 = testo cambiato, 2 = cursore mosso, 0 = no-op. */
int   gmb_line_edit_abi_apply_key(void* h, int key_code);

#ifdef __cplusplus
}
#endif

#endif /* GMB_LINE_EDIT_ABI_H */
