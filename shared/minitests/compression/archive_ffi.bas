' MiniTest: ARCHIVE.ZIP/UNZIP (funzioni FFI su libgmb_bsp) — round-trip store-format.
' I comandi legacy ZIP/UNZIP restano coperti da zip.bas/zip_fn.bas; qui si verifica la
' forma FUNZIONE qualificata, che dal 2026-11-29 è FFI e richiede IMPORT ARCHIVE.
' Path assoluti (la CWD differisce tra i backend).
' EXPECT: zip=-1|unzip=-1|content: hello archive
' WASM PREOPEN: /tmp=/tmp
IMPORT IO
IMPORT ARCHIVE

SUB Main()
  src$ = "/tmp/gmb_mt_archffi_a.txt"
  arc$ = "/tmp/gmb_mt_archffi.zip"
  outdir$ = "/tmp/gmb_mt_archffi_out"
  ' Cleanup deterministico: un archivio lasciato da una gamba precedente farebbe
  ' fallire la successiva (ZIP su archivio esistente).
  IF IO.FILEEXISTS(arc$) THEN KILL arc$

  DIM h AS LONG
  h = IO.FCREATE(src$)
  IO.FWRITE(h, "hello archive" + CHR(10))
  IO.FCLOSE(h)

  PRINT "zip="; ARCHIVE.ZIP(src$, arc$)
  PRINT "unzip="; ARCHIVE.UNZIP(arc$, outdir$)

  DIM l = IO.READLINES(outdir$ + "/gmb_mt_archffi_a.txt")
  PRINT "content: "; l(0)
END SUB
