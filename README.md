# Scapes

![Auralis over a dark ridgeline](previews/auralis.png)

Scapes is a panoramic wallpaper manager for Wayland and Omarchy. One editor arranges the displays, including the physical gaps between them. The running wallpaper draws each display's share of a scene on its own background surface. The optional Omarchy service starts Scapes with the shell and adds nothing to the bar or tray.

## Build and run

On Arch, install base-devel, cmake, qt6-base, qt6-declarative, qt6-shadertools, qt6-svg, qt6-wayland, hdf5 and layer-shell-qt. Use a GPU-enabled Qt Quick backend. The tests run offscreen and use Unix sockets for mock Hyprland events.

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

### Moving around Earth and the Moon

Use these controls on the editor canvas or in a standalone preview. The editor supports undo and Save. Preview changes last until the window closes. The wallpaper itself ignores clicks.

| Gesture | Result |
| --- | --- |
| Left-drag | Turn the globe to bring another region into view |
| Scroll over the surface | Zoom towards or away from the pointer |
| Shift + left-drag or middle-drag up and down | Tilt the camera from overhead towards the horizon |
| Shift + left-drag or middle-drag sideways | Change heading around the selected point |
| Right-drag | Move the entire composition across displays |
| H or **Horizon** | Centre the selected region, tilt to 74° and fit the horizon to the panorama |
| R or **Reset view** | Restore the scene’s default camera while keeping lighting and playback settings |

Choose a region first, press H, then fine-tune the skyline with Shift-drag. Set Earth to **Fixed region** if you want the same place to stay in view. Tilt is a perspective view of the textured sphere. Individual terrain features affect shading but do not change the silhouette.

### Astronomical sky and orbits

Choose **Astronomical sky** in either globe scene. **Stars** adjusts exposure. **Limiting magnitude** admits fainter stars as you raise it. **Milky Way** controls the diffuse Galactic band. Planets include Earth when viewed from the Moon. The satellite layer currently contains the Moon. Both use observer-relative positions. A missing star atlas falls back to the procedural sky. [Catalogue credits and conversion](scenes/shared/ASSETS.md) and [renderer captures and checks](previews/astronomy.md) are included.

```sh
scapes --preview --scene earthscape --skyMode 2 --physicalLight 1 --orbitMode 1 --earthSize 1.6 --earthTilt 40 --longitude 115 --latitude 6 --altitude 3200 --timeMode 1
scapes --preview --scene moonscape --skyMode 2 --physicalLight 1 --orbitMode 2 --diameter 1.95 --altitude 4500 --timeMode 2 --timeScale 60
```

- **Original camera** keeps the old framing and Earth spin settings. Straight-on surfaces remain orthographic. The sky always has a finite field of view. For accurate parallax, use either perspective camera.
- **Fixed region · perspective** tracks a longitude and latitude as the body rotates. **Free orbit** follows a circular path. Longitude and latitude orient its reference plane, inclination tilts it, and starting orbit angle sets the position at the UTC epoch. Period in minutes and altitude in kilometres are independent artistic choices. Zoom changes the optical field of view. Altitude changes apparent size and parallax. H aims at the limb. R restores the original camera without changing the sky or time.
- **Real-time UTC** follows the system clock. **Fixed UTC** holds the entered instant. **Accelerated UTC** advances from that instant by the multiplier per second of playback. Enter an ISO timestamp ending in Z, from 1900 through 2100. Invalid dates are rejected and accelerated ephemerides stop at the range boundary. Pause freezes the pose. Real-time mode catches up to UTC on resume.
- **Physical sunlight** uses the simulated Sun for the host and the other bodies. Artistic lighting retains lunar phase and Earth shadow controls. Sky, orbit and time options are shared across Earth and Moon. Their original camera keys and star exposure remain independent. No network is needed for astronomy. Online weather remains optional.

#### Adding a globe

Start with the Earth or Moon scene. Give the seven camera parameters and brightness unique keys. Set `"body": "Mars", "sky": true, "brightness": "marsStars"` in the camera mapping. The radius table in `src/orbit.cpp` already covers Mars. Extend the shared effect and controls and reuse the shader includes described in AGENTS.md. The Mars test substitutes just the body in a camera manifest.

The pose uses right-handed equatorial J2000 axes (+X at RA 0, +Y at RA 6h, +Z north). Body coordinates are east, north and prime meridian. Camera axes are right, up and backward. Apply tilt about X, heading plus the map offset about Z, negative latitude about X, east longitude about Y, then the body's orientation at UTC. The inverse rotations are transposes. Observer and relative vectors use host radii. The perspective focal length is half the zoom times the shorter canvas dimension, in canvas heights. The vertical field of view is twice atan(0.5/focal). Composition and display compensation affect the image plane only. The shader traces the same perspective ray for the surface and sky.

### Earthscape

![Orbital dawn over Japan and the Pacific](previews/earthscape.png)

Run `./build/scapes --preview --scene earthscape`. In the editor, choose **Reset view** for a centred Earth or **Pacific orbit** for a wide horizon over the Pacific. Pacific orbit also selects a fixed sun angle and region. Right-drag to position Earth, scroll to zoom and set longitude and latitude to choose the region facing the camera. The editor uses 4K textures. The wallpaper and standalone preview switch to 8K surface and light maps for large globes and close views.

Choose **Fixed region** and **Real sunlight** to watch the day pass over one place. The sunlight calculation uses UTC and the season. For a faster animation choose **Rotate per cycle** or **Moving shadow** and adjust the cycle length in Playback.

**Clouds are offline by default.** Choose no clouds, the bundled map or a drifting version without internet access. Selecting **Live clouds** starts an HTTPS request in the preview immediately, even before saving. Only the live mode requests [a global cloud map](https://clouds.matteason.co.uk/images/4096x2048/clouds.jpg) every three hours. The provider sees your IP address. Scapes sends no coordinates, settings or telemetry. All displays share the download. Scapes checks the size and JPEG dimensions before replacing `$XDG_CACHE_HOME/scapes/clouds.jpg` (normally `~/.cache/scapes/clouds.jpg`). If an update fails, it keeps the cached image or uses the bundled map. Choose another cloud mode to stop updates and save to apply the change to a running wallpaper.

**Atmospheric lightning** is off by default. In Earthscape, select it below the cloud controls and adjust flash brightness, frequency and storm coverage. All three sliders range from 0 to 1. Zero on any slider turns off the effect. Flashes follow visible clouds, fade in daylight and pause with playback. Even with Live clouds, the flashes are simulated and use no extra network requests.

**NOAA storm areas · online** is a separate opt-in lightning mode. It downloads a batch of [NOAA GOES-18 and GOES-19 lightning observations](https://registry.opendata.aws/noaa-goes/) every three hours by default. Choose **Refresh hourly** for more frequent checks. Each batch reads two public S3 listings and samples up to three 20-second files per satellite, spaced at least four minutes apart. AWS sees your IP address. The requests do not include your location or viewport. Scapes stores only the derived storm map in its cache and shares it across displays. The cloud map keeps its independent three-hour schedule.

The renderer animates flashes around recent detections in the Americas and parts of the Pacific. Activity stays anchored to geography even with drifting clouds. The newest sample time is in UTC. The file count shows partial downloads. A failed refresh pauses observed flashes until fresh data is available. Sampling can miss storms, and the animation does not reproduce individual strikes. This is a decorative effect.

To preview a storm without changing your wallpaper, run `scapes --preview --scene earthscape --cloudMode 1 --lightning 1 --sunMode 1 --sunAngle 155 --longitude 137 --latitude 10 --earthSpin 0`.

Contains modified EUMETSAT data. [Imagery credits and processing](scenes/earthscape/ASSETS.md).

### Moonscape

![Waxing Moon](previews/waxing.png)

Drag to explore either side of the Moon, scroll to zoom or choose **Top half** to align the equator with the lower edge and fill the width. Wide canvases can crop the top as well. Adjust rotation, phase, earthshine and stars. The light sweeps over [NASA-derived terrain](scenes/moonscape/ASSETS.md). See [new moon](previews/new.png) and [full moon](previews/lit.png).

## Playback and configuration

Open **Playback** (Ctrl+3) and choose **Target frame rate (FPS)**. Pick 12, 24, 30 or 60, or enter any whole number from 1 to 60 and press Enter. The preview updates immediately. Save with Ctrl+S to apply the target to all animated wallpapers. The default is 12 FPS. You can also set `fps=24` in the configuration or pass `--fps 24`.

Scapes schedules frames against elapsed time and skips missed frames. GPU load, display refresh and compositor throttling can lower the actual rate. Changing the target leaves the animation period alone. The default cycle lasts 600 seconds and supports 1–31536000 seconds.

Native renders at each output's size. An explicit resolution such as 1920x1080 sets an intermediate texture size per animated output. Lower it or reduce the frame rate to conserve power. Still pictures need no animation.

In preview, Space pauses, Left and Right step through the cycle, ? opens help and Q quits. Moonscape adds N for new and F for full. Use `scapes --help` for overrides and `--config PATH` for an existing custom file. Command-line overrides continue to take precedence on reload. See the [sample configuration](config.ini).

## Scene packages

The [manager](src/) handles the clock, [display geometry](src/displaylayout.cpp), [interactive canvas](src/PanelCanvas.qml), settings and per-output windows. Each folder in [scenes](scenes/) provides its own renderer, controls, parameter definitions and assets. The [service](plugin/shiggan.scapes/) only starts and stops the external process.

To add a scene, give it a directory containing a scene.json manifest, Scene.qml and Controls.qml. The directory name is its id. Supply a name, hint and parameters. Numeric parameters use [default, minimum, maximum] and strings use [default]. Keys must be unique across packages. Set still to true for static content. Scapes loads trusted QML from the build or installation directory. Rebuild after editing packages so CMake copies assets and compiles fragment shaders.

Renderers receive scene.options, scene.phase, scene.aspect, scene.viewport and scene.turn. The viewport holds the normalised offset and size inside the full composition. Use [the shared shader functions](scenes/shared/field.glsl) to recover continuous coordinates. Controls read editor.options, call editor.change with updated fields and can implement pan, zoom and validate. See [Vesper](scenes/vesper/) for a complete example.
