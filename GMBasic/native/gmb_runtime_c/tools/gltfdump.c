/* gltfdump.c — ispettore glTF 2.0 / GLB per gli asset 3D (piano §P8 tooling).
 *
 * PERCHÉ ESISTE. `SCENE LOAD "file.glb|.gltf"` del runtime (`gmb_3d_mesh_io.c`) legge i
 * buffer dal BIN del GLB, da `data:` base64 o da file affiancati, gli accessor dentro i
 * bufferView (POSITION, NORMAL, TEXCOORD_0) e le primitive in `mode` 4/5/6. Un file che
 * viola quelle regole si scopre tardi, quando il modello non compare e il load dà un errore
 * che parla di accessor. Questo tool dice PRIMA che cosa c'è dentro il file, con i conteggi
 * veri, e con `--check` fallisce se il documento non è caricabile dal runtime.
 *
 * COSA STAMPA: versione e dimensione dei chunk, numero di scene/nodi/mesh/primitive/accessor,
 * e per ogni primitive: `mode`, vertici POSITION, presenza di NORMAL e TEXCOORD_0, numero di
 * indici e triangoli risultanti; materiali, immagini e — riga `SLOTS` — quanti slot del banco
 * texture serve il modello. COSA VERIFICA (`--check`): glTF 2.0; accessor dentro il
 * bufferView e bufferView dentro il buffer; primitive `mode` 4/5/6 con `POSITION` VEC3;
 * immagini esterne citate dalle `baseColorTexture` esistenti accanto al file (quelle che il
 * loader PNG decodifica); modello che entra nel banco texture della scena. Un'immagine
 * non-baseColor mancante è solo un `WARN`: il runtime non la legge.
 *
 * Il JSON è quello del runtime (`gmb_json_parse`, §0bis: un solo parser), non una seconda copia.
 *
 * Uso:  gltfdump FILE [--check] [--quiet]
 *       gltfdump --selftest DIR      (scrive un GLB minimo in DIR e lo ispeziona)
 * Exit: 0 = OK/nessun problema · 1 = `--check` ha trovato un problema bloccante ·
 *       2 = uso o I/O (file illeggibile).
 */
#include "gmb_runtime.h"
#include "gmb_3d.h"   /* GMB_3D_SCENE_TEXTURE_SLOTS: il banco texture della scena */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_quiet = 0;
static int g_problems = 0;

static void say(const char* fmt, ...)
{
    if (g_quiet) return;
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
}

/* Un problema che il runtime NON saprebbe caricare: si conta e, fuori da --quiet, si dice. */
static void problem(const char* fmt, ...)
{
    char msg[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);
    g_problems++;
    printf("FAIL %s\n", msg);
}

/* Avviso non bloccante: il runtime caricherebbe comunque il file. */
static void warnmsg(const char* fmt, ...)
{
    char msg[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);
    printf("WARN %s\n", msg);
}

static unsigned rd_u32(const unsigned char* p)
{
    return (unsigned)p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24);
}

static unsigned char* slurp(const char* path, size_t* len)
{
    FILE* f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0) { fclose(f); return NULL; }
    unsigned char* buf = (unsigned char*)malloc((size_t)sz);
    if (!buf) { fclose(f); return NULL; }
    size_t n = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    if (n != (size_t)sz) { free(buf); return NULL; }
    *len = n;
    return buf;
}

static double num_member(gmb_val_t obj, const char* key, double dflt)
{
    gmb_val_t v = gmb_val_dict_get(obj, key);
    if (v.kind == GMB_TYPE_NIL) return dflt;
    return gmb_val_to_double(v);
}

/* Materiali e slot texture (P8/GLTF-MULTI). `SCENE LOAD` assegna uno slot del banco a
 * ogni IMMAGINE distinta citata da una `baseColorTexture` (deduplica per `images[].source`:
 * due materiali sullo stesso PNG condividono lo slot) e uno in più alla palette quando il
 * modello mescola materiali con e senza texture. Un modello che ne chiede più di
 * GMB_3D_SCENE_TEXTURE_SLOTS non entra MAI: questa riga lo dice senza eseguirlo, così il
 * gate degli asset lo vede prima del runtime. Le immagini ESTERNE citate da una
 * baseColorTexture devono esistere accanto al modello (il loader le decodifica); le altre
 * (normal/occlusion) il runtime non le legge, quindi al massimo un WARN. */
static void inspect_materials(gmb_val_t root, const char* dir)
{
    gmb_val_t materials = gmb_val_dict_get(root, "materials");
    gmb_val_t images = gmb_val_dict_get(root, "images");
    gmb_val_t texs = gmb_val_dict_get(root, "textures");
    const int nmat = (int)gmb_val_length(materials);
    const int nimg = (int)gmb_val_length(images);
    const int ntex = (int)gmb_val_length(texs);
    say("materials=%d textures=%d images=%d\n", nmat, ntex, nimg);
    /* Senza materiali il modello non consuma slot, ma la riga `SLOTS` si stampa lo stesso:
     * il gate la legge come «questo modello ne chiede zero» invece di un valore ignoto. */

    unsigned char* seen = nimg > 0 ? (unsigned char*)calloc((size_t)nimg, 1u) : NULL;
    unsigned char* colored = nimg > 0 ? (unsigned char*)calloc((size_t)nimg, 1u) : NULL;
    if (nimg > 0 && (seen == NULL || colored == NULL))
    {
        free(seen); free(colored);
        problem("memoria esaurita per %d immagini", nimg);
        return;
    }

    int slots = 0, untextured = 0;
    for (int i = 0; i < nmat; i++)
    {
        gmb_val_t mat = gmb_val_index(materials, gmb_make_val_int(i));
        gmb_val_t pbr = gmb_val_dict_get(mat, "pbrMetallicRoughness");
        gmb_val_t bt = gmb_val_dict_get(pbr, "baseColorTexture");
        int ti = (int)num_member(bt, "index", -1);
        if (ti < 0 || ti >= ntex) { untextured++; continue; }
        gmb_val_t tx = gmb_val_index(texs, gmb_make_val_int(ti));
        int src = (int)num_member(tx, "source", -1);
        if (src < 0 || src >= nimg)
        {
            problem("materials[%d] -> textures[%d] senza immagine valida (source=%d)", i, ti, src);
            untextured++;
            continue;
        }
        if (seen[src]) continue;
        seen[src] = 1;
        if (colored) colored[src] = 1;
        slots++;
    }
    const int palette = (untextured > 0 && nmat > 1) ? 1 : 0;
    const int need = slots + palette;
    say("SLOTS %d palette=%d totale=%d su %d (immagini baseColor distinte + palette)\n",
        slots, palette, need, GMB_3D_SCENE_TEXTURE_SLOTS);
    if (need > GMB_3D_SCENE_TEXTURE_SLOTS)
        problem("servono %d slot texture su %d: SCENE LOAD rifiuterebbe il modello",
                need, GMB_3D_SCENE_TEXTURE_SLOTS);

    /* P8/TEX-SHARE: identità di condivisione delle immagini baseColor, una riga per
     * immagine usata. Il gate la usa per capire che due LOAD dello stesso modello (o di
     * modelli che puntano allo stesso PNG) non costano slot nuovi: senza questa riga
     * il conto per scena sarebbe la somma dei modelli, non quello vero del runtime.
     * Le immagini DENTRO il documento non hanno un file da condividere. */
    for (int i = 0; i < nimg; i++)
    {
        if (colored == NULL || !colored[i]) continue;
        gmb_val_t im = gmb_val_index(images, gmb_make_val_int(i));
        gmb_val_t uri = gmb_val_dict_get(im, "uri");
        if (uri.kind == GMB_TYPE_STRING && strncmp(uri.v_string.data, "data:", 5) != 0)
            say("IMG %s\n", uri.v_string.data);
        else
            say("IMG embedded:%d\n", i);
    }

    /* Immagini esterne: `uri` relativa alla cartella del modello. Quelle incorporate
     * (BIN del GLB in un bufferView, oppure `data:`) non hanno un file da controllare. */
    for (int i = 0; i < nimg; i++)
    {
        gmb_val_t im = gmb_val_index(images, gmb_make_val_int(i));
        gmb_val_t uri = gmb_val_dict_get(im, "uri");
        if (uri.kind != GMB_TYPE_STRING) continue;
        if (strncmp(uri.v_string.data, "data:", 5) == 0) continue;
        char path[1024];
        if (strcmp(dir, ".") == 0) snprintf(path, sizeof(path), "%s", uri.v_string.data);
        else snprintf(path, sizeof(path), "%s/%s", dir, uri.v_string.data);
        FILE* f = fopen(path, "rb");
        if (f != NULL) { fclose(f); continue; }
        if (colored != NULL && colored[i])
            problem("images[%d] %.80s: file assente (è la baseColorTexture che il loader decodifica)",
                    i, uri.v_string.data);
        else
            warnmsg("images[%d] %.80s: file assente (immagine non baseColor: il runtime non la legge)",
                    i, uri.v_string.data);
    }
    free(seen);
    free(colored);
}

/* Ispeziona un documento già parsato; `bin_len` è il BIN del GLB (0 per un .gltf) e `path`
 * serve a cercare le immagini esterne accanto al modello, come fa `SCENE LOAD`. */
static void inspect(gmb_val_t root, size_t bin_len, const char* path)
{
    gmb_val_t asset = gmb_val_dict_get(root, "asset");
    gmb_val_t av = gmb_val_dict_get(asset, "version");
    say("asset.version = %s\n", av.kind == GMB_TYPE_STRING ? av.v_string.data : "(manca)");
    if (av.kind != GMB_TYPE_STRING || strcmp(av.v_string.data, "2.0") != 0)
        problem("asset.version non è \"2.0\"");

    gmb_val_t scenes = gmb_val_dict_get(root, "scenes");
    gmb_val_t nodes = gmb_val_dict_get(root, "nodes");
    gmb_val_t meshes = gmb_val_dict_get(root, "meshes");
    gmb_val_t accessors = gmb_val_dict_get(root, "accessors");
    gmb_val_t views = gmb_val_dict_get(root, "bufferViews");
    gmb_val_t buffers = gmb_val_dict_get(root, "buffers");
    say("scenes=%d nodes=%d meshes=%d accessors=%d bufferViews=%d buffers=%d bin=%zu byte\n",
        (int)gmb_val_length(scenes), (int)gmb_val_length(nodes), (int)gmb_val_length(meshes),
        (int)gmb_val_length(accessors), (int)gmb_val_length(views),
        (int)gmb_val_length(buffers), bin_len);

    /* Buffer: il runtime segue `data:` base64 e i file affiancati (come cgltf). */
    for (int i = 0; i < (int)gmb_val_length(buffers); i++)
    {
        gmb_val_t b = gmb_val_index(buffers, gmb_make_val_int(i));
        gmb_val_t uri = gmb_val_dict_get(b, "uri");
        if (uri.kind == GMB_TYPE_STRING)
            say("buffers[%d]: uri=%.60s\n", i, uri.v_string.data);
    }

    /* Accessor dentro il bufferView, bufferView dentro il buffer. */
    for (int i = 0; i < (int)gmb_val_length(accessors); i++)
    {
        gmb_val_t a = gmb_val_index(accessors, gmb_make_val_int(i));
        int bvi = (int)num_member(a, "bufferView", -1);
        int count = (int)num_member(a, "count", 0);
        int type = (int)num_member(a, "componentType", 0);
        int cs = type == 5120 || type == 5121 ? 1 : type == 5122 || type == 5123 ? 2
               : type == 5125 || type == 5126 ? 4 : 0;
        gmb_val_t tv = gmb_val_dict_get(a, "type");
        const char* t = tv.kind == GMB_TYPE_STRING ? tv.v_string.data : "";
        int comps = strcmp(t, "SCALAR") == 0 ? 1 : strcmp(t, "VEC2") == 0 ? 2
                  : strcmp(t, "VEC3") == 0 ? 3 : strcmp(t, "VEC4") == 0 ? 4
                  : strcmp(t, "MAT2") == 0 ? 4 : strcmp(t, "MAT3") == 0 ? 9
                  : strcmp(t, "MAT4") == 0 ? 16 : 0;
        if (bvi < 0) { problem("accessors[%d] senza bufferView (dati sparsi)", i); continue; }
        if (cs == 0 || comps == 0 || count <= 0) { problem("accessors[%d] non valido", i); continue; }
        if (bvi >= (int)gmb_val_length(views)) { problem("accessors[%d] punta al bufferView %d inesistente", i, bvi); continue; }
        gmb_val_t bv = gmb_val_index(views, gmb_make_val_int(bvi));
        double bo = num_member(bv, "byteOffset", 0.0);
        double bl = num_member(bv, "byteLength", 0.0);
        double stride = num_member(bv, "byteStride", 0.0);
        if (stride <= 0.0) stride = comps * cs;
        double ao = num_member(a, "byteOffset", 0.0);
        if (bo + ao + (double)(count - 1) * stride + (double)(comps * cs) > bo + bl + 1e-9)
            problem("accessors[%d] esce dal bufferView %d (%.0f byte)", i, bvi, bl);
        if (bin_len > 0 && bo + bl > (double)bin_len + 1e-9)
            problem("bufferViews[%d] esce dal BIN (%.0f su %zu byte)", bvi, bl, bin_len);
    }

    /* Primitive: quelle che il runtime sa caricare. */
    for (int m = 0; m < (int)gmb_val_length(meshes); m++)
    {
        gmb_val_t mesh = gmb_val_index(meshes, gmb_make_val_int(m));
        gmb_val_t prims = gmb_val_dict_get(mesh, "primitives");
        for (int p = 0; p < (int)gmb_val_length(prims); p++)
        {
            gmb_val_t prim = gmb_val_index(prims, gmb_make_val_int(p));
            int mode = (int)num_member(prim, "mode", 4.0);
            gmb_val_t attrs = gmb_val_dict_get(prim, "attributes");
            int pos = (int)num_member(attrs, "POSITION", -1);
            int nrm = (int)num_member(attrs, "NORMAL", -1);
            int uv = (int)num_member(attrs, "TEXCOORD_0", -1);
            int idx = (int)num_member(prim, "indices", -1);
            const char* uv_s = uv >= 0 ? "sì" : "no";
            const char* nrm_s = nrm >= 0 ? "sì" : "no";
            say("meshes[%d].primitives[%d]: mode=%d POSITION=%d normal=%s uv=%s indices=%d",
                m, p, mode, pos, nrm_s, uv_s, idx);
            if (mode < 4 || mode > 6)
                problem("meshes[%d].primitives[%d] mode=%d (il runtime carica 4 triangoli, 5 strip, 6 fan)", m, p, mode);
            if (pos < 0) problem("meshes[%d].primitives[%d] senza POSITION", m, p);
            else
            {
                gmb_val_t a = gmb_val_index(accessors, gmb_make_val_int(pos));
                say(" vertici=%d", (int)num_member(a, "count", 0));
            }
            if (idx >= 0)
            {
                gmb_val_t a = gmb_val_index(accessors, gmb_make_val_int(idx));
                int ic = (int)num_member(a, "count", 0);
                say(" triangoli=%d", mode == 4 ? ic / 3 : (ic >= 3 ? ic - 2 : 0));
                if (mode == 4 && ic % 3 != 0) problem("meshes[%d].primitives[%d] indices con %d elementi (non multiplo di 3)", m, p, ic);
            }
            else say(" (senza indici: vertici in terne)");
            say("\n");
        }
    }
    if (gmb_val_length(meshes) == 0) problem("nessuna mesh");

    char dir[1024];
    const char* slash = strrchr(path, '/');
    if (slash != NULL)
    {
        size_t n = (size_t)(slash - path);
        if (n >= sizeof(dir)) n = sizeof(dir) - 1;
        memcpy(dir, path, n);
        dir[n] = '\0';
    }
    else snprintf(dir, sizeof(dir), ".");
    inspect_materials(root, dir);
}

/* GLB minimo di prova: un quad, un nodo, mode 4. Scritto in `dir` (mai nel repo). */
static int write_selftest_glb(const char* dir, char* out, size_t cap)
{
    static const float pos[4][3] = { { -1, -1, 0 }, { 1, -1, 0 }, { 1, 1, 0 }, { -1, 1, 0 } };
    static const unsigned short idx[6] = { 0, 1, 2, 0, 2, 3 };
    unsigned char bin[64];
    memset(bin, 0, sizeof(bin));
    memcpy(bin, pos, sizeof(pos));
    memcpy(bin + 48, idx, sizeof(idx));

    const char* js =
        "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[0]}],"
        "\"nodes\":[{\"mesh\":0}],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},"
        "\"indices\":1,\"mode\":4}]}],"
        "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":4,\"type\":\"VEC3\"},"
        "{\"bufferView\":1,\"componentType\":5123,\"count\":6,\"type\":\"SCALAR\"}],"
        "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":48},"
        "{\"buffer\":0,\"byteOffset\":48,\"byteLength\":12}],"
        "\"buffers\":[{\"byteLength\":60}]}";
    size_t jlen = strlen(js);
    size_t jpad = (4u - (jlen & 3u)) & 3u;
    size_t total = 12 + 8 + jlen + jpad + 8 + 64;
    unsigned char* buf = (unsigned char*)calloc(1, total);
    if (!buf) return -1;
    memcpy(buf, "glTF", 4);
    buf[4] = 2;
    unsigned v;
    v = (unsigned)total; memcpy(buf + 8, &v, 4);
    v = (unsigned)(jlen + jpad); memcpy(buf + 12, &v, 4);
    v = 0x4E4F534Au; memcpy(buf + 16, &v, 4);
    memcpy(buf + 20, js, jlen);
    size_t at = 20 + jlen + jpad;
    v = 64u; memcpy(buf + at, &v, 4);
    v = 0x004E4942u; memcpy(buf + at + 4, &v, 4);
    memcpy(buf + at + 8, bin, 64);

    snprintf(out, cap, "%s/gltfdump_selftest.glb", dir);
    FILE* f = fopen(out, "wb");
    if (!f) { free(buf); return -1; }
    size_t n = fwrite(buf, 1, total, f);
    fclose(f);
    free(buf);
    return n == total ? 0 : -1;
}

static int dump_file(const char* path, int check)
{
    size_t len = 0;
    unsigned char* buf = slurp(path, &len);
    if (!buf) { printf("FAIL %s: file non leggibile\n", path); return 2; }

    char* text = NULL;
    size_t bin_len = 0;
    if (len >= 4 && memcmp(buf, "glTF", 4) == 0)
    {
        if (len < 12) { printf("FAIL %s: GLB troncato\n", path); free(buf); return 1; }
        unsigned ver = rd_u32(buf + 4), total = rd_u32(buf + 8);
        say("%s: GLB v%u, %u byte\n", path, ver, total);
        if (check && ver != 2) problem("GLB versione %u (il runtime legge solo 2)", ver);
        if (total > len) problem("GLB dichiara %u byte ma ne ha %zu", total, len);
        const unsigned char* js = NULL; size_t jl = 0;
        const unsigned char* bin = NULL; size_t bl = 0;
        size_t at = 12;
        while (at + 8 <= total && at + 8 <= len)
        {
            unsigned clen = rd_u32(buf + at), ctype = rd_u32(buf + at + 4);
            at += 8;
            if (clen > len - at) break;
            if (ctype == 0x4E4F534Au) { js = buf + at; jl = clen; }
            else if (ctype == 0x004E4942u) { bin = buf + at; bl = clen; }
            at += clen + ((4u - (clen & 3u)) & 3u);
        }
        if (!js) { printf("FAIL %s: GLB senza chunk JSON\n", path); free(buf); return 1; }
        (void)bin; bin_len = bl;
        text = (char*)malloc(jl + 1);
        if (!text) { free(buf); return 2; }
        memcpy(text, js, jl);
        text[jl] = '\0';
    }
    else
    {
        text = (char*)malloc(len + 1);
        if (!text) { free(buf); return 2; }
        memcpy(text, buf, len);
        text[len] = '\0';
    }
    free(buf);

    gmb_val_t root = gmb_json_parse(text);
    free(text);
    if (root.kind != GMB_TYPE_OBJECT)
    {
        gmb_val_release(root);
        printf("FAIL %s: JSON non valido (oggetto atteso)\n", path);
        return 1;
    }
    inspect(root, bin_len, path);
    gmb_val_release(root);
    return g_problems == 0 ? 0 : 1;
}

int main(int argc, char** argv)
{
    const char* file = NULL;
    const char* dir = NULL;
    int check = 0;
    for (int i = 1; i < argc; i++)
    {
        if (!strcmp(argv[i], "--check")) check = 1;
        else if (!strcmp(argv[i], "--quiet")) g_quiet = 1;
        else if (!strcmp(argv[i], "--selftest") && i + 1 < argc) dir = argv[++i];
        else if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h"))
        {
            printf("uso: gltfdump FILE [--check] [--quiet]\n"
                   "     gltfdump --selftest DIR\n"
                   "  --check    fallisce (exit 1) se il documento non è caricabile dal runtime\n"
                   "             (accessor, mode, immagini baseColor esistenti, slot texture ≤ 8)\n"
                   "  --selftest scrive un GLB minimo in DIR e lo ispeziona: prova del parser\n");
            return 0;
        }
        else file = argv[i];
    }

    if (dir)
    {
        char path[512];
        if (write_selftest_glb(dir, path, sizeof(path)) != 0)
        {
            printf("FAIL gltfdump --selftest: %s non scrivibile\n", dir);
            return 2;
        }
        g_quiet = 1;
        int rc = dump_file(path, 1);
        remove(path);
        if (rc == 0) printf("GLT-OK selftest\n");
        return rc;
    }
    if (!file) { printf("gltfdump: manca il file (--help)\n"); return 2; }
    int rc = dump_file(file, check || 1);   /* le violazioni si segnalano sempre; --check decide l'exit */
    if (rc == 0) printf("GLT-OK %s\n", file);
    return rc;
}
