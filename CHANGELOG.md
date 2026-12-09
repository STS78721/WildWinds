# Changelog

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
