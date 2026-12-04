/*
 * media_bridge.c - Clean-room Steam API offline stubs, SDL2_image/SDL2_ttf stubs,
 * Expat XML event bridge, and Ogg/Vorbis stubs for Outlast Lazy JIT.
 */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "ol.h"
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ============================================================================
 * Steam API offline stubs (ISteamUser, ISteamApps, ISteamUtils, ISteamFriends,
 * ISteamUserStats, ISteamRemoteStorage, ISteamMatchmaking, ISteamNetworking, etc.)
 * ============================================================================ */
#define FAKE_VTBL_SLOTS 96

typedef struct {
    void *vtbl;
    const char *name;
    uint32_t id;
} fake_steam_iface_t;

static uint64_t g_steam_vtbl[16][FAKE_VTBL_SLOTS];
static fake_steam_iface_t g_steam_ifaces[16];
static int g_steam_inited;

static void steam_stub_ret0(SeCpu *c)
{
    static int logged;
    if (logged < 32) {
        ol_log("[steam] stub %s -> 0", ol_current_hostfn());
        logged++;
    }
    RET(0);
}

static void steam_stub_ret1(SeCpu *c) { RET(1); }
static void steam_stub_empty_str(SeCpu *c) { RET((uint64_t)(uintptr_t)""); }
static void steam_stub_lang(SeCpu *c) { RET((uint64_t)(uintptr_t)"english"); }
static void steam_stub_steamid(SeCpu *c)
{
    /* CSteamID is 8 bytes returned in RAX on SysV AMD64 (standard 64-bit SteamID) */
    RET(0x0110000100000001ULL);
}

static void *get_steam_iface(int idx, const char *name)
{
    if (!g_steam_inited) {
        g_steam_inited = 1;
        uint64_t r0 = ol_hostfn("steam_ret0", steam_stub_ret0);
        uint64_t r1 = ol_hostfn("steam_ret1", steam_stub_ret1);
        uint64_t rs = ol_hostfn("steam_empty", steam_stub_empty_str);
        uint64_t rl = ol_hostfn("steam_lang", steam_stub_lang);
        uint64_t ri = ol_hostfn("steam_id", steam_stub_steamid);
        for (int k = 0; k < 16; k++) {
            for (int s = 0; s < FAKE_VTBL_SLOTS; s++) g_steam_vtbl[k][s] = r0;
            g_steam_ifaces[k].vtbl = g_steam_vtbl[k];
            g_steam_ifaces[k].id = (uint32_t)k;
        }
        /* ISteamUser (idx 0): slot 1 = BLoggedOn, slot 2 = GetSteamID */
        g_steam_vtbl[0][1] = r1;
        g_steam_vtbl[0][2] = ri;
        /* ISteamApps (idx 1): slot 0 = BIsSubscribed, slot 6 = GetCurrentGameLanguage, slot 7 = GetAvailableGameLanguages */
        g_steam_vtbl[1][0] = r1;
        g_steam_vtbl[1][6] = rl;
        g_steam_vtbl[1][7] = rl;
        /* ISteamFriends (idx 2): slot 0 = GetPersonaName */
        g_steam_vtbl[2][0] = rs;
        /* ISteamUserStats (idx 3): slot 0 = RequestCurrentStats */
        g_steam_vtbl[3][0] = r1;
    }
    g_steam_ifaces[idx].name = name;
    return &g_steam_ifaces[idx];
}

static void imp_SteamAPI_Init(SeCpu *c)                   { ol_log("[steam] SteamAPI_Init -> 0 (offline)"); RET(0); }
static void imp_SteamAPI_Shutdown(SeCpu *c)               { RETV(); }
static void imp_SteamAPI_RestartAppIfNecessary(SeCpu *c)  { RET(0); }
static void imp_SteamAPI_RunCallbacks(SeCpu *c)           { RETV(); }
static void imp_SteamAPI_RegisterCallback(SeCpu *c)       { RETV(); }
static void imp_SteamAPI_UnregisterCallback(SeCpu *c)     { RETV(); }
static void imp_SteamUser(SeCpu *c)                       { RET((uint64_t)(uintptr_t)get_steam_iface(0, "SteamUser")); }
static void imp_SteamApps(SeCpu *c)                       { RET((uint64_t)(uintptr_t)get_steam_iface(1, "SteamApps")); }
static void imp_SteamFriends(SeCpu *c)                    { RET((uint64_t)(uintptr_t)get_steam_iface(2, "SteamFriends")); }
static void imp_SteamUserStats(SeCpu *c)                  { RET((uint64_t)(uintptr_t)get_steam_iface(3, "SteamUserStats")); }
static void imp_SteamUtils(SeCpu *c)                      { RET((uint64_t)(uintptr_t)get_steam_iface(4, "SteamUtils")); }
static void imp_SteamRemoteStorage(SeCpu *c)              { RET((uint64_t)(uintptr_t)get_steam_iface(5, "SteamRemoteStorage")); }
static void imp_SteamMatchmaking(SeCpu *c)                { RET((uint64_t)(uintptr_t)get_steam_iface(6, "SteamMatchmaking")); }
static void imp_SteamMatchmakingServers(SeCpu *c)         { RET((uint64_t)(uintptr_t)get_steam_iface(7, "SteamMatchmakingServers")); }
static void imp_SteamNetworking(SeCpu *c)                 { RET((uint64_t)(uintptr_t)get_steam_iface(8, "SteamNetworking")); }
static void imp_SteamGameServer(SeCpu *c)                 { RET((uint64_t)(uintptr_t)get_steam_iface(9, "SteamGameServer")); }
static void imp_SteamGameServerNetworking(SeCpu *c)       { RET((uint64_t)(uintptr_t)get_steam_iface(10, "SteamGameServerNetworking")); }
static void imp_SteamGameServerStats(SeCpu *c)            { RET((uint64_t)(uintptr_t)get_steam_iface(11, "SteamGameServerStats")); }
static void imp_SteamGameServerUtils(SeCpu *c)            { RET((uint64_t)(uintptr_t)get_steam_iface(12, "SteamGameServerUtils")); }
static void imp_SteamGameServer_Init(SeCpu *c)            { RET(0); }
static void imp_SteamGameServer_Shutdown(SeCpu *c)        { RETV(); }
static void imp_SteamGameServer_RunCallbacks(SeCpu *c)    { RETV(); }
static void imp_SteamGameServer_BSecure(SeCpu *c)         { RET(0); }
static void imp_SteamGameServer_GetSteamID(SeCpu *c)      { RET(0x0110000100000001ULL); }

/* ============================================================================
 * Minimal Clean-Room Expat XML Streaming Parser (handles GFx/Scaleform & UE3 XML)
 * ============================================================================ */
typedef struct {
    uint64_t user_data;
    uint64_t start_elem;
    uint64_t end_elem;
    uint64_t char_data;
    uint64_t comment;
    uint64_t pi_handler;
    uint64_t default_handler;
    uint64_t xml_decl;
    uint64_t doctype_start;
    uint64_t doctype_end;
    int64_t  byte_index;
    int      stopped;
    char    *buf;
    size_t   len, cap;
} ol_xml_t;

static void imp_XML_ParserCreate(SeCpu *c)
{
    ol_xml_t *x = calloc(1, sizeof *x);
    RET((uint64_t)(uintptr_t)x);
}
static void imp_XML_ParserFree(SeCpu *c)
{
    ol_xml_t *x = (ol_xml_t *)AP(0);
    if (x) { free(x->buf); free(x); }
    RETV();
}
static void imp_XML_SetUserData(SeCpu *c)                 { ol_xml_t *x = AP(0); if (x) x->user_data = A(1); RETV(); }
static void imp_XML_SetElementHandler(SeCpu *c)           { ol_xml_t *x = AP(0); if (x) { x->start_elem = A(1); x->end_elem = A(2); } RETV(); }
static void imp_XML_SetCharacterDataHandler(SeCpu *c)     { ol_xml_t *x = AP(0); if (x) x->char_data = A(1); RETV(); }
static void imp_XML_SetCommentHandler(SeCpu *c)           { ol_xml_t *x = AP(0); if (x) x->comment = A(1); RETV(); }
static void imp_XML_SetProcessingInstructionHandler(SeCpu *c){ ol_xml_t *x = AP(0); if (x) x->pi_handler = A(1); RETV(); }
static void imp_XML_SetDefaultHandler(SeCpu *c)           { ol_xml_t *x = AP(0); if (x) x->default_handler = A(1); RETV(); }
static void imp_XML_SetXmlDeclHandler(SeCpu *c)           { ol_xml_t *x = AP(0); if (x) x->xml_decl = A(1); RETV(); }
static void imp_XML_SetDoctypeDeclHandler(SeCpu *c)       { ol_xml_t *x = AP(0); if (x) { x->doctype_start = A(1); x->doctype_end = A(2); } RETV(); }
static void imp_XML_GetCurrentByteIndex(SeCpu *c)         { ol_xml_t *x = AP(0); RET(x ? (uint64_t)x->byte_index : 0); }
static void imp_XML_GetErrorCode(SeCpu *c)                { RET(0); }
static void imp_XML_StopParser(SeCpu *c)                  { ol_xml_t *x = AP(0); if (x) x->stopped = 1; RET(1); }

static void xml_emit_text(SeCpu *c, ol_xml_t *x, const char *s, size_t n)
{
    if (!x->char_data || !n || x->stopped) return;
    ol_call(c, x->char_data, 3, x->user_data, (uint64_t)(uintptr_t)s, (uint64_t)n);
}

static void xml_run_parse(SeCpu *c, ol_xml_t *x)
{
    const char *p = x->buf;
    const char *end = x->buf + x->len;
    while (p < end && !x->stopped) {
        x->byte_index = (int64_t)(p - x->buf);
        const char *lt = memchr(p, '<', (size_t)(end - p));
        if (!lt) {
            xml_emit_text(c, x, p, (size_t)(end - p));
            break;
        }
        if (lt > p) xml_emit_text(c, x, p, (size_t)(lt - p));
        p = lt + 1;
        if (p >= end) break;

        if (*p == '!' && p + 2 < end && p[1] == '-' && p[2] == '-') {
            const char *ce = strstr(p + 3, "-->");
            p = ce ? ce + 3 : end;
            continue;
        }
        if (*p == '!' || *p == '?') {
            const char *gt = memchr(p, '>', (size_t)(end - p));
            p = gt ? gt + 1 : end;
            continue;
        }
        if (*p == '/') {
            p++;
            const char *ns = p;
            while (p < end && *p != '>' && !isspace((unsigned char)*p)) p++;
            char tag[256];
            size_t tl = (size_t)(p - ns); if (tl >= sizeof tag) tl = sizeof(tag) - 1;
            memcpy(tag, ns, tl); tag[tl] = 0;
            const char *gt = memchr(p, '>', (size_t)(end - p));
            p = gt ? gt + 1 : end;
            if (x->end_elem) ol_call(c, x->end_elem, 2, x->user_data, (uint64_t)(uintptr_t)tag);
            continue;
        }

        /* Start tag + attributes */
        const char *ns = p;
        while (p < end && *p != '>' && *p != '/' && !isspace((unsigned char)*p)) p++;
        char tag[256];
        size_t tl = (size_t)(p - ns); if (tl >= sizeof tag) tl = sizeof(tag) - 1;
        memcpy(tag, ns, tl); tag[tl] = 0;

        char *attrs[129];
        int na = 0;
        int self_close = 0;
        while (p < end) {
            while (p < end && isspace((unsigned char)*p)) p++;
            if (p >= end) break;
            if (*p == '>') { p++; break; }
            if (*p == '/' && p + 1 < end && p[1] == '>') { self_close = 1; p += 2; break; }
            const char *ks = p;
            while (p < end && *p != '=' && *p != '>' && !isspace((unsigned char)*p)) p++;
            size_t kl = (size_t)(p - ks);
            while (p < end && (isspace((unsigned char)*p) || *p == '=')) p++;
            char q = 0;
            if (p < end && (*p == '"' || *p == '\'')) q = *p++;
            const char *vs = p;
            while (p < end && (q ? *p != q : (*p != '>' && !isspace((unsigned char)*p)))) p++;
            size_t vl = (size_t)(p - vs);
            if (q && p < end && *p == q) p++;
            if (na + 2 < 128) {
                char *k = malloc(kl + 1); memcpy(k, ks, kl); k[kl] = 0;
                char *v = malloc(vl + 1); memcpy(v, vs, vl); v[vl] = 0;
                attrs[na++] = k;
                attrs[na++] = v;
            }
        }
        attrs[na] = NULL;
        if (x->start_elem) {
            ol_call(c, x->start_elem, 3, x->user_data, (uint64_t)(uintptr_t)tag, (uint64_t)(uintptr_t)attrs);
        }
        if (self_close && x->end_elem && !x->stopped) {
            ol_call(c, x->end_elem, 2, x->user_data, (uint64_t)(uintptr_t)tag);
        }
        for (int i = 0; i < na; i++) free(attrs[i]);
    }
}

static void imp_XML_Parse(SeCpu *c)
{
    ol_xml_t *x = (ol_xml_t *)AP(0);
    const char *s = AS(1);
    int len = AI(2), is_final = AI(3);
    if (!x) RET(0);
    if (s && len > 0) {
        if (x->len + (size_t)len + 1 > x->cap) {
            size_t ncap = (x->cap ? x->cap * 2 : 4096);
            while (ncap < x->len + (size_t)len + 1) ncap *= 2;
            x->buf = realloc(x->buf, ncap);
            x->cap = ncap;
        }
        memcpy(x->buf + x->len, s, (size_t)len);
        x->len += (size_t)len;
        x->buf[x->len] = 0;
    }
    if (is_final && x->buf) xml_run_parse(c, x);
    RET(1);
}

/* ============================================================================
 * Ogg/Vorbis stubs (Wwise uses built-in AkVorbisDecoder; log if UE3 calls ov_*)
 * ============================================================================ */
static void imp_ov_open_callbacks(SeCpu *c) { ol_log("[ov] ov_open_callbacks (stub -> -1)"); RET(-1); }
static void imp_ov_clear(SeCpu *c)          { RET(0); }
static void imp_ov_info(SeCpu *c)           { RET(0); }
static void imp_ov_pcm_seek_page(SeCpu *c)  { RET(0); }
static void imp_ov_pcm_total(SeCpu *c)      { RET(0); }
static void imp_ov_read(SeCpu *c)           { RET(0); }
static void imp_ov_time_total(SeCpu *c)     { RETD(0.0); }

/* ============================================================================
 * SDL2_image / SDL2_ttf lightweight stubs (splash screen / error box only)
 * ============================================================================ */
static void imp_IMG_Init(SeCpu *c)  { RET(AI(0)); }
static void imp_IMG_Load(SeCpu *c)  { ol_log("[img] IMG_Load(%s) -> NULL (skip splash)", AS(0) ? AS(0) : ""); RET(0); }
static void imp_IMG_Quit(SeCpu *c)  { RETV(); }
static void imp_TTF_Init(SeCpu *c)  { RET(0); }
static void imp_TTF_WasInit(SeCpu *c){ RET(1); }
static void imp_TTF_Quit(SeCpu *c)  { RETV(); }
static void imp_TTF_OpenFont(SeCpu *c){ RET(0); }
static void imp_TTF_CloseFont(SeCpu *c){ RETV(); }
static void imp_TTF_RenderUTF8_Blended(SeCpu *c){ RET(0); }

static const ol_export_t g_media_exports[] = {
    {"SteamAPI_Init", imp_SteamAPI_Init},
    {"SteamAPI_Shutdown", imp_SteamAPI_Shutdown},
    {"SteamAPI_RestartAppIfNecessary", imp_SteamAPI_RestartAppIfNecessary},
    {"SteamAPI_RunCallbacks", imp_SteamAPI_RunCallbacks},
    {"SteamAPI_RegisterCallback", imp_SteamAPI_RegisterCallback},
    {"SteamAPI_UnregisterCallback", imp_SteamAPI_UnregisterCallback},
    {"SteamUser", imp_SteamUser},
    {"SteamApps", imp_SteamApps},
    {"SteamFriends", imp_SteamFriends},
    {"SteamUserStats", imp_SteamUserStats},
    {"SteamUtils", imp_SteamUtils},
    {"SteamRemoteStorage", imp_SteamRemoteStorage},
    {"SteamMatchmaking", imp_SteamMatchmaking},
    {"SteamMatchmakingServers", imp_SteamMatchmakingServers},
    {"SteamNetworking", imp_SteamNetworking},
    {"SteamGameServer", imp_SteamGameServer},
    {"SteamGameServerNetworking", imp_SteamGameServerNetworking},
    {"SteamGameServerStats", imp_SteamGameServerStats},
    {"SteamGameServerUtils", imp_SteamGameServerUtils},
    {"SteamGameServer_Init", imp_SteamGameServer_Init},
    {"SteamGameServer_Shutdown", imp_SteamGameServer_Shutdown},
    {"SteamGameServer_RunCallbacks", imp_SteamGameServer_RunCallbacks},
    {"SteamGameServer_BSecure", imp_SteamGameServer_BSecure},
    {"SteamGameServer_GetSteamID", imp_SteamGameServer_GetSteamID},

    {"XML_ParserCreate", imp_XML_ParserCreate},
    {"XML_ParserFree", imp_XML_ParserFree},
    {"XML_SetUserData", imp_XML_SetUserData},
    {"XML_SetElementHandler", imp_XML_SetElementHandler},
    {"XML_SetCharacterDataHandler", imp_XML_SetCharacterDataHandler},
    {"XML_SetCommentHandler", imp_XML_SetCommentHandler},
    {"XML_SetProcessingInstructionHandler", imp_XML_SetProcessingInstructionHandler},
    {"XML_SetDefaultHandler", imp_XML_SetDefaultHandler},
    {"XML_SetXmlDeclHandler", imp_XML_SetXmlDeclHandler},
    {"XML_SetDoctypeDeclHandler", imp_XML_SetDoctypeDeclHandler},
    {"XML_GetCurrentByteIndex", imp_XML_GetCurrentByteIndex},
    {"XML_GetErrorCode", imp_XML_GetErrorCode},
    {"XML_StopParser", imp_XML_StopParser},
    {"XML_Parse", imp_XML_Parse},

    {"ov_open_callbacks", imp_ov_open_callbacks},
    {"ov_clear", imp_ov_clear},
    {"ov_info", imp_ov_info},
    {"ov_pcm_seek_page", imp_ov_pcm_seek_page},
    {"ov_pcm_total", imp_ov_pcm_total},
    {"ov_read", imp_ov_read},
    {"ov_time_total", imp_ov_time_total},

    {"IMG_Init", imp_IMG_Init}, {"IMG_Load", imp_IMG_Load}, {"IMG_Quit", imp_IMG_Quit},
    {"TTF_Init", imp_TTF_Init}, {"TTF_WasInit", imp_TTF_WasInit}, {"TTF_Quit", imp_TTF_Quit},
    {"TTF_OpenFont", imp_TTF_OpenFont}, {"TTF_CloseFont", imp_TTF_CloseFont},
    {"TTF_RenderUTF8_Blended", imp_TTF_RenderUTF8_Blended},
    {NULL, NULL}
};

void ol_register_media(void)
{
    ol_register(g_media_exports);
}
