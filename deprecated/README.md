# deprecated/

Codice **morto** tolto dai percorsi compilati e conservato solo come riferimento storico.
Non è referenziato da nessun progetto, non entra in nessuna build e non va riutilizzato:
se serve una funzionalità, la si riprende dal motore C (fonte unica) o si riscrive qui
il minimo indispensabile.

## database/speed/ — storage gestito di SPEED (12 file, 1.482 righe)

Motore KV gestito (`Memtable`, SSTable, Bloom filter, WAL, compattazione, cursori) rimasto
orfano dopo la migrazione di SPEED al runtime C (2026-12-01, `NativeSpeed` → `gmb_db_speed_*`
in `libgmb_db`). Da allora memtable, WAL, SST, cursori, indici e manifest vivono **solo** nel
C: la façade `Basic.Databases.Speed.Database` è un ponte P/Invoke e il formato su disco lo
legge/scrive il motore C.

Verifica con cui è stato dichiarato morto (2026-12-05): zero riferimenti fuori dal grappolo
`Memtable`/`Sst*`/`Compactor`/`Wal`/`TransactionState`/`DatabaseIterator`/`BloomFilter`/
`SpeedDatabaseLock`/`ByteArrayEqualityComparer`/`DataTypeExtensions`; `Memtable` compariva nei
file vivi solo in due commenti. `DatabaseIterator` (il lettore SST) non era istanziato da
nessuno.

Restano vivi in `GMBasicSharp/modules/Database/SPEED/`: `NativeSpeed` (P/Invoke), `Database`
(façade), `Manifest` (formato del manifest, letto anche dal C), `Config`, `Helpers`,
`SpeedRecordJson`, `SpeedQueryPlan`, `SpeedDurabilityMode` e i partial di `Database`.

## database/dbf/ — storage gestito di DBF (26 file, 13.170 righe)

Motore DBF interamente gestito (`DbfEngine`, `DbfFile`, parser/scrittore campi, MEMO,
indici NTX/NDX/CDX/MDX, cursori, schema manager, replication log/applier, versioning,
aggregati) **eliminato** dal commit `9a5a10e1` ("DBF: elimina il motore gestito (26 file);
CREATE/EXPORT/IMPORT sul C") dopo la migrazione al motore C di `native/gmb_db_c`
(`DbfEngine.c`, `gmb_dbf.c`, `gmb_dbf_index.c`, `DbfFile.c`, … dentro `libgmb_db`).
Qui è conservato come riferimento storico, ricostruito dal commit padre `9a5a10e1^`.

Da allora lo storage DBF vive **solo** nel C: la catena C# è
`NativeDbf`/`NativeDbfEngine` (P/Invoke) + `DbfDriver` (driver RDD), `DbfDurabilityMode`
(enum) e i servizi (`DatabaseService.Native`, `IlRuntime`); parser, formati su disco,
indici, MEMO e transazioni li leggono/scrive il motore C.

Nessun file di questa cartella è compilato: non appartiene a un progetto (`GMBasicSharp/`),
non è referenziato e non entra nella build.

Ripristino: `git log --follow -- <file>` (la storia è conservata dal `git mv`).
