// SteelTemple AMD Native Vulkan FSR Frame Generation (FidelityFX SDK 2.4.0: FSR 4.0.2 ML FG / FSR 3.1.x FG).
// Dynamically loads amd_fidelityfx_loader_vk.dll + amd_fidelityfx_framegeneration_vk.dll at runtime on Windows
// (zero link-time DLL dependencies; clean no-op stubs on non-Windows until AMD ships native Linux FG .so).
#pragma once
#include <stdint.h>
#include <vulkan/vulkan.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct VkCtx VkCtx;

// 1 when AMD FSR FG runtime DLLs are present and a compatible FG provider is available for the active Vulkan GPU.
int vk_fsr_fg_available(void);

// 1 when FG_MODE selects AMD native FSR Frame Generation ("fsr3_fg", "fsr4_fg", or "fsr_fg").
int vk_fsr_fg_wanted(void);

// 1 when the active swapchain is currently owned by AMD FidelityFX FrameInterpolationSwapChainVK.
int vk_fsr_fg_active(void);

// Active AMD FSR FG provider version string (e.g. "3.1.7", "4.0.2"), or "" when inactive.
const char *vk_fsr_fg_version_str(void);

// Total interpolated frames generated/presented by AMD FSR FG on the current swapchain (for F1 menu & perf overlay).
uint64_t vk_fsr_fg_generated_frames(void);

// Device-init hook (does not load DLLs unless vk_fsr_fg_wanted() is true; live toggles load lazily on demand).
void vk_fsr_fg_post_device(VkPhysicalDevice phys, VkDevice dev);

// Creates an AMD FidelityFX Frame Generation swapchain + FG context and populates out_imgs / out_img_count.
// Caller must destroy any previous non-FFX swapchain first so *io_sc is VK_NULL_HANDLE on entry.
// Returns 1 on success (leaving *io_sc set to the FFX swapchain handle), 0 on failure (caller falls back to normal swapchain).
int vk_fsr_fg_create_swapchain(const VkCtx *c, const VkSwapchainCreateInfoKHR *ci, VkSwapchainKHR *io_sc,
                               uint32_t *out_img_count, VkImage *out_imgs, uint32_t max_imgs);

// Waits for pending presents, disables FG, destroys FG + swapchain contexts, and destroys the FFX swapchain handle.
void vk_fsr_fg_destroy_swapchain(const VkCtx *c, VkSwapchainKHR sc);

// Replacement for vkAcquireNextImageKHR on an active FFX swapchain.
VkResult vk_fsr_fg_acquire_next_image(VkDevice dev, VkSwapchainKHR sc, uint64_t timeout, VkSemaphore sem,
                                      VkFence fence, uint32_t *idx);

// Records present-stage optical-flow RG16F motion vectors + D32F depth proxy, configures FG for frameID, and dispatches
// ffxDispatchDescFrameGenerationPrepareV2 into cb BEFORE vkQueueSubmit2.
// present_color enters and leaves in color_layout. Returns 1 on success, 0 on failure.
int vk_fsr_fg_record_prepare(const VkCtx *c, VkCommandBuffer cb, VkImage present_color, VkImageLayout color_layout,
                             VkFormat present_fmt, uint32_t w, uint32_t h, float dt_ms, int reset);

// Replacement for vkQueuePresentKHR on an active FFX swapchain (must be called WITHOUT holding vk_queue_lock).
VkResult vk_fsr_fg_queue_present(VkQueue queue, const VkPresentInfoKHR *pi);

// Releases all internal GPU pipelines/images and tears down any remaining active swapchain before device destruction.
void vk_fsr_fg_release(void);

#ifdef __cplusplus
}
#endif
