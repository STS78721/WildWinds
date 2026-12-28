# Changelog

## SteelTemple WildWinds 0.2.2 — Audio Crackle & Tower Cutscene Fix, `.nup` & Loose-Folder RomFS Fix, Instant Relink & RecompLauncher Support

Stability, audio, setup-compatibility, and launcher quality-of-life release for **SteelTemple WildWinds** (`v1.9.0`, Title ID `04007EF00011E001`), fixing periodic ADPCM music crackles and tower-rising cutscene audio/shaders (`#1`), trailing-TOC Switch 2 `.nup` dumps and direct loose-folder `TOTKRFS3` RomFS loading (`#3`), RecompLauncher integration (`#2`), non-ReBAR PCIe BAR saturation, and fast runtime relinking.

### Highlights

- **Fixed Periodic Music Crackle & Cutscene Audio Pulsing (`runtime/audio_mixer.c`, `runtime/audren.c`, `#1`):**
  - Streamed 48 kHz ADPCM music wave buffers with `end_of_stream = 1` and a queued next buffer now continue seamlessly within the same 240-sample render block instead of inserting a 64-frame (`1.33 ms`) silence gap every `0.3 s`.
  - Resets `played_samples` cleanly at the `end_of_stream` boundary while continuing into the next valid buffer, eliminating `0.3 s` on/off music pulsing and desync during cutscenes.
- **Fixed Tower-Rising Cutscene Shaders & Stalls (`lower_to_maxwell.h` & `st-sm86`, `#1`):**
  - Added Ampere lowering support for `0x8a5` (`UIMAD.WIDE.U32` immediate), `0x4a4` (uniform immediate `IMAD`), and predicated-`EXIT` programs ending with an unconditional self-`BRA` followed by `NOP` padding — resolving the garbled tower-rising cutscene and ~14 s shader stall.
- **Fixed Trailing-TOC `.nup` Containers & Direct Loose-Folder `TOTKRFS3` RomFS (`st-romfs`, `runtime/romfs.c`, `#3`):**
  - `st-recomp.exe` (`Nup::open` / `parse_toc`) now accepts valid Switch 2 `.nup` containers that store blobs ahead of a trailing hash-covered TOC (`blob_offset < toc_end`) as well as non-16-byte-aligned extents (e.g. 4-byte-aligned zstd extents), while preserving full TOC + per-file SHA-256 and non-overlap bounds verification.
  - Added the `TOTKRFS3` direct in-place loose-folder RomFS reader to `runtime/romfs.c`, so loose `exefs/` + `romfs/` setups launch directly with zero disk duplication alongside `TOTKRFS2` (`.nup`) and `TOTKRFS1` (`romfs_packed/`).
- **RecompLauncher Support (`recomplauncher.json` + headless `--prepare`, `#2`):**
  - Ships `recomplauncher.json` in both the repository and packaged releases (Windows & Linux), launching `botw.exe` directly, exposing `botw.ini` settings using native `Section/Key` paths, and wiring headless `WildWindsLauncher --prepare --game {input:game}` setup & relinking.
- **Fast ~2 s `Update & Relink` & Launcher UX Upgrades (`st-launcher`, `st-cli`):**
  - Preserves header/file timestamps on unchanged files during in-place updates, syncs lifted-code headers (`cpu.h`/`simd.h`/`simd_fp.h`) with write-if-changed + `-MMD` depfiles, and skips re-lifting unchanged modules via `.st-lift-stamp` so future runtime updates relink in seconds instead of recompiling all generated `.o` files.
  - Added non-blocking startup update checks, Wayland `app_id` / X11 `WM_CLASS` (`botwns2-launcher`) + Linux `.desktop` `StartupWMClass`, and 1-click **Backup Saves** / **Reset Save Profile** (with automatic backup first) in Diagnostics.
- **Vulkan Stability & Non-ReBAR GPU Protection (`vk_exec_draw.c`, `vk_usnap.c`, `vk_pipeline.c`):**
  - Added `VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT` checks and graceful `Z.img[di].sview` fallback in `storage_dummy()` to prevent rare mid-session stand-in view crashes.
  - Kept `vk_usnap` uniform snapshot arenas out of small 214–256 MiB non-ReBAR PCIe BAR heaps (`heap 2`), using host-visible memory unless full ReBAR (`>= 512 MiB`) or UMA is present.
  - Flushes `--prepare-shaders` progress every 50 variants so slower AMD/CPU shader warming never trips the launcher idle watchdog.

### Install & Update

- **In-Place Update (Recommended):** Open **WildWindsLauncher** → **Check Updates** → **Update & Relink v0.2.2** (or extract `SteelTemple-WildWinds-0.2.2-Update.zip` over your install folder). Saves, `botw.ini`, DLC packs (`aoc-1..3`), and mods are preserved.
- **New Install:** Run `SteelTemple-WildWinds-0.2.2-Full-Setup-Wizard.exe` (no admin required) or extract `SteelTemple-WildWinds-0.2.2-Portable-StandAlone.zip`.
- **Linux / Steam Deck:** Download `SteelTemple-WildWinds-0.2.2-x86_64.AppImage`.

---

## SteelTemple WildWinds 0.2.1 — Reversed BotW v1.9.0 Native Resolution & Live 3D Scene Hooks, 4K Pool Unlock & Unified Temporal Upscaling

Resolution architecture and upscaling clarity release for **SteelTemple WildWinds** (`v1.9.0`, Title ID `04007EF00011E001`), replacing fixed `2560x1440` docked output with **7 reversed Breath of the Wild Switch 2 v1.9.0 native resolution and live 3D scene-scale hooks**, unlocking true native **`4K (3840x2160)`** rendering with an automatic `DynamicTextureAllocator` pool expansion (`460 MiB → 716 MiB` above 1440p), and unifying all four temporal upscalers (**NVIDIA DLSS 4/4.5**, **AMD FSR 4.1.2 ML**, **AMD FSR 3.1.6**, and **Intel XeSS 2**) on a single automatic 6-preset `Quality preset` control.

### Highlights

- **Reversed BotW Switch 2 `v1.9.0` Native Resolution & Live 3D Scene-Scale Hooks (7 Linked Wraps):**
  - Replaced legacy swapchain crop bumps with 7 native engine hooks (`f_7000b4bd40`, `f_7000f390cc`, `f_7000b8f2bc`, `f_7000d2cdb4`, `f_7000b53c34`, `f_7000f3d9fc`, `f_7000f3e1b8`) driving output canvas, window crop, per-frame dynamic resolution, and 3D render-target allocation directly from `NS2_RESOLUTION` (`Original 1440p`, `720p`, `1080p`, `1440p`, `2160p / 4K`).
  - **4K `DynamicTextureAllocator` Pool Unlock (`f_7000b8f2bc`):** Automatically grows BotW's internal `pool0` (`460 MiB → 716 MiB` when output exceeds 1440p), enabling true native `3840x2160` 3D rendering in Hyrule with zero texture-allocator OOM crashes.
  - Skipped the Tears of the Kingdom `HeapDef` RomFS patch path on BotW profiles (`runtime/romfs.c`) for cleaner, faster startup.
- **Unified Automatic Temporal Upscaler Presets & 100% Native Spatial Rendering:**
  - **Spatial / Off Modes Render at True 100% Output Resolution:** Selecting `Off`, `Bilinear`, `AMD FSR 1.0`, `NVIDIA NIS`, or `MAKO` now renders the 3D world at 100% of your selected output resolution (for example `3840x2160` at `4K` and `2560x1440` at `1440p`) instead of downscaling internally.
  - **Unified 6-Preset Temporal Ratio Table (`NVIDIA DLSS 4/4.5`, `AMD FSR 4.1.2`, `AMD FSR 3.1.6`, `Intel XeSS 2`):** Every temporal upscaler now automatically drives BotW's live 3D scene resolution from the single **Quality preset** selector — **Native / DLAA (`100%`)**, **Ultra Quality (`77%`)**, **Quality (`67%`)**, **Balanced (`59%`)**, **Performance (`50%`)**, and **Ultra Performance (`33%`)** — and ignores any legacy `render_scale` entry left in older `botw.ini` files.
  - **Cleaner F1 Menu & Launcher Settings:** Removed the redundant `3D render scale` row from the in-game `F1` menu and `WildWindsLauncher` so `Quality preset` is the single clear control for temporal internal scaling, paired with live `Internal → Output` readouts.
- **Pure-Rust Zero-PowerShell Self-Updater:** `WildWindsLauncher` applies in-place updates directly in native Rust with automatic AV-lock retry and rollback (zero hidden PowerShell updater scripts).

### Install & Update

- **In-Place Update (Recommended):** Open **WildWindsLauncher** → **Check Updates** → **Update & Relink v0.2.1** (or extract `SteelTemple-WildWinds-0.2.1-Update.zip` over your install folder). Saves, `botw.ini`, DLC packs (`aoc-1..3`), and mods are preserved.
- **New Install:** Run `SteelTemple-WildWinds-0.2.1-Full-Setup-Wizard.exe` (no admin required) or extract `SteelTemple-WildWinds-0.2.1-Portable-StandAlone.zip`.
- **Linux / Steam Deck:** Download `SteelTemple-WildWinds-0.2.1-x86_64.AppImage`.

---

## SteelTemple WildWinds 0.2.0 — Direct `.nup` RomFS, Native Linux / Steam Deck AppImage, All-Vendor Graphics Stack, 100% Shader Prewarm `.pack` & OLED Flicker Fix

Major storage, cross-platform (**Windows 10/11 + Linux / Steam Deck `x86_64.AppImage`**), all-vendor graphics/frame-generation/low-latency parity, shader-pipeline, and smoothness release for **SteelTemple WildWinds** (`v1.9.0`, Title ID `04007EF00011E001`), adding **direct in-place `.nup` RomFS loading (`TOTKRFS2`)** (zero ~16 GB disk duplication), **native Linux / Steam Deck Pure-Rust AppImage support** (Steam Runtime 3 Sniper glibc 2.31, FFmpeg H.264 cutscenes, and bundled AMD FSR 4.1.2 / 3.1.6 bridge), the **complete all-vendor upscaling, frame-generation & low-latency stack** (**NVIDIA DLSS 4/4.5 + DLSS-G 2×–6× + Reflex**, **AMD FSR 4.1.2 ML & FSR 3.1.6 + AMD Native Vulkan FSR Frame Generation (4.0/3.1) + Anti-Lag 2**, **Intel XeSS 2 + Intel XeSS-FG (DX12 Interop) + Intel XeLL**, **Universal Compute Optical-Flow FG**, **AMD FSR 1.0**, **NVIDIA NIS**, **MAKO**, and **Experimental Pure-Vulkan Frame Warp** — off by default), **100.00% offline Switch 2 BotW shader prewarming** into a single **`shader-cache.pack` (`TKSPACK1`)** archive, long-session OOM render-target recovery, and permanent **OLED VRR brightness-flicker / DLSS 4.5 / red-inventory** fixes.

### Highlights

- **Native Linux & Steam Deck Pure-Rust AppImage (`SteelTemple-WildWinds-0.2.0-x86_64.AppImage`):**
  - Full 100% Pure-Rust Linux / Steam Deck AppImage (zero Python, zero `.NET`, built against Steam Runtime 3 Sniper glibc 2.31) bundling `WildWindsLauncher`, `st-recomp`, `ns2_xlate`, LLVM 23 + pruned Sniper sysroot, SDL3, LGPL FFmpeg 7.1 H.264 cutscene decoder (`dlopen`), and `bin/fsr4/libffx_vk_linux.so` + signed AMD FidelityFX SDK 2.4.0 DLLs for native AMD FSR 4.1.2 / 3.1.6 on Steam Deck & Linux.
- **Direct In-Place `.nup` RomFS Loading (`TOTKRFS2`):**
  - `runtime/romfs.c` now reads Switch 2 `.nup` packages directly in-place (including `CODEC_ZSTD` entries, overlay manifests, RESTBL, and HeapDef patches) with superblock + TOC SHA-256 verification and **zero ~16 GB RomFS duplication on disk**, while keeping 100% backward compatibility with existing `TOTKRFS1` `romfs_packed/` installations and `aoc-1..3` DLC/Upgrade packs.
- **Complete All-Vendor Upscaling, Frame Generation & Low-Latency Parity:**
  - **NVIDIA DLSS 4 / 4.5 + DLSS-G (`2×`–`6×`) + Reflex:** Super Resolution & DLAA (`Preset K / M / L / F`), Multi-Frame Generation, and `VK_NV_low_latency2` Reflex pacing.
  - **AMD FSR 4.1.2 ML & FSR 3.1.6 + AMD Native Vulkan FSR Frame Generation (4.0/3.1) + Anti-Lag 2:** Bundled AMD FidelityFX SDK 2.4.0 (`amd_fidelityfx_loader_vk.dll`, `amd_fidelityfx_upscaler_vk.dll`, `amd_fidelityfx_framegeneration_vk.dll`) wired into both the 3D scene upscaling pipeline (`vk_fsr4.cpp`) and a native Vulkan `FrameInterpolationSwapChainVK` (`vk_fsr_fg.cpp`) with dedicated Vulkan present/acquire/compute queues (`2.0×` live-verified with tear-free FIFO), alongside `VK_AMD_anti_lag`.
  - **Intel XeSS 2 + Intel XeSS-FG (DX12 Interop) + Intel XeLL:** Bundled Intel XeSS SDK 3.0.2 (`libxess.dll`, `libxess_fg.dll`, `libxell.dll`) delivering native Vulkan XeSS Super Resolution (`vk_xess.cpp`), Vulkan→DX12 interop Frame Generation (`vk_xefg.cpp`, `VK_KHR_external_memory_win32` / `VK_KHR_external_semaphore_win32`, live-switchable swapchain ownership), and Xe Low Latency pacing (`xell = off` default, auto-engaged with XeSS-FG or selectable standalone).
  - **Universal Compute Optical-Flow FG, AMD FSR 1.0, NVIDIA NIS & MAKO Spatial Scalers (`vk_fg.c`, `vk_upscale.c`):** Pure-Vulkan compute frame generation (`2×`–`4×`) and spatial scalers working on every Vulkan 1.3+ GPU with zero external DLLs (**AMD FSR 1.0** remains the clean fresh-install default).
  - **Experimental Pure-Vulkan Frame Warp (Reflex 2 — Off by default) (`vk_framewarp.c`):** Late camera reprojection (`~0.09 ms` at 4K) exposed strictly as an opt-in Experimental toggle (`framewarp = 0` default).
- **Long-Session Render Target View OOM Hardening:**
  - Restricted attachment views to strict attachment-only `VkImageViewUsageCreateInfo`, added automatic released-texture OOM eviction retry (`vk_texture_evict_oom_locked`) and `img->format` fallback, and replaced mid-gameplay `rt_fatal` aborts with graceful attachment skipping.
- **100.00% Pure-Rust Offline Shader Prewarm & Single-File `shader-cache.pack` (`TKSPACK1`):**
  - Added Pure-Rust `Yaz0` decompression, Switch 2 NVN2 (`0xC9`) `BAHS` (`.sharcb`) extraction, BotW `Pack/` (`Bootup_Graphics`, `TitleBG`, `Dungeon*`, `Remains*`) scanning, and `TOTKRFS1` (`aoc-index.bin` + `romfs.bin`) auto-discovery for `aoc-1..3` DLC & Switch 2 Upgrade Packs in `st-recomp.exe` — raising offline shader coverage from `1.72%` to **`100.00%`** (`13,286` unique programs scanned in `~1.2 s`, `1,339/1,339` match against live gameplay).
  - Automatically merges existing gameplay `shader-programs.bin` / `shader-answers.bin`, warms all `13,774` variants into the GPU driver GPL cache in `8,000`-shader batches (`0` failed in ~63 s), cleans temporary seed blobs, and folds all `54,608` loose files into a single `shader-cache/shader-cache.pack` (`17 ms` boot use-mask load).
  - `WildWindsLauncher.exe` now clears stale `shader-cache.pack` files automatically whenever `ns2_xlate.id` updates.
- **Pure-Rust Shader Compiler (`ns2_xlate.exe` / `st-sm86-spirv`) NVIDIA Stability Fixes:**
  - **Fixed NVIDIA `nvoglv64.dll` GPL Access Violation (`OpKill` Merge-Block Bug):** Added Pass 5 (`split_merge_block_kill`) in `opt.rs` so `OpKill` never terminates a structured merge block directly during GPL compilation.
  - **Fixed NVIDIA 610–621 `IABS` `VK_ERROR_DEVICE_LOST`:** Rewrites `SAbs(x)` / `SMax(x, -x)` to bit-exact sign-multiply `x * ((x >> 31) | 1)`.
- **DLSS 4.5 Transformer Gen 2, OLED VRR Brightness Flicker, Red Inventory & Aliased Texture Fixes:**
  - **Eliminated OLED VRR Movement Brightness Flicker (`vk_dlaa.c`, `vk_backend.c`, `gfx_present.c`):** Replaced the clip-space `|m[10] - 1.0| > 0.35` camera-cut check (which falsely fired on normal forward movement at BotW's `0.1 m` near plane — resetting DLSS Transformer Gen 2 history & exposure `46` times per `300` moving frames) with a near-plane-invariant world-space eye-teleport (`> 15 m`) + far-field view-direction detector (**`46 → 0` false camera resets**). Added `VkQueryPool` GPU-timestamp lead (`vk_present_fg_gpu_ns()`) and phase-locked `8.333 ms` grid pacing + zero-wait hitch recovery to Optical-Flow FG so 120 Hz WOLED VRR displays hold dead-even scanout (`8.28–8.35 ms`) without dipping into LFC on hitches (`35–42 ms → 19.2 ms`).
  - **Fixed `64×64` Black-Tile Jump Flashes (`vk_dlaa.c`):** Tightened `bloom_start()` to reject BotW's tiny mid-scene probes (`1×1` exposure, `12×1` sky LUT) and mip `level != 0` downsamples, locked `D.cam_addr` to the main G-buffer, and reset temporal history on abrupt projection jumps (`0` black-tile flashes across jumps on Preset K & Transformer Gen 2 Preset M; 100% lit scene anti-aliased on every frame).
  - **Fixed Red Inventory Flash Frames (`vk_texture.c` `slot_resolve()`):** Added format/size/aspect compatibility checks and preserved in-flight released render targets so transient targets never alias to single-channel `R8` buffers (`0` red flashes across 500+ frames, `0` Vulkan validation errors).
  - **Fixed Pool-Bound Aliased Texture `init_image()` Split Ordering (`vk_texture.c` `init_image_now()`):** Pool-bound aliased targets created mid-frame initialize inline at their exact replay point instead of ahead of earlier passes across command-buffer splits.
- **Frametime, Non-ReBAR Discrete GPU & Clean Defaults Polish:**
  - Added piggybacked zero-round-trip async small/pitch texture readbacks (`wb_at_fence`), fence-tracked `pool_fini`, coalesced async save commits, VRAM-aware ASTC BC1 auto-compression, 256 MiB reusable staging pool, strict `identicalMemoryTypeRequirements && rebar >= 512 MiB` guard on discrete-GPU `hostImageCopy`, and discrete-GPU `memory = import → auto` auto-repair + accurate F1 menu labels (`Import (iGPU / UMA)`).
  - Universal SSE4.2 (`x86-64-v2`) `libbotwrt.a` (`0` unguarded AVX/BMI instructions) and tear-free `vk_present = fifo` default on clean installs.

### Install & Update

- **In-Place Update (Recommended):** Open **WildWindsLauncher** → **Check Updates** → **Update & Relink v0.2.0** (or extract `SteelTemple-WildWinds-0.2.0-Update.zip` over your install folder). Saves, `botw.ini`, DLC packs (`aoc-1..3`), and mods are preserved.
- **New Install:** Run `SteelTemple-WildWinds-0.2.0-Full-Setup-Wizard.exe` (no admin required) or extract `SteelTemple-WildWinds-0.2.0-Portable-StandAlone.zip`.

---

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
