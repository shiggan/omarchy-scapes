# Lunar data

The two runtime textures are derived from the [NASA Scientific Visualization Studio CGI Moon Kit](https://svs.gsfc.nasa.gov/4720/) by Ernie Wright. Credit NASA / GSFC / Arizona State University / MIT. The MIT license for the application does not cover the NASA source imagery.

* [2025 LROC colour mosaic, 8192 × 4096](https://svs.gsfc.nasa.gov/vis/a000000/a004700/a004720/lroc_color_16bit_srgb_8k.tif)
* [LOLA elevation, 23040 × 11520](https://svs.gsfc.nasa.gov/vis/a000000/a004700/a004720/ldem_64_uint.tif)

The offline tool projects the near side onto a disc 3072 pixels across. Pixels beyond the rim repeat the edge to avoid a dark fringe during filtering. The red, green and blue channels of terrain.png encode local slope, east horizon and west horizon. The horizon approximation assumes an equatorial light path and ignores changes in latitude from terrain displacement. No data is fetched at runtime.

To regenerate, save the linked TIFFs as build/color.tif and build/terrain.tif. Install libtiff, qt6-imageformats, Qt 6 and GCC, then run from the scenes/moonscape directory (create its build directory first).

```sh
g++ -fPIC -O3 -fopenmp tools/bake.cpp -o build/bake $(pkg-config --cflags --libs Qt6Gui libtiff-4)
build/bake build/color.tif build/terrain.tif
```
