/* gmb_3d_hw.c — PH: renderer HARDWARE del motore 3D (OpenGL 3.2 core offscreen).
 *
 * Su macOS (unico host con GPU/OpenGL disponibile senza link aggiunti) il
 * contesto e le funzioni GL/CGL si caricano a RUNTIME da
 * /System/Library/Frameworks/OpenGL.framework/OpenGL con dlopen/dlsym: la
 * dylib `gmb_3d` resta linkata con -undefined dynamic_lookup, nessun framework
 * nel link. Altrove `gmb_3d_hw_available()` torna 0 e il renderer resta
 * SOFTWARE: il gate dichiara SKIP, non verde finto.
 *
 * Pipeline (Piano-Motore-3D §PH, Level 2):
 *   - FBO RGBA8 + depth24 della dimensione del target;
 *   - il fondo (tinta + cielo gia' disegnati in software nel target) entra
 *     come texture fullscreen;
 *   - i triangoli arrivano gia' clippati, scartati da far/cull/winding da
 *     `gmb_3d_mesh_draw_env`: qui si accumulano in batch e si disegnano con
 *     pipeline depth; la luce e' PER VERTICE con le stesse funzioni del
 *     raster (`gmb_3d_light_eval`/`_n_shadow`); texture, masked, translucent
 *     e tint si applicano nello shader;
 *   - i segmenti di `SCENE LINE` passano da GL_LINES con lo stesso clip e lo
 *     stesso bias di profondita' del DDA (`d*1.02+0.02`);
 *   - readback RGBA -> target ARGB (0x00RRGGBB), righe rovesciate.
 *
 * Limiti dichiarati (specifica §PH): PICK, STATS pixels, normal map di
 * dettaglio, DEBUG wireframe/normali e AA restano del renderer software o non
 * si applicano in hardware. Il renderer scelto sopravvive a SCENE RESET.
 * Nessuna variabile d'ambiente: la scelta passa da SCENE HARDWARE|SOFTWARE e
 * da `gmb_3d_hw_set_mode`.
 *
 * Ramo senza GPU (HWAVAIL=0) verificabile anche su macchina con GPU: la voce
 * `scene.no_gpu` del registro opzioni (`AI SET OPTION "scene.no_gpu", "1"`, mai
 * una variabile d'ambiente) forza `gmb_3d_hw_available()` a 0 senza toccare la
 * sonda reale in cache; `""`/`0`/`off`/`false`/`no` la riattivano. Gate e
 * MiniTest la usano per provare l'errore catturabile di SCENE HARDWARE, il
 * `RENDERER=0` e il render software.
 */
#include "gmb_3d_internal.h"
/* gmb_opt_get: registro opzioni condiviso, definito nel runtime (`gmb_opts.c`)
 * e risolto a load-time dall'host come gli altri simboli gmb_* della dylib. */
extern int gmb_opt_get(const char* name, char* out, int cap);

#include <stdlib.h>
#include <string.h>
#include <strings.h>

static int s_mode = -1;       /* -1 auto, 0 software, 1 hardware */
static int s_avail = -1;      /* -1 non sonda, 0 assente, 1 presente */
static int s_active = 0;      /* frame hardware aperto */
static int s_locked = 0;      /* contesto CGL lockato in questo frame */

void gmb_3d_hw_set_mode(int mode)
{
    s_mode = (mode == 0) ? 0 : (mode == 1 ? 1 : -1);
}

/* `auto`: hardware solo dove il video e' reale (finestra/present attivo), cosi'
 * i MiniTest headless restano software e i golden/hash non cambiano. */
#if defined(__APPLE__)
#include <dlfcn.h>
#define GL_SILENCE_DEPRECATION
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl3.h>

static void* s_lib = NULL;
static int s_loaded = 0;

#define GMB_GL_FUNCS(X) \
    X(CGLChoosePixelFormat) X(CGLDestroyPixelFormat) \
    X(CGLCreateContext) X(CGLDestroyContext) X(CGLSetCurrentContext) \
    X(CGLLockContext) X(CGLUnlockContext) \
    X(glGetString) X(glViewport) X(glEnable) X(glDisable) \
    X(glDepthFunc) X(glDepthMask) X(glBlendFunc) X(glClear) \
    X(glGenFramebuffers) X(glBindFramebuffer) X(glDeleteFramebuffers) \
    X(glGenRenderbuffers) X(glBindRenderbuffer) X(glRenderbufferStorage) \
    X(glFramebufferRenderbuffer) X(glDeleteRenderbuffers) X(glCheckFramebufferStatus) \
    X(glGenTextures) X(glBindTexture) X(glActiveTexture) X(glTexImage2D) \
    X(glTexParameteri) \
    X(glCreateShader) X(glShaderSource) X(glCompileShader) X(glGetShaderiv) \
    X(glDeleteShader) X(glCreateProgram) X(glAttachShader) X(glLinkProgram) \
    X(glGetProgramiv) X(glDeleteProgram) X(glUseProgram) \
    X(glGetUniformLocation) X(glUniform1i) X(glUniform2f) X(glUniform4f) \
    X(glBindAttribLocation) \
    X(glGenVertexArrays) X(glBindVertexArray) \
    X(glGenBuffers) X(glBindBuffer) X(glBufferData) \
    X(glEnableVertexAttribArray) X(glVertexAttribPointer) \
    X(glDrawArrays) X(glFinish) X(glReadPixels)

#define GMB_PTR(fn) static __typeof__(fn)* p_##fn;
GMB_GL_FUNCS(GMB_PTR)
#undef GMB_PTR

static int hw_load(void)
{
    if (s_loaded) return 1;
    if (s_lib == NULL)
        s_lib = dlopen("/System/Library/Frameworks/OpenGL.framework/OpenGL",
                       RTLD_LAZY | RTLD_LOCAL);
    if (s_lib == NULL) return 0;
#define GMB_LOAD(fn) \
    p_##fn = (__typeof__(fn)*)dlsym(s_lib, #fn); \
    if (p_##fn == NULL) return 0;
    GMB_GL_FUNCS(GMB_LOAD)
#undef GMB_LOAD
    s_loaded = 1;
    return 1;
}

static const CGLPixelFormatAttribute hw_pf_attrs[] = {
    kCGLPFAOpenGLProfile, (CGLPixelFormatAttribute)kCGLOGLPVersion_3_2_Core,
    kCGLPFAColorSize, (CGLPixelFormatAttribute)24,
    kCGLPFAAlphaSize, (CGLPixelFormatAttribute)8,
    kCGLPFADepthSize, (CGLPixelFormatAttribute)24,
    kCGLPFAAllowOfflineRenderers,
    (CGLPixelFormatAttribute)0
};

/* Nuovo contesto CGL offscreen (3.2 core). 1 = creato, 0 = nessuna GPU/formato. */
static int hw_create_ctx(CGLContextObj* out)
{
    CGLPixelFormatObj pf = NULL;
    GLint npix = 0;
    CGLContextObj ctx = NULL;
    if (p_CGLChoosePixelFormat(hw_pf_attrs, &pf, &npix) != kCGLNoError || pf == NULL || npix <= 0)
        return 0;
    if (p_CGLCreateContext(pf, NULL, &ctx) != kCGLNoError || ctx == NULL)
    {
        p_CGLDestroyPixelFormat(pf);
        return 0;
    }
    p_CGLDestroyPixelFormat(pf);
    *out = ctx;
    return 1;
}
#endif /* __APPLE__ */

/* Simulazione ripetibile di GPU/OpenGL assente: voce del registro opzioni,
 * nessuna variabile d'ambiente; NON si mette in cache cosi' `AI SET OPTION`
 * puo' accenderla e spegnerla in mezzo al programma. */
static int hw_sim_absent(void)
{
    char v[64];
    if (gmb_opt_get("scene.no_gpu", v, (int)sizeof v) != 0) return 0;
    if (v[0] == '\0' || strcmp(v, "0") == 0) return 0;
    if (strcasecmp(v, "off") == 0 || strcasecmp(v, "false") == 0
        || strcasecmp(v, "no") == 0) return 0;
    return 1;
}

int gmb_3d_hw_available(void)
{
    if (hw_sim_absent()) return 0;
    if (s_avail >= 0) return s_avail;
    s_avail = 0;
#if defined(__APPLE__)
    if (!hw_load()) return 0;
    CGLContextObj ctx = NULL;
    if (!hw_create_ctx(&ctx)) return 0;
    if (p_CGLSetCurrentContext(ctx) == kCGLNoError)
    {
        const GLubyte* ver = p_glGetString(GL_VERSION);
        if (ver != NULL && ver[0] != '\0') s_avail = 1;
        p_CGLSetCurrentContext(NULL);
    }
    p_CGLDestroyContext(ctx);
#endif
    return s_avail;
}

int gmb_3d_hw_effective(void)
{
    if (s_mode == 0) return 0;
    if (s_mode == 1) return gmb_3d_hw_available();
#if defined(__APPLE__)
    if (!gmb_3d_hw_available()) return 0;
    {
        int (*video_real)(void) =
            (int (*)(void))dlsym(RTLD_DEFAULT, "gmb_gfx_present_video_is_real");
        return (video_real != NULL && video_real() != 0) ? 1 : 0;
    }
#else
    return 0;
#endif
}

int gmb_3d_hw_frame_active(void)
{
    return s_active;
}

#if !defined(__APPLE__)

int gmb_3d_hw_begin(gmb_3d_target_t* t, const float* proj)
{
    (void)t; (void)proj;
    return GMB_3D_E_ARG;
}
int gmb_3d_hw_end(gmb_3d_target_t* t)
{
    (void)t;
    return GMB_3D_E_ARG;
}
void gmb_3d_hw_abort(void) { s_active = 0; s_locked = 0; }
void gmb_3d_hw_tri(const gmb_3d_vclip* a, const gmb_3d_vclip* b, const gmb_3d_vclip* c,
                   const gmb_3d_material_t* mat, const gmb_3d_env_t* env,
                   int has_nm, int has_sh)
{
    (void)a; (void)b; (void)c; (void)mat; (void)env; (void)has_nm; (void)has_sh;
}
void gmb_3d_hw_line(const float a[4], const float b[4],
                    unsigned char r, unsigned char g, unsigned char bcol,
                    unsigned char light)
{
    (void)a; (void)b; (void)r; (void)g; (void)bcol; (void)light;
}

#else  /* __APPLE__ */

/* ── risorse GL persistenti (contesto, FBO, shader, VAO/VBO) ─────────────── */
#define HW_MAX_VERTS 16384
#define HW_FLOATS_PER_VERT 9          /* pos4 + uv2 + col3 */

typedef struct HwStateKey {
    const unsigned char* rgba;
    int tw, th;
    int bilinear, masked, translucent;
    int use_tex;
} HwStateKey;

static CGLContextObj s_ctx = NULL;
static GLuint s_fbo = 0, s_rbo_color = 0, s_rbo_depth = 0;
static int s_fw = 0, s_fh = 0;
static GLuint s_prog_geo = 0, s_prog_bg = 0, s_prog_line = 0;
static GLuint s_vao_geo = 0, s_vbo_geo = 0;
static GLuint s_vao_bg = 0, s_vbo_bg = 0;
static GLuint s_vao_line = 0, s_vbo_line = 0;
static GLuint s_tex_bg = 0, s_tex_cur = 0;
static GLint u_geo_map = -1, u_geo_tex = -1, u_geo_texsize = -1;
static GLint u_geo_use = -1, u_geo_bilin = -1, u_geo_masked = -1, u_geo_trans = -1;
static GLint u_bg_tex = -1, u_line_map = -1, u_line_depth = -1;
static float s_map[4] = { 1.0f, 0.0f, 1.0f, 0.0f };
static float s_depth_coef[2] = { 0.0f, 0.0f };

static float s_vbuf[HW_MAX_VERTS * HW_FLOATS_PER_VERT];
static int s_vn = 0;
static int s_state_valid = 0;
static HwStateKey s_key;
static unsigned char* s_bg = NULL;
static size_t s_bg_cap = 0;
static unsigned char* s_read = NULL;
static size_t s_read_cap = 0;
static int s_w = 0, s_h = 0;

static const char* const k_vs_geo =
    "#version 150 core\n"
    "in vec4 a_pos;\n"
    "in vec2 a_uv;\n"
    "in vec3 a_col;\n"
    "uniform vec4 u_map;\n"
    "out vec2 v_uv;\n"
    "out vec3 v_col;\n"
    "void main() {\n"
    "  gl_Position = vec4(a_pos.x * u_map.x + a_pos.w * u_map.y,\n"
    "                     a_pos.y * u_map.z + a_pos.w * u_map.w,\n"
    "                     a_pos.z, a_pos.w);\n"
    "  v_uv = a_uv; v_col = a_col;\n"
    "}\n";

static const char* const k_fs_geo =
    "#version 150 core\n"
    "in vec2 v_uv;\n"
    "in vec3 v_col;\n"
    "out vec4 o_col;\n"
    "uniform sampler2D u_tex;\n"
    "uniform vec2 u_texsize;\n"
    "uniform int u_use_tex;\n"
    "uniform int u_bilinear;\n"
    "uniform int u_masked;\n"
    "uniform int u_translucent;\n"
    "void main() {\n"
    "  vec3 c = v_col;\n"
    "  float a = 1.0;\n"
    "  if (u_use_tex != 0) {\n"
    "    vec2 uv = v_uv;\n"
    "    if (u_bilinear == 0) {\n"
    "      vec2 f = fract(uv);\n"
    "      vec2 idx = floor(f * u_texsize);\n"
    "      idx = min(idx, u_texsize - vec2(1.0));\n"
    "      uv = (idx + vec2(0.5)) / u_texsize;\n"
    "    } else {\n"
    "      uv = uv + vec2(0.5) / u_texsize;\n"
    "    }\n"
    "    vec4 t = texture(u_tex, uv);\n"
    "    if (u_masked != 0 && t.a <= 0.0) discard;\n"
    "    c *= t.rgb; a = t.a;\n"
    "  }\n"
    "  if (u_translucent != 0) {\n"
    "    float f = 0.5;\n"
    "    if (u_use_tex != 0) f = (a >= 1.0) ? 0.5 : a;\n"
    "    if (f <= 0.0) discard;\n"
    "    o_col = vec4(c, f);\n"
    "  } else {\n"
    "    o_col = vec4(c, 1.0);\n"
    "  }\n"
    "}\n";

static const char* const k_vs_bg =
    "#version 150 core\n"
    "in vec2 a_pos;\n"
    "in vec2 a_uv;\n"
    "out vec2 v_uv;\n"
    "void main() { gl_Position = vec4(a_pos, 0.0, 1.0); v_uv = a_uv; }\n";

static const char* const k_fs_bg =
    "#version 150 core\n"
    "in vec2 v_uv;\n"
    "out vec4 o_col;\n"
    "uniform sampler2D u_bg;\n"
    "void main() { o_col = texture(u_bg, v_uv); }\n";

static const char* const k_vs_line =
    "#version 150 core\n"
    "in vec4 a_pos;\n"
    "in vec3 a_col;\n"
    "uniform vec4 u_map;\n"
    "out vec3 v_col;\n"
    "out float v_dist;\n"
    "void main() {\n"
    "  gl_Position = vec4(a_pos.x * u_map.x + a_pos.w * u_map.y,\n"
    "                     a_pos.y * u_map.z + a_pos.w * u_map.w,\n"
    "                     a_pos.z, a_pos.w);\n"
    "  v_col = a_col; v_dist = a_pos.w;\n"
    "}\n";

static const char* const k_fs_line =
    "#version 150 core\n"
    "in vec3 v_col;\n"
    "in float v_dist;\n"
    "out vec4 o_col;\n"
    "uniform vec2 u_depth;\n"
    "void main() {\n"
    "  float d = v_dist * 0.98 - 0.02;\n"
    "  if (d < 0.001) d = 0.001;\n"
    "  float z = -u_depth.x + u_depth.y / d;\n"
    "  gl_FragDepth = z * 0.5 + 0.5;\n"
    "  o_col = vec4(v_col, 1.0);\n"
    "}\n";

static GLuint hw_shader(GLenum type, const char* src)
{
    GLuint sh = p_glCreateShader(type);
    if (sh == 0) return 0;
    const char* p = src;
    GLint len = (GLint)strlen(src);
    p_glShaderSource(sh, 1, &p, &len);
    p_glCompileShader(sh);
    GLint ok = 0;
    p_glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (ok == 0) { p_glDeleteShader(sh); return 0; }
    return sh;
}

static GLuint hw_program(const char* vs, const char* fs, int line_layout)
{
    GLuint v = hw_shader(GL_VERTEX_SHADER, vs);
    GLuint f = hw_shader(GL_FRAGMENT_SHADER, fs);
    if (v == 0 || f == 0) { if (v) p_glDeleteShader(v); if (f) p_glDeleteShader(f); return 0; }
    GLuint pr = p_glCreateProgram();
    if (pr == 0) { p_glDeleteShader(v); p_glDeleteShader(f); return 0; }
    p_glAttachShader(pr, v);
    p_glAttachShader(pr, f);
    p_glBindAttribLocation(pr, 0, "a_pos");
    p_glBindAttribLocation(pr, 1, line_layout ? "a_col" : "a_uv");
    p_glLinkProgram(pr);
    GLint ok = 0;
    p_glGetProgramiv(pr, GL_LINK_STATUS, &ok);
    p_glDeleteShader(v);
    p_glDeleteShader(f);
    if (ok == 0) { p_glDeleteProgram(pr); return 0; }
    return pr;
}

static int hw_init_ctx(void)
{
    if (s_ctx != NULL) return 1;
    if (!hw_load()) return 0;
    CGLContextObj ctx = NULL;
    if (!hw_create_ctx(&ctx)) return 0;
    if (p_CGLSetCurrentContext(ctx) != kCGLNoError)
    {
        p_CGLDestroyContext(ctx);
        return 0;
    }
    s_ctx = ctx;
    s_prog_geo = hw_program(k_vs_geo, k_fs_geo, 0);
    s_prog_bg = hw_program(k_vs_bg, k_fs_bg, 0);
    s_prog_line = hw_program(k_vs_line, k_fs_line, 1);
    if (s_prog_geo == 0 || s_prog_bg == 0 || s_prog_line == 0)
    {
        p_CGLSetCurrentContext(NULL);
        p_CGLDestroyContext(s_ctx);
        s_ctx = NULL;
        return 0;
    }
    u_geo_map = p_glGetUniformLocation(s_prog_geo, "u_map");
    u_geo_tex = p_glGetUniformLocation(s_prog_geo, "u_tex");
    u_geo_texsize = p_glGetUniformLocation(s_prog_geo, "u_texsize");
    u_geo_use = p_glGetUniformLocation(s_prog_geo, "u_use_tex");
    u_geo_bilin = p_glGetUniformLocation(s_prog_geo, "u_bilinear");
    u_geo_masked = p_glGetUniformLocation(s_prog_geo, "u_masked");
    u_geo_trans = p_glGetUniformLocation(s_prog_geo, "u_translucent");
    u_bg_tex = p_glGetUniformLocation(s_prog_bg, "u_bg");
    u_line_map = p_glGetUniformLocation(s_prog_line, "u_map");
    u_line_depth = p_glGetUniformLocation(s_prog_line, "u_depth");

    p_glGenVertexArrays(1, &s_vao_geo);
    p_glGenBuffers(1, &s_vbo_geo);
    p_glBindVertexArray(s_vao_geo);
    p_glBindBuffer(GL_ARRAY_BUFFER, s_vbo_geo);
    p_glEnableVertexAttribArray(0);
    p_glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, HW_FLOATS_PER_VERT * sizeof(float), (void*)0);
    p_glEnableVertexAttribArray(1);
    p_glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, HW_FLOATS_PER_VERT * sizeof(float), (void*)(4 * sizeof(float)));
    p_glEnableVertexAttribArray(2);
    p_glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, HW_FLOATS_PER_VERT * sizeof(float), (void*)(6 * sizeof(float)));

    p_glGenVertexArrays(1, &s_vao_bg);
    p_glGenBuffers(1, &s_vbo_bg);
    p_glBindVertexArray(s_vao_bg);
    p_glBindBuffer(GL_ARRAY_BUFFER, s_vbo_bg);
    p_glEnableVertexAttribArray(0);
    p_glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
    p_glEnableVertexAttribArray(1);
    p_glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));

    p_glGenVertexArrays(1, &s_vao_line);
    p_glGenBuffers(1, &s_vbo_line);
    p_glBindVertexArray(s_vao_line);
    p_glBindBuffer(GL_ARRAY_BUFFER, s_vbo_line);
    p_glEnableVertexAttribArray(0);
    p_glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 7 * sizeof(float), (void*)0);
    p_glEnableVertexAttribArray(1);
    p_glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 7 * sizeof(float), (void*)(4 * sizeof(float)));

    p_glBindVertexArray(0);
    p_glGenTextures(1, &s_tex_bg);
    p_glGenTextures(1, &s_tex_cur);
    p_glBindTexture(GL_TEXTURE_2D, s_tex_cur);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    p_glActiveTexture(GL_TEXTURE0);
    return 1;
}

static int hw_init_size(int w, int h)
{
    if (s_fbo != 0 && s_fw == w && s_fh == h) return 1;
    if (s_fbo != 0)
    {
        p_glDeleteFramebuffers(1, &s_fbo);
        p_glDeleteRenderbuffers(1, &s_rbo_color);
        p_glDeleteRenderbuffers(1, &s_rbo_depth);
        s_fbo = s_rbo_color = s_rbo_depth = 0;
    }
    p_glGenFramebuffers(1, &s_fbo);
    p_glBindFramebuffer(GL_FRAMEBUFFER, s_fbo);
    p_glGenRenderbuffers(1, &s_rbo_color);
    p_glBindRenderbuffer(GL_RENDERBUFFER, s_rbo_color);
    p_glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, (GLsizei)w, (GLsizei)h);
    p_glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, s_rbo_color);
    p_glGenRenderbuffers(1, &s_rbo_depth);
    p_glBindRenderbuffer(GL_RENDERBUFFER, s_rbo_depth);
    p_glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, (GLsizei)w, (GLsizei)h);
    p_glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, s_rbo_depth);
    if (p_glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
    {
        p_glBindFramebuffer(GL_FRAMEBUFFER, 0);
        return 0;
    }
    s_fw = w;
    s_fh = h;
    return 1;
}

static void hw_flush_tris(void)
{
    if (s_vn <= 0) return;
    p_glUseProgram(s_prog_geo);
    p_glUniform4f(u_geo_map, s_map[0], s_map[1], s_map[2], s_map[3]);
    p_glUniform1i(u_geo_tex, 0);
    p_glActiveTexture(GL_TEXTURE0);
    if (s_key.use_tex)
    {
        p_glBindTexture(GL_TEXTURE_2D, s_tex_cur);
        p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
                          s_key.bilinear ? GL_LINEAR : GL_NEAREST);
        p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER,
                          s_key.bilinear ? GL_LINEAR : GL_NEAREST);
        p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, s_key.tw, s_key.th, 0,
                       GL_RGBA, GL_UNSIGNED_BYTE, s_key.rgba);
        p_glUniform2f(u_geo_texsize, (float)s_key.tw, (float)s_key.th);
        p_glUniform1i(u_geo_use, 1);
    }
    else
    {
        p_glUniform1i(u_geo_use, 0);
    }
    p_glUniform1i(u_geo_bilin, s_key.bilinear);
    p_glUniform1i(u_geo_masked, s_key.masked);
    p_glUniform1i(u_geo_trans, s_key.translucent);
    if (s_key.translucent)
    {
        p_glEnable(GL_BLEND);
        p_glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }
    else
    {
        p_glDisable(GL_BLEND);
    }
    p_glDepthMask(GL_TRUE);
    p_glBindVertexArray(s_vao_geo);
    p_glBindBuffer(GL_ARRAY_BUFFER, s_vbo_geo);
    p_glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)((size_t)s_vn * HW_FLOATS_PER_VERT * sizeof(float)),
                   s_vbuf, GL_STREAM_DRAW);
    p_glDrawArrays(GL_TRIANGLES, 0, s_vn);
    s_vn = 0;
    s_state_valid = 0;
}

static int hw_fail(const char* msg, int rc)
{
    gmb_3d_set_error(msg);
    return rc;
}

static void hw_release_current(void)
{
    if (s_ctx != NULL && s_locked)
    {
        p_CGLSetCurrentContext(NULL);
        p_CGLUnlockContext(s_ctx);
    }
    s_locked = 0;
}

int gmb_3d_hw_begin(gmb_3d_target_t* t, const float* proj)
{
    if (t == NULL || t->argb == NULL || t->w <= 0 || t->h <= 0 || proj == NULL)
        return hw_fail("SCENE RENDER: renderer hardware non disponibile", GMB_3D_E_ARG);
    if (s_ctx == NULL && !hw_init_ctx())
        return hw_fail("SCENE RENDER: renderer hardware non disponibile", GMB_3D_E_ARG);
    if (p_CGLSetCurrentContext(s_ctx) != kCGLNoError)
        return hw_fail("SCENE RENDER: renderer hardware non disponibile", GMB_3D_E_ARG);
    p_CGLLockContext(s_ctx);
    s_locked = 1;
    const int W = t->w, H = t->h;
    if (!hw_init_size(W, H))
    {
        hw_release_current();
        return hw_fail("SCENE RENDER: framebuffer hardware non creabile", GMB_3D_E_ARG);
    }
    size_t need = (size_t)W * (size_t)H * 4u;
    if (s_bg_cap < need)
    {
        unsigned char* p = (unsigned char*)realloc(s_bg, need);
        if (p == NULL)
        {
            hw_release_current();
            return hw_fail("SCENE RENDER: memoria per il fondo hardware", GMB_3D_E_NOMEM);
        }
        s_bg = p; s_bg_cap = need;
    }
    if (s_read_cap < need)
    {
        unsigned char* p = (unsigned char*)realloc(s_read, need);
        if (p == NULL)
        {
            hw_release_current();
            return hw_fail("SCENE RENDER: memoria per il readback hardware", GMB_3D_E_NOMEM);
        }
        s_read = p; s_read_cap = need;
    }
    for (size_t i = 0; i < (size_t)W * (size_t)H; i++)
    {
        uint32_t v = t->argb[i];
        s_bg[i * 4 + 0] = (unsigned char)((v >> 16) & 0xFFu);
        s_bg[i * 4 + 1] = (unsigned char)((v >> 8) & 0xFFu);
        s_bg[i * 4 + 2] = (unsigned char)(v & 0xFFu);
        s_bg[i * 4 + 3] = 255u;
    }
    s_w = W; s_h = H;
    s_map[0] = (float)(W - 1) / (float)W;
    s_map[1] = -1.0f / (float)W;
    s_map[2] = (float)(H - 1) / (float)H;
    s_map[3] = 1.0f / (float)H;
    s_depth_coef[0] = proj[10];
    s_depth_coef[1] = proj[14];
    s_vn = 0;
    s_state_valid = 0;

    p_glBindFramebuffer(GL_FRAMEBUFFER, s_fbo);
    p_glViewport(0, 0, W, H);
    p_glDisable(GL_BLEND);
    p_glDisable(GL_CULL_FACE);
    p_glDisable(GL_DITHER);
    p_glDisable(GL_SCISSOR_TEST);
    p_glEnable(GL_DEPTH_TEST);
    p_glDepthFunc(GL_LESS);
    p_glDepthMask(GL_TRUE);
    p_glClear(GL_DEPTH_BUFFER_BIT);

    /* Fondo (tinta + cielo gia' calcolati in software) come quad fullscreen. */
    static const float bgv[6 * 4] = {
        -1.0f,  1.0f, 0.0f, 0.0f,
         1.0f,  1.0f, 1.0f, 0.0f,
        -1.0f, -1.0f, 0.0f, 1.0f,
         1.0f,  1.0f, 1.0f, 0.0f,
         1.0f, -1.0f, 1.0f, 1.0f,
        -1.0f, -1.0f, 0.0f, 1.0f,
    };
    p_glUseProgram(s_prog_bg);
    p_glUniform1i(u_bg_tex, 0);
    p_glActiveTexture(GL_TEXTURE0);
    p_glBindTexture(GL_TEXTURE_2D, s_tex_bg);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, W, H, 0, GL_RGBA,
                   GL_UNSIGNED_BYTE, s_bg);
    p_glDisable(GL_DEPTH_TEST);
    p_glBindVertexArray(s_vao_bg);
    p_glBindBuffer(GL_ARRAY_BUFFER, s_vbo_bg);
    p_glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)sizeof(bgv), bgv, GL_STREAM_DRAW);
    p_glDrawArrays(GL_TRIANGLES, 0, 6);
    p_glEnable(GL_DEPTH_TEST);
    p_glBindVertexArray(0);
    s_active = 1;
    return GMB_3D_OK;
}

int gmb_3d_hw_end(gmb_3d_target_t* t)
{
    if (!s_active)
    {
        hw_release_current();
        return GMB_3D_OK;
    }
    if (t == NULL || t->argb == NULL || t->w != s_w || t->h != s_h)
    {
        gmb_3d_hw_abort();
        return GMB_3D_E_ARG;
    }
    hw_flush_tris();
    p_glFinish();
    p_glReadPixels(0, 0, s_w, s_h, GL_RGBA, GL_UNSIGNED_BYTE, s_read);
    p_glBindVertexArray(0);
    p_glUseProgram(0);
    p_glBindFramebuffer(GL_FRAMEBUFFER, 0);
    p_glActiveTexture(GL_TEXTURE0);
    for (int y = 0; y < s_h; y++)
    {
        const unsigned char* row = s_read + (size_t)(s_h - 1 - y) * (size_t)s_w * 4u;
        uint32_t* dst = t->argb + (size_t)y * (size_t)s_w;
        for (int x = 0; x < s_w; x++)
            dst[x] = ((uint32_t)row[x * 4 + 0] << 16)
                   | ((uint32_t)row[x * 4 + 1] << 8)
                   | (uint32_t)row[x * 4 + 2];
    }
    s_active = 0;
    hw_release_current();
    return GMB_3D_OK;
}

void gmb_3d_hw_abort(void)
{
    s_vn = 0;
    s_state_valid = 0;
    s_active = 0;
    hw_release_current();
}

void gmb_3d_hw_tri(const gmb_3d_vclip* a, const gmb_3d_vclip* b, const gmb_3d_vclip* c,
                   const gmb_3d_material_t* mat, const gmb_3d_env_t* env,
                   int has_nm, int has_sh)
{
    if (!s_active || mat == NULL || a == NULL || b == NULL || c == NULL) return;

    HwStateKey k;
    memset(&k, 0, sizeof(k));
    k.rgba = mat->rgba;
    k.tw = mat->tw;
    k.th = mat->th;
    k.bilinear = mat->bilinear ? 1 : 0;
    k.masked = mat->masked ? 1 : 0;
    k.translucent = mat->translucent ? 1 : 0;
    k.use_tex = (mat->rgba != NULL) ? 1 : 0;

    if (s_vn + 3 > HW_MAX_VERTS) hw_flush_tris();
    if (!s_state_valid || memcmp(&k, &s_key, sizeof(k)) != 0)
    {
        hw_flush_tris();
        s_key = k;
        s_state_valid = 1;
    }

    const gmb_3d_vclip* v[3] = { a, b, c };
    for (int j = 0; j < 3; j++)
    {
        const gmb_3d_vclip* p = v[j];
        int cr, cg, cb;
        if (mat->light_rgb || (env != NULL && env->fog_colored && env->fog > 0.0f))   /* M-LIGHT-COLOR/M-FOG-COLOR: luce e fog a tre canali con lo stesso nucleo RGB del raster, ma valutate PER VERTICE e interpolate sulla faccia (M-HW-PARITY) */
        {
            unsigned char base[3] = { mat->light_r, mat->light_g, mat->light_b };
            if (!mat->light_rgb)
                base[0] = base[1] = base[2] = mat->light;
            unsigned char lo[3] = { base[0], base[1], base[2] };
            if (env != NULL)
            {
                float pos[3] = { p->wx, p->wy, p->wz };
                if (has_nm)
                {
                    float n[3] = { p->nx, p->ny, p->nz };
                    gmb_3d_light_eval_rgb(env, pos[0], pos[1], pos[2], n, base, p->w,
                                          has_sh ? p->sh : 1.0f, lo);
                }
                else
                    gmb_3d_light_eval_rgb(env, pos[0], pos[1], pos[2], NULL, base, p->w,
                                          has_sh ? p->sh : 1.0f, lo);
            }
            cr = ((int)mat->tint_r * (int)lo[0]) / 255;
            cg = ((int)mat->tint_g * (int)lo[1]) / 255;
            cb = ((int)mat->tint_b * (int)lo[2]) / 255;
        }
        else
        {
            int lv = (int)mat->light;
            if (env != NULL)
            {
                float pos[3] = { p->wx, p->wy, p->wz };
                if (has_nm)
                {
                    float n[3] = { p->nx, p->ny, p->nz };
                    lv = (int)(has_sh ? gmb_3d_light_eval_n_shadow(env, pos[0], pos[1], pos[2],
                                                                   n, mat->light, p->w, p->sh)
                                       : gmb_3d_light_eval_n(env, pos[0], pos[1], pos[2],
                                                             n, mat->light, p->w));
                }
                else
                {
                    lv = (int)gmb_3d_light_eval(env, pos[0], pos[1], pos[2], mat->light, p->w);
                }
            }
            cr = ((int)mat->tint_r * lv) / 255;
            cg = ((int)mat->tint_g * lv) / 255;
            cb = ((int)mat->tint_b * lv) / 255;
        }
        float* o = &s_vbuf[(size_t)s_vn * HW_FLOATS_PER_VERT];
        o[0] = p->x; o[1] = p->y; o[2] = p->z; o[3] = p->w;
        o[4] = p->u; o[5] = p->v;
        o[6] = (float)cr / 255.0f;
        o[7] = (float)cg / 255.0f;
        o[8] = (float)cb / 255.0f;
        s_vn++;
    }
}

void gmb_3d_hw_line(const float a[4], const float b[4],
                    unsigned char r, unsigned char g, unsigned char bcol,
                    unsigned char light)
{
    if (!s_active || a == NULL || b == NULL || light == 0) return;
    hw_flush_tris();
    float v[2 * 7];
    const float* src[2] = { a, b };
    for (int j = 0; j < 2; j++)
    {
        float* o = &v[j * 7];
        memcpy(o, src[j], 4 * sizeof(float));
        o[4] = (float)(((int)r * light) / 255) / 255.0f;
        o[5] = (float)(((int)g * light) / 255) / 255.0f;
        o[6] = (float)(((int)bcol * light) / 255) / 255.0f;
    }
    p_glUseProgram(s_prog_line);
    p_glUniform4f(u_line_map, s_map[0], s_map[1], s_map[2], s_map[3]);
    p_glUniform2f(u_line_depth, s_depth_coef[0], s_depth_coef[1]);
    p_glDisable(GL_BLEND);
    p_glDepthMask(GL_TRUE);
    p_glBindVertexArray(s_vao_line);
    p_glBindBuffer(GL_ARRAY_BUFFER, s_vbo_line);
    p_glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)sizeof(v), v, GL_STREAM_DRAW);
    p_glDrawArrays(GL_LINES, 0, 2);
    p_glBindVertexArray(0);
}

#endif /* __APPLE__ */
