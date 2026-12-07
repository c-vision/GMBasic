/* ============================================================================
 * gmb_audio_wasm.c — l'audio del profilo wasm `--ui canvas` (F12 passo D del
 * piano `Piani/(open) - C99Native-Wasm32-Wasi-e-Gamba-GPM.md`).
 *
 * PERCHÉ ESISTE. Nel profilo wasm non c'è un device audio: `gmb_audio_dev.c`
 * prova il `dlopen` di SDL2_mixer, che in wasi-libc restituisce NULL, e resta in
 * modalità OFFLINE — la stessa dei test headless. Ma "offline" significa che i
 * campioni li rende CHI CHIAMA (`gmb_audio_render`), e finora in wasm nessuno li
 * chiedeva: il motore a 8 voci produceva e scartava. Qui c'è la pompa: a ogni
 * confine di frame (`TICK`/`DOEVENTS`, cioé `gmb_tui_present_gfx`/`gmb_ui_frame`)
 * si rende il tempo TRASCORSO e lo si consegna alla pagina con l'import
 * `gmbau.push`. È lo stesso `gmb_synth_render` del nativo: una sola sintesi, non
 * una seconda implementazione in JavaScript.
 *
 * PERCHÉ IL TEMPO DI PARETE, NON I FRAME. Il numero di campioni non è "735 per
 * frame": se un frame costa 25 ms, un blocco da 16,7 ms di audio lascerebbe la
 * coda della pagina vuota. La base è `gmb_clock_now_ns()` e il target si conta
 * sul clock VERO della sintesi (campioni resi), quindi il buffer segue il tempo
 * reale e non accumula deriva. Un blocco più lungo di ~93 ms (programma fermo,
 * pagina in background) si TRONCA e si riallinea: è un limite dichiarato, non un
 * accumulo silenzioso che poi esplode in un burst.
 *
 * CHI CHIUDE LA CODA. Un programma che suona e poi esce (`SOUND 440, 0.5` senza
 * un frame successivo) sul nativo aspetta il tono (SOUND bloccante col device);
 * qui la nota resterebbe nella coda della sintesi. Il programma emesso nel
 * profilo core registra `atexit(gmb_audio_wasm_finish)`: l'uscita materializza
 * le note ancora in coda, in blocchi, con un tetto dichiarato (20 s). La pagina
 * NON chiude l'AudioContext all'uscita del programma: i buffer già accodati
 * finiscono di suonare.
 *
 * LIMITI DICHIARATI. Il present cade al confine di frame, quindi una nota parte
 * al confine successivo (≤ 1 frame di latenza); l'audio dei programmi senza
 * ciclo di frame arriva tutto all'uscita. I WAV (`SOUND LOAD`/`SOUND PLAY #h`)
 * suonano come i toni: il mixer software (gmb_audio_mix.c) rende i chunk nello
 * stesso buffer, quindi il profilo wasm non è più muto sui file.
 *
 * CHI LO COMPILA. Sempre nel profilo wasm: in headless le due facce esistono e
 * non fanno nulla (nessun import, nessun device), così il programma emesso può
 * registrarle senza condizionali. Nel nativo il file non è in CMake: il profilo
 * core non si usa lì.
 * ========================================================================== */
#include "gmb_audio.h"
#include "gmb_clock.h"
#include "gmb_synth.h"

#include <stdint.h>

#if defined(__wasm32__) && defined(GMB_UI_WASM_CANVAS)

/* --- Import: la pagina riceve PCM S16 stereo interleaved -------------------
 * `frames` è il numero di frame (4 byte ciascuno: L/R). Il glue JS legge la
 * memoria lineare del modulo (esporta `memory`) e accoda i buffer sull'
 * `AudioContext`. Nessun valore di ritorno: l'audio non può far fallire il
 * programma (una pagina senza audio è un problema dell'host, non del BASIC). */
__attribute__((import_module("gmbau"), import_name("push")))
void gmb_wasm_audio_push(const void* pcm, int frames);

#define GMB_AUDIO_WASM_CHUNK  1024   /* ~23 ms: un messaggio piccolo per la pagina */
#define GMB_AUDIO_WASM_MAX    4096   /* oltre ~93 ms di ritardo il blocco si tronca */
#define GMB_AUDIO_WASM_TAIL   20     /* secondi di coda materializzati all'uscita */

static int16_t g_pcm[GMB_AUDIO_WASM_CHUNK * 2];
static int     g_active;          /* 1 = la linea audio è aperta (c'è chi ascolta) */
static int64_t g_wall_base_ns;    /* istante di riferimento della linea */
static int64_t g_clock_base;      /* campioni già resi in quell'istante */

static void push_block(int frames)
{
    if (frames <= 0) return;
    gmb_wasm_audio_push(g_pcm, frames);
}

/* Rende il tempo trascorso dall'ultimo confine. Chiamata ai confini di frame. */
void gmb_audio_wasm_pump(void)
{
    int64_t now = gmb_clock_now_ns();

    /* Niente da suonare e linea chiusa: non si consuma memoria né traffico. Il
     * programma muto non paga nemmeno un byte di PCM. `gmb_audio_is_playing`
     * copre ENTRAMBE le sorgenti: le voci della sintesi e i WAV del mixer
     * software (senza, un programma che fa solo `SOUND PLAY #h` restava muto). */
    if (!gmb_audio_is_playing())
    {
        g_active = 0;
        g_wall_base_ns = now;
        g_clock_base = gmb_synth_clock();
        return;
    }

    /* Prima nota della linea: si prende il riferimento SENZA rendere, così il
     * blocco successivo copre esattamente il tempo da qui in avanti. */
    if (!g_active)
    {
        g_active = 1;
        g_wall_base_ns = now;
        g_clock_base = gmb_synth_clock();
        return;
    }

    int64_t elapsed = now - g_wall_base_ns;
    if (elapsed < 0) elapsed = 0;
    int64_t target = g_clock_base + elapsed * (int64_t)GMB_SYNTH_RATE / 1000000000LL;
    int64_t want = target - gmb_synth_clock();
    if (want <= 0) return;
    if (want > GMB_AUDIO_WASM_MAX) want = GMB_AUDIO_WASM_MAX;   /* tronca (dichiarato) */

    while (want > 0)
    {
        int n = want > GMB_AUDIO_WASM_CHUNK ? GMB_AUDIO_WASM_CHUNK : (int)want;
        int got = gmb_audio_render(g_pcm, n);
        if (got <= 0) break;               /* device aperto: rende il suo hook, non noi */
        push_block(got);
        want -= got;
    }

    /* Il riferimento si conta dal clock VERO (campioni resi), mai da un
     * accumulatore: un blocco troncato non si trascina nei frame successivi. */
    g_wall_base_ns = now;
    g_clock_base = gmb_synth_clock();
}

/* Materializza all'uscita le note ancora in coda (SOUND/PLAY che sul nativo
 * bloccano). Registrata con `atexit` dal `main` emesso nel profilo core. */
void gmb_audio_wasm_finish(void)
{
    int64_t cap = (int64_t)GMB_SYNTH_RATE * GMB_AUDIO_WASM_TAIL;
    int64_t total = 0;
    while (total < cap && gmb_audio_is_playing())
    {
        int got = gmb_audio_render(g_pcm, GMB_AUDIO_WASM_CHUNK);
        if (got <= 0) break;
        push_block(got);
        total += got;
    }
    g_active = 0;
    g_wall_base_ns = 0;
    g_clock_base = 0;
}

#else
/* Headless (wasm senza canvas) e build nativa: le facce esistono perché il
 * programma emesso nel profilo core le registra, e non fanno nulla. Nessun
 * import `gmbau`: il `.wasm` headless continua a girare col solo WASI. */
void gmb_audio_wasm_pump(void) {}
void gmb_audio_wasm_finish(void) {}
#endif
