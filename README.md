![Moonscape with the sun crossing the lunar highlands](previews/waxing.png)

# Moonscape

A real-time lunar wallpaper for Omarchy and Hyprland. A ten-minute cycle moves sunlight across the near side of the Moon. As daylight recedes, cool earthshine reveals the unlit surface and the surrounding stars brighten. [New moon](previews/new.png) · [Full moon](previews/lit.png)

## Using it

Launch **Moonscape** from the app launcher to turn the wallpaper on. Launch it again to return to the underlying desktop background. Moonscape spans the connected screens and accepts no clicks or keystrokes in wallpaper mode. It runs until stopped or logged out. It leaves existing wallpaper services running, so an underlying video may still consume resources.

Try a one-minute cycle in a window with `moonscape --preview --duration 60`. Run `moonscape` directly to start in the foreground, `moonscape --stop` to stop or `moonscape --toggle` for the launcher behaviour.

| Preview key | Action |
| --- | --- |
| Space | Pause or resume |
| Left / Right | Step back or forward by an eighth of a cycle |
| N / F | Jump to new or full moon |
| ? | Show or hide shortcuts |
| Q | Quit the preview |

## Arrange the wallpaper

![Moonscape editor showing the hidden central strip between two virtual screens](previews/configure.png)

Run `./build/moonscape --configure` from this checkout or `moonscape --configure` after installation. The editor previews the complete desktop. **Save** writes the configuration. Restart the wallpaper to use the new framing. The editor leaves your compositor settings unchanged.

1. Open **Displays**. The initial layout uses the compositor’s logical pixels, including scaling and rotation. Drag panels or enter their visible widths, heights and offsets. **Rotate 90°** adds a clockwise physical turn relative to the compositor's orientation. Skip this if a portrait screen already appears upright.
2. For a split canvas, measure from the last lit pixel of one display to the first lit pixel of the next, including the bezels. Enter that gap and choose **Build measured row**. This starts a new, top-aligned row using estimated physical sizes. Check the visible widths and heights with a ruler and adjust the offsets in millimetres. For two 600 mm wide panels separated by 40 mm, set their left positions to 0 and 640. The 40 mm strip of sky between them stays hidden. **Reveal gaps** shows the missing portions in the editor.
3. Open **Moon** and choose **Top half** to place the equator at the bottom and span the canvas width. A wide layout may crop the top too. Scroll to zoom out or drag to reframe. Adjust the rotation and lighting, then use **Playback** for timing and render resolution.

Each output gets a separate [Wayland background surface](https://wayland.app/protocols/wlr-layer-shell-unstable-v1) sampling its part of the same scene. All outputs share one animation clock. The layout is saved by connector name. When the set of connectors differs, the wallpaper uses the detected layout. **Use detected layout** followed by **Save** removes custom placement.

The editor follows the [wallpaper cutter](https://github.com/renanmt/omarchy-wallpaper-cutter) approach to physical spacing. For other live scenes, [DisplayLayout](src/displaylayout.cpp) handles detection and saved geometry, [PanelCanvas](src/PanelCanvas.qml) hosts arbitrary preview content, and [Layout.js](src/Layout.js) maps each panel to a normalised rectangle within the full scene. The Moon shader samples that rectangle directly, avoiding a desktop-sized texture.

## Customising the scene

Edit `~/.config/moonscape/config.ini` and restart Moonscape. The [sample settings](config.ini) show the defaults. Each setting in the table also accepts a command-line override, and `--config PATH` selects a different file.

| Setting | Default | Meaning |
| --- | --- | --- |
| duration | 600 | Seconds per cycle, 1 to 31536000 |
| resolution | native | Render at screen resolution or use dimensions such as 1920x1080 or 3840x2160 |
| fps | 12 | Maximum updates per second, 1 to 60 |
| diameter | 0.64 | Fraction of the shorter canvas dimension, 0.05 to 32 |
| centerX, centerY | 0.5, 0.5 | Centre in canvas widths and heights from the top left, −10 to 10 |
| angle | 0 | Clockwise rotation in degrees from the original tilt, −360 to 360 |
| phase | 0.34 | Starting point in the cycle. New at 0 or 1, full at 0.5 |
| earthshine | 0.20 | Light on the night side, 0 to 1 |
| stars | 1 | Star brightness, 0 to 3 |

The display mode stays the same. An explicit resolution renders each output to its own intermediate texture and scales it to the screen while keeping the Moon round. Match the display aspect ratio for even sampling. Higher resolutions cost GPU time and memory. The projected lunar surface is 3072 pixels across at source. Use a lower frame rate to save power on slower cycles.

The animation uses elapsed time, so a compositor that suspends drawing can skip frames without slowing the cycle. The sky is procedural and the orbit is illustrative. [NASA data and terrain preparation](ASSETS.md) describe the elevation and colour maps. Both textures and the shader are embedded in the executable.

## Build and test on Arch

Install base-devel, cmake, qt6-base, qt6-declarative, qt6-shadertools, qt6-svg, qt6-wayland and layer-shell-qt. Use a GPU-enabled Qt Quick backend for the live scene.

```sh
bin/test
./build/moonscape --preview
cmake --install build --prefix ~/.local
```

The tests run offscreen and need Unix sockets for mock Hyprland events. Use the preview to inspect the actual GPU rendering. To initialise a fresh user configuration without overwriting existing settings, run `mkdir -p ~/.config/moonscape` and `cp -n config.ini ~/.config/moonscape/`.
