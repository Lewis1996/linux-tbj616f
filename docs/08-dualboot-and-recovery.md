# 08 — Dual boot, flashing and recovery

> **This document is safety-critical. Read it completely before writing to any
> partition.** The author's custom operating rule is reproduced here intentionally:
> before flashing, confirm device state; before rebooting, attach a log listener for
> at least one minute; if a manual action is needed, say so immediately rather than
> waiting silently.

## 1. Confirm the current state

Never flash blind. Establish:

```bash
adb devices                             # device must be visible
adb shell getprop ro.boot.slot_suffix   # _a or _b
adb shell "su -c 'cat /proc/cmdline'"   # active slot / root device
adb shell "su -c 'ls -l /dev/block/by-name/boot_a /dev/block/by-name/boot_b'"
adb shell "su -c 'df -h /data'"         # space for temporary files
```

Record the **SHA256 of the currently booted image** so you can restore it:

```bash
adb shell "su -c 'dd if=/dev/block/by-name/boot_a bs=1M | sha256sum'"
```

If you are already in a failed Linux boot with no ADB, note the visible symptoms
(logo stuck, framebuffer bands from `tbj_kmark`, black screen) before touching
anything — they identify which stage failed.

## 2. Before rebooting: attach the log listener

**Start this before the reboot.** A post-reboot listener misses the failure. The
capture must run for at least 60 seconds across the reboot.

From the host, while Android/ADB is still alive:

```bash
# Terminal 1 — capture kernel messages continuously (60 s minimum)
adb logcat -b kernel -v time > boot_capture.log &

# Terminal 2 — if a TCP shell is available, capture the Linux dmesg stream
nc 169.254.66.6 1234 | tee linux_boot_capture.txt
```

If the device is already in Linux with a TCP shell:

```bash
# start a streaming capture BEFORE triggering reboot
timeout 90 bash -c 'while true; do date -Is; adb shell "su -c dmesg"; sleep 2; done' \
  > boot_capture.log 2>&1 &
```

`sysrq-b` (`echo b > /proc/sysrq-trigger`) does **not** sync filesystems. Run `sync`
first, or a freshly pushed module/image will be reverted to the previous version
after reboot. This exact mistake cost a full debugging cycle during CONNSYS work.

## 3. Switch slot from within Linux

Write the boot image directly to the target slot:

```bash
adb shell "su -c 'dd if=/sdcard/boot-mainline.img of=/dev/block/by-name/boot_a bs=1M'"
adb shell "su -c 'sync'"
adb shell "su -c 'echo b > /proc/sysrq-trigger'"
```

Adjust `boot_a` / `boot_b` to the slot you actually verified in step 1. The LK
bootloader on this device ignores the standard `reboot bootloader` reason, so you
cannot rely on it to enter fastboot.

## 4. Manual recovery (needs human action)

If the device does not boot and ADB is gone:

1. Power off completely.
2. Hold **volume-down + power** until fastboot appears. This is the only reliable
   entry path on this device; tell the operator to do it, do not wait for ADB.
3. From fastboot, restore the known-good image:

   ```bash
   fastboot flash boot_a known-good-boot.img
   fastboot reboot
   ```

Keep `known-good-boot.img` and its hash on the host **before** any experiment.

## 5. Avoid these failure modes

- Do not full-flash the SPFT stock package: it destroys `lk`, `vbmeta`, `dtbo` and
  the custom `linux` partition.
- Do not assume the numeric partition (`sdc31`, `sdc49`, `sdc56`) is the same on a
  different unit; use `/dev/disk/by-partlabel`.
- Do not edit `container.config` in Android+container mode without expecting an
  automatic container restart (and a network blip — see [04](04-rootfs.md)).
- Do not push a new `.ko` without `sync` before reboot.

## 6. After the reboot

Analyse the captured log first. Typical signatures:

| Symptom | Likely cause |
|---|---|
| Stuck at logo, no kernel log | DTB at wrong offset in boot.img (see [03](03-bootimg.md)) |
| Framebuffer bands stop early | panic before the next `tbj_kmark` call |
| Kernel up, no root | wrong root device in cmdline/fstab |
| RCU stall, CPU7 storm | CONNSYS module loaded without `pwr_type=3` |
| Display dead, USB/touch dead | AXI hang from reading `0x180a4000` region; reboot recovers |
