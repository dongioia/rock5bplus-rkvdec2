# 4K at 120 Hz

Three patches of mine make 4K at 120 Hz work on the ROCK 5B+. They are in Beryllium's `7.4` branch since 25 December 2026 ([#14](https://github.com/beryllium-org/linux-beryllium/pull/14)). HDMI 2.0 scrambling and HDMI 2.1 FRL themselves are the work of Cristian Ciocaltea at Collabora.

Without these patches, sway on my LG C1 could not switch to 3840x2160@120. The kernel log filled with `POST_BUF_EMPTY` errors, and `FRL LTS:3 timed out` came a few seconds later. Everything up to 4K60 worked.

The encoder driver configured the HDMI PHY while it was only checking a mode, and cached the result. sway tests a mode before it sets it, so at the real mode set the driver found nothing to do and kept its old "not FRL" flag. The board's FRL switch stayed off and the display controller's bus clock stayed at 500 MHz instead of 750.

Now the check only checks, and the PHY is set up at the mode set. 3840x2160@120 and 4096x2160@120 lock at 10 Gbps on 4 lanes, also after turning the screen off and on, after a reconnect, and while a short, silent audio stream was playing. I tested one board and one TV, on the first HDMI port.

Cristian Ciocaltea posted the [first upstream version of the 4K120 support](https://lore.kernel.org/all/20261223-hdmi21-frl-v1-0-ec4c74878c2e@collabora.com/) on 23 December. It still sets up the PHY from the check, and the kernel's automatic review [pointed at the same early return](https://lore.kernel.org/all/sashiko-outbox-286167@kernel.org/). On 26 December I [described the failure and my fix](https://lore.kernel.org/all/20261226080411.59917-1-pavone.lawyer@gmail.com/) in that thread and posted the [small PHY driver patch](https://lore.kernel.org/all/20261226080434.59946-1-pavone.lawyer@gmail.com/) it needs. On 31 December Cristian [answered](https://lore.kernel.org/all/2463a2ef-f736-4614-a3cb-ae7a898a5a2a@collabora.com/) that he will handle this inside his series, and that the PHY patch looks good to him. His formal review and test will follow once he has integrated the changes.

## Still open

At 4K120 the kernel still logs `POST_BUF_EMPTY` errors while the desktop redraws. Each one means the display controller ran out of picture data. The link stays locked. With a still desktop there are none, and I found none at 4K100, 4K60 or 2560x1440@120.

The trigger is the compressed framebuffer. sway draws into an AFBC buffer (16x16 blocks, YTR, sparse, modifier `0x800000000000051`). At 4K120 the display controller can't always read it in time while something else is also using the memory. I ran the same scenes with a compressed and with a linear buffer on 1 January 2027, same kernel, same TV, display bus clock at 750 MHz. Errors per second:

| Scene at 3840x2160@120 | Compressed | Linear |
|---|---|---|
| Window redrawing over the wallpaper | 10,718 | 0 |
| Still picture of random noise | 0 | 0 |
| Same picture, four CPU threads copying memory | 109,852 | 0 |

An earlier round in the order compressed, linear, compressed gave the same pattern in all three scenes. sway is not the cause: [a small test program](../scripts/vop2-afbc-underrun.c) shows it without any compositor. It puts a still picture of random noise on the screen and copies memory on the CPU:

| Mode | Buffer | Copying threads | Error interrupts per frame |
|---|---|---|---|
| 3840x2160@120 | compressed | 1 | 0 |
| 3840x2160@120 | compressed | 2 | 180 to 420 |
| 3840x2160@120 | compressed | 4 | 911 to 930 |
| 3840x2160@120 | linear | 4 | 0 |
| 3840x2160@100 | compressed | 4 | 0 |
| 3840x2160@60 | compressed | 4 | 0 |
| 2560x1440@120 | compressed | 4 | 0 |

All these runs copy about 10 GB/s, so the number of threads copying at once seems to matter more than the amount of data.

The sway runs point the same way: in that earlier round, with the window redrawing, memory reads were 1.8 GB/s with the compressed buffer and 4.7 GB/s with the linear one. I also tried a higher priority for the display on the memory bus, a cluster frame reset bit that only Rockchip's driver sets, and a memory access bit that Rockchip uses on the RK3576. None of them gets rid of the errors: 870 to 923 per frame with four threads, against 911 to 930 without. I don't know which part of the display controller is the limit. I searched the kernel lists, Collabora's trees, Rockchip's sources and several forums and found nobody describing this case. The fixes posted there are for the 500 MHz clock, which is already solved here, and for two large layers on one memory port. I [reported it on the kernel lists](https://lore.kernel.org/all/20270101173542.32845-1-pavone.lawyer@gmail.com/) on 1 January 2027 and asked Rockchip whether this is a known limit.

I first blamed the Mesa and wlroots updates of 30 December. Going by their sources, old and new versions choose the same buffer format, so that was probably wrong. I can't explain why my test of 25 December showed no errors.

The workaround is a linear buffer. Start sway with this variable set:

```bash
WLR_DRM_NO_MODIFIERS=1 sway
```

The display then reads about 4 GB/s from memory all the time at 4K120, whatever is on the screen. I don't use it at 1440p, where there is nothing to fix.

To count the errors, read the `vop` line in `/proc/interrupts` and subtract the vblank interrupts: one per frame, but only while a program waits for them. The test program takes care of this. The kernel log prints only a few of them and drops the rest.
