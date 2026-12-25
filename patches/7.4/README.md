# Patches for Linux 7.4

66 patches on top of commit `5ae0d0bed72a` of [Beryllium's `7.4` branch](https://github.com/beryllium-org/linux-beryllium/tree/7.4). Applied in order they give exactly the source I run on my ROCK 5B+. The build steps are in the [main README](../../README.md#build-the-kernel).

| Numbers | What |
|---|---|
| 0001 | IOMMU fix, from the IOMMU maintainers' tree |
| 0002 to 0020, 0061 | NPU: frequency scaling, thermal limits, several jobs per submission, recovery. The same patches as in [rk3588-npu](https://github.com/dongioia/rk3588-npu/tree/main/kernel) |
| 0021 | Build fix for the CIX display driver when the output directory is separate |
| 0022 | The optional `cpu-ring` module |
| 0023 | Quieter SD card message, already in the MMC maintainer's tree |
| 0024 to 0027, 0055, 0056 | VP9: strides, Profile 2, checks on size and bit depth |
| 0028 to 0031 | Safe unbind of the RKVDEC decoder |
| 0032 to 0042, 0050 to 0054, 0057, 0058, 0062 | Both RGA3 cores behind one device. Sven Püschel's v1 series plus my fixes. A v2 is on the mailing list and I have not moved to it yet |
| 0043, 0044 | RKVDEC fixes from the media tree |
| 0045 to 0049, 0059, 0060 | Hantro and AV1 fixes from the media tree |
| 0063 to 0065 | HDMI: 4K at 120 Hz |
| 0066 | No crash when the AV1 decoder is unbound. Arun Iyengar's patch, [still on the mailing list](https://lore.kernel.org/all/20261206-hantro-robust-v4-5-b99d33a5ec6d@gmail.com/) |

Two limits I know of: unbinding a Hantro device while a program still has it open crashes the kernel, a problem 7.4 already has, and at patch 0041 the RGA module does not link, so skip it in a bisect.

I used LLMs to find some of these bugs, to port some of the patches to 7.4 and to write some of mine. I tested the result on my board.
