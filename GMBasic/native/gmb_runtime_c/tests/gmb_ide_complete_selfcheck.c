/* ============================================================================
 * gmb_ide_complete_selfcheck.c — IntelliSense minimale (parte pura, headless).
 *
 * Copre: catalogo dei controlli fornito dall'host, candidati (parole chiave, tipi,
 * funzioni, costanti, dichiarazioni del testo, controlli, gestori), prefisso
 * case-insensitive, esclusione di commenti/stringhe, contesto "Oggetto.pre" e
 * membri VB6 per tipo.
 * ============================================================================ */
#include "gmb_ide_complete.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

static int g_fails = 0;
static int g_checks = 0;
static void check(int cond, const char* msg)
{
    g_checks++;
    if (!cond) { printf("FAIL %s\n", msg); g_fails++; }
}

/* 1 se la lista ';'-separata `list` contiene esattamente `word` (case-insensitive). */
static int has(const char* list, const char* word)
{
    const char* p = list;
    while (p && *p) {
        const char* end = strchr(p, ';');
        size_t n = end ? (size_t)(end - p) : strlen(p);
        if (strlen(word) == n && !strncasecmp(p, word, n)) return 1;
        p = end ? end + 1 : NULL;
    }
    return 0;
}

static int count_items(const char* list)
{
    int n = 0;
    if (!list || !*list) return 0;
    for (const char* p = list; *p; p++) if (*p == ';') n++;
    return n + 1;
}

/* 1 se la lista è ordinata (case-insensitive) e senza duplicati. */
static int sorted_unique(const char* list)
{
    char prev[128] = "";
    const char* p = list;
    while (p && *p) {
        const char* end = strchr(p, ';');
        size_t n = end ? (size_t)(end - p) : strlen(p);
        char item[128];
        if (n >= sizeof(item)) return 0;
        memcpy(item, p, n);
        item[n] = '\0';
        if (prev[0] && strcasecmp(prev, item) >= 0) return 0;
        snprintf(prev, sizeof(prev), "%s", item);
        p = end ? end + 1 : NULL;
    }
    return 1;
}

int main(void)
{
    char out[8192];

    /* ---- catalogo dei controlli ------------------------------------------- */
    check(gmb_ide_complete_controls(NULL) == 0, "controls: NULL = catalogo vuoto");
    check(gmb_ide_complete_control_count() == 0, "controls: count 0 dopo NULL");
    check(gmb_ide_complete_controls(" Command1 : VB.CommandButton ; Text1:VB.TextBox ;Form1:VB.Form") == 3,
          "controls: tre controlli (spazi ignorati)");
    check(gmb_ide_complete_control_count() == 3, "controls: count 3");
    check(!strcmp(gmb_ide_complete_control_at(0), "Command1"), "controls: at(0) = Command1");
    check(!strcmp(gmb_ide_complete_control_at(2), "Form1"), "controls: at(2) = Form1");
    check(gmb_ide_complete_control_at(3) == NULL, "controls: fuori range = NULL");
    check(gmb_ide_complete_control_at(-1) == NULL, "controls: negativo = NULL");
    check(gmb_ide_complete_controls("Timer1") == 1, "controls: voce senza tipo accettata");
    check(gmb_ide_complete_controls(";;;") == 0, "controls: voci vuote ignorate");
    gmb_ide_complete_controls("Command1:VB.CommandButton;Text1:VB.TextBox;Form1:VB.Form");

    /* ---- candidati: liste condivise --------------------------------------- */
    check(gmb_ide_complete_candidates("", "", out, (int)sizeof out) > 0, "cand: lista non vuota");
    check(has(out, "Sub") && has(out, "If") && has(out, "End"), "cand: parole chiave");
    check(has(out, "Integer") && has(out, "String"), "cand: tipi");
    check(has(out, "MsgBox") && has(out, "Len"), "cand: funzioni/builtin");
    check(has(out, "vbCrLf") && has(out, "vbOKCancel"), "cand: costanti");
    check(has(out, "Command1") && has(out, "Text1"), "cand: nomi dei controlli");
    check(has(out, "Command1_Click") && has(out, "Command1_DblClick"),
          "cand: gestori del tipo (CommandButton)");
    check(has(out, "Text1_Change"), "cand: gestore di default del TextBox");
    check(has(out, "Form1_Load") && has(out, "Form1_QueryUnload"), "cand: eventi del Form");
    check(!has(out, "Timer1_Timer"), "cand: controllo rimosso dal catalogo");
    check(sorted_unique(out), "cand: ordine alfabetico senza duplicati");

    /* ---- candidati: prefisso ---------------------------------------------- */
    check(gmb_ide_complete_candidates("", "Comm", out, (int)sizeof out) > 0, "prefix: Comm non vuoto");
    check(has(out, "Command1") && has(out, "Command1_Click"), "prefix: Comm -> controllo e gestore");
    check(!has(out, "Text1"), "prefix: Comm non include Text1");
    check(gmb_ide_complete_candidates("", "cOmM", out, (int)sizeof out) > 0 &&
          has(out, "Command1"), "prefix: case-insensitive");
    check(gmb_ide_complete_candidates("", "zzzz", out, (int)sizeof out) == 0,
          "prefix: nessun match = lista vuota");

    /* ---- candidati: dichiarazioni del testo ------------------------------- */
    {
        const char* code =
            "Option Explicit\n"
            "Dim counter As Long\n"
            "Private mTotal As Double\n"
            "Private Sub Foo()\nEnd Sub\n"
            "Public Function Bar() As String\nEnd Function\n"
            "Private Property Get Baz() As Long\nEnd Property\n"
            "Private Const PI = 3.14\n"
            "Public Type Point\n    X As Long\nEnd Type\n"
            "Private Enum Color\n    Red\nEnd Enum\n"
            "' Dim hidden As Long\n"
            "s = \"Dim ghost As Long\"\n";
        check(gmb_ide_complete_candidates(code, "", out, (int)sizeof out) > 0, "decl: lista non vuota");
        check(has(out, "counter") && has(out, "mTotal"), "decl: Dim/Private");
        check(has(out, "Foo") && has(out, "Bar"), "decl: Sub/Function");
        check(has(out, "Baz"), "decl: Property Get");
        check(has(out, "PI"), "decl: Const");
        check(has(out, "Point"), "decl: Type");
        check(has(out, "Color"), "decl: Enum");
        check(!has(out, "hidden"), "decl: commento escluso");
        check(!has(out, "ghost"), "decl: stringa esclusa");
        check(gmb_ide_complete_candidates(code, "co", out, (int)sizeof out) > 0 &&
              has(out, "counter"), "decl: prefisso sulle dichiarazioni");
    }

    /* ---- contesto al cursore ---------------------------------------------- */
    {
        char qual[64], pre[64];
        const char* text = "Text1.Te";
        check(gmb_ide_complete_context(text, 8, qual, sizeof qual, pre, sizeof pre) == 1,
              "ctx: qualifier presente");
        check(!strcmp(qual, "Text1"), "ctx: qualifier = Text1");
        check(!strcmp(pre, "Te"), "ctx: prefisso = Te");

        check(gmb_ide_complete_context("Print x", 7, qual, sizeof qual, pre, sizeof pre) == 0,
              "ctx: senza punto non c'è qualifier");
        check(!strcmp(qual, "") && !strcmp(pre, "x"), "ctx: prefisso senza punto");

        check(gmb_ide_complete_context("abc", 0, qual, sizeof qual, pre, sizeof pre) == 0,
              "ctx: cursore a inizio riga");
        check(!strcmp(pre, ""), "ctx: prefisso vuoto a inizio riga");

        check(gmb_ide_complete_context("Text1.", 6, qual, sizeof qual, pre, sizeof pre) == 1,
              "ctx: punto senza parola");
        check(!strcmp(qual, "Text1") && !strcmp(pre, ""), "ctx: qualifier con prefisso vuoto");

        check(gmb_ide_complete_context("x = Text1.Te", 12, qual, sizeof qual, pre, sizeof pre) == 1,
              "ctx: qualifier dentro un'espressione");
        check(!strcmp(qual, "Text1") && !strcmp(pre, "Te"), "ctx: qualifier in espressione");

        check(gmb_ide_complete_context(NULL, 0, qual, sizeof qual, pre, sizeof pre) == 0,
              "ctx: testo NULL");
        check(gmb_ide_complete_context("Text1.Te", 100, qual, sizeof qual, pre, sizeof pre) == 1,
              "ctx: cursore oltre la fine viene limitato");
        check(gmb_ide_complete_context("Text1.Te", 8, NULL, 0, pre, sizeof pre) == 0,
              "ctx: qualifier opzionale");
    }

    /* ---- membri VB6 ------------------------------------------------------- */
    check(gmb_ide_complete_members("VB.TextBox", "", out, (int)sizeof out) > 0, "members: non vuoti");
    check(has(out, "Text") && has(out, "Locked") && has(out, "SelStart"),
          "members: TextBox ha Text/Locked/SelStart");
    check(has(out, "Name") && has(out, "SetFocus") && has(out, "Visible"),
          "members: comuni presenti su ogni controllo");
    check(!has(out, "Interval"), "members: TextBox senza Interval");

    check(gmb_ide_complete_members("TextBox", "Se", out, (int)sizeof out) > 0, "members: prefisso");
    check(has(out, "SelStart") && has(out, "SelText") && has(out, "SetFocus"),
          "members: Se -> Sel*/SetFocus");
    check(!has(out, "Text"), "members: Se non include Text");

    check(gmb_ide_complete_members("VB.Timer", "", out, (int)sizeof out) > 0 &&
          has(out, "Interval"), "members: Timer ha Interval");
    check(gmb_ide_complete_members("VB.Timer", "", out, (int)sizeof out) > 0 &&
          !has(out, "Text"), "members: Timer senza Text");

    check(gmb_ide_complete_members("VB.Sconosciuto", "", out, (int)sizeof out) > 0 &&
          has(out, "Name") && !has(out, "Interval"),
          "members: tipo sconosciuto = soli comuni");
    check(gmb_ide_complete_members(NULL, "", out, (int)sizeof out) > 0 &&
          has(out, "Name"), "members: tipo NULL = soli comuni");

    check(gmb_ide_complete_members_of("Text1", "", out, (int)sizeof out) > 0 &&
          has(out, "SelStart"), "members_of: Text1 risolve il tipo");
    check(gmb_ide_complete_members_of("Sconosciuto", "", out, (int)sizeof out) > 0 &&
          !has(out, "SelStart"), "members_of: nome ignoto = comuni");
    check(gmb_ide_complete_members_of(NULL, "", out, (int)sizeof out) > 0 &&
          has(out, "Name"), "members_of: NULL = comuni");
    check(gmb_ide_complete_members("VB.ComboBox", "", out, (int)sizeof out) > 0 &&
          has(out, "AddItem") && has(out, "ListCount"), "members: ComboBox ha AddItem/ListCount");
    check(gmb_ide_complete_members("VB.ListBox", "", out, (int)sizeof out) > 0 &&
          has(out, "Selected") && has(out, "TopIndex"), "members: ListBox ha Selected/TopIndex");

    /* ---- errori ----------------------------------------------------------- */
    check(gmb_ide_complete_candidates("", "", NULL, 10) == -1, "err: out NULL = -1");
    check(gmb_ide_complete_candidates("", "", out, 0) == -1, "err: cap 0 = -1");
    check(gmb_ide_complete_members("VB.TextBox", "", NULL, 10) == -1, "err: members out NULL = -1");
    check(gmb_ide_complete_members("VB.TextBox", "", out, 0) == -1, "err: members cap 0 = -1");
    check(gmb_ide_complete_candidates("", "", out, 8) <= 7, "err: cap piccolo = troncamento sicuro");
    check(count_items("") == 0, "err: lista vuota = 0 voci");

    if (g_fails == 0) printf("gmb_ide_complete_selfcheck: %d controlli, 0 falliti\n", g_checks);
    return g_fails == 0 ? 0 : 1;
}
