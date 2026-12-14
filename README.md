<div align="center">

<img src="runtime/botw.png" width="128" alt="SteelTemple WildWinds icon">

# ✦ SteelTemple WildWinds

### The Legend of Zelda: Breath of the Wild — Switch 2 Edition, running natively on Windows PC, Linux & Steam Deck

*A native static recompilation of the Nintendo Switch 2 Edition (`v1.9.0`), powered by a **Pure-Rust** toolchain — not an emulator.*

[![Platform](https://img.shields.io/badge/platform-Windows%2010%2F11%20%7C%20Linux%20%7C%20Steam%20Deck-0078D6?style=for-the-badge&logo=linux&logoColor=white)](#-requirements)
[![Pure Rust](https://img.shields.io/badge/pipeline-Pure%20Rust%20%28Zero%20Python%20%C2%B7%20Zero%20.NET%29-DEA584?style=for-the-badge&logo=rust&logoColor=black)](#-pure-rust-pipeline)
[![Vulkan](https://img.shields.io/badge/Vulkan-1.3%20%2F%201.4%20Auto-AC162C?style=for-the-badge&logo=vulkan&logoColor=white)](#-pure-rust-pipeline)
[![Edition](https://img.shields.io/badge/Switch%202%20Edition-v1.9.0-2CE6FF?style=for-the-badge&labelColor=0B151B)](#-quick-start)
[![Release](https://img.shields.io/badge/release-0.2.0-F0B44C?style=for-the-badge&labelColor=0B151B)](https://github.com/STS78721/WildWinds/releases/tag/0.2.0)
[![License](https://img.shields.io/badge/license-GPL--3.0%2B-blue?style=for-the-badge)](#-credits--licence)

**[Quick start](#-quick-start)** · **[Pure-Rust Pipeline](#-pure-rust-pipeline)** · **[Highlights](#-highlights)** · **[Status](#-status-020)** · **[Changelog](CHANGELOG.md)** · **[Report an Issue](https://github.com/STS78721/WildWinds/issues)**

</div>

---

> [!IMPORTANT]
> **No game files are included.** You need your own legally dumped copy of **The Legend of Zelda: Breath of the Wild — Nintendo Switch 2 Edition (`v1.9.0`, Title ID `04007EF00011E001`)** as either a `.nup` container or extracted `ExeFS` and `RomFS` folders. This repository contains only the recompiler, native runtime, launcher, and setup wizard.

> [!NOTE]
> **What's New in `0.2.0`:** Major storage, **native Linux & Steam Deck `x86_64.AppImage`**, full all-vendor graphics/frame-generation/low-latency parity, shader-pipeline, and smoothness milestone! Adds **direct in-place `.nup` RomFS loading (`TOTKRFS2`)** (zero ~16 GB disk duplication when installing from a `.nup`), **native Linux / Steam Deck Pure-Rust AppImage support** (Steam Runtime 3 Sniper glibc 2.31, FFmpeg H.264 cutscenes, and AMD FSR 4.1.2 / 3.1.6 bridge), the complete **all-vendor upscaling, frame-generation & low-latency stack** (**NVIDIA DLSS 4/4.5 + DLSS-G 2×–6× + Reflex**, **AMD FSR 4.1.2 ML & FSR 3.1.6 + AMD Native Vulkan FSR Frame Generation (4.0/3.1) + Anti-Lag 2**, **Intel XeSS 2 + Intel XeSS-FG (DX12 Interop) + Intel XeLL**, **Universal Compute Optical-Flow FG**, **AMD FSR 1.0**, **NVIDIA NIS**, **MAKO**, and **Experimental Pure-Vulkan Frame Warp** — strictly off by default), **100.00% Pure-Rust offline Switch 2 BotW shader prewarming** (with native `Yaz0` decompression, NVN2 `.sharcb` `agl` extraction, and automatic `aoc-1..3` DLC & Switch 2 Upgrade Pack scanning — `1.72%` → **`100.00%`** across `13,286` programs in `1.2 s`) packed automatically into a **single `shader-cache/shader-cache.pack` (`TKSPACK1`)** file (`54,608` loose files → `1` file, `17 ms` boot load), long-session render-target OOM recovery, and permanent fixes for **OLED VRR movement brightness flicker** (eliminating false DLSS camera-cut resets + adding GPU-timestamp-paced `8.33 ms` Optical-Flow FG scanout), **DLSS 4.5 Transformer Gen 2 (`Preset M`) `64×64` black-tile jump flashes**, **red Inventory flash frames**, **pool-bound aliased texture glitches**, and **NVIDIA `nvoglv64` GPL `OpKill` & `IABS` driver crashes**. If you spot any issues, please **[open a GitHub Issue](https://github.com/STS78721/WildWinds/issues)** with your GPU model, driver version, settings, and `logs/botw.log`.

> [!TIP]
> **Clean Zero-Config Defaults:** SteelTemple WildWinds ships with zero developer `.ini` files or personal playtest settings. First launch starts safely at `1920x1080` Windowed, Switch 2 Original (`1440p`) output canvas, tear-free V-Sync (`vk_present = fifo`), AMD FSR 1.0 (`Quality`), `DLSS AI Model = auto`, Stock Shadows (`1x`), Frame Generation Off, Reflex / Anti-Lag 2 / XeLL Off, Frame Warp (Experimental) Off, `memory = auto` (`mirror` on discrete GPUs, `import` on iGPU/UMA), `60 FPS` pacing, flicker-free async GPL compilation (`pipe_skip = any`), and automatic Windows language detection across all 15 supported languages. Adjust resolution up to native `4K (2160p)`, NVIDIA DLSS 4 / 4.5 + DLSS-G, AMD FSR 4.1.2 ML / 3.1.6 + Native Vulkan FSR FG, Intel XeSS 2 + XeSS-FG + XeLL, NVIDIA NIS, MAKO, Compute Optical-Flow FG, shadows, and controls anytime inside **WildWindsLauncher** or the in-game `F1` menu.

## 🦀 Pure-Rust Pipeline

From day one (`0.1.0`), the entire setup, lifting, shader translation, build orchestration, and launcher stack runs on compiled native **Rust** binaries — **zero Python runtime, zero `.py` scripts, and zero `.NET` dependencies** ship to your PC.

```mermaid
flowchart LR
    A["Your Switch 2 v1.9.0 dump<br/>.nup or ExeFS + RomFS"] --> B["st-recomp.exe (Rust)<br/>NUP + DLC/Upgrade Pack unpack<br/>SHA-256 verify · ARM64 → C lifter"]
    B -->|"~2s for 174,354 funcs"| C["Generated C<br/>main · subsdk0 · sdk"]
    C --> D["Bundled LLVM Clang + Ninja<br/>Auto x86-64-v2 / v3 native build"]
    E["libbotwrt.a (C/C++)<br/>NVN 2 on Vulkan 1.4 / 1.3 Auto · GPL · TOTKRFS2<br/>DLSS 4/4.5 + DLSS-G · FSR 4/3.1 + FSR FG · XeSS + XeSS-FG + XeLL"] --> F["botw.exe ✦"]
    D --> F
    G["ns2_xlate.exe (Rust)<br/>Ampere SM86 → SPIR-V<br/>100% prewarm → shader-cache.pack"] --> F
    H["WildWindsLauncher.exe (Rust / egui)<br/>Sheikah Slate UI · Settings · Updater<br/>Mod & Save Manager"] --> B
    H --> F
```

| Pipeline Stage | Component | Language | What It Does |
|---|---|---|---|
| **Setup & Direct `.nup`** | `st-recomp.exe` | **Rust** | Indexes `.nup` containers directly in-place (`TOTKRFS2`, zero ~16 GB RomFS duplication, streaming `aoc-1..3` DLC / Switch 2 Upgrade Packs), verifies all 5 `v1.9.0` ExeFS SHA-256 hashes, and supports `TOTKRFS1` folder dumps |
| **Static ARM64 Lifter** | `st-recomp.exe` (`st-lifter`) | **Rust** | Statically lifts all **174,354** ARM64 functions across `main`, `subsdk0`, and `sdk` to C in **~2 seconds**, compiling automatically for your host CPU (`x86-64-v2` SSE4.2 or `x86-64-v3` AVX2+FMA) |
| **Shader Compiler & Pack** | `ns2_xlate.exe` + `st-recomp.exe` | **Rust** | Scans **100.00%** of BotW Switch 2 shaders (`13,286` programs across `Yaz0` packs, NVN2 `.sharcb`, and `aoc-1..3` Upgrade Pack/DLC), compiles SM86 → SPIR-V with NVIDIA `IABS` & `OpKill` safety passes, warms the GPU driver cache, and packs all loose files into a single `shader-cache.pack` (`TKSPACK1`) |
| **Desktop Launcher** | `WildWindsLauncher.exe` (`egui`) | **Rust** | Instant-boot native GPU-accelerated launcher with animated Sheikah Slate & Hyrule wild-winds banner, full graphics/input settings, built-in updater, and save backup vault |
| **Setup Wizard** | `Full-Setup-Wizard.exe` | **Native C++ (MSVC)** | Hardened single-EXE user-space installer (no admin required) with animated Sheikah Slate theme and clean in-place upgrades |
| **Compiled Game & Runtime** | `botw.exe` + `libbotwrt.a` | **Lifted C + C/C++** | Native Windows x86-64 executable with automatic **Vulkan 1.4** fast-path (`hostImageCopy` + `maintenance5/6` + `indexTypeUint8`) and universal SSE4.2 (`x86-64-v2`) runtime library (`0` interpreter, `0` JIT) |

## ✨ Highlights

<table>
<tr>
<td width="50%" valign="top">

### ⚡ 100% Shader Prewarm `.pack`, Vulkan 1.4 & Decoupled 60 FPS Pacing
- **100.00% Offline Shader Prewarm + Single-File `shader-cache.pack` (`TKSPACK1`):** Pure-Rust `st-recomp prewarm-shaders` natively decompresses `Yaz0` archives, extracts Switch 2 NVN2 `.sharcb` shaders, auto-discovers `aoc-1..3` DLC/Upgrade Packs (`TOTKRFS1`), merges existing gameplay answers, warms all `13,774` variants into the GPU driver GPL cache (`0` failures in ~63 s), and folds `54,608` loose files into `1` `shader-cache/shader-cache.pack` (`17 ms` boot load).
- **Vulkan 1.4 Fast-Path & Frametime Polish:** Automatic Vulkan 1.4 (`maintenance5/6`, `indexTypeUint8`, safe ReBAR/identical-memory guard on `hostImageCopy`, `TOTK_VK14=0` kill switch), piggybacked async `wb_at_fence` readbacks, fence-tracked `pool_fini`, coalesced async save commits, VRAM-aware ASTC BC1 auto-compression, and 2-stage decoupled `16.667 ms` frame pacing.
- **Universal SSE4.2 (`x86-64-v2`) & Auto-AVX2 (`x86-64-v3`) CPUs:** Shipped `libbotwrt.a` targets `x86-64-v2` (`0` unguarded AVX/BMI instructions) while `st-recomp.exe` auto-detects AVX2+FMA at build time (`ST_CPU_ARCH=v2|v3` overrideable).

### 🖼️ True 4K Canvas + Complete All-Vendor Upscaling
Choose **Original (`1440p`)**, **`1080p`**, **`1440p`**, or **native `4K (2160p)`** canvas and HUD, paired with live 3D internal resolution presets (**Native / DLAA 100%**, **Quality 67%**, **Balanced 58%**, **Performance 50%**, **Ultra Performance 33%**):
- **NVIDIA DLSS 4 (Preset K) & DLSS 4.5 Transformer Gen 2 (Preset M/L):** Fixed premature mid-scene `bloom_start()` triggers (`1×1` exposure & `12×1` sky LUT probes + `c->level == 0`) and camera-cut resets — eliminating `64×64` black-tile jump flashes while anti-aliasing 100% of the lit 3D world with live BotW `c3` camera motion vectors.
- **AMD FSR 4.1.2 ML & FSR 3.1.6 + Intel XeSS 2:** Full FidelityFX SDK 2.4.0 (`FSR 4.1.2 ML` / `3.1.6` temporal) and Intel XeSS (`libxess.dll`) super-resolution alongside **AMD FSR 1.0** (clean zero-config default), **NVIDIA NIS**, and **MAKO** spatial scalers.
- **Zero Inventory Red Flashes & Aliased Texture Safety:** Format/size-compatible `slot_resolve()` and inline pool-bound `init_image_now()` eliminate red Inventory flashes and mid-frame split corruption (`0` Vulkan validation errors).

</td>
<td width="50%" valign="top">

### 🎞️ All-Vendor Frame Generation, Low Latency & Full DLC
- **All-Vendor Frame Generation (Live-Switchable):** **NVIDIA DLSS-G (`2×`–`6×`)**, **AMD Native Vulkan FSR Frame Generation (`4.0/3.1` via FidelityFX SDK 2.4.0 proxy swapchain)**, **Intel XeSS-FG (`2×`–`4×` via Vulkan→DX12 interop swapchain)**, and **Universal Compute Optical-Flow FG (`2×`–`4×`)** — all evenly paced with static HUD protection and scene-cut guards.
- **All-Vendor Low Latency + Experimental Frame Warp:** **NVIDIA Reflex** (`VK_NV_low_latency2`), **AMD Anti-Lag 2** (`VK_AMD_anti_lag`), **Intel XeLL** (`libxell.dll`), and opt-in **Experimental Pure-Vulkan Frame Warp** (off by default), plus **Smart Shadow Scaling (`1x`–`4x`)**.
- **Automatic Expansion Pass & Switch 2 Upgrade Pack Support:** Multi-mount add-on content (`aoc:` Expansion Pass + `aocup:` Switch 2 Edition high-res Upgrade Pack) is unpacked and indexed automatically from your `.nup` dump.

### ✦ Bespoke Sheikah Slate Identity, Controls & All 15 Languages
- Press **F1** or **Esc** (or **Back + Y** on a controller) for the **WildWinds (Sheikah Slate)** overlay in carved obsidian-teal slate, luminous Shrine Cyan, and Ancient Amber (plus **Light** and **Dark** themes), live FPS/FG/frametime telemetry, stick sensitivity, cheats, Amiibo manager, and instant saving to `botw.ini`.
- Automatic Windows locale matching across all **15** Switch 2 Edition languages (`en-US`, `en-GB`, `ja`, `fr`, `fr-CA`, `de`, `it`, `es`, `es-419`, `nl`, `pt-BR`, `ru`, `ko`, `zh-Hans`, `zh-Hant`), with clean `en-US` fallback for unsupported system locales.
- Full support for Switch / Switch 2 Pro, DualSense, Xbox controllers (with selectable prompts), motion/gyro, keyboard & mouse, local mod loading, and timestamped save backups.

</td>
</tr>
</table>

## 📊 Status (`0.2.0`)

| Area | State |
|---|---|
| Pure-Rust toolchain (`st-recomp`, `ns2_xlate`, `WildWindsLauncher`, zero Python / `.NET`) | ✅ Shipped (`0.2.0`) |
| 100.00% offline BotW Switch 2 shader prewarm (`13,286` shaders, `Yaz0` + `aoc-1..3`) + `shader-cache.pack` (`TKSPACK1`) | ✅ Working (`0` failures) |
| Automatic Vulkan 1.4 fast-path (`maintenance5/6`, `indexTypeUint8`, safe `hostImageCopy` guard) | ✅ Working (`0` validation errors, auto-fallback to Vulkan 1.3) |
| Universal SSE4.2 (`x86-64-v2`) & Auto-AVX2 (`x86-64-v3`) CPU support | ✅ Working |
| Boot, menus, Great Plateau, Hateno Village & Hyrule 3D gameplay (decoupled locked 60 FPS) | ✅ Playable |
| Switch 2 Edition Upgrade Pack (`aocup:`) & Expansion Pass (`aoc:`) multi-mount DLC | ✅ Working |
| NVIDIA DLSS 4 (Preset K) & DLSS 4.5 Transformer Gen 2 (Preset M/L) + DLSS-G (`2x`–`6x`) + Reflex | ✅ Working (`0` black-tile jump flashes, `0` red Inventory flashes) |
| AMD FSR 4.1.2 ML / FSR 3.1.6 + AMD Native Vulkan FSR FG (4.0/3.1) + Anti-Lag 2 | ✅ Working (live-verified 2.00× Vulkan swapchain) |
| Intel XeSS 2 + Intel XeSS-FG (DX12 Interop) + Intel XeLL | ✅ Working (live-verified DX12 interop + XeLL pacing) |
| Universal Compute Optical-Flow FG, FSR 1.0, NIS, MAKO, Experimental Frame Warp & Smart Shadows (`1x`–`4x`) | ✅ Working |
| Audio, saves, Amiibo, mods & all 15 languages | ✅ Working |
| Online services | ❌ Not supported, by design |

## 🚀 Quick start

**1. Install or Update SteelTemple WildWinds (`0.2.0`)**

Download **`0.2.0`** from the **[Releases page](https://github.com/STS78721/WildWinds/releases/tag/0.2.0)**:
- **Windows Setup Wizard (Recommended):** Run **`SteelTemple-WildWinds-0.2.0-Full-Setup-Wizard.exe`** (no administrator rights required).
- **Windows Portable:** Extract **`SteelTemple-WildWinds-0.2.0-Portable-StandAlone.zip`** anywhere and launch `WildWindsLauncher.exe`.
- **Linux / Steam Deck:** Download **`SteelTemple-WildWinds-0.2.0-x86_64.AppImage`**, mark executable (`chmod +x SteelTemple-WildWinds-0.2.0-x86_64.AppImage`), and launch it directly in Desktop Mode or add it to Steam.
- **Update from `0.1.x`:** Open **WildWindsLauncher** → **Check Updates** → **Update & Relink v0.2.0** (or extract **`SteelTemple-WildWinds-0.2.0-Update.zip`** over your install folder) — saves, DLC packs (`aoc-1..3`), mods, and `botw.ini` stay untouched.

**2. Set up & Prewarm Shaders from your Switch 2 Edition `v1.9.0` dump**

Open **WildWindsLauncher** → **SETUP FROM DUMP**, select your `.nup` container (Base + Switch 2 `v1.9.0` + optional DLC / Switch 2 Upgrade Pack) or extracted `exefs/` + `romfs/` folder, and click **VERIFY & BUILD BOTW.EXE**. Then click **PREWARM SHADERS** to precompile all `13,286` Switch 2 shaders into a single `shader-cache/shader-cache.pack` archive (~63 seconds).

**3. Play:** click **PLAY WILDWINDS** (or launch `botw.exe` directly).

## 🖥️ Requirements

| | Minimum | Recommended |
|---|---|---|
| OS | Windows 10 64-bit / Linux x86-64 (glibc 2.31+ / SteamOS) | Windows 11 64-bit / Steam Deck / Linux x86-64 |
| CPU | x86-64 with SSE4.2 (`x86-64-v2`; older Core / Xeon / FX supported) | 8+ cores with AVX2 (`x86-64-v3`, auto-enabled) |
| GPU | Vulkan 1.3, 8 GB VRAM | Vulkan 1.4-capable NVIDIA RTX 30/40/50 or AMD RX 6000/7000/9000, 12+ GB VRAM |
| RAM | 16 GB | 32 GB |
| Disk | ~35–45 GB free during setup (with Upgrade Pack & DLC) | NVMe SSD |

## ⚙️ Settings

Press **F1** or **Esc** in-game, or configure before launch inside **WildWindsLauncher → GRAPHICS & INPUT**. Settings save cleanly to `botw.ini` next to `botw.exe` (see [`botw.ini.example`](botw.ini.example) for every option), and any setting can also be overridden with `NS2_` or `TOTK_` environment variables (for example `TOTK_VK14=0` to force Vulkan 1.3, or `ST_CPU_ARCH=v2` to force SSE4.2 codegen).

## 🙏 Credits & licence

Part of the SteelTemple recomp family alongside **[SkywardTears](https://github.com/STS78721/SkywardTears)**, **[MKW-THWOMP](https://github.com/STS78721/MKW-THWOMP)**, **[YATMB](https://github.com/STS78721/YATMB)**, **[MTF-ShadowRacket](https://github.com/STS78721/MTF-ShadowRacket)**, **[SlowSeparation](https://github.com/STS78721/SlowSeparation)**, **[OOT-MASTERSWORD](https://github.com/STS78721/OOT-MASTERSWORD)**, **[dkb-BANANAS](https://github.com/STS78721/dkb-BANANAS)**, **[ORBIT](https://github.com/STS78721/ORBIT)**, **[SUNHOUND](https://github.com/STS78721/SUNHOUND)**, **[SMBWONDERBLOOM](https://github.com/STS78721/SMBWONDERBLOOM)**, **[BYEGUIDE](https://github.com/STS78721/BYEGUIDE)**, **[SteelTempleSanctum](https://github.com/STS78721/SteelTempleSanctum)**, and **[totk-pc-recomp-SteelTempleBuild](https://github.com/STS78721/totk-pc-recomp-SteelTempleBuild)**. Built on **SteelTemple-RS** (`st-recomp`, `st-sm86-spirv`, `st-launcher`), **Universal NS2 to PC**, **Eglantine** (Ampere SM86 shader lowering), **Ryujinx**, **SDL3**, **Dear ImGui**, **Vulkan Memory Allocator (VMA)**, **NVIDIA Streamline SDK**, **AMD FidelityFX SDK 2.4.0** (FSR 4 / 3.1 / FSR-FG & `ffx-vk-linux`), **Intel XeSS SDK** (XeSS / XeSS-FG / XeLL), **MAKO Spatial Scaler**, **FFmpeg (LGPL)**, **libopus**, **libvpx**, **dav1d**, and **zstd**.

Licensed under the **GNU GPL v3 or later** (see [`LICENSE`](LICENSE)); permissive and third-party notices are preserved in [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md).

---

<div align="center">

<sub>The Legend of Zelda: Breath of the Wild and Nintendo Switch 2 are trademarks of Nintendo. This is an unofficial non-commercial fan research project, not affiliated with or endorsed by Nintendo. Please support the official release.</sub>

</div>
