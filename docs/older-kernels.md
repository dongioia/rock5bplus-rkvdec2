# Building and deploying the 7.1 and 7.2 kernels

Written in June and July 2026, and kept for reference: what it says about merged or pending work dates from then. For the current kernel see the [README](../README.md#build-the-kernel).

These notes are for the older kernels. They mention `docker/run.sh`, which is not in this repository.

Two ways to build, depending on where you are. **Path A (cross-build in Docker)** is what this repo automates — fast, reproducible, runs on a Mac or any aarch64 Linux box. **Path B (native on the board)** is for users who just want to rebuild on the Rock 5B+ itself from the packaged PKGBUILD.

Either way the kernel is the same: Collabora `rockchip-v7.1` as the base + the small downstream set of that time (defconfig, `CONFIG_VSI_IOMMU=y`, the VP9 VDPU381 restore, DTS/ASoC fixes).

## Path A — cross-build in Docker (recommended)

**1. Set up the build container.** The tree must live in a Docker *volume*, never on a macOS host path: HFS+/APFS is case-insensitive and corrupts files like `xt_RATEEST.h` vs `xt_rateest.h`. The helper handles this — it builds an Arch Linux ARM image (`rock5b-dev`) and keeps the kernel checkout in the named volume `linux-beryllium-tree`, mounted at `/work/linux`.

```bash
git clone https://github.com/dongioia/rock5bplus-rkvdec2.git && cd rock5bplus-rkvdec2
./docker/run.sh shell            # first run builds the image + clones the kernel into the volume
```

**2. Build.** Pass the config explicitly — the bare `build-kernel` has a stale default:

```bash
KIMG_TAG=beryllium ./docker/run.sh build-kernel beryllium-mainline.config beryllium
```

This copies `configs/beryllium-mainline.config` → `.config`, runs `olddefconfig`, and builds `Image modules dtbs` with `KCFLAGS='-march=armv8.2-a+crypto+fp16+dotprod+rcpc -mtune=cortex-a76'`. Output: `deploy/kernel-latest.tar.gz`. The config is regenerated from the in-tree `beryllium_rk3588_defconfig` + `configs/fragment-maxhw-trace.config`.

> **Two build gotchas that will bite you.** BTF must be preserved on module strip (`INSTALL_MOD_STRIP="--strip-debug --keep-section=.BTF"`, already set) — without it `nfnetlink`/`r8169` fail BTF validation and networking drops at boot. And after changing any built-in (`=y`) config, run `make clean` first: an incremental build relinks `vmlinux` with new BTF but leaves unchanged modules pointing at the old offsets, so they fail to load. `CONFIG_MODULE_ALLOW_BTF_MISMATCH=y` is in the config as a safety net, but a clean rebuild is the real fix.

> **Iterating on one driver?** A module-only change (e.g. the rkvdec VP9 backend) needs neither a full build nor a deploy of the whole kernel — `make drivers/media/platform/rockchip/rkvdec/` rebuilds just `rockchip-vdec.ko`, which you can copy to the board's `/usr/lib/modules/<kver>/.../` and `depmod -a`. vmlinux is untouched, so there's no BTF risk.

## Path B — install a package on the Rock 5B+ (PKGBUILD)

If you don't want to cross-compile, there are two routes. Pick by appetite for risk.

**Playing it safe: wait for Beryllium.** The `linux-beryllium-rockchip` package currently published in `beryllium-org/sbc-pkgbuilds` is the older 6.1 BSP kernel, not this stack. The mainline package that carries the RK3588 rkvdec2 work is not merged there. The 7.1 attempt ([sbc-pkgbuilds#3](https://github.com/beryllium-org/sbc-pkgbuilds/pull/3)) is closed; the current one is the `linux-beryllium-mainline-7.2` branch of the fork below, which builds the 7.2 stack including the 1 GHz GPU. If it ever lands upstream, this becomes the boring one-liner:

```bash
git clone https://github.com/beryllium-org/sbc-pkgbuilds.git
cd sbc-pkgbuilds/linux-beryllium-mainline && makepkg -si
sudo grub-mkconfig -o /boot/grub/grub.cfg && sudo reboot
```

If you just want a machine that works, wait for that. Nothing below is needed.

**Want to test now: build from my sbc-pkgbuilds.** It's the same PKGBUILD that's sitting in PR #3, so you're building what Beryllium will ship, only earlier:

```bash
sudo pacman -S --needed base-devel
git clone -b linux-beryllium-mainline-7.1-rc2 https://github.com/dongioia/sbc-pkgbuilds.git
cd sbc-pkgbuilds/linux-beryllium-mainline
makepkg -si                      # builds + installs linux-beryllium-mainline + headers

sudo grub-mkconfig -o /boot/grub/grub.cfg    # REQUIRED — see below
sudo reboot
```

**Don't skip the `grub-mkconfig`.** Installing the package is only half of it. Pacman's `90-mkinitcpio-install` hook picks up the `pkgbase` marker and does put the kernel and initramfs in place (`/boot/vmlinuz-linux-beryllium-mainline` + `initramfs-linux-beryllium-mainline.img`) — that part is automatic. But nothing on Beryllium regenerates `grub.cfg` on kernel install: there is no GRUB pacman hook, only the mkinitcpio ones. Without `grub-mkconfig` the new kernel is installed and simply never appears in the boot menu, and you reboot straight back into the old one wondering why nothing changed.

The branch name is legacy: it now sources the kernel's `7.1` branch, so VP9 Profile 2 (10-bit) is included.

**Fixed: portrait VP9.** [linux-beryllium#8](https://github.com/beryllium-org/linux-beryllium/pull/8) is merged, so `7.1` carries Profile 2 together with the MV/ref stride fix. Before that merge the two were out of step and portrait content decayed after the keyframe (5.4 dB against libvpx on a Rock 5B+), which hit any VP9 whose width is not a multiple of 64: vertical video and YouTube Shorts. Landscape was never affected.

**Also broken, and not fixed anywhere yet: 12-bit VP9.** Profile 2 covers both 10-bit and 12-bit. The hardware only does 10-bit (NV15), but nothing rejects a 12-bit stream: the format helper returns "any" for a bit depth it doesn't recognise, so no constraint is applied, and the motion-vector and reference strides are then derived from the bitstream's own bit depth. That points the hardware past the end of the allocated plane. Decoding the fluster `vp92-2-20-12bit-yuv420` vector on a Rock 5B+ produced 652 IOMMU write faults and left the decoder core stalled.

Unlike the portrait bug, this one predates Profile 2 — it arrived with the original VP9 import, so every Beryllium kernel carrying the VDPU381 VP9 backend is affected, not only `7.1`. This tree now rejects it: `validate_dec_params()` turns away VP9 profiles 1 and 3 and any bit depth the VDPU381 cannot produce, so a 12-bit stream fails cleanly instead of walking off the plane. Verified on a Rock 5B+, zero IOMMU faults. The fix is not upstream yet, so other kernels carrying the VDPU381 VP9 backend are still exposed. Profile 0 and Profile 2 at 10-bit — what web VP9 actually ships — are unaffected.

It installs as its own package (own modules directory and mkinitcpio preset), so the kernel you're running now stays in place and keeps its own GRUB entry — that's your way back. Slower than Path A, since it's a full kernel build on the A76 cores, but it needs no cross-compile setup.

This is test firmware, not a release. If it misbehaves, boot the previous kernel from GRUB and tell me what broke.

## Deploy + GRUB fallback (7.1 and 7.2)

The script below takes the archive made by the older Docker build, not the 7.4 one.

`scripts/deploy-kernel-tagged.sh` ships the tarball to the board **without touching the kernel that's currently working** — the single most important property when you're iterating remotely.

```bash
ROCK5B_HOST=<ip-or-host> ./scripts/deploy-kernel-tagged.sh beryllium deploy/kernel-latest.tar.gz
```

What it does, and why each step matters:

1. **Version-isolated slot.** It installs into a dedicated `/boot/vmlinuz-linux-beryllium`, its own `initramfs-linux-beryllium.img`, and a per-version `/usr/lib/modules/<kver>/`. A new kernel never overwrites or mixes modules with the existing one — so the kernel you booted from yesterday stays intact and bootable.
2. **DTB + initramfs.** Copies the matching DTB from the build volume and runs `depmod` + `mkinitcpio` scoped to that version only.
3. **One-shot boot with automatic fallback.** It regenerates `grub.cfg` and sets a *one-shot* GRUB entry into the new kernel. If the new kernel boots fine, great. If it hangs or panics, the next power cycle goes back to the previous default, but only where GRUB can write its environment file. On Btrfs, which Beryllium's image uses, it cannot: pick the old entry by hand in the GRUB menu, then run `sudo grub-editenv /boot/grub/grubenv unset next_entry`.

After you've validated the new kernel, make it the permanent default: point `GRUB_DEFAULT` at its entry and re-run `grub-mkconfig -o /boot/grub/grub.cfg`. Keep the previous entry in the list as a manual fallback.

> Never extract kernel modules at `/` on Arch: `/lib` is a symlink to `usr/lib`, and overwriting it with a real directory breaks the dynamic linker. The deploy script only ever writes the per-version module directory.
