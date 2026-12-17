/* ============================================================================
 * gmb_ide_events_selfcheck.c — catalogo eventi VB6 e stub dei gestori (headless).
 *
 * Copre: catalogo per tipo (con e senza prefisso "VB."), default, nome del gestore,
 * ricerca del gestore nel testo (case-insensitive, Private/Public, confini) e
 * inserimento dello stub (nuovo, già presente, testo vuoto, troncamento).
 * ============================================================================ */
#include "gmb_ide_events.h"

#include <stdio.h>
#include <string.h>

static int g_fails = 0;
static int g_checks = 0;
static void check(int cond, const char* msg)
{
    g_checks++;
    if (!cond) { printf("FAIL %s\n", msg); g_fails++; }
}

/* 1 se il catalogo del tipo contiene `name` (case-insensitive). */
static int has(const char* type, const char* name)
{
    int n = gmb_ide_event_count(type);
    for (int i = 0; i < n; i++) {
        const char* e = gmb_ide_event_at(type, i);
        if (e && !strcasecmp(e, name)) return 1;
    }
    return 0;
}

int main(void)
{
    /* ---- catalogo ---------------------------------------------------------- */
    check(gmb_ide_event_count("VB.TextBox") > 1, "count: TextBox ha più eventi");
    check(gmb_ide_event_count("TextBox") == gmb_ide_event_count("VB.TextBox"),
          "count: prefisso VB. ignorato");
    check(gmb_ide_event_count("vb.textbox") == gmb_ide_event_count("TextBox"),
          "count: tipo case-insensitive");
    check(gmb_ide_event_count("VB.Timer") == 1, "count: Timer ha un solo evento");
    check(gmb_ide_event_count("VB.Sconosciuto") == gmb_ide_event_count(NULL),
          "count: tipo sconosciuto = comuni");
    check(gmb_ide_event_count(NULL) >= 10, "count: comuni non vuoti");
    check(!strcmp(gmb_ide_event_at("VB.Timer", 0), "Timer"), "at: Timer[0]");
    check(gmb_ide_event_at("VB.Timer", 1) == NULL, "at: fuori range = NULL");
    check(gmb_ide_event_at("VB.Timer", -1) == NULL, "at: negativo = NULL");
    check(!strcmp(gmb_ide_event_at("VB.Form", 0), "Load"), "at: Form parte da Load");
    check(!strcmp(gmb_ide_event_at("VB.TextBox", 0), "Change"), "at: TextBox parte da Change");
    check(!strcmp(gmb_ide_event_at("VB.CommandButton", 0), "Click"), "at: CommandButton parte da Click");
    check(!strcmp(gmb_ide_event_at("VB.Sconosciuto", 0), "Click"), "at: sconosciuto parte da Click");
    check(has("VB.Form", "Unload") && has("VB.Form", "QueryUnload") && has("VB.Form", "Paint"),
          "catalogo: Form ha Unload/QueryUnload/Paint");
    check(has("VB.Timer", "Timer"), "catalogo: Timer ha Timer");
    check(!has("VB.Timer", "Click"), "catalogo: Timer senza Click");
    check(has("VB.TextBox", "Change") && has("VB.TextBox", "KeyPress"),
          "catalogo: TextBox ha Change/KeyPress");
    check(has("VB.ComboBox", "DropDown") && has("VB.ListBox", "Scroll"),
          "catalogo: liste hanno DropDown/Scroll");
    check(has("VB.HScrollBar", "Scroll") && has("VB.VScrollBar", "Change"),
          "catalogo: scrollbar hanno Scroll/Change");
    check(has("VB.Label", "DblClick") && !has("VB.Label", "KeyPress"),
          "catalogo: Label senza eventi di tastiera");
    check(has("VB.Menu", "Click") && !has("VB.Menu", "MouseMove"),
          "catalogo: Menu solo Click");
    check(has("VB.PictureBox", "Paint") && has("VB.PictureBox", "Resize"),
          "catalogo: PictureBox ha Paint/Resize");
    check(has("VB.Sconosciuto", "GotFocus") && has("VB.Sconosciuto", "Validate"),
          "catalogo: comuni completi");

    /* ---- evento di default ------------------------------------------------- */
    check(!strcmp(gmb_ide_event_default("VB.Form"), "Load"), "default: Form = Load");
    check(!strcmp(gmb_ide_event_default("Form"), "Load"), "default: Form senza prefisso");
    check(!strcmp(gmb_ide_event_default("VB.Timer"), "Timer"), "default: Timer = Timer");
    check(!strcmp(gmb_ide_event_default("VB.TextBox"), "Change"), "default: TextBox = Change");
    check(!strcmp(gmb_ide_event_default("VB.CommandButton"), "Click"), "default: bottone = Click");
    check(!strcmp(gmb_ide_event_default(NULL), "Click"), "default: NULL = Click");
    /* il default è sempre il primo del catalogo */
    {
        const char* types[] = { "VB.Form", "VB.Timer", "VB.TextBox", "VB.CommandButton",
                                "VB.ComboBox", "VB.HScrollBar", "VB.Label", "VB.Menu" };
        for (size_t i = 0; i < sizeof(types) / sizeof(types[0]); i++)
            check(!strcmp(gmb_ide_event_at(types[i], 0), gmb_ide_event_default(types[i])),
                  "default: coincide con at(0)");
    }

    /* ---- nome del gestore -------------------------------------------------- */
    {
        char b[64];
        check(gmb_ide_handler_name("Command1", "Click", b, sizeof b) == 14 &&
              !strcmp(b, "Command1_Click"), "name: controllo_evento");
        check(gmb_ide_handler_name("Form", "Load", b, sizeof b) == 9 &&
              !strcmp(b, "Form_Load"), "name: Form_Load");
        check(gmb_ide_handler_name("", "Click", b, sizeof b) == 5 &&
              !strcmp(b, "Click"), "name: controllo vuoto = solo evento");
        check(gmb_ide_handler_name(NULL, "Click", b, sizeof b) == 5,
              "name: controllo NULL = solo evento");
        check(gmb_ide_handler_name("C", "Click", NULL, 10) == -1, "name: out NULL = errore");
        check(gmb_ide_handler_name("C", "Click", b, 0) == -1, "name: cap 0 = errore");
        check(gmb_ide_handler_name("C", "", b, sizeof b) == -1, "name: evento vuoto = errore");
        check(gmb_ide_handler_name("Lunghissimo", "Click", b, 5) == 4,
              "name: troncato ma valido");
    }

    /* ---- ricerca del gestore ----------------------------------------------- */
    {
        const char* doc = "Private Sub Form_Load()\n    x = 1\nEnd Sub\n";
        check(gmb_ide_handler_find(doc, "Form", "Load") == 12, "find: trova Form_Load");
        check(gmb_ide_handler_find(doc, "Form", "Unload") == -1, "find: mancante = -1");
        check(gmb_ide_handler_find(doc, "form", "load") == 12, "find: case-insensitive");
        check(gmb_ide_handler_find("Sub Command1_Click()\n", "Command1", "Click") == 4,
              "find: senza Private");
        check(gmb_ide_handler_find("Public Sub Foo_Bar()\n", "Foo", "Bar") == 11,
              "find: Public");
        check(gmb_ide_handler_find("  Sub Foo_Bar ()\n", "Foo", "Bar") == 6,
              "find: spazi prima della parentesi");
        check(gmb_ide_handler_find("Sub Foo_Bar\n", "Foo", "Bar") == 4,
              "find: firma senza parentesi");
        check(gmb_ide_handler_find("Sub Foo_Bar2()\n", "Foo", "Bar") == -1,
              "find: il nome non è un prefisso di un altro");
        check(gmb_ide_handler_find("Sub XFoo_Bar()\n", "Foo", "Bar") == -1,
              "find: il nome deve iniziare dopo Sub");
        check(gmb_ide_handler_find("x = 1 ' Sub Foo_Bar()\n", "Foo", "Bar") == -1,
              "find: dentro un commento non conta");
        check(gmb_ide_handler_find("Sub Foo_Bar()\r\nEnd Sub\r\n", "Foo", "Bar") == 4,
              "find: file con CRLF");
        check(gmb_ide_handler_find("", "Foo", "Bar") == -1, "find: testo vuoto");
        check(gmb_ide_handler_find(NULL, "Foo", "Bar") == -1, "find: testo NULL = errore");
        check(gmb_ide_handler_find("Sub Foo_Bar()\n", "Foo", "") == -1,
              "find: evento vuoto = errore");
    }

    /* ---- inserimento dello stub -------------------------------------------- */
    {
        char out[512];
        int cur = 0, added = 0;
        int n = gmb_ide_handler_insert(out, sizeof out, "x = 1\n", "Command1", "Click",
                                       &cur, &added);
        check(n == (int)strlen(out) && !strcmp(out,
              "x = 1\n\nPrivate Sub Command1_Click()\n\nEnd Sub\n"),
              "insert: aggiunge lo stub in fondo");
        check(added == 1, "insert: added = 1");
        check(cur == (int)(strstr(out, "Command1_Click()") - out) + 16,
              "insert: cursore dopo la firma");
        check(gmb_ide_handler_find(out, "Command1", "Click") >= 0,
              "insert: lo stub si ritrova con find");

        n = gmb_ide_handler_insert(out, sizeof out, "x = 1", "Command1", "Click", &cur, &added);
        check(n > 0 && !strcmp(out, "x = 1\n\nPrivate Sub Command1_Click()\n\nEnd Sub\n"),
              "insert: aggiunge il newline mancante al testo");

        n = gmb_ide_handler_insert(out, sizeof out, "", "Form", "Load", &cur, &added);
        check(n > 0 && added == 1 && strstr(out, "Private Sub Form_Load()") != NULL,
              "insert: testo vuoto = solo stub");

        /* già presente: testo invariato, cursore sulla firma esistente */
        const char* doc = "Private Sub Command1_Click()\n    x = 1\nEnd Sub\n";
        n = gmb_ide_handler_insert(out, sizeof out, doc, "Command1", "Click", &cur, &added);
        check(n == (int)strlen(doc) && !strcmp(out, doc), "insert: esistente = invariato");
        check(added == 0, "insert: esistente -> added = 0");
        check(cur == 28, "insert: cursore a fine riga della firma esistente");

        /* cursore/added opzionali */
        check(gmb_ide_handler_insert(out, sizeof out, doc, "Command1", "Click", NULL, NULL) ==
              (int)strlen(doc), "insert: cursor/added possono essere NULL");

        /* troncamento: non scrive oltre cap-1 e ritorna la lunghezza scritta */
        char small[24];
        n = gmb_ide_handler_insert(small, sizeof small, "", "Form", "Load", &cur, &added);
        check(n == (int)strlen(small) && n <= (int)sizeof small - 1,
              "insert: troncamento sicuro");
        check(small[sizeof small - 1] == '\0' || strlen(small) < sizeof small - 1,
              "insert: NUL dentro il buffer");

        /* errori */
        check(gmb_ide_handler_insert(NULL, 10, "", "F", "Load", &cur, &added) == -1,
              "insert: out NULL = errore");
        check(gmb_ide_handler_insert(out, 0, "", "F", "Load", &cur, &added) == -1,
              "insert: cap 0 = errore");
        check(gmb_ide_handler_insert(out, sizeof out, NULL, "F", "Load", &cur, &added) > 0,
              "insert: testo NULL = testo vuoto");
        check(gmb_ide_handler_insert(out, sizeof out, "", "F", "", &cur, &added) == -1,
              "insert: evento vuoto = errore");
    }

    if (g_fails == 0) printf("gmb_ide_events_selfcheck: %d controlli, 0 falliti\n", g_checks);
    return g_fails == 0 ? 0 : 1;
}
