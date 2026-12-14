// Game resolution: the size the game composes its frame in (its output: canvas, UI and swapchain) and the size of its
// 3D scene, above the shipped 1920x1080 and 1600x900. The game does the rendering itself, as with the community
// resolution mods (UltraCam, Visual Fixes): the patch sets output and scene (recomp/patches-v121.txt,
// patches-v143.txt; MacNativeGames games/totk/runtime/game_patches.c and game_patches_v143.c, MIT, Copyright (c) 2026
// MacNativeGames contributors) make the game read both sizes from the patch page, and the texture heap that holds the
// output- and scene-sized render targets grows with them.
//
// Settings, read at start: TOTK_OUTPUT_RES = <w>x<h> (default 1920x1080, the game's own), TOTK_RENDER_SCALE = the
// scene's size relative to the output: "game" (default, 5/6, the game's 1600x900 at 1080p) or a percentage; above 100
// the game supersamples its scene, which smooths edges (anti-aliasing) at the cost of GPU time. The game's own final
// pass (FSR 1 EASU) scales the scene to the output; the present scales the output to the window (vk_fsr.c).
//
// Patch page: +16 the scene size {w, h} as floats, +32 the output size and +48 the swapchain size as {w, h} in one
// 64-bit word, +40 the renderer (1.2.1) or display configuration (1.4.3) the patched code stores there.
// +56 the camera's aspect ratio as a float when the output is not 16:9 (set aspect), +60 the field-of-view factor
// (set fov, res_fov_live).
// 1.4.3 scales the scene it reads by output width / 1920 (a 2560x1440 output renders its 1600x900 scene at 2128x1200;
// MacNativeGames measured the same), so its page holds the wanted size divided by that factor and the game's 5/6 needs
// no scene patch. 1.2.1 renders the size it reads (1600x900 on a 2560x1440 output): its page holds the wanted size, and
// the scene set is on whenever the output differs from 1920x1080.
//
// Heap: agl's DynamicTextureAllocator is one fixed heap, "DynamicTextureAllocatorMem" in
// System/HeapSize/Product.Nin_NX_NVN.HeapDef.byml.zs (113664 KiB, carved from "Graphics", 201728 KiB). At 2560x1440
// the shipped size runs out at the title screen. Both heaps grow by the same amount: the shipped size times the output's
// pixel ratio above 1920x1080 plus the scene's above 1600x900 (MacNativeGames' measurement: a 3440x1440 canvas with a
// 4620x1935 scene crashed at +258 MiB and loaded at +400 MiB; this formula gives +750 MiB there). romfs.c serves the
// rewritten table (res_heapdef_build) in place of the original; memory.c adds the amount to the application pool, so
// no other heap shrinks. Without the rewritten table (a RomFS that lacks it, a format this code does not know) the
// patch sets stay off and the game keeps its own sizes.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zstd.h>

#include "cfg.h"
#include "game_profile.h"
#include "host.h"
#include "platform/platform.h"

#define BASE_W 1920
#define BASE_H 1080
#define SCENE_W 1600
#define SCENE_H 900
#define DTA_KIB 113664u      // DynamicTextureAllocatorMem, shipped
#define SCENE_MAX 16384      // per side, up to 16K on modern PC GPUs

int res_mtf_lines(void);                 // defined with the MTF wrap below
void res_mtf_size(uint32_t *w, uint32_t *h);
static int mtf_latch_boot_lines(void);

static struct {
    int decided;
    unsigned ow, oh, sw, sh;   // output and scene
    int scene_set;             // the scene differs from the game's 5/6 of the output
    int heapdef_ok;            // romfs.c serves the grown HeapDef
    int on;                    // res_init switched the patch sets on
} R;

static volatile uint32_t g_live_win_w, g_live_win_h, g_live_crop_w, g_live_crop_h;

void res_record_game_surface(uint32_t win_w, uint32_t win_h, int cx, int cy, int cw, int ch) {
    (void)cx;
    (void)cy;
    if (win_w > 0 && win_h > 0) {
        __atomic_store_n(&g_live_win_w, win_w, __ATOMIC_RELAXED);
        __atomic_store_n(&g_live_win_h, win_h, __ATOMIC_RELAXED);
    }
    if (cw > 0 && ch > 0) {
        __atomic_store_n(&g_live_crop_w, (uint32_t)cw, __ATOMIC_RELAXED);
        __atomic_store_n(&g_live_crop_h, (uint32_t)ch, __ATOMIC_RELAXED);
    } else if (win_w > 0 && win_h > 0) {
        __atomic_store_n(&g_live_crop_w, win_w, __ATOMIC_RELAXED);
        __atomic_store_n(&g_live_crop_h, win_h, __ATOMIC_RELAXED);
    }
}

static void decide(void) {
    static char last_out[64] = {0};
    static char last_scale[64] = {0};

    const char *o = cfg_value("TOTK_OUTPUT_RES");
    const char *s = cfg_value("TOTK_RENDER_SCALE");
    if (!o) o = "1920x1080";
    if (!s) s = "game";

    if (R.decided && !strcmp(o, last_out) && !strcmp(s, last_scale))
        return;
    R.decided = 1;
    snprintf(last_out, sizeof last_out, "%s", o);
    snprintf(last_scale, sizeof last_scale, "%s", s);

    R.ow = BASE_W;
    R.oh = BASE_H;
    unsigned w = 0, h = 0;
    char tail;
    if (sscanf(o, "%ux%u%c", &w, &h, &tail) == 2 && w >= 1280 && h >= 720 && w <= 7680 && h <= 4320) {
        R.ow = w & ~1u;
        R.oh = h & ~1u;
    } else {
        rt_log("resolution: TOTK_OUTPUT_RES=%s is not <width>x<height> in 1280x720..7680x4320; 1920x1080", o);
    }

    double k = 1.0;
    if (strcmp(s, "game")) {
        char *end = NULL;
        double val = strtod(s, &end);
        if (end && (*end == 'x' || *end == 'X')) {
            k = (R.ow >= 3840) ? (val * 0.5) : val; // 1x = 1080p, 2x = 4K, 3x = 6K, 4x = 8K
            R.scene_set = 1;
        } else if (val >= 1.0 && val <= 8.0 && val == (int)val && end != s && !*end) {
            k = (R.ow >= 3840) ? (val * 0.5) : val;
            R.scene_set = 1;
        } else if (end != s && !*end && val >= 25 && val <= 800) {
            k = val / 100.0;
            R.scene_set = 1;
        } else {
            rt_log("resolution: TOTK_RENDER_SCALE=%s is not game or a percentage/multiplier; using game", s);
        }
    }
    double sw = R.ow * k, sh = R.oh * k;
    double fit = fmin(1.0, fmin(SCENE_MAX / sw, SCENE_MAX / sh));
    if (fit < 1.0) R.scene_set = 1;
    R.sw = (unsigned)(sw * fit + 0.5) & ~1u;
    R.sh = (unsigned)(sh * fit + 0.5) & ~1u;
}

static int bigger(void) {
    decide();
    return R.ow != BASE_W || R.oh != BASE_H || R.scene_set;
}

static uint64_t totkns2_heap_extra_kib(void) {
    if (!game_profile_has(GAME_QUIRK_SCALE_RES_TIER)) return 0;
    const char *v = cfg_value("NS2_RESOLUTION");
    int lines = (v && strcmp(v, "original") != 0) ? atoi(v) : 0;
    if (lines <= 1440) return 0;
    // Switch 2 TotK ships 2560x1440 canvas (DynamicTextureAllocatorMem=208 MiB, Graphics=394 MiB).
    // 3840x2160 (4K) is 2.25x pixel area for both canvas and full-res DLAA scene targets -> +520 MiB safe headroom.
    return 532480ull;
}

uint64_t res_heap_extra_kib(void) {
    uint64_t ns2 = totkns2_heap_extra_kib();
    if (ns2) return ns2;
    if (!bigger()) return 0;
    double grow = fmax(0.0, (double)R.ow * R.oh / (BASE_W * BASE_H) - 1.0) +
                  fmax(0.0, (double)R.sw * R.sh / (SCENE_W * SCENE_H) - 1.0);
    if (grow <= 0) return 0;
    return (uint64_t)ceil(DTA_KIB * (1.0 + grow) / 1024.0) * 1024 - DTA_KIB;
}

uint64_t res_heap_extra_bytes(void) { return ((res_heap_extra_kib() << 10) + 0x1fffff) & ~0x1fffffull; }

// ---- the HeapDef table. BYML version 2..7, little endian ("YB"): a hash node is {u8 0xC1, u24 count} and count
// entries {u24 key index, u8 type, u32 value}; an int (type 0xD1) is stored in the entry, so a size changes in place.
typedef struct { uint8_t *p; size_t n; uint32_t keys; } Byml;

static int u32_at(const Byml *b, size_t off, uint32_t *v) {
    if (off + 4 > b->n) return 0;
    memcpy(v, b->p + off, 4);
    return 1;
}

static const char *key_name(const Byml *b, uint32_t k) {
    uint32_t head, at;
    if (!u32_at(b, b->keys, &head) || (head & 0xff) != 0xc2 || k >= head >> 8 || !u32_at(b, b->keys + 4 + 4 * k, &at) ||
        b->keys + at >= b->n || !memchr(b->p + b->keys + at, 0, b->n - b->keys - at))
        return NULL;
    return (const char *)b->p + b->keys + at;
}

// The offset of the value of hash node `node`'s entry `name`, which must have type `type`; 0 when there is none.
static size_t field(const Byml *b, uint32_t node, const char *name, uint8_t type) {
    uint32_t head;
    if (!u32_at(b, node, &head) || (head & 0xff) != 0xc1) return 0;
    for (uint32_t i = 0; i < head >> 8; i++) {
        uint32_t e;
        if (!u32_at(b, node + 4 + 8 * (size_t)i, &e)) return 0;
        const char *k = key_name(b, e & 0xffffff);
        if (k && !strcmp(k, name)) return e >> 24 == type ? node + 8 + 8 * (size_t)i : 0;
    }
    return 0;
}

static size_t heap_size_field(const Byml *b, uint32_t heaps, const char *heap) {
    size_t at = field(b, heaps, heap, 0xc1);
    uint32_t node;
    return at && u32_at(b, at, &node) ? field(b, node, "Size", 0xd1) : 0;
}

int res_heapdef_build(const void *in, size_t n, void **out, size_t *out_n) {
    uint64_t extra = res_heap_extra_kib();
    *out = NULL;
    if (!extra) return 0;
    if (ZSTD_getDictID_fromFrame(in, n)) {
        rt_log("resolution: the HeapDef table needs a zstd dictionary; the game keeps its own resolution");
        return 0;
    }
    unsigned long long raw = ZSTD_getFrameContentSize(in, n);
    if (raw == ZSTD_CONTENTSIZE_UNKNOWN || raw == ZSTD_CONTENTSIZE_ERROR || raw > (64u << 20)) {
        rt_log("resolution: the HeapDef table is not a zstd frame with a size; the game keeps its own resolution");
        return 0;
    }
    Byml b = {malloc((size_t)raw), (size_t)raw, 0};
    if (!b.p) return 0;
    size_t got = ZSTD_decompress(b.p, b.n, in, n);
    uint32_t root, heaps = 0;
    uint16_t ver = 0;
    if (!ZSTD_isError(got) && got == b.n && b.n >= 16) memcpy(&ver, b.p + 2, 2);
    size_t heaps_at = 0, dta_at = 0, gfx_at = 0;
    if (ver >= 2 && ver <= 7 && !memcmp(b.p, "YB", 2) && u32_at(&b, 4, &b.keys) && u32_at(&b, 12, &root) &&
        (heaps_at = field(&b, root, "Heaps", 0xc1)) && u32_at(&b, heaps_at, &heaps)) {
        dta_at = heap_size_field(&b, heaps, "DynamicTextureAllocatorMem");
        gfx_at = heap_size_field(&b, heaps, "Graphics");
    }
    if (!dta_at || !gfx_at) {
        rt_log("resolution: the HeapDef table has no DynamicTextureAllocatorMem / Graphics sizes; the game keeps its own "
               "resolution");
        free(b.p);
        return 0;
    }
    int32_t dta, gfx;
    memcpy(&dta, b.p + dta_at, 4);
    memcpy(&gfx, b.p + gfx_at, 4);
    int32_t dta2 = dta + (int32_t)extra, gfx2 = gfx + (int32_t)extra;
    memcpy(b.p + dta_at, &dta2, 4);
    memcpy(b.p + gfx_at, &gfx2, 4);
    size_t cap = ZSTD_compressBound(b.n);
    void *z = malloc(cap);
    size_t zn = z ? ZSTD_compress(z, cap, b.p, b.n, 9) : 0;
    free(b.p);
    if (!z || ZSTD_isError(zn)) {
        free(z);
        return 0;
    }
    *out = z;
    *out_n = zn;
    rt_log("resolution: HeapDef DynamicTextureAllocatorMem %d -> %d KiB, Graphics %d -> %d KiB", dta, dta2, gfx, gfx2);
    return 1;
}

void res_heapdef_served(void) { R.heapdef_ok = 1; }

// ---- start: the patch page and the sets
static uint64_t pack(unsigned w, unsigned h) { return (uint64_t)h << 32 | w; }

void res_init(void) {
    if (!game_profile_has(GAME_QUIRK_TOTK_PATCH_RES)) {
        const RtGameProfile *gp = game_profile();
        int is_mtf = (gp->short_name && !strcmp(gp->short_name, "mtf"));
        int lines = mtf_latch_boot_lines();
        if (game_profile_has(GAME_QUIRK_SCALE_RES_TIER)) {
            int is_botw = game_profile_has(GAME_QUIRK_BOTW_NS2_ROMFS);
            if (!is_botw && res_heap_extra_kib() > 0) fs_init();
            uint32_t ow = 0, oh = 0;
            res_totkns2_output_size(&ow, &oh);
            float sc = res_totkns2_live_scene_scale();
            uint32_t sw = (uint32_t)lroundf((float)ow * sc) & ~1u;
            uint32_t sh = (uint32_t)lroundf((float)oh * sc) & ~1u;
            if (is_botw) {
                rt_log("resolution: Switch 2 BotW canvas %ux%u, initial 3D scene %ux%u (%.0f%%; heap +%llu KiB, DynamicTextureAllocator hook)",
                       ow, oh, sw, sh, (double)sc * 100.0, (unsigned long long)res_heap_extra_kib());
            } else {
                rt_log("resolution: Switch 2 TotK canvas %ux%u, initial 3D scene %ux%u (%.0f%%; heap +%llu KiB, HeapDef=%s)",
                       ow, oh, sw, sh, (double)sc * 100.0, (unsigned long long)res_heap_extra_kib(),
                       R.heapdef_ok ? "grown" : "stock");
            }
            return;
        }
        rt_log("resolution: Universal NS2 live hooks active for %s (Docked %ux%u, Handheld %ux%u)",
               gp->display_name, gp->docked_w, gp->docked_h, gp->handheld_w, gp->handheld_h);
        if (is_mtf) {
            int mtf_res = rt_patch_set("mtf_res");
            if (lines > 0) {
                uint32_t tw = ((uint32_t)lines * 16u / 9u) & ~1u;
                uint32_t th = (uint32_t)lines & ~1u;
                uint32_t packed = (th << 16) | tw;
                if (mtf_res >= 0) {
                    memcpy(rt_patch_page() + 64, &packed, sizeof packed);
                    rt_patch_switch(mtf_res, 1);
                }
                rt_log("resolution: MTF internal frame %d lines (%ux%u, 16:9); Original keeps the console size", lines,
                       tw, th);
            } else {
                if (mtf_res >= 0) rt_patch_switch(mtf_res, 0);
                rt_log("resolution: MTF internal frame unchanged (NS2_RESOLUTION=original)");
            }
        }
        return;
    }
    if (!bigger()) {
        rt_log("resolution: the game's own (output 1920x1080, scene 1600x900)");
        return;
    }
    int output = rt_patch_set("output"), scene = rt_patch_set("scene");
    if (output < 0 || scene < 0) {
        rt_log("resolution: the generated C has no output and scene patch sets; the game keeps its own resolution");
        return;
    }
    fs_init();   // romfs.c serves the grown HeapDef from here on (res_heapdef_served)
    if (res_heap_extra_kib() && !R.heapdef_ok) {   // sizes at or below the shipped ones fit the shipped heaps
        rt_log("resolution: no grown HeapDef table; the game keeps its own resolution");
        return;
    }
    uint8_t *page = rt_patch_page();
    double k = RT_V143 ? (double)R.ow / BASE_W : 1.0;   // 1.4.3's own scaling of the scene with the output width
    int scene_on = R.scene_set || (!RT_V143 && (R.ow != BASE_W || R.oh != BASE_H));
    float sc[2] = {(float)(R.sw / k), (float)(R.sh / k)};
    uint64_t out = pack(R.ow, R.oh), none = 0;
    memcpy(page + 16, sc, sizeof sc);
    memcpy(page + 32, &out, 8);
    memcpy(page + 40, &none, 8);
    memcpy(page + 48, &out, 8);
    rt_patch_switch(output, R.ow != BASE_W || R.oh != BASE_H);
    rt_patch_switch(scene, scene_on);
    R.on = 1;
    // Another shape than 16:9 (more than 1% off): the camera takes the output's ratio (recomp/patches-v121.txt and
    // patches-v143.txt, set aspect), so a 21:9 output shows more of the world at the sides instead of a stretched 16:9 view. The HUD's layouts
    // for that shape come from romfs-patches-<w>x<h> (romfs.c overlay_init, tools/make_romfs_patches.py --aspect).
    double ratio = (double)R.ow / R.oh, game = (double)BASE_W / BASE_H;
    int aspect = rt_patch_set("aspect");
    if (!res_is_16x9(R.ow, R.oh)) {
        if (aspect < 0) {
            rt_log("resolution: output %ux%u is not 16:9 and this game version has no camera aspect patch; the view "
                   "is stretched", R.ow, R.oh);
        } else {
            float r = (float)ratio;
            memcpy(page + 56, &r, sizeof r);
            rt_patch_switch(aspect, 1);
            rt_log("resolution: camera aspect ratio %.4f (16:9 is %.4f)", ratio, game);
        }
    } else {
        rt_patch_switch(aspect, 0);   // the page holds no ratio
    }
    rt_log("resolution: output %ux%u, scene %ux%u%s; texture heap +%llu KiB", R.ow, R.oh, R.sw, R.sh,
           scene_on ? "" : " (the game's own 5/6 of the output)", (unsigned long long)res_heap_extra_kib());
}

// 16:9 within 1% (1366x768 counts): the shape the game's own layouts and camera are made for.
int res_is_16x9(unsigned w, unsigned h) {
    double rel = ((double)w / h) / ((double)BASE_W / BASE_H);
    return rel >= 0.99 && rel <= 1.01;
}

// The game resolution asks for a romfs-patches-<w>x<h> overlay: it is not 16:9 and the game version has the camera
// aspect patch (set aspect); the UI layouts of another shape only fit a camera that follows the same shape.
int res_wants_wide_overlay(const unsigned out[2]) {
    return !res_is_16x9(out[0], out[1]) && rt_patch_set("aspect") >= 0;
}

// Field of view (TOTK_FOV, percent of the game's own, 70..140, live): the camera's vertical view angle times the
// factor on page +60 (recomp/patches-v143.txt, set fov). The horizontal angle follows through the aspect ratio. 100
// switches the set off, so the camera code is the game's own. Runs on a settings change (gfx_present.c
// window_settings_live), the first time at the first present.
#define FOV_MIN 70
#define FOV_MAX 140
void res_fov_live(void) {
    static int set = -2, shown = 100;
    if (set == -2) set = rt_patch_set("fov");
    int pct = cfg_int("TOTK_FOV");
    pct = pct < FOV_MIN ? FOV_MIN : pct > FOV_MAX ? FOV_MAX : pct;
    if (pct == shown) return;
    shown = pct;
    if (set < 0) {
        if (game_profile_has(GAME_QUIRK_TOTK_PATCH_RES))
            rt_log("resolution: this game version has no field-of-view patch; TOTK_FOV=%d does nothing", pct);
        return;
    }
    float k = pct / 100.0f;
    memcpy((uint8_t *)rt_patch_page() + 60, &k, sizeof k);   // before the switch: a site that sees it on reads k
    rt_patch_switch(set, pct != 100);
    rt_log("resolution: field of view %d%% of the game's", pct);
}

void res_wanted(unsigned out[2]) {
    decide();
    out[0] = R.ow, out[1] = R.oh;
}

// Display size reported to the guest (nn::oe / nn::vi). TotK uses OUTPUT_RES. MTF/MKW-style titles compose their
// own frame and present crop — lying that the display is 4K while the crop is still 1440p is what looked zoomed
// on the title screen (center of a wider virtual display). Prefer the live crop, then NS2_RESOLUTION, then docked.
void res_display_size(unsigned out[2]) {
    if (!out) return;
    if (game_profile_has(GAME_QUIRK_TOTK_PATCH_RES)) {
        res_wanted(out);
        if (!out[0] || !out[1]) {
            out[0] = game_profile()->docked_w;
            out[1] = game_profile()->docked_h;
        }
        return;
    }
    if (game_profile_has(GAME_QUIRK_SCALE_RES_TIER)) {
        uint32_t tw = 0, th = 0;
        res_totkns2_output_size(&tw, &th);
        out[0] = tw;
        out[1] = th;
        return;
    }
    uint32_t tw = 0, th = 0;
    res_mtf_size(&tw, &th);
    if (tw && th) {
        out[0] = tw;
        out[1] = th;
        return;
    }
    const RtGameProfile *gp = game_profile();
    if (gp && gp->short_name && !strcmp(gp->short_name, "mtf")) {
        uint32_t cw = __atomic_load_n(&g_live_crop_w, __ATOMIC_RELAXED);
        uint32_t ch = __atomic_load_n(&g_live_crop_h, __ATOMIC_RELAXED);
        if (cw >= 640 && ch >= 360) {
            out[0] = cw;
            out[1] = ch;
            return;
        }
    }
    out[0] = gp->docked_w;
    out[1] = gp->docked_h;
}

void res_sizes(unsigned out[2], unsigned scene[2]) {
    if (game_profile_has(GAME_QUIRK_SCALE_RES_TIER)) {
        uint32_t ow = 2560, oh = 1440;
        res_totkns2_output_size(&ow, &oh);
        float sc = res_totkns2_live_scene_scale();
        if (out) { out[0] = ow; out[1] = oh; }
        if (scene) {
            scene[0] = ((uint32_t)lroundf((float)ow * sc)) & ~1u;
            scene[1] = ((uint32_t)lroundf((float)oh * sc)) & ~1u;
        }
        return;
    }
    decide();
    out[0] = R.ow ? R.ow : BASE_W;
    out[1] = R.oh ? R.oh : BASE_H;
    scene[0] = R.sw ? R.sw : SCENE_W;
    scene[1] = R.sh ? R.sh : SCENE_H;
}

void res_apply_live(void) {
    static int init = 0;
    static int prev_handheld = -1;
    static char prev_out[64] = {0};

    const char *op = cfg_value("NS2_OPERATION_MODE");
    int hh = (op && !strcmp(op, "handheld")) ? 1 : 0;
    const char *out_res = cfg_value("NS2_OUTPUT_RES");

    if (!init) {
        init = 1;
        prev_handheld = hh;
        if (out_res) snprintf(prev_out, sizeof prev_out, "%s", out_res);
        decide();
        // Synchronize window size on initial startup if set
        if (out_res && !cfg_bool("NS2_FULLSCREEN") && strcmp(cfg_value("NS2_WINDOW_SIZE"), out_res) != 0) {
            cfg_set("NS2_WINDOW_SIZE", out_res);
        }
        return;
    }

    int notify_mode = (hh != prev_handheld);
    if (notify_mode) prev_handheld = hh;

    int out_changed = out_res && strcmp(out_res, prev_out) != 0;
    if (out_changed) {
        snprintf(prev_out, sizeof prev_out, "%s", out_res);
        R.decided = 0;
        decide();
        // Keep host window swapchain synchronized with Output Resolution when windowed
        if (!cfg_bool("NS2_FULLSCREEN") && strcmp(cfg_value("NS2_WINDOW_SIZE"), out_res) != 0) {
            cfg_set("NS2_WINDOW_SIZE", out_res);
        }
        notify_mode = 1;
    }
    if (notify_mode) ov_notify_operation_mode_changed();
}

void res_live_snapshot(unsigned win_sz[2], unsigned crop_sz[2], unsigned out_tgt[2], int *handheld) {
    uint32_t ww = __atomic_load_n(&g_live_win_w, __ATOMIC_RELAXED);
    uint32_t wh = __atomic_load_n(&g_live_win_h, __ATOMIC_RELAXED);
    uint32_t cw = __atomic_load_n(&g_live_crop_w, __ATOMIC_RELAXED);
    uint32_t ch = __atomic_load_n(&g_live_crop_h, __ATOMIC_RELAXED);
    if (win_sz) {
        win_sz[0] = ww ? ww : game_profile()->docked_w;
        win_sz[1] = wh ? wh : game_profile()->docked_h;
    }
    if (crop_sz) {
        crop_sz[0] = cw ? cw : (ww ? ww : game_profile()->docked_w);
        crop_sz[1] = ch ? ch : (wh ? wh : game_profile()->docked_h);
    }
    if (out_tgt) {
        decide();
        out_tgt[0] = R.ow;
        out_tgt[1] = R.oh;
    }
    if (handheld) {
        const char *op = cfg_value("NS2_OPERATION_MODE");
        *handheld = (op && !strcmp(op, "handheld")) ? 1 : 0;
    }
}

// ---- MTF internal frame resolution (NS2_RESOLUTION), same idea as MKW's GParam line counts.
// Mario Tennis Fever picks a 16:9 frame in subsdk0 f_700205e8fc, then scale mode 1/2 at
// *(*(0x7002560000+0xef0)) shrinks it (mode 2 -> 2/3). Stock docked ends at 1706x960.
#define MTF_LINES_MAX 2160

static int g_mtf_boot_lines = -1;
static volatile uint32_t g_mtf_base_w, g_mtf_base_h, g_mtf_tgt_w, g_mtf_tgt_h;

static int parse_mtf_lines_cfg(void) {
    const char *v = cfg_value("NS2_RESOLUTION");
    if (!v || !strcmp(v, "original")) return 0;
    int lines = atoi(v);
    if (lines < 360) return 0;
    return lines > MTF_LINES_MAX ? MTF_LINES_MAX : lines & ~1;
}

static int mtf_latch_boot_lines(void) {
    int lines = parse_mtf_lines_cfg();
    __atomic_store_n(&g_mtf_boot_lines, lines, __ATOMIC_RELAXED);
    return lines;
}

static int is_temporal_upscaler(const char *up) {
    return up && (!strcmp(up, "dlss") || !strcmp(up, "fsr4") || !strcmp(up, "fsr3") || !strcmp(up, "xess"));
}

int res_preset_scale_pct(const char *preset) {
    if (!preset || !*preset) return 67;
    if (!strcmp(preset, "native")) return 100;
    if (!strcmp(preset, "ultra_quality")) return 77;
    if (!strcmp(preset, "quality")) return 67;
    if (!strcmp(preset, "balanced")) return 59;
    if (!strcmp(preset, "performance")) return 50;
    if (!strcmp(preset, "ultra_performance")) return 33;
    return 67;
}

int res_preset_to_lines(const char *preset) {
    if (!preset || !*preset) return 2160;
    if (!strcmp(preset, "performance") || !strcmp(preset, "ultra_performance")) return 1080;
    if (!strcmp(preset, "balanced")) return 1440;
    return 2160; // native / ultra_quality / quality -> Switch 2 Tier 0 (3840x2160 canvas, 2560x1440 3D scene)
}

int res_upscaler_preset_lines(void) {
    const char *up = cfg_value("NS2_UPSCALER");
    if (!is_temporal_upscaler(up)) return 2160;
    return res_preset_to_lines(cfg_value("NS2_UPSCALER_PRESET"));
}

// ---- Switch 2 Zelda Native Output Canvas (720p/900p/1080p/1440p/4K) + Live 3D Scene Scale Hooks
// Applies to both Switch 2 TotK (1.4.3) and Switch 2 BotW (1.9.0 / WildWinds).
// Both games allocate a 3840x2160 NVN swapchain and compose docked frames at 2560x1440 by default.
// BotW 1.9.0 sizes its DynamicTextureAllocator directly in code (f_7000b8f2bc, 460 MiB) rather than via a RomFS
// HeapDef.byml.zs, so 4K is unlocked directly on BotW without waiting for R.heapdef_ok.
void res_totkns2_output_size(uint32_t *w, uint32_t *h) {
    int lines = res_mtf_lines();
    uint32_t ow = 2560, oh = 1440;
    if (lines >= 2160) {
        if (game_profile_has(GAME_QUIRK_BOTW_NS2_ROMFS) || R.heapdef_ok || !res_heap_extra_kib()) {
            ow = 3840; oh = 2160;
        } else {
            ow = 2560; oh = 1440;
        }
    } else if (lines >= 1440 || lines <= 0) {
        ow = 2560; oh = 1440;
    } else if (lines >= 1080) {
        ow = 1920; oh = 1080;
    } else if (lines >= 900) {
        ow = 1600; oh = 900;
    } else {
        ow = 1280; oh = 720;
    }
    if (w) *w = ow;
    if (h) *h = oh;
}

float res_totkns2_live_scene_scale(void) {
    float sc = 1.0f;
    const char *up = cfg_value("NS2_UPSCALER");
    if (is_temporal_upscaler(up)) {
        // Temporal upscalers (DLSS, FSR 4, FSR 3.1, XeSS 2) drive internal 3D render scale automatically from
        // NS2_UPSCALER_PRESET (Quality preset) so there is never a duplicate/conflicting 3D render scale override.
        const char *p = cfg_value("NS2_UPSCALER_PRESET");
        if (!p || !*p || !strcmp(p, "quality")) sc = 2.0f / 3.0f;
        else if (!strcmp(p, "native")) sc = 1.0f;
        else if (!strcmp(p, "ultra_quality")) sc = 1.0f / 1.3f;
        else if (!strcmp(p, "balanced")) sc = 10.0f / 17.0f;
        else if (!strcmp(p, "performance")) sc = 0.5f;
        else if (!strcmp(p, "ultra_performance")) sc = 1.0f / 3.0f;
        else sc = 2.0f / 3.0f;
    } else {
        // Spatial / off modes (fsr, nis, mako, bilinear, off) always render 3D at 100% of NS2_RESOLUTION.
        sc = 1.0f;
    }
    uint32_t ow = 2560, oh = 1440;
    res_totkns2_output_size(&ow, &oh);
    float min_sc = ow ? (640.0f / (float)ow) : 0.333334f;
    if (sc < min_sc) sc = min_sc;
    if (sc > 1.0f) sc = 1.0f;
    return sc;
}

static uint8_t totkns2_res_enum(uint32_t w, uint32_t h) {
    if (w == 3840 && h == 2160) return 6;
    if (w == 2560 && h == 1440) return 5;
    if (w == 1920 && h == 1080) return 4;
    if (w == 1600 && h == 900) return 3;
    if (w == 1280 && h == 720) return 2;
    return 7;
}

extern void __real_f_700094e210(Cpu *c) __attribute__((weak));
extern void __real_f_70006104c0(Cpu *c) __attribute__((weak));
extern void __real_f_70006b8580(Cpu *c) __attribute__((weak));
extern void __real_f_70006bb348(Cpu *c) __attribute__((weak));

void __wrap_f_70006bb348(Cpu *c) {
    uint64_t self = c->x[0];
    if (__real_f_70006bb348) __real_f_70006bb348(c);
    else {
        GuestFn orig = rt_dispatch_lookup(0x70006bb348ull);
        if (orig) orig(c);
    }
    if (!game_profile_has(GAME_QUIRK_SCALE_RES_TIER) || !self || !plat_mem_readable(self + 0xe10ull, 12)) return;
    uint32_t ow = 2560, oh = 1440;
    res_totkns2_output_size(&ow, &oh);
    float fw = (float)ow, fh = (float)oh;
    uint32_t bw = 0, bh = 0;
    memcpy(&bw, &fw, 4);
    memcpy(&bh, &fh, 4);
    ST32(self + 0xe10ull, bw);
    ST32(self + 0xe14ull, bw);
    ST32(self + 0xe18ull, bh);
}

void __wrap_f_700094e210(Cpu *c) {
    uint64_t disp = c->x[0];
    if (__real_f_700094e210) __real_f_700094e210(c);
    else {
        GuestFn orig = rt_dispatch_lookup(0x700094e210ull);
        if (orig) orig(c);
    }
    if (!game_profile_has(GAME_QUIRK_SCALE_RES_TIER) || !disp || !plat_mem_readable(disp, 0x520)) return;
    uint32_t ow = 2560, oh = 1440;
    res_totkns2_output_size(&ow, &oh);
    uint8_t en = totkns2_res_enum(ow, oh);
    uint64_t packed = ((uint64_t)oh << 32) | (uint64_t)ow;

    uint32_t orig_w10 = LD32(disp + 0x10ull), orig_h10 = LD32(disp + 0x14ull);
    uint32_t orig_wf4 = LD32(disp + 0xf4ull), orig_hf4 = LD32(disp + 0xf8ull);
    uint32_t orig_w500 = LD32(disp + 0x500ull), orig_h500 = LD32(disp + 0x504ull);
    float orig_sx = 0.0f, orig_sy = 0.0f;
    uint32_t sx_bits = LD32(disp + 0x2d4ull), sy_bits = LD32(disp + 0x2d8ull);
    memcpy(&orig_sx, &sx_bits, 4);
    memcpy(&orig_sy, &sy_bits, 4);

    // Patch all 5 docked resolution tables (8 slots x 12 bytes each: u32 w, u32 h, u8 enum)
    static const uint32_t tbl_offs[5] = {0xf4u, 0x154u, 0x1b4u, 0x214u, 0x274u};
    for (int t = 0; t < 5; t++) {
        for (int s = 0; s < 8; s++) {
            uint64_t ea = disp + tbl_offs[t] + (uint64_t)s * 12ull;
            ST64(ea, packed);
            ST8(ea + 8ull, en);
        }
    }
    // Set all 3 docked GraphicsScale tier scale pairs to (1.0f, 1.0f) so output & max scene equal ow x oh
    const uint32_t one_f = 0x3f800000u;
    for (int k = 0; k < 6; k++) ST32(disp + 0x2d4ull + (uint64_t)k * 4ull, one_f);
    ST64(disp + 0x10ull, packed);
    ST8(disp + 0x18ull, en);
    ST64(disp + 0x508ull, packed);
    uint32_t flags = LD32(disp + 0x8ull);
    ST32(disp + 0x8ull, flags | 0x200000u);

    rt_log("resolution: Switch 2 DisplayConfig patched -> %ux%u (enum %u; was +0x10=%ux%u +0xf4=%ux%u +0x500=%ux%u tier0=%.3fx%.3f)",
           ow, oh, (unsigned)en, orig_w10, orig_h10, orig_wf4, orig_hf4, orig_w500, orig_h500,
           (double)orig_sx, (double)orig_sy);
}

void __wrap_f_70006104c0(Cpu *c) {
    if (game_profile_has(GAME_QUIRK_SCALE_RES_TIER) && (uint32_t)c->x[2] == 0 && c->x[1] &&
        plat_mem_readable(c->x[1], 8)) {
        uint32_t ow = 2560, oh = 1440;
        res_totkns2_output_size(&ow, &oh);
        ST32(c->x[1], ow);
        ST32(c->x[1] + 4ull, oh);
    }
    if (__real_f_70006104c0) __real_f_70006104c0(c);
    else {
        GuestFn orig = rt_dispatch_lookup(0x70006104c0ull);
        if (orig) orig(c);
    }
}

void __wrap_f_70006b8580(Cpu *c) {
    if (__real_f_70006b8580) __real_f_70006b8580(c);
    else {
        GuestFn orig = rt_dispatch_lookup(0x70006b8580ull);
        if (orig) orig(c);
    }
    if (!game_profile_has(GAME_QUIRK_SCALE_RES_TIER)) return;
    static float last_scale = -1.0f;
    float sc = res_totkns2_live_scene_scale();
    uint32_t bits = 0;
    memcpy(&bits, &sc, 4);
    uint32_t orig_flag = (uint32_t)(c->x[0] >> 32);
    uint32_t flag = (sc != last_scale || orig_flag == 0u) ? 0u : 2u;
    if (sc != last_scale) {
        last_scale = sc;
        uint32_t ow = 2560, oh = 1440;
        res_totkns2_output_size(&ow, &oh);
        uint32_t sw = ((uint32_t)lroundf((float)ow * sc)) & ~1u;
        uint32_t sh = ((uint32_t)lroundf((float)oh * sc)) & ~1u;
        rt_log("resolution: Switch 2 live 3D scene scale -> %.1f%% (%ux%u -> %ux%u, dynamic-res locked)",
               (double)sc * 100.0, sw, sh, ow, oh);
    }
    c->x[0] = ((uint64_t)flag << 32) | (uint64_t)bits;
}

// ---- Switch 2 BotW (1.9.0 / WildWinds) Native Output Canvas (720p..4K) + Live 3D Scene Scale Hooks
// Switch 2 BotW v1.9.0 allocates a 3840x2160 NVN swapchain (0x7001f314e0 -> GameFrameworkNvn::CreateArg +0x04/+0x08)
// and composes docked output at 2560x1440 (0x7001f314f0 -> CreateArg +0x1c/+0x20, uking::getDockedResolution f_7000f390cc,
// gsys::SystemTask::setScreenSize f_7000d2cdb4, GameFrameworkNvn::setWindowCrop f_7000b53c34, and
// uking::RenderMgr::applyOutputResolutionMode f_7000f3d9fc). Per-frame 3D dynamic resolution runs in
// uking::RenderMgr::updateDynamicResolutionAndScene (f_7000f3e1b8), which drives view[i]+0x28a0/0x28a4 ->
// f_7000d2239c -> f_7000d22b6c -> agl::utl::DynamicTextureAllocator::alloc (f_7000b8f80c) so 3D targets allocate at
// real scaled sw x sh and scale cleanly into ow x oh through DLSS / FSR 4 / FSR 3.1 / XeSS 2.
extern void __real_f_7000b4bd40(Cpu *c) __attribute__((weak));
extern void __real_f_7000f390cc(Cpu *c) __attribute__((weak));
extern void __real_f_7000b8f2bc(Cpu *c) __attribute__((weak));
extern void __real_f_7000d2cdb4(Cpu *c) __attribute__((weak));
extern void __real_f_7000b53c34(Cpu *c) __attribute__((weak));
extern void __real_f_7000f3d9fc(Cpu *c) __attribute__((weak));
extern void __real_f_7000f3e1b8(Cpu *c) __attribute__((weak));

static int botwns2_is_handheld(void) {
    const char *op = cfg_value("NS2_OPERATION_MODE");
    return op && !strcmp(op, "handheld");
}

void __wrap_f_7000b4bd40(Cpu *c) {
    if (game_profile_has(GAME_QUIRK_BOTW_NS2_ROMFS) && !botwns2_is_handheld()) {
        uint32_t ow = 2560, oh = 1440;
        res_totkns2_output_size(&ow, &oh);
        uint32_t orig_w = 0, orig_h = 0;
        if (c->x[1] && plat_mem_readable(c->x[1] + 0x1cull, 8)) {
            orig_w = LD32(c->x[1] + 0x1cull);
            orig_h = LD32(c->x[1] + 0x20ull);
            ST32(c->x[1] + 0x1cull, ow);
            ST32(c->x[1] + 0x20ull, oh);
        }
        if (plat_mem_readable(0x7001f314f0ull, 8)) {
            ST32(0x7001f314f0ull, ow);
            ST32(0x7001f314f4ull, oh);
        }
        rt_log("resolution: Switch 2 BotW GameFrameworkNvn canvas patched -> %ux%u (was %ux%u)",
               ow, oh, orig_w, orig_h);
    }
    if (__real_f_7000b4bd40) __real_f_7000b4bd40(c);
    else {
        GuestFn orig = rt_dispatch_lookup(0x7000b4bd40ull);
        if (orig) orig(c);
    }
}

void __wrap_f_7000f390cc(Cpu *c) {
    if (__real_f_7000f390cc) __real_f_7000f390cc(c);
    else {
        GuestFn orig = rt_dispatch_lookup(0x7000f390ccull);
        if (orig) orig(c);
    }
    if (!game_profile_has(GAME_QUIRK_BOTW_NS2_ROMFS) || botwns2_is_handheld()) return;
    if (c->x[0] && plat_mem_readable(c->x[0], 8)) {
        uint32_t ow = 2560, oh = 1440;
        res_totkns2_output_size(&ow, &oh);
        ST32(c->x[0], ow);
        ST32(c->x[0] + 4ull, oh);
    }
}

void __wrap_f_7000b8f2bc(Cpu *c) {
    if (game_profile_has(GAME_QUIRK_BOTW_NS2_ROMFS)) {
        uint32_t ow = 2560, oh = 1440;
        res_totkns2_output_size(&ow, &oh);
        if ((uint64_t)ow * (uint64_t)oh > 2560ull * 1440ull && c->x[2] == 0x1cc00000ull) {
            uint64_t orig_sz = c->x[2];
            uint64_t new_sz = orig_sz + (256ull << 20);   // 460 MiB -> 716 MiB for full native 4K G-buffer + HDR targets
            c->x[2] = new_sz;
            rt_log("resolution: Switch 2 BotW DynamicTextureAllocator pool0 grown %llu -> %llu MiB (for %ux%u)",
                   (unsigned long long)(orig_sz >> 20), (unsigned long long)(new_sz >> 20), ow, oh);
        }
    }
    if (__real_f_7000b8f2bc) __real_f_7000b8f2bc(c);
    else {
        GuestFn orig = rt_dispatch_lookup(0x7000b8f2bcull);
        if (orig) orig(c);
    }
}

void __wrap_f_7000d2cdb4(Cpu *c) {
    if (game_profile_has(GAME_QUIRK_BOTW_NS2_ROMFS) && !botwns2_is_handheld() &&
        (uint32_t)c->x[1] == 0u && c->x[2] && plat_mem_readable(c->x[2], 8)) {
        uint32_t ow = 2560, oh = 1440;
        res_totkns2_output_size(&ow, &oh);
        ST32(c->x[2], ow);
        ST32(c->x[2] + 4ull, oh);
    }
    if (__real_f_7000d2cdb4) __real_f_7000d2cdb4(c);
    else {
        GuestFn orig = rt_dispatch_lookup(0x7000d2cdb4ull);
        if (orig) orig(c);
    }
}

void __wrap_f_7000b53c34(Cpu *c) {
    if (game_profile_has(GAME_QUIRK_BOTW_NS2_ROMFS) && !botwns2_is_handheld() &&
        (uint32_t)c->x[1] == 0u && (uint32_t)c->x[2] == 0u &&
        (uint32_t)c->x[3] >= 640u && (uint32_t)c->x[4] >= 360u) {
        uint32_t ow = 2560, oh = 1440;
        res_totkns2_output_size(&ow, &oh);
        c->x[3] = ow;
        c->x[4] = oh;
    }
    if (__real_f_7000b53c34) __real_f_7000b53c34(c);
    else {
        GuestFn orig = rt_dispatch_lookup(0x7000b53c34ull);
        if (orig) orig(c);
    }
}

void __wrap_f_7000f3d9fc(Cpu *c) {
    uint64_t self = c->x[0];
    if (__real_f_7000f3d9fc) __real_f_7000f3d9fc(c);
    else {
        GuestFn orig = rt_dispatch_lookup(0x7000f3d9fcull);
        if (orig) orig(c);
    }
    if (!game_profile_has(GAME_QUIRK_BOTW_NS2_ROMFS) || botwns2_is_handheld() || !self) return;
    if (!plat_mem_readable(self + 0x1210ull, 8)) return;
    uint32_t ow = 2560, oh = 1440;
    res_totkns2_output_size(&ow, &oh);
    float fw = (float)ow;
    uint32_t bw = 0;
    memcpy(&bw, &fw, 4);
    ST32(self + 0x1210ull, bw);
    ST32(self + 0x1214ull, bw);
    if (plat_mem_readable(self + 0x158ull, 8)) {
        uint64_t p0 = LD64(self + 0x158ull);
        if (p0 && plat_mem_readable(p0, 8)) {
            uint64_t p1 = LD64(p0);
            if (p1 && plat_mem_readable(p1 + 0x51f8ull, 8)) {
                uint64_t p2 = LD64(p1 + 0x51f8ull);
                if (p2 && plat_mem_readable(p2 + 0x970ull, 4)) {
                    float inv_w = 1920.0f / fw;
                    uint32_t ib = 0;
                    memcpy(&ib, &inv_w, 4);
                    ST32(p2 + 0x970ull, ib);
                }
            }
        }
    }
    static uint32_t logged_ow, logged_oh;
    if (logged_ow != ow || logged_oh != oh) {
        logged_ow = ow;
        logged_oh = oh;
        rt_log("resolution: Switch 2 BotW RenderMgr output canvas locked -> %ux%u", ow, oh);
    }
}

void __wrap_f_7000f3e1b8(Cpu *c) {
    uint64_t self = c->x[0];
    uint32_t stage = (uint32_t)c->x[1];
    int active = game_profile_has(GAME_QUIRK_BOTW_NS2_ROMFS) && !botwns2_is_handheld() &&
                 stage == 0u && self && plat_mem_readable(self + 0x280ull, 8) &&
                 plat_mem_readable(self + 0x1210ull, 0x20);
    uint32_t ow = 2560, oh = 1440, sw = 2560, sh = 1440;
    float sc = 1.0f;
    if (active) {
        res_totkns2_output_size(&ow, &oh);
        sc = res_totkns2_live_scene_scale();
        sw = (sc >= 0.9999f) ? ow : (((uint32_t)lroundf((float)ow * sc)) & ~1u);
        sh = (sc >= 0.9999f) ? oh : (((uint32_t)lroundf((float)oh * sc)) & ~1u);
        if (sw < 640u) sw = 640u;
        if (sh < 360u) sh = 360u;
        if (sw > ow) sw = ow;
        if (sh > oh) sh = oh;

        // Disable BotW's built-in GPU-time DRS oscillator (bit 21) and forced 0.5/0.75 flags (0x1800)
        uint32_t f284 = LD32(self + 0x284ull);
        f284 &= ~((1u << 21) | 0x1800u);
        ST32(self + 0x284ull, f284);

        float fw = (float)ow;
        uint32_t bw = 0, bs = 0;
        memcpy(&bw, &fw, 4);
        memcpy(&bs, &sc, 4);
        ST32(self + 0x1210ull, bw);
        ST32(self + 0x1214ull, bw);
        ST32(self + 0x1218ull, bs);
        ST32(self + 0x1224ull, bs);

        static uint32_t last_sw, last_sh, last_ow, last_oh;
        if (sw != last_sw || sh != last_sh || ow != last_ow || oh != last_oh) {
            last_sw = sw; last_sh = sh; last_ow = ow; last_oh = oh;
            uint32_t f280 = LD32(self + 0x280ull);
            ST32(self + 0x280ull, f280 | 0x10u);
            rt_log("resolution: Switch 2 BotW live 3D scene scale -> %.1f%% (%ux%u -> %ux%u, dynamic-res locked)",
                   (double)sc * 100.0, sw, sh, ow, oh);
        }
    }
    if (__real_f_7000f3e1b8) __real_f_7000f3e1b8(c);
    else {
        GuestFn orig = rt_dispatch_lookup(0x7000f3e1b8ull);
        if (orig) orig(c);
    }
    // Pin every view's +0x28a0/+0x28a4 scale pair so f_7000d2239c / f_7000d22b6c allocate exact even sw x sh targets
    if (active && plat_mem_readable(self + 0x158ull, 8)) {
        uint64_t p0 = LD64(self + 0x158ull);
        if (p0 && plat_mem_readable(p0, 8)) {
            uint64_t scene_mgr = LD64(p0);
            if (scene_mgr && plat_mem_readable(scene_mgr + 0x108ull, 4) &&
                plat_mem_readable(scene_mgr + 0x3900ull, 8)) {
                int32_t nviews = (int32_t)LD32(scene_mgr + 0x108ull);
                uint64_t vlist = LD64(scene_mgr + 0x3900ull);
                if (nviews > 0 && nviews <= 16 && vlist && plat_mem_readable(vlist + 0x8ull, 16)) {
                    uint32_t cap = LD32(vlist + 0x8ull);
                    uint64_t base = LD64(vlist + 0x10ull);
                    float sx = (sw >= ow) ? 1.0f : ((float)sw + 0.25f) / (float)ow;
                    float sy = (sh >= oh) ? 1.0f : ((float)sh + 0.25f) / (float)oh;
                    if (sx > 1.0f) sx = 1.0f;
                    if (sy > 1.0f) sy = 1.0f;
                    uint32_t bsx = 0, bsy = 0;
                    memcpy(&bsx, &sx, 4);
                    memcpy(&bsy, &sy, 4);
                    for (int32_t i = 0; i < nviews; i++) {
                        uint32_t idx = ((uint32_t)i < cap) ? (uint32_t)i : 0u;
                        uint64_t view = base + (uint64_t)idx * 0x2de0ull;
                        if (base && plat_mem_readable(view + 0x28a0ull, 8)) {
                            ST32(view + 0x28a0ull, bsx);
                            ST32(view + 0x28a4ull, bsy);
                        }
                    }
                }
            }
        }
    }
}

int res_mtf_lines(void) {
    int b = __atomic_load_n(&g_mtf_boot_lines, __ATOMIC_RELAXED);
    return b >= 0 ? b : parse_mtf_lines_cfg();
}

void res_mtf_size(uint32_t *w, uint32_t *h) {
    int lines = res_mtf_lines();
    if (lines <= 0) {
        if (w) *w = 0;
        if (h) *h = 0;
        return;
    }
    uint32_t th = (uint32_t)lines & ~1u;
    uint32_t tw = ((uint32_t)lines * 16u / 9u) & ~1u;
    if (w) *w = tw;
    if (h) *h = th;
}

void res_mtf_target(uint32_t *w, uint32_t *h) {
    uint32_t tw = __atomic_load_n(&g_mtf_tgt_w, __ATOMIC_RELAXED);
    uint32_t th = __atomic_load_n(&g_mtf_tgt_h, __ATOMIC_RELAXED);
    if (w) *w = tw;
    if (h) *h = th;
}

void res_mtf_base(uint32_t *w, uint32_t *h) {
    uint32_t bw = __atomic_load_n(&g_mtf_base_w, __ATOMIC_RELAXED);
    uint32_t bh = __atomic_load_n(&g_mtf_base_h, __ATOMIC_RELAXED);
    if (w) *w = bw;
    if (h) *h = bh;
}

void res_mtf_scale(float *sx, float *sy) {
    uint32_t bw = __atomic_load_n(&g_mtf_base_w, __ATOMIC_RELAXED);
    uint32_t bh = __atomic_load_n(&g_mtf_base_h, __ATOMIC_RELAXED);
    uint32_t tw = __atomic_load_n(&g_mtf_tgt_w, __ATOMIC_RELAXED);
    uint32_t th = __atomic_load_n(&g_mtf_tgt_h, __ATOMIC_RELAXED);
    float x = 1.f, y = 1.f;
    if (bw >= 640 && bh >= 360 && tw > bw && th > bh) {
        x = (float)tw / (float)bw;
        y = (float)th / (float)bh;
    }
    if (sx) *sx = x;
    if (sy) *sy = y;
}

static int mtf_is_frame_dim(uint32_t w, uint32_t h) {
    static const uint32_t dims[][2] = {
        {1706, 960}, {1920, 1080}, {2560, 1440}, {3840, 2160}, {1600, 900}, {2134, 1200},
    };
    for (size_t i = 0; i < sizeof dims / sizeof dims[0]; i++)
        if (w == dims[i][0] && h == dims[i][1]) return 1;
    uint32_t bw = __atomic_load_n(&g_mtf_base_w, __ATOMIC_RELAXED);
    uint32_t bh = __atomic_load_n(&g_mtf_base_h, __ATOMIC_RELAXED);
    if (bw && bh && w == bw && h == bh) return 1;
    return 0;
}

extern void __real_f_700205e8fc(Cpu *c) __attribute__((weak));

static void mtf_disable_shrink(void) {
    if (!plat_mem_readable(0x7002560000ull + 0xef0ull, 8)) return;
    uint64_t scale_ptr = LD64(0x7002560000ull + 0xef0ull);
    if (scale_ptr && plat_mem_readable(scale_ptr, 4) && LD32(scale_ptr) != 0)
        ST32(scale_ptr, 0);
}

void res_mtf_bump_tex_size(uint32_t *w, uint32_t *h) {
    if (!w || !h) return;
    uint32_t tw = __atomic_load_n(&g_mtf_tgt_w, __ATOMIC_RELAXED);
    uint32_t th = __atomic_load_n(&g_mtf_tgt_h, __ATOMIC_RELAXED);
    if (!tw || !th) return;
    if (*w == tw && *h == th) return;
    if (*w > tw || *h > th) return;
    if (!mtf_is_frame_dim(*w, *h)) return;
    static int bumps;
    if (bumps < 8) {
        bumps++;
        rt_log("resolution: MTF host texture %ux%u -> %ux%u", *w, *h, tw, th);
    }
    *w = tw;
    *h = th;
}

void __wrap_f_700205e8fc(Cpu *c) {
    int lines = res_mtf_lines();
    uint64_t self = c->x[0];
    if (lines > 0) mtf_disable_shrink();
    if (__real_f_700205e8fc) __real_f_700205e8fc(c);
    else {
        GuestFn orig = rt_dispatch_lookup(0x700205e8fcull);
        if (orig) orig(c);
    }
    if (lines > 0) mtf_disable_shrink();
    if (lines <= 0 || !self) {
        __atomic_store_n(&g_mtf_base_w, 0, __ATOMIC_RELAXED);
        __atomic_store_n(&g_mtf_base_h, 0, __ATOMIC_RELAXED);
        __atomic_store_n(&g_mtf_tgt_w, 0, __ATOMIC_RELAXED);
        __atomic_store_n(&g_mtf_tgt_h, 0, __ATOMIC_RELAXED);
        return;
    }
    uint32_t was_w = 0, was_h = 0;
    if (plat_mem_readable(self + 0x108ull, 12)) {
        was_w = LD32(self + 0x108ull);
        was_h = LD32(self + 0x10cull);
    }
    uint32_t h = (uint32_t)lines & ~1u;
    uint32_t w = ((uint32_t)lines * 16u / 9u) & ~1u;
    if (was_w < 640 || was_h < 360) {
        was_w = w;
        was_h = h;
    }
    __atomic_store_n(&g_mtf_base_w, was_w, __ATOMIC_RELAXED);
    __atomic_store_n(&g_mtf_base_h, was_h, __ATOMIC_RELAXED);
    __atomic_store_n(&g_mtf_tgt_w, w, __ATOMIC_RELAXED);
    __atomic_store_n(&g_mtf_tgt_h, h, __ATOMIC_RELAXED);
    static uint32_t logged_h;
    if (logged_h != h) {
        logged_h = h;
        rt_log("resolution: MTF frame %ux%u (NS2_RESOLUTION %d, self=%ux%u)", w, h, lines, was_w, was_h);
    }
}

void res_mtf_adjust_crop(int tex_w, int tex_h, int *x, int *y, int *w, int *h) {
    if (!x || !y || !w || !h) return;
    float sx = 1.f, sy = 1.f;
    res_mtf_scale(&sx, &sy);
    uint32_t bw = __atomic_load_n(&g_mtf_base_w, __ATOMIC_RELAXED);
    uint32_t bh = __atomic_load_n(&g_mtf_base_h, __ATOMIC_RELAXED);
    uint32_t tw = __atomic_load_n(&g_mtf_tgt_w, __ATOMIC_RELAXED);
    uint32_t th = __atomic_load_n(&g_mtf_tgt_h, __ATOMIC_RELAXED);
    if (!bw || !bh || !tw || !th) return;
    int cw = *w, ch = *h;
    int already = (cw >= (int)tw - 2 && ch >= (int)th - 2);
    if (already) return;
    if (sx <= 1.001f && sy <= 1.001f) return;
    int near_base = (cw >= (int)(bw * 9 / 10) && cw <= (int)bw + 2 && ch >= (int)(bh * 9 / 10) && ch <= (int)bh + 2);
    if (!near_base && !(*x == 0 && *y == 0 && cw > 0 && ch > 0)) return;
    (void)tex_w;
    (void)tex_h;
    *x = (int)lroundf((float)*x * sx);
    *y = (int)lroundf((float)*y * sy);
    *w = (int)lroundf((float)cw * sx);
    *h = (int)lroundf((float)ch * sy);
    if (*w < 1) *w = (int)tw;
    if (*h < 1) *h = (int)th;
}

void res_mtf_scale_crop(int crop[4]) {
    if (!crop) return;
    res_mtf_adjust_crop(0, 0, &crop[0], &crop[1], &crop[2], &crop[3]);
}

// ---- Fast Fusion Resolution Scaling Hooks
// Fast Fusion uses a Display/Configuration singleton at *(uint64_t*)0x700071beb8.
// - f_700011ff04 sets the Output Canvas resolution (shipped 3840x2160 docked, 1920x1080 handheld)
// - f_700011ff1c sets the Internal 3D scene rendering resolution (shipped 1920x1080 docked, 1280x720 handheld)
// - f_7000075cc0 sets the dynamic sub-viewport projection scale (1.0 = full render target)
extern void __real_f_700011ff04(Cpu *c) __attribute__((weak));
extern void __real_f_700011ff1c(Cpu *c) __attribute__((weak));
extern void __real_f_7000075cc0(Cpu *c) __attribute__((weak));

void ff_get_target_resolutions(uint32_t *canvas_w, uint32_t *canvas_h, uint32_t *scene_w, uint32_t *scene_h) {
    const char *o = cfg_value("TOTK_OUTPUT_RES");
    const char *s = cfg_value("TOTK_RENDER_SCALE");
    if (!o || !*o) o = "3840x2160";
    if (!s || !*s) s = "200";

    uint32_t cw = 3840, ch = 2160;
    unsigned w = 0, h = 0;
    char tail;
    if (sscanf(o, "%ux%u%c", &w, &h, &tail) == 2 && w >= 640 && h >= 360 && w <= 16384 && h <= 16384) {
        cw = w & ~1u;
        ch = h & ~1u;
    }

    // Determine scale multiplier:
    // Emulator-style: 1x = 1080p, 2x = 3840x2160 (Native 4K), 3x = 5760x3240, 4x = 7680x4320 (8K).
    // Percentage-style: 50 = 1080p, 100 = Native 4K (or 1080p if output 1080p), 200 = 2x Native 4K, etc.
    double mult = 2.0; // default to native 4K
    if (!strcmp(s, "game")) {
        mult = 1.0;
    } else if (!strcmp(s, "native") || !strcmp(s, "4k") || !strcmp(s, "4K")) {
        mult = 2.0; // 2x of 1080p = 3840x2160
    } else {
        char *end = NULL;
        double val = strtod(s, &end);
        if (end && (*end == 'x' || *end == 'X')) {
            mult = val;
        } else if (val >= 1.0 && val <= 8.0 && val == (int)val) {
            mult = val;
        } else if (val >= 25.0 && val <= 800.0) {
            if (cw >= 3840 && val == 100.0) mult = 2.0; // 100% of 4K canvas = 4K scene
            else if (val == 200.0) mult = 2.0;          // 200 = 2x = 4K scene
            else if (val == 300.0) mult = 3.0;          // 300 = 3x = 6K scene
            else if (val == 400.0) mult = 4.0;          // 400 = 4x = 8K scene
            else mult = (val / 100.0) * (cw >= 3840 ? 2.0 : 1.0);
        }
    }

    if (mult < 0.25) mult = 0.25;
    if (mult > 8.0) mult = 8.0;

    uint32_t sw = (uint32_t)(1920.0 * mult + 0.5) & ~1u;
    uint32_t sh = (uint32_t)(1080.0 * mult + 0.5) & ~1u;

    if (canvas_w) *canvas_w = cw;
    if (canvas_h) *canvas_h = ch;
    if (scene_w) *scene_w = sw;
    if (scene_h) *scene_h = sh;
}

void __wrap_f_700011ff04(Cpu *c) {
    uint64_t *disp_cfg_ptr = (uint64_t *)(uintptr_t)0x700071beb8;
    uint64_t disp_cfg = disp_cfg_ptr ? *disp_cfg_ptr : 0;
    int is_res_call = (disp_cfg && c->x[0] == disp_cfg) || (c->x[1] >= 640 && c->x[2] >= 360);

    if (is_res_call) {
        uint32_t cw = 0, ch = 0;
        ff_get_target_resolutions(&cw, &ch, NULL, NULL);
        rt_log("ff: resolution hook: canvas set to %ux%u (was %ux%u)", cw, ch, (unsigned)c->x[1], (unsigned)c->x[2]);
        c->x[1] = cw;
        c->x[2] = ch;
    }
    if (__real_f_700011ff04) __real_f_700011ff04(c);
    else {
        GuestFn orig = rt_dispatch_lookup(0x700011ff04ull);
        if (orig) orig(c);
    }
}

void __wrap_f_700011ff1c(Cpu *c) {
    uint64_t *disp_cfg_ptr = (uint64_t *)(uintptr_t)0x700071beb8;
    uint64_t disp_cfg = disp_cfg_ptr ? *disp_cfg_ptr : 0;
    int is_res_call = (disp_cfg && c->x[0] == disp_cfg) || (c->x[1] >= 640 && c->x[2] >= 360);

    if (is_res_call) {
        uint32_t sw = 0, sh = 0;
        ff_get_target_resolutions(NULL, NULL, &sw, &sh);
        rt_log("ff: resolution hook: internal 3D scene set to %ux%u (was %ux%u)", sw, sh, (unsigned)c->x[1], (unsigned)c->x[2]);
        c->x[1] = sw;
        c->x[2] = sh;
    }
    if (__real_f_700011ff1c) __real_f_700011ff1c(c);
    else {
        GuestFn orig = rt_dispatch_lookup(0x700011ff1cull);
        if (orig) orig(c);
    }
}

void __wrap_f_7000075cc0(Cpu *c) {
    uint64_t x21 = c->x[0];
    if (x21) {
        float *scale_x = (float *)(uintptr_t)(x21 + 0xb0);
        float *scale_y = (float *)(uintptr_t)(x21 + 0xb4);
        *scale_x = 1.0f;
        *scale_y = 1.0f;
        static int logged = 0;
        if (!logged) {
            logged = 1;
            rt_log("ff: resolution hook: 3D scene scale locked to 1.0x (full native resolution)");
        }
    }
    if (__real_f_7000075cc0) __real_f_7000075cc0(c);
    else {
        GuestFn orig = rt_dispatch_lookup(0x7000075cc0ull);
        if (orig) orig(c);
    }
}

// ---- UE5 Console-Variable Resolution Hooks (GAME_QUIRK_UE5_CVAR_RES)
// Drives NS2_RESOLUTION natively through UE5's IConsoleManager (r.SetRes, r.DynamicRes.OperationMode,
// r.ScreenPercentage, r.SecondaryScreenPercentage.GameViewport) right after the engine applies its
// docked/handheld DeviceProfile so backbuffers, RDG scene targets, TSR, and Slate UI all scale cleanly.
extern void __real_f_700049829c(Cpu *c) __attribute__((weak));
extern void __real_f_700582d83c(Cpu *c) __attribute__((weak));
extern void __real_f_7002d7a41c(Cpu *c) __attribute__((weak));

static void ue5_cvar_set_ascii(Cpu *c, uint64_t mgr, const char *name, const char *val) {
    if (!mgr || !name || !val) return;
    uint16_t name_u16[96], val_u16[64];
    size_t i = 0;
    for (; i + 1 < sizeof name_u16 / sizeof name_u16[0] && name[i]; i++) name_u16[i] = (uint8_t)name[i];
    name_u16[i] = 0;
    size_t j = 0;
    for (; j + 1 < sizeof val_u16 / sizeof val_u16[0] && val[j]; j++) val_u16[j] = (uint8_t)val[j];
    val_u16[j] = 0;

    uint64_t vt = LD64(mgr);
    if (!vt || !plat_mem_readable(vt + 0xb8ull, 8)) return;
    uint64_t find_fn = LD64(vt + 0xb8ull);
    if (!find_fn) return;
    c->x[0] = mgr;
    c->x[1] = (uint64_t)(uintptr_t)name_u16;
    c->x[2] = 1ull;
    c->pc = find_fn;
    rt_dispatch(c);
    uint64_t cvar = c->x[0];
    if (!cvar || !plat_mem_readable(cvar, 8)) return;
    uint64_t cvt = LD64(cvar);
    if (!cvt || !plat_mem_readable(cvt + 0x90ull, 8)) return;
    uint64_t set_fn = LD64(cvt + 0x90ull);
    if (!set_fn) return;
    c->x[0] = cvar;
    c->x[1] = (uint64_t)(uintptr_t)val_u16;
    c->x[2] = 0x0d000000ull;   // ECVF_SetByConsole (overrides DeviceProfile / Scalability)
    c->x[3] = 0ull;
    c->pc = set_fn;
    rt_dispatch(c);
}

void __wrap_f_700049829c(Cpu *c) {
    if (__real_f_700049829c) __real_f_700049829c(c);
    else {
        GuestFn orig = rt_dispatch_lookup(0x700049829cull);
        if (orig) orig(c);
    }
    if (!game_profile_has(GAME_QUIRK_UE5_CVAR_RES)) return;
    int lines = res_mtf_lines();
    if (lines <= 0) return;
    if (!plat_mem_readable(0x7009635d70ull, 8)) return;
    uint64_t mgr = LD64(0x7009635d70ull);
    if (!mgr) return;

    uint32_t th = (uint32_t)lines & ~1u;
    uint32_t tw = ((uint32_t)lines * 16u / 9u) & ~1u;
    int pct = 100;
    const char *rs = cfg_value("NS2_RENDER_SCALE");
    if (rs && strcmp(rs, "game")) {
        int v = atoi(rs);
        if (v >= 25 && v <= 200) pct = v;
    }
    char res_buf[32], pct_buf[16];
    snprintf(res_buf, sizeof res_buf, "%ux%uf", tw, th);
    snprintf(pct_buf, sizeof pct_buf, "%d", pct);

    uint64_t saved_x[31];
    uint64_t saved_pc = c->pc;
    memcpy(saved_x, c->x, sizeof saved_x);

    ue5_cvar_set_ascii(c, mgr, "r.SetRes", res_buf);
    ue5_cvar_set_ascii(c, mgr, "r.DynamicRes.OperationMode", "0");
    ue5_cvar_set_ascii(c, mgr, "r.ScreenPercentage", pct_buf);
    ue5_cvar_set_ascii(c, mgr, "r.SecondaryScreenPercentage.GameViewport", "100");

    memcpy(c->x, saved_x, sizeof saved_x);
    c->pc = saved_pc;
    rt_log("resolution: UE5 CVar target %ux%u (NS2_RESOLUTION=%d, ScreenPercentage=%d%%, DynamicRes=off)",
           tw, th, lines, pct);
}

void __wrap_f_700582d83c(Cpu *c) {
    if (game_profile_has(GAME_QUIRK_UE5_CVAR_RES) && res_mtf_lines() > 0) {
        if (c->x[0] && plat_mem_readable(c->x[0] + 0x39ull, 1))
            ST8(c->x[0] + 0x39ull, (uint32_t)c->x[1]);
        static int logged;
        if (!logged) {
            logged = 1;
            rt_log("resolution: skipped internal UE5 r.SetRes preset %u (NS2_RESOLUTION=%d active)",
                   (unsigned)(c->x[1] & 0xffu), res_mtf_lines());
        }
        return;
    }
    if (__real_f_700582d83c) __real_f_700582d83c(c);
    else {
        GuestFn orig = rt_dispatch_lookup(0x700582d83cull);
        if (orig) orig(c);
    }
}

void __wrap_f_7002d7a41c(Cpu *c) {
    if (game_profile_has(GAME_QUIRK_UE5_CVAR_RES) && res_mtf_lines() > 1080) {
        int32_t w = (int32_t)(c->x[1] & 0xffffffffull);
        int32_t h = (int32_t)((c->x[1] >> 32) & 0xffffffffull);
        if (w > 1920 && h > 1080) {
            static float base_1080_dpi = 0.0f;
            if (base_1080_dpi <= 0.0f) {
                uint64_t saved_x0 = c->x[0], saved_x1 = c->x[1], saved_lr = c->x[30];
                c->x[1] = (1080ull << 32) | 1920ull;
                if (__real_f_7002d7a41c) __real_f_7002d7a41c(c);
                else {
                    GuestFn orig = rt_dispatch_lookup(0x7002d7a41cull);
                    if (orig) orig(c);
                }
                uint32_t b = (uint32_t)c->v[0];
                memcpy(&base_1080_dpi, &b, sizeof base_1080_dpi);
                if (base_1080_dpi < 0.25f || base_1080_dpi > 4.0f) base_1080_dpi = 1.0f;
                c->x[0] = saved_x0;
                c->x[1] = saved_x1;
                c->x[30] = saved_lr;
            }
            float sx = (float)w / 1920.0f;
            float sy = (float)h / 1080.0f;
            float dpi = base_1080_dpi * (sx < sy ? sx : sy);
            uint32_t bits;
            memcpy(&bits, &dpi, sizeof bits);
            c->v[0] = (uint64_t)bits;
            static float logged_dpi;
            if (logged_dpi != dpi) {
                logged_dpi = dpi;
                rt_log("resolution: UE5 UI DPI scale %.3f for %dx%d (1080p baseline %.3f)", dpi, w, h, base_1080_dpi);
            }
            return;
        }
    }
    if (__real_f_7002d7a41c) __real_f_7002d7a41c(c);
    else {
        GuestFn orig = rt_dispatch_lookup(0x7002d7a41cull);
        if (orig) orig(c);
    }
}

// ---- UE5 Thread Hang Detector Guard (GAME_QUIRK_UE5_NO_HANG_DETECTOR)
// UE5's console FThreadHeartBeat::Run() (f_70000a8f40) polls every 0.5 s and intentionally faults
// (*(uint32_t *)0x3 = 0xe0000001) if any monitored thread goes > HangDuration (25 s) without a
// heartbeat. On PC (especially AMD LLPC / iGPUs / handhelds), cold first-run shader translation and
// pipeline compilation can legitimately stall a single boot frame past 25 s. Returning 0 cleanly
// exits FHeartBeatThread (matching UE5's -nohangdetector behavior) without tripping false kills.
extern void __real_f_70000a8f40(Cpu *c) __attribute__((weak));

void __wrap_f_70000a8f40(Cpu *c) {
    if (game_profile_has(GAME_QUIRK_UE5_NO_HANG_DETECTOR)) {
        static int logged;
        if (!logged) {
            logged = 1;
            rt_log("ue5: thread hang detector disabled (PC shader compilation safety)");
        }
        c->x[0] = 0;
        return;
    }
    if (__real_f_70000a8f40) __real_f_70000a8f40(c);
    else {
        GuestFn orig = rt_dispatch_lookup(0x70000a8f40ull);
        if (orig) orig(c);
    }
}
