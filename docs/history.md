# History

The full changelog. Old entries describe the state at their date. The [README](../README.md) describes the current one.

## 2027-01-01: on Beryllium's current branch

- 21 commits instead of 66, on commit `64565f88f070`. The [config](../configs/rock5b-7.4.config) now starts from Beryllium's package.
- Checked on the board against my previous kernel, with the same results: HDMI modes up to 4096x2160@120, reconnects, opening HDMI audio, every decoder, and GPU, CPU and NPU speed. The language model on the NPU gives the same text on nine prompts.
- The kernel now keeps the clock chip on time.
- Hardware video checked again with [stock Chromium 159](browser-video.md#what-works-in-chromium): 10-bit AV1 no longer starts.
- It is the default kernel on my board since the same day.
- Sent to Beryllium as [#17](https://github.com/beryllium-org/linux-beryllium/pull/17): HDMI on the ROCK 5B and 5B+ with `CONFIG_ROCKCHIP_DW_DP` on, 8K and portrait 4K VP9, and two RKVDEC fixes. The one for buffers left queued after a refused start is not in my 21 patches yet.
- The README was split into topic files.
- Until 31 December I carried 66 commits. The ones now missing are in Beryllium's branch, except a few that playback does not use: mainly the second RGA3 core and the fixes for unbinding the RKVDEC decoder while a program has it open. They are still in the [history of this repository](https://github.com/dongioia/rock5bplus-rkvdec2/tree/9c1934af/patches/7.4).

## 2026-12-26: Linux 7.4 is the default on my board

- New kernel parameters and a [performance profile](setup-and-performance.md#performance-profile), with the measurements behind them.
- The board starts in 9.8 seconds instead of 36.6, with the right date.

## 2026-12-25: Linux 7.4, 4K at 120 Hz, NPU at 1 GHz

- Rebased on Beryllium's `7.4` branch. The patches are in [`patches/7.4`](../patches/7.4) and the config in [`configs/rock5b-7.4.config`](../configs/rock5b-7.4.config).
- HDMI: 3840x2160@120 and 4096x2160@120 work.
- NPU: frequency scaling up to 1 GHz, thermal limits, recovery after a stuck job.
- CPU: the optional `cpu-ring` module takes the A76 cores from 2.17 to 2.26 GHz.
- Video: H.264, HEVC, VP8, AV1 and MPEG-2 give the same output as on my previous kernel. VP9 matches libvpx bit for bit on five clips: 8 and 10 bit, landscape and portrait.
- Video: unbinding an idle decoder no longer crashes the kernel. Unbinding a Hantro block while a program has it open still does.
- The Wi-Fi card could not join my 5 GHz network, on every kernel I tried. I first blamed the rtw8852b firmware. It was my router: a full restart on 30 December fixed it.

## 2026-07-27 — Rebased on 7.2, GPU at 1 GHz, HDMI RX audio, crypto engine, RGA3

Collabora froze `rockchip-v7.1` and moved to `v7.2-rc5`, so the tree follows them: `v7.2-rc5`
plus a squash of `rockchip-devel`, which brings HDMI 2.0 SCDC scrambling, HDMI 2.1 FRL, the
DisplayPort controller with audio and runtime PM, the reworked USBDP PHY and PCIe power
management. Dropped from the downstream set: the `frl-enable-gpios` devicetree work and the
rkvdec HEVC backend, both now in mainline.

The GPU reaches 1000 MHz through the SCMI clock, at the stock 850 mV and 58 C. Measured back
to back against the 850 MHz build with the same Mesa: glmark2 2217 to 2404, vkmark 3897 to
4279, roughly 8 to 10 per cent for a 17.6 per cent clock bump, since these tests are largely
memory bound. Three out-of-tree series were added: HDMI RX audio
capture as an ALSA card, the RK3588 crypto engine with ten algorithms, and RGA3 multi-core so
both RGA3 cores sit behind one video device. VP9 is unchanged at 224/305 on fluster, measured
with the RGA3 `v4l2-mem2mem` core change applied.

An independent review of the stack turned up four real defects, all fixed here: the VP9 segment
map had no bound so a frame above 8K made the hardware write past a fixed 512 KiB allocation;
`rkvdec_remove()` left `/dev/videoN` open while the IOMMU domain was freed; `hdmi_codec_startup()`
never undid `audio_startup()` on its error paths; and the RGA3 series forgot to export
`v4l2_m2m_set_max_parallel_jobs`, so the module did not link. The same review showed that the
`dw_dp` no-op `sync_state` patch carried here could not do what it claimed, which dmesg on the
board confirmed, so it was reverted.

Two earlier conclusions turned out to be wrong and are retracted. The Radxa BL31 does honour
SCMI `set_rate` for the GPU: July's "per-board firmware" reading came from testing without the
panthor patches. And `rockchip-rk3588-gpu-opp-voltage-fix.dtso` is not needed for 1 GHz, since
1000 MHz runs at the stock 850 mV with no overlay loaded.

## 2026-07-14 — VP9 portrait stride fix (every YouTube Short) folded into Beryllium

Portrait VP9 decoded to full-frame corruption on the VDPU381 backend: clean keyframe, then every inter frame decayed to garbage. [@sky-rk3588](https://github.com/sky-rk3588) root-caused it. `get_mv_base_addr()` and `config_ref_registers()` took the luma pitch from the bitstream display width, while the buffers use the coded/aligned stride (`bytesperline`). The two match for 16-multiple widths (all landscape), so it only bit portrait content at 1080/2160 wide, i.e. every YouTube Short. The fix uses `bytesperline` for the MV/ref pitch and aligns `bytesperline` to 64 in `rkvdec_fill_decoded_pixfmt()`. Tested here on the Rock 5B+ (same VDPU381 base backend) by hot-swapping the built module and comparing hardware output to libvpx frame-by-frame: portrait VP9 8-bit byte-identical (was full corruption), 10-bit/profile-2 clean at 64.4 dB, landscape unchanged, and an H264 portrait clip byte-identical as a 64-align smoke test. Folded into Beryllium as [linux-beryllium#8](https://github.com/beryllium-org/linux-beryllium/pull/8) on top of the profile-2 patch. Discussion: [minimyth2#73](https://github.com/warpme/minimyth2/issues/73).

## 2026-07-14 — 10-bit VP9 hardware decode in the browser (NV15) — experimental build

10-bit VP9 (Profile 2) now decodes in hardware *in the browser* on RK3588, published as an experimental [Chromium 150 + NV15 build](https://github.com/dongioia/rock5bplus-rkvdec2/releases/tag/chromium-150.0.7871.114-nv15-10bit). This closes the last gap from the entry below — stock Chromium had no `NV15` fourcc, so 10-bit VP9 fell back to software in the browser. The build is stock ArchLinuxARM Chromium 150.0.7871.114 + [@sky-rk3588](https://github.com/sky-rk3588) (Igor Paunovic)'s NV15 end-to-end patch (27 files across media / viz / mojo / ui) + a small ANGLE `dma_buf_utils` hunk needed on GL-Ganesh / ANGLE boards like the Rock 5B+, so ANGLE imports NV15 instead of hitting "Unknown dma_buf format" and going green. Validated on Rock 5B+ (kernel `7.1.0-beryllium-vp9p2+`): 10-bit VP9 Profile 2 decodes on the rkvdec (chrome holds `/dev/video0` through playback), clean picture, zero GPU crashes, no software fallback, same CPU cost as the 8-bit path. It needs the VP9 Profile 2 kernel to expose NV15 — that patch isn't in a Beryllium release yet (the kernel PRs are still pending), so build the kernel from this repo in the meantime; it's also attached to the release as `vp9-profile2-kernel-rkvdec.patch`. Built on [@amazingfate](https://github.com/amazingfate) (Jianfeng Liu)'s upstream Chromium V4L2 stateless-init fixes. Discussion and patches: [minimyth2#73](https://github.com/warpme/minimyth2/issues/73).

## 2026-07-12 — VP9 Profile 2 (10-bit) hardware decode on VDPU381

The RKVDEC2 VDPU381 VP9 backend gained Profile 2 (10-bit) support from a patch by [@sky-rk3588](https://github.com/sky-rk3588), which I reviewed and validated on Rock 5B+. It raises the VP9 profile control to Profile 2, adds an `NV15` 10-bit decoded format selected from the frame `bit_depth` (mirroring the HEVC Main10 path), takes the output stride from the buffer `bytesperline`, and defaults `image_fmt` to 8-bit for VP9 so an 8-bit stream never triggers a mid-stream capture-format reset (which otherwise breaks Chromium's zero-copy import). Result on Rock 5B+: 10-bit VP9 decodes in hardware via `v4l2slvp9dec` and `mpv --hwdec=v4l2request` (byte-clean vs libvpx, no IOMMU faults), with 8-bit unchanged and 8-bit Chromium still clean. In-browser 10-bit is still limited by Chromium not knowing the `NV15` fourcc (an upstream gap); GStreamer and mpv handle it today. The patch is headed for linux-media.

## 2026-07-12 — VP9 Mali green artifact root-caused to Chromium 150 (ANGLE); browser guide rewritten

Isolated what actually fixed the long-standing VP9 green artifact on Mali Valhall. It was **not** the Skia `GrYUVtoRGBEffect` shader (byte-identical across the fix) and **not** resolution-gated — the ">2048px" framing was a conflation with the separate kernel VDPU381 2K+ *decode* bug. Decisive isolation: two Chromium 149 builds green VP9 at 720p **and** 1440p on the current Mesa 26.1.3 / kernel 7.1, while stock Chromium 150 is clean on the same stack, so the fix rode in with the ANGLE roll that shipped in 150. The defect is a chroma (UV) half-resolution plane-offset miscalculation in ANGLE's YUV texture path (sibling commit `210ffede`, "Scale UV plane offsets for YUV textures") — which is why it was resolution-independent and VP9-specific (AV1 was clean throughout). Consequence: **stock ArchLinuxARM Chromium 150 plays VP9 / H.264 / HEVC / AV1 in hardware with a clean picture, no custom build and no LibYUV bypass** — the custom 147 build is now obsolete for VP9. The flag that gates HW decode is `AcceleratedVideoDecoder`; the older `AcceleratedVideoDecodeLinuxV4L2` no longer exists in 150 and is silently ignored. VP9 Profile 2 (10-bit) still falls back to software *in Chromium* (which lacks the `NV15` fourcc); the kernel itself now decodes it in hardware for GStreamer/mpv (see the 10-bit changelog entry above). The browser section above was rewritten around the stock-150 setup.

## 2026-06-28 — Linux 7.1 `beryllium-complete` kernel

Clean rebuild on Collabora's pinned `rockchip-v7.1` (7.1.0 final) for maximal RK3588 hardware support. New since the 7.1-rc2 stack: `CONFIG_VSI_IOMMU=y` binds the AV1 VPU IOMMU (`fdc70000` → IOMMU group 3) so AV1 decode allocates via IOVA scatter-gather instead of CMA — validated `CmaFree` flat (0 cma warnings) under sustained `v4l2slav1dec`, fixing the CMA exhaustion that froze the board under zero-copy AV1. Rocket NPU enabled (`/dev/accel/accel0`). Max-HW config adds HDMI CEC, USB-C DP PHY, UFS, SARADC, SPI-NOR, SAI, camera interface, ftrace + V4L2 tracepoints. The downstream chewitt VP9 / PM-reset stack was dropped — the base refactored RKVDEC2 into per-variant files and supersedes it. Deployed version-isolated as `7.1.0-beryllium+` (`scripts/deploy-kernel-tagged.sh`); boots with eth/HDMI up, 0 BTF failures, modules isolated with no cross-version mixing. The AV1 IOMMU enable is queued for mainline 7.2-rc1 (Benjamin Gaignard); this validates it on 7.1.

## 2026-05-20 — PHASE 2j-D Mali Valhall EGL dmabuf diagnosis

mpv `--hwdec=vaapi` zero-copy + libva-v4l2-request via Mali Valhall EGL dmabuf import paints solid blue across the entire mpv window despite `/dev/video0` being open and the kernel decode completing — Mesa panthor does not refresh the imported texture between frames for my linear NV12 V4L2 CAPTURE exports. Verified across multiple grim snapshots (3/3 RGB(0,13,128) variance 0). Chromium `use_vaapi=true` rebuild parked indefinitely — same display path, same broken visual. CPU readback paths (`vaapi-copy`, `v4l2request-copy`) stay pixel-correct. Driver commits `c9fec0d`, `4b94a2d`, `ed4bc90` pushed to `dongioia/libva-v4l2-request rk3588-vp9`.

## 2026-05-19 — libva-v4l2-request VP9 pixel-perfect

Forked Bootlin's tree as `dongioia/libva-v4l2-request rk3588-vp9`. Ported the FFmpeg `vpx_rac` range coder + VP9 compressed-header parser, then gated `interp_filter` prob reads on `FILTER_SWITCHABLE` per VP9 spec § 6.3.10 (commit `3dab4cc`). Result: VP9 Profile 0 1080p decodes pixel-identical to libvpx across 3000 frames (framemd5 verified). `mpv --hwdec=vaapi-copy` runs at 56% CPU vs 113% software on the same clip.

## 2026-05-18 — VP9 VDPU381 reset cleanup accepted to stable

`media: rkvdec: fix PM runtime teardown ordering in remove` (Jonas Karlman, v2 with `Cc: <stable@vger.kernel.org>`) [accepted to stable on lore.kernel.org](https://lore.kernel.org/all/?q=20260518145414.64514-1-pavone.lawyer@gmail.com). Removes the SError panic seen on VDPU381 under heavy chromium VP9 submission, and incidentally removes the green-chroma motion-block artifact on RKVDEC2. Beryllium-org `linux-beryllium` PR #4 reconstructed on `7.1-rc2` with this patch and the chewitt VP9 + AV1 + HDMI series.

## 2026-05-16 — Chromium ImageProcessor AR24 picker + skip-GL-rk3588 patches

Internal rebuild on top of `-3`: filter `renderable_fourccs` to AR24 when `kForceLibYUV` is set (`video_decoder_pipeline.cc`), and skip the GL ImageProcessor backend on rk3588 board-DT probe (`image_processor_factory.cc`). HW V4L2 decode confirmed on the new 7.1-rc1 / 7.1-rc2 kernel via `chrome://media-internals`. Binary `bd0a9526…` deployed locally for testing; the publicly released package on the [release page](https://github.com/dongioia/rock5bplus-rkvdec2/releases) is still `-3`.

## 2026-05-11 — Chromium 147.0.7727.116-3 release

Pacman package with a board-aware LibYUV bypass and a slightly larger surface pool cap published as [v147.0.7727.116-3](https://github.com/dongioia/rock5bplus-rkvdec2/releases/tag/v147.0.7727.116-3).

## 2026-05-10 — Chromium 147.0.7727.116-2 release

Pacman package with VP9 LibYUV bypass default-ON published on the [release page](https://github.com/dongioia/rock5bplus-rkvdec2/releases/tag/v147.0.7727.116-2). Announced on [warpme/minimyth2#73](https://github.com/warpme/minimyth2/issues/73#issuecomment-4414864582) (Piotr Oniszczuk, JFLim1 — OPi5+ Mali-G610). The previous ANGLE root-cause hypothesis is formally falsified.

## 2026-05-09 — VP9 Mali Valhall fix shipped

`kForceLibYUV` flipped default-ON in the binary; sway launcher activated via `~/.config/chromium-flags.conf`. Upstream bug [503755157](https://issues.chromium.org/issues/503755157) updated.

## 2026-05-08 — Skia YUVA Ganesh GL bisected

Eight-layer bisect (kernel rkvdec → V4L2VideoDecoder → EGL DMABUF binding × 3 styles → standalone Mesa GLES2 C test → SkYUVColorSpace sweep → LibYUV bypass) localized the VP9 ≥1440p artifact to the `GrYUVtoRGBEffect` fragment shader Skia emits for `kY_UV` two-sampler R8/RG8 sources on Mali Valhall + Mesa Panfrost. Not kernel, not V4L2, not EGL attribs, not Mesa, not the YUV→RGB matrix.

## 2026-04-27 — Chromium 147.0.7727.116-1 clean rebuild

Ungoogled-chromium 147 from upstream PKGBUILD plus my RK3588 mods (NV12 forced renderable in `gpu_mojo_media_client_linux.cc`). Pacman package + binary published as [v147.0.7727.116-1](https://github.com/dongioia/rock5bplus-rkvdec2/releases/tag/v147.0.7727.116-1). Issue [ungoogled-chromium-archlinux#330](https://github.com/ungoogled-software/ungoogled-chromium-archlinux/issues/330) opened. Firefox/LibreWolf/WebKitGTK paths to HW decode all ruled out (rockchip-vaapi+MPP, mpp-dkms, V4L2 stateless missing).

## 2026-04-25 — Linux 7.0 final stable (panthor 1.8)

Rebuilt 7.0.y stack (`#6 SMP PREEMPT Sat Apr 25 10:12:45 UTC 2026`). Panthor 1.8.0 driver replaces 1.7.0 — the rc3→final MCU regression seen on 2026-04-20 is gone, MCU boots clean, no `tick_work`/`queue_run_job` warnings, no page faults at AS0. Kernel `7.0.0+` is now the default GRUB entry; rc3-custom kept as fallback boot option.

## 2026-04-21 — GPU overclock disabled (kernel panic on current stack)

`gpu-overclock.service` (1188 MHz GPLL via CRU mux bypass, 1050 mV) became unstable after the 2026-04-20 pacman update (Mesa 26.0.4→26.0.5, vulkan-panfrost 26.0.5, xorg-server 21.1.22). Symptom on every kernel tried (6.19.1-bredos, 7.0.0-rc3+, 7.0 final): `panthor fb000000.gpu: Failed to boot MCU (status=fatal)` + unhandled page faults at AS0 within ~40 s, MCU unrecoverable. Investigations that did not help: downgrade Mesa/vulkan-panfrost back to 26.0.4, downgrade `linux-firmware{,-other,-whence}` (md5 of MCU FW identical between 20260309 and 20260410), restore the FIT image (EDK2/BL31/OP-TEE) via SD recovery. Service disabled, GPU back to stock OPP. Re-enable only after voltage curve / CRU mux sequence revisit.

## 2026-04-20 — Linux 7.0 final initial build

First rebase of 128 commits onto v7.0 (HDMI QP v4, Frattaroli color-format, Reichel USBDP+DP+PCIe suspend, Pueschel RGA3, Casanova V4L2 stateless tracing, Riesch RK3588 vicap, Cawston Rocket NPU, Beryllium defconfig, VP9 with altref + IOMMU fault fix). Kernel `7.0.0+` deploys clean (51 MB Image, 3538 modules, 6/6 V4L2 devices, HDMI 4K@60Hz). At this point panthor 1.7.0 was hitting MCU fatal vs rc3 — fixed by the panthor 1.8 rebuild on 04-25.

## 2026-04-07 — VP9 VDPU381 fixed + zero-copy HW decode in Chromium

Root cause of the VP9 kernel crash was a **stale `.o`** — the source file was missing from the kernel tree while the Makefile referenced it, so an old object compiled against different headers was linked. Fix: source files added to the tree, clean rebuild. Same day: first working V4L2 zero-copy hardware decode in Chromium on RK3588 mainline (148-canary). Earlier EXPBUF "discovery" was actually a wrong ioctl number (`0xc014560d` vs `0xc0405610`) — EXPBUF was always supported, the Mesa NV12 GBM detour was unnecessary.

## 2026-04-05 — Kernel 7.0-rc3 perf optimization

`KCFLAGS='-march=armv8.2-a+crypto+fp16+dotprod+rcpc -mtune=cortex-a76'`, `schedutil` default, THP madvise, ZRAM LZ4, ZSWAP, sched-ext + BTF, ARM64 errata trimmed 31→9. Measured: +18.8% SHA256, +17.3% AES, +6.1% memcpy. Branch [`7.0.y`](https://github.com/beryllium-org/linux-beryllium/tree/7.0.y).

<details>
<summary>Older history (7.0-rc1, 6.19.1, 6.19-rc8)</summary>

- **2026-03-10 — Linux 7.0-rc3**: HDMI 2.0 patches updated to v4 series (Ciocaltea), GPU OPP fix added.
- **2026-02-28 — Linux 7.0-rc1**: 18 of 25 patches from the 6.19.1 build went upstream — only VP9 + HPD events still custom. VP9 source needed register field renames (`reg009.dec_mode` → `reg009_dec_mode.dec_mode`, etc.) and per-field block-gating writes to match the upstream RKVDEC2 merge.
- **2026-02-17 — Linux 6.19.1 stable**: rebased + 10 patches added (AV1 CDEF/tx-mode/tile-info, VOP2 mode_valid + ratelimited log, RKVDEC stack fixes, VPU power-domain regulators, HDMI VSI/SPD InfoFrames).
- **2026-02-13 — Linux 6.19-rc8**: initial release — RKVDEC2/VDPU381 v9, HDMI 2.0 scrambling, VP9, NPU config, audio setup, browser guide.

</details>
