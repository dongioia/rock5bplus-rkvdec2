# 4K at 120 Hz

Three patches of mine make 4K at 120 Hz work on the ROCK 5B+. They are in Beryllium's `7.4` branch since 25 December 2026 ([#14](https://github.com/beryllium-org/linux-beryllium/pull/14)). HDMI 2.0 scrambling and HDMI 2.1 FRL themselves are the work of Cristian Ciocaltea at Collabora.

Without these patches, sway on my LG C1 could not switch to 3840x2160@120. The kernel log filled with `POST_BUF_EMPTY` errors, and `FRL LTS:3 timed out` came a few seconds later. Everything up to 4K60 worked.

The encoder driver configured the HDMI PHY while it was only checking a mode, and cached the result. sway tests a mode before it sets it, so at the real mode set the driver found nothing to do and kept its old "not FRL" flag. The board's FRL switch stayed off and the display controller's bus clock stayed at 500 MHz instead of 750.

Now the check only checks, and the PHY is set up at the mode set. 3840x2160@120 and 4096x2160@120 lock at 10 Gbps on 4 lanes, also after turning the screen off and on, after a reconnect, and while a short, silent audio stream was playing. I tested one board and one TV, on the first HDMI port.

Cristian Ciocaltea posted the [first upstream version of the 4K120 support](https://lore.kernel.org/all/20261223-hdmi21-frl-v1-0-ec4c74878c2e@collabora.com/) on 23 December. It still sets up the PHY from the check, and the kernel's automatic review [pointed at the same early return](https://lore.kernel.org/all/sashiko-outbox-286167@kernel.org/). On 26 December I [described the failure and my fix](https://lore.kernel.org/all/20261226080411.59917-1-pavone.lawyer@gmail.com/) in that thread and posted the [small PHY driver patch](https://lore.kernel.org/all/20261226080434.59946-1-pavone.lawyer@gmail.com/) it needs. On 31 December Cristian [answered](https://lore.kernel.org/all/2463a2ef-f736-4614-a3cb-ae7a898a5a2a@collabora.com/) that he will handle this inside his series, and that the PHY patch looks good to him. His formal review and test will follow once he has integrated the changes.

## Still open

Since 30 December, when I updated Mesa from 26.1.3 to 26.3.3 and wlroots from 0.20.2 to 0.20.3, `POST_BUF_EMPTY` errors are back at 4K120 while the desktop redraws quickly. The link stays locked. With a still desktop there are none, and there are none at 4K60 or at 2560x1440@120. The kernel had not changed, so I suspect the update. My current kernel does the same, and so does Beryllium's 7.4.0-8 package once its DisplayPort driver is kept off the device (with it, there is no HDMI at all). I haven't tested that yet.
