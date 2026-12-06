' MiniTest BRAINS — contratto ABI degli adattatori `ofx_brains_*` (gmb_brains_ffi.c).
'
' Perché esiste. `graph/*` verifica il JSON del motore C, ma non la FORMA del valore che
' attraversa l'adattatore FFI: i casi che hanno rotto il profilo wasm (o che lo
' romperebbero in silenzio) sono conversioni, non semantica:
'   1. CHAR* -> STRING: `ofx_brains_query_multi` / `ofx_brains_query` ritornano una stringa
'      che l'adattatore PRENDE IN PROPRIETÀ e libera (gmb_ffi_tls_owned). Se non arrivasse
'      intera, qui si vedrebbe un JSON troncato, non un crash.
'   2. DOUBLE: `ofx_brains_is_valid` è l'unico adattatore con ritorno numerico — se la
'      dichiarazione wasm divergesse dalla ABI (i64 vs double) il valore sarebbe un bit
'      reinterpretato, non 0/1.
'   3. Guardia sull'ingresso VUOTO (`brain ? ... : ""`): il JSON d'errore deve essere quello
'      del writer del MOTORE, con l'apostrofo escapato `\u0027` (non una stringa di ripiego).
'   4. Simboli "in coda" nel file (`ofx_brains_query_multi` è il primo, `ofx_brains_query`
'      l'ultimo per numero di argomenti): il generatore di thunk ha già sbagliato l'ULTIMO
'      simbolo alfabetico (newline finale persa -> `extern` in conflitto con l'header), quindi
'      il test esercita entrambi e verifica che siano RAGGIUNGIBILI (non un `extern` fittizio).
' Si asseriscono RELAZIONI (status, 0/1, chiusura del JSON), mai il JSON intero: quello è
' di graph/querymulti.bas.
' NOTA: querymulti.bas usa PROJECTFOLDER() per la fixture, quindi non è portabile su wasm
' (guest "/" = radice del repo): il percorso IO.CWD()+"/../../samples/Fixtures/..." seguito
' dal PREOPEN `/=shared` è quello che funziona su TUTTE e 4 le gambe.
' EXPECT: multi_ok=-1|multi_closed=-1|empty_err=-1|empty_escaped=-1|valid0=-1|valid1=-1|qb_error=-1
' WASM PREOPEN: /=shared
' WASM PREOPEN: /tmp=/tmp
IMPORT BRAINS
IMPORT IO

SUB Main()
  DIM fixture AS STRING
  DIM work AS STRING
  fixture = IO.CWD() + "/../../samples/Fixtures/graph-vault"
  work = "/tmp/gmb_mt_brains_abi_work"
  IF IO.DirExists(work) = 0 THEN MKDIR work
  BRAINS BUILD fixture, work

  DIM r AS STRING
  DIM h AS STRING
  DIM t AS STRING

  ' 1+4) ritorno CHAR* in proprietà, simbolo "in testa" del file: JSON lecito e CHIUSO
  r = BRAINS.QUERYMULTI("momentum", "graph-vault")
  h = LEFT(r, 1)
  t = RIGHT(r, 1)
  PRINT "multi_ok="; (h = "{" AND INSTR(r, "matches") > 0 AND INSTR(r, "momentum") > 0)
  ' chiuso con "}" = non troncato (un buffer corto o un `extern` sbagliato taglierebbe il JSON)
  PRINT "multi_closed="; (t = "}")

  ' 3) cervello vuoto: la guardia produce il JSON d'errore del MOTORE (non una stringa di
  ' ripiego), e questo EXPECT e' anche la REGRESSIONE di un difetto vero trovato qui il
  ' 2026-12-06: sul profilo wasm `access("")` ritorna 0 (POSIX ritorna ENOENT), quindi un
  ' cervello non risolto (percorso vuoto) superava la guardia, `fopen("")` riusciva e usciva
  ' "graph JSON non valido" invece di "brain '...' non disponibile come graph". Corretto in
  ' `gmb_graph_export.c` e `gmb_graph_engine.c` con `path[0] == '\0' || access(path, F_OK)`.
  r = BRAINS.BYTAG("", "")
  PRINT "empty_err="; (LEFT(r, 1) = "{" AND INSTR(r, "status") > 0)
  ' `\u0027` = l'apostrofo escaped dal writer JSON: prova che passa per il writer del motore.
  ' NIENTE `\u` in sorgente: il transpiler C lo interpreta (la riga diventa `"\\u0027"`, cioè
  ' un backslash e `u0027`, e INSTR cerca la sequenza sbagliata). `CHR(92)` = il backslash
  ' (CHR non è portabile come ARGOMENTO di PRINT — `PRINT ...; CHR(...)` dava 0 su C99Native —
  ' come VARIABILE in una concatenazione sì: l'hanno mostrato due prove separate).
  h = CHR(92)
  PRINT "empty_escaped="; (INSTR(r, h + "u0027") > 0)

  ' 2) ritorno DOUBLE: 0 esatto (lo stile è `PRINT (cond)` -> -1/0, come tutta la suite:
  ' un `(a = b)` come ARGOMENTO di stampa non è portabile). `is_double` con un `+` fra due
  ' condizioni -1/0 non divide i due valori, quindi non aggiunge nulla a valid0/valid1.
  PRINT "valid0="; (BRAINS.ISVALID("no-such-brain") = 0)
  PRINT "valid1="; (BRAINS.ISVALID("graph-vault") = 1)

  ' 4) lo stesso adattatore `ofx_brains_query` (arità 4: brain, op, a1, a2) su un cervello
  ' INESISTENTE: deve arrivare al writer del motore come al punto 3, non a un ramo diverso.
  ' "come graph" è un pezzo INTERNO del messaggio (non un suffisso): un troncamento o una
  ' guardia diversa lo perderebbe. Il percorso con nome NON vuoto è l'unico che distingue la
  ' guardia `path[0]` da un caso speciale sul solo nome vuoto.
  r = BRAINS.STATS("no-such-brain")
  PRINT "qb_error="; (INSTR(r, "come graph") > 0)

  RMDIR work, TRUE
END SUB