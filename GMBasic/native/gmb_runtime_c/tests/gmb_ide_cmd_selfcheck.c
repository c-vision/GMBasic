/* gmb_ide_cmd_selfcheck.c — verifica deterministica del registro comandi IDE (headless).
 * Prova: catalogo, clausole `when`, fuzzy, filtro ordinato, dispatch (handler host e
 * comandi di testo), trasformazioni di testo pure, wrapper FFI. Nessuna UI, nessuno stato
 * globale oltre a quello del registro. */
#include "gmb_ide_cmd.h"
#include <stdio.h>
#include <string.h>

static int g_fail;

static void check(int cond, const char* what)
{
    if (!cond) { printf("FAIL %s\n", what); g_fail++; }
}

static void check_str(const char* got, const char* want, const char* what)
{
    if (strcmp(got, want) != 0)
    {
        printf("FAIL %s\n  got : [%s]\n  want: [%s]\n", what, got, want);
        g_fail++;
    }
}

/* confronto di un id che puo' essere NULL (nessun comando legato) */
static void check_id(const char* got, const char* want, const char* what)
{
    if (!got) got = "";
    check_str(got, want, what);
}

/* applica un comando di testo e confronta il risultato */
static void text_case(const char* id, const char* in, const char* args,
                      const char* want, const char* what)
{
    char out[4096];
    int n = gmb_ide_cmd_text_apply(id, in, args, out, (int)sizeof(out));
    if (n < 0) { printf("FAIL %s (rc=%d)\n", what, n); g_fail++; return; }
    check_str(out, want, what);
}

static int h_run(void* ctx, const char* args, char* out, int cap)
{
    (void)args;
    int* hits = (int*)ctx;
    if (hits) (*hits)++;
    snprintf(out, (size_t)cap, "handled");
    return (int)strlen(out);
}

int main(void)
{
    /* ---- catalogo ---- */
    check(gmb_ide_cmd_count() >= 60, "catalogo >= 60 comandi");
    check(gmb_ide_cmd_find("file.save") != NULL, "find file.save");
    check(gmb_ide_cmd_find("nope.nope") == NULL, "find sconosciuto = NULL");
    check(gmb_ide_cmd_at(-1) == NULL && gmb_ide_cmd_at(9999) == NULL, "at fuori range = NULL");
    {
        const gmb_ide_cmd_t* c = gmb_ide_cmd_find("edit.toggleComment");
        check(c && c->kind == GMB_IDE_CMD_TEXT, "kind di edit.toggleComment = TEXT");
        check(c && strcmp(c->when, "editor_focus") == 0, "when di edit.toggleComment");
    }

    /* ---- clausole when ---- */
    check(gmb_ide_cmd_when_ok("", "") == true, "when vuoto = sempre vero");
    check(gmb_ide_cmd_when_ok("editor_focus", "editor_focus") == true, "when soddisfatto");
    check(gmb_ide_cmd_when_ok("editor_focus", "") == false, "when non soddisfatto");
    check(gmb_ide_cmd_when_ok("editor_focus project_open", "project_open editor_focus") == true,
          "when: piu' chiavi, ordine libero");
    check(gmb_ide_cmd_when_ok("editor_focus !read_only", "editor_focus read_only") == false,
          "when: negazione violata");
    check(gmb_ide_cmd_when_ok("editor_focus !read_only", "editor_focus") == true,
          "when: negazione soddisfatta");
    check(gmb_ide_cmd_when_ok("debug_active", "debug_activ") == false, "when: no match parziale");

    /* ---- fuzzy ---- */
    check(gmb_ide_cmd_fuzzy_score("tgc", "Toggle Comment") > 0, "fuzzy sottosequenza");
    check(gmb_ide_cmd_fuzzy_score("zzz", "Toggle Comment") == 0, "fuzzy nessun match");
    check(gmb_ide_cmd_fuzzy_score("", "qualsiasi") > 0, "fuzzy pattern vuoto = match");
    check(gmb_ide_cmd_fuzzy_score("toggle", "Toggle Comment") >
          gmb_ide_cmd_fuzzy_score("toggle", "xxtoggleyy Comment"),
          "fuzzy: inizio stringa batte match interno");

    /* ---- filtro ---- */
    {
        char out[16384];
        int n = gmb_ide_cmd_filter("save", "", out, (int)sizeof(out));
        check(n >= 2, "filter save trova >= 2 comandi");
        check(strstr(out, "file.save\t") != NULL, "filter save include file.save");
        check(strstr(out, "file.saveAll\t") != NULL, "filter save include file.saveAll");
        /* file.save richiede editor_focus: senza contesto -> enabled 0 */
        check(strstr(out, "file.save\tSave\tcmd+s\t0\n") != NULL, "filter: enabled 0 senza contesto");
        n = gmb_ide_cmd_filter("save", "editor_focus", out, (int)sizeof(out));
        check(strstr(out, "file.save\tSave\tcmd+s\t1\n") != NULL, "filter: enabled 1 con contesto");
        /* il primo risultato di "new" e' file.new */
        n = gmb_ide_cmd_filter("new", "", out, (int)sizeof(out));
        check(n >= 1 && strncmp(out, "file.new\t", 9) == 0, "filter: ordinamento per punteggio");
        /* query sull'id */
        n = gmb_ide_cmd_filter("debug.step", "", out, (int)sizeof(out));
        check(n >= 3, "filter su id: debug.step*");
    }

    /* ---- comandi di testo: commenti ---- */
    {
        const char* src = "SUB Main()\n    PRINT \"hi\"\n\nEND SUB\n";
        const char* cmt = "' SUB Main()\n    ' PRINT \"hi\"\n\n' END SUB\n";
        text_case("edit.toggleComment", src, "", cmt, "toggleComment");
        text_case("edit.toggleComment", cmt, "", src, "toggleComment due volte = identita'");
        text_case("edit.toggleComment", src, "from=1;to=1",
                  "SUB Main()\n    ' PRINT \"hi\"\n\nEND SUB\n", "toggleComment su range");
        /* riga gia' commentata senza spazio dopo l'apice */
        text_case("edit.toggleComment", "'x\n", "", "x\n", "toggleComment toglie l'apice");
    }

    /* ---- indent / outdent ---- */
    text_case("edit.indent", "a\nb\n", "tab=4", "    a\n    b\n", "indent tab=4");
    text_case("edit.indent", "    a\n", "tab=2", "      a\n", "indent somma");
    text_case("edit.outdent", "        a\n", "tab=4", "    a\n", "outdent tab=4");
    text_case("edit.outdent", "\ta\n", "tab=4", "a\n", "outdent toglie un tab");
    text_case("edit.outdent", "  a\n", "tab=4", "a\n", "outdent toglie fino a tab");
    text_case("edit.indent", "a\nb\n", "from=1;to=1;tab=2", "a\n  b\n", "indent su range");

    /* ---- spazi in coda ---- */
    text_case("edit.trimTrailing", "a  \nb\t\n", "", "a\nb\n", "trimTrailing");
    text_case("edit.trimTrailing", "a  ", "", "a", "trimTrailing senza newline finale");

    /* ---- duplica / cancella / sposta ---- */
    text_case("edit.duplicateLine", "a\nb\n", "from=0;to=0", "a\na\nb\n", "duplicate riga 0");
    text_case("edit.duplicateLine", "a\nb\n", "from=0;to=1", "a\nb\na\nb\n", "duplicate blocco");
    text_case("edit.deleteLine", "a\nb\nc\n", "from=1;to=1", "a\nc\n", "delete riga 1");
    text_case("edit.moveLineUp", "a\nb\nc\n", "from=1;to=1", "b\na\nc\n", "moveLineUp");
    text_case("edit.moveLineUp", "a\nb\n", "from=0;to=0", "a\nb\n", "moveLineUp al bordo = no-op");
    text_case("edit.moveLineDown", "a\nb\nc\n", "from=0;to=0", "b\na\nc\n", "moveLineDown");
    text_case("edit.moveLineDown", "a\nb\n", "from=1;to=1", "a\nb\n", "moveLineDown al bordo = no-op");

    /* ---- maiuscole / ordina / unisci ---- */
    text_case("edit.transformUpper", "ab\nCd\n", "", "AB\nCD\n", "transformUpper");
    text_case("edit.transformLower", "AB\nCd\n", "", "ab\ncd\n", "transformLower");
    text_case("edit.sortLines", "b\nA\nc\n", "", "A\nb\nc\n", "sortLines senza distinzione di caso");
    text_case("edit.sortLines", "c\nb\na\n", "from=0;to=1", "b\nc\na\n", "sortLines su range");
    text_case("edit.joinLines", "a \n  b\nc\n", "from=0;to=2", "a b c\n", "joinLines");
    text_case("edit.joinLines", "a\nb", "from=0;to=1", "a b", "joinLines senza newline finale");

    /* ---- range fuori misura: clamp, non crash ---- */
    text_case("edit.transformUpper", "a\nb\n", "from=-5;to=99", "A\nB\n", "range clampato");

    /* ---- dispatch ---- */
    {
        char out[4096];
        check(gmb_ide_cmd_invoke("nope.nope", "", out, (int)sizeof(out)) == -1, "invoke sconosciuto = -1");
        check(gmb_ide_cmd_invoke("run.start", "", out, (int)sizeof(out)) == -2, "invoke senza handler = -2");
        check(gmb_ide_cmd_text_apply("nope", "a\n", "", out, (int)sizeof(out)) == -1,
              "text_apply sconosciuto = -1");
        check(gmb_ide_cmd_is_text("file.save") == false, "file.save non e' un comando di testo");
        check(gmb_ide_cmd_is_text("edit.sortLines") == true, "edit.sortLines e' un comando di testo");
    }

    /* handler dell'host */
    {
        char out[64];
        int hits = 0;
        check(gmb_ide_cmd_set_handler("run.start", h_run, &hits) == 0, "set_handler");
        check(gmb_ide_cmd_invoke("run.start", "a=1", out, (int)sizeof(out)) == 7, "invoke handler");
        check_str(out, "handled", "invoke handler: output");
        check(hits == 1, "invoke handler: chiamato una volta");
        /* sovrascrittura dello stesso id: non duplica */
        check(gmb_ide_cmd_set_handler("run.start", h_run, &hits) == 0, "set_handler sostituisce");
        check(gmb_ide_cmd_invoke("run.start", "", out, (int)sizeof(out)) == 7, "invoke dopo sostituzione");
        check(hits == 2, "handler sostituito, non duplicato");
        check(gmb_ide_cmd_set_handler("", h_run, NULL) == -1, "set_handler id vuoto = -1");
    }

    /* comando di testo via invoke sul documento attivo */
    {
        char out[4096];
        gmb_ide_t* ide = gmb_ide_static();
        gmb_ide_tab_open(ide, "t.bas", "x\ny\n");
        check(gmb_ide_cmd_invoke("edit.transformUpper", "", out, (int)sizeof(out)) == 4,
              "invoke testo sul doc attivo");
        check_str(out, "X\nY\n", "invoke testo: output");
        check(gmb_ide_cmd_invoke("edit.indent", "tab=2", out, (int)sizeof(out)) == 8,
              "invoke indent sul doc attivo");
        check_str(out, "  x\n  y\n", "invoke indent: output");
    }

    /* ---- keymap (derivata dal catalogo) ---- */
    {
        char k[64];
        check(gmb_ide_key_normalize("Cmd+Shift+P", k, (int)sizeof(k)) > 0, "normalize ritorna lunghezza");
        check_str(k, "shift+cmd+p", "normalize: ordine canonico e minuscole");
        gmb_ide_key_normalize("shift+cmd+p", k, (int)sizeof(k));
        check_str(k, "shift+cmd+p", "normalize: gia' canonico");
        gmb_ide_key_normalize("command+option+control+x", k, (int)sizeof(k));
        check_str(k, "ctrl+alt+cmd+x", "normalize: sinonimi macOS");
        gmb_ide_key_normalize("F5", k, (int)sizeof(k));
        check_str(k, "f5", "normalize: tasto singolo");
        gmb_ide_key_normalize("escape", k, (int)sizeof(k));
        check_str(k, "esc", "normalize: alias escape");
        check(gmb_ide_key_normalize("", k, (int)sizeof(k)) == 0, "normalize: vuoto = 0");
        check(gmb_ide_key_normalize("cmd+p", k, 4) == -1, "normalize: buffer piccolo = -1");

        /* F5: start senza debug, continue in pausa */
        check_id(gmb_ide_key_lookup("f5", "project_open"), "run.start", "keymap: f5 -> run.start");
        check_id(gmb_ide_key_lookup("F5", "project_open debug_paused"), "run.continue",
                 "keymap: f5 -> run.continue in pausa");
        check_id(gmb_ide_key_lookup("f5", ""), "", "keymap: f5 senza progetto = libero");
        check_id(gmb_ide_key_lookup("Cmd+Shift+P", ""), "", "keymap: cmd+shift+p libero (palette)");
        check_id(gmb_ide_key_lookup("ctrl+space", "editor_focus"), "edit.complete",
                 "keymap: ctrl+space -> edit.complete");
        check_id(gmb_ide_key_lookup("nonesiste", ""), "", "keymap: tasto sconosciuto = libero");
        check_str(gmb_ide_key_for("file.save"), "cmd+s", "keyfor: file.save");
        check_str(gmb_ide_key_for("nope.nope"), "", "keyfor: sconosciuto");
        /* il catalogo non ha ambiguita': stesso tasto + stesso when */
        {
            char conf[4096];
            int n = gmb_ide_key_conflicts(conf, (int)sizeof(conf));
            if (n != 0) printf("  conflitti:\n%s", conf);
            check(n == 0, "keymap: nessun conflitto nel catalogo");
        }
        /* buffer piccolo: non scrive fuori e non crasha */
        {
            char tiny[4];
            check(gmb_ide_key_conflicts(tiny, (int)sizeof(tiny)) == 0, "keymap: buffer piccolo non crasha");
            check(gmb_ide_key_lookup(0, "editor_focus") == NULL, "lookup: tasto NULL = libero");
        }
    }

    /* ---- keymap esterna (file utente, JSONC) ---- */
    {
        static const char* kJson =
            "// riga di commento (JSONC)\n"
            "[\n"
            "  { \"key\": \"cmd+shift+p\", \"command\": \"palette.commands\" },\n"
            "  { \"key\": \"f5\", \"command\": \"run.continue\", \"when\": \"project_open debug_paused\" },\n"
            "  { \"key\": \"ctrl+shift+k\", \"command\": \"edit.deleteLine\" },\n"
            "  { \"key\": \"nope\", \"command\": \"non.esiste\" },\n"
            "  { \"key\": \"ctrl+e\", \"command\": \"edit.indent\" },\n"
            "  { \"key\": \"ctrl+e\", \"command\": \"edit.outdent\", \"when\": \"editor_focus\" }\n"
            "]\n";
        static const char* kReload =
            "[ { \"key\": \"cmd+k\", \"command\": \"palette.quickOpen\" } ]\n";
        char errs[1024], row[256];
        int n = gmb_ide_keybind_load(kJson, errs, (int)sizeof(errs));
        check(n == 5, "keymap esterna: 5 righe valide (la sconosciuta è scartata)");
        check(gmb_ide_keybind_count() == 5, "keymap esterna: conteggio attivo");
        check(strncmp(errs, "6|", 2) == 0, "keymap esterna: errore riportato con la riga");
        check(gmb_ide_keybind_command_known("palette.commands") == 1 &&
              gmb_ide_keybind_command_known("file.save") == 1 &&
              gmb_ide_keybind_command_known("no.such.command") == 0,
              "keymap esterna: comandi del catalogo e azioni dell'host riconosciuti");
        check_id(gmb_ide_key_lookup("cmd+shift+p", ""), "palette.commands",
                 "keymap esterna: la palette è una riga del file");
        check_id(gmb_ide_key_lookup("ctrl+shift+k", "editor_focus"), "edit.deleteLine",
                 "keymap esterna: tasto libero legato dall'utente");
        check_id(gmb_ide_key_lookup("cmd+s", "editor_focus"), "file.save",
                 "keymap esterna: il catalogo resta per i tasti non ridefiniti");
        check_id(gmb_ide_key_lookup("f5", "project_open"), "run.start",
                 "keymap esterna: F5 fuori dalla pausa resta il catalogo");
        check_id(gmb_ide_key_lookup("f5", "project_open debug_paused"), "run.continue",
                 "keymap esterna: F5 in pausa è la riga del file");
        /* tra due righe: il `when` più specifico vince dal file; l'ultima a parità */
        check_id(gmb_ide_key_lookup("alt+nope", ""), "", "keymap esterna: tasto sconosciuto = libero");
        gmb_ide_keybind_load(
            "[ { \"key\": \"ctrl+e\", \"command\": \"edit.indent\" },\n"
            "  { \"key\": \"ctrl+e\", \"command\": \"edit.outdent\", \"when\": \"editor_focus\" } ]\n",
            0, 0);
        check_id(gmb_ide_key_lookup("ctrl+e", ""), "edit.indent", "keymap esterna: specificità fuori contesto");
        check_id(gmb_ide_key_lookup("ctrl+e", "editor_focus"), "edit.outdent",
                 "keymap esterna: la riga specifica vince");
        gmb_ide_keybind_load(
            "[ { \"key\": \"ctrl+u\", \"command\": \"edit.indent\" },\n"
            "  { \"key\": \"ctrl+u\", \"command\": \"edit.outdent\" } ]\n", 0, 0);
        check_id(gmb_ide_key_lookup("ctrl+u", ""), "edit.outdent",
                 "keymap esterna: stessa chiave = vince l'ultima riga");

        /* elenco e legami per comando */
        gmb_ide_keybind_load(kJson, 0, 0);
        check(gmb_ide_keybind_at(0, row, (int)sizeof(row)) > 0 &&
              strcmp(row, "shift+cmd+p\tpalette.commands\t") == 0,
              "keymap esterna: riga canonica");
        {
            char dump[512];
            int m = gmb_ide_keybind_for("edit.deleteLine", dump, (int)sizeof(dump));
            check(m == 1 && strcmp(dump, "ctrl+shift+k\t\n") == 0, "keymap esterna: legami di un comando");
            check(gmb_ide_keybind_for("file.save", dump, (int)sizeof(dump)) == 0,
                  "keymap esterna: comando non legato = nessuna riga");
        }

        /* ricarica = sostituzione; vuoto = solo catalogo */
        check(gmb_ide_keybind_load(kReload, 0, 0) == 1, "keymap esterna: ricarica sostituisce");
        check(gmb_ide_key_lookup("cmd+k", "") != NULL &&
              strcmp(gmb_ide_key_lookup("cmd+k", ""), "palette.quickOpen") == 0,
              "keymap esterna: la nuova riga vince");
        check_id(gmb_ide_key_lookup("cmd+shift+p", ""), "", "keymap esterna: la vecchia riga è sparita");
        check(gmb_ide_keybind_load(0, 0, 0) == 0 && gmb_ide_keybind_count() == 0,
              "keymap esterna: vuoto = solo catalogo");
        check(gmb_ide_keybind_load("garbage\n{ \"key\": \"\" }\n", errs, (int)sizeof(errs)) == 0,
              "keymap esterna: righe non valide = nessun legame");
        check(gmb_ide_keybind_load(0, errs, (int)sizeof(errs)) == 0 && errs[0] == 0,
              "keymap esterna: nessun testo = nessun errore");

        /* wrapper FFI */
        check(gmb_idef_keyload(kReload) == 1, "FFI keyload");
        check(gmb_idef_keyloaderr()[0] == 0, "FFI keyloaderr vuoto");
        check(strcmp(gmb_idef_keylookup("cmd+k", ""), "palette.quickOpen") == 0, "FFI keylookup unito");
        check(strcmp(gmb_idef_keybindlist(), "cmd+k\tpalette.quickOpen\t\n") == 0, "FFI keybindlist");
        check(gmb_idef_keyload("") == 0, "FFI keyload vuoto");
        check(strcmp(gmb_idef_keylookup("cmd+s", "editor_focus"), "file.save") == 0,
              "FFI keylookup torna al catalogo");
    }

    /* ---- wrapper FFI ---- */
    {
        const char* list = gmb_idef_cmdlist();
        check(strstr(list, "file.save\t") != NULL, "ffi cmdlist");
        check(strstr(list, "help.about\t") != NULL, "ffi cmdlist: ultimo comando");
        check(strncmp(gmb_idef_cmdfind("file.save"),
                      "file.save\tFile: Save\tcmd+s\teditor_focus\t2\t", 42) == 0,
              "ffi cmdfind");
        check_str(gmb_idef_cmdfind("nope"), "", "ffi cmdfind sconosciuto");
        check_str(gmb_idef_cmdinvoke("nope", ""), "", "ffi invoke sconosciuto");
        check(gmb_idef_cmdrc() == -1, "ffi cmdrc = -1");
        check(strstr(gmb_idef_cmdfilter("outline", ""), "view.outline\t") != NULL, "ffi cmdfilter");
    }

    /* ---- catalogo in sola lettura per la palette dell'host TUI + keymap file ---- */
    {
        int n = gmb_idef_cmdcount();
        check(n == gmb_ide_cmd_count(), "catalogo: cmdcount = comandi del catalogo");
        check(n > 0 && strncmp(gmb_idef_cmdat(0), "file.new\t", 9) == 0,
              "catalogo: cmdat(0) = id+tab del primo comando");
        /* 4 campi separati da TAB: id, titolo breve, tasto, categoria */
        {
            const char* row = gmb_idef_cmdat(3);   /* file.save */
            int tabs = 0;
            for (const char* p = row; *p; p++) if (*p == '\t') tabs++;
            check(tabs == 3, "catalogo: cmdat ha 4 campi (3 TAB)");
            check(strncmp(row, "file.save\t", 10) == 0, "catalogo: cmdat(3) = file.save");
            check(strstr(row, "\tcmd+s\t") != NULL, "catalogo: cmdat riporta il tasto");
            check(strstr(row, "\tFile") != NULL, "catalogo: cmdat riporta la categoria");
        }
        check_str(gmb_idef_cmdat(-1), "", "catalogo: cmdat(-1) vuoto");
        check_str(gmb_idef_cmdat(n), "", "catalogo: cmdat(n) vuoto");

        /* keymap: percorso utente, file assente = -1, comandi di testo */
        check(gmb_idef_keymappath()[0] != 0, "keymap: percorso utente non vuoto");
        check(gmb_idef_keyloadfile("/nonexistent-gmb-xyz.json") == -1, "keymap: file assente = -1");
        check(gmb_idef_cmdistext("edit.toggleComment") == 1, "cmdistext: comando di testo");
        check(gmb_idef_cmdistext("file.save") == 0, "cmdistext: comando host");
    }

    if (g_fail) { printf("IDE-CMD-SELFCHECK-FAIL %d\n", g_fail); return 1; }
    printf("IDE-CMD-SELFCHECK-OK cmds=%d\n", gmb_ide_cmd_count());
    return 0;
}
