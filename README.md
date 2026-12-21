# Scapes

![Auralis over a dark ridgeline](previews/auralis.png)

Scapes is a panoramic wallpaper manager for Wayland and Omarchy. One editor arranges the displays, including the physical gaps between them. The running wallpaper draws each display's share of a scene on its own background surface. The optional Omarchy service starts Scapes with the shell and adds nothing to the bar or tray.

## Build and run

On Arch, install base-devel, cmake, qt6-base, qt6-declarative, qt6-shadertools, qt6-svg, qt6-wayland and layer-shell-qt. Use a GPU-enabled Qt Quick backend. The tests run offscreen and use Unix sockets for mock Hyprland events.

```sh
bin/test
./build/scapes --configure
./build/scapes --preview --scene auralis --kp 7 --steve 2
./build/scapes --preview --scene vesper --mistPalette 2
```

The launcher opens the editor. Choose a scene and **Save**. A running wallpaper reloads its settings. When stopped, launch it with `scapes` or the launcher's **Toggle wallpaper** action. Use `scapes --stop` or `scapes --toggle` from a terminal. The wallpaper accepts no clicks or keystrokes and leaves other background services running.

```sh
cmake --install build --prefix ~/.local
```

Keep the installed scene directory alongside the application under the same prefix. The new executable is `scapes`. Stop an older `moonscape` wallpaper before switching. Scapes reads the old Moonscape configuration if its own file is absent and writes to `~/.config/scapes/config.ini`. The old file is left in place.

### Optional Omarchy session service

After installing the app, ensure `scapes` is on the shell's PATH. With any manual wallpaper instance stopped, install the service from this checkout.

```sh
omarchy plugin validate plugin/shiggan.scapes
mkdir -p ~/.config/omarchy/plugins
cp -R plugin/shiggan.scapes ~/.config/omarchy/plugins/
omarchy plugin enable shiggan.scapes
```

Use `omarchy plugin disable shiggan.scapes` to unload it. The service owns only the renderer process it started. It has no bar widget. The desktop launcher and `scapes --configure` still work independently.

## Omarchy appearance and keyboard controls

Scapes follows the desktop palette, the system monospace font, Hyprland rounding and the active theme’s shell style. Keys in `~/.config/omarchy/shell.toml` override the corresponding theme values. Changes to the palette, shell typography, spacing and control states apply while the editor is open. Scapes does not write to Omarchy’s configuration. The picture chooser uses the desktop file portal.

| Editor shortcut | Action |
| --- | --- |
| Ctrl+1 / Ctrl+2 / Ctrl+3 | Open Scene, Displays or Playback |
| Ctrl+Space | Pause or resume the animated preview |
| Ctrl+Z / Ctrl+Shift+Z | Undo or redo an editor change |
| Ctrl+S | Save and reload the running wallpaper |
| F1 | Show or hide keyboard shortcuts |
| Ctrl+W / Ctrl+Q | Close the editor, with a prompt for unsaved changes |

## Arrange displays

![The Scapes editor with an aurora across two displays](previews/configure.png)

Open **Displays** to start from the compositor's logical sizes, positions and rotations. Drag panels or enter exact coordinates. The rotation button adds another clockwise turn for a physically turned panel. These edits affect only wallpaper framing.

For a split canvas, measure from one lit edge to the next, including both bezels. Enter the gap and choose **Build measured row**. Check the estimated visible dimensions with a ruler and refine the positions in millimetres. Two 600 mm panels separated by 40 mm have left positions of 0 and 640. The missing 40 mm strip stays hidden. **Reveal gaps** shows the omitted area in the editor.

Custom layouts follow connector names. A different set of connectors temporarily uses the detected layout. Choose **Use detected layout** and save to clear custom placement.

## Choose a scene

### Auralis

Choose the northern or southern view. Drag vertically to reframe the sky. Scroll to change activity. The scene uses folded, moving curtains, fine rays, a procedural star field and mountain silhouettes. The two hemispheres offer different compositions. The controls are artistic approximations without location, live data or forecasts.

- **Kp** ranges from 0 to 9. It represents global magnetic disturbance and drives brightness and movement here. **Particle energy** separately changes how deep the light extends. See [NOAA's aurora tutorial](https://www.spaceweather.gov/content/aurora-tutorial).
- Excited oxygen produces red high above the green emission layer. More energetic electrons can penetrate deeper, where nitrogen adds pink and violet along the lower edge. [NASA explains the colours](https://science.nasa.gov/sun/auroras/).
- **Haze** softens the curtains. **Moonlight** lifts the shadows and fades the stars.
- **STEVE** draws a distinct mauve arc with intermittent green pickets. Choose off, occasional or always visible. Occasional mode fades in and out once per cycle. [Background on STEVE](https://en.wikipedia.org/wiki/STEVE).

### Vesper

![Vesper's Moonstone mist](previews/vesper.png)

Drag the light and scroll to change the scale of the moving layers. Start with Silk for narrow filaments, Fog for a soft bank, or Eddy for turbulent swirls. Adjust density, wisps, curl, signed drift and floating motes individually. The Moonstone, Embers, Sea glass and Orchid palettes work with every preset.

### Pictures

Choose **Span all displays** for a panorama or **One per display** for separate local files. Select a file for each connector. Fill crops the edges while Fit keeps the whole image. Drag to adjust the crop and scroll to zoom. Framing controls are shared across the chosen images. Files remain in their original locations. Missing files need to be selected again.

### Moonscape

![Waxing Moon](previews/waxing.png)

Drag the Moon, scroll to zoom or choose **Top half** to align the equator with the lower edge and fill the width. Wide canvases can crop the top as well. Adjust rotation, phase, earthshine and stars. The light sweeps over [NASA-derived terrain](scenes/moonscape/ASSETS.md). See [new moon](previews/new.png) and [full moon](previews/lit.png).

## Playback and configuration

Open **Playback** (Ctrl+3) and choose **Target frame rate (FPS)**. Pick 12, 24, 30 or 60, or enter any whole number from 1 to 60 and press Enter. The preview updates immediately. Save with Ctrl+S to apply the target to all animated wallpapers. The default is 12 FPS. You can also set `fps=24` in the configuration or pass `--fps 24`.

Scapes schedules frames against elapsed time and skips missed frames. GPU load, display refresh and compositor throttling can lower the actual rate. Changing the target leaves the animation period alone. The default cycle lasts 600 seconds and supports 1–31536000 seconds.

Native renders at each output's size. An explicit resolution such as 1920x1080 sets an intermediate texture size per animated output. Lower it or reduce the frame rate to conserve power. Still pictures need no animation.

In preview, Space pauses, Left and Right step through the cycle, ? opens help and Q quits. Moonscape adds N for new and F for full. Use `scapes --help` for overrides and `--config PATH` for an existing custom file. Command-line overrides continue to take precedence on reload. See the [sample configuration](config.ini).

## Scene packages

The [manager](src/) handles the clock, [display geometry](src/displaylayout.cpp), [interactive canvas](src/PanelCanvas.qml), settings and per-output windows. Each folder in [scenes](scenes/) provides its own renderer, controls, parameter definitions and assets. The [service](plugin/shiggan.scapes/) only starts and stops the external process.

To add a scene, give it a directory containing a scene.json manifest, Scene.qml and Controls.qml. The directory name is its id. Supply a name, hint and parameters. Numeric parameters use [default, minimum, maximum] and strings use [default]. Keys must be unique across packages. Set still to true for static content. Scapes loads trusted QML from the build or installation directory. Rebuild after editing packages so CMake copies assets and compiles fragment shaders.

Renderers receive scene.options, scene.phase, scene.aspect, scene.viewport and scene.turn. The viewport holds the normalised offset and size inside the full composition. Use [the shared shader functions](scenes/shared/field.glsl) to recover continuous coordinates. Controls read editor.options, call editor.change with updated fields and can implement pan, zoom and validate. See [Vesper](scenes/vesper/) for a complete example.
