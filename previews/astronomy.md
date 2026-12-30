# Astronomical sky · working build

These are Qt Quick OpenGL RHI renders of the installed build with networking disabled. All settings came from the sample configuration and command-line overrides. The split comparison uses the same shader packages in the test executable.

## Earth at the horizon

![Earth with the catalogue sky](astronomy/terra.png)

Select **Astronomical sky**, **Physical sunlight** and **Fixed region · perspective**. Set UTC to 2025-01-01T00:00:00Z. At 3,200 km altitude, zoom 1.6, longitude 115°, latitude 6° and tilt 40°, Earth hides stars below the limb. Drag to explore, scroll to zoom about the pointer, Shift-drag or middle-drag to tilt and change heading, and right-drag to reframe. H finds the horizon. R restores the camera.

## Earth from the Moon

![Earth beside the Moon](astronomy/lunar.png)

With planets enabled, set lunar longitude to 145°, latitude to 0°, altitude to 4,500 km and zoom to 1.95. Earth appears left of the lunar far side. The same simulated Sun illuminates both.

## Simulated split display

![Editor controls and simulated displays](astronomy/controls.png)

![Two independently rendered panels with a gap](astronomy/split.png)

The bottom image combines two 1920 × 1080 views separated by a 56 px gap. The right output was rendered at 1080 × 1920 with 90° compensation and rotated back for comparison. Against a continuous 3896 × 1080 render, zero visible pixels differed by more than 12 in any 8-bit RGB channel, in either sky mode.

## Motion and occultation

| Before | Behind Earth | After |
| --- | --- | --- |
| ![Belt left of Earth](astronomy/belt.png) | ![Belt occulted](astronomy/beltIn.png) | ![Belt right of Earth](astronomy/beltOut.png) |

At the same UTC, use Earth free orbit, inclination 0°, altitude 20,000 km, longitude −116°, latitude 0°, zoom 3 and starting angles 0°, 20° and 40°. The stars of Orion’s Belt move from left to right. With HYG positions and an independent Skyfield ITRS pole, predicted pixel centres at 1920 × 1080 were (402.16, 550.15), (368.74, 577.46), (332.11, 600.29) before and (1581.83, 547.59), (1548.01, 574.77), (1511.95, 596.74) after. Measured centroids agreed within 0.02 px rounded to two decimals. Inside the central 395 px radius at 20°, switching the sky off changed no pixels. Repeating the starting frame yielded an identical PNG.

| Fixed region at 00:00 UTC | Same region at 02:00 UTC |
| --- | --- |
| ![First time](astronomy/t0.png) | ![Two hours later](astronomy/t1.png) |

The fixed camera tracks 143° E on the equator at 20,000 km. Surface detail remains registered while stars and illumination change.

## Foreground transit

| Satellites hidden | Satellites visible |
| --- | --- |
| ![Earth viewed from beyond the Moon](astronomy/transit-off.png) | ![Moon in front of Earth](astronomy/transit-on.png) |

The observer is beyond the Moon at 500,000 km altitude. Use free orbit, longitude −63.69°, latitude −25.93°, inclination and starting angle 0°, zoom 32. The nearer Moon covers both Earth and the glow at its limb.

## Reference vectors

Skyfield with JPL DE421 supplied geometric ICRF vectors for 2025-01-01T00:00:00Z. The observer is 1,000 km above the host on the J2000 +X axis. For each expected direction, subtract the observer offset from the vector in km and normalise. The test tolerance is 0.03°.

| Host | Target | Expected vector before observer offset (km) | Angular error |
| --- | --- | --- | --- |
| Earth | Moon | 152116.876, −307796.342, −166865.163 | 0.000474° |
| Moon | Earth | −152116.876, 307796.342, 166865.163 | 0.000506° |
| Earth | Sun | 26732723.2, −132724330, −57534708.4 | 0.000344° |
| Moon | Sun | 26580606.324, −132416533.658, −57367843.237 | 0.000345° |

## Local rendering cost

Mean of 12 warm window grabs per panel on Qt 6.12.1, including synchronous readback. Split times sum both panels. Peak RSS is per process and includes image decoding and capture buffers. These timings include CPU copies and do not measure GPU-only time or steady wallpaper FPS.

| View | Procedural ms | Astronomical ms | Procedural peak KiB | Astronomical peak KiB |
| --- | ---: | ---: | ---: | ---: |
| 1920 × 1080 | 1.89 | 2.09 | 681064 | 630988 |
| 3840 × 2160 | 45.40 | 45.41 | 631032 | 641188 |
| Split | 3.93 | 5.19 | 631160 | 639296 |

Run from the build directory. Set SCAPES_CAPTURE to 1080, 2160 or split and SCAPES_SKY to 1 or 2.

```sh
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=rhi QSG_RHI_BACKEND=opengl SCAPES_CAPTURE=split SCAPES_SKY=2 ./scapes_tests skyCapture
```

[HYG catalogue and licence](../scenes/shared/ASSETS.md) · [NASA and modified EUMETSAT Earth imagery](../scenes/earthscape/ASSETS.md) · [NASA / GSFC / Arizona State University / MIT lunar imagery](../scenes/moonscape/ASSETS.md)
