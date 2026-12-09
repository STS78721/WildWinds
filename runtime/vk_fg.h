// Real GPU Compute Optical-Flow Frame Generation (vk_fg.c, fg_interp_spv.h).
#pragma once
#include <stdint.h>
#include "vk.h"

// Called on the present path (gfx_present.c, g_pl held):
// Captures the rendered game picture (after blit/FSR/grade, before ImGui overlay) into the ping-pong FG history.
// Returns 1 when both prev and cur frames are valid so intermediate interpolated frames can be generated.
int vk_fg_capture_record(VkCommandBuffer cb, VkImage src_swap_img, VkImageLayout src_layout, uint32_t w, uint32_t h);

// Records an optical-flow interpolated frame at fractional time alpha in (0, 1) from prev -> cur into dst_swap_img
// (expected in TRANSFER_DST_OPTIMAL, left in TRANSFER_DST_OPTIMAL). Returns 1 on success.
int vk_fg_interp_record(VkCommandBuffer cb, float alpha, VkImage dst_swap_img, uint32_t w, uint32_t h);

// Non-black fallback: blits the latest captured real frame into dst_swap_img if available. Returns 1 on success.
int vk_fg_blit_cur_record(VkCommandBuffer cb, VkImage dst_swap_img, uint32_t w, uint32_t h);

// Returns 1 when FG has >=2 valid frames matching w x h (or any size when w == 0) ready for interpolation.
int vk_fg_can_interp(uint32_t w, uint32_t h);

// Resets history validity (e.g. on swapchain rebuild, teleport/scene cut, or mode toggle).
void vk_fg_reset_history(void);

// Releases all GPU resources (called in gfx_window_release_vk).
void vk_fg_release(void);

// Telemetry: total GPU-interpolated frames generated & presented this session.
uint64_t vk_fg_generated_frames(void);
void vk_fg_note_generated(void);
