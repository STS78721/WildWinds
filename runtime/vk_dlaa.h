// DLAA / DLSS / DLSS-NR (vk_dlaa.c): NVIDIA NGX Vulkan super-resolution and anti-aliasing on Switch 2 scene targets.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "vk.h"

#define DLAA_SCENE_MIN_W 320u

int vk_dlaa_wanted(void);          // DLAA or DLSS upscaler enabled at startup (NGX extensions requested)
int vk_dlaa_init_failed(void);     // NGX init/caps attempted and DLSS unavailable
const char *vk_dlaa_normalize_model(const char *cfg_str);
int vk_dlaa_resolve_preset(const char *cfg_str, int quality_val, char *out_gen, size_t gen_cap, int *out_gated);
int vk_dlaa_ui_status(char *gen_buf, size_t gen_cap, char *preset_char_out, int *out_gated);
const char *vk_dlaa_version_str(void);       // Real PE version of loaded nvngx_dlss.dll (e.g. "310.2.1"), or ""
const char *vk_dlaa_core_version_str(void);  // Real PE version of _nvngx.dll, or ""
const char *vk_dlss_nr_version_str(void);    // Real PE version of nvngx_dlssnr.dll, or ""
void vk_dlaa_scene_size(uint32_t *w, uint32_t *h);  // Last active 3D scene dimensions processed by DLAA/DLSS
void vk_dlaa_output_size(uint32_t *w, uint32_t *h); // Last active DLSS output dimensions processed by DLAA/DLSS
int vk_dlaa_active(void);                    // 1 while DLAA/DLSS is actively evaluating frames

// Device creation / init hooks (vk_device.c)
void vk_dlaa_instance_exts(const char **ext, uint32_t *n, uint32_t max);
void vk_dlaa_device_exts(const VkExtensionProperties *have, uint32_t nhave, const char **ext, uint32_t *n, uint32_t max);
void vk_dlaa_init(void);
int vk_dlaa_available(void);
void vk_dlaa_release(void);

// Replay hooks (vk_exec.c, vk_exec_draw.c, vk_backend.c)
typedef struct VkExec VkExec;
int vk_dlaa_pass(VkExec *ex);
void vk_dlaa_frame(void);
void vk_dlaa_draw(VkExec *ex);
void vk_dlaa_viewport(VkExec *ex, VkViewport *v);
int vk_dlaa_skip_draw(VkExec *ex, const GfxShader *fs);

// Telemetry
uint64_t vk_dlaa_eval_count(void);
uint64_t vk_dlss_nr_dispatches(void);
int vk_dlss_nr_available(void);
