# PR: hw: bridge Android bionic sockets into container /dev for libhybris

## Summary

On Android, any process inside a Droidspaces container that `dlopen()`s an
Android graphics library (via libhybris) hangs forever in a futex wait,
because bionic's property client cannot reach `/dev/socket/property_service`.

This patch bind-mounts Android's bionic IPC sockets and the shared property
area into the container's `/dev`, so libhybris can initialize Android
`libEGL`/`libGLES` libraries normally.

## Problem

libhybris loads the host's Android EGL/GLES stack (`libEGL.so`,
`libGLES_mali.so`, ...). Those libraries are linked against **bionic libc**,
whose static initializer:

1. connects to `/dev/socket/property_service` to read `ro.hardware.egl`,
   `ro.opengles.version`, etc.
2. opens `/dev/__properties__`, the mmap'ed shared property area, for the
   remaining lookups.

Neither path exists inside a container: `setup_dev()` only mirrors character
devices (mknod), and Unix sockets cannot be copied with `mknod()`.

Observed behaviour (strace on a real device, Android 11 / MT6785):

```
connect(3, {sa_family=AF_UNIX, sun_path="/dev/socket/property_service"}, 31) = -1 ENOENT
... then an endless loop of:
prctl(PR_GET_DUMPABLE) = 1
futex(...) = ERESTARTSYS
```

After bridging only the socket, the loop moves to:

```
openat(AT_FDCWD, "/dev/__properties__", O_RDONLY|O_NOFOLLOW|O_CLOEXEC) = -1 ENOENT
```

so both the socket directory and the property area are required.

## Solution

Add `mirror_android_sockets()` (called at the end of `mirror_gpu_nodes()`,
i.e. still before `pivot_root` while the host `/dev` is reachable):

- bind-mount `/dev/socket/{property_service,logdw,logdr,logd}` over the
  container's `/dev/socket/`, reusing the existing
  `ds_bind_mount_socket()` helper (already used for X11 / anland);
- bind-mount the `/dev/__properties__` directory read-only over the
  container's `/dev/__properties__`.

Both are namespace-local bind mounts, so they are safe even in `--hw-access`
mode where `/dev` is the shared devtmpfs singleton. The function is a no-op on
non-Android hosts (`is_android()`), so Linux behaviour is unchanged.

## Why not mknod

Unix sockets cannot be replicated with `mknod()`. `bind_mount()` is the only
correct mechanism, and it is already the established pattern in this file for
binderfs nodes.

## Testing

Tested on a Lenovo TB-J616F (MT6785 / Mali-G76, Android 11, kernel 6.16 mainline,
Debian 13 container, `--hw-access` mode).

1. Build and install the patched binary (static musl aarch64):
   ```
   make aarch64
   # push output/droidspaces-aarch64 to /data/local/Droidspaces/bin/droidspaces
   ```
2. Start a container with hardware access:
   ```
   droidspaces --name=test --hw-access start
   ```
3. Verify the bridges are in place:
   ```
   droidspaces --name=test run -- /bin/sh -c \
     'ls -la /dev/socket/property_service; ls /dev/__properties__ | wc -l'
   ```
   Expected: the socket exists (`srw-rw-rw-`) and `/dev/__properties__`
   contains ~545 entries.

4. Verify libhybris can now load Android EGL without hanging:
   ```
   droidspaces --name=test run -- /bin/bash -c \
     'HYBRIS_LD_LIBRARY_PATH=/opt/hybris-libs:/vendor/lib64/egl:/system/lib64 \
      HYBRIS_ANDROID_SDK_VERSION=29 \
      android-dlopen-test'   # any libhybris client that dlopen()s libEGL
   ```
   Before: hangs indefinitely in `prctl`/`futex`.
   After: returns normally (on this device it reports
   `GL_RENDERER = Mali-G76 MC4`, `GL_VERSION = OpenGL ES 3.2`).

5. Regression: containers without `--hw-access` and non-Android hosts must be
   unaffected (the new code returns early when `!is_android()`).

## Impact

- Android only (`is_android()` guard); no change on desktop Linux.
- Adds 4 bind mounts for sockets and 1 for the property directory per
  container start; negligible overhead.
- No new dependencies: uses existing `ds_bind_mount_socket()`, `mkdir_p()`,
  `bind_mount()` helpers and the already-included `android/android.h`.

## Notes

`HYBRIS_ANDROID_SDK_VERSION=29` in the test is a libhybris-side requirement
(its bundled linkers only go up to `q.so` / Android 10); it is not related to
this patch.

---

Signed-off-by: <your name> <your@email>
