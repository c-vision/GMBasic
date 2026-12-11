/* native/gmb_runtime_c/src/parser/gmb_parser_stmt_goto.c — speculare a
 * Parser.Stmt.Goto.cs: GOTO <label> e GOSUB <label>. */
#include "gmb_parser_internal.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Nome del token per il messaggio "but found X." — parità col parser C#, che stampa il
 * nome del TokenKind (es. `Newline`, `Done`). Per i simboli/parole usa la grafia del
 * sorgente con l'iniziale maiuscola; fine riga/file/':' hanno un nome esplicito. */
static const char* label_tok_name(const gmb_token_t* t, char* buf, size_t cap)
{
    switch (t->kind) {
        case GMB_TOK_Newline: return "Newline";
        case GMB_TOK_Eof:     return "Eof";
        case GMB_TOK_Colon:   return "Colon";
        default: break;
    }
    size_t n = t->lexeme ? (size_t)t->length : 0;
    if (n >= cap) n = cap - 1;
    for (size_t i = 0; i < n; i++) {
        unsigned char ch = (unsigned char)t->lexeme[i];
        buf[i] = (i == 0) ? (char)toupper(ch) : (char)ch;
    }
    buf[n] = 0;
    return buf;
}

/* Legge la destinazione di GOTO/GOSUB/ON … GOTO: SOLO un numero di riga o un
 * identificatore (parità `Consume(TokenKind.Number, TokenKind.Identifier)` del parser C#).
 * Prima qualunque token veniva copiato come etichetta: `GOTO done` (parola riservata DONE)
 * produceva un salto a `lbl_done` mai dichiarata e C invalido, invece di un errore. */
static char* read_label(gmb_parser_t* p, int line)
{
    const gmb_token_t* lbl = gmb_p_cur(p);
    if (!lbl) return NULL;
    if (lbl->kind != GMB_TOK_Identifier && lbl->kind != GMB_TOK_Number) {
        char m[200], nm[80];
        snprintf(m, sizeof m, "Expected Number or Identifier but found %s.",
                 label_tok_name(lbl, nm, sizeof nm));
        gmb_p_set_err(p, m, line);
        gmb_p_adv(p);   /* consuma: evita loop di parsing sulla stessa riga */
        return NULL;
    }
    char* s = (char*)malloc((size_t)lbl->length + 1);
    memcpy(s, lbl->lexeme, (size_t)lbl->length);
    s[lbl->length] = 0;
    gmb_p_adv(p);
    return s;
}

/* GOTO <label> */
gmb_stmt_t* gmb_p_parse_goto(gmb_parser_t* p, int line)
{
    gmb_stmt_t* s = gmb_stmt_new(GMB_STMT_GOTO, line);
    s->target_label = read_label(p, line);
    return s;
}

/* GOSUB <label> */
gmb_stmt_t* gmb_p_parse_gosub(gmb_parser_t* p, int line)
{
    gmb_stmt_t* s = gmb_stmt_new(GMB_STMT_GOSUB, line);
    s->target_label = read_label(p, line);
    return s;
}
