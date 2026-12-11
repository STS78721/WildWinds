<div align="center">

<img src="runtime/botw.png" width="128" alt="SteelTemple WildWinds icon">

# ✦ SteelTemple WildWinds

### The Legend of Zelda: Breath of the Wild — Switch 2 Edition, running natively on Windows PC

*A native static recompilation of the Nintendo Switch 2 Edition (`v1.9.0`), powered by a **Pure-Rust** toolchain — not an emulator.*

[![Platform](https://img.shields.io/badge/platform-Windows%2010%20%7C%2011-0078D6?style=for-the-badge&logo=windows&logoColor=white)](#-requirements)
[![Pure Rust](https://img.shields.io/badge/pipeline-Pure%20Rust%20%28Zero%20Python%20%C2%B7%20Zero%20.NET%29-DEA584?style=for-the-badge&logo=rust&logoColor=black)](#-pure-rust-pipeline)
[![Vulkan](https://img.shields.io/badge/Vulkan-1.3%20%2F%201.4%20Auto-AC162C?style=for-the-badge&logo=vulkan&logoColor=white)](#-pure-rust-pipeline)
[![Edition](https://img.shields.io/badge/Switch%202%20Edition-v1.9.0-2CE6FF?style=for-the-badge&labelColor=0B151B)](#-quick-start)
[![Release](https://img.shields.io/badge/release-0.1.3-F0B44C?style=for-the-badge&labelColor=0B151B)](https://github.com/STS78721/WildWinds/releases/tag/0.1.3)
[![License](https://img.shields.io/badge/license-GPL--3.0%2B-blue?style=for-the-badge)](#-credits--licence)

**[Quick start](#-quick-start)** · **[Pure-Rust Pipeline](#-pure-rust-pipeline)** · **[Highlights](#-highlights)** · **[Status](#-status-012)** · **[Changelog](CHANGELOG.md)** · **[Report an Issue](https://github.com/STS78721/WildWinds/issues)**

</div>

---

> [!IMPORTANT]
> **No game files are included.** You need your own legally dumped copy of **The Legend of Zelda: Breath of the Wild — Nintendo Switch 2 Edition (`v1.9.0`, Title ID `04007EF00011E001`)** as either a `.nup` container or extracted `ExeFS` and `RomFS` folders. This repository contains only the recompiler, native runtime, launcher, and setup wizard.

> [!NOTE]
> **What's New in `0.1.3`:** Hotfix for possible frame-rate drops on discrete GPUs (VRAM-to-CPU readbacks now use the GPU copy engine on desktop cards). Builds on the automatic **Vulkan 1.4 Fast-Path** (`hostImageCopy` direct CPU-to-VRAM tiled texture uploads and zero-submit VRAM-to-CPU readbacks, `maintenance5` inline shader modules, `maintenance6`, and zero-copy `indexTypeUint8` byte index buffers) — cutting heavy Hyrule world-load texture-upload spikes by **51%** (`121.2 ms -> 59.3 ms`), lifting Hateno `1% low` FPS by **+11.1%**, cutting `>50 ms` frames by **31%**, and trimming VRAM by ~63 MiB with `0` validation errors and automatic Vulkan 1.3 fallback. Also introduces **Universal SSE4.2 (`x86-64-v2`) & Auto-AVX2 (`x86-64-v3`) CPU Support** for older non-AVX2 processors. If you spot any issues, please **[open a GitHub Issue](https://github.com/STS78721/WildWinds/issues)** with your GPU model, driver version, settings, and `logs/botw.log`.

> [!TIP]
> **Clean Zero-Config Defaults:** SteelTemple WildWinds ships with zero developer `.ini` files or personal playtest settings. First launch starts safely at `1920x1080` Windowed, Switch 2 Original (`1440p`) output canvas, AMD FSR 1.0 (`Quality`), `DLSS AI Model = auto`, Stock Shadows (`1x`), Frame Generation Off, `60 FPS` pacing, flicker-free async GPL compilation (`pipe_skip = any`), and automatic Windows language detection across all 15 supported languages. Adjust resolution up to native `4K (2160p)`, NVIDIA DLSS 4 / 4.5, Intel XeSS, Frame Generation, shadows, and controls anytime inside **WildWindsLauncher** or the in-game `F1` menu.

## 🦀 Pure-Rust Pipeline

From day one (`0.1.0`), the entire setup, lifting, shader translation, build orchestration, and launcher stack runs on compiled native **Rust** binaries — **zero Python runtime, zero `.py` scripts, and zero `.NET` dependencies** ship to your PC.

```mermaid
flowchart LR
    A["Your Switch 2 v1.9.0 dump<br/>.nup or ExeFS + RomFS"] --> B["st-recomp.exe (Rust)<br/>NUP + DLC/Upgrade Pack unpack<br/>SHA-256 verify · ARM64 → C lifter"]
    B -->|"~2s for 174,354 funcs"| C["Generated C<br/>main · subsdk0 · sdk"]
    C --> D["Bundled LLVM Clang + Ninja<br/>Auto x86-64-v2 / v3 native build"]
    E["libbotwrt.a (C/C++)<br/>NVN 2 on Vulkan 1.4 / 1.3 Auto · GPL<br/>DLSS / FSR / XeSS / FG · Horizon OS"] --> F["botw.exe ✦"]
    D --> F
    G["ns2_xlate.exe (Rust)<br/>Ampere SM86 → SPIR-V<br/>live & prewarmed shaders"] --> F
    H["WildWindsLauncher.exe (Rust / egui)<br/>Sheikah Slate UI · Settings · Updater<br/>Mod & Save Manager"] --> B
    H --> F
```

| Pipeline Stage | Component | Language | What It Does |
|---|---|---|---|
| **Setup & Unpack** | `st-recomp.exe` | **Rust** | Unpacks `.nup` containers (automatically overlaying Switch 1 base RomFS + Switch 2 Edition ExeFS & streaming `aoc-1..3` DLC / Switch 2 Upgrade Packs), verifies all 5 `v1.9.0` ExeFS SHA-256 hashes, packs `romfs.bin` + binary index |
| **Static ARM64 Lifter** | `st-recomp.exe` (`st-lifter`) | **Rust** | Statically lifts all **174,354** ARM64 functions across `main`, `subsdk0`, and `sdk` to C in **~2 seconds**, compiling automatically for your host CPU (`x86-64-v2` SSE4.2 or `x86-64-v3` AVX2+FMA) |
| **Shader Compiler** | `ns2_xlate.exe` (`st-sm86-spirv`) | **Rust** | Translates Switch 2 Ampere (`SM86`) shaders (including dynamic `CSMTEST` & cube/array `TLD4` gathers) directly to Vulkan SPIR-V |
| **Desktop Launcher** | `WildWindsLauncher.exe` (`egui`) | **Rust** | Instant-boot native GPU-accelerated launcher with animated Sheikah Slate & Hyrule wild-winds banner, full graphics/input settings, built-in updater, and save backup vault |
| **Setup Wizard** | `Full-Setup-Wizard.exe` | **Native C++ (MSVC)** | Hardened single-EXE user-space installer (no admin required) with animated Sheikah Slate theme and clean in-place upgrades |
| **Compiled Game & Runtime** | `botw.exe` + `libbotwrt.a` | **Lifted C + C/C++** | Native Windows x86-64 executable with automatic **Vulkan 1.4** fast-path (`hostImageCopy` + `maintenance5/6` + `indexTypeUint8`) and universal SSE4.2 (`x86-64-v2`) runtime library (`0` interpreter, `0` JIT) |

## ✨ Highlights

<table>
<tr>
<td width="50%" valign="top">

### ⚡ Automatic Vulkan 1.4 Fast-Path & Decoupled 60 FPS Pacing
- **Vulkan 1.4 Runtime Fast-Path (`1.3` Auto-Fallback):** Automatically negotiates Vulkan 1.4 on supported drivers to activate **`hostImageCopy`** direct CPU-to-VRAM tiled uploads and zero-submit VRAM-to-CPU readbacks, **`maintenance5`** inline shader modules, **`maintenance6`**, and zero-copy **`indexTypeUint8`** byte index buffers — cutting Hyrule streaming upload spikes by **51%** (`121.2 ms -> 59.3 ms`) with `0` validation errors (disable anytime with `TOTK_VK14=0`).
- **2-Stage Decoupled Frame Pacing (`16.667 ms` flat):** Dedicated blit and display-flip threads plus vsync-locked NVN acquire timing hold steady 4K gameplay at `0.000 ms` frame-to-frame jitter (`59.98 fps` 1% low) — even with NVIDIA Reflex Boost + Mailbox active.
- **Zero-Flicker Graphics Pipeline Libraries (`pipe_skip = any`):** Background GPL workers fast-link new pipelines (`0.01 ms`) while guaranteeing full-screen lighting/UI quads and post-menu shadow passes finish within a 50 ms frame budget — zero red flashes or 1-frame shadow flickers on Inventory and Map transitions.
- **Universal SSE4.2 (`x86-64-v2`) & Auto-AVX2 (`x86-64-v3`) CPUs:** Shipped runtime library targets `x86-64-v2` while `st-recomp.exe` auto-detects AVX2+FMA at build time (`ST_CPU_ARCH=v2|v3` overrideable).

### 🖼️ True 4K Canvas + Camera-Motion DLSS 4 / 4.5, FSR & XeSS
Choose **Original (`1440p`)**, **`1080p`**, **`1440p`**, or **native `4K (2160p)`** canvas and HUD, paired with live 3D internal resolution presets (**Native / DLAA 100%**, **Quality 67%**, **Balanced 58%**, **Performance 50%**, **Ultra Performance 33%**):
- **NVIDIA DLSS Super Resolution & DLAA:** Full-canvas DLSS 4 (Preset K) and DLSS 4.5 (Preset M/L) with live BotW camera motion vectors (`c3` camera UBO + character bias mask), `auto` per-tier model selection, and manual override.
- **AMD FidelityFX FSR 1.0** with adjustable RCAS sharpening and **Intel XeSS** runtime upscaling.

</td>
<td width="50%" valign="top">

### 🎞️ Smooth 2x–6x Frame Generation, Reflex & Full DLC
- **Evenly-Paced Frame Generation (`2x`–`6x`):** Optical-flow & DLSS Frame Generation sub-frames are paced uniformly across the full frame period (`16.667 ms` base -> `120 / 180 / 240 / 360 FPS`) with scene-cut black-flicker protection and zero teleport history stalls.
- **NVIDIA Reflex** / **AMD Anti-Lag 2** low-latency pacing and **Smart Shadow Scaling (`1x`–`4x`)**.
- **Automatic Expansion Pass & Switch 2 Upgrade Pack Support:** Multi-mount add-on content (`aoc:` Expansion Pass + `aocup:` Switch 2 Edition high-res Upgrade Pack) is unpacked and indexed automatically from your `.nup` dump.

### ✦ Bespoke Sheikah Slate Identity, Controls & All 15 Languages
- Press **F1** or **Esc** (or **Back + Y** on a controller) for the **WildWinds (Sheikah Slate)** overlay in carved obsidian-teal slate, luminous Shrine Cyan, and Ancient Amber (plus **Light** and **Dark** themes), live FPS/FG/frametime telemetry, stick sensitivity, cheats, Amiibo manager, and instant saving to `botw.ini`.
- Automatic Windows locale matching across all **15** Switch 2 Edition languages (`en-US`, `en-GB`, `ja`, `fr`, `fr-CA`, `de`, `it`, `es`, `es-419`, `nl`, `pt-BR`, `ru`, `ko`, `zh-Hans`, `zh-Hant`), with clean `en-US` fallback for unsupported system locales.
- Full support for Switch / Switch 2 Pro, DualSense, Xbox controllers (with selectable prompts), motion/gyro, keyboard & mouse, local mod loading, and timestamped save backups.

</td>
</tr>
</table>

## 📊 Status (`0.1.3`)

| Area | State |
|---|---|
| Pure-Rust toolchain (`st-recomp`, `ns2_xlate`, `WildWindsLauncher`, zero Python / `.NET`) | ✅ Shipped (`0.1.3`) |
| Automatic Vulkan 1.4 fast-path (`hostImageCopy` upload/readback, `maintenance5/6`, `indexTypeUint8`) | ✅ Working (`0` validation errors, auto-fallback to Vulkan 1.3) |
| Universal SSE4.2 (`x86-64-v2`) & Auto-AVX2 (`x86-64-v3`) CPU support | ✅ Working |
| Boot, menus, Great Plateau, Hateno Village & Hyrule 3D gameplay (decoupled locked 60 FPS) | ✅ Playable |
| Switch 2 Edition Upgrade Pack (`aocup:`) & Expansion Pass (`aoc:`) multi-mount DLC | ✅ Working |
| Zero-flicker async GPL shader/pipeline compilation & 64 MiB VMA pools | ✅ Working |
| Camera-motion NVIDIA DLSS 4 / 4.5, DLAA, AMD FSR 1.0 & Intel XeSS | ✅ Working |
| Decoupled 4-slot Frame Generation (`2x`–`6x`), Smart Shadows (`1x`–`4x`) & Reflex Boost | ✅ Working |
| Audio, saves, Amiibo, mods & all 15 languages | ✅ Working |
| Online services | ❌ Not supported, by design |

## 🚀 Quick start

**1. Install SteelTemple WildWinds (`0.1.3`)**

Download **`0.1.3`** from the **[Releases page](https://github.com/STS78721/WildWinds/releases/tag/0.1.3)**:
- **Setup Wizard (Recommended):** Run **`SteelTemple-WildWinds-0.1.3-Full-Setup-Wizard.exe`** (no administrator rights required).
- **Portable:** Extract **`SteelTemple-WildWinds-0.1.3-Portable-StandAlone.zip`** anywhere and launch `WildWindsLauncher.exe`.
- **Update from `0.1.0` / `0.1.1`:** Use **WildWindsLauncher**'s built-in updater or extract **`SteelTemple-WildWinds-0.1.3-Update.zip`** over your install folder, then click **Update & Relink v0.1.3** to link the updated Vulkan 1.4 & SSE4.2 runtime (saves, DLC, mods, and `botw.ini` stay untouched).

**2. Set up from your Switch 2 Edition `v1.9.0` dump**

Open **WildWindsLauncher** → **SETUP FROM DUMP**, then choose one of:
- a **`.nup`** container (Base + Switch 2 Edition `v1.9.0` + optional DLC / Switch 2 Upgrade Pack — all automatically detected and unpacked), or
- an extracted dump folder (`exefs/` + `romfs/` or `romfs_packed/`).

Click **VERIFY & BUILD BOTW.EXE**. `st-recomp.exe` verifies all 5 Switch 2 `v1.9.0` ExeFS SHA-256 hashes (`main`, `main.npdm`, `rtld`, `sdk`, `subsdk0`), packs RomFS (and any DLC/Upgrade Packs into `aoc-1..3/`), lifts all 3 ARM64 modules (`main`, `subsdk0`, `sdk`) to C in ~2 seconds, and compiles & links `botw.exe` natively via bundled LLVM Clang and Ninja.

**3. Play:** click **PLAY WILDWINDS** (or launch `botw.exe` directly).

## 🖥️ Requirements

| | Minimum | Recommended |
|---|---|---|
| OS | Windows 10 64-bit | Windows 11 64-bit |
| CPU | x86-64 with SSE4.2 (`x86-64-v2`; older Core / Xeon / FX supported) | 8+ cores with AVX2 (`x86-64-v3`, auto-enabled) |
| GPU | Vulkan 1.3, 8 GB VRAM | Vulkan 1.4-capable NVIDIA RTX 30/40/50 or AMD RX 6000/7000/9000, 12+ GB VRAM |
| RAM | 16 GB | 32 GB |
| Disk | ~35–45 GB free during setup (with Upgrade Pack & DLC) | NVMe SSD |

## ⚙️ Settings

Press **F1** or **Esc** in-game, or configure before launch inside **WildWindsLauncher → GRAPHICS & INPUT**. Settings save cleanly to `botw.ini` next to `botw.exe` (see [`botw.ini.example`](botw.ini.example) for every option), and any setting can also be overridden with `NS2_` or `TOTK_` environment variables (for example `TOTK_VK14=0` to force Vulkan 1.3, or `ST_CPU_ARCH=v2` to force SSE4.2 codegen).

## 🙏 Credits & licence

Built with **SteelTemple-RS** (Pure-Rust lifter, SM86-to-SPIR-V shader compiler, and `egui` launcher), **Universal NS2 to PC**, **Eglantine**, **Ryujinx**, **SDL3**, **Dear ImGui**, **Vulkan Memory Allocator (VMA)**, **libopus**, **libvpx**, **dav1d**, **zstd**, **FidelityFX FSR**, **NVIDIA Streamline / DLSS**, and **Intel XeSS**.

Licensed under the **GNU GPL v3 or later** (see [`LICENSE`](LICENSE)); permissive and third-party notices are preserved in [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md).

---

<div align="center">

<sub>The Legend of Zelda: Breath of the Wild and Nintendo Switch 2 are trademarks of Nintendo. This is an unofficial non-commercial fan research project, not affiliated with or endorsed by Nintendo. Please support the official release.</sub>

</div>
