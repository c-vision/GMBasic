/* gmb_audio_mix.h — WAV in PCM e mixer software dei chunk (fase 2, D-2/D-3).
 *
 * PERCHÉ ESISTE. Fino alla fase 1 i WAV erano solo `Mix_Chunk` di SDL2_mixer: sul
 * nativo col device funzionavano, ma senza mixer (harness headless, wasm) `load_wav`
 * restituiva NULL e `SOUND LOAD`/`SOUND PLAY` erano muti. Qui c'è la seconda metà del
 * contratto: il WAV si DECODIFICA in PCM S16 stereo a GMB_SYNTH_RATE (una sola volta,
 * al caricamento) e il playback offline lo fa un mixer additivo sul buffer che il
 * chiamante rende (`gmb_audio_dev_render`). Col device SDL il chunk resta suo: `native`
 * porta il `Mix_Chunk*`, il PCM non serve e non si tocca il percorso nativo.
 *
 * CONTRATTO
 *   - solo PCM lineare 8/16 bit, mono/stereo (WAVE_FORMAT_PCM=1 e EXTENSIBLE=0xFFFE
 *     con sub-format PCM). Formati compressi → NULL esplicito, mai silenzio;
 *   - il resampling è lineare verso 44100 al caricamento, quindi il mixer non fa
 *     matematica per campione: `pos` avanza di 1 frame;
 *   - `loops` segue SDL: 0 = una volta, n = n ripetizioni in più, -1 = infinite;
 *   - `channel` < 0 = primo canale libero, altrimenti canale 0..GMB_MIX_CHANNELS-1;
 *   - il volume è sulla scala SDL (0..128), la stessa di `Mix_Volume`.
 * ========================================================================== */
#ifndef GMB_AUDIO_MIX_H
#define GMB_AUDIO_MIX_H

#include <stdint.h>

#define GMB_MIX_CHANNELS 16

typedef struct gmb_mix_chunk {
    int16_t* pcm;     /* S16 stereo interleaved a 44100; NULL se il chunk vive solo nel device */
    int32_t  frames;  /* frame (non campioni: un frame = L+R) */
    void*    native;  /* Mix_Chunk* quando il playback lo fa SDL2_mixer */
} gmb_mix_chunk;

/* Decodifica un WAV in PCM S16 stereo 44100. NULL = file illeggibile o formato non
 * supportato (esplicito, non un chunk muto). */
gmb_mix_chunk* gmb_mix_wav_load_pcm(const char* path);
/* Libera PCM e struttura; il `native` lo libera il chiamante (sa chi lo possiede). */
void gmb_mix_free(gmb_mix_chunk* ch);

int  gmb_mix_play(gmb_mix_chunk* ch, int channel, int loops);
/* Somma i chunk attivi sopra `out` (già scritto dal synth) e clampa. */
void gmb_mix_render(int16_t* out, int frames);
int  gmb_mix_playing(void);
/* action: 0 halt · 1 pause · 2 resume; channel < 0 = tutti. */
void gmb_mix_control(int action, int channel);
/* Volume SDL 0..128; channel < 0 = tutti i canali. */
void gmb_mix_set_volume(int channel, int sdl_volume);
void gmb_mix_reset(void);

#endif /* GMB_AUDIO_MIX_H */
