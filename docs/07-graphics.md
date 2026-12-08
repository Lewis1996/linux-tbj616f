# 07 — Graphics: what was tried, what actually works

## Executive summary

Getting a **hardware-accelerated desktop** on the stock Android 4.14 kernel is not
possible without replacing the display stack. Three independent approaches were
investigated; all hit the same fundamental constraint.

## The Android+container path (stock 4.14 kernel)

### What works

- Termux:X11 / Lorie composes the **screen** with Android's own EGL + Mali GPU.
  The X server itself is not the bottleneck.
- Lorie already implements DRI3 and uses `AHardwareBuffer` with
  `GPU_FRAMEBUFFER` usage internally.
- Individual programs can use Mali GLES 3.2 through `mali-run` (libhybris).
- Chromium works with SwiftShader plus a set of raster-thread optimisations.

### What does not work

- Mesa GLX/EGL clients need a DRM render node (`/dev/dri/renderD128`) for real GPU
  rendering. Android 4.14's Mali kbase driver exposes only `/dev/mali0`; no DRM.
- The vendor 4.14 kernel's `.config` has `# CONFIG_DRM is not set`. Enabling
  `CONFIG_DRM_MEDIATEK` leads to 79 duplicate symbols against `CONFIG_MTK_FB`
  (both are complete, competing display engines).
- A surgical split was attempted: 11 FB source files were excluded via Makefile
  `filter-out`, only the truly duplicated functions removed, and shared globals
  made weak. Result: duplicate definitions fell **79 → 0**, but 115 new undefined
  symbols appeared because `primary_display.c` is also the provider of the FB
  core API used by `disp_cust`, `disp_tphint` and `layering_rule_base`.
- More fundamentally: the vendor DRM driver contains **zero** `mt6785` platform
  entries. Its compatible tables list mt2701/6779/6873/6853/6877/6833/6781/6885
  only, and the vendor DTB has no mainline-style DDP nodes. Even a successful link
  would not probe. See `DRM_PANFROST_PLAN.md` for the full plan.

### Chromium

`mali-run` (LD_PRELOAD of the Mali shim) makes Chromium crash: libhybris' symbol
hooks conflict with Chromium's process model. With clean GPU-process flags
(`--in-process-gpu`, `--no-zygote --single-process`, `--disable-gpu-sandbox`) Chromium
still reports `failed to find a suitable render node`. Keep Chromium on SwiftShader:

```
--num-raster-threads=4 --renderer-process-limit=4 --enable-zero-copy
--disable-dev-shm-usage
```

## The native mainline path (6.16 kernel)

- `CONFIG_DRM_PANFROST=y` is enabled and the GPU device tree node is enabled by
  `0002` patch (power domains + `mali-supply`).
- The vendor DTB's Mali node already carries `arm,mali-bifrost`, which panfrost
  can match — but it lacks the clocks/power-domains/OPP table panfrost expects.
  The mainline DTB in this repository supplies those.
- **Status: compile-tested only.** Whether `/dev/dri/renderD128` appears and
  `glxinfo` reports panfrost has not been confirmed on device. This is the highest
  priority next validation step.

## What anland would and would not solve

`anland` (SuperTurtleDev/anland) is a dmabuf-sharing protocol: a Wayland producer
renders into buffers, an Android consumer presents them. Its KDE backend uses
surfaceless Mesa EGL and is not hardcoded to Qualcomm — the sample startup script's
`kgsl` override is just the Snapdragon default.

However, the consumer is an **Android app**. Combining it with a mainline kernel
fails because Android cannot run on mainline (MTK HALs are missing); combining it
with the 4.14 kernel fails because there is no DRM render node. It therefore adds
no GPU capability over the existing compositor path.

## Practical guidance

| Goal | Recommended route |
|---|---|
| Keep Android fully usable | Stock 4.14; use `mali-run` for the few programs that benefit; Chromium stays SwiftShader |
| Hardware-accelerated Linux desktop | Native mainline 6.16; validate panfrost probe first |
| Both simultaneously | Not possible: one kernel boots at a time, and kbase/panfrost would compete for the same GPU |
