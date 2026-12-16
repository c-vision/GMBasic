/* ============================================================================
 * gmb_ide_file_selfcheck.c — preservazione di encoding, BOM, fine riga e
 * righe vuote finali (nucleo condiviso GUI/TUI).
 * ============================================================================ */
#include "gmb_ide_file.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <process.h>
#define GETPID _getpid
#define TMPFMT ".\\gmb_ide_file_selfcheck_%ld.tmp"
#else
#include <unistd.h>
#define GETPID getpid
#define TMPFMT "/tmp/gmb_ide_file_selfcheck_%ld.tmp"
#endif

static int g_fails = 0;
static int g_checks = 0;
static void check(int cond, const char* msg)
{
    g_checks++;
    if (!cond) { printf("FAIL %s\n", msg); g_fails++; }
}

static void check_bytes(const unsigned char* a, size_t an, const char* b, const char* msg)
{
    size_t bn = strlen(b);
    check(an == bn && (bn == 0 || memcmp(a, b, bn) == 0), msg);
}

int main(void)
{
    gmb_ide_filemeta_t meta;

    /* ---- decodifica e fine riga ------------------------------------------ */
    {
        const char* lf = "a\nb\n";
        char* t = gmb_ide_file_decode((const unsigned char*)lf, strlen(lf), &meta);
        check(t && !strcmp(t, "a\nb\n"), "decode: LF invariato");
        check(meta.encoding == GMB_IDE_ENC_UTF8 && meta.eol == GMB_IDE_EOL_LF,
              "decode: UTF-8 + LF");
        free(t);
    }
    {
        const char* crlf = "a\r\nb\r\n\r\n";
        char* t = gmb_ide_file_decode((const unsigned char*)crlf, strlen(crlf), &meta);
        check(t && !strcmp(t, "a\nb\n\n"), "decode: CRLF normalizzato in LF (righe vuote finali)");
        check(meta.eol == GMB_IDE_EOL_CRLF, "decode: fine riga CRLF riconosciuto");
        size_t n = 0;
        unsigned char* raw = gmb_ide_file_encode(t, strlen(t), &meta, &n);
        check_bytes(raw, n, crlf, "encode: CRLF ripristinato identico");
        free(raw);
        free(t);
    }
    {
        const char* cr = "a\rb\r";
        char* t = gmb_ide_file_decode((const unsigned char*)cr, strlen(cr), &meta);
        check(t && !strcmp(t, "a\nb\n"), "decode: CR normalizzato in LF");
        check(meta.eol == GMB_IDE_EOL_CR, "decode: fine riga CR riconosciuto");
        size_t n = 0;
        unsigned char* raw = gmb_ide_file_encode(t, strlen(t), &meta, &n);
        check_bytes(raw, n, cr, "encode: CR ripristinato identico");
        free(raw);
        free(t);
    }
    {
        /* Nessuna newline: default LF; righe vuote finali restano nel testo. */
        char* t = gmb_ide_file_decode((const unsigned char*)"a\n\n\n", 4, &meta);
        check(t && !strcmp(t, "a\n\n\n"), "decode: tre newline finali conservate");
        check(meta.eol == GMB_IDE_EOL_LF, "decode: nessun CR = LF");
        size_t n = 0;
        gmb_ide_filemeta_t m2 = { GMB_IDE_ENC_UTF8, GMB_IDE_EOL_LF };
        unsigned char* raw = gmb_ide_file_encode(t, strlen(t), &m2, &n);
        check_bytes(raw, n, "a\n\n\n", "encode: righe vuote finali conservate");
        free(raw);
        free(t);
    }
    {
        char* t = gmb_ide_file_decode((const unsigned char*)"", 0, &meta);
        check(t && !strcmp(t, ""), "decode: file vuoto");
        size_t n = 0;
        unsigned char* raw = gmb_ide_file_encode(t, 0, &meta, &n);
        check(raw && n == 0, "encode: file vuoto resta vuoto");
        free(raw);
        free(t);
    }

    /* ---- BOM UTF-8 -------------------------------------------------------- */
    {
        const char bom[] = "\xEF\xBB\xBFx = 1\r\n";
        const size_t blen = 3 + 5 + 2;
        char* t = gmb_ide_file_decode((const unsigned char*)bom, blen, &meta);
        check(t && !strcmp(t, "x = 1\n"), "UTF-8 BOM: rimosso e CRLF normalizzato");
        check(meta.encoding == GMB_IDE_ENC_UTF8_BOM && meta.eol == GMB_IDE_EOL_CRLF,
              "UTF-8 BOM: metadati");
        size_t n = 0;
        unsigned char* raw = gmb_ide_file_encode(t, strlen(t), &meta, &n);
        check(n == blen && memcmp(raw, bom, blen) == 0, "UTF-8 BOM: roundtrip identico");
        free(raw);
        free(t);
    }

    /* ---- UTF-16 LE/BE ----------------------------------------------------- */
    {
        /* "A" + U+00E9 + CRLF + U+1F600 (surrogate pair) */
        const unsigned char le[] = {
            0xFF, 0xFE,
            'A', 0x00,
            0xE9, 0x00,
            0x0D, 0x00, 0x0A, 0x00,
            0x3D, 0xD8, 0x00, 0xDE
        };
        char* t = gmb_ide_file_decode(le, sizeof le, &meta);
        check(t && strcmp(t, "A\xC3\xA9\n\xF0\x9F\x98\x80") == 0,
              "UTF-16LE: decodifica accenti, CRLF e surrogate pair");
        check(meta.encoding == GMB_IDE_ENC_UTF16LE && meta.eol == GMB_IDE_EOL_CRLF,
              "UTF-16LE: metadati");
        size_t n = 0;
        unsigned char* raw = gmb_ide_file_encode(t, strlen(t), &meta, &n);
        check(n == sizeof le && memcmp(raw, le, sizeof le) == 0,
              "UTF-16LE: roundtrip identico");
        free(raw);
        free(t);
    }
    {
        const unsigned char be[] = {
            0xFE, 0xFF,
            0x00, 'B',
            0x00, 0xE9,
            0x00, 0x0D, 0x00, 0x0A
        };
        char* t = gmb_ide_file_decode(be, sizeof be, &meta);
        check(t && strcmp(t, "B\xC3\xA9\n") == 0, "UTF-16BE: decodifica");
        check(meta.encoding == GMB_IDE_ENC_UTF16BE && meta.eol == GMB_IDE_EOL_CRLF,
              "UTF-16BE: metadati");
        size_t n = 0;
        unsigned char* raw = gmb_ide_file_encode(t, strlen(t), &meta, &n);
        check(n == sizeof be && memcmp(raw, be, sizeof be) == 0,
              "UTF-16BE: roundtrip identico");
        free(raw);
        free(t);
    }

    /* ---- byte singolo (non-UTF-8) ---------------------------------------- */
    {
        const unsigned char latin[] = { 'a', 0xE9, '\r', '\n' };
        char* t = gmb_ide_file_decode(latin, sizeof latin, &meta);
        check(t && strcmp(t, "a\xC3\xA9\n") == 0,
              "Latin-1: byte 0xE9 decodificato in UTF-8 (U+00E9)");
        check(meta.encoding == GMB_IDE_ENC_LATIN1 && meta.eol == GMB_IDE_EOL_CRLF,
              "Latin-1: metadati");
        size_t n = 0;
        unsigned char* raw = gmb_ide_file_encode(t, strlen(t), &meta, &n);
        check(n == sizeof latin && memcmp(raw, latin, sizeof latin) == 0,
              "Latin-1: roundtrip byte-esatto");
        free(raw);
        free(t);
    }

    /* ---- detect e misto --------------------------------------------------- */
    {
        const char* mixed = "a\r\nb\nc\r\n";
        gmb_ide_file_detect((const unsigned char*)mixed, strlen(mixed), &meta);
        check(meta.eol == GMB_IDE_EOL_CRLF && meta.encoding == GMB_IDE_ENC_UTF8,
              "detect: primo terminatore = CRLF, UTF-8");
        char* t = gmb_ide_file_decode((const unsigned char*)mixed, strlen(mixed), &meta);
        check(t && !strcmp(t, "a\nb\nc\n"), "decode misto: tutto normalizzato a LF");
        size_t n = 0;
        unsigned char* raw = gmb_ide_file_encode(t, strlen(t), &meta, &n);
        check_bytes(raw, n, "a\r\nb\r\nc\r\n", "encode misto: tutto col fine riga dominante");
        free(raw);
        free(t);
    }
    {
        const unsigned char trunc[] = { 'a', 0xC3 };
        char* t = gmb_ide_file_decode(trunc, sizeof trunc, &meta);
        check(meta.encoding == GMB_IDE_ENC_LATIN1, "UTF-8 troncato -> fallback byte singolo");
        check(t && strcmp(t, "a\xC3\x83") == 0, "UTF-8 troncato: decodifica senza crash");
        free(t);
        const unsigned char overlong[] = { 0xC0, 0xAF };
        gmb_ide_file_detect(overlong, sizeof overlong, &meta);
        check(meta.encoding == GMB_IDE_ENC_LATIN1, "UTF-8 overlong rifiutato -> fallback");
    }

    /* ---- load/save per percorso (file temporanei) ------------------------- */
    {
        char p1[256], p2[256], p3[256];
        snprintf(p1, sizeof p1, TMPFMT, (long)GETPID());
        snprintf(p2, sizeof p2, TMPFMT ".2", (long)GETPID());
        snprintf(p3, sizeof p3, TMPFMT ".3", (long)GETPID());
        remove(p1); remove(p2); remove(p3);

        /* CRLF + BOM + righe vuote finali */
        const char* raw1 = "\xEF\xBB\xBFSub Main()\r\n    PRINT 1\r\n\r\n\r\n";
        size_t raw1n = 3 + strlen("Sub Main()") + 2 + strlen("    PRINT 1") + 2 + 2 + 2;
        check(gmb_ide_file_write(p1, (const unsigned char*)raw1, raw1n) == 1,
              "io: scrittura file di prova");
        char* text = gmb_ide_file_load(p1);
        check(text && !strcmp(text, "Sub Main()\n    PRINT 1\n\n\n"),
              "load: testo normalizzato LF senza BOM, righe vuote finali presenti");
        check(gmb_ide_file_meta_for(p1, &meta) &&
              meta.encoding == GMB_IDE_ENC_UTF8_BOM && meta.eol == GMB_IDE_EOL_CRLF,
              "load: metadati ricordati per il percorso");

        /* l'editor modifica in LF e salva: torna BOM + CRLF */
        free(text);
        text = (char*)malloc(128);
        strcpy(text, "Sub Main()\n    PRINT 2\n\n");
        check(gmb_ide_file_save(p1, text) == 1, "save: scrittura riuscita");
        free(text);
        {
            size_t n = 0;
            unsigned char* got = gmb_ide_file_read(p1, &n);
            const char* want = "\xEF\xBB\xBFSub Main()\r\n    PRINT 2\r\n\r\n";
            check(got && n == 3 + strlen("Sub Main()") + 2 + strlen("    PRINT 2") + 2 + 2 &&
                  memcmp(got, want, n) == 0,
                  "save: encoding BOM, CRLF e righe vuote finali preservati");
            free(got);
        }

        /* Latin-1 con CRLF */
        {
            const unsigned char rawlat[] = { '/', '/', ' ', 0xE8, '\r', '\n', 'x', '\r', '\n' };
            check(gmb_ide_file_write(p2, rawlat, sizeof rawlat) == 1, "io: scrittura Latin-1");
            char* lt = gmb_ide_file_load(p2);
            check(lt && strcmp(lt, "// \xC3\xA8\nx\n") == 0, "load Latin-1: decodificato");
            free(lt);
            check(gmb_ide_file_save(p2, "// \xC3\xA9\nx\n") == 1, "save Latin-1: scrittura");
            size_t n = 0;
            unsigned char* got = gmb_ide_file_read(p2, &n);
            const unsigned char want[] = { '/', '/', ' ', 0xE9, '\r', '\n', 'x', '\r', '\n' };
            check(got && n == sizeof want && memcmp(got, want, n) == 0,
                  "save Latin-1: encoding originale e CRLF preservati");
            free(got);
        }

        /* Save As: i metadati si copiano sul nuovo percorso */
        check(gmb_ide_file_copy_meta(p1, p3) == 1, "copy_meta: copiati");
        check(gmb_ide_file_save(p3, "a\n") == 1, "save su percorso copiato");
        {
            size_t n = 0;
            unsigned char* got = gmb_ide_file_read(p3, &n);
            const char* want = "\xEF\xBB\xBF" "a\r\n";
            check(got && n == 3 + 3 && memcmp(got, want, n) == 0,
                  "copy_meta: il nuovo percorso eredita BOM/CRLF");
            free(got);
        }

        /* percorso mai letto: default UTF-8/LF */
        remove(p3);
        gmb_ide_file_forget(p3);
        check(gmb_ide_file_save(p3, "z\n") == 1, "save default: scrittura");
        {
            size_t n = 0;
            unsigned char* got = gmb_ide_file_read(p3, &n);
            check(got && n == 2 && memcmp(got, "z\n", 2) == 0,
                  "save default: UTF-8/LF per un percorso sconosciuto");
            free(got);
        }
        /* faccia FFI */
        check(gmb_idef_file_save(p2, "// \xC3\xA9\ny\n") == 1, "ffi save: ok");
        check(!strcmp(gmb_idef_file_load(p2), "// \xC3\xA9\ny\n"), "ffi load: testo atteso");
        check(gmb_idef_file_load("/no/such/file/gmb_ide_file.tmp")[0] == '\0',
              "ffi load: file assente -> stringa vuota");

        remove(p1); remove(p2); remove(p3);
        check(gmb_ide_file_load("/no/such/file/gmb_ide_file.tmp") == NULL,
              "load: file assente -> NULL");
    }

    if (g_fails == 0) printf("gmb_ide_file_selfcheck: %d controlli, 0 falliti\n", g_checks);
    return g_fails == 0 ? 0 : 1;
}
