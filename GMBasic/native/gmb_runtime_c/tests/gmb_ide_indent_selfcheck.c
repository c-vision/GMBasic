/* ============================================================================
 * gmb_ide_indent_selfcheck.c — rientro BASIC (parte pura, headless).
 *
 * Copre il riconoscimento dei blocchi (aperti/chiusi/rami), il rientro della riga
 * successiva, il dedent della riga stessa e lo spostamento di un intervallo.
 * ============================================================================ */
#include "gmb_ide_indent.h"

#include <stdio.h>
#include <string.h>

static int g_fails = 0;
static int g_checks = 0;
static void check(int cond, const char* msg)
{
    g_checks++;
    if (!cond) { printf("FAIL %s\n", msg); g_fails++; }
}

int main(void)
{
    const int U = GMB_IDE_INDENT_UNIT;

    /* ---- larghezza --------------------------------------------------------- */
    check(gmb_ide_indent_width("") == 0, "width: vuota = 0");
    check(gmb_ide_indent_width("    x") == 4, "width: 4 spazi");
    check(gmb_ide_indent_width("\tx") == U, "width: un tab = un livello");
    check(gmb_ide_indent_width("  \tx") == 2 + U, "width: spazi + tab");
    check(gmb_ide_indent_width("x    ") == 0, "width: spazi in coda non contano");

    /* ---- apertura/chiusura ------------------------------------------------- */
    check(gmb_ide_block_delta("Sub Foo()") == 1, "delta: Sub apre");
    check(gmb_ide_block_delta("Private Sub Foo()") == 1, "delta: Private Sub apre");
    check(gmb_ide_block_delta("Public Function F()") == 1, "delta: Public Function apre");
    check(gmb_ide_block_delta("End Sub") == -1, "delta: End Sub chiude");
    check(gmb_ide_block_delta("End If") == -1, "delta: End If chiude");
    check(gmb_ide_block_delta("If x Then") == 1, "delta: If ... Then apre");
    check(gmb_ide_block_delta("If x Then y = 1") == 0, "delta: If su una riga non apre");
    check(gmb_ide_block_delta("If x Then ' commento") == 1, "delta: Then + commento apre");
    check(gmb_ide_block_delta("If x Then\n") == 1, "delta: Then a fine riga (con \\n) apre");
    check(gmb_ide_block_delta("If x = \"then\" Then") == 1, "delta: 'then' in stringa non inganna");
    check(gmb_ide_block_delta("Else") == -1, "delta: Else riapre il ramo");
    check(gmb_ide_block_delta("ElseIf y Then") == -1, "delta: ElseIf riapre il ramo");
    check(gmb_ide_block_delta("Case 1") == -1, "delta: Case riapre il ramo");
    check(gmb_ide_block_delta("Case Else") == -1, "delta: Case Else riapre il ramo");
    check(gmb_ide_block_delta("Select Case x") == 1, "delta: Select Case apre");
    check(gmb_ide_block_delta("Select x") == 0, "delta: Select da solo non apre");
    check(gmb_ide_block_delta("For i = 1 To 3") == 1, "delta: For apre");
    check(gmb_ide_block_delta("For Each x In y") == 1, "delta: For Each apre");
    check(gmb_ide_block_delta("Next") == -1, "delta: Next chiude");
    check(gmb_ide_block_delta("Do") == 1, "delta: Do apre");
    check(gmb_ide_block_delta("Do While x") == 1, "delta: Do While apre");
    check(gmb_ide_block_delta("Loop Until x") == -1, "delta: Loop chiude");
    check(gmb_ide_block_delta("While x") == 1, "delta: While apre");
    check(gmb_ide_block_delta("Wend") == -1, "delta: Wend chiude");
    check(gmb_ide_block_delta("With o") == 1, "delta: With apre");
    check(gmb_ide_block_delta("End With") == -1, "delta: End With chiude");
    check(gmb_ide_block_delta("Type T") == 1, "delta: Type apre");
    check(gmb_ide_block_delta("End Type") == -1, "delta: End Type chiude");
    check(gmb_ide_block_delta("Enum E") == 1, "delta: Enum apre");
    check(gmb_ide_block_delta("End Enum") == -1, "delta: End Enum chiude");
    check(gmb_ide_block_delta("Namespace N") == 1, "delta: Namespace apre");
    check(gmb_ide_block_delta("End Namespace") == -1, "delta: End Namespace chiude");
    check(gmb_ide_block_delta("Property Get X()") == 1, "delta: Property apre");
    check(gmb_ide_block_delta("End Property") == -1, "delta: End Property chiude");
    check(gmb_ide_block_delta("Dim x As Integer") == 0, "delta: Dim non apre");
    check(gmb_ide_block_delta("Declare Sub Foo Lib \"x\"") == 0, "delta: Declare non apre");
    check(gmb_ide_block_delta("x = 1") == 0, "delta: assegnazione neutra");
    check(gmb_ide_block_delta("") == 0, "delta: riga vuota neutra");
    check(gmb_ide_block_delta("' If x Then") == 0, "delta: commento non apre");
    check(gmb_ide_block_delta("REM If x Then") == 0, "delta: REM non apre");
    check(gmb_ide_block_delta("    ' End If") == 0, "delta: commento indentato non chiude");
    check(gmb_ide_block_delta("End") == -1, "delta: End da solo chiude");

    /* ---- rientro della riga stessa (dedent dei chiudenti) ------------------ */
    check(gmb_ide_indent_for_line("        End If", U) == 4, "for_line: End If rientra di un livello");
    check(gmb_ide_indent_for_line("    End If", U) == 0, "for_line: End If al primo livello va a 0");
    check(gmb_ide_indent_for_line("End If", U) == -1, "for_line: già a 0, lascia");
    check(gmb_ide_indent_for_line("    Else", U) == 0, "for_line: Else rientra");
    check(gmb_ide_indent_for_line("        a = 1", U) == -1, "for_line: una normale non si tocca");
    check(gmb_ide_indent_for_line("    If x Then", U) == -1, "for_line: un'apertura non si tocca");

    /* ---- rientro della riga successiva ------------------------------------ */
    check(gmb_ide_indent_after("Sub Foo()", U) == U, "after: Sub -> +1 livello");
    check(gmb_ide_indent_after("    If x Then", U) == 8, "after: If Then -> un livello dentro");
    check(gmb_ide_indent_after("    Else", U) == 8, "after: Else -> il corpo del ramo");
    check(gmb_ide_indent_after("    Case 2", U) == 8, "after: Case -> il corpo del ramo");
    check(gmb_ide_indent_after("    End If", U) == 4, "after: End If -> resta al suo livello");
    check(gmb_ide_indent_after("        a = 1", U) == 8, "after: neutra -> stesso livello");
    check(gmb_ide_indent_after("If x Then a = 1", U) == 0, "after: If su una riga -> stesso livello");
    check(gmb_ide_indent_after("", U) == 0, "after: riga vuota -> 0");

    /* ---- spostamento di un intervallo ------------------------------------- */
    {
        const char* doc = "Sub Foo()\n    a = 1\n    b = 2\nEnd Sub\n";
        char out[256];
        int w = gmb_ide_shift_indent(out, sizeof out, doc, 2, 3, 1, U);
        check(w > 0 && !strcmp(out, "Sub Foo()\n        a = 1\n        b = 2\nEnd Sub\n"),
              "shift: le righe 2-3 vanno un livello dentro");
        w = gmb_ide_shift_indent(out, sizeof out, doc, 2, 3, -1, U);
        check(w > 0 && !strcmp(out, "Sub Foo()\na = 1\nb = 2\nEnd Sub\n"),
              "shift: le righe 2-3 vanno a zero");
        w = gmb_ide_shift_indent(out, sizeof out, doc, 0, 0, 1, U);
        check(w == (int)strlen(doc) && !strcmp(out, doc), "shift: intervallo vuoto = invariato");
        w = gmb_ide_shift_indent(out, sizeof out, doc, 1, 4, 0, U);
        check(w == (int)strlen(doc) && !strcmp(out, doc), "shift: delta 0 = invariato");
        w = gmb_ide_shift_indent(out, sizeof out, "  x", 1, 1, -1, U);
        check(w == 1 && !strcmp(out, "x"), "shift: il dedent si ferma a zero");
        w = gmb_ide_shift_indent(out, sizeof out, "\tx", 1, 1, -1, U);
        check(w == 1 && !strcmp(out, "x"), "shift: un tab si toglie intero");
        w = gmb_ide_shift_indent(out, sizeof out, doc, 1, 4, 1, 2);
        check(w > 0 && !strcmp(out, "  Sub Foo()\n      a = 1\n      b = 2\n  End Sub\n"),
              "shift: unità 2 spazi rispettata");
        check(gmb_ide_shift_indent(out, sizeof out, NULL, 1, 1, 1, U) == -1,
              "shift: testo NULL = errore");
        check(gmb_ide_shift_indent(NULL, 10, doc, 1, 1, 1, U) == -1,
              "shift: out NULL = errore");
    }

    if (g_fails == 0) printf("gmb_ide_indent_selfcheck: %d controlli, 0 falliti\n", g_checks);
    return g_fails == 0 ? 0 : 1;
}
