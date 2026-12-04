/*
 * gl_bridge.c - OpenGL 3.2 Core & OpenGL ES 3.2 proc dispatch, GLSL 150 -> ESSL 320 es
 * fast translator, and desktop-GL -> GLES 3.2 compatibility layer for Outlast.
 */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "ol.h"
#include <SDL.h>
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern int ol_gles_mode;

typedef struct { const char *name; ol_fn fn; } gl_thunk_t;
extern const gl_thunk_t gl_thunks[];
extern const unsigned gl_thunk_count;

int ol_glcheck = 0;

/* ---- GL constants ---- */
#define OL_GL_VENDOR                     0x1F00
#define OL_GL_RENDERER                   0x1F01
#define OL_GL_VERSION                    0x1F02
#define OL_GL_EXTENSIONS                 0x1F03
#define OL_GL_SHADING_LANGUAGE_VERSION   0x8B8C
#define OL_GL_NUM_EXTENSIONS             0x821D
#define OL_GL_SHADER_TYPE                0x8B4F
#define OL_GL_FRAGMENT_SHADER            0x8B30
#define OL_GL_COMPILE_STATUS             0x8B81
#define OL_GL_INFO_LOG_LENGTH            0x8B84

#define OL_GL_NONE                       0x0000
#define OL_GL_FRONT                      0x0404
#define OL_GL_BACK                       0x0405
#define OL_GL_FRONT_AND_BACK             0x0408
#define OL_GL_DRAW_FRAMEBUFFER_BINDING   0x8CA6
#define OL_GL_READ_FRAMEBUFFER_BINDING   0x8CAA
#define OL_GL_DRAW_FRAMEBUFFER           0x8CA9
#define OL_GL_READ_FRAMEBUFFER           0x8CA8
#define OL_GL_COLOR_ATTACHMENT0          0x8CE0
#define OL_GL_TEXTURE_INTERNAL_FORMAT    0x1003
#define OL_GL_TEXTURE_WIDTH              0x1000
#define OL_GL_TEXTURE_HEIGHT             0x1001
#define OL_GL_HALF_FLOAT_OES             0x8D61
#define OL_GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE 0x8CD0
#define OL_GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME 0x8CD1
#define OL_GL_RENDERBUFFER               0x8D41
#define OL_GL_TEXTURE                    0x1702
#define OL_GL_TEXTURE_2D                 0x0DE1
#define OL_GL_DEPTH_ATTACHMENT           0x8D00
#define OL_GL_RENDERBUFFER_WIDTH         0x8D42
#define OL_GL_RENDERBUFFER_HEIGHT        0x8D43
#define OL_GL_RENDERBUFFER_INTERNAL_FORMAT 0x8D44
#define OL_GL_BUFFER_SIZE                0x8764
#define OL_GL_READ_ONLY                  0x88B8
#define OL_GL_WRITE_ONLY                 0x88B9
#define OL_GL_READ_WRITE                 0x88BA
#define OL_GL_MAP_READ_BIT               0x0001
#define OL_GL_MAP_WRITE_BIT              0x0002

#define OL_GL_TEXTURE_CUBE_MAP_SEAMLESS  0x884F
#define OL_GL_FRAMEBUFFER_SRGB           0x8DB9
#define OL_GL_DEPTH_CLAMP                0x864F
#define OL_GL_MULTISAMPLE                0x809D
#define OL_GL_POLYGON_OFFSET_LINE        0x2A02
#define OL_GL_POLYGON_OFFSET_POINT       0x2A01
#define OL_GL_TEXTURE_LOD_BIAS           0x8501
#define OL_GL_TEXTURE_MAX_ANISOTROPY_EXT 0x84FE
#define OL_GL_SAMPLES_PASSED             0x8914
#define OL_GL_ANY_SAMPLES_PASSED         0x8C2F
#define OL_GL_PIXEL_UNPACK_BUFFER_BINDING 0x88EF

#define OL_GL_BYTE                       0x1400
#define OL_GL_UNSIGNED_BYTE              0x1401
#define OL_GL_UNSIGNED_SHORT             0x1403
#define OL_GL_UNSIGNED_INT_8_8_8_8_REV   0x8367
#define OL_GL_UNSIGNED_INT_24_8          0x84FA
#define OL_GL_HALF_FLOAT                 0x140B
#define OL_GL_FLOAT                      0x1406
#define OL_GL_RED                        0x1903
#define OL_GL_BLUE                       0x1905
#define OL_GL_TEXTURE_SWIZZLE_R          0x8E42
#define OL_GL_TEXTURE_SWIZZLE_B          0x8E44
#define OL_GL_TEXTURE_CUBE_MAP           0x8513
#define OL_GL_TEXTURE_CUBE_MAP_POS_X     0x8515
#define OL_GL_TEXTURE_CUBE_MAP_NEG_Z     0x851A
#define OL_GL_RG                         0x8227
#define OL_GL_RGB                        0x1907
#define OL_GL_RGBA                       0x1908
#define OL_GL_BGRA                       0x80E1
#define OL_GL_DEPTH_COMPONENT            0x1902
#define OL_GL_DEPTH_STENCIL              0x84F9
#define OL_GL_R8                         0x8229
#define OL_GL_RG8                        0x822B
#define OL_GL_RG8_SNORM                  0x8F95
#define OL_GL_R16                        0x822A
#define OL_GL_RG16                       0x822C
#define OL_GL_RGB8                       0x8051
#define OL_GL_RGBA8                      0x8058
#define OL_GL_RGB16                      0x8054
#define OL_GL_RGBA16                     0x805B
#define OL_GL_R16F                       0x822D
#define OL_GL_RG16F                      0x822F
#define OL_GL_RGBA16F                    0x881A
#define OL_GL_SRGB                       0x8C40
#define OL_GL_SRGB8                      0x8C41
#define OL_GL_SRGB_ALPHA                 0x8C42
#define OL_GL_SRGB8_ALPHA8               0x8C43
#define OL_GL_DEPTH_COMPONENT24          0x81A6
#define OL_GL_DEPTH24_STENCIL8           0x88F0

/* ---- GLES host capability probing & synthesized desktop-GL extension table ---- */
static int g_caps_inited = 0;
static int g_has_s3tc = 0;
static int g_has_srgb_write = 0;
static int g_has_aniso = 0;
static int g_has_depth_clamp = 0;
static int g_has_implicit_conv = 0;

static const char *g_gles_exts[64];
static int g_ngles_exts = 0;
static char g_gles_ext_str[4096];

static int has_host_ext(const char *exts, const char *needle)
{
    if (!exts || !needle) return 0;
    size_t nlen = strlen(needle);
    const char *p = exts;
    while ((p = strstr(p, needle)) != NULL) {
        if ((p == exts || p[-1] == ' ') && (p[nlen] == 0 || p[nlen] == ' ')) return 1;
        p += nlen;
    }
    return 0;
}

static void add_ext(const char *name)
{
    if (g_ngles_exts < 63) g_gles_exts[g_ngles_exts++] = name;
}

static void init_gles_caps(void)
{
    if (g_caps_inited || !ol_gles_mode) return;
    g_caps_inited = 1;
    typedef const uint8_t *(*PFN_gs)(uint32_t);
    PFN_gs gs = (PFN_gs)SDL_GL_GetProcAddress("glGetString");
    const char *exts = gs ? (const char *)gs(OL_GL_EXTENSIONS) : "";
    if (!exts) exts = "";

    g_has_s3tc = has_host_ext(exts, "GL_EXT_texture_compression_s3tc");
    g_has_srgb_write = has_host_ext(exts, "GL_EXT_sRGB_write_control");
    g_has_aniso = has_host_ext(exts, "GL_EXT_texture_filter_anisotropic");
    g_has_depth_clamp = has_host_ext(exts, "GL_EXT_depth_clamp");
    g_has_implicit_conv = has_host_ext(exts, "GL_EXT_shader_implicit_conversions");

    ol_log("[gles] caps: s3tc=%d srgb_write=%d aniso=%d depth_clamp=%d implicit_conv=%d",
           g_has_s3tc, g_has_srgb_write, g_has_aniso, g_has_depth_clamp, g_has_implicit_conv);

    /* Core GLES 3.2 capabilities exposed under the desktop-GL 3.2 extension names UE3 checks */
    add_ext("GL_ARB_framebuffer_object");
    add_ext("GL_EXT_framebuffer_object");
    add_ext("GL_EXT_framebuffer_blit");
    add_ext("GL_EXT_framebuffer_multisample");
    add_ext("GL_EXT_packed_depth_stencil");
    add_ext("GL_ARB_texture_float");
    add_ext("GL_ARB_half_float_pixel");
    add_ext("GL_ARB_depth_texture");
    add_ext("GL_ARB_draw_instanced");
    add_ext("GL_ARB_instanced_arrays");
    add_ext("GL_ARB_uniform_buffer_object");
    add_ext("GL_ARB_occlusion_query");
    add_ext("GL_ARB_occlusion_query2");
    add_ext("GL_ARB_map_buffer_range");
    add_ext("GL_ARB_texture_storage");
    add_ext("GL_ARB_copy_image");
    add_ext("GL_ARB_ES2_compatibility");
    add_ext("GL_ARB_ES3_compatibility");
    add_ext("GL_ARB_pixel_buffer_object");
    add_ext("GL_EXT_draw_buffers2");
    add_ext("GL_EXT_bgra");
    add_ext("GL_EXT_texture_sRGB");
    add_ext("GL_EXT_texture_sRGB_decode");
    if (g_has_s3tc) add_ext("GL_EXT_texture_compression_s3tc");
    if (g_has_aniso) add_ext("GL_EXT_texture_filter_anisotropic");

    g_gles_ext_str[0] = 0;
    size_t pos = 0;
    for (int i = 0; i < g_ngles_exts; i++) {
        int w = snprintf(g_gles_ext_str + pos, sizeof(g_gles_ext_str) - pos,
                         "%s%s", i ? " " : "", g_gles_exts[i]);
        if (w > 0 && pos + (size_t)w < sizeof(g_gles_ext_str)) pos += (size_t)w;
    }
}

void *gl_host_proc(const char *name)
{
    if (!name || !*name) return NULL;
    void *p = SDL_GL_GetProcAddress(name);
    if (p || !ol_gles_mode) return p;

    /* On GLES 3.2, resolve *ARB / *EXT desktop names to core GLES 3.2 or OES/EXT equivalents. */
    size_t n = strlen(name);
    char alt[160];
    if (n > 3 && n < sizeof(alt) - 4 &&
        (strcmp(name + n - 3, "ARB") == 0 || strcmp(name + n - 3, "EXT") == 0)) {
        memcpy(alt, name, n - 3);
        alt[n - 3] = 0;
        p = SDL_GL_GetProcAddress(alt);
        if (p) return p;
        memcpy(alt + n - 3, "OES", 4);
        p = SDL_GL_GetProcAddress(alt);
        if (p) return p;
    }
    if (n < sizeof(alt) - 4) {
        snprintf(alt, sizeof alt, "%sEXT", name);
        p = SDL_GL_GetProcAddress(alt);
        if (p) return p;
        snprintf(alt, sizeof alt, "%sOES", name);
        p = SDL_GL_GetProcAddress(alt);
        if (p) return p;
    }
    return NULL;
}

void gl_check(const char *n)
{
    static uint32_t (*ge)(void);
    static void (*gi)(uint32_t, int32_t *);
    static uint32_t (*cfs)(uint32_t);
    static const char *seen[256];
    static int ns;
    if (!ge) ge = (uint32_t (*)(void))gl_host_proc("glGetError");
    if (!ge) return;
    uint32_t e = ge();
    if (!e) return;
    for (int i = 0; i < ns; i++) if (seen[i] == n) return;
    if (ns < 256) seen[ns++] = n;
    if (e == 0x506) {
        if (!gi) gi = (void (*)(uint32_t, int32_t *))gl_host_proc("glGetIntegerv");
        if (!cfs) cfs = (uint32_t (*)(uint32_t))gl_host_proc("glCheckFramebufferStatus");
        typedef void (*PFN_gfap)(uint32_t, uint32_t, uint32_t, int32_t *);
        static PFN_gfap gfap;
        if (!gfap) gfap = (PFN_gfap)gl_host_proc("glGetFramebufferAttachmentParameteriv");
        int32_t dfbo = -1, rfbo = -1;
        uint32_t ds = 0, rs = 0;
        if (gi) { gi(OL_GL_DRAW_FRAMEBUFFER_BINDING, &dfbo); gi(OL_GL_READ_FRAMEBUFFER_BINDING, &rfbo); }
        if (cfs) { ds = cfs(OL_GL_DRAW_FRAMEBUFFER); rs = cfs(OL_GL_READ_FRAMEBUFFER); }
        int32_t ct = 0, cn = 0, dt = 0, dn = 0, rct = 0, rcn = 0;
        if (gfap && dfbo > 0) {
            gfap(OL_GL_DRAW_FRAMEBUFFER, OL_GL_COLOR_ATTACHMENT0, OL_GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE, &ct);
            if (ct) gfap(OL_GL_DRAW_FRAMEBUFFER, OL_GL_COLOR_ATTACHMENT0, OL_GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME, &cn);
            gfap(OL_GL_DRAW_FRAMEBUFFER, OL_GL_DEPTH_ATTACHMENT, OL_GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE, &dt);
            if (dt) gfap(OL_GL_DRAW_FRAMEBUFFER, OL_GL_DEPTH_ATTACHMENT, OL_GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME, &dn);
        }
        if (gfap && rfbo > 0) {
            gfap(OL_GL_READ_FRAMEBUFFER, OL_GL_COLOR_ATTACHMENT0, OL_GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE, &rct);
            if (rct) gfap(OL_GL_READ_FRAMEBUFFER, OL_GL_COLOR_ATTACHMENT0, OL_GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME, &rcn);
        }
        while (ge()) {}
        ol_log("[gl-err] %s -> 0x506 (tid=%ld ctx=%p draw_fbo=%d st=%#x col=%#x:%d dep=%#x:%d | read_fbo=%d st=%#x col=%#x:%d)",
               n, (long)gettid(), (void *)SDL_GL_GetCurrentContext(), dfbo, ds, ct, cn, dt, dn, rfbo, rs, rct, rcn);
        return;
    }
    ol_log("[gl-err] %s -> %#x", n, e);
}

static ol_fn find_gl_thunk(const char *name)
{
    int lo = 0, hi = (int)gl_thunk_count - 1;
    while (lo <= hi) {
        int m = (lo + hi) / 2;
        int r = strcmp(name, gl_thunks[m].name);
        if (r == 0) return gl_thunks[m].fn;
        if (r < 0) hi = m - 1;
        else lo = m + 1;
    }
    return NULL;
}

/* ---- Fast GLSL 150 -> ESSL 320 es shader translator (microseconds per shader) ---- */
typedef struct {
    char *data;
    size_t len, cap;
} sbuf_t;

static void sb_append(sbuf_t *b, const char *s, size_t n)
{
    if (b->len + n + 1 > b->cap) {
        size_t nc = b->cap ? b->cap * 2 : 4096;
        while (nc < b->len + n + 1) nc *= 2;
        b->data = realloc(b->data, nc);
        b->cap = nc;
    }
    memcpy(b->data + b->len, s, n);
    b->len += n;
    b->data[b->len] = 0;
}

static void sb_str(sbuf_t *b, const char *s) { sb_append(b, s, strlen(s)); }

static char *translate_glsl_to_essl320(const char *src, int is_frag)
{
    sbuf_t out = {0};
    sb_str(&out, "#version 320 es\n");
    sb_str(&out, "#ifdef GL_EXT_shader_implicit_conversions\n"
                 "#extension GL_EXT_shader_implicit_conversions : enable\n"
                 "#endif\n"
                 "precision highp float;\n"
                 "precision highp int;\n"
                 "precision highp sampler2D;\n"
                 "precision highp sampler3D;\n"
                 "precision highp samplerCube;\n"
                 "precision highp sampler2DShadow;\n"
                 "precision highp samplerCubeShadow;\n"
                 "precision highp sampler2DArray;\n");

    const char *p = src;
    int next_frag_loc = 0;
    while (*p) {
        const char *nl = strchr(p, '\n');
        size_t llen = nl ? (size_t)(nl - p) : strlen(p);
        const char *s = p;
        size_t slen = llen;
        while (slen > 0 && (*s == ' ' || *s == '\t')) { s++; slen--; }

        /* Skip original #version */
        if (slen >= 8 && strncmp(s, "#version", 8) == 0) {
            p = nl ? nl + 1 : p + llen;
            continue;
        }
        /* Skip desktop-only #extension directives */
        if (slen >= 10 && strncmp(s, "#extension", 10) == 0) {
            if (strstr(s, "GL_ARB_") || strstr(s, "GL_NV_") || strstr(s, "GL_EXT_gpu_shader4")) {
                p = nl ? nl + 1 : p + llen;
                continue;
            }
        }

        /* Add explicit layout(location = N) to fragment outputs (glBindFragDataLocation replacement) */
        if (is_frag && slen >= 8 && strncmp(s, "out ", 4) == 0 && !strstr(p, "layout")) {
            /* Match `out vec4 OutColor;` / `out vec4 OutColor0;` .. `OutColor7;` */
            const char *semi = memchr(s, ';', slen);
            if (semi && !memchr(s, '(', (size_t)(semi - s))) {
                int loc = next_frag_loc;
                const char *id_end = semi;
                while (id_end > s && (id_end[-1] == ' ' || id_end[-1] == '\t')) id_end--;
                if (id_end > s && id_end[-1] >= '0' && id_end[-1] <= '7') {
                    loc = id_end[-1] - '0';
                }
                next_frag_loc = loc + 1;
                char lbuf[48];
                snprintf(lbuf, sizeof lbuf, "layout(location = %d) ", loc);
                sb_str(&out, lbuf);
            }
        }

        /* Copy line, stripping `noperspective ` qualifier if present */
        const char *np = strstr(p, "noperspective ");
        if (np && (size_t)(np - p) < llen) {
            sb_append(&out, p, (size_t)(np - p));
            const char *after = np + 14;
            sb_append(&out, after, llen - (size_t)(after - p));
        } else {
            sb_append(&out, p, llen);
        }
        sb_append(&out, "\n", 1);
        p = nl ? nl + 1 : p + llen;
    }
    return out.data;
}

/* ---- Manual GL overrides ---- */
static void imp_glGetString(SeCpu *c)
{
    typedef const uint8_t *(*PFN_gs)(uint32_t);
    static PFN_gs p;
    if (!p) p = (PFN_gs)SDL_GL_GetProcAddress("glGetString");
    uint32_t name = AU(0);
    if (ol_gles_mode) {
        init_gles_caps();
        if (name == OL_GL_VERSION)                  RET((uint64_t)(uintptr_t)"3.2.0");
        if (name == OL_GL_SHADING_LANGUAGE_VERSION) RET((uint64_t)(uintptr_t)"1.50");
        if (name == OL_GL_EXTENSIONS)               RET((uint64_t)(uintptr_t)g_gles_ext_str);
    }
    const uint8_t *s = p ? p(name) : NULL;
    if (ol_trace) ol_log("[gl] glGetString(%#x) = %s", name, s ? (const char *)s : "(null)");
    RET((uint64_t)(uintptr_t)s);
}

static void imp_glGetStringi(SeCpu *c)
{
    typedef const uint8_t *(*PFN_gsi)(uint32_t, uint32_t);
    static PFN_gsi p;
    if (!p) p = (PFN_gsi)SDL_GL_GetProcAddress("glGetStringi");
    uint32_t name = AU(0), idx = AU(1);
    if (ol_gles_mode && name == OL_GL_EXTENSIONS) {
        init_gles_caps();
        if ((int)idx < g_ngles_exts) RET((uint64_t)(uintptr_t)g_gles_exts[idx]);
        RET(0);
    }
    const uint8_t *s = p ? p(name, idx) : NULL;
    RET((uint64_t)(uintptr_t)s);
}

static void imp_glGetIntegerv(SeCpu *c)
{
    typedef void (*PFN_gi)(uint32_t, int32_t *);
    static PFN_gi p;
    if (!p) p = (PFN_gi)SDL_GL_GetProcAddress("glGetIntegerv");
    uint32_t pname = AU(0);
    int32_t *out = (int32_t *)AP(1);
    if (ol_gles_mode && pname == OL_GL_NUM_EXTENSIONS && out) {
        init_gles_caps();
        *out = g_ngles_exts;
        RETV();
    }
    if (p) p(pname, out);
    RETV();
}

static void imp_glShaderSource(SeCpu *c)
{
    typedef void (*PFN_ss)(uint32_t, int32_t, const char *const *, const int32_t *);
    typedef void (*PFN_gsiv)(uint32_t, uint32_t, int32_t *);
    static PFN_ss p;
    static PFN_gsiv gsiv;
    if (!p) p = (PFN_ss)SDL_GL_GetProcAddress("glShaderSource");
    if (!gsiv) gsiv = (PFN_gsiv)SDL_GL_GetProcAddress("glGetShaderiv");
    uint32_t sh = AU(0);
    int32_t count = AI(1);
    const char *const *strs = (const char *const *)AP(2);
    const int32_t *lens = (const int32_t *)AP(3);

    if (ol_gles_mode && p && strs && count > 0) {
        /* Concatenate input strings, then translate #version 150 -> #version 320 es */
        size_t total = 0;
        for (int i = 0; i < count; i++) {
            if (!strs[i]) continue;
            total += (lens && lens[i] >= 0) ? (size_t)lens[i] : strlen(strs[i]);
        }
        char *joined = malloc(total + 1);
        size_t off = 0;
        for (int i = 0; i < count; i++) {
            if (!strs[i]) continue;
            size_t l = (lens && lens[i] >= 0) ? (size_t)lens[i] : strlen(strs[i]);
            memcpy(joined + off, strs[i], l);
            off += l;
        }
        joined[off] = 0;
        int32_t stype = 0;
        if (gsiv) gsiv(sh, OL_GL_SHADER_TYPE, &stype);
        char *essl = translate_glsl_to_essl320(joined, stype == OL_GL_FRAGMENT_SHADER);
        const char *es_ptr = essl;
        p(sh, 1, &es_ptr, NULL);
        free(essl);
        free(joined);
        if (ol_glcheck) gl_check("glShaderSource");
        RETV();
    }

    if (p) p(sh, count, strs, lens);
    if (ol_glcheck) gl_check("glShaderSource");
    RETV();
}

static void imp_glCompileShader(SeCpu *c)
{
    typedef void (*PFN_cs)(uint32_t);
    typedef void (*PFN_gsiv)(uint32_t, uint32_t, int32_t *);
    typedef void (*PFN_gsil)(uint32_t, int32_t, int32_t *, char *);
    static PFN_cs p;
    static PFN_gsiv gsiv;
    static PFN_gsil gsil;
    static int n_fail = 0;
    if (!p) p = (PFN_cs)SDL_GL_GetProcAddress("glCompileShader");
    uint32_t sh = AU(0);
    if (p) p(sh);
    if (ol_gles_mode && n_fail < 12) {
        if (!gsiv) gsiv = (PFN_gsiv)SDL_GL_GetProcAddress("glGetShaderiv");
        if (!gsil) gsil = (PFN_gsil)SDL_GL_GetProcAddress("glGetShaderInfoLog");
        int32_t ok = 1;
        if (gsiv) gsiv(sh, OL_GL_COMPILE_STATUS, &ok);
        if (!ok) {
            n_fail++;
            char logbuf[1024] = {0};
            if (gsil) gsil(sh, (int32_t)sizeof(logbuf) - 1, NULL, logbuf);
            ol_log("[gles] shader %u compile failed (#%d): %s", sh, n_fail, logbuf);
        }
    }
    RETV();
}

static void imp_glDrawBuffer(SeCpu *c)
{
    uint32_t mode = AU(0);
    if (ol_gles_mode) {
        typedef void (*PFN_dbs)(int32_t, const uint32_t *);
        typedef void (*PFN_gi)(uint32_t, int32_t *);
        static PFN_dbs dbs;
        static PFN_gi gi;
        if (!dbs) dbs = (PFN_dbs)SDL_GL_GetProcAddress("glDrawBuffers");
        if (!gi) gi = (PFN_gi)SDL_GL_GetProcAddress("glGetIntegerv");
        int32_t fbo = 0;
        if (gi) gi(OL_GL_DRAW_FRAMEBUFFER_BINDING, &fbo);
        if (fbo == 0 && (mode == OL_GL_FRONT || mode == OL_GL_FRONT_AND_BACK)) mode = OL_GL_BACK;
        if (dbs) dbs(1, &mode);
        RETV();
    }
    typedef void (*PFN_db)(uint32_t);
    static PFN_db p;
    if (!p) p = (PFN_db)SDL_GL_GetProcAddress("glDrawBuffer");
    if (p) p(mode);
    RETV();
}

static void imp_glClearDepth(SeCpu *c)
{
    double d = AD(0);
    if (ol_gles_mode) {
        typedef void (*PFN_cdf)(float);
        static PFN_cdf p;
        if (!p) p = (PFN_cdf)SDL_GL_GetProcAddress("glClearDepthf");
        if (p) p((float)d);
        RETV();
    }
    typedef void (*PFN_cd)(double);
    static PFN_cd p;
    if (!p) p = (PFN_cd)SDL_GL_GetProcAddress("glClearDepth");
    if (p) p(d);
    RETV();
}

static void imp_glDepthRange(SeCpu *c)
{
    double zn = AD(0), zf = AD(1);
    if (ol_gles_mode) {
        typedef void (*PFN_drf)(float, float);
        static PFN_drf p;
        if (!p) p = (PFN_drf)SDL_GL_GetProcAddress("glDepthRangef");
        if (p) p((float)zn, (float)zf);
        RETV();
    }
    typedef void (*PFN_dr)(double, double);
    static PFN_dr p;
    if (!p) p = (PFN_dr)SDL_GL_GetProcAddress("glDepthRange");
    if (p) p(zn, zf);
    RETV();
}

static void imp_glMapBuffer(SeCpu *c)
{
    uint32_t target = AU(0), access = AU(1);
    if (ol_gles_mode) {
        typedef void (*PFN_gbp)(uint32_t, uint32_t, int32_t *);
        typedef void *(*PFN_mbr)(uint32_t, intptr_t, intptr_t, uint32_t);
        static PFN_gbp gbp;
        static PFN_mbr mbr;
        if (!gbp) gbp = (PFN_gbp)SDL_GL_GetProcAddress("glGetBufferParameteriv");
        if (!mbr) mbr = (PFN_mbr)SDL_GL_GetProcAddress("glMapBufferRange");
        int32_t sz = 0;
        if (gbp) gbp(target, OL_GL_BUFFER_SIZE, &sz);
        uint32_t bits = 0;
        if (access == OL_GL_READ_ONLY) bits = OL_GL_MAP_READ_BIT;
        else if (access == OL_GL_WRITE_ONLY) bits = OL_GL_MAP_WRITE_BIT;
        else bits = OL_GL_MAP_READ_BIT | OL_GL_MAP_WRITE_BIT;
        void *ptr = (mbr && sz > 0) ? mbr(target, 0, (intptr_t)sz, bits) : NULL;
        RET((uint64_t)(uintptr_t)ptr);
    }
    typedef void *(*PFN_mb)(uint32_t, uint32_t);
    static PFN_mb p;
    if (!p) p = (PFN_mb)SDL_GL_GetProcAddress("glMapBuffer");
    RET((uint64_t)(uintptr_t)(p ? p(target, access) : NULL));
}

static void imp_glEnable(SeCpu *c)
{
    typedef void (*PFN_en)(uint32_t);
    static PFN_en p;
    if (!p) p = (PFN_en)SDL_GL_GetProcAddress("glEnable");
    uint32_t cap = AU(0);
    if (ol_gles_mode) {
        init_gles_caps();
        if (cap == OL_GL_TEXTURE_CUBE_MAP_SEAMLESS || cap == OL_GL_MULTISAMPLE ||
            cap == OL_GL_POLYGON_OFFSET_LINE || cap == OL_GL_POLYGON_OFFSET_POINT) RETV();
        if (cap == OL_GL_FRAMEBUFFER_SRGB && !g_has_srgb_write) RETV();
        if (cap == OL_GL_DEPTH_CLAMP && !g_has_depth_clamp) RETV();
    }
    if (p) p(cap);
    if (ol_glcheck) {
        typedef uint32_t (*PFN_ge)(void);
        static PFN_ge ge;
        if (!ge) ge = (PFN_ge)SDL_GL_GetProcAddress("glGetError");
        uint32_t e = ge ? ge() : 0;
        if (e) ol_log("[gl-err] glEnable(%#x) -> %#x", cap, e);
    }
    RETV();
}

static void imp_glDisable(SeCpu *c)
{
    typedef void (*PFN_di)(uint32_t);
    static PFN_di p;
    if (!p) p = (PFN_di)SDL_GL_GetProcAddress("glDisable");
    uint32_t cap = AU(0);
    if (ol_gles_mode) {
        init_gles_caps();
        if (cap == OL_GL_TEXTURE_CUBE_MAP_SEAMLESS || cap == OL_GL_MULTISAMPLE ||
            cap == OL_GL_POLYGON_OFFSET_LINE || cap == OL_GL_POLYGON_OFFSET_POINT) RETV();
        if (cap == OL_GL_FRAMEBUFFER_SRGB && !g_has_srgb_write) RETV();
        if (cap == OL_GL_DEPTH_CLAMP && !g_has_depth_clamp) RETV();
    }
    if (p) p(cap);
    if (ol_glcheck) {
        typedef uint32_t (*PFN_ge)(void);
        static PFN_ge ge;
        if (!ge) ge = (PFN_ge)SDL_GL_GetProcAddress("glGetError");
        uint32_t e = ge ? ge() : 0;
        if (e) ol_log("[gl-err] glDisable(%#x) -> %#x", cap, e);
    }
    RETV();
}

static void imp_glBeginQuery(SeCpu *c)
{
    typedef void (*PFN_bq)(uint32_t, uint32_t);
    static PFN_bq p;
    if (!p) p = (PFN_bq)gl_host_proc("glBeginQuery");
    uint32_t target = AU(0), id = AU(1);
    if (ol_gles_mode && target == OL_GL_SAMPLES_PASSED) target = OL_GL_ANY_SAMPLES_PASSED;
    if (p) p(target, id);
    if (ol_glcheck) gl_check("glBeginQuery");
    RETV();
}

static void imp_glEndQuery(SeCpu *c)
{
    typedef void (*PFN_eq)(uint32_t);
    static PFN_eq p;
    if (!p) p = (PFN_eq)gl_host_proc("glEndQuery");
    uint32_t target = AU(0);
    if (ol_gles_mode && target == OL_GL_SAMPLES_PASSED) target = OL_GL_ANY_SAMPLES_PASSED;
    if (p) p(target);
    if (ol_glcheck) gl_check("glEndQuery");
    RETV();
}

static void imp_glDrawBuffers(SeCpu *c)
{
    typedef void (*PFN_dbs)(int32_t, const uint32_t *);
    typedef void (*PFN_gi)(uint32_t, int32_t *);
    static PFN_dbs p;
    static PFN_gi gi;
    if (!p) p = (PFN_dbs)SDL_GL_GetProcAddress("glDrawBuffers");
    int32_t n = AI(0);
    const uint32_t *bufs = (const uint32_t *)AP(1);
    int32_t fbo = 0;
    if (ol_gles_mode && p && bufs && n > 0 && n <= 16) {
        if (!gi) gi = (PFN_gi)SDL_GL_GetProcAddress("glGetIntegerv");
        if (gi) gi(OL_GL_DRAW_FRAMEBUFFER_BINDING, &fbo);
        if (fbo == 0) {
            uint32_t b0 = bufs[0];
            if (b0 == OL_GL_FRONT || b0 == OL_GL_FRONT_AND_BACK || (b0 >= 0x8CE0 && b0 <= 0x8CEF)) b0 = OL_GL_BACK;
            p(1, &b0);
            if (ol_glcheck) gl_check("glDrawBuffers");
            RETV();
        }
        /* In GLES 3.2, bufs[k] must be GL_NONE or GL_COLOR_ATTACHMENT0 + k.
         * Place each COLOR_ATTACHMENTk at index k (matching layout(location = k) in ESSL 320). */
        uint32_t mapped[16];
        for (int i = 0; i < 16; i++) mapped[i] = OL_GL_NONE;
        int max_n = 0;
        for (int32_t i = 0; i < n; i++) {
            uint32_t b = bufs[i];
            if (b == OL_GL_FRONT || b == OL_GL_BACK || b == OL_GL_FRONT_AND_BACK) {
                b = OL_GL_COLOR_ATTACHMENT0 + (uint32_t)i;
            }
            if (b >= OL_GL_COLOR_ATTACHMENT0 && b < OL_GL_COLOR_ATTACHMENT0 + 16) {
                int slot = (int)(b - OL_GL_COLOR_ATTACHMENT0);
                mapped[slot] = b;
                if (slot + 1 > max_n) max_n = slot + 1;
            }
        }
        if (max_n == 0) {
            uint32_t none = OL_GL_NONE;
            p(1, &none);
        } else {
            p(max_n, mapped);
        }
        if (ol_glcheck) {
            typedef uint32_t (*PFN_ge)(void);
            static PFN_ge ge;
            if (!ge) ge = (PFN_ge)SDL_GL_GetProcAddress("glGetError");
            uint32_t e = ge ? ge() : 0;
            if (e) ol_log("[gl-err] glDrawBuffers(fbo=%d n=%d b0=%#x b1=%#x) -> %#x",
                          fbo, n, bufs[0], n > 1 ? bufs[1] : 0u, e);
        }
        RETV();
    }
    if (p) p(n, bufs);
    if (ol_glcheck) gl_check("glDrawBuffers");
    RETV();
}

static void imp_glTexParameterf(SeCpu *c)
{
    typedef void (*PFN_tpf)(uint32_t, uint32_t, float);
    static PFN_tpf p;
    if (!p) p = (PFN_tpf)SDL_GL_GetProcAddress("glTexParameterf");
    uint32_t target = AU(0), pname = AU(1);
    float val = AF(0);
    if (ol_gles_mode) {
        init_gles_caps();
        if (pname == OL_GL_TEXTURE_LOD_BIAS) RETV();
        if (pname == OL_GL_TEXTURE_MAX_ANISOTROPY_EXT && !g_has_aniso) RETV();
    }
    if (p) p(target, pname, val);
    RETV();
}

static void imp_glTexParameteri(SeCpu *c)
{
    typedef void (*PFN_tpi)(uint32_t, uint32_t, int32_t);
    static PFN_tpi p;
    if (!p) p = (PFN_tpi)SDL_GL_GetProcAddress("glTexParameteri");
    uint32_t target = AU(0), pname = AU(1);
    int32_t val = AI(2);
    if (ol_gles_mode) {
        init_gles_caps();
        if (pname == OL_GL_TEXTURE_LOD_BIAS) RETV();
        if (pname == OL_GL_TEXTURE_MAX_ANISOTROPY_EXT && !g_has_aniso) RETV();
    }
    if (p) p(target, pname, val);
    RETV();
}

static int32_t map_gles_internal_format(int32_t ifmt)
{
    switch ((uint32_t)ifmt) {
    case OL_GL_RGBA:            return OL_GL_RGBA8;
    case OL_GL_RGB:             return OL_GL_RGB8;
    case OL_GL_RED:             return OL_GL_R8;
    case OL_GL_R16:             return OL_GL_R16F;
    case OL_GL_RG16:            return OL_GL_RG16F;
    case OL_GL_RGB16:           return OL_GL_RGBA16F;
    case OL_GL_RGBA16:          return OL_GL_RGBA16F;
    case OL_GL_SRGB:            return OL_GL_SRGB8;
    case OL_GL_SRGB_ALPHA:      return OL_GL_SRGB8_ALPHA8;
    case OL_GL_DEPTH_COMPONENT: return OL_GL_DEPTH_COMPONENT24;
    case OL_GL_DEPTH_STENCIL:   return OL_GL_DEPTH24_STENCIL8;
    default:                    return ifmt;
    }
}

static int pbo_unpack_bound(void)
{
    typedef void (*PFN_gi)(uint32_t, int32_t *);
    static PFN_gi gi;
    if (!gi) gi = (PFN_gi)SDL_GL_GetProcAddress("glGetIntegerv");
    int32_t b = 0;
    if (gi) gi(OL_GL_PIXEL_UNPACK_BUFFER_BINDING, &b);
    return b != 0;
}

static void apply_gles_bgra_swizzle(uint32_t target)
{
    typedef void (*PFN_tpi)(uint32_t, uint32_t, int32_t);
    static PFN_tpi tpi;
    if (!tpi) tpi = (PFN_tpi)SDL_GL_GetProcAddress("glTexParameteri");
    if (!tpi) return;
    uint32_t st = target;
    if (st >= OL_GL_TEXTURE_CUBE_MAP_POS_X && st <= OL_GL_TEXTURE_CUBE_MAP_NEG_Z) {
        st = OL_GL_TEXTURE_CUBE_MAP;
    }
    tpi(st, OL_GL_TEXTURE_SWIZZLE_R, OL_GL_BLUE);
    tpi(st, OL_GL_TEXTURE_SWIZZLE_B, OL_GL_RED);
}

static void imp_glTexImage2D(SeCpu *c)
{
    typedef void (*PFN_ti2)(uint32_t, int32_t, int32_t, int32_t, int32_t, int32_t, uint32_t, uint32_t, const void *);
    static PFN_ti2 p;
    if (!p) p = (PFN_ti2)SDL_GL_GetProcAddress("glTexImage2D");
    uint32_t target = AU(0);
    int32_t level = AI(1), ifmt = AI(2), w = AI(3), h = AI(4), border = AI(5);
    uint32_t fmt = AU(6), type = AU(7);
    const void *pixels = AP(8);
    int want_bgra_swizzle = 0;
    if (ol_gles_mode) {
        ifmt = map_gles_internal_format(ifmt);
        if (type == OL_GL_UNSIGNED_INT_8_8_8_8_REV) type = OL_GL_UNSIGNED_BYTE;
        if (ifmt == OL_GL_DEPTH24_STENCIL8 && fmt == OL_GL_DEPTH_COMPONENT) {
            fmt = OL_GL_DEPTH_STENCIL;
            type = OL_GL_UNSIGNED_INT_24_8;
        }
        if ((ifmt == OL_GL_RG || ifmt == OL_GL_RG8) && fmt == OL_GL_RG && type == OL_GL_BYTE) {
            ifmt = OL_GL_RG8_SNORM;
        }
        if ((ifmt == OL_GL_R16F || ifmt == OL_GL_RG16F || ifmt == OL_GL_RGBA16F) &&
            type == OL_GL_UNSIGNED_SHORT) {
            type = OL_GL_HALF_FLOAT;
        }
        if (fmt == OL_GL_BGRA && type == OL_GL_UNSIGNED_BYTE) {
            fmt = OL_GL_RGBA;
            if (pixels || pbo_unpack_bound()) want_bgra_swizzle = 1;
        }
    }
    if (p) p(target, level, ifmt, w, h, border, fmt, type, pixels);
    if (want_bgra_swizzle) apply_gles_bgra_swizzle(target);
    if (ol_glcheck) {
        typedef uint32_t (*PFN_ge)(void);
        static PFN_ge ge;
        if (!ge) ge = (PFN_ge)SDL_GL_GetProcAddress("glGetError");
        uint32_t e = ge ? ge() : 0;
        if (e) ol_log("[gl-err] glTexImage2D(t=%#x ifmt=%#x %dx%d fmt=%#x type=%#x) -> %#x", target, ifmt, w, h, fmt, type, e);
    }
    RETV();
}

static void imp_glTexSubImage2D(SeCpu *c)
{
    typedef void (*PFN_tsi2)(uint32_t, int32_t, int32_t, int32_t, int32_t, int32_t, uint32_t, uint32_t, const void *);
    static PFN_tsi2 p;
    if (!p) p = (PFN_tsi2)SDL_GL_GetProcAddress("glTexSubImage2D");
    uint32_t target = AU(0);
    int32_t level = AI(1), x = AI(2), y = AI(3), w = AI(4), h = AI(5);
    uint32_t fmt = AU(6), type = AU(7);
    const void *pixels = AP(8);
    int want_bgra_swizzle = 0;
    if (ol_gles_mode) {
        if (type == OL_GL_UNSIGNED_INT_8_8_8_8_REV) type = OL_GL_UNSIGNED_BYTE;
        if (fmt == OL_GL_BGRA && type == OL_GL_UNSIGNED_BYTE) {
            fmt = OL_GL_RGBA;
            if (pixels || pbo_unpack_bound()) want_bgra_swizzle = 1;
        }
        if (fmt == OL_GL_RG && type == OL_GL_BYTE) {
            typedef void (*PFN_gtlp)(uint32_t, int32_t, uint32_t, int32_t *);
            static PFN_gtlp gtlp;
            if (!gtlp) gtlp = (PFN_gtlp)SDL_GL_GetProcAddress("glGetTexLevelParameteriv");
            int32_t actual_ifmt = 0;
            if (gtlp) gtlp(target, level, OL_GL_TEXTURE_INTERNAL_FORMAT, &actual_ifmt);
            if (actual_ifmt == OL_GL_RG8) type = OL_GL_UNSIGNED_BYTE;
        }
    }
    if (p) p(target, level, x, y, w, h, fmt, type, pixels);
    if (want_bgra_swizzle) apply_gles_bgra_swizzle(target);
    if (ol_glcheck) {
        typedef uint32_t (*PFN_ge)(void);
        static PFN_ge ge;
        if (!ge) ge = (PFN_ge)SDL_GL_GetProcAddress("glGetError");
        uint32_t e = ge ? ge() : 0;
        if (e) {
            typedef void (*PFN_gtlp)(uint32_t, int32_t, uint32_t, int32_t *);
            static PFN_gtlp gtlp;
            if (!gtlp) gtlp = (PFN_gtlp)SDL_GL_GetProcAddress("glGetTexLevelParameteriv");
            int32_t actual_ifmt = 0;
            if (gtlp) gtlp(target, level, OL_GL_TEXTURE_INTERNAL_FORMAT, &actual_ifmt);
            ol_log("[gl-err] glTexSubImage2D(t=%#x %dx%d ifmt=%#x fmt=%#x type=%#x pbo=%d) -> %#x",
                   target, w, h, actual_ifmt, fmt, type, pbo_unpack_bound(), e);
        }
    }
    RETV();
}

static void imp_glTexImage3D(SeCpu *c)
{
    typedef void (*PFN_ti3)(uint32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, uint32_t, uint32_t, const void *);
    static PFN_ti3 p;
    if (!p) p = (PFN_ti3)gl_host_proc("glTexImage3D");
    uint32_t target = AU(0);
    int32_t level = AI(1), ifmt = AI(2), w = AI(3), h = AI(4), d = AI(5), border = AI(6);
    uint32_t fmt = AU(7), type = AU(8);
    const void *pixels = AP(9);
    int want_bgra_swizzle = 0;
    if (ol_gles_mode) {
        ifmt = map_gles_internal_format(ifmt);
        if (type == OL_GL_UNSIGNED_INT_8_8_8_8_REV) type = OL_GL_UNSIGNED_BYTE;
        if (fmt == OL_GL_BGRA && type == OL_GL_UNSIGNED_BYTE) {
            fmt = OL_GL_RGBA;
            if (pixels || pbo_unpack_bound()) want_bgra_swizzle = 1;
        }
    }
    if (p) p(target, level, ifmt, w, h, d, border, fmt, type, pixels);
    if (want_bgra_swizzle) apply_gles_bgra_swizzle(target);
    if (ol_glcheck) gl_check("glTexImage3D");
    RETV();
}

static void imp_glTexSubImage3D(SeCpu *c)
{
    typedef void (*PFN_tsi3)(uint32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, uint32_t, uint32_t, const void *);
    static PFN_tsi3 p;
    if (!p) p = (PFN_tsi3)gl_host_proc("glTexSubImage3D");
    uint32_t target = AU(0);
    int32_t level = AI(1), x = AI(2), y = AI(3), z = AI(4), w = AI(5), h = AI(6), d = AI(7);
    uint32_t fmt = AU(8), type = AU(9);
    const void *pixels = AP(10);
    int want_bgra_swizzle = 0;
    if (ol_gles_mode) {
        if (type == OL_GL_UNSIGNED_INT_8_8_8_8_REV) type = OL_GL_UNSIGNED_BYTE;
        if (fmt == OL_GL_BGRA && type == OL_GL_UNSIGNED_BYTE) {
            fmt = OL_GL_RGBA;
            if (pixels || pbo_unpack_bound()) want_bgra_swizzle = 1;
        }
    }
    if (p) p(target, level, x, y, z, w, h, d, fmt, type, pixels);
    if (want_bgra_swizzle) apply_gles_bgra_swizzle(target);
    if (ol_glcheck) gl_check("glTexSubImage3D");
    RETV();
}

static void imp_glTexStorage2D(SeCpu *c)
{
    typedef void (*PFN_ts2)(uint32_t, int32_t, uint32_t, int32_t, int32_t);
    static PFN_ts2 p;
    if (!p) p = (PFN_ts2)gl_host_proc("glTexStorage2D");
    uint32_t target = AU(0), ifmt = AU(2);
    int32_t levels = AI(1), w = AI(3), h = AI(4);
    if (ol_gles_mode) ifmt = (uint32_t)map_gles_internal_format((int32_t)ifmt);
    if (p) p(target, levels, ifmt, w, h);
    if (ol_glcheck) gl_check("glTexStorage2D");
    RETV();
}

/* Fast O(1) per-thread VAO/VBO shadow table to guard Adreno GLES against enabled
 * attributes with vbo=0 && ptr<0x10000 without any per-draw glGet* stalls. */
static __thread uint32_t t_cur_vao = 0;
static __thread uint32_t t_cur_vbo = 0;
static __thread uint16_t t_vao_enabled[64];
static __thread uint16_t t_vao_valid[64];

static void imp_glVertexAttribPointer(SeCpu *c)
{
    typedef void (*PFN_vap)(uint32_t, int32_t, uint32_t, uint8_t, int32_t, const void *);
    static PFN_vap p;
    if (!p) p = (PFN_vap)gl_host_proc("glVertexAttribPointer");
    uint32_t idx = AU(0);
    int32_t size = AI(1);
    uint32_t type = AU(2);
    uint8_t norm = (uint8_t)AU(3);
    int32_t stride = AI(4);
    const void *ptr = AP(5);
    if (ol_gles_mode) {
        if ((uint32_t)size == OL_GL_BGRA) size = 4;
        if (type == OL_GL_HALF_FLOAT_OES) type = OL_GL_HALF_FLOAT;
    }
    if (idx < 16) {
        if (t_cur_vbo != 0 || (uintptr_t)ptr >= 0x10000) t_vao_valid[t_cur_vao] |= (uint16_t)(1u << idx);
        else t_vao_valid[t_cur_vao] &= (uint16_t)~(1u << idx);
    }
    if (p) p(idx, size, type, norm, stride, ptr);
    if (ol_glcheck) {
        typedef uint32_t (*PFN_ge)(void);
        static PFN_ge ge;
        if (!ge) ge = (PFN_ge)SDL_GL_GetProcAddress("glGetError");
        uint32_t e = ge ? ge() : 0;
        if (e) ol_log("[gl-err] glVertexAttribPointer(idx=%u size=%d type=%#x norm=%u stride=%d ptr=%p) -> %#x",
                      idx, size, type, norm, stride, ptr, e);
    }
    RETV();
}

static void imp_glFramebufferTexture2D(SeCpu *c)
{
    typedef void (*PFN_ft2)(uint32_t, uint32_t, uint32_t, uint32_t, int32_t);
    static PFN_ft2 p;
    if (!p) p = (PFN_ft2)gl_host_proc("glFramebufferTexture2D");
    uint32_t target = AU(0), att = AU(1), textarget = AU(2), tex = AU(3);
    int32_t level = AI(4);
    if (p) p(target, att, textarget, tex, level);
    if (ol_glcheck) {
        static int n_log = 0;
        typedef void (*PFN_gi)(uint32_t, int32_t *);
        typedef uint32_t (*PFN_ge)(void);
        typedef void (*PFN_gtlp)(uint32_t, int32_t, uint32_t, int32_t *);
        static PFN_gi gi; static PFN_ge ge; static PFN_gtlp gtlp;
        if (!gi) gi = (PFN_gi)SDL_GL_GetProcAddress("glGetIntegerv");
        if (!ge) ge = (PFN_ge)SDL_GL_GetProcAddress("glGetError");
        if (!gtlp) gtlp = (PFN_gtlp)SDL_GL_GetProcAddress("glGetTexLevelParameteriv");
        uint32_t e = ge ? ge() : 0;
        int32_t fbo = -1;
        if (gi) gi(OL_GL_DRAW_FRAMEBUFFER_BINDING, &fbo);
        if (e || (n_log < 60 && (fbo <= 4 || n_log < 16))) {
            ol_log("[fbo] tid=%ld ctx=%p fbTex2D(t=%#x fbo=%d att=%#x tt=%#x tex=%u lvl=%d) err=%#x",
                   (long)gettid(), (void *)SDL_GL_GetCurrentContext(), target, fbo, att, textarget, tex, level, e);
            n_log++;
        }
    }
    RETV();
}

static void imp_glFramebufferRenderbuffer(SeCpu *c)
{
    typedef void (*PFN_frb)(uint32_t, uint32_t, uint32_t, uint32_t);
    static PFN_frb p;
    if (!p) p = (PFN_frb)gl_host_proc("glFramebufferRenderbuffer");
    uint32_t target = AU(0), att = AU(1), rbtarget = AU(2), rb = AU(3);
    if (p) p(target, att, rbtarget, rb);
    if (ol_glcheck) {
        static int n_log = 0;
        typedef void (*PFN_gi)(uint32_t, int32_t *);
        typedef uint32_t (*PFN_ge)(void);
        static PFN_gi gi; static PFN_ge ge;
        if (!gi) gi = (PFN_gi)SDL_GL_GetProcAddress("glGetIntegerv");
        if (!ge) ge = (PFN_ge)SDL_GL_GetProcAddress("glGetError");
        uint32_t e = ge ? ge() : 0;
        int32_t fbo = -1;
        if (gi) gi(OL_GL_DRAW_FRAMEBUFFER_BINDING, &fbo);
        if (e || (n_log < 60 && (fbo <= 4 || n_log < 16))) {
            ol_log("[fbo] tid=%ld ctx=%p fbRB(t=%#x fbo=%d att=%#x rbt=%#x rb=%u) err=%#x",
                   (long)gettid(), (void *)SDL_GL_GetCurrentContext(), target, fbo, att, rbtarget, rb, e);
            n_log++;
        }
    }
    RETV();
}

static void imp_glRenderbufferStorage(SeCpu *c)
{
    typedef void (*PFN_rbs)(uint32_t, uint32_t, int32_t, int32_t);
    static PFN_rbs p;
    if (!p) p = (PFN_rbs)gl_host_proc("glRenderbufferStorage");
    uint32_t target = AU(0), ifmt = AU(1);
    int32_t w = AI(2), h = AI(3);
    if (ol_gles_mode) ifmt = (uint32_t)map_gles_internal_format((int32_t)ifmt);
    if (p) p(target, ifmt, w, h);
    if (ol_glcheck) {
        static int n_rb = 0;
        if (n_rb < 16) {
            ol_log("[fbo] tid=%ld rbStorage(t=%#x ifmt=%#x %dx%d)", (long)gettid(), target, ifmt, w, h);
            n_rb++;
        }
        gl_check("glRenderbufferStorage");
    }
    RETV();
}

#define OL_GL_ARRAY_BUFFER                 0x8892
#define OL_GL_ELEMENT_ARRAY_BUFFER_BINDING 0x8895

static void imp_glBindVertexArray(SeCpu *c)
{
    typedef void (*PFN_bva)(uint32_t);
    static PFN_bva p;
    if (!p) p = (PFN_bva)gl_host_proc("glBindVertexArray");
    uint32_t vao = AU(0);
    t_cur_vao = vao < 64 ? vao : 0;
    if (p) p(vao);
    if (ol_glcheck) gl_check("glBindVertexArray");
    RETV();
}

static void imp_glBindBuffer(SeCpu *c)
{
    typedef void (*PFN_bb)(uint32_t, uint32_t);
    static PFN_bb p;
    if (!p) p = (PFN_bb)gl_host_proc("glBindBuffer");
    uint32_t target = AU(0), buf = AU(1);
    if (target == OL_GL_ARRAY_BUFFER) t_cur_vbo = buf;
    if (p) p(target, buf);
    if (ol_glcheck) gl_check("glBindBuffer");
    RETV();
}

static void imp_glEnableVertexAttribArray(SeCpu *c)
{
    typedef void (*PFN_evaa)(uint32_t);
    static PFN_evaa p;
    if (!p) p = (PFN_evaa)gl_host_proc("glEnableVertexAttribArray");
    uint32_t idx = AU(0);
    if (idx < 16) t_vao_enabled[t_cur_vao] |= (uint16_t)(1u << idx);
    if (p) p(idx);
    if (ol_glcheck) gl_check("glEnableVertexAttribArray");
    RETV();
}

static void imp_glDisableVertexAttribArray(SeCpu *c)
{
    typedef void (*PFN_dvaa)(uint32_t);
    static PFN_dvaa p;
    if (!p) p = (PFN_dvaa)gl_host_proc("glDisableVertexAttribArray");
    uint32_t idx = AU(0);
    if (idx < 16) t_vao_enabled[t_cur_vao] &= (uint16_t)~(1u << idx);
    if (p) p(idx);
    if (ol_glcheck) gl_check("glDisableVertexAttribArray");
    RETV();
}

static void imp_glVertexAttribIPointer(SeCpu *c)
{
    typedef void (*PFN_vaip)(uint32_t, int32_t, uint32_t, int32_t, const void *);
    static PFN_vaip p;
    if (!p) p = (PFN_vaip)gl_host_proc("glVertexAttribIPointer");
    uint32_t idx = AU(0);
    int32_t size = AI(1);
    uint32_t type = AU(2);
    int32_t stride = AI(3);
    const void *ptr = AP(4);
    if (idx < 16) {
        if (t_cur_vbo != 0 || (uintptr_t)ptr >= 0x10000) t_vao_valid[t_cur_vao] |= (uint16_t)(1u << idx);
        else t_vao_valid[t_cur_vao] &= (uint16_t)~(1u << idx);
    }
    if (p) p(idx, size, type, stride, ptr);
    if (ol_glcheck) gl_check("glVertexAttribIPointer");
    RETV();
}

static inline int gles_disable_bad_attribs(void)
{
    uint16_t bad = (uint16_t)(t_vao_enabled[t_cur_vao] & ~t_vao_valid[t_cur_vao]);
    if (!bad) return 0;
    typedef void (*PFN_dvaa)(uint32_t);
    static PFN_dvaa dvaa;
    if (!dvaa) dvaa = (PFN_dvaa)SDL_GL_GetProcAddress("glDisableVertexAttribArray");
    if (!dvaa) return 0;
    for (uint32_t i = 0; i < 16; i++) {
        if (bad & (1u << i)) dvaa(i);
    }
    return (int)bad;
}

static inline void gles_restore_draw_attribs(int mask)
{
    if (!mask) return;
    typedef void (*PFN_evaa)(uint32_t);
    static PFN_evaa evaa;
    if (!evaa) evaa = (PFN_evaa)SDL_GL_GetProcAddress("glEnableVertexAttribArray");
    if (!evaa) return;
    for (uint32_t i = 0; i < 16; i++) {
        if (mask & (1 << i)) evaa(i);
    }
}

static void imp_glDrawRangeElements(SeCpu *c)
{
    typedef void (*PFN_dre)(uint32_t, uint32_t, uint32_t, int32_t, uint32_t, const void *);
    static PFN_dre p;
    if (!p) p = (PFN_dre)gl_host_proc("glDrawRangeElements");
    int dmask = ol_gles_mode ? gles_disable_bad_attribs() : 0;
    if (p) p(AU(0), AU(1), AU(2), AI(3), AU(4), AP(5));
    if (dmask) gles_restore_draw_attribs(dmask);
    if (ol_glcheck) gl_check("glDrawRangeElements");
    RETV();
}

static void imp_glDrawElements(SeCpu *c)
{
    typedef void (*PFN_de)(uint32_t, int32_t, uint32_t, const void *);
    static PFN_de p;
    if (!p) p = (PFN_de)gl_host_proc("glDrawElements");
    int dmask = ol_gles_mode ? gles_disable_bad_attribs() : 0;
    if (p) p(AU(0), AI(1), AU(2), AP(3));
    if (dmask) gles_restore_draw_attribs(dmask);
    if (ol_glcheck) gl_check("glDrawElements");
    RETV();
}

static void imp_glDrawArrays(SeCpu *c)
{
    typedef void (*PFN_da)(uint32_t, int32_t, int32_t);
    static PFN_da p;
    if (!p) p = (PFN_da)gl_host_proc("glDrawArrays");
    int dmask = ol_gles_mode ? gles_disable_bad_attribs() : 0;
    if (p) p(AU(0), AI(1), AI(2));
    if (dmask) gles_restore_draw_attribs(dmask);
    if (ol_glcheck) gl_check("glDrawArrays");
    RETV();
}

static void imp_glNoop(SeCpu *c) { RETV(); }

static const ol_export_t g_gl_manual[] = {
    {"glGetString", imp_glGetString},
    {"glGetStringi", imp_glGetStringi},
    {"glGetIntegerv", imp_glGetIntegerv},
    {"glShaderSource", imp_glShaderSource},
    {"glCompileShader", imp_glCompileShader},
    {"glDrawBuffer", imp_glDrawBuffer},
    {"glDrawBuffers", imp_glDrawBuffers},
    {"glDrawRangeElements", imp_glDrawRangeElements},
    {"glDrawRangeElementsEXT", imp_glDrawRangeElements},
    {"glDrawElements", imp_glDrawElements},
    {"glDrawArrays", imp_glDrawArrays},
    {"glBeginQuery", imp_glBeginQuery},
    {"glBeginQueryARB", imp_glBeginQuery},
    {"glEndQuery", imp_glEndQuery},
    {"glEndQueryARB", imp_glEndQuery},
    {"glClearDepth", imp_glClearDepth},
    {"glDepthRange", imp_glDepthRange},
    {"glMapBuffer", imp_glMapBuffer},
    {"glEnable", imp_glEnable},
    {"glDisable", imp_glDisable},
    {"glTexParameterf", imp_glTexParameterf},
    {"glTexParameteri", imp_glTexParameteri},
    {"glTexImage2D", imp_glTexImage2D},
    {"glTexSubImage2D", imp_glTexSubImage2D},
    {"glTexImage3D", imp_glTexImage3D},
    {"glTexSubImage3D", imp_glTexSubImage3D},
    {"glTexStorage2D", imp_glTexStorage2D},
    {"glTexStorage2DEXT", imp_glTexStorage2D},
    {"glVertexAttribPointer", imp_glVertexAttribPointer},
    {"glVertexAttribPointerARB", imp_glVertexAttribPointer},
    {"glVertexAttribIPointer", imp_glVertexAttribIPointer},
    {"glBindVertexArray", imp_glBindVertexArray},
    {"glBindVertexArrayOES", imp_glBindVertexArray},
    {"glBindBuffer", imp_glBindBuffer},
    {"glBindBufferARB", imp_glBindBuffer},
    {"glEnableVertexAttribArray", imp_glEnableVertexAttribArray},
    {"glEnableVertexAttribArrayARB", imp_glEnableVertexAttribArray},
    {"glDisableVertexAttribArray", imp_glDisableVertexAttribArray},
    {"glDisableVertexAttribArrayARB", imp_glDisableVertexAttribArray},
    {"glRenderbufferStorage", imp_glRenderbufferStorage},
    {"glRenderbufferStorageEXT", imp_glRenderbufferStorage},
    {"glFramebufferTexture2D", imp_glFramebufferTexture2D},
    {"glFramebufferTexture2DEXT", imp_glFramebufferTexture2D},
    {"glFramebufferRenderbuffer", imp_glFramebufferRenderbuffer},
    {"glFramebufferRenderbufferEXT", imp_glFramebufferRenderbuffer},
    {"glDebugMessageCallback", imp_glNoop},
    {"glDebugMessageCallbackARB", imp_glNoop},
    {"glDebugMessageCallbackKHR", imp_glNoop},
    {NULL, NULL}
};

/* Desktop-only entry points safely stubbed as no-ops when running on GLES 3.2 */
static const ol_export_t g_gles_noops[] = {
    {"glPolygonMode", imp_glNoop},
    {"glClampColor", imp_glNoop},
    {"glClampColorARB", imp_glNoop},
    {"glDepthBoundsEXT", imp_glNoop},
    {"glBindFragDataLocation", imp_glNoop},
    {"glBindFragDataLocationEXT", imp_glNoop},
    {NULL, NULL}
};

void ol_register_gl(void)
{
    if (getenv("OL_GLCHECK") && atoi(getenv("OL_GLCHECK")) != 0) ol_glcheck = 1;
    ol_register(g_gl_manual);
}

uint64_t ol_gl_get_proc(const char *name)
{
    if (!name || !*name) return 0;
    for (const ol_export_t *e = g_gl_manual; e->name; e++) {
        if (strcmp(e->name, name) == 0) return ol_hostfn(e->name, e->fn);
    }
    if (ol_gles_mode) {
        for (const ol_export_t *e = g_gles_noops; e->name; e++) {
            if (strcmp(e->name, name) == 0) return ol_hostfn(e->name, e->fn);
        }
    }
    ol_fn f = find_gl_thunk(name);
    if (!f) {
        if (ol_trace >= 2) ol_log("[gl] unknown proc %s", name);
        return 0;
    }
    if (!gl_host_proc(name)) {
        if (ol_trace >= 2) ol_log("[gl] host missing %s", name);
        return 0;
    }
    return ol_hostfn(name, f);
}
