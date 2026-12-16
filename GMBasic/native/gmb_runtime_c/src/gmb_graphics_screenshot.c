/* gmb_graphics_screenshot.c — screenshot PNG (estratto da gmb_graphics.c per evitare monolite) */
#include "gmb_graphics.h"
#include "gmb_graphics_internal.h"
#include "gmb_color_filter.h"   /* ui.color_filter: SAVE SCREEN mostra ciò che si vede */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdint.h>
#ifdef __has_include
#if __has_include(<zlib.h>)
#define GMB_GFX_HAVE_ZLIB 1
#include <zlib.h>
#endif
#else
#include <zlib.h>
#define GMB_GFX_HAVE_ZLIB 1
#endif

/* ============================ Screenshot PNG ============================ */

static void write_u32be(unsigned char* p, uint32_t v) { p[0]=(unsigned char)(v>>24); p[1]=(unsigned char)(v>>16); p[2]=(unsigned char)(v>>8); p[3]=(unsigned char)v; }

static uint32_t png_crc_update(uint32_t c, const unsigned char* data, size_t len)
{
    static uint32_t table[256];
    static int init = 0;
    if (!init)
    {
        for (uint32_t i = 0; i < 256; i++)
        {
            uint32_t v = i;
            for (int k = 0; k < 8; k++) v = (v & 1) ? (0xEDB88320u ^ (v >> 1)) : (v >> 1);
            table[i] = v;
        }
        init = 1;
    }
    for (size_t i = 0; i < len; i++) c = table[(c ^ data[i]) & 0xFF] ^ (c >> 8);
    return c;
}

static unsigned char* png_build_chunk(const char* type, const unsigned char* data,
                                     uint32_t clen, size_t* out_len)
{
    size_t total = 12 + (size_t)clen;
    unsigned char* c = (unsigned char*)malloc(total);
    if (!c) return NULL;
    write_u32be(c, clen);
    memcpy(c + 4, type, 4);
    if (clen > 0 && data) memcpy(c + 8, data, clen);
    uint32_t crc = png_crc_update(0xFFFFFFFFu, (const unsigned char*)type, 4);
    if (clen > 0 && data) crc = png_crc_update(crc, data, clen);
    write_u32be(c + 8 + clen, crc ^ 0xFFFFFFFFu);
    if (out_len) *out_len = total;
    return c;
}

static void write_png_chunk(FILE* f, const char* type, const unsigned char* data, uint32_t clen)
{
    size_t n = 0;
    unsigned char* c = png_build_chunk(type, data, clen, &n);
    if (!c) return;
    fwrite(c, 1, n, f);
    free(c);
}

/* F3 multimodale (2026-09-11): non più static — condiviso con gmb_image.c (§0bis). */
int save_png_rgb24(const char* path, const uint32_t* px, int w, int h)
{
#ifdef GMB_GFX_HAVE_ZLIB
    FILE* f = fopen(path, "wb");
    if (!f) return -1;
    unsigned char sig[8] = {137,80,78,71,13,10,26,10};
    fwrite(sig, 1, 8, f);

    unsigned char ihdr[13];
    write_u32be(ihdr, (uint32_t)w);
    write_u32be(ihdr + 4, (uint32_t)h);
    ihdr[8] = 8; ihdr[9] = 2; ihdr[10] = 0; ihdr[11] = 0; ihdr[12] = 0;
    write_png_chunk(f, "IHDR", ihdr, 13);

    /* raw scanlines con filtro 0 */
    size_t stride = (size_t)w * 3 + 1;
    unsigned char* raw = (unsigned char*)malloc(stride * (size_t)h);
    if (!raw) { fclose(f); return -1; }
    for (int y = 0; y < h; y++)
    {
        raw[(size_t)y * stride] = 0;
        for (int x = 0; x < w; x++)
        {
            uint32_t c = px[(size_t)y * w + x] & 0xFFFFFF;
            raw[(size_t)y * stride + 1 + (size_t)x * 3 + 0] = (unsigned char)(c >> 16);
            raw[(size_t)y * stride + 1 + (size_t)x * 3 + 1] = (unsigned char)(c >> 8);
            raw[(size_t)y * stride + 1 + (size_t)x * 3 + 2] = (unsigned char)c;
        }
    }
    uLongf clen = compressBound((uLong)(stride * (size_t)h));
    unsigned char* comp = (unsigned char*)malloc(clen);
    if (!comp) { free(raw); fclose(f); return -1; }
    if (compress2(comp, &clen, raw, (uLong)(stride * (size_t)h), Z_BEST_SPEED) != Z_OK) { free(comp); free(raw); fclose(f); return -1; }
    write_png_chunk(f, "IDAT", comp, (uint32_t)clen);
    free(comp);
    free(raw);
    write_png_chunk(f, "IEND", NULL, 0);
    fclose(f);
    return 0;
#else
    (void)path; (void)px; (void)w; (void)h;
    return -1;
#endif
}

/* PNG RGBA (color type 6, 8-bit) in MEMORIA: usato da CommonLib.ImageUtils (§0bis).
 * Stessi chunk/CRC del salvataggio file; *out malloc (free dal chiamante). */
int png_encode_rgba_bytes_mem(const unsigned char* rgba, int w, int h,
                              unsigned char** out, size_t* out_len)
{
    if (out) *out = NULL;
    if (out_len) *out_len = 0;
    if (!rgba || !out || !out_len || w <= 0 || h <= 0) return -1;
#ifdef GMB_GFX_HAVE_ZLIB
    unsigned char sig[8] = {137,80,78,71,13,10,26,10};
    unsigned char ihdr[13];
    write_u32be(ihdr, (uint32_t)w);
    write_u32be(ihdr + 4, (uint32_t)h);
    ihdr[8] = 8; ihdr[9] = 6; ihdr[10] = 0; ihdr[11] = 0; ihdr[12] = 0;

    size_t stride = (size_t)w * 4 + 1;
    size_t raw_len = stride * (size_t)h;
    unsigned char* raw = (unsigned char*)malloc(raw_len);
    if (!raw) return -1;
    for (int y = 0; y < h; y++)
    {
        raw[(size_t)y * stride] = 0;
        memcpy(raw + (size_t)y * stride + 1, rgba + (size_t)y * w * 4, (size_t)w * 4);
    }
    uLongf clen = compressBound((uLong)raw_len);
    unsigned char* comp = (unsigned char*)malloc(clen ? (size_t)clen : 1);
    if (!comp) { free(raw); return -1; }
    if (compress2(comp, &clen, raw, (uLong)raw_len, Z_BEST_SPEED) != Z_OK)
    { free(comp); free(raw); return -1; }
    free(raw);

    size_t c_ihdr = 0, c_idat = 0, c_iend = 0;
    unsigned char* b_ihdr = png_build_chunk("IHDR", ihdr, 13, &c_ihdr);
    unsigned char* b_idat = png_build_chunk("IDAT", comp, (uint32_t)clen, &c_idat);
    unsigned char* b_iend = png_build_chunk("IEND", NULL, 0, &c_iend);
    free(comp);
    if (!b_ihdr || !b_idat || !b_iend) { free(b_ihdr); free(b_idat); free(b_iend); return -1; }
    size_t total = 8 + c_ihdr + c_idat + c_iend;
    unsigned char* buf = (unsigned char*)malloc(total);
    if (!buf) { free(b_ihdr); free(b_idat); free(b_iend); return -1; }
    size_t off = 0;
    memcpy(buf + off, sig, 8); off += 8;
    memcpy(buf + off, b_ihdr, c_ihdr); off += c_ihdr;
    memcpy(buf + off, b_idat, c_idat); off += c_idat;
    memcpy(buf + off, b_iend, c_iend); off += c_iend;
    free(b_ihdr); free(b_idat); free(b_iend);
    *out = buf;
    *out_len = total;
    return 0;
#else
    (void)rgba; (void)w; (void)h;
    return -1;
#endif
}

/* Default HEADLESS della cattura offscreen (presente in gmb_gfx_present_sdl.c quando
 * SDL è linkato; debole per non rompere gli harness che compilano solo il sottoinsieme
 * runtime senza present SDL). */
#if defined(__GNUC__)
__attribute__((weak))
#endif
int gmb_gfx_present_capture(uint32_t* out, int w, int h)
{
    (void)out; (void)w; (void)h;
    return -1;
}

int gmb_gfx_save_screen_png(const char* path)
{
    /* SAVE SCREEN cattura la pagina VISIBILE (parità C# SaveScreen), non quella
     * attiva di disegno: dopo `SCREENSET 0` con attiva=1 il salvataggio deve
     * mostrare la pagina 0. */
    int vi = g_gfx.visible_page;
    if (vi < 0 || vi >= GMB_GFX_MAX_PAGES) vi = g_gfx.active_page;
    gmb_gfx_page_t* p = &g_gfx.pages[vi];
    if (!p->in_use || !p->pixels) return -1;
    /* Finestra reale: gli sprite sono composti dalla GPU e non sono nella pagina.
     * Rendi offscreen pagina+sprite e salva quel buffer (parità con ciò che si vede).
     * La cattura applica già `ui.color_filter` (stessa copia del present). */
    if (path)
    {
        size_t n = (size_t)p->w * (size_t)p->h;
        uint32_t* cap = (uint32_t*)malloc(n * sizeof(uint32_t));
        if (cap)
        {
            if (gmb_gfx_present_capture(cap, p->w, p->h) == 0)
            {
                int r = save_png_rgb24(path, cap, p->w, p->h);
                free(cap);
                return r;
            }
            free(cap);
        }
    }
    /* Headless (nessuna cattura GPU): qui la pagina è grezza, quindi il filtro
     * va applicato prima di scrivere il file — l'immagine salvata è ciò che si vede. */
    {
        int mode = gmb_color_filter_mode();
        if (mode <= GMB_CVF_NONE) return save_png_rgb24(path, p->pixels, p->w, p->h);
        size_t n = (size_t)p->w * (size_t)p->h;
        uint32_t* f = (uint32_t*)malloc(n * sizeof(uint32_t));
        if (!f) return save_png_rgb24(path, p->pixels, p->w, p->h);
        for (size_t i = 0; i < n; i++) f[i] = gmb_color_filter_rgba(p->pixels[i], mode);
        int r = save_png_rgb24(path, f, p->w, p->h);
        free(f);
        return r;
    }
}
