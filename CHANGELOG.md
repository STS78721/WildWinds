# Changelog

## SteelTemple WildWinds 0.1.3 — Discrete GPU Performance Hotfix

Quick hotfix for the Vulkan 1.4 fast path introduced in `0.1.2`.

### Fixes

- **Fixed possible frame-rate drops on discrete graphics cards:** The direct VRAM-to-CPU texture readback path (`vkCopyImageToMemory`) reads video memory over PCIe at uncached speed. On desktop NVIDIA, AMD and Intel Arc cards this could stall rendering when the game reads larger textures back. On discrete GPUs these readbacks now go through the GPU's copy engine again; integrated GPUs keep the direct path.
- **All other Vulkan 1.4 gains stay active:** direct CPU-to-VRAM texture uploads (`hostImageCopy`, including the ~51% smaller world-load upload spikes), inline shader modules (`maintenance5`), `maintenance6` and zero-copy byte index buffers (`indexTypeUint8`).
- Override for testing: `TOTK_VK14_HOST_READBACK=1` (force on) or `=0` (force off).

### Install & Update

- **In-place update (recommended):** Use **WildWindsLauncher**'s built-in updater (or extract `SteelTemple-WildWinds-0.1.3-Update.zip` over your install), then **Update & Relink v0.1.3**. Saves, `botw.ini`, DLC packs and mods are kept.
- **New install:** Run `SteelTemple-WildWinds-0.1.3-Full-Setup-Wizard.exe` or extract `SteelTemple-WildWinds-0.1.3-Portable-StandAlone.zip`.

---

## SteelTemple WildWinds 0.1.2 — Automatic Vulkan 1.4 Fast-Path & Universal SSE4.2 CPU Support

Performance and hardware-reach release for **SteelTemple WildWinds** (`v1.9.0`, Title ID `04007EF00011E001`) adding an automatic **Vulkan 1.4 fast-path** that cuts heavy Hyrule streaming upload spikes in half, alongside **universal SSE4.2 (`x86-64-v2`) & auto-AVX2 (`x86-64-v3`) CPU compatibility**.

### Highlights

- **Automatic Vulkan 1.4 Fast-Path (Auto-Fallback to Vulkan 1.3):**
  - Automatically negotiates `VK_API_VERSION_1_4` when supported by your loader and GPU driver, falling back cleanly to Vulkan 1.3 on older drivers (disable anytime via `TOTK_VK14=0`).
  - **`hostImageCopy` Direct CPU-to-VRAM Texture Uploads:** Writes textures directly from host memory into GPU-tiled VRAM (`vkCopyMemoryToImage`) with zero-submit host layout transitions (`vkTransitionImageLayout`), cutting heavy Hyrule world-load upload spikes by **51%** (`121.2 ms -> 59.3 ms`), lifting Hateno Village `1% low` FPS by **+11.1%** (`22.5 -> 25.0 fps`), reducing `>50 ms` frame spikes by **31%**, and trimming VRAM usage by ~63 MiB.
  - **`hostImageCopy` Zero-Submit VRAM-to-CPU Readbacks:** Reads back fence-completed GPU textures directly (`vkCopyImageToMemory`) without staging buffers or extra queue submits.
  - **`maintenance5` Inline Shader Modules & `maintenance6`:** Eliminates `VkShaderModule` allocation/destruction churn across graphics, Graphics Pipeline Library, and compute pipeline creation.
  - **Zero-Copy `indexTypeUint8` Byte Index Buffers:** Feeds 8-bit guest index buffers natively to Vulkan via `VK_INDEX_TYPE_UINT8`, skipping CPU widening copies.
  - Verified with **0 Vulkan validation errors** under `TOTK_VK_VALIDATION=1` (`818` frames, `0` skipped draws).
- **Universal SSE4.2 (`x86-64-v2`) & Auto-AVX2 (`x86-64-v3`) CPU Support:**
  - Shipped prebuilt runtime library (`libbotwrt.a`) now targets **`x86-64-v2` (SSE4.2)** (`0` AVX2/FMA/BMI2 instructions) so older non-AVX2 processors run without `STATUS_ILLEGAL_INSTRUCTION` crashes.
  - `st-recomp.exe` automatically detects AVX2+FMA+BMI2+F16C at build time, compiling lifted game code at full `x86-64-v3` on modern CPUs and `x86-64-v2` on older CPUs (`ST_CPU_ARCH=v2|v3` overrideable).
- **Clean Zero-Config Defaults:** No personal `.ini` settings, saves, shader caches, or game files are bundled.

### Install & Update

- **In-Place Update (Recommended):** Open **WildWindsLauncher** and use the built-in GitHub updater (or extract `SteelTemple-WildWinds-0.1.2-Update.zip` over your install folder), then click **Update & Relink v0.1.2** to link the updated Vulkan 1.4 & SSE4.2 runtime (saves, `botw.ini`, DLC packs, and mods are preserved).
- **New Install:** Run `SteelTemple-WildWinds-0.1.2-Full-Setup-Wizard.exe` (no admin required) or extract `SteelTemple-WildWinds-0.1.2-Portable-StandAlone.zip`.

---

## SteelTemple WildWinds 0.1.1 — Decoupled Frame Pacing, 2x–6x FG & Zero-Flicker Transitions

Focused stability and frame-pacing release for **SteelTemple WildWinds** (`v1.9.0`, Title ID `04007EF00011E001`) eliminating gameplay micro-stutter, Frame Generation cadence drift, and cold-cache menu/window transition flickers.

### Frame Pacing & Frame Generation

- **Decoupled 2-Stage Blit & Display Flip Pacer:** Split Vulkan swapchain presentation into an immediate blit worker (`present_main`) and a dedicated display pacer/flip thread (`flip_main`) backed by a 4-slot optical-flow history ring (`FG.hist[4]`). Holding presents to the exact `16.667 ms` vblank grid no longer blocks `vk_present_drain()`, works cleanly alongside NVIDIA Reflex Boost + Mailbox, and drops steady 4K Hateno Village frame-to-frame jitter from `3.430 ms` to `0.000 ms` (raising steady `1% low` from `18.5 fps` to `59.98 fps`).
- **Vsync-Locked NVN Acquire Pacing:** Phase-locked `o->pace` to `gfx_vsync_time_ns()` and released `o->avail` 1.0 ms ahead of vblank to eliminate 33–37 ms double-sleep stutter beats.
- **Evenly-Paced 2x–6x Optical-Flow Frame Generation:** Interleaved `2x`–`6x` interpolated frames cleanly across the full frame interval with `0.108 ms` steady jitter at 4K (`3x` = 180 FPS output) and `0` Vulkan validation errors.

### Visual Stability & Transitions

- **Eliminated Cold-Cache Menu & Window Transition Flickers:** Updated default async pipeline compile policy to `pipe_skip = any` (50 ms frame budget for full-screen lighting/UI quads and first-frame depth-only shadow passes after a menu gap) and enforced unconditional color-vs-depth aspect checks in `vk_texture.c` `slot_resolve()`. Eliminated bright-red vertical flash frames and 1-frame shadow flickers when opening/closing Inventory (`+`) and Sheikah Slate Map (`-`) even on a cold pipeline cache (`0` skipped draws).

### Install & Update

- **In-place Update (Recommended):** Open **WildWindsLauncher** and use the built-in GitHub updater (or extract `SteelTemple-WildWinds-0.1.1-Update.zip` over your install folder) — your `botw.exe`, saves, `botw.ini`, DLC packs, and mods are preserved, and `WildWindsLauncher` automatically relinks `botw.exe` against the updated `0.1.1` runtime library.
- **New Install:** Run `SteelTemple-WildWinds-0.1.1-Full-Setup-Wizard.exe` (no admin required) or extract `SteelTemple-WildWinds-0.1.1-Portable-StandAlone.zip`.

---

## SteelTemple WildWinds 0.1.0 — Initial Pure-Rust Release

First public release of **SteelTemple WildWinds**, bringing *The Legend of Zelda: Breath of the Wild — Nintendo Switch 2 Edition* (`v1.9.0`, Title ID `04007EF00011E001`) natively to Windows PC on the **100% Pure-Rust** toolchain — zero Python runtime, zero `.py` scripts, and zero `.NET` dependencies.

■ Pure-Rust Toolchain, NUP + DLC Unpacker & Launcher

- **100% Native Rust Build & Setup Pipeline (`st-recomp.exe`):** Handles `.nup` extraction (automatically overlaying Switch 1 base RomFS with Switch 2 Edition `v1.9.0` ExeFS + `.nrr`/`RegionLangMask`), direct streaming of Switch 2 Upgrade Pack & Expansion Pass DLC into `aoc-1..3/`, ExeFS SHA-256 verification, RomFS packing, ARM64-to-C static lifting of all **174,354** functions across `main`, `subsdk0`, and `sdk` in **~2 seconds**, and Ninja/LLVM build orchestration.
- **Pure-Rust Ampere SM86 Shader Compiler (`ns2_xlate.exe`):** Translates Switch 2 Ampere shaders directly to Vulkan 1.3 SPIR-V, including BotW dynamic `CSMTEST` clip-state handling and `TLD4` 2D/Cube/Array texture gathers.
- **Native Rust `egui` Launcher (`WildWindsLauncher.exe`):** Instant-boot launcher featuring a bespoke animated Sheikah Slate & Hyrule Wilds banner, full graphics/upscaling/Frame Generation/Reflex/Shadow/stick-sensitivity settings, built-in GitHub updater, mod & save management, and automatic shader cache synchronization.
- **Hardened Single-EXE Setup Wizard (`SteelTemple-WildWinds-0.1.0-Full-Setup-Wizard.exe`):** Native MSVC animated Sheikah Slate installer (no admin required) with clean in-place upgrades preserving `botw.exe`, saves, `botw.ini`, DLC packs, and mods.

■ Frame Pacing, Camera-Motion DLSS 4 / 4.5 & 2x–6x Frame Generation

- **Locked 60 FPS Frame Pacing:** Eliminated present-drain stalls and added precision `wait_until_or_pending` frame pacing (`16.667 ms`, `0.000 ms` past target) plus short `kspin_us = 20` kernel wait spins (auto-disabled below 6 logical CPUs).
- **Live Camera Motion Vectors & Working 2x–6x Frame Generation:** Wired BotW's `c3` (`0x920`) camera UBO and character bias mask into DLSS/DLAA motion vectors and evenly paced Frame Generation sub-frames across the full frame period (`60 -> 120 / 180 / 240 / 360 FPS`) with scene-cut black-flicker protection and synchronized history resets.
- **Eliminated Transient Render-Target Light Flickering:** Added monotonic GPU write-sequence tracking (`wr_seq`) and color/depth aspect guards in `vk_texture.c` so finalized transient render targets are never substituted with mismatched depth/color buffers mid-frame.
- **Stutter-Free Async Pipelines & 64 MiB VMA Pools:** Enabled non-blocking Graphics Pipeline Libraries (`pipe_skip = fullscreen`), dedicated 64 MiB VMA texture/buffer blocks, a 256 MiB released-texture VRAM cap, leaner lifted FP fast paths, and multi-vendor background Vulkan command recording (`vk_recorder = 1`).

■ Bespoke WildWinds (Sheikah Slate) Visual Identity & All 15 Languages

- **Custom Icon, Emblem & In-Game `F1` Menu:** Carved Sheikah Slate tile icon with glowing Sheikah Eye, Master Sword & Silent Princess flower; bespoke **WildWinds (Sheikah Slate)** `F1` menu theme (glowing Sheikah Eye header crest, shrine circuit constellation frieze, double-stepped cyan/amber corner brackets) alongside **Light** and **Dark** themes.
- **All 15 Languages & Clean Zero-Config Defaults:** Fresh installs start safely at `1920x1080` Windowed, `Original (1440p)` canvas, FSR Quality, `DLSS AI Model = auto`, Stock Shadows (`1x`), Frame Generation Off, `60 FPS`, and automatic Windows locale detection across all 15 Switch 2 BotW languages (`en-US`, `en-GB`, `ja`, `fr`, `fr-CA`, `de`, `it`, `es`, `es-419`, `nl`, `pt-BR`, `ru`, `ko`, `zh-Hans`, `zh-Hant`) with zero personal `.ini` settings bundled.

■ Install & Update

- **New install:** Run `SteelTemple-WildWinds-0.1.0-Full-Setup-Wizard.exe`, open **WildWindsLauncher** → **SETUP FROM DUMP**, select your Switch 2 Edition `v1.9.0` `.nup` container or `ExeFS`/`RomFS` folders, click **VERIFY & BUILD BOTW.EXE**, and press **PLAY WILDWINDS**.
- **Portable:** Extract `SteelTemple-WildWinds-0.1.0-Portable-StandAlone.zip` anywhere and run `WildWindsLauncher.exe`.
- **Update:** Future updates apply cleanly through **WildWindsLauncher**'s built-in updater or `Update.zip` while preserving your dump, DLC packs, saves, mods, and `botw.ini`.
