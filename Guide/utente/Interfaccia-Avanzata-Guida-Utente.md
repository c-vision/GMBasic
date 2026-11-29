# Interfaccia avanzata — guida d'insieme

Questa guida raccoglie in un unico percorso le capacità dell'interfaccia
introdotte insieme, e dice **quale guida leggere** per ognuna. Sono tutte
costruite sulle stesse due regole, e conviene tenerle a mente prima dei dettagli:

- **nessun comando nuovo** dove basta una chiave già esistente: la maggior parte
  delle voci sono chiavi `STYLE`, proprietà di `CONTROL SET` o voci del
  **registro opzioni** (`AI SET OPTION` / `AI.OPTION`);
- **nessun secondo esecutore**: ciò che si muove o si apre è **stato** avanzato
  dal **frame**; quello che deve eseguire BASIC passa dal **GPM** come task. Non
  nascono thread che chiamano SUB, non si bloccano worker (regola GPM, AGENTS
  §0ter).

Per questo le capacità valgono **identiche sulle quattro gambe** (IL, PCodeVM,
VM/C, C99Native) e sui due percorsi di disegno (TUI a celle e percorso
pixel/grafico).

## 1. Il quadro in una tabella

| Capacità | Come si usa | Natura | Guida di dettaglio |
|---|---|---|---|
| **Layout FLOW** (WrapBox/Grid) | `STYLE "flow=grid cols=3 gap=1 pad=1"` sul contenitore, `STYLE "group=<nome>"` sui figli | chiavi `STYLE` | `STYLE-Ruoli-e-Layout-Guida-Utente.md` §1.1 |
| **Animazione del rect** | `CONTROL SET n, "anim", 0, "left:300:400:out"` | proprietà di `CONTROL SET` | `Animazione-Guida-Utente.md` |
| **Inspector** | `AI SET OPTION "ui.inspector", "1"` | voce del registro opzioni | §7 di questa guida |
| **Filtro daltonia** | `AI SET OPTION "ui.color_filter", "deuteranopia"` | voce del registro opzioni | `STYLE-Ruoli-e-Layout-Guida-Utente.md` §8 |
| **Golden image** | `tools/sh/ui_golden_check.sh` | gate (script) | `STYLE-Ruoli-e-Layout-Guida-Utente.md` §9 |
| **Vista testuale** | `STYLE "mode=markdown"` + `CONTROL SET n, "text", s$` | chiavi `STYLE` + proprietà | `Vista-Testuale-Guida-Utente.md` |
| **Palette comandi** | `PALETTE ADD …` / `PALETTE RUN CALL <sub>` | statement soft-keyword | `Palette-Comandi-Guida-Utente.md` |

Le prime cinque sono "look & feel": cambiano **come** si vede un'interfaccia
già scritta. Le ultime due sono "contenuto": cambiano **che cosa** l'interfaccia
mostra e comanda.

## 2. Layout FLOW: il contenitore dispone i figli

Un contenitore dichiara `flow=` nel proprio `STYLE`, i figli si dichiarano
appartenenti con `group=`; le coordinate dei figli diventano irrilevanti e il
solver del runtime le calcola.

```basic
LISTBOX 4, 2, 56, 16, " " INTO dummy NAME "grid" STYLE "flow=grid cols=3 gap=1 pad=1"
BUTTON 0, 0, 8, 2, "uno"     NAME "b1" STYLE "group=grid"
BUTTON 0, 0, 8, 2, "due"     NAME "b2" STYLE "group=grid"
BUTTON 0, 0, 8, 2, "tre"     NAME "b3" STYLE "group=grid"
BUTTON 0, 0, 8, 2, "quattro" NAME "b4" STYLE "group=grid"   ' -> (5,10) 17x6
```

| Chiave | Su chi | Valori |
|---|---|---|
| `flow=` | contenitore | `grid` (colonne uguali), `wrap` (a capo automatico), `none` |
| `cols=` | contenitore `grid` | numero di colonne |
| `gap=` | contenitore | celle/px fra i figli |
| `pad=` | contenitore | margine interno |
| `group=` | figlio | nome del contenitore |

Alias: `wrap=1` = `flow=wrap`, `grid=3` = `flow=grid cols=3`. Il solver è **uno
solo** (`gmb_layout_flow_apply`) e gira al ridimensionamento della finestra e a
ogni `WINDOW RESIZE`, sia in TUI sia nel percorso pixel: una griglia non ha due
disposizioni diverse nei due percorsi.

## 3. Animazione: il frame muove il rect

```basic
CONTROL SET "pannello", "anim", 0, "left:300:400:out"    ' 400 ms, easing out
CONTROL SET "badge",    "anim", 0, "top:24:0"           ' 0 ms = snap
```

- la durata è **totale**: a scadenza il valore è *esattamente* il target;
- una nuova animazione sulla stessa proprietà la **sostituisce** (non si accodano);
- con `ui.reduce_motion` attivo **nessuna** animazione parte: il valore va subito
  al target, senza toccare il programma;
- `anim` è applicato **dopo** il layout: un controllo animato non va messo in un
  gruppo `flow=` sulla stessa proprietà (si contenderebbero il rect).

Il meccanismo: slot di stato `da → a`, avanzati da `gmb_anim_tick()` nel frame
con il tempo trascorso. Nessun timer di sistema, nessun thread, nessuna attesa —
il worker del GPM non viene mai bloccato.

## 4. Vista testuale: una LISTBOX che mostra un testo

```basic
LISTBOX 1, 2, 58, 20, "" NAME "doc" STYLE "mode=markdown"
CONTROL SET "doc", "text", readme$
CONTROL GET "doc", "listcount" INTO n
CONTROL SET "doc", "index", 0
CONTROL GETS "doc", "text" INTO riga$        ' riga DELLA VISTA (senza '#')
```

| `mode=` | Resa |
|---|---|
| `plain` | una riga di vista per riga di testo (comportamento storico) |
| `markdown` | titoli, paragrafi rifatti capo, citazioni `│ `, liste `• `, codice, tabelle allineate |
| `diff` | righe `+`/`-`/`@@` con il marcatore e lo stile di ruolo (`DIFF_ADD`, `DIFF_DEL`, `DIFF_HUNK`) |

`virtual=1` serve per liste grandi: le righe si producono solo per la finestra
visibile più un margine, il totale è in `listcount`. Lo stile di ogni riga si
legge con `CONTROL GET n, "rowstyle"` (`0` normale, `1–3` titoli, `4` codice,
`5` citazione, `7/8/9/10` diff). La **sorgente** è sempre posseduta dal
controllo: cambiare `mode=` reimpagina il testo già assegnato senza perderlo.

## 5. Palette comandi: agire senza cercare il menu

```basic
PALETTE ADD "file.save", "Salva il documento", "Ctrl+S", "File"
PALETTE RUN CALL OnCommand          ' OnCommand(id AS STRING)

SUB OnCommand(id AS STRING)
    SELECT CASE id
        CASE "file.save" : CALL Salva()
    END SELECT
END SUB
```

Il filtro è **deterministico**: prima i titoli che iniziano con la query, poi
quelli che la contengono, poi categoria e scorciatoia; a pari merito l'ordine di
registrazione. La selezione è relativa all'elenco **filtrato**.

L'esecuzione passa dal GPM: con un frame attivo `Enter` **accoda** e il frame
(`gmb_palette_pump`) esegue l'azione come **task**; in un programma lineare,
senza frame, l'azione parte subito dal programma stesso. In headless (driver
video dummy) l'overlay **non si accende**, così test e golden restano
deterministici — e `PALETTE TYPE` / `PALETTE KEY` permettono di pilotarla senza
finestra.

## 6. Le due capacità insieme: la palette comanda, la vista mostra

L'uso che ripaga entrambe è questo: l'azione della palette **cambia stato** (una
sezione, un filtro, un documento) e la vista testuale **impagina** quello stato.
In `shared/samples/Controls/UiChangelog.bas`:

```basic
PALETTE ADD "doc.show-ui", "Sezione Interfaccia", "Ctrl+U", "Vista"
PALETTE RUN CALL OnCommand                 ' -> sezione = "ui"; CALL Ridisegna()

LISTBOX 2, 2, 76, 20, "" NAME "log" STYLE "mode=markdown"
CALL Ridisegna()                           ' CONTROL SET "log","text", testo$

PALETTE OPEN
PALETTE KEY 6658                           ' 0x1A02 freccia giu'
PALETTE KEY 13                             ' Enter
```

Regola d'ordine (non è un caso del campione): la palette va **dichiarata prima**
del controllo che modifica, perché l'azione scrive nei globali e la vista creata
poi ne impagina il testo.

## 7. Inspector — `ui.inspector`

Una voce del **registro opzioni**, come i flag di accessibilità: accesa, il frame
disegna un pannello in basso a destra con l'albero dei controlli (nome, tipo,
rect, flag, colonne del flow) e il costo dell'ultimo frame.

```basic
AI SET OPTION "ui.inspector", "1"      ' accende
PRINT AI.OPTION("ui.inspector")        ' 1
AI SET OPTION "ui.inspector", "0"      ' spegne
```

| Colonna | Significato |
|---|---|
| `name` / `kind` | nome del controllo e tipo (`GMB_CK_*` breve) |
| `x y w h` | rect effettivo dopo il layout |
| `flags` | `v` visibile, `e` abilitato, `f` focus, `L` layout (EXPAND/ANCHOR/…), `Fl` contenitore flow, `G` figlio di un flow, `a` animato |
| `cols` | colonne, per un contenitore `flow=grid` |

L'inspector **non è un controllo**: non entra nei registri, non prende il fuoco,
non genera eventi, e non cambia il rect dei controlli del programma (è un
overlay disegnato dopo). Per questo nei golden image resta spento: porta con sé
un tempo di frame, che non è deterministico.

```basic
' uguaglianza verificabile: il pannello non sposta il controllo
BUTTON 10, 10, 20, 2, "a" NAME "iA"
AI SET OPTION "ui.inspector", "1"
CONTROL GET "iA", "left" INTO x         ' resta 10
```

Anche qui il testo è disponibile senza disegnare (`gmb_inspector_lines`), quindi
un selfcheck può confrontarlo headless.

## 8. Filtro daltonia e golden image (in due righe)

`ui.color_filter` trasforma i colori finali con una matrice 3×3 (Machado 2009):
`deuteranopia`, `protanopia`, `tritanopia`, `achromatopsia`, `""` = spento. Agisce
sui **punti di uscita** (present, `SAVE SCREEN`, ANSI, celle SDL), non sulla pagina
come dato. Dettagli e tabelle: `STYLE-Ruoli-e-Layout-Guida-Utente.md` §8.

Che i pixel arrivino davvero a schermo lo prova il gate `tools/sh/ui_golden_check.sh`
(§9 della stessa guida): confronta la coppia normale/filtrata e le schermate con i
golden per RID. Un selfcheck prova la matematica, un golden prova la resa.

## 9. Il banco di prova completo

`shared/samples/Controls/UiWorkbench.bas` mette insieme **tutte e sei** le
capacità in un programma solo e stampa un esito verificabile:

```
grid:  5 , 10   17 x 6            <- flow=grid
anim:  30  (snap)                 <- anim, durata 0
inspector: on=1 off=0
filtro: deuteranopia -> ()
1) note.add -> aggiunta voci= 1   <- palette
2) view.diff -> diff
3) nessuna azione
doc: [Progetto Aurora] righe = 3  <- vista testuale markdown
     riga 2  = []
diff:  6  righe, riga 4 = [+limit = 64]
log:  120  righe                  <- virtual=1
     ultima [linea  120]
```

```bash
tools/sh/gmb_c99native_run.sh ../shared/samples/Controls/UiWorkbench.bas
tools/sh/gmb_c99native_run.sh ../shared/samples/Controls/UiChangelog.bas
```

## 10. Esempi, test e gate — dove sono

| Cosa | Dove |
|---|---|
| Banco completo (sei capacità) | `shared/samples/Controls/UiWorkbench.bas` |
| Palette + vista insieme | `shared/samples/Controls/UiChangelog.bas` |
| Palette da sola | `shared/samples/Controls/CommandPalette.bas` |
| Vista testuale da sola | `shared/samples/Controls/TextViewer.bas` |
| MiniTest palette | `shared/minitests/controls/ui_palette.bas` |
| MiniTest vista testuale | `shared/minitests/controls/ui_textview.bas` |
| MiniTest layout flow / animazione | `controls/layout_flow.bas`, `controls/layout_anim.bas` |
| MiniTest inspector / filtro daltonia | `controls/ui_inspector.bas`, `controls/ui_color_filter.bas` |
| Golden image | `shared/minitests/controls/ui_golden.bas` + `tools/sh/ui_golden_check.sh` |
| Selfcheck C (logica pura) | `gmb_palette_selfcheck`, `gmb_textview_selfcheck`, `gmb_anim_selfcheck`, `gmb_inspector_selfcheck`, `gmb_color_filter_selfcheck`, `gmb_layout_flow_selfcheck` |

Un MiniTest si lancia sul singolo file (mai un intero dominio senza permesso):

```bash
GMB_MINI_ONLY="controls/ui_palette" tools/sh/test_minitests_c99native
tools/sh/parity4 ../shared/samples/Controls/UiChangelog.bas   # le 4 gambe
```

## 11. Limiti e cose da sapere

- **Nei golden niente inspector né palette**: entrambi sono overlay con tempo o
  con finestra, quindi si escludono (resta il loro MiniTest e il selfcheck).
- **`anim` e `flow=` sulla stessa proprietà** sono in conflitto: il layout calcola
  il rect, l'animazione lo sovrascrive. Scegliere uno dei due.
- **Markdown non è un editor**: la vista legge, non modifica; per scrivere si usa
  una TEXTBOX o un `CONTROL SET … "text"` dal programma.
- **La palette non è un menu**: non ha sottomenu né stato persistente; se serve
  una voce condizionale, si registra/deregistra (`PALETTE ADD` / `PALETTE CLEAR`).
- **Il filtro daltonia non corregge un tema**: se il tema ha scarso contrasto, il
  filtro non lo salva; per quello ci sono i ruoli e il contrasto AAA
  (`STYLE-Ruoli-e-Layout-Guida-Utente.md` §4).

## 12. Risorse nel manuale e nel codice

- Capitolo del manuale: `docs/manual/capitoli/VI.32-interfaccia-avanzata.md`
  (versione narrativa di questa guida, con gli esercizi).
- Runtime condiviso: `GMBasic/native/gmb_runtime_c/`
  (`gmb_anim.*`, `gmb_ui_inspector.*`, `gmb_color_filter.*`, `gmb_textview.*`,
  `gmb_ui_palette.*`; il solver del flow è `gmb_layout_flow_apply` in
  `gmb_layout.c`, chiamato da `gmb_tui_app.c` per le celle e da `gmb_form.c` per
  il percorso pixel).
- Emitter/parser C: `gmb_c99_emit_controls.c` (`PALETTE …`, `anim`, testo della
  LISTBOX) e `gmb_parser_stmt_controls.c` (`gmb_p_parse_palette`).