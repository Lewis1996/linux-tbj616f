# 4.14 内核 DRM/panfrost 移植工程计划（TB-J616F / MT6785 / Mali-G76）

> **STATUS: CLOSED — this plan was evaluated and abandoned.** Compile-level work
> succeeded (DRM core built into the 4.14 kernel) but the approach is blocked by
> an architectural conflict: `CONFIG_MTK_FB` and `CONFIG_DRM_MEDIATEK` are two
> complete, mutually exclusive display engines (79 duplicate symbols), and the
> vendor DRM driver contains no MT6785 platform entry, so it would not probe.
> See [07-graphics.md](07-graphics.md) for the final analysis. This document is
> kept as a historical record of the investigation.

## 目标
在保留 Android 的前提下，让 Linux 容器内获得 GPU 硬件加速（Mesa panfrost → kwin/Chromium GPU 渲染）。

## 现状（实测）
| 项 | 状态 |
|---|---|
| 4.14.186 内核源码 | vendor 4.14 source tree (complete, official open-source release) |
| DRM 框架 | ✅ 源码完整（drivers/gpu/drm/），`.config` 未启用 → **已启用** |
| MTK DRM 显示 | ✅ 完整（drivers/gpu/drm/mediatek/） | 
| drm_sched | ❌ 完全没有（4.14 太老） |
| drm_gem_shmem_helper | ❌ 没有（只有 cma） |
| panfrost | ❌ 没有（5.0 才进主线） |
| Mali kbase r14~r25 | ✅ 有，但**全部无 DRM 接口**（MTK 移除）→ 不可用于 Mesa |
| 当前显示 | MTK fbdev（CONFIG_MTK_FB=y） |
| 工具链 | ✅ clang-r383902 + gcc 4.9.1（prebuilts，已验证配置阶段可用） |

## 关键结论
- **不是"移植 DRM 框架"**（框架本来就有），而是**启用框架 + backport panfrost 栈**
- 不能走"包装 kbase"路线：Mesa 只认 panfrost 的 ioctl，不认 kbase
- 不能走"升级内核"路线：会破坏 Android HAL

## 分步计划

### 里程碑 1：DRM 框架编译通过（进行中）
- [x] 启用 `CONFIG_DRM=y` + `DRM_KMS_HELPER` + `DRM_GEM_CMA_HELPER` + `DRM_MIPI_DSI` + `DRM_PANEL`
- [ ] 全量编译通过（验证 4.14 DRM 框架与 MTK 代码无冲突）
- 验证：`Image.gz` 产出
- 备份：`out/.config.bak-pre-drm`

### 里程碑 2：MTK DRM 显示驱动启用
- 启用 `CONFIG_DRM_MEDIATEK=y`
- 处理与 `CONFIG_MTK_FB`（fbdev）的冲突（可能需二选一或共存配置）
- 验证：`/dev/dri/card0` 出现，`modetest` 能看显示
- **风险**：MTK DRM 与 fbdev 抢显示控制器，可能导致 Android 显示异常 → **必须单独测试，不直接刷入**

### 里程碑 3：backport drm_sched（2356 行）
- 从主线 6.16 提取 `drivers/gpu/drm/scheduler/`
- 适配 4.14 差异：
  - `drm_gem_object_put` → `drm_gem_object_put_unlocked`
  - `dma_fence` API（4.14 有 dma-fence.h，但版本差异）
  - `kthread_*` / `wait_event_*` 兼容
  - `drm_sched_entity` 的 rq 管理
- 验证：能编译进 `drm.ko`/`built-in`

### 里程碑 4：backport drm_gem_shmem_helper（805 行）
- 提取 `drm_gem_shmem_helper.c/h`
- 依赖：`shmem_file_setup`、`dma_buf`、`sg_table`
- 4.14 有 `drm_gem_cma_helper` 可参考实现方式

### 里程碑 5：backport panfrost（5200 行）
- 提取 `drivers/gpu/drm/panfrost/`
- 关键适配点：
  - `compatible = "arm,mali-bifrost"`（MT6785 设备树已有 GPU 节点）
  - `panfrost_device` 的 clock/regulator/power-domain 绑定（MTK 的 mfg/mfg_async）
  - `panfrost_mmu`：MTK 的 MMU 寄存器布局（需对照 kbase 的 MMU 代码）
  - `panfrost_job`：job slot 数量（G76 = 3 个 slot）
  - `drm_dev_register` 等 API 版本差异
- 验证：`/dev/dri/renderD128` 出现，`dmesg | grep panfrost` 显示 GPU 识别

### 里程碑 6：Mesa 集成验证
- 容器内 `MESA_LOADER_DRIVER_OVERRIDE=panfrost`
- `glxinfo` / `eglinfo` 确认 `GL_RENDERER = Mali-G76`
- kwin 开启合成 → GPU 桌面

## 工作量与风险
- **代码量**：8361 行 backport
- **工期估计**：1-2 个月（drm_sched 1-2 周，shmem 3-5 天，panfrost 2-3 周，调试 1-2 周）
- **最大风险**：
  1. MTK MMU 与 panfrost MMU 的寄存器差异（需对照 kbase 源码逆向）
  2. 4.14 DRM API 与 panfrost 假设的版本差异（大量编译错误需逐个修）
  3. MTK 电源管理（mfg/mfg_async power-domain）与 panfrost devfreq 的对接
  4. 与 Android 的 fbdev 显示冲突（里程碑 2）

## 回滚方案
- `out/.config.bak-pre-drm`（配置）
- 内核镜像备份：keep a known-good Android `boot.img` on the host before any flash
- 刷入前必须确认 fastboot 可用（音量下 + 电源）

## 当前进度
- 2026-12-07 22:03：里程碑 1 配置完成，全量编译进行中
