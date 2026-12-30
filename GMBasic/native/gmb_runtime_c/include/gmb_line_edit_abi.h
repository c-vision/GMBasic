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
char* gmb_line_edit_abi_error_text(int kind);
void  gmb_line_edit_abi_error_free(void* p);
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

/* Classificazione tasto console per il loop ReadLine (ConsoleKeyboardService):
 * ritorna GMB_LINE_KEY_NONE (0), TEXT (1: carattere stampabile da inserire/convertire),
 * ENTER (2: completa la riga), EDIT (3: testo cambiato, ridisegnare) o MOVE (4: cursore
 * mosso). Applica già l'editing a h per BS/Del/frecce/Home/End. */
enum {
    GMB_LINE_KEY_NONE = 0,
    GMB_LINE_KEY_TEXT = 1,
    GMB_LINE_KEY_ENTER = 2,
    GMB_LINE_KEY_EDIT = 3,
    GMB_LINE_KEY_MOVE = 4
};
int   gmb_line_edit_abi_handle_key(void* h, int key_code, unsigned int key_char);

/* Input tastiera iniettato (CONSOLE.SENDKEY / headless):
 * mappa un carattere nel ConsoleKey .NET (Enter=13 per CR/LF, Backspace=8 per BS,
 * 0 per gli altri caratteri). */
int   gmb_kbd_abi_key_for_char(unsigned int ch);

/* Divide una stringa di input (unità UTF-16, come i char C#) secondo la policy headless:
 * ogni unità diversa da CR/LF diventa un tasto; CR o LF termina la riga corrente, emessa
 * solo se non vuota; la riga residua non vuota è emessa in coda.
 * out_keys: buffer UTF-16 dei tasti; out_lines: buffer piatto concatenato delle righe;
 * out_line_lens: lunghezze (unità UTF-16) di ciascuna riga; out_line_count: numero righe.
 * Ritorna 1 su successo (liberare con gmb_kbd_abi_free_split), 0 su errore. */
int   gmb_kbd_abi_split_input(const unsigned short* keys, size_t len,
                              unsigned short** out_keys, size_t* out_key_count,
                              unsigned short** out_lines, size_t** out_line_lens,
                              size_t* out_line_count);
void  gmb_kbd_abi_free_split(unsigned short* keys, unsigned short* lines, size_t* line_lens);

#ifdef __cplusplus
}
#endif

#endif /* GMB_LINE_EDIT_ABI_H */
