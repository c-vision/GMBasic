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

Ripristino: `git log --follow -- <file>` (la storia è conservata dal `git mv`).
