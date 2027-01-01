# Hardware video in the browser and in mpv

## What works in Chromium

Stock Chromium from Arch Linux ARM needs no custom build. I played these clips on 1 January 2027 with Chromium 159.0.8154.112 and the flags below, on the kernel in this repository, and checked which decoder device the browser had open:

| Clip | Decoder | Dropped frames in 5 s |
|---|---|---|
| H.264, 1080p | hardware | 2 |
| HEVC 8 and 10 bit, 1080p | hardware | 2 |
| VP9 8 bit, 1080p, landscape and portrait | hardware | 0 to 1 |
| VP9 10 bit, 1080p | software | 0 |
| AV1 8 bit, 1080p and 4K | hardware | 0 to 1 |
| AV1 10 bit, 1080p | opens the hardware decoder, then shows no picture | |

With hardware decoding off, the 10-bit AV1 clip plays. The browser logs `There is no available FrameResource from the V4L2 buffer`. In July, with Chromium 150, 10-bit AV1 worked. I have not found the cause yet.

Before Chromium 150, VP9 had a green tint on this GPU. ANGLE, the graphics layer inside Chromium, used a wrong offset for the colour plane. That was fixed upstream.

> **Kernel prerequisite — the caveat that matters.** In-browser HW decode goes through V4L2, so the kernel must expose the codecs:
> - **VP9** on `/dev/video0` (RKVDEC2 VDPU381): in Beryllium's `7.4` branch, *not* in plain mainline or in Collabora's. Check: `v4l2-ctl -d /dev/video0 --list-formats-out` must list `VP9F`.
> - **AV1** on the Hantro decoder (`/dev/video5` or `/dev/video6` here, the number changes between boots: see `v4l2-ctl --list-devices`), ideally with `CONFIG_VSI_IOMMU=y` so sustained decode doesn't exhaust CMA. Check for `AV1F`.
> - H.264 / HEVC come with the Collabora base.
>
> On a kernel without `VP9F` / `AV1F` (stock generic mainline), decode silently falls back to software. The kernel comes first — see [the README](../README.md#kernel).

### 1. Install Chromium

```bash
sudo pacman -S chromium     # 159.0.8154.112 on 1 January 2027, HW decode compiled in
```

The ArchLinuxARM binary also runs as-is on other distros — extract the package into `$HOME` and launch it. It's the community's daily driver on RK3588; Debian's own Chromium builds work too, but some crash on YouTube resolution switches under load.

### 2. The launcher — this is the whole setup

`chromium-launcher` reads `~/.config/chromium-flags.conf` on every start and every `.desktop` entry inherits it, so this one file *is* the definitive setup (no per-launch flags):

```
--ozone-platform-hint=auto
--enable-features=AcceleratedVideoDecoder,AcceleratedVideoDecodeLinuxGL,AcceleratedVideoDecodeLinuxZeroCopyGL
--ignore-gpu-blocklist
--enable-gpu-rasterization
--enable-zero-copy
```

The flag that actually gates HW decode is **`AcceleratedVideoDecoder`**. The older name `AcceleratedVideoDecodeLinuxV4L2` no longer exists in Chromium 150 and is silently ignored — copy it from an old guide and HW decode stays off. HW decode also needs a **Wayland** session; `--ozone-platform-hint=auto` picks Wayland when the session provides it (on X11, Chromium 150 gives no VPU acceleration).

### 3. Verify

Play any VP9 / AV1 video, then:
- `chrome://gpu` → **Video Decode: Hardware accelerated**.
- `chrome://media-internals` → `kVideoDecoderName: V4L2VideoDecoder`, `kIsPlatformVideoDecoder: true`.

### Caveats

- **10-bit VP9 (Profile 2)** now decodes in hardware in the browser with the experimental [NV15 build](https://github.com/dongioia/rock5bplus-rkvdec2/releases/tag/chromium-150.0.7871.114-nv15-10bit) and a kernel with VP9 Profile 2, such as Beryllium's `7.4` branch. Stock Chromium still falls back to software for 10-bit VP9 — it doesn't know the `NV15` fourcc.
- Some setups add `--ozone-platform=wayland --use-gl=angle --use-angle=gles` (that is what this project runs), but on some kernel / Mesa combinations forcing `--ozone-platform` or `--use-gl` — rather than letting `--ozone-platform-hint=auto` choose — breaks V4L2 decoder selection. If `chrome://gpu` reports software decode, remove those and retry.
- YouTube serves AV1 (not VP9) whenever the client advertises AV1 hardware decode, so a "VP9" test on YouTube may actually exercise the AV1 VPU. Isolate the rkvdec VP9 path with a local Profile-0 `.webm`.

## Hand video off to mpv (alternative)

The in-browser path above just works for most video, so mpv is no longer required for VP9. It stays useful in two cases: browsers that don't do V4L2 HW decode (Firefox, the Ungoogled Flatpak), and when you want mpv's libplacebo present quality. The browser handles navigation and hands the actual stream off to `mpv`, which talks directly to RKVDEC2 / Hantro through libavcodec's `v4l2request` hwaccel.

This pattern works for any stock Chromium / Firefox / Flatpak browser.

> **Kernel prerequisite.** mpv hardware decode goes through the same RKVDEC2 driver path as Chromium, so it needs the VP9 VDPU381 backend in the kernel. Beryllium's `7.4` branch and the kernel in this repository have it. Plain mainline and Collabora's branch do not. Without it (a stock Arch ARM / generic mainline kernel) `mpv --hwdec=v4l2request-copy` falls back to software just as Chromium does. Check with `v4l2-ctl -d /dev/video0 --list-formats-out` — it must list `VP9F`. The kernel comes first.

### Install mpv + a V4L2-aware FFmpeg

Arch ARM's stock `ffmpeg` ships TLS support but no `v4l2-request` hwaccel. Install Kwiboo's branch instead (packaged by NoDiskNoFun in beryllium-org):

```bash
sudo pacman -S mpv yt-dlp
# ffmpeg-v4l2-requests: build from https://github.com/beryllium-org/sbc-pkgbuilds/tree/main/ffmpeg-v4l2-requests
makepkg -si    # inside the ffmpeg-v4l2-requests directory
```

After install, both checks below must return one line each. I last used this in the summer of 2026. My board now has the stock `ffmpeg` again, and with that mpv decodes in software:

```
ffmpeg -hwaccels  2>&1 | grep v4l2request
ffmpeg -protocols 2>&1 | grep https
```

### mpv config

`~/.config/mpv/mpv.conf`:

```ini
hwdec=v4l2request-copy
vo=gpu-next,gpu
gpu-api=vulkan
gpu-context=waylandvk
cache=yes
demuxer-max-bytes=500M
ytdl-format=bestvideo[height<=?1080]+bestaudio/best
```

`v4l2request-copy` is the right value for Mali Valhall. The bare `v4l2request` zero-copy variant silently falls back to software — Mesa panthor's `EGL_EXT_image_dma_buf_import_modifiers` does not refresh the imported texture between frames for the linear NV12 buffers V4L2 CAPTURE exports. CPU readback adds a small overhead but stays well under software decode up to 4K at 30 fps (BBB 720p VP9: 17 % CPU with `v4l2request-copy` versus 31 % software on Cortex-A76; 4K HEVC: ~68 fps, 2.27× realtime, ~4 s of a single core). At 4K 60 fps the copy is too slow: in July 2026 mpv dropped 1287 frames in 25 seconds of an H.264 clip, although the decoder kept up. If Vulkan misbehaves, fall back to `vo=gpu` + `gpu-context=wayland` (Panfrost GLES).

### `mpv://` protocol handler

Lets the browser launch a YouTube URL straight into mpv with a single bookmarklet click, or — combined with the userscript in the next subsection — automatically at 1080p and above.

```bash
sudo tee /usr/local/bin/open-in-mpv >/dev/null <<'SH'
#!/bin/bash
url="${1#mpv://play/}"; url="${url#mpv://}"
url=$(python3 -c "import sys,urllib.parse;print(urllib.parse.unquote(sys.argv[1]))" "$url" 2>/dev/null || echo "$url")
exec mpv --force-window=immediate "$url" &
SH
sudo chmod +x /usr/local/bin/open-in-mpv

cat > ~/.local/share/applications/open-in-mpv.desktop <<EOF
[Desktop Entry]
Type=Application
Name=Open in mpv
Exec=/usr/local/bin/open-in-mpv %u
NoDisplay=true
MimeType=x-scheme-handler/mpv;
EOF
xdg-mime default open-in-mpv.desktop x-scheme-handler/mpv
```

Bookmarklet (drop in the browser bookmarks bar — clicking it on any YouTube page opens that URL in mpv):

```
javascript:location.href='mpv://play/'+encodeURIComponent(location.href)
```

### Auto-redirect at 1080p and above (userscript)

With [Tampermonkey](https://www.tampermonkey.net/) or Violentmonkey, this snippet hands every 1080p-or-higher YouTube watch page off to mpv automatically; sub-1080p (where YouTube serves AV1 and the browser is fine) stays in the browser:

```javascript
// ==UserScript==
// @name         YouTube → mpv at 1080p and above
// @match        https://www.youtube.com/watch*
// @run-at       document-idle
// ==/UserScript==
(function () {
  const v = new URL(location.href).searchParams.get('v');
  if (!v) return;
  const probe = setInterval(() => {
    const player = document.querySelector('#movie_player');
    if (!player || typeof player.getPlaybackQuality !== 'function') return;
    const q = player.getPlaybackQuality();   // "hd1080", "hd1440", "hd2160", ...
    if (!q) return;
    clearInterval(probe);
    if (/^hd(1080|1440|2160|2880|4320)$/.test(q)) location.href = 'mpv://' + location.href;
  }, 500);
})();
```

The full Flatpak walkthrough — including a `ff2mpv` native-messaging alternative — lives in [`docs/beryllium-wiki-browser-article.md`](beryllium-wiki-browser-article.md).

## VAAPI driver (libva-v4l2-request fork)

[github.com/dongioia/libva-v4l2-request](https://github.com/dongioia/libva-v4l2-request) — branch `rk3588-vp9`, commit `ed4bc90`.

Bootlin's [libva-v4l2-request](https://github.com/bootlin/libva-v4l2-request) tree has been dormant since 2024 and never handled VP9 on RKVDEC2 correctly. This fork rebuilds the VP9 stack (range-coded `compressed_header` parser ported from FFmpeg, `interp_filter` prob-read gate per VP9 spec § 6.3.10) and adds eager V4L2 init at `vaCreateSurfaces` so probe-pattern clients see a populated CAPTURE buffer before the first decode.

| Path | Status | Notes |
|---|---|---|
| `mpv --hwdec=vaapi-copy` 1080p VP9 | ✅ pixel-perfect | 56 % CPU vs 113 % software (3000 frames vs libvpx, framemd5 identical) |
| `mpv --hwdec=vaapi` zero-copy | clean SW fallback | Same Mali Valhall EGL dmabuf cache issue that affects `v4l2request` zero-copy |
| VLC / Chromium native VAAPI | ⚠️ partial | VLC needs `vaPutSurface` (not yet implemented); Chromium aarch64 ships with `use_vaapi=false` |

For most users the V4L2 stateless path above (`mpv --hwdec=v4l2request-copy`) is simpler and avoids libva entirely. The VAAPI fork is interesting for tools that already speak libva, or for future work on Mesa panthor that might unblock the zero-copy display path.
