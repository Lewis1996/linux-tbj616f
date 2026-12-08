# drm_sched / panfrost backport 到 4.14：API 适配对照表

## 4.14 缺失 / 需替换的 API

| 上游（6.16） | 4.14 对应 | 说明 |
|---|---|---|
| `dma_fence_signal_timestamp(fence, ts)` | `dma_fence_signal_locked(fence)` 或 `dma_fence_signal(fence)` | 4.14 无 timestamp 变体，丢时间戳或手动 set timestamp |
| `dma_fence_get_stub()` | 自建全局 stub fence（`dma_fence_init` 一次 + 常驻 signal） | 4.14 的 `dma_fence_get_stub` 不存在 |
| `dma_fence_array_create()` | 4.14 有 `dma_fence_array_create`（检查 include/linux/dma-fence-array.h） | |
| `kthread_run_worker` | `kthread_run` | 4.14 无 worker 变体 |
| `drm_gem_object_put(obj)` | `drm_gem_object_put_unlocked(obj)` | 4.14 的 put 要求持有 dma_resv lock |
| `drm_gem_object_get(obj)` | 同名（检查签名） | |
| `drm_gem_shmem_*` | 无，需整体 backport | 805 行 |
| `drm_sched_entity` 的 `rq` 管理 | 同名但内部结构差异 | 需对照 4.14 的 `struct drm_sched_entity` |
| `dma_resv_lock/unlock` | `reservation_object_lock/unlock`（4.14 用 reservation_object） | **重大差异**，4.14 是 reservation_object 时代 |
| `drm_sched_job_arm` | 无，需自实现（init + push 合并） | |

## 关键判断：dma_resv vs reservation_object

4.14（2017-2019）使用 `struct reservation_object`，5.2+ 才改名为 `dma_resv`。
- 若 4.14 源码里已有 `dma_resv` 别名（部分 4.14 Android 分支 backport 过），则简单
- 否则需要在 backport 代码里做 `#define dma_resv reservation_object` 之类适配，或改调用

**待确认**：`grep -rn "struct dma_resv" kernel-4.14/include/`

## 4.14 已有的可用基础

- `include/linux/dma-fence.h` ✅
- `include/drm/drm_gem.h` ✅
- `include/linux/kthread.h` ✅
- `drivers/gpu/drm/drm_gem_cma_helper.c` ✅（shmem 可参考）
- `drivers/gpu/drm/drm_atomic.c` / `drm_atomic_helper.c` ✅
- `drm_gem_prime_import/export` ✅

## 适配策略（推荐顺序）

1. 先编译 drm_sched 单文件（`make drivers/gpu/drm/scheduler/sched_main.o`），逐条修 API 错误
2. 再编译 shmem helper
3. 最后编译 panfrost
4. 每步只修编译错误，不动逻辑

## 风险最高的三处

1. **reservation_object vs dma_resv**：影响 drm_sched + panfrost 全部 GEM 代码
2. **drm_gem_shmem_helper 的 shmem_file_setup / sg_table 接口**：4.14 版本差异
3. **panfrost_mmu 的 MTK MMU 寄存器布局**：需对照 kbase 的 `mali_kbase_mmu.c` 逆向
