/* ============================================================================
 * gmb_input_field_selfcheck.c — P7 blocco 9 (INPUT a campi).
 *
 * Verifica headless delle regole dei campi (include/gmb_input_field.h): testo
 * filtrato e misurato, maschera posizionale, importo con decimali, data di
 * calendario. Nessun display, nessun tasto: pura determinazione, come le
 * letture FIELD.* del linguaggio.
 * ========================================================================== */
#include "gmb_input_field.h"
#include <stdio.h>
#include <string.h>

static int g_checks = 0;
static int g_fails = 0;

static void check(int cond, const char* what)
{
    g_checks++;
    if (!cond) { g_fails++; printf("FAIL %s\n", what); }
}

static void eq(const char* got, const char* want, const char* what)
{
    g_checks++;
    if (!got || strcmp(got, want) != 0)
    {
        g_fails++;
        printf("FAIL %s: atteso \"%s\", ottenuto \"%s\"\n", what, want, got ? got : "(null)");
    }
}

static void rej(const char* got, const char* what)
{
    check(got && got[0] == 0, what);
    check(gmb_input_rules_error()[0] != 0, "il rifiuto ha un motivo");
}

int main(void)
{
    /* ---- TEXT: filtro dei caratteri ammessi + lunghezze ---- */
    eq(gmb_input_rules_text("Ada!", "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz", 2, 10), "Ada",
       "text: i caratteri non ammessi si filtrano");
    eq(gmb_input_rules_text("123-456", "0123456789", 0, 0), "123456", "text: filtro delle cifre");
    eq(gmb_input_rules_text("", "", 0, 5), "", "text: vuoto accettato senza minimo");
    rej(gmb_input_rules_text("A", "", 2, 10), "text: sotto il minimo = rifiuto");
    rej(gmb_input_rules_text("ABCDEFGHIJKLMNOP", "", 0, 8), "text: sopra il massimo = rifiuto");
    eq(gmb_input_rules_text("Ada", "", 0, 8), "Ada", "text: testo valido senza filtri");
    eq(gmb_input_rules_error(), "", "text: un esito accettato azzera il motivo");

    /* ---- MASK: segnaposto, letterali, eccessi ---- */
    eq(gmb_input_rules_mask("123456", "999.999"), "123.456", "mask: le cifre riempiono i segnaposto");
    eq(gmb_input_rules_mask("123.456", "999.999"), "123.456", "mask: il letterale digitato si consuma");
    eq(gmb_input_rules_mask("12", "999.999"), "12", "mask: input corto = maschera incompleta, non errore");
    eq(gmb_input_rules_mask("ab", "AA"), "AB", "mask: A rende maiuscolo");
    eq(gmb_input_rules_mask("AB", "aa"), "ab", "mask: a rende minuscolo");
    eq(gmb_input_rules_mask("a1z", "XXX"), "A1Z", "mask: X accetta alfanumerico, rende maiuscolo");
    eq(gmb_input_rules_mask("x", "*"), "x", "mask: * accetta qualunque carattere");
    eq(gmb_input_rules_mask("abc", ""), "abc", "mask: maschera vuota = nessun vincolo");
    rej(gmb_input_rules_mask("12a", "999"), "mask: lettera in un segnaposto di cifra = rifiuto");
    rej(gmb_input_rules_mask("1234", "999"), "mask: testo piu' lungo della maschera = rifiuto");
    check(strstr(gmb_input_rules_error(), "maschera") != NULL, "mask: il motivo cita la maschera");

    /* ---- MONEY: separatori, decimali, segno ---- */
    eq(gmb_input_rules_money("1234,5", 2), "1234.50", "money: virgola decimale, frazione completata");
    eq(gmb_input_rules_money("1.234,56", 2), "1234.56", "money: gruppo di migliaia rimosso");
    eq(gmb_input_rules_money("1.234", 2), "1234.00", "money: tre cifre dopo il punto = gruppo");
    eq(gmb_input_rules_money("-12.345,6", 2), "-12345.60", "money: segno negativo");
    eq(gmb_input_rules_money(",5", 2), "0.50", "money: parte intera assente -> 0");
    eq(gmb_input_rules_money("0012", 2), "12.00", "money: niente zeri iniziali");
    eq(gmb_input_rules_money("1234,56", 0), "1234", "money: senza decimali la frazione si scarta");
    eq(gmb_input_rules_money("  42  ", 0), "42", "money: spazi ai lati ignorati");
    rej(gmb_input_rules_money("", 2), "money: importo mancante = rifiuto");
    rej(gmb_input_rules_money("abc", 2), "money: lettere = rifiuto");
    rej(gmb_input_rules_money("1.2345", 2), "money: quattro cifre dopo il separatore = rifiuto");
    rej(gmb_input_rules_money("10", 7), "money: decimali fuori intervallo = rifiuto");

    /* ---- DATE: formato, secolo, calendario ---- */
    eq(gmb_input_rules_date("25/12/2024", 1), "25/12/2024", "date: forma canonica");
    eq(gmb_input_rules_date("1/2/24", 1), "01/02/2024", "date: anno a 2 cifre espanso (secolo)");
    eq(gmb_input_rules_date("1-2-75", 1), "01/02/1975", "date: anno a 2 cifre > 30 = 19xx");
    eq(gmb_input_rules_date("2024-12-25", 1), "25/12/2024", "date: anno prima accettato");
    eq(gmb_input_rules_date("25.12.2024", 1), "25/12/2024", "date: punto come separatore");
    eq(gmb_input_rules_date("25/12/2024", 0), "25/12/24", "date: senza secolo l'anno resta a 2 cifre");
    eq(gmb_input_rules_date("29/02/2024", 1), "29/02/2024", "date: 29 febbraio in un anno bisestile");
    rej(gmb_input_rules_date("29/02/2023", 1), "date: 29 febbraio in un anno non bisestile = rifiuto");
    rej(gmb_input_rules_date("31/04/2024", 1), "date: 31 aprile = rifiuto");
    rej(gmb_input_rules_date("25/13/2024", 1), "date: mese 13 = rifiuto");
    rej(gmb_input_rules_date("25/12", 1), "date: data incompleta = rifiuto");
    rej(gmb_input_rules_date("25/12/abcd", 1), "date: anno non numerico = rifiuto");
    check(strstr(gmb_input_rules_error(), "anno") != NULL ||
          strstr(gmb_input_rules_error(), "data") != NULL ||
          strstr(gmb_input_rules_error(), "carattere") != NULL,
          "date: il motivo e' dichiarato");

    printf("P7-INPUT-FIELD ok=%d fail=%d\n", g_checks - g_fails, g_fails);
    return g_fails == 0 ? 0 : 1;
}
