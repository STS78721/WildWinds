// DLAA / DLSS / DLSS-NR (vk_dlaa.c): NVIDIA NGX Vulkan anti-aliasing and super-resolution on the 3D scene target.
// Dynamically loads the driver's NGX core (_nvngx.dll via HKLM\...\NGXCore on Windows, libnvidia-ngx.so.1 on Linux)
// and nvngx_dlss.dll (+ optional nvngx_dlssnr.dll / UltraCamVk.nvngx.dll) beside the executable. Zero NVIDIA SDK
// headers compiled in; falls back cleanly with zero overhead on non-NVIDIA GPUs or when DLLs are absent.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "cfg.h"
#include "host.h"
#include "platform/platform.h"
#include "vk.h"
#include "vk_dlaa.h"
#include "vk_exec.h"
#include "vk_fg.h"
#include "vk_fsr4.h"
#include "vk_rec.h"
#include "vk_xess.h"
#include "dlaa_mv_spv.h"
#include "dlaa_mask_spv.h"

typedef int NgxResult;
#define NGX_OK(r) (((unsigned)(r) & 0xFFF00000u) != 0xBAD00000u)
#define NGX_VERSION_API 0x15
#define NGX_FEATURE_SUPERSAMPLING 1
#define NGX_FEATURE_NEURAL_RENDERING 18
#define NGX_PERFQ_DLAA 5

typedef struct NgxParam NgxParam;
typedef struct NgxHandle NgxHandle;
typedef struct { void *slot[17]; } NgxParamVtbl;
struct NgxParam { const NgxParamVtbl *vt; };
typedef struct {
    VkImageView view;
    VkImage image;
    VkImageSubresourceRange range;
    VkFormat format;
    unsigned width, height;
} NgxImageView;
typedef struct {
    union { NgxImageView img; struct { VkBuffer buffer; unsigned bytes; } buf; } r;
    int type;
    _Bool rw;
} NgxResourceVK;

typedef NgxResult (*PFN_Init)(unsigned long long app, const wchar_t *path, VkInstance, VkPhysicalDevice, VkDevice,
                              PFN_vkGetInstanceProcAddr, PFN_vkGetDeviceProcAddr, int version, const void *info);
typedef NgxResult (*PFN_ReqExt)(unsigned *ni, const char ***ie, unsigned *nd, const char ***de);
typedef NgxResult (*PFN_Params)(NgxParam **);
typedef NgxResult (*PFN_DestroyParams)(NgxParam *);
typedef NgxResult (*PFN_Create)(VkCommandBuffer, int feature, NgxParam *, NgxHandle **);
typedef NgxResult (*PFN_Evaluate)(VkCommandBuffer, const NgxHandle *, const NgxParam *, void *callback);
typedef NgxResult (*PFN_Release)(NgxHandle *);

static struct {
    void *core;
    PFN_Init init;
    PFN_ReqExt req_ext;
    PFN_Params caps, alloc_params;
    PFN_DestroyParams destroy_params;
    PFN_Create create;
    PFN_Evaluate evaluate;
    PFN_Release release;
    int tried, loaded, available;
    char core_ver[32];
    char dlss_ver[32];
} N;

static struct {
    void *lib;
    PFN_Init init;
    PFN_Create create;
    PFN_Evaluate evaluate;
    PFN_Release release;
    int tried, loaded, inited;
    char ver[32];
} NR;

typedef void (*SetI)(NgxParam *, const char *, int);
typedef void (*SetU)(NgxParam *, const char *, unsigned);
typedef void (*SetF)(NgxParam *, const char *, float);
typedef void (*SetP)(NgxParam *, const char *, void *);
typedef NgxResult (*GetI)(const NgxParam *, const char *, int *);
typedef NgxResult (*GetU)(const NgxParam *, const char *, unsigned *);
typedef NgxResult (*GetF)(const NgxParam *, const char *, float *);
typedef NgxResult (*GetP)(const NgxParam *, const char *, void **);

#ifdef _WIN32
enum { S_P = 0, S_D12, S_D11, S_I, S_U32, S_D, S_F, S_U64, G_P, G_D12, G_D11, G_I, G_U32, G_D, G_F, G_U64 };
#define DLSS_MODEL "nvngx_dlss.dll"
#else
enum { S_U64 = 0, S_F, S_D, S_U32, S_I, S_D11, S_D12, S_P, G_U64, G_F, G_D, G_U32, G_I, G_D11, G_D12, G_P };
#define DLSS_MODEL "libnvidia-ngx-dlss.so.<version>"
#endif

static void p_seti(NgxParam *p, const char *n, int v) { ((SetI)p->vt->slot[S_I])(p, n, v); }
static void p_setu(NgxParam *p, const char *n, unsigned v) { ((SetU)p->vt->slot[S_U32])(p, n, v); }
static void p_setf(NgxParam *p, const char *n, float v) { ((SetF)p->vt->slot[S_F])(p, n, v); }
static void p_setp(NgxParam *p, const char *n, void *v) { ((SetP)p->vt->slot[S_P])(p, n, v); }
static int p_geti(const NgxParam *p, const char *n, int *v) { return NGX_OK(((GetI)p->vt->slot[G_I])(p, n, v)); }
static int p_getu(const NgxParam *p, const char *n, unsigned *v) { return NGX_OK(((GetU)p->vt->slot[G_U32])(p, n, v)); }
static int p_getf(const NgxParam *p, const char *n, float *v) { return NGX_OK(((GetF)p->vt->slot[G_F])(p, n, v)); }
static int p_getp(const NgxParam *p, const char *n, void **v) { return NGX_OK(((GetP)p->vt->slot[G_P])(p, n, v)); }

static void probe_dlss_dll_version(void) {
    if (N.dlss_ver[0]) return;
    if (plat_module_version("nvngx_dlss.dll", N.dlss_ver, sizeof N.dlss_ver)) return;
    if (plat_find_loaded_module_version("\\models\\dlss\\", N.dlss_ver, sizeof N.dlss_ver)) return;
    if (plat_find_loaded_module_version("\\models\\dlss_override\\", N.dlss_ver, sizeof N.dlss_ver)) return;
    if (plat_find_loaded_module_version("nvngx_dlss", N.dlss_ver, sizeof N.dlss_ver)) return;
    wchar_t wdir[PLAT_PATH_MAX];
    if (plat_exe_dir_wide(wdir, PLAT_PATH_MAX)) {
        size_t len = wcslen(wdir);
        if (len + 20 < PLAT_PATH_MAX) {
            wcscat(wdir, L"nvngx_dlss.dll");
            if (plat_file_version_wide(wdir, N.dlss_ver, sizeof N.dlss_ver)) return;
        }
    }
    plat_ngx_dlss_ota_version(N.dlss_ver, sizeof N.dlss_ver);
}

int vk_dlaa_wanted(void) {
    static int wanted = -1;
    if (wanted < 0) {
        if (cfg_bool("TOTK_VK_VALIDATION")) {
            wanted = 0;
        } else if (cfg_bool("TOTK_DLAA") || !strcmp(cfg_value("TOTK_UPSCALER"), "dlss")) {
            wanted = 1;
        } else {
            // Pre-enable NGX on NVIDIA systems so DLSS <-> FSR switching is live (no restart)
            // and the real installed DLSS SDK version is visible in F1 -> Graphics.
            char path[PLAT_PATH_MAX];
            wanted = plat_ngx_core_path(path, sizeof path) != 0;
        }
    }
    return wanted;
}

static int core_load(void) {
    if (N.tried) return N.loaded;
    N.tried = 1;
    char path[PLAT_PATH_MAX];
    if (!plat_ngx_core_path(path, sizeof path)) {
        rt_log("dlaa: no NVIDIA NGX core found (registry NGXCore missing): DLAA/DLSS off");
        return 0;
    }
    plat_file_version(path, N.core_ver, sizeof N.core_ver);
    N.core = plat_lib_open(path);
    if (!N.core) {
        char why[256];
        plat_lib_error(why, sizeof why);
        rt_log("dlaa: cannot load %s (%s): DLAA/DLSS off", path, why);
        return 0;
    }
#define FN(f, name) N.f = plat_lib_sym(N.core, name)
    FN(init, "NVSDK_NGX_VULKAN_Init_Ext2");
    FN(req_ext, "NVSDK_NGX_VULKAN_RequiredExtensions");
    FN(caps, "NVSDK_NGX_VULKAN_GetCapabilityParameters");
    FN(alloc_params, "NVSDK_NGX_VULKAN_AllocateParameters");
    FN(destroy_params, "NVSDK_NGX_VULKAN_DestroyParameters");
    FN(create, "NVSDK_NGX_VULKAN_CreateFeature");
    FN(evaluate, "NVSDK_NGX_VULKAN_EvaluateFeature");
    FN(release, "NVSDK_NGX_VULKAN_ReleaseFeature");
#undef FN
    if (!N.init || !N.req_ext || !N.caps || !N.alloc_params || !N.create || !N.evaluate || !N.release) {
        rt_log("dlaa: NGX core %s lacks Vulkan entry points: DLAA/DLSS off", path);
        return 0;
    }
    N.loaded = 1;
    rt_log("dlaa: NGX core %s%s%s", path, N.core_ver[0] ? " v" : "", N.core_ver);
    return 1;
}

static int listed(const char *const *list, uint32_t n, const char *s) {
    for (uint32_t i = 0; i < n; i++)
        if (!strcmp(list[i], s)) return 1;
    return 0;
}

void vk_dlaa_instance_exts(const char **ext, uint32_t *n, uint32_t max) {
    unsigned ni = 0, nd = 0;
    const char **ie = NULL, **de = NULL;
    if (!vk_dlaa_wanted() || !core_load() || !NGX_OK(N.req_ext(&ni, &ie, &nd, &de))) return;
    for (unsigned i = 0; i < ni; i++)
        if (!listed(ext, *n, ie[i]) && *n < max) ext[(*n)++] = ie[i];
}

void vk_dlaa_device_exts(const VkExtensionProperties *have, uint32_t nhave, const char **ext, uint32_t *n, uint32_t max) {
    unsigned ni = 0, nd = 0;
    const char **ie = NULL, **de = NULL;
    if (!vk_dlaa_wanted() || !core_load() || !NGX_OK(N.req_ext(&ni, &ie, &nd, &de))) return;
    for (unsigned i = 0; i < nd; i++) {
        int ok = 0;
        for (uint32_t k = 0; k < nhave && !ok; k++) ok = !strcmp(have[k].extensionName, de[i]);
        if (!ok) rt_log("dlaa: device lacks %s required by NGX", de[i]);
        else if (!listed(ext, *n, de[i]) && *n < max) ext[(*n)++] = de[i];
    }
}

static int vtable_ok(void) {
    NgxParam *p = NULL;
    if (!NGX_OK(N.alloc_params(&p)) || !p) return 0;
    int i = 0;
    unsigned u = 0;
    float f = 0;
    void *v = NULL;
    p_seti(p, "TotK.Test.I", -12345);
    p_setu(p, "TotK.Test.U", 4000000000u);
    p_setf(p, "TotK.Test.F", 1.25f);
    p_setp(p, "TotK.Test.P", (void *)p);
    int ok = p_geti(p, "TotK.Test.I", &i) && i == -12345 && p_getu(p, "TotK.Test.U", &u) && u == 4000000000u &&
             p_getf(p, "TotK.Test.F", &f) && f == 1.25f && p_getp(p, "TotK.Test.P", &v) && v == (void *)p;
    if (N.destroy_params) N.destroy_params(p);
    if (!ok) rt_log("dlaa: NGX parameter vtable check failed: DLAA/DLSS off");
    return ok;
}

static void nr_load_and_init(const VkCtx *c, const wchar_t *wdir) {
    if (NR.tried) return;
    NR.tried = 1;
    wchar_t snip_path[PLAT_PATH_MAX] = {0}, uc_path[PLAT_PATH_MAX] = {0};
    if (plat_exe_dir_wide(snip_path, PLAT_PATH_MAX)) {
        size_t len = wcslen(snip_path);
        if (len > 0 && snip_path[len - 1] != L'\\' && snip_path[len - 1] != L'/') {
            snip_path[len++] = L'\\';
            snip_path[len] = L'\0';
        }
        wcscpy(uc_path, snip_path);
        wcscat(snip_path, L"nvngx_dlssnr.dll");
        wcscat(uc_path, L"UltraCamVk.nvngx.dll");
    }
    void *uc = uc_path[0] ? plat_lib_open_wide(uc_path) : plat_lib_open("UltraCamVk.nvngx.dll");
    if (uc) {
        typedef int (*PFN_UcLoad)(const wchar_t *, unsigned *);
        PFN_UcLoad uc_load = (PFN_UcLoad)plat_lib_sym(uc, "UcNgxLoad");
        PFN_Init uc_init = (PFN_Init)plat_lib_sym(uc, "UcNgxInit");
        PFN_Create uc_create = (PFN_Create)plat_lib_sym(uc, "UcNgxCreate");
        PFN_Evaluate uc_eval = (PFN_Evaluate)plat_lib_sym(uc, "UcNgxEvaluate");
        PFN_Release uc_rel = (PFN_Release)plat_lib_sym(uc, "UcNgxRelease");
        if (uc_load && uc_init && uc_create && uc_eval && uc_rel) {
            unsigned err = 0;
            const wchar_t *target = snip_path[0] ? snip_path : L"nvngx_dlssnr.dll";
            int mask = uc_load(target, &err);
            if ((mask & 0x1f) == 0x1f) {
                NgxResult r = uc_init(0, wdir, c->instance, c->phys, c->device,
                                      vkGetInstanceProcAddr, vkGetDeviceProcAddr, NGX_VERSION_API, NULL);
                if (NGX_OK(r)) {
                    NR.lib = uc, NR.init = uc_init, NR.create = uc_create, NR.evaluate = uc_eval, NR.release = uc_rel;
                    NR.loaded = 1, NR.inited = 1;
                    if (!plat_module_version("nvngx_dlssnr.dll", NR.ver, sizeof NR.ver) && snip_path[0])
                        plat_file_version_wide(snip_path, NR.ver, sizeof NR.ver);
                    rt_log("dlaa: DLSS-NR neural forwarder online via UltraCamVk.nvngx.dll%s%s (mask 0x%02x)",
                           NR.ver[0] ? " v" : "", NR.ver, mask);
                    return;
                }
            }
        }
    }
    void *snip = snip_path[0] ? plat_lib_open_wide(snip_path) : plat_lib_open("nvngx_dlssnr.dll");
    if (snip) {
        NR.init = (PFN_Init)plat_lib_sym(snip, "NVSDK_NGX_VULKAN_Init_Ext2");
        NR.create = (PFN_Create)plat_lib_sym(snip, "NVSDK_NGX_VULKAN_CreateFeature");
        NR.evaluate = (PFN_Evaluate)plat_lib_sym(snip, "NVSDK_NGX_VULKAN_EvaluateFeature");
        NR.release = (PFN_Release)plat_lib_sym(snip, "NVSDK_NGX_VULKAN_ReleaseFeature");
        if (NR.init && NR.create && NR.evaluate && NR.release) {
            NgxResult r = NR.init(0, wdir, c->instance, c->phys, c->device,
                                  vkGetInstanceProcAddr, vkGetDeviceProcAddr, NGX_VERSION_API, NULL);
            if (NGX_OK(r)) {
                NR.lib = snip, NR.loaded = 1, NR.inited = 1;
                if (!plat_module_version("nvngx_dlssnr.dll", NR.ver, sizeof NR.ver) && snip_path[0])
                    plat_file_version_wide(snip_path, NR.ver, sizeof NR.ver);
                rt_log("dlaa: DLSS-NR direct neural snippet online (nvngx_dlssnr.dll%s%s)",
                       NR.ver[0] ? " v" : "", NR.ver);
            }
        }
    }
}

void vk_dlaa_init(void) {
    const VkCtx *c = vk_ctx();
    if (!c || !c->gpu_is_nvidia || !vk_dlaa_wanted()) return;
    if (c->validation) {
        rt_log("dlaa: skipped while Vulkan validation layer is active (NGX binary import conflicts with Khronos validation)");
        return;
    }
    if (!core_load()) return;
    wchar_t wdir[PLAT_PATH_MAX];
    if (!plat_exe_dir_wide(wdir, PLAT_PATH_MAX)) {
        rt_log("dlaa: cannot locate executable folder for NGX: DLAA/DLSS off");
        return;
    }
    NgxResult r = N.init(231313132ull, wdir, c->instance, c->phys, c->device, vkGetInstanceProcAddr,
                         vkGetDeviceProcAddr, NGX_VERSION_API, NULL);
    if (!NGX_OK(r)) {
        rt_log("dlaa: NGX init failed (%08x): DLAA/DLSS off", (unsigned)r);
        return;
    }
    if (!vtable_ok()) return;
    NgxParam *caps = NULL;
    int avail = 0, driver = 0;
    if (NGX_OK(N.caps(&caps)) && caps) {
        p_geti(caps, "SuperSampling.Available", &avail);
        p_geti(caps, "SuperSampling.NeedsUpdatedDriver", &driver);
    }
    N.available = avail != 0;
    if (N.available) probe_dlss_dll_version();
    rt_log("dlaa: NGX up; DLSS %s%s%s%s", avail ? "available" : "NOT available (place " DLSS_MODEL " next to executable)",
           N.dlss_ver[0] ? " (nvngx_dlss.dll v" : "", N.dlss_ver[0] ? N.dlss_ver : "",
           N.dlss_ver[0] ? (driver ? "); driver update recommended" : ")")
                         : (driver ? "; driver update recommended" : ""));
    if (N.available) nr_load_and_init(c, wdir);
}

int vk_dlaa_available(void) { return vk_dlaa_wanted() && N.available; }
int vk_dlaa_init_failed(void) { return N.tried && !N.available; }
int vk_dlss_nr_available(void) { return NR.loaded && NR.inited; }
const char *vk_dlaa_version_str(void) {
    if (!N.dlss_ver[0] && N.available) probe_dlss_dll_version();
    return N.dlss_ver;
}
const char *vk_dlaa_core_version_str(void) { return N.core_ver; }
const char *vk_dlss_nr_version_str(void) { return NR.ver; }

// ---- DLAA / DLSS runtime state

static struct {
    VkExecTarget color, depth;
    int armed, done, gbuf;
    uint32_t gbuf_w, gbuf_h;
    VkImage nodepth;
    int ended, up;
    struct Size {
        uint32_t w, h, ow, oh;
        VkImage out, mv, nr_out;
        VmaAllocation out_mem, mv_mem, nr_out_mem;
        VkImageView out_view, mv_view, nr_out_view;
        VkImage mask, chars[2];
        VmaAllocation mask_mem, chars_mem[2];
        VkImageView mask_view, chars_view[2];
        int chars_cur, chars_ok;
        NgxHandle *feat, *nr_feat;
        uint64_t used;
    } sizes[5], *last;
    VkImage last_color;
    NgxParam *params;
    int failed, reset, was_3d;
    uint64_t evals, nr_evals, frames_missed;
    int last_is_nr;
    VkImage jdepth;
    float jx, jy, ux, uy;
    uint32_t jframe;
    int jit_ok, jit_used, hold;
    uint64_t holds;
    uint64_t cam_addr;
    uint32_t cam_size;
    VkBuffer camb, mvm;
    VmaAllocation camb_mem, mvm_mem;
    uint8_t *mvm_map;
    uint32_t mvm_slot;
    double cam_prev[16];
    int cam_slot, cam_prev_ok;
    VkDescriptorSetLayout mv_dsl;
    VkPipelineLayout mv_layout;
    VkPipeline mv_pipe;
    VkSampler mv_samp;
    int mv_ok;
    uint64_t mv_frames, mv_none, masked;
    uint64_t why[3];
    int on;
    int backend; // 0=off, 1=DLSS, 2=FSR4, 3=FSR3, 4=XeSS
    int preset_dirty;
    char preset_cfg[32];
    VkExecTarget ids;
    int ids_ok;
    unsigned cfg_seen;
    int nr_on;
    uint64_t last_eval_ns;
} D = {.mv_ok = -1, .cfg_seen = ~0u};

const VkTexImage *vk_dlaa_swap_img;
VkImageView vk_dlaa_swap_view;

#define DLSS_SIZES (sizeof D.sizes / sizeof D.sizes[0])

static int wanted_temporal_backend(void) {
    const char *up = cfg_value("TOTK_UPSCALER");
    if (!up) return 0;
    if (!strcmp(up, "dlss") || (!strcmp(up, "off") && cfg_bool("TOTK_DLAA"))) return N.available ? 1 : 0;
    if (!strcmp(up, "fsr4")) return 2;
    if (!strcmp(up, "fsr3")) return 3;
    if (!strcmp(up, "xess")) return vk_xess_available() ? 4 : 0;
    return 0;
}

static int dl_active(void) { return D.backend != 0 && !D.failed && D.on; }

static void dl_fail(const char *what, NgxResult r) {
    rt_log("dlaa: %s failed (%08x): DLAA/DLSS off for this run", what, (unsigned)r);
    D.failed = 1;
}

static int image2d(uint32_t w, uint32_t h, VkFormat f, VkImageUsageFlags usage, VkImage *img, VmaAllocation *mem,
                   VkImageView *view) {
    const VkCtx *c = vk_ctx();
    VkImageCreateInfo ii = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D, .format = f,
                            .extent = {w, h, 1}, .mipLevels = 1, .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT,
                            .tiling = VK_IMAGE_TILING_OPTIMAL, .usage = usage,
                            .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};
    VmaAllocationCreateInfo ai = {.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
    if (vmaCreateImage(c->vma, &ii, &ai, img, mem, NULL) != VK_SUCCESS) return 0;
    VkImageViewCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = *img,
                                .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = f,
                                .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    return vkCreateImageView(c->device, &vi, NULL, view) == VK_SUCCESS;
}

static void free_size(struct Size *e) {
    const VkCtx *c = vk_ctx();
    rec_drain();
    vk_queue_lock();
    vkDeviceWaitIdle(c->device);
    vk_queue_unlock();
    if (e->out_view) vkDestroyImageView(c->device, e->out_view, NULL);
    if (e->mv_view) vkDestroyImageView(c->device, e->mv_view, NULL);
    if (e->out) vmaDestroyImage(c->vma, e->out, e->out_mem);
    if (e->mv) vmaDestroyImage(c->vma, e->mv, e->mv_mem);
    if (e->nr_out_view) vkDestroyImageView(c->device, e->nr_out_view, NULL);
    if (e->nr_out) vmaDestroyImage(c->vma, e->nr_out, e->nr_out_mem);
    if (e->mask_view) vkDestroyImageView(c->device, e->mask_view, NULL);
    if (e->mask) vmaDestroyImage(c->vma, e->mask, e->mask_mem);
    for (int i = 0; i < 2; i++) {
        if (e->chars_view[i]) vkDestroyImageView(c->device, e->chars_view[i], NULL);
        if (e->chars[i]) vmaDestroyImage(c->vma, e->chars[i], e->chars_mem[i]);
    }
    if (e->feat && N.release) N.release(e->feat);
    if (e->nr_feat && NR.release) NR.release(e->nr_feat);
    memset(e, 0, sizeof *e);
}

static struct Size *size_for(VkCommandBuffer cb, uint32_t w, uint32_t h, uint32_t ow, uint32_t oh) {
    struct Size *e = NULL, *lru = &D.sizes[0];
    for (size_t i = 0; i < DLSS_SIZES; i++) {
        if (D.sizes[i].w == w && D.sizes[i].h == h && D.sizes[i].ow == ow && D.sizes[i].oh == oh) return &D.sizes[i];
        if (!D.sizes[i].out && !e) e = &D.sizes[i];
        if (D.sizes[i].used < lru->used) lru = &D.sizes[i];
    }
    if (!e) {
        if (D.last == lru) D.last = NULL;
        free_size(e = lru);
    }
    VkImageUsageFlags u = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                          VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    VkImageUsageFlags u8 = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    if (!image2d(ow, oh, VK_FORMAT_R16G16B16A16_SFLOAT, u, &e->out, &e->out_mem, &e->out_view) ||
        !image2d(w, h, VK_FORMAT_R16G16B16A16_SFLOAT, u, &e->nr_out, &e->nr_out_mem, &e->nr_out_view) ||
        !image2d(w, h, VK_FORMAT_R16G16_SFLOAT, u | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, &e->mv, &e->mv_mem, &e->mv_view) ||
        !image2d(w, h, VK_FORMAT_R8_UNORM, u8, &e->mask, &e->mask_mem, &e->mask_view) ||
        !image2d(w, h, VK_FORMAT_R8_UNORM, u8, &e->chars[0], &e->chars_mem[0], &e->chars_view[0]) ||
        !image2d(w, h, VK_FORMAT_R8_UNORM, u8, &e->chars[1], &e->chars_mem[1], &e->chars_view[1])) {
        free_size(e);
        return NULL;
    }
    VkImageMemoryBarrier2 ib[6];
    VkImage im[6] = {e->out, e->nr_out, e->mv, e->mask, e->chars[0], e->chars[1]};
    for (int i = 0; i < 6; i++)
        ib[i] = (VkImageMemoryBarrier2){.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
                                        .srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                                        .dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                                        .dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT,
                                        .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED, .newLayout = VK_IMAGE_LAYOUT_GENERAL,
                                        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                                        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .image = im[i],
                                        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    VkDependencyInfo di = {.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .imageMemoryBarrierCount = 6,
                           .pImageMemoryBarriers = ib};
    vkCmdPipelineBarrier2(cb, &di);
    e->w = w, e->h = h, e->ow = ow, e->oh = oh;
    return e;
}

static void full_barrier(VkCommandBuffer cb) {
    VkMemoryBarrier2 mb = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
                           .srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                           .srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT,
                           .dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                           .dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT};
    VkDependencyInfo di = {.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &mb};
    vkCmdPipelineBarrier2(cb, &di);
}

static NgxResourceVK res_image(VkImageView v, VkImage img, VkFormat f, uint32_t w, uint32_t h, VkImageAspectFlags a, int rw) {
    NgxResourceVK r;
    memset(&r, 0, sizeof r);
    r.r.img = (NgxImageView){v, img, {a, 0, 1, 0, 1}, f, w, h};
    r.type = 0;
    r.rw = rw;
    return r;
}

// ---- double-precision camera motion vectors + G-buffer character bias mask

#define CAM_BYTES 256u
#define CAM_BLOCK 0x940u
#define CAM_SLOT 0xa00u
#define MVM_SLOTS 16u

static int mv_init(void) {
    if (D.mv_ok >= 0) return D.mv_ok;
    D.mv_ok = 0;
    const VkCtx *c = vk_ctx();
    VkDescriptorSetLayoutBinding b[8] = {
        {0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {1, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {2, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {3, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {4, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {5, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {6, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {7, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL}};
    VkDescriptorSetLayoutCreateInfo dci = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
                                           .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT_KHR,
                                           .bindingCount = 8, .pBindings = b};
    VkPushConstantRange pr = {VK_SHADER_STAGE_COMPUTE_BIT, 0, 24};
    VkSamplerCreateInfo si = {.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO, .magFilter = VK_FILTER_NEAREST,
                              .minFilter = VK_FILTER_NEAREST, .mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST,
                              .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
                              .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
                              .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE};
    VkShaderModuleCreateInfo mi = {.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = sizeof dlaa_mv_spv,
                                   .pCode = dlaa_mv_spv};
    VkShaderModule m = VK_NULL_HANDLE;
    VkBufferCreateInfo bi = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = 2 * CAM_SLOT,
                             .usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT};
    VmaAllocationCreateInfo ai = {.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
    if (vkCreateDescriptorSetLayout(c->device, &dci, NULL, &D.mv_dsl) != VK_SUCCESS) goto fail;
    VkBufferCreateInfo mbi = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = MVM_SLOTS * 2 * CAM_BYTES,
                              .usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT};
    VmaAllocationCreateInfo mai = {.usage = VMA_MEMORY_USAGE_AUTO_PREFER_HOST,
                                   .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
                                            VMA_ALLOCATION_CREATE_MAPPED_BIT};
    VmaAllocationInfo minfo;
    if (vmaCreateBuffer(c->vma, &mbi, &mai, &D.mvm, &D.mvm_mem, &minfo) != VK_SUCCESS) goto fail;
    D.mvm_map = minfo.pMappedData;
    VkPipelineLayoutCreateInfo li = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1,
                                     .pSetLayouts = &D.mv_dsl, .pushConstantRangeCount = 1, .pPushConstantRanges = &pr};
    if (vkCreatePipelineLayout(c->device, &li, NULL, &D.mv_layout) != VK_SUCCESS ||
        vkCreateSampler(c->device, &si, NULL, &D.mv_samp) != VK_SUCCESS ||
        vkCreateShaderModule(c->device, &mi, NULL, &m) != VK_SUCCESS ||
        vmaCreateBuffer(c->vma, &bi, &ai, &D.camb, &D.camb_mem, NULL) != VK_SUCCESS)
        goto fail;
    VkComputePipelineCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
                                      .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                                                .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = m, .pName = "main"},
                                      .layout = D.mv_layout};
    VkResult r = vkCreateComputePipelines(c->device, VK_NULL_HANDLE, 1, &ci, NULL, &D.mv_pipe);
    vkDestroyShaderModule(c->device, m, NULL);
    if (r != VK_SUCCESS) goto fail;
    return D.mv_ok = 1;
fail:
    if (m) vkDestroyShaderModule(c->device, m, NULL);
    rt_log("dlaa: motion-vector compute pass setup failed: running with zero motion");
    return 0;
}

static int inv4(const double m[16], double o[16]) {
    double a[4][8];
    for (int r = 0; r < 4; r++)
        for (int k = 0; k < 8; k++) a[r][k] = k < 4 ? m[r * 4 + k] : (k - 4 == r);
    for (int col = 0; col < 4; col++) {
        int piv = col;
        for (int r = col + 1; r < 4; r++)
            if (fabs(a[r][col]) > fabs(a[piv][col])) piv = r;
        if (fabs(a[piv][col]) < 1e-300) return 0;
        for (int k = 0; k < 8; k++) { double t = a[col][k]; a[col][k] = a[piv][k]; a[piv][k] = t; }
        double d = a[col][col];
        for (int k = 0; k < 8; k++) a[col][k] /= d;
        for (int r = 0; r < 4; r++)
            if (r != col) {
                double f = a[r][col];
                for (int k = 0; k < 8; k++) a[r][k] -= f * a[col][k];
            }
    }
    for (int r = 0; r < 4; r++)
        for (int k = 0; k < 4; k++) o[r * 4 + k] = a[r][k + 4];
    return 1;
}

static int mv_pass(VkExec *ex, struct Size *e, VkImageView zv, float jx, float jy, float bias, int *masked) {
    *masked = 0;
    VkCommandBuffer cb = ex->cb;
    uint32_t w = e->w, h = e->h;
    VkDescriptorBufferInfo cam;
    uint32_t csz = D.cam_size ? D.cam_size : CAM_BLOCK;
    if (!mv_init() || !D.cam_addr || !vk_usnap_find(D.cam_addr, csz, 4, &cam)) {
        D.mv_none++;
        D.cam_prev_ok = 0;
        e->chars_ok = 0;
        return 0;
    }
    const float *cr = (const float *)vk_usnap_bytes(D.cam_addr + 48, 64);
    double cur_vp[16], prev_vp[16], m[16], ci[16];
    int have_m = 0;
    if (cr) {
        for (int i = 0; i < 16; i++) cur_vp[i] = cr[i];
        if (D.cam_prev_ok && inv4(cur_vp, ci)) {
            memcpy(prev_vp, D.cam_prev, sizeof prev_vp);
            for (int r = 0; r < 4; r++)
                for (int k = 0; k < 4; k++) {
                    double v = 0;
                    for (int j = 0; j < 4; j++) v += prev_vp[r * 4 + j] * ci[j * 4 + k];
                    m[r * 4 + k] = v;
                }
            have_m = 1;
        }
    }
    int s = D.cam_slot, had_prev = D.cam_prev_ok;
    VkBufferCopy bc = {cam.offset, (VkDeviceSize)s * CAM_SLOT, csz};
    vkCmdCopyBuffer(cb, cam.buffer, D.camb, 1, &bc);
    full_barrier(cb);
    D.cam_slot ^= 1, D.cam_prev_ok = cr != NULL;
    if (cr) memcpy(D.cam_prev, cur_vp, sizeof cur_vp);
    if (!had_prev || !have_m) {
        e->chars_ok = 0;
        return 0;
    }
    // Near-plane-invariant scene-cut detection. Comparing clip-space m[10] against 1.0 fails during normal walking
    // because m[10] = 1 + (A/B)*dz ≈ 1 + dz/(2*near) diverges past 0.35 at normal running speed (~0.08 m/frame) and
    // across dynamic near-plane adjustments, falsely resetting DLSS + AutoExposure every frame. Instead, reject only
    // non-finite matrices, >~35°/FOV view-direction snaps at far depth (z_ndc=0.99), or >15 m single-frame teleports
    // measured from world-space eye position (column 2 of inv(VP) / [3,2]).
    int cam_cut = 0;
    for (int i = 0; i < 16; i++) {
        if (!isfinite(m[i])) { cam_cut = 1; break; }
    }
    if (!cam_cut) {
        double cx = m[2] * 0.99 + m[3], cy = m[6] * 0.99 + m[7], cw = m[14] * 0.99 + m[15];
        if (cw <= 0.15 || fabs(cx / cw) > 0.85 || fabs(cy / cw) > 0.85 ||
            fabs(m[0] - 1.0) > 0.50 || fabs(m[5] - 1.0) > 0.50) {
            cam_cut = 1;
        } else {
            double pi[16];
            if (inv4(prev_vp, pi) && fabs(ci[14]) > 1e-12 && fabs(pi[14]) > 1e-12) {
                double dx = ci[2] / ci[14] - pi[2] / pi[14];
                double dy = ci[6] / ci[14] - pi[6] / pi[14];
                double dz = ci[10] / ci[14] - pi[10] / pi[14];
                if (dx * dx + dy * dy + dz * dz > 15.0 * 15.0) cam_cut = 1;
            }
        }
    }
    if (cam_cut) {
        D.reset = 1;
        e->chars_ok = 0;
        return 0;
    }
    VkDescriptorImageInfo zi = {D.mv_samp, zv, VK_IMAGE_LAYOUT_GENERAL};
    VkDescriptorImageInfo oi = {VK_NULL_HANDLE, e->mv_view, VK_IMAGE_LAYOUT_GENERAL};
    uint32_t ms = D.mvm_slot++ % MVM_SLOTS;
    float *blk = (float *)(D.mvm_map + (size_t)ms * 2 * CAM_BYTES);
    memset(blk, 0, 2 * CAM_BYTES);
    for (int r = 0; r < 4; r++)
        for (int k = 0; k < 4; k++)
            blk[12 + r * 4 + k] = r == k ? 1.0f : 0.0f, blk[64 + 12 + r * 4 + k] = (float)m[r * 4 + k];
    vmaFlushAllocation(vk_ctx()->vma, D.mvm_mem, (VkDeviceSize)ms * 2 * CAM_BYTES, 2 * CAM_BYTES);
    VkDescriptorBufferInfo cur = {D.mvm, (VkDeviceSize)ms * 2 * CAM_BYTES, CAM_BYTES};
    VkDescriptorBufferInfo prev = {D.mvm, (VkDeviceSize)ms * 2 * CAM_BYTES + CAM_BYTES, CAM_BYTES};

    const VkExecTarget *ids = &D.ids;
    int use = bias > 0 && D.ids_ok && ids->image && ids->width == w && ids->height == h && !ids->is3d;
    VkImageView iv = use ? vk_exec_target_view(ids->img, ids->format, VK_IMAGE_VIEW_TYPE_2D, VK_IMAGE_ASPECT_COLOR_BIT,
                                               ids->level, ids->base_layer, 1, 0)
                         : e->mask_view;
    int cur_c = e->chars_cur;
    VkDescriptorImageInfo ii = {D.mv_samp, iv, VK_IMAGE_LAYOUT_GENERAL};
    VkDescriptorImageInfo mki = {VK_NULL_HANDLE, e->mask_view, VK_IMAGE_LAYOUT_GENERAL};
    VkDescriptorImageInfo cpi = {VK_NULL_HANDLE, e->chars_view[cur_c ^ 1], VK_IMAGE_LAYOUT_GENERAL};
    VkDescriptorImageInfo coi = {VK_NULL_HANDLE, e->chars_view[cur_c], VK_IMAGE_LAYOUT_GENERAL};
    VkWriteDescriptorSet wr[8] = {
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstBinding = 0, .descriptorCount = 1,
         .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &zi},
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstBinding = 1, .descriptorCount = 1,
         .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, .pImageInfo = &oi},
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstBinding = 2, .descriptorCount = 1,
         .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .pBufferInfo = &cur},
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstBinding = 3, .descriptorCount = 1,
         .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .pBufferInfo = &prev},
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstBinding = 4, .descriptorCount = 1,
         .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &ii},
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstBinding = 5, .descriptorCount = 1,
         .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, .pImageInfo = &mki},
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstBinding = 6, .descriptorCount = 1,
         .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, .pImageInfo = &cpi},
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstBinding = 7, .descriptorCount = 1,
         .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, .pImageInfo = &coi}};
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, D.mv_pipe);
    rec_push(vk_pipeline_push_fn(), cb, VK_PIPELINE_BIND_POINT_COMPUTE, D.mv_layout, 0, 8, wr);
    float pc[6] = {(float)w, (float)h, jx, jy, use ? bias : 0.0f, use && e->chars_ok ? 1.0f : 0.0f};
    vkCmdPushConstants(cb, D.mv_layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof pc, pc);
    vkCmdDispatch(cb, (w + 7) / 8, (h + 7) / 8, 1);
    full_barrier(cb);
    D.mv_frames++;
    if (use) e->chars_cur ^= 1, e->chars_ok = 1, D.masked++;
    else e->chars_ok = 0;
    *masked = use;
    return 1;
}

// ---- reactive mask (opt-in TOTK_DLSS_REACTIVE=1)

#define MASK_THR 0.1f
#define MASK_GAIN 2.5f
#define SNAPS 3

static struct {
    struct Snap {
        uint32_t w, h;
        VkFormat f;
        VkImage before, mask;
        VmaAllocation before_mem, mask_mem;
        VkImageView before_view, mask_view;
        uint64_t used;
    } s[SNAPS];
    struct Snap *cur;
    VkDescriptorSetLayout dsl;
    VkPipelineLayout layout;
    VkPipeline pipe;
    int ok, knob;
    uint64_t made, missed;
} R = {.ok = -1, .knob = -1};

static int mask_init(void) {
    if (R.knob < 0) R.knob = rt_knob("DLSS_REACTIVE", "0");
    if (!R.knob) return 0;
    if (R.ok >= 0) return R.ok;
    R.ok = 0;
    const VkCtx *c = vk_ctx();
    VkDescriptorSetLayoutBinding b[3] = {
        {0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {2, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL}};
    VkDescriptorSetLayoutCreateInfo dci = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
                                           .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT_KHR,
                                           .bindingCount = 3, .pBindings = b};
    VkPushConstantRange pr = {VK_SHADER_STAGE_COMPUTE_BIT, 0, 16};
    VkShaderModuleCreateInfo mi = {.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = sizeof dlaa_mask_spv,
                                   .pCode = dlaa_mask_spv};
    VkShaderModule m = VK_NULL_HANDLE;
    if (vkCreateDescriptorSetLayout(c->device, &dci, NULL, &R.dsl) != VK_SUCCESS) goto fail;
    VkPipelineLayoutCreateInfo li = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1,
                                     .pSetLayouts = &R.dsl, .pushConstantRangeCount = 1, .pPushConstantRanges = &pr};
    if (vkCreatePipelineLayout(c->device, &li, NULL, &R.layout) != VK_SUCCESS ||
        vkCreateShaderModule(c->device, &mi, NULL, &m) != VK_SUCCESS)
        goto fail;
    VkComputePipelineCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
                                      .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                                                .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = m, .pName = "main"},
                                      .layout = R.layout};
    VkResult r = vkCreateComputePipelines(c->device, VK_NULL_HANDLE, 1, &ci, NULL, &R.pipe);
    vkDestroyShaderModule(c->device, m, NULL);
    if (r != VK_SUCCESS) goto fail;
    return R.ok = 1;
fail:
    if (m) vkDestroyShaderModule(c->device, m, NULL);
    return 0;
}

static void free_snap(struct Snap *s) {
    const VkCtx *c = vk_ctx();
    rec_drain();
    vk_queue_lock();
    vkDeviceWaitIdle(c->device);
    vk_queue_unlock();
    if (s->before_view) vkDestroyImageView(c->device, s->before_view, NULL);
    if (s->mask_view) vkDestroyImageView(c->device, s->mask_view, NULL);
    if (s->before) vmaDestroyImage(c->vma, s->before, s->before_mem);
    if (s->mask) vmaDestroyImage(c->vma, s->mask, s->mask_mem);
    memset(s, 0, sizeof *s);
}

static struct Snap *snap_for(VkCommandBuffer cb, uint32_t w, uint32_t h, VkFormat f) {
    static uint64_t tick;
    struct Snap *e = NULL, *lru = &R.s[0];
    for (int i = 0; i < SNAPS; i++) {
        if (R.s[i].w == w && R.s[i].h == h && R.s[i].f == f) return R.s[i].used = ++tick, &R.s[i];
        if (!R.s[i].before && !e) e = &R.s[i];
        if (R.s[i].used < lru->used) lru = &R.s[i];
    }
    if (!e) free_snap(e = lru);
    VkImageUsageFlags u = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    if (!image2d(w, h, f, u, &e->before, &e->before_mem, &e->before_view) ||
        !image2d(w, h, VK_FORMAT_R8_UNORM, u | VK_IMAGE_USAGE_STORAGE_BIT, &e->mask, &e->mask_mem, &e->mask_view)) {
        free_snap(e);
        return NULL;
    }
    VkImageMemoryBarrier2 ib[2];
    VkImage im[2] = {e->before, e->mask};
    for (int i = 0; i < 2; i++)
        ib[i] = (VkImageMemoryBarrier2){.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
                                        .srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                                        .dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                                        .dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT,
                                        .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED, .newLayout = VK_IMAGE_LAYOUT_GENERAL,
                                        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                                        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .image = im[i],
                                        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    VkDependencyInfo di = {.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .imageMemoryBarrierCount = 2,
                           .pImageMemoryBarriers = ib};
    vkCmdPipelineBarrier2(cb, &di);
    e->w = w, e->h = h, e->f = f, e->used = ++tick;
    return e;
}

static void mask_snapshot(VkExec *ex, const VkExecTarget *t) {
    R.cur = NULL;
    if (mask_init() <= 0) return;
    struct Snap *s = snap_for(ex->cb, t->width, t->height, t->format);
    if (!s) return;
    vk_exec_barrier(ex);
    VkImageCopy c = {.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, t->level, t->base_layer, 1},
                     .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .extent = {t->width, t->height, 1}};
    vkCmdCopyImage(ex->cb, t->image, VK_IMAGE_LAYOUT_GENERAL, s->before, VK_IMAGE_LAYOUT_GENERAL, 1, &c);
    full_barrier(ex->cb);
    ex->recorded += 2;
    R.cur = s;
}

static struct Snap *mask_pass(VkCommandBuffer cb, VkImageView cv, uint32_t w, uint32_t h) {
    struct Snap *s = R.cur;
    R.cur = NULL;
    if (mask_init() <= 0) return NULL;
    if (!s || s->w != w || s->h != h || s->f != D.color.format) return R.missed++, NULL;
    VkDescriptorImageInfo bi = {D.mv_samp, s->before_view, VK_IMAGE_LAYOUT_GENERAL};
    VkDescriptorImageInfo ai = {D.mv_samp, cv, VK_IMAGE_LAYOUT_GENERAL};
    VkDescriptorImageInfo mi = {VK_NULL_HANDLE, s->mask_view, VK_IMAGE_LAYOUT_GENERAL};
    VkWriteDescriptorSet wr[3] = {
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstBinding = 0, .descriptorCount = 1,
         .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &bi},
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstBinding = 1, .descriptorCount = 1,
         .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &ai},
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstBinding = 2, .descriptorCount = 1,
         .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, .pImageInfo = &mi}};
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, R.pipe);
    rec_push(vk_pipeline_push_fn(), cb, VK_PIPELINE_BIND_POINT_COMPUTE, R.layout, 0, 3, wr);
    float pc[4] = {(float)w, (float)h, MASK_THR, MASK_GAIN};
    vkCmdPushConstants(cb, R.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof pc, pc);
    vkCmdDispatch(cb, (w + 7) / 8, (h + 7) / 8, 1);
    full_barrier(cb);
    R.made++;
    return s;
}

// ---- Halton subpixel jitter

static float halton(uint32_t i, uint32_t b) {
    float f = 1, r = 0;
    for (; i; i /= b) f /= (float)b, r += f * (float)(i % b);
    return r;
}

void vk_dlaa_viewport(VkExec *ex, VkViewport *v) {
    if (!D.jit_ok || D.ended || D.nr_on || !ex->depth.image || ex->depth.image != D.jdepth) return;
    v->x += D.jx, v->y += D.jy;
    D.ux = D.jx, D.uy = D.jy;
    D.jit_used = 1;
}

void vk_dlaa_draw(VkExec *ex) {
    if (!dl_active() || D.ended) return;
    const VkExecTarget *z = &ex->depth;
    if (!z->image || z->width < DLAA_SCENE_MIN_W || z->format != VK_FORMAT_D32_SFLOAT) return;
    if (D.jdepth && z->image != D.jdepth) return;
    // Prefer the main G-buffer pass's camera block; once captured, do not let later particle/XLU passes
    // with shifted near-planes overwrite D.cam_addr.
    if (D.cam_addr && ex->pass_ncolor < 3) return;
    const p_bind_buf *b = &ex->ubo[0][1];   // TotK: constant bank c4 (0x940-byte scene camera block)
    if (b->size == 0x940 && b->addr) {
        D.cam_addr = b->addr, D.cam_size = 0x940;
    } else {
        b = &ex->ubo[0][0];                 // BotW: constant bank c3 (0x920-byte scene camera block, +48 ViewProj)
        if (b->size == 0x920 && b->addr) D.cam_addr = b->addr, D.cam_size = 0x920;
    }
}

static void next_jitter(uint32_t w, uint32_t ow) {
    static int nj = -1;
    if (nj < 0) nj = !rt_knob("DLAA_JITTER", "1");
    if (D.nr_on) {
        D.jx = D.jy = 0.0f;
        D.jit_ok = 0;
        return;
    }
    double r = w ? (double)ow / w : 1.0;
    uint32_t phases = (uint32_t)ceil(8.0 * r * r - 1e-6);
    if (phases < 16) phases = 16;
    if (phases > 72) phases = 72;
    uint32_t i = D.jframe++ % phases + 1;
    D.jx = halton(i, 2) - 0.5f, D.jy = halton(i, 3) - 0.5f;
    D.jit_ok = !D.hold && !nj;
}

// ---- DLSS model generation & preset resolution

static int parse_explicit_letter(const char *v) {
    if (!v || !*v) return 0;
    if (!strncmp(v, "preset_", 7) && v[7] && !v[8]) {
        int c = v[7] | 0x20;
        return c >= 'a' && c <= 'm' ? c - 'a' + 1 : 0;
    }
    int c = v[0] && !v[1] ? v[0] | 0x20 : 0;
    return c >= 'a' && c <= 'm' ? c - 'a' + 1 : 0;
}

const char *vk_dlaa_normalize_model(const char *cfg_str) {
    if (!cfg_str || !*cfg_str || !strcmp(cfg_str, "auto")) return "auto";
    if (!strcmp(cfg_str, "cnn")) return "cnn";
    if (!strcmp(cfg_str, "transformer_gen1")) return "transformer_gen1";
    if (!strcmp(cfg_str, "transformer_gen2")) return "transformer_gen2";
    if (!strcmp(cfg_str, "preset_l") || !strcmp(cfg_str, "l") || !strcmp(cfg_str, "L")) return "preset_l";
    if (!strcmp(cfg_str, "preset_m") || !strcmp(cfg_str, "m") || !strcmp(cfg_str, "M")) return "transformer_gen2";
    int letter = parse_explicit_letter(cfg_str);
    if (letter >= 1 && letter <= 6) return "cnn";
    if (letter == 12) return "preset_l";
    if (letter == 13) return "transformer_gen2";
    return "transformer_gen1";
}

int vk_dlaa_resolve_preset(const char *cfg_str, int quality_val, char *out_gen, size_t gen_cap, int *out_gated) {
    int gated = 0;
    const char *gen = "Transformer Gen 1 (DLSS 4)";
    int pr = 11;   // Preset K (recommended sharpest default for DLAA / Quality / Balanced)
    int rtx40 = vk_gpu_is_rtx40_plus();
    int letter = parse_explicit_letter(cfg_str);

    if (letter > 0) {
        if (letter >= 12 && !rtx40) {
            pr = 11, gated = 1, gen = "Transformer Gen 1 (DLSS 4)";
        } else {
            pr = letter;
            gen = letter <= 6 ? "CNN (DLSS 3)" : letter <= 11 ? "Transformer Gen 1 (DLSS 4)" : "Transformer Gen 2 (DLSS 4.5)";
        }
    } else if (!cfg_str || !*cfg_str || !strcmp(cfg_str, "auto")) {
        // NVIDIA DLSS 4.5 Auto matrix: Preset K for DLAA/UltraQuality/Quality/Balanced (avoids softening);
        // Preset M for Performance (50%) and Preset L for Ultra Performance (33%) on RTX 40/50.
        if (rtx40 && quality_val == 0) {
            pr = 13, gen = "Transformer Gen 2 (DLSS 4.5)";
        } else if (rtx40 && quality_val == 3) {
            pr = 12, gen = "Transformer Gen 2 (DLSS 4.5)";
        } else {
            pr = 11, gen = "Transformer Gen 1 (DLSS 4)";
        }
    } else if (!strcmp(cfg_str, "cnn")) {
        gen = "CNN (DLSS 3)";
        pr = (quality_val == NGX_PERFQ_DLAA || quality_val == 3) ? 6 : 5;
    } else if (!strcmp(cfg_str, "transformer_gen2")) {
        if (!rtx40) {
            pr = 11, gated = 1, gen = "Transformer Gen 1 (DLSS 4)";
        } else {
            gen = "Transformer Gen 2 (DLSS 4.5)";
            pr = (quality_val == 3) ? 12 : 13;
        }
    }
    if (out_gen && gen_cap) snprintf(out_gen, gen_cap, "%s", gen);
    if (out_gated) *out_gated = gated;
    return pr;
}

static float char_bias(void) {
    const char *v = cfg_get("TOTK_DLSS_CHAR_MASK");
    long n = v && *v ? strtol(v, NULL, 10) : 65;
    return n <= 0 ? 0.0f : n >= 100 ? 1.0f : (float)n / 100.0f;
}

static int perf_quality(uint32_t w, uint32_t ow) {
    if (w >= ow) return NGX_PERFQ_DLAA;
    double k = (double)w / ow;
    return k >= 0.66 ? 2 : k >= 0.57 ? 1 : k >= 0.49 ? 0 : 3;
}

int vk_dlaa_ui_status(char *gen_buf, size_t gen_cap, char *preset_char_out, int *out_gated) {
    unsigned o[2], s[2];
    res_sizes(o, s);
    int q = D.last ? perf_quality(D.last->w, D.last->ow) : perf_quality(s[0], o[0]);
    const char *cfg = cfg_value("TOTK_DLSS_PRESET");
    int gated = 0;
    int pr = vk_dlaa_resolve_preset(cfg, q, gen_buf, gen_cap, &gated);
    if (preset_char_out) *preset_char_out = (char)('A' + pr - 1);
    if (out_gated) *out_gated = gated;
    return (!vk_gpu_is_nvidia() || vk_dlaa_init_failed()) ? 0 : pr;
}

static void evaluate(VkExec *ex, const VkExecTarget *dst) {
    const VkExecTarget *t = &D.color, *z = &D.depth;
    if (!dst) dst = t;
    uint32_t w = t->width, h = t->height, ow = dst->width, oh = dst->height;
    VkCommandBuffer cb = ex->cb;
    vk_exec_barrier(ex);
    if (D.preset_dirty) {
        for (size_t i = 0; i < DLSS_SIZES; i++)
            if (D.sizes[i].out) free_size(&D.sizes[i]);
        D.last = NULL, D.preset_dirty = 0;
    }
    struct Size *e = size_for(cb, w, h, ow, oh);
    if (!e) return dl_fail("work image creation", 0);
    if (e != D.last) D.reset = 1, D.why[0]++, e->chars_ok = 0;
    VkImageView zv = vk_exec_target_view(z->img, z->format, VK_IMAGE_VIEW_TYPE_2D, VK_IMAGE_ASPECT_DEPTH_BIT,
                                         z->level, z->base_layer, 1, 0);
    VkImageView cv = vk_exec_target_view(t->img, t->format, VK_IMAGE_VIEW_TYPE_2D, VK_IMAGE_ASPECT_COLOR_BIT,
                                         t->level, t->base_layer, 1, 0);
    if (!zv || !cv) return;
    int is_nr = (D.backend == 1) && cfg_bool("TOTK_DLSS_NR");
    float jx = (D.jit_used && !is_nr) ? D.ux : 0.0f, jy = (D.jit_used && !is_nr) ? D.uy : 0.0f;
    static int no_mv = -1;
    if (no_mv < 0) no_mv = !rt_knob("DLAA_MV", "1");
    int masked = 0, has_mv = !no_mv && mv_pass(ex, e, zv, jx, jy, char_bias(), &masked);
    if (!has_mv) {
        VkClearColorValue zero = {{0, 0, 0, 0}};
        VkImageSubresourceRange all = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        vkCmdClearColorImage(cb, e->mv, VK_IMAGE_LAYOUT_GENERAL, &zero, 1, &all);
        full_barrier(cb);
        if (!no_mv) D.reset = 1, D.why[1]++;
    }
    struct Snap *mk = (D.backend == 1 && D.mv_samp) ? mask_pass(cb, cv, w, h) : NULL;
    // Drain the recorder thread before NGX / FSR 4 / XeSS writes directly into cb.
    rec_drain();

    if (D.last_color != t->image) D.reset = 1, D.why[2]++, D.last_color = t->image;

    uint64_t now = plat_now_ns();
    double dt = D.last_eval_ns ? (now - D.last_eval_ns) / 1e6 : 0;
    D.last_eval_ns = now;
    float dt_ms = (dt > 0 && dt < 100) ? (float)dt : 16.67f;

    int nr_active = 0;
    if (D.backend == 2 || D.backend == 3) {
        if (!vk_fsr4_eval_scene(cb,
                                t->image, t->format, t->width, t->height, t->img ? t->img->usage : 0,
                                z->image, z->format, z->width, z->height, z->img ? z->img->usage : 0,
                                z->img ? z->img->aspect : VK_IMAGE_ASPECT_DEPTH_BIT,
                                e->mv, VK_FORMAT_R16G16_SFLOAT, w, h,
                                e->out, VK_FORMAT_R16G16B16A16_SFLOAT, ow, oh,
                                w, h, jx, jy, D.reset, 0, dt_ms)) {
            D.up = 0;
            D.failed = 1;
            return;
        }
    } else if (D.backend == 4) {
        if (!vk_xess_eval_scene(cb,
                                t->image, cv, t->format, t->width, t->height,
                                z->image, zv, z->format, z->width, z->height,
                                z->img ? z->img->aspect : VK_IMAGE_ASPECT_DEPTH_BIT,
                                e->mv, e->mv_view, VK_FORMAT_R16G16_SFLOAT, w, h,
                                e->out, e->out_view, VK_FORMAT_R16G16B16A16_SFLOAT, ow, oh,
                                w, h, jx, jy, D.reset, 0)) {
            D.up = 0;
            D.failed = 1;
            return;
        }
    } else {
        if (!D.params && !NGX_OK(N.alloc_params(&D.params))) return dl_fail("parameter allocation", 0);
        NgxParam *p = D.params;

        static char last_nr_preset[16] = "";
        const char *nr_p = cfg_value("TOTK_DLSS_NR_PRESET");
        if (is_nr != D.last_is_nr || strcmp(nr_p, last_nr_preset)) {
            snprintf(last_nr_preset, sizeof last_nr_preset, "%s", nr_p);
            if (e->feat && N.release) N.release(e->feat), e->feat = NULL;
            if (e->nr_feat && NR.release) NR.release(e->nr_feat), e->nr_feat = NULL;
            D.last_is_nr = is_nr;
            D.failed = 0;
        }
        if (is_nr && NR.loaded && NR.inited && !e->nr_feat) {
            int nr_preset_id = !strcmp(nr_p, "preset_a") ? 1 : 2;
            p_setu(p, "CreationNodeMask", 1);
            p_setu(p, "VisibilityNodeMask", 1);
            p_setu(p, "DLSSNR.Width", w);
            p_setu(p, "DLSSNR.Height", h);
            p_setu(p, "Width", w);
            p_setu(p, "Height", h);
            p_setu(p, "OutWidth", w);
            p_setu(p, "OutHeight", h);
            p_setu(p, "DLSSNR.Hint.Render.Preset", (unsigned)nr_preset_id);
            p_setu(p, "DLSSNR.UICorrection", 1);
            p_setf(p, "DLSSNR.Intensity", 1.0f);
            p_setu(p, "DLSSNR.Style", 0);
            p_setf(p, "DLSSNR.LocalStructureStrength", 0.8f);
            p_setf(p, "DLSSNR.LocalToneStrength", 0.5f);
            p_setf(p, "DLSSNR.SkinStructureStrength", 0.5f);
            p_setu(p, "DLSSNR.UseAutoMask", 1);
            p_setu(p, "DLSSNR.Enabled", 1);
            NgxResult nr = NR.create(cb, NGX_FEATURE_NEURAL_RENDERING, p, &e->nr_feat);
            if (NGX_OK(nr) && e->nr_feat)
                rt_log("dlaa: DLSS-NR Preset %c ACTIVE at %ux%u", nr_preset_id == 1 ? 'A' : 'B', w, h);
            else
                e->nr_feat = NULL;
        }
        if (!e->feat) {
            p_setu(p, "CreationNodeMask", 1);
            p_setu(p, "VisibilityNodeMask", 1);
            p_setu(p, "Width", w);
            p_setu(p, "Height", h);
            p_setu(p, "OutWidth", ow);
            p_setu(p, "OutHeight", oh);
            p_seti(p, "PerfQualityValue", perf_quality(w, ow));
            p_seti(p, "DLSS.Feature.Create.Flags", (1 << 0) | (1 << 1) | (1 << 6));
            p_seti(p, "DLSS.Enable.Output.Subrects", 0);
            if (!D.preset_cfg[0]) snprintf(D.preset_cfg, sizeof D.preset_cfg, "%s", cfg_value("TOTK_DLSS_PRESET"));
            static const struct { const char *key; int q; } hints[] = {
                {"DLSS.Hint.Render.Preset.DLAA", NGX_PERFQ_DLAA},
                {"DLSS.Hint.Render.Preset.UltraQuality", 4},
                {"DLSS.Hint.Render.Preset.Quality", 2},
                {"DLSS.Hint.Render.Preset.Balanced", 1},
                {"DLSS.Hint.Render.Preset.Performance", 0},
                {"DLSS.Hint.Render.Preset.UltraPerformance", 3},
            };
            for (size_t i = 0; i < sizeof hints / sizeof *hints; i++) {
                int hp = vk_dlaa_resolve_preset(D.preset_cfg, hints[i].q, NULL, 0, NULL);
                p_setu(p, hints[i].key, (unsigned)hp);
            }
            NgxResult cr = N.create(cb, NGX_FEATURE_SUPERSAMPLING, p, &e->feat);
            if (!NGX_OK(cr) || !e->feat) {
                D.up = 0;
                return dl_fail("DLSS feature creation", cr);
            }
            probe_dlss_dll_version();
            int q = perf_quality(w, ow), gated = 0;
            char gen_name[48];
            int pr = vk_dlaa_resolve_preset(D.preset_cfg, q, gen_name, sizeof gen_name, &gated);
            rt_log("dlaa: DLSS SuperSampling%s%s created at %ux%u -> %ux%u, quality %d, model %s, preset %c%s (scene fmt %d, depth fmt %d)",
                   N.dlss_ver[0] ? " v" : "", N.dlss_ver,
                   w, h, ow, oh, q, gen_name, 'A' + pr - 1, gated ? " [FP8 GATED -> Gen 1]" : "",
                   (int)t->format, (int)z->format);
        }
        NgxResourceVK rc = res_image(cv, t->image, t->format, w, h, VK_IMAGE_ASPECT_COLOR_BIT, 0);
        NgxResourceVK ro = res_image(e->out_view, e->out, VK_FORMAT_R16G16B16A16_SFLOAT, ow, oh, VK_IMAGE_ASPECT_COLOR_BIT, 1);
        NgxResourceVK r_nr_out = res_image(e->nr_out_view, e->nr_out, VK_FORMAT_R16G16B16A16_SFLOAT, w, h, VK_IMAGE_ASPECT_COLOR_BIT, 1);
        NgxResourceVK rz = res_image(zv, z->image, z->format, w, h, VK_IMAGE_ASPECT_DEPTH_BIT, 0);
        NgxResourceVK rm = res_image(e->mv_view, e->mv, VK_FORMAT_R16G16_SFLOAT, w, h, VK_IMAGE_ASPECT_COLOR_BIT, 0);
        p_setf(p, "FrameTimeDeltaInMsec", dt_ms);

        nr_active = (is_nr && e->nr_feat && NR.evaluate);
        if (nr_active) {
            int passes = cfg_int("TOTK_DLSS_NR_PASSES");
            if (passes < 1) passes = 1;
            if (passes > 4) passes = 4;
            p_seti(p, "DLSSNR.Enabled", 1);
            p_setu(p, "DLSSNR.Width", w);
            p_setu(p, "DLSSNR.Height", h);
            p_seti(p, "DLSSNR.DepthInverted", 0);
            p_seti(p, "DLSSNR.Reset", D.reset);
            p_setu(p, "DLSSNR.ColorSubrectBaseX", 0);
            p_setu(p, "DLSSNR.ColorSubrectBaseY", 0);
            p_setu(p, "DLSSNR.ColorSubrectWidth", w);
            p_setu(p, "DLSSNR.ColorSubrectHeight", h);
            p_setu(p, "DLSSNR.OutputSubrectBaseX", 0);
            p_setu(p, "DLSSNR.OutputSubrectBaseY", 0);
            p_setu(p, "DLSSNR.OutputSubrectWidth", w);
            p_setu(p, "DLSSNR.OutputSubrectHeight", h);
            p_setu(p, "DLSSNR.DepthSubrectBaseX", 0);
            p_setu(p, "DLSSNR.DepthSubrectBaseY", 0);
            p_setu(p, "DLSSNR.DepthSubrectWidth", w);
            p_setu(p, "DLSSNR.DepthSubrectHeight", h);
            p_setu(p, "DLSSNR.MVecSubrectBaseX", 0);
            p_setu(p, "DLSSNR.MVecSubrectBaseY", 0);
            p_setu(p, "DLSSNR.MVecSubrectWidth", w);
            p_setu(p, "DLSSNR.MVecSubrectHeight", h);
            p_setf(p, "DLSSNR.MVecScaleX", 1.0f);
            p_setf(p, "DLSSNR.MVecScaleY", 1.0f);
            p_setf(p, "DLSSNR.Intensity", 1.0f);
            p_setu(p, "DLSSNR.Style", 0);
            p_setf(p, "DLSSNR.LocalStructureStrength", 0.8f);
            p_setf(p, "DLSSNR.LocalToneStrength", 0.5f);
            p_setf(p, "DLSSNR.SkinStructureStrength", 0.5f);
            p_setu(p, "DLSSNR.UseAutoMask", 1);
            p_setu(p, "DLSSNR.UICorrection", 1);
            p_setp(p, "DLSSNR.Depth", &rz);
            p_setp(p, "DLSSNR.MVec", &rm);
            p_setp(p, "DLSSNR.Output", &r_nr_out);
            for (int p_idx = 0; p_idx < passes; p_idx++) {
                p_setp(p, "DLSSNR.Color", p_idx == 0 ? &rc : &r_nr_out);
                NgxResult nr_r = NR.evaluate(cb, e->nr_feat, p, NULL);
                if (!NGX_OK(nr_r)) { nr_active = 0; break; }
                full_barrier(cb);
                rec_drain();
            }
            if (nr_active) D.nr_evals += (uint64_t)passes;
        }

        NgxResourceVK *sr_input = nr_active ? &r_nr_out : &rc;
        p_setp(p, "Color", sr_input);
        p_setp(p, "Output", &ro);
        p_setp(p, "Depth", &rz);
        p_setp(p, "MotionVectors", &rm);
        p_setf(p, "Jitter.Offset.X", jx);
        p_setf(p, "Jitter.Offset.Y", jy);
        p_setf(p, "Sharpness", 0.0f);
        p_seti(p, "Reset", D.reset);
        NgxResourceVK rk = mk ? res_image(mk->mask_view, mk->mask, VK_FORMAT_R8_UNORM, w, h, VK_IMAGE_ASPECT_COLOR_BIT, 0)
                              : res_image(e->mask_view, e->mask, VK_FORMAT_R8_UNORM, w, h, VK_IMAGE_ASPECT_COLOR_BIT, 0);
        p_setp(p, "DLSS.Input.Bias.Current.Color.Mask", (mk || masked) ? (void *)&rk : NULL);
        p_setu(p, "DLSS.Input.Bias.Current.Color.Subrect.Base.X", 0);
        p_setu(p, "DLSS.Input.Bias.Current.Color.Subrect.Base.Y", 0);
        p_setf(p, "MV.Scale.X", 1.0f);
        p_setf(p, "MV.Scale.Y", 1.0f);
        p_setu(p, "DLSS.Render.Subrect.Dimensions.Width", w);
        p_setu(p, "DLSS.Render.Subrect.Dimensions.Height", h);
        p_setf(p, "DLSS.Pre.Exposure", 1.0f);
        p_setf(p, "DLSS.Exposure.Scale", 1.0f);

        NgxResult r = N.evaluate(cb, e->feat, p, NULL);
        if (!NGX_OK(r)) {
            D.up = 0;
            return dl_fail("DLSS evaluation", r);
        }
    }
    if (D.reset && (has_mv || !D.evals)) vk_fg_reset_history();
    D.reset = 0;
    D.last = e, e->used = D.evals + 1;
    full_barrier(cb);

    VkImageBlit b = {.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                     .srcOffsets = {{0, 0, 0}, {(int32_t)ow, (int32_t)oh, 1}},
                     .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, dst->level, dst->base_layer, 1},
                     .dstOffsets = {{0, 0, 0}, {(int32_t)ow, (int32_t)oh, 1}}};
    vkCmdBlitImage(cb, e->out, VK_IMAGE_LAYOUT_GENERAL, dst->image, VK_IMAGE_LAYOUT_GENERAL, 1, &b, VK_FILTER_NEAREST);
    full_barrier(cb);
    if (dst != t) {
        vk_dlaa_swap_img = t->img;
        vk_dlaa_swap_view = e->out_view;
    }
    ex->recorded += 4;
    vk_exec_draw_new_cb();
    D.jdepth = z->image;
    next_jitter(w, ow);
    if (++D.evals == 1 || D.evals == 300 || D.evals % 3600 == 0)
        rt_log("dlaa: %llu frames anti-aliased (scene %ux%u -> %ux%u; missed %llu, camera mv %llu, char mask %llu, "
               "no cam %llu, jitter holds %llu; resets: size %llu cam %llu tgt %llu%s)",
               (unsigned long long)D.evals, w, h, ow, oh, (unsigned long long)D.frames_missed,
               (unsigned long long)D.mv_frames, (unsigned long long)D.masked, (unsigned long long)D.mv_none,
               (unsigned long long)D.holds, (unsigned long long)D.why[0], (unsigned long long)D.why[1],
               (unsigned long long)D.why[2], nr_active ? ", DLSS-NR ACTIVE" : "");
}

static int scene_color(VkFormat f) {
    return f == VK_FORMAT_B10G11R11_UFLOAT_PACK32 || f == VK_FORMAT_R16G16B16A16_SFLOAT;
}

// Real bloom chain starts at ~1/4..1/6 of the 3D scene in both dimensions with no depth attachment
// (e.g. 512x288 or 640x360 at 1440p, 256x144 or 320x180 at 720p). Reject tiny mid-scene probes such as
// BotW's 1x1 exposure and 12x1 sky-LUT R11G11B10F passes that run right after the sky pass and before
// deferred lighting (which otherwise fired DLSS prematurely on a sky-only half-black scene buffer and
// poisoned Transformer Gen 2 history with pitch-black 64x64 tiles whenever a frame reached real bloom).
static int bloom_start(const VkExec *ex, uint32_t sw, uint32_t sh) {
    const VkExecTarget *c = &ex->color[0], *z = &ex->depth;
    if (!c->image || z->image || c->level || !scene_color(c->format)) return 0;
    uint32_t pw = ex->pass_w, ph = ex->pass_h;
    if (pw < 64 || ph < 36) return 0;
    if (pw * 4 > sw || ph * 4 > sh) return 0;
    if (pw * 16 < sw || ph * 16 < sh) return 0;
    return 1;
}

int vk_dlaa_pass(VkExec *ex) {
    if (!dl_active() || D.done) return 0;
    const VkExecTarget *c = &ex->color[0], *z = &ex->depth;
    // G-buffer: >= 3 colour targets + D32F depth >= DLAA_SCENE_MIN_W (Switch 2 pass 0168/0170/0172).
    if (ex->pass_ncolor >= 3 && z->image && z->format == VK_FORMAT_D32_SFLOAT && z->width >= DLAA_SCENE_MIN_W) {
        if (!D.gbuf || z->width > D.gbuf_w) D.gbuf_w = z->width, D.gbuf_h = z->height;
        D.gbuf = 1, D.armed = 0;
        if (c->image && c->format == VK_FORMAT_R8G8B8A8_UNORM && c->width == z->width && c->height == z->height &&
            c->samples <= 1 && !c->is3d && (!D.ids_ok || c->width >= D.ids.width))
            D.ids = *c, D.ids_ok = 1;
        return 0;
    }
    // Inventory preview guard: scene-sized target without depth followed by bloom ends scene without running DLAA.
    if (D.gbuf && !D.armed && !D.ended && !z->image && ex->pass_ncolor == 1 && c->image && scene_color(c->format) &&
        c->width >= D.gbuf_w && !c->level)
        D.nodepth = c->image;
    if (D.nodepth && !D.armed && !D.ended && bloom_start(ex, D.gbuf_w, D.gbuf_h)) {
        D.ended = 1;
        return 0;
    }
    // Scene light target (Switch 2 pass 0356/0358/0363): single R11G11B10F/RGBA16F + D32F depth.
    if (D.gbuf && !D.ended && ex->pass_ncolor == 1 && c->image && scene_color(c->format) && z->image &&
        z->format == VK_FORMAT_D32_SFLOAT && c->width == z->width && c->height == z->height &&
        c->width >= DLAA_SCENE_MIN_W && c->width >= D.gbuf_w &&
        (!D.armed || (c->width >= D.color.width && c->height >= D.color.height)) &&
        c->samples <= 1 && !c->is3d) {
        int first = !D.armed;
        D.color = *c, D.depth = *z, D.armed = 1, D.nodepth = VK_NULL_HANDLE;
        if (first) mask_snapshot(ex, c);
        return 0;
    }
    if (!D.armed) return 0;
    if (!D.ended) {
        // Bloom chain start: quarter-to-fifth resolution scene_color pass with no depth ends the 3D scene.
        if (!bloom_start(ex, D.color.width, D.color.height)) return 0;
        D.ended = 1;
        unsigned o[2], s[2];
        res_sizes(o, s);
        if (D.color.width + 2 < o[0]) return 0;   // Scene smaller than canvas: wait for the scaling/output pass
        D.done = 1;
        evaluate(ex, NULL);                     // 1:1 DLAA in place
        return 0;
    }
    // Scaling pass: one HDR scene-colour target at full output canvas size, no depth -> real DLSS Super Resolution!
    unsigned o[2], s[2];
    res_sizes(o, s);
    if (ex->pass_ncolor == 1 && c->image && !z->image && scene_color(c->format) &&
        c->width > D.color.width && c->width == o[0] && c->height == o[1] &&
        c->samples <= 1 && !c->is3d) {
        D.done = 1;
        D.up = 1;
        evaluate(ex, c);
        return D.up;
    }
    return 0;
}

static void preset_check(void) {
    unsigned v = cfg_version();
    if (v == D.cfg_seen) return;
    D.cfg_seen = v;
    D.nr_on = cfg_bool("TOTK_DLSS_NR");
    const char *cfg = cfg_value("TOTK_DLSS_PRESET");
    if (!cfg || !*cfg) cfg = "auto";
    if (!strcmp(cfg, D.preset_cfg)) return;
    snprintf(D.preset_cfg, sizeof D.preset_cfg, "%s", cfg);
    if (D.evals) {
        char gen_name[48];
        int gated = 0;
        int pq = D.last ? perf_quality(D.last->w, D.last->ow) : NGX_PERFQ_DLAA;
        int pr = vk_dlaa_resolve_preset(D.preset_cfg, pq, gen_name, sizeof gen_name, &gated);
        rt_log("dlaa: DLSS model changed to %s (preset %c%s); recreating features",
               gen_name, 'A' + pr - 1, gated ? ", FP8 gated" : "");
    }
    D.preset_dirty = 1, D.reset = 1;
}

static float dlss_lod_bias_for_preset(void) {
    // Official NVIDIA DLSS Programming Guide §3.5: mipBias = log2(renderWidth / outputWidth).
    float sc = res_totkns2_live_scene_scale();
    if (sc >= 0.99f) return -0.25f;
    float b = (float)log2((double)sc);
    if (b < -1.75f) b = -1.75f;
    return b;
}

void vk_dlaa_frame(void) {
    vk_dlaa_swap_img = NULL, vk_dlaa_swap_view = VK_NULL_HANDLE;
    preset_check();
    int want = wanted_temporal_backend();
    int on = want != 0;
    static float applied_bias = 0.0f;
    float want_bias = (on && !D.failed) ? dlss_lod_bias_for_preset() : 0.0f;
    if (fabsf(want_bias - applied_bias) > 0.01f) {
        applied_bias = want_bias;
        vk_sampler_dlss_bias(want_bias);
        rt_log("dlaa: texture mip LOD bias %.2f", (double)want_bias);
    }
    if (want != D.backend || on != D.on) {
        static const char *const bnames[] = {"off", "DLSS", "AMD FSR 4", "AMD FSR 3.1", "Intel XeSS 2"};
        rt_log("dlaa: temporal upscaler -> %s", bnames[want >= 0 && want <= 4 ? want : 0]);
        D.backend = want;
        D.on = on;
        D.failed = 0;
        D.reset = 1, D.cam_prev_ok = 0, D.jit_ok = D.jit_used = D.armed = D.done = D.gbuf = D.ended = D.up = 0;
        D.nodepth = VK_NULL_HANDLE;
        D.hold = 0;
        return;
    }
    if (!dl_active()) return;
    if (D.done != D.was_3d) {
        vk_fg_reset_history();
        D.was_3d = D.done;
    }
    if (!D.done) {
        D.frames_missed++;
        if (D.evals) D.reset = 1;
    }
    if (D.jit_used && !D.done) D.hold = 60, D.holds++;
    else if (D.hold) D.hold--;
    if (!D.done) D.jit_ok = 0;
    D.armed = D.done = D.jit_used = D.gbuf = D.ended = D.up = D.ids_ok = 0, D.nodepth = VK_NULL_HANDLE;
    D.cam_addr = 0, D.cam_size = 0;
}

// ---- Switch 2 FXAA skip (pass 0385: nvn2 0x79e4d8a882ad93b3 / fs SPIR-V 0x3aac20cb0815a74a)

static const uint64_t FXAA_ORIGIN[] = {0x79e4d8a882ad93b3ull};
static const uint64_t FXAA_FS[] = {0x3aac20cb0815a74aull, 0xf450003ebeb3dc52ull, 0x0a12f4bc2a9a4fbeull,
                                   0x5c43ae18948d52cbull, 0xaad42238801d31d8ull};

static uint64_t spirv_info(const GfxShader *s, int *out_fetch) {
    static struct { const GfxShader *s; uint64_t h; uint8_t fetch; } tab[4096];
    uintptr_t k = ((uintptr_t)s >> 4) * 0x9E3779B97F4A7C15ull;
    for (uint32_t i = 0, j = (uint32_t)(k >> 52); i < 4096; i++, j = (j + 1) & 4095) {
        if (tab[j].s == s) {
            if (out_fetch) *out_fetch = tab[j].fetch;
            return tab[j].h;
        }
        if (!tab[j].s) {
            uint64_t words = 0, h = 0xcbf29ce484222325ull;
            const uint32_t *w = gfx_shader_spirv(s, &words);
            const uint8_t *b = (const uint8_t *)w;
            for (uint64_t n = 0; b && n < words * 4; n++) h = (h ^ b[n]) * 0x100000001b3ull;
            uint8_t fetch = 0;
            for (uint64_t p = 5; w && p < words; ) {
                uint32_t ins = w[p], wc = ins >> 16;
                if (!wc) break;
                if ((ins & 0xffffu) == 95u) { fetch = 1; break; }   // SpvOpImageFetch (texelFetch)
                p += wc;
            }
            tab[j].s = s, tab[j].h = h, tab[j].fetch = fetch;
            if (out_fetch) *out_fetch = fetch;
            return h;
        }
    }
    if (out_fetch) *out_fetch = 0;
    return 0;
}

int vk_dlaa_skip_draw(VkExec *ex, const GfxShader *fs) {
    static uint64_t frame_read = ~0ull;
    static int fxaa = 1, fx_logged = 0, up_logged = 0;
    uint64_t f = __atomic_load_n(&gfx_counters.frames, __ATOMIC_RELAXED);
    if (f != frame_read) frame_read = f, fxaa = cfg_bool("TOTK_FXAA");
    if (!fs) return 0;
    if (fxaa && !D.done && !D.up) return 0;

    uint64_t orig = gfx_shader_origin(fs);
    int known = 0, uses_fetch = 0;
    if (orig)
        for (size_t i = 0; i < sizeof FXAA_ORIGIN / sizeof FXAA_ORIGIN[0]; i++) known |= orig == FXAA_ORIGIN[i];
    uint64_t h = spirv_info(fs, &uses_fetch);
    if (!known)
        for (size_t i = 0; i < sizeof FXAA_FS / sizeof FXAA_FS[0]; i++) known |= h == FXAA_FS[i];

    // Switch 2 TotK v1.4.3's 3D->output scaling pass (nvn2 79e4d8a882ad93b3 / fs 3aac20cb0815a74a) uses 12
    // OpImageFetch (texelFetch) taps addressed in scene pixel coordinates. When DLSS Super Resolution (D.up) has
    // already blitted the full upscaled picture into the output target, skip any known FXAA/EASU scaling draw OR any
    // OpImageFetch draw sampling the scene light target at output width. Normalized-UV tonemap draws (OpImageSample*)
    // are NOT skipped — they sample vk_dlaa_swap_view at full [0..1] UV and tonemap DLSS's picture cleanly.
    if (!ex->depth.image) {
        if (!D.up) return 0;
        if (known || (uses_fetch && vk_dlaa_swap_img && ex->pass_w > vk_dlaa_swap_img->width + 1 &&
                      vk_exec_draw_samples(ex, fs, vk_dlaa_swap_img))) {
            if (!up_logged) {
                up_logged = 1;
                rt_log("dlaa: DLSS replaces the game's %s scaling draw (nvn2 %016llx, fs %016llx)",
                       uses_fetch ? "texelFetch EASU" : "FXAA", (unsigned long long)orig, (unsigned long long)h);
            }
            return 1;
        }
        return 0;
    }

    if (!known) return 0;
    if (!fx_logged) {
        fx_logged = 1;
        rt_log("dlaa: skipping game FXAA draw (nvn2 %016llx, reason: %s)", (unsigned long long)orig,
               D.done ? "DLAA active" : "TOTK_FXAA=0");
    }
    return 1;
}

uint64_t vk_dlaa_eval_count(void) { return D.evals; }
uint64_t vk_dlss_nr_dispatches(void) { return D.nr_evals; }
int vk_dlaa_active(void) { return dl_active(); }
void vk_dlaa_scene_size(uint32_t *w, uint32_t *h) {
    uint32_t sw = D.last ? D.last->w : 0, sh = D.last ? D.last->h : 0;
    if (w) *w = sw;
    if (h) *h = sh;
}
void vk_dlaa_output_size(uint32_t *ow, uint32_t *oh) {
    uint32_t w = D.last ? D.last->ow : 0, h = D.last ? D.last->oh : 0;
    if (ow) *ow = w;
    if (oh) *oh = h;
}

void vk_dlaa_release(void) {
    const VkCtx *c = vk_ctx();
    if (!c || !c->device) return;
    for (size_t i = 0; i < DLSS_SIZES; i++)
        if (D.sizes[i].out || D.sizes[i].feat || D.sizes[i].nr_feat) free_size(&D.sizes[i]);
    for (int i = 0; i < SNAPS; i++)
        if (R.s[i].before || R.s[i].mask) free_snap(&R.s[i]);
    if (D.params && N.destroy_params) N.destroy_params(D.params), D.params = NULL;
    if (D.mv_pipe) vkDestroyPipeline(c->device, D.mv_pipe, NULL), D.mv_pipe = VK_NULL_HANDLE;
    if (D.mv_samp) vkDestroySampler(c->device, D.mv_samp, NULL), D.mv_samp = VK_NULL_HANDLE;
    if (D.mv_layout) vkDestroyPipelineLayout(c->device, D.mv_layout, NULL), D.mv_layout = VK_NULL_HANDLE;
    if (D.mv_dsl) vkDestroyDescriptorSetLayout(c->device, D.mv_dsl, NULL), D.mv_dsl = VK_NULL_HANDLE;
    if (D.camb) vmaDestroyBuffer(c->vma, D.camb, D.camb_mem), D.camb = VK_NULL_HANDLE;
    if (D.mvm) vmaDestroyBuffer(c->vma, D.mvm, D.mvm_mem), D.mvm = VK_NULL_HANDLE;
    if (R.pipe) vkDestroyPipeline(c->device, R.pipe, NULL), R.pipe = VK_NULL_HANDLE;
    if (R.layout) vkDestroyPipelineLayout(c->device, R.layout, NULL), R.layout = VK_NULL_HANDLE;
    if (R.dsl) vkDestroyDescriptorSetLayout(c->device, R.dsl, NULL), R.dsl = VK_NULL_HANDLE;
    D.mv_ok = -1, R.ok = -1, D.last = NULL;
}
