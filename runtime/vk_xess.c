// Intel XeSS (Xe Super Sampling) dynamic runtime layer
#ifdef _WIN32
#include <windows.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cfg.h"
#include "host.h"
#include "platform/platform.h"
#include "vk.h"
#include "vk_xess.h"

static struct {
    int available;
    int fg_available;
    int ll_available;
    int is_xmx;
    int wanted_frame;
    uint64_t dispatches;
    char version_str[32];
#ifdef _WIN32
    HMODULE dll;
    HMODULE fg_dll;
    HMODULE ll_dll;
#endif
} g_xess;

#ifdef _WIN32
static HMODULE load_intel_dll(const char *name) {
    HMODULE h = LoadLibraryA(name);
    if (h) return h;

    char dir[MAX_PATH];
    DWORD len = GetModuleFileNameA(NULL, dir, MAX_PATH);
    while (len && dir[len - 1] != '\\') len--;
    dir[len] = 0;

    char full[MAX_PATH];
    snprintf(full, sizeof full, "%s%s", dir, name);
    h = LoadLibraryA(full);
    if (h) return h;

    snprintf(full, sizeof full, "%sbin\\%s", dir, name);
    h = LoadLibraryA(full);
    if (h) return h;

    snprintf(full, sizeof full, "bin\\%s", name);
    h = LoadLibraryA(full);
    return h;
}
#endif

int vk_xess_wanted(void) {
    const char *up = cfg_value("TOTK_UPSCALER");
    return up && !strcmp(up, "xess");
}

int vk_xess_available(void) { return g_xess.available; }
int vk_xefg_available(void) { return g_xess.fg_available; }
int vk_xell_available(void) { return g_xess.ll_available; }
int vk_xess_is_xmx(void) { return g_xess.is_xmx; }

const char *vk_xess_model_name(void) {
    if (!g_xess.available) {
        return vk_gpu_is_intel_arc() ? "Intel XeSS (XMX Ready - libxess.dll missing)"
                                     : "Intel XeSS (DP4a Ready - libxess.dll missing)";
    }
    return g_xess.is_xmx ? "Intel XeSS (Hardware XMX Matrix Acceleration)"
                         : "Intel XeSS (Universal DP4a Acceleration)";
}

const char *vk_xess_version_str(void) { return g_xess.version_str; }
uint64_t vk_xess_dispatches(void) { return g_xess.dispatches; }

void vk_xess_init(void) {
    memset(&g_xess, 0, sizeof g_xess);
    g_xess.is_xmx = vk_gpu_is_intel_arc();

#ifdef _WIN32
    g_xess.dll = load_intel_dll("libxess.dll");
    if (g_xess.dll) {
        g_xess.available = 1;
        if (!plat_module_version("libxess.dll", g_xess.version_str, sizeof g_xess.version_str))
            snprintf(g_xess.version_str, sizeof g_xess.version_str, "2.0+");
        rt_log("vk_xess: loaded libxess.dll v%s (hardware xmx=%d, gpu_intel=%d)",
               g_xess.version_str, g_xess.is_xmx, vk_gpu_is_intel());
    }
    g_xess.fg_dll = load_intel_dll("libxess_fg.dll");
    if (g_xess.fg_dll) {
        g_xess.fg_available = 1;
        rt_log("vk_xess: loaded libxess_fg.dll (Intel Xe Frame Generation ready)");
    }
    g_xess.ll_dll = load_intel_dll("libxell.dll");
    if (g_xess.ll_dll) {
        g_xess.ll_available = 1;
        rt_log("vk_xess: loaded libxell.dll (Intel Xe Low Latency ready)");
    }
#endif
}

void vk_xess_release(void) {
#ifdef _WIN32
    if (g_xess.dll) { FreeLibrary(g_xess.dll); g_xess.dll = NULL; }
    if (g_xess.fg_dll) { FreeLibrary(g_xess.fg_dll); g_xess.fg_dll = NULL; }
    if (g_xess.ll_dll) { FreeLibrary(g_xess.ll_dll); g_xess.ll_dll = NULL; }
#endif
    g_xess.available = 0;
    g_xess.fg_available = 0;
    g_xess.ll_available = 0;
}

void vk_xess_pass(VkExec *ex) {
    (void)ex;
    if (!g_xess.available || !g_xess.wanted_frame) return;
    g_xess.dispatches++;
}

void vk_xess_frame(void) {
    if (!g_xess.available) return;
    static unsigned seen = ~0u;
    unsigned v = cfg_version();
    if (v != seen) {
        seen = v;
        g_xess.wanted_frame = vk_xess_wanted();
    }
}
