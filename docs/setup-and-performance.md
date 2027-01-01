# Board setup and performance

Boot firmware, kernel parameters, the performance profile and the CPU clock module, with the measurements behind them. Back to the [README](../README.md).

## Boot firmware

The board boots from a microSD card with Beryllium's [EDK2 v1.1.0.4](https://github.com/beryllium-org/edk2-rk3588/releases/tag/v1.1.0.4), written on 1 January 2027. It replaced BredOS v1.1.1 of January 2026, which is the older of the two despite the higher number. The reason to move was its newer TF-A, which has the firmware fix for CVE-2025-10263 on the Cortex-A76 cores.

I kept the memory initialisation of the old image (v1.18). The new image comes with v1.24, and [another RK3588 board with LPDDR5](https://github.com/edk2-porting/edk2-rk3588/issues/308) reads memory about 30% slower with it. I have not tried v1.24 here. That code sits in sectors 64 to 2047 of the card, together with a first-stage loader that is identical in both images, so I wrote the new image from sector 2048 on and left those sectors alone.

The firmware starts at sector 64, before the first partition. To back it up, copy the first 9 MiB of the card; a copy of partition 1 is not enough. Have a card reader and another computer at hand before you write anything.

The new firmware reports the clocks it measures, not the nominal ones: about 1.06 GHz for the GPU at its 1 GHz setting and 2.27 GHz for the A76 cores. The real speed has not changed. Any script that compares a clock with an exact number needs a tolerance, and the NPU needs patch 0021 of [the 7.4 series](../patches/7.4) to go above 200 MHz.

## Kernel command line

My 7.4 entry in GRUB passes these parameters, after `root=` and `rootflags=`:

```
rootwait console=ttyS2,1500000n8 console=tty1 video=HDMI-A-1:2560x1440@120 cma=512M panic=10 cpuidle.governor=teo modules_load=cpu-ring cpu_ring.stages=1 rock5b.profile=performance
```

- **`console=ttyS2,1500000n8 console=tty1`**: kernel messages on the 1.5 Mbaud serial port and on the HDMI console. The `console=both` you may find in older entries does nothing, no console has that name.
- **`video=HDMI-A-1:2560x1440@120`**: the mode of the text console. Set it to your own panel.
- **`cma=512M`**: contiguous memory. AV1 no longer needs it (`CONFIG_VSI_IOMMU=y`), I keep it as headroom. Without that option one 4K AV1 stream takes 177 MiB of it.
- **`panic=10`**: restart ten seconds after a panic instead of waiting for someone to pull the plug.
- **`cpuidle.governor=teo`**: the idle governor. With the deep sleep state off, as in the profile below, it makes little difference.
- **`modules_load=cpu-ring cpu_ring.stages=1`**: the A76 cores at 2.26 GHz, see [CPU clocks](#cpu-clocks). Leave both out until you have tested your chip.
- **`rock5b.profile=performance`**: not a kernel parameter. It is the switch for the service below, so that each GRUB entry carries its own profile.

GRUB on this board cannot write to btrfs, and its `fallback` variable only accepts entry numbers. My default entry therefore checks each file, and loads the previous kernel itself if one of them does not load. This does not help after a panic: there the old entry has to be picked from the menu.

## Performance profile

[`configs/rock5b-performance.service`](../configs/rock5b-performance.service) runs [`configs/rock5b-performance.sh`](../configs/rock5b-performance.sh) at boot. It sets the CPU governor to `performance`, keeps the cores out of the deep sleep state, and holds the GPU at its highest clock, 1000 MHz nominal.

```bash
sudo install -D -m 755 configs/rock5b-performance.sh /usr/local/libexec/rock5b-performance
sudo install -m 644 configs/rock5b-performance.service /etc/systemd/system/
sudo systemctl enable rock5b-performance.service
```

If another service sets the CPU governor, stop it from running with this profile. Measured on 26 December on Linux 7.4, same board and same boot unless noted:

| | Default settings | With the profile |
|---|---|---|
| a short job after 8 ms of sleep | 4.1 ms (`schedutil`) | 2.0 ms |
| time to wake a sleeping core | 160 to 190 us | 54 us |
| vkmark, headless, two scenes | 5414 and 5498 | 5555 and 5542 |
| idle temperature | 46.8 C | 48.1 C, and the same minutes before with deep sleep allowed and the GPU on demand |

What did not matter: transparent huge pages `always` instead of `madvise` (same token rate) and the PCIe `performance` policy (same ping). I left `mitigations` alone, the board is on a network.

## Start-up time and the clock chip

Two settings are for Beryllium's image and a microSD card. The btrfs mounts use `noatime`, so reading files does not cause access-time writes. And `pacman-init.service` rebuilt the package keyring at every boot, 25 seconds during which `sshd` waited. A drop-in now skips it when the keyring exists:

```ini
# /etc/systemd/system/pacman-init.service.d/10-once.conf
[Unit]
ConditionPathExists=!/etc/pacman.d/gnupg/trustdb.gpg
```

Start-up went from 36.6 to 9.8 seconds, as `systemd-analyze` counts it.

The clock chip needed help too. My earlier 7.4 kernel was built without `CONFIG_RTC_SYSTOHC`, so nothing ever wrote the time to it: the board came up in January and jumped to the right date when the network time arrived, which spoils any measurement running at that moment. The current config turns the option on. I set the chip two minutes ahead, and the kernel had corrected it within twelve minutes of booting. For a kernel without the option, [`configs/rock5b-rtc.service`](../configs/rock5b-rtc.service) writes the time at shutdown. I have not checked whether the chip keeps the time without power.

## CPU clocks

The A76 cores do not run at the 2.4 GHz that Linux reports. Their clock is a ring oscillator whose real speed depends on voltage and on the silicon, and on my board it gives 2.17 GHz. Rockchip's own kernel corrects this by asking its firmware for a shorter ring; the open firmware ignores that request. The `cpu-ring` module does the same from Linux, only at the highest operating point and at the same voltage, and puts the ring back if the measured clock goes above a limit.

```
modules_load=cpu-ring cpu_ring.stages=1
```

With one stage less my board runs at 2.26 GHz. Twelve minutes of load on all eight cores gave no errors, at 62 C at most. It is off by default because another chip may not have the same margin. Test yours before you rely on it.
