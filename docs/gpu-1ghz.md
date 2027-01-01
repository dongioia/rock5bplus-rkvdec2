# GPU at 1 GHz (SCMI clock)

The Mali-G610 sits at 850 MHz on a mainline devicetree and reaches 1000 MHz here. The
difference is which clock drives it.

Mainline wires the GPU `core` clock to `&cru CLK_GPU`, whose parent is NPLL, and NPLL stops
at 850 MHz. The SoC also exposes the same clock through SCMI, and there TF-A switches to the
PVTPLL above 300 MHz, which does reach 1 GHz. Moving `core` onto the SCMI clock is not enough
on its own: the old CRU clock still gates the Mali, so panthor has to claim it as a `bus`
clock. Without that the gate stays closed and the first `gpu_read()` stalls the AXI bus with
no timeout, which hangs the board at probe with no printk at all.

Four commits of [Jonas Karlman's RFC series](https://github.com/Kwiboo/linux-rockchip/tree/next-20260619-rk35xx-scmi-gpu-clk)
do this: the binding gains a fourth clock name, panthor learns the bus clock and enables it
before the core clock, `panthor_devfreq_config_clks()` skips `clk_set_rate` while the device
is runtime suspended (writing an SCMI rate with PD_GPU down raises an SError), and the
devicetree rewires the node. Beryllium's `7.4` branch already runs the GPU at 1 GHz. For 7.1 and 7.2 they are in the
`7.2-beryllium` branch and in [linux-beryllium#10](https://github.com/beryllium-org/linux-beryllium/pull/10).

Measured on a Rock 5B+ with Linux 7.2. Both columns were taken back to back in one session, with Mesa
26.1.3 and `--off-screen` on Wayland.

| | 850 MHz (CRU/NPLL) | 1000 MHz (SCMI) |
|---|---|---|
| clock under sustained load | 850 MHz | 1000 MHz |
| glmark2 full suite | 2217 | 2404 |
| vkmark full suite | 3897 | 4279 |
| `[build] use-vbo=true` | 3521 FPS | 3786 FPS |
| `[terrain]` | 123 FPS | 138 FPS |
| temperature | — | 58 C, no throttling |
| GPU voltage | — | 850 mV, the stock OPP value |

**On 7.2 use `simple_ondemand`, not `performance`.** (On 7.4 `performance` works if the GPU is kept active first, as the [performance profile](setup-and-performance.md#performance-profile) does.) Panthor's devfreq is event driven with an empty
`polling_interval`, so `performance` never re-evaluates the target and the clock sits at
whatever resume left it, which is the 200 MHz SCMI minimum. Measuring with `performance` is
how you convince yourself the SCMI wiring made things three times slower.

```bash
# persistent, and it has to be tmpfiles: a udev rule loses to systemd-tmpfiles, which runs later
printf 'w- /sys/class/devfreq/fb000000.gpu/governor - - - - simple_ondemand\n' \
  | sudo tee /etc/tmpfiles.d/panthor-devfreq.conf
sudo systemd-tmpfiles --create /etc/tmpfiles.d/panthor-devfreq.conf
```

**The devicetree half must never ship alone.** A DTB carrying the four-clock GPU node on a
kernel whose panthor does not claim the bus clock hangs at probe, and the binding cannot catch
it because the `rockchip,rk3588-mali` branch still allows three clocks. Deploy the DTB and the
kernel together, per version.

**Above 1 GHz is not a kernel problem.** `echo 1200000000 > max_freq` is clamped back to
1000000000 by devfreq, and `scmi_clk_gpu/clk_max_rate` reads 1000000063. Higher OPPs do not
help because `clk_round_rate()` clamps them. Going past 1 GHz means changing TF-A/BL31.

The 1188 MHz overclock I used until April 2026 wrote the clock register directly and crashed the GPU's
firmware processor within about 40 seconds. Do not use it.
