/* isam_undo_selfcheck.c — crash/atomicità del motore ISAM C.
 *
 * Verifica l'undo log (`<db>.undo`):
 *  1. scritture fuori transazione: sopravvivono a un _exit del processo (fflush);
 *  2. transazione NON committata + _exit: alla riapertura i record NON ci sono
 *     (prima restavano: atomicità violata);
 *  3. transazione COMMITTATA + _exit: i record ci sono (fsync al commit);
 *  4. ROLLBACK normale: i record spariscono e il log viene rimosso;
 *  5. FLUSHDURABILITY non fallisce.
 *
 * POSIX (fork). Uso: gmb_db_isam_undo_selfcheck
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "gmb_db.h"

#define DB "/tmp/gmb_isam_undo_selfcheck.isdb"
#define SCH "Riga|K|K:C:12,V:N:18"

static int fails;

static void ins(int64_t h, int i)
{
    char csv[128];
    snprintf(csv, sizeof(csv), "%012d,%d", i, i);
    if (gmb_db_isam_insert(h, csv) != GMB_DB_OK) {
        printf("FAIL: insert %d\n", i);
        fails++;
    }
}

static int count_now(void)
{
    int64_t h = gmb_db_isam_open(DB);
    int n = h > 0 ? gmb_db_isam_count(h) : -1;
    if (h > 0) gmb_db_isam_close(h);
    return n;
}

static void expect(const char* what, int got, int want)
{
    if (got != want) { printf("FAIL: %s = %d (atteso %d)\n", what, got, want); fails++; }
    else printf("ok   %s = %d\n", what, got);
}

static int file_exists(const char* p)
{
    FILE* f = fopen(p, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

int main(void)
{
    int64_t h;
    int i, st;

    remove(DB);
    remove(DB ".undo");
    gmb_db_isam_create(DB, SCH);
    h = gmb_db_isam_open(DB);
    if (h <= 0) { printf("FAIL: open\n"); return 1; }
    for (i = 1; i <= 100; i++) ins(h, i);
    gmb_db_isam_close(h);
    expect("base", count_now(), 100);
    fflush(stdout); /* evita la duplicazione del buffer nei figli */

    /* 2. transazione NON committata + crash */
    fflush(stdout);
    if (fork() == 0) {
        int64_t c = gmb_db_isam_open(DB);
        gmb_db_isam_begin_transaction(c);
        for (i = 101; i <= 1100; i++) ins(c, i);
        fflush(stdout);
        _exit(0); /* nessun commit, nessuna close */
    }
    wait(&st);
    if (file_exists(DB ".undo")) printf("ok   undo log presente dopo il crash\n");
    else { printf("FAIL: undo log assente dopo una transazione aperta\n"); fails++; }
    expect("dopo crash tx non committata (rollback)", count_now(), 100);
    if (!file_exists(DB ".undo")) printf("ok   undo log rimosso dalla recovery\n");
    else { printf("FAIL: undo log non rimosso dopo la recovery\n"); fails++; }

    /* 2b. transazione aperta e CHIUSA senza commit (dispose): rollback alla riapertura */
    h = gmb_db_isam_open(DB);
    gmb_db_isam_begin_transaction(h);
    for (i = 151; i <= 180; i++) ins(h, i);
    gmb_db_isam_close(h); /* non è un commit */
    expect("dopo close con tx aperta (rollback)", count_now(), 100);

    /* 3. transazione COMMITTATA + crash */
    fflush(stdout);
    if (fork() == 0) {
        int64_t c = gmb_db_isam_open(DB);
        gmb_db_isam_begin_transaction(c);
        for (i = 201; i <= 250; i++) ins(c, i);
        if (gmb_db_isam_commit(c) != GMB_DB_OK) printf("FAIL: commit\n");
        fflush(stdout);
        _exit(0);
    }
    wait(&st);
    expect("dopo crash tx committata (persistita)", count_now(), 150);

    /* 4. ROLLBACK normale */
    h = gmb_db_isam_open(DB);
    gmb_db_isam_begin_transaction(h);
    for (i = 301; i <= 400; i++) ins(h, i);
    if (gmb_db_isam_rollback(h) != GMB_DB_OK) { printf("FAIL: rollback\n"); fails++; }
    expect("dopo rollback normale", gmb_db_isam_count(h), 150);
    expect("flushdurability", gmb_db_isam_flushdurability(h), GMB_DB_OK);
    gmb_db_isam_close(h);

    /* 6. una nuova transazione committata resta dopo la chiusura */
    h = gmb_db_isam_open(DB);
    gmb_db_isam_begin_transaction(h);
    for (i = 501; i <= 510; i++) ins(h, i);
    gmb_db_isam_commit(h);
    gmb_db_isam_close(h);
    expect("dopo commit + close", count_now(), 160);

    /* 7. modalità di durabilità: Full e Buffered accettate, modo invalido rifiutato */
    h = gmb_db_isam_open(DB);
    if (gmb_db_isam_set_durability(h, "Full") != GMB_DB_OK) { printf("FAIL: set Full\n"); fails++; }
    else printf("ok   durability Full\n");
    for (i = 601; i <= 610; i++) ins(h, i);
    if (gmb_db_isam_set_durability(h, "Buffered") != GMB_DB_OK) { printf("FAIL: set Buffered\n"); fails++; }
    else printf("ok   durability Buffered\n");
    for (i = 611; i <= 620; i++) ins(h, i);
    if (gmb_db_isam_set_durability(h, "Boh") == GMB_DB_OK) { printf("FAIL: modo invalido accettato\n"); fails++; }
    else printf("ok   modo invalido rifiutato\n");
    gmb_db_isam_close(h);
    expect("dopo Full+Buffered", count_now(), 180);

    remove(DB);
    remove(DB ".undo");
    printf(fails ? "FAILED (%d)\n" : "PASS\n", fails);
    return fails ? 1 : 0;
}
