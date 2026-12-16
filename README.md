![Moonscape with the sun crossing the lunar highlands](previews/waxing.png)

# Moonscape

A real-time lunar wallpaper for Omarchy and Hyprland. A ten-minute cycle moves sunlight across the near side of the Moon. As daylight recedes, cool earthshine reveals the unlit surface and the surrounding stars brighten. [New moon](previews/new.png) · [Full moon](previews/lit.png)

## Using it

Launch **Moonscape** from the app launcher to turn the wallpaper on. Launch it again to return to the underlying desktop background. Moonscape covers the primary screen and accepts no clicks or keystrokes in wallpaper mode. It runs until stopped or logged out. It leaves existing wallpaper services running, so an underlying video may still consume resources.

Try a one-minute cycle in a window with `moonscape --preview --duration 60`. Run `moonscape` directly to start in the foreground, `moonscape --stop` to stop or `moonscape --toggle` for the launcher behaviour.

| Preview key | Action |
| --- | --- |
| Space | Pause or resume |
| Left / Right | Step back or forward by an eighth of a cycle |
| N / F | Jump to new or full moon |
| ? | Show or hide shortcuts |
| Q | Quit the preview |

## Customising the scene

Edit `~/.config/moonscape/config.ini` and restart Moonscape. The [sample settings](config.ini) show the defaults. Every setting also accepts a command-line override, and `--config PATH` selects a different file.

| Setting | Default | Meaning |
| --- | --- | --- |
| duration | 600 | Seconds per cycle, 1 to 31536000 |
| resolution | native | Render at screen resolution or use dimensions such as 1920x1080 or 3840x2160 |
| fps | 12 | Maximum updates per second, 1 to 60 |
| diameter | 0.64 | Fraction of the shorter screen dimension, 0.05 to 0.98 |
| phase | 0.34 | Starting point in the cycle. New at 0 or 1, full at 0.5 |
| earthshine | 0.20 | Light on the night side, 0 to 1 |
| stars | 1 | Star brightness, 0 to 3 |

The display mode stays the same. An explicit resolution renders to an intermediate texture and scales it to the screen while keeping the Moon round. Match the display aspect ratio for even sampling. Higher resolutions cost GPU time and memory. The projected lunar surface is 3072 pixels across at source. Use a lower frame rate to save power on slower cycles.

The animation uses elapsed time, so a compositor that suspends drawing can skip frames without slowing the cycle. The sky is procedural and the orbit is illustrative. [NASA data and terrain preparation](ASSETS.md) describe the elevation and colour maps. Both textures and the shader are embedded in the executable.

## Build and test on Arch

Install base-devel, cmake, qt6-base, qt6-declarative, qt6-shadertools, qt6-svg, qt6-wayland and layer-shell-qt. Use a GPU-enabled Qt Quick backend for the live scene.

```sh
bin/test
./build/moonscape --preview
cmake --install build --prefix ~/.local
```

The tests run offscreen and need Unix sockets for mock Hyprland events. Use the preview to inspect the actual GPU rendering. To initialise a fresh user configuration without overwriting existing settings, run `mkdir -p ~/.config/moonscape` and `cp -n config.ini ~/.config/moonscape/`.
