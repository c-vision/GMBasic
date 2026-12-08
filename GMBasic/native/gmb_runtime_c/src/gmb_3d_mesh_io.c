/* gmb_3d_mesh_io.c — `SCENE LOAD`: geometria mesh da file (P8, piano §4.3 "IO modelli").
 *
 * Un solo caricatore per le gambe (C99Native, VM/C, IL, PCode): i quattro backend
 * chiamano `gmb_scene_load`/`gmb_scene_load_obj` come per ogni altro verbo SCENE (§0bis).
 *
 * Formati, scelti dal CONTENUTO (non dall'estensione: un `.obj` rinominato resta un OBJ):
 *   - OBJ di testo: `v`, `vt`, `f` (3+ angoli, fan), indici negativi, forme `v`, `v/vt`,
 *     `v//vn`, `v/vt/vn`. `vn` e i materiali si IGNORANO (la superficie SCENE non dichiara
 *     normali dal file: la luce per faccia resta quella del kernel). Un vertice per angolo
 *     di faccia, come il convertitore `tools/basic/obj2gmbscene.bas` (un cubo OBJ dà 20
 *     vertici, non 8: un angolo `v/vt` è un vertice).
 *   - documento `gmb-3d` v1 `kind:"mesh"` (lo stesso che scrive `obj2gmbscene.bas`):
 *     `vertices` = 5 numeri per vertice (x,y,z,u,v), `tris` = 3 indici per triangolo,
 *     `counts` facoltativo ma se c'è deve coincidere con gli array.
 *   - GLB (glTF 2.0 binario) e .gltf (JSON): buffer dal chunk BIN, da `data:` base64 o
 *     da file affiancati (come cgltf); nodi con matrice/TRS in catena; accessor
 *     `POSITION`, `NORMAL`, `TEXCOORD_0` e `indices` (8/16/32 bit), con `normalized`
 *     per i modelli quantizzati; primitive in `mode` 4/5/6 (liste, strip, fan).
 *     Materiali: `baseColorFactor` (tinta) e `baseColorTexture` PNG. OGNI immagine
 *     distinta del modello prende uno slot del banco (8 nella scena) e ogni
 *     triangolo porta lo slot del suo materiale (`tri_tex`): un modello con più
 *     materiali testurizzati resta UN oggetto, quindi una sola `OBJPOS` vale per
 *     tutto e il disegno riaggancia la texture a ogni run (prima si prendeva solo
 *     la prima `baseColorTexture` e gli altri materiali uscivano sbagliati). Una
 *     sola immagine = texture dell'oggetto, percorso di prima con gli stessi byte;
 *     i materiali senza texture usano la palette 16x1, che nei modelli misti
 *     convive con le immagini. Slot liberi insufficienti = errore esplicito PRIMA
 *     di accodare. Skin, animazioni, morph target e JPEG non sono interpretati: il
 *     modello si carica nella bind pose.
 *
 * Semantica del comando: `SCENE LOAD "file" [, o]` AGGIUNGE la geometria all'oggetto `o`
 * (1..nobj, ordine di dichiarazione) o all'oggetto corrente (quello di `SCENE OBJECT`).
 * ATOMICO come `WORLD LOAD`: si parsa e si valida tutto in memoria, poi si accoda; se
 * l'accodamento fallisce (limite di scena, memoria) si torna ai contatori e all'AABB di
 * prima, quindi un file rotto non lascia mezza mesh. R11: il file si legge su un thread
 * esterno quando c'è un task che può parcare, sincrono nei tool (T3).
 *
 * Errori: E_IO file illeggibile, E_SCHEMA documento non valido (con l'elemento nominato),
 * E_ARG nessun oggetto corrente / oggetto o formato non gestito / limite di geometria.
 */
#include "gmb_3d_internal.h"
#include "gmb_graphics_internal.h"   /* read_whole_file: l'unica lettura su disco del runtime */
#include "gmb_c99gpm.h"              /* GMB_THREAD_*, gmb_cur, gmb_yield_ticks (R11) */

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MESH_MAX_VERTS  (1 << 20)   /* 1.048.576 vertici da un file */
#define MESH_MAX_TRIS   (1 << 19)   /*   524.288 triangoli */
#define MESH_MAX_CORNERS 64         /* angoli di una faccia OBJ (fan) */
#define GLB_MAX_DEPTH   32          /* profondità dell'albero dei nodi */

/* P8/GLTF-MULTI: immagini distinte di un modello = slot del banco texture. Il
 * limite non è arbitrario: gli slot sono 8 in tutta la scena (SCENE TEXTURE,
 * altri modelli, palette), quindi un modello con più immagini di così non ci
 * starebbe comunque.
 */
#define MESH_MAX_TEX  8
typedef struct {
    unsigned char* px;   /* RGBA8, riga 0 in alto (NULL se lo slot è già nel banco) */
    int w, h;
    int image;           /* indice in `images` del documento: la chiave di deduplica */
    int slot;            /* P8/TEX-SHARE: slot del banco che contiene già l'immagine, o 0 */
    char key[1024];      /* chiave di condivisione: percorso canonico, o "px:<hash>" */
} mesh_tex;

/* --- errori --------------------------------------------------------------- */

static int mfail(int rc, const char* fmt, ...)
{
    char msg[224];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);
    gmb_3d_set_error(msg);
    return rc;
}

/* --- mesh in memoria (la forma neutra in cui i tre parser convergono) ------ */

typedef struct {
    float* pos;     /* 3 per vertice */
    float* uv;      /* 2 per vertice */
    float* nrm;     /* 3 per vertice (glTF NORMAL), facoltative: has_nrm */
    unsigned* idx;  /* 3 per triangolo */
    int nv, nt, cap_v, cap_t;
    int has_nrm;    /* 1 = il file dichiara le normali (decise dal primo vertice) */
    /* P8/GLTF: materiale del modello. `tex` è RGBA8 (riga 0 in alto) e diventa la
     * texture PER OGGETTO (la palette dei materiali senza texture, o l'unica
     * immagine del modello); senza texture la tinta copre il modello. */
    unsigned char* tex;
    int tex_w, tex_h;
    int tex_slot;        /* P8/TEX-SHARE: la texture dell'oggetto è già nel banco (slot) */
    char tex_key[1024];  /* e la sua chiave, per registrarla quando si installa */
    double tint[3];
    int has_tint;
    int nmat;       /* materiali dichiarati dal documento (0 = nessuno) */
    int palette;    /* 1 = le UV dei materiali SENZA texture puntano alla palette 16x1 */
    /* P8/GLTF-MULTI: più materiali testurizzati in UN oggetto. Ogni immagine del
     * documento prende un elemento di `texs` (deduplicata per `source`), e ogni
     * materiale ricorda la sua in `mat_tex` (1..ntex, 0 = nessuna): i triangoli
     * ne portano lo slot in `tri_tex`, che il disegno usa per raggruppare i run.
     * Con una sola immagine il percorso resta quello di prima (texture
     * dell'oggetto): nessun triangolo taggato, stessi byte a schermo. */
    mesh_tex texs[MESH_MAX_TEX];
    int ntex;
    unsigned char* mat_tex;   /* un byte per materiale: 1..ntex, 0 = nessuna texture */
    unsigned char* tri_tex;   /* un byte per triangolo: slot provvisorio 1..ntex, 0 = oggetto */
    int cur_tex;              /* slot scritto da mesh_add_tri (materiale della primitive) */
} mesh_data;

static void mesh_free(mesh_data* m)
{
    free(m->pos); free(m->uv); free(m->nrm); free(m->idx); free(m->tex);
    free(m->mat_tex); free(m->tri_tex);
    for (int i = 0; i < m->ntex; i++) free(m->texs[i].px);
    memset(m, 0, sizeof(*m));
}

static int mesh_reserve_v(mesh_data* m, int need)
{
    if (need <= m->cap_v) return 0;
    if (need > MESH_MAX_VERTS)
        return mfail(GMB_3D_E_ARG, "SCENE LOAD: modello oltre %d vertici", MESH_MAX_VERTS);
    int cap = m->cap_v ? m->cap_v : 256;
    while (cap < need) cap *= 2;
    float* p = (float*)realloc(m->pos, (size_t)cap * 3u * sizeof(float));
    if (!p) return mfail(GMB_3D_E_NOMEM, "SCENE LOAD: memoria esaurita");
    m->pos = p;
    float* q = (float*)realloc(m->uv, (size_t)cap * 2u * sizeof(float));
    if (!q) return mfail(GMB_3D_E_NOMEM, "SCENE LOAD: memoria esaurita");
    m->uv = q;
    float* r = (float*)realloc(m->nrm, (size_t)cap * 3u * sizeof(float));
    if (!r) return mfail(GMB_3D_E_NOMEM, "SCENE LOAD: memoria esaurita");
    m->nrm = r;
    m->cap_v = cap;
    return 0;
}

static int mesh_reserve_t(mesh_data* m, int need)
{
    if (need <= m->cap_t) return 0;
    if (need > MESH_MAX_TRIS)
        return mfail(GMB_3D_E_ARG, "SCENE LOAD: modello oltre %d triangoli", MESH_MAX_TRIS);
    int cap = m->cap_t ? m->cap_t : 256;
    while (cap < need) cap *= 2;
    unsigned* p = (unsigned*)realloc(m->idx, (size_t)cap * 3u * sizeof(unsigned));
    if (!p) return mfail(GMB_3D_E_NOMEM, "SCENE LOAD: memoria esaurita");
    m->idx = p;
    /* P8/GLTF-MULTI: lo slot della texture cresce insieme agli indici. */
    unsigned char* t = (unsigned char*)realloc(m->tri_tex, (size_t)cap);
    if (!t) return mfail(GMB_3D_E_NOMEM, "SCENE LOAD: memoria esaurita");
    m->tri_tex = t;
    m->cap_t = cap;
    return 0;
}

/* `n` NULL = vertice senza normale (OBJ/gmbscene). Il primo vertice decide
 * `has_nrm`: un file che dichiara le normali le ha su tutti i suoi vertici. */
static int mesh_add_vert(mesh_data* m, double x, double y, double z, double u, double v,
                         const float* n)
{
    if (!isfinite(x) || !isfinite(y) || !isfinite(z) || !isfinite(u) || !isfinite(v))
        return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: vertice con coordinate non finite");
    if (n != NULL && (!isfinite(n[0]) || !isfinite(n[1]) || !isfinite(n[2])))
        return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: normale non finita");
    if (mesh_reserve_v(m, m->nv + 1) != 0) return GMB_3D_E_NOMEM;
    if (m->nv == 0) m->has_nrm = (n != NULL);
    m->pos[m->nv * 3 + 0] = (float)x;
    m->pos[m->nv * 3 + 1] = (float)y;
    m->pos[m->nv * 3 + 2] = (float)z;
    m->uv[m->nv * 2 + 0] = (float)u;
    m->uv[m->nv * 2 + 1] = (float)v;
    if (m->has_nrm && n != NULL)
    {
        m->nrm[m->nv * 3 + 0] = n[0];
        m->nrm[m->nv * 3 + 1] = n[1];
        m->nrm[m->nv * 3 + 2] = n[2];
    }
    else
    {
        m->nrm[m->nv * 3 + 0] = 0.0f;
        m->nrm[m->nv * 3 + 1] = 0.0f;
        m->nrm[m->nv * 3 + 2] = 0.0f;
    }
    m->nv++;
    return 0;
}

static int mesh_add_tri(mesh_data* m, unsigned a, unsigned b, unsigned c)
{
    if ((int)a >= m->nv || (int)b >= m->nv || (int)c >= m->nv)
        return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: indice di triangolo fuori range");
    if (mesh_reserve_t(m, m->nt + 1) != 0) return GMB_3D_E_NOMEM;
    m->idx[m->nt * 3 + 0] = a;
    m->idx[m->nt * 3 + 1] = b;
    m->idx[m->nt * 3 + 2] = c;
    m->tri_tex[m->nt] = (unsigned char)m->cur_tex;
    m->nt++;
    return 0;
}

/* --- lettura del file -----------------------------------------------------
 * R11 e §0bis: NON c'è un lettore qui. Si usa `gmb_3d_read_file_bytes` di `gmb_3d_io.c`,
 * quello di `WORLD LOAD`, che dichiara l'extjob al GPM e parcheggia il task (`yield`, mai
 * spin). Una seconda copia del protocollo di park era anche un difetto reale: senza
 * `gmb_c99gpm_extjob_begin/end` la lettura dentro un task restava appesa e il file
 * risultava illeggibile (`P8-MESH` 47/48, misurato). */

static unsigned char* mesh_read(const char* path, size_t* len)
{
    size_t n = 0;
    char* buf = gmb_3d_read_file_bytes(path, &n);
    *len = n;
    return (unsigned char*)buf;
}

/* --- OBJ ----------------------------------------------------------------- */

/* Un indice OBJ: 1-based, negativo = relativo alla coda. 0 = assente.
 * `count` è il numero di elementi GIÀ dichiarati di quel tipo. */
static int obj_index(const char* tok, int count, int* out)
{
    char* end = NULL;
    long v = strtol(tok, &end, 10);
    if (end == tok) return -1;                      /* non numerico */
    if (!out) return 0;                             /* solo sintassi */
    if (v > 0) { if (v > count) return -1; *out = (int)v - 1; return 0; }
    if (v < 0) { if (-v > count) return -1; *out = count + (int)v; return 0; }
    return -1;                                      /* 0 non è un indice valido */
}

static int parse_obj(const char* text, size_t len, mesh_data* m)
{
    /* Posizioni e UV dichiarati (`v`/`vt`), separati dai vertici di faccia: un
     * angolo di faccia crea un vertice, come nel convertitore BASIC. */
    double* vp = NULL; int nvp = 0, cap_p = 0;
    double* vt = NULL; int nvt = 0, cap_t = 0;
    int rc = 0;
    int line = 0;
    size_t at = 0;

    while (at < len && rc == 0)
    {
        size_t start = at;
        while (at < len && text[at] != '\n' && text[at] != '\r') at++;
        size_t stop = at;
        while (at < len && (text[at] == '\n' || text[at] == '\r')) at++;
        line++;

        char buf[1024];
        size_t n = stop - start;
        if (n >= sizeof(buf)) n = sizeof(buf) - 1;
        memcpy(buf, text + start, n);
        buf[n] = '\0';

        char* p = buf;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '#' || *p == '\0') continue;

        if (p[0] == 'v' && (p[1] == ' ' || p[1] == '\t'))
        {
            double x = 0, y = 0, z = 0;
            if (sscanf(p + 1, "%lf %lf %lf", &x, &y, &z) != 3)
            { rc = mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: OBJ riga %d: vertice non valido", line); break; }
            if (nvp == cap_p)
            {
                cap_p = cap_p ? cap_p * 2 : 256;
                double* q = (double*)realloc(vp, (size_t)cap_p * 3u * sizeof(double));
                if (!q) { rc = mfail(GMB_3D_E_NOMEM, "SCENE LOAD: memoria esaurita"); break; }
                vp = q;
            }
            vp[nvp * 3 + 0] = x; vp[nvp * 3 + 1] = y; vp[nvp * 3 + 2] = z;
            nvp++;
            continue;
        }
        if (p[0] == 'v' && p[1] == 't' && (p[2] == ' ' || p[2] == '\t'))
        {
            double u = 0, v = 0;
            int got = sscanf(p + 2, "%lf %lf", &u, &v);
            if (got < 2)
            { rc = mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: OBJ riga %d: UV non valide", line); break; }
            if (nvt == cap_t)
            {
                cap_t = cap_t ? cap_t * 2 : 256;
                double* q = (double*)realloc(vt, (size_t)cap_t * 2u * sizeof(double));
                if (!q) { rc = mfail(GMB_3D_E_NOMEM, "SCENE LOAD: memoria esaurita"); break; }
                vt = q;
            }
            vt[nvt * 2 + 0] = u; vt[nvt * 2 + 1] = v;
            nvt++;
            continue;
        }
        if (p[0] == 'f' && (p[1] == ' ' || p[1] == '\t'))
        {
            int corner_v[MESH_MAX_CORNERS];
            int corner_t[MESH_MAX_CORNERS];
            int ncorner = 0;
            char* q = p + 1;
            while (*q && ncorner < MESH_MAX_CORNERS)
            {
                while (*q == ' ' || *q == '\t') q++;
                if (!*q) break;
                char* end = q;
                while (*end && *end != ' ' && *end != '\t') end++;
                char save = *end;
                *end = '\0';
                /* v[/vt][/vn] */
                char vbuf[64];
                const char* cut = q;
                size_t k = 0;
                while (*cut && *cut != '/' && k + 1 < sizeof(vbuf)) vbuf[k++] = *cut++;
                vbuf[k] = '\0';
                int vi = -1;
                if (obj_index(vbuf, nvp, &vi) != 0)
                { *end = save; rc = mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: OBJ riga %d: indice di vertice fuori range", line); break; }
                int ti = -1;
                if (*cut == '/')
                {
                    cut++;
                    if (*cut && *cut != '/')
                    {
                        char tbuf[64]; size_t j = 0;
                        while (*cut && *cut != '/' && j + 1 < sizeof(tbuf)) tbuf[j++] = *cut++;
                        tbuf[j] = '\0';
                        if (obj_index(tbuf, nvt, &ti) != 0)
                        { *end = save; rc = mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: OBJ riga %d: indice di UV fuori range", line); break; }
                    }
                }
                *end = save;
                corner_v[ncorner] = vi;
                corner_t[ncorner] = ti;
                ncorner++;
                q = end;
            }
            if (rc != 0) break;
            if (ncorner < 3)
            { rc = mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: OBJ riga %d: faccia con %d angoli (minimo 3)", line, ncorner); break; }

            /* Un vertice per angolo, poi fan: (0,i,i+1). */
            int base = m->nv;
            for (int i = 0; i < ncorner && rc == 0; i++)
            {
                double u = 0, v = 0;
                if (corner_t[i] >= 0) { u = vt[corner_t[i] * 2 + 0]; v = vt[corner_t[i] * 2 + 1]; }
                rc = mesh_add_vert(m, vp[corner_v[i] * 3 + 0], vp[corner_v[i] * 3 + 1],
                                   vp[corner_v[i] * 3 + 2], u, v, NULL);
            }
            for (int i = 1; i + 1 < ncorner && rc == 0; i++)
                rc = mesh_add_tri(m, (unsigned)base, (unsigned)(base + i), (unsigned)(base + i + 1));
            continue;
        }
        /* o/g/usemtl/s/vn/commenti: ignorati di proposito (documentato in testa). */
    }

    free(vp); free(vt);
    if (rc == 0 && (m->nv == 0 || m->nt == 0))
        return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: OBJ senza facce");
    return rc;
}

/* --- documento gmb-3d kind:"mesh" ---------------------------------------- */

static double jnum_member(gmb_val_t root, const char* key, double dflt)
{
    gmb_val_t v = gmb_val_dict_get(root, key);
    if (v.kind == GMB_TYPE_NIL) return dflt;
    return gmb_val_to_double(v);
}

static double jnum_at(gmb_val_t arr, int i)
{
    return gmb_val_to_double(gmb_val_index(arr, gmb_make_val_int((gmb_int_t)i)));
}

/* Documento `gmb-3d` già parsato dal chiamante: `format`, `version`, `kind` e gli
 * array `vertices`/`tris`. La radice resta del chiamante. */
static int parse_gmbscene(gmb_val_t root, mesh_data* m)
{
    gmb_val_t fv = gmb_val_dict_get(root, "format");
    const char* format = fv.kind == GMB_TYPE_STRING ? fv.v_string.data : "";
    gmb_val_t kv = gmb_val_dict_get(root, "kind");
    const char* kind = kv.kind == GMB_TYPE_STRING ? kv.v_string.data : "";
    int version = (int)jnum_member(root, "version", 0);

    int rc = 0;
    if (strcmp(format, "gmb-3d") != 0)
        rc = mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: format: atteso \"gmb-3d\"");
    else if (version != 1)
        rc = mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: version: %d non supportata (attesa 1)", version);
    else if (strcmp(kind, "mesh") != 0)
        rc = mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: kind: atteso \"mesh\", trovato \"%s\"", kind);

    gmb_val_t verts = gmb_val_dict_get(root, "vertices");
    gmb_val_t tris = gmb_val_dict_get(root, "tris");
    gmb_int_t n = gmb_val_length(verts);
    gmb_int_t t = gmb_val_length(tris);
    if (rc == 0)
    {
        if (n <= 0) rc = mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: vertices: manca o è vuoto");
        else if (n % 5 != 0) rc = mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: vertices: %d numeri (attesi 5 per vertice)", (int)n);
        else if (t <= 0) rc = mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: tris: manca o è vuoto");
        else if (t % 3 != 0) rc = mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: tris: %d indici (attesi 3 per triangolo)", (int)t);
        else if (mesh_reserve_v(m, (int)(n / 5)) != 0) rc = GMB_3D_E_NOMEM;
        else if (mesh_reserve_t(m, (int)(t / 3)) != 0) rc = GMB_3D_E_NOMEM;
    }
    if (rc == 0)
    {
        int nv = (int)(n / 5);
        for (int i = 0; i < nv && rc == 0; i++)
            rc = mesh_add_vert(m, jnum_at(verts, i * 5 + 0), jnum_at(verts, i * 5 + 1),
                               jnum_at(verts, i * 5 + 2), jnum_at(verts, i * 5 + 3),
                               jnum_at(verts, i * 5 + 4), NULL);
        int nt = (int)(t / 3);
        for (int i = 0; i < nt && rc == 0; i++)
        {
            double a = jnum_at(tris, i * 3 + 0), b = jnum_at(tris, i * 3 + 1), c = jnum_at(tris, i * 3 + 2);
            if (a < 0 || b < 0 || c < 0)
                rc = mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: tris[%d]: indice negativo", i);
            else
                rc = mesh_add_tri(m, (unsigned)a, (unsigned)b, (unsigned)c);
        }
    }
    /* `counts` è facoltativo; se c'è, deve descrivere gli array veri. */
    if (rc == 0)
    {
        gmb_val_t counts = gmb_val_dict_get(root, "counts");
        if (counts.kind == GMB_TYPE_OBJECT)
        {
            double cv = jnum_member(counts, "vertices", -1.0);
            double ct = jnum_member(counts, "triangles", -1.0);
            if ((cv >= 0.0 && (int)cv != m->nv) || (ct >= 0.0 && (int)ct != m->nt))
                rc = mfail(GMB_3D_E_SCHEMA,
                           "SCENE LOAD: counts non coerenti (%d vertici/%d triangoli negli array)",
                           m->nv, m->nt);
        }
    }

    return rc;
}

/* --- GLB / glTF 2.0 -------------------------------------------------------
 * Il documento è lo stesso per `.glb` (chunk BIN) e `.gltf` (JSON con buffer in
 * `data:` base64 o file affiancati). cgltf fa lo stesso: prima si caricano i
 * buffer, poi gli accessor puntano dentro il loro buffer. Qui i buffer stanno in
 * una tabella di file-scope perché la ricorsione dei nodi non li porta con sé.
 */

#define GLTF_MAX_BUFS 8
#define GLTF_PALETTE_W 16

typedef struct { unsigned char* data; size_t len; int owned; } gltf_buffer;
static gltf_buffer g_gltf_bufs[GLTF_MAX_BUFS];
static int g_gltf_nbuf = 0;

static void gltf_bufs_free(void)
{
    for (int i = 0; i < g_gltf_nbuf; i++)
        if (g_gltf_bufs[i].owned) free(g_gltf_bufs[i].data);
    memset(g_gltf_bufs, 0, sizeof(g_gltf_bufs));
    g_gltf_nbuf = 0;
}

static int gltf_buf_add(unsigned char* data, size_t len, int owned)
{
    if (g_gltf_nbuf >= GLTF_MAX_BUFS)
        return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: oltre %d buffer glTF", GLTF_MAX_BUFS);
    g_gltf_bufs[g_gltf_nbuf].data = data;
    g_gltf_bufs[g_gltf_nbuf].len = len;
    g_gltf_bufs[g_gltf_nbuf].owned = owned;
    g_gltf_nbuf++;
    return 0;
}

static int b64_val(int c)
{
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

static int b64_decode(const char* s, size_t n, unsigned char** out, size_t* out_len)
{
    unsigned char* buf = (unsigned char*)malloc(n / 4u * 3u + 4u);
    if (!buf) return -1;
    unsigned acc = 0;
    int bits = 0;
    size_t o = 0;
    for (size_t i = 0; i < n; i++)
    {
        int c = (unsigned char)s[i];
        if (c == '=') break;
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
        int v = b64_val(c);
        if (v < 0) { free(buf); return -1; }
        acc = (acc << 6) | (unsigned)v;
        bits += 6;
        if (bits >= 8) { bits -= 8; buf[o++] = (unsigned char)((acc >> bits) & 0xFFu); }
    }
    *out = buf;
    *out_len = o;
    return 0;
}

/* `data:...;base64,....` -> byte. -1 = non è un data URI in base64. */
static int gltf_data_uri(const char* uri, unsigned char** out, size_t* out_len)
{
    if (strncmp(uri, "data:", 5) != 0) return -1;
    const char* comma = strchr(uri + 5, ',');
    if (!comma) return -1;
    const char* mark = strstr(uri + 5, ";base64");
    if (mark == NULL || mark > comma) return -1;   /* base64 solo se prima della virgola */
    return b64_decode(comma + 1, strlen(comma + 1), out, out_len);
}

static void gltf_path_dir(const char* path, char* out, size_t cap)
{
    const char* s = strrchr(path, '/');
    if (!s) { snprintf(out, cap, "."); return; }
    size_t n = (size_t)(s - path);
    if (n >= cap) n = cap - 1;
    memcpy(out, path, n);
    out[n] = '\0';
}

static char* gltf_path_join(const char* dir, const char* uri)
{
    size_t n = strlen(dir) + strlen(uri) + 2u;
    char* p = (char*)malloc(n);
    if (!p) return NULL;
    if (strcmp(dir, ".") == 0) snprintf(p, n, "%s", uri);
    else snprintf(p, n, "%s/%s", dir, uri);
    return p;
}

/* Byte di una `uri`: sempre una copia posseduta dal chiamante (data: decodificato,
 * file letto), mai un puntatore dentro un buffer. */
static int gltf_read_uri(const char* uri, const char* dir,
                         unsigned char** out, size_t* out_len)
{
    if (gltf_data_uri(uri, out, out_len) == 0) return 0;
    char* p = gltf_path_join(dir, uri);
    if (!p) return -1;
    size_t n = 0;
    unsigned char* raw = mesh_read(p, &n);
    free(p);
    if (!raw) return -1;
    *out = raw;
    *out_len = n;
    return 0;
}

/* Buffer del documento: `uri` (data: o file) oppure, per il GLB, il chunk BIN. */
static int gltf_load_buffers(gmb_val_t root, const char* path,
                             const unsigned char* bin, size_t bin_len)
{
    gltf_bufs_free();
    char dir[512];
    gltf_path_dir(path, dir, sizeof(dir));

    gmb_val_t buffers = gmb_val_dict_get(root, "buffers");
    int nb = (int)gmb_val_length(buffers);
    if (nb == 0)
    {
        if (bin != NULL && bin_len > 0) return gltf_buf_add((unsigned char*)bin, bin_len, 0);
        return 0;
    }
    for (int i = 0; i < nb; i++)
    {
        gmb_val_t b = gmb_val_index(buffers, gmb_make_val_int(i));
        gmb_val_t uri = gmb_val_dict_get(b, "uri");
        if (uri.kind == GMB_TYPE_STRING)
        {
            unsigned char* data = NULL;
            size_t len = 0;
            if (gltf_read_uri(uri.v_string.data, dir, &data, &len) != 0)
                return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: buffer %d non leggibile (%s)",
                             i, uri.v_string.data);
            if (gltf_buf_add(data, len, 1) != 0) { free(data); return GMB_3D_E_NOMEM; }
        }
        else if (i == 0 && bin != NULL)
        {
            if (gltf_buf_add((unsigned char*)bin, bin_len, 0) != 0) return GMB_3D_E_NOMEM;
        }
        else
            return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: buffer %d senza uri e senza BIN", i);
    }
    return 0;
}

static unsigned glb_u32(const unsigned char* p)
{
    return (unsigned)p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24);
}

/* Vista su un accessor glTF: puntatore base, passo e numero di elementi. */
typedef struct {
    const unsigned char* base;
    int count, comps, comp_size, comp_type, stride, normalized;
} glb_acc;

static size_t glb_comp_size(int type)
{
    switch (type)
    {
        case 5120: case 5121: return 1;   /* byte, ubyte */
        case 5122: case 5123: return 2;   /* short, ushort */
        case 5125: case 5126: return 4;   /* uint, float */
        default: return 0;
    }
}

static int glb_acc_open(gmb_val_t root, int index, glb_acc* out)
{
    gmb_val_t accessors = gmb_val_dict_get(root, "accessors");
    gmb_int_t na = gmb_val_length(accessors);
    if (index < 0 || index >= (int)na)
        return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: accessor %d inesistente", index);
    gmb_val_t acc = gmb_val_index(accessors, gmb_make_val_int(index));
    int bvi = (int)jnum_member(acc, "bufferView", -1);
    int type = (int)jnum_member(acc, "componentType", 0);
    int count = (int)jnum_member(acc, "count", 0);
    int normalized = (int)jnum_member(acc, "normalized", 0);
    gmb_val_t tv = gmb_val_dict_get(acc, "type");
    const char* t = tv.kind == GMB_TYPE_STRING ? tv.v_string.data : "";
    int comps = strcmp(t, "SCALAR") == 0 ? 1 : strcmp(t, "VEC2") == 0 ? 2
              : strcmp(t, "VEC3") == 0 ? 3 : strcmp(t, "VEC4") == 0 ? 4
              : strcmp(t, "MAT4") == 0 ? 16 : 0;
    size_t cs = glb_comp_size(type);
    if (bvi < 0) return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: accessor %d senza bufferView (dati sparsi non supportati)", index);
    if (comps == 0 || cs == 0 || count <= 0)
        return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: accessor %d non valido", index);
    if (gmb_val_dict_get(acc, "sparse").kind != GMB_TYPE_NIL)
        return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: accessor %d con dati sparsi (non supportati)", index);

    gmb_val_t views = gmb_val_dict_get(root, "bufferViews");
    if (bvi >= (int)gmb_val_length(views))
        return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: bufferView %d inesistente", bvi);
    gmb_val_t bv = gmb_val_index(views, gmb_make_val_int(bvi));
    int buf = (int)jnum_member(bv, "buffer", 0);
    if (buf < 0 || buf >= g_gltf_nbuf)
        return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: bufferView %d usa il buffer %d (mancante)", bvi, buf);
    double bo = jnum_member(bv, "byteOffset", 0.0);
    double bl = jnum_member(bv, "byteLength", 0.0);
    double stride_d = jnum_member(bv, "byteStride", 0.0);
    double ao = jnum_member(acc, "byteOffset", 0.0);
    int stride = stride_d > 0.0 ? (int)stride_d : comps * (int)cs;
    double off = bo + ao;
    double need = off + (double)(count - 1) * stride + (double)(comps * (int)cs);
    if (off < 0.0 || need > (double)g_gltf_bufs[buf].len)
        return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: accessor %d oltre il buffer %d (%zu byte)",
                     index, buf, g_gltf_bufs[buf].len);
    if (bl > 0.0 && ao + (double)(count - 1) * stride + (double)(comps * (int)cs) > bl + 1e-9)
        return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: accessor %d esce dal bufferView %d", index, bvi);

    out->base = g_gltf_bufs[buf].data + (size_t)off;
    out->count = count;
    out->comps = comps;
    out->comp_size = (int)cs;
    out->comp_type = type;
    out->stride = stride;
    out->normalized = normalized;
    return 0;
}

/* `normalized` (KHR_mesh_quantization compreso) riporta gli interi a 0..1 o
 * -1..1: senza, un POSITION in short quantizzato sarebbe 0..65535. */
static double glb_acc_num(const glb_acc* a, int i, int c)
{
    const unsigned char* p = a->base + (size_t)i * (size_t)a->stride + (size_t)c * (size_t)a->comp_size;
    switch (a->comp_type)
    {
        case 5126: { float f; memcpy(&f, p, sizeof(f)); return (double)f; }
        case 5125: { unsigned v = glb_u32(p); return (double)v; }
        case 5123: { unsigned v = (unsigned)p[0] | ((unsigned)p[1] << 8);
                     return a->normalized ? (double)v / 65535.0 : (double)v; }
        case 5121: return a->normalized ? (double)p[0] / 255.0 : (double)p[0];
        case 5122: { short v; memcpy(&v, p, sizeof(v));
                     double d = (double)v;
                     if (a->normalized) { d /= 32767.0; if (d < -1.0) d = -1.0; }
                     return d; }
        case 5120: { signed char v; memcpy(&v, p, sizeof(v));
                     double d = (double)v;
                     if (a->normalized) { d /= 127.0; if (d < -1.0) d = -1.0; }
                     return d; }
        default: return 0.0;
    }
}

/* --- materiali glTF -------------------------------------------------------
 * `baseColorTexture` diventa la texture dell'oggetto (una per oggetto); se il
 * modello non ha texture ma ha PIÙ materiali (i low-poly Quaternius ne hanno 5:
 * corpo, dettagli, corna, occhi) i colori finiscono in una palette 16x1 e le UV
 * di ogni vertice puntano al texel del suo materiale. Senza questo, un oggetto
 * con una sola tinta perderebbe occhi e corna.
 */

static double gltf_srgb(double c)
{
    if (c <= 0.0) return 0.0;
    if (c >= 1.0) return 1.0;
    return c <= 0.0031308 ? c * 12.92 : 1.055 * pow(c, 1.0 / 2.4) - 0.055;
}

/* baseColorFactor (lineare, default bianco) di un materiale. */
static void gltf_factor(gmb_val_t mat, double rgb[3])
{
    rgb[0] = rgb[1] = rgb[2] = 1.0;
    gmb_val_t pbr = gmb_val_dict_get(mat, "pbrMetallicRoughness");
    gmb_val_t f = gmb_val_dict_get(pbr, "baseColorFactor");
    if (gmb_val_length(f) == 4)
        for (int i = 0; i < 3; i++) rgb[i] = jnum_at(f, i);
}

static int gltf_prim_material(gmb_val_t prim, int nmat)
{
    int mi = (int)jnum_member(prim, "material", 0);
    if (mi < 0 || mi >= nmat) mi = 0;
    return mi;
}

/* Byte dell'immagine `img`: `uri` (data: o file) oppure bufferView del GLB.
 * `owned` riceve il puntatore da liberare (NULL se punta dentro un buffer). */
static int gltf_image_bytes(gmb_val_t root, int img, const char* dir,
                            const unsigned char** out, size_t* out_len,
                            unsigned char** owned)
{
    *owned = NULL;
    gmb_val_t images = gmb_val_dict_get(root, "images");
    if (img < 0 || img >= (int)gmb_val_length(images)) return -1;
    gmb_val_t im = gmb_val_index(images, gmb_make_val_int(img));
    gmb_val_t uri = gmb_val_dict_get(im, "uri");
    if (uri.kind == GMB_TYPE_STRING)
    {
        unsigned char* data = NULL;
        size_t len = 0;
        if (gltf_read_uri(uri.v_string.data, dir, &data, &len) != 0) return -1;
        *out = data;
        *out_len = len;
        *owned = data;
        return 0;
    }
    int bvi = (int)jnum_member(im, "bufferView", -1);
    if (bvi < 0) return -1;
    gmb_val_t views = gmb_val_dict_get(root, "bufferViews");
    if (bvi >= (int)gmb_val_length(views)) return -1;
    gmb_val_t bv = gmb_val_index(views, gmb_make_val_int(bvi));
    int buf = (int)jnum_member(bv, "buffer", 0);
    if (buf < 0 || buf >= g_gltf_nbuf) return -1;
    double off = jnum_member(bv, "byteOffset", 0.0);
    double len = jnum_member(bv, "byteLength", 0.0);
    if (off < 0.0 || len <= 0.0 || off + len > (double)g_gltf_bufs[buf].len) return -1;
    *out = g_gltf_bufs[buf].data + (size_t)off;
    *out_len = (size_t)len;
    return 0;
}

/* P8/TEX-SHARE: chiave di condivisione dell'immagine `src`. 1 = l'immagine è un
 * FILE (la chiave si conosce senza decodificare, quindi il secondo caricamento non
 * decodifica nulla), 0 = vive dentro il documento (data: o bufferView del GLB: la
 * chiave si potrà fare solo sui pixel). */
static int gltf_image_file_key(gmb_val_t root, int src, const char* dir, char* out, size_t cap)
{
    out[0] = '\0';
    gmb_val_t images = gmb_val_dict_get(root, "images");
    if (src < 0 || src >= (int)gmb_val_length(images)) return 0;
    gmb_val_t im = gmb_val_index(images, gmb_make_val_int(src));
    gmb_val_t uri = gmb_val_dict_get(im, "uri");
    if (uri.kind != GMB_TYPE_STRING) return 0;
    unsigned char* probe = NULL;
    size_t n = 0;
    if (gltf_data_uri(uri.v_string.data, &probe, &n) == 0) { free(probe); return 0; }
    char* p = gltf_path_join(dir, uri.v_string.data);
    if (p == NULL) return 0;
    gmb_3d_tex_key_path(p, out, cap);
    free(p);
    return out[0] != '\0';
}

/* Chiave per un'immagine che vive DENTRO il documento: due caricamenti dello stesso
 * GLB hanno gli stessi pixel, quindi l'hash (FNV-1a a 64 bit) è l'identità. */
static void gltf_px_key(const unsigned char* px, int w, int h, char* out, size_t cap)
{
    unsigned long long x = 1469598103934665603ULL;
    const size_t n = (size_t)w * (size_t)h * 4u;
    for (size_t i = 0; i < n; i++) { x ^= px[i]; x *= 1099511628211ULL; }
    snprintf(out, cap, "px:%016llx", x);
}

/* PNG -> RGBA8 (riga 0 in alto). NULL = non decodificabile (p.es. JPEG). */
static unsigned char* gltf_decode_rgba(const unsigned char* data, size_t len,
                                       int* out_w, int* out_h)
{
    uint32_t* px = NULL;
    int w = 0, h = 0;
    if (png_decode(data, len, &px, &w, &h) != 0 || px == NULL)
    {
        free(px);
        return NULL;
    }
    if (w <= 0 || h <= 0 || w > 4096 || h > 4096)
    {
        free(px);
        return NULL;
    }
    unsigned char* buf = (unsigned char*)malloc((size_t)w * (size_t)h * 4u);
    if (!buf)
    {
        free(px);
        return NULL;
    }
    for (size_t i = 0, n = (size_t)w * (size_t)h; i < n; i++)
    {
        uint32_t v = px[i];
        buf[i * 4 + 0] = (unsigned char)((v >> 16) & 0xFFu);
        buf[i * 4 + 1] = (unsigned char)((v >> 8) & 0xFFu);
        buf[i * 4 + 2] = (unsigned char)(v & 0xFFu);
        buf[i * 4 + 3] = (unsigned char)((v >> 24) & 0xFFu);
    }
    free(px);
    *out_w = w;
    *out_h = h;
    return buf;
}

/* Palette 16x1 dei `baseColorFactor`: una riga per materiale, le UV della
 * primitive senza texture puntano al suo texel. Resta la texture dell'OGGETTO,
 * quindi convive con le immagini dei materiali testurizzati (che passano da
 * `tri_tex`). */
static int gltf_build_palette(gmb_val_t mats, mesh_data* m)
{
    unsigned char* pal = (unsigned char*)malloc((size_t)GLTF_PALETTE_W * 4u);
    if (!pal) return mfail(GMB_3D_E_NOMEM, "SCENE LOAD: memoria esaurita");
    for (int i = 0; i < GLTF_PALETTE_W; i++)
    {
        double c[3] = { 1.0, 1.0, 1.0 };
        if (i < m->nmat)
            gltf_factor(gmb_val_index(mats, gmb_make_val_int(i)), c);
        pal[i * 4 + 0] = (unsigned char)(gltf_srgb(c[0]) * 255.0 + 0.5);
        pal[i * 4 + 1] = (unsigned char)(gltf_srgb(c[1]) * 255.0 + 0.5);
        pal[i * 4 + 2] = (unsigned char)(gltf_srgb(c[2]) * 255.0 + 0.5);
        pal[i * 4 + 3] = 255u;
    }
    m->tex = pal;
    m->tex_w = GLTF_PALETTE_W;
    m->tex_h = 1;
    m->palette = 1;
    return 0;
}

static int gltf_prepare_materials(gmb_val_t root, const char* path, mesh_data* m)
{
    m->palette = 0;
    gmb_val_t mats = gmb_val_dict_get(root, "materials");
    m->nmat = (int)gmb_val_length(mats);
    if (m->nmat <= 0) return 0;

    m->mat_tex = (unsigned char*)calloc((size_t)m->nmat, 1u);
    if (m->mat_tex == NULL) return mfail(GMB_3D_E_NOMEM, "SCENE LOAD: memoria esaurita");

    char dir[512];
    gltf_path_dir(path, dir, sizeof(dir));
    gmb_val_t textures = gmb_val_dict_get(root, "textures");

    /* TUTTE le baseColorTexture, non solo la prima: ogni IMMAGINE distinta prende
     * un elemento di `texs` (due materiali sullo stesso PNG condividono lo slot,
     * come nei low-poly), e il materiale ricorda la sua in `mat_tex`. */
    int untextured = 0;
    for (int i = 0; i < m->nmat; i++)
    {
        gmb_val_t mat = gmb_val_index(mats, gmb_make_val_int(i));
        gmb_val_t pbr = gmb_val_dict_get(mat, "pbrMetallicRoughness");
        gmb_val_t bt = gmb_val_dict_get(pbr, "baseColorTexture");
        int ti = (int)jnum_member(bt, "index", -1);
        if (ti < 0 || ti >= (int)gmb_val_length(textures)) { untextured++; continue; }
        gmb_val_t tx = gmb_val_index(textures, gmb_make_val_int(ti));
        int src = (int)jnum_member(tx, "source", -1);
        if (src < 0) { untextured++; continue; }

        int k = 0;
        while (k < m->ntex && m->texs[k].image != src) k++;
        if (k == m->ntex)
        {
            /* Il tetto si controlla PRIMA di leggere e decodificare il PNG: un modello
             * con più immagini del banco è un errore, non serve decodificarle tutte. */
            if (m->ntex >= MESH_MAX_TEX)
                return mfail(GMB_3D_E_SCHEMA,
                             "SCENE LOAD: il modello usa più di %d immagini (la scena ha %d slot texture)",
                             MESH_MAX_TEX, MESH_MAX_TEX);
            mesh_tex* t = &m->texs[m->ntex];
            memset(t, 0, sizeof(*t));
            t->image = src;
            /* P8/TEX-SHARE: se la chiave viene da un FILE, il banco dice subito se
             * l'immagine c'è già: allora NON si decodifica e si usa quello slot. */
            const int by_file = gltf_image_file_key(root, src, dir, t->key, sizeof(t->key));
            if (by_file) t->slot = gmb_3d_scene_tex_find(t->key);
            if (t->slot == 0)
            {
                const unsigned char* raw = NULL;
                size_t raw_len = 0;
                unsigned char* owned = NULL;
                if (gltf_image_bytes(root, src, dir, &raw, &raw_len, &owned) != 0)
                {   /* immagine non leggibile: il materiale resta senza texture, come
                     * prima (il modello si carica lo stesso). */
                    untextured++;
                    continue;
                }
                int w = 0, h = 0;
                unsigned char* rgba = gltf_decode_rgba(raw, raw_len, &w, &h);
                free(owned);
                if (rgba == NULL)
                    return mfail(GMB_3D_E_SCHEMA,
                                 "SCENE LOAD: texture del materiale %d non decodificabile (serve PNG)", i);
                if (!by_file)
                {
                    /* Dentro il GLB: l'identità sono i pixel, decodificati per forza. */
                    gltf_px_key(rgba, w, h, t->key, sizeof(t->key));
                    t->slot = gmb_3d_scene_tex_find(t->key);
                }
                if (t->slot == 0) { t->px = rgba; t->w = w; t->h = h; }
                else free(rgba);   /* già nel banco: la copia decodificata non serve */
            }
            k = m->ntex++;
        }
        m->mat_tex[i] = (unsigned char)(k + 1);
    }

    /* Materiali senza texture in un modello misto: palette per loro, che diventa
     * la texture dell'oggetto. Le immagini restano per i materiali testurizzati. */
    const int need_palette = (untextured > 0 && m->nmat > 1);
    if (need_palette)
    {
        int rc = gltf_build_palette(mats, m);
        if (rc != 0) return rc;
    }
    else if (m->ntex == 1)
    {
        /* UNA sola immagine: texture dell'oggetto, percorso identico a prima
         * (nessun triangolo taggato, un solo slot). */
        m->tex = m->texs[0].px;
        m->tex_w = m->texs[0].w;
        m->tex_h = m->texs[0].h;
        m->tex_slot = m->texs[0].slot;
        memcpy(m->tex_key, m->texs[0].key, sizeof(m->tex_key));
        m->texs[0].px = NULL;
        m->ntex = 0;
    }
    else if (m->ntex == 0)
    {
        /* Nessuna immagine: resta solo il modello a UN materiale senza texture, che
         * diventa la tinta dell'oggetto. Più materiali senza texture hanno
         * `need_palette` vero e sono usciti sopra con la palette (che quindi non si
         * costruisce due volte); un modello multi-texture non entra qui e non riceve
         * una tinta che moltiplicherebbe le sue immagini. */
        double c[3];
        gltf_factor(gmb_val_index(mats, gmb_make_val_int(0)), c);
        for (int i = 0; i < 3; i++) m->tint[i] = gltf_srgb(c[i]);
        m->has_tint = 1;
    }

    /* Con le immagini tutte taggate per triangolo `mat_tex` è l'indice che serve;
     * se invece nessuna immagine è rimasta (modello solo-tinte) non serve più. */
    if (m->ntex == 0)
    {
        free(m->mat_tex);
        m->mat_tex = NULL;
    }
    return 0;
}

typedef struct { double m[16]; } glb_mat;

static void mat_identity(glb_mat* o)
{
    memset(o->m, 0, sizeof(o->m));
    o->m[0] = o->m[5] = o->m[10] = o->m[15] = 1.0;
}

static void mat_mul(glb_mat* o, const glb_mat* a, const glb_mat* b)
{
    glb_mat r;
    for (int c = 0; c < 4; c++)
        for (int row = 0; row < 4; row++)
        {
            double s = 0.0;
            for (int k = 0; k < 4; k++) s += a->m[k * 4 + row] * b->m[c * 4 + k];
            r.m[c * 4 + row] = s;
        }
    *o = r;
}

static void mat_point(const glb_mat* m, double x, double y, double z, float out[3])
{
    double o[3];
    for (int row = 0; row < 3; row++)
        o[row] = m->m[0 * 4 + row] * x + m->m[1 * 4 + row] * y + m->m[2 * 4 + row] * z + m->m[3 * 4 + row];
    out[0] = (float)o[0]; out[1] = (float)o[1]; out[2] = (float)o[2];
}

/* Normale: TRASPOSTA INVERSA della 3x3 del nodo, poi unitaria. Una normale non si
 * trasforma come un punto: con una scala NON uniforme la 3x3 la piega verso l'asse
 * allungato (una sfera schiacciata darebbe normali non più perpendicolari), mentre
 * la trasposta inversa la tiene perpendicolare alla superficie trasformata. Con
 * rotazione e scala uniforme le due coincidono a meno di un fattore positivo, quindi
 * i modelli di sempre restano identici. Matrice singolare (scala 0 su un asse): la
 * geometria è degenerata e si tiene la normale com'è. */
static void mat_dir(const glb_mat* m, double x, double y, double z, float out[3])
{
    /* 3x3 del nodo riga per riga (la matrice è colonna-major: m[col*4+row]). */
    const double r00 = m->m[0], r01 = m->m[4], r02 = m->m[8];
    const double r10 = m->m[1], r11 = m->m[5], r12 = m->m[9];
    const double r20 = m->m[2], r21 = m->m[6], r22 = m->m[10];
    const double det = r00 * (r11 * r22 - r12 * r21)
                     - r01 * (r10 * r22 - r12 * r20)
                     + r02 * (r10 * r21 - r11 * r20);
    double a, b, c;
    if (fabs(det) > 1e-12)
    {
        /* A^-T = cofattori / det: la divisione per det cambia solo il segno, quindi
         * entra come fattore e la normalizzazione chiude il conto. */
        const double sg = (det < 0.0) ? -1.0 : 1.0;
        a = sg * ((r11 * r22 - r12 * r21) * x + (r12 * r20 - r10 * r22) * y
                  + (r10 * r21 - r11 * r20) * z);
        b = sg * ((r02 * r21 - r01 * r22) * x + (r00 * r22 - r02 * r20) * y
                  + (r01 * r20 - r00 * r21) * z);
        c = sg * ((r01 * r12 - r02 * r11) * x + (r02 * r10 - r00 * r12) * y
                  + (r00 * r11 - r01 * r10) * z);
    }
    else
    {
        a = x; b = y; c = z;
    }
    double n = sqrt(a * a + b * b + c * c);
    if (n > 1e-12) { a /= n; b /= n; c /= n; }
    out[0] = (float)a; out[1] = (float)b; out[2] = (float)c;
}

/* Matrice del nodo: `matrix` (colonna-major) oppure TRS con il quaternione. */
static int node_matrix(gmb_val_t node, glb_mat* out)
{
    mat_identity(out);
    gmb_val_t mv = gmb_val_dict_get(node, "matrix");
    if (gmb_val_length(mv) == 16)
    {
        for (int i = 0; i < 16; i++) out->m[i] = jnum_at(mv, i);
        return 0;
    }
    double t[3] = { 0, 0, 0 }, r[4] = { 0, 0, 0, 1 }, s[3] = { 1, 1, 1 };
    gmb_val_t tv = gmb_val_dict_get(node, "translation");
    if (gmb_val_length(tv) == 3) { for (int i = 0; i < 3; i++) t[i] = jnum_at(tv, i); }
    gmb_val_t rv = gmb_val_dict_get(node, "rotation");
    if (gmb_val_length(rv) == 4) { for (int i = 0; i < 4; i++) r[i] = jnum_at(rv, i); }
    gmb_val_t sv = gmb_val_dict_get(node, "scale");
    if (gmb_val_length(sv) == 3) { for (int i = 0; i < 3; i++) s[i] = jnum_at(sv, i); }

    double x = r[0], y = r[1], z = r[2], w = r[3];
    double n = x * x + y * y + z * z + w * w;
    if (n > 0.0 && fabs(n - 1.0) > 1e-9) { double k = 1.0 / sqrt(n); x *= k; y *= k; z *= k; w *= k; }

    /* R * S (colonna-major) poi traslazione nella quarta colonna. */
    out->m[0] = (1 - 2 * (y * y + z * z)) * s[0];
    out->m[1] = (2 * (x * y + z * w)) * s[0];
    out->m[2] = (2 * (x * z - y * w)) * s[0];
    out->m[3] = 0;
    out->m[4] = (2 * (x * y - z * w)) * s[1];
    out->m[5] = (1 - 2 * (x * x + z * z)) * s[1];
    out->m[6] = (2 * (y * z + x * w)) * s[1];
    out->m[7] = 0;
    out->m[8] = (2 * (x * z + y * w)) * s[2];
    out->m[9] = (2 * (y * z - x * w)) * s[2];
    out->m[10] = (1 - 2 * (x * x + y * y)) * s[2];
    out->m[11] = 0;
    out->m[12] = t[0]; out->m[13] = t[1]; out->m[14] = t[2]; out->m[15] = 1;
    return 0;
}

static int glb_mesh_primitive(gmb_val_t root, int mesh_idx, int prim_idx,
                              const glb_mat* world, mesh_data* m)
{
    gmb_val_t meshes = gmb_val_dict_get(root, "meshes");
    if (mesh_idx < 0 || mesh_idx >= (int)gmb_val_length(meshes))
        return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: mesh %d inesistente", mesh_idx);
    gmb_val_t mesh = gmb_val_index(meshes, gmb_make_val_int(mesh_idx));
    gmb_val_t prims = gmb_val_dict_get(mesh, "primitives");
    if (prim_idx < 0 || prim_idx >= (int)gmb_val_length(prims))
        return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: primitive %d della mesh %d inesistente", prim_idx, mesh_idx);
    gmb_val_t prim = gmb_val_index(prims, gmb_make_val_int(prim_idx));

    int mode = (int)jnum_member(prim, "mode", 4.0);
    if (mode != 4 && mode != 5 && mode != 6)
        return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: primitive in mode %d (4 triangoli, 5 strip, 6 fan)", mode);

    gmb_val_t attrs = gmb_val_dict_get(prim, "attributes");
    int pos_acc = (int)jnum_member(attrs, "POSITION", -1);
    if (pos_acc < 0)
        return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: primitive senza POSITION");
    int nrm_acc = (int)jnum_member(attrs, "NORMAL", -1);
    int uv_acc = (int)jnum_member(attrs, "TEXCOORD_0", -1);
    int idx_acc = (int)jnum_member(prim, "indices", -1);

    glb_acc pos, uv, ind, nrm;
    int rc = glb_acc_open(root, pos_acc, &pos);
    if (rc != 0) return rc;
    if (pos.comps != 3)
        return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: POSITION non VEC3");
    if (nrm_acc >= 0)
    {
        rc = glb_acc_open(root, nrm_acc, &nrm);
        if (rc != 0) return rc;
        if (nrm.comps != 3)
            return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: NORMAL non VEC3");
        if (nrm.count != pos.count)
            return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: NORMAL con %d elementi su %d vertici", nrm.count, pos.count);
    }
    /* Materiale della primitive: `mat_tex` dice se ha una texture propria (1..ntex).
     * Con la palette i vertici di un materiale SENZA texture puntano al texel del
     * suo colore; un materiale testurizzato in un modello misto tiene invece le UV
     * del file (prima anche quelle venivano sostituite: materiali sbagliati). */
    const int mi = gltf_prim_material(prim, m->nmat);   /* sempre 0..nmat-1 */
    const int mtex = (m->mat_tex != NULL) ? (int)m->mat_tex[mi] : 0;
    const int use_palette = (m->palette && mtex == 0);
    m->cur_tex = mtex;   /* i triangoli di questa primitive portano lo slot */
    if (use_palette) uv_acc = -1;
    if (uv_acc >= 0)
    {
        rc = glb_acc_open(root, uv_acc, &uv);
        if (rc != 0) return rc;
        if (uv.comps != 2)
            return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: TEXCOORD_0 non VEC2");
        if (uv.count != pos.count)
            return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: TEXCOORD_0 con %d elementi su %d vertici", uv.count, pos.count);
    }
    if (idx_acc >= 0)
    {
        rc = glb_acc_open(root, idx_acc, &ind);
        if (rc != 0) return rc;
        if (ind.comps != 1)
            return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: indices non SCALAR");
        if (mode == 4 && ind.count % 3 != 0)
            return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: indices con %d elementi (non multiplo di 3)", ind.count);
    }

    int base = m->nv;
    float pu = 0.0f, pv = 0.0f;
    if (use_palette)
    {
        pu = ((float)(mi % GLTF_PALETTE_W) + 0.5f) / (float)GLTF_PALETTE_W;
        pv = 0.5f;
    }
    for (int i = 0; i < pos.count; i++)
    {
        float p[3];
        mat_point(world, glb_acc_num(&pos, i, 0), glb_acc_num(&pos, i, 1), glb_acc_num(&pos, i, 2), p);
        double u = pu, v = pv;
        if (uv_acc >= 0) { u = glb_acc_num(&uv, i, 0); v = glb_acc_num(&uv, i, 1); }
        float n[3];
        const float* np = NULL;
        if (nrm_acc >= 0)
        {
            mat_dir(world, glb_acc_num(&nrm, i, 0), glb_acc_num(&nrm, i, 1), glb_acc_num(&nrm, i, 2), n);
            np = n;
        }
        rc = mesh_add_vert(m, p[0], p[1], p[2], u, v, np);
        if (rc != 0) return rc;
    }

    /* Triangoli: mode 4 = liste, 5 = strip (winding alternato), 6 = fan. */
    int n = idx_acc >= 0 ? ind.count : pos.count;
    for (int i = 0; i + 2 < n; i++)
    {
        unsigned a, b, c;
        if (mode == 4)
        {
            a = (unsigned)(idx_acc >= 0 ? glb_acc_num(&ind, i + 0, 0) : i + 0);
            b = (unsigned)(idx_acc >= 0 ? glb_acc_num(&ind, i + 1, 0) : i + 1);
            c = (unsigned)(idx_acc >= 0 ? glb_acc_num(&ind, i + 2, 0) : i + 2);
            i += 2;
        }
        else if (mode == 5)
        {
            a = (unsigned)(idx_acc >= 0 ? glb_acc_num(&ind, i + 0, 0) : i + 0);
            b = (unsigned)(idx_acc >= 0 ? glb_acc_num(&ind, i + 1, 0) : i + 1);
            c = (unsigned)(idx_acc >= 0 ? glb_acc_num(&ind, i + 2, 0) : i + 2);
            if (i & 1) { unsigned t = b; b = c; c = t; }
        }
        else
        {
            a = (unsigned)(idx_acc >= 0 ? glb_acc_num(&ind, 0, 0) : 0);
            b = (unsigned)(idx_acc >= 0 ? glb_acc_num(&ind, i + 1, 0) : i + 1);
            c = (unsigned)(idx_acc >= 0 ? glb_acc_num(&ind, i + 2, 0) : i + 2);
        }
        if (a == b || b == c || a == c) continue;   /* degeneri degli strip */
        if ((int)a >= pos.count || (int)b >= pos.count || (int)c >= pos.count)
            return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: indice %u fuori dai %d vertici della primitive",
                         a >= b && a >= c ? a : b >= c ? b : c, pos.count);
        rc = mesh_add_tri(m, (unsigned)(base + (int)a), (unsigned)(base + (int)b), (unsigned)(base + (int)c));
        if (rc != 0) return rc;
    }
    m->cur_tex = 0;
    return 0;
}

static int glb_node(gmb_val_t root, int node_idx, const glb_mat* parent, int depth, mesh_data* m)
{
    if (depth > GLB_MAX_DEPTH)
        return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: nodi oltre %d livelli di profondità", GLB_MAX_DEPTH);
    gmb_val_t nodes = gmb_val_dict_get(root, "nodes");
    if (node_idx < 0 || node_idx >= (int)gmb_val_length(nodes))
        return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: nodo %d inesistente", node_idx);
    gmb_val_t node = gmb_val_index(nodes, gmb_make_val_int(node_idx));

    glb_mat local, world;
    node_matrix(node, &local);
    mat_mul(&world, parent, &local);

    int rc = 0;
    gmb_val_t mv = gmb_val_dict_get(node, "mesh");
    if (mv.kind != GMB_TYPE_NIL)
    {
        int mesh_idx = (int)gmb_val_to_double(mv);
        gmb_val_t meshes = gmb_val_dict_get(root, "meshes");
        if (mesh_idx < 0 || mesh_idx >= (int)gmb_val_length(meshes))
            return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: nodo %d usa la mesh %d inesistente", node_idx, mesh_idx);
        gmb_val_t mesh = gmb_val_index(meshes, gmb_make_val_int(mesh_idx));
        int np = (int)gmb_val_length(gmb_val_dict_get(mesh, "primitives"));
        for (int p = 0; p < np && rc == 0; p++)
            rc = glb_mesh_primitive(root, mesh_idx, p, &world, m);
    }
    gmb_val_t ch = gmb_val_dict_get(node, "children");
    for (int i = 0; rc == 0 && i < (int)gmb_val_length(ch); i++)
        rc = glb_node(root, (int)jnum_at(ch, i), &world, depth + 1, m);
    return rc;
}

static int gltf_check_asset(gmb_val_t root)
{
    gmb_val_t asset = gmb_val_dict_get(root, "asset");
    gmb_val_t v = gmb_val_dict_get(asset, "version");
    if (v.kind != GMB_TYPE_STRING || strcmp(v.v_string.data, "2.0") != 0)
        return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: glTF asset.version non è \"2.0\"");
    return 0;
}

static int gltf_walk(gmb_val_t root, mesh_data* m)
{
    int rc = 0;
    gmb_val_t scenes = gmb_val_dict_get(root, "scenes");
    int scene_idx = (int)jnum_member(root, "scene", 0.0);
    gmb_val_t nodes_list = gmb_val_dict_get(root, "nodes");
    gmb_val_t roots;
    if (gmb_val_length(scenes) > 0 && scene_idx >= 0 && scene_idx < (int)gmb_val_length(scenes))
        roots = gmb_val_dict_get(gmb_val_index(scenes, gmb_make_val_int(scene_idx)), "nodes");
    else
        roots = gmb_val_dict_get(root, "nodes");
    int nroots = (int)gmb_val_length(roots);

    glb_mat id;
    mat_identity(&id);
    if (nroots > 0)
    {
        for (int i = 0; i < nroots && rc == 0; i++)
            rc = glb_node(root, (int)jnum_at(roots, i), &id, 0, m);
    }
    else if (gmb_val_length(nodes_list) > 0)
    {
        for (int i = 0; i < (int)gmb_val_length(nodes_list) && rc == 0; i++)
            rc = glb_node(root, i, &id, 0, m);
    }
    else
        rc = mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: glTF senza scene né nodi");
    return rc;
}

/* Strada unica per GLB e .gltf: asset, buffer, materiali, poi i nodi. */
static int parse_gltf_doc(gmb_val_t root, const char* path,
                          const unsigned char* bin, size_t bin_len, mesh_data* m)
{
    int rc = gltf_check_asset(root);
    if (rc == 0) rc = gltf_load_buffers(root, path, bin, bin_len);
    if (rc == 0) rc = gltf_prepare_materials(root, path, m);
    if (rc == 0) rc = gltf_walk(root, m);
    if (rc == 0 && (m->nv == 0 || m->nt == 0))
        rc = mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: glTF senza geometria triangolare");
    return rc;
}

/* Radice GIÀ parsata: UN solo parse per file, che sia `.gltf`, GLB o `gmbscene`.
 * Il tipo si riconosce dal contenuto: `asset`/`accessors` = glTF 2.0, altrimenti
 * documento `gmb-3d` (così un gmbscene malformato riceve il messaggio di
 * parse_gmbscene). La radice resta del chiamante, che la rilascia. */
static int parse_json_root(gmb_val_t root, const char* path,
                           const unsigned char* bin, size_t bin_len, mesh_data* m)
{
    if (root.kind != GMB_TYPE_OBJECT)
        return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: documento JSON non valido (oggetto atteso)");

    gmb_val_t asset = gmb_val_dict_get(root, "asset");
    gmb_val_t acc = gmb_val_dict_get(root, "accessors");
    if (asset.kind != GMB_TYPE_OBJECT && gmb_val_length(acc) == 0)
        return parse_gmbscene(root, m);

    int rc = parse_gltf_doc(root, path, bin, bin_len, m);
    gltf_bufs_free();
    return rc;
}

static int parse_glb(const unsigned char* buf, size_t len, const char* path, mesh_data* m)
{
    if (len < 12) return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: GLB troncato (header)");
    if (memcmp(buf, "glTF", 4) != 0) return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: GLB senza magic \"glTF\"");
    unsigned version = glb_u32(buf + 4);
    if (version != 2) return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: GLB versione %u (solo 2)", version);
    unsigned total = glb_u32(buf + 8);
    if (total > len) return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: GLB dichiara %u byte ma ne ha %zu", total, len);

    const unsigned char* json = NULL; size_t json_len = 0;
    const unsigned char* bin = NULL; size_t bin_len = 0;
    size_t at = 12;
    while (at + 8 <= total)
    {
        unsigned clen = glb_u32(buf + at);
        unsigned ctype = glb_u32(buf + at + 4);
        at += 8;
        if (clen > total - at) return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: GLB chunk oltre il file");
        if (ctype == 0x4E4F534Au) { json = buf + at; json_len = clen; }       /* "JSON" */
        else if (ctype == 0x004E4942u) { bin = buf + at; bin_len = clen; }   /* "BIN\0" */
        at += clen;
        at += (4u - (clen & 3u)) & 3u;   /* i chunk sono allineati a 4 byte */
    }
    if (!json || json_len == 0) return mfail(GMB_3D_E_SCHEMA, "SCENE LOAD: GLB senza chunk JSON");

    char* text = (char*)malloc(json_len + 1);
    if (!text) return mfail(GMB_3D_E_NOMEM, "SCENE LOAD: memoria esaurita");
    memcpy(text, json, json_len);
    text[json_len] = '\0';

    gmb_val_t root = gmb_json_parse(text);
    free(text);
    int rc = parse_json_root(root, path, bin, bin_len, m);
    gmb_val_release(root);
    return rc;
}

/* --- accodamento alla scena (atomico) ------------------------------------ */

/* Ricalcola l'AABB dell'oggetto dalle sue posizioni (dopo un rollback il cmd
 * non sa che cosa abbiamo scritto: leggerlo dai vertici è l'unica verità). */
static void obj_aabb_rebuild(int oi)
{
    gmb_3d_scene_geom_t* g = gmb_3d_scene_geom();
    gmb_scene_obj_t* o = &g->obj[oi];
    if (o->nvert <= 0) return;
    int first = o->first_vert;
    for (int k = 0; k < 3; k++) o->bmin[k] = o->bmax[k] = g->pos[first * 3 + k];
    for (int i = 1; i < o->nvert; i++)
        for (int k = 0; k < 3; k++)
        {
            float v = g->pos[(first + i) * 3 + k];
            if (v < o->bmin[k]) o->bmin[k] = v;
            else if (v > o->bmax[k]) o->bmax[k] = v;
        }
}

static int64_t load_into(const char* path, int64_t obj_1based, mesh_data* m)
{
    gmb_3d_scene_geom_t* g = gmb_3d_scene_geom();
    int oi = obj_1based > 0 ? (int)obj_1based - 1 : g->cur;
    if (oi < 0 || oi >= g->nobj)
        return mfail(GMB_3D_E_ARG, "SCENE LOAD: serve un oggetto (SCENE OBJECT prima, oppure `SCENE LOAD \"file\", o`)");

    gmb_scene_obj_t* o = &g->obj[oi];
    int snap_nv = g->nv, snap_nt = g->nt, snap_nvert = o->nvert, snap_ntri = o->ntri;
    float snap_min[3], snap_max[3];
    memcpy(snap_min, o->bmin, sizeof(snap_min));
    memcpy(snap_max, o->bmax, sizeof(snap_max));

    /* P8/TEX-SHARE: il modello costa solo le immagini che il banco NON ha già
     * (`slot` > 0 = condivisa con un altro LOAD o con SCENE TEXTURE) più uno slot
     * per la palette. Il conto si fa PRIMA di toccare banco e scena: o entra tutto
     * o non cambia niente. */
    int new_tex = 0;
    for (int i = 0; i < m->ntex; i++) if (m->texs[i].slot == 0) new_tex++;
    const int pal_slot = (snap_nvert == 0 && m->tex != NULL && m->tex_slot == 0) ? 1 : 0;
    const int need_slots = new_tex + pal_slot;
    if (need_slots > 0)
    {
        const int free_slots = gmb_3d_scene_texture_slots_free();
        if (free_slots < need_slots)
            return mfail(GMB_3D_E_ARG,
                         "SCENE LOAD: servono %d slot texture, %d liberi su 8 "
                         "(le immagini già in banco si condividono; SCENE TEXTURE e gli "
                         "altri modelli occupano il resto)",
                         need_slots, free_slots);
    }

    /* Installazione PRIMA della geometria: se un'immagine non entra (memoria) si
     * liberano gli slot appena presi e la scena resta com'era. */
    int slot_of[MESH_MAX_TEX];
    int installed[MESH_MAX_TEX];
    int n_installed = 0;
    int rc = 0;
    for (int i = 0; i < m->ntex && rc == 0; i++)
    {
        slot_of[i] = m->texs[i].slot;
        if (slot_of[i] > 0) continue;   /* già nel banco: decodifica e slot una volta sola */
        const int slot = gmb_3d_scene_alloc_texture_slot();
        if (slot <= 0
            || gmb_3d_scene_set_slot_texture_key(slot, m->texs[i].px, m->texs[i].w,
                                                 m->texs[i].h, m->texs[i].key) != GMB_3D_OK)
        {
            rc = GMB_3D_E_NOMEM;
            break;
        }
        m->texs[i].px = NULL;   /* lo possiede il banco adesso */
        slot_of[i] = slot;
        installed[n_installed++] = slot;
    }
    int obj_slot = m->tex_slot;   /* texture dell'oggetto già condivisa, o 0 */
    if (rc == 0 && snap_nvert == 0 && m->tex != NULL && m->tex_w > 0 && m->tex_h > 0)
    {
        const int slot = gmb_3d_scene_alloc_texture_slot();
        if (slot <= 0
            || gmb_3d_scene_set_slot_texture_key(slot, m->tex, m->tex_w, m->tex_h,
                                                 m->tex_key) != GMB_3D_OK)
            rc = GMB_3D_E_NOMEM;
        else
        {
            m->tex = NULL;   /* lo possiede il banco adesso */
            obj_slot = slot;
            installed[n_installed++] = slot;
        }
    }
    if (rc != 0)
    {
        for (int i = 0; i < n_installed; i++) gmb_3d_scene_release_texture_slot(installed[i]);
        return mfail(GMB_3D_E_NOMEM, "SCENE LOAD: memoria esaurita per le texture (nessuna modifica)");
    }

    /* Si accoda nel CONTESTO dell'oggetto scelto: `g_scene.cur` non si tocca,
     * quindi un LOAD con `o` esplicito non sposta l'oggetto corrente del programma. */
    int prev_cur = g->cur;
    g->cur = oi;
    /* Normali solo se l'oggetto è vuoto o le ha già: un LOAD che si accoda a
     * geometria senza normali non deve fallire per "normali miste". */
    const int use_nrm = m->has_nrm && (snap_nvert == 0 || o->has_nrm);
    for (int i = 0; i < m->nv && rc == 0; i++)
    {
        if (use_nrm)
            rc = gmb_3d_scene_push_vertex_n(m->pos[i * 3 + 0], m->pos[i * 3 + 1], m->pos[i * 3 + 2],
                                            m->uv[i * 2 + 0], m->uv[i * 2 + 1],
                                            m->nrm[i * 3 + 0], m->nrm[i * 3 + 1], m->nrm[i * 3 + 2]);
        else
            rc = gmb_3d_scene_push_vertex(m->pos[i * 3 + 0], m->pos[i * 3 + 1], m->pos[i * 3 + 2],
                                          m->uv[i * 2 + 0], m->uv[i * 2 + 1]);
    }
    /* Gli indici del FILE sono relativi ai vertici del modello, quelli della scena
     * ai vertici dell'OGGETTO: su un oggetto non vuoto vanno spostati di `snap_nvert`.
     * Senza lo spostamento un LOAD che si accoda disegna le facce del modello sui
     * primi vertici già presenti (triangoli sbagliati o invisibili), mentre su un
     * oggetto vuoto `snap_nvert` è 0 e i byte restano quelli di sempre. */
    for (int i = 0; i < m->nt && rc == 0; i++)
        rc = gmb_3d_scene_push_triangle_tex(snap_nvert + (int)m->idx[i * 3 + 0],
                                            snap_nvert + (int)m->idx[i * 3 + 1],
                                            snap_nvert + (int)m->idx[i * 3 + 2], m->tri_tex[i]);
    g->cur = prev_cur;

    if (rc != 0)
    {
        /* Rollback: contatori e AABB esattamente come prima del LOAD, e le texture
         * installate da questo caricamento tornano libere (quelle condivise restano:
         * non le ha messe lui). */
        for (int i = 0; i < n_installed; i++) gmb_3d_scene_release_texture_slot(installed[i]);
        g->nv = snap_nv;
        g->nt = snap_nt;
        o->nvert = snap_nvert;
        o->ntri = snap_ntri;
        memcpy(o->bmin, snap_min, sizeof(snap_min));
        memcpy(o->bmax, snap_max, sizeof(snap_max));
        return mfail(GMB_3D_E_ARG, "SCENE LOAD: geometria oltre il limite della scena (nessuna modifica)");
    }
    obj_aabb_rebuild(oi);

    /* P8/GLTF-MULTI: i triangoli portano ancora l'indice provvisorio 1..ntex del
     * materiale; qui diventa il numero vero di slot: installato sopra, oppure lo
     * stesso slot condiviso con chi aveva già quell'immagine. */
    if (m->ntex > 0)
        for (int t = 0; t < m->nt; t++)
        {
            const int k = g->tri_tex[snap_nt + t];
            g->tri_tex[snap_nt + t] = (k >= 1 && k <= m->ntex) ? (unsigned char)slot_of[k - 1] : 0u;
        }

    /* Materiale del modello: solo su un oggetto VUOTO, così un LOAD che si
     * accoda non cambia la tinta/texture della geometria già presente. */
    if (snap_nvert == 0)
    {
        if (obj_slot > 0)
            (void)gmb_3d_scene_obj_texture(oi, obj_slot);
        if (m->has_tint)
        {
            o->r = (unsigned char)(m->tint[0] * 255.0 + 0.5);
            o->g = (unsigned char)(m->tint[1] * 255.0 + 0.5);
            o->b = (unsigned char)(m->tint[2] * 255.0 + 0.5);
        }
    }

    gmb_3d_set_error("");
    return GMB_3D_OK;
}

/* --- API ----------------------------------------------------------------- */

int64_t gmb_scene_load(const char* path)
{
    return gmb_scene_load_obj(path, 0);
}

int64_t gmb_scene_load_obj(const char* path, int64_t obj)
{
    if (path == NULL || *path == '\0')
        return mfail(GMB_3D_E_ARG, "SCENE LOAD: manca il percorso del modello");

    size_t len = 0;
    unsigned char* buf = mesh_read(path, &len);
    if (buf == NULL || len == 0)
    {
        free(buf);
        gmb_3d_set_error("SCENE LOAD: file non leggibile");
        return GMB_3D_E_IO;
    }

    mesh_data m;
    memset(&m, 0, sizeof(m));
    int rc;
    if (len >= 4 && memcmp(buf, "glTF", 4) == 0)
        rc = parse_glb(buf, len, path, &m);
    else
    {
        size_t skip = 0;
        while (skip + 3 <= len && (buf[skip] == ' ' || buf[skip] == '\t' || buf[skip] == '\n' || buf[skip] == '\r'))
            skip++;
        if (skip + 1 <= len && buf[skip] == '{')
        {
            char* text = (char*)malloc(len + 1);
            if (!text)
            {
                free(buf);
                return mfail(GMB_3D_E_NOMEM, "SCENE LOAD: memoria esaurita");
            }
            memcpy(text, buf, len);
            text[len] = '\0';
            /* Un solo parse: parse_json_root sceglie fra gmb-3d e glTF dallo
             * `asset`/`accessors` del documento, non dall'estensione. */
            gmb_val_t root = gmb_json_parse(text);
            free(text);
            rc = parse_json_root(root, path, NULL, 0, &m);
            gmb_val_release(root);
        }
        else
        {
            rc = parse_obj((const char*)buf, len, &m);
        }
    }
    free(buf);

    if (rc == 0) rc = (int)load_into(path, obj, &m);
    mesh_free(&m);
    return rc == 0 ? GMB_3D_OK : rc;
}
