# DBF / Clipper Test Fixtures

Golden binary fixtures for GM-Basic DBF regression tests. Dual-copy layout: **readonly** (immutable backup) and **working** (mutable copies for tests).

## Provenance & License

| Batch | Source | License |
|-------|--------|---------|
| 1 — dBase / FoxPro / VFP / codepage | [yellowfeather/DbfDataReader](https://github.com/yellowfeather/DbfDataReader/tree/main/test/fixtures) | MIT |
| 2 — shapefile DBF sidecars | [mbostock/shapefile](https://github.com/mbostock/shapefile/tree/master/test) | ISC |
| 3 — Natural Earth 110m | [nvkelso/natural-earth-vector](https://github.com/nvkelso/natural-earth-vector) | Public domain |

## Directory Layout

```
Fixtures/Dbf/
├── README.md
├── readonly/          # golden backup — never modify in tests
│   ├── dbase3/
│   ├── dbase3-memo/
│   ├── dbase4-memo/
│   ├── foxpro-memo/
│   ├── vfp/
│   ├── codepage/
│   ├── shapefile/
│   └── natural-earth/
└── working/           # mutable copies for GM-Basic tests
    └── (same subdirs)
```

## Restore from Backup

If a test corrupts a working copy, restore from readonly:

```sh
# single file
cp readonly/dbase3/dbase_03.dbf working/dbase3/dbase_03.dbf

# entire subdir
cp -R readonly/vfp/. working/vfp/

# full reset (all working copies)
for d in dbase3 dbase3-memo dbase4-memo foxpro-memo vfp codepage shapefile natural-earth; do
  cp -R "readonly/$d/." "working/$d/"
done
```

Readonly tree is protected with `chmod -R a-w readonly/`. To refresh fixtures from upstream, re-download into `readonly/`, then re-copy to `working/`.

## Fixture Catalog

| File | Version byte | Memo | Subdir | Source URL |
|------|-------------|------|--------|------------|
| dbase_03.dbf | 0x03 | — | dbase3 | [link](https://raw.githubusercontent.com/yellowfeather/DbfDataReader/main/test/fixtures/dbase_03.dbf) |
| dbase_03_summary.txt | — | — | dbase3 | golden expected output |
| dbase_83.dbf | 0x83 | DBT | dbase3-memo | [link](https://raw.githubusercontent.com/yellowfeather/DbfDataReader/main/test/fixtures/dbase_83.dbf) |
| dbase_83.dbt | — | DBT | dbase3-memo | memo companion |
| dbase_83_summary.txt | — | — | dbase3-memo | golden expected output |
| dbase_83_missing_memo.dbf | 0x83 | DBT (missing) | dbase3-memo | [link](https://raw.githubusercontent.com/yellowfeather/DbfDataReader/main/test/fixtures/dbase_83_missing_memo.dbf) |
| dbase_8b.dbf | 0x8B | DBT | dbase4-memo | [link](https://raw.githubusercontent.com/yellowfeather/DbfDataReader/main/test/fixtures/dbase_8b.dbf) |
| dbase_8b.dbt | — | DBT | dbase4-memo | memo companion |
| dbase_8b_summary.txt | — | — | dbase4-memo | golden expected output |
| dbase_f5.dbf | 0xF5 | FPT | foxpro-memo | [link](https://raw.githubusercontent.com/yellowfeather/DbfDataReader/main/test/fixtures/dbase_f5.dbf) |
| dbase_f5.fpt | — | FPT | foxpro-memo | memo companion |
| dbase_f5_summary.txt | — | — | foxpro-memo | golden expected output |
| dbase_30.dbf | 0x30 | FPT | vfp | [link](https://raw.githubusercontent.com/yellowfeather/DbfDataReader/main/test/fixtures/dbase_30.dbf) |
| dbase_30.fpt | — | FPT | vfp | memo companion |
| dbase_30_summary.txt | — | — | vfp | golden expected output |
| dbase_31.dbf | 0x31 | FPT | vfp | [link](https://raw.githubusercontent.com/yellowfeather/DbfDataReader/main/test/fixtures/dbase_31.dbf) |
| dbase_31_summary.txt | — | — | vfp | golden expected output |
| cp1251.dbf | 0x30 | — | codepage | [link](https://raw.githubusercontent.com/yellowfeather/DbfDataReader/main/test/fixtures/cp1251.dbf) |
| cp1251_summary.txt | — | — | codepage | golden expected output |
| date-property.dbf | 0x03 | — | shapefile | [link](https://raw.githubusercontent.com/mbostock/shapefile/master/test/date-property.dbf) |
| boolean-property.dbf | 0x03 | — | shapefile | [link](https://raw.githubusercontent.com/mbostock/shapefile/master/test/boolean-property.dbf) |
| mixed-properties.dbf | 0x03 | — | shapefile | [link](https://raw.githubusercontent.com/mbostock/shapefile/master/test/mixed-properties.dbf) |
| empty.dbf | 0x03 | — | shapefile | [link](https://raw.githubusercontent.com/mbostock/shapefile/master/test/empty.dbf) |
| ne_110m_admin_0_countries.dbf | 0x03 | — | natural-earth | [link](https://raw.githubusercontent.com/nvkelso/natural-earth-vector/master/110m_cultural/ne_110m_admin_0_countries.dbf) |

**Note:** `dbase_83_missing_memo_summary.txt` does not exist upstream; use `dbase_83_missing_memo.dbf` for missing-memo error-path tests only.

## Test Matrix (planned)

| Fixture subdir | Test focus | Sample |
|----------------|------------|--------|
| dbase3 | dBase III header, no memo | `ClipperDbfFixtureRead.bas` |
| dbase3-memo | DBT memo, missing memo file | TBD |
| dbase4-memo | dBase IV memo (0x8B) | TBD |
| foxpro-memo | FoxPro FPT (0xF5) | TBD |
| vfp | Visual FoxPro 0x30/0x31 + FPT | TBD |
| codepage | Windows-1251 OEM codepage | TBD |
| shapefile | ESRI sidecar DBF (minimal schema) | TBD |
| natural-earth | Real-world large record count | TBD |

Golden `*_summary.txt` files from DbfDataReader are the expected row-dump reference for read/compare tests.

## Generated fixture: VFP NULL + AUTOINCREMENT (`vfp-null-autoinc/`)

`vfp_na.dbf` is generated by the project (not upstream) to exercise two Visual FoxPro
features that the upstream fixtures do not cover together. Layout (little-endian):

| offset | content |
|--------|---------|
| 0 | version `0x31` (Visual FoxPro + autoincrement) |
| 8-9 | header length 193 = 32 + 5*32 + 1 (no backlink) |
| 10-11 | record length 96 (delete flag + 4+20+30+40 + 1 null bitmap) |
| 32 | field descriptors: `ID` I 4 flags `0x0C` next=103 step=1; `NOME` C 20; `NOTE` C 30 nullable `0x02`; `EMAIL` C 40 nullable `0x02`; `_NullFlags` type `'0'` length 1 flags `0x01` (system) |
| 192 | header terminator `0x0D` |
| 193 | 3 records of 96 bytes, then EOF `0x1A` |

Null bitmap (last byte of each record): bit 0 = `NOTE`, bit 1 = `EMAIL`. Records:
1) ID 100, NOME Alice, NOTE NULL, EMAIL a@x; 2) ID 101, NOME Bob, NOTE hello, EMAIL NULL;
3) ID 102, NOME Cara, both set.

The engine hides `_NullFlags` from the visible schema, reads NULL as NIL (text projection
empty), writes NIL as NULL, and generates/updates the autoincrement value in the field
descriptor (bytes 19-22) ignoring any value supplied by the caller.

`readonly/vfp/dbase_31.dbf` is the upstream Visual FoxPro 0x31 fixture (77 product rows,
263-byte backlink, `PRODUCTID` with autoincrement flag `0x0C`, next 78): real-world coverage
of the same features plus the VFP header backlink.

## Generated fixture: VFP Varchar/Varbinary/Blob (`vfp-varchar/`)

`vfp_42.dbf` + `vfp_42.fpt` are generated by the project to cover Visual FoxPro 0x42
(Varchar/Varbinary/Blob). Layout (little-endian unless stated):

| offset | content |
|--------|---------|
| 0 | version `0x42` |
| 8-9 | header length 225 = 32 + 6*32 + 1 |
| 10-11 | record length 62 (delete flag + 4+20+20+12+4 + 1 null bitmap) |
| 28 | table flags `0x02` (memo file present) |
| 32 | descriptors: `ID` I 4 flags `0x0C` next=52 step=1; `VC` V 20; `VN` V 20 nullable `0x02`; `QV` Q 12 binary `0x04`; `BL` W 4 flags `0x04`; `_NullFlags` type `'0'` length 1 flags `0x01` |
| 192 | header terminator `0x0D` |
| 193 | 2 records of 62 bytes, then EOF `0x1A` |

`_NullFlags` bit order: bit 0 = `VC` varlength, bit 1 = `VN` varlength, bit 2 = `VN` NULL,
bit 3 = `QV` varlength. Records:
1) ID 50, VC "hello" (varlength, last byte 5), VN NULL, QV "abc" (varlength, last byte 3),
   BL = blob block 8 ("BLB1"); 2) ID 51, VC 20 chars (bit 0 clear, no length byte),
   VN "world" (varlength 5), QV 12 chars (bit 3 clear), no blob.

The `.fpt` uses the standard VFP layout: block size 64 (big-endian at offset 6), header
512 bytes, first data block at index 8 (offset 512), Blob type 0 (binary) with a 4-byte
big-endian length. Long field names (>10 chars) are stored in the `.dbc` container, not in
the `.dbf`: for free tables the 10-char descriptor name is the canonical name.

## Generated fixture: JOIN with memo (`join-memo/`)

`ja.dbf`/`ja.dbt` and `jb.dbf`/`jb.dbt` are generated by the project to exercise
`JOIN WITH` when the joined tables carry memo fields, which the upstream fixtures do not
cover. Both are dBase III with memo (version `0x83`), two records each:

| file | fields | records |
|------|--------|---------|
| `ja` | `ID` C 10, `TXT` M 10 | `A` / 500 chars, `B` / 500 chars |
| `jb` | `ID` C 10, `NOTE` M 10 | `A` / 500 chars, `C` / 500 chars |

`JOIN ... FOR A.ID = B.ID` matches one pair (`A`/`A`) and must produce a table whose memo
fields are **copied by content** into a new `.dbt` (the source block pointers are not
portable between files), with the duplicated `ID` renamed to `ID1` and `_NullFlags`
absent (no VFP bitmap). MiniTest: `dbf/dbf_join_memo`.

The VFP side of the same command (V/Q/W + NULL + duplicated names) is covered by
`dbf/dbf_join_vfp`, which self-joins two copies of `readonly/vfp-varchar/vfp_42.dbf`.

## Generated fixture: JOIN beyond 64 fields (`join-wide/`)

`wa.dbf` and `wb.dbf` are generated by the project to prove that `JOIN WITH` is not
limited to 64 output fields (a DBF table can carry up to 255). Both are VFP 0x30 without
memo, 40 fields of type `C(4)` (header 1313 bytes, record 161) and 2 records:

| file | fields | records |
|------|--------|---------|
| `wa` | `KA`, `A02`…`A40` | `K1` / `A2`…`A40`, `K2` / `a2`…`a40` |
| `wb` | `KA`, `B02`…`B40` | `K1` / `B2`…`B40`, `K2` / `b2`…`b40` |

`JOIN ... FOR A.KA = B.KA` yields 2 records with 80 **visible** fields: `KA`, `A02`…`A40`,
`KA1` (duplicate renamed), `B02`…`B40`, no `_NullFlags` (no nullable/V/Q fields).
MiniTest: `dbf/dbf_join_wide`.
