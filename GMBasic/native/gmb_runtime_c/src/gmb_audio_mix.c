/* gmb_audio_mix.c — decoder WAV PCM e mixer software dei chunk (fase 2, D-2/D-3).
 *
 * Vedi gmb_audio_mix.h per il contratto. Qui ci sono le due sole cose che il file fa:
 * leggere un WAV PCM in PCM S16 stereo 44100, e sommare i chunk attivi nel buffer
 * che il chiamante rende quando NON c'è un device (harness headless e wasm).
 *
 * NIENTE MATEMATICA PER CAMPIONE. Il resampling verso 44100 avviene UNA volta al
 * caricamento (interpolazione lineare), quindi `pos` avanza di un frame intero e il
 * render è solo somma + clamp: nessuna divisione nel ciclo caldo.
 * ========================================================================== */
#include "gmb_audio_mix.h"
#include "gmb_synth.h"   /* GMB_SYNTH_RATE */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GMB_WAV_MAX_BYTES (64u * 1024u * 1024u)

static uint16_t rd_u16(const uint8_t* p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t rd_u32(const uint8_t* p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint8_t* wav_read_all(const char* path, size_t* out_size)
{
    FILE* f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long n = ftell(f);
    if (n <= 0 || (unsigned long)n > GMB_WAV_MAX_BYTES) { fclose(f); return NULL; }
    if (fseek(f, 0, SEEK_SET) != 0) { fclose(f); return NULL; }
    uint8_t* buf = (uint8_t*)malloc((size_t)n);
    if (!buf) { fclose(f); return NULL; }
    if (fread(buf, 1, (size_t)n, f) != (size_t)n) { free(buf); fclose(f); return NULL; }
    fclose(f);
    *out_size = (size_t)n;
    return buf;
}

/* Un campione al frame `idx`, canale 0 (L) o 1 (R); mono → lo stesso per entrambi. */
static int wav_sample(const uint8_t* pcm, int bits, int channels, int32_t idx, int right)
{
    int ch = right && channels > 1 ? 1 : 0;
    if (bits == 8)
    {
        /* WAV 8 bit è UNSIGNED: il centro è 128. */
        int v = (int)pcm[(size_t)idx * (size_t)channels + (size_t)ch];
        return (v - 128) << 8;
    }
    const uint8_t* p = pcm + ((size_t)idx * (size_t)channels + (size_t)ch) * 2u;
    return (int)(int16_t)rd_u16(p);
}

/* Decodifica PCM nel formato interno (S16 stereo 44100). */
static gmb_mix_chunk* wav_build(const uint8_t* pcm, int32_t src_frames, int channels,
                                int bits, uint32_t rate)
{
    if (src_frames <= 0 || channels < 1 || (bits != 8 && bits != 16)) return NULL;
    if (rate == 0) rate = (uint32_t)GMB_SYNTH_RATE;

    /* Frame di uscita: arrotondato; sempre almeno 1 per un WAV non vuoto. */
    int64_t out64 = ((int64_t)src_frames * GMB_SYNTH_RATE + (int64_t)rate / 2) / (int64_t)rate;
    if (out64 <= 0) return NULL;
    if (out64 > (int64_t)INT32_MAX / 2) return NULL;
    int32_t out_frames = (int32_t)out64;

    int16_t* dst = (int16_t*)malloc((size_t)out_frames * 2u * sizeof(int16_t));
    if (!dst) return NULL;

    double step = (double)rate / (double)GMB_SYNTH_RATE;   /* sorgente per frame di uscita */
    for (int32_t i = 0; i < out_frames; i++)
    {
        double sp = (double)i * step;
        int32_t i0 = (int32_t)sp;
        int32_t i1 = i0 + 1;
        double frac = sp - (double)i0;
        if (i0 >= src_frames) i0 = src_frames - 1;
        if (i1 >= src_frames) i1 = src_frames - 1;
        int l0 = wav_sample(pcm, bits, channels, i0, 0);
        int r0 = wav_sample(pcm, bits, channels, i0, 1);
        int l1 = wav_sample(pcm, bits, channels, i1, 0);
        int r1 = wav_sample(pcm, bits, channels, i1, 1);
        dst[(size_t)i * 2u]     = (int16_t)((double)l0 + ((double)l1 - (double)l0) * frac);
        dst[(size_t)i * 2u + 1] = (int16_t)((double)r0 + ((double)r1 - (double)r0) * frac);
    }

    gmb_mix_chunk* ch = (gmb_mix_chunk*)calloc(1, sizeof *ch);
    if (!ch) { free(dst); return NULL; }
    ch->pcm = dst;
    ch->frames = out_frames;
    return ch;
}

gmb_mix_chunk* gmb_mix_wav_load_pcm(const char* path)
{
    if (!path || !*path) return NULL;
    size_t size = 0;
    uint8_t* buf = wav_read_all(path, &size);
    if (!buf) return NULL;
    if (size < 12 || memcmp(buf, "RIFF", 4) != 0 || memcmp(buf + 8, "WAVE", 4) != 0)
    {
        free(buf);
        return NULL;
    }

    int have_fmt = 0, have_data = 0;
    uint16_t format = 0, channels = 0, bits = 0;
    uint32_t rate = 0;
    const uint8_t* data = NULL;
    uint32_t data_size = 0;

    size_t pos = 12;
    while (pos + 8 <= size)
    {
        const char* id = (const char*)(buf + pos);
        uint32_t csize = rd_u32(buf + pos + 4);
        size_t body = pos + 8;
        if (body + csize > size) csize = (uint32_t)(size - body);   /* file troncato: si legge quel che c'è */

        if (memcmp(id, "fmt ", 4) == 0 && csize >= 16)
        {
            format = rd_u16(buf + body);
            channels = rd_u16(buf + body + 2);
            rate = rd_u32(buf + body + 4);
            bits = rd_u16(buf + body + 14);
            /* WAVE_FORMAT_EXTENSIBLE: il vero formato è nei primi 2 byte del sub-format GUID. */
            if (format == 0xFFFE && csize >= 40)
                format = rd_u16(buf + body + 24);
            have_fmt = 1;
        }
        else if (memcmp(id, "data", 4) == 0)
        {
            data = buf + body;
            data_size = csize;
            have_data = 1;
        }

        pos = body + (size_t)csize + (csize & 1u);   /* i chunk sono allineati a word */
    }

    gmb_mix_chunk* out = NULL;
    if (have_fmt && have_data && format == 1 && data)
    {
        int bytes = bits / 8;
        if (bytes > 0 && channels > 0)
        {
            int32_t frames = (int32_t)(data_size / ((uint32_t)bytes * (uint32_t)channels));
            out = wav_build(data, frames, (int)channels, (int)bits, rate);
        }
    }
    free(buf);
    return out;
}

void gmb_mix_free(gmb_mix_chunk* ch)
{
    if (!ch) return;
    free(ch->pcm);
    free(ch);
}

/* ── mixer software: canali, voci, render additivo ─────────────────────────── */

typedef struct {
    gmb_mix_chunk* chunk;
    double  pos;      /* frame corrente (intero: nessun resampling a runtime) */
    int     loops;    /* -1 = infinite, 0 = una volta, n = n ripetizioni in più */
    int     paused;
    int     active;
} mix_voice_t;

static mix_voice_t g_voices[GMB_MIX_CHANNELS];
static int g_vol[GMB_MIX_CHANNELS];
static int g_vol_init;   /* 0 finché il default SDL (128) non è stato applicato */

static void mix_ensure_vol(void)
{
    if (g_vol_init) return;
    for (int i = 0; i < GMB_MIX_CHANNELS; i++) g_vol[i] = 128;   /* MIX_MAX_VOLUME */
    g_vol_init = 1;
}

void gmb_mix_reset(void)
{
    memset(g_voices, 0, sizeof g_voices);
    g_vol_init = 0;
}

int gmb_mix_play(gmb_mix_chunk* ch, int channel, int loops)
{
    if (!ch || !ch->pcm || ch->frames <= 0) return -1;
    mix_ensure_vol();

    int idx;
    if (channel < 0)
    {
        idx = -1;
        for (int i = 0; i < GMB_MIX_CHANNELS; i++)
            if (!g_voices[i].active) { idx = i; break; }
        if (idx < 0) idx = 0;   /* tutti occupati: si riusa il primo (come un device saturo) */
    }
    else
    {
        idx = channel % GMB_MIX_CHANNELS;
    }

    mix_voice_t* v = &g_voices[idx];
    v->chunk = ch;
    v->pos = 0.0;
    v->loops = loops < 0 ? -1 : loops;
    v->paused = 0;
    v->active = 1;
    return idx;
}

void gmb_mix_render(int16_t* out, int frames)
{
    if (!out || frames <= 0) return;
    mix_ensure_vol();
    for (int c = 0; c < GMB_MIX_CHANNELS; c++)
    {
        mix_voice_t* v = &g_voices[c];
        if (!v->active || v->paused || !v->chunk || !v->chunk->pcm) continue;
        int32_t total = v->chunk->frames;
        int gain = g_vol[c];
        if (gain <= 0) continue;
        for (int i = 0; i < frames; i++)
        {
            while (v->pos >= (double)total)
            {
                if (v->loops < 0) v->pos -= (double)total;
                else if (v->loops > 0) { v->loops--; v->pos -= (double)total; }
                else { v->active = 0; break; }
            }
            if (!v->active) break;
            size_t f = (size_t)v->pos;
            int32_t l = (int32_t)out[(size_t)i * 2u]     + (int32_t)(((int32_t)v->chunk->pcm[f * 2u]     * gain) / 128);
            int32_t r = (int32_t)out[(size_t)i * 2u + 1] + (int32_t)(((int32_t)v->chunk->pcm[f * 2u + 1] * gain) / 128);
            if (l > 32767) l = 32767; else if (l < -32768) l = -32768;
            if (r > 32767) r = 32767; else if (r < -32768) r = -32768;
            out[(size_t)i * 2u] = (int16_t)l;
            out[(size_t)i * 2u + 1] = (int16_t)r;
            v->pos += 1.0;
        }
    }
}

int gmb_mix_playing(void)
{
    for (int i = 0; i < GMB_MIX_CHANNELS; i++)
        if (g_voices[i].active) return 1;
    return 0;
}

void gmb_mix_control(int action, int channel)
{
    for (int i = 0; i < GMB_MIX_CHANNELS; i++)
    {
        if (channel >= 0 && i != channel % GMB_MIX_CHANNELS) continue;
        mix_voice_t* v = &g_voices[i];
        switch (action)
        {
        case 0: v->active = 0; v->chunk = NULL; v->pos = 0.0; break;
        case 1: if (v->active) v->paused = 1; break;
        case 2: if (v->active) v->paused = 0; break;
        default: break;
        }
    }
}

void gmb_mix_set_volume(int channel, int sdl_volume)
{
    if (sdl_volume < 0) sdl_volume = 0;
    if (sdl_volume > 128) sdl_volume = 128;
    mix_ensure_vol();
    if (channel < 0)
    {
        for (int i = 0; i < GMB_MIX_CHANNELS; i++) g_vol[i] = sdl_volume;
        return;
    }
    g_vol[channel % GMB_MIX_CHANNELS] = sdl_volume;
}
