# Upstream and Beryllium contributions

The BredOS project transitioned to Beryllium OS during 2026; the upstream tracker moved from `BredOS/sbc-pkgbuilds` to `beryllium-org/sbc-pkgbuilds`. The early contributions below pre-date the transition and keep their original BredOS URLs; later items target the Beryllium organisation directly.

| # | Type | Target | Description | Link |
|---|---|---|---|---|
| 1 | PR | sbc-pkgbuilds (BredOS) | `DEBUG_PREEMPT=n` + `PREEMPT_DYNAMIC=n` (~9% MT) | [#16](https://github.com/BredOS/sbc-pkgbuilds/pull/16) |
| 2 | PR | sbc-pkgbuilds (BredOS) | Cleanup: 4 orphaned files | [#17](https://github.com/BredOS/sbc-pkgbuilds/pull/17) |
| 3 | Issue | sbc-pkgbuilds (BredOS) | Kernel 7.0 patch triage | [#18](https://github.com/BredOS/sbc-pkgbuilds/issues/18) |
| 4 | Issue | sbc-pkgbuilds (BredOS) | VOP2 `POST_BUF_EMPTY` IRQ fix | [#19](https://github.com/BredOS/sbc-pkgbuilds/issues/19) |
| 5 | Comment | sbc-pkgbuilds (BredOS) | `dtbs_install` missing `ARCH=arm64` on x86 host | [#8](https://github.com/BredOS/sbc-pkgbuilds/issues/8) |
| 6 | PR | linux-beryllium (Beryllium) | 7.1-rc2 VP9 stack + PM runtime fix | [#4](https://github.com/beryllium-org/linux-beryllium/pull/4) |
| 7 | PR | sbc-pkgbuilds (Beryllium) | `linux-beryllium-rockchip` 7.1.0rc2-2 bump (closed; superseded by the 7.2 package branch) | [#3](https://github.com/beryllium-org/sbc-pkgbuilds/pull/3) |
| 8 | Patch | LKML (linux-media) | `media: rkvdec: fix PM runtime teardown ordering in remove` (Jonas Karlman, Pavone Tested-by) | [lore.kernel.org thread](https://lore.kernel.org/all/?q=20260518145414.64514-1-pavone.lawyer@gmail.com) |
| 9 | PR | linux-beryllium (Beryllium) | `arm64: rk3588: raise the GPU ceiling to 1 GHz through the SCMI clock` (Jonas Karlman's RFC series, rebased and measured here) | [#10](https://github.com/beryllium-org/linux-beryllium/pull/10) |
| 10 | Package | sbc-pkgbuilds fork | `linux-beryllium-mainline` 7.2.0rc5 with the full RK3588 stack | [branch](https://github.com/dongioia/sbc-pkgbuilds/tree/linux-beryllium-mainline-7.2) |
| 11 | Patch | LKML (sound) | `ALSA: pcm_drm_eld: rate-limit ELD parsing errors` (accepted by Takashi Iwai) | [lore.kernel.org thread](https://lore.kernel.org/all/?q=ALSA%3A+pcm_drm_eld%3A+rate-limit) |
| 12 | PR | muffin (upstream) | Multi-GPU primary selection via udev tag | [linuxmint/muffin#811](https://github.com/linuxmint/muffin/pull/811) |
| 13 | Issue | muffin (upstream) | Multi-GPU RK3588 (Mali-C510 + Mali-G610) bug analysis | [linuxmint/muffin#812](https://github.com/linuxmint/muffin/issues/812) |
| 14 | PR | linux-beryllium (Beryllium) | `drm/rockchip: fix 4K at 120 Hz on HDMI` for 7.4 (merged 25 December 2026) | [#14](https://github.com/beryllium-org/linux-beryllium/pull/14) |
| 15 | PR | linux-beryllium (Beryllium) | Thirteen media, IOMMU, MMC and build fixes for 7.4, eleven of them already in mainline (merged 25 December 2026) | [#15](https://github.com/beryllium-org/linux-beryllium/pull/15) |
| 16 | PR | linux-beryllium (Beryllium) | `media: rkvdec: add 10-bit VP9 on VDPU381` for 7.4, five patches, two of them by Igor Paunovic (merged on 27 December) | [#16](https://github.com/beryllium-org/linux-beryllium/pull/16) |
| 17 | Patch | LKML (linux-phy) | `phy: rockchip: samsung-hdptx: Validate against the requested HDMI mode` (posted 26 December 2026) | [lore.kernel.org thread](https://lore.kernel.org/all/20261226080434.59946-1-pavone.lawyer@gmail.com/) |
| 18 | Review | LKML (dri-devel) | HDMI 2.1 FRL series: why 4K at 120 Hz did not start on my board, which Cristian [will fix in the series](https://lore.kernel.org/all/2463a2ef-f736-4614-a3cb-ae7a898a5a2a@collabora.com/), and a comparison missing from the connector check. He [answered](https://lore.kernel.org/all/c8fa0d43-fdb1-4745-bf2f-952105a427ae@collabora.com/) that a reconnect already covers the case I described there | [16/27](https://lore.kernel.org/all/20261226080411.59917-1-pavone.lawyer@gmail.com/), [06/27](https://lore.kernel.org/all/20261226080445.59967-1-pavone.lawyer@gmail.com/) |
| 19 | Review | LKML (linux-media) | Four problems in the VP9 VDPU381 patch, and a board freeze when RGA is unbound while streaming | [VP9 3/4](https://lore.kernel.org/all/20261226080458.59986-1-pavone.lawyer@gmail.com/), [RGA 14/17](https://lore.kernel.org/all/20261226080509.60007-1-pavone.lawyer@gmail.com/) |
| 20 | PR | linux-beryllium (Beryllium) | HDMI output on the ROCK 5B and 5B+ with the DisplayPort driver on, 8K and portrait 4K VP9, and two RKVDEC fixes for 7.4, four patches (opened 1 January 2027) | [#17](https://github.com/beryllium-org/linux-beryllium/pull/17) |
| 21 | Report | LKML (dri-devel) | HDMI 2.1 FRL series: `POST_BUF_EMPTY` at 4K120 with AFBC framebuffers, with a test program (posted 1 January 2027, no answer yet) | [lore.kernel.org thread](https://lore.kernel.org/all/20270101173542.32845-1-pavone.lawyer@gmail.com/) |

The BredOS issue pages (3, 4 and 5) are no longer online.
