# Patches for Linux 7.4

21 patches on top of commit `64565f88f070` of [Beryllium's `7.4` branch](https://github.com/beryllium-org/linux-beryllium/tree/7.4). Applied in order they give exactly the source I tested on my ROCK 5B+ on 1 January 2027. The build steps are in the [main README](../../README.md#build-the-kernel).

| Numbers | What |
|---|---|
| 0001 to 0017, 0021 | NPU: frequency scaling, thermal limits, several jobs per submission, recovery. The same work as in [rk3588-npu](https://github.com/dongioia/rk3588-npu/tree/main/kernel), adapted to the Rocket fixes in Beryllium's branch |
| 0018 | The optional `cpu-ring` module |
| 0019, 0020 | VP9: checks on the frame size |

One limit I know of: unbinding a video decoder while a program still has it open can crash the kernel, a problem 7.4 already has.

I used LLMs to find some of these bugs, to port some of the patches to 7.4 and to write some of mine. I tested the result on my board.
