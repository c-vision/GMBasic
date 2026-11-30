/* native/gmb_runtime_c/src/parser/gmb_parser_stmt_branches.c — speculare a
 * Parser.Stmt.Branches.cs: IF/THEN/ELSE/END IF e SELECT CASE. */
#include "gmb_parser_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static const gmb_tokenkind_t gmb_tk_nx2_end_toks[] = { GMB_TOK_Newline, GMB_TOK_Colon, GMB_TOK_Eof };
/* ParseMatchValueExpr del parser C#: gerarchia completa MENO il delimitatore `=>` della
 * clausola e le postfisse IS/HAS/IN (vedi gmb_parser_expressions.c). Serve solo a questo file. */
gmb_expr_t* gmb_p_parse_match_value(gmb_parser_t* p);   /* ParseMatchValueExpr */
/* Classificazione del tipo dopo `IS` (numerico/STRING), usata sia dal blocco MATCH sia da
 * SELECT CASE. Definita più sotto in questo stesso file. */
static int gmb_match_type_is_numeric(gmb_tokenkind_t k);
static int gmb_match_type_is_date(gmb_tokenkind_t k);   /* definita più sotto: usata prima */
static int gmb_tk_nx2_end_in(gmb_tokenkind_t k)
{
    for (unsigned i = 0; i < sizeof(gmb_tk_nx2_end_toks) / sizeof(gmb_tk_nx2_end_toks[0]); i++)
        if (gmb_tk_nx2_end_toks[i] == k) return 1;
    return 0;
}

/* IF <cond> THEN ... [ELSE ...] END IF (multiline) o IF <cond> THEN <stmt> [ELSE <stmt>] */
gmb_stmt_t* gmb_p_parse_if(gmb_parser_t* p, int line, bool* multiline)
{
    gmb_stmt_t* s = gmb_stmt_new(GMB_STMT_IF, line);
    s->cond = gmb_p_parse_expr(p);
    int had_then = 0;
    if (!gmb_p_tok_is_keyword(gmb_p_cur(p), "Then") && !gmb_p_check(p, GMB_TOK_Then)) {
        /* IF cond GOTO label / GOSUB ... (senza THEN) — forma Clipper */
        if (gmb_p_cur(p) && (gmb_p_cur(p)->kind == GMB_TOK_Goto || gmb_p_cur(p)->kind == GMB_TOK_Gosub)) {
            /* inline a statement singolo: il resto della riga dopo ':' è fuori dall'IF */
        } else { gmb_p_set_err(p, "atteso THEN", line); return s; }
    } else {
        gmb_p_adv(p);
        had_then = 1;
    }
    gmb_stmt_list_t then_list = gmb_p_stmt_list_new();
    if (gmb_p_check(p, GMB_TOK_Newline) || gmb_p_at_end(p)) {
        *multiline = true;
        gmb_p_parse_block(p, &then_list, GMB_TOK_Else, "Else", line);
        if (gmb_p_cur(p) && (gmb_p_cur(p)->kind == GMB_TOK_ElseIf || gmb_p_tok_is_keyword(gmb_p_cur(p), "ElseIf"))) {
            /* ELSEIF: chain come IF annidato nel ramo else (consuma fino a ELSE/END IF) */
            gmb_stmt_list_t else_list = gmb_p_stmt_list_new();
            for (;;) {
                if (!(gmb_p_cur(p) && (gmb_p_cur(p)->kind == GMB_TOK_ElseIf || gmb_p_tok_is_keyword(gmb_p_cur(p), "ElseIf")))) break;
                gmb_p_adv(p);   /* ELSEIF */
                bool mlx;
                gmb_stmt_t* nested = gmb_p_parse_if(p, p->pos > 0 ? p->toks[p->pos - 1].line : line, &mlx);
                gmb_p_stmt_list_add(&else_list, nested);
            }
            if (gmb_p_cur(p) && (gmb_p_cur(p)->kind == GMB_TOK_Else || gmb_p_tok_is_keyword(gmb_p_cur(p), "Else"))) {
                gmb_p_adv(p);
                gmb_stmt_list_t more = gmb_p_stmt_list_new();
                gmb_p_parse_block(p, &more, GMB_TOK_EndIf, "EndIf", line);
                for (int i = 0; i < more.n; i++) gmb_p_stmt_list_add(&else_list, more.items[i]);
                free(more.items);
            }
            if (gmb_p_cur(p) && (gmb_p_cur(p)->kind == GMB_TOK_EndIf || gmb_p_tok_is_keyword(gmb_p_cur(p), "EndIf"))) gmb_p_adv(p);
            else if (gmb_p_at_end_compound(p, GMB_TOK_If)) { gmb_p_adv(p); gmb_p_adv(p); }
            s->else_body = else_list.items; s->n_else = else_list.n;
        } else if (gmb_p_cur(p) && (gmb_p_cur(p)->kind == GMB_TOK_Else || gmb_p_tok_is_keyword(gmb_p_cur(p), "Else"))) {
            gmb_p_adv(p);
            gmb_stmt_list_t else_list = gmb_p_stmt_list_new();
            gmb_p_parse_block(p, &else_list, GMB_TOK_EndIf, "EndIf", line);
            if (gmb_p_cur(p) && (gmb_p_cur(p)->kind == GMB_TOK_EndIf || gmb_p_tok_is_keyword(gmb_p_cur(p), "EndIf"))) gmb_p_adv(p);
            else if (gmb_p_at_end_compound(p, GMB_TOK_If)) { gmb_p_adv(p); gmb_p_adv(p); }
            s->else_body = else_list.items; s->n_else = else_list.n;
        } else {
            if (gmb_p_cur(p) && (gmb_p_cur(p)->kind == GMB_TOK_EndIf || gmb_p_tok_is_keyword(gmb_p_cur(p), "EndIf"))) gmb_p_adv(p);
            else if (gmb_p_at_end_compound(p, GMB_TOK_If)) { gmb_p_adv(p); gmb_p_adv(p); }
        }
    } else if (had_then) {
        bool ml2 = false;
        /* ramo THEN inline: statement separati da ':' finché ELSE / END IF / fine riga
         * (tutta la sequenza appartiene al ramo — verificato su oracolo PCodeVM) */
        for (;;) {
            if (gmb_p_cur(p) && (gmb_p_cur(p)->kind == GMB_TOK_Else || gmb_p_tok_is_keyword(gmb_p_cur(p), "Else"))) break;
            /* THEN <numero> = GOTO implicito a riga (parity PCodeVM) */
            if (gmb_p_cur(p) && gmb_p_cur(p)->kind == GMB_TOK_Number) {
                gmb_stmt_t* g = gmb_stmt_new(GMB_STMT_GOTO, line);
                g->target_label = gmb_p_tok_strdup(gmb_p_cur(p));
                gmb_p_adv(p);
                gmb_p_stmt_list_add(&then_list, g);
                continue;   /* eventuale ': ELSE' seguente ancora gestito dal loop */
            }
            /* THEN <identificatore nudo> = GOTO implicito a etichetta */
            if (gmb_p_cur(p) && gmb_p_cur(p)->kind == GMB_TOK_Identifier) {
                const gmb_token_t* nx2 = gmb_p_peek(p, 1);
                if (!nx2 || gmb_tk_nx2_end_in(nx2->kind) || gmb_p_tok_is_keyword(nx2, "Else")) {
                    gmb_stmt_t* g = gmb_stmt_new(GMB_STMT_GOTO, line);
                    g->target_label = gmb_p_tok_strdup(gmb_p_cur(p));
                    gmb_p_adv(p);
                    gmb_p_stmt_list_add(&then_list, g);
                    continue;
                }
            }
            gmb_stmt_t* inline_stmt = gmb_p_parse_stmt(p, &ml2);
            if (inline_stmt) gmb_p_stmt_list_add(&then_list, inline_stmt);
            if (gmb_p_check(p, GMB_TOK_Colon)) {
                gmb_p_adv(p);
                if (gmb_p_cur(p) && (gmb_p_cur(p)->kind == GMB_TOK_Else || gmb_p_tok_is_keyword(gmb_p_cur(p), "Else"))) break;
                continue;
            }
            break;
        }
        if (gmb_p_cur(p) && (gmb_p_cur(p)->kind == GMB_TOK_Else || gmb_p_tok_is_keyword(gmb_p_cur(p), "Else"))) {
            gmb_p_adv(p);
            if (gmb_p_check(p, GMB_TOK_Colon)) gmb_p_adv(p);
            gmb_stmt_list_t else_list = gmb_p_stmt_list_new();
            for (;;) {
                /* ELSE <numero> = GOTO implicito a riga (parity PCodeVM) */
                if (gmb_p_cur(p) && gmb_p_cur(p)->kind == GMB_TOK_Number) {
                    gmb_stmt_t* g = gmb_stmt_new(GMB_STMT_GOTO, line);
                    g->target_label = gmb_p_tok_strdup(gmb_p_cur(p));
                    gmb_p_adv(p);
                    gmb_p_stmt_list_add(&else_list, g);
                    break;
                }
                /* ELSE <identificatore nudo> = GOTO implicito a etichetta */
                if (gmb_p_cur(p) && gmb_p_cur(p)->kind == GMB_TOK_Identifier) {
                    const gmb_token_t* nx2 = gmb_p_peek(p, 1);
                    if (!nx2 || gmb_tk_nx2_end_in(nx2->kind) || gmb_p_tok_is_keyword(nx2, "Else")) {
                        gmb_stmt_t* g = gmb_stmt_new(GMB_STMT_GOTO, line);
                        g->target_label = gmb_p_tok_strdup(gmb_p_cur(p));
                        gmb_p_adv(p);
                        gmb_p_stmt_list_add(&else_list, g);
                        break;
                    }
                }
                gmb_stmt_t* el = gmb_p_parse_stmt(p, &ml2);
                if (el) gmb_p_stmt_list_add(&else_list, el);
                if (gmb_p_check(p, GMB_TOK_Colon)) { gmb_p_adv(p); continue; }
                break;
            }
            s->else_body = else_list.items; s->n_else = else_list.n;
        }
        /* END IF opzionale sulla stessa riga (inline IF con terminatore esplicito) */
        if (gmb_p_cur(p) && (gmb_p_cur(p)->kind == GMB_TOK_EndIf || gmb_p_tok_is_keyword(gmb_p_cur(p), "EndIf"))) gmb_p_adv(p);
        else if (gmb_p_at_end_compound(p, GMB_TOK_If)) { gmb_p_adv(p); gmb_p_adv(p); }
    } else {
        bool ml2 = false;
        /* forma Clipper senza THEN (parity PCodeVM): SOLO il primo statement è
         * condizionato; il resto della riga dopo ':' è incondizionato (in coda) */
        gmb_stmt_t* first = gmb_p_parse_stmt(p, &ml2);
        if (first) gmb_p_stmt_list_add(&then_list, first);
        for (;;) {
            if (gmb_p_at_end(p)) break;
            const gmb_token_t* ct = gmb_p_cur(p);
            if (ct->kind == GMB_TOK_Newline || ct->kind == GMB_TOK_Eof) break;
            if (gmb_p_check(p, GMB_TOK_Colon)) { gmb_p_adv(p); continue; }
            bool mlx = false;
            gmb_stmt_t* extra = gmb_p_parse_stmt(p, &mlx);
            if (extra) gmb_p_queue_stmt(p, extra);
            if (!gmb_p_check(p, GMB_TOK_Colon)) break;
        }
    }
    s->then_body = then_list.items; s->n_then = then_list.n;
    return s;
}

/* SELECT CASE <expr> ... CASE <tests> ... CASE ELSE ... END SELECT */
gmb_stmt_t* gmb_p_parse_select_case(gmb_parser_t* p, int line, bool* multiline)
{
    gmb_stmt_t* s = gmb_stmt_new(GMB_STMT_SELECT, line);
    if (gmb_p_cur(p) && (gmb_p_cur(p)->kind == GMB_TOK_Case || gmb_p_tok_is_keyword(gmb_p_cur(p), "Case"))) gmb_p_adv(p);
    s->cond = gmb_p_parse_expr(p);
    *multiline = true;
    int cap_cases = 0;
    for (;;) {
        gmb_p_skip_eol(p);
        if (gmb_p_at_end(p)) break;
        const gmb_token_t* t = gmb_p_cur(p);
        if (t->kind == GMB_TOK_End) {
            gmb_p_adv(p);
            if (gmb_p_cur(p) && (gmb_p_cur(p)->kind == GMB_TOK_Select || gmb_p_tok_is_keyword(gmb_p_cur(p), "Select"))) gmb_p_adv(p);
            break;
        }
        if (t->kind == GMB_TOK_Case || gmb_p_tok_is_keyword(t, "Case")) {
            gmb_p_adv(p);
            gmb_stmt_t* c = gmb_stmt_new(GMB_STMT_CASE, line);
            int cap_tests = 0;
            if (gmb_p_tok_is_keyword(gmb_p_cur(p), "Else")) {
                gmb_p_adv(p);
                c->case_else = true;
            } else {
                for (;;) {
                    if (c->n_case_tests >= cap_tests) {
                        cap_tests = cap_tests ? cap_tests * 2 : 4;
                        c->case_tests = (gmb_expr_t**)realloc(c->case_tests, (size_t)cap_tests * sizeof(gmb_expr_t*));
                        c->case_hi = (gmb_expr_t**)realloc(c->case_hi, (size_t)cap_tests * sizeof(gmb_expr_t*));
                        c->case_cmp = (char**)realloc(c->case_cmp, (size_t)cap_tests * sizeof(char*));
                    }
                    const char* is_op = NULL;
                    if (gmb_p_cur(p) && gmb_p_cur(p)->kind == GMB_TOK_Is) {
                        /* CASE IS <op> <val> — comparazione esplicita (=, <>, >, <, >=, <=).
                         * Prima di questo fix `IS > 20` veniva ingerito da gmb_p_parse_expr
                         * come espressione qualunque (case_cmp restava sempre NULL, mai
                         * popolato) e il test cadeva sempre in CASE ELSE — vedi 
                         * "(open) - C99Native-Select-Case-IS-Comparison.md". */
                        gmb_p_adv(p);
                        const gmb_token_t* ot = gmb_p_cur(p);
                        if (ot) {
                            switch (ot->kind) {
                                case GMB_TOK_GreaterThan: is_op = ">"; break;
                                case GMB_TOK_GreaterEqual: is_op = ">="; break;
                                case GMB_TOK_LessThan: is_op = "<"; break;
                                case GMB_TOK_LessEqual: is_op = "<="; break;
                                case GMB_TOK_NotEqual: is_op = "<>"; break;
                                case GMB_TOK_Equal: is_op = "="; break;
                                default: break;
                            }
                            if (is_op) gmb_p_adv(p);
                        }
                    }
                    /* CASE IS NOTHING|NIL e CASE IS <tipo> [AS var] — parità con il pattern
                     * MATCH (EmitMatchTypeTest/emit_match_case_test). Senza questo blocco
                     * `IS` finiva in gmb_p_parse_expr come lato sinistro nudo e le clausole
                     * non entravano MAI (il tipo noto non è un pattern di valore). */
                    const gmb_token_t* sto = gmb_p_cur(p);
                    int is_nothing = (!is_op && sto && (sto->kind == GMB_TOK_Nil || gmb_p_tok_is_keyword(sto, "Nothing")));
                    int is_type_num = (!is_op && sto && sto->kind != GMB_TOK_StringType
                                       && gmb_match_type_is_numeric(sto->kind));
                    int is_type_date = (!is_op && sto && gmb_match_type_is_date(sto->kind));
                    if (is_nothing) {
                        gmb_p_adv(p);
                        /* test sul SELETTORE già caricato: NULL non emette un secondo
                         * operando (stessa convenzione di CASE ELSE nel MATCH). */
                        c->case_tests[c->n_case_tests] = NULL;
                        c->case_hi[c->n_case_tests] = NULL;
                        c->case_cmp[c->n_case_tests] = strdup("IS_NOTHING");
                        c->n_case_tests++;
                        if (gmb_p_cur(p) && (gmb_p_cur(p)->kind == GMB_TOK_To || gmb_p_tok_is_keyword(gmb_p_cur(p), "To"))) {
                            gmb_p_adv(p);
                            c->case_hi[c->n_case_tests - 1] = gmb_p_parse_expr(p);
                        }
                    } else if (is_type_num || is_type_date || (!is_op && sto && sto->kind == GMB_TOK_StringType)) {
                        gmb_p_adv(p);
                        /* CASE IS <tipo> AS var: cattura senza significato nello switch
                         * (ogni test vive in un `if` stretto, nessuna variabile di durata
                         * più ampia) → si salta il nome per non confondere il parser. */
                        if (gmb_p_cur(p) && gmb_p_cur(p)->kind == GMB_TOK_As) {
                            gmb_p_adv(p);
                            if (gmb_p_cur(p) && gmb_p_cur(p)->kind == GMB_TOK_Identifier) gmb_p_adv(p);
                        }
                        c->case_tests[c->n_case_tests] = NULL;
                        c->case_hi[c->n_case_tests] = NULL;
                        c->case_cmp[c->n_case_tests] = strdup(is_type_date ? "IS_TYPE_DATE"
                                                           : is_type_num ? "IS_TYPE_NUM" : "IS_TYPE_STR");
                        c->n_case_tests++;
                        if (gmb_p_cur(p) && (gmb_p_cur(p)->kind == GMB_TOK_To || gmb_p_tok_is_keyword(gmb_p_cur(p), "To"))) {
                            gmb_p_adv(p);
                            c->case_hi[c->n_case_tests - 1] = gmb_p_parse_expr(p);
                        }
                    } else {
                        c->case_tests[c->n_case_tests] = gmb_p_parse_expr(p);
                        c->case_hi[c->n_case_tests] = NULL;
                        c->case_cmp[c->n_case_tests] = is_op ? strdup(is_op) : NULL;
                        if (gmb_p_cur(p) && (gmb_p_cur(p)->kind == GMB_TOK_To || gmb_p_tok_is_keyword(gmb_p_cur(p), "To"))) {
                            /* CASE 5 TO 10 — range: preserva il limite superiore */
                            gmb_p_adv(p);
                            c->case_hi[c->n_case_tests] = gmb_p_parse_expr(p);
                        }
                        c->n_case_tests++;
                    }
                    if (!gmb_p_match(p, GMB_TOK_Comma)) break;
                }
            }
            /* Clipper SWITCH: CASE <val> => body (senza END SELECT) — estensione nativa
             * intenzionale, non tocca la regola sotto. */
            bool clipper_arrow = gmb_p_cur(p) && (gmb_p_cur(p)->kind == GMB_TOK_FatArrow || gmb_p_cur(p)->kind == GMB_TOK_Arrow);
            if (clipper_arrow) gmb_p_adv(p);
            /* Parità col parser canonico (common/Parser/Parser.Stmt.Branches.cs:502,
             * "Expected newline after CASE conditions."): il body di un CASE standard è
             * SEMPRE block-form, mai su riga singola con ':' dopo la condizione — IL/PCode
             * rifiutano `CASE IS > 20: r = "gt"` con un errore di parse dedicato. Prima di
             * questo fix il C99Native accettava silenziosamente quella sintassi (con
             * risultato CORRETTO, ma divergente: un programma valido su C99Native falliva
             * la compilazione su IL/PCode) — vedi 
             * "(open) - C99Native-Select-Case-IS-Comparison.md", richiesta utente di
             * coerenza multi-backend. Non tocca `CASE ... => body` (Clipper, sopra).*/
            if (!clipper_arrow && gmb_p_cur(p) && gmb_p_cur(p)->kind == GMB_TOK_Colon) {
                gmb_p_set_err(p, c->case_else ? "Expected newline after 'CASE ELSE'." : "Expected newline after CASE conditions.", gmb_p_cur(p)->line);
                return s;
            }
            gmb_stmt_list_t body = gmb_p_stmt_list_new();
            gmb_p_parse_block(p, &body, GMB_TOK_Case, "Case", line);
            c->case_body = body.items; c->n_case_body = body.n;
            if (s->n_select_cases >= cap_cases) { cap_cases = cap_cases ? cap_cases * 2 : 4; s->select_cases = (gmb_stmt_t**)realloc(s->select_cases, (size_t)cap_cases * sizeof(gmb_stmt_t*)); }
            s->select_cases[s->n_select_cases++] = c;
            continue;
        }
        gmb_p_adv(p);
    }
    return s;
}

/* Token di tipo NUMERICO accettati dal pattern `CASE IS <tipo>` del MATCH: qualunque tipo
 * numerico supera il test su qualunque altro tipo numerico (kind runtime, non tipo statico),
 * esattamente come EmitMatchTypeTest (IL) e il ramo p-code. BOOLEAN è numerico come BitType
 * nel backend IL (IlConversion.IsNumeric). */
static int gmb_match_type_is_numeric(gmb_tokenkind_t k)
{
    switch (k) {
        case GMB_TOK_Integer: case GMB_TOK_Long: case GMB_TOK_Double: case GMB_TOK_Single:
        case GMB_TOK_Currency: case GMB_TOK_Byte: case GMB_TOK_SByte: case GMB_TOK_Quad:
        case GMB_TOK_UQuad: case GMB_TOK_ULong: case GMB_TOK_UInteger: case GMB_TOK_Bit:
        case GMB_TOK_Boolean:
            return 1;
        default:
            return 0;
    }
}

/* DATA/DATETIME in `CASE IS <tipo>`: KIND data/ora (canone gmb_val_kind_is_date), non il
 * generico "numerico" — `d IS DATE` deve fallire su un numero nudo. */
static int gmb_match_type_is_date(gmb_tokenkind_t k)
{
    return k == GMB_TOK_Date || k == GMB_TOK_DateTime;
}

/* MATCH <expr> ... CASE <pattern> => body ... END MATCH (pattern matching stile Rust).
 * Speculare a Parser.Stmt.Branches.cs (ParseMatchStatement) e a Compiler.VisitMatchStatement:
 * l'espressione è valutata UNA volta, ogni clausola ha UN test (niente liste OR-ate) e
 * matcha se il test è vero; `CASE _` matcha sempre e chiude la ricerca (un CASE _ seguito
 * da altre clausole rende irraggiungibile quelle dopo, come nelle altre gambe).
 * Pattern riconosciuti: valore semplice, range `lo TO hi`, `CASE IS <op> val`,
 * `CASE IS NOTHING|NIL`, `CASE IS <tipo numerico|STRING>`, `CASE valore AS var [WHEN cond]`,
 * `CASE IS <tipo> AS var [WHEN cond]` e `CASE _`. Nel MATCH i pattern di tipo e nullo sono
 * codificati in case_cmp ("IS_TYPE_NUM"/"IS_TYPE_STR"/"IS_NOTHING"), la cattura in
 * case_bind e il filtro in case_when. */
gmb_stmt_t* gmb_p_parse_match(gmb_parser_t* p, int line, bool* multiline)
{
    gmb_stmt_t* s = gmb_stmt_new(GMB_STMT_MATCH, line);
    gmb_p_adv(p);   /* MATCH */
    s->cond = gmb_p_parse_expr(p);
    /* `MATCH TRUE`: ogni clausola è una CONDIZIONE (canone comune alle 4 gambe), quindi
     * `CASE <espressione>` (es. `CASE a IS STRING`) è il test così com'è: niente pattern
     * di valore, niente `=>` obbligatorio (il corpo sta sulla riga seguente). */
    int true_match = (s->cond && s->cond->kind == GMB_EXPR_CALL && s->cond->var
                      && strcmp(s->cond->var, "_true_") == 0);
    *multiline = true;
    int cap_cases = 0;
    for (;;) {
        gmb_p_skip_eol(p);
        if (gmb_p_at_end(p)) { gmb_p_set_err(p, "blocco MATCH non terminato (manca END MATCH)", line); return s; }
        const gmb_token_t* t = gmb_p_cur(p);
        if (t->kind == GMB_TOK_EndMatch || (t->kind == GMB_TOK_End && gmb_p_tok_is_soft_keyword(gmb_p_peek(p, 1), "MATCH"))) {
            gmb_p_adv(p);                                   /* END */
            if (t->kind == GMB_TOK_End) gmb_p_adv(p);        /* MATCH */
            break;
        }
        if (t->kind == GMB_TOK_End) {
            /* END nudo: terminatore universale (chiude anche il MATCH, come i blocchi) */
            gmb_p_adv(p);
            if (gmb_p_cur(p) && (gmb_p_cur(p)->kind == GMB_TOK_Match || gmb_p_tok_is_keyword(gmb_p_cur(p), "Match"))) gmb_p_adv(p);
            break;
        }
        if (!(t->kind == GMB_TOK_Case || gmb_p_tok_is_keyword(t, "Case"))) {
            /* END <parola non gestita> (es. un END SELECT che chiude un blocco esterno) o
             * qualunque altro statement: il blocco MATCH si chiude qui, l'END resta al
             * chiamante — così un errore di nesting si vede al blocco di competenza e non
             * qui (parità con gmb_p_parse_block: END <parola> termina il blocco). */
            if (t->kind == GMB_TOK_End) break;
            gmb_p_set_err(p, "atteso CASE o END MATCH nel blocco MATCH", t->line);
            return s;
        }
        gmb_p_adv(p);   /* CASE */
        gmb_stmt_t* c = gmb_stmt_new(GMB_STMT_CASE, t->line);
        c->case_tests = (gmb_expr_t**)calloc(1, sizeof(gmb_expr_t*));
        c->case_hi = (gmb_expr_t**)calloc(1, sizeof(gmb_expr_t*));
        c->case_cmp = (char**)calloc(1, sizeof(char*));
        const gmb_token_t* pc = gmb_p_cur(p);
        /* CASE _ (wildcard): matcha sempre — `else` perché il wildcard chiude la ricerca */
        if (pc && pc->kind == GMB_TOK_Identifier && pc->length == 1 && pc->lexeme[0] == '_') {
            gmb_p_adv(p);
            c->case_else = true;
        } else if (pc && pc->kind == GMB_TOK_Is) {
            /* CASE IS <op> val — comparazione esplicita (stessa lettura di SELECT CASE)
             * | CASE IS NOTHING/NIL — pattern nullo
             * | CASE IS <tipo> [AS var] [WHEN cond] — type pattern (kind runtime). */
            gmb_p_adv(p);
            const gmb_token_t* ot = gmb_p_cur(p);
            const char* is_op = NULL;
            if (ot) {
                switch (ot->kind) {
                    case GMB_TOK_GreaterThan: is_op = ">"; break;
                    case GMB_TOK_GreaterEqual: is_op = ">="; break;
                    case GMB_TOK_LessThan: is_op = "<"; break;
                    case GMB_TOK_LessEqual: is_op = "<="; break;
                    case GMB_TOK_NotEqual: is_op = "<>"; break;
                    case GMB_TOK_Equal: is_op = "="; break;
                    default: break;
                }
                if (is_op) gmb_p_adv(p);
            }
            if (is_op) {
                c->case_tests[0] = gmb_p_parse_match_value(p);
                c->case_cmp[0] = strdup(is_op);
            } else if (ot && ot->kind == GMB_TOK_Nil) {
                /* CASE IS NOTHING / NIL */
                gmb_p_adv(p);
                c->case_tests[0] = NULL;
                c->case_cmp[0] = strdup("IS_NOTHING");
            } else if (ot && (ot->kind == GMB_TOK_StringType || gmb_match_type_is_date(ot->kind)
                              || gmb_match_type_is_numeric(ot->kind))) {
                /* CASE IS <tipo>: il tipo è controllato a RUNTIME per kind (NUMERO/STRINGA/DATA),
                 * non staticamente — parità con EmitMatchTypeTest (IL) e il p-code. */
                c->case_tests[0] = NULL;
                c->case_cmp[0] = strdup(ot->kind == GMB_TOK_StringType ? "IS_TYPE_STR"
                                     : gmb_match_type_is_date(ot->kind) ? "IS_TYPE_DATE" : "IS_TYPE_NUM");
                gmb_p_adv(p);
                /* AS var (o var nuda, come il parser C#) */
                if (gmb_p_cur(p) && gmb_p_cur(p)->kind == GMB_TOK_As) {
                    gmb_p_adv(p);
                    const gmb_token_t* bt = gmb_p_cur(p);
                    if (!bt || bt->kind != GMB_TOK_Identifier) {
                        gmb_p_set_err(p, "atteso nome di variabile dopo 'AS' nel CASE IS", t->line);
                        gmb_stmt_free(c);
                        return s;
                    }
                    c->case_bind = gmb_p_tok_strdup(bt);
                    gmb_p_adv(p);
                } else if (gmb_p_cur(p) && gmb_p_cur(p)->kind == GMB_TOK_Identifier) {
                    c->case_bind = gmb_p_tok_strdup(gmb_p_cur(p));
                    gmb_p_adv(p);
                }
                /* WHEN <cond> */
                if (gmb_p_cur(p) && gmb_p_cur(p)->kind == GMB_TOK_When) {
                    gmb_p_adv(p);
                    c->case_when = gmb_p_parse_match_value(p);
                }
            } else {
                gmb_p_set_err(p, "CASE IS <tipo> supporta solo tipi numerici, STRING e NIL/NOTHING", t->line);
                gmb_stmt_free(c);
                return s;
            }
        } else if (true_match) {
            /* `MATCH TRUE ... CASE <condizione>`: il test è l'ESPressione intera (con `IS`,
             * `AND`/`OR`, un confronto…). `CASE ELSE` (o `OTHERWISE`) è il ramo di default,
             * come `CASE _`: nel MATCH `ELSE` NON è un token dedicato (è un identificatore),
             * quindi il riconoscimento è sul TESTO del token. Nessun `TO`/`AS`/`WHEN`:
             * è una condizione, non un pattern. */
            const gmb_token_t* ce = gmb_p_cur(p);
            if (ce && (ce->kind == GMB_TOK_Else
                       || (ce->lexeme && strcasecmp(ce->lexeme, "OTHERWISE") == 0))) {
                gmb_p_adv(p);
                c->case_else = true;
            } else {
                /* `CASE <espressione>` in MATCH TRUE: l'espressione INTERA (gmb_p_parse_cmp
                 * gestisce già `x IS <tipo>`, i confronti e HAS/IN). Non è un pattern di
                 * valore: nessun `TO`, nessuna cattura, nessun `WHEN`. */
                c->case_true_match = 1;
                c->case_tests[0] = gmb_p_parse_expr(p);
            }
        } else {
            /* CASE ELSE | CASE OTHERWISE: ramo di default, anche nel MATCH su un VALORE (non
             * solo in `MATCH TRUE`). Senza questo ramo `ELSE` finiva in
             * `gmb_p_parse_match_value` come un identificatore qualsiasi e il confronto emesso
             * era `selettore == ELSE` (C non compilabile / ramo mai preso): con `CASE ELSE` il
             * C99Native saltava il default che IL/PCode prendevano. È lo stesso default di
             * `CASE _` (`case_else`). */
            const gmb_token_t* cev = gmb_p_cur(p);
            if (cev && (cev->kind == GMB_TOK_Else
                        || (cev->lexeme && strcasecmp(cev->lexeme, "OTHERWISE") == 0))) {
                gmb_p_adv(p);
                c->case_else = true;
            } else {
            /* CASE <valore> [TO <valore>] | CASE <valore> AS var [WHEN cond].
             * ParseMatchValueExpr del parser C# = ParseExpression PRIVO del solo
             * operatore `=>`: senza quel taglio `CASE 5 =>` verrebbe letto come
             * `5 => (corpo)` (FatArrow / `:>`) e il delimitatore della clausola si
             * perderebbe. La gerarchia completa MENO `=>` è gmb_p_parse_cmp. */
            c->case_tests[0] = gmb_p_parse_match_value(p);
            if (gmb_p_cur(p) && (gmb_p_cur(p)->kind == GMB_TOK_To || gmb_p_tok_is_keyword(gmb_p_cur(p), "To"))) {
                gmb_p_adv(p);
                c->case_hi[0] = gmb_p_parse_match_value(p);
            } else {
                /* CASE valore AS var [WHEN cond] — binding di variabile */
                if (gmb_p_cur(p) && gmb_p_cur(p)->kind == GMB_TOK_As) {
                    gmb_p_adv(p);
                    const gmb_token_t* bt = gmb_p_cur(p);
                    if (!bt || bt->kind != GMB_TOK_Identifier) {
                        gmb_p_set_err(p, "atteso nome di variabile dopo 'AS' nel CASE", t->line);
                        gmb_stmt_free(c);
                        return s;
                    }
                    c->case_bind = gmb_p_tok_strdup(bt);
                    gmb_p_adv(p);
                }
                if (gmb_p_cur(p) && gmb_p_cur(p)->kind == GMB_TOK_When) {
                    gmb_p_adv(p);
                    c->case_when = gmb_p_parse_match_value(p);
                }
            }
            }
        }
        c->n_case_tests = 1;
        /* `=>` obbligatorio dopo il pattern di un `MATCH <valore>` (parità parser C#, che lo
         * richiede); nel `MATCH TRUE` il test è una condizione e il `=>` è opzionale. */
        if (gmb_p_cur(p) && (gmb_p_cur(p)->kind == GMB_TOK_FatArrow || gmb_p_cur(p)->kind == GMB_TOK_Arrow)) gmb_p_adv(p);
        else if (!true_match && gmb_p_cur(p) && gmb_p_cur(p)->kind != GMB_TOK_Newline && gmb_p_cur(p)->kind != GMB_TOK_Eof) {
            gmb_p_set_err(p, "atteso '=>' dopo il pattern del CASE", t->line);
            gmb_stmt_free(c);
            return s;
        }
        /* corpo fino al prossimo CASE o a END MATCH: parse_block si ferma su CASE per nome
         * (bloccante) e END <parola> per competenza (addendum), stesso schema del parser C# */
        gmb_stmt_list_t body = gmb_p_stmt_list_new();
        gmb_p_parse_block(p, &body, GMB_TOK_Case, "Case", line);
        c->case_body = body.items; c->n_case_body = body.n;
        if (s->n_select_cases >= cap_cases) {
            cap_cases = cap_cases ? cap_cases * 2 : 4;
            s->select_cases = (gmb_stmt_t**)realloc(s->select_cases, (size_t)cap_cases * sizeof(gmb_stmt_t*));
        }
        s->select_cases[s->n_select_cases++] = c;
        if (p->error) return s;
    }
    return s;
}
