# Mainline Linux on the Radxa ROCK 5B+

Patches, configs and notes that turn a ROCK 5B+ (RK3588) into a living-room computer on mainline Linux: hardware video decoding, HDMI up to 4K at 120 Hz, a 1 GHz GPU and an NPU with open drivers.

**Current state, 1 January 2027:** Linux 7.4, from [Beryllium's `7.4` branch](https://github.com/beryllium-org/linux-beryllium/tree/7.4) plus 21 patches. It is the default kernel on my board, with [EDK2 v1.1.0.4](docs/setup-and-performance.md#boot-firmware) as boot firmware and an LG C1 on the first HDMI port.

## What works

| | | Notes |
|---|---|---|
| H.264, HEVC, VP9 and AV1 up to 4K | ✅ | In hardware in stock Chromium 159. mpv needs a patched FFmpeg. [Setup and limits](docs/browser-video.md) |
| HDMI up to 4K at 120 Hz | ✅ | [What 4K at 120 Hz needed](docs/hdmi-4k120.md) |
| GPU at 1 GHz | ✅ | Panthor, Vulkan 1.4 with PanVK. [How it gets there](docs/gpu-1ghz.md) |
| NPU, three cores at 1 GHz | ✅ | Runs Qwen3.5-4B with open drivers only: [rk3588-npu](https://github.com/dongioia/rk3588-npu). Small vision models through [Mesa Teflon](docs/npu-setup.md) |
| Cortex-A76 at 2.26 GHz instead of 2.17 | opt-in | The `cpu-ring` module, [at the same voltage](docs/setup-and-performance.md#cpu-clocks) |
| HDMI and analog audio | ✅ | [Two small settings](docs/audio-setup.md) |
| HDMI input, 2.5 Gb Ethernet, Wi-Fi 6, Bluetooth, RGA | ✅ | |

Known problems:

- At 4K 120 Hz the kernel logs `POST_BUF_EMPTY` errors while the desktop redraws: the display controller can't always read the compressed framebuffer in time. A linear framebuffer avoids them. [Details and workaround](docs/hdmi-4k120.md#still-open).
- 10-bit video in stock Chromium 159: HEVC plays in hardware, VP9 falls back to software, AV1 does not start. [Details](docs/browser-video.md#what-works-in-chromium).
- Unbinding a video decoder while a program has it open can crash the kernel.

## Kernel

Beryllium's branch is Linux 7.4 with Collabora's `rockchip-v7.4` work and Bill Sideris's configuration. It already has several fixes of mine, [listed here](docs/contributions.md). On top of commit `64565f88f070` I carry [21 patches](patches/7.4):

| Group | By | Purpose |
|---|---|---|
| NPU | Igor Paunovic, gregordinary, mine | Frequency scaling up to 1 GHz, thermal limits, several jobs per submission, recovery after a timeout |
| VP9 | mine | Two checks on the frame size |
| CPU clocks | mine | The `cpu-ring` module |

My [config](configs/rock5b-7.4.config) is the one of Beryllium's `linux 7.4.0-8` package with these changes:

| Option | Why |
|---|---|
| `CONFIG_ROCKCHIP_DW_DP` off | With it on, neither HDMI port comes up on this board ([report](https://github.com/beryllium-org/linux-beryllium/issues/13#issuecomment-8278786581)). I sent Beryllium a [board file fix](https://github.com/beryllium-org/linux-beryllium/pull/17) that lets it stay on |
| `CONFIG_VSI_IOMMU=y` | AV1 decoding without large contiguous buffers |
| `CONFIG_RTC_SYSTOHC=y` | The kernel keeps the clock chip on time |
| `CONFIG_ROCKCHIP_CPU_RING=m` | The `cpu-ring` module |
| `CONFIG_DEBUG_INFO_BTF=y` | Type information for BPF tools |

## Build the kernel

On Linux, on arm64 or with a cross compiler, and on a case-sensitive filesystem (on a Mac, use a Docker volume). I use GCC 16.1 and pahole 1.31. Without pahole, `olddefconfig` silently turns `CONFIG_DEBUG_INFO_BTF` off.

```bash
git clone https://github.com/dongioia/rock5bplus-rkvdec2.git
mkdir linux-rock5b && cd linux-rock5b && git init -q
git fetch --depth 1 https://github.com/beryllium-org/linux-beryllium.git 64565f88f0706820337c2e73f4c424c89935a0af
git checkout -b rock5b-7.4 FETCH_HEAD
git am ../rock5bplus-rkvdec2/patches/7.4/*.patch
cp ../rock5bplus-rkvdec2/configs/rock5b-7.4.config .config
export LOCALVERSION=   # keeps a "+" out of the release name
make ARCH=arm64 olddefconfig
make ARCH=arm64 -j$(nproc) Image modules rockchip/rk3588-rock-5b-plus.dtb
```

When cross-compiling, add `CROSS_COMPILE=aarch64-linux-gnu-` to each `make`. Then collect the files for the board:

```bash
D=$PWD/../kernel-7.4; mkdir -p $D/boot
make ARCH=arm64 INSTALL_MOD_STRIP="--strip-debug --keep-section=.BTF" INSTALL_MOD_PATH=$D/usr modules_install
cp arch/arm64/boot/Image arch/arm64/boot/dts/rockchip/rk3588-rock-5b-plus.dtb $D/boot/
tar -C $D -cf ../kernel-7.4.tar boot usr
```

Keep the `.BTF` section when you strip the modules. Without it some of them, the Ethernet driver included, do not load and the board comes up without a network. If you change a built-in option, rebuild all the modules too.

## Install and set up

1. Copy `kernel-7.4.tar` to the board and unpack it in an empty folder, never in `/`. Then follow step 4 of the [rk3588-npu kernel guide](https://github.com/dongioia/rk3588-npu/blob/main/docs/guide/kernel-build.md), which gives the kernel its own slot next to yours. Use `rel=7.4.0-rock5b` and the two files in `boot/`.
2. Run `sudo grub-mkconfig -o /boot/grub/grub.cfg`, restart and pick the new entry by hand in the GRUB menu. If it hangs, a power cycle brings back your old kernel. Do not use `grub-reboot` on Beryllium's image: GRUB cannot write to Btrfs, so the choice would never be cleared.
3. Check that `v4l2-ctl -d /dev/video0 --list-formats-out` lists `S264`, `S265` and `VP9F`.
4. Add the [kernel parameters](docs/setup-and-performance.md#kernel-command-line) to your GRUB entry and, if you want the fastest settings, install the [performance profile](docs/setup-and-performance.md#performance-profile).
5. Set up [Chromium or mpv](docs/browser-video.md) for hardware video.
6. When you trust the kernel, put the `--id` of its entry in `GRUB_DEFAULT` in `/etc/default/grub` and run `grub-mkconfig` again. Keep the old entry in the menu.

## Changelog

- **2027-01-01**: moved to Beryllium's current branch, 21 patches instead of 66. Hardware video checked again with Chromium 159. HDMI and VP9 fixes [sent to Beryllium](https://github.com/beryllium-org/linux-beryllium/pull/17). Boot firmware updated to [EDK2 v1.1.0.4](docs/setup-and-performance.md#boot-firmware). [Patches](patches/7.4), [config](configs/rock5b-7.4.config), [video](docs/browser-video.md).
- **2026-12-26**: kernel parameters, performance profile, start-up in 9.8 s instead of 36.6. [Board setup](docs/setup-and-performance.md).
- **2026-12-25**: Linux 7.4, 4K at 120 Hz, NPU at 1 GHz, `cpu-ring`. [HDMI](docs/hdmi-4k120.md).
- **2026-07-27**: Linux 7.2, GPU at 1 GHz. [GPU](docs/gpu-1ghz.md).
- **2026-07-14**: 10-bit VP9 in hardware, also in the browser. [Video](docs/browser-video.md).

The full history, back to February 2026, is in [docs/history.md](docs/history.md). The notes for the 7.1 and 7.2 kernels are in [docs/older-kernels.md](docs/older-kernels.md).

## Credits and license

This rests on the work of the kernel community, of Collabora's RK3588 team above all, and of Beryllium OS: [who did what](docs/credits.md). I used LLMs to find some of the bugs, to port some patches and to write some of mine, and I tested the result on my board.

Kernel patches keep their original licenses (GPL-2.0). Scripts and configs in this repository are MIT.
