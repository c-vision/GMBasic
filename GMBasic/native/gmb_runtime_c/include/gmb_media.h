/* ============================================================================
 * gmb_media.h — API in-memory RGBA per ImageUtils/VideoUtils (runtime C condiviso).
 * ============================================================================ */
#ifndef GMB_MEDIA_H
#define GMB_MEDIA_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Immagini PNG (RGBA 8-bit) in memoria; buffer output malloc, liberare con gmb_media_free. */
const char* gmb_image_error(void);
/* Testo errore con fallback per kind (0 encode PNG, 1 decode PNG) e messaggio scrittura. */
const char* gmb_image_error_text(int kind);
char* gmb_image_write_error_text(const char* message);
int  gmb_image_read_png_rgba(const char* path, unsigned char** out_rgba, int* out_w, int* out_h);
int  gmb_image_encode_png_rgba(const unsigned char* rgba, size_t rgba_len, int w, int h,
                               unsigned char** out, size_t* out_len);
int  gmb_image_resize_rgba(const unsigned char* src, size_t src_len,
                           int sw, int sh, int dw, int dh, unsigned char** out);
int  gmb_image_crop_rgba(const unsigned char* src, size_t src_len,
                         int sw, int sh, int x, int y, int w, int h,
                         unsigned char** out, int* out_w, int* out_h);
int  gmb_image_embed_rgba(const unsigned char* rgba, size_t rgba_len,
                          int w, int h, double* out64);
void gmb_media_free(void* p);

/* Video Y4M: info in interi + frame RGBA in memoria. */
const char* gmb_video_error(void);
const char* gmb_video_error_text(void);
int  gmb_video_info_ints(const char* path, int* w, int* h, int* fps, int* frames);
int  gmb_video_frame_rgba(const char* path, int index,
                          unsigned char** out_rgba, int* out_w, int* out_h);

#ifdef __cplusplus
}
#endif

#endif /* GMB_MEDIA_H */
