# Offline sky data

The star index in stars.png is adapted from David Nash / Astronexus, [HYG Database v4.1](https://github.com/astronexus/HYG-Database/tree/c7f7f883fe678cc7680169a50ccd7dcc49b060ce/hyg/CURRENT). HYG combines Hipparcos, Yale Bright Star and Gliese data. The [source licence](https://github.com/astronexus/HYG-Database/blob/c7f7f883fe678cc7680169a50ccd7dcc49b060ce/hyg/CURRENT/LICENSE) and the derived index are [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/). Keep this attribution and the same licence with redistributed adaptations. The application's MIT licence does not replace it.

Rebuild from the repository root with Python 3. The converter verifies the input digest.

```sh
curl -fL https://raw.githubusercontent.com/astronexus/HYG-Database/c7f7f883fe678cc7680169a50ccd7dcc49b060ce/hyg/CURRENT/hygdata_v41.csv -o build/hyg.csv
python3 tools/stars.py build/hyg.csv
```

The 8,920 non-solar entries through apparent magnitude 6.5 use J2000 right ascension (hours), declination (degrees), apparent visual magnitude and B−V colour index (0.65 if absent). Positions are static. The converter projects directions onto six 128² grids and packs padded, distance-sorted candidates into opaque RGB texels. Each cell holds all its central stars and up to eight entries total. Dense fields at very low zoom can truncate the wings of neighbouring stars. Brightness is tone mapped. The Milky Way is an analytic approximation in Galactic coordinates.

[Astronomy Engine](https://github.com/cosinekitty/astronomy/tree/865d3da7d8112bbc7911238052c6af4aaf877181/source/c) by Don Cross is vendored under MIT, including its notice. Scapes uses its C implementation for planetary positions, lunar theory, sidereal time and rotation axes. This keeps the provider under 550 KiB of source and avoids installing SPICE kernels. JPL DE421 is used only as an independent test reference. Geometric directions omit aberration and light-time corrections. Treat this as a visualisation, not a navigation system. The Earth and Moon maps and their credits are shared with the host scenes.
