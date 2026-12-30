# Scapes development

## Celestial scenes

Use one camera for every spherical body. Earthscape and Moonscape are the reference implementations.

- Map the seven camera keys in the scene manifest under `camera` (x, y, size, longitude, latitude, heading, tilt). Define unique numeric parameters and defaults for each scene. Keep existing configuration keys compatible. If a map has a fixed north offset, apply the same offset in navigation and rendering.
- Use `src/CelestialCamera.qml` for gestures and shortcuts and extend `scenes/shared/CelestialControls.qml` for the scene controls. Keep editor edits undoable, preview edits temporary, display arrangement separate and wallpaper windows input-free.
- Drag turns the surface. Wheel zooms toward the pointer. Shift-drag or middle-drag changes heading horizontally and tilt vertically. Right-drag positions the composition. H frames the horizon around the selected region. R resets only camera fields.
- Project one continuous panorama through `scenes/shared/camera.glsl`. Use complete equirectangular surface maps with wrapped longitude. Keep the projection and pointer zoom math in sync. Preserve the original straight-on view at zero tilt.
- Check near and far sides, the longitude seam, high tilt, rotation and light, zoom limits and a split layout. Add new bodies to the data-driven camera tests. Run `bin/test` and check real shader captures with the RHI backend.

## Feature cards

Include the controls, expected behaviour and actual renderer screenshots on visual feature cards. Include a split-display view for panoramic changes. Label simulated layouts and distinguish design concepts from working builds. Keep private desktop content and user settings out of screenshots.

## Registering a celestial body

Set camera.body to an Astronomy Engine body name such as Mars, camera.sky to true and camera.brightness to the scene's star exposure key. Map the existing seven keys. Register an unsupported body's radius and provider ID in src/orbit.cpp. Use east-positive longitude, north-positive latitude and a single northOffset in degrees. Extend CelestialEffect and CelestialControls, include sky_uniforms.glsl in the shader block, provide the starMap, earthMap and moonMap samplers and include camera.glsl and sky.glsl. Keep shared parameters in scenes/shared/sky.json. See the Mars row in orbitalCamera and the RHI checks in previews/astronomy.md.
